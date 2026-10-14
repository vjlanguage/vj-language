/**
 * @file math_lib.h
 * @brief Math functions for VJ standard library
 * @author VJ Language Team
 * @version 1.0.0
 * @since 1.0.0
 * 
 * This module provides comprehensive mathematical functions for the VJ
 * programming language, including basic arithmetic, trigonometry,
 * logarithms, random number generation, and utility functions.
 * 
 * @category Math
 */

#ifndef VJ_MATH_LIB_HPP
#define VJ_MATH_LIB_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// Constants
// ============================================================================

/// Get the value of pi (π ≈ 3.14159265358979323846).
/// 
/// @returns The mathematical constant pi
/// @example
/// let circumference = 2 * math.PI * radius;
/// 
/// @since 1.0.0
double vj_math_pi(void);

/// Get the value of Euler's number (e ≈ 2.71828182845904523536).
/// 
/// @returns The mathematical constant e
/// @example
/// let growth = math.E ** time;
/// 
/// @since 1.0.0
double vj_math_e(void);

/// Get the value of tau (τ = 2π ≈ 6.28318530717958647692).
/// 
/// @returns The mathematical constant tau
/// @example
/// let fullRotation = math.TAU;  // One complete rotation in radians
/// 
/// @since 1.0.0
double vj_math_tau(void);

/// Get positive infinity.
/// 
/// @returns Positive infinity (∞)
/// @example
/// let maxVal = math.INF;
/// 
/// @since 1.0.0
double vj_math_inf(void);

/// Get Not-a-Number value.
/// 
/// @returns NaN value
/// @example
/// if math.isNaN(result) {
///     print("Invalid calculation");
/// }
/// 
/// @since 1.0.0
double vj_math_nan(void);

// ============================================================================
// Basic Math Functions
// ============================================================================

/// Compute the absolute value of a number.
/// 
/// @param x The input number
/// @returns The absolute (non-negative) value
/// 
/// @example
/// let dist = math.abs(-5);    // Returns 5
/// let same = math.abs(3.14);  // Returns 3.14
/// 
/// @since 1.0.0
VjValue vj_math_abs(VjVM* vm, VjValue* args, int arg_count);

/// Find the minimum value among the arguments.
/// 
/// @param a First value
/// @param b Second value
/// @param ... Additional values (optional)
/// @returns The smallest value
/// 
/// @example
/// let smallest = math.min(5, 3, 8, 1);  // Returns 1
/// let lower = math.min(a, b);           // Returns the smaller of a and b
/// 
/// @see vj_math_max
/// @since 1.0.0
VjValue vj_math_min(VjVM* vm, VjValue* args, int arg_count);

/// Find the maximum value among the arguments.
/// 
/// @param a First value
/// @param b Second value
/// @param ... Additional values (optional)
/// @returns The largest value
/// 
/// @example
/// let largest = math.max(5, 3, 8, 1);  // Returns 8
/// let higher = math.max(a, b);         // Returns the larger of a and b
/// 
/// @see vj_math_min
/// @since 1.0.0
VjValue vj_math_max(VjVM* vm, VjValue* args, int arg_count);

/// Round a number down to the nearest integer.
/// 
/// @param x The input number
/// @returns The largest integer less than or equal to x
/// 
/// @example
/// let f1 = math.floor(3.7);   // Returns 3
/// let f2 = math.floor(-3.7);  // Returns -4
/// 
/// @see vj_math_ceil
/// @see vj_math_round
/// @since 1.0.0
VjValue vj_math_floor(VjVM* vm, VjValue* args, int arg_count);

/// Round a number up to the nearest integer.
/// 
/// @param x The input number
/// @returns The smallest integer greater than or equal to x
/// 
/// @example
/// let c1 = math.ceil(3.2);   // Returns 4
/// let c2 = math.ceil(-3.2);  // Returns -3
/// 
/// @see vj_math_floor
/// @see vj_math_round
/// @since 1.0.0
VjValue vj_math_ceil(VjVM* vm, VjValue* args, int arg_count);

