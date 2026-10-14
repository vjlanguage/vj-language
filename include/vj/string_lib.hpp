/**
 * @file string_lib.h
 * @brief String manipulation functions for VJ standard library
 * @author VJ Language Team
 * @version 1.0.0
 * @since 1.0.0
 *
 * This module provides comprehensive string manipulation functions
 * for the VJ programming language. All functions operate on VJ string
 * values and return VJ values.
 *
 * @category String
 */

#ifndef VJ_STRING_LIB_HPP
#define VJ_STRING_LIB_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/value.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjVM;

// ============================================================================
// String Functions
// ============================================================================

/// Get the length of a string in characters.
///
/// @param s The input string to measure
/// @returns The number of characters in the string
///
/// @example
/// let text = "Hello, World!";
/// let len = string.length(text);  // Returns 13
///
/// @since 1.0.0
VjValue vj_string_length(VjVM* vm, VjValue* args, int arg_count);

/// Convert a string to uppercase.
///
/// @param s The input string to convert
/// @returns A new string with all characters in uppercase
///
/// @example
/// let text = "hello world";
/// let upper = string.upper(text);  // Returns "HELLO WORLD"
///
/// @see vj_string_lower
/// @since 1.0.0
VjValue vj_string_upper(VjVM* vm, VjValue* args, int arg_count);

/// Convert a string to lowercase.
///
/// @param s The input string to convert
/// @returns A new string with all characters in lowercase
///
/// @example
/// let text = "HELLO WORLD";
/// let lower = string.lower(text);  // Returns "hello world"
///
/// @see vj_string_upper
/// @since 1.0.0
VjValue vj_string_lower(VjVM* vm, VjValue* args, int arg_count);

/// Normalize a string to Unicode form (NFC/NFD/NFKC/NFKD).
///
/// @param s The input string to normalize
/// @param form Normalization form as string: "NFC", "NFD", "NFKC", or "NFKD"
/// @returns A normalized string when utf8proc is enabled, otherwise the original string
VjValue vj_string_normalize(VjVM* vm, VjValue* args, int arg_count);

/// Remove leading and trailing whitespace from a string.
///
/// @param s The input string to trim
/// @returns A new string with whitespace removed from both ends
///
/// @example
/// let text = "   hello   ";
/// let trimmed = string.trim(text);  // Returns "hello"
///
/// @note Only ASCII whitespace characters are trimmed (space, tab, newline)
/// @since 1.0.0
VjValue vj_string_trim(VjVM* vm, VjValue* args, int arg_count);

/// Split a string by a delimiter into an array of substrings.
///
/// @param s The input string to split
/// @param delimiter The delimiter string to split on
/// @returns An array of substrings
///
/// @example
/// let csv = "apple,banana,cherry";
/// let fruits = string.split(csv, ",");
/// // Returns ["apple", "banana", "cherry"]
///
/// @see vj_string_join
/// @since 1.0.0
VjValue vj_string_split(VjVM* vm, VjValue* args, int arg_count);

/// Join array elements with a separator string.
///
/// @param array The array of strings to join
/// @param separator The separator to insert between elements
/// @returns A single concatenated string
///
/// @example
/// let fruits = ["apple", "banana", "cherry"];
/// let result = string.join(fruits, " - ");
/// // Returns "apple - banana - cherry"
///
/// @see vj_string_split
/// @since 1.0.0
VjValue vj_string_join(VjVM* vm, VjValue* args, int arg_count);

/// Extract a substring from a string.
///
/// @param s The input string
/// @param start The starting index (0-based)
/// @param end The ending index (exclusive, optional)
/// @returns The extracted substring
///
/// @example
/// let text = "Hello, World!";
/// let sub1 = string.substring(text, 0, 5);   // Returns "Hello"
/// let sub2 = string.substring(text, 7);      // Returns "World!"
///
/// @throws RangeError if start or end is out of bounds
/// @since 1.0.0
VjValue vj_string_substring(VjVM* vm, VjValue* args, int arg_count);

