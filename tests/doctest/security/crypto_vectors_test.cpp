/**
 * @file test_crypto.cpp
 * @brief Tests for VJ Cryptography Library
 */

#include <cstdint>
#include "sodium/crypto_aead_aes256gcm.h"
#include "doctest/doctest.h"
#include "vj/crypto.hpp"
#include "vj/crypto_view.hpp"

#ifdef VJ_USE_LIBSODIUM
#endif
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <vector>

// ============================================================================
// MD5 Tests
// ============================================================================

TEST_CASE("crypto_md5_empty") {
    uint8_t digest[16];
    vj_md5((const uint8_t*)"", 0, digest);
    
    // MD5("") = d41d8cd98f00b204e9800998ecf8427e
    char hex[33];
    vj_hex_encode(digest, 16, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "d41d8cd98f00b204e9800998ecf8427e") == 0, "MD5 empty string");
    
    (void)0;
}

TEST_CASE("crypto_md5_hello") {
    uint8_t digest[16];
    vj_md5((const uint8_t*)"hello", 5, digest);
    
    // MD5("hello") = 5d41402abc4b2a76b9719d911017c592
    char hex[33];
    vj_hex_encode(digest, 16, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "5d41402abc4b2a76b9719d911017c592") == 0, "MD5 hello");
    
    (void)0;
}

TEST_CASE("crypto_md5_abc") {
    uint8_t digest[16];
    vj_md5((const uint8_t*)"abc", 3, digest);
    
    // MD5("abc") = 900150983cd24fb0d6963f7d28e17f72
    char hex[33];
    vj_hex_encode(digest, 16, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "900150983cd24fb0d6963f7d28e17f72") == 0, "MD5 abc");
    
    (void)0;
}

TEST_CASE("crypto_md5_incremental") {
    VjMD5Context ctx;
    vj_md5_init(&ctx);
    vj_md5_update(&ctx, (const uint8_t*)"hel", 3);
    vj_md5_update(&ctx, (const uint8_t*)"lo", 2);
    
    uint8_t digest[16];
    vj_md5_final(&ctx, digest);
    
    char hex[33];
    vj_hex_encode(digest, 16, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "5d41402abc4b2a76b9719d911017c592") == 0, "MD5 incremental hello");
    
    (void)0;
}

// ============================================================================
// SHA-1 Tests
// ============================================================================

TEST_CASE("crypto_sha1_empty") {
    uint8_t digest[20];
    vj_sha1((const uint8_t*)"", 0, digest);
    
    // SHA1("") = da39a3ee5e6b4b0d3255bfef95601890afd80709
    char hex[41];
    vj_hex_encode(digest, 20, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "da39a3ee5e6b4b0d3255bfef95601890afd80709") == 0, "SHA1 empty");
    
    (void)0;
}

TEST_CASE("crypto_sha1_abc") {
    uint8_t digest[20];
    vj_sha1((const uint8_t*)"abc", 3, digest);
    
    // SHA1("abc") = a9993e364706816aba3e25717850c26c9cd0d89d
    char hex[41];
    vj_hex_encode(digest, 20, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0, "SHA1 abc");
    
    (void)0;
}

// ============================================================================
// SHA-256 Tests
// ============================================================================

TEST_CASE("crypto_sha256_empty") {
    uint8_t digest[32];
    vj_sha256((const uint8_t*)"", 0, digest);
    
    // SHA256("") = e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
    char hex[65];
    vj_hex_encode(digest, 32, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0, "SHA256 empty");
    
    (void)0;
}

TEST_CASE("crypto_sha256_abc") {
    uint8_t digest[32];
    vj_sha256((const uint8_t*)"abc", 3, digest);
    
    // SHA256("abc") = ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
    char hex[65];
    vj_hex_encode(digest, 32, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0, "SHA256 abc");
    
    (void)0;
}

TEST_CASE("crypto_sha256_hello") {
    uint8_t digest[32];
    vj_sha256((const uint8_t*)"hello", 5, digest);
    
    // SHA256("hello") = 2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824
    char hex[65];
    vj_hex_encode(digest, 32, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824") == 0, "SHA256 hello");
    
    (void)0;
}

TEST_CASE("crypto_sha256_incremental") {
    VjSHA256Context ctx;
    vj_sha256_init(&ctx);
    vj_sha256_update(&ctx, (const uint8_t*)"hel", 3);
    vj_sha256_update(&ctx, (const uint8_t*)"lo", 2);
    
    uint8_t digest[32];
    vj_sha256_final(&ctx, digest);
    
    char hex[65];
    vj_hex_encode(digest, 32, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824") == 0, "SHA256 incremental");
    
    (void)0;
}

// ============================================================================
// SHA-512 Tests
// ============================================================================

TEST_CASE("crypto_sha512_empty") {
    uint8_t digest[64];
    vj_sha512((const uint8_t*)"", 0, digest);
    
    char hex[129];
    vj_hex_encode(digest, 64, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e") == 0, "SHA512 empty");
    
    (void)0;
}

TEST_CASE("crypto_sha512_abc") {
    uint8_t digest[64];
    vj_sha512((const uint8_t*)"abc", 3, digest);
    
    char hex[129];
    vj_hex_encode(digest, 64, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f") == 0, "SHA512 abc");
    
    (void)0;
}

// ============================================================================
// SHA-384 Tests
// ============================================================================

TEST_CASE("crypto_sha384_empty") {
    uint8_t digest[48];
    vj_sha384((const uint8_t*)"", 0, digest);
    
    char hex[97];
    vj_hex_encode(digest, 48, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "38b060a751ac96384cd9327eb1b1e36a21fdb71114be07434c0cc7bf63f6e1da274edebfe76f65fbd51ad2f14898b95b") == 0, "SHA384 empty");
    
    (void)0;
}

// ============================================================================
// Generic Hash Tests
// ============================================================================

TEST_CASE("crypto_hash_digest_sizes") {
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_MD5) == 16, "MD5 digest size");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA1) == 20, "SHA1 digest size");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA256) == 32, "SHA256 digest size");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA384) == 48, "SHA384 digest size");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA512) == 64, "SHA512 digest size");
    
    (void)0;
}

TEST_CASE("crypto_hash_block_sizes") {
    REQUIRE_MESSAGE(vj_hash_block_size(VJ_HASH_MD5) == 64, "MD5 block size");
    REQUIRE_MESSAGE(vj_hash_block_size(VJ_HASH_SHA1) == 64, "SHA1 block size");
    REQUIRE_MESSAGE(vj_hash_block_size(VJ_HASH_SHA256) == 64, "SHA256 block size");
    REQUIRE_MESSAGE(vj_hash_block_size(VJ_HASH_SHA384) == 128, "SHA384 block size");
    REQUIRE_MESSAGE(vj_hash_block_size(VJ_HASH_SHA512) == 128, "SHA512 block size");
    
    (void)0;
}

TEST_CASE("crypto_hash_generic") {
    uint8_t digest[64];
    
    REQUIRE_MESSAGE(vj_hash(VJ_HASH_MD5, (const uint8_t*)"test", 4, digest), "MD5 hash");
    REQUIRE_MESSAGE(vj_hash(VJ_HASH_SHA1, (const uint8_t*)"test", 4, digest), "SHA1 hash");
    REQUIRE_MESSAGE(vj_hash(VJ_HASH_SHA256, (const uint8_t*)"test", 4, digest), "SHA256 hash");
    REQUIRE_MESSAGE(vj_hash(VJ_HASH_SHA384, (const uint8_t*)"test", 4, digest), "SHA384 hash");
    REQUIRE_MESSAGE(vj_hash(VJ_HASH_SHA512, (const uint8_t*)"test", 4, digest), "SHA512 hash");
    
    (void)0;
}

TEST_CASE("crypto_hash_string") {
    uint8_t digest[32];
    
    REQUIRE_MESSAGE(vj_hash_string(VJ_HASH_SHA256, "hello", digest), "Hash string");
    
    char hex[65];
    vj_hex_encode(digest, 32, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824") == 0, "Hash string result");
    
    (void)0;
}

// ============================================================================
// HMAC Tests
// ============================================================================

TEST_CASE("crypto_hmac_sha256") {
    const uint8_t key[] = "key";
    const uint8_t msg[] = "The quick brown fox jumps over the lazy dog";
    uint8_t mac[32];
    
    REQUIRE_MESSAGE(vj_hmac(VJ_HASH_SHA256, key, 3, msg, strlen((char*)msg), mac), "HMAC compute");
    
    char hex[65];
    vj_hex_encode(mac, 32, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8") == 0, "HMAC-SHA256 result");
    
    (void)0;
}

TEST_CASE("crypto_hmac_sha256_incremental") {
    const uint8_t key[] = "key";
    uint8_t mac[32];
    
    VjHMACContext ctx;
    vj_hmac_init(&ctx, VJ_HASH_SHA256, key, 3);
    vj_hmac_update(&ctx, (const uint8_t*)"The quick brown fox ", 20);
    vj_hmac_update(&ctx, (const uint8_t*)"jumps over the lazy dog", 23);
    vj_hmac_final(&ctx, mac);
    
    char hex[65];
    vj_hex_encode(mac, 32, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8") == 0, "HMAC incremental");
    
    (void)0;
}

TEST_CASE("crypto_hmac_sha256_accepts_empty_key_and_message") {
    const uint8_t expected[32] = {
        0xb6, 0x13, 0x67, 0x9a, 0x08, 0x14, 0xd9, 0xec,
        0x77, 0x2f, 0x95, 0xd7, 0x78, 0xc3, 0x5f, 0xc5,
        0xff, 0x16, 0x97, 0xc4, 0x93, 0x71, 0x56, 0x53,
        0xc6, 0xc7, 0x12, 0x14, 0x42, 0x92, 0xc5, 0xad,
    };
    uint8_t mac[32];

    REQUIRE(vj_hmac(VJ_HASH_SHA256, nullptr, 0, nullptr, 0, mac));
    CHECK(std::memcmp(mac, expected, sizeof(expected)) == 0);
}

TEST_CASE("crypto_hmac_init_rejects_null_key_without_reusing_context_state") {
    VjHMACContext ctx;
    const uint8_t key[] = {0x6b};
    const uint8_t data[] = {0x5a};
    uint8_t mac[32];
    std::memset(mac, 0xa5, sizeof(mac));

    vj_hmac_init(&ctx, VJ_HASH_SHA256, key, sizeof(key));
    REQUIRE(ctx.active);
    vj_hmac_update(&ctx, data, sizeof(data));
    vj_hmac_init(&ctx, VJ_HASH_SHA256, nullptr, 1);
    CHECK_FALSE(ctx.active);
    vj_hmac_update(&ctx, data, sizeof(data));
    vj_hmac_final(&ctx, mac);

    const uint8_t zero[32] = {};
    CHECK(std::memcmp(mac, zero, sizeof(zero)) == 0);
}

TEST_CASE("crypto_hmac_update_rejects_null_data_and_invalidates_context") {
    const uint8_t key[] = {0x6b};
    const uint8_t prefix[] = {0x70};
    VjHMACContext ctx;
    vj_hmac_init(&ctx, VJ_HASH_SHA256, key, sizeof(key));
    REQUIRE(ctx.active);
    vj_hmac_update(&ctx, prefix, sizeof(prefix));
    vj_hmac_update(&ctx, nullptr, 1);
    CHECK_FALSE(ctx.active);

    uint8_t mac[32];
    std::memset(mac, 0xa5, sizeof(mac));
    vj_hmac_final(&ctx, mac);
    const uint8_t zero[32] = {};
    CHECK(std::memcmp(mac, zero, sizeof(zero)) == 0);
}

TEST_CASE("crypto_hmac_md5") {
    const uint8_t key[] = "key";
    const uint8_t msg[] = "The quick brown fox jumps over the lazy dog";
    uint8_t mac[16];
    
    REQUIRE_MESSAGE(vj_hmac(VJ_HASH_MD5, key, 3, msg, strlen((char*)msg), mac), "HMAC-MD5 compute");
    
    char hex[33];
    vj_hex_encode(mac, 16, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "80070713463e7749b90c2dc24911e275") == 0, "HMAC-MD5 result");
    
    (void)0;
}

// ============================================================================
// AES Tests
// ============================================================================

#ifdef VJ_USE_LIBSODIUM

TEST_CASE("crypto_aead_aes256gcm_roundtrip") {
    if (!crypto_aead_aes256gcm_is_available()) {
        (void)0; /* skip on platforms without AES-NI backend */
    }

    uint8_t key[VJ_AES256GCM_KEY_SIZE];
    uint8_t nonce[VJ_AES256GCM_NONCE_SIZE] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05,
                                              0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b};
    const char* plaintext = "Hello, AES-256-GCM World!";
    size_t const plaintext_len = strlen(plaintext);

    uint8_t ciphertext[128];
    size_t ciphertext_len = 0;
    REQUIRE_MESSAGE(vj_aead_aes256gcm_encrypt(key, nonce, nullptr, 0,
                                     (const uint8_t*)plaintext, plaintext_len,
                                     ciphertext, sizeof(ciphertext), &ciphertext_len), "AEAD encrypt");
    REQUIRE_MESSAGE(ciphertext_len == plaintext_len + VJ_AES256GCM_TAG_SIZE, "AEAD ciphertext size");

    uint8_t decrypted[128];
    size_t decrypted_len = 0;
    REQUIRE_MESSAGE(vj_aead_aes256gcm_decrypt(key, nonce, nullptr, 0,
                                     ciphertext, ciphertext_len,
                                     decrypted, sizeof(decrypted), &decrypted_len), "AEAD decrypt");
    REQUIRE_MESSAGE(decrypted_len == plaintext_len, "AEAD plaintext size");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, plaintext_len) == 0, "AEAD roundtrip");

    (void)0;
}

