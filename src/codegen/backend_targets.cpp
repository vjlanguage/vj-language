/**
 * VJ Language Backend - Architecture Implementations
 * 
 * This file implements the architecture-specific backends:
 * - Bytecode backend (primary, for interpreter)
 * - x86-64 native backend
 * - ARM64 native backend  
 * - RISC-V 64 native backend
 * - C source code backend (transpiler)
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/regalloc.hpp"
#include "vj/bytecode.hpp"
#include "vj/backend.hpp"
#include "vj/backend_impl.hpp"

#include "vj/backend_targets_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <new>
#include <vector>
#define backend_bytecode_create backend_bytecode_create_impl
#define backend_x86_64_create backend_x86_64_create_impl
#define backend_arm64_create backend_arm64_create_impl
#define backend_riscv64_create backend_riscv64_create_impl
#define backend_c_create backend_c_create_impl
#define backend_create backend_create_impl

namespace vj::codegen {


// ============================================================================
// Bytecode Backend Implementation
// ============================================================================

static BackendCapability backend_capability_mask(unsigned int mask) {
    // BackendCapability is intentionally a flags enum; combined masks are not
    // individual enumerators but are valid values for the field.
    return static_cast<BackendCapability>(mask); // NOLINT(clang-analyzer-optin.core.EnumCastOutOfRange)
}

// NOLINTBEGIN(readability-identifier-naming): names mirror the backend ABI's host type.
struct BytecodeLabelPatch {
    uint32_t code_offset;
    uint32_t label_id;
};

struct BytecodeBackendData {
    // Bytecode emission state
    std::vector<uint32_t> label_offsets;
    
    // Pending label patches
    std::vector<BytecodeLabelPatch> patches;
};

static bool bytecode_init(Backend* backend) {
    BytecodeBackendData* data = new (std::nothrow) BytecodeBackendData{};
    if (!data) return false;

    data->label_offsets.reserve(64);
    data->patches.reserve(64);
    
    backend->private_data = data;
    return true;
}

static void bytecode_cleanup(Backend* backend) {
    if (!backend || !backend->private_data) return;
    
    BytecodeBackendData* data = static_cast<BytecodeBackendData*>(backend->private_data);
    delete data;
    backend->private_data = nullptr;
}

static BackendError bytecode_compile_function(BackendContext* ctx, 
                                               const IRFunction* func) {
    if (!ctx || !func) return BACKEND_ERR_INVALID_INPUT;
    if (!ctx->output || !ctx->output->code) return BACKEND_ERR_INVALID_INPUT;
    
    // Skip declarations
    if (func->is_declaration) return BACKEND_OK;

    CodeBuffer const* code = ctx->output->code;

    // Increment function count
    ctx->output->function_count++;
    
    // Add function symbol
    BackendSymbol const sym = {.name = func->name,
                               .offset = (uint32_t)code_buffer_position(code),
                               .size = 0,
                               .section = 1,
                               .is_global = true,
                               .is_function = true};
    backend_output_add_symbol(ctx->output, &sym);
    
    // Emit function header comment (for debugging)
    // In real implementation, emit function prologue bytecode
    
    // Walk through basic blocks
    if (!func->entry_block) return BACKEND_OK;

    IRBasicBlock const* block = func->entry_block;
    while (block) {
        // Emit block label
        // In real implementation, record label offset
        
        // Emit instructions
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            // Translate IR instruction to bytecode
            // This is where the actual translation happens
            ctx->output->instruction_count++;
            inst = inst->next;
        }
        
        block = block->next;
    }
    
    return BACKEND_OK;
}

static BackendError bytecode_compile_module(BackendContext* ctx,
                                            const IRModule* module) {
    if (!ctx || !module) return BACKEND_ERR_INVALID_INPUT;
    
    // Iterate through all functions
    IRFunction const* func = module->first_function;
    while (func) {
        BackendError const err = bytecode_compile_function(ctx, func);
        if (err != BACKEND_OK) return err;
        func = func->next;
    }
    
    return BACKEND_OK;
}

static BackendError bytecode_emit_instruction(BackendContext* ctx,
                                               const IRInstruction* inst) {
    if (!ctx || !inst || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // Map IR opcode to bytecode opcode
    auto const instruction = vj::IRInstructionView{inst};
    switch (instruction.opcode()) {
        case vj::IROpcodeEnum::Add:
            code_buffer_emit8(code, BC_I_ADD);
            break;
        case vj::IROpcodeEnum::Sub:
            code_buffer_emit8(code, BC_I_SUB);
            break;
        case vj::IROpcodeEnum::Mul:
            code_buffer_emit8(code, BC_I_MUL);
            break;
        case vj::IROpcodeEnum::Div:
            code_buffer_emit8(code, BC_I_DIV);
            break;
        case vj::IROpcodeEnum::Ret:
            code_buffer_emit8(code, BC_RETURN);
            break;
        case vj::IROpcodeEnum::RetVoid:
            code_buffer_emit8(code, BC_RETURN_VOID);
            break;
        case vj::IROpcodeEnum::Nop:
            code_buffer_emit8(code, BC_NOP);
            break;
        default:
            backend_context_set_error(ctx, BACKEND_ERR_NOT_IMPLEMENTED,
                                      "bytecode backend does not support IR opcode %d",
                                      static_cast<int>(instruction.opcode()));
            return BACKEND_ERR_NOT_IMPLEMENTED;
    }
    
    return BACKEND_OK;
}

Backend* backend_bytecode_create(void) {
    Backend* backend = new (std::nothrow) Backend{};
    if (!backend) return nullptr;
    
    backend->name = "bytecode";
    backend->description = "VJ bytecode backend for interpreter";
    backend->version = "1.0.0";
    backend->target_arch = TARGET_ARCH_VJ_REG_VM;
    backend->capabilities = backend_capability_mask(
        BACKEND_CAP_AOT | BACKEND_CAP_DEBUG_INFO |
        BACKEND_CAP_PROFILING | BACKEND_CAP_GC);
    
    // Supported formats
    BackendOutputFormat const formats[] = {BACKEND_OUTPUT_BYTECODE};
    backend_set_formats_impl(backend, formats, 1);
    
    // Function table
    BackendTableBuilder hooks(*backend);
    hooks.set_init(bytecode_init);
    hooks.set_cleanup(bytecode_cleanup);
    hooks.set_compile_module(bytecode_compile_module);
    hooks.set_compile_function(bytecode_compile_function);
    hooks.set_emit_instruction(bytecode_emit_instruction);
    
    if (!BackendObject(*backend).initialize()) {
        backend_clear_formats_impl(backend);
        delete backend;
        return nullptr;
    }
    
    return backend;
}

// ============================================================================
// x86-64 Native Backend Implementation
// ============================================================================

struct X86_64BackendData {
    // x86-64 specific data
    bool use_rex;           // Use REX prefix
    bool use_avx;           // Use AVX instructions
    bool use_avx512;        // Use AVX-512 instructions
};
// NOLINTEND(readability-identifier-naming)

static bool x86_64_init(Backend* backend) {
    X86_64BackendData* data = new (std::nothrow) X86_64BackendData{};
    if (!data) return false;
    
    data->use_rex = true;
    data->use_avx = true;
    data->use_avx512 = false;
    
    backend->private_data = data;
    return true;
}

static void x86_64_cleanup(Backend* backend) {
    delete static_cast<X86_64BackendData*>(backend->private_data);
    backend->private_data = nullptr;
}

static BackendError x86_64_compile_module(BackendContext* ctx,
                                          const IRModule* module) {
    if (!ctx || !module) return BACKEND_ERR_INVALID_INPUT;
    
    // Emit x86-64 specific preamble
    // ...
    
    // Compile each function
    IRFunction const* func = module->first_function;
    while (func) {
        if (!func->is_declaration) {
            ctx->output->function_count++;
        }
        func = func->next;
    }
    
    return BACKEND_OK;
}

static BackendError x86_64_emit_prologue(BackendContext* ctx, 
                                         const IRFunction* func) {
    if (!ctx || !func || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // push rbp
    code_buffer_emit8(code, 0x55);
    
    // mov rbp, rsp (REX.W + MOV)
    code_buffer_emit8(code, 0x48);  // REX.W
    code_buffer_emit8(code, 0x89);  // MOV r/m64, r64
    code_buffer_emit8(code, 0xE5);  // rbp = rsp
    
    return BACKEND_OK;
}

static BackendError x86_64_emit_epilogue(BackendContext* ctx,
                                         const IRFunction* func) {
    if (!ctx || !func || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // mov rsp, rbp
    code_buffer_emit8(code, 0x48);  // REX.W
    code_buffer_emit8(code, 0x89);  // MOV r/m64, r64
    code_buffer_emit8(code, 0xEC);  // rsp = rbp
    
    // pop rbp
    code_buffer_emit8(code, 0x5D);
    
    // ret
    code_buffer_emit8(code, 0xC3);
    
    return BACKEND_OK;
}

Backend* backend_x86_64_create(void) {
    Backend* backend = new (std::nothrow) Backend{};
    if (!backend) return nullptr;
    
    backend->name = "x86_64";
    backend->description = "x86-64 native code backend";
    backend->version = "1.0.0";
    backend->target_arch = TARGET_ARCH_X86_64;
    // This backend emits native objects/executables only.  The historical
    // JIT flag was an unimplemented capability: NativeJIT has no owning
    // implementation and this backend has no in-process code installation or
    // callable-function ABI.  Do not advertise JIT until that path is real.
    backend->capabilities = backend_capability_mask(
        BACKEND_CAP_AOT | BACKEND_CAP_DEBUG_INFO | BACKEND_CAP_SIMD |
        BACKEND_CAP_POSITION_INDEP | BACKEND_CAP_TAIL_CALL);
    
    // Supported formats
    BackendOutputFormat const formats[] = {BACKEND_OUTPUT_NATIVE_OBJ, BACKEND_OUTPUT_NATIVE_ASM,
                                           BACKEND_OUTPUT_NATIVE_EXE};
    backend_set_formats_impl(backend, formats, 3);
    
    // Function table
    BackendTableBuilder hooks(*backend);
    hooks.set_init(x86_64_init);
    hooks.set_cleanup(x86_64_cleanup);
    hooks.set_compile_module(x86_64_compile_module);
    hooks.set_emit_prologue(x86_64_emit_prologue);
    hooks.set_emit_epilogue(x86_64_emit_epilogue);
    
    if (!BackendObject(*backend).initialize()) {
        backend_clear_formats_impl(backend);
        delete backend;
        return nullptr;
    }
    
    return backend;
}

// ============================================================================
// ARM64 Native Backend Implementation
// ============================================================================

struct ARM64BackendData {
    bool use_neon;          // Use NEON SIMD
    bool use_sve;           // Use SVE (Scalable Vector Extension)
};

static bool arm64_init(Backend* backend) {
    ARM64BackendData* data = new (std::nothrow) ARM64BackendData{};
    if (!data) return false;
    
    data->use_neon = true;
    data->use_sve = false;
    
    backend->private_data = data;
    return true;
}

static void arm64_cleanup(Backend* backend) {
    delete static_cast<ARM64BackendData*>(backend->private_data);
    backend->private_data = nullptr;
}

static BackendError arm64_compile_module(BackendContext* ctx,
                                         const IRModule* module) {
    if (!ctx || !module) return BACKEND_ERR_INVALID_INPUT;
    
    // ARM64 module compilation
    IRFunction const* func = module->first_function;
    while (func) {
        if (!func->is_declaration) {
            ctx->output->function_count++;
        }
        func = func->next;
    }
    
    return BACKEND_OK;
}

static BackendError arm64_emit_prologue(BackendContext* ctx,
                                        const IRFunction* func) {
    if (!ctx || !func || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // stp x29, x30, [sp, #-16]! (save FP and LR)
    code_buffer_emit32(code, 0xA9BF7BFD);
    
    // mov x29, sp (set frame pointer)
    code_buffer_emit32(code, 0x910003FD);
    
    return BACKEND_OK;
}

static BackendError arm64_emit_epilogue(BackendContext* ctx,
                                        const IRFunction* func) {
    if (!ctx || !func || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // ldp x29, x30, [sp], #16 (restore FP and LR)
    code_buffer_emit32(code, 0xA8C17BFD);
    
    // ret
    code_buffer_emit32(code, 0xD65F03C0);
    
    return BACKEND_OK;
}

Backend* backend_arm64_create(void) {
    Backend* backend = new (std::nothrow) Backend{};
    if (!backend) return nullptr;
    
    backend->name = "arm64";
    backend->description = "ARM64/AArch64 native code backend";
    backend->version = "1.0.0";
    backend->target_arch = TARGET_ARCH_ARM64;
    backend->capabilities = backend_capability_mask(
        BACKEND_CAP_AOT | BACKEND_CAP_DEBUG_INFO |
        BACKEND_CAP_SIMD | BACKEND_CAP_POSITION_INDEP);
    
    // Supported formats
    BackendOutputFormat const formats[] = {BACKEND_OUTPUT_NATIVE_OBJ, BACKEND_OUTPUT_NATIVE_ASM,
                                           BACKEND_OUTPUT_NATIVE_EXE};
    backend_set_formats_impl(backend, formats, 3);
    
    // Function table
    BackendTableBuilder hooks(*backend);
    hooks.set_init(arm64_init);
    hooks.set_cleanup(arm64_cleanup);
    hooks.set_compile_module(arm64_compile_module);
    hooks.set_emit_prologue(arm64_emit_prologue);
    hooks.set_emit_epilogue(arm64_emit_epilogue);
    
    if (!BackendObject(*backend).initialize()) {
        backend_clear_formats_impl(backend);
        delete backend;
        return nullptr;
    }
    
    return backend;
}

// ============================================================================
// RISC-V 64 Native Backend Implementation
// ============================================================================

struct RISCV64BackendData {
    bool use_m_ext;         // Multiply/divide extension
    bool use_a_ext;         // Atomic extension
    bool use_f_ext;         // Single-precision float
    bool use_d_ext;         // Double-precision float
    bool use_c_ext;         // Compressed instructions
    bool use_v_ext;         // Vector extension
};

static bool riscv64_init(Backend* backend) {
    RISCV64BackendData* data = new (std::nothrow) RISCV64BackendData{};
    if (!data) return false;
    
    // Default to RV64GC (IMAFDC)
    data->use_m_ext = true;
    data->use_a_ext = true;
    data->use_f_ext = true;
    data->use_d_ext = true;
    data->use_c_ext = true;
    data->use_v_ext = false;
    
    backend->private_data = data;
    return true;
}

static void riscv64_cleanup(Backend* backend) {
    delete static_cast<RISCV64BackendData*>(backend->private_data);
    backend->private_data = nullptr;
}

static BackendError riscv64_compile_module(BackendContext* ctx,
                                           const IRModule* module) {
    if (!ctx || !module) return BACKEND_ERR_INVALID_INPUT;
    
    // RISC-V module compilation
    IRFunction const* func = module->first_function;
    while (func) {
        if (!func->is_declaration) {
            ctx->output->function_count++;
        }
        func = func->next;
    }
    
    return BACKEND_OK;
}

static BackendError riscv64_emit_prologue(BackendContext* ctx,
                                          const IRFunction* func) {
    if (!ctx || !func || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // addi sp, sp, -16 (allocate stack frame)
    code_buffer_emit32(code, 0xFF010113);
    
    // sd ra, 8(sp) (save return address)
    code_buffer_emit32(code, 0x00113423);
    
    // sd s0, 0(sp) (save frame pointer)
    code_buffer_emit32(code, 0x00813023);
    
    // addi s0, sp, 16 (set frame pointer)
    code_buffer_emit32(code, 0x01010413);
    
    return BACKEND_OK;
}

static BackendError riscv64_emit_epilogue(BackendContext* ctx,
                                          const IRFunction* func) {
    if (!ctx || !func || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // ld ra, 8(sp) (restore return address)
    code_buffer_emit32(code, 0x00813083);
    
    // ld s0, 0(sp) (restore frame pointer)
    code_buffer_emit32(code, 0x00013403);
    
    // addi sp, sp, 16 (deallocate stack frame)
    code_buffer_emit32(code, 0x01010113);
    
    // ret (jalr x0, ra, 0)
    code_buffer_emit32(code, 0x00008067);
    
    return BACKEND_OK;
}

Backend* backend_riscv64_create(void) {
    Backend* backend = new (std::nothrow) Backend{};
    if (!backend) return nullptr;
    
    backend->name = "riscv64";
    backend->description = "RISC-V 64-bit native code backend";
    backend->version = "1.0.0";
    backend->target_arch = TARGET_ARCH_RISCV64;
    backend->capabilities = backend_capability_mask(
        BACKEND_CAP_AOT | BACKEND_CAP_DEBUG_INFO |
        BACKEND_CAP_POSITION_INDEP);
    
    // Supported formats
    BackendOutputFormat const formats[] = {BACKEND_OUTPUT_NATIVE_OBJ, BACKEND_OUTPUT_NATIVE_ASM};
    backend_set_formats_impl(backend, formats, 2);
    
    // Function table
    BackendTableBuilder hooks(*backend);
    hooks.set_init(riscv64_init);
    hooks.set_cleanup(riscv64_cleanup);
    hooks.set_compile_module(riscv64_compile_module);
    hooks.set_emit_prologue(riscv64_emit_prologue);
    hooks.set_emit_epilogue(riscv64_emit_epilogue);
    
    if (!BackendObject(*backend).initialize()) {
        backend_clear_formats_impl(backend);
        delete backend;
        return nullptr;
    }
    
    return backend;
}

// ============================================================================
// C Source Code Backend (Transpiler)
// ============================================================================

struct CBackendData {
    FILE* output_stream;
    int indent_level;
    bool emit_comments;
};

static bool c_backend_init(Backend* backend) {
    CBackendData* data = new (std::nothrow) CBackendData{};
    if (!data) return false;
    
    data->indent_level = 0;
    data->emit_comments = true;
    
    backend->private_data = data;
    return true;
}

static void c_backend_cleanup(Backend* backend) {
    delete static_cast<CBackendData*>(backend->private_data);
    backend->private_data = nullptr;
}

static const char* ir_type_to_c(const IRType* type) {
    if (!type) return "void";

    switch (static_cast<IRTypeKind>(vj::IRTypeView{type}.kind())) {
        case IR_TYPE_VOID:  return "void";
        case IR_TYPE_I1:    return "bool";
        case IR_TYPE_I8:    return "int8_t";
        case IR_TYPE_I16:   return "int16_t";
        case IR_TYPE_I32:   return "int32_t";
        case IR_TYPE_I64:   return "int64_t";
        case IR_TYPE_ANY:   return "uint64_t";
        case IR_TYPE_F32:   return "float";
        case IR_TYPE_F64:   return "double";
        case IR_TYPE_PTR:   return "void*";
        default:            return "int";
    }
}

static BackendError c_compile_module(BackendContext* ctx, // NOLINT(readability-function-size): C backend module lowering keeps declarations, bodies, and ownership in one pass.
                                     const IRModule* module) {
    if (!ctx || !module || !ctx->output) return BACKEND_ERR_INVALID_INPUT;
    
    CodeBuffer* code = ctx->output->code;
    
    // Emit C header
    const char* header = 
        "/* Generated by VJ Compiler */\n"
        "#include <cstdint>\n"
        "#include <cstdbool>\n"
        "#include <stddef.h>\n"
        "#include <cstdio>\n"
        "#include <cstdlib>\n"
        "#include <cstring>\n\n";
    code_buffer_append(code, header, strlen(header));
    
    // Emit forward declarations
    auto const module_view = vj::IRModuleView{module};
    auto func_view = module_view.first_function();
    while (func_view) {
        char decl[256];
        // Get return type from function type
        auto const ret_type_view = func_view.type().function_return_type();
        snprintf(decl, sizeof(decl), "%s %s(",
                ir_type_to_c(ret_type_view.raw()), func_view.name().data());
        code_buffer_append(code, decl, strlen(decl));
        
        // Parameters
        auto const parameters = func_view.parameters();
        if (parameters.empty()) {
            code_buffer_append(code, "void", 4);
        } else {
            for (size_t i = 0; i < parameters.size(); i++) {
                if (i > 0) code_buffer_append(code, ", ", 2);
                const char* type = ir_type_to_c(vj::IRValueView{parameters[i]}.type().raw());
                code_buffer_append(code, type, strlen(type));
            }
        }
        code_buffer_append(code, ");\n", 3);
        
        func_view = func_view.next();
    }
    code_buffer_append(code, "\n", 1);
    
    // Emit function definitions
    func_view = module_view.first_function();
    while (func_view) {
        if (!func_view.is_declaration()) {
            ctx->output->function_count++;
            
            char def[256];
            auto const ret_type_view = func_view.type().function_return_type();
            snprintf(def, sizeof(def), "%s %s(",
                    ir_type_to_c(ret_type_view.raw()), func_view.name().data());
            code_buffer_append(code, def, strlen(def));
            
            // Parameters
            auto const parameters = func_view.parameters();
            if (parameters.empty()) {
                code_buffer_append(code, "void", 4);
            } else {
                for (size_t i = 0; i < parameters.size(); i++) {
                    if (i > 0) code_buffer_append(code, ", ", 2);
                    char param[64];
                    snprintf(param, sizeof(param), "%s p%zu",
                            ir_type_to_c(vj::IRValueView{parameters[i]}.type().raw()), i);
                    code_buffer_append(code, param, strlen(param));
                }
            }
            code_buffer_append(code, ") {\n", 4);
            
            // Generate function body from IR basic blocks
            auto block_view = func_view.first_block();
            if (block_view) {
                while (block_view) {
                    // Emit block label if not entry block
                    if (block_view.raw() != func_view.entry_block().raw() && !block_view.name().empty()) {
                        char label[128];
                        snprintf(label, sizeof(label), "  %s:\n", block_view.name().data());
                        code_buffer_append(code, label, strlen(label));
                    }
                    
                    // Emit instructions
                    auto inst_view = block_view.first_instruction();
                    while (inst_view) {
                        char line[256];
                        switch (inst_view.opcode()) {
                            case vj::IROpcodeEnum::Ret: {
                                auto const operands = inst_view.operands();
                                if (!operands.empty() && operands[0]) {
                                    snprintf(line, sizeof(line), "    return v%u;\n", 
                                             vj::IRValueView{operands[0]}.id());
                                } else {
                                    snprintf(line, sizeof(line), "    return 0;\n");
                                }
                                code_buffer_append(code, line, strlen(line));
                                break;
                            }
                                
                            case vj::IROpcodeEnum::RetVoid:
                                code_buffer_append(code, "    return;\n", 12);
                                break;
                                
                            case vj::IROpcodeEnum::Add:
                            case vj::IROpcodeEnum::Sub:
                            case vj::IROpcodeEnum::Mul:
                            case vj::IROpcodeEnum::Div: {
                                char op = '+';
                                if (inst_view.opcode() == vj::IROpcodeEnum::Sub) {
                                    op = '-';
                                } else if (inst_view.opcode() == vj::IROpcodeEnum::Mul) {
                                    op = '*';
                                } else if (inst_view.opcode() == vj::IROpcodeEnum::Div) {
                                    op = '/';
                                }

                                auto const result = inst_view.result();
                                auto const operands = inst_view.operands();
                                if (result && operands.size() >= 2 && operands[0] && operands[1]) {
                                    snprintf(line, sizeof(line), "    %s v%u = v%u %c v%u;\n",
                                             ir_type_to_c(result.type().raw()), result.id(),
                                             vj::IRValueView{operands[0]}.id(), op,
                                             vj::IRValueView{operands[1]}.id());
                                    code_buffer_append(code, line, strlen(line));
                                }
                                break;
                            }
                            
                            case vj::IROpcodeEnum::Load: {
                                auto const result = inst_view.result();
                                auto const operands = inst_view.operands();
                                if (result && !operands.empty() && operands[0]) {
                                    snprintf(line, sizeof(line), "    %s v%u = *v%u;\n",
                                             ir_type_to_c(result.type().raw()), result.id(),
                                             vj::IRValueView{operands[0]}.id());
                                    code_buffer_append(code, line, strlen(line));
                                }
                                break;
                            }
                                
                            case vj::IROpcodeEnum::Store: {
                                auto const operands = inst_view.operands();
                                if (operands.size() >= 2 && operands[0] && operands[1]) {
                                    snprintf(line, sizeof(line), "    *v%u = v%u;\n",
                                             vj::IRValueView{operands[0]}.id(),
                                             vj::IRValueView{operands[1]}.id());
                                    code_buffer_append(code, line, strlen(line));
                                }
                                break;
                            }
                                
                            case vj::IROpcodeEnum::Call: {
                                auto const result = inst_view.result();
                                if (result) {
                                    snprintf(line, sizeof(line), "    %s v%u = /* call */;\n",
                                             ir_type_to_c(result.type().raw()), result.id());
                                    code_buffer_append(code, line, strlen(line));
                                }
                                break;
                            }
                                
                            case vj::IROpcodeEnum::Jump: {
                                auto const target = inst_view.branch_true_block();
                                if (target) {
                                    snprintf(line, sizeof(line), "    goto %s;\n",
                                             target.name().empty() ? "next" : target.name().data());
                                    code_buffer_append(code, line, strlen(line));
                                }
                                break;
                            }
                                
                            case vj::IROpcodeEnum::Branch: {
                                auto const condition = inst_view.branch_condition();
                                auto const true_block = inst_view.branch_true_block();
                                auto const false_block = inst_view.branch_false_block();
                                if (condition && true_block) {
                                    snprintf(line, sizeof(line), "    if (v%u) goto %s; else goto %s;\n",
                                             condition.id(),
                                             true_block.name().empty() ? "true_bb" : true_block.name().data(),
                                             !false_block || false_block.name().empty() ? "false_bb" : false_block.name().data());
                                    code_buffer_append(code, line, strlen(line));
                                }
                                break;
                            }
                                
                            default:
                                backend_context_set_error(
                                    ctx, BACKEND_ERR_NOT_IMPLEMENTED,
                                    "C backend does not support IR opcode %d",
                                    static_cast<int>(inst_view.opcode()));
                                return BACKEND_ERR_NOT_IMPLEMENTED;
                        }
                        inst_view = inst_view.next();
                    }
                    block_view = block_view.next();
                }
            } else {
                backend_context_set_error(
                    ctx, BACKEND_ERR_NOT_IMPLEMENTED,
                    "C backend cannot lower function '%s' without basic blocks",
                    func_view.name().empty() ? "<anonymous>" : func_view.name().data());
                return BACKEND_ERR_NOT_IMPLEMENTED;
            }
            
            code_buffer_append(code, "}\n\n", 4);
        }
        func_view = func_view.next();
    }
    
    return BACKEND_OK;
}

