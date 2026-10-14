/**
 * @file json.h
 * @brief JSON parsing and serialization library for VJ Language
 * 
 * Provides a complete JSON implementation supporting:
 * - Parsing JSON strings to VjJsonValue structures
 * - Serializing VjJsonValue back to JSON strings
 * - All JSON types: object, array, string, number, boolean, null
 * - Pretty printing with configurable indentation
 * - JSON path access for nested values
 * 
 * Implementation: wraps the pinned yyjson submodule (src/vendor/yyjson/src/yyjson.c)
 */

#ifndef VJ_JSON_HPP
#define VJ_JSON_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "vj/platform.hpp"

// ============================================================================
// JSON Value Types
// ============================================================================

enum VjJsonType : int {
    VJ_JSON_NULL,
    VJ_JSON_BOOL,
    VJ_JSON_NUMBER,
    VJ_JSON_STRING,
    VJ_JSON_ARRAY,
    VJ_JSON_OBJECT,
};

/**
 * @brief Opaque JSON value (wraps yyjson internally)
 *
 * All access must go through the vj_json_* API functions.
 */
struct VjJsonValue;

// ============================================================================
// JSON Parser
// ============================================================================

/**
 * @brief Parser result with error handling
 */
struct VjJsonResult {
    VjJsonValue* value;
    char* error;
    size_t error_pos;
};

/**
 * @brief Parse a JSON string into a VjJsonValue
 * 
 * @param json The JSON string to parse
 * @return VjJsonResult with parsed value or error
 */
VJ_API VjJsonResult vj_json_parse(const char* json);

/**
 * @brief Parse a JSON string with length
 * 
 * @param json The JSON string to parse
 * @param len Length of the JSON string
 * @return VjJsonResult with parsed value or error
 */
VJ_API VjJsonResult vj_json_parse_n(const char* json, size_t len);

// ============================================================================
// JSON Value Constructors
// ============================================================================

/**
 * @brief Create a null JSON value
 */
VJ_API VjJsonValue* vj_json_null(void);

/**
 * @brief Create a boolean JSON value
 */
VJ_API VjJsonValue* vj_json_bool(bool value);

/**
 * @brief Create a number JSON value
 */
VJ_API VjJsonValue* vj_json_number(double value);

/**
 * @brief Create an integer JSON value
 */
VJ_API VjJsonValue* vj_json_integer(int64_t value);

/**
 * @brief Create a string JSON value (copies the string)
 */
VJ_API VjJsonValue* vj_json_string(const char* value);

/**
 * @brief Create a string JSON value from explicit bytes (copies the string)
 */
VJ_API VjJsonValue* vj_json_string_n(const char* value, size_t len);

/**
 * @brief Create an empty JSON array
 */
VJ_API VjJsonValue* vj_json_array(void);

/**
 * @brief Create an empty JSON object
 */
VJ_API VjJsonValue* vj_json_object(void);

// ============================================================================
// JSON Array Operations
// ============================================================================

/**
 * @brief Push a value to a JSON array
 * 
 * @param array The JSON array value
 * @param value The value to push (takes ownership)
 * @return true if successful
 */
VJ_API bool vj_json_array_push(VjJsonValue* array, VjJsonValue* value);

/** @brief Append an empty object in the array's document and return a borrowed wrapper. */
VJ_API VjJsonValue* vj_json_array_add_object(VjJsonValue* array);

/**
 * @brief Get a value from a JSON array by index
 * 
 * @param array The JSON array value
 * @param index The index
 * @return A borrowed wrapper over the array element, or NULL if out of bounds.
 *         Freeing the returned wrapper does not remove the element from the parent array.
 */
VJ_API VjJsonValue* vj_json_array_get(const VjJsonValue* array, size_t index);

/**
 * @brief Get the length of a JSON array
 */
VJ_API size_t vj_json_array_length(const VjJsonValue* array);

