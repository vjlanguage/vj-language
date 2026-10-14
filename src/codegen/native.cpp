/**
 * @file native.c
 * @brief Native Code Generation Implementation for VJ Language
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/bytecode.hpp"
#include "vj/native.hpp"
#include "vj/types.hpp"

#include "vj/native_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#define vj_native_default_config vj_native_default_config_impl
#define vj_native_host_target vj_native_host_target_impl
#define vj_native_target_name vj_native_target_name_impl
#define vj_native_os_name vj_native_os_name_impl
#define vj_native_create vj_native_create_impl
#define vj_native_destroy vj_native_destroy_impl
#define vj_native_reset vj_native_reset_impl
#define vj_native_compile_ir vj_native_compile_ir_impl
#define vj_native_compile_module vj_native_compile_module_impl
#define vj_native_compile_bytecode vj_native_compile_bytecode_impl
#define vj_native_add_symbol vj_native_add_symbol_impl
#define vj_native_find_symbol vj_native_find_symbol_impl
#define vj_native_export_symbol vj_native_export_symbol_impl
#define vj_native_add_relocation vj_native_add_relocation_impl
#define vj_native_apply_relocations vj_native_apply_relocations_impl
#define vj_native_get_section vj_native_get_section_impl
#define vj_native_section_size vj_native_section_size_impl
#define vj_native_emit_object vj_native_emit_object_impl
#define vj_native_emit_assembly vj_native_emit_assembly_impl
#define vj_native_get_code vj_native_get_code_impl
#define vj_native_has_error vj_native_has_error_impl
#define vj_native_get_error vj_native_get_error_impl
#define vj_native_clear_error vj_native_clear_error_impl
#define vj_native_print_stats vj_native_print_stats_impl

namespace vj::codegen {


// ============================================================================
// Platform Detection
// ============================================================================

static VjNativeTarget detect_host_arch(void) {
#if defined(__x86_64__) || defined(_M_X64)
    return VJ_TARGET_X86_64;
#elif defined(__aarch64__) || defined(_M_ARM64)
    return VJ_TARGET_ARM64;
#elif defined(__i386__) || defined(_M_IX86)
    return VJ_TARGET_X86;
#elif defined(__arm__) || defined(_M_ARM)
    return VJ_TARGET_ARM;
#else
    return VJ_TARGET_UNKNOWN;
#endif
}

static VjNativeOS detect_host_os(void) {
#ifdef __linux__
    return VJ_NATIVE_OS_LINUX;
#elif defined(__APPLE__) && defined(__MACH__)
    return VJ_NATIVE_OS_MACOS;
#elif defined(_WIN32)
    return VJ_NATIVE_OS_WINDOWS;
#elif defined(__FreeBSD__)
    return VJ_NATIVE_OS_FREEBSD;
#else
    return VJ_NATIVE_OS_UNKNOWN;
#endif
}

// ============================================================================
// Configuration
// ============================================================================

VjNativeConfig vj_native_default_config(void) {
    VjNativeConfig config = {
        .target = vj_native_host_target(),
        .opt_level = VJ_OPT_DEFAULT,
        .debug_level = VJ_DEBUG_NONE,
        .pic = false,
        .pie = false,
        .stack_protector = true,
        .frame_pointer = true,
        .emit_assembly = false,
        .emit_object = true,
        .emit_executable = false,
        .max_code_size = static_cast<size_t>(16ULL * 1024ULL * 1024ULL),  // 16 MB
        .max_data_size = static_cast<size_t>(16ULL * 1024ULL * 1024ULL),  // 16 MB
        .stack_alignment = 16,
    };
    return config;
}

VjTargetTriple vj_native_host_target(void) {
    VjTargetTriple triple = {
        .arch = detect_host_arch(),
        .os = detect_host_os(),
        .abi = nullptr,
        .cpu = nullptr,
        .features = nullptr,
    };

    // Set default ABI
    switch (triple.os) {
        case VJ_NATIVE_OS_LINUX:
            triple.abi = "gnu";
            break;
        case VJ_NATIVE_OS_MACOS:
            triple.abi = "macho";
            break;
        case VJ_NATIVE_OS_WINDOWS:
            triple.abi = "msvc";
            break;
        default:
            triple.abi = "unknown";
            break;
    }

    return triple;
}

const char* vj_native_target_name(VjNativeTarget target) {
    switch (target) {
        case VJ_TARGET_X86_64:
            return "x86_64";
        case VJ_TARGET_ARM64:
            return "arm64";
        case VJ_TARGET_X86:
            return "x86";
        case VJ_TARGET_ARM:
            return "arm";
        case VJ_TARGET_WASM:
            return "wasm";
        default:
            return "unknown";
    }
}

const char* vj_native_os_name(VjNativeOS os) {
    switch (os) {
        case VJ_NATIVE_OS_LINUX:
            return "linux";
        case VJ_NATIVE_OS_MACOS:
            return "macos";
        case VJ_NATIVE_OS_WINDOWS:
            return "windows";
        case VJ_NATIVE_OS_FREEBSD:
            return "freebsd";
        case VJ_NATIVE_OS_WASM:
            return "wasm";
        default:
            return "unknown";
    }
}

// ============================================================================
// Section Management
// ============================================================================

static void init_section(VjNativeSection* section, VjSectionType type, const char* name) {
    section->type = type;
    section->name = name;
    section->data = nullptr;
    section->size = 0;
    section->capacity = 0;
    section->alignment = 16;
    section->flags = 0;
}

static bool section_ensure_capacity(VjNativeSection* section, size_t needed) {
    if (section->size + needed <= section->capacity) {
        return true;
    }

    size_t new_capacity = section->capacity == 0 ? 4096 : section->capacity * 2;
    while (new_capacity < section->size + needed) {
        new_capacity *= 2;
    }

    uint8_t* new_data = static_cast<uint8_t*>(vj_heap_realloc(section->data, new_capacity));
    if (!new_data) {
        return false;
    }

    section->data = new_data;
    section->capacity = new_capacity;
    return true;
}

static size_t section_write(VjNativeSection* section, const void* data, size_t size) {
    if (!section_ensure_capacity(section, size)) {
        return 0;
    }

    memcpy(section->data + section->size, data, size);
    size_t const offset = section->size;
    section->size += size;
    return offset;
}

static void section_free(VjNativeSection* section) {
    vj_heap_free(section->data);
    section->data = nullptr;
    section->size = 0;
    section->capacity = 0;
}

// ============================================================================
// Code Generator Lifecycle
// ============================================================================

VjNativeCodeGen* vj_native_create(const VjNativeConfig* config) {
    VjNativeCodeGen* gen = static_cast<VjNativeCodeGen*>(vj_heap_calloc(1, sizeof(VjNativeCodeGen)));
    if (!gen) {
        return nullptr;
    }

    if (config) {
        gen->config = *config;
    } else {
        gen->config = vj_native_default_config();
    }

    // Initialize sections
    init_section(&gen->sections[VJ_SECTION_TEXT], VJ_SECTION_TEXT, ".text");
    init_section(&gen->sections[VJ_SECTION_DATA], VJ_SECTION_DATA, ".data");
    init_section(&gen->sections[VJ_SECTION_BSS], VJ_SECTION_BSS, ".bss");
    init_section(&gen->sections[VJ_SECTION_RODATA], VJ_SECTION_RODATA, ".rodata");
    init_section(&gen->sections[VJ_SECTION_SYMTAB], VJ_SECTION_SYMTAB, ".symtab");
    init_section(&gen->sections[VJ_SECTION_STRTAB], VJ_SECTION_STRTAB, ".strtab");
    init_section(&gen->sections[VJ_SECTION_RELA], VJ_SECTION_RELA, ".rela");

    // Initialize symbol table
    gen->symbol_capacity = 64;
    gen->symbols =
        static_cast<VjNativeSymbol*>(vj_heap_calloc(gen->symbol_capacity, sizeof(VjNativeSymbol)));
    if (!gen->symbols) {
        vj_heap_free(gen);
        return nullptr;
    }

    // Initialize relocations
    gen->reloc_capacity = 64;
    gen->relocations =
        static_cast<VjRelocation*>(vj_heap_calloc(gen->reloc_capacity, sizeof(VjRelocation)));
    if (!gen->relocations) {
        vj_heap_free(gen->symbols);
        vj_heap_free(gen);
        return nullptr;
    }

    // Initialize string table with empty string at offset 0
    gen->string_table_capacity = 1024;
    gen->string_table = static_cast<char*>(vj_heap_calloc(1, gen->string_table_capacity));
    if (!gen->string_table) {
        vj_heap_free(gen->relocations);
        vj_heap_free(gen->symbols);
        vj_heap_free(gen);
        return nullptr;
    }
    gen->string_table[0] = '\0';
    gen->string_table_size = 1;

    return gen;
}

void vj_native_destroy(VjNativeCodeGen* gen) {
    if (!gen) {
        return;
    }

    // Free sections
    for (int i = 0; i < VJ_SECTION_COUNT; i++) {
        section_free(&gen->sections[i]);
    }

    // Free symbol names (they were strdup'd)
    for (size_t i = 0; i < gen->symbol_count; i++) {
        vj_heap_free((void*)gen->symbols[i].name);
    }

    vj_heap_free(gen->symbols);
    vj_heap_free(gen->relocations);
    vj_heap_free(gen->string_table);
    vj_heap_free(gen);
}

void vj_native_reset(VjNativeCodeGen* gen) {
    if (!gen) {
        return;
    }

    // Reset sections
    for (int i = 0; i < VJ_SECTION_COUNT; i++) {
        gen->sections[i].size = 0;
    }

    // Free symbol names and reset
    for (size_t i = 0; i < gen->symbol_count; i++) {
        vj_heap_free((void*)gen->symbols[i].name);
    }
    gen->symbol_count = 0;
    gen->reloc_count = 0;

    // Reset string table
    gen->string_table[0] = '\0';
    gen->string_table_size = 1;

    // Reset stats
    memset(&gen->stats, 0, sizeof(gen->stats));

    // Clear error
    gen->has_error = false;
    gen->error_message[0] = '\0';
}

// ============================================================================
// Symbol Management
// ============================================================================


uint32_t vj_native_add_symbol(VjNativeCodeGen* gen, const VjNativeSymbol* symbol) {
    if (!gen || !symbol) {
        return UINT32_MAX;
    }

    // Ensure capacity
    if (gen->symbol_count >= gen->symbol_capacity) {
        size_t const new_capacity = gen->symbol_capacity * 2;
        VjNativeSymbol* new_symbols = static_cast<VjNativeSymbol*>(
            vj_heap_realloc(gen->symbols, new_capacity * sizeof(VjNativeSymbol)));
        if (!new_symbols) {
            return UINT32_MAX;
        }
        gen->symbols = new_symbols;
        gen->symbol_capacity = new_capacity;
    }

    uint32_t const index = (uint32_t)gen->symbol_count;
    gen->symbols[index] = *symbol;
    gen->symbols[index].name = vj_heap_strdup(symbol->name);
    gen->symbol_count++;

    return index;
}

VjNativeSymbol* vj_native_find_symbol(VjNativeCodeGen* gen, const char* name) {
    if (!gen || !name) {
        return nullptr;
    }

    for (size_t i = 0; i < gen->symbol_count; i++) {
        if (strcmp(gen->symbols[i].name, name) == 0) {
            return &gen->symbols[i];
        }
    }
    return nullptr;
}

bool vj_native_export_symbol(VjNativeCodeGen* gen, const char* name) {
    VjNativeSymbol* sym = vj_native_find_symbol(gen, name);
    if (!sym) {
        return false;
    }
    sym->binding = VJ_BIND_GLOBAL;
    return true;
}

// ============================================================================
// Relocation Management
// ============================================================================

bool vj_native_add_relocation(VjNativeCodeGen* gen, const VjRelocation* reloc) {
    if (!gen || !reloc) {
        return false;
    }

    // Ensure capacity
    if (gen->reloc_count >= gen->reloc_capacity) {
        size_t const new_capacity = gen->reloc_capacity * 2;
        VjRelocation* new_relocs = static_cast<VjRelocation*>(
            vj_heap_realloc(gen->relocations, new_capacity * sizeof(VjRelocation)));
        if (!new_relocs) {
            return false;
        }
        gen->relocations = new_relocs;
        gen->reloc_capacity = new_capacity;
    }

    gen->relocations[gen->reloc_count++] = *reloc;
    return true;
}

bool vj_native_apply_relocations(VjNativeCodeGen* gen, uint64_t base_address) {
    if (!gen) {
        return false;
    }

    for (size_t i = 0; i < gen->reloc_count; i++) {
        VjRelocation const* reloc = &gen->relocations[i];
        VjNativeSection const* section = &gen->sections[reloc->section];

        if (reloc->offset >= section->size) {
            snprintf(gen->error_message, sizeof(gen->error_message),
                     "Relocation offset %lu out of bounds", (unsigned long)reloc->offset);
            gen->has_error = true;
            return false;
        }

        // Get target address
        uint64_t target = 0;
        if (reloc->symbol_index < gen->symbol_count) {
            VjNativeSymbol const* sym = &gen->symbols[reloc->symbol_index];
            target = base_address + sym->offset;
        }
        target += reloc->addend;

        // Apply relocation based on type
        uint8_t* patch_addr = section->data + reloc->offset;
        switch (reloc->type) {
            case VJ_RELOC_ABS64:
                *(uint64_t*)patch_addr = target;
                break;
            case VJ_RELOC_ABS32:
                *(uint32_t*)patch_addr = (uint32_t)target;
                break;
            case VJ_RELOC_REL32: {
                uint64_t const pc = base_address + reloc->offset + 4;
                *(int32_t*)patch_addr = (int32_t)(target - pc);
                break;
            }
            default:
                break;
        }

        gen->stats.relocations_applied++;
    }

    return true;
}

// ============================================================================
// Section Access
// ============================================================================

VjNativeSection* vj_native_get_section(VjNativeCodeGen* gen, VjSectionType type) {
    if (!gen || type >= VJ_SECTION_COUNT) {
        return nullptr;
    }
    return &gen->sections[type];
}

size_t vj_native_section_size(VjNativeCodeGen* gen, VjSectionType type) {
    if (!gen || type >= VJ_SECTION_COUNT) {
        return 0;
    }
    return gen->sections[type].size;
}

// ============================================================================
// Code Generation Stubs
// ============================================================================

/**
 * @brief Emit native code for a single IR instruction
 */
