#pragma once

#include <stdint.h>

namespace vj::runtime {

double math_sin_impl(double value);
double math_cos_impl(double value);
double math_tan_impl(double value);
double math_asin_impl(double value);
double math_acos_impl(double value);
double math_atan_impl(double value);
double math_sqrt_impl(double value);
double math_pow_impl(double base, double exponent);
double math_min_impl(double left, double right);
double math_max_impl(double left, double right);
double math_abs_impl(double value);
int64_t math_abs_int_impl(int64_t value);
double math_floor_impl(double value);
double math_ceil_impl(double value);
double math_round_impl(double value);
double math_ln_impl(double value);
double math_log10_impl(double value);
double math_log2_impl(double value);
double math_exp_impl(double value);
bool math_seed_impl(int64_t value);
double math_random_impl(void);
int64_t math_random_int_impl(int64_t min_value, int64_t max_value);

}  // namespace vj::runtime
