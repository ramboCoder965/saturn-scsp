#include "delay_resource.hpp"

#include <cstdlib>
#include <iostream>

static void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(1);
    }
}

int main() {
    std::array<std::uint8_t, 0x540> bytes{};
    // Entirely synthetic fixture; no original bytes embedded in this test.
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        bytes[i] = static_cast<std::uint8_t>((i * 37 + i / 256) & 255);
    }
    const auto resource = delay_research::load_resource(bytes.data(), bytes.size());
    require(resource.name[31] == bytes[31], "name boundary");
    require(resource.header[0] == bytes[32], "header boundary");
    require(resource.coefficients[0] == bytes[64], "coefficient boundary");
    require(resource.addresses[0] == bytes[192], "address boundary");
    require(resource.program[0][0] == bytes[320], "program boundary");
    require(resource.program[127][7] == bytes.back(), "last program byte");
    require(delay_research::serialize_resource(resource) == bytes, "lossless round trip");
    for (auto size : {std::size_t{0}, bytes.size() - 1, bytes.size() + 1}) {
        bool rejected = false;
        try { (void)delay_research::load_resource(bytes.data(), size); }
        catch (const std::invalid_argument&) { rejected = true; }
        require(rejected, "invalid length accepted");
    }
    bool rejected = false;
    try { (void)delay_research::load_resource(nullptr, bytes.size()); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "null input accepted");
    std::cout << "resource checks passed (no execution tests)\n";
}