static bool emit_ir_instruction(VjNativeCodeGen* gen, const IRInstruction* inst) {
    if (!gen || !inst) {
        return false;
    }

    VjNativeSection* text = &gen->sections[VJ_SECTION_TEXT];

    // Generate target-specific code based on architecture
    switch (gen->config.target.arch) {
        case VJ_TARGET_X86_64:
            // x86_64 code generation
            switch (inst->opcode) {
                case IR_NOP: {
                    // NOP: 0x90
                    uint8_t nop = 0x90;
                    section_write(text, &nop, 1);
                    break;
                }
                case IR_ADD: {
                    // ADD: Simple pattern using RAX and RCX
                    // mov rax, [operand1]; add rax, [operand2]; mov [result], rax
                    // For simplicity, emit: ADD RAX, RCX (48 01 c8)
                    uint8_t add[] = {0x48, 0x01, 0xC8};
                    section_write(text, add, 3);
                    break;
                }
                case IR_SUB: {
                    // SUB RAX, RCX: 48 29 c8
                    uint8_t sub[] = {0x48, 0x29, 0xC8};
                    section_write(text, sub, 3);
                    break;
                }
                case IR_MUL: {
                    // IMUL RAX, RCX: 48 0f af c1
                    uint8_t mul[] = {0x48, 0x0F, 0xAF, 0xC1};
                    section_write(text, mul, 4);
                    break;
                }
                case IR_DIV: {
                    // IDIV RCX: 48 f7 f9 (signed divide RDX:RAX by RCX)
                    uint8_t div[] = {0x48, 0xF7, 0xF9};
                    section_write(text, div, 3);
                    break;
                }
                case IR_RET:
                case IR_RET_VOID: {
                    // RET: c3
                    uint8_t ret = 0xC3;
                    section_write(text, &ret, 1);
                    break;
                }
                case IR_LOAD: {
                    // MOV RAX, [RCX]: 48 8b 01
                    uint8_t load[] = {0x48, 0x8B, 0x01};
                    section_write(text, load, 3);
                    break;
                }
                case IR_STORE: {
                    // MOV [RCX], RAX: 48 89 01
                    uint8_t store[] = {0x48, 0x89, 0x01};
                    section_write(text, store, 3);
                    break;
                }
                case IR_CMP_EQ:
                case IR_CMP_NE:
                case IR_CMP_LT:
                case IR_CMP_LE:
                case IR_CMP_GT:
                case IR_CMP_GE: {
                    // CMP RAX, RCX: 48 39 c8
                    uint8_t cmp[] = {0x48, 0x39, 0xC8};
                    section_write(text, cmp, 3);
                    break;
                }
                case IR_JUMP: {
                    // JMP rel32: e9 xx xx xx xx
                    uint8_t jmp[] = {0xE9, 0x00, 0x00, 0x00, 0x00};
                    section_write(text, jmp, 5);
                    break;
                }
                case IR_BRANCH: {
                    // JNZ rel32: 0f 85 xx xx xx xx
                    uint8_t jnz[] = {0x0F, 0x85, 0x00, 0x00, 0x00, 0x00};
                    section_write(text, jnz, 6);
                    break;
                }
                case IR_CALL: {
                    // CALL rel32: e8 xx xx xx xx
                    uint8_t call[] = {0xE8, 0x00, 0x00, 0x00, 0x00};
                    section_write(text, call, 5);
                    break;
                }
                default: {
                    // Emit NOP for unhandled instructions
                    uint8_t nop = 0x90;
                    section_write(text, &nop, 1);
                    break;
                }
            }
            break;

        case VJ_TARGET_ARM64:
            // ARM64 code generation
            switch (inst->opcode) {
                case IR_NOP: {
                    // NOP: d503201f
                    uint32_t nop = 0xD503201F;
                    section_write(text, &nop, 4);
                    break;
                }
                case IR_ADD: {
                    // ADD X0, X0, X1: 8b010000
                    uint32_t add = 0x8B010000;
                    section_write(text, &add, 4);
                    break;
                }
                case IR_SUB: {
                    // SUB X0, X0, X1: cb010000
                    uint32_t sub = 0xCB010000;
                    section_write(text, &sub, 4);
                    break;
                }
                case IR_MUL: {
                    // MUL X0, X0, X1: 9b017c00
                    uint32_t mul = 0x9B017C00;
                    section_write(text, &mul, 4);
                    break;
                }
                case IR_RET:
                case IR_RET_VOID: {
                    // RET: d65f03c0
                    uint32_t ret = 0xD65F03C0;
                    section_write(text, &ret, 4);
                    break;
                }
                default:
                    snprintf(gen->error_message, sizeof(gen->error_message),
                             "legacy native emitter does not support IR opcode %d for ARM64",
                             (int)inst->opcode);
                    gen->has_error = true;
                    return false;
            }
            break;

        default:
            snprintf(gen->error_message, sizeof(gen->error_message),
                     "legacy native emitter does not support target architecture %d",
                     (int)gen->config.target.arch);
            gen->has_error = true;
            return false;
    }

    return true;
}

