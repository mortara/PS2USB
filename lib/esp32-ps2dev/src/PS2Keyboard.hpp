#ifndef BBF49036_AEBA_4E9F_A8ED_F5017C12A915
#define BBF49036_AEBA_4E9F_A8ED_F5017C12A915

#include <esp_timer.h>
#include <nvs_flash.h>

#include <vector>

#include "PS2Dev.hpp"
#include "ScanCodeSet2.h"
#include "TextLayout.hpp"
#include "Typematic.hpp"

namespace esp32_ps2dev {

class PS2Keyboard : public PS2dev {
 public:
  PS2Keyboard(int clk, int data);
  int reply_to_host(uint8_t host_cmd);
  enum class Command {
    RESET = 0xFF,
    RESEND = 0xFE,
    ACK = 0xFA,
    SET_DEFAULTS = 0xF6,
    DISABLE_DATA_REPORTING = 0xF5,
    ENABLE_DATA_REPORTING = 0xF4,
    SET_TYPEMATIC_RATE = 0xF3,
    GET_DEVICE_ID = 0xF2,
    SET_SCAN_CODE_SET = 0xF0,
    ECHO = 0xEE,
    SET_RESET_LEDS = 0xED,
    BAT_SUCCESS = 0xAA,
  };
  void begin(bool restore_internal_state = false);
  bool data_reporting_enabled();
  bool is_scroll_lock_led_on();
  bool is_num_lock_led_on();
  bool is_caps_lock_led_on();
  void keydown(scancodes::Key key);
  void keyup(scancodes::Key key);
  void type(scancodes::Key key);
  void type(std::initializer_list<scancodes::Key> keys);
  // Types UTF-8 text for a host using the given layout. Blocks until all keys
  // are queued. Returns how many characters the layout has no key for.
  size_t type(const char* str, TextLayout layout = TextLayout::US);
  void send_scancode(const std::vector<uint8_t>& scancode);

 protected:
  void _save_internal_state_to_nvs();
  void _load_internal_state_from_nvs();
  nvs_handle _nvs_handle;

  // Typematic repeat: like a real PS/2 keyboard, the most recently pressed key
  // is sent again and again until it is released or another key is pressed.
  static void _repeat_timer_callback(void* arg);
  void _send_make_code(scancodes::Key key);
  void _repeat_held_key();
  void _stop_repeat();
  bool _queue_is_backed_up();
  // Guards the repeat and key state and keeps make/break codes in order, so that a
  // repeat can never be queued behind the break code of its own key.
  SemaphoreHandle_t _mutex_repeat = nullptr;
  esp_timer_handle_t _repeat_timer = nullptr;
  scancodes::Key _repeat_key = scancodes::K_KEY_COUNT;  // K_KEY_COUNT = none
  int64_t _repeat_due_us = 0;
  // Keys whose make code was queued and whose break code was not yet.
  bool _key_down[scancodes::K_KEY_COUNT] = {};
  volatile uint8_t _typematic = DEFAULT_TYPEMATIC;
  bool _data_reporting_enabled = true;
  bool _led_scroll_lock = false;
  bool _led_num_lock = false;
  bool _led_caps_lock = false;
};

}  // namespace esp32_ps2dev

#endif /* BBF49036_AEBA_4E9F_A8ED_F5017C12A915 */
