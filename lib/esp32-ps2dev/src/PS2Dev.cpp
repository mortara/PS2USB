#include "PS2Dev.hpp"
#include <driver/gptimer.h>
#include <esp_heap_caps.h>
#include <esp_intr_alloc.h>
#include <esp_private/gptimer.h>
#include <esp_timer.h>
#include <hal/gpio_ll.h>

#include "TxFrame.hpp"

namespace esp32_ps2dev {

// Longest time write() waits for the interrupt to finish a byte. A byte takes
// about 1 ms, so this only triggers if the interrupt does not run at all.
static const uint32_t TX_TIMEOUT_MILLIS = 200;

// Everything the interrupt touches. Must be in internal RAM, because the
// interrupt also runs while flash and PSRAM are unavailable (flash writes).
struct PS2dev::Transmitter {
  struct Bus {
    uint32_t clk;
    uint32_t data;
    __attribute__((always_inline)) bool clk_high() const { return gpio_ll_get_level(&GPIO, clk) != 0; }
    __attribute__((always_inline)) bool data_high() const { return gpio_ll_get_level(&GPIO, data) != 0; }
    __attribute__((always_inline)) void set_clk(bool high) { gpio_ll_set_level(&GPIO, clk, high); }
    __attribute__((always_inline)) void set_data(bool high) { gpio_ll_set_level(&GPIO, data, high); }
  };

  gptimer_handle_t timer;
  SemaphoreHandle_t finished;
  Bus bus;
  TxFrame frame;
  volatile bool active;
  volatile TxResult result;
  uint32_t tick_us;         // quarter clock period
  int64_t next_step_us;     // earliest time for the next step
  volatile int64_t end_us;  // time at which the last frame ended

