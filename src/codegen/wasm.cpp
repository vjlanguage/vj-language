/**
 * VJ Language WebAssembly Backend Implementation
 *
 * This file implements WebAssembly code generation from VJ IR.
 */

#include <algorithm>
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/wasm.hpp"

#include "vj/wasm_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cstdarg>


// WASM magic number and version
#define WASM_MAGIC 0x6D736100  // "\0asm"
#define WASM_VERSION 0x01
#define wasm_config_default wasm_config_default_impl
#define wasm_code_buffer_create wasm_code_buffer_create_impl
#define wasm_code_buffer_destroy wasm_code_buffer_destroy_impl
#define wasm_code_buffer_clear wasm_code_buffer_clear_impl
#define wasm_code_buffer_emit_byte wasm_code_buffer_emit_byte_impl
#define wasm_code_buffer_emit_bytes wasm_code_buffer_emit_bytes_impl
#define wasm_code_buffer_emit_leb128_u wasm_code_buffer_emit_leb128_u_impl
#define wasm_code_buffer_emit_leb128_s wasm_code_buffer_emit_leb128_s_impl
#define wasm_code_buffer_emit_f32 wasm_code_buffer_emit_f32_impl
#define wasm_code_buffer_emit_f64 wasm_code_buffer_emit_f64_impl
#define wasm_code_buffer_emit_string wasm_code_buffer_emit_string_impl
#define wasm_leb128_size_u wasm_leb128_size_u_impl
#define wasm_leb128_size_s wasm_leb128_size_s_impl
#define wasm_type_name wasm_type_name_impl
#define wasm_opcode_name wasm_opcode_name_impl
#define wasm_module_create wasm_module_create_impl
#define wasm_module_destroy wasm_module_destroy_impl
#define wasm_module_add_type wasm_module_add_type_impl
#define wasm_module_add_import_func wasm_module_add_import_func_impl
#define wasm_module_add_function wasm_module_add_function_impl
#define wasm_module_add_export wasm_module_add_export_impl
#define wasm_module_add_memory wasm_module_add_memory_impl
#define wasm_module_add_global wasm_module_add_global_impl
#define wasm_module_add_data wasm_module_add_data_impl
#define wasm_module_set_start wasm_module_set_start_impl
#define wasm_backend_create wasm_backend_create_impl
#define wasm_backend_destroy wasm_backend_destroy_impl
#define wasm_backend_compile wasm_backend_compile_impl
#define wasm_backend_get_module wasm_backend_get_module_impl
#define wasm_backend_get_error wasm_backend_get_error_impl
#define wasm_type_from_ir wasm_type_from_ir_impl
#define wasm_translate_function wasm_translate_function_impl
#define wasm_translate_block wasm_translate_block_impl
#define wasm_translate_instruction wasm_translate_instruction_impl
#define wasm_emit_binary wasm_emit_binary_impl
#define wasm_emit_binary_file wasm_emit_binary_file_impl
#define wasm_emit_section wasm_emit_section_impl
#define wasm_emit_text wasm_emit_text_impl
#define wasm_emit_text_file wasm_emit_text_file_impl
#define wasm_add_wasi_imports wasm_add_wasi_imports_impl

