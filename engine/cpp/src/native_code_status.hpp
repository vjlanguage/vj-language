#pragma once
#include <asmjit/core.h>
#include <new>
#include <string>

namespace vj::engine::cpp {

inline bool native_code_error(asmjit::Error status, const char* phase, std::string& error) {
    if (status == asmjit::Error::kOk) return false;
    // Preserve resource failure before any diagnostic allocation or rejection.
    if (status == asmjit::Error::kOutOfMemory) throw std::bad_alloc{};
    if (error.empty())
        error = std::string("native code ") + phase + ": " + asmjit::stringify_error(status);
    return true;
}

class NativeCodeErrorHandler final : public asmjit::ErrorHandler {
    std::string& error_;
    const char* phase_;
public:
    NativeCodeErrorHandler(std::string& error, const char* phase) noexcept
        : error_(error), phase_(phase) {}
    void handle_error(asmjit::Error status, const char*, asmjit::BaseEmitter*) override {
        // AsmJit invokes this through its error-callback boundary. Allocation
        // failure is reported again by the checked emitter call; letting the
        // exception escape here terminates before the owning compiler can
        // preserve its checked-execution fallback.
        try {
            (void)native_code_error(status, phase_, error_);
        } catch (...) {
            // The direct caller observes the same status and handles it there.
        }
    }
};

} // namespace vj::engine::cpp
