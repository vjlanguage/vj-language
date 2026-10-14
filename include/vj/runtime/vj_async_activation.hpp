#pragma once

#include <cstddef>
#include <cstdint>

enum class VjAsyncActivationBackend : std::uint8_t {
    Vm = 1,
    Native = 2,
};

struct VjAsyncActivationKey {
    VjAsyncActivationBackend backend = VjAsyncActivationBackend::Vm;
    void* owner = nullptr;
    std::uint32_t resume_state = 0;
};

// Logical async state shared by every physical execution backend. The VM
// stack, native fiber, and stackless frame remain backend-owned; this record is
// the stable activation contract used for lifecycle and tiering feedback.
struct VjAsyncActivation {
    VjAsyncActivationKey key;
    std::uint64_t suspend_count = 0;
    std::uint64_t resume_count = 0;
    std::uint64_t failed_resume_count = 0;
    bool suspended = false;
};
