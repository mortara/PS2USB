#include "PS2Keyboard.hpp"

namespace esp32_ps2dev {

// How long the host may take to send the argument byte of a two-byte command
// (LEDs, typematic rate, scan code set) after our ACK.
static const uint64_t HOST_ARGUMENT_TIMEOUT_MILLIS = 25;

PS2Keyboard::PS2Keyboard(int clk, int data) : PS2dev(clk, data) {}
void PS2Keyboard::begin(bool restore_internal_state) {
  // Before PS2dev::begin(): its tasks may already handle a host command.
  _mutex_repeat = xSemaphoreCreateMutex();
  esp_timer_create_args_t timer_args = {};
  timer_args.callback = _repeat_timer_callback;
  timer_args.arg = this;
  timer_args.name = "ps2repeat";
  if (esp_timer_create(&timer_args, &_repeat_timer) != ESP_OK) {
    _repeat_timer = nullptr;  // keys still work, they just don't repeat
    PS2DEV_LOGE("PS2Keyboard::begin: esp_timer_create failed");
  }
  PS2dev::begin();

  auto ret = nvs_flash_init();
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::begin: nvs_flash_init failed");
    return;
  }
  const auto nvs_ns = std::string("ps2dev") + std::to_string(_ps2clk) + std::to_string(_ps2data);
  ret = nvs_open(nvs_ns.c_str(), NVS_READWRITE, &_nvs_handle);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::begin: nvs_open failed");
    return;
  }

  if (!restore_internal_state) {
    xSemaphoreTake(_mutex_bus, portMAX_DELAY);
    delay(200);
    write(0xAA);
    xSemaphoreGive(_mutex_bus);
  } else {
    _load_internal_state_from_nvs();
  }
}

bool PS2Keyboard::data_reporting_enabled() { return _data_reporting_enabled; }
bool PS2Keyboard::is_scroll_lock_led_on() { return _led_scroll_lock; }
bool PS2Keyboard::is_num_lock_led_on() { return _led_num_lock; }
bool PS2Keyboard::is_caps_lock_led_on() { return _led_caps_lock; }

int PS2Keyboard::reply_to_host(uint8_t host_cmd) {
  uint8_t val;
  switch ((Command)host_cmd) {
    case Command::RESET:  // reset
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Reset command received");
      _stop_repeat();
      _typematic = DEFAULT_TYPEMATIC;
      // the while loop lets us wait for the host to be ready
      ack();       // ack() provides delay, some systems need it
      delay(200);  // emulate keyboard reset delay
      while (write((uint8_t)Command::BAT_SUCCESS) != 0) delay(1);
      _data_reporting_enabled = true;
      _led_scroll_lock = false;
      _led_num_lock = false;
      _led_caps_lock = false;
      break;
    case Command::RESEND:  // resend
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Resend command received");
      ack();
      break;
    case Command::SET_DEFAULTS:  // set defaults
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Set defaults command received");
      _stop_repeat();
      _typematic = DEFAULT_TYPEMATIC;
      // enter stream mode
      ack();
      break;
    case Command::DISABLE_DATA_REPORTING:  // disable data reporting
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Disable data reporting command received");
      _stop_repeat();
      _data_reporting_enabled = false;
      ack();
      break;
    case Command::ENABLE_DATA_REPORTING:  // enable data reporting
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Enable data reporting command received");
      _data_reporting_enabled = true;
      ack();
      break;
    case Command::SET_TYPEMATIC_RATE:  // set typematic rate
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Set typematic rate command received");
      ack();
      if (!read(&val, HOST_ARGUMENT_TIMEOUT_MILLIS)) {
        ack();
        _typematic = val;
      }
      break;
    case Command::GET_DEVICE_ID:  // get device id
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Get device id command received");
      ack();
      while (write(0xAB) != 0) delay(1);  // ensure ID gets writed, some hosts may be sensitive
      while (write(0x83) != 0) delay(1);  // this is critical for combined ports (they decide mouse/kb on this)
      break;
    case Command::SET_SCAN_CODE_SET:  // set scan code set
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Set scan code set command received");
      ack();
      if (!read(&val, HOST_ARGUMENT_TIMEOUT_MILLIS)) ack();  // do nothing with the rate
      break;
    case Command::ECHO:  // echo
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Echo command received");
      delayMicroseconds(_config_byte_interval_micros);
      write(0xEE);
      delayMicroseconds(_config_byte_interval_micros);
      break;
    case Command::SET_RESET_LEDS:  // set/reset LEDs
      PS2DEV_LOGD("PS2Keyboard::reply_to_host: Set/reset LEDs command received");
      // 0xFA is the PS/2 ACK byte (see PS2dev::ack()) — 0xAF was a
      // transposed-digit typo that sent an invalid response, which a real
      // PS/2 host would likely treat as a protocol error and retry.
      while (write(0xFA) != 0) delay(1);
      if (!read(&val, HOST_ARGUMENT_TIMEOUT_MILLIS)) {
        while (write(0xFA) != 0) delay(1);
        _led_scroll_lock = ((val & 1) != 0);
        _led_num_lock = ((val & 2) != 0);
        _led_caps_lock = ((val & 4) != 0);
      }
      return 1;
      break;
    default:
      PS2DEV_LOGD(std::string("PS2Keyboard::reply_to_host: Unknown command received: ") + String(host_cmd, HEX).c_str());
      break;
  }

  return 0;
}

