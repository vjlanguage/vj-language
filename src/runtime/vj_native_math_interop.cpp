/** @file vj_native_math_interop.cpp */
#include "vj/runtime/vj_native_math_impl.hpp"

extern "C" {
double vj_math_sin(double value) {
    return vj::runtime::math_sin_impl(value);
}

double vj_math_cos(double value) {
    return vj::runtime::math_cos_impl(value);
}

double vj_math_tan(double value) {
    return vj::runtime::math_tan_impl(value);
}

double vj_math_asin(double value) {
    return vj::runtime::math_asin_impl(value);
}

double vj_math_acos(double value) {
    return vj::runtime::math_acos_impl(value);
}

double vj_math_atan(double value) {
    return vj::runtime::math_atan_impl(value);
}

double vj_math_sqrt(double value) {
    return vj::runtime::math_sqrt_impl(value);
}

double vj_math_pow(double base, double exponent) {
    return vj::runtime::math_pow_impl(base, exponent);
}

double vj_math_min(double left, double right) {
    return vj::runtime::math_min_impl(left, right);
}

double vj_math_max(double left, double right) {
    return vj::runtime::math_max_impl(left, right);
}

double vj_math_abs(double value) {
    return vj::runtime::math_abs_impl(value);
}

int64_t vj_math_abs_int(int64_t value) {
    return vj::runtime::math_abs_int_impl(value);
}

double vj_math_floor(double value) {
    return vj::runtime::math_floor_impl(value);
}

double vj_math_ceil(double value) {
    return vj::runtime::math_ceil_impl(value);
}

double vj_math_round(double value) {
    return vj::runtime::math_round_impl(value);
}

double vj_math_ln(double value) {
    return vj::runtime::math_ln_impl(value);
}

double vj_math_log10(double value) {
    return vj::runtime::math_log10_impl(value);
}

double vj_math_log2(double value) {
    return vj::runtime::math_log2_impl(value);
}

double vj_math_exp(double value) {
    return vj::runtime::math_exp_impl(value);
}

bool vj_math_seed(int64_t value) {
    return vj::runtime::math_seed_impl(value);
}

double vj_math_random(void) {
    return vj::runtime::math_random_impl();
}

int64_t vj_math_random_int(int64_t min_value, int64_t max_value) {
    return vj::runtime::math_random_int_impl(min_value, max_value);
}
}
