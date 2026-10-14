/**
 * VJ Cryptographic Verification Tests
 */

#include <cstdint>
#include <cstdio>
#include "../test.h"
#include "vj/crypto.hpp"

#include <cstring>


// ============================================================================
// Hash Tests
// ============================================================================

TEST(test_sha256_empty) {
    uint8_t digest[VJ_SHA256_DIGEST_SIZE];
    
    vj_sha256((const uint8_t*)"", 0, digest);
    
    // Known SHA-256 of empty string
    // e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
    ASSERT(digest[0] == 0xe3, "First byte should match");
    ASSERT(digest[1] == 0xb0, "Second byte should match");
    ASSERT(digest[31] == 0x55, "Last byte should match");
}

TEST(test_sha256_hello) {
    uint8_t digest[VJ_SHA256_DIGEST_SIZE];
    const char* message = "hello";
    
    vj_sha256((const uint8_t*)message, strlen(message), digest);
    
    // Known SHA-256 of "hello"
    // 2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824
    ASSERT(digest[0] == 0x2c, "First byte should match");
    ASSERT(digest[1] == 0xf2, "Second byte should match");
}

TEST(test_sha512) {
    uint8_t digest[VJ_SHA512_DIGEST_SIZE];
    const char* message = "hello";
    
    vj_sha512((const uint8_t*)message, strlen(message), digest);
    
    // SHA-512 produces 64-byte output
    ASSERT(digest[0] != 0 || digest[1] != 0, "Should produce non-zero hash");
}

TEST(test_hash_incremental) {
    VjSHA256Context ctx;
    uint8_t digest1[VJ_SHA256_DIGEST_SIZE];
    uint8_t digest2[VJ_SHA256_DIGEST_SIZE];
    
    // Compute hash incrementally
    vj_sha256_init(&ctx);
    vj_sha256_update(&ctx, (const uint8_t*)"hello", 5);
    vj_sha256_update(&ctx, (const uint8_t*)" ", 1);
    vj_sha256_update(&ctx, (const uint8_t*)"world", 5);
    vj_sha256_final(&ctx, digest1);
    
    // Compute hash in one shot
    vj_sha256((const uint8_t*)"hello world", 11, digest2);
    
    ASSERT(memcmp(digest1, digest2, VJ_SHA256_DIGEST_SIZE) == 0,
           "Incremental and one-shot should match");
}

TEST(test_hash_digest_size) {
    ASSERT(vj_hash_digest_size(VJ_HASH_MD5) == 16, "MD5 is 16 bytes");
    ASSERT(vj_hash_digest_size(VJ_HASH_SHA1) == 20, "SHA1 is 20 bytes");
    ASSERT(vj_hash_digest_size(VJ_HASH_SHA256) == 32, "SHA256 is 32 bytes");
    ASSERT(vj_hash_digest_size(VJ_HASH_SHA384) == 48, "SHA384 is 48 bytes");
    ASSERT(vj_hash_digest_size(VJ_HASH_SHA512) == 64, "SHA512 is 64 bytes");
}

// ============================================================================
// HMAC Tests
// ============================================================================

