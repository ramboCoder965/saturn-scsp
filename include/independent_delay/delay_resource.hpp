#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace delay_research {

// Raw resource regions, with no instruction or numeric interpretation.
struct Resource {
    std::array<std::uint8_t, 32> name{};
    std::array<std::uint8_t, 32> header{};
    std::array<std::uint8_t, 128> coefficients{};
    std::array<std::uint8_t, 128> addresses{};
    std::array<std::array<std::uint8_t, 8>, 128> program{};
};

inline Resource load_resource(const std::uint8_t* bytes, std::size_t size) {
    if (bytes == nullptr || size != 0x540) {
        throw std::invalid_argument("resource requires exactly 0x540 bytes");
    }
    Resource result;
    std::size_t position = 0;
    const auto copy = [&](auto& region) {
        for (auto& byte : region) byte = bytes[position++];
    };
    copy(result.name);
    copy(result.header);
    copy(result.coefficients);
    copy(result.addresses);
    for (auto& instruction : result.program) copy(instruction);
    return result;
}

inline std::array<std::uint8_t, 0x540> serialize_resource(const Resource& resource) {
    std::array<std::uint8_t, 0x540> result{};
    std::size_t position = 0;
    const auto copy = [&](const auto& region) {
        for (auto byte : region) result[position++] = byte;
    };
    copy(resource.name);
    copy(resource.header);
    copy(resource.coefficients);
    copy(resource.addresses);
    for (const auto& instruction : resource.program) copy(instruction);
    return result;
}

} // namespace delay_research
