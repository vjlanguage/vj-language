#pragma once

/**
 * @file object_file_view.hpp
 * @brief C++20 enum mappings for object-file metadata.
 */

#include "vj/object_file.hpp"

#include <cstdint>
#include <type_traits>

namespace vj {

enum class ObjectFileFormat : int {
    Unknown = OBJ_FORMAT_UNKNOWN,
    Elf = OBJ_FORMAT_ELF,
    MachO = OBJ_FORMAT_MACHO,
    Coff = OBJ_FORMAT_COFF,
    Pe = OBJ_FORMAT_PE,
    Wasm = OBJ_FORMAT_WASM,
};

enum class ObjectFileArchitecture : int {
    Unknown = OBJ_ARCH_UNKNOWN,
    X86 = OBJ_ARCH_X86,
    X86_64 = OBJ_ARCH_X86_64,
    Arm = OBJ_ARCH_ARM,
    Arm64 = OBJ_ARCH_ARM64,
    Mips = OBJ_ARCH_MIPS,
    RiscV = OBJ_ARCH_RISCV,
    Wasm32 = OBJ_ARCH_WASM32,
    Wasm64 = OBJ_ARCH_WASM64,
};

enum class ObjectSymbolType : int {
    Unknown = OBJ_SYM_TYPE_UNKNOWN,
    Data = OBJ_SYM_TYPE_DATA,
    Function = OBJ_SYM_TYPE_FUNCTION,
    Section = OBJ_SYM_TYPE_SECTION,
    File = OBJ_SYM_TYPE_FILE,
    Common = OBJ_SYM_TYPE_COMMON,
    ThreadLocal = OBJ_SYM_TYPE_TLS,
};

enum class ObjectSymbolBinding : int {
    Local = OBJ_SYM_BIND_LOCAL,
    Global = OBJ_SYM_BIND_GLOBAL,
    Weak = OBJ_SYM_BIND_WEAK,
};

enum class ObjectSectionType : int {
    Null = SEC_TYPE_NULL,
    Code = SEC_TYPE_CODE,
    Data = SEC_TYPE_DATA,
    Bss = SEC_TYPE_BSS,
    Debug = SEC_TYPE_DEBUG,
    SymbolTable = SEC_TYPE_SYMTAB,
    StringTable = SEC_TYPE_STRTAB,
    Rela = SEC_TYPE_RELA,
    Hash = SEC_TYPE_HASH,
    Dynamic = SEC_TYPE_DYNAMIC,
    Note = SEC_TYPE_NOTE,
    Rel = SEC_TYPE_REL,
    DynamicSymbols = SEC_TYPE_DYNSYM,
};

enum class ObjectSectionFlag : std::uint32_t {
    Write = SEC_FLAG_WRITE,
    Alloc = SEC_FLAG_ALLOC,
    Exec = SEC_FLAG_EXEC,
    Merge = SEC_FLAG_MERGE,
    Strings = SEC_FLAG_STRINGS,
    ThreadLocal = SEC_FLAG_TLS,
};

enum class ObjectRelocationType : int {
    None = REL_TYPE_NONE,
    Absolute = REL_TYPE_ABSOLUTE,
    PcRelative = REL_TYPE_PC_RELATIVE,
    Got = REL_TYPE_GOT,
    Plt = REL_TYPE_PLT,
    Copy = REL_TYPE_COPY,
};

static_assert(static_cast<int>(ObjectFileFormat::MachO) == OBJ_FORMAT_MACHO);
static_assert(static_cast<int>(ObjectFileArchitecture::Arm64) == OBJ_ARCH_ARM64);
static_assert(static_cast<int>(ObjectSymbolType::Function) == OBJ_SYM_TYPE_FUNCTION);
static_assert(static_cast<int>(ObjectSectionType::Code) == SEC_TYPE_CODE);
static_assert(static_cast<std::uint32_t>(ObjectSectionFlag::Exec) == SEC_FLAG_EXEC);
static_assert(static_cast<int>(ObjectRelocationType::PcRelative) == REL_TYPE_PC_RELATIVE);
static_assert(std::is_trivially_copyable_v<ObjectFileFormat>);

}  // namespace vj
