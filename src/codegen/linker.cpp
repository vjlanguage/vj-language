/**
 * @file linker.cpp
 * @brief Bytecode Linker Implementation
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/arena.hpp"
#include "vj/hashtable.hpp"
#include "vj/bytecode.hpp"
#include "vj/bytecode_impl.hpp"
#include "vj/bytecode_serial_impl.hpp"
#include "call_type_graph.hpp"
#include "nominal_type_relocation.hpp"
#include "vj/linker.hpp"

#include "vj/linker_impl.hpp"

#include <cstdio>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#define linker_create linker_create_impl
#define linker_set_options linker_set_options_impl
#define linker_add_module linker_add_module_impl
#define linker_add_module_file linker_add_module_file_impl
#define linker_link linker_link_impl
#define linker_get_errors linker_get_errors_impl
#define linker_has_errors linker_has_errors_impl
#define linker_free linker_free_impl
#define linker_options_default linker_options_default_impl
#define linker_link_files linker_link_files_impl
#define bc_module_add_async_resume_point bc_module_add_async_resume_point_impl

namespace vj::codegen {


// ============================================================================
// Helper Functions
// ============================================================================

static uint32_t linker_checksum(const uint8_t* data, size_t size) {
#if defined(__APPLE__) && defined(__aarch64__) && defined(__clang__) && \
    __has_builtin(__builtin_arm_crc32b) && __has_builtin(__builtin_arm_crc32d)
    uint32_t crc = 0xFFFFFFFFU;
    while (size >= sizeof(uint64_t)) {
        uint64_t block = 0;
        std::memcpy(&block, data, sizeof(block));
        crc = __builtin_arm_crc32d(crc, block);
        data += sizeof(block);
        size -= sizeof(block);
    }
    while (size != 0) {
        crc = __builtin_arm_crc32b(crc, *data++);
        --size;
    }
    return ~crc;
#else
    static constexpr auto table = [] {
        std::array<uint32_t, 256> values{};
        for (uint32_t byte = 0; byte < values.size(); ++byte) {
            uint32_t crc = byte;
            for (int bit = 0; bit < 8; ++bit) {
                crc = (crc & 1U) ? (crc >> 1U) ^ 0xEDB88320U : crc >> 1U;
            }
            values[byte] = crc;
        }
        return values;
    }();
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t index = 0; index < size; ++index) {
        crc = (crc >> 8U) ^ table[(crc ^ data[index]) & 0xFFU];
    }
    return ~crc;
#endif
}

static void linker_error(Linker* linker, const char* message) {
    if (!linker) return;
    
    // Reallocate error array
    size_t const new_capacity = linker->error_count + 1;
    const char** new_errors = vj_heap_realloc(linker->errors, new_capacity * sizeof(char*));
    if (!new_errors) return;
    
    linker->errors = new_errors;
    linker->errors[linker->error_count] = message;
    linker->error_count++;
}

static bool constant_intern_key(const BCConstant* constant, const char* string_data,
                                std::string* key) {
    if (!constant || !key) return false;
    key->clear();
    key->push_back(static_cast<char>(constant->type));
    const auto append_bytes = [&](const void* data, size_t size) {
        key->append(static_cast<const char*>(data), size);
    };
    switch (constant->type) {
        case BC_TYPE_I8:
        case BC_TYPE_I16:
        case BC_TYPE_I32:
        case BC_TYPE_I64: {
            append_bytes(&constant->value.i64, sizeof(constant->value.i64));
            return true;
        }
        case BC_TYPE_F32:
        case BC_TYPE_F64: {
            double value = constant->value.f64;
            if (std::isnan(value)) return false;
            if (value == 0.0) value = 0.0;  // Preserve +0 == -0.
            append_bytes(&value, sizeof(value));
            return true;
        }
        case BC_TYPE_STRING: {
            if (constant->value.string.length > 0 && !string_data) return false;
            const uint32_t length = constant->value.string.length;
            append_bytes(&length, sizeof(length));
            if (length > 0) append_bytes(string_data + constant->value.string.offset, length);
            return true;
        }
        case BC_TYPE_BOOL: {
            const uint8_t value = constant->value.i64 != 0;
            append_bytes(&value, sizeof(value));
            return true;
        }
        case BC_TYPE_NULL:
            return true;
        default:
            return false;
    }
}

// ============================================================================
// Bytecode Patching - Remap constant pool indices after merge
// ============================================================================

/**
 * Get instruction size for bytecode walking.
 * Uses the bytecode table for most opcodes, but still overrides the
 * stack-driven call opcodes that carry only argc8 in the emitted stream.
 */
static int linker_instruction_size(uint8_t opcode, const uint8_t* code, size_t code_size,
                                   size_t pc) {
    switch (opcode) {
        case BC_CALL:
        case BC_TAIL_CALL:
        case BC_CLOSURE_CALL:
            return 2;  // opcode + argc8
        case BC_CLOSURE_NEW:
            if (pc + 3 >= code_size) return 1;
            return 4 + code[pc + 3];  // opcode + func16 + capture_count + flags
        default: {
            int const operand_size = bc_opcode_operand_size((BCOpcode)opcode);
            return 1 + operand_size;
        }
    }
}

/**
 * Patch constant pool indices in bytecode after merging.
 * Walks through the code and remaps BC_CONST, BC_LOAD_GLOBAL, BC_STORE_GLOBAL
 * operands from module-local indices to merged constant pool indices.
 */