TEST_CASE("crypto_aead_aes256gcm_with_ad") {
    if (!crypto_aead_aes256gcm_is_available()) {
        (void)0;
    }

    uint8_t key[VJ_AES256GCM_KEY_SIZE] = {};
    uint8_t nonce[VJ_AES256GCM_NONCE_SIZE] = {};
    const char* ad = "header";
    const char* plaintext = "authenticated payload";

    uint8_t ciphertext[128];
    size_t ciphertext_len = 0;
    REQUIRE_MESSAGE(vj_aead_aes256gcm_encrypt(key, nonce, (const uint8_t*)ad, strlen(ad),
                                     (const uint8_t*)plaintext, strlen(plaintext),
                                     ciphertext, sizeof(ciphertext), &ciphertext_len), "AEAD encrypt with AD");

    uint8_t decrypted[128];
    size_t decrypted_len = 0;
    REQUIRE_MESSAGE(vj_aead_aes256gcm_decrypt(key, nonce, (const uint8_t*)ad, strlen(ad),
                                     ciphertext, ciphertext_len,
                                     decrypted, sizeof(decrypted), &decrypted_len), "AEAD decrypt with AD");
    REQUIRE_MESSAGE(decrypted_len == strlen(plaintext), "AEAD plaintext len");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, decrypted_len) == 0, "AEAD AD roundtrip");

    (void)0;
}

TEST_CASE("crypto_aead_aes256gcm_tamper_fails") {
    if (!crypto_aead_aes256gcm_is_available()) {
        (void)0;
    }

    uint8_t key[VJ_AES256GCM_KEY_SIZE] = {1};
    uint8_t nonce[VJ_AES256GCM_NONCE_SIZE] = {2};
    const char* plaintext = "tamper me";

    uint8_t ciphertext[128];
    size_t ciphertext_len = 0;
    REQUIRE_MESSAGE(vj_aead_aes256gcm_encrypt(key, nonce, nullptr, 0,
                                     (const uint8_t*)plaintext, strlen(plaintext),
                                     ciphertext, sizeof(ciphertext), &ciphertext_len), "AEAD encrypt for tamper test");

    ciphertext[0] ^= 0x01;
    uint8_t decrypted[128];
    size_t decrypted_len = 0;
    REQUIRE_MESSAGE(!vj_aead_aes256gcm_decrypt(key, nonce, nullptr, 0,
                                      ciphertext, ciphertext_len,
                                      decrypted, sizeof(decrypted), &decrypted_len), "AEAD tampered ciphertext rejected");

    (void)0;
}

TEST_CASE("crypto_aes_gcm_context_api") {
    if (!crypto_aead_aes256gcm_is_available()) {
        (void)0;
    }

    uint8_t key[VJ_AES256GCM_KEY_SIZE] = {0x11};
    uint8_t nonce[VJ_AES256GCM_NONCE_SIZE] = {0x22};
    const char* plaintext = "Variable length via GCM!";

    VjAESContext ctx;
    REQUIRE_MESSAGE(vj_aes_init_encrypt(&ctx, VJ_AES_256, key, VJ_AES_MODE_GCM, nonce), "GCM ctx init");

    uint8_t ciphertext[128];
    size_t const enc_len = vj_aes_encrypt_padded(&ctx, (const uint8_t*)plaintext, strlen(plaintext),
                                                 ciphertext, sizeof(ciphertext));
    REQUIRE_MESSAGE(enc_len == strlen(plaintext) + VJ_AES256GCM_TAG_SIZE, "GCM padded encrypt len");

    REQUIRE_MESSAGE(vj_aes_init_decrypt(&ctx, VJ_AES_256, key, VJ_AES_MODE_GCM, nonce), "GCM decrypt init");

    uint8_t decrypted[128];
    size_t const dec_len =
        vj_aes_decrypt_padded(&ctx, ciphertext, enc_len, decrypted, sizeof(decrypted));
    REQUIRE_MESSAGE(dec_len == strlen(plaintext), "GCM padded decrypt len");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, dec_len) == 0, "GCM context roundtrip");

    (void)0;
}

TEST_CASE("crypto_aes_gcm_requires_256") {
    uint8_t key128[16] = {};
    uint8_t nonce[VJ_AES256GCM_NONCE_SIZE] = {};
    VjAESContext ctx;
    REQUIRE_MESSAGE(!vj_aes_init_encrypt(&ctx, VJ_AES_128, key128, VJ_AES_MODE_GCM, nonce), "GCM requires 256-bit key");
    (void)0;
}

TEST_CASE("crypto_aes_ecb_128") {
    // NIST test vector
    uint8_t key[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
                       0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c};
    uint8_t plaintext[16] = {0x32, 0x43, 0xf6, 0xa8, 0x88, 0x5a, 0x30, 0x8d,
                             0x31, 0x31, 0x98, 0xa2, 0xe0, 0x37, 0x07, 0x34};
    uint8_t expected[16] = {0x39, 0x25, 0x84, 0x1d, 0x02, 0xdc, 0x09, 0xfb,
                            0xdc, 0x11, 0x85, 0x97, 0x19, 0x6a, 0x0b, 0x32};
    
    VjAESContext ctx;
    REQUIRE_MESSAGE(vj_aes_init_encrypt(&ctx, VJ_AES_128, key, VJ_AES_MODE_ECB, nullptr), "AES init");
    
    uint8_t ciphertext[16];
    REQUIRE_MESSAGE(vj_aes_encrypt(&ctx, plaintext, ciphertext, 16), "AES encrypt");
    
    REQUIRE_MESSAGE(memcmp(ciphertext, expected, 16) == 0, "AES ciphertext matches");
    
    // Decrypt
    REQUIRE_MESSAGE(vj_aes_init_decrypt(&ctx, VJ_AES_128, key, VJ_AES_MODE_ECB, nullptr), "AES decrypt init");
    
    uint8_t decrypted[16];
    REQUIRE_MESSAGE(vj_aes_decrypt(&ctx, ciphertext, decrypted, 16), "AES decrypt");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, 16) == 0, "AES decryption matches");
    
    (void)0;
}

TEST_CASE("crypto_aes_cbc_256") {
    uint8_t key[32] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
                       0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
                       0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
                       0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x1d, 0x1e, 0x1f};
    uint8_t iv[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
                      0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f};
    uint8_t plaintext[32] = "Hello, AES-256-CBC World!";
    memset(plaintext + 25, 0, 7); // Zero pad for test
    
    VjAESContext ctx;
    REQUIRE_MESSAGE(vj_aes_init_encrypt(&ctx, VJ_AES_256, key, VJ_AES_MODE_CBC, iv), "AES-256-CBC init");
    
    uint8_t ciphertext[32];
    REQUIRE_MESSAGE(vj_aes_encrypt(&ctx, plaintext, ciphertext, 32), "AES-256-CBC encrypt");
    
    // Decrypt
    REQUIRE_MESSAGE(vj_aes_init_decrypt(&ctx, VJ_AES_256, key, VJ_AES_MODE_CBC, iv), "AES-256-CBC decrypt init");
    
    uint8_t decrypted[32];
    REQUIRE_MESSAGE(vj_aes_decrypt(&ctx, ciphertext, decrypted, 32), "AES-256-CBC decrypt");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, 32) == 0, "AES-256-CBC roundtrip");
    
    (void)0;
}

TEST_CASE("crypto_aes_ctr") {
    uint8_t key[16] = {0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6,
                       0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c};
    uint8_t iv[16] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01};
    uint8_t plaintext[32] = "Hello CTR mode encryption!";
    memset(plaintext + 26, 0, 6);
    
    VjAESContext ctx;
    REQUIRE_MESSAGE(vj_aes_init_encrypt(&ctx, VJ_AES_128, key, VJ_AES_MODE_CTR, iv), "AES-CTR init");
    
    uint8_t ciphertext[32];
    REQUIRE_MESSAGE(vj_aes_encrypt(&ctx, plaintext, ciphertext, 32), "AES-CTR encrypt");
    
    // Decrypt (same operation for CTR mode)
    REQUIRE_MESSAGE(vj_aes_init_decrypt(&ctx, VJ_AES_128, key, VJ_AES_MODE_CTR, iv), "AES-CTR decrypt init");
    
    uint8_t decrypted[32];
    REQUIRE_MESSAGE(vj_aes_decrypt(&ctx, ciphertext, decrypted, 32), "AES-CTR decrypt");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, 32) == 0, "AES-CTR roundtrip");
    
    (void)0;
}

TEST_CASE("crypto_aes_padded") {
    uint8_t key[16] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
                       0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f};
    uint8_t iv[16] = {};
    const char* plaintext = "Variable length!";  // 16 bytes
    
    VjAESContext ctx;
    REQUIRE_MESSAGE(vj_aes_init_encrypt(&ctx, VJ_AES_128, key, VJ_AES_MODE_CBC, iv), "Padded encrypt init");
    
    uint8_t ciphertext[48];
    size_t const enc_len =
        vj_aes_encrypt_padded(&ctx, (const uint8_t*)plaintext, 16, ciphertext, sizeof(ciphertext));
    REQUIRE_MESSAGE(enc_len == 32, "Padded output is 32 bytes");  // 16 + padding
    
    // Decrypt
    REQUIRE_MESSAGE(vj_aes_init_decrypt(&ctx, VJ_AES_128, key, VJ_AES_MODE_CBC, iv), "Padded decrypt init");
    
    uint8_t decrypted[48];
    size_t const dec_len =
        vj_aes_decrypt_padded(&ctx, ciphertext, enc_len, decrypted, sizeof(decrypted));
    REQUIRE_MESSAGE(dec_len == 16, "Decrypted length is 16");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, 16) == 0, "Padded roundtrip");
    
    (void)0;
}

#endif /* VJ_USE_LIBSODIUM */

// ============================================================================
// Random Tests
// ============================================================================

TEST_CASE("crypto_random_bytes") {
    uint8_t buffer[32];
    memset(buffer, 0, sizeof(buffer));
    
    REQUIRE_MESSAGE(vj_random_bytes(buffer, 32), "Random bytes generated");
    
    // Very unlikely to be all zeros
    int non_zero = 0;
    for (int i = 0; i < 32; i++) {
        if (buffer[i] != 0) non_zero++;
    }
    REQUIRE_MESSAGE(non_zero > 0, "Random bytes are not all zeros");
    
    (void)0;
}

TEST_CASE("crypto_random_uint32") {
    uint32_t const a = vj_random_uint32();
    uint32_t const b = vj_random_uint32();

    // Very unlikely to be equal
    bool const values_differ = a != b || (a == 0 && b == 0);
    REQUIRE_MESSAGE(values_differ, "Random uint32 values differ");
    
    (void)0;
}

TEST_CASE("crypto_random_uint64") {
    uint64_t const a = vj_random_uint64();
    uint64_t const b = vj_random_uint64();

    bool const values_differ = a != b || (a == 0 && b == 0);
    REQUIRE_MESSAGE(values_differ, "Random uint64 values differ");
    
    (void)0;
}

TEST_CASE("crypto_random_range") {
    // Test bounds
    for (int i = 0; i < 100; i++) {
        uint32_t const val = vj_random_range(10);
        REQUIRE_MESSAGE(val < 10, "Random range within bounds");
    }
    
    (void)0;
}

TEST_CASE("crypto_random_uuid") {
    char uuid[37];
    vj_random_uuid(uuid, sizeof(uuid));
    
    REQUIRE_MESSAGE(strlen(uuid) == 36, "UUID is 36 chars");
    REQUIRE_MESSAGE(uuid[8] == '-', "UUID dash at 8");
    REQUIRE_MESSAGE(uuid[13] == '-', "UUID dash at 13");
    REQUIRE_MESSAGE(uuid[18] == '-', "UUID dash at 18");
    REQUIRE_MESSAGE(uuid[23] == '-', "UUID dash at 23");
    REQUIRE_MESSAGE(uuid[14] == '4', "UUID version 4");
    
    (void)0;
}

