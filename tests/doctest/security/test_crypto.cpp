/**
 * VJ Cryptographic Verification Tests
 */

#include <cstdint>
#include "doctest/doctest.h"
#include "vj/crypto.hpp"

#include <cstring>


// ============================================================================
// Hash Tests
// ============================================================================

TEST_CASE("test_sha256_empty") {
    uint8_t digest[VJ_SHA256_DIGEST_SIZE];
    
    vj_sha256((const uint8_t*)"", 0, digest);
    
    // Known SHA-256 of empty string
    // e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
    REQUIRE_MESSAGE(digest[0] == 0xe3, "First byte should match");
    REQUIRE_MESSAGE(digest[1] == 0xb0, "Second byte should match");
    REQUIRE_MESSAGE(digest[31] == 0x55, "Last byte should match");
}

TEST_CASE("test_sha256_hello") {
    uint8_t digest[VJ_SHA256_DIGEST_SIZE];
    const char* message = "hello";
    
    vj_sha256((const uint8_t*)message, strlen(message), digest);
    
    // Known SHA-256 of "hello"
    // 2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824
    REQUIRE_MESSAGE(digest[0] == 0x2c, "First byte should match");
    REQUIRE_MESSAGE(digest[1] == 0xf2, "Second byte should match");
}

TEST_CASE("test_sha512") {
    uint8_t digest[VJ_SHA512_DIGEST_SIZE];
    const char* message = "hello";
    
    vj_sha512((const uint8_t*)message, strlen(message), digest);
    
    // SHA-512 produces 64-byte output
    REQUIRE_MESSAGE((digest[0] != 0 || digest[1] != 0), "Should produce non-zero hash");
}

TEST_CASE("test_hash_incremental") {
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
    
    REQUIRE_MESSAGE(memcmp(digest1, digest2, VJ_SHA256_DIGEST_SIZE) == 0,
           "Incremental and one-shot should match");
}

TEST_CASE("test_hash_digest_size") {
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_MD5) == 16, "MD5 is 16 bytes");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA1) == 20, "SHA1 is 20 bytes");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA256) == 32, "SHA256 is 32 bytes");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA384) == 48, "SHA384 is 48 bytes");
    REQUIRE_MESSAGE(vj_hash_digest_size(VJ_HASH_SHA512) == 64, "SHA512 is 64 bytes");
}

// ============================================================================
// HMAC Tests
// ============================================================================

