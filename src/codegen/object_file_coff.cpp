/**
 * COFF Object File Parser
 * 
 * Parses COFF (Common Object File Format) object files used on Windows.
 * Also handles PE (Portable Executable) format detection.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/object_file.hpp"

#include "vj/object_file_coff_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

// Machine types
#define IMAGE_FILE_MACHINE_UNKNOWN   0x0
#define IMAGE_FILE_MACHINE_I386      0x14c   // x86
#define IMAGE_FILE_MACHINE_AMD64     0x8664  // x64
#define IMAGE_FILE_MACHINE_ARM       0x1c0   // ARM little-endian
#define IMAGE_FILE_MACHINE_ARM64     0xaa64  // ARM64 little-endian
#define IMAGE_FILE_MACHINE_ARMNT     0x1c4   // ARM Thumb-2 little-endian

// Section flags
#define IMAGE_SCN_CNT_CODE               0x00000020  // Section contains code
#define IMAGE_SCN_CNT_INITIALIZED_DATA   0x00000040  // Section contains initialized data
#define IMAGE_SCN_CNT_UNINITIALIZED_DATA 0x00000080  // Section contains BSS
#define IMAGE_SCN_MEM_EXECUTE            0x20000000  // Section is executable
#define IMAGE_SCN_MEM_READ               0x40000000  // Section is readable
#define IMAGE_SCN_MEM_WRITE              0x80000000  // Section is writable

// Symbol storage classes
#define IMAGE_SYM_CLASS_EXTERNAL         2  // External symbol
#define IMAGE_SYM_CLASS_STATIC           3  // Static symbol
#define IMAGE_SYM_CLASS_LABEL            6  // Label
#define IMAGE_SYM_CLASS_FUNCTION         101 // Function
#define IMAGE_SYM_CLASS_FILE             103 // File name

// Symbol types
#define IMAGE_SYM_DTYPE_NULL             0   // No derived type
#define IMAGE_SYM_DTYPE_POINTER          1   // Pointer
#define IMAGE_SYM_DTYPE_FUNCTION         2   // Function
#define IMAGE_SYM_DTYPE_ARRAY            3   // Array

// Symbol type masks
#define IMAGE_SYM_TYPE_MASK              0x0F
#define IMAGE_SYM_DTYPE_SHIFT            4

// Special section numbers
#define IMAGE_SYM_UNDEFINED              0
#define IMAGE_SYM_ABSOLUTE (-1)
#define IMAGE_SYM_DEBUG (-2)

namespace {

// COFF File Header
// NOLINTBEGIN(readability-identifier-naming): names mirror the COFF file format.
struct COFF_FileHeader {
    uint16_t Machine;
    uint16_t NumberOfSections;
    uint32_t TimeDateStamp;
    uint32_t PointerToSymbolTable;
    uint32_t NumberOfSymbols;
    uint16_t SizeOfOptionalHeader;
    uint16_t Characteristics;
};

// COFF Section Header
struct COFF_SectionHeader {
    uint8_t Name[8];
    uint32_t VirtualSize;
    uint32_t VirtualAddress;
    uint32_t SizeOfRawData;
    uint32_t PointerToRawData;
    uint32_t PointerToRelocations;
    uint32_t PointerToLinenumbers;
    uint16_t NumberOfRelocations;
    uint16_t NumberOfLinenumbers;
    uint32_t Characteristics;
};

// COFF Symbol Table Entry
struct COFF_SymbolTable {
    union {
        uint8_t ShortName[8];
        struct {
            uint32_t Zeros;
            uint32_t Offset;
        } LongName;
    } Name;
    uint32_t Value;
    int16_t SectionNumber;
    uint16_t Type;
    uint8_t StorageClass;
    uint8_t NumberOfAuxSymbols;
};
// NOLINTEND(readability-identifier-naming)

// Parser context
struct COFFContext {
    const uint8_t* data;
    size_t size;
    ObjectFileInfo* info;
};

} // namespace

// Machine type to architecture mapping
static ObjectArchitecture get_architecture(uint16_t machine) {
    switch (machine) {
        case IMAGE_FILE_MACHINE_I386:
            return OBJ_ARCH_X86;
        case IMAGE_FILE_MACHINE_AMD64:
            return OBJ_ARCH_X86_64;
        case IMAGE_FILE_MACHINE_ARM:
        case IMAGE_FILE_MACHINE_ARMNT:
            return OBJ_ARCH_ARM;
        case IMAGE_FILE_MACHINE_ARM64:
            return OBJ_ARCH_ARM64;
        default:
            return OBJ_ARCH_UNKNOWN;
    }
}

// Convert COFF storage class to symbol binding
static ObjSymbolBinding coff_to_symbol_binding(uint8_t storage_class) {
    switch (storage_class) {
        case IMAGE_SYM_CLASS_EXTERNAL:
            return OBJ_SYM_BIND_GLOBAL;
        case IMAGE_SYM_CLASS_STATIC:
        default:
            return OBJ_SYM_BIND_LOCAL;
    }
}

// Convert COFF symbol type to our type
static ObjSymbolType coff_to_symbol_type(uint16_t type, uint8_t storage_class) {
    // Check derived type (upper 12 bits)
    uint16_t const dtype = (type >> IMAGE_SYM_DTYPE_SHIFT) & 0xFFF;

    if (dtype == IMAGE_SYM_DTYPE_FUNCTION || storage_class == IMAGE_SYM_CLASS_FUNCTION) {
        return OBJ_SYM_TYPE_FUNCTION;
    }
    
    if (storage_class == IMAGE_SYM_CLASS_FILE) {
        return OBJ_SYM_TYPE_FILE;
    }
    
    if (storage_class == IMAGE_SYM_CLASS_LABEL) {
        return OBJ_SYM_TYPE_SECTION;
    }
    
    // Default to data
    return OBJ_SYM_TYPE_DATA;
}

// Read section name (handle long names)
static char* read_section_name(COFFContext* ctx, const uint8_t* name_field, uint32_t string_table_offset) {
    // Check if it's a long name (starts with '/')
    if (name_field[0] == '/') {
        // Parse offset
        char offset_str[8];
        memcpy(offset_str, name_field + 1, 7);
        offset_str[7] = '\0';

        uint32_t const offset = strtoul(offset_str, nullptr, 10);

        if (string_table_offset + offset < ctx->size) {
            return vj_heap_strdup((const char*)(ctx->data + string_table_offset + offset));
        }
    }
    
    // Short name (max 8 characters, may not be null-terminated)
    char short_name[9];
    memcpy(short_name, name_field, 8);
    short_name[8] = '\0';
    return vj_heap_strdup(short_name);
}

// Read symbol name
static char* read_symbol_name(COFFContext* ctx, const COFF_SymbolTable* sym, uint32_t string_table_offset) {
    // Check if short name (Zeros field is non-zero means it's a short name)
    if (sym->Name.LongName.Zeros != 0) {
        // Short name
        char short_name[9];
        memcpy(short_name, sym->Name.ShortName, 8);
        short_name[8] = '\0';
        return vj_heap_strdup(short_name);
    }
    
    // Long name - read from string table
    uint32_t const offset = sym->Name.LongName.Offset;

    if (string_table_offset + offset >= ctx->size) {
        return vj_heap_strdup("");
    }
    
    return vj_heap_strdup((const char*)(ctx->data + string_table_offset + offset));
}

// Parse COFF file
static bool parse_coff(COFFContext* ctx) {
    if (ctx->size < sizeof(COFF_FileHeader)) {
        fprintf(stderr, "File too small for COFF header\n");
        return false;
    }

    const COFF_FileHeader* hdr = (const COFF_FileHeader*)ctx->data;

    uint16_t const machine = hdr->Machine;
    uint16_t const num_sections = hdr->NumberOfSections;
    uint32_t const symtab_ptr = hdr->PointerToSymbolTable;
    uint32_t const num_symbols = hdr->NumberOfSymbols;
    uint16_t const opt_hdr_size = hdr->SizeOfOptionalHeader;

    ctx->info->arch = get_architecture(machine);
    ctx->info->is_relocatable = true;

    // Skip optional header (present in PE files, not in COFF .obj files)
    uint32_t const section_offset = sizeof(COFF_FileHeader) + opt_hdr_size;

    // Parse section headers
    if (num_sections > 0) {
        if (section_offset + (num_sections * sizeof(COFF_SectionHeader)) > ctx->size) {
            fprintf(stderr, "Invalid section headers\n");
            return false;
        }

        ctx->info->sections = static_cast<decltype(ctx->info->sections)>(vj_heap_calloc(num_sections, sizeof(ObjectSection)));
        ctx->info->num_sections = num_sections;

        const COFF_SectionHeader* sections = (const COFF_SectionHeader*)(ctx->data + section_offset);

        // String table is after symbol table
        uint32_t string_table_offset = 0;
        if (symtab_ptr > 0 && num_symbols > 0) {
            string_table_offset = symtab_ptr + (num_symbols * sizeof(COFF_SymbolTable));
        }

        for (uint16_t i = 0; i < num_sections; i++) {
            const COFF_SectionHeader* sect = &sections[i];
            
            ObjectSection* obj_sect = &ctx->info->sections[i];
            
            obj_sect->name = read_section_name(ctx, sect->Name, string_table_offset);
            obj_sect->size = sect->SizeOfRawData;
            obj_sect->address = sect->VirtualAddress;
            obj_sect->file_offset = sect->PointerToRawData;

            uint32_t const flags = sect->Characteristics;

            // Determine section type
            if (flags & IMAGE_SCN_CNT_CODE) {
                obj_sect->type = SEC_TYPE_CODE;
            } else if (flags & IMAGE_SCN_CNT_UNINITIALIZED_DATA) {
                obj_sect->type = SEC_TYPE_BSS;
            } else if (flags & IMAGE_SCN_CNT_INITIALIZED_DATA) {
                obj_sect->type = SEC_TYPE_DATA;
            } else {
                obj_sect->type = SEC_TYPE_DEBUG;
            }
            
            obj_sect->is_writable = (flags & IMAGE_SCN_MEM_WRITE) != 0;
            obj_sect->is_executable = (flags & IMAGE_SCN_MEM_EXECUTE) != 0;
        }
    }

    // Parse symbol table
    if (symtab_ptr > 0 && num_symbols > 0) {
        if (symtab_ptr + (num_symbols * sizeof(COFF_SymbolTable)) > ctx->size) {
            fprintf(stderr, "Invalid symbol table\n");
            return false;
        }

        const COFF_SymbolTable* symtab = (const COFF_SymbolTable*)(ctx->data + symtab_ptr);
        
        // String table offset
        uint32_t const string_table_offset = symtab_ptr + (num_symbols * sizeof(COFF_SymbolTable));

        // Allocate symbols array (may be smaller after filtering)
        ctx->info->symbols = static_cast<decltype(ctx->info->symbols)>(vj_heap_calloc(num_symbols, sizeof(ObjectSymbol)));
        ctx->info->num_symbols = 0;

        for (uint32_t i = 0; i < num_symbols; i++) {
            const COFF_SymbolTable* sym = &symtab[i];
            
            // Skip auxiliary symbols
            if (sym->NumberOfAuxSymbols > 0) {
                i += sym->NumberOfAuxSymbols;
                continue;
            }

            char* name = read_symbol_name(ctx, sym, string_table_offset);
            
            // Skip empty names
            if (name[0] == '\0') {
                vj_heap_free(name);
                continue;
            }

            ObjectSymbol* obj_sym = &ctx->info->symbols[ctx->info->num_symbols++];
            obj_sym->name = name;
            obj_sym->value = sym->Value;
            obj_sym->size = 0;  // COFF doesn't store symbol size
            obj_sym->type = coff_to_symbol_type(sym->Type, sym->StorageClass);
            obj_sym->binding = coff_to_symbol_binding(sym->StorageClass);
            obj_sym->is_defined = (sym->SectionNumber > 0);
            obj_sym->section_index = (sym->SectionNumber > 0) ? sym->SectionNumber - 1 : 0;
        }
    }

    return true;
}

// Main COFF parsing function
namespace vj::codegen {

ObjectFileInfo* object_file_read_coff_impl(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        perror("Failed to open COFF file");
        return nullptr;
    }

    fseek(file, 0, SEEK_END);
    long const file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (file_size < 0 || static_cast<size_t>(file_size) < sizeof(COFF_FileHeader)) {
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

    // Check for PE signature (if present, skip to COFF header)
    uint32_t coff_offset = 0;
    if (file_size >= 2 && data[0] == 'M' && data[1] == 'Z') {
        // PE file - find COFF header
        if (file_size < 0x3C + 4) {
            fprintf(stderr, "Invalid PE file\n");
            vj_heap_free(data);
            return nullptr;
        }
        
        // Read PE header offset
        uint32_t const pe_offset = *(uint32_t*)(data + 0x3C);

        if (pe_offset + 4 + sizeof(COFF_FileHeader) > (size_t)file_size) {
            fprintf(stderr, "Invalid PE header offset\n");
            vj_heap_free(data);
            return nullptr;
        }
        
        // Skip "PE\0\0" signature
        coff_offset = pe_offset + 4;
    }

    // Create context
    COFFContext ctx = {};
    ctx.data = data + coff_offset;
    ctx.size = file_size - coff_offset;

    ctx.info = static_cast<decltype(ctx.info)>(vj_heap_calloc(1, sizeof(ObjectFileInfo)));
    ctx.info->format = (coff_offset > 0) ? OBJ_FORMAT_PE : OBJ_FORMAT_COFF;
    ctx.info->filename = vj_heap_strdup(path);

    // Adjust data pointer for context
    ctx.data = data;

    bool const success = parse_coff(&ctx);

    vj_heap_free(data);

    if (!success) {
        object_file_free(ctx.info);
        return nullptr;
    }

    return ctx.info;
}

}  // namespace vj::codegen