TEST_CASE("crypto_nanoid_generate") {
    char* id = vj_nanoid_generate();
    REQUIRE_MESSAGE(id != nullptr, "nanoid generated");
    REQUIRE_MESSAGE(strlen(id) == 21, "nanoid is 21 chars");
    for (size_t i = 0; id[i] != '\0'; i++) {
        char const c = id[i];
        bool const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-';
        REQUIRE_MESSAGE(ok, "nanoid uses URL-safe alphabet");
    }
    free(id);
    (void)0;
}

TEST_CASE("crypto_uuid_v4_generate") {
    char* id = vj_uuid_v4_generate();
    REQUIRE_MESSAGE(id != nullptr, "uuid v4 generated");
    REQUIRE_MESSAGE(strlen(id) == 36, "uuid v4 is 36 chars");
    REQUIRE_MESSAGE(id[8] == '-', "uuid v4 dash at 8");
    REQUIRE_MESSAGE(id[14] == '4', "uuid v4 version nibble");
    free(id);
    (void)0;
}

TEST_CASE("crypto_crypto_random_create") {
    vj::CryptoRandomGuard rng;
    REQUIRE_MESSAGE(rng, "RNG created");
    
    uint8_t buffer[16];
    REQUIRE_MESSAGE(vj_crypto_random_bytes(rng.get(), buffer, 16), "RNG bytes generated");
    
    (void)0;
}

// ============================================================================
// Base64 Tests
// ============================================================================

TEST_CASE("crypto_base64_encode") {
    char output[32];
    
    REQUIRE_MESSAGE(vj_base64_encode((const uint8_t*)"", 0, output, sizeof(output)) != nullptr, "Empty encode");
    REQUIRE_MESSAGE(strcmp(output, "") == 0, "Empty base64");
    
    REQUIRE_MESSAGE(vj_base64_encode((const uint8_t*)"f", 1, output, sizeof(output)) != nullptr, "f encode");
    REQUIRE_MESSAGE(strcmp(output, "Zg==") == 0, "f base64");
    
    REQUIRE_MESSAGE(vj_base64_encode((const uint8_t*)"fo", 2, output, sizeof(output)) != nullptr, "fo encode");
    REQUIRE_MESSAGE(strcmp(output, "Zm8=") == 0, "fo base64");
    
    REQUIRE_MESSAGE(vj_base64_encode((const uint8_t*)"foo", 3, output, sizeof(output)) != nullptr, "foo encode");
    REQUIRE_MESSAGE(strcmp(output, "Zm9v") == 0, "foo base64");
    
    REQUIRE_MESSAGE(vj_base64_encode((const uint8_t*)"foobar", 6, output, sizeof(output)) != nullptr, "foobar encode");
    REQUIRE_MESSAGE(strcmp(output, "Zm9vYmFy") == 0, "foobar base64");
    
    (void)0;
}

TEST_CASE("crypto_base64_decode") {
    uint8_t output[32];
    size_t len;
    
    len = vj_base64_decode("", 0, output, sizeof(output));
    REQUIRE_MESSAGE(len == 0, "Empty decode length");
    
    len = vj_base64_decode("Zg==", 4, output, sizeof(output));
    REQUIRE_MESSAGE(len == 1, "f decode length");
    REQUIRE_MESSAGE(output[0] == 'f', "f decode value");
    
    len = vj_base64_decode("Zm8=", 4, output, sizeof(output));
    REQUIRE_MESSAGE(len == 2, "fo decode length");
    REQUIRE_MESSAGE(memcmp(output, "fo", 2) == 0, "fo decode value");
    
    len = vj_base64_decode("Zm9v", 4, output, sizeof(output));
    REQUIRE_MESSAGE(len == 3, "foo decode length");
    REQUIRE_MESSAGE(memcmp(output, "foo", 3) == 0, "foo decode value");
    
    len = vj_base64_decode("Zm9vYmFy", 8, output, sizeof(output));
    REQUIRE_MESSAGE(len == 6, "foobar decode length");
    REQUIRE_MESSAGE(memcmp(output, "foobar", 6) == 0, "foobar decode value");
    
    (void)0;
}

TEST_CASE("crypto_base64_alloc") {
    char* encoded = vj_base64_encode_alloc((const uint8_t*)"Hello, World!", 13);
    REQUIRE_MESSAGE(encoded != nullptr, "Base64 encode alloc");
    REQUIRE_MESSAGE(strcmp(encoded, "SGVsbG8sIFdvcmxkIQ==") == 0, "Base64 encoded string");
    
    size_t decoded_len;
    uint8_t* decoded = vj_base64_decode_alloc(encoded, &decoded_len);
    REQUIRE_MESSAGE(decoded != nullptr, "Base64 decode alloc");
    REQUIRE_MESSAGE(decoded_len == 13, "Decoded length");
    REQUIRE_MESSAGE(memcmp(decoded, "Hello, World!", 13) == 0, "Decoded value");
    
    free(encoded);
    free(decoded);
    (void)0;
}

// ============================================================================
// Hex Tests
// ============================================================================

TEST_CASE("crypto_hex_encode") {
    char output[32];
    uint8_t data[] = {0xde, 0xad, 0xbe, 0xef};
    
    REQUIRE_MESSAGE(vj_hex_encode(data, 4, output, sizeof(output)) != nullptr, "Hex encode");
    REQUIRE_MESSAGE(strcmp(output, "deadbeef") == 0, "Hex encoded");
    
    (void)0;
}

TEST_CASE("crypto_hex_decode") {
    uint8_t output[16];
    
    size_t len = vj_hex_decode("deadbeef", 8, output, sizeof(output));
    REQUIRE_MESSAGE(len == 4, "Hex decode length");
    REQUIRE_MESSAGE(output[0] == 0xde, "Hex decode byte 0");
    REQUIRE_MESSAGE(output[1] == 0xad, "Hex decode byte 1");
    REQUIRE_MESSAGE(output[2] == 0xbe, "Hex decode byte 2");
    REQUIRE_MESSAGE(output[3] == 0xef, "Hex decode byte 3");
    
    // Upper case
    len = vj_hex_decode("DEADBEEF", 8, output, sizeof(output));
    REQUIRE_MESSAGE(len == 4, "Hex decode uppercase length");
    REQUIRE_MESSAGE(output[0] == 0xde, "Hex decode uppercase byte 0");
    
    (void)0;
}

TEST_CASE("crypto_hex_alloc") {
    uint8_t data[] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef};
    
    char* encoded = vj_hex_encode_alloc(data, 8);
    REQUIRE_MESSAGE(encoded != nullptr, "Hex encode alloc");
    REQUIRE_MESSAGE(strcmp(encoded, "0123456789abcdef") == 0, "Hex encoded string");
    
    size_t decoded_len;
    uint8_t* decoded = vj_hex_decode_alloc(encoded, &decoded_len);
    REQUIRE_MESSAGE(decoded != nullptr, "Hex decode alloc");
    REQUIRE_MESSAGE(decoded_len == 8, "Decoded length");
    REQUIRE_MESSAGE(memcmp(decoded, data, 8) == 0, "Decoded value");
    
    free(encoded);
    free(decoded);
    (void)0;
}

// ============================================================================
// PBKDF2 / Argon2 Tests
// ============================================================================

static const uint8_t K_ARGON2_SALT[VJ_PWHASH_SALTBYTES] = {'s', 'a', 'l', 't', '_', '1', '6', 'b',
                                                           'y', 't', 'e', 's', '!', '!', '!', '!'};

TEST_CASE("crypto_pwhash_argon2id_interactive") {
    const uint8_t password[] = "password";
    uint8_t key1[32];
    uint8_t key2[32];

    REQUIRE_MESSAGE(vj_pwhash_argon2id_interactive(password, 8, K_ARGON2_SALT, sizeof(K_ARGON2_SALT), key1,
                                          sizeof(key1)), "Argon2id interactive");
    REQUIRE_MESSAGE(vj_pwhash_argon2id_interactive(password, 8, K_ARGON2_SALT, sizeof(K_ARGON2_SALT), key2,
                                          sizeof(key2)), "Argon2id repeat");
    REQUIRE_MESSAGE(memcmp(key1, key2, sizeof(key1)) == 0, "Argon2id deterministic");

    (void)0;
}

TEST_CASE("crypto_pbkdf2_maps_to_argon2id") {
    const uint8_t password[] = "password";
    uint8_t via_pbkdf2[32];
    uint8_t via_argon2[32];

    REQUIRE_MESSAGE(vj_pbkdf2(VJ_HASH_SHA256, password, 8, K_ARGON2_SALT, sizeof(K_ARGON2_SALT), 1,
                     via_pbkdf2, sizeof(via_pbkdf2)), "vj_pbkdf2 sodium path");
    REQUIRE_MESSAGE(vj_pwhash_argon2id_interactive(password, 8, K_ARGON2_SALT, sizeof(K_ARGON2_SALT),
                                          via_argon2, sizeof(via_argon2)), "direct Argon2id");
    REQUIRE_MESSAGE(memcmp(via_pbkdf2, via_argon2, sizeof(via_pbkdf2)) == 0, "vj_pbkdf2 maps to interactive Argon2id");

    (void)0;
}

TEST_CASE("crypto_pbkdf2_hmac_rfc6070") {
    const uint8_t password[] = "password";
    const uint8_t salt[] = "salt";
    uint8_t key[20];

    REQUIRE_MESSAGE(vj_pbkdf2_hmac(VJ_HASH_SHA1, password, 8, salt, 4, 1, key, 20), "RFC PBKDF2 via mbedTLS");

    char hex[41];
    vj_hex_encode(key, 20, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "0c60c80f961f0e71f3a9b524af6012062fe037a6") == 0, "RFC PBKDF2 vector");

    (void)0;
}

TEST_CASE("crypto_pbkdf2_hmac_iterations") {
    const uint8_t password[] = "password";
    const uint8_t salt[] = "salt";
    uint8_t key[20];

    REQUIRE_MESSAGE(vj_pbkdf2_hmac(VJ_HASH_SHA1, password, 8, salt, 4, 2, key, 20), "RFC PBKDF2 2 iterations");

    char hex[41];
    vj_hex_encode(key, 20, hex, sizeof(hex));
    REQUIRE_MESSAGE(strcmp(hex, "ea6c014dc72d6f8ccd1ed92ace1d41f0d8de8957") == 0, "RFC PBKDF2 2 iter");

    (void)0;
}

TEST_CASE("crypto_aead_xchacha20poly1305_roundtrip") {
    uint8_t key[VJ_XCHACHA20POLY1305_KEYBYTES] = {0x01};
    uint8_t nonce[VJ_XCHACHA20POLY1305_NONCEBYTES] = {0x02};
    const char* plaintext = "Hello, XChaCha20-Poly1305!";
    size_t const plaintext_len = strlen(plaintext);

    uint8_t ciphertext[128];
    size_t ciphertext_len = 0;
    REQUIRE_MESSAGE(vj_aead_xchacha20poly1305_encrypt(key, nonce, nullptr, 0,
                                             (const uint8_t*)plaintext, plaintext_len,
                                             ciphertext, sizeof(ciphertext), &ciphertext_len), "XChaCha encrypt");
    REQUIRE_MESSAGE(ciphertext_len == plaintext_len + VJ_XCHACHA20POLY1305_TAG_SIZE, "XChaCha ciphertext size");

    uint8_t decrypted[128];
    size_t decrypted_len = 0;
    REQUIRE_MESSAGE(vj_aead_xchacha20poly1305_decrypt(key, nonce, nullptr, 0,
                                             ciphertext, ciphertext_len,
                                             decrypted, sizeof(decrypted), &decrypted_len), "XChaCha decrypt");
    REQUIRE_MESSAGE(decrypted_len == plaintext_len, "XChaCha plaintext size");
    REQUIRE_MESSAGE(memcmp(decrypted, plaintext, plaintext_len) == 0, "XChaCha roundtrip");

    (void)0;
}

TEST_CASE("crypto_ed25519_sign_verify") {
    uint8_t pk[VJ_ED25519_PUBLICKEYBYTES];
    uint8_t sk[VJ_ED25519_SECRETKEYBYTES];
    const uint8_t message[] = "ed25519 detached signature";
    size_t const message_len = sizeof(message) - 1;

    REQUIRE_MESSAGE(vj_ed25519_keypair(pk, sk), "Ed25519 keypair");

    uint8_t sig[VJ_ED25519_SIGNATUREBYTES];
    REQUIRE_MESSAGE(vj_ed25519_sign(sig, message, message_len, sk), "Ed25519 sign");
    REQUIRE_MESSAGE(vj_ed25519_verify(sig, message, message_len, pk), "Ed25519 verify");

    uint8_t tampered[64];
    memcpy(tampered, message, message_len);
    tampered[0] ^= 0x01;
    REQUIRE_MESSAGE(!vj_ed25519_verify(sig, tampered, message_len, pk), "Ed25519 tampered message rejected");

    (void)0;
}

