#include "../lib/esp32-ps2dev/src/TxFrame.hpp"
using namespace esp32_ps2dev;

// Open-drain bus with a host that samples DATA on every falling CLK edge and
// can pull CLK low from a given edge on.
struct FakeBus {
  bool clk = true, data = true;
  int edges = 0, inhibit_after = 99;
  uint16_t received = 0;
  constexpr bool clk_high() const { return clk && edges < inhibit_after; }
  constexpr bool data_high() const { return data; }
  constexpr void set_data(bool high) { data = high; }
  constexpr void set_clk(bool high) {
    if (clk && !high) received |= uint16_t(data) << edges++;
    clk = high;
  }
};
struct Outcome { TxResult result; int steps; FakeBus bus; };
constexpr Outcome send(uint8_t value, FakeBus bus = {}) {
  TxFrame frame;
  frame.bits = make_tx_frame(value);
  int steps = 0;
  TxResult result = TxResult::BUSY;
  while (result == TxResult::BUSY && steps < 100) { result = frame.step(bus); steps++; }
  return {result, steps, bus};
}
constexpr bool all_bytes_arrive() {
  for (int v = 0; v < 256; v++) {
    const Outcome o = send(uint8_t(v));
    int ones = 0;
    for (int i = 1; i <= 9; i++) ones += (o.bus.received >> i) & 1;
    if (o.result != TxResult::DONE || o.bus.edges != 11 || o.steps != 45) return false;
    if ((o.bus.received & 1) != 0 || ((o.bus.received >> 1) & 0xFF) != v) return false;  // start, data
    if (ones % 2 != 1 || (o.bus.received >> 10) != 1) return false;                      // parity, stop
    if (!o.bus.clk || !o.bus.data) return false;                                         // released
  }
  return true;
}
constexpr Outcome inhibited = send(0x00, [] { FakeBus b; b.inhibit_after = 4; return b; }());
constexpr Outcome held = send(0x55, [] { FakeBus b; b.inhibit_after = 0; return b; }());
constexpr Outcome request = send(0x55, [] { FakeBus b; b.data = false; return b; }());

static_assert(all_bytes_arrive(), "Every byte arrives with valid framing, lines released");
static_assert(inhibited.result == TxResult::INHIBITED && inhibited.bus.edges == 4 && inhibited.bus.clk && inhibited.bus.data,
              "Host inhibit stops the frame and releases both lines");
static_assert(held.result == TxResult::NOT_IDLE && held.bus.edges == 0 && held.bus.data, "CLK held low: nothing sent");
static_assert(request.result == TxResult::NOT_IDLE && request.bus.edges == 0, "Host request to send: nothing sent");
