#pragma once

#include "delay_resource.hpp"

namespace delay_research {

// ST-077-R2-052594, printed p.31, fig.4.5: COEF occupies word bits 15..3.
// This validates the documented representation; it does not predict what
// physical hardware does when software writes nonzero padding bits.
inline std::uint16_t coefficient_bits(std::uint16_t register_word) {
    if ((register_word & 7u) != 0) {
        throw std::invalid_argument("coefficient register padding is nonzero");
    }
    return static_cast<std::uint16_t>(register_word >> 3);
}

// ST-228-R1-030596, printed pp.11-12: 13-bit two's complement coefficient.
inline std::int32_t coefficient_value(std::uint16_t bits) {
    if (bits > 0x1fffu) {
        throw std::invalid_argument("coefficient exceeds 13 bits");
    }
    const auto value = static_cast<std::int32_t>(bits);
    return bits < 0x1000u ? value : value - 8192;
}

struct Parameters {
    // Numeric MPRO storage words only; instruction fields are not decoded.
    std::array<std::uint64_t, 128> program{};
    std::array<std::uint16_t, 64> coefficients{}; // right-aligned 13 raw bits
    std::array<std::uint16_t, 32> addresses{}; // 16 raw bits, word offsets
    // No meaning is assigned to the rest of the resource address region.
    std::array<std::uint8_t, 64> remaining_address_bytes{};
};

inline std::uint16_t big_endian_word(const std::uint8_t* bytes) {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(bytes[0]) << 8) | bytes[1]);
}

// Resource-to-register correspondence is measured, not a vendor file-format
// guarantee. Register meanings are from ST-077 pp.31-33,107. See MANUAL-DERIVATION.md.
inline Parameters interpret_parameters(const Resource& resource) {
    Parameters result;
    for (std::size_t i = 0; i < result.program.size(); ++i) {
        for (auto byte : resource.program[i]) {
            result.program[i] = (result.program[i] << 8) | byte;
        }
    }
    for (std::size_t i = 0; i < result.coefficients.size(); ++i) {
        result.coefficients[i] = coefficient_bits(
            big_endian_word(resource.coefficients.data() + 2 * i));
    }
    for (std::size_t i = 0; i < result.addresses.size(); ++i) {
        result.addresses[i] = big_endian_word(resource.addresses.data() + 2 * i);
    }
    for (std::size_t i = 0; i < result.remaining_address_bytes.size(); ++i) {
        result.remaining_address_bytes[i] = resource.addresses[64 + i];
    }
    return result;
}

// ST-077 p.103: base in 4K-word units; length code 0..3 selects 8K..64K words.
// These are geometry facts, not a formula for a DSP transaction address.
struct RingGeometry {
    std::uint32_t base_byte_address;
    std::uint32_t length_words;
};

inline RingGeometry ring_geometry(std::uint8_t base_code, std::uint8_t length_code) {
    if (base_code > 127 || length_code > 3) {
        throw std::invalid_argument("invalid documented ring setting");
    }
    return {static_cast<std::uint32_t>(base_code) * 8192u,
            8192u << length_code};
}

// ST-077 p.107 and ST-228 p.25: decrement the TEMP pointer once per sample.
// The choice of stored pointer origin is explicit; reference counter mapping
// and the exact within-sample update boundary remain unestablished.
inline std::uint8_t temp_index(std::uint8_t origin, std::uint8_t relative_index) {
    if (origin > 127 || relative_index > 127) {
        throw std::invalid_argument("TEMP index exceeds 7 bits");
    }
    return static_cast<std::uint8_t>((origin + relative_index) % 128);
}

inline std::uint8_t next_temp_origin(std::uint8_t origin) {
    if (origin > 127) throw std::invalid_argument("TEMP origin exceeds 7 bits");
    return static_cast<std::uint8_t>((origin + 127u) % 128u);
}

} // namespace delay_research
