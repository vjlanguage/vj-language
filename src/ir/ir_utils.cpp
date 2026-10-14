/**
 * VJ Language IR Utilities - Implementation
 *
 * IR Printer, Validator, Statistics
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "vj/ir_utils.hpp"

#include "vj/ir_utils_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>

#define ir_print_options_default ir_print_options_default_impl
#define ir_print_type ir_print_type_impl
#define ir_print_value ir_print_value_impl
#define ir_print_instruction_ex ir_print_instruction_ex_impl
#define ir_print_block_ex ir_print_block_ex_impl
#define ir_print_function_ex ir_print_function_ex_impl
#define ir_print_module_ex ir_print_module_ex_impl
#define ir_module_to_string ir_module_to_string_impl
#define ir_function_to_string ir_function_to_string_impl
#define ir_instruction_to_string ir_instruction_to_string_impl
#define ir_print_cfg_dot ir_print_cfg_dot_impl
#define ir_print_module_dot ir_print_module_dot_impl
#define ir_validator_create ir_validator_create_impl
#define ir_validator_destroy ir_validator_destroy_impl
#define ir_validation_error_string ir_validation_error_string_impl
#define ir_validate_instruction ir_validate_instruction_impl
#define ir_validate_block ir_validate_block_impl
#define ir_validate_function ir_validate_function_impl
#define ir_validate_module ir_validate_module_impl
#define ir_validator_print_errors ir_validator_print_errors_impl
#define ir_validate_def_before_use ir_validate_def_before_use_impl
#define ir_validate_ssa ir_validate_ssa_impl
#define ir_validate_cfg ir_validate_cfg_impl

namespace vj::ir {


// ============================================================================
// Portability: open_memstream fallback for Windows
// ============================================================================
#ifdef _WIN32
#include <stdio.h>
#include <io.h>
static FILE* vj_open_memstream(char** bufp, size_t* sizep) {
    // Use tmpfile as a fallback — we'll read it back after fclose
    (void)bufp;
    (void)sizep;
    return tmpfile();
}
static char* vj_memstream_finish(FILE* stream, char** bufp, size_t* sizep) {
    long len = ftell(stream);
    if (len < 0) {
        fclose(stream);
        *bufp = nullptr;
        *sizep = 0;
        return nullptr;
    }
    *sizep = (size_t)len;
    *bufp = (char*)vj_heap_alloc(*sizep + 1);
    if (!*bufp) {
        fclose(stream);
        *sizep = 0;
        return nullptr;
    }
    rewind(stream);
    fread(*bufp, 1, *sizep, stream);
    (*bufp)[*sizep] = '\0';
    fclose(stream);
    return *bufp;
}
#define open_memstream(bufp, sizep) vj_open_memstream(bufp, sizep)
#define NEED_MEMSTREAM_FINISH 1
#endif

// ============================================================================
// Helper Functions
// ============================================================================



// ============================================================================
// IR Type Names
// ============================================================================

static const char* type_kind_names[] = {
    "void",    // IR_TYPE_VOID
    "i1",      // IR_TYPE_I1
    "i8",      // IR_TYPE_I8
    "i16",     // IR_TYPE_I16
    "i32",     // IR_TYPE_I32
    "i64",     // IR_TYPE_I64
    "any",     // IR_TYPE_ANY
    "f32",     // IR_TYPE_F32
    "f64",     // IR_TYPE_F64
    "ptr",     // IR_TYPE_PTR
    "array",   // IR_TYPE_ARRAY
    "struct",  // IR_TYPE_STRUCT
    "fn",      // IR_TYPE_FUNCTION
    "string",  // IR_TYPE_STRING
};

// ============================================================================
// IR Print Options
// ============================================================================

IRPrintOptions ir_print_options_default(void) {
    return IRPrintOptions{
        .show_types = true,
        .show_ids = false,
        .show_debug_info = false,
        .show_predecessors = true,
        .show_dominators = false,
        .use_colors = false,
        .indent_size = 2,
        .output = stdout,
    };
}

// ============================================================================
// IR Printer Implementation
// ============================================================================

static void print_indent(FILE* out, int level, int size) {
    for (int i = 0; i < level * size; i++) {
        fputc(' ', out);
    }
}

void ir_print_type(const IRType* type, FILE* out) {
    if (!type) {
        fprintf(out, "???");
        return;
    }

    auto const type_view = vj::IRTypeView{type};
    switch (static_cast<IRTypeKind>(type_view.kind())) {
        case IR_TYPE_VOID:
        case IR_TYPE_I1:
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32:
        case IR_TYPE_I64:
        case IR_TYPE_ANY:
        case IR_TYPE_F32:
        case IR_TYPE_F64:
        case IR_TYPE_STRING:
            fprintf(out, "%s", type_kind_names[static_cast<int>(type_view.kind())]);
            break;

        case IR_TYPE_PTR:
            ir_print_type(type_view.pointee_type().raw(), out);
            fprintf(out, "*");
            break;

        case IR_TYPE_ARRAY:
            fprintf(out, "[%zu x ", type_view.array_length());
            ir_print_type(type_view.array_element_type().raw(), out);
            fprintf(out, "]");
            break;

        case IR_TYPE_STRUCT:
        {
            fprintf(out, "{");
            auto const field_types = type_view.struct_fields();
            auto const field_names = type_view.struct_field_names();
            for (size_t i = 0; i < field_types.size(); i++) {
                if (i > 0) {
                    fprintf(out, ", ");
                }
                if (i < field_names.size() && field_names[i]) {
                    fprintf(out, "%s: ", field_names[i]);
                }
                ir_print_type(field_types[i], out);
            }
            fprintf(out, "}");
            break;
        }

        case IR_TYPE_FUNCTION:
        {
            fprintf(out, "fn(");
            auto const parameters = type_view.function_parameters();
            for (size_t i = 0; i < parameters.size(); i++) {
                if (i > 0) {
                    fprintf(out, ", ");
                }
                ir_print_type(parameters[i], out);
            }
            if (type_view.is_variadic()) {
                fprintf(out, ", ...");
            }
            fprintf(out, ") -> ");
            ir_print_type(type_view.function_return_type().raw(), out);
            break;
        }

        default:
            fprintf(out, "unknown");
            break;
    }
}

void ir_print_value(const IRValue* value, FILE* out) {
    if (!value) {
        fprintf(out, "null");
        return;
    }

    auto const value_view = vj::IRValueView{value};
    switch (static_cast<IRValueKind>(value_view.kind())) {
        case IR_VALUE_UNDEF:
            fprintf(out, "undef");
            break;

        case IR_VALUE_REGISTER:
            if (!value_view.name().empty()) {
                fprintf(out, "%%%s", value_view.name().data());
            } else {
                fprintf(out, "%%t%u", value_view.id());
            }
            break;

        case IR_VALUE_CONSTANT:
            if (value->type) {
                auto const type_view = vj::IRValueView{value}.type();
                switch (static_cast<IRTypeKind>(type_view.kind())) {
                    case IR_TYPE_I1:
                        fprintf(out, "%s", value_view.constant_int() ? "true" : "false");
                        break;
                    case IR_TYPE_I8:
                    case IR_TYPE_I16:
                    case IR_TYPE_I32:
                    case IR_TYPE_I64:
                    case IR_TYPE_ANY:
                        fprintf(out, "%lld", (long long)value_view.constant_int());
                        break;
                    case IR_TYPE_F32:
                    case IR_TYPE_F64:
                        fprintf(out, "%g", value_view.constant_float());
                        break;
                    case IR_TYPE_STRING:
                        fprintf(out, "\"%.*s\"", static_cast<int>(value_view.constant_string().size()),
                                value_view.constant_string().data());
                        break;
                    case IR_TYPE_PTR:
                        if (value_view.constant_pointer() == nullptr) {
                            fprintf(out, "null");
                        } else {
                            fprintf(out, "0x%lx", (unsigned long)(uintptr_t)value_view.constant_pointer());
                        }
                        break;
                    default:
                        fprintf(out, "const");
                        break;
                }
            } else {
                fprintf(out, "%lld", (long long)value_view.constant_int());
            }
            break;

        case IR_VALUE_GLOBAL:
            fprintf(out, "@%s", value_view.name().empty() ? "global" : value_view.name().data());
            break;

        case IR_VALUE_FUNCTION:
            fprintf(out, "@%s", value_view.name().empty() ? "func" : value_view.name().data());
            break;

        case IR_VALUE_BASIC_BLOCK:
        {
            auto const block_view = value_view.basic_block();
            if (block_view && !block_view.name().empty()) {
                fprintf(out, "label %%%s", block_view.name().data());
            } else {
                fprintf(out, "label %%bb%u", block_view ? block_view.id() : 0);
            }
            break;
        }

        case IR_VALUE_ARGUMENT:
            if (value->name) {
                fprintf(out, "%%%s", value->name);
            } else {
                fprintf(out, "%%arg%u", value->arg.index);
            }
            break;

        default:
            fprintf(out, "???");
            break;
    }
}

static const char* ir_branch_block_name(const IRBasicBlock* block) {
    if (!block) {
        return "null";
    }
    auto const name = vj::IRBlockView{block}.name();
    return name.empty() ? "?" : name.data();
}

static void print_instruction_opcode(const IRInstruction* inst, FILE* out) {
    auto const opcode = vj::IRInstructionView{inst}.opcode();
    fprintf(out, "%s", ir_opcode_to_string(static_cast<IROpcode>(opcode)));
}

void ir_print_instruction_ex(const IRInstruction* inst, const IRPrintOptions* opts) {
    if (!inst) {
        return;
    }
    FILE* out = opts->output;
    auto const view = vj::IRInstructionView{inst};

    // Print result if present
    if (view.result()) {
        ir_print_value(view.result().raw(), out);
        if (opts->show_types && view.type()) {
            fprintf(out, " : ");
            ir_print_type(view.type().raw(), out);
        }
        fprintf(out, " = ");
    }

    // Print opcode
    print_instruction_opcode(inst, out);

    // Print operands based on instruction type
    switch (static_cast<IROpcode>(view.opcode())) {
        case IR_PHI: {
            fprintf(out, " ");
            auto const phi_values = view.phi_values();
            auto const phi_blocks = view.phi_blocks();
            for (size_t i = 0; i < phi_values.size(); i++) {
                if (i > 0) {
                    fprintf(out, ", ");
                }
                fprintf(out, "[");
                ir_print_value(phi_values[i], out);
                fprintf(out, ", ");
                if (phi_blocks[i] && !vj::IRBlockView{phi_blocks[i]}.name().empty()) {
                    fprintf(out, "%%%s", vj::IRBlockView{phi_blocks[i]}.name().data());
                } else {
                    fprintf(out, "%%bb%u", phi_blocks[i] ? vj::IRBlockView{phi_blocks[i]}.id() : 0);
                }
                fprintf(out, "]");
            }
            break;
        }

        case IR_CALL: {
            fprintf(out, " ");
            ir_print_value(inst->call.function, out);
            fprintf(out, "(");
            auto const call_args = view.call_arguments();
            for (size_t i = 0; i < call_args.size(); i++) {
                if (i > 0) {
                    fprintf(out, ", ");
                }
                ir_print_value(call_args[i], out);
            }
            fprintf(out, ")");
            break;
        }

        case IR_CALL_INTERFACE: {
            fprintf(out, " interface ");
            ir_print_value(inst->interface_call.interface_id, out);
            fprintf(out, "::");
            ir_print_value(inst->interface_call.receiver, out);
            fprintf(out, "[method ");
            ir_print_value(inst->interface_call.method_index, out);
            fprintf(out, "](");
            auto const interface_args = view.interface_call_arguments();
            for (size_t i = 0; i < interface_args.size(); i++) {
                if (i > 0) fprintf(out, ", ");
                ir_print_value(interface_args[i], out);
            }
            fprintf(out, ")");
            break;
        }

        case IR_INTERFACE_WRAP: {
            fprintf(out, " interface_wrap ");
            ir_print_value(inst->interface_wrap.interface_id, out);
            fprintf(out, "(");
            ir_print_value(inst->interface_wrap.concrete, out);
            auto const interface_methods = view.interface_wrap_methods();
            for (size_t i = 0; i < interface_methods.size(); ++i) {
                fprintf(out, ", ");
                ir_print_value(interface_methods[i], out);
            }
            fprintf(out, ")");
            break;
        }

        case IR_BRANCH: {
            fprintf(out, " ");
            ir_print_value(inst->branch.condition, out);
            fprintf(out, ", label %%%s, label %%%s",
                    ir_branch_block_name(inst->branch.true_block),
                    ir_branch_block_name(inst->branch.false_block));
            break;
        }

        case IR_JUMP:
        case IR_RET: {
            auto const operands = view.operands();
            if (!operands.empty() && operands[0]) {
                fprintf(out, " ");
                ir_print_value(operands[0], out);
            }
            break;
        }

        case IR_RET_VOID:
            // No operands
            break;

        default: {
            // Print operands
            auto const operands = view.operands();
            for (size_t i = 0; i < operands.size(); i++) {
                fprintf(out, " ");
                ir_print_value(operands[i], out);
                if (i < operands.size() - 1) {
                    fprintf(out, ",");
                }
            }
            break;
        }
    }

    // Print debug info
    if (opts->show_debug_info && inst->debug_loc.file) {
        fprintf(out, "  ; %s:%u:%u", inst->debug_loc.file, inst->debug_loc.line,
                inst->debug_loc.column);
    }
}

void ir_print_block_ex(const IRBasicBlock* block, const IRPrintOptions* opts) {
    if (!block) {
        return;
    }
    FILE* out = opts->output;

    // Block label
    if (block->name) {
        fprintf(out, "%s:", block->name);
    } else {
        fprintf(out, "bb%u:", block->id);
    }

    // Predecessors
    if (opts->show_predecessors && block->pred_count > 0) {
        fprintf(out, "  ; preds: ");
        for (size_t i = 0; i < block->pred_count; i++) {
            if (i > 0) {
                fprintf(out, ", ");
            }
            if (block->predecessors[i]->name) {
                fprintf(out, "%%%s", block->predecessors[i]->name);
            } else {
                fprintf(out, "%%bb%u", block->predecessors[i]->id);
            }
        }
    }

    // Dominator
    if (opts->show_dominators && block->idom) {
        fprintf(out, "  ; idom: ");
        if (block->idom->name) {
            fprintf(out, "%%%s", block->idom->name);
        } else {
            fprintf(out, "%%bb%u", block->idom->id);
        }
    }

    fprintf(out, "\n");

    // Instructions
    IRInstruction const* inst = block->first_inst;
    while (inst) {
        print_indent(out, 1, opts->indent_size);
        ir_print_instruction_ex(inst, opts);
        fprintf(out, "\n");
        inst = inst->next;
    }
}

void ir_print_function_ex(const IRFunction* func, const IRPrintOptions* opts) {
    if (!func) {
        return;
    }
    FILE* out = opts->output;
    auto const func_view = vj::IRFunctionView{func};

    // Function signature
    if (func->is_external || func->is_declaration) {
        fprintf(out, "declare ");
    } else {
        fprintf(out, "define ");
    }

    // Return type
    if (func_view.type().is_function()) {
        ir_print_type(const_cast<IRType*>(func_view.type().function_return_type().raw()), out);
    } else {
        fprintf(out, "void");
    }

    auto const function_name = func_view.name().empty() ? std::string_view{"anon"} : func_view.name();
    fprintf(out, " @%.*s(", static_cast<int>(function_name.size()), function_name.data());

    // Parameters
    for (size_t i = 0; i < func->param_count; i++) {
        if (i > 0) {
            fprintf(out, ", ");
        }
        if (func->params[i]) {
            if (opts->show_types && func->params[i]->type) {
                ir_print_type(func->params[i]->type, out);
                fprintf(out, " ");
            }
            ir_print_value(func->params[i], out);
        }
    }

    fprintf(out, ")");

    if (func->is_declaration || func->is_external) {
        fprintf(out, "\n");
        return;
    }

    fprintf(out, " {\n");

    // Basic blocks
    IRBasicBlock const* block = func->first_block;
    while (block) {
        ir_print_block_ex(block, opts);
        if (block->next) {
            fprintf(out, "\n");
        }
        block = block->next;
    }

    fprintf(out, "}\n");
}

void ir_print_module_ex(const IRModule* module, const IRPrintOptions* opts) {
    if (!module) {
        return;
    }
    FILE* out = opts->output;

    // Module header
    fprintf(out, "; Module: %s\n", module->name ? module->name : "unnamed");
    fprintf(out, "; Functions: %zu\n", module->function_count);
    fprintf(out, "; Globals: %zu\n", module->global_count);
    fprintf(out, "\n");

    // Global variables
    for (size_t i = 0; i < module->global_count; i++) {
        if (module->globals[i]) {
            fprintf(out, "@%s = global ",
                    module->globals[i]->name ? module->globals[i]->name : "g");
            if (opts->show_types && module->globals[i]->type) {
                ir_print_type(module->globals[i]->type, out);
            }
            fprintf(out, "\n");
        }
    }

    if (module->global_count > 0) {
        fprintf(out, "\n");
    }

    // String constants
    for (size_t i = 0; i < module->string_count; i++) {
        if (module->strings[i]) {
            fprintf(out, "@.str%zu = private constant ", i);
            ir_print_value(module->strings[i], out);
            fprintf(out, "\n");
        }
    }

    if (module->string_count > 0) {
        fprintf(out, "\n");
    }

    // Functions
    IRFunction const* func = module->first_function;
    while (func) {
        ir_print_function_ex(func, opts);
        fprintf(out, "\n");
        func = func->next;
    }
}

// ============================================================================
// String Conversion
// ============================================================================

char* ir_module_to_string(const IRModule* module) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size); // NOLINT(misc-include-cleaner): POSIX declaration is provided by stdio.h on supported hosts.
    if (!stream) {
        return nullptr;
    }

    IRPrintOptions opts = ir_print_options_default();
    opts.output = stream;
    ir_print_module_ex(module, &opts);

#ifdef NEED_MEMSTREAM_FINISH
    vj_memstream_finish(stream, &buffer, &size);
#else
    fclose(stream);
#endif
    return buffer;
}

char* ir_function_to_string(const IRFunction* func) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    if (!stream) {
        return nullptr;
    }

    IRPrintOptions opts = ir_print_options_default();
    opts.output = stream;
    ir_print_function_ex(func, &opts);

#ifdef NEED_MEMSTREAM_FINISH
    vj_memstream_finish(stream, &buffer, &size);
#else
    fclose(stream);
#endif
    return buffer;
}

char* ir_instruction_to_string(const IRInstruction* inst) {
    char* buffer = nullptr;
    size_t size = 0;
    FILE* stream = open_memstream(&buffer, &size);
    if (!stream) {
        return nullptr;
    }

    IRPrintOptions opts = ir_print_options_default();
    opts.output = stream;
    ir_print_instruction_ex(inst, &opts);

#ifdef NEED_MEMSTREAM_FINISH
    vj_memstream_finish(stream, &buffer, &size);
#else
    fclose(stream);
#endif
    return buffer;
}

// ============================================================================
// DOT Output
// ============================================================================

void ir_print_cfg_dot(const IRFunction* func, FILE* out) {
    if (!func) {
        return;
    }

    fprintf(out, "digraph \"%s\" {\n", func->name ? func->name : "cfg");
    fprintf(out, "  node [shape=box, fontname=\"Courier\"];\n");
    fprintf(out, "  edge [fontname=\"Courier\"];\n");

    // Print nodes
    IRBasicBlock const* block = func->first_block;
    while (block) {
        fprintf(out, "  bb%u [label=\"", block->id);
        if (block->name) {
            fprintf(out, "%s:\\n", block->name);
        } else {
            fprintf(out, "bb%u:\\n", block->id);
        }

        // Print instructions (abbreviated)
        IRInstruction const* inst = block->first_inst;
        int count = 0;
        while (inst && count < 5) {
            fprintf(out, "%s\\n", ir_opcode_to_string(inst->opcode));
            inst = inst->next;
            count++;
        }
        if (inst) {
            fprintf(out, "...\\n");
        }

        fprintf(out, "\"];\n");
        block = block->next;
    }

    // Print edges
    block = func->first_block;
    while (block) {
        for (size_t i = 0; i < block->succ_count; i++) {
            fprintf(out, "  bb%u -> bb%u", block->id, block->successors[i]->id);
            if (block->succ_count == 2) {
                fprintf(out, " [label=\"%s\"]", i == 0 ? "T" : "F");
            }
            fprintf(out, ";\n");
        }
        block = block->next;
    }

    fprintf(out, "}\n");
}

void ir_print_module_dot(const IRModule* module, FILE* out) {
    if (!module) {
        return;
    }

    fprintf(out, "digraph \"%s\" {\n", module->name ? module->name : "module");
    fprintf(out, "  compound=true;\n");

    // Print each function as a subgraph
    IRFunction const* func = module->first_function;
    int func_idx = 0;
    while (func) {
        fprintf(out, "  subgraph cluster_%d {\n", func_idx);
        fprintf(out, "    label=\"%s\";\n", func->name ? func->name : "anon");

        IRBasicBlock const* block = func->first_block;
        while (block) {
            fprintf(out, "    f%d_bb%u [label=\"%s\"];\n", func_idx, block->id,
                    block->name ? block->name : "bb");
            block = block->next;
        }

        // Edges within function
        block = func->first_block;
        while (block) {
            for (size_t i = 0; i < block->succ_count; i++) {
                fprintf(out, "    f%d_bb%u -> f%d_bb%u;\n", func_idx, block->id, func_idx,
                        block->successors[i]->id);
            }
            block = block->next;
        }

        fprintf(out, "  }\n");
        func = func->next;
        func_idx++;
    }

    fprintf(out, "}\n");
}

// ============================================================================
// IR Validator Implementation
// ============================================================================

IRValidator* ir_validator_create(void) {
    IRValidator* v = static_cast<IRValidator*>(vj_heap_calloc(1, sizeof(IRValidator)));
    if (!v) {
        return nullptr;
    }

    v->error_capacity = 16;
    v->errors =
        static_cast<IRValidationResult*>(vj_heap_calloc(v->error_capacity, sizeof(IRValidationResult)));
    v->check_types = true;
    v->check_ssa = true;
    v->check_dominance = true;
    v->check_cfg = true;
    v->verbose = false;

    return v;
}

void ir_validator_destroy(IRValidator* validator) {
    if (!validator) {
        return;
    }

    for (size_t i = 0; i < validator->error_count; i++) {
        // Messages are static strings, no need to free
    }
    vj_heap_free(validator->errors);
    vj_heap_free(validator);
}

static void validator_add_error(IRValidator* v, IRValidationError err, const char* msg,
                                const IRInstruction* inst, const IRBasicBlock* block,
                                const IRFunction* func) {
    if (v->error_count >= v->error_capacity) {
        v->error_capacity *= 2;
        v->errors = static_cast<IRValidationResult*>(
            vj_heap_realloc(v->errors, v->error_capacity * sizeof(IRValidationResult)));
    }

    IRValidationResult* result = &v->errors[v->error_count++];
    result->error = err;
    result->message = msg;
    result->instruction = inst;
    result->block = block;
    result->function = func;
    result->line = inst ? inst->debug_loc.line : 0;

    v->has_errors = true;
}

const char* ir_validation_error_string(IRValidationError error) {
    switch (error) {
        case IR_VALID_OK:
            return "OK";
        case IR_VALID_NULL_PTR:
            return "null pointer";
        case IR_VALID_BAD_OPCODE:
            return "invalid opcode";
        case IR_VALID_TYPE_MISMATCH:
            return "type mismatch";
        case IR_VALID_MISSING_OPERAND:
            return "missing operand";
        case IR_VALID_INVALID_OPERAND:
            return "invalid operand";
        case IR_VALID_ORPHAN_INSTRUCTION:
            return "orphan instruction";
        case IR_VALID_ORPHAN_BLOCK:
            return "orphan block";
        case IR_VALID_MISSING_TERMINATOR:
            return "missing terminator";
        case IR_VALID_INVALID_BRANCH:
            return "invalid branch";
        case IR_VALID_INVALID_PHI:
            return "invalid phi node";
        case IR_VALID_USE_BEFORE_DEF:
            return "use before definition";
        case IR_VALID_UNREACHABLE_BLOCK:
            return "unreachable block";
        case IR_VALID_DUPLICATE_NAME:
            return "duplicate name";
        case IR_VALID_INVALID_CFG:
            return "invalid CFG";
        case IR_VALID_SSA_VIOLATION:
            return "SSA violation";
        case IR_VALID_DOM_VIOLATION:
            return "dominance violation";
        default:
            return "unknown error";
    }
}

bool ir_validate_instruction(IRValidator* v, const IRInstruction* inst) {
    if (!inst) {
        validator_add_error(v, IR_VALID_NULL_PTR, "null instruction", nullptr, nullptr, nullptr);
        return false;
    }

    bool valid = true;
    auto const view = vj::IRInstructionView{inst};
    auto const opcode = static_cast<IROpcode>(view.opcode());
    auto const operands = view.operands();

    // Check parent
    if (!inst->parent) {
        validator_add_error(v, IR_VALID_ORPHAN_INSTRUCTION, "instruction has no parent block", inst,
                            nullptr, nullptr);
        valid = false;
    }

    // Check opcode
    if (opcode > IR_COMMENT) {
        validator_add_error(v, IR_VALID_BAD_OPCODE, "invalid opcode value", inst, inst->parent,
                            nullptr);
        valid = false;
    }

    // Check operand requirements
    switch (opcode) {
        case IR_ADD:
        case IR_SUB:
        case IR_MUL:
        case IR_DIV:
        case IR_MOD:
        case IR_AND:
        case IR_OR:
        case IR_XOR:
        case IR_SHL:
        case IR_SHR:
        case IR_SAR:
        case IR_CMP_EQ:
        case IR_CMP_NE:
        case IR_CMP_LT:
        case IR_CMP_LE:
        case IR_CMP_GT:
        case IR_CMP_GE:
        case IR_LOG_AND:
        case IR_LOG_OR:
            // Binary ops need 2 operands
            if (operands.size() < 2) {
                validator_add_error(v, IR_VALID_MISSING_OPERAND,
                                    "binary operation requires 2 operands", inst, inst->parent,
                                    nullptr);
                valid = false;
            }
            break;

        case IR_NEG:
        case IR_NOT:
        case IR_LOG_NOT:
        case IR_CAST:
        case IR_TRUNC:
        case IR_ZEXT:
        case IR_SEXT:
        case IR_ITOF:
        case IR_FTOI:
        case IR_FTOF:
            // Unary ops need 1 operand
            if (operands.empty()) {
                validator_add_error(v, IR_VALID_MISSING_OPERAND,
                                    "unary operation requires 1 operand", inst, inst->parent,
                                    nullptr);
                valid = false;
            }
            break;

        case IR_BRANCH:
            // Branch needs condition and two targets
            if (!inst->branch.condition) {
                validator_add_error(v, IR_VALID_MISSING_OPERAND, "branch requires condition", inst,
                                    inst->parent, nullptr);
                valid = false;
            }
            if (!inst->branch.true_block || !inst->branch.false_block) {
                validator_add_error(v, IR_VALID_INVALID_BRANCH, "branch requires two target blocks",
                                    inst, inst->parent, nullptr);
                valid = false;
            }
            break;

        case IR_PHI:
            // Phi needs at least one incoming
            if (view.phi_values().empty()) {
                validator_add_error(v, IR_VALID_INVALID_PHI, "phi node has no incoming values",
                                    inst, inst->parent, nullptr);
                valid = false;
            }
            // Check incoming count matches predecessors
            if (inst->parent && view.phi_values().size() !=
                                    vj::IRBlockView{inst->parent}.predecessor_count()) {
                validator_add_error(v, IR_VALID_INVALID_PHI,
                                    "phi incoming count doesn't match predecessors", inst,
                                    inst->parent, nullptr);
                valid = false;
            }
            break;

        default:
            break;
    }

    // Type checking
    if (v->check_types) {
        // Binary arithmetic ops should have matching operand types
        if (opcode >= IR_ADD && opcode <= IR_MOD) {
            if (operands.size() >= 2 && operands[0] && operands[1]) {
                auto const t0 = vj::IRValueView{operands[0]}.type();
                auto const t1 = vj::IRValueView{operands[1]}.type();
                if (t0 && t1 && t0.kind() != t1.kind()) {
                    validator_add_error(v, IR_VALID_TYPE_MISMATCH, "operand types don't match",
                                        inst, inst->parent, nullptr);
                    valid = false;
                }
            }
        }
    }

    return valid;
}

bool ir_validate_block(IRValidator* v, const IRBasicBlock* block) {
    if (!block) {
        validator_add_error(v, IR_VALID_NULL_PTR, "null block", nullptr, nullptr, nullptr);
        return false;
    }

    bool valid = true;

    // Check parent
    if (!block->parent) {
        validator_add_error(v, IR_VALID_ORPHAN_BLOCK, "block has no parent function", nullptr,
                            block, nullptr);
        valid = false;
    }

    // Check for terminator
    if (!block->last_inst) {
        validator_add_error(v, IR_VALID_MISSING_TERMINATOR, "block has no instructions", nullptr,
                            block, block->parent);
        valid = false;
    } else if (!ir_is_terminator(block->last_inst)) {
        validator_add_error(v, IR_VALID_MISSING_TERMINATOR, "block doesn't end with terminator",
                            block->last_inst, block, block->parent);
        valid = false;
    }

    // Validate each instruction
    IRInstruction const* inst = block->first_inst;
    while (inst) {
        if (!ir_validate_instruction(v, inst)) {
            valid = false;
        }
        inst = inst->next;
    }

    return valid;
}

bool ir_validate_function(IRValidator* v, const IRFunction* func) {
    if (!func) {
        validator_add_error(v, IR_VALID_NULL_PTR, "null function", nullptr, nullptr, nullptr);
        return false;
    }

    bool valid = true;

    // Skip declarations
    if (func->is_declaration || func->is_external) {
        return true;
    }

    // Must have entry block
    if (!func->entry_block) {
        validator_add_error(v, IR_VALID_NULL_PTR, "function has no entry block", nullptr, nullptr,
                            func);
        valid = false;
    }

    // Validate each block
    IRBasicBlock const* block = func->first_block;
    while (block) {
        if (!ir_validate_block(v, block)) {
            valid = false;
        }
        block = block->next;
    }

    return valid;
}

bool ir_validate_module(IRValidator* v, const IRModule* module) {
    if (!module) {
        validator_add_error(v, IR_VALID_NULL_PTR, "null module", nullptr, nullptr, nullptr);
        return false;
    }

    bool valid = true;

    // Validate each function
    IRFunction const* func = module->first_function;
    while (func) {
        if (!ir_validate_function(v, func)) {
            valid = false;
        }
        func = func->next;
    }

    return valid;
}

void ir_validator_print_errors(const IRValidator* v, FILE* out) {
    if (!v || v->error_count == 0) {
        fprintf(out, "No validation errors\n");
        return;
    }

    fprintf(out, "Validation errors (%zu):\n", v->error_count);
    for (size_t i = 0; i < v->error_count; i++) {
        const IRValidationResult* r = &v->errors[i];
        fprintf(out, "  [%s] %s", ir_validation_error_string(r->error), r->message);

        if (r->function) {
            fprintf(out, " in @%s", r->function->name ? r->function->name : "?");
        }
        if (r->block) {
            fprintf(out, " at %%%s", r->block->name ? r->block->name : "?");
        }
        if (r->line > 0) {
            fprintf(out, " (line %u)", r->line);
        }
        fprintf(out, "\n");
    }
}

bool ir_validate_def_before_use(const IRInstruction* use_inst, const IRValue* value) {
    if (!use_inst || !value) {
        return false;
    }

    // Constants are always available
    auto const value_view = vj::IRValueView{value};
    if (value_view.is_constant()) {
        return true;
    }

    // Arguments are available at function entry
    if (value_view.kind() == vj::IRValueKindEnum::Argument) {
        return true;
    }

    // For registers, find the defining instruction
    if (value_view.is_register() && value_view.definition()) {
        IRInstruction const* def = value_view.definition().raw();

        // Same block: def must come before use
        if (def->parent == use_inst->parent) {
            IRInstruction const* it = def->parent->first_inst;
            bool seen_def = false;
            while (it) {
                if (it == def) {
                    seen_def = true;
                }
                if (it == use_inst) {
                    return seen_def;
                }
                it = it->next;
            }
        }

        // Different blocks: def's block must dominate use's block
        // (simplified check - would need full dominance info)
    }

    return true;  // Assume valid if we can't prove otherwise
}

bool ir_validate_ssa(IRValidator* v, const IRFunction* func) {
    if (!func) {
        return false;
    }

    bool valid = true;

    // Check that each register is defined exactly once
    // (simplified - full implementation would track all definitions)

    IRBasicBlock const* block = func->first_block;
    while (block) {
        IRInstruction const* inst = block->first_inst;
        while (inst) {
            // Check uses are defined
            for (size_t i = 0; i < inst->operand_count; i++) {
                if (inst->operands[i] &&
                    vj::IRValueView{inst->operands[i]}.is_register()) {
                    if (!ir_validate_def_before_use(inst, inst->operands[i])) {
                        validator_add_error(v, IR_VALID_USE_BEFORE_DEF, "use before definition",
                                            inst, block, func);
                        valid = false;
                    }
                }
            }
            inst = inst->next;
        }
        block = block->next;
    }

    return valid;
}

bool ir_validate_cfg(IRValidator* v, const IRFunction* func) {
    if (!func || !func->entry_block) {
        return false;
    }

    bool valid = true;

    // Check successor/predecessor consistency
    IRBasicBlock const* block = func->first_block;
    while (block) {
        // Each successor should have this block as predecessor
        for (size_t i = 0; i < block->succ_count; i++) {
            IRBasicBlock const* succ = block->successors[i];
            bool found = false;
            for (size_t j = 0; j < succ->pred_count; j++) {
                if (succ->predecessors[j] == block) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                validator_add_error(v, IR_VALID_INVALID_CFG,
                                    "successor doesn't list this as predecessor", nullptr, block,
                                    func);
                valid = false;
            }
        }
        block = block->next;
    }

    return valid;
}

}  // namespace vj::ir