void PS2Keyboard::_send_make_code(scancodes::Key key) {
  PS2Packet packet;
  packet.len = scancodes::MAKE_CODES_LEN[key];
  for (uint8_t i = 0; i < packet.len; i++) {
    packet.data[i] = scancodes::MAKE_CODES[key][i];
  }
  send_packet_to_queue(packet);
}

void PS2Keyboard::keydown(scancodes::Key key) {
  // An out-of-range key would index past the scan code tables.
  if ((unsigned)key >= (unsigned)scancodes::K_KEY_COUNT) return;
  if (!_data_reporting_enabled) return;

  xSemaphoreTake(_mutex_repeat, portMAX_DELAY);
  _send_make_code(key);
  if (_repeat_timer) {
    esp_timer_stop(_repeat_timer);  // fails harmlessly if it is not running
    // Pause has no break code and does not repeat on a real keyboard either.
    _repeat_key = key == scancodes::K_PAUSE ? scancodes::K_KEY_COUNT : key;
    if (_repeat_key != scancodes::K_KEY_COUNT) {
      const uint32_t delay_us = typematic_delay_us(_typematic);
      _repeat_due_us = esp_timer_get_time() + delay_us;
      esp_timer_start_once(_repeat_timer, delay_us);
    }
  }
  xSemaphoreGive(_mutex_repeat);
}

void PS2Keyboard::keyup(scancodes::Key key) {
  if ((unsigned)key >= (unsigned)scancodes::K_KEY_COUNT) return;

  xSemaphoreTake(_mutex_repeat, portMAX_DELAY);
  // Stop repeating even if the break code itself may not be sent right now.
  if (key == _repeat_key) {
    _repeat_key = scancodes::K_KEY_COUNT;
    if (_repeat_timer) esp_timer_stop(_repeat_timer);
  }
  if (_data_reporting_enabled) {
    PS2Packet packet;
    packet.len = scancodes::BREAK_CODES_LEN[key];
    for (uint8_t i = 0; i < packet.len; i++) {
      packet.data[i] = scancodes::BREAK_CODES[key][i];
    }
    send_packet_to_queue(packet);
  }
  xSemaphoreGive(_mutex_repeat);
}

void PS2Keyboard::_stop_repeat() {
  xSemaphoreTake(_mutex_repeat, portMAX_DELAY);
  _repeat_key = scancodes::K_KEY_COUNT;
  if (_repeat_timer) esp_timer_stop(_repeat_timer);
  xSemaphoreGive(_mutex_repeat);
}

