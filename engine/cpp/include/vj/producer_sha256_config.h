#ifndef VJ_CPP_PRODUCER_SHA256_CONFIG_H
#define VJ_CPP_PRODUCER_SHA256_CONFIG_H

/* Linux ARM64 producer identity only; hardware use is runtime-dispatched. */
#define MBEDTLS_HAVE_ASM
#define MBEDTLS_SHA256_C
#define MBEDTLS_SHA256_USE_ARMV8_A_CRYPTO_IF_PRESENT

#endif
