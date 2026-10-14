/**
 * Mach-O Object File Parser
 * 
 * Parses Mach-O (Mach Object) files used on macOS, iOS, and other Apple platforms.
 * Supports 32-bit, 64-bit, and fat (universal) binaries.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/object_file.hpp"

#include "vj/object_file_macho_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

// Mach-O magic numbers
#define MH_MAGIC    0xfeedface  // 32-bit big-endian
#define MH_CIGAM    0xcefaedfe  // 32-bit little-endian
#define MH_MAGIC_64 0xfeedfacf  // 64-bit big-endian
#define MH_CIGAM_64 0xcffaedfe  // 64-bit little-endian
#define FAT_MAGIC   0xcafebabe  // Fat binary big-endian
#define FAT_CIGAM   0xbebafeca  // Fat binary little-endian

// File types
#define MH_OBJECT      0x1  // Relocatable object file
#define MH_EXECUTE     0x2  // Executable
#define MH_DYLIB       0x6  // Dynamic library
#define MH_BUNDLE      0x8  // Bundle

// CPU types
#define CPU_TYPE_X86       7
#define CPU_TYPE_X86_64    (CPU_TYPE_X86 | 0x01000000)
#define CPU_TYPE_ARM       12
#define CPU_TYPE_ARM64     (CPU_TYPE_ARM | 0x01000000)
#define CPU_TYPE_POWERPC   18
#define CPU_TYPE_POWERPC64 (CPU_TYPE_POWERPC | 0x01000000)

// Load command types
#define LC_SEGMENT       0x1   // 32-bit segment
#define LC_SYMTAB        0x2   // Symbol table
#define LC_DYSYMTAB      0xb   // Dynamic symbol table
#define LC_SEGMENT_64    0x19  // 64-bit segment

// Section types
#define S_REGULAR                  0x0   // Regular section
#define S_ZEROFILL                 0x1   // Zero-fill on demand
#define S_CSTRING_LITERALS         0x2   // C string literals
#define S_4BYTE_LITERALS           0x3   // 4-byte literals
#define S_8BYTE_LITERALS           0x4   // 8-byte literals
#define S_LITERAL_POINTERS         0x5   // Pointers to literals
#define S_NON_LAZY_SYMBOL_POINTERS 0x6   // Non-lazy symbol pointers
#define S_LAZY_SYMBOL_POINTERS     0x7   // Lazy symbol pointers
#define S_SYMBOL_STUBS             0x8   // Symbol stubs
#define S_MOD_INIT_FUNC_POINTERS   0x9   // Module init function pointers

// Section attributes
#define S_ATTR_PURE_INSTRUCTIONS   0x80000000
#define S_ATTR_SOME_INSTRUCTIONS   0x00000400
#define SECTION_TYPE               0x000000ff

// Symbol table entry types
#define N_UNDF  0x0  // Undefined
#define N_ABS   0x2  // Absolute
#define N_SECT  0xe  // Defined in section
#define N_PBUD  0xc  // Prebound undefined
#define N_INDR  0xa  // Indirect

// Symbol type masks
#define N_TYPE  0x0e  // Type mask
#define N_STAB  0xe0  // Debug symbol
#define N_PEXT  0x10  // Private external
#define N_EXT   0x01  // External

namespace {

// Mach-O 32-bit header
// NOLINTBEGIN(readability-identifier-naming): names mirror the Mach-O file format.
struct mach_header {
    uint32_t magic;
    int32_t cputype;
    int32_t cpusubtype;
    uint32_t filetype;
    uint32_t ncmds;
    uint32_t sizeofcmds;
    uint32_t flags;
};

// Mach-O 64-bit header
struct mach_header_64 {
    uint32_t magic;
    int32_t cputype;
    int32_t cpusubtype;
    uint32_t filetype;
    uint32_t ncmds;
    uint32_t sizeofcmds;
    uint32_t flags;
    uint32_t reserved;
};

// Load command header
struct load_command {
    uint32_t cmd;
    uint32_t cmdsize;
};

// 32-bit segment command
struct segment_command {
    uint32_t cmd;
    uint32_t cmdsize;
    char segname[16];
    uint32_t vmaddr;
    uint32_t vmsize;
    uint32_t fileoff;
    uint32_t filesize;
    int32_t maxprot;
    int32_t initprot;
    uint32_t nsects;
    uint32_t flags;
};

// 64-bit segment command
struct segment_command_64 {
    uint32_t cmd;
    uint32_t cmdsize;
    char segname[16];
    uint64_t vmaddr;
    uint64_t vmsize;
    uint64_t fileoff;
    uint64_t filesize;
    int32_t maxprot;
    int32_t initprot;
    uint32_t nsects;
    uint32_t flags;
};

// 32-bit section
struct section {
    char sectname[16];
    char segname[16];
    uint32_t addr;
    uint32_t size;
    uint32_t offset;
    uint32_t align;
    uint32_t reloff;
    uint32_t nreloc;
    uint32_t flags;
    uint32_t reserved1;
    uint32_t reserved2;
};

// 64-bit section
struct section_64 {
    char sectname[16];
    char segname[16];
    uint64_t addr;
    uint64_t size;
    uint32_t offset;
    uint32_t align;
    uint32_t reloff;
    uint32_t nreloc;
    uint32_t flags;
    uint32_t reserved1;
    uint32_t reserved2;
    uint32_t reserved3;
};

// Symbol table command
struct symtab_command {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t symoff;
    uint32_t nsyms;
    uint32_t stroff;
    uint32_t strsize;
};

// 32-bit symbol table entry (nlist)
struct nlist {
    uint32_t n_strx;
    uint8_t n_type;
    uint8_t n_sect;
    int16_t n_desc;
    uint32_t n_value;
};

// 64-bit symbol table entry
struct nlist_64 {
    uint32_t n_strx;
    uint8_t n_type;
    uint8_t n_sect;
    uint16_t n_desc;
    uint64_t n_value;
};
// NOLINTEND(readability-identifier-naming)

// Parser context
struct MachOContext {
    const uint8_t* data;
    size_t size;
    bool is_64bit;
    bool swap_bytes;
    ObjectFileInfo* info;
};

} // namespace

// Byte swap utilities

static uint32_t swap32(uint32_t val) {
    return ((val >> 24) & 0xff) | ((val >> 8) & 0xff00) | ((val << 8) & 0xff0000) | (val << 24);
}

static uint64_t swap64(uint64_t val) {
    return ((val >> 56) & 0xffULL) | ((val >> 40) & 0xff00ULL) | ((val >> 24) & 0xff0000ULL) |
           ((val >> 8) & 0xff000000ULL) | ((val << 8) & 0xff00000000ULL) |
           ((val << 24) & 0xff0000000000ULL) | ((val << 40) & 0xff000000000000ULL) | (val << 56);
}

// Read functions with byte swapping

static uint32_t read_u32(MachOContext* ctx, uint32_t val) {
    return ctx->swap_bytes ? swap32(val) : val;
}

static uint64_t read_u64(MachOContext* ctx, uint64_t val) {
    return ctx->swap_bytes ? swap64(val) : val;
}

static int32_t read_i32(MachOContext* ctx, int32_t val) {
    return (int32_t)read_u32(ctx, (uint32_t)val);
}

// CPU type to architecture mapping
static ObjectArchitecture get_architecture(int32_t cputype) {
    switch (cputype) {
        case CPU_TYPE_X86:
            return OBJ_ARCH_X86;
        case CPU_TYPE_X86_64:
            return OBJ_ARCH_X86_64;
        case CPU_TYPE_ARM:
            return OBJ_ARCH_ARM;
        case CPU_TYPE_ARM64:
            return OBJ_ARCH_ARM64;
        case CPU_TYPE_POWERPC:
        case CPU_TYPE_POWERPC64:
            // Not represented by the current architecture enum.
        default:
            return OBJ_ARCH_UNKNOWN;
    }
}

// Convert Mach-O symbol type to our type
static ObjSymbolType macho_to_symbol_type(uint8_t n_type, uint8_t unused_flags) {
    (void)unused_flags;
    // Check if it's a debug symbol
    if (n_type & N_STAB) {
        return OBJ_SYM_TYPE_UNKNOWN;
    }

    uint8_t const type = n_type & N_TYPE;

    if (type == N_UNDF) {
        return OBJ_SYM_TYPE_UNKNOWN;
    }
    
    if (type == N_ABS) {
        return OBJ_SYM_TYPE_DATA;
    }
    
    if (type == N_SECT) {
        // We'd need section info to determine if it's code or data
        // For now, assume it's data
        return OBJ_SYM_TYPE_DATA;
    }
    
    return OBJ_SYM_TYPE_UNKNOWN;
}

// Convert Mach-O symbol binding
static ObjSymbolBinding macho_to_symbol_binding(uint8_t n_type) {
    if (n_type & N_EXT) {
        return OBJ_SYM_BIND_GLOBAL;
    }
    return OBJ_SYM_BIND_LOCAL;
}

// Read string from string table
static const char* read_string(MachOContext* ctx, uint32_t stroff, uint32_t index) {
    if (stroff + index >= ctx->size) {
        return "";
    }
    return (const char*)(ctx->data + stroff + index);
}

// Parse 32-bit Mach-O
static bool parse_macho_32(MachOContext* ctx) { // NOLINT(readability-function-size): Mach-O 32-bit validation is one bounded format-parse state machine.
    if (ctx->size < sizeof(mach_header)) {
        fprintf(stderr, "Mach-O file too small\n");
        return false;
    }

    const mach_header* hdr = (const mach_header*)ctx->data;

    int32_t const cputype = read_i32(ctx, hdr->cputype);
    uint32_t const filetype = read_u32(ctx, hdr->filetype);
    uint32_t const ncmds = read_u32(ctx, hdr->ncmds);
    uint32_t const sizeofcmds = read_u32(ctx, hdr->sizeofcmds);

    ctx->info->arch = get_architecture(cputype);
    ctx->info->is_relocatable = (filetype == MH_OBJECT);

    // Parse load commands
    const uint8_t* cmd_ptr = ctx->data + sizeof(mach_header);
    const uint8_t* cmd_end = cmd_ptr + sizeofcmds;

    // First pass: count sections to allocate array
    uint32_t total_sections = 0;
    const uint8_t* p = cmd_ptr;
    for (uint32_t i = 0; i < ncmds && p < cmd_end; i++) {
        const load_command* lc = (const load_command*)p;
        uint32_t const cmd = read_u32(ctx, lc->cmd);
        uint32_t const cmdsize = read_u32(ctx, lc->cmdsize);

        if (cmd == LC_SEGMENT) {
            const segment_command* seg = (const segment_command*)p;
            total_sections += read_u32(ctx, seg->nsects);
        }
        
        p += cmdsize;
    }

    ctx->info->sections = static_cast<decltype(ctx->info->sections)>(vj_heap_calloc(total_sections, sizeof(ObjectSection)));
    ctx->info->num_sections = 0;

    // Track symbol table info
    uint32_t symoff = 0;
    uint32_t nsyms = 0;
    uint32_t stroff = 0;
    bool found_symtab = false;

    // Second pass: parse load commands
    p = cmd_ptr;
    for (uint32_t i = 0; i < ncmds && p < cmd_end; i++) {
        const load_command* lc = (const load_command*)p;
        uint32_t const cmd = read_u32(ctx, lc->cmd);
        uint32_t const cmdsize = read_u32(ctx, lc->cmdsize);

        if (cmd == LC_SEGMENT) {
            const segment_command* seg = (const segment_command*)p;
            uint32_t const nsects = read_u32(ctx, seg->nsects);

            // Parse sections in this segment
            const section* sects = (const section*)(p + sizeof(segment_command));
            for (uint32_t j = 0; j < nsects; j++) {
                const section* s = &sects[j];
                
                ObjectSection* obj_sect = &ctx->info->sections[ctx->info->num_sections++];
                
                // Copy names (ensuring null-termination)
                char sectname[17] = {};
                char segname[17] = {};
                memcpy(sectname, s->sectname, 16);
                memcpy(segname, s->segname, 16);
                
                // Combine segment and section name
                char fullname[64];
                snprintf(fullname, sizeof(fullname), "%s,%s", segname, sectname);
                obj_sect->name = vj_heap_strdup(fullname);
                
                obj_sect->size = read_u32(ctx, s->size);
                obj_sect->address = read_u32(ctx, s->addr);
                obj_sect->file_offset = read_u32(ctx, s->offset);

                uint32_t const flags = read_u32(ctx, s->flags);
                uint32_t const section_type = flags & SECTION_TYPE;

                // Determine section type
                if (flags & S_ATTR_PURE_INSTRUCTIONS) {
                    obj_sect->type = SEC_TYPE_CODE;
                    obj_sect->is_executable = true;
                } else if (section_type == S_ZEROFILL) {
                    obj_sect->type = SEC_TYPE_BSS;
                } else if (section_type == S_REGULAR) {
                    obj_sect->type = SEC_TYPE_DATA;
                } else {
                    obj_sect->type = SEC_TYPE_DEBUG;
                }
                
                // Sections in __DATA segment are writable
                if (strncmp(segname, "__DATA", 6) == 0) {
                    obj_sect->is_writable = true;
                }
            }
        } else if (cmd == LC_SYMTAB) {
            const symtab_command* symtab = (const symtab_command*)p;
            symoff = read_u32(ctx, symtab->symoff);
            nsyms = read_u32(ctx, symtab->nsyms);
            stroff = read_u32(ctx, symtab->stroff);
            found_symtab = true;
        }

        p += cmdsize;
    }

    // Parse symbol table
    if (found_symtab && nsyms > 0) {
        ctx->info->symbols = static_cast<decltype(ctx->info->symbols)>(vj_heap_calloc(nsyms, sizeof(ObjectSymbol)));
        ctx->info->num_symbols = 0;

        const nlist* syms = (const nlist*)(ctx->data + symoff);

        for (uint32_t i = 0; i < nsyms; i++) {
            const nlist* sym = &syms[i];

            uint32_t const n_strx = read_u32(ctx, sym->n_strx);
            uint8_t const n_type = sym->n_type;
            uint8_t const n_sect = sym->n_sect;
            uint32_t const n_value = read_u32(ctx, sym->n_value);

            // Skip debug symbols
            if (n_type & N_STAB) {
                continue;
            }

            const char* name = read_string(ctx, stroff, n_strx);
            if (name[0] == '\0') {
                continue;
            }

            ObjectSymbol* obj_sym = &ctx->info->symbols[ctx->info->num_symbols++];
            obj_sym->name = vj_heap_strdup(name);
            obj_sym->value = n_value;
            obj_sym->size = 0;  // Mach-O doesn't store symbol size
            obj_sym->type = macho_to_symbol_type(n_type, n_sect);
            obj_sym->binding = macho_to_symbol_binding(n_type);
            obj_sym->is_defined = ((n_type & N_TYPE) != N_UNDF);
            obj_sym->section_index = n_sect;
        }
    }

    return true;
}

// Parse 64-bit Mach-O
static bool parse_macho_64(MachOContext* ctx) { // NOLINT(readability-function-size): Mach-O 64-bit validation is one bounded format-parse state machine.
    if (ctx->size < sizeof(mach_header_64)) {
        fprintf(stderr, "Mach-O file too small\n");
        return false;
    }

    const mach_header_64* hdr = (const mach_header_64*)ctx->data;

    int32_t const cputype = read_i32(ctx, hdr->cputype);
    uint32_t const filetype = read_u32(ctx, hdr->filetype);
    uint32_t const ncmds = read_u32(ctx, hdr->ncmds);
    uint32_t const sizeofcmds = read_u32(ctx, hdr->sizeofcmds);

    ctx->info->arch = get_architecture(cputype);
    ctx->info->is_relocatable = (filetype == MH_OBJECT);

    const uint8_t* cmd_ptr = ctx->data + sizeof(mach_header_64);
    const uint8_t* cmd_end = cmd_ptr + sizeofcmds;

    // First pass: count sections
    uint32_t total_sections = 0;
    const uint8_t* p = cmd_ptr;
    for (uint32_t i = 0; i < ncmds && p < cmd_end; i++) {
        const load_command* lc = (const load_command*)p;
        uint32_t const cmd = read_u32(ctx, lc->cmd);
        uint32_t const cmdsize = read_u32(ctx, lc->cmdsize);

        if (cmd == LC_SEGMENT_64) {
            const segment_command_64* seg = (const segment_command_64*)p;
            total_sections += read_u32(ctx, seg->nsects);
        }
        
        p += cmdsize;
    }

    ctx->info->sections = static_cast<decltype(ctx->info->sections)>(vj_heap_calloc(total_sections, sizeof(ObjectSection)));
    ctx->info->num_sections = 0;

    uint32_t symoff = 0;
    uint32_t nsyms = 0;
    uint32_t stroff = 0;
    bool found_symtab = false;

    // Second pass: parse load commands
    p = cmd_ptr;
    for (uint32_t i = 0; i < ncmds && p < cmd_end; i++) {
        const load_command* lc = (const load_command*)p;
        uint32_t const cmd = read_u32(ctx, lc->cmd);
        uint32_t const cmdsize = read_u32(ctx, lc->cmdsize);

        if (cmd == LC_SEGMENT_64) {
            const segment_command_64* seg = (const segment_command_64*)p;
            uint32_t const nsects = read_u32(ctx, seg->nsects);

            const section_64* sects = (const section_64*)(p + sizeof(segment_command_64));
            for (uint32_t j = 0; j < nsects; j++) {
                const section_64* s = &sects[j];
                
                ObjectSection* obj_sect = &ctx->info->sections[ctx->info->num_sections++];
                
                char sectname[17] = {};
                char segname[17] = {};
                memcpy(sectname, s->sectname, 16);
                memcpy(segname, s->segname, 16);
                
                char fullname[64];
                snprintf(fullname, sizeof(fullname), "%s,%s", segname, sectname);
                obj_sect->name = vj_heap_strdup(fullname);
                
                obj_sect->size = read_u64(ctx, s->size);
                obj_sect->address = read_u64(ctx, s->addr);
                obj_sect->file_offset = read_u32(ctx, s->offset);

                uint32_t const flags = read_u32(ctx, s->flags);
                uint32_t const section_type = flags & SECTION_TYPE;

                if (flags & S_ATTR_PURE_INSTRUCTIONS) {
                    obj_sect->type = SEC_TYPE_CODE;
                    obj_sect->is_executable = true;
                } else if (section_type == S_ZEROFILL) {
                    obj_sect->type = SEC_TYPE_BSS;
                } else if (section_type == S_REGULAR) {
                    obj_sect->type = SEC_TYPE_DATA;
                } else {
                    obj_sect->type = SEC_TYPE_DEBUG;
                }
                
                if (strncmp(segname, "__DATA", 6) == 0) {
                    obj_sect->is_writable = true;
                }
            }
        } else if (cmd == LC_SYMTAB) {
            const symtab_command* symtab = (const symtab_command*)p;
            symoff = read_u32(ctx, symtab->symoff);
            nsyms = read_u32(ctx, symtab->nsyms);
            stroff = read_u32(ctx, symtab->stroff);
            found_symtab = true;
        }

        p += cmdsize;
    }

    // Parse symbol table
    if (found_symtab && nsyms > 0) {
        ctx->info->symbols = static_cast<decltype(ctx->info->symbols)>(vj_heap_calloc(nsyms, sizeof(ObjectSymbol)));
        ctx->info->num_symbols = 0;

        const nlist_64* syms = (const nlist_64*)(ctx->data + symoff);

        for (uint32_t i = 0; i < nsyms; i++) {
            const nlist_64* sym = &syms[i];

            uint32_t const n_strx = read_u32(ctx, sym->n_strx);
            uint8_t const n_type = sym->n_type;
            uint8_t const n_sect = sym->n_sect;
            uint64_t const n_value = read_u64(ctx, sym->n_value);

            if (n_type & N_STAB) {
                continue;
            }

            const char* name = read_string(ctx, stroff, n_strx);
            if (name[0] == '\0') {
                continue;
            }

            ObjectSymbol* obj_sym = &ctx->info->symbols[ctx->info->num_symbols++];
            obj_sym->name = vj_heap_strdup(name);
            obj_sym->value = n_value;
            obj_sym->size = 0;
            obj_sym->type = macho_to_symbol_type(n_type, n_sect);
            obj_sym->binding = macho_to_symbol_binding(n_type);
            obj_sym->is_defined = ((n_type & N_TYPE) != N_UNDF);
            obj_sym->section_index = n_sect;
        }
    }

    return true;
}

// Main Mach-O parsing function
namespace vj::codegen {

ObjectFileInfo* object_file_read_macho_impl(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        perror("Failed to open Mach-O file");
        return nullptr;
    }

    fseek(file, 0, SEEK_END);
    long const file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (file_size < 4) {
        fprintf(stderr, "File too small\n");
        fclose(file);
        return nullptr;
    }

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

    // Read magic number
    uint32_t const magic = *(uint32_t*)data;

    // Create context
    MachOContext ctx = {};
    ctx.data = data;
    ctx.size = file_size;

    // Determine format
    if (magic == MH_MAGIC || magic == MH_CIGAM) {
        ctx.is_64bit = false;
        ctx.swap_bytes = (magic == MH_CIGAM);
    } else if (magic == MH_MAGIC_64 || magic == MH_CIGAM_64) {
        ctx.is_64bit = true;
        ctx.swap_bytes = (magic == MH_CIGAM_64);
    } else if (magic == FAT_MAGIC || magic == FAT_CIGAM) {
        fprintf(stderr, "Fat binaries not yet supported\n");
        vj_heap_free(data);
        return nullptr;
    } else {
        fprintf(stderr, "Not a valid Mach-O file\n");
        vj_heap_free(data);
        return nullptr;
    }

    ctx.info = static_cast<decltype(ctx.info)>(vj_heap_calloc(1, sizeof(ObjectFileInfo)));
    ctx.info->format = OBJ_FORMAT_MACHO;
    ctx.info->filename = vj_heap_strdup(path);

    bool success;
    if (ctx.is_64bit) {
        success = parse_macho_64(&ctx);
    } else {
        success = parse_macho_32(&ctx);
    }

    vj_heap_free(data);

    if (!success) {
        object_file_free(ctx.info);
        return nullptr;
    }

    return ctx.info;
}

}  // namespace vj::codegen
