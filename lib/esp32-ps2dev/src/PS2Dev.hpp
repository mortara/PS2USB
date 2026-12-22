#ifndef C05CFFFE_E405_4DD0_A541_EC07FFA90E99
#define C05CFFFE_E405_4DD0_A541_EC07FFA90E99

#include <initializer_list>
#include <stack>

#include "Arduino.h"
#include <driver/gpio.h>
#include "Log.hpp"

namespace esp32_ps2dev {

// Time per clock should be 60 to 100 microseconds according to PS/2 specifications.
// Thus, half period should be 30 to 50 microseconds.
const uint32_t DEFAULT_CLK_HALF_PERIOD_MICROS = 30;
// I could not find any specification of time between bytes from the PS/2 specification.
// Based on observation of the mouse signal waveform using an oscilloscope, there appears to be an interval of 1 to 2 clock cycles.
// ref. https://youtu.be/UqRDLWGLCEk
const uint32_t DEFAULT_BYTE_INTERVAL_MICROS = 100;
// The device should check for "HOST_REQUEST_TO_SEND" at a interval not exceeding 10 milliseconds.
const uint32_t INTERVAL_CHECKING_HOST_SEND_REQUEST_MILLIS = 9;

const int PACKET_QUEUE_LENGTH = 64;
const UBaseType_t DEFAULT_TASK_PRIORITY = 10;
const BaseType_t DEFAULT_TASK_CORE = APP_CPU_NUM;

class PS2Packet {
 public:
  uint64_t queued_at_us = 0;
  // Value of the host-command counter when the packet was queued. A packet
  // queued before a later host command is stale (see _taskfn_send_packet).
  uint32_t cmd_seq = 0;
  // Value of the flush counter when the packet was queued. The packet the send
  // task already holds is not in the queue any more, so a flush can't reach it.
  uint32_t flush_seq = 0;
  // Drop the packet if sending has not started after this time (0 = never).
  uint32_t max_age_ms = 0;
  uint8_t len = 0;
  uint8_t data[16];
};

struct PS2TimingStats {
  uint32_t dropped = 0;
  uint32_t sent = 0;
  uint64_t max_queue_us = 0;
  uint64_t max_total_us = 0;
  UBaseType_t pending = 0;
};

class PS2dev {
 public:
  PS2dev(int clk, int data);

  enum class BusState {
    IDLE,
    COMMUNICATION_INHIBITED,
    HOST_REQUEST_TO_SEND,
  };

  void config(UBaseType_t task_priority, BaseType_t task_core);
  void begin();
  // Returns 0 on success, -1 if the bus was not idle (nothing sent), -2 if the
  // host inhibited the bus mid-byte (the byte was NOT received by the host).
  // Blocks the calling task, but not the CPU: a timer interrupt clocks the byte
  // out. Keeps the configured interval to the previous byte by itself.
  // The caller must hold the bus mutex.
  int write(unsigned char data);
  // Retries write() once per millisecond until it succeeds or max_wait_ms passed.
  int write_blocking(unsigned char data, uint32_t max_wait_ms = 50);
  // Drops every packet that is not completely sent yet.
  void flush_packet_queue();
  // A device that returns true here (the mouse) drops a packet the host
  // interrupted instead of sending its remaining bytes later: the host has
  // already thrown the first bytes away, so the tail would shift its framing.
  virtual bool discard_packet_on_host_interrupt() { return false; }
  virtual void on_packet_discarded() {}
  int read(unsigned char* data, uint64_t timeout_ms = 0);
  virtual int reply_to_host(uint8_t host_cmd) = 0;
  BusState get_bus_state();
  SemaphoreHandle_t get_bus_mutex_handle();
  QueueHandle_t get_packet_queue_handle();
  int send_packet_to_queue(const PS2Packet& packet, TickType_t ticks_to_wait = 0);
  void set_clk_half_period_micros(uint32_t clk_half_period_micros);
  void set_byte_interval_micros(uint32_t byte_interval_micros);
  uint32_t get_clk_half_period_micros();
  uint32_t get_byte_interval_micros();
  int get_clk_pin();
  PS2TimingStats get_timing_stats();

 protected:
  friend void _taskfn_send_packet(void* arg);
  friend void _taskfn_process_host_request(void* arg);
  volatile uint32_t _host_cmd_seq = 0;
  volatile uint32_t _flush_seq = 0;
  // Last byte the host completely received, whoever sent it.
  volatile uint8_t _last_byte = 0;
  // esp_timer time at which the last byte in either direction ended.
  int64_t _last_byte_end_us = 0;
  // Timer interrupt side of write(), see PS2Dev.cpp.
  struct Transmitter;
  Transmitter* _tx = nullptr;
  bool _begin_transmitter();
  // Last thing sent to the host, repeated on a Resend (0xFE) request.
  PS2Packet _last_packet;
  portMUX_TYPE _mutex_stats = portMUX_INITIALIZER_UNLOCKED;
  PS2TimingStats _timing_stats;
  int _ps2clk;
  int _ps2data;
  UBaseType_t _config_task_priority = DEFAULT_TASK_PRIORITY;
  BaseType_t _config_task_core = DEFAULT_TASK_CORE;
  uint32_t _config_clk_half_period_micros = DEFAULT_CLK_HALF_PERIOD_MICROS;
  uint32_t _config_byte_interval_micros = DEFAULT_BYTE_INTERVAL_MICROS;
  TaskHandle_t _task_process_host_request;
  TaskHandle_t _task_send_packet;
  QueueHandle_t _queue_packet;
  SemaphoreHandle_t _mutex_bus;
  void golo(int pin);
  void gohi(int pin);
  void ack();
};

void _taskfn_process_host_request(void* arg);
void _taskfn_send_packet(void* arg);

}  // namespace esp32_ps2dev

#endif /* C05CFFFE_E405_4DD0_A541_EC07FFA90E99 */
