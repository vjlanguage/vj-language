#include "vj/l5.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/runtime/l5_impl.hpp"

#include "vj/ast.hpp"
using enum ASTTypeExprKind;

#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/crypto.hpp"
#include "vj/exceptions.hpp"
#include "vj/ir_builder.hpp"
#include "vj/linker.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/module.hpp"
#include "vj/native_codegen.hpp"
#include "vj/optimizer.hpp"
#include "vj/preprocessor.hpp"
#include "vj/platform.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/types.hpp"
#include "vj/vm.hpp"
#include "../utils/vj_alloc.hpp"

#if !defined(_WIN32)
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#if defined(__APPLE__)
#include <libproc.h>
#endif
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#else
#include <windows.h>
#include <aclapi.h>
#endif

#include <algorithm>
#include <chrono>
#include <atomic>
#include <array>
#include <cctype>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <new>
#include <limits>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace {

/* The current VM value/GC implementation owns process-wide object bookkeeping.
 * Keep L5 VM execution and owner destruction under one runtime gate until that
 * bookkeeping is made realm-local. This is a correctness boundary: without it,
 * concurrent L5 realms can corrupt the global object list during teardown. */
std::mutex g_l5_vm_runtime_mutex;

struct VjL5CapabilityImpl {
    VjL5Policy policy{};
    std::atomic<bool> revoked{false};
    std::mutex lifecycle_mutex;
    std::condition_variable lifecycle_changed;
    size_t active_operations = 0;
    bool destroying = false;
    struct VjL5TrustStoreImpl* trust_store = nullptr;
};

struct VjL5TrustStoreImpl {
    std::mutex mutex;
    std::condition_variable lifecycle_changed;
    std::unordered_map<std::string, bool> keys;
    size_t bound_capabilities = 0;
    bool destroying = false;
};

struct VjL5ArtifactStoreImpl;
struct VjL5ExecutionOwner {
    VjVM* vm = nullptr;
    VjL5ArtifactStoreImpl* store = nullptr;
    ~VjL5ExecutionOwner();
};

struct L5NativeStructField {
    std::string name;
    std::string type_name;
};

struct L5NativeStructSchema {
    uint32_t type_id = 0;
    std::vector<L5NativeStructField> fields;
};

struct VjL5ArtifactImpl {
    BCModule* module = nullptr;
    VjL5SourceMode mode = VJ_L5_SOURCE_EXPRESSION;
    std::string entry_name;
    uint64_t identity = 0;
    std::array<uint8_t, VJ_L5_ARTIFACT_DIGEST_SIZE> digest{};
    std::array<uint8_t, VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE> public_key{};
    std::array<uint8_t, VJ_L5_ARTIFACT_SIGNATURE_SIZE> signature{};
    bool has_signature = false;
    std::string native_source;
    bool native_scalar_expression = false;
    size_t native_arg_count = 0;
    std::vector<std::string> native_arg_types;
    std::vector<uint32_t> native_arg_type_ids;
    std::vector<L5NativeStructSchema> native_struct_schemas;
    std::string native_return_type;
    uint32_t native_return_type_id = 0;
    bool published = false;
    VjL5ArtifactStoreImpl* store = nullptr;
};

struct L5NativeModuleSignature {
    bool supported = false;
    bool struct_schemas_supported = true;
    std::vector<std::string> parameter_types;
    std::string return_type;
    std::vector<L5NativeStructSchema> struct_schemas;
};

const ASTFuncDecl* find_l5_entry_function(const ASTProgram* program,
                                          const std::string& entry_name) {
    if (!program) return nullptr;
    for (size_t index = 0; index < program->decl_count; ++index) {
        ASTDecl* declaration = program->declarations[index];
        if (!declaration) continue;
        if (declaration->type == DECL_EXPORT && declaration->as.export_decl &&
            declaration->as.export_decl->kind == EXPORT_DECLARATION) {
            declaration = declaration->as.export_decl->as.decl.declaration;
        }
        if (!declaration || declaration->type != DECL_FUNCTION) continue;
        const ASTFuncDecl& function = declaration->as.func;
        if (function.name && function.name_length == entry_name.size() &&
            std::memcmp(function.name, entry_name.data(), entry_name.size()) == 0) {
            return &function;
        }
    }
    return nullptr;
}

bool native_named_object_type_name(const std::string& type_name);
bool native_type_expr_name(const ASTTypeExpr* type_expr, std::string* type_name);

bool native_struct_field_type_name(const ASTStructFieldDecl& field,
                                   std::string* type_name) {
    if (!type_name) return false;
    if (field.type_expr) return native_type_expr_name(field.type_expr, type_name);
    if (!field.type_name || field.type_name_length == 0) return false;
    type_name->assign(field.type_name, field.type_name_length);
    return *type_name == "int" || *type_name == "float" || *type_name == "bool" ||
           *type_name == "string" || *type_name == "any" ||
           native_named_object_type_name(*type_name) ||
           (type_name->size() > 2 && type_name->front() == '[' && type_name->back() == ']');
}

void collect_l5_native_struct_schemas(const ASTProgram* program,
                                      L5NativeModuleSignature* signature) {
    if (!signature) return;
    signature->struct_schemas.clear();
    signature->struct_schemas_supported = true;
    if (!program) return;
    for (size_t index = 0; index < program->decl_count; ++index) {
        ASTDecl* declaration = program->declarations[index];
        if (!declaration) continue;
        if (declaration->type == DECL_EXPORT && declaration->as.export_decl &&
            declaration->as.export_decl->kind == EXPORT_DECLARATION) {
            declaration = declaration->as.export_decl->as.decl.declaration;
        }
        if (!declaration || declaration->type != DECL_STRUCT) continue;
        const ASTStructDecl& struct_decl = declaration->as.struct_decl;
        if (!struct_decl.name || struct_decl.name_length == 0 ||
            struct_decl.type_param_count > 0) {
            signature->struct_schemas_supported = false;
            continue;
        }
        L5NativeStructSchema schema;
        schema.type_id = vj_user_exception_type_id(struct_decl.name,
                                                   struct_decl.name_length);
        if (schema.type_id == 0) {
            signature->struct_schemas_supported = false;
            continue;
        }
        schema.fields.reserve(struct_decl.field_count);
        for (size_t field_index = 0; field_index < struct_decl.field_count; ++field_index) {
            const ASTStructFieldDecl& field = struct_decl.fields[field_index];
            std::string field_type;
            if (!field.name || field.name_length == 0 ||
                !native_struct_field_type_name(field, &field_type)) {
                signature->struct_schemas_supported = false;
                schema.fields.clear();
                break;
            }
            schema.fields.push_back(L5NativeStructField{
                std::string(field.name, field.name_length), std::move(field_type)});
        }
        signature->struct_schemas.push_back(std::move(schema));
    }
}

bool native_named_object_type_name(const std::string& type_name) {
    if (type_name.empty()) return false;
    if (type_name == "int" || type_name == "float" || type_name == "bool" ||
        type_name == "string" || type_name == "any" || type_name == "object") return false;
    for (size_t index = 0; index < type_name.size(); ++index) {
        const unsigned char ch = static_cast<unsigned char>(type_name[index]);
        if (!(std::isalnum(ch) || ch == '_' || ch == '.' || ch == ':')) return false;
    }
    return std::isalpha(static_cast<unsigned char>(type_name.front())) ||
           type_name.front() == '_';
}

bool native_type_expr_name(const ASTTypeExpr* type_expr, std::string* type_name) {
    if (!type_expr || !type_name) return false;
    if (type_expr->kind == AST_TYPE_PRIMITIVE || type_expr->kind == AST_TYPE_NAMED) {
        type_name->assign(type_expr->as.named.name, type_expr->as.named.length);
        return *type_name == "int" || *type_name == "float" ||
               *type_name == "bool" || *type_name == "string" || *type_name == "any" ||
               native_named_object_type_name(*type_name);
    }
    if (type_expr->kind != AST_TYPE_ARRAY || !type_expr->as.array.element_type) return false;
    std::string element_name;
    if (!native_type_expr_name(type_expr->as.array.element_type, &element_name)) return false;
    *type_name = "[" + element_name + "]";
    return true;
}

bool native_scalar_type_name(const ASTParam& parameter, std::string* type_name) {
    if (!type_name) return false;
    if (parameter.type_expr && (parameter.type_expr->kind == AST_TYPE_ARRAY ||
                                parameter.type_expr->kind == AST_TYPE_NAMED ||
                                parameter.type_expr->kind == AST_TYPE_PRIMITIVE)) {
        return native_type_expr_name(parameter.type_expr, type_name);
    }
    if (parameter.type_name && parameter.type_name_length > 0) {
        type_name->assign(parameter.type_name, parameter.type_name_length);
    } else {
        return false;
    }
    return *type_name == "int" || *type_name == "float" ||
           *type_name == "bool" || *type_name == "string" || *type_name == "any" ||
           native_named_object_type_name(*type_name) ||
           (type_name->size() > 2 && type_name->front() == '[' && type_name->back() == ']');
}

bool native_return_type_name(const ASTFuncDecl& function, std::string* type_name) {
    if (!type_name) return false;
    if (function.return_type_expr &&
        (function.return_type_expr->kind == AST_TYPE_ARRAY ||
         function.return_type_expr->kind == AST_TYPE_PRIMITIVE ||
         function.return_type_expr->kind == AST_TYPE_NAMED)) {
        return native_type_expr_name(function.return_type_expr, type_name);
    }
    if (function.return_type && function.return_type_length > 0) {
        type_name->assign(function.return_type, function.return_type_length);
    } else {
        return false;
    }
    return *type_name == "int" || *type_name == "float" ||
           *type_name == "bool" || *type_name == "string" || *type_name == "any" ||
           native_named_object_type_name(*type_name) ||
           (type_name->size() > 2 && type_name->front() == '[' && type_name->back() == ']');
}

uint32_t native_module_named_type_id(const BCModule* module, const std::string& type_name) {
    (void)module;
    return type_name.empty() ? 0 :
        vj_user_exception_type_id(type_name.data(), type_name.size());
}

void collect_l5_native_signature(const ASTProgram* program, const std::string& entry_name,
                                 L5NativeModuleSignature* signature) {
    if (!signature) return;
    signature->supported = false;
    signature->parameter_types.clear();
    signature->return_type.clear();
    signature->struct_schemas.clear();
    signature->struct_schemas_supported = true;
    collect_l5_native_struct_schemas(program, signature);
    const ASTFuncDecl* function = find_l5_entry_function(program, entry_name);
    if (!function || function->is_variadic || function->param_count > 8) return;
    if (!native_return_type_name(*function, &signature->return_type)) return;
    for (size_t index = 0; index < function->param_count; ++index) {
        std::string type_name;
        if (!native_scalar_type_name(function->params[index], &type_name)) return;
        signature->parameter_types.push_back(std::move(type_name));
    }
    signature->supported = true;
}

bool compute_artifact_digest(const BCModule* module, VjL5SourceMode mode,
                             const std::string& entry_name,
                             std::array<uint8_t, VJ_L5_ARTIFACT_DIGEST_SIZE>* digest) {
    if (!module || !digest) return false;
    size_t serialized_size = 0;
    uint8_t* serialized = bc_serialize(module, &serialized_size);
    if (!serialized) return false;
    std::vector<uint8_t> payload;
    payload.reserve(sizeof(uint32_t) * 2 + sizeof(uint64_t) +
                    entry_name.size() + serialized_size);
    auto append_u32 = [&payload](uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8) {
            payload.push_back(static_cast<uint8_t>(value >> shift));
        }
    };
    auto append_u64 = [&payload](uint64_t value) {
        for (unsigned shift = 0; shift < 64; shift += 8) {
            payload.push_back(static_cast<uint8_t>(value >> shift));
        }
    };
    append_u32(VJ_L5_ARTIFACT_SCHEMA_VERSION);
    append_u32(static_cast<uint32_t>(mode));
    append_u64(static_cast<uint64_t>(entry_name.size()));
    payload.insert(payload.end(), entry_name.begin(), entry_name.end());
    payload.insert(payload.end(), serialized, serialized + serialized_size);
    vj_heap_free(serialized);
    vj_sha256(payload.data(), payload.size(), digest->data());
    return true;
}

bool artifact_digest_matches(const VjL5ArtifactImpl* artifact) {
    if (!artifact || !artifact->module) return false;
    std::array<uint8_t, VJ_L5_ARTIFACT_DIGEST_SIZE> current{};
    return compute_artifact_digest(artifact->module, artifact->mode,
                                   artifact->entry_name, &current) &&
           current == artifact->digest;
}

bool artifact_signature_matches(const VjL5ArtifactImpl* artifact) {
    return artifact && artifact->has_signature && artifact_digest_matches(artifact) &&
           vj_ed25519_verify(artifact->signature.data(), artifact->digest.data(),
                             artifact->digest.size(), artifact->public_key.data());
}

bool is_native_entry_identifier(const std::string& name) {
    if (name.empty() || !(std::isalpha(static_cast<unsigned char>(name[0])) ||
                          name[0] == '_')) {
        return false;
    }
    for (size_t index = 1; index < name.size(); ++index) {
        const unsigned char ch = static_cast<unsigned char>(name[index]);
        if (!(std::isalnum(ch) || ch == '_')) return false;
    }
    return true;
}

bool native_module_entry_supported(const BCModule* module, const std::string& entry_name,
                                   bool allow_dynamic_return) {
    if (!module || entry_name.empty()) return false;
    const uint32_t function_index = bc_func_find(module, entry_name.c_str());
    if (function_index == UINT32_MAX || function_index >= module->func_table.count) {
        return false;
    }
    const BCFuncDef& function = module->func_table.functions[function_index];
    if ((function.flags & BC_FUNC_FLAG_VARARGS) != 0) {
        return false;
    }
    switch (function.return_type) {
        case BC_TYPE_NULL:
            return allow_dynamic_return;
        case BC_TYPE_BOOL:
        case BC_TYPE_I8:
        case BC_TYPE_I16:
        case BC_TYPE_I32:
        case BC_TYPE_I64:
        case BC_TYPE_F32:
        case BC_TYPE_F64:
        case BC_TYPE_STRING:
        case BC_TYPE_ARRAY:
        case BC_TYPE_OBJECT:
            return true;
        default:
            return false;
    }
}

bool native_entry_call_graph_supported(const BCModule* module, const std::string& entry_name) {
    if (!module || !module->code || entry_name.empty()) return false;
    const uint32_t entry_index = bc_func_find(module, entry_name.c_str());
    if (entry_index == UINT32_MAX || entry_index >= module->func_table.count) return false;
    std::vector<uint8_t> state(module->func_table.count, 0);
    std::function<bool(uint32_t)> visit = [&](uint32_t function_index) {
        if (function_index >= module->func_table.count) return false;
        if (state[function_index] == 1) return false;  // recursive call graph
        if (state[function_index] == 2) return true;
        state[function_index] = 1;
        const BCFuncDef& function = module->func_table.functions[function_index];
        if (static_cast<size_t>(function.code_offset) + function.code_size > module->code_size) {
            return false;
        }
        const size_t end = static_cast<size_t>(function.code_offset) + function.code_size;
        std::vector<int64_t> symbolic_stack;
        auto pop_symbolic = [&](size_t count) {
            if (symbolic_stack.size() < count) return false;
            symbolic_stack.resize(symbolic_stack.size() - count);
            return true;
        };
        for (size_t pc = function.code_offset; pc < end;) {
            const BCOpcode opcode = static_cast<BCOpcode>(module->code[pc]);
            const int operand_size = bc_opcode_operand_size(opcode);
            if (operand_size < 0 || pc + 1 + static_cast<size_t>(operand_size) > end) {
                return false;
            }
            if (opcode == BC_LOAD_GLOBAL || opcode == BC_LOAD_GLOBAL_W) {
                const size_t width = opcode == BC_LOAD_GLOBAL ? 2 : 4;
                if (static_cast<size_t>(operand_size) != width) return false;
                uint32_t constant_index = module->code[pc + 1] |
                    (static_cast<uint32_t>(module->code[pc + 2]) << 8);
                if (width == 4) {
                    constant_index = static_cast<uint32_t>(module->code[pc + 1]) |
                        (static_cast<uint32_t>(module->code[pc + 2]) << 8) |
                        (static_cast<uint32_t>(module->code[pc + 3]) << 16) |
                        (static_cast<uint32_t>(module->code[pc + 4]) << 24);
                }
                const BCConstant* constant = bc_const_get(module, constant_index);
                const char* name = constant ? bc_const_get_string(module, constant) : nullptr;
                const uint32_t target = name ? bc_func_find(module, name) : UINT32_MAX;
                symbolic_stack.push_back(target == UINT32_MAX ? -1 : target);
            } else if (opcode == BC_CALL_W) {
                if (operand_size < 4) return false;
                const uint32_t target = static_cast<uint32_t>(module->code[pc + 1]) |
                    (static_cast<uint32_t>(module->code[pc + 2]) << 8) |
                    (static_cast<uint32_t>(module->code[pc + 3]) << 16) |
                    (static_cast<uint32_t>(module->code[pc + 4]) << 24);
                const size_t argument_count = module->code[pc + 5];
                if (!pop_symbolic(argument_count)) return false;
                if (!visit(target)) return false;
                symbolic_stack.push_back(-1);
            } else if (opcode == BC_CALL) {
                const size_t argument_count = module->code[pc + 1];
                if (symbolic_stack.size() < argument_count + 1) return false;
                const size_t callee_index = symbolic_stack.size() - argument_count - 1;
                const int64_t target = symbolic_stack[callee_index];
                if (target < 0 || !pop_symbolic(argument_count + 1)) return false;
                if (!visit(static_cast<uint32_t>(target))) return false;
                symbolic_stack.push_back(-1);
            } else if (opcode == BC_CALL_NATIVE || opcode == BC_TAIL_CALL ||
                       opcode == BC_CALL_INTERFACE || opcode == BC_CLOSURE_NEW ||
                       opcode == BC_CLOSURE_CALL) {
                // Native, interface, closure, and unresolved tail dispatch
                // cannot be bounded by this artifact-local call graph.
                return false;
            } else {
                const int stack_effect = bc_opcode_stack_effect(opcode);
                if (stack_effect < -64 || stack_effect > 64) return false;
                if (stack_effect < 0 && !pop_symbolic(static_cast<size_t>(-stack_effect))) {
                    return false;
                }
                if (stack_effect > 0) {
                    symbolic_stack.insert(symbolic_stack.end(), static_cast<size_t>(stack_effect), -1);
                }
            }
            pc += 1 + static_cast<size_t>(operand_size);
        }
        state[function_index] = 2;
        return true;
    };
    return visit(entry_index);
}

