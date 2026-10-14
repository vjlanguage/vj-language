/**
 * @file crypto_sodium_internal.hpp
 * @brief Shared libsodium init helper for crypto.c / crypto_third_party.c
 */
#ifndef VJ_CRYPTO_SODIUM_INTERNAL_H
#define VJ_CRYPTO_SODIUM_INTERNAL_H

#ifdef VJ_USE_LIBSODIUM

#include "sodium.h"

static inline int vj_sodium_init_once(void) {
    static volatile int initialized = 0;
    if (!initialized) {
        if (sodium_init() < 0) {
            return -1;
        }
        initialized = 1;
    }
    return 0;
}

#endif /* VJ_USE_LIBSODIUM */

#endif /* VJ_CRYPTO_SODIUM_INTERNAL_H */