namespace vj::codegen {


// ============================================================================
// Default Configuration
// ============================================================================

WasmConfig wasm_config_default(void) {
    return (WasmConfig){.initial_memory_pages = 256,  // 16MB
                        .max_memory_pages = 0,        // No limit
                        .shared_memory = false,
                        .initial_table_size = 128,
                        .emit_wat = false,
                        .emit_binary = true,
                        .emit_sourcemap = false,
                        .emit_names = true,
                        .enable_wasi = true,
                        .enable_wasi_stdio = true,
                        .enable_wasi_args = true,
                        .enable_wasi_environ = false,
                        .enable_wasi_clock = true,
                        .enable_wasi_random = true,
                        .optimize_size = false,
                        .inline_threshold = false,
                        .debug_info = false,
                        .source_file = nullptr};
}

// ============================================================================
// Code Buffer Implementation
// ============================================================================

WasmCodeBuffer* wasm_code_buffer_create(size_t initial_capacity) {
    WasmCodeBuffer* buf = static_cast<WasmCodeBuffer*>(vj_heap_calloc(1, sizeof(WasmCodeBuffer)));
    if (!buf) {
        return nullptr;
    }

    initial_capacity = std::max<size_t>(initial_capacity, 64);

    buf->data = static_cast<uint8_t*>(vj_heap_alloc(initial_capacity));
    if (!buf->data) {
        vj_heap_free(buf);
        return nullptr;
    }

    buf->capacity = initial_capacity;
    buf->size = 0;
    return buf;
}

void wasm_code_buffer_destroy(WasmCodeBuffer* buf) {
    if (!buf) {
        return;
    }
    vj_heap_free(buf->data);
    vj_heap_free(buf);
}

void wasm_code_buffer_clear(WasmCodeBuffer* buf) {
    if (buf) {
        buf->size = 0;
    }
}

static bool wasm_code_buffer_grow(WasmCodeBuffer* buf, size_t needed) {
    if (buf->size + needed <= buf->capacity) {
        return true;
    }

    size_t new_capacity = buf->capacity * 2;
    while (new_capacity < buf->size + needed) {
        new_capacity *= 2;
    }

    uint8_t* new_data = static_cast<uint8_t*>(vj_heap_realloc(buf->data, new_capacity));
    if (!new_data) {
        return false;
    }

    buf->data = new_data;
    buf->capacity = new_capacity;
    return true;
}

bool wasm_code_buffer_emit_byte(WasmCodeBuffer* buf, uint8_t byte) {
    if (!wasm_code_buffer_grow(buf, 1)) {
        return false;
    }
    buf->data[buf->size++] = byte;
    return true;
}

bool wasm_code_buffer_emit_bytes(WasmCodeBuffer* buf, const uint8_t* data, size_t len) {
    if (!wasm_code_buffer_grow(buf, len)) {
        return false;
    }
    memcpy(buf->data + buf->size, data, len);
    buf->size += len;
    return true;
}

bool wasm_code_buffer_emit_leb128_u(WasmCodeBuffer* buf, uint64_t value) {
    do {
        uint8_t byte = value & 0x7F;
        value >>= 7;
        if (value != 0) {
            byte |= 0x80;
        }
        if (!wasm_code_buffer_emit_byte(buf, byte)) {
            return false;
        }
    } while (value != 0);
    return true;
}

bool wasm_code_buffer_emit_leb128_s(WasmCodeBuffer* buf, int64_t value) {
    bool more = true;
    while (more) {
        uint8_t byte = value & 0x7F;
        value >>= 7;

        // Check if more bytes needed
        if ((value == 0 && !(byte & 0x40)) || (value == -1 && (byte & 0x40))) {
            more = false;
        } else {
            byte |= 0x80;
        }

        if (!wasm_code_buffer_emit_byte(buf, byte)) {
            return false;
        }
    }
    return true;
}

bool wasm_code_buffer_emit_f32(WasmCodeBuffer* buf, float value) {
    union {
        float f;
        uint32_t i;
    } const u = {.f = value};
    uint8_t bytes[4] = {(uint8_t)(u.i & 0xFF), (uint8_t)((u.i >> 8) & 0xFF),
                        (uint8_t)((u.i >> 16) & 0xFF), (uint8_t)((u.i >> 24) & 0xFF)};
    return wasm_code_buffer_emit_bytes(buf, bytes, 4);
}

bool wasm_code_buffer_emit_f64(WasmCodeBuffer* buf, double value) {
    union {
        double f;
        uint64_t i;
    } const u = {.f = value};
    uint8_t bytes[8];
    for (int i = 0; i < 8; i++) {
        bytes[i] = (uint8_t)((u.i >> (i * 8)) & 0xFF);
    }
    return wasm_code_buffer_emit_bytes(buf, bytes, 8);
}

bool wasm_code_buffer_emit_string(WasmCodeBuffer* buf, const char* str) {
    size_t const len = strlen(str);
    if (!wasm_code_buffer_emit_leb128_u(buf, len)) {
        return false;
    }
    return wasm_code_buffer_emit_bytes(buf, (const uint8_t*)str, len);
}

// ============================================================================
// Utility Functions
// ============================================================================

size_t wasm_leb128_size_u(uint64_t value) {
    size_t size = 0;
    do {
        size++;
        value >>= 7;
    } while (value != 0);
    return size;
}

size_t wasm_leb128_size_s(int64_t value) {
    size_t size = 0;
    bool more = true;
    while (more) {
        uint8_t const byte = value & 0x7F;
        value >>= 7;
        if ((value == 0 && !(byte & 0x40)) || (value == -1 && (byte & 0x40))) {
            more = false;
        }
        size++;
    }
    return size;
}

const char* wasm_type_name(WasmValueType type) {
    switch (type) {
        case WASM_TYPE_I32:
            return "i32";
        case WASM_TYPE_I64:
            return "i64";
        case WASM_TYPE_F32:
            return "f32";
        case WASM_TYPE_F64:
            return "f64";
        case WASM_TYPE_V128:
            return "v128";
        case WASM_TYPE_FUNCREF:
            return "funcref";
        case WASM_TYPE_EXTERNREF:
            return "externref";
        case WASM_TYPE_VOID:
            return "void";
        default:
            return "unknown";
    }
}

const char* wasm_opcode_name(WasmOpcode opcode) {
    switch (opcode) {
        case WASM_OP_UNREACHABLE:
            return "unreachable";
        case WASM_OP_NOP:
            return "nop";
        case WASM_OP_BLOCK:
            return "block";
        case WASM_OP_LOOP:
            return "loop";
        case WASM_OP_IF:
            return "if";
        case WASM_OP_ELSE:
            return "else";
        case WASM_OP_END:
            return "end";
        case WASM_OP_BR:
            return "br";
        case WASM_OP_BR_IF:
            return "br_if";
        case WASM_OP_RETURN:
            return "return";
        case WASM_OP_CALL:
            return "call";
        case WASM_OP_LOCAL_GET:
            return "local.get";
        case WASM_OP_LOCAL_SET:
            return "local.set";
        case WASM_OP_GLOBAL_GET:
            return "global.get";
        case WASM_OP_GLOBAL_SET:
            return "global.set";
        case WASM_OP_I32_LOAD:
            return "i32.load";
        case WASM_OP_I64_LOAD:
            return "i64.load";
        case WASM_OP_I32_STORE:
            return "i32.store";
        case WASM_OP_I64_STORE:
            return "i64.store";
        case WASM_OP_I32_CONST:
            return "i32.const";
        case WASM_OP_I64_CONST:
            return "i64.const";
        case WASM_OP_I32_ADD:
            return "i32.add";
        case WASM_OP_I32_SUB:
            return "i32.sub";
        case WASM_OP_I32_MUL:
            return "i32.mul";
        case WASM_OP_I64_ADD:
            return "i64.add";
        case WASM_OP_I64_SUB:
            return "i64.sub";
        case WASM_OP_I64_MUL:
            return "i64.mul";
        default:
            return "unknown";
    }
}

// ============================================================================
// WASM Module Creation
// ============================================================================

WasmModule* wasm_module_create(void) {
    WasmModule* module = static_cast<WasmModule*>(vj_heap_calloc(1, sizeof(WasmModule)));
    if (!module) {
        return nullptr;
    }

    module->type_capacity = 16;
    module->types = static_cast<WasmType*>(vj_heap_calloc(module->type_capacity, sizeof(WasmType)));
    if (!module->types) {
        vj_heap_free(module);
        return nullptr;
    }

    return module;
}

void wasm_module_destroy(WasmModule* module) {
    if (!module) {
        return;
    }

    // Free types
    for (uint32_t i = 0; i < module->type_count; i++) {
        vj_heap_free(module->types[i].params);
        vj_heap_free(module->types[i].results);
    }
    vj_heap_free(module->types);

    // Free imports
    WasmImport* imp = module->imports;
    while (imp) {
        WasmImport* next = imp->next;
        vj_heap_free(imp->module_name);
        vj_heap_free(imp->field_name);
        vj_heap_free(imp);
        imp = next;
    }

    // Free functions
    WasmFunction* func = module->functions;
    while (func) {
        WasmFunction* next = func->next;
        vj_heap_free(func->name);
        vj_heap_free(func->locals);
        vj_heap_free(func->code);
        vj_heap_free(func);
        func = next;
    }

    // Free exports
    WasmExport* exp = module->exports;
    while (exp) {
        WasmExport* next = exp->next;
        vj_heap_free(exp->name);
        vj_heap_free(exp);
        exp = next;
    }

    // Free globals
    WasmGlobal* glob = module->globals;
    while (glob) {
        WasmGlobal* next = glob->next;
        vj_heap_free(glob->init_expr);
        vj_heap_free(glob);
        glob = next;
    }

    // Free elements
    WasmElement* elem = module->elements;
    while (elem) {
        WasmElement* next = elem->next;
        vj_heap_free(elem->offset_expr);
        vj_heap_free(elem->func_indices);
        vj_heap_free(elem);
        elem = next;
    }

    // Free data segments
    WasmData* data = module->data_segments;
    while (data) {
        WasmData* next = data->next;
        vj_heap_free(data->offset_expr);
        vj_heap_free(data->data);
        vj_heap_free(data);
        data = next;
    }

    // Free memories and tables
    vj_heap_free(module->memories);
    vj_heap_free(module->tables);

    // Free custom sections
    for (uint32_t i = 0; i < module->custom_count; i++) {
        vj_heap_free(module->custom_sections[i].name);
        vj_heap_free(module->custom_sections[i].data);
    }
    vj_heap_free(module->custom_sections);

    vj_heap_free(module);
}

uint32_t wasm_module_add_type(WasmModule* module, const WasmValueType* params, uint32_t param_count,
                              const WasmValueType* results, uint32_t result_count) {
    if (!module) {
        return UINT32_MAX;
    }

    // Check for existing matching type
    for (uint32_t i = 0; i < module->type_count; i++) {
        WasmType const* t = &module->types[i];
        if (t->param_count == param_count && t->result_count == result_count) {
            bool match = true;
            for (uint32_t j = 0; j < param_count && match; j++) {
                if (t->params[j] != params[j]) {
                    match = false;
                }
            }
            for (uint32_t j = 0; j < result_count && match; j++) {
                if (t->results[j] != results[j]) {
                    match = false;
                }
            }
            if (match) {
                return i;
            }
        }
    }

    // Grow types array if needed
    if (module->type_count >= module->type_capacity) {
        uint32_t const new_capacity = module->type_capacity == 0 ? 8 : module->type_capacity * 2;
        WasmType* new_types =
            static_cast<WasmType*>(vj_heap_realloc(module->types, new_capacity * sizeof(WasmType)));
        if (!new_types) {
            return UINT32_MAX;
        }
        module->types = new_types;
        module->type_capacity = new_capacity;
    }

    // Add new type
    WasmType* type = &module->types[module->type_count];
    type->type_index = module->type_count;
    type->param_count = param_count;
    type->result_count = result_count;

    type->params = nullptr;
    if (param_count > 0) {
        type->params = static_cast<WasmValueType*>(vj_heap_alloc(param_count * sizeof(WasmValueType)));
        if (!type->params) {
            return UINT32_MAX;
        }
        memcpy(type->params, params, param_count * sizeof(WasmValueType));
    }

    type->results = nullptr;
    if (result_count > 0) {
        type->results = static_cast<WasmValueType*>(vj_heap_alloc(result_count * sizeof(WasmValueType)));
        if (!type->results) {
            vj_heap_free(type->params);
            return UINT32_MAX;
        }
        memcpy(type->results, results, result_count * sizeof(WasmValueType));
    }

    return module->type_count++;
}

uint32_t wasm_module_add_import_func(WasmModule* module, const char* module_name,
                                     const char* field_name, uint32_t type_index) {
    if (!module) {
        return UINT32_MAX;
    }

    WasmImport* imp = static_cast<WasmImport*>(vj_heap_calloc(1, sizeof(WasmImport)));
    if (!imp) {
        return UINT32_MAX;
    }

    imp->module_name = vj_heap_strdup(module_name);
    imp->field_name = vj_heap_strdup(field_name);
    imp->kind = WASM_EXTERNAL_FUNC;
    imp->desc.type_index = type_index;

    // Add to front of list
    imp->next = module->imports;
    module->imports = imp;

    return module->import_func_count++;
}

WasmFunction* wasm_module_add_function(WasmModule* module, const char* name, uint32_t type_index) {
    if (!module) {
        return nullptr;
    }

    WasmFunction* func = static_cast<WasmFunction*>(vj_heap_calloc(1, sizeof(WasmFunction)));
    if (!func) {
        return nullptr;
    }

    func->name = name ? vj_heap_strdup(name) : nullptr;
    func->type_index = type_index;
    func->func_index = module->import_func_count + module->func_count;

    // Add to end of list
    if (!module->functions) {
        module->functions = func;
    } else {
        WasmFunction* last = module->functions;
        while (last->next) {
            last = last->next;
        }
        last->next = func;
    }

    module->func_count++;
    return func;
}

bool wasm_module_add_export(WasmModule* module, const char* name, WasmExternalKind kind,
                            uint32_t index) {
    if (!module || !name) {
        return false;
    }

    WasmExport* exp = static_cast<WasmExport*>(vj_heap_calloc(1, sizeof(WasmExport)));
    if (!exp) {
        return false;
    }

    exp->name = vj_heap_strdup(name);
    exp->kind = kind;
    exp->index = index;

    // Add to end of list
    if (!module->exports) {
        module->exports = exp;
    } else {
        WasmExport* last = module->exports;
        while (last->next) {
            last = last->next;
        }
        last->next = exp;
    }

    module->export_count++;
    return true;
}

bool wasm_module_add_memory(WasmModule* module, uint32_t initial_pages, uint32_t max_pages,
                            bool has_max) {
    if (!module) {
        return false;
    }

    WasmMemory* mem = static_cast<WasmMemory*>(
        vj_heap_realloc(module->memories, (module->memory_count + 1) * sizeof(WasmMemory)));
    if (!mem) {
        return false;
    }

    module->memories = mem;
    mem = &module->memories[module->memory_count];

    mem->initial_pages = initial_pages;
    mem->max_pages = max_pages;
    mem->has_max = has_max;
    mem->shared = false;

    module->memory_count++;
    return true;
}

uint32_t wasm_module_add_global(WasmModule* module, WasmValueType type, bool is_mutable,
                                int64_t init_value) {
    if (!module) {
        return UINT32_MAX;
    }

    WasmGlobal* glob = static_cast<WasmGlobal*>(vj_heap_calloc(1, sizeof(WasmGlobal)));
    if (!glob) {
        return UINT32_MAX;
    }

    glob->type = type;
    glob->mutable_ = is_mutable;

    // Create init expression
    WasmCodeBuffer* init = wasm_code_buffer_create(16);
    if (!init) {
        vj_heap_free(glob);
        return UINT32_MAX;
    }

    switch (type) {
        case WASM_TYPE_I32:
            wasm_code_buffer_emit_byte(init, WASM_OP_I32_CONST);
            wasm_code_buffer_emit_leb128_s(init, (int32_t)init_value);
            break;
        case WASM_TYPE_I64:
            wasm_code_buffer_emit_byte(init, WASM_OP_I64_CONST);
            wasm_code_buffer_emit_leb128_s(init, init_value);
            break;
        case WASM_TYPE_F32:
            wasm_code_buffer_emit_byte(init, WASM_OP_F32_CONST);
            wasm_code_buffer_emit_f32(init, (float)init_value);
            break;
        case WASM_TYPE_F64:
            wasm_code_buffer_emit_byte(init, WASM_OP_F64_CONST);
            wasm_code_buffer_emit_f64(init, (double)init_value);
            break;
        default:
            wasm_code_buffer_destroy(init);
            vj_heap_free(glob);
            return UINT32_MAX;
    }
    wasm_code_buffer_emit_byte(init, WASM_OP_END);

    glob->init_expr = init->data;
    glob->init_expr_size = init->size;
    init->data = nullptr;
    wasm_code_buffer_destroy(init);

    // Add to list
    if (!module->globals) {
        module->globals = glob;
    } else {
        WasmGlobal* last = module->globals;
        while (last->next) {
            last = last->next;
        }
        last->next = glob;
    }

    return module->global_count++;
}

uint32_t wasm_module_add_data(WasmModule* module, const uint8_t* data, size_t size) {
    if (!module || !data || size == 0) {
        return UINT32_MAX;
    }

    WasmData* seg = static_cast<WasmData*>(vj_heap_calloc(1, sizeof(WasmData)));
    if (!seg) {
        return UINT32_MAX;
    }

    seg->memory_index = 0;

    // Create offset expression
    WasmCodeBuffer* offset = wasm_code_buffer_create(16);
    if (!offset) {
        vj_heap_free(seg);
        return UINT32_MAX;
    }
    wasm_code_buffer_emit_byte(offset, WASM_OP_I32_CONST);
    wasm_code_buffer_emit_leb128_s(offset, (int32_t)module->data_offset);
    wasm_code_buffer_emit_byte(offset, WASM_OP_END);

    seg->offset_expr = offset->data;
    seg->offset_expr_size = offset->size;
    offset->data = nullptr;
    wasm_code_buffer_destroy(offset);

    // Copy data
    seg->data = static_cast<uint8_t*>(vj_heap_alloc(size));
    if (!seg->data) {
        vj_heap_free(seg->offset_expr);
        vj_heap_free(seg);
        return UINT32_MAX;
    }
    memcpy(seg->data, data, size);
    seg->data_size = size;

    // Add to list
    if (!module->data_segments) {
        module->data_segments = seg;
    } else {
        WasmData* last = module->data_segments;
        while (last->next) {
            last = last->next;
        }
        last->next = seg;
    }

    uint32_t const result = module->data_offset;
    module->data_offset += size;
    module->data_count++;

    return result;
}

void wasm_module_set_start(WasmModule* module, uint32_t func_index) {
    if (!module) {
        return;
    }
    module->start_func = func_index;
    module->has_start = true;
}

// ============================================================================
// WASM Backend
// ============================================================================

WasmBackend* wasm_backend_create(const WasmConfig* config) {
    WasmBackend* backend = static_cast<WasmBackend*>(vj_heap_calloc(1, sizeof(WasmBackend)));
    if (!backend) {
        return nullptr;
    }

    backend->config = config ? *config : wasm_config_default();
    backend->module = wasm_module_create();

    if (!backend->module) {
        vj_heap_free(backend);
        return nullptr;
    }

    return backend;
}

void wasm_backend_destroy(WasmBackend* backend) {
    if (!backend) {
        return;
    }

    wasm_module_destroy(backend->module);
    vj_heap_free(backend->local_map.ir_values);
    vj_heap_free(backend->local_map.local_indices);
    vj_heap_free(backend->block_stack.blocks);
    vj_heap_free(backend);
}

const char* wasm_backend_get_error(WasmBackend* backend) {
    return backend && backend->has_error ? backend->error_msg : nullptr;
}

WasmModule* wasm_backend_get_module(WasmBackend* backend) {
    return backend ? backend->module : nullptr;
}

// ============================================================================
// IR Type Translation
// ============================================================================

WasmValueType wasm_type_from_ir(const IRType* ir_type) {
    if (!ir_type) {
        return WASM_TYPE_I32;  // Default
    }

    switch (static_cast<IRTypeKind>(vj::IRTypeView{ir_type}.kind())) {
        case IR_TYPE_VOID:
            return WASM_TYPE_VOID;
        case IR_TYPE_I1:
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32:
            return WASM_TYPE_I32;
        case IR_TYPE_I64:
            return WASM_TYPE_I64;
        case IR_TYPE_F32:
            return WASM_TYPE_F32;
        case IR_TYPE_F64:
            return WASM_TYPE_F64;
        case IR_TYPE_PTR:
        case IR_TYPE_ARRAY:
        case IR_TYPE_STRUCT:
        default:
            return WASM_TYPE_I32;  // Pointers are i32 in WASM32
    }
}

// ============================================================================
// IR to WASM Translation
// ============================================================================

// NOLINTNEXTLINE(cert-dcl50-cpp): internal printf-style diagnostic formatter
static void set_error(WasmBackend* backend, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vsnprintf(backend->error_msg, sizeof(backend->error_msg), fmt, args);
    va_end(args);
    backend->has_error = true;
}

static uint32_t get_local_index(WasmBackend* backend, IRValue* value) {
    for (size_t i = 0; i < backend->local_map.count; i++) {
        if (backend->local_map.ir_values[i] == value) {
            return backend->local_map.local_indices[i];
        }
    }
    return UINT32_MAX;
}

static bool add_local_mapping(WasmBackend* backend, IRValue* value, uint32_t index) {
    if (backend->local_map.count >= backend->local_map.capacity) {
        size_t const new_cap =
            backend->local_map.capacity == 0 ? 16 : backend->local_map.capacity * 2;
        IRValue** new_values = static_cast<IRValue**>(
            vj_heap_realloc(backend->local_map.ir_values, new_cap * sizeof(IRValue*)));
        if (!new_values) {
            return false;
        }
        backend->local_map.ir_values = new_values;

        uint32_t* new_indices = static_cast<uint32_t*>(
            vj_heap_realloc(backend->local_map.local_indices, new_cap * sizeof(uint32_t)));
        if (!new_indices) {
            return false;
        }
        backend->local_map.local_indices = new_indices;
        backend->local_map.capacity = new_cap;
    }

    backend->local_map.ir_values[backend->local_map.count] = value;
    backend->local_map.local_indices[backend->local_map.count] = index;
    backend->local_map.count++;
    return true;
}

static void clear_local_map(WasmBackend* backend) {
    backend->local_map.count = 0;
}

bool wasm_translate_instruction(WasmBackend* backend, IRInstruction* inst, WasmCodeBuffer* code) { // NOLINT(readability-function-size): WebAssembly instruction emission is one exhaustive opcode dispatch.
    if (!backend || !inst || !code) {
        return false;
    }

    vj::IRInstructionView const inst_view{inst};
    auto const operands = inst_view.operands();
    switch (static_cast<IROpcode>(inst_view.opcode())) {
        // Arithmetic
        case IR_ADD: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(inst_view.result().type().raw()));
            uint32_t const left_idx = get_local_index(backend, operands[0]);
            uint32_t const right_idx = get_local_index(backend, operands[1]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, left_idx);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, right_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_ADD);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_ADD);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_ADD);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_ADD);
            }
            break;
        }

        case IR_SUB: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(inst_view.result().type().raw()));
            uint32_t const left_idx = get_local_index(backend, operands[0]);
            uint32_t const right_idx = get_local_index(backend, operands[1]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, left_idx);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, right_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_SUB);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_SUB);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_SUB);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_SUB);
            }
            break;
        }

        case IR_MUL: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(inst_view.result().type().raw()));
            uint32_t const left_idx = get_local_index(backend, operands[0]);
            uint32_t const right_idx = get_local_index(backend, operands[1]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, left_idx);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, right_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_MUL);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_MUL);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_MUL);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_MUL);
            }
            break;
        }

        case IR_DIV: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(inst_view.result().type().raw()));
            uint32_t const left_idx = get_local_index(backend, operands[0]);
            uint32_t const right_idx = get_local_index(backend, operands[1]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, left_idx);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, right_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_DIV_S);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_DIV_S);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_DIV);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_DIV);
            }
            break;
        }

        // Comparisons
        case IR_CMP_EQ: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(vj::IRValueView{operands[0]}.type().raw()));
            uint32_t const left_idx = get_local_index(backend, operands[0]);
            uint32_t const right_idx = get_local_index(backend, operands[1]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, left_idx);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, right_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_EQ);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_EQ);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_EQ);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_EQ);
            }
            break;
        }

        case IR_CMP_LT: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(vj::IRValueView{operands[0]}.type().raw()));
            uint32_t const left_idx = get_local_index(backend, operands[0]);
            uint32_t const right_idx = get_local_index(backend, operands[1]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, left_idx);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, right_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_LT_S);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_LT_S);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_LT);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_LT);
            }
            break;
        }

        // Memory operations
        case IR_LOAD: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(inst_view.result().type().raw()));
            uint32_t const addr_idx = get_local_index(backend, operands[0]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, addr_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_LOAD);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_LOAD);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_LOAD);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_LOAD);
            }
            // Emit alignment and offset (both 0)
            wasm_code_buffer_emit_leb128_u(code, 2);  // alignment
            wasm_code_buffer_emit_leb128_u(code, 0);  // offset
            break;
        }

        case IR_STORE: {
            WasmValueType const type = wasm_type_from_ir(const_cast<IRType*>(vj::IRValueView{operands[1]}.type().raw()));
            uint32_t const addr_idx = get_local_index(backend, operands[0]);
            uint32_t const val_idx = get_local_index(backend, operands[1]);

            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, addr_idx);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, val_idx);

            if (type == WASM_TYPE_I32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I32_STORE);
            } else if (type == WASM_TYPE_I64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_I64_STORE);
            } else if (type == WASM_TYPE_F32) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F32_STORE);
            } else if (type == WASM_TYPE_F64) {
                wasm_code_buffer_emit_byte(code, WASM_OP_F64_STORE);
            }
            wasm_code_buffer_emit_leb128_u(code, 2);  // alignment
            wasm_code_buffer_emit_leb128_u(code, 0);  // offset
            break;
        }

        // Control flow
        case IR_RET: {
            if (!operands.empty() && operands[0]) {
                uint32_t const val_idx = get_local_index(backend, operands[0]);
                wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
                wasm_code_buffer_emit_leb128_u(code, val_idx);
            }
            wasm_code_buffer_emit_byte(code, WASM_OP_RETURN);
            break;
        }

        case IR_RET_VOID:
            wasm_code_buffer_emit_byte(code, WASM_OP_RETURN);
            break;

        case IR_CALL: {
            // Push arguments
            for (size_t i = 1; i < operands.size(); i++) {
                uint32_t const arg_idx = get_local_index(backend, operands[i]);
                wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
                wasm_code_buffer_emit_leb128_u(code, arg_idx);
            }
            // Emit call with proper function lookup
            wasm_code_buffer_emit_byte(code, WASM_OP_CALL);

            // Look up function index from the callee
            uint32_t func_idx = 0;
            vj::IRValueView const callee = inst_view.call_function();

            if (callee) {
                if (callee.kind() == vj::IRValueKindEnum::Function) {
                    // Direct call - look up function by name in the WASM module
                    std::string_view const func_name = callee.name();

                    if (!func_name.empty() && backend->ir_module) {
                        // Search for matching function in IR module and get its index
                        uint32_t ir_func_idx = 0;
                        for (vj::IRFunctionView ir_func_view = vj::IRModuleView{backend->ir_module}.first_function();
                             ir_func_view; ir_func_view = ir_func_view.next()) {
                            if (ir_func_view.name() == func_name) {
                                // Found the function - its WASM index is import_count + position
                                func_idx = backend->module->import_func_count + ir_func_idx;
                                break;
                            }
                            if (!ir_func_view.is_declaration() && !ir_func_view.is_external()) {
                                ir_func_idx++;
                            }
                        }
                    }
                } else if (callee.kind() == vj::IRValueKindEnum::Global) {
                    // Indirect call through table - would use call_indirect
                    // For now, fall back to function 0
                    func_idx = 0;
                }
            }

            wasm_code_buffer_emit_leb128_u(code, func_idx);
            break;
        }

        case IR_COPY: {
            uint32_t const src_idx = get_local_index(backend, operands[0]);
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_GET);
            wasm_code_buffer_emit_leb128_u(code, src_idx);
            break;
        }

        default:
            // Unknown instruction - emit nop for now
            wasm_code_buffer_emit_byte(code, WASM_OP_NOP);
            break;
    }

    // Store result if present
    if (vj::IRValueView const result = inst_view.result()) {
        uint32_t const result_idx = get_local_index(backend, const_cast<IRValue*>(result.raw()));
        if (result_idx != UINT32_MAX) {
            wasm_code_buffer_emit_byte(code, WASM_OP_LOCAL_SET);
            wasm_code_buffer_emit_leb128_u(code, result_idx);
        }
    }

    return true;
}