TEST_CASE("crypto_ed25519_seed_keypair") {
    uint8_t seed[VJ_ED25519_SEEDBYTES];
    vj_random_bytes(seed, sizeof(seed));

    uint8_t pk1[VJ_ED25519_PUBLICKEYBYTES];
    uint8_t sk1[VJ_ED25519_SECRETKEYBYTES];
    uint8_t pk2[VJ_ED25519_PUBLICKEYBYTES];
    uint8_t sk2[VJ_ED25519_SECRETKEYBYTES];

    REQUIRE_MESSAGE(vj_ed25519_seed_keypair(pk1, sk1, seed), "Ed25519 seed keypair 1");
    REQUIRE_MESSAGE(vj_ed25519_seed_keypair(pk2, sk2, seed), "Ed25519 seed keypair 2");
    REQUIRE_MESSAGE(memcmp(pk1, pk2, sizeof(pk1)) == 0, "Seed keypair public key stable");
    REQUIRE_MESSAGE(memcmp(sk1, sk2, sizeof(sk1)) == 0, "Seed keypair secret key stable");

    (void)0;
}

TEST_CASE("crypto_jwt_eddsa_sign_validate") {
    static const char k_payload[] =
        "{\"sub\":\"eddsa-user\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800}";

    uint8_t pk[VJ_ED25519_PUBLICKEYBYTES];
    uint8_t sk[VJ_ED25519_SECRETKEYBYTES];
    REQUIRE_MESSAGE(vj_ed25519_keypair(pk, sk), "Ed25519 keypair");

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_eddsa(sk, nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "EdDSA JWT sign");
    REQUIRE_MESSAGE(vj_jwt_verify_eddsa(pk, jwt, jwt_len), "EdDSA JWT verify");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_eddsa(pk, jwt, jwt_len, &opts) == VJ_JWT_OK, "EdDSA JWT validate claims");

    (void)0;
}

TEST_CASE("crypto_jwt_eddsa_empty_payload_roundtrip") {
    static const char k_payload[] = "{}";

    uint8_t pk[VJ_ED25519_PUBLICKEYBYTES];
    uint8_t sk[VJ_ED25519_SECRETKEYBYTES];
    REQUIRE_MESSAGE(vj_ed25519_keypair(pk, sk), "Ed25519 keypair");

    char jwt[1024];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_eddsa(sk, nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "EdDSA JWT sign empty payload");
    REQUIRE_MESSAGE(vj_jwt_verify_eddsa(pk, jwt, jwt_len), "EdDSA JWT verify empty payload");

    (void)0;
}

// ============================================================================
// RSA Tests (mbedTLS tier A)
// ============================================================================

#ifdef VJ_USE_MBEDTLS

static size_t rsa_test_hex_decode(const char* hex, uint8_t* out, size_t out_cap) {
    size_t const hex_len = strlen(hex);
    if (hex_len % 2 != 0 || hex_len / 2 > out_cap) {
        return 0;
    }
    return vj_hex_decode(hex, hex_len, out, out_cap);
}

TEST_CASE("crypto_rsa_public_from_raw") {
    static const char k_modulus_hex[] =
        "b38ac65c8141f7f5c96e14470e851936a67bf94cc6821a39ac12c05f7c0b06d9"
        "e6ddba2224703b02e25f31452f9c4a8417b62675fdc6df46b94813bc7b9769a"
        "892c482b830bfe0ad42e46668ace68903617faf6681f4babf1cc8e4b0420d3c7"
        "f61dc45434c6b54e2c3ee0fc07908509d79c9826e673bf8363255adb0add2401"
        "039a7bcd1b4ecf0fbe6ec8369d2da486eec59559dd1d54c9b24190965eafbdab"
        "203b35255765261cd0909acf93c3b8b8428cbb448de4715d1b813d0c94829c22"
        "9543d391ce0adab5351f97a3810c1f73d7b1458b97daed4209c50e16d064d2d5b"
        "fda8c23893d755222793146d0a78c3d64f35549141486c3b0961a7b4c1a2034f";
    static const uint8_t k_exponent[] = {0x03};

    uint8_t modulus[256];
    size_t const modulus_len = rsa_test_hex_decode(k_modulus_hex, modulus, sizeof(modulus));
    REQUIRE_MESSAGE(modulus_len == 256, "RSA modulus decode");

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    REQUIRE_MESSAGE(vj_rsa_public_from_raw(&key, modulus, modulus_len, k_exponent, sizeof(k_exponent)), "RSA public import");
    REQUIRE_MESSAGE(vj_rsa_modulus_bytes(&key) == 256, "RSA modulus bytes");
    vj_rsa_public_key_free(&key);

    (void)0;
}

TEST_CASE("crypto_rsa_verify_sha256_pkcs1_2048") {
    static const char k_modulus_hex[] =
        "b38ac65c8141f7f5c96e14470e851936a67bf94cc6821a39ac12c05f7c0b06d9"
        "e6ddba2224703b02e25f31452f9c4a8417b62675fdc6df46b94813bc7b9769a"
        "892c482b830bfe0ad42e46668ace68903617faf6681f4babf1cc8e4b0420d3c7"
        "f61dc45434c6b54e2c3ee0fc07908509d79c9826e673bf8363255adb0add2401"
        "039a7bcd1b4ecf0fbe6ec8369d2da486eec59559dd1d54c9b24190965eafbdab"
        "203b35255765261cd0909acf93c3b8b8428cbb448de4715d1b813d0c94829c22"
        "9543d391ce0adab5351f97a3810c1f73d7b1458b97daed4209c50e16d064d2d5b"
        "fda8c23893d755222793146d0a78c3d64f35549141486c3b0961a7b4c1a2034f";
    static const char k_hash_hex[] =
        "8cfd7c2f07a94aea1ff222dc9b80c58a946c975470ff2d2d3fbdb45eac1efa5c";
    static const char k_sig_hex[] =
        "5aee2b9dbc02a6a2d87ff64a64165dc0b9ce70c79bab2d287939e2601c3223e0"
        "493988d5468731ae4edc7d5f5d449335c204fdb0e192c1915c9d694d3a61c3be1"
        "4df79c4b34d6ac73707829024d263c94f9107fa93f3783de3965522336e18d1e0"
        "1a142b5103451bb97839eaf2f44703a63050a36b78aef4072ea1a8daaaf1a2918"
        "fc03ee957a9c09efdc7287bcb4d6aec4723290294b249b3e3dc63157b560ad9c8"
        "67323a73ebeb360cc9e482111643b0d86c4e33dcf170155590f0eba7d170789e8"
        "4de336b7fe2f6cf485ddca94607a4ff379fc49d375c730249dd1a210e7dccd762"
        "d1c23c7532e769c6aa88e38e8654ff90f7b34df4c07ba90e89099ec1ed";
    static const uint8_t k_exponent[] = {0x03};

    uint8_t modulus[256];
    uint8_t hash[32];
    uint8_t sig[256];
    REQUIRE_MESSAGE(rsa_test_hex_decode(k_modulus_hex, modulus, sizeof(modulus)) == 256, "modulus");
    REQUIRE_MESSAGE(rsa_test_hex_decode(k_hash_hex, hash, sizeof(hash)) == 32, "hash");
    REQUIRE_MESSAGE(rsa_test_hex_decode(k_sig_hex, sig, sizeof(sig)) == 256, "signature");

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    REQUIRE_MESSAGE(vj_rsa_public_from_raw(&key, modulus, 256, k_exponent, sizeof(k_exponent)), "import");
    REQUIRE_MESSAGE(vj_rsa_verify_sha256_pkcs1(&key, hash, sig, 256), "RSA-SHA256 verify");
    REQUIRE_MESSAGE(!vj_rsa_verify_sha256_pkcs1(&key, hash, sig, 255), "bad sig len rejected");

    uint8_t bad_hash[32];
    memcpy(bad_hash, hash, sizeof(bad_hash));
    bad_hash[0] ^= 0x01;
    REQUIRE_MESSAGE(!vj_rsa_verify_sha256_pkcs1(&key, bad_hash, sig, 256), "bad hash rejected");

    vj_rsa_public_key_free(&key);
    (void)0;
}

TEST_CASE("crypto_rsa_verify_rs256_rejects_wrong_message") {
    static const char k_modulus_hex[] =
        "b38ac65c8141f7f5c96e14470e851936a67bf94cc6821a39ac12c05f7c0b06d9"
        "e6ddba2224703b02e25f31452f9c4a8417b62675fdc6df46b94813bc7b9769a"
        "892c482b830bfe0ad42e46668ace68903617faf6681f4babf1cc8e4b0420d3c7"
        "f61dc45434c6b54e2c3ee0fc07908509d79c9826e673bf8363255adb0add2401"
        "039a7bcd1b4ecf0fbe6ec8369d2da486eec59559dd1d54c9b24190965eafbdab"
        "203b35255765261cd0909acf93c3b8b8428cbb448de4715d1b813d0c94829c22"
        "9543d391ce0adab5351f97a3810c1f73d7b1458b97daed4209c50e16d064d2d5b"
        "fda8c23893d755222793146d0a78c3d64f35549141486c3b0961a7b4c1a2034f";
    static const char k_hash_hex[] =
        "8cfd7c2f07a94aea1ff222dc9b80c58a946c975470ff2d2d3fbdb45eac1efa5c";
    static const char k_sig_hex[] =
        "5aee2b9dbc02a6a2d87ff64a64165dc0b9ce70c79bab2d287939e2601c3223e0"
        "493988d5468731ae4edc7d5f5d449335c204fdb0e192c1915c9d694d3a61c3be1"
        "4df79c4b34d6ac73707829024d263c94f9107fa93f3783de3965522336e18d1e0"
        "1a142b5103451bb97839eaf2f44703a63050a36b78aef4072ea1a8daaaf1a2918"
        "fc03ee957a9c09efdc7287bcb4d6aec4723290294b249b3e3dc63157b560ad9c8"
        "67323a73ebeb360cc9e482111643b0d86c4e33dcf170155590f0eba7d170789e8"
        "4de336b7fe2f6cf485ddca94607a4ff379fc49d375c730249dd1a210e7dccd762"
        "d1c23c7532e769c6aa88e38e8654ff90f7b34df4c07ba90e89099ec1ed";
    static const uint8_t k_exponent[] = {0x03};
    static const uint8_t k_wrong_msg[] = "not the signed jwt payload";

    uint8_t modulus[256];
    uint8_t hash[32];
    uint8_t sig[256];
    REQUIRE_MESSAGE(rsa_test_hex_decode(k_modulus_hex, modulus, sizeof(modulus)) == 256, "modulus");
    REQUIRE_MESSAGE(rsa_test_hex_decode(k_hash_hex, hash, sizeof(hash)) == 32, "hash");
    REQUIRE_MESSAGE(rsa_test_hex_decode(k_sig_hex, sig, sizeof(sig)) == 256, "signature");

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    REQUIRE_MESSAGE(vj_rsa_public_from_raw(&key, modulus, 256, k_exponent, sizeof(k_exponent)), "import");
    REQUIRE_MESSAGE(vj_rsa_verify_sha256_pkcs1(&key, hash, sig, 256), "baseline verify");
    REQUIRE_MESSAGE(!vj_rsa_verify_rs256(&key, k_wrong_msg, sizeof(k_wrong_msg) - 1, sig, 256), "RS256 wrong message rejected");

    vj_rsa_public_key_free(&key);
    (void)0;
}

TEST_CASE("crypto_rsa_public_from_spki_der_and_pem") {
    static const char k_spki_hex[] =
        "30820122300d06092a864886f70d01010105000382010f003082010a0282010100"
        "ad2667c2fa715a43e9b11d58a7bf43dbbb3689713f74a2522b4b065a8dcf3e8aa18"
        "caf8ac17ba3709d05afd7c5dcdf234d28ad3df2de39821cd05f8323682630ffcd3d"
        "bc008ac02f6ea1e4b133913e1a885d5382dd0c8ae492a53f4fd8c18673fa515e1fb"
        "035927a110d4373eb0c9e2f4b0e711c654e90aadd6741dbcb9db1ccff0dc3bda77f"
        "87212a8b3ee52a85acad17e5a0505207d378b95ec1c84a320676dd86da274e389fd"
        "3c822331e57b6e9537da70b4f074f40d5529fe8eddcc6e3b98d2f39984c465ec4a4"
        "c7240084b7621eda0538279e7e1bf0ea032e4fa88062da20add387ad47b1ed97579"
        "1746cc6fede3fe6423db1f2e0408471ee6c16429e910203010001";
    static const char k_pem[] =
        "-----BEGIN PUBLIC KEY-----\n"
        "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEArSZnwvpxWkPpsR1Yp79D\n"
        "27s2iXE/dKJSK0sGWo3PPoqhjK+KwXujcJ0Fr9fF3N8jTSitPfLeOYIc0F+DI2gm\n"
        "MP/NPbwAisAvbqHksTORPhqIXVOC3QyK5JKlP0/YwYZz+lFeH7A1knoRDUNz6wye\n"
        "L0sOcRxlTpCq3WdB28udscz/DcO9p3+HISqLPuUqhaytF+WgUFIH03i5XsHISjIG\n"
        "dt2G2idOOJ/TyCIzHle26VN9pwtPB09A1VKf6O3cxuO5jS85mExGXsSkxyQAhLdi\n"
        "HtoFOCeefhvw6gMuT6iAYtogrdOHrUex7ZdXkXRsxv7eP+ZCPbHy4ECEce5sFkKe\n"
        "kQIDAQAB\n"
        "-----END PUBLIC KEY-----\n";

    uint8_t spki[512];
    size_t const spki_len = rsa_test_hex_decode(k_spki_hex, spki, sizeof(spki));
    REQUIRE_MESSAGE(spki_len == 294, "SPKI DER length");

    VjRSAPublicKey key_der;
    VjRSAPublicKey key_pem;
    vj_rsa_public_key_init(&key_der);
    vj_rsa_public_key_init(&key_pem);

    REQUIRE_MESSAGE(vj_rsa_public_from_spki_der(&key_der, spki, spki_len), "SPKI DER import");
    REQUIRE_MESSAGE(vj_rsa_modulus_bytes(&key_der) == 256, "SPKI DER modulus bytes");
    REQUIRE_MESSAGE(vj_rsa_public_from_pem(&key_pem, k_pem), "PEM import");
    REQUIRE_MESSAGE(vj_rsa_modulus_bytes(&key_pem) == 256, "PEM modulus bytes");

    vj_rsa_public_key_free(&key_der);
    vj_rsa_public_key_free(&key_pem);
    (void)0;
}