bool native_registered_heap_pointer(const VjObj* candidate, VjObjType expected_type) {
    if (!candidate || (reinterpret_cast<uintptr_t>(candidate) % alignof(VjObj)) != 0) {
        return false;
    }
    return vj_gc_is_registered_object(candidate, expected_type);
}

bool native_is_string_value(const VjValue& value) {
    const uint64_t string_tag = QNAN | (static_cast<uint64_t>(VJ_TAG_STRING) << TAG_SHIFT);
    return (value.bits & (QNAN_TAG_MASK | TAG_MASK)) == string_tag &&
           native_registered_heap_pointer(
               reinterpret_cast<const VjObj*>(value.bits & PAYLOAD_MASK), VJ_OBJ_STRING);
}

bool native_is_array_value(const VjValue& value) {
    const uint64_t array_tag = QNAN | (static_cast<uint64_t>(VJ_TAG_ARRAY) << TAG_SHIFT);
    return (value.bits & (QNAN_TAG_MASK | TAG_MASK)) == array_tag &&
           native_registered_heap_pointer(
               reinterpret_cast<const VjObj*>(value.bits & PAYLOAD_MASK), VJ_OBJ_ARRAY);
}

bool native_is_object_value(const VjValue& value) {
    const uint64_t object_tag = QNAN | (static_cast<uint64_t>(VJ_TAG_OBJECT) << TAG_SHIFT);
    const uintptr_t pointer = static_cast<uintptr_t>(value.bits & PAYLOAD_MASK);
    if ((value.bits & (QNAN_TAG_MASK | TAG_MASK)) != object_tag || pointer == 0 ||
        (pointer % alignof(VjObj)) != 0) return false;
    return native_registered_heap_pointer(reinterpret_cast<const VjObj*>(pointer), VJ_OBJ_OBJECT);
}

constexpr size_t kL5NativeWireMaxDepth = 32;
constexpr size_t kL5NativeWireMaxArrayElements = 4096;

const L5NativeStructSchema* native_struct_schema_for_type(
    const std::vector<L5NativeStructSchema>* schemas, uint32_t type_id) {
    if (!schemas || type_id == 0) return nullptr;
    for (const L5NativeStructSchema& schema : *schemas) {
        if (schema.type_id == type_id) return &schema;
    }
    return nullptr;
}

bool native_argument_matches(const VjValue& value, const std::string& type_name,
                             uint32_t expected_type_id = 0, size_t depth = 0,
                             const std::vector<L5NativeStructSchema>* schemas = nullptr) {
    if (depth > kL5NativeWireMaxDepth) return false;
    if (type_name == "any") {
        return vj_is_null(value) || vj_is_bool(value) || vj_is_int(value) ||
               vj_is_double(value) || native_is_string_value(value) || native_is_array_value(value) ||
               native_is_object_value(value);
    }
    if (type_name == "int") return vj_is_int(value);
    if (type_name == "bool") return vj_is_bool(value);
    if (type_name == "float") return vj_is_int(value) || vj_is_double(value);
    if (type_name == "string") return native_is_string_value(value);
    if (type_name.size() > 2 && type_name.front() == '[' && type_name.back() == ']') {
        if (!native_is_array_value(value)) return false;
        const std::string element_type = type_name.substr(1, type_name.size() - 2);
        if (element_type.empty()) return false;
        VjArray* array = vj_as_array(value);
        if (!array || array->count > kL5NativeWireMaxArrayElements) return false;
        const uint32_t element_type_id = native_named_object_type_name(element_type)
            ? native_module_named_type_id(nullptr, element_type) : 0;
        for (size_t index = 0; index < array->count; ++index) {
            if (!native_argument_matches(vj_array_get(array, index), element_type,
                                          element_type_id, depth + 1, schemas)) return false;
        }
        return true;
    }
    if (native_named_object_type_name(type_name)) {
        if (!native_is_object_value(value)) return false;
        const VjObject* object = vj_as_object(value);
        if (!object || expected_type_id == 0 || object->type_id != expected_type_id) {
            return false;
        }
        const L5NativeStructSchema* schema = native_struct_schema_for_type(
            schemas, expected_type_id);
        if (!schemas) return true;
        if (!schema || object->field_count != schema->fields.size() ||
            !object->field_names || !object->fields) return false;
        for (const L5NativeStructField& field : schema->fields) {
            size_t matching_index = object->field_count;
            for (size_t index = 0; index < object->field_count; ++index) {
                const VjString* name = object->field_names[index];
                if (name && name->length == field.name.size() &&
                    std::memcmp(name->chars, field.name.data(), field.name.size()) == 0) {
                    if (matching_index != object->field_count) return false;
                    matching_index = index;
                }
            }
            if (matching_index == object->field_count) return false;
            const uint32_t field_type_id = native_named_object_type_name(field.type_name)
                ? native_module_named_type_id(nullptr, field.type_name) : 0;
            if (!native_argument_matches(object->fields[matching_index], field.type_name,
                                          field_type_id, depth + 1, schemas)) return false;
        }
        return true;
    }
    return false;
}

bool native_temp_path(std::string* path) {
    if (!path) return false;
#if defined(_WIN32)
    char buffer[L_tmpnam] = {};
    if (tmpnam_s(buffer, sizeof(buffer)) != 0) return false;
    *path = buffer;
    return true;
#else
    char pattern[] = "/tmp/vj-l5-native-XXXXXX";
    const int fd = mkstemp(pattern);
    if (fd < 0) return false;
    close(fd);
    unlink(pattern);
    *path = pattern;
    return true;
#endif
}

const char* native_worker_path() {
    const char* path = vj_platform_getenv("VJ_L5_NATIVE_WORKER_PATH");
    return path && path[0] != '\0' ? path : nullptr;
}

#if !defined(_WIN32)
uint64_t native_worker_rss_bytes(pid_t pid) {
#if defined(__APPLE__)
    struct rusage_info_v4 usage{};
    if (proc_pid_rusage(pid, RUSAGE_INFO_V4,
                        reinterpret_cast<rusage_info_t*>(&usage)) == 0) {
        return usage.ri_resident_size;
    }
#elif defined(__linux__)
    char path[64] = {};
    std::snprintf(path, sizeof(path), "/proc/%d/statm", static_cast<int>(pid));
    std::FILE* file = std::fopen(path, "r");
    unsigned long pages = 0;
    const long page_size = sysconf(_SC_PAGESIZE);
    if (file && std::fscanf(file, "%*lu %lu", &pages) == 1) {
        std::fclose(file);
        return page_size > 0 ? static_cast<uint64_t>(pages) * static_cast<uint64_t>(page_size) : 0;
    }
    if (file) std::fclose(file);
#else
    (void)pid;
#endif
    return 0;
}
#endif

constexpr uint64_t kL5NativeWireMaxBytes = 16ULL * 1024ULL * 1024ULL;

bool native_wire_temp_path(std::string* path) {
    if (!path) return false;
#if defined(_WIN32)
    char buffer[L_tmpnam] = {};
    if (tmpnam_s(buffer, sizeof(buffer)) != 0) return false;
    *path = buffer;
    std::FILE* file = std::fopen(path->c_str(), "wb");
    if (!file) return false;
    std::fclose(file);
    return true;
#else
    char pattern[] = "/tmp/vj-l5-wire-XXXXXX";
    const int fd = mkstemp(pattern);
    if (fd < 0) return false;
    close(fd);
    *path = pattern;
    return true;
#endif
}

bool native_wire_write_u64(std::FILE* file, uint64_t value) {
    uint8_t bytes[8]{};
    for (unsigned index = 0; index < 8; ++index) {
        bytes[index] = static_cast<uint8_t>(value >> (index * 8));
    }
    return std::fwrite(bytes, 1, sizeof(bytes), file) == sizeof(bytes);
}

bool native_wire_set_cancel_flag(const std::string& path, uint8_t value) {
    std::FILE* file = std::fopen(path.c_str(), "r+b");
    if (!file) return false;
    const bool ok = std::fwrite(&value, 1, 1, file) == 1 && std::fflush(file) == 0;
    return std::fclose(file) == 0 && ok;
}

bool native_wire_read_u64(std::FILE* file, uint64_t* value) {
    if (!file || !value) return false;
    uint8_t bytes[8]{};
    if (std::fread(bytes, 1, sizeof(bytes), file) != sizeof(bytes)) return false;
    *value = 0;
    for (unsigned index = 0; index < 8; ++index) {
        *value |= static_cast<uint64_t>(bytes[index]) << (index * 8);
    }
    return true;
}

bool native_wire_scalar_value_supported(const VjValue& value) {
    if (vj_is_double(value) || vj_is_null(value) || vj_is_bool(value)) return true;
    const uint64_t immediate_int_tag = QNAN | (static_cast<uint64_t>(VJ_TAG_INT) << TAG_SHIFT);
    return (value.bits & (QNAN_TAG_MASK | TAG_MASK)) == immediate_int_tag;
}

bool native_wire_value_payload_size(const VjValue& value, uint64_t* size, size_t depth) {
    if (!size || depth > kL5NativeWireMaxDepth || vj_is_function(value) ||
        vj_is_closure(value)) return false;
    if (native_is_string_value(value)) {
        const VjString* string = vj_as_string(value);
        if (!string || string->length > kL5NativeWireMaxBytes) return false;
        *size = string->length;
        return true;
    }
    if (!native_is_array_value(value)) {
        if (native_is_object_value(value)) {
            const VjObject* object = vj_as_object(value);
            if (!object || object->field_count > kL5NativeWireMaxArrayElements) return false;
            uint64_t total = 2 * sizeof(uint64_t);
            for (size_t index = 0; index < object->field_count; ++index) {
                const VjString* name = object->field_names ? object->field_names[index] : nullptr;
                const uint64_t name_size = name ? name->length : 0;
                uint64_t field_size = 0;
                if (!native_wire_value_payload_size(object->fields[index], &field_size, depth + 1) ||
                    name_size > kL5NativeWireMaxBytes || total > kL5NativeWireMaxBytes ||
                    kL5NativeWireMaxBytes - total < 24 + name_size ||
                    field_size > kL5NativeWireMaxBytes - total - 24 - name_size) return false;
                total += 24 + name_size + field_size;
            }
            *size = total;
            return true;
        }
        if (!native_wire_scalar_value_supported(value)) return false;
        *size = sizeof(uint64_t);
        return true;
    }
    const VjArray* array = vj_as_array(value);
    if (!array || array->count > kL5NativeWireMaxArrayElements) return false;
    uint64_t total = sizeof(uint64_t);
    for (size_t index = 0; index < array->count; ++index) {
        const VjValue element = vj_array_get(const_cast<VjArray*>(array), index);
        uint64_t element_size = 0;
        if (!native_wire_value_payload_size(element, &element_size, depth + 1) ||
            total > kL5NativeWireMaxBytes ||
            kL5NativeWireMaxBytes - total < 16 ||
            element_size > kL5NativeWireMaxBytes - total - 16) return false;
        total += 16 + element_size;
    }
    *size = total;
    return true;
}

bool native_wire_write_value_payload(std::FILE* file, const VjValue& value, size_t depth) {
    if (!file || depth > kL5NativeWireMaxDepth) return false;
    if (native_is_string_value(value)) {
        const VjString* string = vj_as_string(value);
        return string && std::fwrite(string->chars, 1, string->length, file) == string->length;
    }
    if (!native_is_array_value(value)) {
        if (native_is_object_value(value)) {
            const VjObject* object = vj_as_object(value);
            if (!object || !native_wire_write_u64(file, object->obj.type == VJ_OBJ_OBJECT
                                                   ? object->type_id : 0) ||
                !native_wire_write_u64(file, object->field_count)) return false;
            for (size_t index = 0; index < object->field_count; ++index) {
                const VjString* name = object->field_names ? object->field_names[index] : nullptr;
                const uint64_t name_size = name ? name->length : 0;
                const uint8_t kind = native_is_array_value(object->fields[index]) ? 2 :
                    (native_is_string_value(object->fields[index]) ? 1 :
                     (native_is_object_value(object->fields[index]) ? 3 : 0));
                uint64_t field_size = 0;
                if (!native_wire_value_payload_size(object->fields[index], &field_size, depth + 1) ||
                    !native_wire_write_u64(file, name_size) ||
                    (name_size > 0 && std::fwrite(name->chars, 1, name_size, file) != name_size) ||
                    std::fwrite(&kind, 1, 1, file) != 1) return false;
                uint8_t padding[7]{};
                if (std::fwrite(padding, 1, sizeof(padding), file) != sizeof(padding) ||
                    !native_wire_write_u64(file, field_size) ||
                    !native_wire_write_value_payload(file, object->fields[index], depth + 1)) return false;
            }
            return true;
        }
        return native_wire_scalar_value_supported(value) &&
               std::fwrite(&value.bits, 1, sizeof(value.bits), file) == sizeof(value.bits);
    }
    const VjArray* array = vj_as_array(value);
    if (!array || !native_wire_write_u64(file, array->count)) return false;
    for (size_t index = 0; index < array->count; ++index) {
        const VjValue element = vj_array_get(const_cast<VjArray*>(array), index);
        uint64_t element_size = 0;
        if (!native_wire_value_payload_size(element, &element_size, depth + 1)) return false;
        const uint8_t kind = native_is_array_value(element) ? 2 :
            (native_is_string_value(element) ? 1 : (native_is_object_value(element) ? 3 : 0));
        uint8_t padding[7]{};
        if (std::fwrite(&kind, 1, 1, file) != 1 ||
            std::fwrite(padding, 1, sizeof(padding), file) != sizeof(padding) ||
            !native_wire_write_u64(file, element_size) ||
            !native_wire_write_value_payload(file, element, depth + 1)) return false;
    }
    return true;
}

bool native_write_argument_wire(const std::string& path, const VjValue* args,
                                size_t arg_count) {
    if (arg_count > 8 || (arg_count > 0 && !args)) return false;
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    const char magic[] = "VJL5ARG1";
    uint8_t count = static_cast<uint8_t>(arg_count);
    uint8_t padding[7]{};
    bool ok = std::fwrite(magic, 1, 8, file) == 8 &&
              std::fwrite(&count, 1, 1, file) == 1 &&
              std::fwrite(padding, 1, sizeof(padding), file) == sizeof(padding);
    uint64_t total = 0;
    for (size_t index = 0; ok && index < arg_count; ++index) {
        uint8_t kind = native_is_array_value(args[index]) ? 2 :
            (native_is_string_value(args[index]) ? 1 : (native_is_object_value(args[index]) ? 3 : 0));
        uint8_t entry_padding[7]{};
        uint64_t length = sizeof(uint64_t);
        if (!native_wire_value_payload_size(args[index], &length, 0)) ok = false;
        if (total > kL5NativeWireMaxBytes - length) {
            ok = false;
            break;
        }
        total += length;
        ok = std::fwrite(&kind, 1, 1, file) == 1 &&
             std::fwrite(entry_padding, 1, sizeof(entry_padding), file) == sizeof(entry_padding) &&
             native_wire_write_u64(file, length);
        if (ok) ok = native_wire_write_value_payload(file, args[index], 0);
    }
    ok = ok && std::fclose(file) == 0;
    return ok;
}