void PS2Keyboard::_repeat_timer_callback(void* arg) { static_cast<PS2Keyboard*>(arg)->_repeat_held_key(); }

void PS2Keyboard::_repeat_held_key() {
  xSemaphoreTake(_mutex_repeat, portMAX_DELAY);
  // While this callback waited for the mutex the key may have been released,
  // or another key pressed, which has then armed the timer for itself.
  if (_repeat_key != scancodes::K_KEY_COUNT && esp_timer_get_time() >= _repeat_due_us) {
    // Skip a repeat instead of piling them up while the host is not reading.
    if (_data_reporting_enabled && uxQueueMessagesWaiting(_queue_packet) == 0) _send_make_code(_repeat_key);
    const uint32_t period_us = typematic_period_us(_typematic);
    _repeat_due_us = esp_timer_get_time() + period_us;
    esp_timer_start_once(_repeat_timer, period_us);
  }
  xSemaphoreGive(_mutex_repeat);
}

void PS2Keyboard::type(scancodes::Key key) {
  keydown(key);
  delay(10);
  keyup(key);
}

void PS2Keyboard::type(std::initializer_list<scancodes::Key> keys) {
  std::stack<scancodes::Key> stack;
  for (auto key : keys) {
    keydown(key);
    stack.push(key);
    delay(10);
  }
  while (!stack.empty()) {
    keyup(stack.top());
    stack.pop();
    delay(10);
  }
}