/**
 * @brief Set or append a value in a JSON array.
 *
 * Replaces existing entries, appends at length, and fills gaps with null.
 * Takes ownership of @p value.
 */
VJ_API bool vj_json_array_set(VjJsonValue* array, size_t index, VjJsonValue* value);

// ============================================================================
// JSON Object Operations
// ============================================================================

/**
 * @brief Set a key-value pair in a JSON object
 * 
 * @param object The JSON object value
 * @param key The key (copied)
 * @param value The value (takes ownership)
 * @return true if successful
 */
VJ_API bool vj_json_object_set(VjJsonValue* object, const char* key, VjJsonValue* value);

/**
 * @brief Append a string field directly to an object document.
 *
 * This is an allocation-efficient constructor for code that owns the object
 * document and is adding a field exactly once. Unlike vj_json_object_set, it
 * does not create a temporary child document or perform a deep copy. The key
 * and string value are copied into the object document.
 */
VJ_API bool vj_json_object_add_string(VjJsonValue* object, const char* key, const char* value);

/** @brief Append a length-delimited string field without truncating embedded NUL bytes. */
VJ_API bool vj_json_object_add_string_n(VjJsonValue* object, const char* key,
                                        const char* value, size_t length);

/** @brief Append an integer field directly to an object document; copies @p key. */
VJ_API bool vj_json_object_add_integer(VjJsonValue* object, const char* key, int64_t value);

/** @brief Append a number field directly to an object document; copies @p key. */
VJ_API bool vj_json_object_add_number(VjJsonValue* object, const char* key, double value);

/** @brief Append a null field directly to an object document; copies @p key. */
VJ_API bool vj_json_object_add_null(VjJsonValue* object, const char* key);

/** @brief Append a boolean field directly to an object document; copies @p key. */
VJ_API bool vj_json_object_add_bool(VjJsonValue* object, const char* key, bool value);

/**
 * @brief Append an empty object and return a borrowed wrapper for filling it.
 *
 * The key is copied. The returned wrapper does not own the parent document and
 * must only be used while @p object remains alive.
 */
VJ_API VjJsonValue* vj_json_object_add_object(VjJsonValue* object, const char* key);

/** @brief Append an empty array in the object's document and return a borrowed wrapper. */
VJ_API VjJsonValue* vj_json_object_add_array(VjJsonValue* object, const char* key);

/**
 * @brief Get a value from a JSON object by key
 * 
 * @param object The JSON object value
 * @param key The key to look up
 * @return A borrowed wrapper over the object value, or NULL if not found.
 *         Freeing the returned wrapper does not remove the entry from the parent object.
 */
VJ_API VjJsonValue* vj_json_object_get(const VjJsonValue* object, const char* key);

/**
 * @brief Borrow a string field from a JSON object without allocating a child wrapper
 *
 * The returned pointer remains valid while the parent JSON value is alive. It is
 * intended for immediate inspection/copying by runtime fast paths.
 */
VJ_API const char* vj_json_object_get_string(const VjJsonValue* object, const char* key);

/**
 * @brief Get the byte length of a borrowed JSON object string field
 */
VJ_API size_t vj_json_object_get_string_length(const VjJsonValue* object, const char* key);

/**
 * @brief Check if a JSON object has a key
 */
VJ_API bool vj_json_object_has(const VjJsonValue* object, const char* key);

/**
 * @brief Remove a key-value pair from a JSON object
 * 
 * @param object The JSON object value
 * @param key The key to remove
 * @return true if the key was found and removed
 */
VJ_API bool vj_json_object_remove(VjJsonValue* object, const char* key);

/**
 * @brief Get the number of key-value pairs in a JSON object
 */
VJ_API size_t vj_json_object_size(const VjJsonValue* object);

/**
 * @brief Get an object key by insertion order index.
 *
 * Returns an owned JSON string value for the key, or NULL if out of bounds.
 */
VJ_API VjJsonValue* vj_json_object_key_at(const VjJsonValue* object, size_t index);

