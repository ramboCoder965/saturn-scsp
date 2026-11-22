#include "slot_voice.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace independent_scsp {
namespace {
// Defined floor division on negative values, independent of signed right shift.
std::int64_t shr(std::int64_t x, unsigned bits) {
    const auto d = std::int64_t{1} << bits;
    return x >= 0 ? x / d : -((-x + d - 1) / d);
}
std::int64_t signed_word(std::int64_t value) {
    const auto word = std::uint16_t(value);
    return word & 32768 ? std::int64_t(word) - 65536 : word;
}
int attenuation(int sample, unsigned v) {
    v = std::min(v, 1023u);
    return int(shr(std::int64_t(sample) * ((v & 63) ^ 127), (v >> 6) + 7));
}
int amplitude_wave(unsigned counter, unsigned waveform, unsigned noise) {
    switch (waveform) {
    case 0: return int(counter >> 1);
    case 1: return counter & 128 ? 127 : 0;
    case 2: return counter & 128 ? int(255 - counter) : int(counter);
    default: return int(noise & 127);
    }
}
int pitch_wave(unsigned counter, unsigned waveform, unsigned noise) {
    switch (waveform) {
    case 0: return counter < 128 ? int(counter & ~1u) : int(counter & ~1u) - 256;
    case 1: return counter < 128 ? 126 : -128;
    case 2: {
        int value = int(counter & 63);
        if (counter & 64) value = 63 - value;
        if (counter & 128) value = -value - 1;
        return value * 2;
    }
    default: return (noise < 64 ? int(noise) : int(noise) - 128) * 2;
    }
}
std::int16_t mix_sample(std::int64_t value) {
    return std::int16_t(std::clamp(shr(value * 27 + 16, 5),
                                  std::int64_t{-32768}, std::int64_t{32767}));
}
}
SlotVoice::SlotVoice(std::vector<std::uint8_t> ram, std::uint32_t base)
    : ram_(std::move(ram)), base_(base) {
    if (base > 0x100000 || ram_.size() > 0x100000 - base)
        throw std::invalid_argument("RAM span exceeds 20-bit address space");
    for (auto& s : slots) s.lfo_remaining = lfo_period(0);
}
unsigned SlotVoice::lfo_period(unsigned f) {
    f &= 31;
    return ((8 - (f & 3)) << (7 - (f >> 2))) - 4;
}
void SlotVoice::key_on(unsigned id, const Registers& regs) {
    if (id >= slots.size()) throw std::out_of_range("slot");
    auto& s = slots[id];
    s.regs = regs; s.phase = 0; s.direction = 1; s.active = true; s.counter_escaped = false;
    // Key-on does not reset LFO state. LFORE explicitly requests a reset.
    if (regs[9] & 0x8000) { s.lfo_counter = 0; s.lfo_remaining = 0; }
    if (s.lfo_remaining == 0) s.lfo_remaining = lfo_period(regs[9] >> 10);
    if (((regs[0] >> 5) & 3) == 2 && regs[2] == 0) {
        s.phase = std::int64_t(regs[3]) * 16384;
        s.direction = -1;
    }
}
void SlotVoice::initialize_lfo(unsigned id, std::uint8_t counter,
                               std::uint32_t remaining, std::uint32_t hold) {
    auto& s = slots.at(id);
    s.lfo_counter = counter; s.lfo_remaining = remaining; s.lfo_hold = hold;
}
void SlotVoice::initialize_noise(std::uint32_t state) {
    if (state > 131071) throw std::invalid_argument("noise state exceeds 17 bits");
    noise_state_ = state;
}
void SlotVoice::advance_noise(std::uint64_t ticks) {
    auto transition = [](std::uint32_t state) {
        return (state >> 1) | (((state ^ (state >> 5)) & 1) << 16);
    };
    std::array<std::uint32_t, 17> matrix{};
    for (unsigned i = 0; i < 17; ++i) matrix[i] = transition(1u << i);
    auto apply = [](const std::array<std::uint32_t, 17>& m, std::uint32_t state) {
        std::uint32_t result = 0;
        for (unsigned i = 0; i < 17; ++i) if (state & (1u << i)) result ^= m[i];
        return result;
    };
    while (ticks) {
        if (ticks & 1) noise_state_ = apply(matrix, noise_state_);
        std::array<std::uint32_t, 17> squared{};
        for (unsigned i = 0; i < 17; ++i) squared[i] = apply(matrix, matrix[i]);
        matrix = squared; ticks >>= 1;
    }
}
int SlotVoice::read_sample(const SlotState& s, std::int64_t a) const {
    const bool pcm8 = s.regs[0] & 16;
    const auto sa = ((s.regs[0] & 15u) << 16) | s.regs[1];
    const auto address = (std::int64_t(sa) + a * (pcm8 ? 1 : 2)) & 0xfffff;
    auto byte = [&](std::int64_t at) -> unsigned {
        at &= 0xfffff;
        return at >= base_ && std::uint64_t(at - base_) < ram_.size()
            ? ram_[std::size_t(at - base_)] : 0;
    };
    int v = pcm8 ? int(byte(address)) : int((byte(address) << 8) | byte(address + 1));
    if (pcm8) return (v >= 128 ? v - 256 : v) * 256;
    return v >= 32768 ? v - 65536 : v;
}
Frame SlotVoice::step() { return step(FrameControls{}); }
Frame SlotVoice::step(const FrameControls& controls) {
    std::int64_t left = 0, right = 0;
    for (unsigned id = 0; id < slots.size(); ++id) {
        auto& s = slots[id]; const auto& r = s.regs;
        const unsigned noise = noise_state_ & 127;
        // Pitch consumes the shared shift register one slot-clock earlier than
        // amplitude. The inverse transition avoids a separate per-slot RNG.
        const unsigned pitch_noise = (((noise_state_ << 1) & 131071)
            | (((noise_state_ >> 16) ^ (noise_state_ >> 4)) & 1)) & 127;
        noise_state_ = (noise_state_ >> 1) | (((noise_state_ ^ (noise_state_ >> 5)) & 1) << 16);
        // Measurements show two 32-entry banks and four outputs awaiting write.
        // Reads in this slot precede the oldest pending write. At distance four,
        // the colliding read sees the old bank value; the following slot sees
        // the committed value. Apply the same order for active/inactive slots.
        auto enqueue_stack = [&](int value) {
            if (stack_write_[3]) sound_stack[(stack_cursor_ + 60) & 63] = stack_delay_[3];
            for (unsigned i = 3; i > 0; --i) {
                stack_delay_[i] = stack_delay_[i - 1];
                stack_write_[i] = stack_write_[i - 1];
            }
            stack_delay_[0] = value;
            stack_write_[0] = !(r[6] & 512);
            stack_cursor_ = (stack_cursor_ + 1) & 63;
        };
        auto advance_lfo = [&] {
            if (s.lfo_hold) --s.lfo_hold;
            else if (s.lfo_remaining > 1) --s.lfo_remaining;
            else { ++s.lfo_counter; s.lfo_remaining = lfo_period(r[9] >> 10); }
        };
        const auto pitch_counter = s.lfo_counter;
        advance_lfo();
        if (!s.active) {
            s.sample = s.attenuated = 0;
            enqueue_stack(0);
            continue;
        }
        const unsigned mdl = r[7] >> 12;
        std::int64_t modulation = 0; // Signed 16-bit Q5 sample displacement.
        // The archived MDL-4 case and an independently re-recorded high-constant
        // nonperiodic control both produce the unmodulated carrier. The
        // reference's effective depth range begins at 5 (1..3 remain unmeasured).
        if (mdl >= 5) {
            auto sum = std::int64_t(sound_stack[(stack_cursor_ + ((r[7] >> 6) & 63)) & 63])
                     + sound_stack[(stack_cursor_ + (r[7] & 63)) & 63];
            // Quantize before interpolation. Nonperiodic constant-source data
            // rules out wrapping a Q7 word, which aliases the old period-512 RAM.
            modulation = signed_word(shr(sum * (std::int64_t{1} << mdl), 11));
        }
        // The modulation fraction is quantized before computing the two taps.
        // Their addresses differ when the combined phase carries; using a
        // single raw difference and extrapolating leaves the 1-LSB FM residual.
        const auto read_phase = s.phase - (s.direction < 0 ? 1 : 0);
        const auto origin = shr(read_phase, 14);
        const unsigned phase_fraction = unsigned(read_phase & 16383);
        const unsigned fm_fraction = (unsigned(modulation) & 31u) * 4;
        const unsigned fraction = 2 * (phase_fraction >> 8) + fm_fraction;
        // The tap additions stay in signed 16-bit Q5, including their carries.
        // Extending the displacement before adding the fractions is observably
        // different near +32767, even though the modulation word itself agrees.
        const auto lower_word = signed_word(modulation + (phase_fraction >> 9));
        const auto a = origin + shr(lower_word, 5);
        // The reference's upper tap consumes the next physical slot's residual
        // phase. An inactive neighbor retains its explicit pre-key-on state;
        // neighbor zero has already advanced when slot 31 runs. This measured
        // state/timing dependency replaces every proposed per-slot threshold.
        const auto& neighbor = slots[(id + 1) & 31];
        const auto neighbor_phase = neighbor.direction < 0 ? -neighbor.phase : neighbor.phase;
        const unsigned upper_fraction = unsigned(neighbor_phase & 16383);
        const auto upper_word = signed_word(modulation + (upper_fraction >> 9));
        const auto b = origin + shr(upper_word, 5) + 1;
        const unsigned f = (fraction & 127) >> 1;
        const int x = read_sample(s, a), next = read_sample(s, b);
        s.sample = x + int(shr(std::int64_t(next - x) * f, 6));
        unsigned alfo = 0;
        const unsigned depth = r[9] & 7;
        if (depth) alfo = unsigned(amplitude_wave(s.lfo_counter, (r[9] >> 3) & 3, noise) * 2) >> (7 - depth);
        alfo = alfo * std::min(controls.lfo_gain64[id], 64u) / 64u;
        const unsigned v = std::min(1023u, 4 * (r[6] & 255u) + alfo + std::min(controls.envelope[id], 1023u));
        s.attenuated = controls.sound_direct[id] ? s.sample : attenuation(s.sample, v);
        enqueue_stack(s.attenuated);
        unsigned disdl = r[11] >> 13, pan = (r[11] >> 8) & 31;
        if (disdl) {
            const unsigned direct = v + (7 - disdl) * 64;
            left += attenuation(s.sample, direct + ((pan & 16) ? 0 : (pan & 15) * 64));
            right += attenuation(s.sample, direct + ((pan & 16) ? (pan & 15) * 64 : 0));
        }
        int octave = (r[8] >> 11) & 15;
        if (octave & 8) octave -= 16;
        std::int64_t mantissa = 1024 + (r[8] & 1023);
        const unsigned pitch_depth = (r[9] >> 5) & 7;
        if (pitch_depth) {
            // The frame trace distinguishes the counter before this tick's
            // clock from the updated counter consumed by amplitude modulation.
            const auto raw_modulation = shr(pitch_wave(pitch_counter, (r[9] >> 8) & 3, pitch_noise), 7 - pitch_depth);
            const auto modulation = shr(raw_modulation * std::min(controls.lfo_gain64[id], 64u), 6);
            // Waveform inversions at several pitches distinguish a separate
            // modulation product from multiplication by a combined gain:
            // discard four mantissa bits before the signed Q6 product.
            mantissa += shr(shr(mantissa, 4) * modulation, 6);
        }
        std::int64_t increment = mantissa * 16;
        increment = octave >= 0 ? increment * (std::int64_t{1} << octave) : shr(increment, -octave);
        // CurrentAddr is an observed 16-bit integer counter, separate from the
        // positive fractional accumulator. In reverse its integer coordinate is
        // ceil(phase), not floor(phase). A small negative fraction can still have
        // integer address zero and reach the loop check; integer underflow wraps
        // to 65535 first and can skip that check.
        s.phase += s.direction * increment;
        const auto integer_address = s.direction < 0 ? -shr(-s.phase, 14) : shr(s.phase, 14);
        if (integer_address < 0 || integer_address > 65535) {
            s.phase += (std::int64_t(std::uint16_t(integer_address)) - integer_address) * 16384;
            if (s.direction < 0) s.counter_escaped = true;
        }
        const auto lsa = std::int64_t(r[2]) * 16384, lea = std::int64_t(r[3]) * 16384;
        switch ((r[0] >> 5) & 3) {
        case 0: if (s.phase >= lea) s.active = false; break;
        case 1: if (s.phase >= lea) s.phase -= lea - lsa; break;
        case 2:
            if (s.direction > 0 && s.phase >= lsa) {
                s.phase = lea - (s.phase - lsa); s.direction = -1;
            } else if (s.direction < 0 && s.phase <= lsa) s.phase = lea - (lsa - s.phase);
            break;
        case 3:
            if (s.direction > 0 && s.phase >= lea) {
                s.phase = lea - (s.phase - lea); s.direction = -1;
            } else if (s.direction < 0 && s.phase <= lsa) {
                s.phase = lsa + (lsa - s.phase); s.direction = 1;
            }
            break;
        }
    }
    return {mix_sample(left), mix_sample(right)};
}
}
