/**
 * @file vj_mbedtls_config.hpp
 * @brief mbedTLS 3.6 config for VJ crypto and the project-owned TLS client.
 *
 * Used via -DMBEDTLS_CONFIG_FILE="vj_mbedtls_config.hpp" when compiling vendored mbedTLS.
 */
#ifndef VJ_MBEDTLS_CONFIG_H
#define VJ_MBEDTLS_CONFIG_H

/* System */
#define MBEDTLS_HAVE_ASM

/* Platform (system calloc/free — avoids fixed-buffer fragmentation in PBKDF2) */
#define MBEDTLS_PLATFORM_C

/* Hash + MD + HMAC + KDF */
#define MBEDTLS_MD5_C
#define MBEDTLS_SHA1_C
#define MBEDTLS_SHA256_C
#define MBEDTLS_SHA384_C
#define MBEDTLS_SHA512_C
#define MBEDTLS_MD_C
#define MBEDTLS_HKDF_C
#define MBEDTLS_PKCS5_C
#define MBEDTLS_AES_C
#define MBEDTLS_CIPHER_C
#define MBEDTLS_CIPHER_MODE_CBC
#define MBEDTLS_CIPHER_MODE_CTR

/* RSA PKCS#1 v1.5 verify (tier A: JWK n/e import, RS256) */
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_OID_C
#define MBEDTLS_RSA_C
#define MBEDTLS_PKCS1_V15
#define MBEDTLS_PKCS1_V21

/* P-256 / ES256 (JWT legacy interop) */
#define MBEDTLS_ECP_C
#define MBEDTLS_ECDSA_C
#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
#define MBEDTLS_ECP_DP_SECP384R1_ENABLED
#define MBEDTLS_PK_CAN_ECDSA_SIGN
#define MBEDTLS_PK_CAN_ECDSA_VERIFY
#define MBEDTLS_PK_CAN_ECDSA_SOME
#define MBEDTLS_PK_HAVE_ECC_KEYS
#define MBEDTLS_PSA_UTIL_HAVE_ECDSA

/* TLS client certificate-chain validation and key exchange */
#define MBEDTLS_HAVE_TIME
#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_PROTO_TLS1_2
#define MBEDTLS_SSL_SERVER_NAME_INDICATION
#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
#define MBEDTLS_FS_IO
#define MBEDTLS_CTR_DRBG_C
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_GCM_C
#define MBEDTLS_CIPHER_MODE_GCM_C
#define MBEDTLS_ECDH_C
#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED

/* Keep the first adapter surface bounded to certificate-based TLS 1.2. */
#define MBEDTLS_SSL_CIPHERSUITES \
    MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256, \
    MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384, \
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, \
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384

/* Tier B: SPKI / PEM public-key import */
#define MBEDTLS_BASE64_C
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
#define MBEDTLS_PEM_PARSE_C

/* Utilities */
#define MBEDTLS_CONSTANT_TIME_C
#define MBEDTLS_ERROR_C

/* Disable PSA/TLS/X509 — not needed for digest/HMAC/HKDF/PBKDF2 */
/* (all other features remain undefined) */

#endif /* VJ_MBEDTLS_CONFIG_H */