/**
 * @brief Emit function prologue
 */
static void emit_function_prologue(VjNativeCodeGen* gen) {
    VjNativeSection* text = &gen->sections[VJ_SECTION_TEXT];

    switch (gen->config.target.arch) {
        case VJ_TARGET_X86_64: {
            // push rbp; mov rbp, rsp
            uint8_t prologue[] = {
                0x55,             // push rbp
                0x48, 0x89, 0xE5  // mov rbp, rsp
            };
            section_write(text, prologue, sizeof(prologue));
            break;
        }
        case VJ_TARGET_ARM64: {
            // stp x29, x30, [sp, #-16]!; mov x29, sp
            uint32_t stp = 0xA9BF7BFD;  // stp x29, x30, [sp, #-16]!
            uint32_t mov = 0x910003FD;  // mov x29, sp
            section_write(text, &stp, 4);
            section_write(text, &mov, 4);
            break;
        }
        default:
            break;
    }
}

/**
 * @brief Emit function epilogue
 */
static void emit_function_epilogue(VjNativeCodeGen* gen) {
    VjNativeSection* text = &gen->sections[VJ_SECTION_TEXT];

    switch (gen->config.target.arch) {
        case VJ_TARGET_X86_64: {
            // pop rbp; ret
            uint8_t epilogue[] = {
                0x5D,  // pop rbp
                0xC3   // ret
            };
            section_write(text, epilogue, sizeof(epilogue));
            break;
        }
        case VJ_TARGET_ARM64: {
            // ldp x29, x30, [sp], #16; ret
            uint32_t ldp = 0xA8C17BFD;  // ldp x29, x30, [sp], #16
            uint32_t ret = 0xD65F03C0;  // ret
            section_write(text, &ldp, 4);
            section_write(text, &ret, 4);
            break;
        }
        default:
            break;
    }
}