bool native_adopt_string_result(const std::vector<char>& bytes,
                                VjL5ExecutionResult* result);

bool native_read_wire_value(std::FILE* file, uint8_t kind, uint64_t length,
                            size_t depth, VjValue* value) {
    if (!file || !value || depth > kL5NativeWireMaxDepth ||
        length > kL5NativeWireMaxBytes) return false;
    if (kind == 0) {
        return length == sizeof(uint64_t) &&
               std::fread(&value->bits, 1, sizeof(value->bits), file) == sizeof(value->bits) &&
               native_wire_scalar_value_supported(*value);
    }
    if (kind == 1) {
        std::vector<char> bytes(static_cast<size_t>(length));
        if (std::fread(bytes.data(), 1, bytes.size(), file) != bytes.size()) return false;
        VjString* string = vj_string_new(bytes.data(), bytes.size());
        if (!string) return false;
        *value = vj_value_string(string);
        return true;
    }
    if (kind == 3) {
        if (length < 2 * sizeof(uint64_t)) return false;
        uint64_t type_id = 0;
        uint64_t count = 0;
        if (!native_wire_read_u64(file, &type_id) || !native_wire_read_u64(file, &count) ||
            count > kL5NativeWireMaxArrayElements) return false;
        uint64_t consumed = 2 * sizeof(uint64_t);
        VjObject* object = vj_object_new(static_cast<uint32_t>(type_id), static_cast<size_t>(count));
        if (!object) return false;
        for (uint64_t index = 0; index < count; ++index) {
            uint64_t name_length = 0;
            if (!native_wire_read_u64(file, &name_length) || length < consumed ||
                length - consumed < 24 || name_length > length - consumed - 24) return false;
            std::vector<char> name(static_cast<size_t>(name_length));
            if (std::fread(name.data(), 1, name.size(), file) != name.size()) return false;
            consumed += 8 + name_length;
            uint8_t field_kind = 0;
            uint8_t padding[7]{};
            uint64_t field_length = 0;
            if (std::fread(&field_kind, 1, 1, file) != 1 ||
                std::fread(padding, 1, sizeof(padding), file) != sizeof(padding) ||
                !native_wire_read_u64(file, &field_length) || length < consumed ||
                length - consumed < 16 || field_length > length - consumed - 16) return false;
            consumed += 16 + field_length;
            VjValue field{};
            if (!native_read_wire_value(file, field_kind, field_length, depth + 1, &field)) return false;
            if (name_length > 0) {
                VjString* field_name = vj_string_new(name.data(), name.size());
                if (!field_name) return false;
                vj_object_set_field_name(object, static_cast<size_t>(index), field_name);
            }
            object->fields[index] = field;
        }
        if (consumed != length) return false;
        *value = vj_value_object(object);
        return true;
    }
    if (kind != 2 || length < sizeof(uint64_t)) return false;
    uint64_t count = 0;
    if (!native_wire_read_u64(file, &count) || count > kL5NativeWireMaxArrayElements) return false;
    uint64_t consumed = sizeof(uint64_t);
    VjArray* array = vj_array_new(static_cast<size_t>(count));
    if (!array) return false;
    for (uint64_t index = 0; index < count; ++index) {
        uint8_t element_kind = 0;
        uint8_t padding[7]{};
        uint64_t element_length = 0;
        if (std::fread(&element_kind, 1, 1, file) != 1 ||
            std::fread(padding, 1, sizeof(padding), file) != sizeof(padding) ||
            !native_wire_read_u64(file, &element_length) ||
            length < consumed || length - consumed < 16 ||
            element_length > length - consumed - 16) return false;
        consumed += 16 + element_length;
        VjValue element{};
        if (!native_read_wire_value(file, element_kind, element_length, depth + 1, &element)) {
            return false;
        }
        vj_array_push(array, element);
    }
    if (consumed != length) return false;
    *value = vj_value_array(array);
    return true;
}

bool native_adopt_array_result(const std::vector<VjValue>& values,
                               VjL5ExecutionResult* result) {
    if (!result || values.size() > 4096) return false;
    std::lock_guard<std::mutex> lock(g_l5_vm_runtime_mutex);
    VjVMConfig config = vj_vm_default_config();
    config.enable_debug = true;
    config.suppress_errors = true;
    VjVM* vm = vj_vm_create_with_config(&config);
    if (!vm) return false;
    VjArray* array = vj_array_new(values.size());
    if (!array) {
        vj_vm_destroy(vm);
        return false;
    }
    for (const VjValue& value : values) vj_array_push(array, value);
    const VjValue result_value = vj_value_array(array);
    vm->returned_roots = static_cast<VjValue*>(vj_heap_alloc(sizeof(VjValue)));
    if (!vm->returned_roots) {
        vj_vm_destroy(vm);
        return false;
    }
    vm->returned_root_capacity = 1;
    vm->returned_root_count = 1;
    vm->returned_roots[0] = result_value;
    auto* owner = new (std::nothrow) VjL5ExecutionOwner{vm, nullptr};
    if (!owner) {
        vj_vm_release_returned_value(vm, result_value);
        vj_vm_destroy(vm);
        return false;
    }
    result->value = result_value;
    result->owner = owner;
    return true;
}

bool native_adopt_value_result(const VjValue& value, VjL5ExecutionResult* result) {
    if (!result) return false;
    std::lock_guard<std::mutex> lock(g_l5_vm_runtime_mutex);
    VjVMConfig config = vj_vm_default_config();
    config.enable_debug = true;
    config.suppress_errors = true;
    VjVM* vm = vj_vm_create_with_config(&config);
    if (!vm) return false;
    vm->returned_roots = static_cast<VjValue*>(vj_heap_alloc(sizeof(VjValue)));
    if (!vm->returned_roots) {
        vj_vm_destroy(vm);
        return false;
    }
    vm->returned_root_capacity = 1;
    vm->returned_root_count = 1;
    vm->returned_roots[0] = value;
    auto* owner = new (std::nothrow) VjL5ExecutionOwner{vm, nullptr};
    if (!owner) {
        vj_vm_release_returned_value(vm, value);
        vj_vm_destroy(vm);
        return false;
    }
    result->value = value;
    result->owner = owner;
    return true;
}

bool native_read_result_wire(const std::string& path, size_t max_output_bytes,
                             uint64_t max_instructions,
                             VjL5ExecutionResult* result) {
    if (!result) return false;
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) return false;
    char magic[8]{};
    uint8_t kind = 0;
    uint8_t padding[7]{};
    uint64_t length = 0;
    bool ok = std::fread(magic, 1, sizeof(magic), file) == sizeof(magic) &&
              std::memcmp(magic, "VJL5RES2", sizeof(magic)) == 0 &&
              std::fread(&kind, 1, 1, file) == 1 &&
              std::fread(padding, 1, sizeof(padding), file) == sizeof(padding) &&
              native_wire_read_u64(file, &result->instructions_executed) &&
              native_wire_read_u64(file, &length);
    if (!ok || result->instructions_executed > max_instructions ||
        length > kL5NativeWireMaxBytes || length > max_output_bytes) {
        std::fclose(file);
        return false;
    }
    if (kind == 0 && length == sizeof(uint64_t)) {
        VjValue value{};
        ok = std::fread(&value.bits, 1, sizeof(value.bits), file) == sizeof(value.bits) &&
             native_wire_scalar_value_supported(value);
        if (ok) result->value = value;
    } else if (kind == 1) {
        std::vector<char> bytes(static_cast<size_t>(length));
        ok = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size() &&
             native_adopt_string_result(bytes, result);
    } else if (kind == 2) {
        VjValue value{};
        ok = native_read_wire_value(file, kind, length, 0, &value);
        if (ok && vj_is_array(value)) {
            const VjArray* array = vj_as_array(value);
            std::vector<VjValue> values;
            values.reserve(array->count);
            for (size_t index = 0; index < array->count; ++index) {
                values.push_back(vj_array_get(const_cast<VjArray*>(array), index));
            }
            ok = native_adopt_array_result(values, result);
        } else {
            ok = false;
        }
    } else if (kind == 3) {
        VjValue value{};
        ok = native_read_wire_value(file, kind, length, 0, &value);
        if (ok && native_is_object_value(value)) {
            ok = native_adopt_value_result(value, result);
        } else {
            ok = false;
        }
    } else {
        ok = false;
    }
    if (ok) ok = std::fgetc(file) == EOF;
    std::fclose(file);
    return ok;
}

#if defined(_WIN32)
std::string native_windows_quote_argument(const std::string& argument) {
    std::string quoted;
    quoted.reserve(argument.size() + 2);
    quoted.push_back('"');
    size_t backslashes = 0;
    for (const char ch : argument) {
        if (ch == '\\') {
            ++backslashes;
            continue;
        }
        if (ch == '"') {
            quoted.append(backslashes * 2 + 1, '\\');
            quoted.push_back('"');
            backslashes = 0;
            continue;
        }
        quoted.append(backslashes, '\\');
        backslashes = 0;
        quoted.push_back(ch);
    }
    quoted.append(backslashes * 2, '\\');
    quoted.push_back('"');
    return quoted;
}

bool native_execute_windows_worker(const VjL5ArtifactImpl* artifact,
                                   const VjValue* args, size_t arg_count,
                                   uint64_t max_memory_bytes, uint64_t max_wall_time_ms,
                                   uint64_t max_instructions, uint64_t max_allocations,
                                   size_t max_output_bytes,
                                   const char* worker,
                                   const std::string& output_path,
                                   const std::atomic<bool>* revoke_flag,
                                   VjL5ExecutionResult* result) {
    if (!artifact || !worker || !result) return false;
    std::string input_path;
    std::string result_path;
    std::string cancel_path;
    auto cleanup = [&]() {
        if (!input_path.empty()) std::remove(input_path.c_str());
        if (!result_path.empty()) std::remove(result_path.c_str());
        if (!cancel_path.empty()) std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
    };
    if (!native_wire_temp_path(&input_path) || !native_wire_temp_path(&result_path) ||
        !native_wire_temp_path(&cancel_path) || !native_wire_set_cancel_flag(cancel_path, 0) ||
        !native_write_argument_wire(input_path, args, arg_count)) {
        result->code = VJ_L5_ERROR_RUNTIME;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker wire setup failed");
        cleanup();
        return false;
    }
    const bool native_returns_array = artifact->native_return_type.size() > 2 &&
        artifact->native_return_type.front() == '[' && artifact->native_return_type.back() == ']';
    std::vector<std::string> arguments = {
        worker, output_path, std::to_string(max_memory_bytes), std::to_string(max_wall_time_ms),
        std::to_string(arg_count), std::to_string(max_instructions),
        std::to_string(max_allocations),
        native_returns_array ? "2" : (artifact->native_return_type == "string" ? "1" : "0"),
        input_path, result_path, cancel_path};
    std::string command_line;
    for (const std::string& argument : arguments) {
        if (!command_line.empty()) command_line.push_back(' ');
        command_line += native_windows_quote_argument(argument);
    }
    std::vector<char> command_buffer(command_line.begin(), command_line.end());
    command_buffer.push_back('\0');
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessA(nullptr, command_buffer.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process)) {
        result->code = VJ_L5_ERROR_RUNTIME;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker spawn failed");
        cleanup();
        return false;
    }
    HANDLE job = CreateJobObjectA(nullptr, nullptr);
    if (!job) {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, INFINITE);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        cleanup();
        result->code = VJ_L5_ERROR_RUNTIME;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker isolation setup failed");
        return false;
    }
    if (max_memory_bytes > 0) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.ProcessMemoryLimit = static_cast<SIZE_T>(max_memory_bytes);
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY;
        if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation,
                                      &limits, sizeof(limits)) ||
            !AssignProcessToJobObject(job, process.hProcess)) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, INFINITE);
            CloseHandle(job);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            cleanup();
            result->code = VJ_L5_ERROR_RUNTIME;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 native worker isolation setup failed");
            return false;
        }
    }
    bool revoked = false;
    bool cancel_requested = false;
    bool timed_out = false;
    uint64_t cancel_deadline_ms = 0;
    const uint64_t started_ms = vj_platform_get_time_ms();
    for (;;) {
        const DWORD wait_result = WaitForSingleObject(process.hProcess, 1);
        if (wait_result == WAIT_OBJECT_0) break;
        if (wait_result == WAIT_FAILED) break;
        if (vj_platform_get_time_ms() - started_ms >= max_wall_time_ms + 1000) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, INFINITE);
            timed_out = true;
            break;
        }
        if (revoke_flag && revoke_flag->load(std::memory_order_acquire)) {
            revoked = true;
            if (!cancel_requested) {
                cancel_requested = native_wire_set_cancel_flag(cancel_path, 1);
                cancel_deadline_ms = vj_platform_get_time_ms() + 500;
            }
            if (!cancel_requested || vj_platform_get_time_ms() >= cancel_deadline_ms) {
                TerminateProcess(process.hProcess, 1);
                WaitForSingleObject(process.hProcess, INFINITE);
                break;
            }
        }
        std::this_thread::yield();
    }
    if (!revoked && revoke_flag && revoke_flag->load(std::memory_order_acquire)) {
        revoked = true;
    }
    DWORD exit_code = 1;
    GetExitCodeProcess(process.hProcess, &exit_code);
    CloseHandle(job);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    if (revoked) {
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message),
                      exit_code == 77
                          ? "L5 native worker stopped after cooperative cancellation"
                          : "L5 native worker stopped after capability revocation");
        cleanup();
        return false;
    }
    if (timed_out) {
        result->code = VJ_L5_ERROR_TIME_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker exceeded its wall-time budget");
        cleanup();
        return false;
    }
    if (exit_code == 73) {
        result->code = VJ_L5_ERROR_MEMORY_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker exceeded its memory budget");
        cleanup();
        return false;
    }
    if (exit_code == 76) {
        result->code = VJ_L5_ERROR_ALLOCATION_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker exceeded its allocation budget");
        cleanup();
        return false;
    }
    if (exit_code == 77) {
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker stopped after cooperative cancellation");
        cleanup();
        return false;
    }
    if (exit_code != 0 ||
        !native_read_result_wire(result_path, max_output_bytes, max_instructions, result) ||
        !native_argument_matches(result->value, artifact->native_return_type,
                                 artifact->native_return_type_id, 0,
                                 &artifact->native_struct_schemas)) {
        // Result decoding may already have adopted a heap-backed value before
        // schema validation rejects it. Release that owner on every failure
        // path so malformed worker output cannot escape or leak.
        vj::runtime::vj_l5_execution_result_release_impl(result);
        result->code = VJ_L5_ERROR_RUNTIME;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker failed before publishing a valid result (status=%lu)",
                      static_cast<unsigned long>(exit_code));
        cleanup();
        return false;
    }
    result->code = VJ_L5_ERROR_NONE;
    cleanup();
    return true;
}
#endif