TEST_CASE("crypto_rsa_public_from_jwk_base64url") {
    static const char k_n[] =
        "s4rGXIFB9_XJbhRHDoUZNqZ7-UzGgho5rBLAX3wLBtnm3boiJHA7AuJfMUUvnEqEF7Ymdf3G30a5SBO8e5dpq"
        "JLEgrgwv-CtQuRmaKzmiQNhf69mgfS6vxzI5LBCDTx_YdxFQ0xrVOLD7g_AeQhQnXnJgm5nO_g2MlWtsK3SQ"
        "BA5p7zRtOzw--bsg2nS2khu7FlVndHVTJskGQll6vvasgOzUlV2UmHNCQms-Tw7i4Qoy7RI3kcV0bgT0MlI"
        "KcIpVD05HOCtq1NR-Xo4EMH3PXsUWLl9rtQgnFDhbQZNLVv9qMI4k9dVIieTFG0KeMPWTzVUkUFIbDsJYae"
        "0waIDTw";
    static const char k_e[] = "Aw";

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    REQUIRE_MESSAGE(vj_rsa_public_from_jwk_base64url(&key, k_n, strlen(k_n), k_e, strlen(k_e)), "JWK base64url import");
    REQUIRE_MESSAGE(vj_rsa_modulus_bytes(&key) == 256, "JWK modulus bytes");
    vj_rsa_public_key_free(&key);
    (void)0;
}

TEST_CASE("crypto_jwt_verify_rs256") {
    static const char k_pem[] =
        "-----BEGIN PUBLIC KEY-----\n"
        "MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEArSZnwvpxWkPpsR1Yp79D\n"
        "27s2iXE/dKJSK0sGWo3PPoqhjK+KwXujcJ0Fr9fF3N8jTSitPfLeOYIc0F+DI2gm\n"
        "MP/NPbwAisAvbqHksTORPhqIXVOC3QyK5JKlP0/YwYZz+lFeH7A1knoRDUNz6wye\n"
        "L0sOcRxlTpCq3WdB28udscz/DcO9p3+HISqLPuUqhaytF+WgUFIH03i5XsHISjIG\n"
        "dt2G2idOOJ/TyCIzHle26VN9pwtPB09A1VKf6O3cxuO5jS85mExGXsSkxyQAhLdi\n"
        "HtoFOCeefhvw6gMuT6iAYtogrdOHrUex7ZdXkXRsxv7eP+ZCPbHy4ECEce5sFkKe\n"
        "kQIDAQAB\n"
        "-----END PUBLIC KEY-----\n";
    static const char k_jwt[] =
        "eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCJ9.e30."
        "qmaKqbF2Q87mxWSZefBe2g5x4NNiv571XdmetHwNt-TrLf0d2LjIpCKEqGgGT1FMlyWMlmelz2OZzfUca9"
        "bjglJol6Krgc_0wMo-7rTFqGWLOHbmV7kCmG372BSS1TY4dI87eQ6aRwUVQqE2Js0xrBpUM_AvOBKp1i_6"
        "80tYgtQGdhvVrcO_whCb7hx-929eCBrXoEMxJ196i7dfw1b4yGLw92Iops8uneh38srQYGLdL6oGOYO0xx"
        "mCOUwmgZe2vgjArm3K-NHexQfqttnk5Zpri0Q7cYtbxsBigz1T5D4tTUo-YvIu7a9UqazsjmKsbqq0tcZ"
        "nvVDSPN29-pWhvg";
    static const char k_jwt_bad[] =
        "eyJhbGciOiJSUzI1NiIsInR5cCI6IkpXVCJ9.e30.not-a-valid-signature";

    VjRSAPublicKey key;
    vj_rsa_public_key_init(&key);
    REQUIRE_MESSAGE(vj_rsa_public_from_pem(&key, k_pem), "PEM import for JWT");
    REQUIRE_MESSAGE(vj_jwt_verify_rs256(&key, k_jwt, strlen(k_jwt)), "JWT RS256 verify");
    REQUIRE_MESSAGE(!vj_jwt_verify_rs256(&key, k_jwt_bad, strlen(k_jwt_bad)), "JWT bad sig rejected");
    REQUIRE_MESSAGE(!vj_jwt_verify_rs256(&key, "no.dots.here", 12), "JWT extra dot rejected");

    vj_rsa_public_key_free(&key);
    (void)0;
}

static const char K_TEST_PKCS8_PEM[] =
    "-----BEGIN PRIVATE KEY-----\n"
    "MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQCp7kzXG4jR501s\n"
    "9+d69yaT5oYzY0SVSesATBRmZNGA+VEE3Um1yYmhz9FXnm4Lzrm+4YzrHRzmn+4J\n"
    "mpeRTf6rIZwyG+3uxCItQbZY6tgwSCyhR8P3GyTTrVQ3Xv5i0WiqYE8mBEnBMDJu\n"
    "J/2L1gf8GXiZhwnmspSpwDdNFyS5ox7zPxdTcf/inOHL6Awg7Hjk0bSnuAQ+96yX\n"
    "6hrX9hslEnYVbRt2R406Cv4eGjPGpKM1HVM8OuH1oBAcjchRtpHvy91Blpflt8O8\n"
    "2d8VHyocew8VwO0ezjhUE8yuarlidSNAfBsiEL4b/hbBdrZXeXZNwKc3JFtki/9N\n"
    "rZgJuSVrAgMBAAECggEAOC6Auiew0xEhkJLftdBrsT9ohCngPWlcaFM+9WGEwJrt\n"
    "NeoBmjghKF3gjRLkuEOnNpw0rnEIIpmipgs17ET4m1S34vtH7YZr9EGDC5/NTR03\n"
    "oDTtbc/MG631J39hJIOukpHX6S5GwjfwnGndUnO3XRqAvGWgmOTW8M6LmhG6QyNI\n"
    "eY7DtBZ3D4eT04BEwwbFnJOEAi2xWm0FToSkzbH9NFz2zFoY02EzAPh/0a1qQbMv\n"
    "e/UNe/qB26PNbeKRkri5Kc6mAFpm6MpY6R/YNqLAIk/QiXKiaAIO+EbSMxC6k21E\n"
    "sR+qA91LlE5goDwfUyFifffj/whxV1nhM6SUE4RFjQKBgQDe+P/LZrauKxZrYicy\n"
    "Yf/9Tsad1jsqrpPI7oG+gfJOTWg0sLGcgYmeN7vy+ciyIpqnpb1FxfAFHtDMbkC7\n"
    "7/r1GKOR8mUH9W+rtUcfb63emcw+/IJV0AxOW92vISBKGe+5YSp7+3maKDRrePgl\n"
    "zlz6UEg50UyFtDiLOusOuTRxJwKBgQDDGfw4WuRi2sF3z+8CJj0wXLvGRg0ptxFe\n"
    "/1IM4GfTmK7/SoczcPCvoDWYveFTDZsoDCh810+SpUAAao9iP88GpI5oL12Fw3//\n"
    "7vEm3h0BCk0X6BqrYqwFaWUdkivSD2dZXLxrzX8J5K1O4hjtCyNUY2GpDudWX58a\n"
    "kaqq6kGMHQKBgB7pqp0Kin0vIBaXLxP/HjyCNWsgjmdmeLq8xmQhI/TTKoVTkew+\n"
    "0VOMKpSPKNH5ljNz+P+5Z4NuOEh/aJ4lsUdVuSe80WD/GBJYOZoUI6je7cA1xeQb\n"
    "yfj7J4rmLtHXMrMi038I6F0FAe98f/rN13oksz7A07kduVEkQ/5wkuK1AoGAZlJD\n"
    "gD7TFrFJ1A9ed08cujd4V3U3xA/58UuQeaZbbZLe/I7Wt3jdEg7A7TlwagFxxSAT\n"
    "P94gInW+SjmYt1tltUMqWKO2tcehYtWq7cqBhaEka4xUKFxYgYIUAN0/VCy19Bz5\n"
    "yMP+g27GId/cWL2FquVwO5zQYPFHXUTWMEspU1UCgYEA3V73fcarZ+ej4IadenAQ\n"
    "vZK0GP2absD1/M8oDsbTJLcyEFFF8Utg9pJV2D3WUmCmUUGCte4YaXHkpKYGipUF\n"
    "mTo9hstm82fbaPFiKZUxrIPZgjJI3AfThaAqn+eueZY1Pc/8sG9LlACfKdJORPbv\n"
    "kKuSi4jYh+BmoSWklL0dCyc=\n"
    "-----END PRIVATE KEY-----\n";