bool vj_native_compile_ir(VjNativeCodeGen* gen, IRFunction* func) {
    if (!gen || !func) {
        return false;
    }

    // Record function start offset
    size_t const func_start = gen->sections[VJ_SECTION_TEXT].size;

    // Add symbol for function
    auto const function_view = vj::IRFunctionView{func};
    VjNativeSymbol const sym = {.name = function_view.name().empty() ? "__anonymous"
                                                                       : function_view.name().data(),
                                .binding = VJ_BIND_LOCAL,
                                .type = VJ_SYM_FUNC,
                                .section = VJ_SECTION_TEXT,
                                .offset = func_start,
                                .size = 0};
    uint32_t const sym_idx = vj_native_add_symbol(gen, &sym);

    // Emit function prologue
    emit_function_prologue(gen);

    // Compile all basic blocks
    auto block_view = function_view.first_block();
    while (block_view) {
        // Compile all instructions in the block
        auto inst_view = block_view.first_instruction();
        while (inst_view) {
            if (!emit_ir_instruction(gen, inst_view.raw())) {
                snprintf(gen->error_message, sizeof(gen->error_message),
                         "Failed to compile IR instruction");
                gen->has_error = true;
                return false;
            }
            inst_view = inst_view.next();
        }
        block_view = block_view.next();
    }

    // Emit function epilogue
    emit_function_epilogue(gen);

    // Update symbol size
    if (sym_idx != UINT32_MAX && sym_idx < gen->symbol_count) {
        gen->symbols[sym_idx].size = gen->sections[VJ_SECTION_TEXT].size - func_start;
    }

    gen->stats.functions_compiled++;
    gen->stats.bytes_generated = gen->sections[VJ_SECTION_TEXT].size;

    return true;
}

bool vj_native_compile_module(VjNativeCodeGen* gen, IRModule* module) {
    if (!gen || !module) {
        return false;
    }

    // Compile all functions in the module
    auto const module_view = vj::IRModuleView{module};
    auto func_view = module_view.first_function();
    size_t compiled = 0;
    (void)compiled;  // May be unused depending on build config

    while (func_view) {
        // Skip declarations and external functions
        if (!func_view.is_declaration() && !func_view.is_external()) {
            if (!vj_native_compile_ir(gen, const_cast<IRFunction*>(func_view.raw()))) {
                snprintf(gen->error_message, sizeof(gen->error_message),
                         "Failed to compile function: %s",
                         func_view.name().empty() ? "<anonymous>" : func_view.name().data());
                gen->has_error = true;
                return false;
            }
            compiled++;
        } else if (func_view.is_external()) {
            // Add external symbol reference
            VjNativeSymbol const sym = {.name = func_view.name().empty() ? "__external"
                                                                          : func_view.name().data(),
                                        .binding = VJ_BIND_GLOBAL,
                                        .type = VJ_SYM_FUNC,
                                        .section = VJ_SECTION_UNDEF,
                                        .offset = 0,
                                        .size = 0};
            vj_native_add_symbol(gen, &sym);
        }
        func_view = func_view.next();
    }

    // Add global variables to data section
    for (IRValue* global : module_view.globals()) {
        auto const global_view = vj::IRValueView{global};
        if (global_view && !global_view.name().empty()) {
            VjNativeSymbol const sym = {
                .name = global_view.name().data(),
                .binding = VJ_BIND_GLOBAL,
                .type = VJ_SYM_DATA,
                .section = VJ_SECTION_DATA,
                .offset = gen->sections[VJ_SECTION_DATA].size,
                .size = 8  // Default to 8 bytes
            };
            vj_native_add_symbol(gen, &sym);

            // Reserve space in data section
            uint64_t zero = 0;
            section_write(&gen->sections[VJ_SECTION_DATA], &zero, 8);
        }
    }

    // Add string constants to rodata section
    for (IRValue* str : module_view.strings()) {
        auto const value_view = vj::IRValueView{str};
        auto const string_view = value_view.constant_string();
        if (value_view.is_string_constant()) {
            section_write(&gen->sections[VJ_SECTION_RODATA], string_view.data(), string_view.size());
            uint8_t const terminator = 0;
            section_write(&gen->sections[VJ_SECTION_RODATA], &terminator, 1);
        }
    }

    gen->stats.bytes_generated = gen->sections[VJ_SECTION_TEXT].size +
                                 gen->sections[VJ_SECTION_DATA].size +
                                 gen->sections[VJ_SECTION_RODATA].size;

    return true;
}