bool wasm_translate_block(WasmBackend* backend, IRBasicBlock* block, WasmCodeBuffer* code) {
    if (!backend || !block || !code) {
        return false;
    }

    IRInstruction* inst = const_cast<IRInstruction*>(vj::IRBlockView{block}.first_instruction().raw());
    while (inst) {
        if (!wasm_translate_instruction(backend, inst, code)) {
            return false;
        }
        inst = inst->next;
    }

    return true;
}

bool wasm_translate_function(WasmBackend* backend, IRFunction* ir_func, WasmFunction* wasm_func) {
    if (!backend || !ir_func || !wasm_func) {
        return false;
    }

    clear_local_map(backend);

    // Map parameters
    vj::IRFunctionView const func_view{ir_func};
    uint32_t local_idx = 0;
    auto const params = func_view.parameters();
    for (IRValue* param : params) {
        add_local_mapping(backend, param, local_idx++);
    }

    // Count and allocate locals
    size_t local_count = 0;
    vj::IRBlockView bb = func_view.entry_block();
    while (bb) {
        for (vj::IRInstructionView inst = bb.first_instruction(); inst; inst = inst.next()) {
            if (vj::IRValueView const result = inst.result()) {
                add_local_mapping(backend, const_cast<IRValue*>(result.raw()), local_idx++);
                local_count++;
            }
        }
        bb = bb.next();
    }

    // Allocate locals array
    wasm_func->local_count = (uint32_t)local_count;
    if (local_count > 0) {
        wasm_func->locals =
            static_cast<WasmValueType*>(vj_heap_alloc(local_count * sizeof(WasmValueType)));
        if (!wasm_func->locals) {
            return false;
        }

        // Fill with i32 for now (proper type translation needed)
        for (size_t i = 0; i < local_count; i++) {
            wasm_func->locals[i] = WASM_TYPE_I32;
        }
    }

    // Generate code
    WasmCodeBuffer* code = wasm_code_buffer_create(1024);
    if (!code) {
        return false;
    }

    bb = func_view.entry_block();
    while (bb) {
        if (!wasm_translate_block(backend, const_cast<IRBasicBlock*>(bb.raw()), code)) {
            wasm_code_buffer_destroy(code);
            return false;
        }
        bb = bb.next();
    }

    // Add end opcode
    wasm_code_buffer_emit_byte(code, WASM_OP_END);

    wasm_func->code = code->data;
    wasm_func->code_size = code->size;
    code->data = nullptr;
    wasm_code_buffer_destroy(code);

    return true;
}