TEST_CASE("crypto_rsa_pkcs8_sign_verify_roundtrip") {
    static const uint8_t k_msg[] = "legacy rs256 signing input";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    uint8_t sig[512];
    size_t sig_len = 0;
    REQUIRE_MESSAGE(vj_rsa_sign_rs256(&priv, k_msg, sizeof(k_msg) - 1, sig, sizeof(sig), &sig_len), "RS256 sign");
    REQUIRE_MESSAGE(sig_len == 256, "signature length");
    REQUIRE_MESSAGE(vj_rsa_verify_rs256(&pub, k_msg, sizeof(k_msg) - 1, sig, sig_len), "RS256 verify");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_jwt_sign_and_validate_claims") {
    static const char k_payload[] =
        "{\"sub\":\"user-42\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800,\"nbf\":1000000000}";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_rs256(&priv, nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "JWT sign");
    REQUIRE_MESSAGE(jwt_len > 0, "JWT length");
    REQUIRE_MESSAGE(vj_jwt_verify_rs256(&pub, jwt, jwt_len), "JWT verify");

    VjJwtValidationOptions opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_rs256(&pub, jwt, jwt_len, &opts) == VJ_JWT_OK, "JWT validate claims");

    opts.expected_aud = "other-audience";
    REQUIRE_MESSAGE(vj_jwt_validate_rs256(&pub, jwt, jwt_len, &opts) == VJ_JWT_ERR_AUDIENCE, "JWT wrong aud rejected");

    opts.expected_aud = "my-api";
    opts.expected_iss = "https://wrong.example";
    REQUIRE_MESSAGE(vj_jwt_validate_rs256(&pub, jwt, jwt_len, &opts) == VJ_JWT_ERR_ISSUER, "JWT wrong iss rejected");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_jwt_validate_expired") {
    static const char k_payload[] =
        "{\"sub\":\"expired\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":1}";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_rs256(&priv, nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "JWT sign expired payload");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_rs256(&pub, jwt, jwt_len, &opts) == VJ_JWT_ERR_EXPIRED, "expired JWT rejected");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_rsa_oaep_sha256_roundtrip") {
    static const uint8_t k_plain[] = "oaep roundtrip payload";
    static const uint8_t k_label[] = "vj-test-label";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    size_t const modulus = vj_rsa_modulus_bytes(&pub);
    REQUIRE_MESSAGE(modulus > 0, "modulus bytes");

    std::vector<uint8_t> ciphertext(modulus);
    std::vector<uint8_t> plaintext(modulus);

    REQUIRE_MESSAGE(vj_rsa_oaep_sha256_encrypt(&pub, k_label, sizeof(k_label) - 1,
                                      k_plain, sizeof(k_plain) - 1,
                                      ciphertext.data(), modulus), "OAEP encrypt");
    size_t plain_len = 0;
    REQUIRE_MESSAGE(vj_rsa_oaep_sha256_decrypt(&priv, k_label, sizeof(k_label) - 1,
                                      ciphertext.data(), modulus,
                                      plaintext.data(), modulus, &plain_len), "OAEP decrypt");
    REQUIRE_MESSAGE(plain_len == sizeof(k_plain) - 1, "plaintext length");
    REQUIRE_MESSAGE(memcmp(plaintext.data(), k_plain, plain_len) == 0, "plaintext match");
    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_rsa_oaep_sha256_negative_cases") {
    static const uint8_t k_plain[] = "oaep negative-case payload";
    static const uint8_t k_label[] = "vj-test-label";
    static const char k_other_rsa_pkcs8_pem[] =
        "-----BEGIN PRIVATE KEY-----\n"
        "MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQC4CfaUZ3H1iElP\n"
        "6eToZVf3t/tQtT5nzvzUcmHBTGr7Q7MBly921CNsaatQ9S4U+EqESTRPwd1UAeU5\n"
        "bvE8Cdjb9BEDrPGe6mE2arSI2poTB9T3ywXhJqmHXbBIe3PPz7MgHon8pf4NeY49\n"
        "IHTSouPtNMgh7MFP7Om/3XZgslpn606I0ki0NkpZjfVhIeiLJMtXXolRWsCJCg/k\n"
        "XfYSgw/RIKwIy1BjyaXbiRpLY2eYgJxJA4lp6jR0ZlVhZxoFVhTG77QLa2PrPIR2\n"
        "yjbAkFFT6R7W/ZSsZH6Q3jO5hrWqoTfKPs7dRchtuhP82Q8lrN1vp/i1AtWHaSP6\n"
        "xE2Y1PalAgMBAAECggEACiO8YuVHJU62sVEy5C3vOI35qfLuZwRDsEXEBoUaENFk\n"
        "S6ZjflHGSNsSjgGQIiYi3uJ0oB9PfSkkkrM+1b66JLYv+MqevlFt/TRIUZDvs7Q3\n"
        "Atb78jFx3iwmgfvRP+YS2aZtFk8j7eSgVlRTM2a3lZJWo23aobdtEn3WX5H8AqUf\n"
        "kR6IUchdGaYLYL347lrU6M7+zOmhb1mlWXjKNQMwMUYBrFgNTyEwuJ7diQ4oZKuT\n"
        "3GUyy7V22DEnlnGJ0RPsuADtB1QlxoAAWaoYY5/SHHjgfN0X8hDAqhb+cu0prt0K\n"
        "gRuJd6+KNxv42ys5qT6VHyDD+0vgaH37+pC4Z8OjYQKBgQDca+nXNeXKJTMVhU4O\n"
        "heYc5c5yx9oMv7OjbZ/i4gFMXPDjADvCm/OnPHOv9Sym+xttHi7+9+nkZKWXb5Af\n"
        "bpxHOAt+kxyIUhV4foT4GBRkntH4vMC6OFI8ZsPTpF26KSnQ4MNMo1cn1BF9+GjX\n"
        "t8f5Gvwig53FooF9G9NtHi/iIQKBgQDVvqz2jJr9KfCzYmxF5/rvoCsQ/urCyHad\n"
        "lrnYAKO1s7veWWxb8XQzEJ92kpIuSmjZ4JOebYQg8BQiofHm9YlgGDacAgSDLR4f\n"
        "wbeekcgJQlKnbHUgIuChW6sPflBOXhbmSj1Oj2+wYesXk3RSsTaqiGZ9Q1McK0e4\n"
        "+22pccwMBQKBgB67CNoRUJ0zPIEGmdBaiK+Etpi4FkVqwK/LS9xE6CtuVcNAOBS0\n"
        "y26IdhSVGQmavsMizyiLBdfq1E9dpXlMYYtoW+nktrimwQmQkhdIvCcfIWUNY81S\n"
        "ptx281xhcRPQQ100yOW5bCBIZ7vpUyyoGcA4K+jf8rIoKud3Zq2y5LghAoGAe2qC\n"
        "kkVzhHRAAEP3QpIE6XGxDDo0sU1wd+O84QTVgigKdQNrNtd/AbE6cguFjmb2jb9H\n"
        "XTXdEeutpKWfeH0T2kGA3qmnk1psx2diL5P7TaVW9kcAhhK9Y037wpFrqyRW0pfR\n"
        "OFhH5C9VwCIrC0g5yVPC4dcK2PwAiMXcdvc3G0UCgYEApx1Bug2Ux7bCAFAa9CSH\n"
        "7zcs+FyxWDzT+zO6VTbFKoMoDCUV14bxiBfeeYXc4wYsGIWZIRso65LsJ4yvVlTz\n"
        "3oxZ2HVP1XBgsijgpQ/R202b+CEO0UfwKzjkKwYXNK3pLLA+tx/LOXw3hl/IL40F\n"
        "4WaeEyE9QG+8N8VLy7HIvu4=\n"
        "-----END PRIVATE KEY-----\n";

    VjRSAPrivateKey priv;
    VjRSAPrivateKey wrong_priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_private_key_init(&wrong_priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");
    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&wrong_priv, k_other_rsa_pkcs8_pem, nullptr), "other RSA PKCS#8 import");

    size_t const modulus = vj_rsa_modulus_bytes(&pub);
    std::vector<uint8_t> ciphertext(modulus);
    std::vector<uint8_t> plaintext(modulus);
    size_t plain_len = 0;

    REQUIRE_MESSAGE(vj_rsa_oaep_sha256_encrypt(&pub, k_label, sizeof(k_label) - 1,
                                      k_plain, sizeof(k_plain) - 1,
                                      ciphertext.data(), modulus), "OAEP encrypt");

    REQUIRE_MESSAGE(!vj_rsa_oaep_sha256_decrypt(&wrong_priv, k_label, sizeof(k_label) - 1,
                                        ciphertext.data(), modulus,
                                        plaintext.data(), modulus, &plain_len), "wrong key decrypt rejected");

    plain_len = 0;
    REQUIRE_MESSAGE(!vj_rsa_oaep_sha256_decrypt(&priv, (const uint8_t*)"wrong-label", 11,
                                        ciphertext.data(), modulus,
                                        plaintext.data(), modulus, &plain_len), "wrong label decrypt rejected");

    ciphertext[0] ^= 0x01;
    plain_len = 0;
    REQUIRE_MESSAGE(!vj_rsa_oaep_sha256_decrypt(&priv, k_label, sizeof(k_label) - 1,
                                        ciphertext.data(), modulus,
                                        plaintext.data(), modulus, &plain_len), "corrupted ciphertext rejected");

    vj_rsa_private_key_free(&priv);
    vj_rsa_private_key_free(&wrong_priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

static const char K_TEST_ENC_PKCS8_PEM[] =
    "-----BEGIN ENCRYPTED PRIVATE KEY-----\n"
    "MIIFNTBfBgkqhkiG9w0BBQ0wUjAxBgkqhkiG9w0BBQwwJAQQo1VLt3HML5soq9ot\n"
    "vfuDpgICCAAwDAYIKoZIhvcNAgkFADAdBglghkgBZQMEASoEEFrG8NozTHCdOhTN\n"
    "yVcofq0EggTQido1YnO9wU3ROvvf955scSNuBbEjiznKm++scI9BAzc50MP8pzZ/\n"
    "lPhEEP8Wb4nFh08YpEC2R6sD5KvYsB5a4lusd0laNUoFtwwnLwAg+NM87c2J+ba4\n"
    "+gv37J1bO4Sc5VE0xxCjwwGOYiAoQRLkoOq47aDfPCS/n8C4tNbXG0pCTf2FLxz6\n"
    "8L+4y14j0yTfHiOzaxPGJm5WRopKRf5uZ53f7PTdRbfIqy8OCy1W4LbkLtADN4O4\n"
    "DE04uIyG88uLmE6l2Z1Rh7gOO3tbiwDW8HMEa87aFMBZS+DUzYfk05PHsRYW+TfT\n"
    "B7YztPlgWTRyqP4PithKpZgyb5P3YCmAHpuFMzhZ8T+vinr4KGNetBUen4uyHAfu\n"
    "8uVb/BKlarznQDXvhNgKGSTYIiQetl6mZ5QUFSYkw6k4B7C/rDGlYYkBDPg0vCjK\n"
    "iEZFaJnoMDUW8DREFgPbz+5peUij+sVgqmMabI3b2eQQ6QVUcFRYoeKS8FN2i1nO\n"
    "OtibG3rpL2TE0eBnkGQi5m4spLug2x/l0bx5K4u22hSVmnSzw3roibn0RP06AXFu\n"
    "8KvDx48cJdTsgXrRo3t2PAqTqH0Aw7LGLTbgLSMnn8SJNJ+8ToGXgNne5y4SNc78\n"
    "nVvyuWBniPUPcY3ZBTvs/13OoAPc0qiAnPJUn/R1NL+GyTk05Mt/tACL8BfYdlyl\n"
    "kSg6FwcYam9Ki6SGygEs3uVY9NKA/QNOrIJt/sX/Opdu9hcRBVBXUKEdCnRLYd4M\n"
    "x9WfiZvm1HQvF2boi/UlcaUkF2dfE5717jPYVYwJt2ODVPT0utxl6KRhcIFJcMVV\n"
    "47qpjvh9PtJXCx04f1XFh+6utkg8Nr1G/cdlFIcYsXtmoRdEXFrSNbOK7ywcb4IW\n"
    "zRaCWg/gi0g7BHq50X9k2t3scbAcLB72KewPWrGZnxjzCkzSeLPOdBVJs+kVc1xQ\n"
    "d38sA+mzP/SEJxBBFOyL5ISddHUs5itamTc+9ygAnZhT+ZqC294iiEZwgEnyqaig\n"
    "1UGQnlKyz6n0vCWREqsaEykKthrZGRHlELTPb1iY5L2Ziq7Op1PsC+cYf/1v11GV\n"
    "Bqv+cfHP+AqbordEKc7W30gYStqsPVinePXIeaZRqO3vScGBVKyV5FFweROlu4+t\n"
    "ngd/nudZ43whJL2/2NfuHD4CA3JnN5tnmlpgipF3n2DKIygoBybS3/g8349nTiTJ\n"
    "KccZNgL3TtzAIOhwxbnFspBdrOqBK1n9jFvAJe0Ic548QpUr9L8oVFujaKS/DA6b\n"
    "hmvvBYy2PnYvTmTaZkZePjUrDvjCaYYPFhI5lF70C2fBuJnIDktsRc1+f7xobNsn\n"
    "i7FluurkNH296DaF2njvMDb8Wy7zob3ZUdTCLMTS2YHo4mGZtLyYerhSAfhqNajO\n"
    "Q6aljaC1igNV2hyua++Bzq2ViDYsTHhLiMgMEqGuo4e7DMdlkWh6XE+sZDsrVB3V\n"
    "pb/jNJhx/7cca5rNJ86E8Alh0+4Im0EhW0lw0ITSCMaRJwPsx8EwaL4vGUHo8HNd\n"
    "771JdKTz7KRqESa9cS5bSrPJ840q0hkY5WR5VvoHGJwEfG7ELFNi4ojuPzxRhWRw\n"
    "FCVuPJsRGSRW82vBoa3R4G6v21RASg2V03oBgrh++o/qF06l2RrFkwo=\n"
    "-----END ENCRYPTED PRIVATE KEY-----\n";

TEST_CASE("crypto_rsa_pkcs8_encrypted_pem") {
    static const uint8_t k_msg[] = "encrypted pkcs8 signing input";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(!vj_rsa_private_from_pem(&priv, K_TEST_ENC_PKCS8_PEM, nullptr), "encrypted PKCS#8 without password rejected");
    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_ENC_PKCS8_PEM, "test-secret"), "encrypted PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from encrypted private");

    uint8_t sig[512];
    size_t sig_len = 0;
    REQUIRE_MESSAGE(vj_rsa_sign_rs256(&priv, k_msg, sizeof(k_msg) - 1, sig, sizeof(sig), &sig_len), "RS256 sign with encrypted key");
    REQUIRE_MESSAGE(vj_rsa_verify_rs256(&pub, k_msg, sizeof(k_msg) - 1, sig, sig_len), "RS256 verify with encrypted key");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

static const char K_TEST_ES256_PRIV_PEM[] =
    "-----BEGIN EC PRIVATE KEY-----\n"
    "MHcCAQEEIGfhLti1//S/+oGgHroFA9UJSK7pOoAQSxdLgVrZk/waoAoGCCqGSM49\n"
    "AwEHoUQDQgAEKZw02W75QQHDpR93qjAxK0BLyjEASZxRR0QOs13HxKhBU0o54Kn3\n"
    "E0DoMBwCdVe+GsWled82oCdGMnsvSmAJkg==\n"
    "-----END EC PRIVATE KEY-----\n";