  static bool on_tick(gptimer_handle_t timer, const gptimer_alarm_event_data_t* event, void* arg);
};

bool IRAM_ATTR PS2dev::Transmitter::on_tick(gptimer_handle_t, const gptimer_alarm_event_data_t*, void* arg) {
  auto* tx = static_cast<Transmitter*>(arg);
  if (!tx->active) return false;  // finished, the task has not stopped the timer yet
  // The timer keeps its fixed rhythm. If this interrupt was delayed, the next
  // tick follows too soon: skip it, a longer clock phase is harmless but a
  // shortened one is not.
  const int64_t now = esp_timer_get_time();
  if (now < tx->next_step_us) return false;
  tx->next_step_us = now + tx->tick_us - tx->tick_us / 4;

  const TxResult result = tx->frame.step(tx->bus);
  if (result == TxResult::BUSY) return false;
  tx->result = result;
  tx->end_us = now;
  tx->active = false;
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(tx->finished, &woken);
  return woken == pdTRUE;
}

// The interrupt runs on the core that calls this.
bool PS2dev::_begin_transmitter() {
  void* memory = heap_caps_calloc(1, sizeof(Transmitter), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!memory) return false;
  auto* tx = new (memory) Transmitter{};
  tx->bus = {(uint32_t)_ps2clk, (uint32_t)_ps2data};
  tx->finished = xSemaphoreCreateBinary();

  gptimer_config_t config = {};
  config.clk_src = GPTIMER_CLK_SRC_DEFAULT;
  config.direction = GPTIMER_COUNT_UP;
  config.resolution_hz = 1000000;
  gptimer_event_callbacks_t callbacks = {};
  callbacks.on_alarm = Transmitter::on_tick;
  if (!tx->finished || gptimer_new_timer(&config, &tx->timer) != ESP_OK ||
      gptimer_register_event_callbacks(tx->timer, &callbacks, tx) != ESP_OK || gptimer_enable(tx->timer) != ESP_OK) {
    return false;
  }

  // The prebuilt Arduino libraries keep the driver's handler in IRAM but don't
  // register the interrupt as such. Without this it would pause during flash
  // writes (logging, saving settings) and the host would reject the byte.
  intr_handle_t interrupt = nullptr;
  if (gptimer_get_intr_handle(tx->timer, &interrupt) != ESP_OK || esp_intr_set_in_iram(interrupt, true) != ESP_OK) {
    PS2DEV_LOGW("PS2dev: PS/2 output may stall during flash writes");
  }
  _tx = tx;
  return true;
}

PS2dev::PS2dev(int clk, int data) {
  _ps2clk = clk;
  _ps2data = data;
}

void PS2dev::config(UBaseType_t task_priority, BaseType_t task_core) {
  if (task_priority < 1) {
    task_priority = 1;
  } else if (task_priority > configMAX_PRIORITIES) {
    task_priority = configMAX_PRIORITIES - 1;
  }
  _config_task_priority = task_priority;
  _config_task_core = task_core;
}

void PS2dev::begin() {
  // Latch "released" before the pins become open-drain outputs, so neither
  // line is ever driven low (or pushed high) during setup: a low pulse on
  // CLK looks like a start bit to the host. From here on the pin mode never
  // changes; golo()/gohi() only toggle the level, which is far faster and
  // more regular than switching the mode for every clock edge.
  gpio_set_level((gpio_num_t)_ps2clk, 1);
  gpio_set_level((gpio_num_t)_ps2data, 1);
  pinMode(_ps2clk, OUTPUT_OPEN_DRAIN);
  pinMode(_ps2data, OUTPUT_OPEN_DRAIN);
  gohi(_ps2clk);
  gohi(_ps2data);
  if (!_begin_transmitter()) log_e("PS/2 transmitter on CLK pin %d could not be started", _ps2clk);
  _mutex_bus = xSemaphoreCreateMutex();
  _queue_packet = xQueueCreate(PACKET_QUEUE_LENGTH, sizeof(PS2Packet));
  xTaskCreateUniversal(_taskfn_process_host_request, "process_host_request", 4096, this, _config_task_priority, &_task_process_host_request,
                       _config_task_core);
  xTaskCreateUniversal(_taskfn_send_packet, "send_packet", 4096, this, _config_task_priority - 1, &_task_send_packet, _config_task_core);
}

// Open-drain: level 1 releases the line (the host's pull-up takes it high),
// level 0 pulls it low.
void PS2dev::gohi(int pin) { gpio_set_level((gpio_num_t)pin, 1); }

void PS2dev::golo(int pin) { gpio_set_level((gpio_num_t)pin, 0); }

void PS2dev::ack() {
  write_blocking(0xFA, 20);
  _last_packet.len = 1;
  _last_packet.data[0] = 0xFA;
}

int PS2dev::write_blocking(unsigned char data, uint32_t max_wait_ms) {
  for (uint32_t waited = 0;; ++waited) {
    if (write(data) == 0) return 0;
    if (waited >= max_wait_ms) return -1;
    delay(1);
  }
}

void PS2dev::flush_packet_queue() {
  _flush_seq = _flush_seq + 1;
  xQueueReset(_queue_packet);
}

int PS2dev::write(unsigned char data) {
  if (!_tx || get_bus_state() != BusState::IDLE) return -1;

  _tx->frame = {};
  _tx->frame.bits = make_tx_frame(data);
  _tx->tick_us = _config_clk_half_period_micros / 2;
  // The interrupt waits for whatever is left of the gap to the previous byte.
  _tx->next_step_us = _last_byte_end_us + _config_byte_interval_micros;
  xSemaphoreTake(_tx->finished, 0);  // left over from a timeout
  _tx->active = true;

  gptimer_alarm_config_t alarm = {};
  alarm.alarm_count = _tx->tick_us;
  alarm.reload_count = 0;
  alarm.flags.auto_reload_on_alarm = true;
  gptimer_set_raw_count(_tx->timer, 0);
  gptimer_set_alarm_action(_tx->timer, &alarm);
  gptimer_start(_tx->timer);
  const bool finished = xSemaphoreTake(_tx->finished, pdMS_TO_TICKS(TX_TIMEOUT_MILLIS)) == pdTRUE;
  gptimer_stop(_tx->timer);

  if (!finished) {
    _tx->active = false;
    delay(1);  // let an interrupt that is running on the other core finish
    gohi(_ps2data);
    gohi(_ps2clk);
    return -2;
  }
  if (_tx->result == TxResult::NOT_IDLE) return -1;
  if (_tx->result == TxResult::INHIBITED) return -2;
  _last_byte_end_us = _tx->end_us;
  _last_byte = data;
  return 0;
}

int PS2dev::read(unsigned char* value, uint64_t timeout_ms) {
  const auto clk_half_period_micros = _config_clk_half_period_micros;
  const auto clk_quater_period_micros = _config_clk_half_period_micros / 2;

  unsigned int data = 0x00;
  unsigned int bit = 0x01;

  unsigned char calculated_parity = 1;
  unsigned char received_parity = 0;

  // wait for data line to go low and clock line to go high (or timeout)
  unsigned long waiting_since = millis();
  while (get_bus_state() != BusState::HOST_REQUEST_TO_SEND) {
    if ((millis() - waiting_since) > timeout_ms) return -1;
    delay(1);
  }

  portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
  taskENTER_CRITICAL(&mux);

  delayMicroseconds(clk_quater_period_micros);
  golo(_ps2clk);
  delayMicroseconds(clk_half_period_micros);
  gohi(_ps2clk);
  delayMicroseconds(clk_quater_period_micros);

  while (bit < 0x0100) {
    if (gpio_get_level((gpio_num_t)_ps2data) == 1) {
      data = data | bit;
      calculated_parity = calculated_parity ^ 1;
    } else {
      calculated_parity = calculated_parity ^ 0;
    }

    bit = bit << 1;

    delayMicroseconds(clk_quater_period_micros);
    golo(_ps2clk);
    delayMicroseconds(clk_half_period_micros);
    gohi(_ps2clk);
    delayMicroseconds(clk_quater_period_micros);
  }
  // we do the delay at the end of the loop, so at this point we have
  // already done the delay for the parity bit

  // parity bit
  if (gpio_get_level((gpio_num_t)_ps2data) == 1) {
    received_parity = 1;
  }

  // stop bit
  delayMicroseconds(clk_quater_period_micros);
  golo(_ps2clk);
  delayMicroseconds(clk_half_period_micros);
  gohi(_ps2clk);
  delayMicroseconds(clk_quater_period_micros);

  delayMicroseconds(clk_quater_period_micros);
  golo(_ps2data);
  golo(_ps2clk);
  delayMicroseconds(clk_half_period_micros);
  gohi(_ps2clk);
  delayMicroseconds(clk_quater_period_micros);
  gohi(_ps2data);

  taskEXIT_CRITICAL(&mux);
  _last_byte_end_us = esp_timer_get_time();

  *value = data & 0x00FF;

  if (received_parity == calculated_parity) {
    return 0;
  } else {
    return -2;
  }
}

PS2dev::BusState PS2dev::get_bus_state() {
  if (gpio_get_level((gpio_num_t)_ps2clk) == 0) {
    return BusState::COMMUNICATION_INHIBITED;
  } else if (gpio_get_level((gpio_num_t)_ps2data) == 0) {
    return BusState::HOST_REQUEST_TO_SEND;
  } else {
    return BusState::IDLE;
  }
}

SemaphoreHandle_t PS2dev::get_bus_mutex_handle() { return _mutex_bus; }
QueueHandle_t PS2dev::get_packet_queue_handle() { return _queue_packet; }

int PS2dev::send_packet_to_queue(const PS2Packet& packet, TickType_t ticks_to_wait) {
  // Queued by value: no heap allocation per packet.
  PS2Packet packet_copy = packet;
  packet_copy.queued_at_us = esp_timer_get_time();
  packet_copy.cmd_seq = _host_cmd_seq;
  packet_copy.flush_seq = _flush_seq;
  if (xQueueSend(_queue_packet, &packet_copy, ticks_to_wait) == pdTRUE) {
    return 0;
  }
  taskENTER_CRITICAL(&_mutex_stats);
  ++_timing_stats.dropped;
  taskEXIT_CRITICAL(&_mutex_stats);
  return -1;
}

PS2TimingStats PS2dev::get_timing_stats() {
  taskENTER_CRITICAL(&_mutex_stats);
  PS2TimingStats stats = _timing_stats;
  taskEXIT_CRITICAL(&_mutex_stats);
  stats.pending = uxQueueMessagesWaiting(_queue_packet);
  return stats;
}

void PS2dev::set_clk_half_period_micros(uint32_t clk_half_period_micros) { _config_clk_half_period_micros = clk_half_period_micros; }
void PS2dev::set_byte_interval_micros(uint32_t byte_interval_micros) { _config_byte_interval_micros = byte_interval_micros; }
uint32_t PS2dev::get_clk_half_period_micros() { return _config_clk_half_period_micros; }
uint32_t PS2dev::get_byte_interval_micros() { return _config_byte_interval_micros; }
int PS2dev::get_clk_pin() { return _ps2clk; }

void _taskfn_process_host_request(void* arg) {
  PS2dev* ps2dev = (PS2dev*)arg;
  while (true) {
    xSemaphoreTake(ps2dev->get_bus_mutex_handle(), portMAX_DELAY);
    if (ps2dev->get_bus_state() == PS2dev::BusState::HOST_REQUEST_TO_SEND) {
      // Counted before the reply is built: packets queued earlier are now
      // stale, answers queued by reply_to_host() itself are not.
      ps2dev->_host_cmd_seq = ps2dev->_host_cmd_seq + 1;
      uint8_t host_cmd;
      if (ps2dev->read(&host_cmd) == 0) {
        ps2dev->reply_to_host(host_cmd);
      }
    }
    xSemaphoreGive(ps2dev->get_bus_mutex_handle());
    delay(INTERVAL_CHECKING_HOST_SEND_REQUEST_MILLIS);
  }
  vTaskDelete(NULL);
}

void _taskfn_send_packet(void* arg) {
  PS2dev* ps2dev = (PS2dev*)arg;
  while (true) {
    PS2Packet packet;
    if (xQueueReceive(ps2dev->get_packet_queue_handle(), &packet, portMAX_DELAY) != pdTRUE) continue;

    const uint64_t queue_us = esp_timer_get_time() - packet.queued_at_us;
    taskENTER_CRITICAL(&ps2dev->_mutex_stats);
    if (queue_us > ps2dev->_timing_stats.max_queue_us) ps2dev->_timing_stats.max_queue_us = queue_us;
    taskEXIT_CRITICAL(&ps2dev->_mutex_stats);

    xSemaphoreTake(ps2dev->get_bus_mutex_handle(), portMAX_DELAY);
    // For a device that asks for it (the mouse), a packet is dropped as soon
    // as the host got in its way: either a host command arrived after the
    // packet was queued, or the host inhibited the bus in the middle of a
    // byte. Sending the remaining bytes afterwards would leave the host one
    // or more bytes out of step with the packet boundaries.
    const bool discard_on_interrupt = ps2dev->discard_packet_on_host_interrupt();
    // Checked before every attempt to send a byte.
    auto is_obsolete = [&](int bytes_sent) {
      if (packet.flush_seq != ps2dev->_flush_seq) return true;
      if (discard_on_interrupt && ps2dev->_host_cmd_seq != packet.cmd_seq) return true;
      return bytes_sent == 0 && packet.max_age_ms != 0 &&
             esp_timer_get_time() - packet.queued_at_us > uint64_t(packet.max_age_ms) * 1000;
    };
    bool discarded = is_obsolete(0);
    for (int i = 0; i < packet.len && !discarded; i++) {
      while (true) {
        const int wrote = ps2dev->write(packet.data[i]);
        if (wrote == 0) break;
        if (discard_on_interrupt && wrote == -2) {
          discarded = true;
          break;
        }
        // Bus busy: let the host-request task have it, then look again.
        xSemaphoreGive(ps2dev->get_bus_mutex_handle());
        delay(1);
        xSemaphoreTake(ps2dev->get_bus_mutex_handle(), portMAX_DELAY);
        if (is_obsolete(i)) {
          discarded = true;
          break;
        }
      }
    }
    if (!discarded) ps2dev->_last_packet = packet;
    xSemaphoreGive(ps2dev->get_bus_mutex_handle());

    const uint64_t total_us = esp_timer_get_time() - packet.queued_at_us;
    taskENTER_CRITICAL(&ps2dev->_mutex_stats);
    if (discarded) {
      ++ps2dev->_timing_stats.dropped;
    } else {
      ++ps2dev->_timing_stats.sent;
      if (total_us > ps2dev->_timing_stats.max_total_us) ps2dev->_timing_stats.max_total_us = total_us;
    }
    taskEXIT_CRITICAL(&ps2dev->_mutex_stats);
    if (discarded) ps2dev->on_packet_discarded();
  }
  vTaskDelete(NULL);
}

}  // namespace esp32_ps2dev
