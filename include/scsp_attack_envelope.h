#pragma once

#include <cstdint>

namespace scsp {

/// Result returned by stepping the SCSP attack envelope generator.
struct AttackStepResult {
    /// Current 10-bit envelope attenuation level in [0, 1023] (0 = max volume).
    uint16_t level;
    /// True while the envelope remains in the attack phase.
    bool attacking;
};

/// Independent implementation of the Sega Saturn SCSP attack-envelope generator,
/// derived from the 54 reference CSV measurements in vectors/.
class AttackEnvelope {
public:
    /// Initial envelope attenuation at key-on for non-instant attack rates.
    static constexpr uint16_t kInitialLevel = 639;

    /// Sample-counter phase at key-on shared by all 54 reference recordings.
    /// The envelope clock advances on even sample offsets (s = 2, 4, 6, ...),
    /// corresponding to env_counter = kDefaultInitialSampleCounter / 2 + (s / 2).
    static constexpr uint32_t kDefaultInitialSampleCounter = 4598;

    AttackEnvelope() = default;

    /// Initialize / key-on the attack envelope.
    ///
    /// @param ar Attack rate in [0, 31]. Values outside are clamped.
    /// @param krs Key-rate scaling in [0, 15]. Values outside are clamped.
    /// @param octave Signed octave offset (typically [-8, 7]).
    /// @param eghold When true, output level is held at 0 during attack while
    ///               the internal attack progression still runs to completion.
    /// @param lpslnk When true, attack ends if and only if in_loop becomes true.
    /// @param initial_sample_counter Global sample-counter phase at key-on.
    void start(int ar,
               int krs,
               int octave,
               bool eghold = false,
               bool lpslnk = false,
               uint32_t initial_sample_counter = kDefaultInitialSampleCounter);

    /// Advance the envelope by sample_count samples.
    ///
    /// @param sample_count Number of samples to advance (>= 0).
    /// @param in_loop Whether the voice is currently at or past loop start (LSA).
    /// @return Current output envelope level and attacking state.
    AttackStepResult step(uint32_t sample_count, bool in_loop = false);

    /// Current output envelope attenuation level in [0, 1023].
    uint16_t level() const { return (eghold_ && attacking_) ? 0 : level_; }

    /// Current internal (pre-EGHOLD) envelope attenuation level in [0, 1023].
    uint16_t internal_level() const { return level_; }

    /// Whether the envelope is still in the attack phase.
    bool is_attacking() const { return attacking_; }

    /// Effective 5/6-bit attack rate computed from (ar, krs, octave).
    int effective_rate() const { return effective_rate_; }

private:
    void step_one(bool in_loop);

    uint16_t level_ = kInitialLevel;
    int effective_rate_ = 0;
    bool attacking_ = false;
    bool eghold_ = false;
    bool lpslnk_ = false;
    uint32_t sample_counter_ = kDefaultInitialSampleCounter;
};

}  // namespace scsp