Backend* backend_c_create(void) {
    Backend* backend = new (std::nothrow) Backend{};
    if (!backend) return nullptr;
    
    backend->name = "c";
    backend->description = "C source code backend (transpiler)";
    backend->version = "1.0.0";
    backend->target_arch = TARGET_ARCH_GENERIC;
    backend->capabilities = backend_capability_mask(
        BACKEND_CAP_AOT | BACKEND_CAP_DEBUG_INFO);
    
    // Supported formats
    BackendOutputFormat const formats[] = {BACKEND_OUTPUT_C};
    backend_set_formats_impl(backend, formats, 1);
    
    // Function table
    BackendTableBuilder hooks(*backend);
    hooks.set_init(c_backend_init);
    hooks.set_cleanup(c_backend_cleanup);
    hooks.set_compile_module(c_compile_module);
    
    if (!BackendObject(*backend).initialize()) {
        backend_clear_formats_impl(backend);
        delete backend;
        return nullptr;
    }
    
    return backend;
}

// ============================================================================
// Backend Creation Helper
// ============================================================================

Backend* backend_create(TargetArch arch) {
    switch (arch) {
        case TARGET_ARCH_VJ_REG_VM:
            return backend_bytecode_create();
        case TARGET_ARCH_X86_64:
            return backend_x86_64_create();
        case TARGET_ARCH_ARM64:
            return backend_arm64_create();
        case TARGET_ARCH_RISCV64:
            return backend_riscv64_create();
        case TARGET_ARCH_GENERIC:
            return backend_c_create();
        default:
            return nullptr;
    }
}

}  // namespace vj::codegen