bool native_execute_scalar_expression(const VjL5ArtifactImpl* artifact,
                                      const VjValue* args,
                                      size_t arg_count,
                                      uint64_t max_memory_bytes,
                                      uint64_t max_wall_time_ms,
                                      uint64_t max_instructions,
                                      uint64_t max_allocations,
                                      size_t max_output_bytes,
                                      const std::atomic<bool>* revoke_flag,
                                      VjL5ExecutionResult* result) {
    if (!artifact || !artifact->native_scalar_expression || artifact->native_source.empty()) {
        return false;
    }
    const uint64_t started_ms = vj_platform_get_time_ms();
    if (revoke_flag && revoke_flag->load(std::memory_order_acquire)) {
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native compilation cancelled after capability revocation");
        return false;
    }
    std::string output_path;
    if (!native_temp_path(&output_path)) {
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native temporary output allocation failed");
        result->code = VJ_L5_ERROR_RUNTIME;
        return false;
    }
    NativeCompiler* compiler = native_compiler_create();
    if (!compiler) {
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native backend is unavailable");
        result->code = VJ_L5_ERROR_POLICY_DENIED;
        return false;
    }
    NativeCompileOptions options = native_compiler_default_options();
    options.platform = NATIVE_PLATFORM_HOST;
    options.output_type = NATIVE_OUTPUT_SHARED_LIB;
    options.output_path = output_path.c_str();
    options.exact_instruction_budget = true;
    options.retain_l5_worker_wire_abi = true;
    // Pure scalar expressions must not inherit the process-wide native ABI.
    // The backend is configured to omit those declarations when this is false.
    /* Every native L5 artifact carries the budget tick ABI. This keeps the
     * worker's execution accounting independent of the source signature. */
    options.link_vj_runtime = true;
    options.pic = true;
    options.pie = false;
    options.entry_point = nullptr;
    native_compiler_set_options(compiler, &options);
    NativeCompileResult compiled = native_compile_string(
        compiler, artifact->native_source.c_str(), "<l5-native-expression>");
    native_compiler_destroy(compiler);
    const uint64_t compile_elapsed_ms = vj_platform_get_time_ms() - started_ms;
    if (revoke_flag && revoke_flag->load(std::memory_order_acquire)) {
        native_compile_result_free(&compiled);
        std::remove(output_path.c_str());
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native compilation cancelled after capability revocation");
        return false;
    }
    if (compile_elapsed_ms >= max_wall_time_ms) {
        native_compile_result_free(&compiled);
        std::remove(output_path.c_str());
        result->code = VJ_L5_ERROR_TIME_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native compilation exceeded its wall-time budget");
        return false;
    }
    if (!compiled.success) {
        std::snprintf(result->message, sizeof(result->message), "%s",
                      compiled.error_message ? compiled.error_message :
                      "L5 native expression compilation failed");
        result->code = VJ_L5_ERROR_RUNTIME;
        native_compile_result_free(&compiled);
        std::remove(output_path.c_str());
        return false;
    }

    const char* worker = native_worker_path();
    if (!worker) {
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker path is not configured");
        result->code = VJ_L5_ERROR_POLICY_DENIED;
        native_compile_result_free(&compiled);
        std::remove(output_path.c_str());
        return false;
    }
#if defined(_WIN32)
    const bool windows_worker_ok = native_execute_windows_worker(
        artifact, args, arg_count, max_memory_bytes, max_wall_time_ms,
        max_instructions, max_allocations, max_output_bytes, worker, output_path,
        revoke_flag, result);
    native_compile_result_free(&compiled);
    std::remove(output_path.c_str());
    return windows_worker_ok;
#else
    std::string input_path;
    std::string result_path;
    std::string cancel_path;
    if (!native_wire_temp_path(&input_path) || !native_wire_temp_path(&result_path) ||
        !native_wire_temp_path(&cancel_path) ||
        !native_wire_set_cancel_flag(cancel_path, 0) ||
        !native_write_argument_wire(input_path, args, arg_count)) {
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker wire setup failed");
        result->code = VJ_L5_ERROR_RUNTIME;
        if (!input_path.empty()) std::remove(input_path.c_str());
        if (!result_path.empty()) std::remove(result_path.c_str());
        if (!cancel_path.empty()) std::remove(cancel_path.c_str());
        native_compile_result_free(&compiled);
        std::remove(output_path.c_str());
        return false;
    }
    const std::string max_memory = std::to_string(max_memory_bytes);
    const std::string max_wall_time = std::to_string(max_wall_time_ms);
    std::vector<std::string> argument_storage;
    argument_storage.reserve(11);
    argument_storage.emplace_back(worker);
    argument_storage.emplace_back(output_path);
    argument_storage.emplace_back(max_memory);
    argument_storage.emplace_back(max_wall_time);
    argument_storage.emplace_back(std::to_string(arg_count));
    argument_storage.emplace_back(std::to_string(max_instructions));
    argument_storage.emplace_back(std::to_string(max_allocations));
    const bool native_returns_array = artifact->native_return_type.size() > 2 &&
        artifact->native_return_type.front() == '[' && artifact->native_return_type.back() == ']';
    argument_storage.emplace_back(native_returns_array ? "2" :
                                  (artifact->native_return_type == "string" ? "1" : "0"));
    argument_storage.emplace_back(input_path);
    argument_storage.emplace_back(result_path);
    argument_storage.emplace_back(cancel_path);
    std::vector<char*> worker_argv;
    worker_argv.reserve(argument_storage.size() + 1);
    for (std::string& argument : argument_storage) {
        worker_argv.push_back(argument.data());
    }
    worker_argv.push_back(nullptr);
    pid_t pid = 0;
    const int spawn_result = posix_spawn(&pid, worker, nullptr, nullptr, worker_argv.data(), environ);
    if (spawn_result != 0) {
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker spawn failed");
        result->code = VJ_L5_ERROR_RUNTIME;
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    int status = 0;
    bool timed_out = false;
    bool memory_exceeded = false;
    bool revoked = false;
    bool cancel_requested = false;
    uint64_t cancel_deadline_ms = 0;
    /* Process creation and dyld startup are host overhead outside the scalar
     * body budget. Keep a bounded grace period while the worker's CPU rlimit
     * still covers the worker itself. */
    const uint64_t remaining_ms = max_wall_time_ms - compile_elapsed_ms;
    const uint64_t worker_timeout_ms = remaining_ms > UINT64_MAX - 1000
        ? UINT64_MAX : remaining_ms + 1000;
    for (;;) {
        const pid_t waited = waitpid(pid, &status, WNOHANG);
        if (waited == pid) break;
        if (waited < 0 && errno != EINTR) break;
        if (revoke_flag && revoke_flag->load(std::memory_order_acquire)) {
            revoked = true;
            if (!cancel_requested) {
                cancel_requested = native_wire_set_cancel_flag(cancel_path, 1);
                /* Give a started worker a bounded grace period to observe the
                 * shared cancellation byte and exit through the cooperative
                 * protocol before the parent escalates to SIGKILL. */
                cancel_deadline_ms = vj_platform_get_time_ms() + 500;
            }
            if (!cancel_requested || vj_platform_get_time_ms() >= cancel_deadline_ms) {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                break;
            }
        }
        if (max_memory_bytes > 0 && native_worker_rss_bytes(pid) > max_memory_bytes) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            memory_exceeded = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if (!revoked && vj_platform_get_time_ms() - started_ms >= worker_timeout_ms) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            timed_out = true;
            break;
        }
    }
    if (!revoked && revoke_flag && revoke_flag->load(std::memory_order_acquire)) {
        revoked = true;
    }
    if (revoked) {
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message),
                      WIFEXITED(status) && WEXITSTATUS(status) == 77
                          ? "L5 native worker stopped after cooperative cancellation"
                          : "L5 native worker stopped after capability revocation");
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    if (timed_out) {
        result->code = VJ_L5_ERROR_TIME_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker exceeded its wall-time budget");
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    if (memory_exceeded || (WIFEXITED(status) && WEXITSTATUS(status) == 73)) {
        result->code = VJ_L5_ERROR_MEMORY_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker exceeded its memory budget");
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 77) {
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker stopped after cooperative cancellation");
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 76) {
        result->code = VJ_L5_ERROR_ALLOCATION_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker exceeded its allocation budget");
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    if (WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT) {
        result->code = VJ_L5_ERROR_INSTRUCTION_LIMIT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native instruction budget exceeded");
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0 ||
        !native_read_result_wire(result_path, max_output_bytes, max_instructions, result) ||
        !native_argument_matches(result->value, artifact->native_return_type,
                                 artifact->native_return_type_id, 0,
                                 &artifact->native_struct_schemas)) {
        // Result decoding may already have adopted a heap-backed value before
        // schema validation rejects it. Release that owner on every failure
        // path so malformed worker output cannot escape or leak.
        vj::runtime::vj_l5_execution_result_release_impl(result);
        result->code = VJ_L5_ERROR_RUNTIME;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 native worker failed before publishing a valid result (status=%d)",
                      WIFEXITED(status) ? WEXITSTATUS(status) : -1);
        native_compile_result_free(&compiled);
        std::remove(input_path.c_str());
        std::remove(result_path.c_str());
        std::remove(cancel_path.c_str());
        std::remove(output_path.c_str());
        return false;
    }
    result->code = VJ_L5_ERROR_NONE;
    native_compile_result_free(&compiled);
    std::remove(input_path.c_str());
    std::remove(result_path.c_str());
    std::remove(cancel_path.c_str());
    std::remove(output_path.c_str());
    return true;
#endif
}

std::string trust_key_blob(const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]) {
    return std::string(reinterpret_cast<const char*>(public_key),
                       VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE);
}

bool trust_store_contains_locked(const VjL5TrustStoreImpl* trust_store,
                                 const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]) {
    if (!trust_store || !public_key) return false;
    const auto found = trust_store->keys.find(trust_key_blob(public_key));
    return found != trust_store->keys.end() && found->second;
}

constexpr char kTrustStoreMagic[] = "VJ5TRST1";
constexpr uint32_t kTrustStoreVersion = 1u;
constexpr uint32_t kTrustStoreMaxKeys = 4096u;

#if defined(_WIN32)
bool windows_private_trust_store_acl(const std::string& filename) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD token_size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &token_size);
    if (token_size == 0) {
        CloseHandle(token);
        return false;
    }
    std::vector<uint8_t> token_bytes(token_size);
    if (!GetTokenInformation(token, TokenUser, token_bytes.data(), token_size, &token_size)) {
        CloseHandle(token);
        return false;
    }
    auto* token_user = reinterpret_cast<TOKEN_USER*>(token_bytes.data());

    SID_IDENTIFIER_AUTHORITY nt_authority = SECURITY_NT_AUTHORITY;
    PSID system_sid = nullptr;
    if (!AllocateAndInitializeSid(&nt_authority, 1, SECURITY_LOCAL_SYSTEM_RID,
                                  0, 0, 0, 0, 0, 0, 0, &system_sid)) {
        CloseHandle(token);
        return false;
    }

    EXPLICIT_ACCESSA entries[2]{};
    for (auto& entry : entries) {
        entry.grfAccessPermissions = GENERIC_ALL;
        entry.grfAccessMode = SET_ACCESS;
        entry.grfInheritance = NO_INHERITANCE;
        entry.Trustee.TrusteeForm = TRUSTEE_IS_SID;
        entry.Trustee.TrusteeType = TRUSTEE_IS_USER;
    }
    entries[0].Trustee.ptstrName = reinterpret_cast<LPSTR>(token_user->User.Sid);
    entries[1].Trustee.ptstrName = reinterpret_cast<LPSTR>(system_sid);

    PACL acl = nullptr;
    const DWORD acl_result = SetEntriesInAclA(2, entries, nullptr, &acl);
    bool applied = acl_result == ERROR_SUCCESS &&
                   SetNamedSecurityInfoA(const_cast<LPSTR>(filename.c_str()), SE_FILE_OBJECT,
                                         DACL_SECURITY_INFORMATION |
                                             PROTECTED_DACL_SECURITY_INFORMATION,
                                         nullptr, nullptr, acl, nullptr) == ERROR_SUCCESS;
    if (acl) LocalFree(acl);
    FreeSid(system_sid);
    CloseHandle(token);
    return applied;
}

bool windows_trust_store_acl_is_private(const std::string& filename) {
    const DWORD attributes = GetFileAttributesA(filename.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES ||
        (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        return false;
    }
    PSID owner_sid = nullptr;
    PACL acl = nullptr;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    const DWORD security_result = GetNamedSecurityInfoA(
        const_cast<LPSTR>(filename.c_str()), SE_FILE_OBJECT,
        OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
        &owner_sid, nullptr, &acl, nullptr, &descriptor);
    if (security_result != ERROR_SUCCESS || !owner_sid || !acl || !descriptor) {
        if (descriptor) LocalFree(descriptor);
        return false;
    }
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    const bool protected_acl = GetSecurityDescriptorControl(descriptor, &control, &revision) &&
                               (control & SE_DACL_PROTECTED) != 0;

    SID_IDENTIFIER_AUTHORITY nt_authority = SECURITY_NT_AUTHORITY;
    PSID system_sid = nullptr;
    const bool system_sid_ok = AllocateAndInitializeSid(
        &nt_authority, 1, SECURITY_LOCAL_SYSTEM_RID, 0, 0, 0, 0, 0, 0, 0, &system_sid) != 0;
    ACL_SIZE_INFORMATION acl_info{};
    const bool acl_info_ok = GetAclInformation(acl, &acl_info, sizeof(acl_info),
                                               AclSizeInformation);
    bool owner_allowed = false;
    bool system_allowed = false;
    bool principals_are_private = acl_info_ok && system_sid_ok;
    if (principals_are_private) {
        for (DWORD index = 0; index < acl_info.AceCount; ++index) {
            void* ace_data = nullptr;
            if (!GetAce(acl, index, &ace_data)) {
                principals_are_private = false;
                break;
            }
            auto* header = static_cast<ACE_HEADER*>(ace_data);
            if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) {
                principals_are_private = false;
                break;
            }
            auto* allowed = static_cast<ACCESS_ALLOWED_ACE*>(ace_data);
            PSID ace_sid = reinterpret_cast<PSID>(&allowed->SidStart);
            if (EqualSid(ace_sid, owner_sid)) {
                owner_allowed = true;
            } else if (EqualSid(ace_sid, system_sid)) {
                system_allowed = true;
            } else {
                principals_are_private = false;
                break;
            }
        }
    }
    if (system_sid) FreeSid(system_sid);
    LocalFree(descriptor);
    return protected_acl && principals_are_private && owner_allowed && system_allowed;
}
#endif

void append_u32(std::vector<uint8_t>* bytes, uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        bytes->push_back(static_cast<uint8_t>(value >> shift));
    }
}

bool read_u32(const std::vector<uint8_t>& bytes, size_t* offset, uint32_t* value) {
    if (!offset || !value || *offset > bytes.size() || bytes.size() - *offset < 4) return false;
    *value = static_cast<uint32_t>(bytes[*offset]) |
             (static_cast<uint32_t>(bytes[*offset + 1]) << 8) |
             (static_cast<uint32_t>(bytes[*offset + 2]) << 16) |
             (static_cast<uint32_t>(bytes[*offset + 3]) << 24);
    *offset += 4;
    return true;
}

struct VjL5ArtifactStoreImpl {
    std::mutex mutex;
    std::condition_variable lifecycle_changed;
    std::unordered_map<uint64_t, VjL5ArtifactImpl*> generations;
    uint64_t next_generation = 0;
    uint64_t active_generation = 0;
    size_t active_leases = 0;
    size_t in_flight_executions = 0;
    bool destroying = false;
};

VjL5ExecutionOwner::~VjL5ExecutionOwner() {
    if (!store) return;
    std::lock_guard<std::mutex> lock(store->mutex);
    if (store->in_flight_executions > 0) --store->in_flight_executions;
    store->lifecycle_changed.notify_all();
}

bool native_adopt_string_result(const std::vector<char>& bytes,
                                VjL5ExecutionResult* result) {
    if (!result) return false;
    std::lock_guard<std::mutex> lock(g_l5_vm_runtime_mutex);
    VjVMConfig config = vj_vm_default_config();
    config.enable_debug = true;
    config.suppress_errors = true;
    VjVM* vm = vj_vm_create_with_config(&config);
    if (!vm) return false;
    VjString* string = vj_string_new(bytes.data(), bytes.size());
    if (!string) {
        vj_vm_destroy(vm);
        return false;
    }
    VjValue value = vj_value_string(string);
    vm->returned_roots = static_cast<VjValue*>(vj_heap_alloc(sizeof(VjValue)));
    if (!vm->returned_roots) {
        vj_vm_destroy(vm);
        return false;
    }
    vm->returned_root_capacity = 1;
    vm->returned_root_count = 1;
    vm->returned_roots[0] = value;
    auto* owner = new (std::nothrow) VjL5ExecutionOwner{vm, nullptr};
    if (!owner) {
        vj_vm_release_returned_value(vm, value);
        vj_vm_destroy(vm);
        return false;
    }
    result->value = value;
    result->owner = owner;
    return true;
}

uint64_t fnv1a64(const char* bytes, size_t length, uint64_t hash = 1469598103934665603ULL) {
    if (!bytes) return hash;
    for (size_t i = 0; i < length; ++i) {
        hash ^= static_cast<unsigned char>(bytes[i]);
        hash *= 1099511628211ULL;
    }
    return hash == 0 ? 1 : hash;
}

static_assert(sizeof(VjL5CapabilityImpl*) == sizeof(VjL5Capability*));
static_assert(sizeof(VjL5ArtifactImpl*) == sizeof(VjL5Artifact*));