static bool linker_patch_function_bytecode(uint8_t* code, size_t code_size,
                                           const size_t* remap, size_t remap_count,
                                           size_t function_offset, bool verbose) {
    size_t pc = 0;
    size_t patched = 0;
    
    while (pc < code_size) {
        uint8_t const opcode = code[pc];

        switch (opcode) {
            // --- 16-bit constant pool index operands ---
            case BC_CONST:          // 0x19: opcode + idx16
            case BC_LOAD_GLOBAL:    // 0x30: opcode + idx16 (name string in const pool)
            case BC_STORE_GLOBAL:   // 0x31: opcode + idx16 (name string in const pool)
            case BC_A_NEW:          // 0xC0: opcode + idx16 (array type in const pool)
            case BC_S_NEW:          // 0xD0: opcode + idx16 (string from const pool)
            case BC_O_NEW:          // 0xE0: opcode + idx16 (type from const pool)
            case BC_O_INSTANCEOF: { // 0xE3: opcode + idx16 (type from const pool)
                if (pc + 2 >= code_size) return false;
                uint16_t const old_idx = (uint16_t)(code[pc + 1] | (code[pc + 2] << 8));
                if (old_idx < remap_count) {
                    uint16_t const new_idx = (uint16_t)remap[old_idx];
                    code[pc + 1] = (uint8_t)(new_idx & 0xFF);
                    code[pc + 2] = (uint8_t)(new_idx >> 8);
                    if (old_idx != new_idx) patched++;
                }
                pc += 3;
                break;
            }

            case BC_A_PUSH_DB_ROW: { // opcode + type_idx16 + spec_idx16
                if (pc + 4 >= code_size) return false;
                uint16_t const old_type =
                    (uint16_t)(code[pc + 1] | (code[pc + 2] << 8));
                uint16_t const old_spec =
                    (uint16_t)(code[pc + 3] | (code[pc + 4] << 8));
                if (old_type >= remap_count || old_spec >= remap_count) return false;
                uint16_t const new_type = (uint16_t)remap[old_type];
                uint16_t const new_spec = (uint16_t)remap[old_spec];
                code[pc + 1] = (uint8_t)(new_type & 0xFF);
                code[pc + 2] = (uint8_t)(new_type >> 8);
                code[pc + 3] = (uint8_t)(new_spec & 0xFF);
                code[pc + 4] = (uint8_t)(new_spec >> 8);
                if (old_type != new_type) patched++;
                if (old_spec != new_spec) patched++;
                pc += 5;
                break;
            }
            
            // --- 32-bit constant pool index operands ---
            case BC_CONST_W:        // 0x1A: opcode + idx32
            case BC_LOAD_GLOBAL_W:  // 0x32: opcode + idx32
            case BC_STORE_GLOBAL_W: { // 0x33: opcode + idx32
                if (pc + 4 >= code_size) return false;
                uint32_t const old_idx = (uint32_t)(code[pc + 1] | (code[pc + 2] << 8) |
                                                    (code[pc + 3] << 16) | (code[pc + 4] << 24));
                if (old_idx < remap_count) {
                    uint32_t const new_idx = (uint32_t)remap[old_idx];
                    code[pc + 1] = (uint8_t)(new_idx & 0xFF);
                    code[pc + 2] = (uint8_t)((new_idx >> 8) & 0xFF);
                    code[pc + 3] = (uint8_t)((new_idx >> 16) & 0xFF);
                    code[pc + 4] = (uint8_t)((new_idx >> 24) & 0xFF);
                    if (old_idx != new_idx) patched++;
                }
                pc += 5;
                break;
            }

            case BC_CALL_LINKED: {  // opcode + name_const32 + argc8
                if (pc + 5 >= code_size) return false;
                uint32_t const old_idx = (uint32_t)(code[pc + 1] | (code[pc + 2] << 8) |
                                                    (code[pc + 3] << 16) | (code[pc + 4] << 24));
                if (old_idx >= remap_count) return false;
                uint32_t const new_idx = (uint32_t)remap[old_idx];
                code[pc + 1] = (uint8_t)(new_idx & 0xFF);
                code[pc + 2] = (uint8_t)((new_idx >> 8) & 0xFF);
                code[pc + 3] = (uint8_t)((new_idx >> 16) & 0xFF);
                code[pc + 4] = (uint8_t)((new_idx >> 24) & 0xFF);
                if (old_idx != new_idx) patched++;
                pc += 6;
                break;
            }

            // --- Function table references ---
            case BC_CALL_W: {       // opcode + func_idx32 + argc8
                if (pc + 5 >= code_size) return false;
                uint32_t const func_idx = (uint32_t)(code[pc + 1] | (code[pc + 2] << 8) |
                                                     (code[pc + 3] << 16) | (code[pc + 4] << 24));
                uint32_t const linked_idx = (uint32_t)(func_idx + function_offset);
                code[pc + 1] = (uint8_t)(linked_idx & 0xFF);
                code[pc + 2] = (uint8_t)((linked_idx >> 8) & 0xFF);
                code[pc + 3] = (uint8_t)((linked_idx >> 16) & 0xFF);
                code[pc + 4] = (uint8_t)((linked_idx >> 24) & 0xFF);
                pc += 6;
                break;
            }

            case BC_CLOSURE_NEW: {  // opcode + func_idx16 + capture_count + flags
                if (pc + 3 >= code_size) return false;
                uint16_t const func_idx = (uint16_t)(code[pc + 1] | (code[pc + 2] << 8));
                uint32_t const linked_idx = (uint32_t)func_idx + (uint32_t)function_offset;
                code[pc + 1] = (uint8_t)(linked_idx & 0xFF);
                code[pc + 2] = (uint8_t)((linked_idx >> 8) & 0xFF);
                const size_t instruction_size = 4 + code[pc + 3];
                if (instruction_size > code_size - pc) return false;
                pc += instruction_size;
                break;
            }
            
            // --- All other opcodes: skip using instruction size table ---
            default: {
                int size = linker_instruction_size(opcode, code, code_size, pc);
                if (size <= 0 || static_cast<size_t>(size) > code_size - pc) return false;
                pc += (size_t)size;
                break;
            }
        }
    }
    
    if (verbose && patched > 0) {
        printf("  Patched %zu constant pool references in bytecode\n", patched);
    }
    return pc == code_size;
}

