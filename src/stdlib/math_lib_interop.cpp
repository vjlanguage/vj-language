#include "vj/math_lib_impl.hpp"

double vj_math_pi(void) { return vj::stdlib::vj_math_pi_impl(); }
double vj_math_e(void) { return vj::stdlib::vj_math_e_impl(); }
double vj_math_tau(void) { return vj::stdlib::vj_math_tau_impl(); }
double vj_math_inf(void) { return vj::stdlib::vj_math_inf_impl(); }
double vj_math_nan(void) { return vj::stdlib::vj_math_nan_impl(); }

#define VJ_MATH_INTEROP(name) \
    VjValue name(VjVM* vm, VjValue* args, int arg_count) { \
        return vj::stdlib::name##_impl(vm, args, arg_count); \
    }
VJ_MATH_INTEROP(vj_math_abs)
VJ_MATH_INTEROP(vj_math_min)
VJ_MATH_INTEROP(vj_math_max)
VJ_MATH_INTEROP(vj_math_floor)
VJ_MATH_INTEROP(vj_math_ceil)
VJ_MATH_INTEROP(vj_math_round)
VJ_MATH_INTEROP(vj_math_trunc)
VJ_MATH_INTEROP(vj_math_pow)
VJ_MATH_INTEROP(vj_math_sqrt)
VJ_MATH_INTEROP(vj_math_cbrt)
VJ_MATH_INTEROP(vj_math_exp)
VJ_MATH_INTEROP(vj_math_log)
VJ_MATH_INTEROP(vj_math_log10)
VJ_MATH_INTEROP(vj_math_log2)
VJ_MATH_INTEROP(vj_math_sin)
VJ_MATH_INTEROP(vj_math_cos)
VJ_MATH_INTEROP(vj_math_tan)
VJ_MATH_INTEROP(vj_math_asin)
VJ_MATH_INTEROP(vj_math_acos)
VJ_MATH_INTEROP(vj_math_atan)
VJ_MATH_INTEROP(vj_math_atan2)
VJ_MATH_INTEROP(vj_math_sinh)
VJ_MATH_INTEROP(vj_math_cosh)
VJ_MATH_INTEROP(vj_math_tanh)
VJ_MATH_INTEROP(vj_math_random)
VJ_MATH_INTEROP(vj_math_randomInt)
VJ_MATH_INTEROP(vj_math_seed)
VJ_MATH_INTEROP(vj_math_clamp)
VJ_MATH_INTEROP(vj_math_sign)
VJ_MATH_INTEROP(vj_math_isNaN)
VJ_MATH_INTEROP(vj_math_isInf)
VJ_MATH_INTEROP(vj_math_isFinite)
#undef VJ_MATH_INTEROP
