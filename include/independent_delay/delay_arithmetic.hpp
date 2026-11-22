#pragma once

#include "delay_parameters.hpp"

namespace delay_research {

// Independently defined semantic inputs. These enum values are an API choice,
// not the still-incomplete MPRO encoding. See docs/STEP-DERIVATION.md.
enum class Addend { zero, temporary, prior_result };

struct ArithmeticInputs {
    std::uint32_t temporary_bits;
    std::uint32_t input_bits;
    std::uint32_t prior_result_bits;
    std::uint16_t coefficient_bits;
    bool multiply_input;
    Addend addend;
};

inline std::int64_t signed_datapath_bits(std::uint32_t bits, unsigned width) {
    if (width != 24 && width != 26) throw std::invalid_argument("unsupported datapath width");
    const std::uint32_t modulus = std::uint32_t{1} << width;
    const auto raw = bits & (modulus - 1);
    return (raw & (modulus >> 1)) ? static_cast<std::int64_t>(raw) - modulus : raw;
}

// Reference-observed candidate: signed 24x13 product, floor reduction by 2^12,
// add the selected signed operand and retain the low 26 result bits.
// The targeted packet supplies 19 actual overflowing cases supporting wrap.
// Hardware widths
// are documented in ST-077 p.11; reduction/order are new measurement evidence.
// No input selection, store/shift, memory, or invocation scheduling is implied.
inline std::uint32_t arithmetic_result(const ArithmeticInputs& inputs) {
    const auto temporary = signed_datapath_bits(inputs.temporary_bits, 24);
    const auto operand = inputs.multiply_input ? signed_datapath_bits(inputs.input_bits, 24) : temporary;
    const auto product = operand * coefficient_value(inputs.coefficient_bits);
    auto reduced = product / 4096;
    if (product < 0 && product % 4096 != 0) --reduced;
    std::int64_t augend;
    switch (inputs.addend) {
    case Addend::zero: augend = 0; break;
    case Addend::temporary: augend = temporary; break;
    case Addend::prior_result: augend = signed_datapath_bits(inputs.prior_result_bits, 26); break;
    default: throw std::invalid_argument("unknown semantic addend");
    }
    const auto result = reduced + augend;
    return static_cast<std::uint32_t>(static_cast<std::uint64_t>(result) & 0x3ffffffu);
}

} // namespace delay_research