bool wasm_backend_compile(WasmBackend* backend, IRModule* ir_module) {
    if (!backend || !ir_module) {
        return false;
    }

    backend->ir_module = ir_module;

    // Add memory
    if (!wasm_module_add_memory(backend->module, backend->config.initial_memory_pages,
                                backend->config.max_memory_pages,
                                backend->config.max_memory_pages > 0)) {
        set_error(backend, "Failed to add memory");
        return false;
    }

    // Add WASI imports if enabled
    if (backend->config.enable_wasi) {
        if (!wasm_add_wasi_imports(backend->module, &backend->config)) {
            set_error(backend, "Failed to add WASI imports");
            return false;
        }
    }

    // Translate each function
    for (vj::IRFunctionView ir_func_view = vj::IRModuleView{ir_module}.first_function();
         ir_func_view; ir_func_view = ir_func_view.next()) {
        IRFunction* ir_func = const_cast<IRFunction*>(ir_func_view.raw());
        // Create type signature
        WasmValueType* params = nullptr;
        auto const ir_params = ir_func_view.parameters();
        if (!ir_params.empty()) {
            params =
                static_cast<WasmValueType*>(vj_heap_alloc(ir_params.size() * sizeof(WasmValueType)));
            for (size_t i = 0; i < ir_params.size(); i++) {
                params[i] = wasm_type_from_ir(const_cast<IRType*>(vj::IRValueView{ir_params[i]}.type().raw()));
            }
        }

        WasmValueType result = WASM_TYPE_VOID;
        uint32_t result_count = 0;
        IRType const* ret_type = ir_func_view.type().raw()
            ? ir_func_view.type().function_return_type().raw() : nullptr;
        if (ret_type && !vj::IRTypeView{ret_type}.is_void()) {
            result = wasm_type_from_ir(const_cast<IRType*>(ret_type));
            result_count = 1;
        }

        uint32_t const type_idx = wasm_module_add_type(
            backend->module, params, static_cast<uint32_t>(ir_params.size()), &result, result_count);
        vj_heap_free(params);

        if (type_idx == UINT32_MAX) {
            set_error(backend, "Failed to add type for function %.*s",
                      static_cast<int>(ir_func_view.name().size()), ir_func_view.name().data());
            return false;
        }

        // Add function
        WasmFunction* wasm_func =
            wasm_module_add_function(backend->module,
                                     ir_func_view.name().data(), type_idx);
        if (!wasm_func) {
            set_error(backend, "Failed to add function %.*s",
                      static_cast<int>(ir_func_view.name().size()), ir_func_view.name().data());
            return false;
        }

        // Translate function body
        if (!wasm_translate_function(backend, ir_func, wasm_func)) {
            set_error(backend, "Failed to translate function %.*s",
                      static_cast<int>(ir_func_view.name().size()), ir_func_view.name().data());
            return false;
        }

        // Export function if it's public (for now, export all)
        if (ir_func_view.name() == "_start") {
            wasm_module_add_export(backend->module, "_start", WASM_EXTERNAL_FUNC,
                                   wasm_func->func_index);
        } else if (ir_func_view.name() == "main") {
            wasm_module_add_export(backend->module, "main", WASM_EXTERNAL_FUNC,
                                   wasm_func->func_index);
        }

    }

    // Export memory
    wasm_module_add_export(backend->module, "memory", WASM_EXTERNAL_MEMORY, 0);

    return true;
}