static const char K_TEST_ES256_PUB_PEM[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEKZw02W75QQHDpR93qjAxK0BLyjEA\n"
    "SZxRR0QOs13HxKhBU0o54Kn3E0DoMBwCdVe+GsWled82oCdGMnsvSmAJkg==\n"
    "-----END PUBLIC KEY-----\n";

static const char K_TEST_ES256_ENC_PKCS8_PEM[] =
    "-----BEGIN ENCRYPTED PRIVATE KEY-----\n"
    "MIH0MF8GCSqGSIb3DQEFDTBSMDEGCSqGSIb3DQEFDDAkBBDGxkiPrzhiRJ0KH8UK\n"
    "u38SAgIIADAMBggqhkiG9w0CCQUAMB0GCWCGSAFlAwQBKgQQptWUC47VAZSSxMbF\n"
    "944OPwSBkOJRzhAHsj7ye5f4C1xs2Q313DOMa15dnAFsNXRSaMMVQ0+AdWJ8V3u9\n"
    "k6p7NRVeHWbECngNAKdwBQ6pr1Am3Fzrgbnh3mfocQlYPB7jqvvPP4SNFVfGW6mx\n"
    "w/4fmGyXOAwv1S1o8kVWq2EoCXsfM10BQ9jNYis8lkBZKEKjGgkrTfIDfIkNhrNr\n"
    "zPth6/6cSQ==\n"
    "-----END ENCRYPTED PRIVATE KEY-----\n";

TEST_CASE("crypto_es256_pkcs8_encrypted_pem") {
    static const uint8_t k_msg[] = "encrypted es256 pkcs8 signing input";

    VjES256Key priv;
    VjES256Key pub;
    vj_es256_key_init(&priv);
    vj_es256_key_init(&pub);

    REQUIRE_MESSAGE(!vj_es256_private_from_pem(&priv, K_TEST_ES256_ENC_PKCS8_PEM, nullptr), "encrypted ES256 PKCS#8 without password rejected");
    REQUIRE_MESSAGE(!vj_es256_private_from_pem(&priv, K_TEST_ES256_ENC_PKCS8_PEM, "wrong-secret"), "encrypted ES256 PKCS#8 wrong password rejected");
    REQUIRE_MESSAGE(vj_es256_private_from_pem(&priv, K_TEST_ES256_ENC_PKCS8_PEM, "test-secret"), "encrypted ES256 PKCS#8 import");
    REQUIRE_MESSAGE(vj_es256_public_from_pem(&pub, K_TEST_ES256_PUB_PEM), "ES256 public import");

    uint8_t sig[64];
    size_t sig_len = 0;
    REQUIRE_MESSAGE(vj_es256_sign_es256(&priv, k_msg, sizeof(k_msg) - 1, sig, sizeof(sig), &sig_len), "ES256 sign with encrypted key");

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(k_msg, sizeof(k_msg) - 1, hash);
    REQUIRE_MESSAGE(vj_es256_verify_sha256(&pub, hash, sig, sig_len), "ES256 verify with encrypted key");

    vj_es256_key_free(&priv);
    vj_es256_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_es256_verify_openssl_signature") {
    static const uint8_t k_msg[] = "es256 signing input";
    static const uint8_t k_raw_sig[] = {
        0xfb, 0x5d, 0x01, 0x41, 0x5b, 0x58, 0xd0, 0x03, 0x6e, 0x34, 0x20, 0x81, 0x81, 0x43, 0x47,
        0xc4, 0x2e, 0xe3, 0xf7, 0xa4, 0xa6, 0x53, 0xc0, 0x86, 0xf9, 0x41, 0xe5, 0x6b, 0xca, 0x5e,
        0x02, 0x13, 0x4a, 0x9d, 0x6f, 0xcf, 0xe4, 0xe9, 0xa9, 0x2c, 0x1c, 0xa9, 0xf8, 0x23, 0xf9,
        0x44, 0xc5, 0x49, 0x24, 0x4c, 0x38, 0xfb, 0x54, 0xf2, 0x26, 0x00, 0x35, 0xc9, 0x7a, 0x4e,
        0x87, 0x33, 0x5b, 0xe8,
    };

    VjES256Key pub;
    vj_es256_key_init(&pub);
    REQUIRE_MESSAGE(vj_es256_public_from_pem(&pub, K_TEST_ES256_PUB_PEM), "ES256 public import");

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(k_msg, sizeof(k_msg) - 1, hash);

    REQUIRE_MESSAGE(vj_es256_verify_sha256(&pub, hash, k_raw_sig, sizeof(k_raw_sig)), "verify OpenSSL ES256 signature");

    vj_es256_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_es256_sign_verify_roundtrip") {
    static const uint8_t k_msg[] = "es256 signing input";

    VjES256Key priv;
    VjES256Key pub;
    vj_es256_key_init(&priv);
    vj_es256_key_init(&pub);

    REQUIRE_MESSAGE(vj_es256_private_from_pem(&priv, K_TEST_ES256_PRIV_PEM, nullptr), "ES256 private import");
    REQUIRE_MESSAGE(vj_es256_public_from_pem(&pub, K_TEST_ES256_PUB_PEM), "ES256 public import");

    uint8_t sig[64];
    size_t sig_len = 0;
    REQUIRE_MESSAGE(vj_es256_sign_es256(&priv, k_msg, sizeof(k_msg) - 1, sig, sizeof(sig), &sig_len), "ES256 sign");
    REQUIRE_MESSAGE(sig_len == 64, "ES256 signature length");
    REQUIRE_MESSAGE(!vj_jwt_verify_es256(&pub, "not-a-jwt", 9), "reject non-jwt");

    uint8_t hash[VJ_SHA256_DIGEST_SIZE];
    vj_sha256(k_msg, sizeof(k_msg) - 1, hash);
    REQUIRE_MESSAGE(vj_es256_verify_sha256(&pub, hash, sig, sig_len), "ES256 verify");

    vj_es256_key_free(&priv);
    vj_es256_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_jwt_es256_sign_validate") {
    static const char k_payload[] =
        "{\"sub\":\"es256-user\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800}";

    VjES256Key priv;
    VjES256Key pub;
    vj_es256_key_init(&priv);
    vj_es256_key_init(&pub);

    REQUIRE_MESSAGE(vj_es256_private_from_pem(&priv, K_TEST_ES256_PRIV_PEM, nullptr), "ES256 private import");
    REQUIRE_MESSAGE(vj_es256_public_from_pem(&pub, K_TEST_ES256_PUB_PEM), "ES256 public import");

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_es256(&priv, nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "ES256 JWT sign");
    REQUIRE_MESSAGE(vj_jwt_verify_es256(&pub, jwt, jwt_len), "ES256 JWT verify");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_es256(&pub, jwt, jwt_len, &opts) == VJ_JWT_OK, "ES256 JWT validate claims");

    vj_es256_key_free(&priv);
    vj_es256_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_rsa_oaep_sha1_roundtrip") {
    static const uint8_t k_plain[] = "oaep sha1 legacy payload";
    static const uint8_t k_label[] = "legacy-label";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    size_t const modulus = vj_rsa_modulus_bytes(&pub);
    REQUIRE_MESSAGE(modulus > 0, "modulus bytes");

    std::vector<uint8_t> ciphertext(modulus);
    std::vector<uint8_t> plaintext(modulus);

    REQUIRE_MESSAGE(vj_rsa_oaep_sha1_encrypt(&pub, k_label, sizeof(k_label) - 1,
                                    k_plain, sizeof(k_plain) - 1,
                                    ciphertext.data(), modulus), "OAEP SHA-1 encrypt");
    size_t plain_len = 0;
    REQUIRE_MESSAGE(vj_rsa_oaep_sha1_decrypt(&priv, k_label, sizeof(k_label) - 1,
                                    ciphertext.data(), modulus,
                                    plaintext.data(), modulus, &plain_len), "OAEP SHA-1 decrypt");
    REQUIRE_MESSAGE(plain_len == sizeof(k_plain) - 1, "plaintext length");
    REQUIRE_MESSAGE(memcmp(plaintext.data(), k_plain, plain_len) == 0, "plaintext match");

    plain_len = 0;
    REQUIRE_MESSAGE(!vj_rsa_oaep_sha256_decrypt(&priv, k_label, sizeof(k_label) - 1,
                                       ciphertext.data(), modulus,
                                       plaintext.data(), modulus, &plain_len), "SHA-256 OAEP rejects SHA-1 ciphertext");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_rsa_pkcs1_v15_roundtrip") {
    static const uint8_t k_plain[] = "pkcs1 v1.5 legacy payload";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    size_t const modulus = vj_rsa_modulus_bytes(&pub);
    REQUIRE_MESSAGE(modulus > 0, "modulus bytes");

    std::vector<uint8_t> ciphertext(modulus);
    std::vector<uint8_t> plaintext(modulus);

    REQUIRE_MESSAGE(vj_rsa_pkcs1_v15_encrypt(&pub, k_plain, sizeof(k_plain) - 1,
                                    ciphertext.data(), modulus), "PKCS#1 v1.5 encrypt");
    size_t plain_len = 0;
    REQUIRE_MESSAGE(vj_rsa_pkcs1_v15_decrypt(&priv, ciphertext.data(), modulus,
                                    plaintext.data(), modulus, &plain_len), "PKCS#1 v1.5 decrypt");
    REQUIRE_MESSAGE(plain_len == sizeof(k_plain) - 1, "plaintext length");
    REQUIRE_MESSAGE(memcmp(plaintext.data(), k_plain, plain_len) == 0, "plaintext match");

    REQUIRE_MESSAGE(!vj_rsa_pkcs1_v15_encrypt(&pub, k_plain, modulus, ciphertext.data(), modulus), "oversized plaintext rejected");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_jwt_hs384_sign_validate") {
    static const uint8_t k_secret[] = "super-secret-hs384-key-needs-length";
    static const char k_payload[] =
        "{\"sub\":\"hs384-user\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800}";

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_hs384(k_secret, sizeof(k_secret) - 1,
                             nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "HS384 JWT sign");
    REQUIRE_MESSAGE(vj_jwt_verify_hs384(k_secret, sizeof(k_secret) - 1, jwt, jwt_len), "HS384 JWT verify");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_hs384(k_secret, sizeof(k_secret) - 1, jwt, jwt_len, &opts) ==
               VJ_JWT_OK, "HS384 JWT validate claims");

    static const uint8_t k_wrong_secret[] = "wrong-secret";
    REQUIRE_MESSAGE(!vj_jwt_verify_hs384(k_wrong_secret, sizeof(k_wrong_secret) - 1, jwt, jwt_len), "HS384 wrong secret rejected");

    (void)0;
}

TEST_CASE("crypto_jwt_hs512_sign_validate") {
    static const uint8_t k_secret[] = "super-secret-hs512-key-needs-more-length";
    static const char k_payload[] =
        "{\"sub\":\"hs512-user\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800}";

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_hs512(k_secret, sizeof(k_secret) - 1,
                             nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "HS512 JWT sign");
    REQUIRE_MESSAGE(vj_jwt_verify_hs512(k_secret, sizeof(k_secret) - 1, jwt, jwt_len), "HS512 JWT verify");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_hs512(k_secret, sizeof(k_secret) - 1, jwt, jwt_len, &opts) ==
               VJ_JWT_OK, "HS512 JWT validate claims");

    (void)0;
}

TEST_CASE("crypto_jwt_hs256_sign_validate") {
    static const uint8_t k_secret[] = "super-secret-hs256-key";
    static const char k_payload[] =
        "{\"sub\":\"hs256-user\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800}";

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_hs256(k_secret, sizeof(k_secret) - 1,
                             nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "HS256 JWT sign");
    REQUIRE_MESSAGE(vj_jwt_verify_hs256(k_secret, sizeof(k_secret) - 1, jwt, jwt_len), "HS256 JWT verify");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_hs256(k_secret, sizeof(k_secret) - 1, jwt, jwt_len, &opts) ==
               VJ_JWT_OK, "HS256 JWT validate claims");

    static const uint8_t k_wrong_secret[] = "wrong-secret";
    REQUIRE_MESSAGE(!vj_jwt_verify_hs256(k_wrong_secret, sizeof(k_wrong_secret) - 1, jwt, jwt_len), "HS256 wrong secret rejected");

    (void)0;
}

#ifdef VJ_USE_LIBSODIUM
TEST_CASE("crypto_jwt_verify_hs256_jwtio_vector") {
    /* jwt.io reference token (secret: your-256-bit-secret). */
    static const uint8_t k_secret[] = "your-256-bit-secret";
    static const char k_jwt[] =
        "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9."
        "eyJzdWIiOiIxMjM0NTY3ODkwIiwibmFtZSI6IkpvaG4gRG9lIiwiaWF0IjoxNTE2MjM5MDIyfQ."
        "SflKxwRJSMeKKF2QT4fwpMeJf36POk6yJV_adQssw5c";
    static const char k_jwt_bad[] =
        "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9."
        "eyJzdWIiOiIxMjM0NTY3ODkwIiwibmFtZSI6IkpvaG4gRG9lIiwiaWF0IjoxNTE2MjM5MDIyfQ."
        "not-a-valid-signature";

    REQUIRE_MESSAGE(vj_jwt_verify_hs256(k_secret, sizeof(k_secret) - 1, k_jwt, strlen(k_jwt)), "jwt.io HS256 vector verify");
    REQUIRE_MESSAGE(!vj_jwt_verify_hs256(k_secret, sizeof(k_secret) - 1, k_jwt_bad, strlen(k_jwt_bad)), "jwt.io HS256 bad sig rejected");

    (void)0;
}
#endif /* VJ_USE_LIBSODIUM */

