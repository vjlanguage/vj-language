#pragma once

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
    std::vector<std::uint8_t> code;
    std::vector<ComponentNativeImageCfiStep> cfi;
    std::vector<ComponentNativeImageRelocation> relocations;
};

struct ComponentNativeImage {
    static constexpr std::uint32_t format_version = 1;
    // Version 6 adds x86-64 checked predecessor-transfer relocation sites;
    // older serialized images must never be loaded under the new patch ABI.
    static constexpr std::uint32_t current_emitter_version = 6;
    std::uint32_t emitter_version = current_emitter_version;
    std::vector<ComponentNativeImageFunction> functions;
};

} // namespace vj::engine::cpp