// ============================================================================
// WASI Support
// ============================================================================

bool wasm_add_wasi_imports(WasmModule* module, const WasmConfig* config) {
    if (!module || !config) {
        return false;
    }

    // fd_write: (fd: i32, iovs: i32, iovs_len: i32, nwritten: i32) -> i32
    if (config->enable_wasi_stdio) {
        WasmValueType fd_write_params[] = {WASM_TYPE_I32, WASM_TYPE_I32, WASM_TYPE_I32,
                                           WASM_TYPE_I32};
        WasmValueType const fd_write_result = WASM_TYPE_I32;
        uint32_t const fd_write_type =
            wasm_module_add_type(module, fd_write_params, 4, &fd_write_result, 1);
        wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_FD_WRITE, fd_write_type);

        // fd_read: same signature
        wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_FD_READ, fd_write_type);

        // fd_close: (fd: i32) -> i32
        WasmValueType const fd_close_param = WASM_TYPE_I32;
        uint32_t const fd_close_type =
            wasm_module_add_type(module, &fd_close_param, 1, &fd_write_result, 1);
        wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_FD_CLOSE, fd_close_type);
    }

    // proc_exit: (code: i32) -> void
    WasmValueType const proc_exit_param = WASM_TYPE_I32;
    uint32_t const proc_exit_type = wasm_module_add_type(module, &proc_exit_param, 1, nullptr, 0);
    wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_PROC_EXIT, proc_exit_type);

    // args_get: (argv: i32, argv_buf: i32) -> i32
    if (config->enable_wasi_args) {
        WasmValueType args_params[] = {WASM_TYPE_I32, WASM_TYPE_I32};
        WasmValueType const args_result = WASM_TYPE_I32;
        uint32_t const args_type = wasm_module_add_type(module, args_params, 2, &args_result, 1);
        wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_ARGS_GET, args_type);
        wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_ARGS_SIZES_GET, args_type);
    }

    // clock_time_get: (id: i32, precision: i64, time: i32) -> i32
    if (config->enable_wasi_clock) {
        WasmValueType clock_params[] = {WASM_TYPE_I32, WASM_TYPE_I64, WASM_TYPE_I32};
        WasmValueType const clock_result = WASM_TYPE_I32;
        uint32_t const clock_type = wasm_module_add_type(module, clock_params, 3, &clock_result, 1);
        wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_CLOCK_TIME_GET, clock_type);
    }

    // random_get: (buf: i32, buf_len: i32) -> i32
    if (config->enable_wasi_random) {
        WasmValueType random_params[] = {WASM_TYPE_I32, WASM_TYPE_I32};
        WasmValueType const random_result = WASM_TYPE_I32;
        uint32_t const random_type =
            wasm_module_add_type(module, random_params, 2, &random_result, 1);
        wasm_module_add_import_func(module, WASI_MODULE_NAME, WASI_RANDOM_GET, random_type);
    }

    return true;
}

