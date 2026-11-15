#include "scsp_attack_envelope.h"

#include <algorithm>

namespace scsp {

namespace {

int compute_effective_rate(int ar, int krs, int octave) {
    const int clamped_ar = std::clamp(ar, 0, 31);
    if (clamped_ar == 0) {
        return 0;
    }
    const int clamped_krs = std::clamp(krs, 0, 15);
    const int scale = std::clamp(clamped_krs + octave, 0, 15);
    return clamped_ar + scale;
}

// Returns the right-shift amount (1..4) if an attack step occurs at env_counter,
// or 0 if no step occurs on this envelope tick.
int attack_step_shift(int eff_rate, uint32_t env_counter) {
    if (eff_rate <= 0) {
        return 0;
    }
    if (eff_rate >= 25) {
        const int n = (eff_rate >= 30) ? 0 : (30 - eff_rate);
        return 1 + (n >> 1) + ((n & 1) & static_cast<int>(env_counter & 1u));
    }

    // 1 <= eff_rate <= 24: step shift is always 4, gated by env_counter.
    if ((eff_rate & 1) == 0) {
        const int k = (24 - eff_rate) >> 1;
        if (k == 0) {
            return 4;
        }
        const uint32_t mask = (1u << k) - 1u;
        const uint32_t target = 1u << (k - 1);
        return ((env_counter & mask) == target) ? 4 : 0;
    } else {
        const int k = (23 - eff_rate) >> 1;
        const uint32_t mask = (1u << k) - 1u;
        const bool low_zero = (env_counter & mask) == 0;
        const bool quad_nonzero = ((env_counter >> k) & 3u) != 0;
        return (low_zero && quad_nonzero) ? 4 : 0;
    }
}

}  // namespace

void AttackEnvelope::start(int ar,
                           int krs,
                           int octave,
                           bool eghold,
                           bool lpslnk,
                           uint32_t initial_sample_counter) {
    effective_rate_ = compute_effective_rate(ar, krs, octave);
    eghold_ = eghold;
    lpslnk_ = lpslnk;
    sample_counter_ = initial_sample_counter;

    if (effective_rate_ >= 32) {
        level_ = 0;
        attacking_ = false;
    } else {
        level_ = kInitialLevel;
        attacking_ = true;
    }
}

AttackStepResult AttackEnvelope::step(uint32_t sample_count, bool in_loop) {
    for (uint32_t i = 0; i < sample_count; ++i) {
        step_one(in_loop);
    }
    return {level(), attacking_};
}

void AttackEnvelope::step_one(bool in_loop) {
    ++sample_counter_;

    if (attacking_ && (sample_counter_ & 1u) == 0u) {
        const uint32_t env_counter = sample_counter_ >> 1;
        const int shift = attack_step_shift(effective_rate_, env_counter);
        if (shift > 0 && level_ > 0) {
            const uint16_t delta = static_cast<uint16_t>((level_ >> shift) + 1u);
            level_ = (level_ > delta) ? static_cast<uint16_t>(level_ - delta) : 0;
        }
    }

    if (attacking_) {
        if (lpslnk_) {
            if (in_loop) {
                attacking_ = false;
            }
        } else {
            if (level_ == 0) {
                attacking_ = false;
            }
        }
    }
}

}  // namespace scsp
