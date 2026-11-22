#include "delay_executor.hpp"

#include <cstdlib>
#include <iostream>
#include <tuple>

using namespace delay_research;

static void require(bool value, const char* message) {
    if (!value) { std::cerr << message << '\n'; std::exit(1); }
}

static bool same(const State& a, const State& b) {
    const auto fields = [](const State& s) {
        return std::tie(s.mixers, s.effects, s.temporary, s.memory_inputs, s.selected_input, s.result,
                        s.fraction, s.y_latch, s.address_latch, s.counter, s.pending_address, s.write_pending,
                        s.write_word, s.read_pending, s.read_value, s.external, s.ring_base_code, s.ring_length_code);
    };
    return fields(a) == fields(b);
}

struct CountSteps : Observer {
    unsigned completed = 0;
    void after_step(unsigned, const State&) override { ++completed; }
};

int main() {
    Parameters program;
    // Entirely new synthetic words: default effect store with zero arithmetic.
    program.program.fill(std::uint64_t{1} << 28);
    std::array<std::uint16_t, 32768> ram{};
    WordMemory memory{0, ram.data(), ram.size()};
    State state;
    state.counter = 1;
    auto result = process_frame(program, state, memory, {});
    require(static_cast<bool>(result) && state.counter == 0, "counter decrement");
    result = process_frame(program, state, memory, {});
    require(static_cast<bool>(result) && state.counter == 32767, "measured counter wrap");

    // Old MEMS input, old read latch store, then newly completed read.
    state = State{};
    state.memory_inputs[0] = 456;
    state.read_value = 123;
    state.read_pending = true;
    state.pending_address = 1;
    ram[1] = 0x6001;
    program.program[0] = std::uint64_t{1} << 37;
    result = process_instruction(program, state, memory, 0);
    require(static_cast<bool>(result), "pending read step");
    require(state.selected_input == 456 && state.memory_inputs[0] == 123 && state.read_value == 1,
            "old/new source ordering");
    require(result.event_count == 1 && !result.events[0].write && result.events[0].address == 1, "read event");

    // A completed write is visible to a newly issued read on the next step.
    state = State{};
    state.write_pending = true; state.write_word = 0x6003; state.pending_address = 1;
    program.addresses[1] = 1;
    program.program[0] = (std::uint64_t{1} << 29) | (std::uint64_t{1} << 2);
    result = process_instruction(program, state, memory, 0);
    require(static_cast<bool>(result) && ram[1] == 0x6003 && state.read_pending, "write then queued read");
    result = process_instruction(program, state, memory, 1);
    require(static_cast<bool>(result) && state.read_value == 3 && !state.read_pending, "read sees earlier write");

    // An error after a tentative write must roll back the entire frame.
    state = State{};
    state.fraction = 1;
    state.write_pending = true; state.write_word = 0x6007; state.pending_address = 1;
    const auto before = state;
    const auto before_ram = ram;
    program.program[0] = (std::uint64_t{1} << 45) | (std::uint64_t{1} << 28);
    CountSteps observer;
    result = process_frame(program, state, memory, {}, &observer);
    require(result.error == Error::unsupported_y_mode && result.failed_step == 1 && observer.completed == 1,
            "late fault after one tentative step");
    require(same(state, before) && ram == before_ram, "failed frame changed state or RAM");

    for (unsigned bit : {1u, 7u, 8u, 15u, 18u, 19u, 20u, 21u, 22u, 23u, 31u, 44u, 63u}) {
        state = State{};
        const auto saved = state;
        program.program[0] = (std::uint64_t{1} << 28) | (std::uint64_t{1} << bit);
        result = process_instruction(program, state, memory, 0);
        require(result.error == Error::unsupported_control && result.unsupported_bits == (std::uint64_t{1} << bit),
                "unknown asserted control not rejected");
        require(same(state, saved) && ram == before_ram, "unsupported control changed state");
    }
    for (unsigned mode : {2u, 3u}) {
        program.program[0] = (static_cast<std::uint64_t>(mode) << 45) | (std::uint64_t{1} << 28);
        require(process_instruction(program, state, memory, 0).error == Error::unsupported_y_mode, "unknown Y mode");
    }
    for (unsigned source : {4u, 31u, 34u, 47u, 48u, 63u}) {
        program.program[0] = (static_cast<std::uint64_t>(source) << 38) | (std::uint64_t{1} << 28);
        require(process_instruction(program, state, memory, 0).error == Error::unsupported_input_selector, "unknown INPUTS source");
    }
    program.program[0] = std::uint64_t{1} << 28;
    state.read_pending = true; state.pending_address = 32768;
    const auto unavailable = state;
    require(process_instruction(program, state, memory, 0).error == Error::unavailable_memory, "unknown memory silently supplied");
    require(same(state, unavailable) && ram == before_ram, "unknown memory changed state");
    state = State{}; state.read_pending = state.write_pending = true;
    require(process_instruction(program, state, memory, 0).error == Error::unsupported_pending_combination, "ambiguous simultaneous completions");
    state = State{}; state.ring_length_code = 1;
    require(process_instruction(program, state, memory, 0).error == Error::unsupported_counter_geometry, "unmeasured counter geometry");
    state = State{}; state.result = 1; program.program[0] = 0;
    require(process_instruction(program, state, memory, 0).error == Error::unsupported_zero_word_state, "unmeasured zero-word work");
    require(decode_memory_word(0) == 4194304 && decode_memory_word(0x6000) == 0 &&
            decode_memory_word(0xffff) == -1 && decode_memory_word(0xe800) == -2048, "codec non-silence/alias examples");
    require(encode_memory_value(-1) == 0xe7ff && encode_memory_value(0) == 0x6000, "codec small signed stores");
    std::cout << "executor transaction, ordering, bounds and rejection checks passed\n";
}
