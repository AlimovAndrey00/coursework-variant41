#pragma once
// Individual task 41: configurable pseudorandom sequences.
// This module uses the C++17 standard library only.

#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace TaskVariant {

struct Input {
    double lower_bound = 0.0;
    double upper_bound = 0.0;
    int count = 0;
    std::string distribution;
    bool has_seed = false;
    std::uint32_t seed = 0;
    std::string parse_error;
};

struct Output {
    std::vector<double> numbers;
    double mean = 0.0;
    double variance = 0.0; // population variance, divided by N
};

namespace detail {
struct Value {
    enum class Type { Number, String } type = Type::Number;
    double number = 0.0;
    std::string text;
};

// A strict parser for a flat JSON object of numeric and string fields.
// Unknown fields and duplicate field names are deliberately rejected.
class Parser {
    const std::string& data_;
    std::size_t pos_ = 0;
    std::string error_;

    void skip_ws() {
        while (pos_ < data_.size() &&
               (data_[pos_] == ' ' || data_[pos_] == '\t' ||
                data_[pos_] == '\n' || data_[pos_] == '\r')) ++pos_;
    }

    bool fail(const std::string& message) {
        error_ = message;
        return false;
    }

    static int hex_digit(char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    bool unicode_code_unit(std::uint32_t& result) {
        if (data_.size() - pos_ < 4) return fail("invalid unicode escape");
        result = 0;
        for (int i = 0; i < 4; ++i) {
            int d = hex_digit(data_[pos_++]);
            if (d < 0) return fail("invalid unicode escape");
            result = (result << 4) | static_cast<std::uint32_t>(d);
        }
        return true;
    }

    static void append_utf8(std::string& text, std::uint32_t cp) {
        if (cp <= 0x7F) text.push_back(static_cast<char>(cp));
        else if (cp <= 0x7FF) {
            text.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            text.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            text.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            text.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            text.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            text.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            text.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            text.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            text.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    bool parse_string(std::string& out) {
        if (pos_ >= data_.size() || data_[pos_] != '"')
            return fail("expected JSON string");
        ++pos_;
        while (pos_ < data_.size()) {
            unsigned char c = static_cast<unsigned char>(data_[pos_++]);
            if (c == '"') return true;
            if (c < 0x20) return fail("control character in JSON string");
            if (c != '\\') { out.push_back(static_cast<char>(c)); continue; }
            if (pos_ == data_.size()) return fail("incomplete JSON escape");
            char e = data_[pos_++];
            switch (e) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    std::uint32_t cp = 0;
                    if (!unicode_code_unit(cp)) return false;
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        if (data_.size() - pos_ < 6 || data_[pos_] != '\\' || data_[pos_+1] != 'u')
                            return fail("missing low unicode surrogate");
                        pos_ += 2;
                        std::uint32_t lo = 0;
                        if (!unicode_code_unit(lo)) return false;
                        if (lo < 0xDC00 || lo > 0xDFFF) return fail("invalid low unicode surrogate");
                        cp = 0x10000 + (cp - 0xD800) * 1024 + (lo - 0xDC00);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        return fail("unexpected low unicode surrogate");
                    }
                    append_utf8(out, cp);
                    break;
                }
                default: return fail("invalid JSON escape");
            }
        }
        return fail("unterminated JSON string");
    }

