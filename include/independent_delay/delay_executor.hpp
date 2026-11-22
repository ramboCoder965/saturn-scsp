#pragma once

#include "delay_arithmetic.hpp"

namespace delay_research {

constexpr unsigned sample_rate = 44100;

// Raw bits in an independent state interface, not a serialized-core structure.
struct State {
    std::array<std::uint32_t, 16> mixers{};
    std::array<std::uint16_t, 16> effects{};
    std::array<std::uint32_t, 128> temporary{};
    std::array<std::uint32_t, 32> memory_inputs{};
    std::uint32_t selected_input = 0;
    std::uint32_t result = 0;
    std::uint16_t fraction = 0;
    std::uint32_t y_latch = 0;
    std::uint16_t address_latch = 0;
    std::uint16_t counter = 0;
    std::uint32_t pending_address = 0;
    bool write_pending = false;
    std::uint16_t write_word = 0;
    bool read_pending = false;
    std::uint32_t read_value = 0;
    std::array<std::uint16_t, 2> external{};
    std::uint8_t ring_base_code = 0;
    std::uint8_t ring_length_code = 2;
};

struct FrameInputs {
    std::array<std::uint32_t, 16> mixers{};
    std::array<std::uint16_t, 2> external{};
};

// Explicit word address range. Unknown memory is never filled with zero.
struct WordMemory {
    std::uint32_t first_word;
    std::uint16_t* words;
    std::size_t size;
};

enum class Error {
    none, unsupported_control, unsupported_y_mode, unsupported_input_selector,
    unsupported_counter_geometry, unsupported_zero_word_state,
    unsupported_pending_combination, invalid_state, unavailable_memory, event_capacity
};

struct MemoryEvent {
    bool write;
    unsigned step;
    std::uint32_t address;
    std::uint16_t word;
};

struct Execution {
    Error error = Error::none;
    unsigned failed_step = 0;
    std::uint64_t unsupported_bits = 0;
    std::array<std::uint16_t, 16> effects{};
    std::array<MemoryEvent, 128> events{};
    std::size_t event_count = 0;
    explicit operator bool() const { return error == Error::none; }
};

// Optional read-only observation of a tentative transaction. It never supplies
// operands or alters execution. A failure discards state/RAM but not observations.
struct Observer {
    virtual ~Observer() = default;
    virtual void entry(const State&) {}
    virtual void before_step(unsigned, const State&) {}
    virtual void after_step(unsigned, const State&) {}
};

inline std::int32_t decode_memory_word(std::uint16_t word) {
    const unsigned exponent = (word >> 11) & 15u;
    const auto payload = static_cast<std::int32_t>(word & 2047u);
    if (exponent >= 12) return payload - ((word & 32768u) ? 2048 : 0);
    const auto significand = payload + ((word & 32768u) ? -4096 : 2048);
    return significand * static_cast<std::int32_t>(std::uint32_t{1} << (11-exponent));
}

inline std::int32_t default_store_value(std::uint32_t result_bits) {
    const auto value = signed_datapath_bits(result_bits, 26);
    return static_cast<std::int32_t>(value < -8388608 ? -8388608 : value > 8388607 ? 8388607 : value);
}

inline std::uint16_t encode_memory_value(std::int32_t value) {
    if (value < -8388608 || value > 8388607) throw std::invalid_argument("memory input exceeds signed 24 bits");
    const bool negative = value < 0;
    unsigned exponent = 11;
    if (value >= -2048 && value <= 2047) {
        exponent = 12;
    } else {
        while (value < -4096 || value > 4095) {
            // Portable floor divide: no signed shifts or negative left shifts.
            const auto remainder = value % 2;
            value /= 2;
            if (remainder < 0) --value;
            --exponent;
        }
    }
    return static_cast<std::uint16_t>((negative ? 32768u : 0u) | (exponent << 11) |
                                      (static_cast<std::uint32_t>(value) & 2047u));
}

namespace execution_detail {

constexpr std::uint64_t field_mask(unsigned low, unsigned width) {
    return ((std::uint64_t{1} << width)-1) << low;
}

// Only fields supported by the DELAY development observations. Other controls
// are rejected by set-bit mask, not silently treated as no-ops.
constexpr auto allowed_bits = field_mask(0, 1) | field_mask(2, 5) | field_mask(9, 6) |
    field_mask(16, 2) | field_mask(24, 7) | field_mask(32, 12) | field_mask(45, 18);

inline Error validate_word(std::uint64_t word) {
    if (word & ~allowed_bits) return Error::unsupported_control;
    if (((word >> 45) & 3u) > 1) return Error::unsupported_y_mode;
    const auto input = (word >> 38) & 63u;
    if (input > 3 && input != 32 && input != 33) return Error::unsupported_input_selector;
    if (((word >> 29) & 3u) == 3) return Error::unsupported_pending_combination;
    return Error::none;
}

inline Error validate_state(const Parameters& parameters, const State& state, WordMemory memory) {
    if (state.ring_length_code != 2 || state.counter >= 32768) return Error::unsupported_counter_geometry;
    if (state.ring_base_code > 127 || state.result > 0x3ffffffu) return Error::invalid_state;
    if (!memory.words && memory.size != 0) return Error::invalid_state;
    if (state.read_pending && state.write_pending) return Error::unsupported_pending_combination;
    for (auto value : parameters.coefficients) if (value > 8191) return Error::invalid_state;
    for (auto value : state.temporary) {
        if (value != static_cast<std::uint32_t>(signed_datapath_bits(value, 24))) return Error::invalid_state;
    }
    for (auto value : state.memory_inputs) {
        if (value != static_cast<std::uint32_t>(signed_datapath_bits(value, 24))) return Error::invalid_state;
    }
    if (state.read_value != static_cast<std::uint32_t>(signed_datapath_bits(state.read_value, 24))) return Error::invalid_state;
    return Error::none;
}

struct Transaction {
    WordMemory memory;
    Execution output;
    std::array<MemoryEvent, 128> writes{};
    std::size_t write_count = 0;

