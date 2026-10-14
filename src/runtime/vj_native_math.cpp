/** @file vj_native_math.cpp */
#include "vj/runtime/vj_native_math_impl.hpp"

#include <cmath>
#include <random>

namespace vj::runtime {

namespace {

int& native_random_seeded() {
    static int seeded = 0;
    return seeded;
}
// The engine is a process-wide native runtime service. Automatic seeding uses
// the implementation's non-deterministic random source; math_seed_impl remains
// available when callers explicitly require deterministic sequences.
// NOLINTNEXTLINE(cert-err58-cpp)
std::mt19937& native_random_engine() {
    static std::mt19937 engine(std::random_device{}());
    return engine;
}

}  // namespace

double math_sin_impl(double value) {
    return sin(value);
}

double math_cos_impl(double value) {
    return cos(value);
}

double math_tan_impl(double value) {
    return tan(value);
}

double math_asin_impl(double value) {
    return asin(value);
}

double math_acos_impl(double value) {
    return acos(value);
}

double math_atan_impl(double value) {
    return atan(value);
}

double math_sqrt_impl(double value) {
    return sqrt(value);
}

double math_pow_impl(double base, double exponent) {
    return pow(base, exponent);
}

double math_min_impl(double left, double right) {
    return left < right ? left : right;
}

double math_max_impl(double left, double right) {
    return left > right ? left : right;
}

double math_abs_impl(double value) {
    return fabs(value);
}

int64_t math_abs_int_impl(int64_t value) {
    return value < 0 ? -value : value;
}

double math_floor_impl(double value) {
    return floor(value);
}

double math_ceil_impl(double value) {
    return ceil(value);
}

double math_round_impl(double value) {
    return round(value);
}

double math_ln_impl(double value) {
    return log(value);
}

double math_log10_impl(double value) {
    return log10(value);
}

double math_log2_impl(double value) {
    return log2(value);
}

double math_exp_impl(double value) {
    return exp(value);
}

bool math_seed_impl(int64_t value) {
    native_random_engine().seed(static_cast<unsigned int>(value));
    native_random_seeded() = 1;
    return true;
}

double math_random_impl(void) {
    if (!native_random_seeded()) {
        native_random_engine().seed(std::random_device{}());
        native_random_seeded() = 1;
    }
    return std::generate_canonical<double, 53>(native_random_engine());
}

int64_t math_random_int_impl(int64_t min_value, int64_t max_value) {
    if (!native_random_seeded()) {
        native_random_engine().seed(std::random_device{}());
        native_random_seeded() = 1;
    }
    if (min_value > max_value) {
        int64_t const tmp = min_value;
        min_value = max_value;
        max_value = tmp;
    }
    if (min_value == max_value) {
        return min_value;
    }
    return std::uniform_int_distribution<int64_t>(min_value, max_value)(native_random_engine());
}

}  // namespace vj::runtime
