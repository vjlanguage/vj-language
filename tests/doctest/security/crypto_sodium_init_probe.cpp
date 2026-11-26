#include <sodium.h>
#include "vj/crypto_sodium_init.hpp"

extern "C" int test_sodium_init(void);

extern "C" int vj_sodium_init_from_second_translation_unit(void) {
    return vj::crypto::detail::sodium_init_once_using<&test_sodium_init>();
}