    bool known(std::uint32_t address) const {
        return address >= memory.first_word &&
            static_cast<std::uint64_t>(address) - memory.first_word < memory.size;
    }

    std::uint16_t read(std::uint32_t address) const {
        for (auto count = write_count; count > 0; --count) {
            if (writes[count-1].address == address) return writes[count-1].word;
        }
        return memory.words[address - memory.first_word];
    }

    Error event(bool write, unsigned step, std::uint32_t address, std::uint16_t word) {
        if (output.event_count >= output.events.size()) return Error::event_capacity;
        const MemoryEvent event{write, step, address, word};
        output.events[output.event_count++] = event;
        if (write) {
            if (write_count >= writes.size()) return Error::event_capacity;
            writes[write_count++] = event;
        }
        return Error::none;
    }

    void commit() const {
        for (std::size_t i = 0; i < write_count; ++i) {
            memory.words[writes[i].address - memory.first_word] = writes[i].word;
        }
    }
};

inline Error call(const Parameters& parameters, State& state, Transaction& transaction, unsigned step) {
    const auto word = parameters.program[step];
    auto error = validate_word(word);
    if (error != Error::none) return error;
    const unsigned y_mode = (word >> 45) & 3u;
    if (y_mode == 0 && (state.fraction != 0 || state.y_latch != 0)) return Error::unsupported_y_mode;
    if (state.read_pending && state.write_pending) return Error::unsupported_pending_combination;
    if ((state.read_pending || state.write_pending) && !transaction.known(state.pending_address)) {
        return Error::unavailable_memory;
    }
    const auto temp = state.temporary[(((word >> 56) & 127u) + state.counter) % 128];
    const unsigned source = (word >> 38) & 63u;
    const auto selected = source < 32 ? state.memory_inputs[source] :
        static_cast<std::uint32_t>(signed_datapath_bits((state.mixers[source-32] & 0xfffffu) << 4, 24));
    const auto address = static_cast<std::uint32_t>(state.ring_base_code) * 4096u +
        ((parameters.addresses[(word >> 2) & 31u] + state.counter + (word & 1u)) % 32768u);
    // Zero words are admitted only in the observed no-visible-work context.
    // Skipped work in a reference build does not establish a hardware NOP.
    if (word == 0 && (temp != 0 || selected != state.selected_input || state.result != 0 ||
                      address != state.pending_address || state.read_pending || state.write_pending)) {
        return Error::unsupported_zero_word_state;
    }
    const auto stored = default_store_value(state.result);
    const auto coefficient = y_mode == 1 ? parameters.coefficients[(word >> 9) & 63u] : std::uint16_t{0};
    const auto addend = (word >> 17) & 1u ? Addend::zero : (word >> 16) & 1u ? Addend::prior_result : Addend::temporary;
    const auto next_result = arithmetic_result({temp, selected, state.result, coefficient, ((word >> 47) & 1u) != 0, addend});
    // Read all old source values before changing destinations or completing RAM.
    const auto old_read = state.read_value;
    auto completed_read = old_read;
    if (state.read_pending) {
        const auto raw = transaction.read(state.pending_address);
        completed_read = static_cast<std::uint32_t>(decode_memory_word(raw));
        error = transaction.event(false, step, state.pending_address, raw);
    } else if (state.write_pending) {
        error = transaction.event(true, step, state.pending_address, state.write_word);
    }
    if (error != Error::none) return error;
    if ((word >> 55) & 1u) {
        state.temporary[(((word >> 48) & 127u) + state.counter) % 128] = static_cast<std::uint32_t>(stored);
    }
    if ((word >> 37) & 1u) state.memory_inputs[(word >> 32) & 31u] = old_read;
    if ((word >> 28) & 1u) state.effects[(word >> 24) & 15u] =
        static_cast<std::uint16_t>((static_cast<std::uint32_t>(stored) >> 8) & 65535u);
    state.selected_input = selected;
    state.result = next_result;
    state.read_value = completed_read;
    state.pending_address = address;
    state.read_pending = ((word >> 29) & 1u) != 0;
    state.write_pending = ((word >> 30) & 1u) != 0;
    if (state.write_pending) state.write_word = encode_memory_value(stored);
    return Error::none;
}

} // namespace execution_detail

// The caller supplies one complete bus vector per 44.1 kHz frame. Parameter
// bytes, retained state and known RAM are explicit; no recording/case identity
// or reference target is visible here. Failed calls leave state and RAM intact.
inline Execution process_frame(const Parameters& parameters, State& state, WordMemory memory,
                               const FrameInputs& inputs, Observer* observer = nullptr) {
    execution_detail::Transaction transaction{memory, {}, {}, 0};
    auto& output = transaction.output;
    output.error = execution_detail::validate_state(parameters, state, memory);
    if (output.error != Error::none) return output;
    for (unsigned step = 0; step < 128; ++step) {
        output.error = execution_detail::validate_word(parameters.program[step]);
        if (output.error != Error::none) {
            output.failed_step = step;
            output.unsupported_bits = parameters.program[step] & ~execution_detail::allowed_bits;
            return output;
        }
    }
    auto next = state;
    next.mixers = inputs.mixers;
    next.external = inputs.external;
    if (observer) observer->entry(next);
    for (unsigned step = 0; step < 128; ++step) {
        if (observer) observer->before_step(step, next);
        output.error = execution_detail::call(parameters, next, transaction, step);
        if (output.error != Error::none) { output.failed_step = step; return output; }
        if (observer) observer->after_step(step, next);
    }
    next.counter = static_cast<std::uint16_t>((next.counter + 32767u) % 32768u);
    transaction.commit();
    state = next;
    output.effects = state.effects;
    return output;
}

// Direct step interface for controlled probes. No omitted calls or frame-tail
// update execute; step selects a program word and labels completion events only.
inline Execution process_instruction(const Parameters& parameters, State& state, WordMemory memory, unsigned step) {
    execution_detail::Transaction transaction{memory, {}, {}, 0};
    auto& output = transaction.output;
    output.error = step < 128 ? execution_detail::validate_state(parameters, state, memory) : Error::invalid_state;
    if (output.error != Error::none) return output;
    auto next = state;
    output.error = execution_detail::call(parameters, next, transaction, step);
    if (output.error != Error::none) {
        output.failed_step = step;
        output.unsupported_bits = parameters.program[step] & ~execution_detail::allowed_bits;
        return output;
    }
    transaction.commit();
    state = next;
    output.effects = state.effects;
    return output;
}

} // namespace delay_research