VjL5CapabilityImpl* impl(VjL5Capability* value) {
    return reinterpret_cast<VjL5CapabilityImpl*>(value);
}
const VjL5CapabilityImpl* impl(const VjL5Capability* value) {
    return reinterpret_cast<const VjL5CapabilityImpl*>(value);
}
VjL5ArtifactImpl* impl(VjL5Artifact* value) {
    return reinterpret_cast<VjL5ArtifactImpl*>(value);
}
const VjL5ArtifactImpl* impl(const VjL5Artifact* value) {
    return reinterpret_cast<const VjL5ArtifactImpl*>(value);
}
VjL5ArtifactStoreImpl* store_impl(VjL5ArtifactStore* value) {
    return reinterpret_cast<VjL5ArtifactStoreImpl*>(value);
}
VjL5TrustStoreImpl* trust_impl(VjL5TrustStore* value) {
    return reinterpret_cast<VjL5TrustStoreImpl*>(value);
}
const VjL5TrustStoreImpl* trust_impl(const VjL5TrustStore* value) {
    return reinterpret_cast<const VjL5TrustStoreImpl*>(value);
}
const VjL5ArtifactStoreImpl* store_impl(const VjL5ArtifactStore* value) {
    return reinterpret_cast<const VjL5ArtifactStoreImpl*>(value);
}

class ArtifactExecutionLease {
  public:
    explicit ArtifactExecutionLease(const VjL5Artifact* artifact) {
        if (!artifact) return;
        auto* selected = impl(artifact)->store;
        if (!selected) {
            acquired_ = true;
            return;
        }
        std::lock_guard<std::mutex> lock(selected->mutex);
        if (!selected->destroying) {
            store_ = selected;
            ++store_->in_flight_executions;
            acquired_ = true;
        }
    }

    ~ArtifactExecutionLease() {
        if (!acquired_ || !store_) return;
        std::lock_guard<std::mutex> lock(store_->mutex);
        --store_->in_flight_executions;
        store_->lifecycle_changed.notify_all();
    }

    bool acquired() const { return acquired_; }

    VjL5ArtifactStoreImpl* detach_store() {
        if (!acquired_) return nullptr;
        VjL5ArtifactStoreImpl* result = store_;
        store_ = nullptr;
        acquired_ = false;
        return result;
    }

  private:
    VjL5ArtifactStoreImpl* store_ = nullptr;
    bool acquired_ = false;
};

class CapabilityOperationLease {
  public:
    explicit CapabilityOperationLease(VjL5Capability* capability) {
        if (!capability) return;
        capability_ = impl(capability);
        std::lock_guard<std::mutex> lock(capability_->lifecycle_mutex);
        if (!capability_->destroying) {
            ++capability_->active_operations;
            acquired_ = true;
        }
    }

    ~CapabilityOperationLease() {
        if (!acquired_ || !capability_) return;
        std::lock_guard<std::mutex> lock(capability_->lifecycle_mutex);
        if (capability_->active_operations > 0) --capability_->active_operations;
        capability_->lifecycle_changed.notify_all();
    }

    bool acquired() const { return acquired_; }

  private:
    VjL5CapabilityImpl* capability_ = nullptr;
    bool acquired_ = false;
};

void clear_error(VjL5Error* error) {
    if (!error) return;
    *error = VjL5Error{};
    error->abi_version = VJ_L5_ABI_VERSION;
}

void set_error(VjL5Error* error, VjL5ErrorCode code, uint32_t phase,
               const char* message, uint64_t instructions = 0) {
    clear_error(error);
    if (!error) return;
    error->code = code;
    error->phase = phase;
    error->instruction_count = instructions;
    std::snprintf(error->message, sizeof(error->message), "%s", message ? message : "L5 error");
}

uint64_t l5_deadline_ns(uint64_t start_ns, uint64_t budget_ms) {
    constexpr uint64_t kNsPerMs = 1000000ULL;
    if (budget_ms > std::numeric_limits<uint64_t>::max() / kNsPerMs) {
        return std::numeric_limits<uint64_t>::max();
    }
    const uint64_t budget_ns = budget_ms * kNsPerMs;
    if (start_ns > std::numeric_limits<uint64_t>::max() - budget_ns) {
        return std::numeric_limits<uint64_t>::max();
    }
    return start_ns + budget_ns;
}

bool l5_deadline_expired(uint64_t deadline_ns) {
    return vj_platform_get_time_ns() >= deadline_ns;
}

void clear_result(VjL5ExecutionResult* result) {
    if (!result) return;
    *result = VjL5ExecutionResult{};
    result->abi_version = VJ_L5_ABI_VERSION;
}

bool has_word(const char* source, size_t length, const char* word) {
    const size_t word_length = std::strlen(word);
    if (word_length == 0 || length < word_length) return false;
    bool in_string = false;
    char quote = 0;
    bool escaped = false;
    bool line_comment = false;
    bool block_comment = false;
    for (size_t offset = 0; offset + word_length <= length; ++offset) {
        const char current = source[offset];
        const char next = offset + 1 < length ? source[offset + 1] : '\0';
        if (line_comment) {
            if (current == '\n' || current == '\r') line_comment = false;
            continue;
        }
        if (block_comment) {
            if (current == '*' && next == '/') {
                block_comment = false;
                ++offset;
            }
            continue;
        }
        if (in_string) {
            if (escaped) escaped = false;
            else if (current == '\\') escaped = true;
            else if (current == quote) in_string = false;
            continue;
        }
        if (current == '/' && next == '/') {
            line_comment = true;
            ++offset;
            continue;
        }
        if (current == '/' && next == '*') {
            block_comment = true;
            ++offset;
            continue;
        }
        if (current == '"' || current == '\'') {
            in_string = true;
            quote = current;
            continue;
        }
        if (std::memcmp(source + offset, word, word_length) != 0) continue;
        const bool left = offset == 0 || !(std::isalnum(static_cast<unsigned char>(source[offset - 1])) ||
                                           source[offset - 1] == '_');
        const size_t end = offset + word_length;
        const bool right = end == length || !(std::isalnum(static_cast<unsigned char>(source[end])) ||
                                              source[end] == '_');
        if (left && right) return true;
    }
    return false;
}

bool is_l5_pure_builtin(const char* name, size_t length) {
    static const char* const allowed[] = {
        "len", "str", "int", "float", "bool", "type",
        "abs", "min", "max", "floor", "ceil", "round",
        "sqrt", "pow", "sin", "cos", "tan",
    };
    for (const char* candidate : allowed) {
        if (std::strlen(candidate) == length && std::memcmp(name, candidate, length) == 0) {
            return true;
        }
    }
    return false;
}

bool has_disallowed_call(const char* source, size_t length) {
    if (!source) return false;
    bool in_string = false;
    char quote = 0;
    bool escaped = false;
    bool line_comment = false;
    bool block_comment = false;
    for (size_t offset = 0; offset < length;) {
        const char current = source[offset];
        const char next = offset + 1 < length ? source[offset + 1] : '\0';
        if (line_comment) {
            if (current == '\n' || current == '\r') line_comment = false;
            ++offset;
            continue;
        }
        if (block_comment) {
            if (current == '*' && next == '/') {
                block_comment = false;
                offset += 2;
            } else {
                ++offset;
            }
            continue;
        }
        if (in_string) {
            if (escaped) escaped = false;
            else if (current == '\\') escaped = true;
            else if (current == quote) in_string = false;
            ++offset;
            continue;
        }
        if (current == '/' && next == '/') {
            line_comment = true;
            offset += 2;
            continue;
        }
        if (current == '/' && next == '*') {
            block_comment = true;
            offset += 2;
            continue;
        }
        if (current == '"' || current == '\'') {
            in_string = true;
            quote = current;
            ++offset;
            continue;
        }
        if (!(std::isalpha(static_cast<unsigned char>(current)) || current == '_')) {
            ++offset;
            continue;
        }
        const size_t start = offset++;
        while (offset < length &&
               (std::isalnum(static_cast<unsigned char>(source[offset])) ||
                source[offset] == '_')) {
            ++offset;
        }
        const size_t identifier_length = offset - start;
        size_t lookahead = offset;
        while (lookahead < length && std::isspace(static_cast<unsigned char>(source[lookahead]))) {
            ++lookahead;
        }
        if (lookahead < length && source[lookahead] == '(' &&
            !is_l5_pure_builtin(source + start, identifier_length)) {
            return true;
        }
    }
    return false;
}

bool policy_allows_source(const VjL5CapabilityImpl* capability,
                          VjL5SourceMode mode, const char* source, size_t length,
                          VjL5Error* error, bool allow_imports = false) {
    if (!capability || capability->revoked.load(std::memory_order_acquire)) {
        set_error(error, VJ_L5_ERROR_CAPABILITY_REVOKED, 1, "L5 capability is revoked");
        return false;
    }
    if (!source || length == 0) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1, "L5 source is empty");
        return false;
    }
    if (std::memchr(source, '\0', length) != nullptr) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1,
                  "L5 source contains an embedded NUL byte");
        return false;
    }
    if (length > capability->policy.max_source_bytes) {
        set_error(error, VJ_L5_ERROR_SOURCE_TOO_LARGE, 1, "L5 source exceeds policy limit");
        return false;
    }
    static const char* const forbidden[] = {
        "use", "ffi", "native", "process", "spawn", "await",
        "eval", "comptime", "macro", "dlopen", "socket", "filesystem",
        "fs", "io", "net", "host", "db", "crypto", "mailbox", "task",
        "print", "println", "eprint", "eprintln", "readln", "flush", "clear",
        "random", "randomInt", "seedRandom", "exit", "panic", "assert", "error",
        "setTimeout", "setImmediate", "queueMicrotask", "nextTick", "sleep",
        "env", "args", "readFile", "writeFile", "open", "close", "read", "write",
        "log", "debug", "warn", "info", "trace",
        "_io_print", "_io_println", "_io_eprint", "_io_eprintln", "_io_flush",
        "_io_clear", "_io_readln", "_math_random", "_math_random_int",
        "_math_seed_random", "_process_spawn", "_process_run", "_fs_open",
        "_fs_write_file", "_fs_remove", "_socket_connect", "_db_connect",
    };
    for (const char* word : forbidden) {
        if (has_word(source, length, word)) {
            set_error(error, VJ_L5_ERROR_FORBIDDEN_EFFECT, 1,
                      "L5 source requests a forbidden effect");
            return false;
        }
    }
    if (!allow_imports && has_word(source, length, "import")) {
        set_error(error, VJ_L5_ERROR_FORBIDDEN_EFFECT, 1,
                  "L5 source requests a forbidden effect");
        return false;
    }
    if (capability->policy.evaluation_mode == VJ_L5_EVALUATION_PURE &&
        (capability->policy.allow_async || capability->policy.allow_io ||
         capability->policy.allow_process || capability->policy.allow_native)) {
        set_error(error, VJ_L5_ERROR_POLICY_DENIED, 1,
                  "pure L5 policy cannot grant host effects");
        return false;
    }
    if (has_word(source, length, "while") || has_word(source, length, "for")) {
        set_error(error, VJ_L5_ERROR_FORBIDDEN_EFFECT, 1,
                  "L5 source cannot contain unrestricted loops");
        return false;
    }
    if (mode == VJ_L5_SOURCE_EXPRESSION && (has_word(source, length, "func") ||
                                             has_word(source, length, "return"))) {
        set_error(error, VJ_L5_ERROR_FORBIDDEN_EFFECT, 1,
                  "L5 expression mode accepts one pure expression only");
        return false;
    }
    if (mode == VJ_L5_SOURCE_EXPRESSION && has_disallowed_call(source, length)) {
        set_error(error, VJ_L5_ERROR_FORBIDDEN_EFFECT, 1,
                  "L5 expression calls a non-allowlisted function");
        return false;
    }
    return true;
}

BCModule* compile_source(const char* source, const char* entry_name,
                         uint64_t deadline_ns, VjL5Error* error,
                         L5NativeModuleSignature* native_signature = nullptr) {
    Arena* arena = arena_create(4ULL * 1024ULL * 1024ULL);
    if (!arena) {
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 2, "L5 compiler arena allocation failed");
        return nullptr;
    }
    const char* filename = "<l5-realm>";
    Preprocessor* preprocessor = preprocessor_create(arena);
    vj::parser::ParserSession* parser_session =
        vj::parser::ParserSession::create(source, arena, preprocessor);
    if (parser_session) parser_session->set_suppress_diagnostics(true);
    ASTProgram* program = parser_session ? parser_session->parse_program() : nullptr;
    const bool parse_failed = !parser_session || !program || parser_session->has_errors();
    if (parse_failed) {
        set_error(error, VJ_L5_ERROR_PARSE, 2, "L5 source failed LL(*) parsing");
        arena_destroy(arena);
        return nullptr;
    }
    if (native_signature && entry_name) {
        collect_l5_native_signature(program, entry_name, native_signature);
    }
    if (l5_deadline_expired(deadline_ns)) {
        set_error(error, VJ_L5_ERROR_TIME_LIMIT, 2, "L5 compilation exceeded its time budget");
        arena_destroy(arena);
        return nullptr;
    }
    TypeContext* type_context = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (!type_context || !type_context_init(type_context, arena)) {
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 2, "L5 type context allocation failed");
        arena_destroy(arena);
        return nullptr;
    }
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_context, arena, loader);
    if (!analyzer || !semantic_register_builtins(analyzer)) {
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 2, "L5 semantic analyzer initialization failed");
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return nullptr;
    }
    analyzer->source_path = filename;
    const bool semantic_ok = semantic_analyze(analyzer, program) &&
                             semantic_analyzer_error_count(analyzer) == 0;
    if (!semantic_ok) {
        set_error(error, VJ_L5_ERROR_SEMANTIC, 2, "L5 source failed semantic validation");
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return nullptr;
    }
    if (l5_deadline_expired(deadline_ns)) {
        set_error(error, VJ_L5_ERROR_TIME_LIMIT, 2, "L5 compilation exceeded its time budget");
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return nullptr;
    }
    IRBuilder* builder = ir_builder_create(filename);
    if (!builder || !ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr)) {
        set_error(error, VJ_L5_ERROR_LOWERING, 2, "L5 source failed IR lowering");
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return nullptr;
    }
    IRModule* ir_module = ir_builder_get_module(builder);
    if (!ir_module) {
        set_error(error, VJ_L5_ERROR_LOWERING, 2, "L5 IR builder produced no module");
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return nullptr;
    }
    if (l5_deadline_expired(deadline_ns)) {
        set_error(error, VJ_L5_ERROR_TIME_LIMIT, 2, "L5 compilation exceeded its time budget");
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return nullptr;
    }
    VjOptimizerConfig optimizer_config = vj_optimizer_default_config();
    VjOptimizer* optimizer = vj_optimizer_create(&optimizer_config);
    if (optimizer) {
        vj_optimizer_run_ir_module(optimizer, ir_module);
        vj_optimizer_destroy(optimizer);
    }
    if (l5_deadline_expired(deadline_ns)) {
        set_error(error, VJ_L5_ERROR_TIME_LIMIT, 2, "L5 compilation exceeded its time budget");
        ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        semantic_analyzer_destroy(analyzer);
        arena_destroy(arena);
        return nullptr;
    }
    BCModule* module = bc_emit_module_with_metadata_profile(ir_module,
                                                             BC_METADATA_PROFILE_MINIMAL);
    ir_module_destroy(ir_module);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    if (!module) {
        set_error(error, VJ_L5_ERROR_LOWERING, 2, "L5 bytecode generation failed");
        return nullptr;
    }
    module->source_file = vj_heap_strdup(filename);
    (void)entry_name;
    return module;
}