void PS2Keyboard::type(const char* str) {
  size_t i = 0;
  while (str[i] != '\0') {
    char c = str[i];
    scancodes::Key key;
    bool shift = false;
    switch (c) {
      case '\b':
        key = scancodes::Key::K_BACKSPACE;
        break;
      case '\t':
        key = scancodes::Key::K_TAB;
        break;
      case '\r':
      case '\n':
        key = scancodes::Key::K_RETURN;
        break;
      case ' ':
        key = scancodes::Key::K_SPACE;
        break;
      case '!':
        shift = true;
        key = scancodes::Key::K_1;
        break;
      case '\"':
        shift = true;
        key = scancodes::Key::K_QUOTE;
        break;
      case '#':
        shift = true;
        key = scancodes::Key::K_3;
        break;
      case '$':
        shift = true;
        key = scancodes::Key::K_4;
        break;
      case '&':
        shift = true;
        key = scancodes::Key::K_7;
        break;
      case '\'':
        key = scancodes::Key::K_QUOTE;
        break;
      case '(':
        shift = true;
        key = scancodes::Key::K_9;
        break;
      case ')':
        shift = true;
        key = scancodes::Key::K_0;
        break;
      case '*':
        shift = true;
        key = scancodes::Key::K_8;
        break;
      case '+':
        shift = true;
        key = scancodes::Key::K_EQUALS;
        break;
      case ',':
        key = scancodes::Key::K_COMMA;
        break;
      case '-':
        key = scancodes::Key::K_MINUS;
        break;
      case '.':
        key = scancodes::Key::K_PERIOD;
        break;
      case '/':
        key = scancodes::Key::K_SLASH;
        break;
      case '0':
        key = scancodes::Key::K_0;
        break;
      case '1':
        key = scancodes::Key::K_1;
        break;
      case '2':
        key = scancodes::Key::K_2;
        break;
      case '3':
        key = scancodes::Key::K_3;
        break;
      case '4':
        key = scancodes::Key::K_4;
        break;
      case '5':
        key = scancodes::Key::K_5;
        break;
      case '6':
        key = scancodes::Key::K_6;
        break;
      case '7':
        key = scancodes::Key::K_7;
        break;
      case '8':
        key = scancodes::Key::K_8;
        break;
      case '9':
        key = scancodes::Key::K_9;
        break;
      case ':':
        shift = true;
        key = scancodes::Key::K_SEMICOLON;
        break;
      case ';':
        key = scancodes::Key::K_SEMICOLON;
        break;
      case '<':
        shift = true;
        key = scancodes::Key::K_COMMA;
        break;
      case '=':
        key = scancodes::Key::K_EQUALS;
        break;
      case '>':
        shift = true;
        key = scancodes::Key::K_PERIOD;
        break;
      case '\?':
        shift = true;
        key = scancodes::Key::K_SLASH;
        break;
      case '@':
        shift = true;
        key = scancodes::Key::K_2;
        break;
      case '[':
        key = scancodes::Key::K_LEFTBRACKET;
        break;
      case '\\':
        key = scancodes::Key::K_BACKSLASH;
        break;
      case ']':
        key = scancodes::Key::K_RIGHTBRACKET;
        break;
      case '^':
        shift = true;
        key = scancodes::Key::K_6;
        break;
      case '_':
        shift = true;
        key = scancodes::Key::K_MINUS;
        break;
      case '`':
        key = scancodes::Key::K_BACKQUOTE;
        break;
      case 'a':
        key = scancodes::Key::K_A;
        break;
      case 'b':
        key = scancodes::Key::K_B;
        break;
      case 'c':
        key = scancodes::Key::K_C;
        break;
      case 'd':
        key = scancodes::Key::K_D;
        break;
      case 'e':
        key = scancodes::Key::K_E;
        break;
      case 'f':
        key = scancodes::Key::K_F;
        break;
      case 'g':
        key = scancodes::Key::K_G;
        break;
      case 'h':
        key = scancodes::Key::K_H;
        break;
      case 'i':
        key = scancodes::Key::K_I;
        break;
      case 'j':
        key = scancodes::Key::K_J;
        break;
      case 'k':
        key = scancodes::Key::K_K;
        break;
      case 'l':
        key = scancodes::Key::K_L;
        break;
      case 'm':
        key = scancodes::Key::K_M;
        break;
      case 'n':
        key = scancodes::Key::K_N;
        break;
      case 'o':
        key = scancodes::Key::K_O;
        break;
      case 'p':
        key = scancodes::Key::K_P;
        break;
      case 'q':
        key = scancodes::Key::K_Q;
        break;
      case 'r':
        key = scancodes::Key::K_R;
        break;
      case 's':
        key = scancodes::Key::K_S;
        break;
      case 't':
        key = scancodes::Key::K_T;
        break;
      case 'u':
        key = scancodes::Key::K_U;
        break;
      case 'v':
        key = scancodes::Key::K_V;
        break;
      case 'w':
        key = scancodes::Key::K_W;
        break;
      case 'x':
        key = scancodes::Key::K_X;
        break;
      case 'y':
        key = scancodes::Key::K_Y;
        break;
      case 'z':
        key = scancodes::Key::K_Z;
        break;
      case 'A':
        shift = true;
        key = scancodes::Key::K_A;
        break;
      case 'B':
        shift = true;
        key = scancodes::Key::K_B;
        break;
      case 'C':
        shift = true;
        key = scancodes::Key::K_C;
        break;
      case 'D':
        shift = true;
        key = scancodes::Key::K_D;
        break;
      case 'E':
        shift = true;
        key = scancodes::Key::K_E;
        break;
      case 'F':
        shift = true;
        key = scancodes::Key::K_F;
        break;
      case 'G':
        shift = true;
        key = scancodes::Key::K_G;
        break;
      case 'H':
        shift = true;
        key = scancodes::Key::K_H;
        break;
      case 'I':
        shift = true;
        key = scancodes::Key::K_I;
        break;
      case 'J':
        shift = true;
        key = scancodes::Key::K_J;
        break;
      case 'K':
        shift = true;
        key = scancodes::Key::K_K;
        break;
      case 'L':
        shift = true;
        key = scancodes::Key::K_L;
        break;
      case 'M':
        shift = true;
        key = scancodes::Key::K_M;
        break;
      case 'N':
        shift = true;
        key = scancodes::Key::K_N;
        break;
      case 'O':
        shift = true;
        key = scancodes::Key::K_O;
        break;
      case 'P':
        shift = true;
        key = scancodes::Key::K_P;
        break;
      case 'Q':
        shift = true;
        key = scancodes::Key::K_Q;
        break;
      case 'R':
        shift = true;
        key = scancodes::Key::K_R;
        break;
      case 'S':
        shift = true;
        key = scancodes::Key::K_S;
        break;
      case 'T':
        shift = true;
        key = scancodes::Key::K_T;
        break;
      case 'U':
        shift = true;
        key = scancodes::Key::K_U;
        break;
      case 'V':
        shift = true;
        key = scancodes::Key::K_V;
        break;
      case 'W':
        shift = true;
        key = scancodes::Key::K_W;
        break;
      case 'X':
        shift = true;
        key = scancodes::Key::K_X;
        break;
      case 'Y':
        shift = true;
        key = scancodes::Key::K_Y;
        break;
      case 'Z':
        shift = true;
        key = scancodes::Key::K_Z;
        break;

      default:
        i++;
        continue;
        break;
    }
    if (shift) {
      keydown(scancodes::Key::K_LSHIFT);
      delay(10);
      type(key);
      delay(10);
      keyup(scancodes::Key::K_LSHIFT);
    } else {
      type(key);
    }
    i++;
  }
}