TEST_CASE("test_hmac_sha256") {
    uint8_t mac[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "hello";

    bool const result = vj_hmac(VJ_HASH_SHA256, (const uint8_t*)key, strlen(key),
                                (const uint8_t*)message, strlen(message), mac);

    REQUIRE_MESSAGE(result == true, "HMAC should succeed");
    
    // Verify it's not all zeros
    int nonzero = 0;
    for (int i = 0; i < VJ_SHA256_DIGEST_SIZE; i++) {
        if (mac[i] != 0) nonzero++;
    }
    REQUIRE_MESSAGE(nonzero > 0, "MAC should not be all zeros");
}

TEST_CASE("test_hmac_consistency") {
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
    
    REQUIRE_MESSAGE(memcmp(mac1, mac2, VJ_SHA256_DIGEST_SIZE) == 0,
           "Same input should produce same MAC");
}

TEST_CASE("test_hmac_different_keys") {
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
    
    REQUIRE_MESSAGE(memcmp(mac1, mac2, VJ_SHA256_DIGEST_SIZE) != 0,
           "Different keys should produce different MACs");
}

// ============================================================================
// HKDF Tests
// ============================================================================

TEST_CASE("test_hkdf_extract") {
    uint8_t prk[VJ_SHA256_DIGEST_SIZE];
    const char* salt = "salt";
    const char* ikm = "input key material";

    bool const result = vj_hkdf_extract(VJ_HASH_SHA256, (const uint8_t*)salt, strlen(salt),
                                        (const uint8_t*)ikm, strlen(ikm), prk);

    REQUIRE_MESSAGE(result == true, "HKDF extract should succeed");
    
    // Verify non-zero output
    int nonzero = 0;
    for (int i = 0; i < VJ_SHA256_DIGEST_SIZE; i++) {
        if (prk[i] != 0) nonzero++;
    }
    REQUIRE_MESSAGE(nonzero > 0, "PRK should not be all zeros");
}

TEST_CASE("test_hkdf_expand") {
    uint8_t prk[VJ_SHA256_DIGEST_SIZE] = {
        0x07, 0x77, 0x09, 0x36, 0x2c, 0x2e, 0x32, 0xdf,
        0x0d, 0xdc, 0x3f, 0x0d, 0xc4, 0x7b, 0xba, 0x63,
        0x90, 0xb6, 0xc7, 0x3b, 0xb5, 0x0f, 0x9c, 0x31,
        0x22, 0xec, 0x84, 0x4a, 0xd7, 0xc2, 0xb3, 0xe5
    };
    uint8_t okm[42];

    bool const result = vj_hkdf_expand(VJ_HASH_SHA256, prk, VJ_SHA256_DIGEST_SIZE,
                                       (const uint8_t*)"info", 4, okm, 42);

    REQUIRE_MESSAGE(result == true, "HKDF expand should succeed");
    
    // Check we got 42 bytes of key material
    int nonzero = 0;
    for (int i = 0; i < 42; i++) {
        if (okm[i] != 0) nonzero++;
    }
    REQUIRE_MESSAGE(nonzero > 0, "OKM should not be all zeros");
}

TEST_CASE("test_hkdf_full") {
    uint8_t okm[64];
    const char* salt = "salt";
    const char* ikm = "input key material";
    const char* info = "context info";

    bool const result =
        vj_hkdf(VJ_HASH_SHA256, (const uint8_t*)salt, strlen(salt), (const uint8_t*)ikm,
                strlen(ikm), (const uint8_t*)info, strlen(info), okm, 64);

    REQUIRE_MESSAGE(result == true, "HKDF should succeed");
}

TEST_CASE("test_hkdf_null_salt") {
    uint8_t okm[32];
    const char* ikm = "input key material";
    
    // HKDF should work with nullptr salt (uses zero salt)
    bool const result =
        vj_hkdf(VJ_HASH_SHA256, nullptr, 0, (const uint8_t*)ikm, strlen(ikm), nullptr, 0, okm, 32);

    REQUIRE_MESSAGE(result == true, "HKDF with nullptr salt should succeed");
}

// ============================================================================
// Signature Tests
// ============================================================================

TEST_CASE("test_create_hmac_signature") {
    uint8_t signature[VJ_SHA256_DIGEST_SIZE];
    const char* key = "secret";
    const char* message = "data to sign";

    bool const result = vj_create_hmac_signature(VJ_HASH_SHA256, (const uint8_t*)key, strlen(key),
                                                 (const uint8_t*)message, strlen(message),
                                                 signature, VJ_SHA256_DIGEST_SIZE);

    REQUIRE_MESSAGE(result == true, "Should create signature");
}

TEST_CASE("test_verify_hmac_signature_valid") {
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

    REQUIRE_MESSAGE(valid == true, "Valid signature should verify");
}

TEST_CASE("test_verify_hmac_signature_invalid_message") {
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

    REQUIRE_MESSAGE(valid == false, "Tampered message should fail verification");
}

TEST_CASE("test_verify_hmac_signature_wrong_key") {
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

    REQUIRE_MESSAGE(valid == false, "Wrong key should fail verification");
}

TEST_CASE("test_verify_hmac_signature_modified") {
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

    REQUIRE_MESSAGE(valid == false, "Modified signature should fail");
}

// ============================================================================
// Constant-Time Comparison Tests
// ============================================================================

TEST_CASE("test_crypto_compare_equal") {
    uint8_t a[] = {0x01, 0x02, 0x03, 0x04};
    uint8_t b[] = {0x01, 0x02, 0x03, 0x04};
    
    REQUIRE_MESSAGE(vj_crypto_compare(a, b, 4) == true, "Equal arrays should compare equal");
}

TEST_CASE("test_crypto_compare_different") {
    uint8_t a[] = {0x01, 0x02, 0x03, 0x04};
    uint8_t b[] = {0x01, 0x02, 0x03, 0x05};
    
    REQUIRE_MESSAGE(vj_crypto_compare(a, b, 4) == false, "Different arrays should not match");
}

TEST_CASE("test_crypto_compare_first_byte_diff") {
    uint8_t a[] = {0x00, 0x02, 0x03, 0x04};
    uint8_t b[] = {0x01, 0x02, 0x03, 0x04};
    
    REQUIRE_MESSAGE(vj_crypto_compare(a, b, 4) == false, "First byte different");
}

TEST_CASE("test_crypto_is_zero_all_zero") {
    uint8_t data[] = {0, 0, 0, 0, 0};
    
    REQUIRE_MESSAGE(vj_crypto_is_zero(data, 5) == true, "All-zero should return true");
}

TEST_CASE("test_crypto_is_zero_not_zero") {
    uint8_t data[] = {0, 0, 1, 0, 0};
    
    REQUIRE_MESSAGE(vj_crypto_is_zero(data, 5) == false, "Non-zero should return false");
}

// ============================================================================
// Secure Memory Tests
// ============================================================================

TEST_CASE("test_secure_zero") {
    uint8_t data[] = {0xFF, 0xEE, 0xDD, 0xCC};
    
    vj_secure_zero(data, 4);
    
    REQUIRE_MESSAGE(data[0] == 0, "First byte should be zero");
    REQUIRE_MESSAGE(data[1] == 0, "Second byte should be zero");
    REQUIRE_MESSAGE(data[2] == 0, "Third byte should be zero");
    REQUIRE_MESSAGE(data[3] == 0, "Fourth byte should be zero");
}

TEST_CASE("test_secure_alloc_free") {
    void* ptr = vj_secure_alloc(64);
    
    REQUIRE_MESSAGE(ptr != nullptr, "Should allocate memory");
    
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

TEST_CASE("test_pbkdf2_basic") {
    uint8_t derived[32];
    const char* password = "password";

    bool const result = vj_pbkdf2(VJ_HASH_SHA256, (const uint8_t*)password, strlen(password),
                                  PBKDF2_TEST_SALT, PBKDF2_TEST_SALT_LEN, 10000, derived, 32);

    REQUIRE_MESSAGE(result == true, "PBKDF2 should succeed");
    
    // Verify non-zero output
    int nonzero = 0;
    for (int i = 0; i < 32; i++) {
        if (derived[i] != 0) nonzero++;
    }
    REQUIRE_MESSAGE(nonzero > 0, "Derived key should not be all zeros");
}

TEST_CASE("test_pbkdf2_consistency") {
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
    
    REQUIRE_MESSAGE(memcmp(derived1, derived2, 32) == 0,
           "Same input should produce same key");
}

TEST_CASE("test_pbkdf2_different_passwords") {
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
    
    REQUIRE_MESSAGE(memcmp(derived1, derived2, 32) != 0,
           "Different passwords should produce different keys");
}

// ============================================================================
// Hex Encoding Tests
// ============================================================================

TEST_CASE("test_hex_encode") {
    uint8_t data[] = {0xDE, 0xAD, 0xBE, 0xEF};
    char hex[16];

    char const* result = vj_hex_encode(data, 4, hex, sizeof(hex));

    REQUIRE_MESSAGE(result != nullptr, "Should encode successfully");
    REQUIRE_MESSAGE(strcmp(hex, "deadbeef") == 0, "Should encode to 'deadbeef'");
}

TEST_CASE("test_hex_decode") {
    const char* hex = "deadbeef";
    uint8_t data[4];

    size_t const len = vj_hex_decode(hex, strlen(hex), data, sizeof(data));

    REQUIRE_MESSAGE(len == 4, "Should decode 4 bytes");
    REQUIRE_MESSAGE(data[0] == 0xDE, "First byte");
    REQUIRE_MESSAGE(data[1] == 0xAD, "Second byte");
    REQUIRE_MESSAGE(data[2] == 0xBE, "Third byte");
    REQUIRE_MESSAGE(data[3] == 0xEF, "Fourth byte");
}

