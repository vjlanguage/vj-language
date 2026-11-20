#pragma once

#include <asmjit/core.h>
#include "vj/admitted_continuation_operation.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace vj::engine::cpp {

// Code-relative CFI state transitions produced by the instruction emitter.
// Offsets describe the PC immediately after the corresponding instruction.
enum class DirectCfiKind { DefineCfa, RegisterOffset, RestoreRegister };
struct DirectCfiStep {
    std::uint32_t code_offset;
    DirectCfiKind kind;
    std::uint32_t dwarf_register;
    std::int32_t offset;
};
struct DirectFunctionRange {
    using CfiSteps = std::vector<DirectCfiStep,
        ComponentCandidateAllocator<DirectCfiStep>>;

    std::size_t offset = 0;
    std::size_t size = 0;
    CfiSteps cfi;

    DirectFunctionRange() = default;
    DirectFunctionRange(std::size_t offset, std::size_t size,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {})
        : offset(offset), size(size),
          cfi(ComponentCandidateAllocator<DirectCfiStep>{std::move(candidate_memory)}) {}
};

// A serialized AArch64 image stores pointer materialization sites separately
// from its code bytes. The loader writes the process-local target into these
// sites before the mapping becomes executable; raw pointers are never persisted
// in the package itself.
struct DirectPointerPatch {
    std::size_t offset = 0;
    std::uintptr_t value = 0;
    std::uint8_t reg = 1;
    // 0 is the original AArch64 mov-wide site; 1 is an x86-64 movabs site.
    // The encoding is part of the in-process admission contract and is never
    // persisted as a raw pointer in the artifact.
    std::uint8_t encoding = 0;
};

class DirectCodeMemory;

// Callable entries borrow this allocation. Its owner must outlive all activations.
// Teardown deregisters unwind metadata before releasing the executable mapping.
class DirectCodeAllocation final {
public:
    ~DirectCodeAllocation();
    DirectCodeAllocation(const DirectCodeAllocation&) = delete;
    DirectCodeAllocation& operator=(const DirectCodeAllocation&) = delete;
    [[nodiscard]] std::span<const std::uintptr_t> entries() const noexcept { return entries_; }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    // Optional one-shot attribution for a component function's native range.
    // It is emitted only when the existing code-profile sink is enabled.
    void profile_component_code_range(const void* generation, std::uint32_t function,
                                      std::string_view function_name, const char* tier) const noexcept;
private:
    using Operations = std::vector<std::unique_ptr<const AdmittedContinuationOperation>,
        ComponentCandidateAllocator<std::unique_ptr<const AdmittedContinuationOperation>>>;
    // Attach before publishing entries. Individual descriptor addresses remain
    // stable across vector movement and live until executable retirement.
    void retain_operations(Operations operations) noexcept {
        operations_ = std::move(operations);
    }
    friend class DirectCodeMemory;
    struct Runtime;
    explicit DirectCodeAllocation(std::shared_ptr<Runtime> runtime,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory,
        ComponentCandidateMemory::ExternalReservation candidate_charge);
    std::shared_ptr<Runtime> runtime_;
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_;
    ComponentCandidateMemory::ExternalReservation candidate_code_charge_;
    std::vector<std::uintptr_t, ComponentCandidateAllocator<std::uintptr_t>> entries_;
    std::vector<std::uint8_t, ComponentCandidateAllocator<std::uint8_t>> unwind_;
    std::vector<std::size_t, ComponentCandidateAllocator<std::size_t>> fdes_;
    Operations operations_;
    void* base_ = nullptr;
    std::size_t size_ = 0;
#if defined(__linux__) && defined(__x86_64__)
    // OS mapping extent for independently sealed Linux x86-64 code pages.
    std::size_t mapped_size_ = 0;
#endif
    bool registered_ = false;
    std::uint64_t profile_resource_ = 0;
};

// The compiler uses private CodeHolder buffers. Admission consumes relocation
// state and returns entries only after copy/cache synchronization and CFI registration.
// There is no LLVM registry, object parser, symbol lookup or executable patch API.
class DirectCodeMemory final {
public:
    [[nodiscard]] static std::unique_ptr<DirectCodeMemory> create(std::string& error,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {});
    [[nodiscard]] const asmjit::Environment& environment() const noexcept;
    [[nodiscard]] std::unique_ptr<DirectCodeAllocation> admit(asmjit::CodeHolder& code,
        std::span<const DirectFunctionRange> functions, std::string& error);
    [[nodiscard]] std::unique_ptr<DirectCodeAllocation> admit_serialized(
        std::span<const std::uint8_t> text,
        std::span<const DirectFunctionRange> functions,
        std::span<const DirectPointerPatch> patches,
        std::string& error);
    ~DirectCodeMemory();
    DirectCodeMemory(const DirectCodeMemory&) = delete;
    DirectCodeMemory& operator=(const DirectCodeMemory&) = delete;
private:
    explicit DirectCodeMemory(std::shared_ptr<DirectCodeAllocation::Runtime> runtime,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory,
        ComponentCandidateMemory::ExternalReservation manager_charge);
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_;
    ComponentCandidateMemory::ExternalReservation manager_charge_;
    std::shared_ptr<DirectCodeAllocation::Runtime> runtime_;
};

} // namespace vj::engine::cpp