void PS2Keyboard::send_scancode(const std::vector<uint8_t>& scancode) {
  if (!_data_reporting_enabled) return;
  PS2Packet packet;
  packet.len = scancode.size();
  for (uint8_t i = 0; i < packet.len; i++) {
    packet.data[i] = scancode[i];
  }
  send_packet_to_queue(packet);
}

void PS2Keyboard::_save_internal_state_to_nvs() {
  auto ret = nvs_set_u8(_nvs_handle, "dataRepEn", _data_reporting_enabled);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_save_internal_state_to_nvs: nvs_set_u8 failed for dataRepEn");
    return;
  }
  ret = nvs_set_u8(_nvs_handle, "ledScrollLock", _led_scroll_lock);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_save_internal_state_to_nvs: nvs_set_u8 failed for ledScrollLock");
    return;
  }
  ret = nvs_set_u8(_nvs_handle, "ledNumLock", _led_num_lock);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_save_internal_state_to_nvs: nvs_set_u8 failed for ledNumLock");
    return;
  }
  ret = nvs_set_u8(_nvs_handle, "ledCapsLock", _led_caps_lock);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_save_internal_state_to_nvs: nvs_set_u8 failed for ledCapsLock");
    return;
  }
}

void PS2Keyboard::_load_internal_state_from_nvs() {
  auto ret = nvs_get_u8(_nvs_handle, "dataRepEn", (uint8_t*)&_data_reporting_enabled);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_load_internal_state_from_nvs: nvs_get_u8 failed for dataRepEn");
    return;
  }
  ret = nvs_get_u8(_nvs_handle, "ledScrollLock", (uint8_t*)&_led_scroll_lock);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_load_internal_state_from_nvs: nvs_get_u8 failed for ledScrollLock");
    return;
  }
  ret = nvs_get_u8(_nvs_handle, "ledNumLock", (uint8_t*)&_led_num_lock);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_load_internal_state_from_nvs: nvs_get_u8 failed for ledNumLock");
    return;
  }
  ret = nvs_get_u8(_nvs_handle, "ledCapsLock", (uint8_t*)&_led_caps_lock);
  if (ret != ESP_OK) {
    PS2DEV_LOGE("PS2Keyboard::_load_internal_state_from_nvs: nvs_get_u8 failed for ledCapsLock");
    return;
  }
}

}  // namespace esp32_ps2dev