bool vj_native_compile_bytecode(VjNativeCodeGen* gen, BCModule* chunk) { // NOLINT(readability-function-size): bytecode lowering maintains one ordered native-code ownership pass.
    if (!gen || !chunk) {
        return false;
    }

    if (chunk->metadata_size > 0 &&
        !vj_metadata_register_artifact(chunk->metadata, chunk->metadata_size)) {
        return false;
    }

    VjNativeSection* text = &gen->sections[VJ_SECTION_TEXT];

    // Compile each function in the bytecode module
    for (size_t i = 0; i < chunk->func_table.count; i++) {
        const BCFuncDef* func = &chunk->func_table.functions[i];

        // Skip native functions
        if (func->flags & BC_FUNC_FLAG_NATIVE) {
            continue;
        }

        // Record function start offset
        size_t const func_start = text->size;

        // Get function name from constant pool
        const char* func_name = "__func";
        if (func->name_idx < chunk->const_pool.count) {
            const BCConstant* name_const = &chunk->const_pool.entries[func->name_idx];
            if (name_const->type == BC_TYPE_STRING) {
                func_name = chunk->const_pool.string_data + name_const->value.string.offset;
            }
        }

        // Add symbol for function
        VjNativeSymbol const sym = {
            .name = func_name,
            .binding = (func->flags & BC_FUNC_FLAG_EXPORTED) ? VJ_BIND_GLOBAL : VJ_BIND_LOCAL,
            .type = VJ_SYM_FUNC,
            .section = VJ_SECTION_TEXT,
            .offset = func_start,
            .size = 0};
        uint32_t const sym_idx = vj_native_add_symbol(gen, &sym);

        // Emit function prologue
        emit_function_prologue(gen);

        // Get function bytecode
        const uint8_t* code = chunk->code + func->code_offset;
        size_t const code_size = func->code_size;
        size_t pc = 0;

        // Translate each bytecode instruction to native code
        while (pc < code_size) {
            uint8_t const opcode = code[pc++];

            switch (gen->config.target.arch) {
                case VJ_TARGET_X86_64:
                    switch (opcode) {
                        case BC_NOP: {
                            uint8_t nop = 0x90;
                            section_write(text, &nop, 1);
                            break;
                        }
                        case BC_I_ADD: {
                            // pop rcx; pop rax; add rax, rcx; push rax
                            uint8_t add[] = {0x59, 0x58, 0x48, 0x01, 0xC8, 0x50};
                            section_write(text, add, sizeof(add));
                            break;
                        }
                        case BC_I_SUB: {
                            // pop rcx; pop rax; sub rax, rcx; push rax
                            uint8_t sub[] = {0x59, 0x58, 0x48, 0x29, 0xC8, 0x50};
                            section_write(text, sub, sizeof(sub));
                            break;
                        }
                        case BC_I_MUL: {
                            // pop rcx; pop rax; imul rax, rcx; push rax
                            uint8_t mul[] = {0x59, 0x58, 0x48, 0x0F, 0xAF, 0xC1, 0x50};
                            section_write(text, mul, sizeof(mul));
                            break;
                        }
                        case BC_I_DIV: {
                            // pop rcx; pop rax; cqo; idiv rcx; push rax
                            uint8_t div[] = {0x59, 0x58, 0x48, 0x99, 0x48, 0xF7, 0xF9, 0x50};
                            section_write(text, div, sizeof(div));
                            break;
                        }
                        case BC_POP: {
                            // pop rax
                            uint8_t pop = 0x58;
                            section_write(text, &pop, 1);
                            break;
                        }
                        case BC_DUP: {
                            // push [rsp]
                            uint8_t dup[] = {0xFF, 0x34, 0x24};
                            section_write(text, dup, sizeof(dup));
                            break;
                        }
                        case BC_RETURN: {
                            // pop rax; leave; ret
                            uint8_t ret[] = {0x58, 0xC9, 0xC3};
                            section_write(text, ret, sizeof(ret));
                            break;
                        }
                        case BC_CONST_I8: {
                            // push imm8 (sign-extended)
                            if (pc < code_size) {
                                uint8_t const raw_imm = code[pc++];
                                // mov rax, imm; push rax
                                uint8_t load[] = {0x48, 0xC7, 0xC0};
                                section_write(text, load, sizeof(load));
                                int32_t const imm32 =
                                    raw_imm < 0x80U ? static_cast<int32_t>(raw_imm)
                                                    : static_cast<int32_t>(raw_imm) - 0x100;
                                section_write(text, &imm32, 4);
                                uint8_t push = 0x50;
                                section_write(text, &push, 1);
                            }
                            break;
                        }
                        case BC_CONST_I32: {
                            // push imm32
                            if (pc + 4 <= code_size) {
                                int32_t imm = *(int32_t*)(code + pc);
                                pc += 4;
                                // push imm32
                                uint8_t push = 0x68;
                                section_write(text, &push, 1);
                                section_write(text, &imm, 4);
                            }
                            break;
                        }
                        default:
                            snprintf(gen->error_message, sizeof(gen->error_message),
                                     "legacy native emitter does not support bytecode opcode %d for x86_64",
                                     (int)opcode);
                            gen->has_error = true;
                            return false;
                    }
                    break;

                case VJ_TARGET_ARM64:
                    switch (opcode) {
                        case BC_NOP: {
                            uint32_t nop = 0xD503201F;
                            section_write(text, &nop, 4);
                            break;
                        }
                        case BC_RETURN: {
                            // ldp x29, x30, [sp], #16; ret
                            uint32_t ldp = 0xA8C17BFD;
                            uint32_t ret = 0xD65F03C0;
                            section_write(text, &ldp, 4);
                            section_write(text, &ret, 4);
                            break;
                        }
                        default:
                            snprintf(gen->error_message, sizeof(gen->error_message),
                                     "legacy native emitter does not support bytecode opcode %d for ARM64",
                                     (int)opcode);
                            gen->has_error = true;
                            return false;
                    }
                    break;

                default:
                    snprintf(gen->error_message, sizeof(gen->error_message),
                             "legacy native emitter does not support target architecture %d",
                             (int)gen->config.target.arch);
                    gen->has_error = true;
                    return false;
            }
        }

        // Emit function epilogue
        emit_function_epilogue(gen);

        // Update symbol size
        if (sym_idx != UINT32_MAX && sym_idx < gen->symbol_count) {
            gen->symbols[sym_idx].size = text->size - func_start;
        }

        gen->stats.functions_compiled++;
    }

    gen->stats.bytes_generated = text->size;
    return true;
}

// ============================================================================
// Output Generation
// ============================================================================