// ============================================================================
// Linker API Implementation
// ============================================================================

Linker* linker_create(Arena* arena) {
    if (!arena) return nullptr;
    
    Linker* linker = static_cast<Linker*>(arena_alloc(arena, sizeof(Linker)));
    if (!linker) return nullptr;
    
    memset(linker, 0, sizeof(Linker));
    linker->arena = arena;
    linker->options = linker_options_default();
    
    // Initialize hash tables
    linker->symbols = hashtable_create(256);
    linker->const_map = hashtable_create(128);
    
    // Initialize arrays
    linker->module_capacity = 16;
    linker->modules = static_cast<decltype(linker->modules)>(arena_alloc(arena, sizeof(LinkerModule*) * linker->module_capacity));
    
    return linker;
}

void linker_set_options(Linker* linker, LinkerOptions options) {
    if (!linker) return;
    linker->options = options;
}

int linker_add_module(Linker* linker, BCModule* module, const char* name) {
    if (!linker || !module) {
        if (linker) linker_error(linker, "Invalid module");
        return -1;
    }
    
    // Expand capacity if needed
    if (linker->module_count >= linker->module_capacity) {
        linker->module_capacity *= 2;
        LinkerModule** new_modules = static_cast<LinkerModule**>(arena_alloc(linker->arena, 
                                                  sizeof(LinkerModule*) * linker->module_capacity));
        if (!new_modules) {
            linker_error(linker, "Out of memory expanding module array");
            return -1;
        }
        memcpy(reinterpret_cast<void*>(new_modules), reinterpret_cast<const void*>(linker->modules),
               sizeof(LinkerModule*) * linker->module_count);
        linker->modules = new_modules;
    }
    
    // Create linker module info
    LinkerModule* lmod = static_cast<LinkerModule*>(arena_alloc(linker->arena, sizeof(LinkerModule)));
    if (!lmod) {
        linker_error(linker, "Out of memory creating linker module");
        return -1;
    }
    
    lmod->bc_module = module;
    lmod->module_id = linker->module_count;
    // Use the provided name directly or a static string
    lmod->name = name ? name : "<unnamed>";
    lmod->code_offset = 0;
    lmod->const_offset = 0;
    lmod->func_offset = 0;
    
    linker->modules[linker->module_count] = lmod;
    int const module_id = (int)linker->module_count;
    linker->module_count++;
    
    if (linker->options.verbose) {
        printf("Added module %zu: %s\n", lmod->module_id, lmod->name);
    }
    
    return module_id;
}

int linker_add_module_file(Linker* linker, const char* filename) {
    if (!linker || !filename) {
        if (linker) linker_error(linker, "Invalid filename");
        return -1;
    }
    
    // Read bytecode module from file
    BCModule* module = bc_read_file(filename);
    if (!module) {
        linker_error(linker, "Failed to read bytecode module file");
        return -1;
    }
    
    return linker_add_module(linker, module, filename);
}

static bool linker_merge_constants(Linker* linker) {
    if (linker->options.verbose) {
        printf("Merging constant pools...\n");
    }
    
    // Count total constants across all modules
    size_t total_constants = 0;
    for (size_t i = 0; i < linker->module_count; i++) {
        total_constants += linker->modules[i]->bc_module->const_pool.count;
    }
    
    // Allocate merged constant pool and source tracking
    linker->constants = total_constants
        ? static_cast<decltype(linker->constants)>(
              arena_alloc(linker->arena, sizeof(BCConstant*) * total_constants))
        : nullptr;
    // Track which module each merged constant came from
    linker->const_source_module = total_constants
        ? static_cast<decltype(linker->const_source_module)>(
              arena_alloc(linker->arena, sizeof(size_t) * total_constants))
        : nullptr;
    if (total_constants && (!linker->constants || !linker->const_source_module)) {
        linker_error(linker, "Out of memory allocating constant pool");
        return false;
    }
    
    // Merge constants with deduplication, building index remapping
    // const_remap[mod_idx][orig_idx] = new_idx in merged pool
    size_t** const_remap = static_cast<size_t**>(arena_alloc(linker->arena, sizeof(size_t*) * linker->module_count));
    std::unordered_map<std::string, size_t> interned_constants;
    interned_constants.reserve(total_constants);
    for (size_t mod_idx = 0; mod_idx < linker->module_count; mod_idx++) {
        LinkerModule* lmod = linker->modules[mod_idx];
        BCModule const* module = lmod->bc_module;
        lmod->const_offset = linker->constant_count;
        
        const_remap[mod_idx] = static_cast<size_t*>(arena_alloc(linker->arena, sizeof(size_t) * (module->const_pool.count + 1)));
        
        for (size_t i = 0; i < module->const_pool.count; i++) {
            BCConstant* c = &module->const_pool.entries[i];
            std::string key;
            const bool can_intern = constant_intern_key(c, module->const_pool.string_data, &key);
            const auto existing = can_intern ? interned_constants.find(key)
                                             : interned_constants.end();
            if (existing != interned_constants.end()) {
                const_remap[mod_idx][i] = existing->second;
            } else {
                const_remap[mod_idx][i] = linker->constant_count;
                linker->const_source_module[linker->constant_count] = mod_idx;
                linker->constants[linker->constant_count] = c;
                if (can_intern) interned_constants.emplace(std::move(key), linker->constant_count);
                linker->constant_count++;
            }
        }
    }
    
    // Store remap tables for use in function name_idx adjustment
    linker->const_remap = const_remap;
    
    if (linker->options.verbose) {
        printf("  Merged %zu constants (from %zu total)\n", 
               linker->constant_count, total_constants);
    }
    
    return true;
}