    bool parse_number(double& number) {
        const std::size_t start = pos_;
        if (pos_ < data_.size() && data_[pos_] == '-') ++pos_;
        if (pos_ >= data_.size()) return fail("invalid JSON number");
        if (data_[pos_] == '0') ++pos_;
        else if (data_[pos_] >= '1' && data_[pos_] <= '9') {
            while (pos_ < data_.size() && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
        } else return fail("invalid JSON number");
        if (pos_ < data_.size() && data_[pos_] == '.') {
            ++pos_;
            const std::size_t fraction_start = pos_;
            while (pos_ < data_.size() && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
            if (fraction_start == pos_) return fail("invalid JSON fractional part");
        }
        if (pos_ < data_.size() && (data_[pos_] == 'e' || data_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < data_.size() && (data_[pos_] == '+' || data_[pos_] == '-')) ++pos_;
            const std::size_t exp_start = pos_;
            while (pos_ < data_.size() && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
            if (exp_start == pos_) return fail("invalid JSON exponent");
        }
        std::istringstream ss(data_.substr(start, pos_ - start));
        ss.imbue(std::locale::classic());
        ss >> number;
        if (!ss || !ss.eof() || !std::isfinite(number))
            return fail("JSON number is not finite or representable");
        return true;
    }

public:
    explicit Parser(const std::string& data) : data_(data) {}
    const std::string& error() const { return error_; }

    bool object(std::map<std::string, Value>& out) {
        skip_ws();
        if (pos_ == data_.size() || data_[pos_++] != '{') return fail("request body must be a JSON object");
        skip_ws();
        if (pos_ < data_.size() && data_[pos_] == '}') { ++pos_; skip_ws(); return pos_ == data_.size() || fail("trailing data after JSON object"); }
        while (pos_ < data_.size()) {
            std::string key;
            if (!parse_string(key)) return false;
            if (out.count(key) != 0) return fail("duplicate JSON field: " + key);
            skip_ws();
            if (pos_ == data_.size() || data_[pos_++] != ':') return fail("expected ':' after field name");
            skip_ws();
            if (pos_ == data_.size()) return fail("missing JSON field value");
            Value value;
            if (data_[pos_] == '"') {
                value.type = Value::Type::String;
                if (!parse_string(value.text)) return false;
            } else {
                value.type = Value::Type::Number;
                if (!parse_number(value.number)) return false;
            }
            out.emplace(std::move(key), std::move(value));
            skip_ws();
            if (pos_ == data_.size()) return fail("unterminated JSON object");
            if (data_[pos_] == '}') {
                ++pos_; skip_ws();
                return pos_ == data_.size() || fail("trailing data after JSON object");
            }
            if (data_[pos_++] != ',') return fail("expected ',' between JSON fields");
            skip_ws();
        }
        return fail("unterminated JSON object");
    }
};

inline std::string fmt(double number) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << std::fixed << std::setprecision(2) << number;
    return s.str();
}
} // namespace detail

inline Input parse(const std::string& body) {
    Input in;
    std::map<std::string, detail::Value> fields;
    detail::Parser parser(body);
    if (!parser.object(fields)) { in.parse_error = parser.error(); return in; }

    for (const auto& pair : fields) {
        const auto& key = pair.first;
        if (key != "lower_bound" && key != "upper_bound" && key != "count" &&
            key != "distribution" && key != "seed") {
            in.parse_error = "unknown field: " + key;
            return in;
        }
    }
    for (const auto* key : {"lower_bound", "upper_bound", "count", "distribution"}) {
        if (!fields.count(key)) { in.parse_error = std::string("missing field: ") + key; return in; }
    }
    for (const auto* key : {"lower_bound", "upper_bound", "count"}) {
        if (fields.at(key).type != detail::Value::Type::Number) {
            in.parse_error = std::string(key) + " must be a JSON number";
            return in;
        }
    }
    if (fields.at("distribution").type != detail::Value::Type::String) {
        in.parse_error = "distribution must be a JSON string";
        return in;
    }
    in.lower_bound = fields.at("lower_bound").number;
    in.upper_bound = fields.at("upper_bound").number;
    const double n = fields.at("count").number;
    if (n < 1.0 || n > 10000.0 || std::floor(n) != n) {
        in.parse_error = "count must be an integer in [1, 10000]";
        return in;
    }
    in.count = static_cast<int>(n);
    in.distribution = fields.at("distribution").text;
    if (fields.count("seed")) {
        const auto& seed = fields.at("seed");
        if (seed.type != detail::Value::Type::Number ||
            seed.number < 0.0 || seed.number > 4294967295.0 ||
            std::floor(seed.number) != seed.number) {
            in.parse_error = "seed must be an integer in [0, 4294967295]";
            return in;
        }
        in.has_seed = true;
        in.seed = static_cast<std::uint32_t>(seed.number);
    }
    return in;
}

inline std::string validate(const Input& in) {
    if (!in.parse_error.empty()) return in.parse_error;
    if (!std::isfinite(in.lower_bound) || in.lower_bound < -1000000000.0 || in.lower_bound > 1000000000.0)
        return "lower_bound must be in [-1000000000, 1000000000]";
    if (!std::isfinite(in.upper_bound) || in.upper_bound < in.lower_bound || in.upper_bound > 1000000000.0)
        return "upper_bound must be >= lower_bound and <= 1000000000";
    if (in.count < 1 || in.count > 10000)
        return "count must be in [1, 10000]";
    if (in.distribution != "равномерное" && in.distribution != "нормальное" && in.distribution != "экспоненциальное")
        return "distribution must be one of: равномерное, нормальное, экспоненциальное";
    return "";
}

inline Output calculate(const Input& in) {
    // The calling route must validate first. Tests may call this function directly.
    std::mt19937_64 rng;
    if (in.has_seed) rng.seed(in.seed);
    else {
        std::random_device rd;
        std::seed_seq seq{rd(), rd(), rd(), rd(), rd(), rd(), rd(), rd()};
        rng.seed(seq);
    }

    Output out;
    out.numbers.reserve(static_cast<std::size_t>(in.count));
    const double width = in.upper_bound - in.lower_bound;
    double mean = 0.0;
    double m2 = 0.0;
    const bool uniform = in.distribution == "равномерное";
    const bool integer_bounds = uniform &&
        std::floor(in.lower_bound) == in.lower_bound && std::floor(in.upper_bound) == in.upper_bound;
    std::uniform_int_distribution<std::int64_t> integer_dist(
        static_cast<std::int64_t>(in.lower_bound), static_cast<std::int64_t>(in.upper_bound));
    std::uniform_real_distribution<double> real_dist(in.lower_bound, in.upper_bound);
    std::normal_distribution<double> normal_dist((in.lower_bound + in.upper_bound) / 2.0, width / 6.0);
    std::uniform_real_distribution<double> unit(0.0, 1.0);

    for (int i = 0; i < in.count; ++i) {
        double x = in.lower_bound;
        if (width > 0.0) {
            if (uniform) {
                x = integer_bounds ? static_cast<double>(integer_dist(rng)) : real_dist(rng);
            } else if (in.distribution == "нормальное") {
                // Rejection sampling produces a normal distribution truncated to [lower, upper].
                do { x = normal_dist(rng); } while (x < in.lower_bound || x > in.upper_bound);
            } else {
                // Inverse CDF for the exponential distribution truncated to [lower, upper].
                const double lambda = 3.0 / width;
                const double mass = -std::expm1(-3.0);
                x = in.lower_bound - std::log1p(-unit(rng) * mass) / lambda;
                if (x > in.upper_bound) x = in.upper_bound; // possible last-bit rounding
            }
        }
        out.numbers.push_back(x);
        const double delta = x - mean;
        mean += delta / static_cast<double>(i + 1);
        m2 += delta * (x - mean);
    }
    out.mean = mean;
    out.variance = m2 / static_cast<double>(in.count);
    return out;
}

inline std::string to_json(const Output& out) {
    std::ostringstream response;
    response.imbue(std::locale::classic());
    response << std::setprecision(17) << "{\"numbers\":[";
    for (std::size_t i = 0; i < out.numbers.size(); ++i) {
        if (i) response << ',';
        response << out.numbers[i];
    }
    response << "],\"mean\":" << out.mean << ",\"variance\":" << out.variance;
    response << ",\"generated_numbers_text\":\"Сгенерированные числа: ";
    for (std::size_t i = 0; i < out.numbers.size(); ++i) {
        if (i) response << ',';
        // Output is a JSON string; only numeric ASCII characters are added here.
        if (std::floor(out.numbers[i]) == out.numbers[i])
            response << std::fixed << std::setprecision(0) << out.numbers[i];
        else response << detail::fmt(out.numbers[i]);
    }
    response << "\",\"mean_text\":\"Среднее: " << detail::fmt(out.mean)
             << "\",\"variance_text\":\"Дисперсия: " << detail::fmt(out.variance)
             << "\"}";
    return response.str();
}
} // namespace TaskVariant
