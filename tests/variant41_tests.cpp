#include "../src/modules/individual/tests.hpp"
#include <iostream>

int main() {
    const auto cases = TaskVariantTests::run_all();
    unsigned failed = 0;
    for (const auto& test : cases) {
        std::cout << (test.second ? "PASS " : "FAIL ") << test.first << '\n';
        if (!test.second) ++failed;
    }
    std::cout << (cases.size() - failed) << '/' << cases.size() << " passed\n";
    return failed ? 1 : 0;
}