BCModule* compile_module_bundle(const VjL5ModuleSource* entry,
                                const VjL5ModuleSource* dependencies,
                                size_t dependency_count,
                                const char* entry_name,
                                uint64_t deadline_ns,
                                VjL5Error* error) {
    if (!entry || !entry->virtual_path || entry->virtual_path_length == 0 ||
        entry->virtual_path_length > 1024 || !entry->source || entry->source_length == 0 ||
        std::memchr(entry->virtual_path, '\0', entry->virtual_path_length) ||
        !entry_name || entry_name[0] == '\0') {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 2,
                  "invalid L5 module bundle entry");
        return nullptr;
    }
    if (dependency_count > 1024 || (dependency_count > 0 && !dependencies)) {
        set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 2,
                  "L5 module dependency count is invalid");
        return nullptr;
    }
    Arena* arena = arena_create(16ULL * 1024ULL * 1024ULL);
    if (!arena) {
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 2,
                  "L5 module bundle arena allocation failed");
        return nullptr;
    }
    VJModuleResolverConfig loader_config{};
    loader_config.allow_relative = true;
    loader_config.allow_absolute = false;
    VJModuleLoader* loader = module_loader_create(arena, &loader_config);
    if (!loader) {
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 2,
                  "L5 module dependency loader allocation failed");
        return nullptr;
    }

    loader->allow_filesystem_fallback = false;

    std::unordered_map<std::string, bool> dependency_paths;
    dependency_paths.emplace(std::string(entry->virtual_path, entry->virtual_path_length), true);
    size_t total_source = entry->source_length;
    for (size_t index = 0; index < dependency_count; ++index) {
        const VjL5ModuleSource& dependency = dependencies[index];
        if (!dependency.virtual_path || dependency.virtual_path_length == 0 ||
            dependency.virtual_path_length > 1024 || !dependency.source ||
            dependency.source_length == 0 ||
            std::memchr(dependency.virtual_path, '\0', dependency.virtual_path_length) ||
            std::memchr(entry->virtual_path, '\0', entry->virtual_path_length) ||
            dependency_paths.find(std::string(dependency.virtual_path,
                                               dependency.virtual_path_length)) !=
                dependency_paths.end()) {
            module_loader_free(loader);
            arena_destroy(arena);
            set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 2,
                      "L5 module dependency identity is invalid or duplicated");
            return nullptr;
        }
        if (dependency.source_length > std::numeric_limits<size_t>::max() - total_source) {
            module_loader_free(loader);
            arena_destroy(arena);
            set_error(error, VJ_L5_ERROR_SOURCE_TOO_LARGE, 2,
                      "L5 module bundle source size overflow");
            return nullptr;
        }
        total_source += dependency.source_length;
        dependency_paths.emplace(std::string(dependency.virtual_path,
                                              dependency.virtual_path_length), true);
        std::string virtual_path(dependency.virtual_path, dependency.virtual_path_length);
        if (!module_loader_load_source(loader, dependency.source, dependency.source_length,
                                       virtual_path.c_str())) {
            const char* loader_error = module_loader_get_error(loader);
            module_loader_free(loader);
            arena_destroy(arena);
            set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 2,
                      loader_error ? loader_error : "L5 dependency failed validation");
            return nullptr;
        }
        if (l5_deadline_expired(deadline_ns)) {
            module_loader_free(loader);
            arena_destroy(arena);
            set_error(error, VJ_L5_ERROR_TIME_LIMIT, 2,
                      "L5 compilation exceeded its time budget");
            return nullptr;
        }
    }

    std::string entry_path(entry->virtual_path, entry->virtual_path_length);
    Preprocessor* preprocessor = preprocessor_create(arena);
    if (preprocessor) preprocessor_add_predefined_macros(preprocessor, entry_path.c_str());
    vj::parser::ParserSession* parser_session =
        vj::parser::ParserSession::create(entry->source, arena, preprocessor);
    if (parser_session) parser_session->set_suppress_diagnostics(true);
    ASTProgram* program = parser_session ? parser_session->parse_program() : nullptr;
    const bool parse_failed = !parser_session || !program || parser_session->has_errors();
    if (parse_failed) {
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_PARSE, 2,
                  "L5 module bundle entry failed LL(*) parsing");
        return nullptr;
    }
    if (l5_deadline_expired(deadline_ns)) {
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_TIME_LIMIT, 2,
                  "L5 compilation exceeded its time budget");
        return nullptr;
    }
    TypeContext* type_context = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (!type_context || !type_context_init(type_context, arena)) {
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 2,
                  "L5 module bundle type context allocation failed");
        return nullptr;
    }
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_context, arena, loader);
    if (!analyzer || !semantic_register_builtins(analyzer)) {
        semantic_analyzer_destroy(analyzer);
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 2,
                  "L5 module bundle semantic analyzer initialization failed");
        return nullptr;
    }
    analyzer->source_path = entry_path.c_str();
    if (!semantic_analyze(analyzer, program) || semantic_analyzer_error_count(analyzer) != 0) {
        const char* loader_error = module_loader_get_error(loader);
        semantic_analyzer_destroy(analyzer);
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 2,
                  loader_error ? loader_error : "L5 module bundle failed semantic validation");
        return nullptr;
    }
    if (l5_deadline_expired(deadline_ns)) {
        semantic_analyzer_destroy(analyzer);
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_TIME_LIMIT, 2,
                  "L5 compilation exceeded its time budget");
        return nullptr;
    }
    VJModule* entry_module = module_loader_register_cli_module(
        loader, entry_path.c_str(), program, analyzer->symbol_table, analyzer);
    if (!entry_module) {
        semantic_analyzer_destroy(analyzer);
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 2,
                  "L5 module bundle entry registration failed");
        return nullptr;
    }
    VJModule* ready_modules[1024]{};
    const size_t ready_count = module_loader_collect_ready_modules(
        loader, ready_modules, sizeof(ready_modules) / sizeof(ready_modules[0]));
    if (ready_count == 0) {
        semantic_analyzer_destroy(analyzer);
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 2,
                  "L5 module bundle has no ready modules");
        return nullptr;
    }

    std::vector<BCModule*> bytecode_modules;
    bytecode_modules.reserve(ready_count);
    bool compile_failed = false;
    for (size_t index = 0; index < ready_count; ++index) {
        if (l5_deadline_expired(deadline_ns)) {
            compile_failed = true;
            break;
        }
        VJModule* module = ready_modules[index];
        ASTProgram* module_ast = module == entry_module
            ? program
            : module_get_ast_for_reuse(module);
        SymbolTable* symbols = module == entry_module
            ? analyzer->symbol_table
            : module_get_semantic_symbols_for_reuse_typed(module);
        if (!module || !module_ast || !symbols || !module->resolved_path) {
            compile_failed = true;
            break;
        }
        IRBuilder* builder = ir_builder_create(module->resolved_path);
        if (!builder) {
            compile_failed = true;
            break;
        }
        ir_builder_set_bundle_object_mode(builder, true);
        const bool ir_ok = ir_builder_build_program(builder, module_ast, symbols, loader);
        IRModule* ir_module = ir_ok ? ir_builder_get_module(builder) : nullptr;
        BCModule* bytecode = ir_module
            ? bc_emit_module_with_metadata_profile(ir_module, BC_METADATA_PROFILE_MINIMAL)
            : nullptr;
        if (ir_module) ir_module_destroy(ir_module);
        ir_builder_destroy(builder);
        if (!ir_ok || !bytecode) {
            compile_failed = true;
            break;
        }
        bytecode_modules.push_back(bytecode);
    }
    if (compile_failed || bytecode_modules.empty()) {
        for (BCModule* bytecode : bytecode_modules) bc_module_destroy(bytecode);
        semantic_analyzer_destroy(analyzer);
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_LOWERING, 2,
                  "L5 module bundle failed IR or bytecode generation");
        return nullptr;
    }

    Linker* linker = linker_create(arena);
    LinkerOptions linker_options = linker_options_default();
    linker_options.entry_point = entry_name;
    linker_set_options(linker, linker_options);
    for (size_t index = 0; index < bytecode_modules.size(); ++index) {
        const char* module_name = ready_modules[index] && ready_modules[index]->resolved_path
            ? ready_modules[index]->resolved_path : "<l5-bundle-module>";
        if (!linker || linker_add_module(linker, bytecode_modules[index], module_name) < 0) {
            linker = nullptr;
            break;
        }
    }
    BCModule* linked = linker ? linker_link(linker) : nullptr;
    if (!linked) {
        for (BCModule* bytecode : bytecode_modules) bc_module_destroy(bytecode);
        semantic_analyzer_destroy(analyzer);
        module_loader_free(loader);
        arena_destroy(arena);
        set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 2,
                  "L5 module bundle dependency link failed");
        return nullptr;
    }
    for (BCModule* bytecode : bytecode_modules) bc_module_destroy(bytecode);
    if (linker) linker_free(linker);
    semantic_analyzer_destroy(analyzer);
    module_loader_free(loader);
    arena_destroy(arena);
    linked->source_file = vj_heap_strdup(entry_path.c_str());
    (void)total_source;
    return linked;
}

} // namespace

namespace vj::runtime {

VjL5Policy vj_l5_default_policy_impl(void) {
    VjL5Policy policy{};
    policy.abi_version = VJ_L5_ABI_VERSION;
    policy.evaluation_mode = VJ_L5_EVALUATION_PURE;
    policy.max_source_bytes = VJ_L5_DEFAULT_MAX_SOURCE_BYTES;
    policy.max_instructions = VJ_L5_DEFAULT_MAX_INSTRUCTIONS;
    policy.max_output_bytes = VJ_L5_DEFAULT_MAX_OUTPUT_BYTES;
    policy.max_memory_bytes = VJ_L5_DEFAULT_MAX_MEMORY_BYTES;
    policy.max_wall_time_ms = VJ_L5_DEFAULT_MAX_WALL_TIME_MS;
    policy.max_allocations = VJ_L5_DEFAULT_MAX_ALLOCATIONS;
    policy.require_artifact_signature = false;
    return policy;
}

VjL5Capability* vj_l5_capability_create_impl(const VjL5Policy* policy,
                                                     VjL5Error* error) {
    clear_error(error);
    VjL5Policy selected = policy ? *policy : vj_l5_default_policy_impl();
    if (selected.abi_version != VJ_L5_ABI_VERSION ||
        (selected.evaluation_mode != VJ_L5_EVALUATION_PURE &&
         selected.evaluation_mode != VJ_L5_EVALUATION_ISOLATED) ||
        selected.max_source_bytes == 0 ||
        selected.max_instructions == 0 || selected.max_output_bytes == 0 ||
        selected.max_output_bytes == std::numeric_limits<size_t>::max() ||
        selected.max_memory_bytes == 0 || selected.max_wall_time_ms == 0 ||
        selected.max_allocations == 0 ||
        selected.allow_process || selected.allow_io || selected.allow_async) {
        set_error(error, VJ_L5_ERROR_POLICY_DENIED, 1, "invalid or unsafe L5 policy");
        return nullptr;
    }
    auto* capability = new (std::nothrow) VjL5CapabilityImpl{};
    if (!capability) {
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 1, "L5 capability allocation failed");
        return nullptr;
    }
    capability->policy = selected;
    return reinterpret_cast<VjL5Capability*>(capability);
}

void vj_l5_capability_revoke_impl(VjL5Capability* capability) {
    if (capability) impl(capability)->revoked.store(true, std::memory_order_release);
}

bool vj_l5_capability_is_revoked_impl(const VjL5Capability* capability) {
    return !capability || impl(capability)->revoked.load(std::memory_order_acquire);
}

bool vj_l5_capability_bind_trust_store_impl(VjL5Capability* capability,
                                                     VjL5TrustStore* trust_store,
                                                     VjL5Error* error) {
    clear_error(error);
    if (!capability || !trust_store) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1,
                  "L5 capability and trust store are required");
        return false;
    }
    CapabilityOperationLease capability_lease(capability);
    if (!capability_lease.acquired()) {
        set_error(error, VJ_L5_ERROR_CAPABILITY_REVOKED, 1,
                  "L5 capability is being destroyed");
        return false;
    }
    auto* selected = trust_impl(trust_store);
    auto* cap = impl(capability);
    std::unique_lock<std::mutex> capability_lock(cap->lifecycle_mutex);
    if (cap->trust_store) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 1,
                  "L5 capability already has a trust store");
        return false;
    }
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->destroying) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 1,
                  "L5 trust store is draining");
        return false;
    }
    ++selected->bound_capabilities;
    cap->trust_store = selected;
    return true;
}

void vj_l5_capability_destroy_impl(VjL5Capability* capability) {
    if (!capability) return;
    auto* cap = impl(capability);
    {
        std::unique_lock<std::mutex> lock(cap->lifecycle_mutex);
        cap->destroying = true;
        cap->revoked.store(true, std::memory_order_release);
        cap->lifecycle_changed.wait(lock, [cap]() {
            return cap->active_operations == 0;
        });
    }
    VjL5TrustStoreImpl* bound_trust_store = nullptr;
    {
        std::lock_guard<std::mutex> lock(cap->lifecycle_mutex);
        bound_trust_store = cap->trust_store;
        cap->trust_store = nullptr;
    }
    if (bound_trust_store) {
        std::lock_guard<std::mutex> lock(bound_trust_store->mutex);
        if (bound_trust_store->bound_capabilities > 0) {
            --bound_trust_store->bound_capabilities;
        }
        bound_trust_store->lifecycle_changed.notify_all();
    }
    delete cap;
}

VjL5TrustStore* vj_l5_trust_store_create_impl(VjL5Error* error) {
    clear_error(error);
    auto* trust_store = new (std::nothrow) VjL5TrustStoreImpl{};
    if (!trust_store) {
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 3,
                  "L5 trust store allocation failed");
        return nullptr;
    }
    return reinterpret_cast<VjL5TrustStore*>(trust_store);
}

bool vj_l5_trust_store_register_key_impl(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    VjL5Error* error) {
    clear_error(error);
    if (!trust_store || !public_key) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 3,
                  "L5 trust store and public key are required");
        return false;
    }
    auto* selected = trust_impl(trust_store);
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->destroying) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store is draining");
        return false;
    }
    const auto key = trust_key_blob(public_key);
    auto found = selected->keys.find(key);
    if (found == selected->keys.end() && selected->keys.size() >= kTrustStoreMaxKeys) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store key limit exceeded");
        return false;
    }
    selected->keys[key] = true;
    return true;
}

bool vj_l5_trust_store_revoke_key_impl(
    VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    VjL5Error* error) {
    clear_error(error);
    if (!trust_store || !public_key) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 3,
                  "L5 trust store and public key are required");
        return false;
    }
    auto* selected = trust_impl(trust_store);
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->destroying) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store is draining");
        return false;
    }
    const auto found = selected->keys.find(trust_key_blob(public_key));
    if (found == selected->keys.end()) {
        set_error(error, VJ_L5_ERROR_TRUST_DENIED, 3,
                  "L5 public key is not registered");
        return false;
    }
    found->second = false;
    return true;
}

bool vj_l5_trust_store_contains_key_impl(
    const VjL5TrustStore* trust_store,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]) {
    if (!trust_store || !public_key) return false;
    auto* selected = const_cast<VjL5TrustStoreImpl*>(trust_impl(trust_store));
    std::lock_guard<std::mutex> lock(selected->mutex);
    return !selected->destroying && trust_store_contains_locked(selected, public_key);
}

bool vj_l5_trust_store_save_impl(const VjL5TrustStore* trust_store,
                                         const char* path, size_t path_length,
                                         VjL5Error* error) {
    clear_error(error);
    if (!trust_store || !path || path_length == 0 || path_length > 4096 ||
        std::memchr(path, '\0', path_length) != nullptr) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 3,
                  "L5 trust store path is invalid");
        return false;
    }
    std::vector<uint8_t> bytes;
    bytes.insert(bytes.end(), kTrustStoreMagic, kTrustStoreMagic + sizeof(kTrustStoreMagic) - 1);
    append_u32(&bytes, kTrustStoreVersion);
    auto* selected = const_cast<VjL5TrustStoreImpl*>(trust_impl(trust_store));
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->destroying || selected->keys.size() > kTrustStoreMaxKeys) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store cannot be saved");
        return false;
    }
    std::vector<std::pair<std::string, bool>> entries;
    entries.reserve(selected->keys.size());
    for (const auto& entry : selected->keys) entries.push_back(entry);
    std::sort(entries.begin(), entries.end(), [](const auto& left, const auto& right) {
        return left.first < right.first;
    });
    append_u32(&bytes, static_cast<uint32_t>(entries.size()));
    for (const auto& entry : entries) {
        bytes.insert(bytes.end(), entry.first.begin(), entry.first.end());
        bytes.push_back(entry.second ? 1u : 0u);
    }
    const std::string filename(path, path_length);
    const std::string temporary = filename + ".tmp";
    std::FILE* output = std::fopen(temporary.c_str(), "wb");
    if (!output) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store could not be written");
        return false;
    }
#if !defined(_WIN32)
    const bool file_mode_ok = fchmod(fileno(output), S_IRUSR | S_IWUSR) == 0;
#else
    const bool file_mode_ok = true;
#endif
    if (!file_mode_ok || (!bytes.empty() &&
                          std::fwrite(bytes.data(), 1, bytes.size(), output) != bytes.size())) {
        if (output) std::fclose(output);
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store could not be written");
        return false;
    }
#if !defined(_WIN32)
    const bool flushed = std::fflush(output) == 0 && fsync(fileno(output)) == 0;
#else
    const bool flushed = std::fflush(output) == 0;
