#pragma once

#include "vj/component_candidate_allocator.hpp"
#include <cstdint>
#include <vector>

namespace vj::engine::cpp {

enum class ComponentNativeImageRelocationKind : std::uint8_t {
    Operation = 1,
    OperationBatch = 2,
    Transfer = 3,
};

struct ComponentNativeImageCfiStep {
    std::uint32_t code_offset = 0;
    std::uint8_t kind = 0;
    std::uint32_t dwarf_register = 0;
    std::int32_t offset = 0;
};

// All indexes are into immutable checked-program data. They are deliberately
// semantic indexes rather than addresses so the image can be relocated into a
// different process.
struct ComponentNativeImageRelocation {
    std::uint32_t code_offset = 0;
    ComponentNativeImageRelocationKind kind = ComponentNativeImageRelocationKind::Operation;
    std::uint32_t function = 0;
    std::uint32_t index = 0;
    std::uint32_t auxiliary = 0;
};

struct ComponentNativeImageFunction {
    using Code = std::vector<std::uint8_t, ComponentCandidateAllocator<std::uint8_t>>;
    using Cfi = std::vector<ComponentNativeImageCfiStep,
        ComponentCandidateAllocator<ComponentNativeImageCfiStep>>;
    using Relocations = std::vector<ComponentNativeImageRelocation,
        ComponentCandidateAllocator<ComponentNativeImageRelocation>>;

    Code code;
    Cfi cfi;
    Relocations relocations;

    explicit ComponentNativeImageFunction(
        std::shared_ptr<ComponentCandidateMemory> memory = {})
        : code(ComponentCandidateAllocator<std::uint8_t>{memory}),
          cfi(ComponentCandidateAllocator<ComponentNativeImageCfiStep>{memory}),
          relocations(ComponentCandidateAllocator<ComponentNativeImageRelocation>{std::move(memory)}) {}
};

struct ComponentNativeImage {
    static constexpr std::uint32_t format_version = 1;
    // Version 6 adds x86-64 checked predecessor-transfer relocation sites;
    // older serialized images must never be loaded under the new patch ABI.
    static constexpr std::uint32_t current_emitter_version = 6;
    std::uint32_t emitter_version = current_emitter_version;
    using Functions = std::vector<ComponentNativeImageFunction,
        ComponentCandidateAllocator<ComponentNativeImageFunction>>;
    Functions functions;

    explicit ComponentNativeImage(std::shared_ptr<ComponentCandidateMemory> memory = {})
        : functions(ComponentCandidateAllocator<ComponentNativeImageFunction>{std::move(memory)}) {}
};

} // namespace vj::engine::cpp
