#pragma once
/** @file secure_random_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/secure_random.hpp"
namespace vj::runtime {
VjRandomError secure_random_init_impl(void);
void secure_random_shutdown_impl(void);
bool secure_random_is_available_impl(void);
const char* secure_random_source_name_impl(void);
size_t secure_random_entropy_available_impl(void);
VjSecureRandom* secure_random_create_impl(void);
void secure_random_destroy_impl(VjSecureRandom* rng);
VjRandomError secure_random_bytes_impl(void* buffer, size_t size);
VjRandomError secure_random_bytes_ctx_impl(VjSecureRandom* rng, void* buffer, size_t size);
VjRandomError secure_random_u32_impl(uint32_t* result);
VjRandomError secure_random_u64_impl(uint64_t* result);
VjRandomError secure_random_u32_range_impl(uint32_t max, uint32_t* result);
VjRandomError secure_random_u64_range_impl(uint64_t max, uint64_t* result);
VjRandomError secure_random_u32_between_impl(uint32_t min, uint32_t max, uint32_t* result);
VjRandomError secure_random_u64_between_impl(uint64_t min, uint64_t max, uint64_t* result);
VjRandomError secure_random_float_impl(float* result);
VjRandomError secure_random_double_impl(double* result);
VjRandomError secure_random_double_range_impl(double min, double max, double* result);
VjRandomError secure_random_bool_impl(bool* result);
VjRandomError secure_random_bool_probability_impl(double probability, bool* result);
VjRandomError secure_random_shuffle_impl(void* array, size_t count, size_t elem_size);
VjRandomError secure_random_choice_impl(const void* array, size_t count, size_t elem_size, void* result);
VjRandomError secure_random_string_impl(const char* alphabet, size_t length, char* result);
VjRandomError secure_random_alphanumeric_impl(size_t length, char* result);
VjRandomError secure_random_hex_impl(size_t length, char* result);
VjRandomError secure_random_base64_impl(size_t byte_count, char* result, size_t result_size);
VjRandomError secure_random_uuid4_impl(char* result);
VjRandomError secure_random_uuid4_bytes_impl(uint8_t* result);
VjRandomError secure_random_token_impl(size_t byte_length, char* result, size_t result_size);
VjRandomError secure_random_token_urlsafe_impl(size_t byte_length, char* result, size_t result_size);
const char* secure_random_error_str_impl(VjRandomError error);
}  // namespace vj::runtime
