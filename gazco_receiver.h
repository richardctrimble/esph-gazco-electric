#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace gazco {

struct Frame {
  std::array<uint8_t, 8> bytes{};
  unsigned preamble_periods = 0;
  unsigned bits = 0;

  bool valid() const {
    if (bits != 64) return false;
    uint8_t sum = 0x55;
    for (size_t i = 0; i < 6; ++i) sum += bytes[i];
    return bytes[6] == sum && (bytes[6] ^ bytes[7]) == 0xff;
  }
};

// ESPHome reports positive marks and negative spaces in microseconds.
// Measuring from falling edge to falling edge keeps the period stable
// when a late rising edge shortens the mark and lengthens the space.
inline Frame decode(const std::vector<int32_t> &pulses) {
  Frame frame;
  for (size_t i = 2; i < pulses.size(); ++i) {
    if (pulses[i] <= 0 || pulses[i - 1] >= 0) continue;
    int32_t period = pulses[i] - pulses[i - 1];

    // A brief dropout (~40 us) can split a mark. Real gaps are ~470 us.
    while (i + 2 < pulses.size() && pulses[i + 1] < 0 &&
           pulses[i + 1] > -100 && pulses[i + 2] > 0) {
      period += pulses[i + 2] - pulses[i + 1];
      i += 2;
    }

    // Allow a partial preamble. Either bit can start the unit ID.
    if (frame.bits == 0 && period >= 900 && period <= 1070) {
      ++frame.preamble_periods;
      continue;
    }
    if (frame.preamble_periods < 3) {
      frame.preamble_periods = 0;
      continue;
    }

    // Nominal periods are 750 us for zero and 1140 us for one.
    if (period < 600 || period > 1250 || (period > 880 && period < 1075)) break;
    if (period >= 1075) frame.bytes[frame.bits / 8] |= 0x80 >> (frame.bits % 8);
    if (++frame.bits == 64) break;
  }
  return frame;
}

}  // namespace gazco