/// Round a number to the nearest integer.
/// 
/// @param x The input number
/// @returns The nearest integer (ties round away from zero)
/// 
/// @example
/// let r1 = math.round(3.4);   // Returns 3
/// let r2 = math.round(3.5);   // Returns 4
/// let r3 = math.round(-3.5);  // Returns -4
/// 
/// @see vj_math_floor
/// @see vj_math_ceil
/// @since 1.0.0
VjValue vj_math_round(VjVM* vm, VjValue* args, int arg_count);

/// Truncate a number to its integer part (towards zero).
/// 
/// @param x The input number
/// @returns The integer part of x
/// 
/// @example
/// let t1 = math.trunc(3.7);   // Returns 3
/// let t2 = math.trunc(-3.7);  // Returns -3
/// 
/// @see vj_math_floor
/// @since 1.0.0
VjValue vj_math_trunc(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Power and Root Functions
// ============================================================================

/// Compute base raised to the power of exponent.
/// 
/// @param base The base number
/// @param exp The exponent
/// @returns base^exp
/// 
/// @example
/// let square = math.pow(5, 2);    // Returns 25
/// let cube = math.pow(2, 3);      // Returns 8
/// let half = math.pow(16, 0.5);   // Returns 4 (square root)
/// 
/// @see vj_math_sqrt
/// @since 1.0.0
VjValue vj_math_pow(VjVM* vm, VjValue* args, int arg_count);

/// Compute the square root of a number.
/// 
/// @param x The input number (must be non-negative)
/// @returns The square root of x
/// 
/// @example
/// let root = math.sqrt(16);   // Returns 4
/// let diag = math.sqrt(a*a + b*b);  // Pythagorean theorem
/// 
/// @throws DomainError if x is negative
/// @see vj_math_cbrt
/// @since 1.0.0
VjValue vj_math_sqrt(VjVM* vm, VjValue* args, int arg_count);

/// Compute the cube root of a number.
/// 
/// @param x The input number
/// @returns The cube root of x
/// 
/// @example
/// let root = math.cbrt(27);   // Returns 3
/// let neg = math.cbrt(-8);    // Returns -2
/// 
/// @see vj_math_sqrt
/// @since 1.0.0
VjValue vj_math_cbrt(VjVM* vm, VjValue* args, int arg_count);

/// Compute e raised to the power of x.
/// 
/// @param x The exponent
/// @returns e^x
/// 
/// @example
/// let e = math.exp(1);        // Returns 2.71828...
/// let growth = math.exp(rate * time);
/// 
/// @see vj_math_log
/// @since 1.0.0
VjValue vj_math_exp(VjVM* vm, VjValue* args, int arg_count);

/// Compute the natural logarithm (base e) of a number.
/// 
/// @param x The input number (must be positive)
/// @returns ln(x)
/// 
/// @example
/// let ln_e = math.log(math.E);  // Returns 1
/// let ln_10 = math.log(10);     // Returns 2.302...
/// 
/// @throws DomainError if x is not positive
/// @see vj_math_exp
/// @see vj_math_log10
/// @since 1.0.0
VjValue vj_math_log(VjVM* vm, VjValue* args, int arg_count);

/// Compute the base-10 logarithm of a number.
/// 
/// @param x The input number (must be positive)
/// @returns log₁₀(x)
/// 
/// @example
/// let log_100 = math.log10(100);   // Returns 2
/// let log_1000 = math.log10(1000); // Returns 3
/// 
/// @throws DomainError if x is not positive
/// @see vj_math_log
/// @see vj_math_log2
/// @since 1.0.0
VjValue vj_math_log10(VjVM* vm, VjValue* args, int arg_count);

/// Compute the base-2 logarithm of a number.
/// 
/// @param x The input number (must be positive)
/// @returns log₂(x)
/// 
/// @example
/// let bits = math.log2(256);   // Returns 8
/// let log_1024 = math.log2(1024); // Returns 10
/// 
/// @throws DomainError if x is not positive
/// @see vj_math_log
/// @see vj_math_log10
/// @since 1.0.0
VjValue vj_math_log2(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Trigonometric Functions
// ============================================================================

/// Compute the sine of an angle in radians.
/// 
/// @param x The angle in radians
/// @returns sin(x)
/// 
/// @example
/// let halfPi = math.PI / 2;
/// let result = math.sin(halfPi);  // Returns 1
/// 
/// @see vj_math_cos
/// @see vj_math_tan
/// @since 1.0.0
VjValue vj_math_sin(VjVM* vm, VjValue* args, int arg_count);

/// Compute the cosine of an angle in radians.
/// 
/// @param x The angle in radians
/// @returns cos(x)
/// 
/// @example
/// let result = math.cos(0);       // Returns 1
/// let half = math.cos(math.PI);   // Returns -1
/// 
/// @see vj_math_sin
/// @see vj_math_tan
/// @since 1.0.0
VjValue vj_math_cos(VjVM* vm, VjValue* args, int arg_count);

/// Compute the tangent of an angle in radians.
/// 
/// @param x The angle in radians
/// @returns tan(x)
/// 
/// @example
/// let result = math.tan(math.PI / 4);  // Returns 1
/// 
/// @see vj_math_sin
/// @see vj_math_cos
/// @since 1.0.0
VjValue vj_math_tan(VjVM* vm, VjValue* args, int arg_count);

/// Compute the arc sine (inverse sine) of a number.
/// 
/// @param x The input value (must be in [-1, 1])
/// @returns The angle in radians
/// 
/// @example
/// let angle = math.asin(1);  // Returns π/2
/// 
/// @throws DomainError if x is outside [-1, 1]
/// @see vj_math_sin
/// @since 1.0.0
VjValue vj_math_asin(VjVM* vm, VjValue* args, int arg_count);

/// Compute the arc cosine (inverse cosine) of a number.
/// 
/// @param x The input value (must be in [-1, 1])
/// @returns The angle in radians
/// 
/// @example
/// let angle = math.acos(0);  // Returns π/2
/// 
/// @throws DomainError if x is outside [-1, 1]
/// @see vj_math_cos
/// @since 1.0.0
VjValue vj_math_acos(VjVM* vm, VjValue* args, int arg_count);

/// Compute the arc tangent (inverse tangent) of a number.
/// 
/// @param x The input value
/// @returns The angle in radians (range: -π/2 to π/2)
/// 
/// @example
/// let angle = math.atan(1);  // Returns π/4
/// 
/// @see vj_math_tan
/// @see vj_math_atan2
/// @since 1.0.0
VjValue vj_math_atan(VjVM* vm, VjValue* args, int arg_count);

/// Compute the two-argument arc tangent.
/// 
/// Returns the angle between the positive x-axis and the point (x, y),
/// in the range (-π, π].
/// 
/// @param y The y coordinate
/// @param x The x coordinate
/// @returns The angle in radians
/// 
/// @example
/// let angle = math.atan2(1, 1);   // Returns π/4 (45 degrees)
/// let angle2 = math.atan2(-1, 1); // Returns -π/4
/// 
/// @see vj_math_atan
/// @since 1.0.0
VjValue vj_math_atan2(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Hyperbolic Functions
// ============================================================================

/// Compute the hyperbolic sine of a number.
/// 
/// @param x The input value
/// @returns sinh(x) = (e^x - e^(-x)) / 2
/// 
/// @example
/// let result = math.sinh(0);  // Returns 0
/// 
/// @see vj_math_cosh
/// @since 1.0.0
VjValue vj_math_sinh(VjVM* vm, VjValue* args, int arg_count);

/// Compute the hyperbolic cosine of a number.
/// 
/// @param x The input value
/// @returns cosh(x) = (e^x + e^(-x)) / 2
/// 
/// @example
/// let result = math.cosh(0);  // Returns 1
/// 
/// @see vj_math_sinh
/// @since 1.0.0
VjValue vj_math_cosh(VjVM* vm, VjValue* args, int arg_count);

/// Compute the hyperbolic tangent of a number.
/// 
/// @param x The input value
/// @returns tanh(x) = sinh(x) / cosh(x)
/// 
/// @example
/// let result = math.tanh(0);  // Returns 0
/// // Useful for neural network activation functions
/// let activation = math.tanh(weighted_sum);
/// 
/// @see vj_math_sinh
/// @see vj_math_cosh
/// @since 1.0.0
VjValue vj_math_tanh(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Random Functions
// ============================================================================

/// Generate a random floating-point number in [0, 1).
/// 
/// @returns A random float between 0 (inclusive) and 1 (exclusive)
/// 
/// @example
/// let r = math.random();  // e.g., 0.7342...
/// let percent = math.random() * 100;
/// 
/// @see vj_math_randomInt
/// @see vj_math_seed
/// @since 1.0.0
VjValue vj_math_random(VjVM* vm, VjValue* args, int arg_count);

/// Generate a random integer in a range.
/// 
/// @param min The minimum value (inclusive)
/// @param max The maximum value (inclusive)
/// @returns A random integer between min and max
/// 
/// @example
/// let die = math.randomInt(1, 6);      // Simulates a dice roll
/// let index = math.randomInt(0, len-1); // Random array index
/// 
/// @see vj_math_random
/// @see vj_math_seed
/// @since 1.0.0
VjValue vj_math_randomInt(VjVM* vm, VjValue* args, int arg_count);

/// Seed the random number generator.
/// 
/// Use this to get reproducible random sequences.
/// 
/// @param s The seed value
/// 
/// @example
/// math.seed(42);
/// let a = math.random();  // Will always be the same for seed 42
/// 
/// @see vj_math_random
/// @since 1.0.0
VjValue vj_math_seed(VjVM* vm, VjValue* args, int arg_count);

// ============================================================================
// Utility Functions
// ============================================================================

/// Clamp a value to a specified range.
/// 
/// @param x The value to clamp
/// @param min The minimum bound
/// @param max The maximum bound
/// @returns x clamped to [min, max]
/// 
/// @example
/// let clamped = math.clamp(150, 0, 100);  // Returns 100
/// let inRange = math.clamp(50, 0, 100);   // Returns 50
/// let tooLow = math.clamp(-10, 0, 100);   // Returns 0
/// 
/// @since 1.0.0
VjValue vj_math_clamp(VjVM* vm, VjValue* args, int arg_count);

/// Get the sign of a number.
/// 
/// @param x The input number
/// @returns -1 if x < 0, 0 if x == 0, 1 if x > 0
/// 
/// @example
/// let s1 = math.sign(-42);  // Returns -1
/// let s2 = math.sign(0);    // Returns 0
/// let s3 = math.sign(3.14); // Returns 1
/// 
/// @since 1.0.0
VjValue vj_math_sign(VjVM* vm, VjValue* args, int arg_count);

/// Check if a value is Not-a-Number.
/// 
/// @param x The value to check
/// @returns true if x is NaN, false otherwise
/// 
/// @example
/// let invalid = 0 / 0;
/// if math.isNaN(invalid) {
///     print("Result is not a number");
/// }
/// 
/// @see vj_math_isInf
/// @see vj_math_isFinite
/// @since 1.0.0
VjValue vj_math_isNaN(VjVM* vm, VjValue* args, int arg_count);

/// Check if a value is infinite.
/// 
/// @param x The value to check
/// @returns true if x is positive or negative infinity
/// 
/// @example
/// let huge = 1e308 * 10;
/// if math.isInf(huge) {
///     print("Overflow occurred");
/// }
/// 
/// @see vj_math_isNaN
/// @see vj_math_isFinite
/// @since 1.0.0
VjValue vj_math_isInf(VjVM* vm, VjValue* args, int arg_count);

/// Check if a value is finite (not NaN or Infinity).
/// 
/// @param x The value to check
/// @returns true if x is a finite number
/// 
/// @example
/// if math.isFinite(result) {
///     print("Result is valid: " + result);
/// }
/// 
/// @see vj_math_isNaN
/// @see vj_math_isInf
/// @since 1.0.0
VjValue vj_math_isFinite(VjVM* vm, VjValue* args, int arg_count);

#endif /* VJ_MATH_LIB_H */