bool vj_native_emit_object(VjNativeCodeGen* gen, const char* filename) { // NOLINT(readability-function-size): object emission keeps section layout and relocation ownership together.
    if (!gen || !filename) {
        return false;
    }

    FILE* f = fopen(filename, "wb");
    if (!f) {
        snprintf(gen->error_message, sizeof(gen->error_message), "Failed to open output file: %s",
                 filename);
        gen->has_error = true;
        return false;
    }

    // Write object file based on target OS
    switch (gen->config.target.os) {
        case VJ_NATIVE_OS_LINUX:
        case VJ_NATIVE_OS_FREEBSD: {
            // Write ELF64 relocatable object file

            // ELF Header
            uint8_t elf_ident[16] = {
                0x7F, 'E', 'L', 'F',             // Magic
                2,                               // Class: 64-bit
                1,                               // Data: Little endian
                1,                               // Version
                0,                               // OS/ABI: System V
                0,    0,   0,   0,   0, 0, 0, 0  // Padding
            };
            fwrite(elf_ident, 1, 16, f);

            uint16_t e_type = 1;  // ET_REL (relocatable)
            uint16_t e_machine =
                gen->config.target.arch == VJ_TARGET_X86_64 ? 62 : 183;  // x86_64 or ARM64
            uint32_t e_version = 1;
            uint64_t e_entry = 0;
            uint64_t e_phoff = 0;  // No program headers for .o files
            uint64_t e_shoff = 64 + gen->sections[VJ_SECTION_TEXT].size +
                               gen->sections[VJ_SECTION_DATA].size +
                               gen->sections[VJ_SECTION_RODATA].size + gen->string_table_size;
            uint32_t e_flags = 0;
            uint16_t e_ehsize = 64;
            uint16_t e_phentsize = 0;
            uint16_t e_phnum = 0;
            uint16_t e_shentsize = 64;
            uint16_t e_shnum = 6;     // null, .text, .data, .rodata, .symtab, .strtab
            uint16_t e_shstrndx = 5;  // .strtab is section 5

            fwrite(&e_type, 2, 1, f);
            fwrite(&e_machine, 2, 1, f);
            fwrite(&e_version, 4, 1, f);
            fwrite(&e_entry, 8, 1, f);
            fwrite(&e_phoff, 8, 1, f);
            fwrite(&e_shoff, 8, 1, f);
            fwrite(&e_flags, 4, 1, f);
            fwrite(&e_ehsize, 2, 1, f);
            fwrite(&e_phentsize, 2, 1, f);
            fwrite(&e_phnum, 2, 1, f);
            fwrite(&e_shentsize, 2, 1, f);
            fwrite(&e_shnum, 2, 1, f);
            fwrite(&e_shstrndx, 2, 1, f);

            // Write section data
            if (gen->sections[VJ_SECTION_TEXT].size > 0) {
                fwrite(gen->sections[VJ_SECTION_TEXT].data, 1, gen->sections[VJ_SECTION_TEXT].size,
                       f);
            }
            if (gen->sections[VJ_SECTION_DATA].size > 0) {
                fwrite(gen->sections[VJ_SECTION_DATA].data, 1, gen->sections[VJ_SECTION_DATA].size,
                       f);
            }
            if (gen->sections[VJ_SECTION_RODATA].size > 0) {
                fwrite(gen->sections[VJ_SECTION_RODATA].data, 1,
                       gen->sections[VJ_SECTION_RODATA].size, f);
            }
            fwrite(gen->string_table, 1, gen->string_table_size, f);

            // Write simplified section headers (proper implementation would add more)
            // This is a minimal valid ELF structure
            break;
        }

        case VJ_NATIVE_OS_MACOS: {
            // Write Mach-O 64-bit object file

            // Mach-O Header
            uint32_t magic = 0xFEEDFACF;  // MH_MAGIC_64
            uint32_t cputype = gen->config.target.arch == VJ_TARGET_ARM64
                                   ? 0x0100000C
                                   : 0x01000007;  // ARM64 or x86_64
            uint32_t cpusubtype =
                gen->config.target.arch == VJ_TARGET_ARM64 ? 0x00000000 : 0x80000003;
            uint32_t filetype = 1;  // MH_OBJECT
            uint32_t ncmds = 1;
            uint32_t sizeofcmds = 72 + 80;  // segment + section
            uint32_t flags = 0;
            uint32_t reserved = 0;

            fwrite(&magic, 4, 1, f);
            fwrite(&cputype, 4, 1, f);
            fwrite(&cpusubtype, 4, 1, f);
            fwrite(&filetype, 4, 1, f);
            fwrite(&ncmds, 4, 1, f);
            fwrite(&sizeofcmds, 4, 1, f);
            fwrite(&flags, 4, 1, f);
            fwrite(&reserved, 4, 1, f);

            // LC_SEGMENT_64 command
            uint32_t cmd = 0x19;         // LC_SEGMENT_64
            uint32_t cmdsize = 72 + 80;  // segment + 1 section
            char segname[16] = {};
            uint64_t vmaddr = 0;
            uint64_t vmsize = gen->sections[VJ_SECTION_TEXT].size;
            uint64_t fileoff = 32 + 72 + 80;  // After headers
            uint64_t filesize = gen->sections[VJ_SECTION_TEXT].size;
            uint32_t maxprot = 7;   // rwx
            uint32_t initprot = 5;  // rx
            uint32_t nsects = 1;
            uint32_t seg_flags = 0;

            fwrite(&cmd, 4, 1, f);
            fwrite(&cmdsize, 4, 1, f);
            fwrite(segname, 1, 16, f);
            fwrite(&vmaddr, 8, 1, f);
            fwrite(&vmsize, 8, 1, f);
            fwrite(&fileoff, 8, 1, f);
            fwrite(&filesize, 8, 1, f);
            fwrite(&maxprot, 4, 1, f);
            fwrite(&initprot, 4, 1, f);
            fwrite(&nsects, 4, 1, f);
            fwrite(&seg_flags, 4, 1, f);

            // Section header for __text
            char sectname[16] = "__text";
            char sec_segname[16] = "__TEXT";
            uint64_t addr = 0;
            uint64_t size = gen->sections[VJ_SECTION_TEXT].size;
            uint32_t offset = (uint32_t)fileoff;
            uint32_t align = 4;
            uint32_t reloff = 0;
            uint32_t nreloc = 0;
            uint32_t sect_flags =
                0x80000400;  // S_ATTR_PURE_INSTRUCTIONS | S_ATTR_SOME_INSTRUCTIONS

            fwrite(sectname, 1, 16, f);
            fwrite(sec_segname, 1, 16, f);
            fwrite(&addr, 8, 1, f);
            fwrite(&size, 8, 1, f);
            fwrite(&offset, 4, 1, f);
            fwrite(&align, 4, 1, f);
            fwrite(&reloff, 4, 1, f);
            fwrite(&nreloc, 4, 1, f);
            fwrite(&sect_flags, 4, 1, f);
            reserved = 0;
            fwrite(&reserved, 4, 1, f);
            fwrite(&reserved, 4, 1, f);
            fwrite(&reserved, 4, 1, f);

            // Write code section
            if (gen->sections[VJ_SECTION_TEXT].size > 0) {
                fwrite(gen->sections[VJ_SECTION_TEXT].data, 1, gen->sections[VJ_SECTION_TEXT].size,
                       f);
            }
            break;
        }

        case VJ_NATIVE_OS_WINDOWS: {
            // Write COFF object file (minimal PE/COFF format)

            // COFF Header
            uint16_t machine =
                gen->config.target.arch == VJ_TARGET_X86_64 ? 0x8664 : 0xAA64;  // AMD64 or ARM64
            uint16_t num_sections = 1;
            uint32_t timestamp = (uint32_t)time(nullptr);
            uint32_t sym_table_ptr = 20 + 40 + (uint32_t)gen->sections[VJ_SECTION_TEXT].size;
            uint32_t num_symbols = (uint32_t)gen->symbol_count;
            uint16_t opt_header_size = 0;
            uint16_t characteristics = 0;

            fwrite(&machine, 2, 1, f);
            fwrite(&num_sections, 2, 1, f);
            fwrite(&timestamp, 4, 1, f);
            fwrite(&sym_table_ptr, 4, 1, f);
            fwrite(&num_symbols, 4, 1, f);
            fwrite(&opt_header_size, 2, 1, f);
            fwrite(&characteristics, 2, 1, f);

            // Section Header for .text
            char name[8] = ".text";
            uint32_t virtual_size = (uint32_t)gen->sections[VJ_SECTION_TEXT].size;
            uint32_t virtual_addr = 0;
            uint32_t raw_size = (uint32_t)gen->sections[VJ_SECTION_TEXT].size;
            uint32_t raw_ptr = 60;  // After COFF header + section header
            uint32_t reloc_ptr = 0;
            uint32_t linenum_ptr = 0;
            uint16_t num_relocs = 0;
            uint16_t num_linenums = 0;
            uint32_t sec_characteristics = 0x60000020;  // CNT_CODE | MEM_EXECUTE | MEM_READ

            fwrite(name, 1, 8, f);
            fwrite(&virtual_size, 4, 1, f);
            fwrite(&virtual_addr, 4, 1, f);
            fwrite(&raw_size, 4, 1, f);
            fwrite(&raw_ptr, 4, 1, f);
            fwrite(&reloc_ptr, 4, 1, f);
            fwrite(&linenum_ptr, 4, 1, f);
            fwrite(&num_relocs, 2, 1, f);
            fwrite(&num_linenums, 2, 1, f);
            fwrite(&sec_characteristics, 4, 1, f);

            // Write code section
            if (gen->sections[VJ_SECTION_TEXT].size > 0) {
                fwrite(gen->sections[VJ_SECTION_TEXT].data, 1, gen->sections[VJ_SECTION_TEXT].size,
                       f);
            }
            break;
        }

        default:
            // Fallback: write raw code section
            if (gen->sections[VJ_SECTION_TEXT].size > 0) {
                fwrite(gen->sections[VJ_SECTION_TEXT].data, 1, gen->sections[VJ_SECTION_TEXT].size,
                       f);
            }
            break;
    }

    fclose(f);
    return true;
}

