// Consumer check for the saturn_scsp library: includes every public header the way a game does (through the
// saturn_scsp::scsp target and the documented include paths) and runs each component once, so a broken include
// path, target wiring or link dependency fails here rather than in a game build. Behaviour is covered by the
// component tests; this only checks that the three components are usable together.
#include <scsp_attack_envelope.h>
#include <independent_slot_voice/slot_voice.hpp>
#include <independent_delay/delay_executor.hpp>

#include <cstdlib>
#include <iostream>
#include <vector>

// Fails the test with a message.
static void require(bool ok, const char *what) {
    if (!ok) {
        std::cerr << "consumer check failed: " << what << '\n';
        std::exit(1);
    }
}

int main() {
    // Attack envelope: an instant attack (effective rate >= 32) reaches level 0 on its first step.
    scsp::AttackEnvelope envelope;
    envelope.start(31, 15, 7);
    envelope.step(1);
    require(envelope.level() <= scsp::AttackEnvelope::kInitialLevel, "attack envelope steps");

    // Slot voice: with no slot keyed on, a frame is silent.
    independent_scsp::SlotVoice voice(std::vector<std::uint8_t>(1024, 0), 0);
    const auto frame = voice.step();
    require(frame.left == 0 && frame.right == 0, "idle slot voice is silent");

    // DELAY executor: an all-default program over a zeroed state and ring runs one frame without error.
    delay_research::Parameters program;
    program.program.fill(std::uint64_t{1} << 28);
    std::array<std::uint16_t, 32768> ram{};
    delay_research::WordMemory memory{0, ram.data(), ram.size()};
    delay_research::State state;
    require(static_cast<bool>(delay_research::process_frame(program, state, memory, {})), "DELAY frame runs");

    std::cout << "saturn_scsp consumer check: all three components usable\n";
    return 0;
}
