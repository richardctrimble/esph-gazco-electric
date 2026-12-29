#include "../gazco_receiver.h"
#include <cassert>

static std::vector<int32_t> waveform(const std::array<uint8_t, 8> &bytes) {
  std::vector<int32_t> pulses;
  for (int i = 0; i < 10; ++i) pulses.insert(pulses.end(), {480, -470});
  for (uint8_t byte : bytes)
    for (int bit = 7; bit >= 0; --bit)
      pulses.insert(pulses.end(), {byte & (1 << bit) ? 670 : 280, -470});
  pulses.back() = -10000;
  return pulses;
}

int main() {
  // Exercise both values of the leading ID bit using synthetic packets.
  for (uint8_t first : {0x0f, 0xaf}) {
    std::array<uint8_t, 8> bytes{first, 0xd0, 0x53, 0x1a, 0x10, 0, 0, 0};
    bytes[6] = (first + 0xd0 + 0x53 + 0x1a + 0x10 + 0x55) & 255;
    bytes[7] = ~bytes[6];
    auto pulses = waveform(bytes);
    auto clean = gazco::decode(pulses);
    assert(clean.valid() && clean.bytes == bytes);

    // Delay a rising edge, then split a long mark with a 40 us dropout.
    pulses[19] -= 130;
    pulses[20] -= 130;
    pulses[28] = 350;
    pulses.insert(pulses.begin() + 29, {-40, 280});
    auto noisy = gazco::decode(pulses);
    assert(noisy.valid() && noisy.bytes == bytes);

    pulses.resize(pulses.size() - 2);
    assert(!gazco::decode(pulses).valid());
    auto no_sync = waveform(bytes);
    no_sync.erase(no_sync.begin(), no_sync.begin() + 20);
    assert(!gazco::decode(no_sync).valid());

    for (size_t i = 0; i < 64; ++i) {
      auto corrupt = bytes;
      corrupt[i / 8] ^= 0x80 >> (i % 8);
      assert(!gazco::decode(waveform(corrupt)).valid());
    }
  }
}