// ============================================================================
// JSON Path Access
// ============================================================================

/**
 * @brief Get a nested value using JSON path notation
 * 
 * Path syntax:
 * - "key" - get object property
 * - "[0]" - get array index
 * - "key.subkey" - nested object access
 * - "key[0]" - mixed access
 * 
 * @param root The root JSON value
 * @param path The path string
 * @return A borrowed wrapper over the value at the path, or NULL if not found.
 *         Freeing the returned wrapper does not modify the original JSON tree.
 */
VJ_API VjJsonValue* vj_json_get_path(const VjJsonValue* root, const char* path);

// ============================================================================
// JSON Serialization
// ============================================================================

/**
 * @brief Serialize a JSON value to a string
 * 
 * @param value The JSON value to serialize
 * @return Newly allocated string (caller must free with stdlib free())
 */
VJ_API char* vj_json_stringify(const VjJsonValue* value);
VJ_API char* vj_json_stringify_n(const VjJsonValue* value, size_t* length);

/**
 * @brief Serialize a JSON value to a pretty-printed string
 * 
 * @param value The JSON value to serialize
 * @param indent Number of spaces for indentation
 * @return Newly allocated string (caller must free with stdlib free())
 */
VJ_API char* vj_json_stringify_pretty(const VjJsonValue* value, int indent);

// ============================================================================
// JSON Type Checking
// ============================================================================

/**
 * @brief Get the type of a JSON value
 */
VJ_API VjJsonType vj_json_type(const VjJsonValue* value);

/**
 * @brief Check if a JSON value is null
 */
VJ_API bool vj_json_is_null(const VjJsonValue* value);

/**
 * @brief Check if a JSON value is a boolean
 */
VJ_API bool vj_json_is_bool(const VjJsonValue* value);

/**
 * @brief Check if a JSON value is a number
 */
VJ_API bool vj_json_is_number(const VjJsonValue* value);

/**
 * @brief Check if a JSON value is a string
 */
VJ_API bool vj_json_is_string(const VjJsonValue* value);

/**
 * @brief Check if a JSON value is an array
 */
VJ_API bool vj_json_is_array(const VjJsonValue* value);

/**
 * @brief Check if a JSON value is an object
 */
VJ_API bool vj_json_is_object(const VjJsonValue* value);

// ============================================================================
// JSON Value Accessors
// ============================================================================

/**
 * @brief Get the boolean value (returns false if not a boolean)
 */
VJ_API bool vj_json_get_bool(const VjJsonValue* value);

/**
 * @brief Get the number value (returns 0.0 if not a number)
 */
VJ_API double vj_json_get_number(const VjJsonValue* value);

/**
 * @brief Get the string value (returns NULL if not a string)
 */
VJ_API const char* vj_json_get_string(const VjJsonValue* value);

/**
 * @brief Get the byte length of a JSON string value
 */
VJ_API size_t vj_json_get_string_length(const VjJsonValue* value);

// ============================================================================
// Memory Management
// ============================================================================

/**
 * @brief Free a JSON value and all its contents
 */
VJ_API void vj_json_free(VjJsonValue* value);

/**
 * @brief Free a JSON parse result
 */
VJ_API void vj_json_result_free(VjJsonResult* result);

/**
 * @brief Deep clone a JSON value
 */
VJ_API VjJsonValue* vj_json_clone(const VjJsonValue* value);

/**
 * @brief Merge two JSON objects into a newly allocated object.
 *
 * Performs a shallow object merge where keys from @p override_value replace
 * keys from @p base. Both inputs must be JSON objects.
 *
 * @return Newly allocated merged object, or NULL on invalid input/allocation failure.
 */
VJ_API VjJsonValue* vj_json_merge_values(const VjJsonValue* base, const VjJsonValue* override_value);

/**
 * @brief Compare two JSON values for equality
 */
VJ_API bool vj_json_equals(const VjJsonValue* a, const VjJsonValue* b);

#endif // VJ_JSON_H