TEST(test_hmac_sha256) {
    uint8_t mac[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "hello";

    bool const result = vj_hmac(VJ_HASH_SHA256, (const uint8_t*)key, strlen(key),
                                (const uint8_t*)message, strlen(message), mac);

    ASSERT(result == true, "HMAC should succeed");
    
    // Verify it's not all zeros
    int nonzero = 0;
    for (int i = 0; i < VJ_SHA256_DIGEST_SIZE; i++) {
        if (mac[i] != 0) nonzero++;
    }
    ASSERT(nonzero > 0, "MAC should not be all zeros");
}

TEST(test_hmac_consistency) {
    uint8_t mac1[VJ_SHA256_DIGEST_SIZE];
    uint8_t mac2[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "hello";
    
    vj_hmac(VJ_HASH_SHA256, 
            (const uint8_t*)key, strlen(key),
            (const uint8_t*)message, strlen(message),
            mac1);
    
    vj_hmac(VJ_HASH_SHA256, 
            (const uint8_t*)key, strlen(key),
            (const uint8_t*)message, strlen(message),
            mac2);
    
    ASSERT(memcmp(mac1, mac2, VJ_SHA256_DIGEST_SIZE) == 0,
           "Same input should produce same MAC");
}

TEST(test_hmac_different_keys) {
    uint8_t mac1[VJ_SHA256_DIGEST_SIZE];
    uint8_t mac2[VJ_SHA256_DIGEST_SIZE];
    const char* message = "hello";
    
    vj_hmac(VJ_HASH_SHA256,
            (const uint8_t*)"key1", 4,
            (const uint8_t*)message, strlen(message),
            mac1);
    
    vj_hmac(VJ_HASH_SHA256,
            (const uint8_t*)"key2", 4,
            (const uint8_t*)message, strlen(message),
            mac2);
    
    ASSERT(memcmp(mac1, mac2, VJ_SHA256_DIGEST_SIZE) != 0,
           "Different keys should produce different MACs");
}

// ============================================================================
// HKDF Tests
// ============================================================================

TEST(test_hkdf_extract) {
    uint8_t prk[VJ_SHA256_DIGEST_SIZE];
    const char* salt = "salt";
    const char* ikm = "input key material";

    bool const result = vj_hkdf_extract(VJ_HASH_SHA256, (const uint8_t*)salt, strlen(salt),
                                        (const uint8_t*)ikm, strlen(ikm), prk);

    ASSERT(result == true, "HKDF extract should succeed");
    
    // Verify non-zero output
    int nonzero = 0;
    for (int i = 0; i < VJ_SHA256_DIGEST_SIZE; i++) {
        if (prk[i] != 0) nonzero++;
    }
    ASSERT(nonzero > 0, "PRK should not be all zeros");
}

TEST(test_hkdf_expand) {
    uint8_t prk[VJ_SHA256_DIGEST_SIZE] = {
        0x07, 0x77, 0x09, 0x36, 0x2c, 0x2e, 0x32, 0xdf,
        0x0d, 0xdc, 0x3f, 0x0d, 0xc4, 0x7b, 0xba, 0x63,
        0x90, 0xb6, 0xc7, 0x3b, 0xb5, 0x0f, 0x9c, 0x31,
        0x22, 0xec, 0x84, 0x4a, 0xd7, 0xc2, 0xb3, 0xe5
    };
    uint8_t okm[42];

    bool const result = vj_hkdf_expand(VJ_HASH_SHA256, prk, VJ_SHA256_DIGEST_SIZE,
                                       (const uint8_t*)"info", 4, okm, 42);

    ASSERT(result == true, "HKDF expand should succeed");
    
    // Check we got 42 bytes of key material
    int nonzero = 0;
    for (int i = 0; i < 42; i++) {
        if (okm[i] != 0) nonzero++;
    }
    ASSERT(nonzero > 0, "OKM should not be all zeros");
}

TEST(test_hkdf_full) {
    uint8_t okm[64];
    const char* salt = "salt";
    const char* ikm = "input key material";
    const char* info = "context info";

    bool const result =
        vj_hkdf(VJ_HASH_SHA256, (const uint8_t*)salt, strlen(salt), (const uint8_t*)ikm,
                strlen(ikm), (const uint8_t*)info, strlen(info), okm, 64);

    ASSERT(result == true, "HKDF should succeed");
}

TEST(test_hkdf_null_salt) {
    uint8_t okm[32];
    const char* ikm = "input key material";
    
    // HKDF should work with nullptr salt (uses zero salt)
    bool const result =
        vj_hkdf(VJ_HASH_SHA256, nullptr, 0, (const uint8_t*)ikm, strlen(ikm), nullptr, 0, okm, 32);

    ASSERT(result == true, "HKDF with nullptr salt should succeed");
}

// ============================================================================
// Signature Tests
// ============================================================================

TEST(test_create_hmac_signature) {
    uint8_t signature[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "data to sign";

    bool const result = vj_create_hmac_signature(VJ_HASH_SHA256, (const uint8_t*)key, strlen(key),
                                                 (const uint8_t*)message, strlen(message),
                                                 signature, VJ_SHA256_DIGEST_SIZE);

    ASSERT(result == true, "Should create signature");
}

TEST(test_verify_hmac_signature_valid) {
    uint8_t signature[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "data to sign";
    
    // Create signature
    vj_create_hmac_signature(VJ_HASH_SHA256,
                             (const uint8_t*)key, strlen(key),
                             (const uint8_t*)message, strlen(message),
                             signature, VJ_SHA256_DIGEST_SIZE);
    
    // Verify it
    bool const valid = vj_verify_hmac_signature(VJ_HASH_SHA256, (const uint8_t*)key, strlen(key),
                                                (const uint8_t*)message, strlen(message), signature,
                                                VJ_SHA256_DIGEST_SIZE);

    ASSERT(valid == true, "Valid signature should verify");
}

TEST(test_verify_hmac_signature_invalid_message) {
    uint8_t signature[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "original message";
    const char* tampered = "tampered message";
    
    // Create signature for original message
    vj_create_hmac_signature(VJ_HASH_SHA256,
                             (const uint8_t*)key, strlen(key),
                             (const uint8_t*)message, strlen(message),
                             signature, VJ_SHA256_DIGEST_SIZE);
    
    // Verify with tampered message
    bool const valid = vj_verify_hmac_signature(VJ_HASH_SHA256, (const uint8_t*)key, strlen(key),
                                                (const uint8_t*)tampered, strlen(tampered),
                                                signature, VJ_SHA256_DIGEST_SIZE);

    ASSERT(valid == false, "Tampered message should fail verification");
}

TEST(test_verify_hmac_signature_wrong_key) {
    uint8_t signature[VJ_SHA256_DIGEST_SIZE];
    const char* key = "correct_key";
    const char* wrong_key = "wrong_key";
    const char* message = "message";
    
    // Create signature with correct key
    vj_create_hmac_signature(VJ_HASH_SHA256,
                             (const uint8_t*)key, strlen(key),
                             (const uint8_t*)message, strlen(message),
                             signature, VJ_SHA256_DIGEST_SIZE);
    
    // Verify with wrong key
    bool const valid = vj_verify_hmac_signature(VJ_HASH_SHA256, (const uint8_t*)wrong_key,
                                                strlen(wrong_key), (const uint8_t*)message,
                                                strlen(message), signature, VJ_SHA256_DIGEST_SIZE);

    ASSERT(valid == false, "Wrong key should fail verification");
}

TEST(test_verify_hmac_signature_modified) {
    uint8_t signature[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "message";
    
    vj_create_hmac_signature(VJ_HASH_SHA256,
                             (const uint8_t*)key, strlen(key),
                             (const uint8_t*)message, strlen(message),
                             signature, VJ_SHA256_DIGEST_SIZE);
    
    // Modify signature
    signature[0] ^= 0x01;

    bool const valid = vj_verify_hmac_signature(VJ_HASH_SHA256, (const uint8_t*)key, strlen(key),
                                                (const uint8_t*)message, strlen(message), signature,
                                                VJ_SHA256_DIGEST_SIZE);

    ASSERT(valid == false, "Modified signature should fail");
}

// ============================================================================
// Constant-Time Comparison Tests
// ============================================================================

TEST(test_crypto_compare_equal) {
    uint8_t a[] = {0x01, 0x02, 0x03, 0x04};
    uint8_t b[] = {0x01, 0x02, 0x03, 0x04};
    
    ASSERT(vj_crypto_compare(a, b, 4) == true, "Equal arrays should compare equal");
}

TEST(test_crypto_compare_different) {
    uint8_t a[] = {0x01, 0x02, 0x03, 0x04};
    uint8_t b[] = {0x01, 0x02, 0x03, 0x05};
    
    ASSERT(vj_crypto_compare(a, b, 4) == false, "Different arrays should not match");
}

TEST(test_crypto_compare_first_byte_diff) {
    uint8_t a[] = {0x00, 0x02, 0x03, 0x04};
    uint8_t b[] = {0x01, 0x02, 0x03, 0x04};
    
    ASSERT(vj_crypto_compare(a, b, 4) == false, "First byte different");
}

TEST(test_crypto_is_zero_all_zero) {
    uint8_t data[] = {0, 0, 0, 0, 0};
    
    ASSERT(vj_crypto_is_zero(data, 5) == true, "All-zero should return true");
}

TEST(test_crypto_is_zero_not_zero) {
    uint8_t data[] = {0, 0, 1, 0, 0};
    
    ASSERT(vj_crypto_is_zero(data, 5) == false, "Non-zero should return false");
}

// ============================================================================
// Secure Memory Tests
// ============================================================================

TEST(test_secure_zero) {
    uint8_t data[] = {0xFF, 0xEE, 0xDD, 0xCC};
    
    vj_secure_zero(data, 4);
    
    ASSERT(data[0] == 0, "First byte should be zero");
    ASSERT(data[1] == 0, "Second byte should be zero");
    ASSERT(data[2] == 0, "Third byte should be zero");
    ASSERT(data[3] == 0, "Fourth byte should be zero");
}

TEST(test_secure_alloc_free) {
    void* ptr = vj_secure_alloc(64);
    
    ASSERT(ptr != nullptr, "Should allocate memory");
    
    // Fill with data
    memset(ptr, 0xFF, 64);
    
    vj_secure_free(ptr, 64);
    // Can't test that memory is zeroed after free, but function should not crash
}

// ============================================================================
// PBKDF2 Tests
// ============================================================================

#ifdef VJ_USE_LIBSODIUM
static const uint8_t k_pbkdf2_salt[VJ_PWHASH_SALTBYTES] = {
    's', 'a', 'l', 't', '_', '1', '6', 'b', 'y', 't', 'e', 's', '!', '!', '!', '!'
};
#define PBKDF2_TEST_SALT k_pbkdf2_salt
#define PBKDF2_TEST_SALT_LEN VJ_PWHASH_SALTBYTES
#else
#define PBKDF2_TEST_SALT ((const uint8_t*)"salt")
#define PBKDF2_TEST_SALT_LEN 4
#endif

TEST(test_pbkdf2_basic) {
    uint8_t derived[32];
    const char* password = "password";

    bool const result = vj_pbkdf2(VJ_HASH_SHA256, (const uint8_t*)password, strlen(password),
                                  PBKDF2_TEST_SALT, PBKDF2_TEST_SALT_LEN, 10000, derived, 32);

    ASSERT(result == true, "PBKDF2 should succeed");
    
    // Verify non-zero output
    int nonzero = 0;
    for (int i = 0; i < 32; i++) {
        if (derived[i] != 0) nonzero++;
    }
    ASSERT(nonzero > 0, "Derived key should not be all zeros");
}

TEST(test_pbkdf2_consistency) {
    uint8_t derived1[32];
    uint8_t derived2[32];
    const char* password = "password";
    
    vj_pbkdf2(VJ_HASH_SHA256,
              (const uint8_t*)password, strlen(password),
              PBKDF2_TEST_SALT, PBKDF2_TEST_SALT_LEN,
              1000, derived1, 32);
    
    vj_pbkdf2(VJ_HASH_SHA256,
              (const uint8_t*)password, strlen(password),
              PBKDF2_TEST_SALT, PBKDF2_TEST_SALT_LEN,
              1000, derived2, 32);
    
    ASSERT(memcmp(derived1, derived2, 32) == 0,
           "Same input should produce same key");
}

TEST(test_pbkdf2_different_passwords) {
    uint8_t derived1[32];
    uint8_t derived2[32];
    
    vj_pbkdf2(VJ_HASH_SHA256,
              (const uint8_t*)"password1", 9,
              PBKDF2_TEST_SALT, PBKDF2_TEST_SALT_LEN,
              1000, derived1, 32);
    
    vj_pbkdf2(VJ_HASH_SHA256,
              (const uint8_t*)"password2", 9,
              PBKDF2_TEST_SALT, PBKDF2_TEST_SALT_LEN,
              1000, derived2, 32);
    
    ASSERT(memcmp(derived1, derived2, 32) != 0,
           "Different passwords should produce different keys");
}

// ============================================================================
// Hex Encoding Tests
// ============================================================================

TEST(test_hex_encode) {
    uint8_t data[] = {0xDE, 0xAD, 0xBE, 0xEF};
    char hex[16];

    char const* result = vj_hex_encode(data, 4, hex, sizeof(hex));

    ASSERT(result != nullptr, "Should encode successfully");
    ASSERT(strcmp(hex, "deadbeef") == 0, "Should encode to 'deadbeef'");
}

TEST(test_hex_decode) {
    const char* hex = "deadbeef";
    uint8_t data[4];

    size_t const len = vj_hex_decode(hex, strlen(hex), data, sizeof(data));

    ASSERT(len == 4, "Should decode 4 bytes");
    ASSERT(data[0] == 0xDE, "First byte");
    ASSERT(data[1] == 0xAD, "Second byte");
    ASSERT(data[2] == 0xBE, "Third byte");
    ASSERT(data[3] == 0xEF, "Fourth byte");
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("VJ Cryptographic Verification Tests\n");
    printf("====================================\n\n");
    
    // Hash tests
    RUN_TEST(test_sha256_empty);
    RUN_TEST(test_sha256_hello);
    RUN_TEST(test_sha512);
    RUN_TEST(test_hash_incremental);
    RUN_TEST(test_hash_digest_size);
    
    // HMAC tests
    RUN_TEST(test_hmac_sha256);
    RUN_TEST(test_hmac_consistency);
    RUN_TEST(test_hmac_different_keys);
    
    // HKDF tests
    RUN_TEST(test_hkdf_extract);
    RUN_TEST(test_hkdf_expand);
    RUN_TEST(test_hkdf_full);
    RUN_TEST(test_hkdf_null_salt);
    
    // Signature tests
    RUN_TEST(test_create_hmac_signature);
    RUN_TEST(test_verify_hmac_signature_valid);
    RUN_TEST(test_verify_hmac_signature_invalid_message);
    RUN_TEST(test_verify_hmac_signature_wrong_key);
    RUN_TEST(test_verify_hmac_signature_modified);
    
    // Constant-time comparison tests
    RUN_TEST(test_crypto_compare_equal);
    RUN_TEST(test_crypto_compare_different);
    RUN_TEST(test_crypto_compare_first_byte_diff);
    RUN_TEST(test_crypto_is_zero_all_zero);
    RUN_TEST(test_crypto_is_zero_not_zero);
    
    // Secure memory tests
    RUN_TEST(test_secure_zero);
    RUN_TEST(test_secure_alloc_free);
    
    // PBKDF2 tests
    RUN_TEST(test_pbkdf2_basic);
    RUN_TEST(test_pbkdf2_consistency);
    RUN_TEST(test_pbkdf2_different_passwords);
    
    // Hex encoding tests
    RUN_TEST(test_hex_encode);
    RUN_TEST(test_hex_decode);
    
    TEST_SUITE_END();
}