// ============================================================================
// Binary Output
// ============================================================================

bool wasm_emit_section(WasmCodeBuffer* output, WasmSectionId id, const WasmCodeBuffer* content) {
    if (!output || !content) {
        return false;
    }

    wasm_code_buffer_emit_byte(output, (uint8_t)id);
    wasm_code_buffer_emit_leb128_u(output, content->size);
    wasm_code_buffer_emit_bytes(output, content->data, content->size);

    return true;
}

static bool emit_type_section(WasmModule* module, WasmCodeBuffer* output) {
    if (module->type_count == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(256);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, module->type_count);

    for (uint32_t i = 0; i < module->type_count; i++) {
        WasmType const* type = &module->types[i];
        wasm_code_buffer_emit_byte(content, 0x60);  // func type

        wasm_code_buffer_emit_leb128_u(content, type->param_count);
        for (uint32_t j = 0; j < type->param_count; j++) {
            wasm_code_buffer_emit_byte(content, (uint8_t)type->params[j]);
        }

        wasm_code_buffer_emit_leb128_u(content, type->result_count);
        for (uint32_t j = 0; j < type->result_count; j++) {
            wasm_code_buffer_emit_byte(content, (uint8_t)type->results[j]);
        }
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_TYPE, content);
    wasm_code_buffer_destroy(content);
    return result;
}

