#include "delay_arithmetic.hpp"

#include <cstdlib>
#include <iostream>

static void require(bool value) {
    if (!value) { std::cerr << "arithmetic boundary check failed\n"; std::exit(1); }
}

int main() {
    using namespace delay_research;
    require(arithmetic_result({0, 16, 0, 4095, true, Addend::zero}) == 15);
    require(arithmetic_result({0, 0xfffffff0, 0, 4095, true, Addend::zero}) == 0x3fffff0);
    require(arithmetic_result({1, 999, 0, 0x1000, false, Addend::zero}) == 0x3ffffff);
    require(arithmetic_result({0x800000, 0, 0, 0x1000, false, Addend::zero}) == 0x800000);
    require(arithmetic_result({0, 16, 0x1fffff0, 4095, true, Addend::prior_result}) == 0x1ffffff);
    require(arithmetic_result({7, 0, 0, 0, false, Addend::temporary}) == 7);
    require(arithmetic_result({0xffffff, 0, 0, 0, false, Addend::temporary}) == 0x3ffffff);
    bool rejected = false;
    try { (void)arithmetic_result({0, 0, 0, 8192, false, Addend::zero}); }
    catch (const std::invalid_argument&) { rejected = true; }
    require(rejected);
    for (const auto operands : {ArithmeticInputs{0, 16, 0x1ffffff, 4095, true, Addend::prior_result},
                                ArithmeticInputs{0, 16, 0x2000000, 0x1000, true, Addend::prior_result}}) {
        const auto result = arithmetic_result(operands);
        require(result == (operands.prior_result_bits == 0x1ffffff ? 0x200000e : 0x1fffff0));
    }
    std::cout << "arithmetic boundary checks passed (no frame executor)\n";
}
