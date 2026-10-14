/**
 * @file math_lib.cpp
 * @brief Math functions implementation
 */

#include "vj/math_lib.hpp"
#include "vj/value.hpp"
#include "vj/math_lib_impl.hpp"

#include <algorithm>
#include <math.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <random>

#define vj_math_pi vj_math_pi_impl
#define vj_math_e vj_math_e_impl
#define vj_math_tau vj_math_tau_impl
#define vj_math_inf vj_math_inf_impl
#define vj_math_nan vj_math_nan_impl
#define vj_math_abs vj_math_abs_impl
#define vj_math_min vj_math_min_impl
#define vj_math_max vj_math_max_impl
#define vj_math_floor vj_math_floor_impl
#define vj_math_ceil vj_math_ceil_impl
#define vj_math_round vj_math_round_impl
#define vj_math_trunc vj_math_trunc_impl
#define vj_math_pow vj_math_pow_impl
#define vj_math_sqrt vj_math_sqrt_impl
#define vj_math_cbrt vj_math_cbrt_impl
#define vj_math_exp vj_math_exp_impl
#define vj_math_log vj_math_log_impl
#define vj_math_log10 vj_math_log10_impl
#define vj_math_log2 vj_math_log2_impl
#define vj_math_sin vj_math_sin_impl
#define vj_math_cos vj_math_cos_impl
#define vj_math_tan vj_math_tan_impl
#define vj_math_asin vj_math_asin_impl
#define vj_math_acos vj_math_acos_impl
#define vj_math_atan vj_math_atan_impl
#define vj_math_atan2 vj_math_atan2_impl
#define vj_math_sinh vj_math_sinh_impl
#define vj_math_cosh vj_math_cosh_impl
#define vj_math_tanh vj_math_tanh_impl
#define vj_math_random vj_math_random_impl
#define vj_math_randomInt vj_math_randomInt_impl
#define vj_math_seed vj_math_seed_impl
#define vj_math_clamp vj_math_clamp_impl
#define vj_math_sign vj_math_sign_impl
#define vj_math_isNaN vj_math_isNaN_impl
#define vj_math_isInf vj_math_isInf_impl
#define vj_math_isFinite vj_math_isFinite_impl

namespace vj::stdlib {


// ============================================================================
// Math Constants
// ============================================================================

static double vj_math_number_or(VjValue value, double fallback) {
    if (vj_is_number(value)) {
        return vj_as_number(value);
    }
    if (vj_is_int(value)) {
        return static_cast<double>(vj_as_int(value));
    }
    return fallback;
}

double vj_math_pi(void) { return 3.14159265358979323846; }
double vj_math_e(void) { return 2.71828182845904523536; }
double vj_math_tau(void) { return 6.28318530717958647692; }
double vj_math_inf(void) { return std::numeric_limits<double>::infinity(); }
double vj_math_nan(void) { return std::numeric_limits<double>::quiet_NaN(); }

// ============================================================================
// Basic Math Functions
// ============================================================================

VjValue vj_math_abs(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);

    VjValue const val = args[0];

    if (vj_is_int(val)) {
        int64_t const x = vj_as_int(val);
        return vj_int_value(x < 0 ? -x : x);
    }
    if (vj_is_number(val)) {
        return vj_number_value(fabs(vj_as_number(val)));
    }

    return vj_number_value(0.0);
}

VjValue vj_math_min(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_null_value();
    
    double min_val = vj_math_number_or(args[0], std::numeric_limits<double>::infinity());
    
    for (int i = 1; i < arg_count; i++) {
        double const val = vj_math_number_or(args[i], std::numeric_limits<double>::infinity());
        min_val = std::min(val, min_val);
    }
    
    return vj_number_value(min_val);
}

VjValue vj_math_max(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_null_value();
    
    double max_val = vj_math_number_or(args[0], -std::numeric_limits<double>::infinity());
    
    for (int i = 1; i < arg_count; i++) {
        double const val = vj_math_number_or(args[i], -std::numeric_limits<double>::infinity());
        max_val = std::max(val, max_val);
    }
    
    return vj_number_value(max_val);
}

VjValue vj_math_floor(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(floor(x));
}

VjValue vj_math_ceil(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(ceil(x));
}

VjValue vj_math_round(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(round(x));
}

VjValue vj_math_trunc(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(trunc(x));
}

// ============================================================================
// Power and Root Functions
// ============================================================================

VjValue vj_math_pow(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2) return vj_number_value(0.0);

    double const base = vj_math_number_or(args[0], 0.0);
    double const exp = vj_math_number_or(args[1], 0.0);

    return vj_number_value(pow(base, exp));
}

VjValue vj_math_sqrt(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(sqrt(x));
}

VjValue vj_math_cbrt(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(0.0);

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(cbrt(x));
}

VjValue vj_math_exp(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(1.0);

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(exp(x));
}

VjValue vj_math_log(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(std::numeric_limits<double>::quiet_NaN());

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(log(x));
}

VjValue vj_math_log10(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(std::numeric_limits<double>::quiet_NaN());

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(log10(x));
}

VjValue vj_math_log2(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_number_value(std::numeric_limits<double>::quiet_NaN());

    double const x = vj_math_number_or(args[0], 0.0);

    return vj_number_value(log2(x));
}

// ============================================================================
// Trigonometric Functions
// ============================================================================