static bool emit_import_section(WasmModule* module, WasmCodeBuffer* output) {
    uint32_t const total_imports = module->import_func_count + module->import_memory_count +
                                   module->import_table_count + module->import_global_count;
    if (total_imports == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(256);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, total_imports);

    WasmImport const* imp = module->imports;
    while (imp) {
        wasm_code_buffer_emit_string(content, imp->module_name);
        wasm_code_buffer_emit_string(content, imp->field_name);
        wasm_code_buffer_emit_byte(content, (uint8_t)imp->kind);

        switch (imp->kind) {
            case WASM_EXTERNAL_FUNC:
                wasm_code_buffer_emit_leb128_u(content, imp->desc.type_index);
                break;
            case WASM_EXTERNAL_MEMORY:
                wasm_code_buffer_emit_byte(content, imp->desc.limits.has_max ? 0x01 : 0x00);
                wasm_code_buffer_emit_leb128_u(content, imp->desc.limits.min);
                if (imp->desc.limits.has_max) {
                    wasm_code_buffer_emit_leb128_u(content, imp->desc.limits.max);
                }
                break;
            case WASM_EXTERNAL_GLOBAL:
                wasm_code_buffer_emit_byte(content, (uint8_t)imp->desc.global.type);
                wasm_code_buffer_emit_byte(content, imp->desc.global.mutable_ ? 0x01 : 0x00);
                break;
            default:
                break;
        }

        imp = imp->next;
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_IMPORT, content);
    wasm_code_buffer_destroy(content);
    return result;
}

static bool emit_function_section(WasmModule* module, WasmCodeBuffer* output) {
    if (module->func_count == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(256);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, module->func_count);

    WasmFunction const* func = module->functions;
    while (func) {
        wasm_code_buffer_emit_leb128_u(content, func->type_index);
        func = func->next;
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_FUNCTION, content);
    wasm_code_buffer_destroy(content);
    return result;
}

static bool emit_memory_section(WasmModule* module, WasmCodeBuffer* output) {
    if (module->memory_count == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(64);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, module->memory_count);

    for (uint32_t i = 0; i < module->memory_count; i++) {
        WasmMemory const* mem = &module->memories[i];
        wasm_code_buffer_emit_byte(content, mem->has_max ? 0x01 : 0x00);
        wasm_code_buffer_emit_leb128_u(content, mem->initial_pages);
        if (mem->has_max) {
            wasm_code_buffer_emit_leb128_u(content, mem->max_pages);
        }
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_MEMORY, content);
    wasm_code_buffer_destroy(content);
    return result;
}

static bool emit_global_section(WasmModule* module, WasmCodeBuffer* output) {
    if (module->global_count == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(256);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, module->global_count);

    WasmGlobal const* glob = module->globals;
    while (glob) {
        wasm_code_buffer_emit_byte(content, (uint8_t)glob->type);
        wasm_code_buffer_emit_byte(content, glob->mutable_ ? 0x01 : 0x00);
        wasm_code_buffer_emit_bytes(content, glob->init_expr, glob->init_expr_size);
        glob = glob->next;
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_GLOBAL, content);
    wasm_code_buffer_destroy(content);
    return result;
}

static bool emit_export_section(WasmModule* module, WasmCodeBuffer* output) {
    if (module->export_count == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(256);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, module->export_count);

    WasmExport const* exp = module->exports;
    while (exp) {
        wasm_code_buffer_emit_string(content, exp->name);
        wasm_code_buffer_emit_byte(content, (uint8_t)exp->kind);
        wasm_code_buffer_emit_leb128_u(content, exp->index);
        exp = exp->next;
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_EXPORT, content);
    wasm_code_buffer_destroy(content);
    return result;
}

static bool emit_code_section(WasmModule* module, WasmCodeBuffer* output) {
    if (module->func_count == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(4096);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, module->func_count);

    WasmFunction const* func = module->functions;
    while (func) {
        // Build function body
        WasmCodeBuffer* body = wasm_code_buffer_create(256);
        if (!body) {
            wasm_code_buffer_destroy(content);
            return false;
        }

        // Emit locals
        if (func->local_count > 0) {
            // Group consecutive locals of same type
            wasm_code_buffer_emit_leb128_u(body, 1);  // 1 local group
            wasm_code_buffer_emit_leb128_u(body, func->local_count);
            wasm_code_buffer_emit_byte(body, WASM_TYPE_I32);  // All i32 for now
        } else {
            wasm_code_buffer_emit_leb128_u(body, 0);  // No locals
        }

        // Emit code
        wasm_code_buffer_emit_bytes(body, func->code, func->code_size);

        // Emit function size and body
        wasm_code_buffer_emit_leb128_u(content, body->size);
        wasm_code_buffer_emit_bytes(content, body->data, body->size);

        wasm_code_buffer_destroy(body);
        func = func->next;
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_CODE, content);
    wasm_code_buffer_destroy(content);
    return result;
}

static bool emit_data_section(WasmModule* module, WasmCodeBuffer* output) {
    if (module->data_count == 0) {
        return true;
    }

    WasmCodeBuffer* content = wasm_code_buffer_create(4096);
    if (!content) {
        return false;
    }

    wasm_code_buffer_emit_leb128_u(content, module->data_count);

    WasmData const* data = module->data_segments;
    while (data) {
        wasm_code_buffer_emit_byte(content, 0x00);  // Active segment, memory 0
        wasm_code_buffer_emit_bytes(content, data->offset_expr, data->offset_expr_size);
        wasm_code_buffer_emit_leb128_u(content, data->data_size);
        wasm_code_buffer_emit_bytes(content, data->data, data->data_size);
        data = data->next;
    }

    bool const result = wasm_emit_section(output, WASM_SECTION_DATA, content);
    wasm_code_buffer_destroy(content);
    return result;
}

bool wasm_emit_binary(WasmModule* module, WasmCodeBuffer* output) {
    if (!module || !output) {
        return false;
    }

    // Magic and version
    uint8_t header[8] = {
        0x00, 0x61, 0x73, 0x6D,  // \0asm
        0x01, 0x00, 0x00, 0x00   // version 1
    };
    wasm_code_buffer_emit_bytes(output, header, 8);

    // Emit sections in order
    if (!emit_type_section(module, output)) {
        return false;
    }
    if (!emit_import_section(module, output)) {
        return false;
    }
    if (!emit_function_section(module, output)) {
        return false;
    }
    if (!emit_memory_section(module, output)) {
        return false;
    }
    if (!emit_global_section(module, output)) {
        return false;
    }
    if (!emit_export_section(module, output)) {
        return false;
    }
    if (!emit_code_section(module, output)) {
        return false;
    }
    if (!emit_data_section(module, output)) {
        return false;
    }

    return true;
}

