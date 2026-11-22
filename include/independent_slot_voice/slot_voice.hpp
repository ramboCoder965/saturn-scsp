#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace independent_scsp {
using Registers = std::array<std::uint16_t, 16>;
struct SlotState {
    Registers regs{};
    std::int64_t phase = 0; // Q14 sample coordinate, independent of FM displacement.
    int direction = 1;
    bool active = false;
    bool counter_escaped = false;
    std::uint8_t lfo_counter = 0;
    std::uint32_t lfo_remaining = 0;
    std::uint32_t lfo_hold = 0;
    std::int32_t sample = 0; // Interpolated PCM before TL/output attenuation.
    std::int32_t attenuated = 0;
};
// Native envelope/driver controls. Defaults reproduce the frozen component.
struct FrameControls {
    std::array<unsigned, 32> envelope{}; // 10-bit attenuation units
    std::array<bool, 32> sound_direct{};
    std::array<unsigned, 32> lfo_gain64{}; // native mod-wheel policy, 0..64
    FrameControls() { lfo_gain64.fill(64); }
};
struct Frame { std::int16_t left = 0, right = 0; };
// Research component: FM/loop escape details remain provisional; envelopes pending.
// RAM outside the supplied span is explicitly zero, not inferred from references.
class SlotVoice {
public:
    std::array<SlotState, 32> slots{};
    std::array<std::int32_t, 64> sound_stack{};
    SlotVoice(std::vector<std::uint8_t> ram, std::uint32_t base);
    void key_on(unsigned slot, const Registers& regs);
    // Explicit measured initialization; no slot/name lookup is performed.
    void initialize_lfo(unsigned slot, std::uint8_t counter,
                        std::uint32_t remaining, std::uint32_t hold = 0);
    void initialize_noise(std::uint32_t state);
    void advance_noise(std::uint64_t ticks);
    std::uint32_t noise_state() const { return noise_state_; }
    Frame step();
    Frame step(const FrameControls& controls);
    static unsigned lfo_period(unsigned frequency);
private:
    std::vector<std::uint8_t> ram_;
    std::uint32_t base_;
    unsigned stack_cursor_ = 0;
    std::array<std::int32_t, 4> stack_delay_{};
    std::array<bool, 4> stack_write_{};
    std::uint32_t noise_state_ = 1;
    int read_sample(const SlotState& slot, std::int64_t coordinate) const;
};
}
