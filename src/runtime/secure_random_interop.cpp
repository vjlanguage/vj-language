/**
 * @file secure_random_interop.cpp
 * @brief C ABI bridge for the C++20 secure random implementation.
 */
#include "vj/runtime/secure_random_impl.hpp"

#include "vj/secure_random.hpp"

VjRandomError vj_secure_random_init(void) {
    return vj::runtime::secure_random_init_impl();
}

void vj_secure_random_shutdown(void) {
    vj::runtime::secure_random_shutdown_impl();
}

bool vj_secure_random_is_available(void) {
    return vj::runtime::secure_random_is_available_impl();
}

const char* vj_secure_random_source_name(void) {
    return vj::runtime::secure_random_source_name_impl();
}

size_t vj_secure_random_entropy_available(void) {
    return vj::runtime::secure_random_entropy_available_impl();
}

VjSecureRandom* vj_secure_random_create(void) {
    return vj::runtime::secure_random_create_impl();
}

void vj_secure_random_destroy(VjSecureRandom* rng) {
    vj::runtime::secure_random_destroy_impl(rng);
}

VjRandomError vj_secure_random_bytes(void* buffer, size_t size) {
    return vj::runtime::secure_random_bytes_impl(buffer, size);
}

VjRandomError vj_secure_random_bytes_ctx(VjSecureRandom* rng, void* buffer, size_t size) {
    return vj::runtime::secure_random_bytes_ctx_impl(rng, buffer, size);
}

VjRandomError vj_secure_random_u32(uint32_t* result) {
    return vj::runtime::secure_random_u32_impl(result);
}

VjRandomError vj_secure_random_u64(uint64_t* result) {
    return vj::runtime::secure_random_u64_impl(result);
}

VjRandomError vj_secure_random_u32_range(uint32_t max, uint32_t* result) {
    return vj::runtime::secure_random_u32_range_impl(max, result);
}

VjRandomError vj_secure_random_u64_range(uint64_t max, uint64_t* result) {
    return vj::runtime::secure_random_u64_range_impl(max, result);
}

VjRandomError vj_secure_random_u32_between(uint32_t min, uint32_t max, uint32_t* result) {
    return vj::runtime::secure_random_u32_between_impl(min, max, result);
}

VjRandomError vj_secure_random_u64_between(uint64_t min, uint64_t max, uint64_t* result) {
    return vj::runtime::secure_random_u64_between_impl(min, max, result);
}

VjRandomError vj_secure_random_float(float* result) {
    return vj::runtime::secure_random_float_impl(result);
}

VjRandomError vj_secure_random_double(double* result) {
    return vj::runtime::secure_random_double_impl(result);
}

VjRandomError vj_secure_random_double_range(double min, double max, double* result) {
    return vj::runtime::secure_random_double_range_impl(min, max, result);
}

VjRandomError vj_secure_random_bool(bool* result) {
    return vj::runtime::secure_random_bool_impl(result);
}

VjRandomError vj_secure_random_bool_probability(double probability, bool* result) {
    return vj::runtime::secure_random_bool_probability_impl(probability, result);
}

VjRandomError vj_secure_random_shuffle(void* array, size_t count, size_t elem_size) {
    return vj::runtime::secure_random_shuffle_impl(array, count, elem_size);
}

VjRandomError vj_secure_random_choice(const void* array, size_t count, size_t elem_size, void* result) {
    return vj::runtime::secure_random_choice_impl(array, count, elem_size, result);
}

VjRandomError vj_secure_random_string(const char* alphabet, size_t length, char* result) {
    return vj::runtime::secure_random_string_impl(alphabet, length, result);
}

VjRandomError vj_secure_random_alphanumeric(size_t length, char* result) {
    return vj::runtime::secure_random_alphanumeric_impl(length, result);
}

VjRandomError vj_secure_random_hex(size_t length, char* result) {
    return vj::runtime::secure_random_hex_impl(length, result);
}

VjRandomError vj_secure_random_base64(size_t byte_count, char* result, size_t result_size) {
    return vj::runtime::secure_random_base64_impl(byte_count, result, result_size);
}

VjRandomError vj_secure_random_uuid4(char* result) {
    return vj::runtime::secure_random_uuid4_impl(result);
}

VjRandomError vj_secure_random_uuid4_bytes(uint8_t* result) {
    return vj::runtime::secure_random_uuid4_bytes_impl(result);
}

VjRandomError vj_secure_random_token(size_t byte_length, char* result, size_t result_size) {
    return vj::runtime::secure_random_token_impl(byte_length, result, result_size);
}

VjRandomError vj_secure_random_token_urlsafe(size_t byte_length, char* result, size_t result_size) {
    return vj::runtime::secure_random_token_urlsafe_impl(byte_length, result, result_size);
}

const char* vj_secure_random_error_str(VjRandomError error) {
    return vj::runtime::secure_random_error_str_impl(error);
}