/// Find the first occurrence of a substring.
///
/// @param s The string to search in
/// @param substr The substring to find
/// @returns The index of the first occurrence, or -1 if not found
///
/// @example
/// let text = "Hello, World!";
/// let idx = string.indexOf(text, "World");  // Returns 7
/// let nope = string.indexOf(text, "foo");   // Returns -1
///
/// @since 1.0.0
VjValue vj_string_indexOf(VjVM* vm, VjValue* args, int arg_count);

/// Check if a string contains a substring.
///
/// @param s The string to search in
/// @param substr The substring to find
/// @returns true if the substring is found, false otherwise
///
/// @example
/// let text = "Hello, World!";
/// if string.contains(text, "World") {
///     print("Found it!");
/// }
///
/// @since 1.0.0
VjValue vj_string_contains(VjVM* vm, VjValue* args, int arg_count);

/// Check if a string starts with a given prefix.
///
/// @param s The string to check
/// @param prefix The prefix to look for
/// @returns true if the string starts with the prefix
///
/// @example
/// let filename = "document.pdf";
/// let isPdf = string.startsWith(filename, "doc");  // Returns true
///
/// @see vj_string_endsWith
/// @since 1.0.0
VjValue vj_string_startsWith(VjVM* vm, VjValue* args, int arg_count);

/// Check if a string ends with a given suffix.
///
/// @param s The string to check
/// @param suffix The suffix to look for
/// @returns true if the string ends with the suffix
///
/// @example
/// let filename = "document.pdf";
/// let isPdf = string.endsWith(filename, ".pdf");  // Returns true
///
/// @see vj_string_startsWith
/// @since 1.0.0
VjValue vj_string_endsWith(VjVM* vm, VjValue* args, int arg_count);

/// Replace all occurrences of a substring with another string.
///
/// @param s The input string
/// @param old The substring to find and replace
/// @param new The replacement string
/// @returns A new string with all replacements made
///
/// @example
/// let text = "Hello World World";
/// let result = string.replace(text, "World", "VJ");
/// // Returns "Hello VJ VJ"
///
/// @since 1.0.0
VjValue vj_string_replace(VjVM* vm, VjValue* args, int arg_count);

/// Repeat a string a specified number of times.
///
/// @param s The string to repeat
/// @param count The number of times to repeat
/// @returns A new string with the original repeated
///
/// @example
/// let dash = string.repeat("-", 10);  // Returns "----------"
/// let pattern = string.repeat("ab", 3);  // Returns "ababab"
///
/// @throws RangeError if count is negative
/// @since 1.0.0
VjValue vj_string_repeat(VjVM* vm, VjValue* args, int arg_count);

/// Reverse a string.
///
/// @param s The input string
/// @returns A new string with characters in reverse order
///
/// @example
/// let text = "Hello";
/// let rev = string.reverse(text);  // Returns "olleH"
///
/// @note For Unicode strings, this may not work correctly with
///       combining characters or multi-byte sequences
/// @since 1.0.0
VjValue vj_string_reverse(VjVM* vm, VjValue* args, int arg_count);

/// Get the character at a specified index.
///
/// @param s The input string
/// @param index The 0-based index of the character
/// @returns A single-character string
///
/// @example
/// let text = "Hello";
/// let ch = string.charAt(text, 1);  // Returns "e"
///
/// @throws RangeError if index is out of bounds
/// @since 1.0.0
VjValue vj_string_charAt(VjVM* vm, VjValue* args, int arg_count);

/// Format a string using printf-style format specifiers.
///
/// @param format The format string with placeholders
/// @param args The values to insert into the format string
/// @returns The formatted string
///
/// @example
/// let name = "VJ";
/// let version = 1.0;
/// let msg = string.format("Welcome to %s v%.1f!", name, version);
/// // Returns "Welcome to VJ v1.0!"
///
/// @note Supported specifiers: %s (string), %d (int), %f (float), %% (literal %)
/// @since 1.0.0
VjValue vj_string_format(VjVM* vm, VjValue* args, int arg_count);

#endif /* VJ_STRING_LIB_H */
