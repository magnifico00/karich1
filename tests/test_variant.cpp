#include "../src/modules/individual/variant_tests.hpp"
#include <iostream>

int main() {
    auto results = VariantTests::run();
    std::size_t passed = 0;
    for (const auto& test : results) {
        std::cout << test.id << "  " << (test.ok ? "OK  " : "FAIL") << "  " << test.title << '\n';
        passed += test.ok;
    }
    std::cout << "Итого: " << passed << " / " << results.size() << '\n';
    return passed == results.size() ? 0 : 1;
}
