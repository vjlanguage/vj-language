#ifndef VJ_CRYPTO_SODIUM_INIT_HPP
#define VJ_CRYPTO_SODIUM_INIT_HPP

#ifdef VJ_USE_LIBSODIUM

#include <sodium.h>
#include <atomic>
#include <mutex>

namespace vj::crypto::detail {

template <int (*Initialize)()>
inline int sodium_init_once_using() {
    static std::atomic<bool> initialized{false};
    if (initialized.load(std::memory_order_acquire)) {
        return 0;
    }

    static std::mutex initialization_mutex;
    std::lock_guard lock(initialization_mutex);
    if (initialized.load(std::memory_order_relaxed)) {
        return 0;
    }
    if (Initialize() < 0) {
        return -1;
    }

    initialized.store(true, std::memory_order_release);
    return 0;
}

}  // namespace vj::crypto::detail

inline int vj_sodium_init_once() {
    return vj::crypto::detail::sodium_init_once_using<&sodium_init>();
}

#endif

#endif
