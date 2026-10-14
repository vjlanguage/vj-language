#pragma once

#include <memory>
#include <string>
#include <cstdint>

namespace vj::engine::cpp {
// Same-build provider admission. The identity denotes the linked LLVM registry,
// not the provider image. Initialization runs before exposing compiler symbols.
struct CodegenTargetApi {
    std::uint32_t version, size;
    std::uintptr_t registry_identity;
    bool (*initialize)() noexcept;
};
inline constexpr std::uint32_t codegenTargetAbiVersion = 1;
using CodegenTargetQuery = const CodegenTargetApi* (*)() noexcept;
// Product-relative loading only. Every opaque compiler/code owner retains this
// module until provider destructors and generated entries have retired.
class CodegenModule final {
public:
    static std::shared_ptr<const CodegenModule> load(const std::string& stem, std::string& error);
    ~CodegenModule();
    void* symbol(const char* name) const noexcept;
    CodegenModule(const CodegenModule&) = delete;
    CodegenModule& operator=(const CodegenModule&) = delete;
private:
    struct Impl;
    explicit CodegenModule(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
} // namespace vj::engine::cpp