static bool linker_merge_functions(Linker* linker) {
    if (linker->options.verbose) {
        printf("Merging function tables...\n");
    }
    
    // Count total functions
    size_t total_functions = 0;
    for (size_t i = 0; i < linker->module_count; i++) {
        total_functions += linker->modules[i]->bc_module->func_table.count;
    }
    
    // Allocate merged function table
    linker->functions = total_functions
        ? static_cast<decltype(linker->functions)>(
              arena_alloc(linker->arena, sizeof(BCFuncDef*) * total_functions))
        : nullptr;
    if (total_functions && !linker->functions) {
        linker_error(linker, "Out of memory allocating function table");
        return false;
    }
    
    // Merge functions
    for (size_t mod_idx = 0; mod_idx < linker->module_count; mod_idx++) {
        LinkerModule* lmod = linker->modules[mod_idx];
        BCModule const* module = lmod->bc_module;
        lmod->func_offset = linker->function_count;
        
        for (size_t i = 0; i < module->func_table.count; i++) {
            BCFuncDef* func = &module->func_table.functions[i];
            linker->functions[linker->function_count] = func;
            
            // Get function name from constant pool
            const char* func_name = nullptr;
            if (func->name_idx < module->const_pool.count) {
                BCConstant const* name_const = &module->const_pool.entries[func->name_idx];
                if (name_const->type == BC_TYPE_STRING) {
                    func_name = module->const_pool.string_data + name_const->value.string.offset;
                }
            }
            
            // Create symbol for function
            if (func_name) {
                // A canonical function identity must have exactly one owner
                // in a linked artifact.  Overwriting here is unsafe: the VM
                // identity index retains the first owner, while this table
                // previously retained the last owner.  That split policy can
                // bind a call contract from one module to a body from another.
                if (hashtable_get(linker->symbols, func_name)) {
                    if (linker->options.verbose) {
                        LinkerSymbol const* existing = static_cast<LinkerSymbol const*>(
                            hashtable_get(linker->symbols, func_name));
                        printf("Duplicate canonical function identity: %s "
                               "(module %zu function %zu; existing module %zu function %zu)\n",
                               func_name, mod_idx, i,
                               existing ? existing->module_id : SIZE_MAX,
                               existing ? existing->offset : SIZE_MAX);
                    }
                    // Keep the public diagnostic stable; verbose mode above
                    // carries the conflicting function/module identity for
                    // diagnostics without changing the error contract.
                    linker_error(linker, "Duplicate canonical function identity");
                    return false;
                }
                LinkerSymbol* sym = static_cast<LinkerSymbol*>(arena_alloc(linker->arena, sizeof(LinkerSymbol)));
                if (sym) {
                    sym->name = func_name;
                    sym->type = SYM_FUNCTION;
                    sym->visibility = (func->flags & BC_FUNC_FLAG_EXPORTED) ? SYM_PUBLIC : SYM_PRIVATE;
                    sym->module_id = mod_idx;
                    sym->offset = i;
                    sym->linked_offset = linker->function_count;
                    sym->resolved = true;
                    
                    // Add to symbol table
                    hashtable_set(linker->symbols, func_name, sym);
                }
            }
            
            linker->function_count++;
        }
    }
    
    if (linker->options.verbose) {
        printf("  Merged %zu functions\n", linker->function_count);
    }
    
    return true;
}

static bool linker_find_entry_point(Linker* linker, size_t* entry_index_out) {
    const char* entry_name = linker->options.entry_point;
    if (!entry_name) entry_name = "main";
    
    // Look up entry point in symbol table
    LinkerSymbol const* sym =
        static_cast<LinkerSymbol*>(hashtable_get(linker->symbols, entry_name));
    if (sym && sym->type == SYM_FUNCTION) {
        *entry_index_out = sym->linked_offset;
        if (linker->options.verbose) {
            printf("Found entry point: %s at index %zu\n", entry_name, *entry_index_out);
        }
        return true;
    }
    
    linker_error(linker, "Entry point not found");
    return false;
}