TEST_CASE("crypto_ps256_sign_verify_roundtrip") {
    static const uint8_t k_msg[] = "ps256 signing input";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    uint8_t sig[512];
    size_t sig_len = 0;
    REQUIRE_MESSAGE(vj_rsa_sign_ps256(&priv, k_msg, sizeof(k_msg) - 1, sig, sizeof(sig), &sig_len), "PS256 sign");
    REQUIRE_MESSAGE(sig_len == 256, "PS256 signature length");
    REQUIRE_MESSAGE(vj_rsa_verify_ps256(&pub, k_msg, sizeof(k_msg) - 1, sig, sig_len), "PS256 verify");
    static const uint8_t k_wrong_msg[] = "wrong ps256 message";
    REQUIRE_MESSAGE(!vj_rsa_verify_ps256(&pub, k_wrong_msg, sizeof(k_wrong_msg) - 1, sig, sig_len), "PS256 wrong message rejected");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_jwt_ps256_sign_validate") {
    static const char k_payload[] =
        "{\"sub\":\"ps256-user\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800}";

    VjRSAPrivateKey priv;
    VjRSAPublicKey pub;
    vj_rsa_private_key_init(&priv);
    vj_rsa_public_key_init(&pub);

    REQUIRE_MESSAGE(vj_rsa_private_from_pem(&priv, K_TEST_PKCS8_PEM, nullptr), "PKCS#8 import");
    REQUIRE_MESSAGE(vj_rsa_public_from_private(&priv, &pub), "public from private");

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_ps256(&priv, nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "PS256 JWT sign");
    REQUIRE_MESSAGE(vj_jwt_verify_ps256(&pub, jwt, jwt_len), "PS256 JWT verify");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_ps256(&pub, jwt, jwt_len, &opts) == VJ_JWT_OK, "PS256 JWT validate claims");

    vj_rsa_private_key_free(&priv);
    vj_rsa_public_key_free(&pub);
    (void)0;
}

static const char K_TEST_ES384_PRIV_PEM[] =
    "-----BEGIN EC PRIVATE KEY-----\n"
    "MIGkAgEBBDCzUc9LpR0KjRtz8X9wWi6SKXfAffnXpvwlXbvoR2pmfPAf1khVQs1p\n"
    "sI3OBE3tbaGgBwYFK4EEACKhZANiAASCZ58ZvO+cXczICXkBeY+MTOmcxFYpgkg0\n"
    "+snAppUalthi+qXZXnU+sdn9PIQWDAxJDZmQqw+VYH2iaoukl8sRGJsu+MgLmEtE\n"
    "ALgd04FMTzbXcLGsV+ukflXM0W/AMqM=\n"
    "-----END EC PRIVATE KEY-----\n";

static const char K_TEST_ES384_PUB_PEM[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MHYwEAYHKoZIzj0CAQYFK4EEACIDYgAEgmefGbzvnF3MyAl5AXmPjEzpnMRWKYJI\n"
    "NPrJwKaVGpbYYvql2V51PrHZ/TyEFgwMSQ2ZkKsPlWB9omqLpJfLERibLvjIC5hL\n"
    "RAC4HdOBTE8213CxrFfrpH5VzNFvwDKj\n"
    "-----END PUBLIC KEY-----\n";

TEST_CASE("crypto_es384_verify_openssl_signature") {
    static const uint8_t k_msg[] = "es384 signing input";
    static const uint8_t k_raw_sig[] = {
        0x1f, 0x9f, 0xa8, 0xe8, 0x21, 0x66, 0x02, 0xdc, 0x2d, 0x69, 0xec, 0xea, 0x6c, 0x1d, 0xe9,
        0xdf, 0xfc, 0x55, 0x32, 0x99, 0xd3, 0xd7, 0x23, 0xcc, 0xce, 0xd3, 0x16, 0x09, 0x62, 0x00,
        0x10, 0x2d, 0xd1, 0x3e, 0x93, 0xa2, 0xc1, 0xf2, 0x47, 0x9c, 0x58, 0x21, 0x54, 0x76, 0x1f,
        0xdb, 0x6c, 0x34, 0x68, 0x7c, 0x5a, 0x77, 0x86, 0x9f, 0x58, 0x5a, 0x0b, 0x9e, 0x40, 0xb3,
        0x12, 0x89, 0xf1, 0xf9, 0x8e, 0x8d, 0xff, 0x8b, 0x13, 0x7a, 0x20, 0x4f, 0x5f, 0xef, 0x2c,
        0x98, 0x41, 0x07, 0x69, 0x8a, 0xff, 0x5d, 0x40, 0x4f, 0x0b, 0x4b, 0x05, 0xe7, 0x4d, 0xb3,
        0xab, 0x23, 0x4e, 0xc2, 0xd5, 0xa1,
    };

    VjES384Key pub;
    vj_es384_key_init(&pub);
    REQUIRE_MESSAGE(vj_es384_public_from_pem(&pub, K_TEST_ES384_PUB_PEM), "ES384 public import");

    uint8_t hash[VJ_SHA384_DIGEST_SIZE];
    vj_sha384(k_msg, sizeof(k_msg) - 1, hash);

    REQUIRE_MESSAGE(vj_es384_verify_sha384(&pub, hash, k_raw_sig, sizeof(k_raw_sig)), "verify OpenSSL ES384 signature");

    vj_es384_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_es384_sign_verify_roundtrip") {
    static const uint8_t k_msg[] = "es384 signing input";

    VjES384Key priv;
    VjES384Key pub;
    vj_es384_key_init(&priv);
    vj_es384_key_init(&pub);

    REQUIRE_MESSAGE(vj_es384_private_from_pem(&priv, K_TEST_ES384_PRIV_PEM, nullptr), "ES384 private import");
    REQUIRE_MESSAGE(vj_es384_public_from_pem(&pub, K_TEST_ES384_PUB_PEM), "ES384 public import");

    uint8_t sig[96];
    size_t sig_len = 0;
    REQUIRE_MESSAGE(vj_es384_sign_es384(&priv, k_msg, sizeof(k_msg) - 1, sig, sizeof(sig), &sig_len), "ES384 sign");
    REQUIRE_MESSAGE(sig_len == 96, "ES384 signature length");

    uint8_t hash[VJ_SHA384_DIGEST_SIZE];
    vj_sha384(k_msg, sizeof(k_msg) - 1, hash);
    REQUIRE_MESSAGE(vj_es384_verify_sha384(&pub, hash, sig, sig_len), "ES384 verify");

    vj_es384_key_free(&priv);
    vj_es384_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_jwt_es384_sign_validate") {
    static const char k_payload[] =
        "{\"sub\":\"es384-user\",\"iss\":\"https://example.test\",\"aud\":\"my-api\","
        "\"exp\":4102444800}";

    VjES384Key priv;
    VjES384Key pub;
    vj_es384_key_init(&priv);
    vj_es384_key_init(&pub);

    REQUIRE_MESSAGE(vj_es384_private_from_pem(&priv, K_TEST_ES384_PRIV_PEM, nullptr), "ES384 private import");
    REQUIRE_MESSAGE(vj_es384_public_from_pem(&pub, K_TEST_ES384_PUB_PEM), "ES384 public import");

    char jwt[4096];
    size_t jwt_len = 0;
    REQUIRE_MESSAGE(vj_jwt_sign_es384(&priv, nullptr, 0, k_payload, strlen(k_payload),
                             jwt, sizeof(jwt), &jwt_len), "ES384 JWT sign");
    REQUIRE_MESSAGE(vj_jwt_verify_es384(&pub, jwt, jwt_len), "ES384 JWT verify");

    VjJwtValidationOptions const opts = {
        .now_unix = 2000000000,
        .leeway_sec = 0,
        .expected_iss = "https://example.test",
        .expected_aud = "my-api",
        .require_exp = true,
        .require_nbf = false,
    };
    REQUIRE_MESSAGE(vj_jwt_validate_es384(&pub, jwt, jwt_len, &opts) == VJ_JWT_OK, "ES384 JWT validate claims");

    vj_es384_key_free(&priv);
    vj_es384_key_free(&pub);
    (void)0;
}

TEST_CASE("crypto_base64url_roundtrip") {
    static const uint8_t k_data[] = {0xfb, 0xff, 0xfe, 0x01, 0x02, 0x03};
    char encoded[32];
    uint8_t decoded[16];

    size_t const enc_len = vj_base64url_encode(k_data, sizeof(k_data), encoded, sizeof(encoded));
    REQUIRE_MESSAGE(enc_len > 0, "base64url encode");
    REQUIRE_MESSAGE(vj_base64url_decode(encoded, enc_len, decoded, sizeof(decoded)) == sizeof(k_data), "base64url decode");
    REQUIRE_MESSAGE(memcmp(decoded, k_data, sizeof(k_data)) == 0, "base64url roundtrip");

    (void)0;
}

#endif /* VJ_USE_MBEDTLS */

// ============================================================================
// Utility Tests
// ============================================================================

TEST_CASE("crypto_constant_time_compare") {
    uint8_t a[] = {1, 2, 3, 4, 5};
    uint8_t b[] = {1, 2, 3, 4, 5};
    uint8_t c[] = {1, 2, 3, 4, 6};
    
    REQUIRE_MESSAGE(vj_crypto_compare(a, b, 5), "Equal arrays compare equal");
    REQUIRE_MESSAGE(!vj_crypto_compare(a, c, 5), "Different arrays compare not equal");
    
    (void)0;
}

TEST_CASE("crypto_secure_zero") {
    uint8_t buffer[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    
    vj_secure_zero(buffer, 16);
    
    for (int i = 0; i < 16; i++) {
        REQUIRE_MESSAGE(buffer[i] == 0, "Byte is zero");
    }
    
    (void)0;
}

TEST_CASE("crypto_secure_alloc_free") {
    void* ptr = vj_secure_alloc(64);
    REQUIRE_MESSAGE(ptr != nullptr, "Secure alloc");
    
    // Memory should be zeroed
    uint8_t const* bytes = (uint8_t*)ptr;
    for (int i = 0; i < 64; i++) {
        REQUIRE_MESSAGE(bytes[i] == 0, "Allocated memory is zeroed");
    }
    
    vj_secure_free(ptr, 64);
    (void)0;
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST_CASE("crypto_null_safety") {
    uint8_t digest[64];
    
    // These should not crash
    vj_md5_init(nullptr);
    vj_md5_update(nullptr, (const uint8_t*)"test", 4);
    vj_md5_final(nullptr, digest);
    
    vj_sha1_init(nullptr);
    vj_sha256_init(nullptr);
    vj_sha512_init(nullptr);
    vj_sha384_init(nullptr);
    
    // nullptr data with len=0 is valid (hash of empty string)
    REQUIRE_MESSAGE(vj_hash(VJ_HASH_MD5, nullptr, 0, digest), "Hash with null data len=0 is ok");
    REQUIRE_MESSAGE(!vj_hash(VJ_HASH_MD5, (const uint8_t*)"test", 4, nullptr), "Hash with null digest");
    
    vj_hmac_init(nullptr, VJ_HASH_SHA256, (const uint8_t*)"key", 3);
    vj_hmac_update(nullptr, (const uint8_t*)"data", 4);
    vj_hmac_final(nullptr, digest);
    
    REQUIRE_MESSAGE(!vj_aes_init_encrypt(nullptr, VJ_AES_256, (const uint8_t*)digest, VJ_AES_MODE_GCM, nullptr), "AES init null ctx");
#ifdef VJ_USE_LIBSODIUM
    {
        uint8_t nonce[VJ_AES256GCM_NONCE_SIZE] = {};
        size_t out_len = 0;
        REQUIRE_MESSAGE(!vj_aead_aes256gcm_encrypt(nullptr, nonce, nullptr, 0,
                                          (const uint8_t*)"m", 1,
                                          (uint8_t*)digest, 64, &out_len), "AEAD encrypt null key");
    }
#endif
    
    REQUIRE_MESSAGE(!vj_random_bytes(nullptr, 16), "Random bytes null buffer");
    
    REQUIRE_MESSAGE(vj_base64_encode(nullptr, 0, (char*)digest, 64) == nullptr, "Base64 encode null");
    REQUIRE_MESSAGE(vj_hex_encode(nullptr, 0, (char*)digest, 64) == nullptr, "Hex encode null");
    
    vj_secure_zero(nullptr, 0);
    vj_secure_free(nullptr, 0);
    vj_crypto_random_free(nullptr);
    
    (void)0;
}