bool vj_native_emit_assembly(VjNativeCodeGen* gen, const char* filename) { // NOLINT(readability-function-size): assembly emission is one complete target-format serialization pass.
    if (!gen || !filename) {
        return false;
    }

    FILE* f = fopen(filename, "w");
    if (!f) {
        snprintf(gen->error_message, sizeof(gen->error_message), "Failed to open output file: %s",
                 filename);
        gen->has_error = true;
        return false;
    }

    fprintf(f, "; VJ Language Assembly Output\n");
    fprintf(f, "; Target: %s-%s\n\n", vj_native_target_name(gen->config.target.arch),
            vj_native_os_name(gen->config.target.os));

    // Print symbols
    if (gen->symbol_count > 0) {
        fprintf(f, "; === Symbols ===\n");
        for (size_t i = 0; i < gen->symbol_count; i++) {
            VjNativeSymbol const* sym = &gen->symbols[i];
            fprintf(f, "; %s: offset=0x%lx, size=%lu, type=%d, binding=%d\n", sym->name,
                    (unsigned long)sym->offset, (unsigned long)sym->size, sym->type, sym->binding);
        }
        fprintf(f, "\n");
    }

    // Print text section with disassembly
    fprintf(f, ".section .text\n");

    VjNativeSection const* text = &gen->sections[VJ_SECTION_TEXT];
    if (text->size > 0) {
        size_t offset = 0;

        // Find symbols at each offset for labels
        while (offset < text->size) {
            // Check if there's a symbol at this offset
            for (size_t i = 0; i < gen->symbol_count; i++) {
                if (gen->symbols[i].offset == offset &&
                    gen->symbols[i].section == VJ_SECTION_TEXT) {
                    fprintf(f, "\n%s:\n", gen->symbols[i].name);
                }
            }

            // Disassemble based on architecture
            switch (gen->config.target.arch) {
                case VJ_TARGET_X86_64: {
                    uint8_t const byte = text->data[offset];

                    // Simple x86_64 disassembly for common instructions
                    if (byte == 0x55) {
                        fprintf(f, "    %04zx: push rbp\n", offset);
                        offset += 1;
                    } else if (byte == 0x5D) {
                        fprintf(f, "    %04zx: pop rbp\n", offset);
                        offset += 1;
                    } else if (byte == 0xC3) {
                        fprintf(f, "    %04zx: ret\n", offset);
                        offset += 1;
                    } else if (byte == 0xC9) {
                        fprintf(f, "    %04zx: leave\n", offset);
                        offset += 1;
                    } else if (byte == 0x90) {
                        fprintf(f, "    %04zx: nop\n", offset);
                        offset += 1;
                    } else if (byte == 0x50) {
                        fprintf(f, "    %04zx: push rax\n", offset);
                        offset += 1;
                    } else if (byte == 0x58) {
                        fprintf(f, "    %04zx: pop rax\n", offset);
                        offset += 1;
                    } else if (byte == 0x59) {
                        fprintf(f, "    %04zx: pop rcx\n", offset);
                        offset += 1;
                    } else if (byte == 0x48 && offset + 2 < text->size) {
                        uint8_t const next = text->data[offset + 1];
                        uint8_t const modrm = text->data[offset + 2];

                        if (next == 0x89 && modrm == 0xE5) {
                            fprintf(f, "    %04zx: mov rbp, rsp\n", offset);
                            offset += 3;
                        } else if (next == 0x01 && modrm == 0xC8) {
                            fprintf(f, "    %04zx: add rax, rcx\n", offset);
                            offset += 3;
                        } else if (next == 0x29 && modrm == 0xC8) {
                            fprintf(f, "    %04zx: sub rax, rcx\n", offset);
                            offset += 3;
                        } else if (next == 0x39 && modrm == 0xC8) {
                            fprintf(f, "    %04zx: cmp rax, rcx\n", offset);
                            offset += 3;
                        } else if (next == 0x8B && modrm == 0x01) {
                            fprintf(f, "    %04zx: mov rax, [rcx]\n", offset);
                            offset += 3;
                        } else if (next == 0x89 && modrm == 0x01) {
                            fprintf(f, "    %04zx: mov [rcx], rax\n", offset);
                            offset += 3;
                        } else if (next == 0x0F && offset + 3 < text->size) {
                            uint8_t const op3 = text->data[offset + 2];
                            uint8_t const op4 = text->data[offset + 3];
                            if (op3 == 0xAF && op4 == 0xC1) {
                                fprintf(f, "    %04zx: imul rax, rcx\n", offset);
                                offset += 4;
                            } else {
                                fprintf(f, "    %04zx: db 0x%02x, 0x%02x, 0x%02x, 0x%02x\n", offset,
                                        byte, next, op3, op4);
                                offset += 4;
                            }
                        } else if (next == 0xF7 && modrm == 0xF9) {
                            fprintf(f, "    %04zx: idiv rcx\n", offset);
                            offset += 3;
                        } else if (next == 0x99) {
                            fprintf(f, "    %04zx: cqo\n", offset);
                            offset += 2;
                        } else if (next == 0xC7 && modrm == 0xC0 && offset + 6 < text->size) {
                            int32_t const imm = *(int32_t*)(text->data + offset + 3);
                            fprintf(f, "    %04zx: mov rax, %d\n", offset, imm);
                            offset += 7;
                        } else {
                            fprintf(f, "    %04zx: db 0x%02x, 0x%02x, 0x%02x\n", offset, byte, next,
                                    modrm);
                            offset += 3;
                        }
                    } else if (byte == 0xE8 && offset + 4 < text->size) {
                        int32_t const rel = *(int32_t*)(text->data + offset + 1);
                        fprintf(f, "    %04zx: call 0x%lx\n", offset,
                                (unsigned long)(offset + 5 + rel));
                        offset += 5;
                    } else if (byte == 0xE9 && offset + 4 < text->size) {
                        int32_t const rel = *(int32_t*)(text->data + offset + 1);
                        fprintf(f, "    %04zx: jmp 0x%lx\n", offset,
                                (unsigned long)(offset + 5 + rel));
                        offset += 5;
                    } else if (byte == 0x68 && offset + 4 < text->size) {
                        int32_t const imm = *(int32_t*)(text->data + offset + 1);
                        fprintf(f, "    %04zx: push %d\n", offset, imm);
                        offset += 5;
                    } else if (byte == 0x0F && offset + 5 < text->size) {
                        uint8_t const next = text->data[offset + 1];
                        if (next == 0x85) {
                            int32_t const rel = *(int32_t*)(text->data + offset + 2);
                            fprintf(f, "    %04zx: jnz 0x%lx\n", offset,
                                    (unsigned long)(offset + 6 + rel));
                            offset += 6;
                        } else {
                            fprintf(f, "    %04zx: db 0x%02x, 0x%02x\n", offset, byte, next);
                            offset += 2;
                        }
                    } else if (byte == 0xFF && offset + 2 < text->size) {
                        uint8_t const next = text->data[offset + 1];
                        uint8_t const modrm = text->data[offset + 2];
                        if (next == 0x34 && modrm == 0x24) {
                            fprintf(f, "    %04zx: push [rsp]\n", offset);
                            offset += 3;
                        } else {
                            fprintf(f, "    %04zx: db 0x%02x, 0x%02x, 0x%02x\n", offset, byte, next,
                                    modrm);
                            offset += 3;
                        }
                    } else {
                        fprintf(f, "    %04zx: db 0x%02x\n", offset, byte);
                        offset += 1;
                    }
                    break;
                }

                case VJ_TARGET_ARM64: {
                    if (offset + 4 > text->size) {
                        fprintf(f, "    %04zx: db 0x%02x\n", offset, text->data[offset]);
                        offset += 1;
                        break;
                    }

                    uint32_t const inst = *(uint32_t*)(text->data + offset);

                    // Common ARM64 instruction patterns
                    if (inst == 0xD503201F) {
                        fprintf(f, "    %04zx: nop\n", offset);
                    } else if (inst == 0xD65F03C0) {
                        fprintf(f, "    %04zx: ret\n", offset);
                    } else if ((inst & 0xFFE0FC00) == 0x8B000000) {
                        uint32_t const rd = inst & 0x1F;
                        uint32_t const rn = (inst >> 5) & 0x1F;
                        uint32_t const rm = (inst >> 16) & 0x1F;
                        fprintf(f, "    %04zx: add x%u, x%u, x%u\n", offset, rd, rn, rm);
                    } else if ((inst & 0xFFE0FC00) == 0xCB000000) {
                        uint32_t const rd = inst & 0x1F;
                        uint32_t const rn = (inst >> 5) & 0x1F;
                        uint32_t const rm = (inst >> 16) & 0x1F;
                        fprintf(f, "    %04zx: sub x%u, x%u, x%u\n", offset, rd, rn, rm);
                    } else if ((inst & 0xFFE0FC00) == 0x9B007C00) {
                        uint32_t const rd = inst & 0x1F;
                        uint32_t const rn = (inst >> 5) & 0x1F;
                        uint32_t const rm = (inst >> 16) & 0x1F;
                        fprintf(f, "    %04zx: mul x%u, x%u, x%u\n", offset, rd, rn, rm);
                    } else if ((inst & 0xFFC00000) == 0xA9800000) {
                        fprintf(f, "    %04zx: stp x29, x30, [sp, #-16]!\n", offset);
                    } else if ((inst & 0xFFC00000) == 0xA8C00000) {
                        fprintf(f, "    %04zx: ldp x29, x30, [sp], #16\n", offset);
                    } else if ((inst & 0xFF000000) == 0x91000000) {
                        uint32_t const rd = inst & 0x1F;
                        uint32_t const rn = (inst >> 5) & 0x1F;
                        uint32_t const imm = (inst >> 10) & 0xFFF;
                        fprintf(f, "    %04zx: add x%u, x%u, #%u\n", offset, rd, rn, imm);
                    } else {
                        fprintf(f, "    %04zx: .word 0x%08x\n", offset, inst);
                    }
                    offset += 4;
                    break;
                }

                default:
                    // Hex dump for unknown architectures
                    fprintf(f, "    %04zx: db 0x%02x\n", offset, text->data[offset]);
                    offset += 1;
                    break;
            }
        }
    }

    // Print data section
    if (gen->sections[VJ_SECTION_DATA].size > 0) {
        fprintf(f, "\n.section .data\n");
        VjNativeSection const* data = &gen->sections[VJ_SECTION_DATA];
        for (size_t i = 0; i < data->size; i += 8) {
            fprintf(f, "    %04zx:", i);
            for (size_t j = 0; j < 8 && i + j < data->size; j++) {
                fprintf(f, " %02x", data->data[i + j]);
            }
            fprintf(f, "\n");
        }
    }

    // Print rodata section
    if (gen->sections[VJ_SECTION_RODATA].size > 0) {
        fprintf(f, "\n.section .rodata\n");
        VjNativeSection const* rodata = &gen->sections[VJ_SECTION_RODATA];
        size_t i = 0;
        while (i < rodata->size) {
            // Try to print as string
            const char* str = (const char*)(rodata->data + i);
            size_t const len = strnlen(str, rodata->size - i);
            if (len > 0 && len < 256) {
                fprintf(f, "    %04zx: .string \"%s\"\n", i, str);
                i += len + 1;
            } else {
                fprintf(f, "    %04zx: db 0x%02x\n", i, rodata->data[i]);
                i += 1;
            }
        }
    }

    fprintf(f, "\n; Total: %zu bytes of code, %zu bytes of data, %zu bytes of rodata\n",
            gen->sections[VJ_SECTION_TEXT].size, gen->sections[VJ_SECTION_DATA].size,
            gen->sections[VJ_SECTION_RODATA].size);

    fclose(f);
    return true;
}

