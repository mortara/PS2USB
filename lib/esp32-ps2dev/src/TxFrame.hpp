#pragma once

#include <stdint.h>

namespace esp32_ps2dev {

enum class TxResult : uint8_t {
  BUSY,       // frame still being sent
  DONE,       // all 11 bits clocked out
  NOT_IDLE,   // bus was not idle at the start, nothing was sent
  INHIBITED,  // host pulled CLK low mid-frame and threw the byte away
};

// Frame, LSB first: start (0), 8 data bits, odd parity, stop (1).
constexpr uint16_t make_tx_frame(uint8_t data) {
  uint8_t parity = 1;
  for (uint8_t i = 0; i < 8; i++) parity ^= (data >> i) & 0x01;
  return uint16_t(uint16_t(data) << 1 | uint16_t(parity) << 9 | uint16_t(1) << 10);
}

// Clocks one frame out, one step per quarter clock period:
//   0: put the bit on DATA   1: CLK low   2: CLK stays low   3: CLK high
// 'Bus' provides clk_high(), data_high(), set_clk(bool) and set_data(bool).
//
// Runs in an interrupt that must keep working while the flash cache is off, so
// everything is force-inlined into the IRAM handler, and there is no switch
// (the compiler could place its jump table in flash).
struct TxFrame {
  uint16_t bits = 0;
  uint8_t index = 0;
  uint8_t phase = 0;

  template <class Bus>
  __attribute__((always_inline)) constexpr TxResult step(Bus& bus) {
    if (phase == 0) {
      if (index == 11) return TxResult::DONE;
      if (index == 0 && !(bus.clk_high() && bus.data_high())) return TxResult::NOT_IDLE;
      bus.set_data((bits >> index) & 1);
      phase = 1;
    } else if (phase == 1) {
      // CLK was released half a period ago (or was idle). If it reads low now,
      // the host is holding it: stop instead of clocking out the rest unseen.
      if (!bus.clk_high()) {
        bus.set_data(true);
        return TxResult::INHIBITED;
      }
      bus.set_clk(false);  // the host samples DATA on this edge
      phase = 2;
    } else if (phase == 2) {
      phase = 3;
    } else {
      bus.set_clk(true);
      index++;
      phase = 0;
    }
    return TxResult::BUSY;
  }
};

}  // namespace esp32_ps2dev