VjValue vj_math_sin(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(0.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(sin(x));
}

VjValue vj_math_cos(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(1.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(cos(x));
}

VjValue vj_math_tan(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(0.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(tan(x));
}

VjValue vj_math_asin(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(0.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(asin(x));
}

VjValue vj_math_acos(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(0.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(acos(x));
}

VjValue vj_math_atan(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(0.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(atan(x));
}

VjValue vj_math_atan2(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 2) return vj_number_value(0.0);
    double const y = vj_math_number_or(args[0], 0.0);
    double const x = vj_math_number_or(args[1], 0.0);
    return vj_number_value(atan2(y, x));
}

// ============================================================================
// Hyperbolic Functions
// ============================================================================

VjValue vj_math_sinh(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(0.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(sinh(x));
}

VjValue vj_math_cosh(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(1.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(cosh(x));
}

VjValue vj_math_tanh(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    if (arg_count < 1) return vj_number_value(0.0);
    double const x = vj_math_number_or(args[0], 0.0);
    return vj_number_value(tanh(x));
}

// ============================================================================
// Random Functions
// ============================================================================

static int g_random_seeded = 0;
static std::mt19937 g_random_engine; // NOLINT(cert-err58-cpp,cert-msc32-c,cert-msc51-cpp): non-cryptographic PRNG state.

VjValue vj_math_random(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
    if (!g_random_seeded) {
        g_random_engine.seed(static_cast<unsigned int>(time(nullptr))); // NOLINT(cert-msc32-c,cert-msc51-cpp): non-cryptographic API.
        g_random_seeded = 1;
    }
    
    return vj_value_double(std::generate_canonical<double, 53>(g_random_engine));
}

VjValue vj_math_randomInt(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (!g_random_seeded) {
        g_random_engine.seed(static_cast<unsigned int>(time(nullptr))); // NOLINT(cert-msc32-c,cert-msc51-cpp): non-cryptographic API.
        g_random_seeded = 1;
    }
    
    if (arg_count < 2) {
        return vj_value_int(std::uniform_int_distribution<int>(0, RAND_MAX)(g_random_engine));
    }
    
    int64_t min = vj_is_int(args[0]) ? vj_as_int(args[0]) : 0;
    int64_t max = vj_is_int(args[1]) ? vj_as_int(args[1]) : 0;
    
    if (min > max) {
        int64_t const tmp = min;
        min = max;
        max = tmp;
    }
    
    if (min == max) return vj_int_value(min);
    
    return vj_value_int(std::uniform_int_distribution<int64_t>(min, max)(g_random_engine));
}

VjValue vj_math_seed(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;

    unsigned int const seed = (arg_count >= 1 && vj_is_int(args[0]))
                                  ? (unsigned int)vj_as_int(args[0])
                                  : (unsigned int)time(nullptr);

    g_random_engine.seed(seed);
    g_random_seeded = 1;
    
    return vj_bool_value(true);
}

// ============================================================================
// Utility Functions
// ============================================================================

VjValue vj_math_clamp(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 3) return vj_null_value();

    double const x = vj_math_number_or(args[0], 0.0);
    double const min = vj_math_number_or(args[1], 0.0);
    double const max = vj_math_number_or(args[2], 0.0);

    if (x < min) return vj_number_value(min);
    if (x > max) return vj_number_value(max);
    return vj_number_value(x);
}

VjValue vj_math_sign(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_int_value(0);

    double const x = vj_math_number_or(args[0], 0.0);

    if (x > 0) return vj_int_value(1);
    if (x < 0) return vj_int_value(-1);
    return vj_int_value(0);
}

VjValue vj_math_isNaN(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_bool_value(false);
    
    if (!vj_is_number(args[0])) return vj_bool_value(false);
    
    return vj_bool_value(isnan(vj_as_number(args[0])));
}

VjValue vj_math_isInf(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_bool_value(false);
    
    if (!vj_is_number(args[0])) return vj_bool_value(false);
    
    return vj_bool_value(isinf(vj_as_number(args[0])));
}

VjValue vj_math_isFinite(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) return vj_bool_value(false);
    
    if (!vj_is_number(args[0])) return vj_bool_value(true);
    
    return vj_bool_value(isfinite(vj_as_number(args[0])));
}

} // namespace vj::stdlib

#undef vj_math_pi
#undef vj_math_e
#undef vj_math_tau
#undef vj_math_inf
#undef vj_math_nan
#undef vj_math_abs
#undef vj_math_min
#undef vj_math_max
#undef vj_math_floor
#undef vj_math_ceil
#undef vj_math_round
#undef vj_math_trunc
#undef vj_math_pow
#undef vj_math_sqrt
#undef vj_math_cbrt
#undef vj_math_exp
#undef vj_math_log
#undef vj_math_log10
#undef vj_math_log2
#undef vj_math_sin
#undef vj_math_cos
#undef vj_math_tan
#undef vj_math_asin
#undef vj_math_acos
#undef vj_math_atan
#undef vj_math_atan2
#undef vj_math_sinh
#undef vj_math_cosh
#undef vj_math_tanh
#undef vj_math_random
#undef vj_math_randomInt
#undef vj_math_seed
#undef vj_math_clamp
#undef vj_math_sign
#undef vj_math_isNaN
#undef vj_math_isInf
#undef vj_math_isFinite