BCModule* linker_link(Linker* linker) { // NOLINT(readability-function-size): module linking and relocation resolution are one ordered ownership pass.
    if (!linker) return nullptr;
    
    if (linker->module_count == 0) {
        linker_error(linker, "No modules to link");
        return nullptr;
    }
    
    if (linker->options.verbose) {
        printf("Linking %zu modules...\n", linker->module_count);
    }
    
    // Step 1: Merge constant pools
    if (!linker_merge_constants(linker)) {
        return nullptr;
    }
    
    // Step 2: Merge function tables and build symbol table
    if (!linker_merge_functions(linker)) {
        return nullptr;
    }
    
    // Step 3: Find entry point
    size_t entry_index = SIZE_MAX;
    if (linker->options.require_entry_point &&
        !linker_find_entry_point(linker, &entry_index)) {
        return nullptr;
    }
    
    // Step 4: Create linked module
    BCModule* linked = bc_module_create("linked");
    if (!linked) {
        linker_error(linker, "Out of memory creating linked module");
        return nullptr;
    }
    
    // Set header info
    linked->header.magic = BC_MAGIC;
    linked->header.version_major = BC_VERSION_MAJOR;
    linked->header.version_minor = BC_VERSION_MINOR;
    linked->header.version_patch = BC_VERSION_PATCH;

    // The linked bytecode container must remain inspectable after its input
    // modules are released. Preserve the entry artifact's canonical metadata
    // as the deployed inspection surface; its artifact-local IDs and digest
    // remain valid because the metadata is copied byte-for-byte.
    BCModule const* entry_module = nullptr;
    for (size_t module_index = 0; module_index < linker->module_count; module_index++) {
        LinkerModule const* candidate = linker->modules[module_index];
        if (entry_index != SIZE_MAX && entry_index >= candidate->func_offset &&
            entry_index < candidate->func_offset + candidate->bc_module->func_table.count) {
            entry_module = candidate->bc_module;
            break;
        }
    }
    if (entry_module && entry_module->metadata_size > 0) {
        linked->metadata = static_cast<decltype(linked->metadata)>(
            vj_heap_alloc(entry_module->metadata_size));
        if (!linked->metadata) {
            bc_module_destroy(linked);
            linker_error(linker, "Out of memory copying linked metadata");
            return nullptr;
        }
        memcpy(linked->metadata, entry_module->metadata, entry_module->metadata_size);
        linked->metadata_size = entry_module->metadata_size;
        linked->metadata_profile = entry_module->metadata_profile;
        linked->metadata_identity = entry_module->metadata_identity;
    }
    
    // Allocate and populate constant pool
    if (linker->constant_count > 0) {
        linked->const_pool.entries = static_cast<decltype(linked->const_pool.entries)>(vj_heap_alloc(sizeof(BCConstant) * linker->constant_count));
        if (!linked->const_pool.entries) {
            bc_module_destroy(linked);
            linker_error(linker, "Out of memory allocating constant pool");
            return nullptr;
        }
        linked->const_pool.count = linker->constant_count;
        linked->const_pool.capacity = linker->constant_count;
        
        // Copy constants (string offsets adjusted after merge below)
        for (size_t i = 0; i < linker->constant_count; i++) {
            linked->const_pool.entries[i] = *linker->constants[i];
            BCConstant& constant = linked->const_pool.entries[i];
            if (constant.type == BC_TYPE_NOMINAL_OBJECT) {
                const size_t source_module = linker->const_source_module[i];
                const BCModule* source = linker->modules[source_module]->bc_module;
                const uint32_t schema = constant.value.nominal_object.schema_idx;
                if (constant.value.nominal_object.graph_identity == 0 ||
                    constant.value.nominal_object.local_type_id == 0 ||
                    schema >= source->const_pool.count ||
                    source->const_pool.entries[schema].type != BC_TYPE_STRING ||
                    linker->const_remap[source_module][schema] > UINT32_MAX) {
                    bc_module_destroy(linked);
                    linker_error(linker, "Invalid nominal object constant");
                    return nullptr;
                }
                constant.value.nominal_object.schema_idx = static_cast<uint32_t>(
                    linker->const_remap[source_module][schema]);
            }
        }
    }
    
    // Allocate and populate function table
    for (size_t m = 0; m < linker->module_count; ++m) {
        const BCModule* input = linker->modules[m]->bc_module;
        for (size_t graph = 0; graph < input->call_type_graph_count; ++graph) {
            const BCCallTypeGraph& source = input->call_type_graphs[graph];
            if (!append_call_type_graph(linked, source.data, source.size)) {
                bc_module_destroy(linked);
                linker_error(linker, "Cannot retain callable type graph");
                return nullptr;
            }
        }
    }
    if (linker->function_count > 0) {
        linked->func_table.functions = static_cast<decltype(linked->func_table.functions)>(vj_heap_calloc(linker->function_count, sizeof(BCFuncDef)));
        if (!linked->func_table.functions) {
            bc_module_destroy(linked);
            linker_error(linker, "Out of memory allocating function table");
            return nullptr;
        }
        linked->func_table.count = linker->function_count;
        linked->func_table.capacity = linker->function_count;
        
        // Copy functions and remap name_idx to merged constant pool
        size_t func_idx = 0;
        for (size_t m = 0; m < linker->module_count; m++) {
            LinkerModule const* lmod = linker->modules[m];
            BCModule const* mod = lmod->bc_module;
            for (size_t fi = 0; fi < mod->func_table.count; fi++) {
                linked->func_table.functions[func_idx] = *linker->functions[func_idx];
                BCFuncDef& linked_function = linked->func_table.functions[func_idx];
                linked_function.parameter_constraints = nullptr;
                if (linked_function.constraint_count) {
                    const size_t bytes = linked_function.constraint_count * sizeof(BCCallParameterConstraint);
                    if (!mod->func_table.functions[fi].parameter_constraints ||
                        !(linked_function.parameter_constraints = static_cast<BCCallParameterConstraint*>(
                            vj_heap_alloc(bytes)))) {
                        bc_module_destroy(linked);
                        linker_error(linker, "Cannot copy callable parameter constraints");
                        return nullptr;
                    }
                    memcpy(linked_function.parameter_constraints,
                           mod->func_table.functions[fi].parameter_constraints, bytes);
                }
                // Remap name_idx from module-local to merged constant pool index
                uint32_t const orig_name_idx = linked->func_table.functions[func_idx].name_idx;
                if (orig_name_idx < mod->const_pool.count && linker->const_remap) {
                    linked->func_table.functions[func_idx].name_idx = 
                        (uint32_t)linker->const_remap[m][orig_name_idx];
                }
                func_idx++;
            }
        }
    }
    
    // Merge string tables from all modules
    {
        // Calculate total string data size
        size_t total_string_size = 0;
        for (size_t m = 0; m < linker->module_count; m++) {
            total_string_size += linker->modules[m]->bc_module->const_pool.string_size;
        }
        
        if (total_string_size > 0) {
            linked->const_pool.string_data = static_cast<decltype(linked->const_pool.string_data)>(vj_heap_alloc(total_string_size));
            if (!linked->const_pool.string_data) {
                bc_module_destroy(linked);
                linker_error(linker, "Out of memory merging string tables");
                return nullptr;
            }
            linked->const_pool.string_size = total_string_size;
            linked->const_pool.string_capacity = total_string_size;
            
            // Concatenate string data and track per-module string offsets
            size_t* string_offsets = static_cast<size_t*>(arena_alloc(linker->arena, sizeof(size_t) * linker->module_count));
            size_t write_pos = 0;
            for (size_t m = 0; m < linker->module_count; m++) {
                string_offsets[m] = write_pos;
                BCModule const* mod = linker->modules[m]->bc_module;
                if (mod->const_pool.string_data && mod->const_pool.string_size > 0) {
                    memcpy(linked->const_pool.string_data + write_pos,
                           mod->const_pool.string_data, mod->const_pool.string_size);
                    write_pos += mod->const_pool.string_size;
                }
            }
            
            // Adjust string offsets in constants using source module tracking
            for (size_t ci = 0; ci < linked->const_pool.count; ci++) {
                BCConstant* c = &linked->const_pool.entries[ci];
                if (c->type == BC_TYPE_STRING) {
                    size_t const src_mod = linker->const_source_module[ci];
                    c->value.string.offset += (uint32_t)string_offsets[src_mod];
                }
            }
        }
    }
    
    // Merge code sections from all modules
    {
        // Calculate total code size
        size_t total_code_size = 0;
        for (size_t m = 0; m < linker->module_count; m++) {
            total_code_size += linker->modules[m]->bc_module->code_size;
        }
        
    if (total_code_size > 0) {
            linked->code = static_cast<decltype(linked->code)>(vj_heap_alloc(total_code_size));
            if (!linked->code) {
                bc_module_destroy(linked);
                linker_error(linker, "Out of memory merging code sections");
                return nullptr;
            }
            linked->code_size = total_code_size;
            
            // Concatenate code and adjust function code_offsets
            size_t code_pos = 0;
            for (size_t m = 0; m < linker->module_count; m++) {
                LinkerModule* lmod = linker->modules[m];
                BCModule const* mod = lmod->bc_module;

                if (mod->code && mod->code_size > 0) {
                    memcpy(linked->code + code_pos, mod->code, mod->code_size);
                    // Relocation is function-scoped. A bytecode module is a
                    // table of independently bounded function bodies, not one
                    // continuous instruction stream: allowing one body's
                    // decoder position to flow into the next can silently
                    // skip a later constant/function operand. Qualified export
                    // aliases may share a body, so relocate each unique range
                    // exactly once.
                    if (linker->const_remap && linker->const_remap[m]) {
                        std::set<std::pair<uint32_t, uint32_t>> patched_ranges;
                        for (size_t fi = 0; fi < mod->func_table.count; ++fi) {
                            const BCFuncDef& function = mod->func_table.functions[fi];
                            if (function.code_offset > mod->code_size ||
                                function.code_size > mod->code_size - function.code_offset) {
                                bc_module_destroy(linked);
                                linker_error(linker, "Function bytecode range is out of bounds");
                                return nullptr;
                            }
                            if (!patched_ranges.emplace(function.code_offset,
                                                        function.code_size).second) {
                                continue;
                            }
                            if (!linker_patch_function_bytecode(
                                    linked->code + code_pos + function.code_offset,
                                    function.code_size, linker->const_remap[m],
                                    mod->const_pool.count,
                                    linker->modules[m]->func_offset,
                                    linker->options.verbose)) {
                                bc_module_destroy(linked);
                                linker_error(linker,
                                             "Function bytecode relocation is malformed");
                                return nullptr;
                            }
                        }
                    }
                }
                
                // Adjust code_offset for all functions from this module
                lmod->code_offset = code_pos;
                for (size_t fi = 0; fi < mod->func_table.count; fi++) {
                    size_t const linked_idx = lmod->func_offset + fi;
                    if (linked_idx < linked->func_table.count) {
                        linked->func_table.functions[linked_idx].code_offset += (uint32_t)code_pos;
                    }
                }

                // Preserve compiler-owned suspension boundaries while linking.
                // Function and code offsets both move as module-local images
                // are concatenated; dropping this table would force the VM to
                // rediscover await semantics after startup-image restore.
                for (size_t point_index = 0;
                     point_index < mod->async_resume_point_count; ++point_index) {
                    const BCAsyncResumePoint& source_point =
                        mod->async_resume_points[point_index];
                    BCAsyncResumePoint linked_point = source_point;
                    linked_point.function_index += static_cast<uint32_t>(lmod->func_offset);
                    linked_point.suspend_offset += static_cast<uint32_t>(code_pos);
                    linked_point.resume_offset += static_cast<uint32_t>(code_pos);
                    if (!bc_module_add_async_resume_point(linked, &linked_point)) {
                        bc_module_destroy(linked);
                        linker_error(linker, "Cannot retain async resume point");
                        return nullptr;
                    }
                }
                
                code_pos += mod->code_size;
            }
        }
    }

    // Imported IR references use the canonical module-qualified export name
    // (for example, /bundle/dep.vj::add), while the module's own bytecode
    // function remains addressable by its local export name. Preserve both
    // names as function-table entries pointing at the same emitted body so a
    // linked VM artifact has one unambiguous cross-module resolution contract.
    for (size_t module_index = 0; module_index < linker->module_count; ++module_index) {
        LinkerModule const* source = linker->modules[module_index];
        if (!source || !source->bc_module || !source->name || source->name[0] == '\0') {
            continue;
        }
        const size_t original_count = source->bc_module->func_table.count;
        for (size_t function_index = 0; function_index < original_count; ++function_index) {
            const BCFuncDef* source_function =
                &source->bc_module->func_table.functions[function_index];
            if (!(source_function->flags & BC_FUNC_FLAG_EXPORTED) ||
                source_function->name_idx >= source->bc_module->const_pool.count) {
                continue;
            }
            const BCConstant* name_constant =
                &source->bc_module->const_pool.entries[source_function->name_idx];
            if (name_constant->type != BC_TYPE_STRING ||
                name_constant->value.string.offset >= source->bc_module->const_pool.string_size ||
                name_constant->value.string.length == 0 ||
                name_constant->value.string.length >= 1024) {
                continue;
            }
            const char* local_name_data = source->bc_module->const_pool.string_data +
                                          name_constant->value.string.offset;
            std::string local_name(local_name_data, name_constant->value.string.length);
            if (local_name.find("::") != std::string::npos) continue;
            std::string qualified_name(source->name);
            qualified_name += "::";
            qualified_name += local_name;
            if (bc_func_find(linked, qualified_name.c_str()) != UINT32_MAX) continue;
            const uint32_t qualified_name_idx =
                bc_const_add_string(linked, qualified_name.c_str(), qualified_name.size());
            if (qualified_name_idx == UINT32_MAX) {
                linker_error(linker, "Out of memory adding qualified export alias");
                continue;
            }
            BCFuncDef alias = linked->func_table.functions[source->func_offset + function_index];
            alias.name_idx = qualified_name_idx;
            if (bc_func_add(linked, &alias) == UINT32_MAX) {
                linker_error(linker, "Out of memory adding qualified export function alias");
            }
        }
    }

    // A linked module owns a new code buffer, so it cannot retain lazy-body
    // slices that point into an input image.  Copy every lazy slice into the
    // linked module and remap both its function and code offsets.  This is
    // required for correctness: linker callers release the input modules
    // immediately after this function returns, while the VM may materialize
    // a linked lazy body much later.
    {
        std::vector<BCMappedBodySlice> slices;
        slices.reserve(linked->func_table.count);
        std::vector<uint8_t> has_slice(linked->func_table.count, 0);
        std::unordered_map<uint64_t, size_t> slice_by_code_range;
        slice_by_code_range.reserve(linked->func_table.count);
        const auto code_range_key = [](uint32_t code_offset, uint32_t code_size) {
            return (static_cast<uint64_t>(code_offset) << 32U) | code_size;
        };

        const auto append_slice = [&](uint32_t function_index,
                                       uint32_t code_offset,
                                       uint32_t code_size,
                                       const uint8_t* data,
                                       const size_t* constant_remap,
                                       size_t constant_count,
                                       uint32_t function_offset) -> bool {
            if (code_size > 0 && !data) return false;
            uint8_t* owned = nullptr;
            if (code_size > 0) {
                owned = static_cast<uint8_t*>(vj_heap_alloc(code_size));
                if (!owned) return false;
                memcpy(owned, data, code_size);
                if (constant_remap &&
                    !linker_patch_function_bytecode(
                        owned, code_size, constant_remap, constant_count,
                        function_offset, linker->options.verbose)) {
                    vj_heap_free(owned);
                    return false;
                }
            }
            slices.push_back(BCMappedBodySlice{
                function_index, code_offset, code_size,
                linker_checksum(owned, code_size), owned});
            has_slice[function_index] = 1;
            slice_by_code_range.try_emplace(
                code_range_key(code_offset, code_size), slices.size() - 1);
            return true;
        };

        for (size_t module_index = 0;
             module_index < linker->module_count; ++module_index) {
            const LinkerModule* source = linker->modules[module_index];
            const BCModule* input = source->bc_module;
            if (!input->mapped_lazy_bodies) continue;

            for (size_t function_index = 0;
                 function_index < input->func_table.count; ++function_index) {
                const uint32_t linked_function_index =
                    static_cast<uint32_t>(source->func_offset + function_index);
                const BCFuncDef& linked_function =
                    linked->func_table.functions[linked_function_index];
                if (linked_function.reserved != BC_FUNC_BODY_LAZY) continue;

                const BCMappedBodySlice* input_slice =
                    bc_mapped_body_slice_find_impl(
                        input, static_cast<uint32_t>(function_index));
                if (!input_slice ||
                    input_slice->code_size != linked_function.code_size ||
                    input_slice->code_offset > input->code_size ||
                    input_slice->code_size > input->code_size - input_slice->code_offset ||
                    source->code_offset > UINT32_MAX - input_slice->code_offset ||
                    source->code_offset + input_slice->code_offset !=
                        linked_function.code_offset) {
                    for (const BCMappedBodySlice& allocated : slices) {
                        vj_heap_free(const_cast<uint8_t*>(allocated.data));
                    }
                    linker_error(linker, "Lazy body slice is missing from linked module");
                    bc_module_destroy(linked);
                    return nullptr;
                }
                if (!append_slice(
                        linked_function_index,
                        linked_function.code_offset,
                        input_slice->code_size,
                        input_slice->data,
                        linker->const_remap ? linker->const_remap[module_index] : nullptr,
                        input->const_pool.count,
                        source->func_offset)) {
                    for (const BCMappedBodySlice& allocated : slices) {
                        vj_heap_free(const_cast<uint8_t*>(allocated.data));
                    }
                    linker_error(linker, "Cannot copy linked lazy body slice");
                    bc_module_destroy(linked);
                    return nullptr;
                }
            }
        }

        // Qualified exports are appended above and preserve the lazy state of
        // their original function.  Give each such alias its own owned slice
        // so materialization can be addressed by the alias function index.
        for (size_t function_index = 0;
             function_index < linked->func_table.count; ++function_index) {
            const BCFuncDef& function = linked->func_table.functions[function_index];
            if (function.reserved != BC_FUNC_BODY_LAZY) continue;
            if (has_slice[function_index] != 0) continue;

            const auto source_index = slice_by_code_range.find(
                code_range_key(function.code_offset, function.code_size));
            const BCMappedBodySlice* source_slice = source_index == slice_by_code_range.end()
                ? nullptr
                : &slices[source_index->second];
            if (!source_slice ||
                !append_slice(function_index, function.code_offset,
                              function.code_size, source_slice->data,
                              nullptr, 0, 0)) {
                for (const BCMappedBodySlice& allocated : slices) {
                    vj_heap_free(const_cast<uint8_t*>(allocated.data));
                }
                linker_error(linker, "Cannot copy lazy export alias body slice");
                bc_module_destroy(linked);
                return nullptr;
            }
        }

        if (!slices.empty()) {
            std::sort(slices.begin(), slices.end(),
                      [](const BCMappedBodySlice& left,
                         const BCMappedBodySlice& right) {
                          return left.function_index < right.function_index;
                      });
            linked->mapped_body_slices = static_cast<BCMappedBodySlice*>(
                vj_heap_calloc(slices.size(), sizeof(BCMappedBodySlice)));
            if (!linked->mapped_body_slices) {
                for (const BCMappedBodySlice& allocated : slices) {
                    vj_heap_free(const_cast<uint8_t*>(allocated.data));
                }
                bc_module_destroy(linked);
                linker_error(linker, "Cannot allocate linked lazy body slices");
                return nullptr;
            }
            memcpy(linked->mapped_body_slices, slices.data(),
                   slices.size() * sizeof(BCMappedBodySlice));
            linked->mapped_body_slice_count = slices.size();
            linked->mapped_body_slices_owned = true;
            linked->mapped_lazy_bodies = true;
        }
    }
    
    if (!relocate_nominal_object_constants(linked) ||
        !validate_call_type_graph_references(linked)) {
        bc_module_destroy(linked);
        linker_error(linker, "Linked nominal type references have no unique declaration owner");
        return nullptr;
    }

    if (linker->options.verbose) {
        printf("✓ Linking complete\n");
        printf("  Constants: %zu\n", linked->const_pool.count);
        printf("  Functions: %zu\n", linked->func_table.count);
        if (entry_index != SIZE_MAX) {
            printf("  Entry point: %zu\n", entry_index);
        } else {
            printf("  Entry point: dependency image\n");
        }
    }
    
    return linked;
}