#endif
    const bool closed = std::fclose(output) == 0;
    const bool private_file =
#if defined(_WIN32)
        flushed && closed && windows_private_trust_store_acl(temporary);
#else
        flushed && closed;
#endif
    if (!private_file || std::rename(temporary.c_str(), filename.c_str()) != 0) {
        std::remove(temporary.c_str());
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store atomic replacement failed");
        return false;
    }
    return true;
}

VjL5TrustStore* vj_l5_trust_store_load_impl(const char* path,
                                                    size_t path_length,
                                                    VjL5Error* error) {
    clear_error(error);
    if (!path || path_length == 0 || path_length > 4096 ||
        std::memchr(path, '\0', path_length) != nullptr) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 3,
                  "L5 trust store path is invalid");
        return nullptr;
    }
    const std::string filename(path, path_length);
#if defined(_WIN32)
    if (!windows_trust_store_acl_is_private(filename)) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store permissions are not private");
        return nullptr;
    }
#endif
    std::FILE* input = std::fopen(filename.c_str(), "rb");
    if (!input) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store could not be opened");
        return nullptr;
    }
    if (std::fseek(input, 0, SEEK_END) != 0) {
        std::fclose(input);
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store size could not be read");
        return nullptr;
    }
    const long size = std::ftell(input);
    if (size < 16 || size > 16 + static_cast<long>(kTrustStoreMaxKeys) * 33) {
        std::fclose(input);
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store has an invalid size");
        return nullptr;
    }
    if (std::fseek(input, 0, SEEK_SET) != 0) {
        std::fclose(input);
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store could not be rewound");
        return nullptr;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (std::fread(bytes.data(), 1, bytes.size(), input) != bytes.size()) {
        std::fclose(input);
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store could not be read");
        return nullptr;
    }
    std::fclose(input);
    size_t offset = sizeof(kTrustStoreMagic) - 1;
    if (std::memcmp(bytes.data(), kTrustStoreMagic, offset) != 0) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store magic is invalid");
        return nullptr;
    }
    uint32_t version = 0;
    uint32_t count = 0;
    if (!read_u32(bytes, &offset, &version) || version != kTrustStoreVersion ||
        !read_u32(bytes, &offset, &count) || count > kTrustStoreMaxKeys ||
        bytes.size() - offset != static_cast<size_t>(count) * 33) {
        set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                  "L5 trust store schema is invalid");
        return nullptr;
    }
    auto* loaded = vj_l5_trust_store_create_impl(error);
    if (!loaded) return nullptr;
    auto* selected = trust_impl(loaded);
    for (uint32_t index = 0; index < count; ++index) {
        const std::string key(reinterpret_cast<const char*>(bytes.data() + offset),
                              VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE);
        offset += VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE;
        if (bytes[offset] > 1) {
            vj_l5_trust_store_destroy_impl(loaded);
            set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                      "L5 trust store contains an invalid key state");
            return nullptr;
        }
        const bool trusted = bytes[offset++] != 0;
        if (!selected->keys.emplace(key, trusted).second) {
            vj_l5_trust_store_destroy_impl(loaded);
            set_error(error, VJ_L5_ERROR_TRUST_STORE, 3,
                      "L5 trust store contains duplicate keys");
            return nullptr;
        }
    }
    return loaded;
}

void vj_l5_trust_store_destroy_impl(VjL5TrustStore* trust_store) {
    if (!trust_store) return;
    auto* selected = trust_impl(trust_store);
    std::unique_lock<std::mutex> lock(selected->mutex);
    selected->destroying = true;
    selected->lifecycle_changed.wait(lock, [selected]() {
        return selected->bound_capabilities == 0;
    });
    lock.unlock();
    delete selected;
}

VjL5Artifact* vj_l5_compile_source_impl(VjL5Capability* capability,
                                                VjL5SourceMode mode, const char* source,
                                                size_t source_length, const char* entry_name,
                                                size_t entry_name_length, VjL5Error* error) {
    clear_error(error);
    if (mode != VJ_L5_SOURCE_EXPRESSION && mode != VJ_L5_SOURCE_MODULE) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1, "invalid L5 source mode");
        return nullptr;
    }
    if (!capability) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1, "L5 capability is required");
        return nullptr;
    }
    CapabilityOperationLease capability_lease(capability);
    if (!capability_lease.acquired()) {
        set_error(error, VJ_L5_ERROR_CAPABILITY_REVOKED, 1,
                  "L5 capability is being destroyed");
        return nullptr;
    }
    if (!policy_allows_source(impl(capability), mode, source, source_length, error)) {
        return nullptr;
    }
    if (mode == VJ_L5_SOURCE_MODULE &&
        (!entry_name || entry_name_length == 0 || entry_name_length > 128 ||
         std::memchr(entry_name, '\0', entry_name_length) != nullptr)) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1, "module mode requires a bounded entry name");
        return nullptr;
    }
    std::string owned_source;
    std::string owned_entry;
    if (mode == VJ_L5_SOURCE_EXPRESSION) {
        owned_source = "func __vj_l5_entry() -> any { return (";
        owned_source.append(source, source_length);
        owned_source += ") }";
        owned_entry = "__vj_l5_entry";
    } else {
        owned_source.assign(source, source_length);
        owned_entry.assign(entry_name, entry_name_length);
    }
    const uint64_t compile_deadline = l5_deadline_ns(
        vj_platform_get_time_ns(), impl(capability)->policy.max_wall_time_ms);
    L5NativeModuleSignature native_signature;
    BCModule* module = compile_source(owned_source.c_str(), owned_entry.c_str(),
                                       compile_deadline, error,
                                       mode == VJ_L5_SOURCE_MODULE ? &native_signature : nullptr);
    if (!module) return nullptr;
    auto* artifact = new (std::nothrow) VjL5ArtifactImpl{};
    if (!artifact) {
        bc_module_destroy(module);
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 3, "L5 artifact allocation failed");
        return nullptr;
    }
    artifact->module = module;
    artifact->mode = mode;
    artifact->entry_name = owned_entry;
    if (mode == VJ_L5_SOURCE_EXPRESSION) {
        artifact->native_source = owned_source;
        artifact->native_scalar_expression = true;
        artifact->native_return_type = "any";
    } else if (is_native_entry_identifier(owned_entry) &&
               bc_func_find(module, "__vj_l5_entry") == UINT32_MAX &&
               native_module_entry_supported(module, owned_entry,
                                             native_signature.return_type == "any") &&
               native_signature.supported &&
               native_signature.struct_schemas_supported &&
               native_entry_call_graph_supported(module, owned_entry)) {
        /* The native lane uses the same isolated worker as scalar expressions.
         * Keep the adapter ABI explicit: bounded value entries are lowered to
         * the worker wire contract; modules that require the full runtime ABI
         * remain rejected rather than inheriting host state. */
        std::vector<uint32_t> native_argument_type_ids;
        native_argument_type_ids.reserve(native_signature.parameter_types.size());
        bool native_type_ids_resolved = true;
        for (const std::string& parameter_type : native_signature.parameter_types) {
            const uint32_t type_id = native_named_object_type_name(parameter_type)
                ? native_module_named_type_id(module, parameter_type) : 0;
            if (native_named_object_type_name(parameter_type) && type_id == 0) {
                native_type_ids_resolved = false;
            }
            native_argument_type_ids.push_back(type_id);
        }
        const uint32_t native_return_type_id = native_named_object_type_name(
            native_signature.return_type)
            ? native_module_named_type_id(module, native_signature.return_type) : 0;
        if (!native_type_ids_resolved ||
            (native_named_object_type_name(native_signature.return_type) &&
             native_return_type_id == 0)) {
            goto skip_native_module_adapter;
        }
        artifact->native_source = owned_source;
        artifact->native_source += "\nfunc __vj_l5_entry(";
        for (size_t index = 0; index < native_signature.parameter_types.size(); ++index) {
            if (index > 0) artifact->native_source += ", ";
            artifact->native_source += "__vj_arg" + std::to_string(index) + ": ";
            artifact->native_source += native_signature.parameter_types[index] == "string"
                ? "string" : "any";
        }
        artifact->native_source += ") -> ";
        artifact->native_source += native_signature.return_type == "string" ? "string" : "any";
        artifact->native_source += " { return ";
        artifact->native_source += owned_entry;
        artifact->native_source += "(";
        for (size_t index = 0; index < native_signature.parameter_types.size(); ++index) {
            if (index > 0) artifact->native_source += ", ";
            artifact->native_source += "__vj_arg" + std::to_string(index);
            if (native_signature.parameter_types[index] != "any" &&
                native_signature.parameter_types[index] != "string") {
                artifact->native_source += " as ";
                artifact->native_source += native_signature.parameter_types[index];
            }
        }
        artifact->native_source += ") }\n";
        artifact->native_arg_count = native_signature.parameter_types.size();
        artifact->native_arg_types = native_signature.parameter_types;
        artifact->native_arg_type_ids = std::move(native_argument_type_ids);
        artifact->native_struct_schemas = native_signature.struct_schemas;
        artifact->native_return_type = native_signature.return_type;
        artifact->native_return_type_id = native_return_type_id;
        artifact->native_scalar_expression = true;
    }
skip_native_module_adapter:
    if (!compute_artifact_digest(module, artifact->mode, artifact->entry_name,
                                 &artifact->digest)) {
        bc_module_destroy(module);
        delete artifact;
        set_error(error, VJ_L5_ERROR_INVALID_ARTIFACT, 3,
                  "L5 artifact digest generation failed");
        return nullptr;
    }
    artifact->identity = bc_module_metadata_identity(module);
    if (artifact->identity == 0) {
        artifact->identity = fnv1a64(owned_source.data(), owned_source.size());
        artifact->identity = fnv1a64(owned_entry.data(), owned_entry.size(), artifact->identity);
        artifact->identity ^= static_cast<uint64_t>(mode) + 0x9e3779b97f4a7c15ULL;
        if (artifact->identity == 0) artifact->identity = 1;
    }
    return reinterpret_cast<VjL5Artifact*>(artifact);
}

VjL5Artifact* vj_l5_compile_module_bundle_impl(
    VjL5Capability* capability,
    const VjL5ModuleSource* entry,
    const VjL5ModuleSource* dependencies,
    size_t dependency_count,
    const char* entry_name,
    size_t entry_name_length,
    VjL5Error* error) {
    clear_error(error);
    if (!capability) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1, "L5 capability is required");
        return nullptr;
    }
    CapabilityOperationLease capability_lease(capability);
    if (!capability_lease.acquired()) {
        set_error(error, VJ_L5_ERROR_CAPABILITY_REVOKED, 1,
                  "L5 capability is being destroyed");
        return nullptr;
    }
    if (!entry || !entry_name || entry_name_length == 0 ||
        entry_name_length > 128 ||
        std::memchr(entry_name, '\0', entry_name_length) != nullptr) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 1,
                  "invalid L5 module bundle arguments");
        return nullptr;
    }
    const auto* policy = &impl(capability)->policy;
    size_t total_source = entry->source_length;
    for (size_t index = 0; index < dependency_count; ++index) {
        if (dependency_count > 1024 || !dependencies ||
            dependencies[index].source_length > std::numeric_limits<size_t>::max() - total_source) {
            set_error(error, VJ_L5_ERROR_DEPENDENCY_DENIED, 1,
                      "invalid L5 module dependency bundle");
            return nullptr;
        }
        total_source += dependencies[index].source_length;
    }
    if (total_source > policy->max_source_bytes) {
        set_error(error, VJ_L5_ERROR_SOURCE_TOO_LARGE, 1,
                  "L5 module bundle exceeds policy source limit");
        return nullptr;
    }
    if (!policy_allows_source(impl(capability), VJ_L5_SOURCE_MODULE,
                              entry->source, entry->source_length, error, true)) {
        return nullptr;
    }
    for (size_t index = 0; index < dependency_count; ++index) {
        if (!policy_allows_source(impl(capability), VJ_L5_SOURCE_MODULE,
                                  dependencies[index].source,
                                  dependencies[index].source_length, error, true)) {
            if (error) error->code = VJ_L5_ERROR_DEPENDENCY_DENIED;
            return nullptr;
        }
    }
    std::string owned_entry(entry_name, entry_name_length);
    const uint64_t compile_deadline = l5_deadline_ns(
        vj_platform_get_time_ns(), impl(capability)->policy.max_wall_time_ms);
    BCModule* module = compile_module_bundle(entry, dependencies, dependency_count,
                                             owned_entry.c_str(), compile_deadline, error);
    if (!module) return nullptr;
    auto* artifact = new (std::nothrow) VjL5ArtifactImpl{};
    if (!artifact) {
        bc_module_destroy(module);
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 3,
                  "L5 module bundle artifact allocation failed");
        return nullptr;
    }
    artifact->module = module;
    artifact->mode = VJ_L5_SOURCE_MODULE;
    artifact->entry_name = owned_entry;
    if (!compute_artifact_digest(module, artifact->mode, artifact->entry_name,
                                 &artifact->digest)) {
        bc_module_destroy(module);
        delete artifact;
        set_error(error, VJ_L5_ERROR_INVALID_ARTIFACT, 3,
                  "L5 module bundle digest generation failed");
        return nullptr;
    }
    artifact->identity = bc_module_metadata_identity(module);
    if (artifact->identity == 0) artifact->identity = fnv1a64(entry->source, entry->source_length);
    return reinterpret_cast<VjL5Artifact*>(artifact);
}

void vj_l5_artifact_destroy_impl(VjL5Artifact* artifact) {
    if (!artifact) return;
    auto* value = impl(artifact);
    if (value->published) return;
    bc_module_destroy(value->module);
    delete value;
}

uint64_t vj_l5_artifact_identity_impl(const VjL5Artifact* artifact) {
    return artifact ? impl(artifact)->identity : 0;
}

VjL5SourceMode vj_l5_artifact_mode_impl(const VjL5Artifact* artifact) {
    return artifact ? impl(artifact)->mode : VJ_L5_SOURCE_EXPRESSION;
}

const char* vj_l5_artifact_entry_name_impl(const VjL5Artifact* artifact) {
    return artifact ? impl(artifact)->entry_name.c_str() : "";
}

bool vj_l5_artifact_digest_impl(const VjL5Artifact* artifact,
                                        uint8_t digest[VJ_L5_ARTIFACT_DIGEST_SIZE]) {
    if (!artifact || !digest) return false;
    std::memcpy(digest, impl(artifact)->digest.data(), VJ_L5_ARTIFACT_DIGEST_SIZE);
    return true;
}

bool vj_l5_artifact_attach_signature_impl(
    VjL5Artifact* artifact,
    const uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE],
    const uint8_t signature[VJ_L5_ARTIFACT_SIGNATURE_SIZE],
    VjL5Error* error) {
    clear_error(error);
    if (!artifact || !public_key || !signature || impl(artifact)->published ||
        !impl(artifact)->module || !artifact_digest_matches(impl(artifact))) {
        set_error(error, VJ_L5_ERROR_INVALID_ARTIFACT, 3,
                  "invalid or immutable L5 artifact signature target");
        return false;
    }
    if (!vj_ed25519_verify(signature, impl(artifact)->digest.data(),
                           impl(artifact)->digest.size(), public_key)) {
        set_error(error, VJ_L5_ERROR_SIGNATURE_INVALID, 3,
                  "L5 artifact signature verification failed");
        return false;
    }
    std::memcpy(impl(artifact)->public_key.data(), public_key,
                VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE);
    std::memcpy(impl(artifact)->signature.data(), signature,
                VJ_L5_ARTIFACT_SIGNATURE_SIZE);
    impl(artifact)->has_signature = true;
    return true;
}

bool vj_l5_artifact_is_signed_impl(const VjL5Artifact* artifact) {
    return artifact && impl(artifact)->has_signature;
}

bool vj_l5_artifact_verify_signature_impl(const VjL5Artifact* artifact) {
    return artifact_signature_matches(artifact ? impl(artifact) : nullptr);
}

VjL5ArtifactStore* vj_l5_artifact_store_create_impl(VjL5Error* error) {
    clear_error(error);
    auto* store = new (std::nothrow) VjL5ArtifactStoreImpl{};
    if (!store) {
        set_error(error, VJ_L5_ERROR_OUT_OF_MEMORY, 3, "L5 artifact store allocation failed");
        return nullptr;
    }
    return reinterpret_cast<VjL5ArtifactStore*>(store);
}

