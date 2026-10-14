/**
 * @file crypto_third_party_internal.hpp
 * @brief Internal helpers implemented in crypto_third_party.c (libsodium/mbedTLS).
 */
#ifndef VJ_CRYPTO_THIRD_PARTY_INTERNAL_H
#define VJ_CRYPTO_THIRD_PARTY_INTERNAL_H

#ifdef VJ_USE_LIBSODIUM

#include "vj/crypto.hpp"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

size_t vj_tp_base64_encode_len(size_t input_len);
size_t vj_tp_base64_decode_len(const char* input, size_t input_len);
char* vj_tp_base64_encode(const uint8_t* data, size_t len, char* output, size_t output_size);
size_t vj_tp_base64_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size);
char* vj_tp_base64_encode_alloc(const uint8_t* data, size_t len);
uint8_t* vj_tp_base64_decode_alloc(const char* input, size_t* output_len);

size_t vj_tp_base64url_decode_len(const char* input, size_t input_len);
size_t vj_tp_base64url_decode(const char* input, size_t input_len,
                              uint8_t* output, size_t output_size);

size_t vj_tp_base64url_encode_len(size_t input_len);
size_t vj_tp_base64url_encode(const uint8_t* data, size_t len,
                              char* output, size_t output_size);

char* vj_tp_hex_encode(const uint8_t* data, size_t len, char* output, size_t output_size);
size_t vj_tp_hex_decode(const char* input, size_t input_len, uint8_t* output, size_t output_size);
char* vj_tp_hex_encode_alloc(const uint8_t* data, size_t len);
uint8_t* vj_tp_hex_decode_alloc(const char* input, size_t* output_len);

bool vj_tp_crypto_is_zero(const uint8_t* data, size_t len);


#endif /* VJ_USE_LIBSODIUM */

#endif /* VJ_CRYPTO_THIRD_PARTY_INTERNAL_H */
