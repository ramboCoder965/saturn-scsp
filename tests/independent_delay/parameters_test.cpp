#include "delay_parameters.hpp"

#include <cstdlib>
#include <iostream>

static void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

template<class Function>
static void must_reject(Function function) {
    bool rejected = false;
    try { function(); } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "unsupported representation accepted");
}

int main() {
    using namespace delay_research;
    require(coefficient_value(coefficient_bits(0x7ff8)) == 4095, "positive extreme");
    require(coefficient_value(coefficient_bits(0x8000)) == -4096, "negative extreme");
    require(coefficient_value(coefficient_bits(0xfff8)) == -1, "minus one");
    // Exhaust every signed coefficient and all seven unsupported padding values.
    for (std::int32_t value = -4096; value <= 4095; ++value) {
        const auto encoded = static_cast<std::uint16_t>((value < 0 ? value + 8192 : value) * 8);
        require(coefficient_value(coefficient_bits(encoded)) == value, "coefficient round trip");
        for (unsigned padding = 1; padding <= 7; ++padding) {
            must_reject([&] { (void)coefficient_bits(static_cast<std::uint16_t>(encoded | padding)); });
        }
    }
    must_reject([] { (void)coefficient_value(0x2000); });
    Resource fixture;
    fixture.program[0] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef};
    fixture.coefficients[0] = 0xff;
    fixture.coefficients[1] = 0xf8;
    fixture.addresses[0] = 0x81;
    fixture.addresses[1] = 0x23;
    fixture.addresses[127] = 0xa5;
    const auto parameters = interpret_parameters(fixture);
    require(parameters.program[0] == 0x0123456789abcdefULL, "MPRO byte order");
    require(parameters.coefficients[0] == 0x1fff, "coefficient projection");
    require(parameters.addresses[0] == 0x8123, "MADRS byte order");
    require(parameters.remaining_address_bytes[63] == 0xa5, "uninterpreted bytes retained");
    std::uint32_t length = 8192;
    for (std::uint8_t code = 0; code < 4; ++code) {
        require(ring_geometry(0, code).length_words == length, "ring length");
        length *= 2;
    }
    require(ring_geometry(42, 2).base_byte_address == 0x54000, "ring base units");
    must_reject([] { (void)ring_geometry(128, 0); });
    must_reject([] { (void)ring_geometry(0, 4); });
    // A value written at relative slot n must appear at n+1 next sample,
    // regardless of origin, including both kinds of circular wrap.
    for (unsigned origin = 0; origin < 128; ++origin) {
        for (unsigned offset = 0; offset < 128; ++offset) {
            const auto next = next_temp_origin(static_cast<std::uint8_t>(origin));
            require(temp_index(next, static_cast<std::uint8_t>((offset + 1) % 128)) ==
                    temp_index(static_cast<std::uint8_t>(origin), static_cast<std::uint8_t>(offset)),
                    "TEMP one-sample rotation");
        }
    }
    must_reject([] { (void)temp_index(128, 0); });
    must_reject([] { (void)temp_index(0, 128); });
    must_reject([] { (void)next_temp_origin(128); });
    std::cout << "parameter and geometry checks passed (no DSP execution)\n";
}