bool wasm_emit_binary_file(WasmModule* module, const char* filename) {
    if (!module || !filename) {
        return false;
    }

    WasmCodeBuffer* output = wasm_code_buffer_create(8192);
    if (!output) {
        return false;
    }

    if (!wasm_emit_binary(module, output)) {
        wasm_code_buffer_destroy(output);
        return false;
    }

    FILE* f = fopen(filename, "wb");
    if (!f) {
        wasm_code_buffer_destroy(output);
        return false;
    }

    size_t const expected_size = output->size;
    size_t const written = fwrite(output->data, 1, expected_size, f);
    fclose(f);
    wasm_code_buffer_destroy(output);

    return written == expected_size;
}

// ============================================================================
// Text Output (WAT)
// ============================================================================

static void append_indent(char** buf, size_t* size, size_t* cap, int indent) {
    for (int i = 0; i < indent; i++) {
        if (*size + 2 > *cap) {
            *cap *= 2;
            *buf = static_cast<char*>(vj_heap_realloc(*buf, *cap));
        }
        (*buf)[(*size)++] = ' ';
        (*buf)[(*size)++] = ' ';
    }
}

static void append_str(char** buf, size_t* size, size_t* cap, const char* str) {
    size_t const len = strlen(str);
    while (*size + len + 1 > *cap) {
        *cap *= 2;
        *buf = static_cast<char*>(vj_heap_realloc(*buf, *cap));
    }
    memcpy(*buf + *size, str, len);
    *size += len;
    (*buf)[*size] = '\0';
}

bool wasm_emit_text(WasmModule* module, char** output, size_t* output_size) { // NOLINT(readability-function-size): complete text-module serialization keeps escaping and ownership together.
    if (!module || !output || !output_size) {
        return false;
    }

    size_t cap = 4096;
    size_t size = 0;
    char* buf = static_cast<char*>(vj_heap_alloc(cap));
    if (!buf) {
        return false;
    }
    buf[0] = '\0';

    append_str(&buf, &size, &cap, "(module\n");

    // Types
    for (uint32_t i = 0; i < module->type_count; i++) {
        WasmType const* type = &module->types[i];
        append_indent(&buf, &size, &cap, 1);

        char line[256];
        snprintf(line, sizeof(line), "(type $t%u (func", i);
        append_str(&buf, &size, &cap, line);

        if (type->param_count > 0) {
            append_str(&buf, &size, &cap, " (param");
            for (uint32_t j = 0; j < type->param_count; j++) {
                snprintf(line, sizeof(line), " %s", wasm_type_name(type->params[j]));
                append_str(&buf, &size, &cap, line);
            }
            append_str(&buf, &size, &cap, ")");
        }

        if (type->result_count > 0) {
            append_str(&buf, &size, &cap, " (result");
            for (uint32_t j = 0; j < type->result_count; j++) {
                snprintf(line, sizeof(line), " %s", wasm_type_name(type->results[j]));
                append_str(&buf, &size, &cap, line);
            }
            append_str(&buf, &size, &cap, ")");
        }

        append_str(&buf, &size, &cap, "))\n");
    }

    // Imports
    WasmImport const* imp = module->imports;
    while (imp) {
        append_indent(&buf, &size, &cap, 1);

        char line[256];
        snprintf(line, sizeof(line), "(import \"%s\" \"%s\" ", imp->module_name, imp->field_name);
        append_str(&buf, &size, &cap, line);

        if (imp->kind == WASM_EXTERNAL_FUNC) {
            snprintf(line, sizeof(line), "(func $%s (type $t%u))", imp->field_name,
                     imp->desc.type_index);
            append_str(&buf, &size, &cap, line);
        }

        append_str(&buf, &size, &cap, ")\n");
        imp = imp->next;
    }

    // Memory
    for (uint32_t i = 0; i < module->memory_count; i++) {
        WasmMemory const* mem = &module->memories[i];
        append_indent(&buf, &size, &cap, 1);

        char line[128];
        if (mem->has_max) {
            snprintf(line, sizeof(line), "(memory %u %u)\n", mem->initial_pages, mem->max_pages);
        } else {
            snprintf(line, sizeof(line), "(memory %u)\n", mem->initial_pages);
        }
        append_str(&buf, &size, &cap, line);
    }

    // Functions
    uint32_t func_idx = module->import_func_count;
    WasmFunction const* func = module->functions;
    while (func) {
        append_indent(&buf, &size, &cap, 1);

        char line[256];
        if (func->name) {
            snprintf(line, sizeof(line), "(func $%s (type $t%u)\n", func->name, func->type_index);
        } else {
            snprintf(line, sizeof(line), "(func $f%u (type $t%u)\n", func_idx, func->type_index);
        }
        append_str(&buf, &size, &cap, line);

        // Locals
        if (func->local_count > 0) {
            append_indent(&buf, &size, &cap, 2);
            snprintf(line, sizeof(line), "(local");
            append_str(&buf, &size, &cap, line);
            for (uint32_t j = 0; j < func->local_count; j++) {
                snprintf(line, sizeof(line), " %s", wasm_type_name(func->locals[j]));
                append_str(&buf, &size, &cap, line);
            }
            append_str(&buf, &size, &cap, ")\n");
        }

        // Code (as comment - full disassembly would be complex)
        append_indent(&buf, &size, &cap, 2);
        snprintf(line, sizeof(line), ";; %zu bytes of code\n", func->code_size);
        append_str(&buf, &size, &cap, line);

        append_indent(&buf, &size, &cap, 1);
        append_str(&buf, &size, &cap, ")\n");

        func_idx++;
        func = func->next;
    }

    // Exports
    WasmExport const* exp = module->exports;
    while (exp) {
        append_indent(&buf, &size, &cap, 1);

        char line[256];
        const char* kind_str;
        switch (exp->kind) {
            case WASM_EXTERNAL_FUNC:
                kind_str = "func";
                break;
            case WASM_EXTERNAL_MEMORY:
                kind_str = "memory";
                break;
            case WASM_EXTERNAL_TABLE:
                kind_str = "table";
                break;
            case WASM_EXTERNAL_GLOBAL:
                kind_str = "global";
                break;
            default:
                kind_str = "unknown";
                break;
        }
        snprintf(line, sizeof(line), "(export \"%s\" (%s %u))\n", exp->name, kind_str, exp->index);
        append_str(&buf, &size, &cap, line);

        exp = exp->next;
    }

    append_str(&buf, &size, &cap, ")\n");

    *output = buf;
    *output_size = size;
    return true;
}

bool wasm_emit_text_file(WasmModule* module, const char* filename) {
    char* text = nullptr;
    size_t text_size = 0;

    if (!wasm_emit_text(module, &text, &text_size)) {
        return false;
    }

    FILE* f = fopen(filename, "w");
    if (!f) {
        vj_heap_free(text);
        return false;
    }

    size_t const written = fwrite(text, 1, text_size, f);
    fclose(f);
    vj_heap_free(text);

    return written == text_size;
}

}  // namespace vj::codegen
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
