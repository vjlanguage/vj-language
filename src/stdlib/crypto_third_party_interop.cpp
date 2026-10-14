#include "vj/crypto_third_party_impl.hpp"

#ifdef VJ_USE_LIBSODIUM

#define VJ_SODIUM_VOID(name, args, call) \
    void name args { vj::crypto::sodium::name##_impl call; }
#define VJ_SODIUM_BOOL(name, args, call) \
    bool name args { return vj::crypto::sodium::name##_impl call; }
#define VJ_SODIUM_SIZE(name, args, call) \
    size_t name args { return vj::crypto::sodium::name##_impl call; }
#define VJ_SODIUM_PTR(type, name, args, call) \
    type name args { return vj::crypto::sodium::name##_impl call; }

VJ_SODIUM_VOID(vj_md5_init, (VjMD5Context* c), (c))
VJ_SODIUM_VOID(vj_md5_update, (VjMD5Context* c, const uint8_t* d, size_t n), (c, d, n))
VJ_SODIUM_VOID(vj_md5_final, (VjMD5Context* c, uint8_t* d), (c, d))
VJ_SODIUM_VOID(vj_md5, (const uint8_t* d, size_t n, uint8_t* out), (d, n, out))
VJ_SODIUM_VOID(vj_sha1_init, (VjSHA1Context* c), (c))
VJ_SODIUM_VOID(vj_sha1_update, (VjSHA1Context* c, const uint8_t* d, size_t n), (c, d, n))
VJ_SODIUM_VOID(vj_sha1_final, (VjSHA1Context* c, uint8_t* d), (c, d))
VJ_SODIUM_VOID(vj_sha1, (const uint8_t* d, size_t n, uint8_t* out), (d, n, out))
VJ_SODIUM_VOID(vj_sha256_init, (VjSHA256Context* c), (c))
VJ_SODIUM_VOID(vj_sha256_update, (VjSHA256Context* c, const uint8_t* d, size_t n), (c, d, n))
VJ_SODIUM_VOID(vj_sha256_final, (VjSHA256Context* c, uint8_t* d), (c, d))
VJ_SODIUM_VOID(vj_sha256, (const uint8_t* d, size_t n, uint8_t* out), (d, n, out))
VJ_SODIUM_VOID(vj_sha512_init, (VjSHA512Context* c), (c))
VJ_SODIUM_VOID(vj_sha512_update, (VjSHA512Context* c, const uint8_t* d, size_t n), (c, d, n))
VJ_SODIUM_VOID(vj_sha512_final, (VjSHA512Context* c, uint8_t* d), (c, d))
VJ_SODIUM_VOID(vj_sha512, (const uint8_t* d, size_t n, uint8_t* out), (d, n, out))
VJ_SODIUM_VOID(vj_sha384_init, (VjSHA512Context* c), (c))
VJ_SODIUM_VOID(vj_sha384_update, (VjSHA512Context* c, const uint8_t* d, size_t n), (c, d, n))
VJ_SODIUM_VOID(vj_sha384_final, (VjSHA512Context* c, uint8_t* d), (c, d))
VJ_SODIUM_VOID(vj_sha384, (const uint8_t* d, size_t n, uint8_t* out), (d, n, out))

VJ_SODIUM_BOOL(vj_aead_aes256gcm_encrypt, (const uint8_t* k, const uint8_t* n, const uint8_t* a, size_t al, const uint8_t* p, size_t pl, uint8_t* c, size_t cc, size_t* cl), (k, n, a, al, p, pl, c, cc, cl))
VJ_SODIUM_BOOL(vj_aead_aes256gcm_decrypt, (const uint8_t* k, const uint8_t* n, const uint8_t* a, size_t al, const uint8_t* c, size_t cl, uint8_t* p, size_t pc, size_t* pl), (k, n, a, al, c, cl, p, pc, pl))
VJ_SODIUM_BOOL(vj_aes_init_encrypt, (VjAESContext* c, VjAESKeySize ks, const uint8_t* k, VjAESMode m, const uint8_t* iv), (c, ks, k, m, iv))
VJ_SODIUM_BOOL(vj_aes_init_decrypt, (VjAESContext* c, VjAESKeySize ks, const uint8_t* k, VjAESMode m, const uint8_t* iv), (c, ks, k, m, iv))
VJ_SODIUM_BOOL(vj_aes_encrypt, (VjAESContext* c, const uint8_t* i, uint8_t* o, size_t n), (c, i, o, n))
VJ_SODIUM_BOOL(vj_aes_decrypt, (VjAESContext* c, const uint8_t* i, uint8_t* o, size_t n), (c, i, o, n))
VJ_SODIUM_SIZE(vj_aes_encrypt_padded, (VjAESContext* c, const uint8_t* i, size_t n, uint8_t* o, size_t cap), (c, i, n, o, cap))
VJ_SODIUM_SIZE(vj_aes_decrypt_padded, (VjAESContext* c, const uint8_t* i, size_t n, uint8_t* o, size_t cap), (c, i, n, o, cap))

VJ_SODIUM_SIZE(vj_tp_base64_encode_len, (size_t n), (n))
VJ_SODIUM_SIZE(vj_tp_base64_decode_len, (const char* s, size_t n), (s, n))
VJ_SODIUM_PTR(char*, vj_tp_base64_encode, (const uint8_t* d, size_t n, char* o, size_t cap), (d, n, o, cap))
VJ_SODIUM_SIZE(vj_tp_base64_decode, (const char* s, size_t n, uint8_t* o, size_t cap), (s, n, o, cap))
VJ_SODIUM_PTR(char*, vj_tp_base64_encode_alloc, (const uint8_t* d, size_t n), (d, n))
VJ_SODIUM_PTR(uint8_t*, vj_tp_base64_decode_alloc, (const char* s, size_t* n), (s, n))
VJ_SODIUM_SIZE(vj_tp_base64url_decode_len, (const char* s, size_t n), (s, n))
VJ_SODIUM_SIZE(vj_tp_base64url_decode, (const char* s, size_t n, uint8_t* o, size_t cap), (s, n, o, cap))
VJ_SODIUM_SIZE(vj_tp_base64url_encode_len, (size_t n), (n))
VJ_SODIUM_SIZE(vj_tp_base64url_encode, (const uint8_t* d, size_t n, char* o, size_t cap), (d, n, o, cap))
VJ_SODIUM_PTR(char*, vj_tp_hex_encode, (const uint8_t* d, size_t n, char* o, size_t cap), (d, n, o, cap))
VJ_SODIUM_SIZE(vj_tp_hex_decode, (const char* s, size_t n, uint8_t* o, size_t cap), (s, n, o, cap))
VJ_SODIUM_PTR(char*, vj_tp_hex_encode_alloc, (const uint8_t* d, size_t n), (d, n))
VJ_SODIUM_PTR(uint8_t*, vj_tp_hex_decode_alloc, (const char* s, size_t* n), (s, n))
VJ_SODIUM_BOOL(vj_tp_crypto_is_zero, (const uint8_t* d, size_t n), (d, n))

VJ_SODIUM_BOOL(vj_pwhash_argon2id, (const uint8_t* p, size_t pl, const uint8_t* s, size_t sl, unsigned long long ops, size_t mem, uint8_t* k, size_t kl), (p, pl, s, sl, ops, mem, k, kl))
VJ_SODIUM_BOOL(vj_pwhash_argon2id_interactive, (const uint8_t* p, size_t pl, const uint8_t* s, size_t sl, uint8_t* k, size_t kl), (p, pl, s, sl, k, kl))
VJ_SODIUM_BOOL(vj_pwhash_argon2id_moderate, (const uint8_t* p, size_t pl, const uint8_t* s, size_t sl, uint8_t* k, size_t kl), (p, pl, s, sl, k, kl))
VJ_SODIUM_BOOL(vj_pwhash_argon2id_sensitive, (const uint8_t* p, size_t pl, const uint8_t* s, size_t sl, uint8_t* k, size_t kl), (p, pl, s, sl, k, kl))
VJ_SODIUM_BOOL(vj_aead_xchacha20poly1305_encrypt, (const uint8_t* k, const uint8_t* n, const uint8_t* a, size_t al, const uint8_t* p, size_t pl, uint8_t* c, size_t cc, size_t* cl), (k, n, a, al, p, pl, c, cc, cl))
VJ_SODIUM_BOOL(vj_aead_xchacha20poly1305_decrypt, (const uint8_t* k, const uint8_t* n, const uint8_t* a, size_t al, const uint8_t* c, size_t cl, uint8_t* p, size_t pc, size_t* pl), (k, n, a, al, c, cl, p, pc, pl))
VJ_SODIUM_BOOL(vj_ed25519_keypair, (uint8_t* pk, uint8_t* sk), (pk, sk))
VJ_SODIUM_BOOL(vj_ed25519_seed_keypair, (uint8_t* pk, uint8_t* sk, const uint8_t* seed), (pk, sk, seed))
VJ_SODIUM_BOOL(vj_ed25519_sign, (uint8_t* sig, const uint8_t* msg, size_t len, const uint8_t* sk), (sig, msg, len, sk))
VJ_SODIUM_BOOL(vj_ed25519_verify, (const uint8_t* sig, const uint8_t* msg, size_t len, const uint8_t* pk), (sig, msg, len, pk))

#undef VJ_SODIUM_VOID
#undef VJ_SODIUM_BOOL
#undef VJ_SODIUM_SIZE
#undef VJ_SODIUM_PTR

#endif