bool vj_l5_artifact_store_publish_impl(VjL5ArtifactStore* store,
                                                VjL5Artifact* artifact,
                                                uint64_t* generation_out,
                                                VjL5Error* error) {
    clear_error(error);
    if (!store || !artifact || !generation_out || !impl(artifact)->module ||
        impl(artifact)->published) {
        set_error(error, VJ_L5_ERROR_INVALID_ARTIFACT, 3, "invalid or already published L5 artifact");
        return false;
    }
    auto* selected = store_impl(store);
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->destroying) {
        set_error(error, VJ_L5_ERROR_INVALID_ARTIFACT, 3, "L5 artifact store is draining");
        return false;
    }
    const uint64_t generation = ++selected->next_generation;
    selected->generations.emplace(generation, impl(artifact));
    impl(artifact)->published = true;
    impl(artifact)->store = selected;
    selected->active_generation = generation;
    *generation_out = generation;
    return true;
}

 const VjL5Artifact* vj_l5_artifact_store_active_impl(const VjL5ArtifactStore* store) {
    if (!store) return nullptr;
    auto* selected = const_cast<VjL5ArtifactStoreImpl*>(store_impl(store));
    std::lock_guard<std::mutex> lock(selected->mutex);
    auto it = selected->generations.find(selected->active_generation);
    return it == selected->generations.end()
        ? nullptr
        : reinterpret_cast<const VjL5Artifact*>(it->second);
}

 const VjL5Artifact* vj_l5_artifact_store_acquire_active_impl(VjL5ArtifactStore* store) {
    if (!store) return nullptr;
    auto* selected = store_impl(store);
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->destroying) return nullptr;
    auto it = selected->generations.find(selected->active_generation);
    if (it == selected->generations.end()) return nullptr;
    ++selected->active_leases;
    return reinterpret_cast<const VjL5Artifact*>(it->second);
}

void vj_l5_artifact_store_release_active_impl(const VjL5Artifact* artifact) {
    if (!artifact || !impl(artifact)->store) return;
    auto* selected = impl(artifact)->store;
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->active_leases > 0) --selected->active_leases;
    selected->lifecycle_changed.notify_all();
}

uint64_t vj_l5_artifact_store_active_generation_impl(const VjL5ArtifactStore* store) {
    if (!store) return 0;
    auto* selected = const_cast<VjL5ArtifactStoreImpl*>(store_impl(store));
    std::lock_guard<std::mutex> lock(selected->mutex);
    return selected->active_generation;
}

bool vj_l5_artifact_store_rollback_impl(VjL5ArtifactStore* store,
                                                 uint64_t generation,
                                                 VjL5Error* error) {
    clear_error(error);
    if (!store || generation == 0) {
        set_error(error, VJ_L5_ERROR_INVALID_ARGUMENT, 3, "invalid L5 artifact generation");
        return false;
    }
    auto* selected = store_impl(store);
    std::lock_guard<std::mutex> lock(selected->mutex);
    if (selected->destroying) {
        set_error(error, VJ_L5_ERROR_INVALID_ARTIFACT, 3, "L5 artifact store is draining");
        return false;
    }
    if (selected->generations.find(generation) == selected->generations.end()) {
        set_error(error, VJ_L5_ERROR_INVALID_ARTIFACT, 3, "L5 artifact generation is unavailable");
        return false;
    }
    selected->active_generation = generation;
    return true;
}

void vj_l5_artifact_store_destroy_impl(VjL5ArtifactStore* store) {
    if (!store) return;
    auto* selected = store_impl(store);
    {
        std::unique_lock<std::mutex> lock(selected->mutex);
        selected->destroying = true;
        selected->lifecycle_changed.wait(lock, [selected]() {
            return selected->active_leases == 0 && selected->in_flight_executions == 0;
        });
        for (auto& entry : selected->generations) {
            entry.second->published = false;
            entry.second->store = nullptr;
            bc_module_destroy(entry.second->module);
            delete entry.second;
        }
        selected->generations.clear();
    }
    delete selected;
}

bool vj_l5_execute_target_with_args_impl(
    VjL5Capability* capability, const VjL5Artifact* artifact,
    VjL5ExecutionTarget target, VjValue* args, size_t arg_count,
    VjL5ExecutionResult* result) {
    clear_result(result);
    if (!result || !capability || !artifact || !impl(artifact)->module) return false;
    CapabilityOperationLease capability_lease(capability);
    if (!capability_lease.acquired()) {
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 capability is being destroyed");
        return false;
    }
    ArtifactExecutionLease execution_lease(artifact);
    if (!execution_lease.acquired()) {
        result->code = VJ_L5_ERROR_INVALID_ARTIFACT;
        std::snprintf(result->message, sizeof(result->message), "L5 artifact store is draining");
        return false;
    }
    if (target != VJ_L5_TARGET_BYTECODE_VM && target != VJ_L5_TARGET_NATIVE) {
        result->code = VJ_L5_ERROR_INVALID_ARGUMENT;
        std::snprintf(result->message, sizeof(result->message),
                      "invalid L5 execution target");
        return false;
    }
    if (arg_count > 255 || (arg_count != 0 && !args)) {
        result->code = VJ_L5_ERROR_INVALID_ARGUMENT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 argument vector is invalid or exceeds the bounded arity");
        return false;
    }
    for (size_t index = 0; index < arg_count; ++index) {
        const VjValue argument = args[index];
        const uint64_t scalar_tag = argument.bits & (QNAN_TAG_MASK | TAG_MASK);
        const bool scalar = vj_is_double(argument) ||
                            scalar_tag == (QNAN | (static_cast<uint64_t>(VJ_TAG_NULL) << TAG_SHIFT)) ||
                            scalar_tag == (QNAN | (static_cast<uint64_t>(VJ_TAG_BOOL) << TAG_SHIFT)) ||
                            scalar_tag == (QNAN | (static_cast<uint64_t>(VJ_TAG_INT) << TAG_SHIFT)) ||
                            native_is_string_value(argument) || native_is_array_value(argument) ||
                            native_is_object_value(argument);
        if (!scalar) {
            result->code = VJ_L5_ERROR_INVALID_ARGUMENT;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 arguments must be scalar values");
            return false;
        }
    }
    auto* cap = impl(capability);
    if (cap->revoked.load(std::memory_order_acquire)) {
        result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        std::snprintf(result->message, sizeof(result->message), "L5 capability is revoked");
        return false;
    }
    const BCModule* module = impl(artifact)->module;
    size_t metadata_size = 0;
    const uint8_t* metadata = bc_metadata_data(module, &metadata_size);
    if (!module->code || module->code_size == 0 ||
        bc_func_find(module, impl(artifact)->entry_name.c_str()) == UINT32_MAX ||
        (metadata && metadata_size > 0 && !bc_metadata_validate(metadata, metadata_size)) ||
        !artifact_digest_matches(impl(artifact))) {
        result->code = VJ_L5_ERROR_INVALID_ARTIFACT;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 artifact failed structural validation");
        return false;
    }
    if (cap->policy.require_artifact_signature &&
        !artifact_signature_matches(impl(artifact))) {
        result->code = VJ_L5_ERROR_SIGNATURE_INVALID;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 artifact publisher signature is required");
        return false;
    }
    VjL5TrustStoreImpl* bound_trust_store = nullptr;
    if (cap->policy.require_artifact_signature) {
        {
            std::lock_guard<std::mutex> capability_lock(cap->lifecycle_mutex);
            bound_trust_store = cap->trust_store;
        }
        if (!bound_trust_store) {
            result->code = VJ_L5_ERROR_TRUST_DENIED;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 signature policy has no bound trust store");
            return false;
        }
        std::lock_guard<std::mutex> trust_lock(bound_trust_store->mutex);
        if (bound_trust_store->destroying ||
            !trust_store_contains_locked(bound_trust_store,
                                         impl(artifact)->public_key.data())) {
            result->code = VJ_L5_ERROR_TRUST_DENIED;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 artifact publisher key is not trusted");
            return false;
        }
    }
    if (target == VJ_L5_TARGET_NATIVE) {
        if (arg_count != impl(artifact)->native_arg_count) {
            result->code = VJ_L5_ERROR_POLICY_DENIED;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 native entry argument arity is not supported by this artifact");
            return false;
        }
        if (impl(artifact)->native_arg_types.size() != arg_count) {
            result->code = VJ_L5_ERROR_POLICY_DENIED;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 native entry has no validated argument signature");
            return false;
        }
        for (size_t index = 0; index < arg_count; ++index) {
            const uint32_t expected_type_id = index < impl(artifact)->native_arg_type_ids.size()
                ? impl(artifact)->native_arg_type_ids[index] : 0;
            if (!native_argument_matches(args[index], impl(artifact)->native_arg_types[index],
                                         expected_type_id, 0,
                                         &impl(artifact)->native_struct_schemas)) {
                result->code = VJ_L5_ERROR_INVALID_ARGUMENT;
                std::snprintf(result->message, sizeof(result->message),
                              "L5 native argument type does not match the entry signature");
                return false;
            }
        }
        if (!cap->policy.allow_native) {
            result->code = VJ_L5_ERROR_POLICY_DENIED;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 native execution requires explicit native policy opt-in");
            return false;
        }
        if (!impl(artifact)->native_scalar_expression) {
            result->code = VJ_L5_ERROR_POLICY_DENIED;
            std::snprintf(result->message, sizeof(result->message),
                          "L5 native execution requires a validated bounded wire adapter");
            return false;
        }
        if (!native_execute_scalar_expression(impl(artifact), args, arg_count,
                                              cap->policy.max_memory_bytes,
                                              cap->policy.max_wall_time_ms,
                                              cap->policy.max_instructions,
                                              cap->policy.max_allocations,
                                              cap->policy.max_output_bytes, &cap->revoked,
                                              result)) return false;
        result->artifact_identity = impl(artifact)->identity;
        char output[256] = {};
        const size_t output_size = vj_value_to_string(result->value, output, sizeof(output));
        if (output_size > cap->policy.max_output_bytes) {
            result->code = VJ_L5_ERROR_OUTPUT_LIMIT;
            std::snprintf(result->message, sizeof(result->message), "L5 output budget exceeded");
            result->value = vj_value_null();
            return false;
        }
        return true;
    }
    std::unique_lock<std::mutex> vm_runtime_lock(g_l5_vm_runtime_mutex);
    VjVMConfig config = vj_vm_default_config();
    config.enable_debug = true;
    config.suppress_errors = true;
    VjVM* vm = vj_vm_create_with_config(&config);
    if (!vm) {
        result->code = VJ_L5_ERROR_OUT_OF_MEMORY;
        std::snprintf(result->message, sizeof(result->message), "L5 VM allocation failed");
        return false;
    }
    vj_value_allocation_meter_init(&vm->l5_allocation_meter);
    void* const previous_allocation_meter =
        vj_value_allocation_meter_enter(&vm->l5_allocation_meter);
    if (vj_vm_load_module(vm, impl(artifact)->module) != VJ_RESULT_OK) {
        vj_value_allocation_meter_leave(previous_allocation_meter);
        if (vm) vj_vm_destroy(vm);
        result->code = VJ_L5_ERROR_INVALID_ARTIFACT;
        std::snprintf(result->message, sizeof(result->message), "L5 artifact could not be loaded");
        return false;
    }
    vm->debug_instruction_budget = cap->policy.max_instructions;
    vm->debug_budget_executed = 0;
    vm->l5_memory_baseline = 0;
    vm->l5_memory_budget = cap->policy.max_memory_bytes;
    vm->l5_allocation_budget = cap->policy.max_allocations;
    vm->l5_revoke_flag = &cap->revoked;
    const uint64_t now_ns = vj_platform_get_time_ns();
    const uint64_t wall_ns = cap->policy.max_wall_time_ms >
            std::numeric_limits<uint64_t>::max() / 1000000ULL
        ? std::numeric_limits<uint64_t>::max()
        : cap->policy.max_wall_time_ms * 1000000ULL;
    vm->l5_deadline_ns = now_ns > std::numeric_limits<uint64_t>::max() - wall_ns
        ? std::numeric_limits<uint64_t>::max()
        : now_ns + wall_ns;
    VjValue value = vj_value_null();
    VjResult execution = vj_vm_call(vm, impl(artifact)->entry_name.c_str(), args,
                                    static_cast<int>(arg_count), &value);
    vj_value_allocation_meter_leave(previous_allocation_meter);
    result->instructions_executed = vm->instructions_executed;
    result->artifact_identity = impl(artifact)->identity;
    if (execution != VJ_RESULT_OK) {
        if (execution == VJ_RESULT_HALTED && vm->l5_limit_reason == 1) {
            result->code = VJ_L5_ERROR_MEMORY_LIMIT;
        } else if (execution == VJ_RESULT_HALTED && vm->l5_limit_reason == 2) {
            result->code = VJ_L5_ERROR_TIME_LIMIT;
        } else if (execution == VJ_RESULT_HALTED && vm->l5_limit_reason == 3) {
            result->code = VJ_L5_ERROR_CAPABILITY_REVOKED;
        } else if (execution == VJ_RESULT_HALTED && vm->l5_limit_reason == 4) {
            result->code = VJ_L5_ERROR_ALLOCATION_LIMIT;
        } else {
            result->code = execution == VJ_RESULT_HALTED ? VJ_L5_ERROR_INSTRUCTION_LIMIT : VJ_L5_ERROR_RUNTIME;
        }
        std::snprintf(result->message, sizeof(result->message), "%s",
                      result->code == VJ_L5_ERROR_MEMORY_LIMIT ? "L5 memory budget exceeded" :
                      result->code == VJ_L5_ERROR_TIME_LIMIT ? "L5 wall-time budget exceeded" :
                      result->code == VJ_L5_ERROR_CAPABILITY_REVOKED ? "L5 capability revoked during execution" :
                      result->code == VJ_L5_ERROR_ALLOCATION_LIMIT ? "L5 allocation count budget exceeded" :
                      result->code == VJ_L5_ERROR_INSTRUCTION_LIMIT ? "L5 instruction budget exceeded" :
                                                                      "L5 execution failed");
        vj_vm_destroy(vm);
        return false;
    }
    // vj_value_to_string reports the number actually written, not the
    // snprintf-required length. Keep a bounded probe large enough to detect
    // small quotas while retaining the hard policy cap for larger values.
    const size_t output_capacity = cap->policy.max_output_bytes < 4096
        ? 4096
        : cap->policy.max_output_bytes + 1;
    char* output = static_cast<char*>(std::malloc(output_capacity));
    if (!output) {
        result->code = VJ_L5_ERROR_OUT_OF_MEMORY;
        std::snprintf(result->message, sizeof(result->message), "L5 output buffer allocation failed");
        vj_vm_release_returned_value(vm, value);
        vj_vm_destroy(vm);
        return false;
    }
    const size_t output_size = vj_value_to_string(value, output, output_capacity);
    std::free(output);
    if (output_size > cap->policy.max_output_bytes) {
        result->code = VJ_L5_ERROR_OUTPUT_LIMIT;
        std::snprintf(result->message, sizeof(result->message), "L5 output budget exceeded");
        vj_vm_release_returned_value(vm, value);
        vj_vm_destroy(vm);
        return false;
    }
    result->code = VJ_L5_ERROR_NONE;
    result->value = value;
    auto* owner = new (std::nothrow) VjL5ExecutionOwner{vm, execution_lease.detach_store()};
    if (!owner) {
        result->code = VJ_L5_ERROR_OUT_OF_MEMORY;
        std::snprintf(result->message, sizeof(result->message),
                      "L5 execution owner allocation failed");
        vj_vm_release_returned_value(vm, value);
        vj_vm_destroy(vm);
        return false;
    }
    result->owner = owner;
    vm_runtime_lock.unlock();
    return true;
}

bool vj_l5_execute_target_impl(VjL5Capability* capability,
                                       const VjL5Artifact* artifact,
                                       VjL5ExecutionTarget target,
                                       VjL5ExecutionResult* result) {
    return vj_l5_execute_target_with_args_impl(capability, artifact, target,
                                           nullptr, 0, result);
}

bool vj_l5_execute_impl(VjL5Capability* capability, const VjL5Artifact* artifact,
                                VjL5ExecutionResult* result) {
    return vj_l5_execute_target_impl(capability, artifact, VJ_L5_TARGET_BYTECODE_VM, result);
}

void vj_l5_execution_result_release_impl(VjL5ExecutionResult* result) {
    if (!result) return;
    if (result->owner) {
        std::lock_guard<std::mutex> vm_runtime_lock(g_l5_vm_runtime_mutex);
        auto* owner = static_cast<VjL5ExecutionOwner*>(result->owner);
        vj_vm_release_returned_value(owner->vm, result->value);
        vj_vm_destroy(owner->vm);
        delete owner;
    }
    result->owner = nullptr;
    result->value = vj_value_null();
}

}  // namespace vj::runtime