const char** linker_get_errors(Linker* linker, size_t* count_out) {
    if (!linker) {
        if (count_out) *count_out = 0;
        return nullptr;
    }
    
    if (count_out) *count_out = linker->error_count;
    return linker->errors;
}

bool linker_has_errors(Linker* linker) {
    return (linker != nullptr) && linker->error_count > 0;
}

void linker_free(Linker* linker) {
    if (!linker) return;
    
    // Free error messages
    if (linker->errors) {
        vj_heap_free(linker->errors);
        linker->errors = nullptr;
    }
    
    // Note: Other allocations are arena-based and freed with the arena
}

// ============================================================================
// Utility Functions
// ============================================================================

LinkerOptions linker_options_default(void) {
    LinkerOptions opts;
    opts.entry_point = "main";
    opts.require_entry_point = true;
    opts.eliminate_dead_code = false;
    opts.strip_debug_info = false;
    opts.verbose = false;
    return opts;
}

bool linker_link_files(const char** filenames, size_t file_count,
                       const char* output_file, LinkerOptions options) {
    if (!filenames || file_count == 0 || !output_file) {
        fprintf(stderr, "Error: Invalid arguments to linker_link_files\n");
        return false;
    }
    
    // Create arena and linker
    Arena* arena = arena_create(static_cast<size_t>(16ULL * 1024ULL * 1024ULL)); // 16MB
    if (!arena) {
        fprintf(stderr, "Error: Failed to create memory arena\n");
        return false;
    }
    
    Linker* linker = linker_create(arena);
    if (!linker) {
        fprintf(stderr, "Error: Failed to create linker\n");
        arena_destroy(arena);
        return false;
    }
    
    linker_set_options(linker, options);
    
    // Add all input files
    for (size_t i = 0; i < file_count; i++) {
        int const result = linker_add_module_file(linker, filenames[i]);
        if (result < 0) {
            fprintf(stderr, "Error: Failed to add module: %s\n", filenames[i]);
            
            // Print linker errors
            size_t error_count;
            const char* const* errors = linker_get_errors(linker, &error_count);
            for (size_t j = 0; j < error_count; j++) {
                fprintf(stderr, "  %s\n", errors[j]);
            }
            
            arena_destroy(arena);
            return false;
        }
    }
    
    // Link modules
    BCModule const* linked = linker_link(linker);
    if (!linked) {
        fprintf(stderr, "Error: Linking failed\n");
        
        // Print linker errors
        size_t error_count;
        const char* const* errors = linker_get_errors(linker, &error_count);
        for (size_t j = 0; j < error_count; j++) {
            fprintf(stderr, "  %s\n", errors[j]);
        }
        
        arena_destroy(arena);
        return false;
    }
    
    // Write output file
    bool const success = bc_write_file(linked, output_file);
    if (!success) {
        fprintf(stderr, "Error: Failed to write output file: %s\n", output_file);
        arena_destroy(arena);
        return false;
    }
    
    if (options.verbose) {
        printf("✓ Linked %zu modules -> %s\n", file_count, output_file);
    }
    
    arena_destroy(arena);
    return true;
}

}  // namespace vj::codegen
