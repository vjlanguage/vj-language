/**
 * ELF Object File Parser
 * 
 * Parses ELF (Executable and Linkable Format) object files used on Linux and Unix systems.
 * Supports both 32-bit and 64-bit ELF files in little-endian and big-endian formats.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/object_file.hpp"

#include "vj/object_file_elf_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

// ELF magic number
#define ELF_MAGIC_0 0x7F
#define ELF_MAGIC_1 'E'
#define ELF_MAGIC_2 'L'
#define ELF_MAGIC_3 'F'

// ELF classes
#define ELFCLASS32 1
#define ELFCLASS64 2

// ELF data encoding
#define ELFDATA2LSB 1  // Little-endian
#define ELFDATA2MSB 2  // Big-endian

// ELF file types
#define ET_NONE 0      // No file type
#define ET_REL  1      // Relocatable file
#define ET_EXEC 2      // Executable file
#define ET_DYN  3      // Shared object file
#define ET_CORE 4      // Core file

// Section header types
#define SHT_NULL     0   // Inactive section
#define SHT_PROGBITS 1   // Program data
#define SHT_SYMTAB   2   // Symbol table
#define SHT_STRTAB   3   // String table
#define SHT_RELA     4   // Relocation entries with addends
#define SHT_HASH     5   // Symbol hash table
#define SHT_DYNAMIC  6   // Dynamic linking info
#define SHT_NOTE     7   // Notes
#define SHT_NOBITS   8   // BSS (uninitialized data)
#define SHT_REL      9   // Relocation entries without addends
#define SHT_SHLIB    10  // Reserved
#define SHT_DYNSYM   11  // Dynamic linker symbol table

// Section flags
#define SHF_WRITE     0x1        // Writable
#define SHF_ALLOC     0x2        // Occupies memory during execution
#define SHF_EXECINSTR 0x4        // Executable
#define SHF_MERGE     0x10       // Mergeable
#define SHF_STRINGS   0x20       // Contains null-terminated strings
#define SHF_TLS       0x400      // Thread-local storage

// Symbol binding
#define STB_LOCAL  0   // Local symbol
#define STB_GLOBAL 1   // Global symbol
#define STB_WEAK   2   // Weak symbol

// Symbol types
#define STT_NOTYPE  0  // Not specified
#define STT_OBJECT  1  // Data object
#define STT_FUNC    2  // Function
#define STT_SECTION 3  // Section
#define STT_FILE    4  // File name
#define STT_COMMON  5  // Common data object
#define STT_TLS     6  // Thread-local storage

// Special section indices
#define SHN_UNDEF     0       // Undefined section
#define SHN_ABS       0xfff1  // Absolute values
#define SHN_COMMON    0xfff2  // Common symbols

namespace {

// ELF32 Header
// NOLINTBEGIN(readability-identifier-naming): names mirror the ELF file format.
struct Elf32_Ehdr {
    unsigned char e_ident[16];  // Magic number and other info
    uint16_t e_type;            // Object file type
    uint16_t e_machine;         // Machine type
    uint32_t e_version;         // Object file version
    uint32_t e_entry;           // Entry point address
    uint32_t e_phoff;           // Program header offset
    uint32_t e_shoff;           // Section header offset
    uint32_t e_flags;           // Processor-specific flags
    uint16_t e_ehsize;          // ELF header size
    uint16_t e_phentsize;       // Program header entry size
    uint16_t e_phnum;           // Number of program headers
    uint16_t e_shentsize;       // Section header entry size
    uint16_t e_shnum;           // Number of section headers
    uint16_t e_shstrndx;        // String table section index
};

// ELF64 Header
struct Elf64_Ehdr {
    unsigned char e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
};

// ELF32 Section Header
struct Elf32_Shdr {
    uint32_t sh_name;       // Section name (string table index)
    uint32_t sh_type;       // Section type
    uint32_t sh_flags;      // Section flags
    uint32_t sh_addr;       // Section virtual address
    uint32_t sh_offset;     // Section file offset
    uint32_t sh_size;       // Section size in bytes
    uint32_t sh_link;       // Link to another section
    uint32_t sh_info;       // Additional section info
    uint32_t sh_addralign;  // Section alignment
    uint32_t sh_entsize;    // Entry size if section holds table
};

// ELF64 Section Header
struct Elf64_Shdr {
    uint32_t sh_name;
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_addr;
    uint64_t sh_offset;
    uint64_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint64_t sh_addralign;
    uint64_t sh_entsize;
};

// ELF32 Symbol
struct Elf32_Sym {
    uint32_t st_name;   // Symbol name (string table index)
    uint32_t st_value;  // Symbol value
    uint32_t st_size;   // Symbol size
    unsigned char st_info;    // Symbol type and binding
    unsigned char st_other;   // Symbol visibility
    uint16_t st_shndx;  // Section index
};

// ELF64 Symbol
struct Elf64_Sym {
    uint32_t st_name;
    unsigned char st_info;
    unsigned char st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
};

// ELF32 Relocation (no addend)
struct Elf32_Rel {
    uint32_t r_offset;  // Address
    uint32_t r_info;    // Relocation type and symbol index
};

// ELF32 Relocation with addend
struct Elf32_Rela {
    uint32_t r_offset;
    uint32_t r_info;
    int32_t r_addend;
};

// ELF64 Relocation
struct Elf64_Rel {
    uint64_t r_offset;
    uint64_t r_info;
};

// ELF64 Relocation with addend
struct Elf64_Rela {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t r_addend;
};
// NOLINTEND(readability-identifier-naming)

// Helper macros for symbol info
#define ELF32_ST_BIND(i)   ((i) >> 4)
#define ELF32_ST_TYPE(i)   ((i) & 0xf)
#define ELF64_ST_BIND(i)   ((i) >> 4)
#define ELF64_ST_TYPE(i)   ((i) & 0xf)

#define ELF32_R_SYM(i)     ((i) >> 8)
#define ELF32_R_TYPE(i)    ((unsigned char)(i))
#define ELF64_R_SYM(i)     ((i) >> 32)
#define ELF64_R_TYPE(i)    ((i) & 0xffffffffL)

// Parser context
struct ElfContext {
    const uint8_t* data;
    size_t size;
    bool is_64bit;
    bool is_little_endian;
    ObjectFileInfo* info;
};

} // namespace

// Byte swap utilities
static uint16_t swap16(uint16_t val) {
    return (val >> 8) | (val << 8);
}

static uint32_t swap32(uint32_t val) {
    return ((val >> 24) & 0xff) |
           ((val >> 8) & 0xff00) |
           ((val << 8) & 0xff0000) |
           ((val << 24) & 0xff000000);
}

static uint64_t swap64(uint64_t val) {
    return ((val >> 56) & 0xffULL) |
           ((val >> 40) & 0xff00ULL) |
           ((val >> 24) & 0xff0000ULL) |
           ((val >> 8) & 0xff000000ULL) |
           ((val << 8) & 0xff00000000ULL) |
           ((val << 24) & 0xff0000000000ULL) |
           ((val << 40) & 0xff000000000000ULL) |
           ((val << 56) & 0xff00000000000000ULL);
}

// Read functions with endian handling
static uint16_t read_u16(ElfContext* ctx, uint16_t val) {
    return ctx->is_little_endian ? val : swap16(val);
}

static uint32_t read_u32(ElfContext* ctx, uint32_t val) {
    return ctx->is_little_endian ? val : swap32(val);
}

static uint64_t read_u64(ElfContext* ctx, uint64_t val) {
    return ctx->is_little_endian ? val : swap64(val);
}

// Machine architecture mapping
static ObjectArchitecture get_architecture(uint16_t machine) {
    switch (machine) {
        case 0x03: return OBJ_ARCH_X86;     // EM_386
        case 0x3E: return OBJ_ARCH_X86_64;  // EM_X86_64
        case 0x28: return OBJ_ARCH_ARM;     // EM_ARM
        case 0xB7: return OBJ_ARCH_ARM64;   // EM_AARCH64
        case 0x08: return OBJ_ARCH_MIPS;    // EM_MIPS
        case 0xF3: return OBJ_ARCH_RISCV;   // EM_RISCV
        default: return OBJ_ARCH_UNKNOWN;
    }
}

// Convert ELF symbol type to our type
static ObjSymbolType elf_to_symbol_type(unsigned char st_type) {
    switch (st_type) {
        case STT_FUNC: return OBJ_SYM_TYPE_FUNCTION;
        case STT_OBJECT: return OBJ_SYM_TYPE_DATA;
        case STT_SECTION: return OBJ_SYM_TYPE_SECTION;
        case STT_FILE: return OBJ_SYM_TYPE_FILE;
        case STT_COMMON: return OBJ_SYM_TYPE_DATA;
        default: return OBJ_SYM_TYPE_UNKNOWN;
    }
}

// Convert ELF symbol binding to our binding
static ObjSymbolBinding elf_to_symbol_binding(unsigned char st_bind) {
    switch (st_bind) {
        case STB_LOCAL: return OBJ_SYM_BIND_LOCAL;
        case STB_GLOBAL: return OBJ_SYM_BIND_GLOBAL;
        case STB_WEAK: return OBJ_SYM_BIND_WEAK;
        default: return OBJ_SYM_BIND_LOCAL;
    }
}

// Read string from string table
static const char* read_string(ElfContext* ctx, uint64_t strtab_offset, uint32_t offset) {
    if (strtab_offset + offset >= ctx->size) {
        return "";
    }
    return (const char*)(ctx->data + strtab_offset + offset);
}

// Parse ELF32 file
static bool parse_elf32(ElfContext* ctx) { // NOLINT(readability-function-size): ELF32 header/section validation is one bounded format-parse state machine.
    if (ctx->size < sizeof(Elf32_Ehdr)) {
        fprintf(stderr, "ELF file too small\n");
        return false;
    }

    const Elf32_Ehdr* ehdr = (const Elf32_Ehdr*)ctx->data;
    
    // Read header fields
    uint16_t const e_type = read_u16(ctx, ehdr->e_type);
    uint16_t const e_machine = read_u16(ctx, ehdr->e_machine);
    uint32_t const e_shoff = read_u32(ctx, ehdr->e_shoff);
    uint16_t const e_shnum = read_u16(ctx, ehdr->e_shnum);
    uint16_t const e_shstrndx = read_u16(ctx, ehdr->e_shstrndx);
    uint16_t const e_shentsize = read_u16(ctx, ehdr->e_shentsize);

    ctx->info->arch = get_architecture(e_machine);
    ctx->info->is_relocatable = (e_type == ET_REL);

    // Read section headers
    if (e_shoff == 0 || e_shnum == 0) {
        return true;  // No sections, but valid ELF
    }

    if (e_shoff + ((uint64_t)e_shnum * e_shentsize) > ctx->size) {
        fprintf(stderr, "Invalid section header table\n");
        return false;
    }

    const Elf32_Shdr* shdrs = (const Elf32_Shdr*)(ctx->data + e_shoff);
    
    // Get string table section for section names
    if (e_shstrndx >= e_shnum) {
        fprintf(stderr, "Invalid string table index\n");
        return false;
    }
    
    const Elf32_Shdr* shstrtab = &shdrs[e_shstrndx];
    uint32_t const shstrtab_offset = read_u32(ctx, shstrtab->sh_offset);

    // Allocate sections array
    ctx->info->sections = static_cast<decltype(ctx->info->sections)>(vj_heap_calloc(e_shnum, sizeof(ObjectSection)));
    ctx->info->num_sections = 0;

    // Track symbol table locations
    uint32_t symtab_offset = 0;
    uint32_t symtab_size = 0;
    uint32_t symtab_entsize = 0;
    uint32_t strtab_offset = 0;
    bool found_symtab = false;

    // Parse sections
    for (uint16_t i = 0; i < e_shnum; i++) {
        const Elf32_Shdr* shdr = &shdrs[i];

        uint32_t const sh_name = read_u32(ctx, shdr->sh_name);
        uint32_t const sh_type = read_u32(ctx, shdr->sh_type);
        uint32_t const sh_flags = read_u32(ctx, shdr->sh_flags);
        uint32_t const sh_addr = read_u32(ctx, shdr->sh_addr);
        uint32_t const sh_offset = read_u32(ctx, shdr->sh_offset);
        uint32_t const sh_size = read_u32(ctx, shdr->sh_size);
        uint32_t const sh_link = read_u32(ctx, shdr->sh_link);
        uint32_t const sh_entsize = read_u32(ctx, shdr->sh_entsize);

        ObjectSection* section = &ctx->info->sections[ctx->info->num_sections++];
        section->name = vj_heap_strdup(read_string(ctx, shstrtab_offset, sh_name));
        section->size = sh_size;
        section->address = sh_addr;
        section->file_offset = sh_offset;

        // Set section type
        if (sh_flags & SHF_EXECINSTR) {
            section->type = SEC_TYPE_CODE;
        } else if (sh_type == SHT_NOBITS) {
            section->type = SEC_TYPE_BSS;
        } else if (sh_flags & SHF_ALLOC) {
            section->type = SEC_TYPE_DATA;
        } else {
            section->type = SEC_TYPE_DEBUG;
        }

        // Set flags
        section->is_writable = (sh_flags & SHF_WRITE) != 0;
        section->is_executable = (sh_flags & SHF_EXECINSTR) != 0;

        // Track symbol table
        if (sh_type == SHT_SYMTAB) {
            symtab_offset = sh_offset;
            symtab_size = sh_size;
            symtab_entsize = sh_entsize;
            found_symtab = true;
            
            // Get associated string table
            if (sh_link < e_shnum) {
                const Elf32_Shdr* strtab_shdr = &shdrs[sh_link];
                strtab_offset = read_u32(ctx, strtab_shdr->sh_offset);
            }
        }
    }

    // Parse symbol table
    if (found_symtab && symtab_entsize > 0) {
        uint32_t const num_symbols = symtab_size / symtab_entsize;

        ctx->info->symbols = static_cast<decltype(ctx->info->symbols)>(vj_heap_calloc(num_symbols, sizeof(ObjectSymbol)));
        ctx->info->num_symbols = 0;

        const Elf32_Sym* syms = (const Elf32_Sym*)(ctx->data + symtab_offset);

        for (uint32_t i = 0; i < num_symbols; i++) {
            const Elf32_Sym* sym = &syms[i];

            uint32_t const st_name = read_u32(ctx, sym->st_name);
            uint32_t const st_value = read_u32(ctx, sym->st_value);
            uint32_t const st_size = read_u32(ctx, sym->st_size);
            uint16_t const st_shndx = read_u16(ctx, sym->st_shndx);

            unsigned char const st_bind = ELF32_ST_BIND(sym->st_info);
            unsigned char const st_type = ELF32_ST_TYPE(sym->st_info);

            const char* name = read_string(ctx, strtab_offset, st_name);
            if (name[0] == '\0') {
                continue;  // Skip unnamed symbols
            }

            ObjectSymbol* symbol = &ctx->info->symbols[ctx->info->num_symbols++];
            symbol->name = vj_heap_strdup(name);
            symbol->value = st_value;
            symbol->size = st_size;
            symbol->type = elf_to_symbol_type(st_type);
            symbol->binding = elf_to_symbol_binding(st_bind);
            symbol->is_defined = (st_shndx != SHN_UNDEF);
            symbol->section_index = st_shndx;
        }
    }

    return true;
}

// Parse ELF64 file
static bool parse_elf64(ElfContext* ctx) { // NOLINT(readability-function-size): ELF64 header/section validation is one bounded format-parse state machine.
    if (ctx->size < sizeof(Elf64_Ehdr)) {
        fprintf(stderr, "ELF file too small\n");
        return false;
    }

    const Elf64_Ehdr* ehdr = (const Elf64_Ehdr*)ctx->data;

    uint16_t const e_type = read_u16(ctx, ehdr->e_type);
    uint16_t const e_machine = read_u16(ctx, ehdr->e_machine);
    uint64_t const e_shoff = read_u64(ctx, ehdr->e_shoff);
    uint16_t const e_shnum = read_u16(ctx, ehdr->e_shnum);
    uint16_t const e_shstrndx = read_u16(ctx, ehdr->e_shstrndx);
    uint16_t const e_shentsize = read_u16(ctx, ehdr->e_shentsize);

    ctx->info->arch = get_architecture(e_machine);
    ctx->info->is_relocatable = (e_type == ET_REL);

    if (e_shoff == 0 || e_shnum == 0) {
        return true;
    }

    if (e_shoff + ((uint64_t)e_shnum * e_shentsize) > ctx->size) {
        fprintf(stderr, "Invalid section header table\n");
        return false;
    }

    const Elf64_Shdr* shdrs = (const Elf64_Shdr*)(ctx->data + e_shoff);
    
    if (e_shstrndx >= e_shnum) {
        fprintf(stderr, "Invalid string table index\n");
        return false;
    }
    
    const Elf64_Shdr* shstrtab = &shdrs[e_shstrndx];
    uint64_t const shstrtab_offset = read_u64(ctx, shstrtab->sh_offset);

    ctx->info->sections = static_cast<decltype(ctx->info->sections)>(vj_heap_calloc(e_shnum, sizeof(ObjectSection)));
    ctx->info->num_sections = 0;

    uint64_t symtab_offset = 0;
    uint64_t symtab_size = 0;
    uint64_t symtab_entsize = 0;
    uint64_t strtab_offset = 0;
    bool found_symtab = false;

    for (uint16_t i = 0; i < e_shnum; i++) {
        const Elf64_Shdr* shdr = &shdrs[i];

        uint32_t const sh_name = read_u32(ctx, shdr->sh_name);
        uint32_t const sh_type = read_u32(ctx, shdr->sh_type);
        uint64_t const sh_flags = read_u64(ctx, shdr->sh_flags);
        uint64_t const sh_addr = read_u64(ctx, shdr->sh_addr);
        uint64_t const sh_offset = read_u64(ctx, shdr->sh_offset);
        uint64_t const sh_size = read_u64(ctx, shdr->sh_size);
        uint32_t const sh_link = read_u32(ctx, shdr->sh_link);
        uint64_t const sh_entsize = read_u64(ctx, shdr->sh_entsize);

        ObjectSection* section = &ctx->info->sections[ctx->info->num_sections++];
        section->name = vj_heap_strdup(read_string(ctx, shstrtab_offset, sh_name));
        section->size = sh_size;
        section->address = sh_addr;
        section->file_offset = sh_offset;

        if (sh_flags & SHF_EXECINSTR) {
            section->type = SEC_TYPE_CODE;
        } else if (sh_type == SHT_NOBITS) {
            section->type = SEC_TYPE_BSS;
        } else if (sh_flags & SHF_ALLOC) {
            section->type = SEC_TYPE_DATA;
        } else {
            section->type = SEC_TYPE_DEBUG;
        }

        section->is_writable = (sh_flags & SHF_WRITE) != 0;
        section->is_executable = (sh_flags & SHF_EXECINSTR) != 0;

        if (sh_type == SHT_SYMTAB) {
            symtab_offset = sh_offset;
            symtab_size = sh_size;
            symtab_entsize = sh_entsize;
            found_symtab = true;
            
            if (sh_link < e_shnum) {
                const Elf64_Shdr* strtab_shdr = &shdrs[sh_link];
                strtab_offset = read_u64(ctx, strtab_shdr->sh_offset);
            }
        }
    }

    if (found_symtab && symtab_entsize > 0) {
        uint64_t const num_symbols = symtab_size / symtab_entsize;

        ctx->info->symbols = static_cast<decltype(ctx->info->symbols)>(vj_heap_calloc(num_symbols, sizeof(ObjectSymbol)));
        ctx->info->num_symbols = 0;

        const Elf64_Sym* syms = (const Elf64_Sym*)(ctx->data + symtab_offset);

        for (uint64_t i = 0; i < num_symbols; i++) {
            const Elf64_Sym* sym = &syms[i];

            uint32_t const st_name = read_u32(ctx, sym->st_name);
            uint64_t const st_value = read_u64(ctx, sym->st_value);
            uint64_t const st_size = read_u64(ctx, sym->st_size);
            uint16_t const st_shndx = read_u16(ctx, sym->st_shndx);

            unsigned char const st_bind = ELF64_ST_BIND(sym->st_info);
            unsigned char const st_type = ELF64_ST_TYPE(sym->st_info);

            const char* name = read_string(ctx, strtab_offset, st_name);
            if (name[0] == '\0') {
                continue;
            }

            ObjectSymbol* symbol = &ctx->info->symbols[ctx->info->num_symbols++];
            symbol->name = vj_heap_strdup(name);
            symbol->value = st_value;
            symbol->size = st_size;
            symbol->type = elf_to_symbol_type(st_type);
            symbol->binding = elf_to_symbol_binding(st_bind);
            symbol->is_defined = (st_shndx != SHN_UNDEF);
            symbol->section_index = st_shndx;
        }
    }

    return true;
}

// Main ELF parsing function
namespace vj::codegen {

ObjectFileInfo* object_file_read_elf_impl(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        perror("Failed to open ELF file");
        return nullptr;
    }

    // Get file size
    fseek(file, 0, SEEK_END);
    long const file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (file_size < 16) {
        fprintf(stderr, "File too small to be ELF\n");
        fclose(file);
        return nullptr;
    }

    // Read entire file
    uint8_t* data = static_cast<uint8_t*>(vj_heap_alloc(file_size));
    if (!data) {
        perror("Failed to allocate memory");
        fclose(file);
        return nullptr;
    }

    if (fread(data, 1, file_size, file) != (size_t)file_size) {
        perror("Failed to read file");
        vj_heap_free(data);
        fclose(file);
        return nullptr;
    }
    fclose(file);

    // Verify ELF magic
    if (data[0] != ELF_MAGIC_0 || data[1] != ELF_MAGIC_1 ||
        data[2] != ELF_MAGIC_2 || data[3] != ELF_MAGIC_3) {
        fprintf(stderr, "Not a valid ELF file\n");
        vj_heap_free(data);
        return nullptr;
    }

    // Create context
    ElfContext ctx = {};
    ctx.data = data;
    ctx.size = file_size;
    ctx.is_64bit = (data[4] == ELFCLASS64);
    ctx.is_little_endian = (data[5] == ELFDATA2LSB);

    // Allocate result
    ctx.info = static_cast<decltype(ctx.info)>(vj_heap_calloc(1, sizeof(ObjectFileInfo)));
    ctx.info->format = OBJ_FORMAT_ELF;
    ctx.info->filename = vj_heap_strdup(path);

    // Parse based on class
    bool success;
    if (ctx.is_64bit) {
        success = parse_elf64(&ctx);
    } else {
        success = parse_elf32(&ctx);
    }

    vj_heap_free(data);

    if (!success) {
        object_file_free(ctx.info);
        return nullptr;
    }

    return ctx.info;
}

}  // namespace vj::codegen
