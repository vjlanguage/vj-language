#pragma once

#include "vj/crypto.hpp"

#ifdef VJ_USE_LIBSODIUM

namespace vj::crypto::sodium {

void vj_md5_init_impl(VjMD5Context* ctx);
void vj_md5_update_impl(VjMD5Context* ctx, const uint8_t* data, size_t len);
void vj_md5_final_impl(VjMD5Context* ctx, uint8_t digest[16]);
void vj_md5_impl(const uint8_t* data, size_t len, uint8_t digest[16]);
void vj_sha1_init_impl(VjSHA1Context* ctx);
void vj_sha1_update_impl(VjSHA1Context* ctx, const uint8_t* data, size_t len);
void vj_sha1_final_impl(VjSHA1Context* ctx, uint8_t digest[20]);
void vj_sha1_impl(const uint8_t* data, size_t len, uint8_t digest[20]);
void vj_sha256_init_impl(VjSHA256Context* ctx);
void vj_sha256_update_impl(VjSHA256Context* ctx, const uint8_t* data, size_t len);
void vj_sha256_final_impl(VjSHA256Context* ctx, uint8_t digest[32]);
void vj_sha256_impl(const uint8_t* data, size_t len, uint8_t digest[32]);
void vj_sha512_init_impl(VjSHA512Context* ctx);
void vj_sha512_update_impl(VjSHA512Context* ctx, const uint8_t* data, size_t len);
void vj_sha512_final_impl(VjSHA512Context* ctx, uint8_t digest[64]);
void vj_sha512_impl(const uint8_t* data, size_t len, uint8_t digest[64]);
void vj_sha384_init_impl(VjSHA512Context* ctx);
void vj_sha384_update_impl(VjSHA512Context* ctx, const uint8_t* data, size_t len);
void vj_sha384_final_impl(VjSHA512Context* ctx, uint8_t digest[48]);
void vj_sha384_impl(const uint8_t* data, size_t len, uint8_t digest[48]);

bool vj_aead_aes256gcm_encrypt_impl(const uint8_t*, const uint8_t*, const uint8_t*, size_t,
                                     const uint8_t*, size_t, uint8_t*, size_t, size_t*);
bool vj_aead_aes256gcm_decrypt_impl(const uint8_t*, const uint8_t*, const uint8_t*, size_t,
                                     const uint8_t*, size_t, uint8_t*, size_t, size_t*);
bool vj_aes_init_encrypt_impl(VjAESContext*, VjAESKeySize, const uint8_t*, VjAESMode, const uint8_t*);
bool vj_aes_init_decrypt_impl(VjAESContext*, VjAESKeySize, const uint8_t*, VjAESMode, const uint8_t*);
bool vj_aes_encrypt_impl(VjAESContext*, const uint8_t*, uint8_t*, size_t);
bool vj_aes_decrypt_impl(VjAESContext*, const uint8_t*, uint8_t*, size_t);
size_t vj_aes_encrypt_padded_impl(VjAESContext*, const uint8_t*, size_t, uint8_t*, size_t);
size_t vj_aes_decrypt_padded_impl(VjAESContext*, const uint8_t*, size_t, uint8_t*, size_t);

size_t vj_tp_base64_encode_len_impl(size_t);
size_t vj_tp_base64_decode_len_impl(const char*, size_t);
char* vj_tp_base64_encode_impl(const uint8_t*, size_t, char*, size_t);
size_t vj_tp_base64_decode_impl(const char*, size_t, uint8_t*, size_t);
char* vj_tp_base64_encode_alloc_impl(const uint8_t*, size_t);
uint8_t* vj_tp_base64_decode_alloc_impl(const char*, size_t*);
size_t vj_tp_base64url_decode_len_impl(const char*, size_t);
size_t vj_tp_base64url_decode_impl(const char*, size_t, uint8_t*, size_t);
size_t vj_tp_base64url_encode_len_impl(size_t);
size_t vj_tp_base64url_encode_impl(const uint8_t*, size_t, char*, size_t);
char* vj_tp_hex_encode_impl(const uint8_t*, size_t, char*, size_t);
size_t vj_tp_hex_decode_impl(const char*, size_t, uint8_t*, size_t);
char* vj_tp_hex_encode_alloc_impl(const uint8_t*, size_t);
uint8_t* vj_tp_hex_decode_alloc_impl(const char*, size_t*);
bool vj_tp_crypto_is_zero_impl(const uint8_t*, size_t);

bool vj_pwhash_argon2id_impl(const uint8_t*, size_t, const uint8_t*, size_t,
                             unsigned long long, size_t, uint8_t*, size_t);
bool vj_pwhash_argon2id_interactive_impl(const uint8_t*, size_t, const uint8_t*, size_t,
                                         uint8_t*, size_t);
bool vj_pwhash_argon2id_moderate_impl(const uint8_t*, size_t, const uint8_t*, size_t,
                                      uint8_t*, size_t);
bool vj_pwhash_argon2id_sensitive_impl(const uint8_t*, size_t, const uint8_t*, size_t,
                                       uint8_t*, size_t);
bool vj_aead_xchacha20poly1305_encrypt_impl(const uint8_t*, const uint8_t*, const uint8_t*, size_t,
                                             const uint8_t*, size_t, uint8_t*, size_t, size_t*);
bool vj_aead_xchacha20poly1305_decrypt_impl(const uint8_t*, const uint8_t*, const uint8_t*, size_t,
                                             const uint8_t*, size_t, uint8_t*, size_t, size_t*);
bool vj_ed25519_keypair_impl(uint8_t*, uint8_t*);
bool vj_ed25519_seed_keypair_impl(uint8_t*, uint8_t*, const uint8_t*);
bool vj_ed25519_sign_impl(uint8_t*, const uint8_t*, size_t, const uint8_t*);
bool vj_ed25519_verify_impl(const uint8_t*, const uint8_t*, size_t, const uint8_t*);

} // namespace vj::crypto::sodium

#endif
