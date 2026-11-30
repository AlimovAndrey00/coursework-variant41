#include "../src/modules/individual/variant_mine.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {
using namespace TaskVariant;
int passed=0, failed=0;
void check(bool value, const std::string& name) {
    if(value) ++passed;
    else { ++failed; std::cerr << "FAIL: " << name << '\n'; }
}
Input input(double low, double high, int n, const std::string& dist, std::uint32_t seed=42) {
    Input result; result.lower_bound=low; result.upper_bound=high;
    result.count=n; result.distribution=dist; result.has_seed=true; result.seed=seed;
    return result;
}
long double delta(long double a,long double b) { return std::fabs(a-b); }
void verify_stats(const Output& o, const Input& in, const std::string& id) {
    check(o.numbers.size() == static_cast<std::size_t>(in.count), id+" count");
    bool values_ok=true;
    long double sum=0;
    for (double x: o.numbers) { 
        values_ok &= std::isfinite(x) && x>=in.lower_bound && x<=in.upper_bound;
        sum += static_cast<long double>(x);
    }
    check(values_ok,id+" bounded, finite");
    const long double independent_mean=sum/o.numbers.size();
    long double squared=0;
    for (double x:o.numbers) {
        const long double d=static_cast<long double>(x)-independent_mean;
        squared+=d*d;
    }
    const long double independent_variance=squared/o.numbers.size();
    check(delta(o.mean,independent_mean) <= 1e-7L*std::max(1.0L,delta(independent_mean,0.0L)),id+" independent mean");
    check(delta(o.variance,independent_variance) <= 1e-7L*std::max(1.0L,independent_variance),id+" independent population variance");
    check(o.variance>=0.0 && std::isfinite(o.variance),id+" variance nonnegative finite");
}
}
int main() {
    using namespace TaskVariant;
    const std::vector<std::string> dists={"равномерное","нормальное","экспоненциальное"};
    for(const auto& d:dists) {
        auto in=input(1,100,10000,d);
        const auto first=calculate(in);
        const auto second=calculate(in);
        verify_stats(first,in,d+" 10000");
        check(first.numbers==second.numbers,d+" identical-seed reproduction");
        check(first.numbers != calculate(input(1,100,10000,d,99)).numbers,d+" different seed changes sequence");
        check(validate(in).empty(), d+" valid input");
        auto singleton=input(-500,500,1,d);
        auto one=calculate(singleton);
        verify_stats(one,singleton,d+" one element");
        check(one.variance==0.0, d+" n=1 variance zero");
        auto same=input(5,5,10000,d);
        auto constant=calculate(same);
        verify_stats(constant,same,d+" equal bounds");
        check(constant.mean==5 && constant.variance==0,d+" equal bounds constant stats");
        auto extremes=input(-1000000000,1000000000,10000,d);
        verify_stats(calculate(extremes),extremes,d+" extreme full interval");
        check(std::isfinite(first.mean),d+" sample mean finite");
        if(d=="равномерное") {
            check(std::all_of(first.numbers.begin(),first.numbers.end(),[](double x){return std::floor(x)==x;}),"uniform integer bounds produce integers");
            check(first.mean>48 && first.mean<53,"uniform large sample mean plausible");
            check(first.variance>730 && first.variance<930,"uniform large sample variance plausible");
        } else if(d=="нормальное") {
            check(first.mean>47 && first.mean<54,"normal large sample mean plausible");
            check(first.variance>180 && first.variance<360,"normal large sample variance plausible");
        } else {
            check(first.mean>22 && first.mean<36,"exponential large sample mean plausible");
            check(first.variance>300 && first.variance<670,"exponential large sample variance plausible");
        }
        auto edge_seed=input(1,7,100,d,std::numeric_limits<std::uint32_t>::max());
        verify_stats(calculate(edge_seed),edge_seed,d+" max seed");
    }
    auto frac=input(0.25,0.75,10000,"равномерное");
    const auto fractional=calculate(frac);
    verify_stats(fractional,frac,"fractional uniform interval");
    check(std::any_of(fractional.numbers.begin(),fractional.numbers.end(),[](double x){return x!=std::floor(x);}),"fractional bounds give real results");
    auto neg=input(-50,-10,10000,"равномерное");
    verify_stats(calculate(neg),neg,"negative uniform integers");
    auto bad=[](const char* json) { return !validate(parse(json)).empty(); };
    auto good=[](const char* json) { return validate(parse(json)).empty(); };
    check(good("{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"\\u0440\\u0430\\u0432\\u043d\\u043e\\u043c\\u0435\\u0440\\u043d\\u043e\\u0435\"}"),"Unicode escapes parse Russian distribution");
    check(good("{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\",\"seed\":4294967295}"),"maximum seed accepted");
    const std::vector<std::pair<std::string,std::string>> malformed={
        {"empty body",""},{"array instead of object","[]"},{"null numeric","{\"lower_bound\":null}"},
        {"nested JSON","{\"lower_bound\":{}}"},{"wrong bool","{\"lower_bound\":1,\"upper_bound\":10,\"count\":true,\"distribution\":\"равномерное\"}"},
        {"negative count","{\"lower_bound\":1,\"upper_bound\":10,\"count\":-1,\"distribution\":\"равномерное\"}"},
        {"oversize count","{\"lower_bound\":1,\"upper_bound\":10,\"count\":10001,\"distribution\":\"равномерное\"}"},
        {"fractional count","{\"lower_bound\":1,\"upper_bound\":10,\"count\":1.1,\"distribution\":\"равномерное\"}"},
        {"leading zero count","{\"lower_bound\":1,\"upper_bound\":10,\"count\":01,\"distribution\":\"равномерное\"}"},
        {"overflow number","{\"lower_bound\":1e9999,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\"}"},
        {"missing distribution","{\"lower_bound\":1,\"upper_bound\":10,\"count\":5}"},
        {"missing count","{\"lower_bound\":1,\"upper_bound\":10,\"distribution\":\"равномерное\"}"},
        {"unknown field","{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\",\"surprise\":5}"},
        {"duplicate field","{\"lower_bound\":1,\"lower_bound\":2,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\"}"},
        {"invalid seed","{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\",\"seed\":4294967296}"},
        {"trailing comma","{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\",}"},
        {"trailing garbage","{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\"}garbage"},
        {"bad surrogate","{\"lower_bound\":1,\"upper_bound\":10,\"count\":5,\"distribution\":\"\\uD800\"}"},
        {"bad lower bound","{\"lower_bound\":-1000000001,\"upper_bound\":10,\"count\":5,\"distribution\":\"равномерное\"}"},
        {"bad upper bound","{\"lower_bound\":0,\"upper_bound\":1000000001,\"count\":5,\"distribution\":\"равномерное\"}"}
    };
    for(const auto& item:malformed)check(bad(item.second.c_str()),"invalid JSON rejected: "+item.first);
    std::cout << "Quality checks: " << passed << " passed, " << failed << " failed\n";
    return failed?1:0;
}