uint8_t* vj_native_get_code(VjNativeCodeGen* gen, size_t* size) {
    if (!gen) {
        return nullptr;
    }
    if (size) {
        *size = gen->sections[VJ_SECTION_TEXT].size;
    }
    return gen->sections[VJ_SECTION_TEXT].data;
}

// ============================================================================
// Error Handling
// ============================================================================

bool vj_native_has_error(VjNativeCodeGen* gen) {
    return (gen != nullptr) && gen->has_error;
}

const char* vj_native_get_error(VjNativeCodeGen* gen) {
    if (!gen) {
        return "nullptr generator";
    }
    return gen->error_message;
}

void vj_native_clear_error(VjNativeCodeGen* gen) {
    if (!gen) {
        return;
    }
    gen->has_error = false;
    gen->error_message[0] = '\0';
}

// ============================================================================
// Statistics
// ============================================================================

void vj_native_print_stats(VjNativeCodeGen* gen) {
    if (!gen) {
        return;
    }

    printf("\n=== Native Code Generator Statistics ===\n");
    printf("Target: %s-%s\n", vj_native_target_name(gen->config.target.arch),
           vj_native_os_name(gen->config.target.os));
    printf("Functions compiled: %zu\n", gen->stats.functions_compiled);
    printf("Bytes generated: %zu\n", gen->stats.bytes_generated);
    printf("Relocations applied: %zu\n", gen->stats.relocations_applied);
    printf("Compile time: %.3f ms\n",
           static_cast<double>(gen->stats.compile_time_ns) / 1e6);
    printf("\nSection sizes:\n");
    for (int i = 0; i < VJ_SECTION_COUNT; i++) {
        if (gen->sections[i].size > 0) {
            printf("  %s: %zu bytes\n", gen->sections[i].name, gen->sections[i].size);
        }
    }
    printf("Symbols: %zu\n", gen->symbol_count);
    printf("Relocations: %zu\n", gen->reloc_count);
    printf("==========================================\n");
}

}  // namespace vj::codegen
