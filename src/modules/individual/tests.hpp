#pragma once
#include "variant_mine.hpp"
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace TaskVariantTests {
using Case = std::pair<std::string, bool>;

inline TaskVariant::Input example(const std::string& kind = "равномерное") {
    auto in = TaskVariant::parse("{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"" + kind + "\",\"seed\":42}");
    return in;
}

inline bool approx(double a, double b, double eps = 1e-10) {
    return std::fabs(a - b) <= eps;
}

inline bool in_bounds(const TaskVariant::Output& out, double low, double high) {
    for (double value : out.numbers) {
        if (!std::isfinite(value) || value < low || value > high) return false;
    }
    return true;
}

inline std::vector<Case> run_all() {
    using namespace TaskVariant;
    std::vector<Case> tests;
    auto add = [&](const std::string& name, bool pass) { tests.emplace_back(name, pass); };
    auto good = [&](const std::string& json) { return validate(parse(json)).empty(); };
    auto bad = [&](const std::string& json) { return !validate(parse(json)).empty(); };

    const auto uniform = example();
    const auto normal = example("нормальное");
    const auto exponential = example("экспоненциальное");
    add("Parse uniform parameters", validate(uniform).empty());
    add("Parse normal parameters", validate(normal).empty());
    add("Parse exponential parameters", validate(exponential).empty());
    auto check_distribution = [&](Input in) {
        in.count = 500;
        auto o = calculate(in);
        return o.numbers.size() == 500 && in_bounds(o, in.lower_bound, in.upper_bound)
               && std::isfinite(o.mean) && std::isfinite(o.variance) && o.variance >= 0.0;
    };
    add("Uniform generation within bounds", check_distribution(uniform));
    add("Normal generation within bounds", check_distribution(normal));
    add("Exponential generation within bounds", check_distribution(exponential));
    Input same = uniform; same.lower_bound = 2; same.upper_bound = 2;
    auto constant = calculate(same);
    add("Equal bounds produce constants", in_bounds(constant, 2, 2) && approx(constant.mean,2) && approx(constant.variance,0));
    Input one = normal; one.count = 1;
    add("Count minimum 1", calculate(one).numbers.size() == 1);
    Input many = exponential; many.count = 10000;
    auto big = calculate(many);
    add("Count maximum 10000", big.numbers.size() == 10000 && in_bounds(big,1,10));
    add("Minimum lower bound", good("{\"lower_bound\":-1000000000,\"upper_bound\":-999999999,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Maximum upper bound", good("{\"lower_bound\":999999999,\"upper_bound\":1000000000,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Reject lower below -1e9", bad("{\"lower_bound\":-1000000001,\"upper_bound\":0,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Reject upper above 1e9", bad("{\"lower_bound\":0,\"upper_bound\":1000000001,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Reject reversed bounds", bad("{\"lower_bound\":10,\"upper_bound\":1,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Reject count 0", bad("{\"lower_bound\":1,\"upper_bound\":10,\"count\":0,\"distribution\":\"равномерное\"}"));
    add("Reject count 10001", bad("{\"lower_bound\":1,\"upper_bound\":10,\"count\":10001,\"distribution\":\"равномерное\"}"));
    add("Reject fractional count", bad("{\"lower_bound\":1,\"upper_bound\":10,\"count\":1.5,\"distribution\":\"равномерное\"}"));
    add("Reject unknown distribution", bad("{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"gamma\"}"));
    add("Reject missing count", bad("{\"lower_bound\":1,\"upper_bound\":10,\"distribution\":\"равномерное\"}"));
    add("Reject wrong numeric type", bad("{\"lower_bound\":\"1\",\"upper_bound\":10,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Reject malformed JSON", bad("{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\",}"));
    add("Seed reproduces results", calculate(uniform).numbers == calculate(uniform).numbers);
    Output known; known.numbers = {3,7,2,9,1};
    double mu = 0, m2 = 0;
    for (std::size_t i = 0; i < known.numbers.size(); ++i) {
        const double delta = known.numbers[i] - mu;
        mu += delta / static_cast<double>(i+1);
        m2 += delta * (known.numbers[i] - mu);
    }
    add("Manual mean: 4.4", approx(mu,4.4));
    add("Manual population variance: 9.44", approx(m2 / static_cast<double>(known.numbers.size()),9.44));
    add("Serialize valid JSON fields", to_json(calculate(uniform)).find("\"variance\":") != std::string::npos);
    add("Reject duplicated fields", bad("{\"lower_bound\":1,\"lower_bound\":2,\"upper_bound\":10,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Reject boolean instead of count", bad("{\"lower_bound\":1,\"upper_bound\":10,\"count\":true,\"distribution\":\"равномерное\"}"));
    add("Reject non-finite numeric input", bad("{\"lower_bound\":1e9999,\"upper_bound\":10,\"count\":1,\"distribution\":\"равномерное\"}"));
    add("Reject illegal seed", bad("{\"lower_bound\":1,\"upper_bound\":10,\"count\":1,\"distribution\":\"равномерное\",\"seed\":-1}"));
    return tests;
}
} // namespace TaskVariantTests
