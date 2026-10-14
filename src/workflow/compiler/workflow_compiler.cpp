#include "vj/workflow_compiler.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;

#include "../workflow_input_type.hpp"
#include "vj/ast.hpp"
#include "vj/module.hpp"
#include "vj/token.hpp"
#include "vj/workflow.hpp"

using enum ASTPatternKind;
using enum ASTTypeExprKind;
using enum ASTWorkflowControlKind;

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {

VjWorkflowCompileResult compile_result(VjWorkflowCompileError error,
                                       VjWorkflowIrError ir_error = VJ_WORKFLOW_IR_OK,
                                       size_t statement_index = 0) {
    return VjWorkflowCompileResult{error, ir_error, statement_index};
}

bool append_workflow_type_name(const ASTTypeExpr* type, std::string* output) {
    if (type == nullptr || output == nullptr) return false;
    switch (type->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            if (type->as.named.name == nullptr || type->as.named.length == 0) return false;
            output->append(type->as.named.name, type->as.named.length);
            return true;
        case AST_TYPE_NULLABLE:
            if (!append_workflow_type_name(type->as.nullable.inner, output)) return false;
            output->push_back('?');
            return true;
        case AST_TYPE_APPLIED:
            if (!append_workflow_type_name(type->as.applied.base, output)) return false;
            output->push_back('<');
            for (size_t index = 0; index < type->as.applied.arg_count; ++index) {
                if (index != 0) output->append(", ");
                if (!append_workflow_type_name(type->as.applied.type_args[index], output)) {
                    return false;
                }
            }
            output->push_back('>');
            return true;
        case AST_TYPE_ARRAY:
            output->push_back('[');
            if (!append_workflow_type_name(type->as.array.element_type, output)) return false;
            if (type->as.array.size >= 0) {
                output->push_back(';');
                output->append(std::to_string(type->as.array.size));
            }
            output->push_back(']');
            return true;
        default:
            return false;
    }
}

bool append_workflow_json_literal(const ASTExpr* expression, std::string* output);

VjWorkflowSourceLocation source_anchor(const ASTStmt* statement) {
    const Location& location = statement->location;
    const Location& end = statement->end_location.line != 0
        ? statement->end_location : statement->location;
    const uint32_t line = location.line > UINT32_MAX ? UINT32_MAX :
        static_cast<uint32_t>(location.line);
    const uint32_t column = location.column > UINT32_MAX ? UINT32_MAX :
        static_cast<uint32_t>(location.column);
    const uint32_t end_line = end.line > UINT32_MAX ? UINT32_MAX :
        static_cast<uint32_t>(end.line);
    const uint32_t end_column = end.column > UINT32_MAX ? UINT32_MAX :
        static_cast<uint32_t>(end.column);
    return VjWorkflowSourceLocation{line, column, end_line, end_column};
}

const ASTFuncDecl* find_function(const ASTProgram* program, const char* function_name,
                                 size_t function_name_length) {
    for (size_t index = 0; index < program->decl_count; ++index) {
        const ASTDecl* declaration = program->declarations[index];
        if (declaration != nullptr && declaration->type == DECL_FUNCTION &&
            declaration->as.func.name_length == function_name_length &&
            std::memcmp(declaration->as.func.name, function_name, function_name_length) == 0) {
            return &declaration->as.func;
        }
    }
    return nullptr;
}

const ASTDecl* unwrap_export_declaration(const ASTDecl* declaration);

const ASTDecl* unwrap_export_declaration(const ASTDecl* declaration) {
    if (declaration != nullptr && declaration->type == DECL_EXPORT &&
        declaration->as.export_decl != nullptr &&
        declaration->as.export_decl->kind == EXPORT_DECLARATION) {
        return declaration->as.export_decl->as.decl.declaration;
    }
    return declaration;
}

const ASTDecl* find_schema_type_declaration(const ASTProgram* program,
                                            const char* name,
                                            size_t name_length) {
    if (program == nullptr || name == nullptr || name_length == 0) return nullptr;
    for (size_t index = 0; index < program->decl_count; ++index) {
        const ASTDecl* declaration = unwrap_export_declaration(program->declarations[index]);
        if (declaration == nullptr) continue;
        const char* declaration_name = nullptr;
        size_t declaration_name_length = 0;
        if (declaration->type == DECL_STRUCT) {
            declaration_name = declaration->as.struct_decl.name;
            declaration_name_length = declaration->as.struct_decl.name_length;
        } else if (declaration->type == DECL_TYPE_ALIAS) {
            declaration_name = declaration->as.type_alias.name;
            declaration_name_length = declaration->as.type_alias.name_length;
        }
        if (declaration_name != nullptr && declaration_name_length == name_length &&
            std::memcmp(declaration_name, name, name_length) == 0) {
            return declaration;
        }
    }
    return nullptr;
}

enum class WorkflowResolvedTypeKind {
    Named,
    Applied,
    Array,
};

struct WorkflowResolvedType {
    WorkflowResolvedTypeKind kind = WorkflowResolvedTypeKind::Named;
    std::string name;
    std::vector<WorkflowResolvedType> arguments;
    int64_t array_size = -1;
    bool nullable = false;
    const ASTProgram* scope_program = nullptr;
    const char* scope_path = nullptr;
};

struct WorkflowLowering {
    VjWorkflowIr* workflow;
    const ASTProgram* program;
    const VjWorkflowCompileContext* context;
    VjWorkflowOperationId next_operation_id;
    VjWorkflowBlockId next_block_id;
    VjWorkflowCompileResult failure;
    const char* iteration_item_name;
    size_t iteration_item_name_length;
    struct InputBinding {
        const char* name;
        size_t name_length;
        const char* type_name;
        size_t type_name_length;
        const char* source_type_name;
        size_t source_type_name_length;
        const ASTTypeExpr* type_expr;
    };
    std::vector<InputBinding> inputs;
    std::deque<std::string> input_type_storage;
    std::deque<std::string> input_source_type_storage;
    std::deque<std::string> member_path_storage;
    std::deque<std::string> member_type_storage;
    std::deque<std::string> dynamic_member_input_suffix_storage;
    struct DynamicInputSelectorStorage {
        std::vector<std::string> input_names;
        std::vector<std::string> member_paths;
        std::vector<VjWorkflowDynamicSelectorSpec> descriptors;
    };
    std::deque<DynamicInputSelectorStorage> dynamic_input_selector_storage;
    std::deque<std::string> result_member_path_storage;
    std::deque<std::string> result_member_suffix_path_storage;
    std::deque<std::string> result_member_type_storage;
    std::deque<DynamicInputSelectorStorage> result_selector_storage;
    std::deque<std::string> expression_binding_storage;
    struct LocalBinding {
        const char* name;
        size_t name_length;
        bool is_mutable;
        VjWorkflowArgumentSpec argument;
        WorkflowResolvedType result_type;
        bool has_result_type;
    };
    std::vector<LocalBinding> local_bindings;
    std::deque<std::string> local_argument_storage;
    size_t choose_arm_depth = 0;
    struct SchemaBuildFrame {
        std::string identity;
        std::string schema_name;
        bool incoming_array_boundary;
    };
    std::vector<SchemaBuildFrame> schemas_building;
    std::unordered_map<VjWorkflowBlockId, VjWorkflowOperationId> last_activity_by_block;
    size_t scope_depth = 0;
    size_t parallel_scope_depth = 0;
    size_t non_parallel_owner_depth = 0;
};

struct WorkflowFunctionResolution {
    const ASTFuncDecl* declaration;
    std::string runtime_binding;
    const ASTProgram* owner_program;
    const char* owner_path;
};

WorkflowFunctionResolution resolve_imported_workflow_function(
    const WorkflowLowering* lowering, const VJImportDecl* import,
    const char* exported_name, size_t exported_name_length) {
    if (lowering == nullptr || lowering->context == nullptr ||
        lowering->context->module_loader == nullptr || import == nullptr ||
        import->module_path == nullptr || import->module_path_length == 0 ||
        exported_name == nullptr || exported_name_length == 0 ||
        lowering->context->source_path == nullptr) {
        return WorkflowFunctionResolution{};
    }

    const std::string module_path(import->module_path, import->module_path_length);
    char canonical_path[1024];
    if (!module_loader_resolve_canonical_path(
            lowering->context->module_loader, module_path.c_str(),
            lowering->context->source_path, canonical_path, sizeof(canonical_path))) {
        return WorkflowFunctionResolution{};
    }
    VJModule* module = module_loader_get_ready_module(
        lowering->context->module_loader, canonical_path);
    if (module == nullptr) return WorkflowFunctionResolution{};

    VJModuleSymbol* symbol = module_get_symbol(module, exported_name, exported_name_length);
    if (symbol == nullptr || !symbol->is_function || symbol->declaration == nullptr) {
        return WorkflowFunctionResolution{};
    }
    VJModule* owner = module;
    if (symbol->origin_module_path != nullptr &&
        symbol->origin_module_path_length != 0) {
        VJModule* origin = module_loader_get_ready_module(
            lowering->context->module_loader, symbol->origin_module_path);
        if (origin != nullptr) owner = origin;
    }
    const ASTDecl* declaration = unwrap_export_declaration(symbol->declaration);
    if (declaration == nullptr || declaration->type != DECL_FUNCTION ||
        owner->resolved_path == nullptr) {
        return WorkflowFunctionResolution{};
    }

    const char* link_name = symbol->link_name != nullptr &&
            symbol->link_name_length != 0
        ? symbol->link_name : symbol->name;
    const size_t link_name_length = symbol->link_name != nullptr &&
            symbol->link_name_length != 0
        ? symbol->link_name_length : symbol->name_length;
    if (link_name == nullptr || link_name_length == 0) {
        return WorkflowFunctionResolution{};
    }

    // Native and VM module codegen use the same qualified function identity
    // for imported user functions. The source spelling remains the lookup
    // key; the qualified identity is what the emitted evaluator calls.
    std::string runtime_binding(owner->resolved_path, owner->resolved_path_length);
    runtime_binding.append("::");
    runtime_binding.append(link_name, link_name_length);
    return WorkflowFunctionResolution{&declaration->as.func, std::move(runtime_binding),
                                     owner->ast, owner->resolved_path};
}

WorkflowFunctionResolution find_workflow_function(const WorkflowLowering* lowering,
                                                  const char* function_name,
                                                  size_t function_name_length) {
    if (lowering == nullptr || lowering->program == nullptr || function_name == nullptr ||
        function_name_length == 0) {
        return WorkflowFunctionResolution{};
    }
    if (const ASTFuncDecl* local = find_function(
            lowering->program, function_name, function_name_length)) {
        return WorkflowFunctionResolution{local,
                                          std::string(function_name, function_name_length),
                                          lowering->program,
                                          lowering->context != nullptr
                                              ? lowering->context->source_path : nullptr};
    }
    if (lowering->context == nullptr || lowering->context->module_loader == nullptr) {
        return WorkflowFunctionResolution{};
    }

    const char* separator = static_cast<const char*>(
        std::memchr(function_name, '.', function_name_length));
    size_t separator_length = separator == nullptr ? 0 : 1;
    if (separator == nullptr) {
        for (size_t index = 0; index + 1 < function_name_length; ++index) {
            if (function_name[index] == ':' && function_name[index + 1] == ':') {
                separator = function_name + index;
                separator_length = 2;
                break;
            }
        }
    }
    for (size_t import_index = 0; import_index < lowering->program->import_count;
         ++import_index) {
        const VJImportDecl* import = lowering->program->imports[import_index];
        if (import == nullptr) continue;

        if (import->kind == IMPORT_NAMED) {
            for (size_t specifier_index = 0; specifier_index < import->specifier_count;
                 ++specifier_index) {
                const VJImportSpecifier& specifier = import->specifiers[specifier_index];
                const char* local_name = specifier.alias != nullptr
                    ? specifier.alias : specifier.name;
                const size_t local_name_length = specifier.alias != nullptr
                    ? specifier.alias_length : specifier.name_length;
                if (local_name != nullptr && local_name_length == function_name_length &&
                    std::memcmp(local_name, function_name, function_name_length) == 0) {
                    return resolve_imported_workflow_function(
                        lowering, import, specifier.name, specifier.name_length);
                }
            }
        }

        if ((import->kind == IMPORT_NAMESPACE || import->kind == IMPORT_MODULE_ALIAS) &&
            separator != nullptr && separator != function_name &&
            separator + separator_length < function_name + function_name_length) {
            const char* namespace_name = import->namespace_alias;
            size_t namespace_name_length = import->namespace_alias_length;
            if ((namespace_name == nullptr || namespace_name_length == 0) &&
                import->specifier_count != 0) {
                const VJImportSpecifier& specifier = import->specifiers[0];
                namespace_name = specifier.alias != nullptr
                    ? specifier.alias : specifier.name;
                namespace_name_length = specifier.alias != nullptr
                    ? specifier.alias_length : specifier.name_length;
            }
            const size_t namespace_length = static_cast<size_t>(separator - function_name);
            if (namespace_name != nullptr && namespace_name_length == namespace_length &&
                std::memcmp(namespace_name, function_name, namespace_length) == 0) {
                const char* exported_name = separator + separator_length;
                const size_t exported_name_length = static_cast<size_t>(
                    function_name + function_name_length - exported_name);
                if (std::memchr(exported_name, '.', exported_name_length) != nullptr ||
                    (separator_length == 2 &&
                     std::memchr(exported_name, ':', exported_name_length) != nullptr)) {
                    continue;
                }
                return resolve_imported_workflow_function(
                    lowering, import, exported_name, exported_name_length);
            }
        }
    }
    return WorkflowFunctionResolution{};
}

struct WorkflowTypeDeclarationResolution {
    const ASTDecl* declaration;
    const ASTProgram* owner_program;
    const char* owner_path;
};

WorkflowTypeDeclarationResolution find_schema_type_declaration(
    const WorkflowLowering* lowering,
    const ASTProgram* program,
    const char* source_path,
    const char* name,
    size_t name_length) {
    if (lowering == nullptr) return WorkflowTypeDeclarationResolution{};
    if (const ASTDecl* local =
            find_schema_type_declaration(program, name, name_length)) {
        return WorkflowTypeDeclarationResolution{local, program, source_path};
    }
    if (lowering->context == nullptr || lowering->context->module_loader == nullptr ||
        source_path == nullptr || program == nullptr) {
        return WorkflowTypeDeclarationResolution{};
    }
    const auto resolve_imported_type =
        [lowering, source_path](const VJImportDecl* import,
                                const char* exported_name,
                                size_t exported_name_length) {
            if (import == nullptr || import->module_path == nullptr ||
                import->module_path_length == 0 || exported_name == nullptr ||
                exported_name_length == 0) return WorkflowTypeDeclarationResolution{};
            const std::string module_path(import->module_path,
                                          import->module_path_length);
            char canonical_path[1024];
            if (!module_loader_resolve_canonical_path(
                    lowering->context->module_loader, module_path.c_str(), source_path,
                    canonical_path, sizeof(canonical_path))) {
                return WorkflowTypeDeclarationResolution{};
            }
            VJModule* module = module_loader_get_ready_module(
                lowering->context->module_loader, canonical_path);
            if (module == nullptr) return WorkflowTypeDeclarationResolution{};
            VJModuleSymbol* symbol = module_get_symbol(
                module, exported_name, exported_name_length);
            VJModule* owner = module;
            if (symbol != nullptr && symbol->origin_module_path != nullptr) {
                VJModule* origin = module_loader_get_ready_module(
                    lowering->context->module_loader, symbol->origin_module_path);
                if (origin != nullptr) owner = origin;
            }
            const ASTDecl* declaration = symbol != nullptr
                ? unwrap_export_declaration(symbol->declaration) : nullptr;
            if (symbol == nullptr || !symbol->is_type || declaration == nullptr ||
                (declaration->type != DECL_STRUCT &&
                 declaration->type != DECL_TYPE_ALIAS) || owner->ast == nullptr) {
                return WorkflowTypeDeclarationResolution{};
            }
            return WorkflowTypeDeclarationResolution{declaration, owner->ast,
                                                     owner->resolved_path};
        };
    for (size_t import_index = 0; import_index < program->import_count;
         ++import_index) {
        const VJImportDecl* import = program->imports[import_index];
        if (import == nullptr) {
            continue;
        }
        const char* member_separator = static_cast<const char*>(
            std::memchr(name, '.', name_length));
        if (member_separator != nullptr && member_separator != name &&
            member_separator + 1 < name + name_length &&
            (import->kind == IMPORT_NAMESPACE || import->kind == IMPORT_MODULE_ALIAS)) {
            const size_t namespace_length = static_cast<size_t>(member_separator - name);
            const char* namespace_name = import->namespace_alias;
            size_t namespace_name_length = import->namespace_alias_length;
            if ((namespace_name == nullptr || namespace_name_length == 0) &&
                import->specifier_count != 0) {
                const VJImportSpecifier& specifier = import->specifiers[0];
                namespace_name = specifier.alias != nullptr
                    ? specifier.alias : specifier.name;
                namespace_name_length = specifier.alias != nullptr
                    ? specifier.alias_length : specifier.name_length;
            }
            if (namespace_name != nullptr && namespace_name_length == namespace_length &&
                std::memcmp(namespace_name, name, namespace_length) == 0) {
                const char* exported_name = member_separator + 1;
                const size_t exported_name_length = static_cast<size_t>(
                    name + name_length - exported_name);
                return resolve_imported_type(import, exported_name,
                                             exported_name_length);
            }
        }
        if (import->kind != IMPORT_NAMED) continue;
        for (size_t specifier_index = 0; specifier_index < import->specifier_count;
             ++specifier_index) {
            const VJImportSpecifier& specifier = import->specifiers[specifier_index];
            const char* local_name = specifier.alias != nullptr ? specifier.alias : specifier.name;
            const size_t local_name_length = specifier.alias != nullptr
                ? specifier.alias_length : specifier.name_length;
            if (local_name == nullptr || local_name_length != name_length ||
                std::memcmp(local_name, name, name_length) != 0) {
                continue;
            }
            return resolve_imported_type(import, specifier.name,
                                         specifier.name_length);
        }
    }
    return WorkflowTypeDeclarationResolution{};
}

struct WorkflowStructResolution {
    const ASTStructDecl* declaration;
    const ASTProgram* owner_program;
    const char* owner_path;
};

WorkflowStructResolution find_schema_struct(const WorkflowLowering* lowering,
                                            const ASTProgram* program,
                                            const char* source_path,
                                            const char* name, size_t name_length) {
    const WorkflowTypeDeclarationResolution resolution =
        find_schema_type_declaration(lowering, program, source_path, name, name_length);
    if (resolution.declaration == nullptr ||
        resolution.declaration->type != DECL_STRUCT) {
        return WorkflowStructResolution{};
    }
    return WorkflowStructResolution{&resolution.declaration->as.struct_decl,
                                    resolution.owner_program,
                                    resolution.owner_path};
}

std::string workflow_schema_type_name(const char* type_name, size_t type_name_length,
                                      const std::string& schema_name) {
    const VjWorkflowInputTypeIdentity identity =
        vj_workflow_parse_input_type_identity(type_name, type_name_length);
    if (identity.named_leaf == nullptr || identity.named_leaf_length == 0 ||
        identity.named_leaf < type_name ||
        static_cast<size_t>(identity.named_leaf - type_name) > type_name_length ||
        identity.named_leaf_length >
            type_name_length - static_cast<size_t>(identity.named_leaf - type_name)) {
        return std::string{};
    }
    const size_t leaf_offset = static_cast<size_t>(identity.named_leaf - type_name);
    std::string result(type_name, leaf_offset);
    result.append(schema_name);
    result.append(type_name + leaf_offset + identity.named_leaf_length,
                  type_name_length - leaf_offset - identity.named_leaf_length);
    return result;
}

bool workflow_schema_cycle_is_productive(
    const std::vector<WorkflowLowering::SchemaBuildFrame>& frames,
    const std::string& identity,
    const std::string& schema_name,
    bool incoming_array_boundary,
    bool* out_cycle_found) {
    if (out_cycle_found != nullptr) *out_cycle_found = false;
    for (size_t index = 0; index < frames.size(); ++index) {
        if (frames[index].identity != identity) continue;
        if (out_cycle_found != nullptr) *out_cycle_found = true;
        if (frames[index].schema_name != schema_name) return false;
        bool productive = incoming_array_boundary;
        for (size_t nested = index + 1; nested < frames.size(); ++nested) {
            productive = productive || frames[nested].incoming_array_boundary;
        }
        return productive;
    }
    return false;
}

struct WorkflowTypeBinding {
    std::string name;
    WorkflowResolvedType type;
};

bool resolve_workflow_type(const ASTTypeExpr* type,
                           const std::vector<WorkflowTypeBinding>& bindings,
                           const ASTProgram* scope_program,
                           const char* scope_path,
                           WorkflowResolvedType* out_type) {
    if (type == nullptr || out_type == nullptr) return false;
    switch (type->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
            if (type->as.named.name == nullptr || type->as.named.length == 0) return false;
            out_type->kind = WorkflowResolvedTypeKind::Named;
            out_type->name.assign(type->as.named.name, type->as.named.length);
            out_type->arguments.clear();
            out_type->array_size = -1;
            out_type->scope_program = scope_program;
            out_type->scope_path = scope_path;
            return true;
        case AST_TYPE_GENERIC_PARAM:
            if (type->as.named.name == nullptr || type->as.named.length == 0) return false;
            for (auto binding = bindings.rbegin(); binding != bindings.rend(); ++binding) {
                if (binding->name.size() == type->as.named.length &&
                    std::memcmp(binding->name.data(), type->as.named.name,
                                type->as.named.length) == 0) {
                    *out_type = binding->type;
                    return true;
                }
            }
            return false;
        case AST_TYPE_NULLABLE: {
            if (!resolve_workflow_type(type->as.nullable.inner, bindings, scope_program,
                                       scope_path, out_type)) {
                return false;
            }
            out_type->nullable = true;
            return true;
        }
        case AST_TYPE_APPLIED: {
            WorkflowResolvedType base;
            if (!resolve_workflow_type(type->as.applied.base, bindings, scope_program,
                                       scope_path, &base) ||
                base.kind != WorkflowResolvedTypeKind::Named || base.name.empty() ||
                type->as.applied.arg_count == 0 || type->as.applied.type_args == nullptr) {
                return false;
            }
            out_type->kind = WorkflowResolvedTypeKind::Applied;
            out_type->name = std::move(base.name);
            out_type->scope_program = base.scope_program;
            out_type->scope_path = base.scope_path;
            out_type->arguments.clear();
            out_type->array_size = -1;
            out_type->arguments.reserve(type->as.applied.arg_count);
            for (size_t index = 0; index < type->as.applied.arg_count; ++index) {
                WorkflowResolvedType argument;
                if (!resolve_workflow_type(type->as.applied.type_args[index], bindings,
                                           scope_program, scope_path, &argument)) {
                    return false;
                }
                out_type->arguments.push_back(std::move(argument));
            }
            return true;
        }
        case AST_TYPE_ARRAY: {
            if (type->as.array.size < -1 || type->as.array.element_type == nullptr) return false;
            WorkflowResolvedType element;
            if (!resolve_workflow_type(type->as.array.element_type, bindings,
                                       scope_program, scope_path, &element)) {
                return false;
            }
            out_type->kind = WorkflowResolvedTypeKind::Array;
            out_type->name.clear();
            out_type->arguments.clear();
            out_type->arguments.push_back(std::move(element));
            out_type->array_size = type->as.array.size;
            out_type->scope_program = scope_program;
            out_type->scope_path = scope_path;
            return true;
        }
        default:
            return false;
    }
}

bool workflow_resolved_type_assignable(const WorkflowResolvedType& target,
                                       const WorkflowResolvedType& source) {
    // Nullability is covariant at every type boundary: a non-nullable value
    // may flow into T?, but a T? value must never flow into T.
    if (source.nullable && !target.nullable) return false;
    WorkflowResolvedType target_base = target;
    WorkflowResolvedType source_base = source;
    target_base.nullable = false;
    source_base.nullable = false;

    if (target_base.kind == WorkflowResolvedTypeKind::Named &&
        target_base.name == "any") return true;
    if (target_base.kind != source_base.kind) return false;
    switch (target_base.kind) {
        case WorkflowResolvedTypeKind::Named:
            return target_base.name == source_base.name;
        case WorkflowResolvedTypeKind::Applied:
            if (target_base.name != source_base.name ||
                target_base.arguments.size() != source_base.arguments.size()) return false;
            for (size_t index = 0; index < target_base.arguments.size(); ++index) {
                if (!workflow_resolved_type_assignable(
                        target_base.arguments[index], source_base.arguments[index])) return false;
            }
            return true;
        case WorkflowResolvedTypeKind::Array:
            if (target_base.arguments.size() != 1 || source_base.arguments.size() != 1 ||
                (target_base.array_size >= 0 &&
                 target_base.array_size != source_base.array_size)) return false;
            return workflow_resolved_type_assignable(
                target_base.arguments[0], source_base.arguments[0]);
    }
    return false;
}

bool append_resolved_workflow_type(const WorkflowResolvedType& type,
                                   std::string* output) {
    if (output == nullptr) return false;
    switch (type.kind) {
        case WorkflowResolvedTypeKind::Named:
            if (type.name.empty() || !type.arguments.empty()) return false;
            output->append(type.name);
            if (type.nullable) output->push_back('?');
            return true;
        case WorkflowResolvedTypeKind::Applied:
            if (type.name.empty() || type.arguments.empty()) return false;
            output->append(type.name);
            output->push_back('<');
            for (size_t index = 0; index < type.arguments.size(); ++index) {
                if (index != 0) output->append(", ");
                if (!append_resolved_workflow_type(type.arguments[index], output)) return false;
            }
            output->push_back('>');
            if (type.nullable) output->push_back('?');
            return true;
        case WorkflowResolvedTypeKind::Array:
            if (type.arguments.size() != 1) return false;
            output->push_back('[');
            if (!append_resolved_workflow_type(type.arguments[0], output)) return false;
            if (type.array_size >= 0) {
                output->push_back(';');
                output->append(std::to_string(type.array_size));
            }
            output->push_back(']');
            if (type.nullable) output->push_back('?');
            return true;
    }
    return false;
}

std::string workflow_resolved_schema_type_name(const WorkflowResolvedType& type,
                                               const std::string& schema_name) {
    std::string result;
    if (type.kind != WorkflowResolvedTypeKind::Array) {
        result = schema_name;
    } else {
        if (type.arguments.size() != 1) return std::string{};
        std::string element = workflow_resolved_schema_type_name(type.arguments[0], schema_name);
        if (element.empty()) return std::string{};
        result = "[" + element;
        if (type.array_size >= 0) {
            result.push_back(';');
            result.append(std::to_string(type.array_size));
        }
        result.push_back(']');
    }
    if (type.nullable) result.push_back('?');
    return result;
}

std::string workflow_resolved_schema_leaf_identity(const WorkflowResolvedType& type) {
    std::string identity;
    if (!append_resolved_workflow_type(type, &identity)) return std::string{};
    // Nullability belongs to the field edge, not to the registered schema
    // node. Thus Tree<int>? references the same schema node as Tree<int>.
    if (type.nullable && !identity.empty() && identity.back() == '?') {
        identity.pop_back();
    }
    return identity;
}

const WorkflowResolvedType* workflow_resolved_leaf(const WorkflowResolvedType& type,
                                                   size_t* out_array_depth) {
    const WorkflowResolvedType* current = &type;
    size_t depth = 0;
    while (current->kind == WorkflowResolvedTypeKind::Array) {
        if (current->arguments.size() != 1) return nullptr;
        current = &current->arguments[0];
        ++depth;
    }
    if (out_array_depth != nullptr) *out_array_depth = depth;
    return current;
}

bool bind_workflow_type_parameters(const ASTTypeParam* parameters,
                                   size_t parameter_count,
                                   const WorkflowResolvedType& applied_type,
                                   const ASTProgram* owner_program,
                                   const char* owner_path,
                                   std::vector<WorkflowTypeBinding>* out_bindings) {
    if (out_bindings == nullptr ||
        (applied_type.kind != WorkflowResolvedTypeKind::Named &&
         applied_type.kind != WorkflowResolvedTypeKind::Applied) ||
        (parameter_count == 0 && applied_type.kind != WorkflowResolvedTypeKind::Named) ||
        applied_type.arguments.size() > parameter_count ||
        (parameter_count != 0 && parameters == nullptr)) {
        return false;
    }
    out_bindings->clear();
    out_bindings->reserve(parameter_count);
    for (size_t index = 0; index < parameter_count; ++index) {
        const ASTTypeParam& parameter = parameters[index];
        if (parameter.name == nullptr || parameter.name_length == 0) return false;
        WorkflowResolvedType argument;
        if (index < applied_type.arguments.size()) {
            argument = applied_type.arguments[index];
        } else if (parameter.default_type != nullptr &&
                   resolve_workflow_type(parameter.default_type, *out_bindings,
                                         owner_program, owner_path, &argument)) {
            // Defaults may reference preceding type parameters.
        } else {
            return false;
        }
        out_bindings->push_back(WorkflowTypeBinding{
            std::string(parameter.name, parameter.name_length), std::move(argument)});
    }
    return true;
}

bool expand_workflow_type_aliases(WorkflowLowering* lowering,
                                 const WorkflowResolvedType& input,
                                 WorkflowResolvedType* out_type) {
    if (lowering == nullptr || out_type == nullptr) return false;
    WorkflowResolvedType current = input;
    std::vector<std::string> aliases;
    for (;;) {
        if (current.kind == WorkflowResolvedTypeKind::Array) {
            if (current.arguments.size() != 1) return false;
            WorkflowResolvedType element;
            if (!expand_workflow_type_aliases(lowering, current.arguments[0], &element)) {
                return false;
            }
            current.arguments[0] = std::move(element);
            *out_type = std::move(current);
            return true;
        }
        if (current.name.empty()) return false;
        const WorkflowTypeDeclarationResolution resolution = find_schema_type_declaration(
            lowering,
            current.scope_program != nullptr ? current.scope_program : lowering->program,
            current.scope_path != nullptr
                ? current.scope_path
                : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
            current.name.c_str(), current.name.size());
        if (resolution.declaration == nullptr ||
            resolution.declaration->type != DECL_TYPE_ALIAS) {
            *out_type = std::move(current);
            return true;
        }
        const ASTTypeAliasDecl& alias = resolution.declaration->as.type_alias;
        std::string alias_identity = resolution.owner_path != nullptr
            ? std::string(resolution.owner_path) : std::string("<entry>");
        alias_identity.push_back('#');
        alias_identity.append(alias.name, alias.name_length);
        for (const std::string& active : aliases) {
            if (active == alias_identity) return false;
        }
        aliases.push_back(std::move(alias_identity));

        std::vector<WorkflowTypeBinding> bindings;
        if (!bind_workflow_type_parameters(
                alias.type_params, alias.type_param_count, current,
                resolution.owner_program, resolution.owner_path, &bindings) ||
            alias.aliased_type == nullptr) {
            return false;
        }
        WorkflowResolvedType target;
        if (!resolve_workflow_type(alias.aliased_type, bindings,
                                   resolution.owner_program, resolution.owner_path, &target)) {
            return false;
        }
        target.nullable = target.nullable || current.nullable;
        current = std::move(target);
    }
}

bool ensure_resolved_workflow_schema(WorkflowLowering* lowering,
                                     const ASTProgram* scope_program,
                                     const char* scope_path,
                                     const WorkflowResolvedType& type,
                                     const std::string& schema_name,
                                     std::string* out_type_name) {
    if (lowering == nullptr) return false;
    std::string canonical_type;
    if (!append_resolved_workflow_type(type, &canonical_type)) return false;
    const VjWorkflowInputTypeIdentity identity = vj_workflow_parse_input_type_identity(
        canonical_type.c_str(), canonical_type.size());
    if (identity.leaf != VjWorkflowInputLeafKind::Invalid) {
        if (out_type_name != nullptr) *out_type_name = std::move(canonical_type);
        return true;
    }

    size_t array_depth = 0;
    const WorkflowResolvedType* leaf = workflow_resolved_leaf(type, &array_depth);
    if (leaf == nullptr ||
        (leaf->kind != WorkflowResolvedTypeKind::Named &&
         leaf->kind != WorkflowResolvedTypeKind::Applied) || leaf->name.empty()) {
        return false;
    }
    VjWorkflowSchemaSpec existing{};
    if (vj_workflow_ir_find_schema(lowering->workflow, schema_name.c_str(),
                                   schema_name.size(), &existing) == VJ_WORKFLOW_IR_OK) {
        if (out_type_name != nullptr) {
            *out_type_name = workflow_resolved_schema_type_name(type, schema_name);
        }
        return true;
    }

    const WorkflowTypeDeclarationResolution type_resolution = find_schema_type_declaration(
        lowering, leaf->scope_program != nullptr ? leaf->scope_program : scope_program,
        leaf->scope_path != nullptr ? leaf->scope_path : scope_path,
        leaf->name.c_str(), leaf->name.size());
    const ASTDecl* type_declaration = type_resolution.declaration;
    if (type_declaration == nullptr) return false;

    const ASTTypeParam* type_parameters = nullptr;
    size_t type_parameter_count = 0;
    const char* declaration_name = nullptr;
    size_t declaration_name_length = 0;
    if (type_declaration->type == DECL_STRUCT) {
        type_parameters = type_declaration->as.struct_decl.type_params;
        type_parameter_count = type_declaration->as.struct_decl.type_param_count;
        declaration_name = type_declaration->as.struct_decl.name;
        declaration_name_length = type_declaration->as.struct_decl.name_length;
    } else if (type_declaration->type == DECL_TYPE_ALIAS) {
        type_parameters = type_declaration->as.type_alias.type_params;
        type_parameter_count = type_declaration->as.type_alias.type_param_count;
        declaration_name = type_declaration->as.type_alias.name;
        declaration_name_length = type_declaration->as.type_alias.name_length;
    } else {
        return false;
    }

    // An imported type may be referenced through an entry-module alias while
    // its recursive fields use the defining declaration name. Schema identity
    // must follow that declaration so productive recursion has one node.
    std::string effective_schema_name = schema_name;
    if (type_declaration->type == DECL_STRUCT &&
        leaf->kind == WorkflowResolvedTypeKind::Applied &&
        type_resolution.owner_program != lowering->program) {
        WorkflowResolvedType canonical_leaf = *leaf;
        canonical_leaf.name.assign(declaration_name, declaration_name_length);
        effective_schema_name = workflow_resolved_schema_leaf_identity(canonical_leaf);
        if (effective_schema_name.empty()) return false;
    }

    if (effective_schema_name != schema_name &&
        vj_workflow_ir_find_schema(lowering->workflow, effective_schema_name.c_str(),
                                   effective_schema_name.size(), &existing) == VJ_WORKFLOW_IR_OK) {
        if (out_type_name != nullptr) {
            *out_type_name = workflow_resolved_schema_type_name(type, effective_schema_name);
        }
        return true;
    }

    std::vector<WorkflowTypeBinding> bindings;
    if (!bind_workflow_type_parameters(
            type_parameters, type_parameter_count, *leaf,
            type_resolution.owner_program, type_resolution.owner_path, &bindings)) {
        return false;
    }

    std::string source_identity = type_resolution.owner_path != nullptr
        ? std::string(type_resolution.owner_path) : std::string("<entry>");
    source_identity.push_back('#');
    source_identity.append(declaration_name, declaration_name_length);
    bool cycle_found = false;
    if (workflow_schema_cycle_is_productive(
            lowering->schemas_building, source_identity, effective_schema_name,
            array_depth != 0,
            &cycle_found)) {
        if (out_type_name != nullptr) {
            *out_type_name = workflow_resolved_schema_type_name(type, effective_schema_name);
        }
        return true;
    }
    if (cycle_found) return false;
    lowering->schemas_building.push_back(
        WorkflowLowering::SchemaBuildFrame{source_identity, effective_schema_name,
                                           array_depth != 0});

    if (type_declaration->type == DECL_TYPE_ALIAS) {
        WorkflowResolvedType aliased_type;
        std::string registered_alias_type;
        const bool resolved = type_declaration->as.type_alias.aliased_type != nullptr &&
            resolve_workflow_type(type_declaration->as.type_alias.aliased_type, bindings,
                                  type_resolution.owner_program,
                                  type_resolution.owner_path, &aliased_type) &&
            ensure_resolved_workflow_schema(
                lowering, type_resolution.owner_program, type_resolution.owner_path,
                aliased_type, schema_name, &registered_alias_type);
        lowering->schemas_building.pop_back();
        if (!resolved) return false;
        if (out_type_name != nullptr) {
            *out_type_name = workflow_resolved_schema_type_name(type, registered_alias_type);
        }
        return true;
    }

    const ASTStructDecl* declaration = &type_declaration->as.struct_decl;
    WorkflowResolvedType canonical_leaf = *leaf;
    canonical_leaf.name.assign(declaration_name, declaration_name_length);
    std::string current_leaf_identity =
        workflow_resolved_schema_leaf_identity(canonical_leaf);
    if (current_leaf_identity.empty()) {
        lowering->schemas_building.pop_back();
        return false;
    }

    std::vector<std::string> field_names;
    std::vector<std::string> field_types;
    field_names.reserve(declaration->field_count);
    field_types.reserve(declaration->field_count);
    bool valid = true;
    for (size_t index = 0; index < declaration->field_count; ++index) {
        const ASTStructFieldDecl& field = declaration->fields[index];
        WorkflowResolvedType field_type;
        if (field.name == nullptr || field.name_length == 0 || field.type_expr == nullptr ||
            !resolve_workflow_type(field.type_expr, bindings,
                                   type_resolution.owner_program,
                                   type_resolution.owner_path, &field_type)) {
            valid = false;
            break;
        }
        field_names.emplace_back(field.name, field.name_length);
        std::string field_canonical;
        if (!append_resolved_workflow_type(field_type, &field_canonical)) {
            valid = false;
            break;
        }
        const VjWorkflowInputTypeIdentity field_identity = vj_workflow_parse_input_type_identity(
            field_canonical.c_str(), field_canonical.size());
        if (field_identity.leaf != VjWorkflowInputLeafKind::Invalid) {
            field_types.push_back(std::move(field_canonical));
            continue;
        }
        size_t field_array_depth = 0;
        const WorkflowResolvedType* field_leaf = workflow_resolved_leaf(
            field_type, &field_array_depth);
        if (field_leaf == nullptr || field_leaf->name.empty()) {
            valid = false;
            break;
        }
        const WorkflowTypeDeclarationResolution field_resolution = find_schema_type_declaration(
            lowering,
            field_leaf->scope_program != nullptr
                ? field_leaf->scope_program : type_resolution.owner_program,
            field_leaf->scope_path != nullptr
                ? field_leaf->scope_path : type_resolution.owner_path,
            field_leaf->name.c_str(), field_leaf->name.size());
        if (field_resolution.declaration == nullptr) {
            valid = false;
            break;
        }
        std::string field_leaf_identity =
            workflow_resolved_schema_leaf_identity(*field_leaf);
        if (field_leaf_identity.empty()) {
            valid = false;
            break;
        }
        const bool remains_in_entry =
            field_leaf->scope_program == lowering->program &&
            field_resolution.owner_program == lowering->program;
        const bool same_specialization =
            field_resolution.declaration == type_declaration &&
            field_leaf_identity == current_leaf_identity;
        const std::string field_schema_name = same_specialization
            ? effective_schema_name
            : (remains_in_entry
                ? field_leaf_identity : effective_schema_name + "::" + field_leaf_identity);
        std::string registered_field_type;
        if (!ensure_resolved_workflow_schema(
                lowering,
                field_leaf->scope_program != nullptr
                    ? field_leaf->scope_program : type_resolution.owner_program,
                field_leaf->scope_path != nullptr
                    ? field_leaf->scope_path : type_resolution.owner_path,
                field_type,
                field_schema_name, &registered_field_type)) {
            valid = false;
            break;
        }
        field_types.push_back(std::move(registered_field_type));
    }
    lowering->schemas_building.pop_back();
    if (!valid) return false;

    std::vector<VjWorkflowSchemaFieldSpec> fields;
    fields.reserve(field_names.size());
    for (size_t index = 0; index < field_names.size(); ++index) {
        fields.push_back(VjWorkflowSchemaFieldSpec{
            field_names[index].c_str(), field_names[index].size(),
            field_types[index].c_str(), field_types[index].size()});
    }
    const VjWorkflowSchemaSpec schema{
        effective_schema_name.c_str(), effective_schema_name.size(),
        fields.empty() ? nullptr : fields.data(), fields.size()};
    const bool added =
        vj_workflow_ir_add_schema(lowering->workflow, &schema) == VJ_WORKFLOW_IR_OK;
    if (added && out_type_name != nullptr) {
        *out_type_name = workflow_resolved_schema_type_name(type, effective_schema_name);
    }
    return added;
}

bool ensure_workflow_schema_expr(WorkflowLowering* lowering,
                                 const ASTTypeExpr* type,
                                 std::string* out_type_name) {
    WorkflowResolvedType resolved;
    const std::vector<WorkflowTypeBinding> no_bindings;
    const bool resolved_ok = lowering != nullptr &&
        resolve_workflow_type(
            type, no_bindings, lowering->program,
            lowering->context != nullptr ? lowering->context->source_path : nullptr,
            &resolved);
    if (!resolved_ok) return false;
    size_t array_depth = 0;
    const WorkflowResolvedType* leaf = workflow_resolved_leaf(resolved, &array_depth);
    if (leaf == nullptr) return false;
    const std::string schema_name = workflow_resolved_schema_leaf_identity(*leaf);
    if (schema_name.empty()) return false;
    const bool ensured = ensure_resolved_workflow_schema(
        lowering, lowering->program,
        lowering->context != nullptr ? lowering->context->source_path : nullptr,
        resolved, schema_name, out_type_name);
    return ensured;
}

// Activity metadata exposes a type identity to the host. Preserve an alias
// only when the source expression actually resolves to a type-alias
// declaration; imported struct shorthand remains canonical for compatibility
// with the schema identity and recursive materialization contract.
bool append_workflow_activity_type_names(WorkflowLowering* lowering,
                                         const ASTTypeExpr* type,
                                         std::string* out_source_name,
                                         std::string* out_canonical_name) {
    if (lowering == nullptr || type == nullptr || out_source_name == nullptr ||
        out_canonical_name == nullptr || !append_workflow_type_name(type, out_source_name) ||
        !ensure_workflow_schema_expr(lowering, type, out_canonical_name)) {
        return false;
    }
    WorkflowResolvedType resolved;
    const std::vector<WorkflowTypeBinding> no_bindings;
    if (!resolve_workflow_type(
            type, no_bindings, lowering->program,
            lowering->context != nullptr ? lowering->context->source_path : nullptr,
            &resolved)) {
        return false;
    }
    size_t array_depth = 0;
    const WorkflowResolvedType* leaf = workflow_resolved_leaf(resolved, &array_depth);
    if (leaf == nullptr || leaf->name.empty()) return false;
    const WorkflowTypeDeclarationResolution declaration = find_schema_type_declaration(
        lowering,
        leaf->scope_program != nullptr ? leaf->scope_program : lowering->program,
        leaf->scope_path != nullptr
            ? leaf->scope_path
            : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
        leaf->name.c_str(), leaf->name.size());
    if (declaration.declaration != nullptr &&
        declaration.declaration->type != DECL_TYPE_ALIAS) {
        *out_source_name = *out_canonical_name;
    }
    return true;
}

bool ensure_workflow_schema_in_scope(WorkflowLowering* lowering,
                                     const ASTProgram* scope_program,
                                     const char* scope_path,
                                     const char* type_name,
                                     size_t type_name_length,
                                     const std::string& schema_name,
                                     std::string* out_type_name) {
    if (lowering == nullptr || type_name == nullptr || type_name_length == 0) return false;
    const VjWorkflowInputTypeIdentity identity =
        vj_workflow_parse_input_type_identity(type_name, type_name_length);
    if (identity.leaf != VjWorkflowInputLeafKind::Invalid) {
        if (out_type_name != nullptr) out_type_name->assign(type_name, type_name_length);
        return true;
    }
    if (identity.named_leaf == nullptr || identity.named_leaf_length == 0) return false;

    VjWorkflowSchemaSpec existing{};
    if (vj_workflow_ir_find_schema(lowering->workflow, schema_name.c_str(),
                                   schema_name.size(), &existing) == VJ_WORKFLOW_IR_OK) {
        if (out_type_name != nullptr) {
            *out_type_name = workflow_schema_type_name(
                type_name, type_name_length, schema_name);
        }
        return true;
    }
    const WorkflowStructResolution resolution = find_schema_struct(
        lowering, scope_program, scope_path, identity.named_leaf,
        identity.named_leaf_length);
    const ASTStructDecl* declaration = resolution.declaration;
    if (declaration == nullptr || declaration->type_param_count != 0) return false;

    std::string source_identity = resolution.owner_path != nullptr
        ? std::string(resolution.owner_path) : std::string("<entry>");
    source_identity.push_back('#');
    source_identity.append(declaration->name, declaration->name_length);
    bool cycle_found = false;
    if (workflow_schema_cycle_is_productive(
            lowering->schemas_building, source_identity, schema_name,
            identity.array_depth != 0, &cycle_found)) {
        if (out_type_name != nullptr) {
            *out_type_name = workflow_schema_type_name(
                type_name, type_name_length, schema_name);
        }
        return true;
    }
    if (cycle_found) return false;

    lowering->schemas_building.push_back(
        WorkflowLowering::SchemaBuildFrame{source_identity, schema_name,
                                           identity.array_depth != 0});
    std::vector<std::string> field_names;
    std::vector<std::string> field_types;
    field_names.reserve(declaration->field_count);
    field_types.reserve(declaration->field_count);
    bool valid = true;
    for (size_t index = 0; index < declaration->field_count; ++index) {
        const ASTStructFieldDecl& field = declaration->fields[index];
        if (field.name == nullptr || field.name_length == 0 || field.type_expr == nullptr) {
            valid = false;
            break;
        }
        field_names.emplace_back(field.name, field.name_length);
        field_types.emplace_back();
        if (!append_workflow_type_name(field.type_expr, &field_types.back())) {
            valid = false;
            break;
        }
        const VjWorkflowInputTypeIdentity field_identity = vj_workflow_parse_input_type_identity(
            field_types.back().c_str(), field_types.back().size());
        std::string canonical_field_type;
        if (field_identity.leaf != VjWorkflowInputLeafKind::Invalid) {
            canonical_field_type = field_types.back();
        } else {
            const WorkflowStructResolution field_resolution = find_schema_struct(
                lowering, resolution.owner_program, resolution.owner_path,
                field_identity.named_leaf, field_identity.named_leaf_length);
            if (field_resolution.declaration == nullptr) {
                valid = false;
                break;
            }
            const bool remains_in_entry = resolution.owner_program == lowering->program &&
                field_resolution.owner_program == lowering->program;
            const std::string field_schema_name = remains_in_entry
                ? std::string(field_identity.named_leaf, field_identity.named_leaf_length)
                : schema_name + "::" +
                    std::string(field_identity.named_leaf, field_identity.named_leaf_length);
            if (!ensure_workflow_schema_in_scope(
                    lowering, resolution.owner_program, resolution.owner_path,
                    field_types.back().c_str(), field_types.back().size(),
                    field_schema_name, &canonical_field_type)) {
                valid = false;
                break;
            }
        }
        if (canonical_field_type.empty()) {
            valid = false;
            break;
        }
        field_types.back() = std::move(canonical_field_type);
    }
    lowering->schemas_building.pop_back();
    if (!valid) return false;

    std::vector<VjWorkflowSchemaFieldSpec> fields;
    fields.reserve(field_names.size());
    for (size_t index = 0; index < field_names.size(); ++index) {
        fields.push_back(VjWorkflowSchemaFieldSpec{
            field_names[index].c_str(), field_names[index].size(),
            field_types[index].c_str(), field_types[index].size()});
    }
    const VjWorkflowSchemaSpec schema{
        schema_name.c_str(), schema_name.size(),
        fields.empty() ? nullptr : fields.data(), fields.size()};
    const bool added =
        vj_workflow_ir_add_schema(lowering->workflow, &schema) == VJ_WORKFLOW_IR_OK;
    if (added && out_type_name != nullptr) {
        *out_type_name = workflow_schema_type_name(
            type_name, type_name_length, schema_name);
    }
    return added;
}

bool ensure_workflow_schema(WorkflowLowering* lowering, const char* type_name,
                            size_t type_name_length) {
    if (lowering == nullptr || type_name == nullptr || type_name_length == 0) return false;
    const VjWorkflowInputTypeIdentity identity =
        vj_workflow_parse_input_type_identity(type_name, type_name_length);
    if (identity.leaf != VjWorkflowInputLeafKind::Invalid) return true;
    if (identity.named_leaf == nullptr || identity.named_leaf_length == 0) return false;
    const std::string schema_name(identity.named_leaf, identity.named_leaf_length);
    return ensure_workflow_schema_in_scope(
        lowering, lowering->program,
        lowering->context != nullptr ? lowering->context->source_path : nullptr,
        type_name, type_name_length, schema_name, nullptr);
}

struct WorkflowScopeDepthGuard {
    WorkflowLowering* lowering;
    explicit WorkflowScopeDepthGuard(WorkflowLowering* value) : lowering(value) {
        if (lowering != nullptr) ++lowering->scope_depth;
    }
    ~WorkflowScopeDepthGuard() {
        if (lowering != nullptr) --lowering->scope_depth;
    }
};

bool lower_block(WorkflowLowering* lowering, const ASTStmt* statement,
                 VjWorkflowBlockId block_id, size_t statement_index);
bool lower_native_branching(WorkflowLowering* lowering, const ASTStmt* statement,
                            VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_retry(WorkflowLowering* lowering, const ASTStmt* statement,
                        VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_once(WorkflowLowering* lowering, const ASTStmt* statement,
                       VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_try(WorkflowLowering* lowering, const ASTStmt* statement,
                      VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_timeout(WorkflowLowering* lowering, const ASTStmt* statement,
                          VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_choose(WorkflowLowering* lowering, const ASTStmt* statement,
                         VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_for_each(WorkflowLowering* lowering, const ASTStmt* statement,
                           VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_map(WorkflowLowering* lowering, const ASTStmt* statement,
                      VjWorkflowBlockId parent_block_id, size_t statement_index);
bool lower_native_reduce(WorkflowLowering* lowering, const ASTStmt* statement,
                         VjWorkflowBlockId parent_block_id, size_t statement_index);
bool native_workflow_argument(
    const ASTExpr* argument, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs,
    WorkflowLowering* lowering, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index);

bool lower_workflow_shallow_destructure(
    WorkflowLowering* lowering, const ASTStmt* statement, VjWorkflowBlockId block_id,
    size_t statement_index) {
    if (lowering == nullptr || statement == nullptr || statement->type != STMT_DECL ||
        statement->as.decl_stmt.decl == nullptr ||
        statement->as.decl_stmt.decl->type != DECL_DESTRUCTURE ||
        lowering->scope_depth != 2) {
        return false;
    }
    const ASTDestructDecl& destruct = statement->as.decl_stmt.decl->as.destruct;
    const ASTPattern* pattern = destruct.pattern;
    const bool is_struct = pattern != nullptr && pattern->kind == PATTERN_STRUCT;
    const bool is_sequence = pattern != nullptr &&
        (pattern->kind == PATTERN_ARRAY || pattern->kind == PATTERN_TUPLE);
    if ((!is_struct && !is_sequence) || destruct.initializer == nullptr) {
        return false;
    }
    constexpr size_t max_nested_pattern_depth = 1;
    auto valid_pattern = [&](auto&& self, const ASTPattern* current, size_t depth) -> bool {
        if (current == nullptr || depth > max_nested_pattern_depth) return false;
        const bool current_is_struct = current->kind == PATTERN_STRUCT;
        const bool current_is_sequence = current->kind == PATTERN_ARRAY ||
            current->kind == PATTERN_TUPLE;
        if (!current_is_struct && !current_is_sequence) return false;
        if (current_is_struct) {
            if (current->as.struct_pattern.type_name != nullptr) return false;
            if (current->as.struct_pattern.rest != nullptr) return false;
            if (current->as.struct_pattern.field_count == 0) return false;
            for (size_t index = 0; index < current->as.struct_pattern.field_count; ++index) {
                const ASTPatternField& field = current->as.struct_pattern.fields[index];
                if (field.name == nullptr || field.name_length == 0) return false;
                if (field.pattern != nullptr &&
                    !((field.pattern->kind == PATTERN_IDENTIFIER) ||
                      self(self, field.pattern, depth + 1))) {
                    return false;
                }
            }
            return true;
        }
        if (current->as.array.rest != nullptr) {
            if (depth != 0) return false;
            return
                current->as.array.rest->kind == PATTERN_IDENTIFIER &&
                current->as.array.rest->as.identifier.name != nullptr &&
                current->as.array.rest->as.identifier.name_length != 0 &&
                (current->as.array.element_count == 0 || [&]() {
                    for (size_t index = 0; index < current->as.array.element_count; ++index) {
                        const ASTPattern* element = current->as.array.elements[index];
                        if (element == nullptr || element->kind != PATTERN_IDENTIFIER) return false;
                    }
                    return true;
                }());
        }
        if (current->as.array.element_count == 0) return false;
        for (size_t index = 0; index < current->as.array.element_count; ++index) {
            const ASTPattern* element = current->as.array.elements[index];
            if (element == nullptr ||
                !((element->kind == PATTERN_IDENTIFIER) || self(self, element, depth + 1))) {
                return false;
            }
        }
        return true;
    };
    if (!valid_pattern(valid_pattern, pattern, 0)) return false;

    std::vector<std::string> initializer_strings;
    VjWorkflowArgumentSpec base{};
    if (!native_workflow_argument(
            destruct.initializer, &base, &initializer_strings, lowering->iteration_item_name,
            lowering->iteration_item_name_length, &lowering->inputs, lowering, statement,
            block_id, statement_index)) {
        return false;
    }
    if (!initializer_strings.empty()) {
        lowering->local_argument_storage.push_back(std::move(initializer_strings.front()));
        const std::string& stored = lowering->local_argument_storage.back();
        base.string_value = stored.c_str();
        base.string_length = stored.size();
    }

    auto lower_pattern = [&](auto&& self, const ASTPattern* current,
                             VjWorkflowArgumentSpec current_base, size_t depth) -> bool {
        if (depth > max_nested_pattern_depth) return false;
        const bool current_is_struct = current->kind == PATTERN_STRUCT;
        const size_t binding_count = current_is_struct
            ? current->as.struct_pattern.field_count : current->as.array.element_count;
        const ASTPattern* rest = current_is_struct
            ? current->as.struct_pattern.rest : current->as.array.rest;
        const bool rest_is_mutable = rest != nullptr &&
            rest->kind == PATTERN_IDENTIFIER &&
            (destruct.is_mutable || rest->as.identifier.is_mutable);
        if (rest != nullptr) {
            if (current_is_struct || rest->kind != PATTERN_IDENTIFIER) return false;
            if (binding_count == 0) {
                lowering->local_bindings.push_back(WorkflowLowering::LocalBinding{
                    rest->as.identifier.name, rest->as.identifier.name_length, rest_is_mutable,
                    current_base, WorkflowResolvedType{}, false});
                return true;
            }
        }
        for (size_t index = 0; index < binding_count; ++index) {
            const ASTPatternField* field = current_is_struct
                ? &current->as.struct_pattern.fields[index] : nullptr;
            const ASTPattern* child = current_is_struct
                ? field->pattern : current->as.array.elements[index];
            VjWorkflowArgumentSpec key{};
            key.kind = current_is_struct ? VJ_WORKFLOW_ARGUMENT_STRING
                                         : VJ_WORKFLOW_ARGUMENT_INTEGER;
            if (current_is_struct) {
                key.string_value = field->name;
                key.string_length = field->name_length;
            } else {
                key.integer_value = static_cast<int64_t>(index);
            }
            VjWorkflowArgumentSpec arguments[2] = {current_base, key};
            constexpr const char* object_binding_name = "__vj.workflow.object.member.get";
            constexpr const char* array_binding_name = "__vj.workflow.array.index.get";
            const char* binding_name = current_is_struct
                ? object_binding_name : array_binding_name;
            lowering->expression_binding_storage.emplace_back(binding_name);
            const std::string& stable_binding = lowering->expression_binding_storage.back();
            const VjWorkflowOperationId operation_id = lowering->next_operation_id++;
            const VjWorkflowOperationSpec operation{
                operation_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
                stable_binding.c_str(), stable_binding.size(), VJ_WORKFLOW_EVALUATE_RESULT_JSON,
                arguments, 2, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
            VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
            if (error == VJ_WORKFLOW_IR_OK) {
                error = vj_workflow_ir_append_operation(lowering->workflow, block_id, operation_id);
            }
            if (error != VJ_WORKFLOW_IR_OK) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                                   statement_index);
                return false;
            }
            VjWorkflowArgumentSpec result_argument{};
            result_argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
            result_argument.integer_value = static_cast<int64_t>(operation_id);
            if (child == nullptr || child->kind == PATTERN_IDENTIFIER) {
                const char* binding = current_is_struct && child == nullptr
                    ? field->name : child->as.identifier.name;
                const size_t binding_length = current_is_struct && child == nullptr
                    ? field->name_length : child->as.identifier.name_length;
                const bool is_mutable = destruct.is_mutable ||
                    (child != nullptr && child->as.identifier.is_mutable);
                lowering->local_bindings.push_back(WorkflowLowering::LocalBinding{
                    binding, binding_length, is_mutable, result_argument,
                    WorkflowResolvedType{}, false});
            } else if (!self(self, child, result_argument, depth + 1)) {
                return false;
            }
        }
        if (rest != nullptr) {
            VjWorkflowArgumentSpec arguments[3] = {current_base, {}, {}};
            arguments[1].kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
            arguments[1].integer_value = static_cast<int64_t>(binding_count);
            arguments[2].kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
            arguments[2].integer_value = std::numeric_limits<int32_t>::max();
            lowering->expression_binding_storage.emplace_back("__vj.workflow.array.slice");
            const std::string& stable_binding = lowering->expression_binding_storage.back();
            const VjWorkflowOperationId operation_id = lowering->next_operation_id++;
            const VjWorkflowOperationSpec operation{
                operation_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
                stable_binding.c_str(), stable_binding.size(), VJ_WORKFLOW_EVALUATE_RESULT_JSON,
                arguments, 3, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
            VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
            if (error == VJ_WORKFLOW_IR_OK) {
                error = vj_workflow_ir_append_operation(lowering->workflow, block_id, operation_id);
            }
            if (error != VJ_WORKFLOW_IR_OK) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                                   statement_index);
                return false;
            }
            VjWorkflowArgumentSpec result_argument{};
            result_argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
            result_argument.integer_value = static_cast<int64_t>(operation_id);
            lowering->local_bindings.push_back(WorkflowLowering::LocalBinding{
                rest->as.identifier.name, rest->as.identifier.name_length, rest_is_mutable,
                result_argument, WorkflowResolvedType{}, false});
        }
        return true;
    };
    return lower_pattern(lower_pattern, pattern, base, 0);
}

bool lower_native_scope(WorkflowLowering* lowering, const ASTStmt* statement,
                        VjWorkflowBlockId block_id, size_t statement_index);
bool lower_native_activity(WorkflowLowering* lowering, const ASTStmt* statement,
                           VjWorkflowBlockId block_id, size_t statement_index);
bool lower_runtime_call_argument(WorkflowLowering* lowering, const ASTExpr* expression,
                                 const ASTStmt* statement, VjWorkflowBlockId block_id,
                                 size_t statement_index,
                                 VjWorkflowArgumentSpec* out_argument);
bool lower_member_result_argument(WorkflowLowering* lowering, const ASTExpr* expression,
                                  const ASTStmt* statement, VjWorkflowBlockId block_id,
                                  size_t statement_index,
                                  VjWorkflowArgumentSpec* out_argument);
bool lower_dynamic_member_result_argument(WorkflowLowering* lowering, const ASTExpr* expression,
                                          const ASTStmt* statement, VjWorkflowBlockId block_id,
                                          size_t statement_index,
                                          VjWorkflowArgumentSpec* out_argument);
bool workflow_evaluator_has_workflow_result(const ASTFuncDecl* declaration,
                                            const ASTCallExpr* call);
bool resolve_workflow_call_result_type(const WorkflowLowering* lowering,
                                       const WorkflowFunctionResolution& resolution,
                                       const ASTCallExpr* call,
                                       WorkflowResolvedType* out_type);
bool resolve_workflow_declaration_result_type(
    const WorkflowLowering* lowering, const WorkflowFunctionResolution& resolution,
    WorkflowResolvedType* out_type);
bool ensure_workflow_call_result_schema(WorkflowLowering* lowering,
                                        const WorkflowResolvedType& result_type);

bool native_activity_binding(const ASTExpr* expression, std::string* out_binding) {
    if (expression == nullptr || out_binding == nullptr) {
        return false;
    }
    const ASTExpr* target = expression;
    if (target->type == EXPR_CALL) {
        target = target->as.call.callee;
    }
    if (target == nullptr) return false;
    if (target->type == EXPR_IDENTIFIER) {
        if (target->as.identifier.name == nullptr || target->as.identifier.length == 0) {
            return false;
        }
        out_binding->assign(target->as.identifier.name, target->as.identifier.length);
        return true;
    }
    if (target->type == EXPR_MEMBER) {
        if (target->as.member.member == nullptr || target->as.member.member_length == 0 ||
            target->as.member.object == nullptr ||
            !native_activity_binding(target->as.member.object, out_binding)) {
            return false;
        }
        out_binding->push_back('.');
        out_binding->append(target->as.member.member, target->as.member.member_length);
        return true;
    }
    if (target->type == EXPR_SCOPE_ACCESS) {
        if (target->as.scope.name == nullptr || target->as.scope.name_length == 0 ||
            target->as.scope.object == nullptr ||
            !native_activity_binding(target->as.scope.object, out_binding)) {
            return false;
        }
        out_binding->append("::");
        out_binding->append(target->as.scope.name, target->as.scope.name_length);
        return true;
    }
    return false;
}

bool native_event_selector_binding(const ASTExpr* expression, std::string* out_binding) {
    if (expression == nullptr || out_binding == nullptr) {
        return false;
    }
    if (expression->type == EXPR_IDENTIFIER) {
        if (expression->as.identifier.name == nullptr || expression->as.identifier.length == 0) {
            return false;
        }
        out_binding->assign(expression->as.identifier.name, expression->as.identifier.length);
        return true;
    }
    if (expression->type == EXPR_MEMBER) {
        if (expression->as.member.member == nullptr || expression->as.member.member_length == 0 ||
            !native_event_selector_binding(expression->as.member.object, out_binding)) {
            return false;
        }
        out_binding->push_back('.');
        out_binding->append(expression->as.member.member, expression->as.member.member_length);
        return true;
    }
    if (expression->type == EXPR_SCOPE_ACCESS) {
        if (expression->as.scope.name == nullptr || expression->as.scope.name_length == 0 ||
            !native_event_selector_binding(expression->as.scope.object, out_binding)) {
            return false;
        }
        out_binding->append("::");
        out_binding->append(expression->as.scope.name, expression->as.scope.name_length);
        return true;
    }
    return false;
}

bool native_choice_binding(const ASTExpr* expression, std::string* out_binding) {
    if (expression == nullptr || expression->type != EXPR_CALL ||
        expression->as.call.arg_count != 0 || expression->as.call.callee == nullptr) {
        return false;
    }
    return native_activity_binding(expression, out_binding);
}

bool append_member_input_path(const ASTExpr* expression, std::string* out_input,
                              std::string* out_path) {
    if (expression == nullptr || out_input == nullptr || out_path == nullptr) return false;
    if (expression->type == EXPR_IDENTIFIER) {
        if (expression->as.identifier.name == nullptr || expression->as.identifier.length == 0) {
            return false;
        }
        out_input->assign(expression->as.identifier.name, expression->as.identifier.length);
        return true;
    }
    if (expression->type != EXPR_MEMBER || expression->as.member.object == nullptr ||
        expression->as.member.member == nullptr || expression->as.member.member_length == 0) {
        return false;
    }
    if (!append_member_input_path(expression->as.member.object, out_input, out_path)) {
        return false;
    }
    if (!out_path->empty()) out_path->push_back('.');
    out_path->append(expression->as.member.member, expression->as.member.member_length);
    return true;
}

const WorkflowLowering::InputBinding* find_workflow_input(
    const WorkflowLowering* lowering, const std::string& name) {
    if (lowering == nullptr) return nullptr;
    for (const WorkflowLowering::InputBinding& input : lowering->inputs) {
        if (input.name_length == name.size() &&
            std::memcmp(input.name, name.data(), name.size()) == 0) return &input;
    }
    return nullptr;
}

bool workflow_scalar_member_type(const std::string& type_name) {
    if (type_name == "int" || type_name == "float" || type_name == "bool" ||
        type_name == "string" || type_name == "null") {
        return true;
    }
    const VjWorkflowInputTypeIdentity identity = vj_workflow_parse_input_type_identity(
        type_name.data(), type_name.size());
    if (identity.is_array) return false;
    return identity.leaf == VjWorkflowInputLeafKind::Integer ||
           identity.leaf == VjWorkflowInputLeafKind::Float ||
           identity.leaf == VjWorkflowInputLeafKind::Boolean ||
           identity.leaf == VjWorkflowInputLeafKind::String ||
           identity.leaf == VjWorkflowInputLeafKind::Null;
}

bool workflow_result_member_type(const std::string& type_name) {
    if (workflow_scalar_member_type(type_name)) return true;
    const VjWorkflowInputTypeIdentity identity = vj_workflow_parse_input_type_identity(
        type_name.data(), type_name.size());
    return identity.is_array || identity.leaf == VjWorkflowInputLeafKind::Any ||
           identity.leaf == VjWorkflowInputLeafKind::Object ||
           identity.named_leaf != nullptr;
}

bool lower_member_input_argument(WorkflowLowering* lowering, const ASTExpr* expression,
                                 VjWorkflowArgumentSpec* out_argument) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_MEMBER ||
        out_argument == nullptr) return false;
    std::string input_name;
    std::string path;
    if (!append_member_input_path(expression, &input_name, &path) || path.empty()) return false;
    const WorkflowLowering::InputBinding* input = find_workflow_input(lowering, input_name);
    if (input == nullptr || input->type_name == nullptr || input->type_name_length == 0) return false;

    WorkflowResolvedType current_type;
    const std::vector<WorkflowTypeBinding> no_bindings;
    if (input->type_expr != nullptr) {
        if (!resolve_workflow_type(
                input->type_expr, no_bindings, lowering->program,
                lowering->context != nullptr ? lowering->context->source_path : nullptr,
                &current_type)) {
            return false;
        }
    } else {
        current_type.kind = WorkflowResolvedTypeKind::Named;
        current_type.name.assign(input->type_name, input->type_name_length);
        current_type.scope_program = lowering->program;
        current_type.scope_path = lowering->context != nullptr
            ? lowering->context->source_path : nullptr;
    }
    size_t path_start = 0;
    std::string member_type;
    while (path_start < path.size()) {
        const size_t separator = path.find('.', path_start);
        const size_t segment_length = separator == std::string::npos
            ? path.size() - path_start : separator - path_start;
        if (segment_length == 0) return false;
        WorkflowResolvedType expanded_current_type;
        if (!expand_workflow_type_aliases(lowering, current_type,
                                           &expanded_current_type)) return false;
        current_type = std::move(expanded_current_type);
        if (current_type.kind == WorkflowResolvedTypeKind::Array) return false;
        const WorkflowResolvedType* current_leaf = workflow_resolved_leaf(current_type, nullptr);
        if (current_leaf == nullptr || current_leaf->name.empty()) return false;
        const WorkflowStructResolution resolution = find_schema_struct(
            lowering,
            current_leaf->scope_program != nullptr
                ? current_leaf->scope_program : lowering->program,
            current_leaf->scope_path != nullptr
                ? current_leaf->scope_path
                : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
            current_leaf->name.c_str(), current_leaf->name.size());
        if (resolution.declaration == nullptr) return false;
        std::vector<WorkflowTypeBinding> bindings;
        if (!bind_workflow_type_parameters(
                resolution.declaration->type_params,
                resolution.declaration->type_param_count, current_type,
                resolution.owner_program, resolution.owner_path, &bindings)) {
            return false;
        }
        const ASTStructFieldDecl* field = nullptr;
        for (size_t index = 0; index < resolution.declaration->field_count; ++index) {
            const ASTStructFieldDecl& candidate = resolution.declaration->fields[index];
            if (candidate.name_length == segment_length &&
                std::memcmp(candidate.name, path.data() + path_start, segment_length) == 0) {
                field = &candidate;
                break;
            }
        }
        if (field == nullptr) return false;
        member_type.clear();
        WorkflowResolvedType resolved_field_type;
        if (field->type_expr != nullptr) {
            if (!resolve_workflow_type(field->type_expr, bindings,
                                       resolution.owner_program, resolution.owner_path,
                                       &resolved_field_type) ||
                !expand_workflow_type_aliases(lowering, resolved_field_type,
                                              &resolved_field_type) ||
                !append_resolved_workflow_type(resolved_field_type, &member_type)) {
                return false;
            }
        } else if (field->type_name != nullptr && field->type_name_length != 0) {
            member_type.assign(field->type_name, field->type_name_length);
            resolved_field_type.kind = WorkflowResolvedTypeKind::Named;
            resolved_field_type.name = member_type;
            resolved_field_type.scope_program = resolution.owner_program;
            resolved_field_type.scope_path = resolution.owner_path;
        } else {
            return false;
        }
        if (field->type_expr == nullptr) {
            if (!expand_workflow_type_aliases(lowering, resolved_field_type,
                                              &resolved_field_type) ||
                !append_resolved_workflow_type(resolved_field_type, &member_type)) {
                return false;
            }
        }
        path_start = separator == std::string::npos ? path.size() : separator + 1;
        if (path_start < path.size()) {
            // Preserve the field type's defining scope. For an imported
            // generic schema whose type argument is a caller-owned local
            // struct, replacing this with the enclosing imported scope makes
            // the next member lookup search the wrong module.
            current_type = std::move(resolved_field_type);
        }
    }
    if (!workflow_scalar_member_type(member_type)) return false;
    lowering->member_path_storage.push_back(path);
    lowering->member_type_storage.push_back(member_type);
    const std::string& stored_path = lowering->member_path_storage.back();
    const std::string& stored_type = lowering->member_type_storage.back();
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT;
    out_argument->string_value = input->name;
    out_argument->string_length = input->name_length;
    out_argument->input_type_name = input->source_type_name;
    out_argument->input_type_name_length = input->source_type_name_length;
    out_argument->canonical_input_type_name = input->type_name;
    out_argument->canonical_input_type_name_length = input->type_name_length;
    out_argument->member_path = stored_path.c_str();
    out_argument->member_path_length = stored_path.size();
    out_argument->member_type_name = stored_type.c_str();
    out_argument->member_type_name_length = stored_type.size();
    return true;
}

// A declared object input has no source-owned field schema. Keep this
// boundary explicit: the member path is static VJ syntax, while the runtime
// value remains canonical JSON and is validated by the consuming Activity or
// sink. Dynamic field names and indexed paths are separate contracts.
bool lower_dynamic_member_input_argument(WorkflowLowering* lowering,
                                         const ASTExpr* expression,
                                         VjWorkflowArgumentSpec* out_argument) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_MEMBER ||
        out_argument == nullptr) return false;
    std::string input_name;
    std::string path;
    if (!append_member_input_path(expression, &input_name, &path) || path.empty()) return false;
    const WorkflowLowering::InputBinding* input = find_workflow_input(lowering, input_name);
    if (input == nullptr || input->type_name == nullptr || input->type_name_length == 0 ||
        std::string(input->type_name, input->type_name_length) != "object") return false;
    lowering->member_path_storage.push_back(path);
    lowering->member_type_storage.emplace_back("any");
    const std::string& stored_path = lowering->member_path_storage.back();
    const std::string& stored_type = lowering->member_type_storage.back();
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT;
    out_argument->string_value = input->name;
    out_argument->string_length = input->name_length;
    out_argument->input_type_name = input->source_type_name;
    out_argument->input_type_name_length = input->source_type_name_length;
    out_argument->canonical_input_type_name = input->type_name;
    out_argument->canonical_input_type_name_length = input->type_name_length;
    out_argument->member_path = stored_path.c_str();
    out_argument->member_path_length = stored_path.size();
    out_argument->member_type_name = stored_type.c_str();
    out_argument->member_type_name_length = stored_type.size();
    return true;
}

struct DynamicInputPathComponent {
    enum class Kind { Member, StaticIndex, DynamicIndex };
    Kind kind;
    std::string text;
};

template <typename PathKind>
bool workflow_resolved_dynamic_projection_step(
    WorkflowLowering* lowering, WorkflowResolvedType current_type,
    PathKind kind, bool dynamic_key, const std::string& text,
    WorkflowResolvedType* out_type);

bool workflow_resolve_dynamic_input_member_type(
    WorkflowLowering* lowering, const WorkflowLowering::InputBinding* input,
    const std::vector<DynamicInputPathComponent>& components,
    const std::vector<bool>& selector_is_key, std::string* out_member_type);

bool append_dynamic_object_member_input_path(
    const ASTExpr* expression, std::string* out_input,
    std::vector<DynamicInputPathComponent>* out_components) {
    if (expression == nullptr || out_input == nullptr || out_components == nullptr) return false;
    if (expression->type == EXPR_IDENTIFIER) {
        if (expression->as.identifier.name == nullptr ||
            expression->as.identifier.length == 0 || !out_input->empty()) return false;
        out_input->assign(expression->as.identifier.name, expression->as.identifier.length);
        return true;
    }
    if (expression->type == EXPR_MEMBER) {
        if (expression->as.member.object == nullptr || expression->as.member.member == nullptr ||
            expression->as.member.member_length == 0 ||
            !append_dynamic_object_member_input_path(expression->as.member.object, out_input,
                                                     out_components)) {
            return false;
        }
        out_components->push_back({DynamicInputPathComponent::Kind::Member,
                                   std::string(expression->as.member.member,
                                               expression->as.member.member_length)});
        return true;
    }
    if (expression->type != EXPR_INDEX || expression->as.index.array == nullptr ||
        expression->as.index.index == nullptr ||
        !append_dynamic_object_member_input_path(expression->as.index.array, out_input,
                                                 out_components)) {
        return false;
    }
    if (expression->as.index.index->type == EXPR_INTEGER) {
        if (expression->as.index.index->as.integer_lit.value < 0 ||
            expression->as.index.index->as.integer_lit.requires_unary_minus) return false;
        out_components->push_back({DynamicInputPathComponent::Kind::StaticIndex,
                                   std::to_string(expression->as.index.index->as.integer_lit.value)});
        return !out_input->empty();
    }
    if (expression->as.index.index->type != EXPR_IDENTIFIER ||
        expression->as.index.index->as.identifier.name == nullptr ||
        expression->as.index.index->as.identifier.length == 0) return false;
    out_components->push_back({DynamicInputPathComponent::Kind::DynamicIndex,
                               std::string(expression->as.index.index->as.identifier.name,
                                           expression->as.index.index->as.identifier.length)});
    return !out_input->empty();
}

bool lower_dynamic_object_member_input_argument(WorkflowLowering* lowering,
                                                const ASTExpr* expression,
                                                VjWorkflowArgumentSpec* out_argument) {
    if (lowering == nullptr || expression == nullptr || out_argument == nullptr) return false;
    std::string input_name;
    std::vector<DynamicInputPathComponent> components;
    if (!append_dynamic_object_member_input_path(expression, &input_name, &components)) {
        return false;
    }
    size_t first_dynamic = components.size();
    for (size_t index = 0; index < components.size(); ++index) {
        if (components[index].kind == DynamicInputPathComponent::Kind::DynamicIndex) {
            first_dynamic = index;
            break;
        }
    }
    if (first_dynamic == components.size()) return false;
    std::string path;
    for (size_t index = 0; index < first_dynamic; ++index) {
        const DynamicInputPathComponent& component = components[index];
        if (component.kind == DynamicInputPathComponent::Kind::Member) {
            if (!path.empty()) path.push_back('.');
            path.append(component.text);
        } else {
            path.append("[");
            path.append(component.text);
            path.push_back(']');
        }
    }
    std::vector<std::string> selector_names;
    std::vector<std::string> selector_paths;
    std::string static_between_selectors;
    for (size_t index = first_dynamic; index < components.size(); ++index) {
        const DynamicInputPathComponent& component = components[index];
        if (component.kind == DynamicInputPathComponent::Kind::StaticIndex) {
            static_between_selectors.append("[");
            static_between_selectors.append(component.text);
            static_between_selectors.push_back(']');
            continue;
        }
        if (component.kind == DynamicInputPathComponent::Kind::Member) {
            if (!static_between_selectors.empty()) static_between_selectors.push_back('.');
            static_between_selectors.append(component.text);
            continue;
        }
        selector_names.push_back(component.text);
        selector_paths.push_back(static_between_selectors);
        static_between_selectors.clear();
    }
    const std::string suffix_path = static_between_selectors;
    if (selector_names.empty()) return false;
    std::vector<bool> selector_is_key;
    selector_is_key.reserve(selector_names.size());
    for (size_t index = 0; index < selector_names.size(); ++index) {
        const WorkflowLowering::InputBinding* selector_input =
            find_workflow_input(lowering, selector_names[index]);
        if (selector_input == nullptr || selector_input->type_name == nullptr) return false;
        const bool is_string = selector_input->type_name_length == 6 &&
            std::memcmp(selector_input->type_name, "string", 6) == 0;
        const bool is_int = selector_input->type_name_length == 3 &&
            std::memcmp(selector_input->type_name, "int", 3) == 0;
        if (!is_string && !is_int) return false;
        selector_is_key.push_back(is_string);
    }
    if (path.empty() && !selector_is_key.front()) return false;
    const WorkflowLowering::InputBinding* input = find_workflow_input(lowering, input_name);
    if (input == nullptr || input->type_name == nullptr || input->type_name_length == 0) {
        return false;
    }
    std::string schema_member_type;
    const bool schema_input = std::string(input->type_name, input->type_name_length) != "object";
    if (schema_input && !workflow_resolve_dynamic_input_member_type(
            lowering, input, components, selector_is_key, &schema_member_type)) {
        return false;
    }
    lowering->member_path_storage.push_back(path);
    lowering->member_type_storage.push_back(schema_input ? schema_member_type : "any");
    lowering->dynamic_member_input_suffix_storage.push_back(suffix_path);
    const std::string& stored_path = lowering->member_path_storage.back();
    const std::string& stored_type = lowering->member_type_storage.back();
    const std::string& stored_suffix = lowering->dynamic_member_input_suffix_storage.back();
    lowering->dynamic_input_selector_storage.emplace_back();
    auto& selector_storage = lowering->dynamic_input_selector_storage.back();
    selector_storage.input_names = selector_names;
    selector_storage.member_paths = selector_paths;
    selector_storage.descriptors.reserve(selector_names.size());
    for (size_t index = 0; index < selector_names.size(); ++index) {
        selector_storage.descriptors.push_back(VjWorkflowDynamicSelectorSpec{
            selector_is_key[index] ? VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY
                   : VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
            selector_storage.input_names[index].c_str(),
            selector_storage.input_names[index].size(),
            selector_storage.member_paths[index].empty()
                ? nullptr : selector_storage.member_paths[index].c_str(),
            selector_storage.member_paths[index].size()});
    }
    const auto& stored_selectors = selector_storage.descriptors;
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT;
    out_argument->string_value = input->name;
    out_argument->string_length = input->name_length;
    out_argument->input_type_name = input->source_type_name;
    out_argument->input_type_name_length = input->source_type_name_length;
    out_argument->canonical_input_type_name = input->type_name;
    out_argument->canonical_input_type_name_length = input->type_name_length;
    out_argument->member_path = stored_path.empty() ? nullptr : stored_path.c_str();
    out_argument->member_path_length = stored_path.size();
    out_argument->member_type_name = stored_type.c_str();
    out_argument->member_type_name_length = stored_type.size();
    out_argument->dynamic_input_selectors = stored_selectors.data();
    out_argument->dynamic_input_selector_count = stored_selectors.size();
    out_argument->dynamic_member_suffix_path = stored_suffix.empty()
        ? nullptr : stored_suffix.c_str();
    out_argument->dynamic_member_suffix_path_length = stored_suffix.size();
    return true;
}

bool append_member_result_path(const ASTExpr* expression, const ASTExpr** out_call,
                               std::string* out_path) {
    if (expression == nullptr || out_call == nullptr || out_path == nullptr) return false;
    if (expression->type == EXPR_CALL) {
        *out_call = expression;
        return true;
    }
    if (expression->type == EXPR_IDENTIFIER) {
        *out_call = expression;
        return true;
    }
    if (expression->type == EXPR_GROUPING) {
        return append_member_result_path(expression->as.grouping.expr, out_call, out_path);
    }
    if (expression->type == EXPR_INDEX) {
        if (expression->as.index.array == nullptr || expression->as.index.index == nullptr ||
            expression->as.index.index->type != EXPR_INTEGER ||
            expression->as.index.index->as.integer_lit.value < 0 ||
            expression->as.index.index->as.integer_lit.requires_unary_minus) {
            return false;
        }
        if (!append_member_result_path(expression->as.index.array, out_call, out_path)) {
            return false;
        }
        out_path->push_back('[');
        out_path->append(std::to_string(expression->as.index.index->as.integer_lit.value));
        out_path->push_back(']');
        return true;
    }
    if (expression->type != EXPR_MEMBER || expression->as.member.object == nullptr ||
        expression->as.member.member == nullptr || expression->as.member.member_length == 0) {
        return false;
    }
    if (!append_member_result_path(expression->as.member.object, out_call, out_path)) {
        return false;
    }
    if (!out_path->empty()) out_path->push_back('.');
    out_path->append(expression->as.member.member, expression->as.member.member_length);
    return true;
}

struct DynamicResultPathComponent {
    enum class Kind { Member, StaticIndex, DynamicIndex };
    Kind kind;
    std::string text;
};

bool append_dynamic_member_result_path(const ASTExpr* expression, const ASTExpr** out_call,
                                       std::vector<DynamicResultPathComponent>* out_components) {
    if (expression == nullptr || out_call == nullptr || out_components == nullptr) return false;
    if (expression->type == EXPR_GROUPING) {
        return append_dynamic_member_result_path(expression->as.grouping.expr, out_call,
                                                 out_components);
    }
    if (expression->type == EXPR_CALL) {
        *out_call = expression;
        return true;
    }
    // A named map/reduce result is already represented by an operation-result
    // binding in the current workflow scope. Keep the identifier as the root
    // so the projection lowerer can resolve that binding without inventing a
    // helper call or re-evaluating the operation.
    if (expression->type == EXPR_IDENTIFIER) {
        *out_call = expression;
        return true;
    }
    if (expression->type == EXPR_MEMBER) {
        if (expression->as.member.object == nullptr || expression->as.member.member == nullptr ||
            expression->as.member.member_length == 0 ||
            !append_dynamic_member_result_path(expression->as.member.object, out_call,
                                               out_components)) {
            return false;
        }
        out_components->push_back({DynamicResultPathComponent::Kind::Member,
                                   std::string(expression->as.member.member,
                                               expression->as.member.member_length)});
        return true;
    }
    if (expression->type != EXPR_INDEX) {
        return false;
    }
    if (expression->as.index.array == nullptr || expression->as.index.index == nullptr) {
        return false;
    }
    if (expression->as.index.index->type == EXPR_INTEGER) {
        if (expression->as.index.index->as.integer_lit.value < 0 ||
            expression->as.index.index->as.integer_lit.requires_unary_minus ||
            !append_dynamic_member_result_path(expression->as.index.array, out_call,
                                               out_components)) {
            return false;
        }
        out_components->push_back({DynamicResultPathComponent::Kind::StaticIndex,
                                   std::to_string(expression->as.index.index->as.integer_lit.value)});
        return *out_call != nullptr && !out_components->empty();
    }
    if (expression->as.index.index->type != EXPR_IDENTIFIER ||
        expression->as.index.index->as.identifier.name == nullptr ||
        expression->as.index.index->as.identifier.length == 0 ||
        !append_dynamic_member_result_path(expression->as.index.array, out_call,
                                           out_components) || out_call == nullptr ||
        *out_call == nullptr ||
        (out_components->empty() && (*out_call)->type == EXPR_CALL)) {
        return false;
    }
    out_components->push_back({DynamicResultPathComponent::Kind::DynamicIndex,
                               std::string(expression->as.index.index->as.identifier.name,
                                           expression->as.index.index->as.identifier.length)});
    return true;
}

bool workflow_local_result_binding(const WorkflowLowering* lowering,
                                   const ASTExpr* expression,
                                   VjWorkflowArgumentSpec* out_argument,
                                   WorkflowResolvedType* out_result_type = nullptr) {
    if (lowering == nullptr || expression == nullptr ||
        expression->type != EXPR_IDENTIFIER || out_argument == nullptr) {
        return false;
    }
    for (auto it = lowering->local_bindings.rbegin();
         it != lowering->local_bindings.rend(); ++it) {
        if (it->name_length == expression->as.identifier.length &&
            std::memcmp(it->name, expression->as.identifier.name, it->name_length) == 0 &&
            it->argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
            *out_argument = it->argument;
            if (out_result_type != nullptr) {
                if (!it->has_result_type) return false;
                *out_result_type = it->result_type;
            }
            return true;
        }
    }
    return false;
}

bool workflow_resolved_schema_member_type(WorkflowLowering* lowering,
                                          WorkflowResolvedType current_type,
                                          const std::string& path,
                                          std::string* out_member_type) {
    if (lowering == nullptr || path.empty() || out_member_type == nullptr) return false;
    size_t path_start = 0;
    while (path_start < path.size()) {
        WorkflowResolvedType expanded_current_type;
        if (!expand_workflow_type_aliases(lowering, current_type,
                                           &expanded_current_type)) return false;
        current_type = std::move(expanded_current_type);
        if (path[path_start] == '.') {
            ++path_start;
            if (path_start == path.size()) return false;
            continue;
        }
        if (path[path_start] == '[') {
            if (current_type.kind != WorkflowResolvedTypeKind::Array ||
                current_type.arguments.size() != 1) {
                return false;
            }
            const size_t index_start = ++path_start;
            size_t index = 0;
            while (path_start < path.size() && path[path_start] >= '0' &&
                   path[path_start] <= '9') {
                index = index * 10U + static_cast<size_t>(path[path_start] - '0');
                ++path_start;
            }
            if (index_start == path_start || path_start >= path.size() || path[path_start] != ']') {
                return false;
            }
            if (current_type.array_size >= 0 &&
                index >= static_cast<size_t>(current_type.array_size)) {
                return false;
            }
            ++path_start;
            current_type = current_type.arguments[0];
            out_member_type->clear();
            if (!append_resolved_workflow_type(current_type, out_member_type)) return false;
            continue;
        }
        const size_t segment_start = path_start;
        while (path_start < path.size() && path[path_start] != '.' &&
               path[path_start] != '[') {
            ++path_start;
        }
        const size_t segment_length = path_start - segment_start;
        if (segment_length == 0) return false;
        if (current_type.kind == WorkflowResolvedTypeKind::Array) return false;
        const WorkflowResolvedType* leaf = workflow_resolved_leaf(current_type, nullptr);
        if (leaf == nullptr || leaf->name.empty()) return false;
        const WorkflowStructResolution resolution = find_schema_struct(
            lowering,
            leaf->scope_program != nullptr ? leaf->scope_program : lowering->program,
            leaf->scope_path != nullptr
                ? leaf->scope_path
                : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
            leaf->name.c_str(), leaf->name.size());
        if (resolution.declaration == nullptr) return false;
        std::vector<WorkflowTypeBinding> bindings;
        if (!bind_workflow_type_parameters(
                resolution.declaration->type_params,
                resolution.declaration->type_param_count,
                current_type, resolution.owner_program, resolution.owner_path, &bindings)) {
            return false;
        }
        const ASTStructFieldDecl* field = nullptr;
        for (size_t index = 0; index < resolution.declaration->field_count; ++index) {
            const ASTStructFieldDecl& candidate = resolution.declaration->fields[index];
            if (candidate.name_length == segment_length &&
                std::memcmp(candidate.name, path.data() + segment_start, segment_length) == 0) {
                field = &candidate;
                break;
            }
        }
        if (field == nullptr) return false;
        WorkflowResolvedType field_type;
        if (field->type_expr != nullptr) {
            if (!resolve_workflow_type(field->type_expr, bindings,
                                       resolution.owner_program, resolution.owner_path,
                                       &field_type)) {
                return false;
            }
        } else if (field->type_name != nullptr && field->type_name_length != 0) {
            field_type.kind = WorkflowResolvedTypeKind::Named;
            field_type.name.assign(field->type_name, field->type_name_length);
            field_type.scope_program = resolution.owner_program;
            field_type.scope_path = resolution.owner_path;
        } else {
            return false;
        }
        WorkflowResolvedType expanded_field_type;
        if (!expand_workflow_type_aliases(lowering, field_type, &expanded_field_type)) {
            return false;
        }
        field_type = std::move(expanded_field_type);
        out_member_type->clear();
        if (!append_resolved_workflow_type(field_type, out_member_type)) return false;
        current_type = std::move(field_type);
    }
    return workflow_result_member_type(*out_member_type);
}

template <typename PathKind>
bool workflow_resolved_dynamic_projection_step(
    WorkflowLowering* lowering, WorkflowResolvedType current_type,
    PathKind kind, bool dynamic_key, const std::string& text,
    WorkflowResolvedType* out_type) {
    if (lowering == nullptr || out_type == nullptr || text.empty()) return false;
    WorkflowResolvedType expanded_current_type;
    if (!expand_workflow_type_aliases(lowering, current_type, &expanded_current_type)) {
        return false;
    }
    current_type = std::move(expanded_current_type);

    const auto any_type = [lowering, &current_type]() {
        WorkflowResolvedType result;
        result.kind = WorkflowResolvedTypeKind::Named;
        result.name = "any";
        // A dynamic projection cannot refine an unknown container's leaf
        // type, but it must retain nullability from the container itself.
        // Otherwise `object?` becomes `any`, and a null root is incorrectly
        // treated as a materialization failure instead of a valid null value.
        result.nullable = current_type.nullable;
        result.scope_program = lowering->program;
        result.scope_path = lowering->context != nullptr ? lowering->context->source_path : nullptr;
        return result;
    };
    const auto is_unknown_container = [&current_type]() {
        return current_type.kind == WorkflowResolvedTypeKind::Named &&
               (current_type.name == "any" || current_type.name == "object");
    };

    // A declared object has a string-key contract. Check this before the
    // unknown-container fallthrough, which intentionally erases the result
    // type to `any` but must not erase the selector-kind constraint.
    if (kind == PathKind::DynamicIndex && !dynamic_key &&
        current_type.kind == WorkflowResolvedTypeKind::Named &&
        current_type.name == "object") {
        return false;
    }

    if (is_unknown_container()) {
        *out_type = any_type();
        return true;
    }
    if (kind == PathKind::StaticIndex ||
        (kind == PathKind::DynamicIndex && !dynamic_key)) {
        if (current_type.kind != WorkflowResolvedTypeKind::Array ||
            current_type.arguments.size() != 1) {
            return false;
        }
        if (kind == PathKind::StaticIndex) {
            size_t value = 0;
            for (const char character : text) {
                if (character < '0' || character > '9' ||
                    value > (SIZE_MAX - static_cast<size_t>(character - '0')) / 10U) {
                    return false;
                }
                value = value * 10U + static_cast<size_t>(character - '0');
            }
            if (current_type.array_size >= 0 &&
                value >= static_cast<size_t>(current_type.array_size)) {
                return false;
            }
        }
        *out_type = current_type.arguments[0];
        return true;
    }
    if (kind == PathKind::Member &&
        current_type.kind == WorkflowResolvedTypeKind::Array) {
        return false;
    }

    if (kind == PathKind::Member) {
        if (current_type.kind != WorkflowResolvedTypeKind::Named &&
            current_type.kind != WorkflowResolvedTypeKind::Applied) {
            return false;
        }
        const WorkflowResolvedType* leaf = workflow_resolved_leaf(current_type, nullptr);
        if (leaf == nullptr || leaf->name.empty()) return false;
        const WorkflowStructResolution resolution = find_schema_struct(
            lowering,
            leaf->scope_program != nullptr ? leaf->scope_program : lowering->program,
            leaf->scope_path != nullptr
                ? leaf->scope_path
                : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
            leaf->name.c_str(), leaf->name.size());
        if (resolution.declaration == nullptr) return false;
        std::vector<WorkflowTypeBinding> bindings;
        if (!bind_workflow_type_parameters(
                resolution.declaration->type_params,
                resolution.declaration->type_param_count,
                current_type, resolution.owner_program, resolution.owner_path, &bindings)) {
            return false;
        }
        const ASTStructFieldDecl* field = nullptr;
        for (size_t index = 0; index < resolution.declaration->field_count; ++index) {
            const ASTStructFieldDecl& candidate = resolution.declaration->fields[index];
            if (candidate.name_length == text.size() &&
                std::memcmp(candidate.name, text.data(), text.size()) == 0) {
                field = &candidate;
                break;
            }
        }
        if (field == nullptr) return false;
        if (field->type_expr != nullptr) {
            return resolve_workflow_type(field->type_expr, bindings,
                                         resolution.owner_program, resolution.owner_path,
                                         out_type) &&
                   expand_workflow_type_aliases(lowering, *out_type, out_type);
        }
        if (field->type_name == nullptr || field->type_name_length == 0) return false;
        out_type->kind = WorkflowResolvedTypeKind::Named;
        out_type->name.assign(field->type_name, field->type_name_length);
        out_type->arguments.clear();
        out_type->array_size = -1;
        out_type->scope_program = resolution.owner_program;
        out_type->scope_path = resolution.owner_path;
        return expand_workflow_type_aliases(lowering, *out_type, out_type);
    }

    // A dynamic string key is only known at runtime. Typed schema objects
    // therefore become any after the key, while known arrays and scalars
    // reject an incompatible key selector before IR publication.
    if (kind == PathKind::DynamicIndex && dynamic_key) {
        if (current_type.kind != WorkflowResolvedTypeKind::Named &&
            current_type.kind != WorkflowResolvedTypeKind::Applied) {
            return false;
        }
        const WorkflowResolvedType* leaf = workflow_resolved_leaf(current_type, nullptr);
        if (leaf == nullptr || leaf->name.empty()) return false;
        const WorkflowStructResolution resolution = find_schema_struct(
            lowering,
            leaf->scope_program != nullptr ? leaf->scope_program : lowering->program,
            leaf->scope_path != nullptr
                ? leaf->scope_path
                : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
            leaf->name.c_str(), leaf->name.size());
        if (resolution.declaration == nullptr) return false;
        *out_type = any_type();
        return true;
    }
    return false;
}

bool workflow_resolve_dynamic_input_member_type(
    WorkflowLowering* lowering, const WorkflowLowering::InputBinding* input,
    const std::vector<DynamicInputPathComponent>& components,
    const std::vector<bool>& selector_is_key, std::string* out_member_type) {
    if (lowering == nullptr || input == nullptr || out_member_type == nullptr ||
        components.empty()) return false;
    WorkflowResolvedType current_type;
    const std::vector<WorkflowTypeBinding> no_bindings;
    if (input->type_expr != nullptr) {
        if (!resolve_workflow_type(
                input->type_expr, no_bindings, lowering->program,
                lowering->context != nullptr ? lowering->context->source_path : nullptr,
                &current_type)) {
            return false;
        }
    } else {
        current_type.kind = WorkflowResolvedTypeKind::Named;
        current_type.name.assign(input->type_name, input->type_name_length);
        current_type.scope_program = lowering->program;
        current_type.scope_path = lowering->context != nullptr
            ? lowering->context->source_path : nullptr;
    }
    size_t selector_index = 0;
    for (const DynamicInputPathComponent& component : components) {
        const bool dynamic = component.kind == DynamicInputPathComponent::Kind::DynamicIndex;
        bool dynamic_key = false;
        if (dynamic) {
            if (selector_index >= selector_is_key.size()) return false;
            dynamic_key = selector_is_key[selector_index++];
        }
        WorkflowResolvedType next_type;
        if (!workflow_resolved_dynamic_projection_step(
                lowering, std::move(current_type), component.kind, dynamic_key,
                component.text, &next_type)) {
            return false;
        }
        current_type = std::move(next_type);
    }
    if (selector_index != selector_is_key.size()) return false;
    out_member_type->clear();
    return append_resolved_workflow_type(current_type, out_member_type) &&
           workflow_result_member_type(*out_member_type);
}

bool workflow_resolved_schema_member_array_element_type(
    WorkflowLowering* lowering, WorkflowResolvedType current_type, const std::string& path,
    size_t dynamic_index_count, const std::string& suffix_path,
    std::string* out_member_type) {
    if (lowering == nullptr || path.empty() || out_member_type == nullptr) return false;
    size_t path_start = 0;
    while (path_start < path.size()) {
        WorkflowResolvedType expanded_current_type;
        if (!expand_workflow_type_aliases(lowering, current_type,
                                           &expanded_current_type)) return false;
        current_type = std::move(expanded_current_type);
        if (path[path_start] == '.') {
            ++path_start;
            if (path_start == path.size()) return false;
            continue;
        }
        const size_t segment_start = path_start;
        while (path_start < path.size() && path[path_start] != '.' && path[path_start] != '[') {
            ++path_start;
        }
        const size_t segment_length = path_start - segment_start;
        if (segment_length == 0 ||
            (path_start < path.size() && path[path_start] == '[')) return false;
        if (current_type.kind == WorkflowResolvedTypeKind::Array) return false;
        const WorkflowResolvedType* leaf = workflow_resolved_leaf(current_type, nullptr);
        if (leaf == nullptr || leaf->name.empty()) return false;
        const WorkflowStructResolution resolution = find_schema_struct(
            lowering, leaf->scope_program != nullptr ? leaf->scope_program : lowering->program,
            leaf->scope_path != nullptr
                ? leaf->scope_path
                : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
            leaf->name.c_str(), leaf->name.size());
        if (resolution.declaration == nullptr) return false;
        std::vector<WorkflowTypeBinding> bindings;
        if (!bind_workflow_type_parameters(
                resolution.declaration->type_params, resolution.declaration->type_param_count,
                current_type, resolution.owner_program, resolution.owner_path, &bindings)) {
            return false;
        }
        const ASTStructFieldDecl* field = nullptr;
        for (size_t index = 0; index < resolution.declaration->field_count; ++index) {
            const ASTStructFieldDecl& candidate = resolution.declaration->fields[index];
            if (candidate.name_length == segment_length &&
                std::memcmp(candidate.name, path.data() + segment_start, segment_length) == 0) {
                field = &candidate;
                break;
            }
        }
        if (field == nullptr) return false;
        WorkflowResolvedType field_type;
        if (field->type_expr != nullptr) {
            if (!resolve_workflow_type(field->type_expr, bindings, resolution.owner_program,
                                       resolution.owner_path, &field_type)) return false;
        } else if (field->type_name != nullptr && field->type_name_length != 0) {
            field_type.kind = WorkflowResolvedTypeKind::Named;
            field_type.name.assign(field->type_name, field->type_name_length);
            field_type.scope_program = resolution.owner_program;
            field_type.scope_path = resolution.owner_path;
        } else {
            return false;
        }
        WorkflowResolvedType expanded_field_type;
        if (!expand_workflow_type_aliases(lowering, field_type, &expanded_field_type)) {
            return false;
        }
        field_type = std::move(expanded_field_type);
        current_type = std::move(field_type);
    }
    if (dynamic_index_count == 0) return false;
    for (size_t index = 0; index < dynamic_index_count; ++index) {
        if (current_type.kind != WorkflowResolvedTypeKind::Array ||
            current_type.arguments.size() != 1) return false;
        current_type = current_type.arguments[0];
    }
    if (!suffix_path.empty()) {
        return workflow_resolved_schema_member_type(
            lowering, std::move(current_type), suffix_path, out_member_type);
    }
    out_member_type->clear();
    return append_resolved_workflow_type(current_type, out_member_type) &&
           workflow_result_member_type(*out_member_type);
}

bool lower_dynamic_member_result_argument(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument) {
    if (lowering == nullptr || expression == nullptr || out_argument == nullptr) return false;
    const ASTExpr* call_expression = nullptr;
    std::vector<DynamicResultPathComponent> components;
    if (!append_dynamic_member_result_path(expression, &call_expression, &components) ||
        call_expression == nullptr ||
        (call_expression->type != EXPR_CALL && call_expression->type != EXPR_IDENTIFIER)) {
        return false;
    }
    std::string path;
    std::string suffix_path;
    size_t first_dynamic = components.size();
    for (size_t index = 0; index < components.size(); ++index) {
        if (components[index].kind == DynamicResultPathComponent::Kind::DynamicIndex) {
            first_dynamic = index;
            break;
        }
        if (components[index].kind == DynamicResultPathComponent::Kind::Member) {
            if (!path.empty()) path.push_back('.');
            path.append(components[index].text);
        } else {
            path.append("[");
            path.append(components[index].text);
            path.push_back(']');
        }
    }
    if (first_dynamic == components.size() ||
        (path.empty() && call_expression->type == EXPR_CALL)) {
        return false;
    }
    std::vector<std::string> selector_names;
    std::vector<std::string> selector_paths;
    std::string static_between_selectors;
    for (size_t index = first_dynamic; index < components.size(); ++index) {
        const DynamicResultPathComponent& component = components[index];
        if (component.kind == DynamicResultPathComponent::Kind::StaticIndex) {
            static_between_selectors.append("[");
            static_between_selectors.append(component.text);
            static_between_selectors.push_back(']');
            continue;
        }
        if (component.kind == DynamicResultPathComponent::Kind::Member) {
            if (!static_between_selectors.empty()) static_between_selectors.push_back('.');
            static_between_selectors.append(component.text);
            continue;
        }
        selector_names.push_back(component.text);
        selector_paths.push_back(static_between_selectors);
        static_between_selectors.clear();
    }
    suffix_path = static_between_selectors;
    if (selector_names.empty()) return false;
    std::vector<bool> selector_is_key;
    selector_is_key.reserve(selector_names.size());
    for (size_t index = 0; index < selector_names.size(); ++index) {
        const WorkflowLowering::InputBinding* selector_input =
            find_workflow_input(lowering, selector_names[index]);
        if (selector_input == nullptr || selector_input->type_name == nullptr) return false;
        const bool is_string = selector_input->type_name_length == 6 &&
            std::memcmp(selector_input->type_name, "string", 6) == 0;
        const bool is_int = selector_input->type_name_length == 3 &&
            std::memcmp(selector_input->type_name, "int", 3) == 0;
        if (!is_string && !is_int) return false;
        selector_is_key.push_back(is_string);
    }
    VjWorkflowArgumentSpec result_argument{};
    WorkflowResolvedType result_type;
    std::string member_type;
    if (call_expression->type == EXPR_CALL) {
        std::string binding;
        if (!native_activity_binding(call_expression, &binding)) return false;
        const WorkflowFunctionResolution resolution = find_workflow_function(
            lowering, binding.c_str(), binding.size());
        const ASTFuncDecl* declaration = resolution.declaration;
        if (declaration == nullptr || declaration->is_activity || declaration->body == nullptr ||
            declaration->param_count != call_expression->as.call.arg_count ||
            !workflow_evaluator_has_workflow_result(declaration, &call_expression->as.call)) {
            return false;
        }
        const bool resolved_result = resolve_workflow_call_result_type(
            lowering, resolution, &call_expression->as.call, &result_type);
        if (!resolved_result || !ensure_workflow_call_result_schema(lowering, result_type) ||
            !lower_runtime_call_argument(lowering, call_expression, statement, block_id,
                                          statement_index, &result_argument)) {
            return false;
        }
    } else if (!workflow_local_result_binding(lowering, call_expression, &result_argument,
                                              &result_type)) {
        return false;
    }
    WorkflowResolvedType current_type = std::move(result_type);
    size_t selector_index = 0;
    for (size_t index = 0; index < components.size(); ++index) {
        const DynamicResultPathComponent& component = components[index];
        const bool dynamic = component.kind == DynamicResultPathComponent::Kind::DynamicIndex;
        bool dynamic_key = false;
        if (dynamic) {
            if (selector_index >= selector_is_key.size()) return false;
            dynamic_key = selector_is_key[selector_index++];
        }
        WorkflowResolvedType next_type;
        if (dynamic) {
            if (!workflow_resolved_dynamic_projection_step(
                    lowering, std::move(current_type), component.kind, dynamic_key,
                    component.text, &next_type)) {
                return false;
            }
        } else if (!workflow_resolved_dynamic_projection_step(
                       lowering, std::move(current_type), component.kind, false,
                       component.text, &next_type)) {
            return false;
        }
        current_type = std::move(next_type);
    }
    if (selector_index != selector_names.size() ||
        !append_resolved_workflow_type(current_type, &member_type) ||
        !workflow_result_member_type(member_type)) {
        return false;
    }
    if (result_argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
        return false;
    }
    lowering->result_member_path_storage.push_back(path);
    lowering->result_member_suffix_path_storage.push_back(suffix_path);
    lowering->result_member_type_storage.push_back(member_type);
    const std::string& stored_path = lowering->result_member_path_storage.back();
    const std::string& stored_suffix_path = lowering->result_member_suffix_path_storage.back();
    const std::string& stored_type = lowering->result_member_type_storage.back();
    lowering->result_selector_storage.emplace_back();
    auto& result_selector_storage = lowering->result_selector_storage.back();
    result_selector_storage.input_names = selector_names;
    result_selector_storage.member_paths = selector_paths;
    result_selector_storage.descriptors.reserve(selector_names.size());
    for (size_t index = 0; index < selector_names.size(); ++index) {
        result_selector_storage.descriptors.push_back(VjWorkflowDynamicSelectorSpec{
            selector_is_key[index] ? VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY
                   : VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
            result_selector_storage.input_names[index].c_str(),
            result_selector_storage.input_names[index].size(),
            result_selector_storage.member_paths[index].empty()
                ? nullptr : result_selector_storage.member_paths[index].c_str(),
            result_selector_storage.member_paths[index].size()});
    }
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT;
    out_argument->integer_value = result_argument.integer_value;
    out_argument->member_path = stored_path.empty() ? nullptr : stored_path.c_str();
    out_argument->member_path_length = stored_path.size();
    out_argument->dynamic_member_suffix_path = stored_suffix_path.empty()
        ? nullptr : stored_suffix_path.c_str();
    out_argument->dynamic_member_suffix_path_length = stored_suffix_path.size();
    out_argument->member_type_name = stored_type.c_str();
    out_argument->member_type_name_length = stored_type.size();
    out_argument->dynamic_result_selectors = result_selector_storage.descriptors.data();
    out_argument->dynamic_result_selector_count = result_selector_storage.descriptors.size();
    return true;
}

bool lower_workflow_binary_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs);

bool lower_workflow_boolean_not_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs);

bool lower_workflow_numeric_negation_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs);

bool lower_workflow_ternary_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs);

enum class WorkflowBinaryValueKind {
    Invalid,
    Integer,
    Float,
    Boolean,
    String,
    Null,
    Json,
};

WorkflowBinaryValueKind workflow_scalar_type_name_kind(const char* type_name,
                                                       size_t type_name_length) {
    if (type_name == nullptr) return WorkflowBinaryValueKind::Invalid;
    if (type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        return WorkflowBinaryValueKind::Integer;
    }
    if (type_name_length == 5 && std::memcmp(type_name, "float", 5) == 0) {
        return WorkflowBinaryValueKind::Float;
    }
    if (type_name_length == 4 && std::memcmp(type_name, "bool", 4) == 0) {
        return WorkflowBinaryValueKind::Boolean;
    }
    if (type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        return WorkflowBinaryValueKind::String;
    }
    if (type_name_length == 4 && std::memcmp(type_name, "null", 4) == 0) {
        return WorkflowBinaryValueKind::Null;
    }
    return WorkflowBinaryValueKind::Invalid;
}

WorkflowBinaryValueKind workflow_binary_value_kind(
    const VjWorkflowArgumentSpec& argument, const VjWorkflowIr* workflow) {
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_INTEGER) {
        return WorkflowBinaryValueKind::Integer;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_FLOAT) {
        return WorkflowBinaryValueKind::Float;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN) {
        return WorkflowBinaryValueKind::Boolean;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        return WorkflowBinaryValueKind::Json;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
        if (argument.input_type_name_length == 3 && argument.input_type_name != nullptr &&
            std::memcmp(argument.input_type_name, "int", 3) == 0) {
            return WorkflowBinaryValueKind::Integer;
        }
        if (argument.input_type_name_length == 5 && argument.input_type_name != nullptr &&
            std::memcmp(argument.input_type_name, "float", 5) == 0) {
            return WorkflowBinaryValueKind::Float;
        }
        if (argument.input_type_name_length == 4 && argument.input_type_name != nullptr &&
            std::memcmp(argument.input_type_name, "bool", 4) == 0) {
            return WorkflowBinaryValueKind::Boolean;
        }
        if (argument.input_type_name_length == 6 && argument.input_type_name != nullptr &&
            std::memcmp(argument.input_type_name, "string", 6) == 0) {
            return WorkflowBinaryValueKind::String;
        }
        if (argument.input_type_name_length == 4 && argument.input_type_name != nullptr &&
            std::memcmp(argument.input_type_name, "null", 4) == 0) {
            return WorkflowBinaryValueKind::Null;
        }
        return WorkflowBinaryValueKind::Invalid;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
        if (argument.member_type_name_length == 3 && argument.member_type_name != nullptr &&
            std::memcmp(argument.member_type_name, "int", 3) == 0) {
            return WorkflowBinaryValueKind::Integer;
        }
        if (argument.member_type_name_length == 5 && argument.member_type_name != nullptr &&
            std::memcmp(argument.member_type_name, "float", 5) == 0) {
            return WorkflowBinaryValueKind::Float;
        }
        if (argument.member_type_name_length == 4 && argument.member_type_name != nullptr &&
            std::memcmp(argument.member_type_name, "bool", 4) == 0) {
            return WorkflowBinaryValueKind::Boolean;
        }
        if (argument.member_type_name_length == 6 && argument.member_type_name != nullptr &&
            std::memcmp(argument.member_type_name, "string", 6) == 0) {
            return WorkflowBinaryValueKind::String;
        }
        if (argument.member_type_name_length == 4 && argument.member_type_name != nullptr &&
            std::memcmp(argument.member_type_name, "null", 4) == 0) {
            return WorkflowBinaryValueKind::Null;
        }
        return WorkflowBinaryValueKind::Invalid;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
        argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
        const WorkflowBinaryValueKind scalar = workflow_scalar_type_name_kind(
            argument.member_type_name, argument.member_type_name_length);
        if (scalar != WorkflowBinaryValueKind::Invalid) return scalar;
        if (argument.member_type_name != nullptr && argument.member_type_name_length == 3 &&
            std::memcmp(argument.member_type_name, "any", 3) == 0) {
            return WorkflowBinaryValueKind::Json;
        }
        return WorkflowBinaryValueKind::Invalid;
    }
    if (argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT || workflow == nullptr) {
        return WorkflowBinaryValueKind::Invalid;
    }
    VjWorkflowActivitySpec activity{};
    if (vj_workflow_ir_get_activity_spec(
            workflow, static_cast<VjWorkflowOperationId>(argument.integer_value), &activity) ==
        VJ_WORKFLOW_IR_OK) {
        const char* type_name = activity.canonical_result_type_name != nullptr
            ? activity.canonical_result_type_name : activity.result_type_name;
        const size_t type_length = activity.canonical_result_type_name != nullptr
            ? activity.canonical_result_type_name_length : activity.result_type_name_length;
        const WorkflowBinaryValueKind scalar = workflow_scalar_type_name_kind(
            type_name, type_length);
        if (scalar != WorkflowBinaryValueKind::Invalid) return scalar;
        if (type_length == 3 && type_name != nullptr &&
            std::memcmp(type_name, "any", 3) == 0) return WorkflowBinaryValueKind::Json;
        if (type_length == 6 && type_name != nullptr &&
            std::memcmp(type_name, "object", 6) == 0) return WorkflowBinaryValueKind::Json;
        if (type_name != nullptr && type_length != 0 && type_name[0] == '[') {
            return WorkflowBinaryValueKind::Json;
        }
        return WorkflowBinaryValueKind::Json;
    }
    VjWorkflowOperationSpec operation{};
    if (vj_workflow_ir_get_operation_spec(
            workflow, static_cast<VjWorkflowOperationId>(argument.integer_value), &operation) !=
        VJ_WORKFLOW_IR_OK || operation.binding == nullptr) {
        return WorkflowBinaryValueKind::Invalid;
    }
    if (operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_JSON) {
        return WorkflowBinaryValueKind::Json;
    }
    if (operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_INTEGER) {
        return WorkflowBinaryValueKind::Integer;
    }
    if (operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_FLOAT) {
        return WorkflowBinaryValueKind::Float;
    }
    if (operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_BOOLEAN) {
        return WorkflowBinaryValueKind::Boolean;
    }
    if (operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_STRING) {
        return WorkflowBinaryValueKind::String;
    }
    if (operation.numeric_value == VJ_WORKFLOW_EVALUATE_RESULT_NULL) {
        return WorkflowBinaryValueKind::Null;
    }
    if ((operation.binding_length == std::strlen("__vj.workflow.binary.int.lt") &&
         std::memcmp(operation.binding, "__vj.workflow.binary.int.lt",
                     operation.binding_length) == 0) ||
        (operation.binding_length == std::strlen("__vj.workflow.binary.int.le") &&
         std::memcmp(operation.binding, "__vj.workflow.binary.int.le",
                     operation.binding_length) == 0) ||
        (operation.binding_length == std::strlen("__vj.workflow.binary.int.gt") &&
         std::memcmp(operation.binding, "__vj.workflow.binary.int.gt",
                     operation.binding_length) == 0) ||
        (operation.binding_length == std::strlen("__vj.workflow.binary.int.ge") &&
         std::memcmp(operation.binding, "__vj.workflow.binary.int.ge",
                     operation.binding_length) == 0)) {
        return WorkflowBinaryValueKind::Boolean;
    }
    constexpr const char* integer_prefix = "__vj.workflow.binary.int.";
    constexpr const char* float_prefix = "__vj.workflow.binary.float.";
    constexpr const char* boolean_prefix = "__vj.workflow.binary.bool.";
    constexpr const char* boolean_unary_prefix = "__vj.workflow.unary.bool.";
    if (operation.binding_length > std::strlen(integer_prefix) &&
        std::memcmp(operation.binding, integer_prefix, std::strlen(integer_prefix)) == 0) {
        return WorkflowBinaryValueKind::Integer;
    }
    if (operation.binding_length > std::strlen(float_prefix) &&
        std::memcmp(operation.binding, float_prefix, std::strlen(float_prefix)) == 0) {
        return WorkflowBinaryValueKind::Float;
    }
    constexpr const char* int_to_float_prefix = "__vj.workflow.cast.int_to_float";
    if (operation.binding_length == std::strlen(int_to_float_prefix) &&
        std::memcmp(operation.binding, int_to_float_prefix,
                    std::strlen(int_to_float_prefix)) == 0) {
        return WorkflowBinaryValueKind::Float;
    }
    if (operation.binding_length > std::strlen(boolean_prefix) &&
        std::memcmp(operation.binding, boolean_prefix, std::strlen(boolean_prefix)) == 0) {
        return WorkflowBinaryValueKind::Boolean;
    }
    if (operation.binding_length > std::strlen(boolean_unary_prefix) &&
        std::memcmp(operation.binding, boolean_unary_prefix,
                    std::strlen(boolean_unary_prefix)) == 0) {
        return WorkflowBinaryValueKind::Boolean;
    }
    constexpr const char* json_equality_prefix = "__vj.workflow.binary.json.";
    if (operation.binding_length > std::strlen(json_equality_prefix) &&
        std::memcmp(operation.binding, json_equality_prefix,
                    std::strlen(json_equality_prefix)) == 0) {
        return WorkflowBinaryValueKind::Boolean;
    }
    constexpr const char* ternary_prefix = "__vj.workflow.ternary.";
    if (operation.binding_length > std::strlen(ternary_prefix) &&
        std::memcmp(operation.binding, ternary_prefix, std::strlen(ternary_prefix)) == 0) {
        const char* type_name = operation.binding + std::strlen(ternary_prefix);
        const size_t type_length = operation.binding_length - std::strlen(ternary_prefix);
        if (type_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
            return WorkflowBinaryValueKind::Integer;
        }
        if (type_length == 5 && std::memcmp(type_name, "float", 5) == 0) {
            return WorkflowBinaryValueKind::Float;
        }
        if (type_length == 4 && std::memcmp(type_name, "bool", 4) == 0) {
            return WorkflowBinaryValueKind::Boolean;
        }
        if (type_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
            return WorkflowBinaryValueKind::String;
        }
        if (type_length == 4 && std::memcmp(type_name, "null", 4) == 0) {
            return WorkflowBinaryValueKind::Null;
        }
        if (type_length == 3 && std::memcmp(type_name, "any", 3) == 0) {
            return WorkflowBinaryValueKind::Json;
        }
    }
    return WorkflowBinaryValueKind::Invalid;
}

bool native_workflow_argument(const ASTExpr* argument,
                              VjWorkflowArgumentSpec* out_argument,
                              std::vector<std::string>* out_strings,
                              const char* iteration_item_name,
                              size_t iteration_item_name_length,
                              const std::vector<WorkflowLowering::InputBinding>* inputs,
                              WorkflowLowering* lowering,
                              const ASTStmt* statement = nullptr,
                              VjWorkflowBlockId block_id = 1,
                              size_t statement_index = 0) {
    if (argument == nullptr || out_argument == nullptr || out_strings == nullptr) return false;
    VjWorkflowArgumentSpec spec{};
    switch (argument->type) {
            case EXPR_INTEGER:
                spec.kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
                spec.integer_value = argument->as.integer_lit.value;
                if (argument->as.integer_lit.requires_unary_minus) {
                    if (spec.integer_value == INT64_MIN) return false;
                    spec.integer_value = -spec.integer_value;
                }
                break;
            case EXPR_FLOAT:
                spec.kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
                spec.float_value = argument->as.float_lit.value;
                break;
            case EXPR_BOOL:
                spec.kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
                spec.boolean_value = argument->as.bool_lit.value;
                break;
            case EXPR_STRING:
                spec.kind = VJ_WORKFLOW_ARGUMENT_STRING;
                out_strings->emplace_back(argument->as.string_lit.value,
                                          argument->as.string_lit.length);
                spec.string_value = out_strings->back().c_str();
                spec.string_length = out_strings->back().size();
                break;
            case EXPR_NULL:
                spec.kind = VJ_WORKFLOW_ARGUMENT_NULL;
                break;
            case EXPR_IDENTIFIER:
                if (iteration_item_name != nullptr &&
                    argument->as.identifier.length == iteration_item_name_length &&
                    std::memcmp(argument->as.identifier.name, iteration_item_name,
                                iteration_item_name_length) == 0) {
                    spec.kind = VJ_WORKFLOW_ARGUMENT_ITERATION_ITEM;
                    break;
                }
                if (lowering != nullptr) {
                    for (auto it = lowering->local_bindings.rbegin();
                         it != lowering->local_bindings.rend(); ++it) {
                        if (it->name_length == argument->as.identifier.length &&
                            std::memcmp(it->name, argument->as.identifier.name,
                                        it->name_length) == 0) {
                            spec = it->argument;
                            break;
                        }
                    }
                }
                if (inputs != nullptr) {
                    for (const WorkflowLowering::InputBinding& input : *inputs) {
                        if (input.name_length == argument->as.identifier.length &&
                            std::memcmp(input.name, argument->as.identifier.name,
                                        input.name_length) == 0) {
                            spec.kind = VJ_WORKFLOW_ARGUMENT_INPUT;
                            spec.string_value = input.name;
                            spec.string_length = input.name_length;
                            spec.input_type_name = input.source_type_name;
                            spec.input_type_name_length = input.source_type_name_length;
                            spec.canonical_input_type_name = input.type_name;
                            spec.canonical_input_type_name_length = input.type_name_length;
                            break;
                        }
                    }
                }
                if (spec.kind == VJ_WORKFLOW_ARGUMENT_INVALID) return false;
                break;
            case EXPR_MEMBER:
                if (lower_dynamic_member_input_argument(lowering, argument, &spec) ||
                    lower_dynamic_object_member_input_argument(lowering, argument, &spec) ||
                    lower_dynamic_member_result_argument(lowering, argument, statement, block_id,
                                                         statement_index, &spec) ||
                    lower_member_result_argument(lowering, argument, statement, block_id,
                                                  statement_index, &spec) ||
                    lower_member_input_argument(lowering, argument, &spec)) {
                    break;
                }
                return false;
            case EXPR_INDEX:
                if (lower_dynamic_object_member_input_argument(lowering, argument, &spec) ||
                    lower_dynamic_member_result_argument(lowering, argument, statement, block_id,
                                                         statement_index, &spec) ||
                    lower_member_result_argument(lowering, argument, statement, block_id,
                                                  statement_index, &spec)) {
                    break;
                }
                return false;
            case EXPR_GROUPING:
                return native_workflow_argument(argument->as.grouping.expr, out_argument,
                                                out_strings, iteration_item_name,
                                                iteration_item_name_length, inputs, lowering,
                                                statement, block_id, statement_index);
            case EXPR_CAST:
                // A workflow cast validates the dynamic value at the language
                // boundary; lowering must preserve the operand's concrete
                // runtime argument representation (including dynamic result
                // projections) instead of materializing a helper call.
                return native_workflow_argument(argument->as.cast.operand, out_argument,
                                                out_strings, iteration_item_name,
                                                iteration_item_name_length, inputs, lowering,
                                                statement, block_id, statement_index);
            case EXPR_BINARY:
                return lower_workflow_binary_expression(
                    lowering, argument, statement, block_id, statement_index, out_argument,
                    out_strings,
                    iteration_item_name, iteration_item_name_length, inputs);
            case EXPR_UNARY:
                if (argument->as.unary.op == ast_token_kind(TOKEN_NOT)) {
                    return lower_workflow_boolean_not_expression(
                        lowering, argument, statement, block_id, statement_index, out_argument,
                        out_strings, iteration_item_name, iteration_item_name_length, inputs);
                }
                return lower_workflow_numeric_negation_expression(
                    lowering, argument, statement, block_id, statement_index, out_argument,
                    out_strings, iteration_item_name, iteration_item_name_length, inputs);
            case EXPR_TERNARY:
                return lower_workflow_ternary_expression(
                    lowering, argument, statement, block_id, statement_index, out_argument,
                    out_strings, iteration_item_name, iteration_item_name_length, inputs);
            case EXPR_CALL:
                return lower_runtime_call_argument(lowering, argument, statement, block_id,
                                                   statement_index, out_argument);
            case EXPR_ARRAY:
            case EXPR_TUPLE:
            case EXPR_STRUCT:
            case EXPR_OBJECT:
                spec.kind = VJ_WORKFLOW_ARGUMENT_JSON;
                out_strings->emplace_back();
                if (!append_workflow_json_literal(argument, &out_strings->back())) return false;
                spec.string_value = out_strings->back().c_str();
                spec.string_length = out_strings->back().size();
                break;
        default:
            return false;
    }
    *out_argument = spec;
    return true;
}

static bool workflow_static_array_literal_matches_type(const ASTTypeExpr* expected,
                                                       const ASTExpr* actual) {
    if (expected == nullptr || actual == nullptr) return true;
    if (expected->kind == AST_TYPE_NULLABLE) {
        return workflow_static_array_literal_matches_type(expected->as.nullable.inner, actual);
    }
    if (expected->kind != AST_TYPE_ARRAY) return true;
    if (actual->type == EXPR_GROUPING) {
        return workflow_static_array_literal_matches_type(expected, actual->as.grouping.expr);
    }
    if (actual->type != EXPR_ARRAY) return true;
    if (expected->as.array.size >= 0 &&
        static_cast<int64_t>(actual->as.array.count) != expected->as.array.size) {
        return false;
    }
    for (size_t index = 0; index < actual->as.array.count; ++index) {
        if (!workflow_static_array_literal_matches_type(
                expected->as.array.element_type, actual->as.array.elements[index])) {
            return false;
        }
    }
    return true;
}

static bool workflow_mutable_aggregate_assignment_value_supported(
    const VjWorkflowArgumentSpec& value) {
    switch (value.kind) {
        case VJ_WORKFLOW_ARGUMENT_INTEGER:
        case VJ_WORKFLOW_ARGUMENT_FLOAT:
        case VJ_WORKFLOW_ARGUMENT_BOOLEAN:
        case VJ_WORKFLOW_ARGUMENT_STRING:
        case VJ_WORKFLOW_ARGUMENT_NULL:
        case VJ_WORKFLOW_ARGUMENT_JSON:
            return true;
        default:
            return false;
    }
}

bool lower_workflow_object_member_compound_assignment(
    WorkflowLowering* lowering, const ASTExpr& assignment, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index) {
    if (lowering == nullptr || assignment.type != EXPR_ASSIGNMENT ||
        assignment.as.assign.op == ast_token_kind(TOKEN_ASSIGN) || assignment.as.assign.target == nullptr ||
        assignment.as.assign.value == nullptr ||
        (assignment.as.assign.target->type != EXPR_MEMBER &&
         assignment.as.assign.target->type != EXPR_INDEX)) {
        return false;
    }
    const ASTExpr* target = assignment.as.assign.target;
    const bool dynamic_key = target->type == EXPR_INDEX;
    const ASTExpr* object = dynamic_key ? target->as.index.array : target->as.member.object;
    if (object == nullptr || object->type != EXPR_IDENTIFIER ||
        (!dynamic_key && (target->as.member.member == nullptr ||
                          target->as.member.member_length == 0)) ||
        (dynamic_key && (target->as.index.index == nullptr ||
                         target->as.index.index->type != EXPR_IDENTIFIER))) {
        return false;
    }
    const char* operation_name = nullptr;
    switch (assignment.as.assign.op) {
        case ast_token_kind(TOKEN_PLUS_ASSIGN): operation_name = "add"; break;
        case ast_token_kind(TOKEN_MINUS_ASSIGN): operation_name = "sub"; break;
        case ast_token_kind(TOKEN_STAR_ASSIGN): operation_name = "mul"; break;
        case ast_token_kind(TOKEN_SLASH_ASSIGN): operation_name = "div"; break;
        case ast_token_kind(TOKEN_MODULO_ASSIGN): operation_name = "mod"; break;
        default: return false;
    }

    WorkflowLowering::LocalBinding* binding = nullptr;
    for (auto it = lowering->local_bindings.rbegin(); it != lowering->local_bindings.rend(); ++it) {
        if (it->name_length == object->as.identifier.length &&
            std::memcmp(it->name, object->as.identifier.name, it->name_length) == 0) {
            binding = &*it;
            break;
        }
    }
    if (binding == nullptr || !binding->is_mutable ||
        (binding->argument.kind != VJ_WORKFLOW_ARGUMENT_JSON &&
         binding->argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT)) {
        return false;
    }

    std::vector<std::string> argument_strings;
    VjWorkflowArgumentSpec base{};
    if (!native_workflow_argument(
            object, &base, &argument_strings, lowering->iteration_item_name,
            lowering->iteration_item_name_length, &lowering->inputs, lowering, statement,
            block_id, statement_index)) {
        return false;
    }
    VjWorkflowArgumentSpec key{};
    if (dynamic_key) {
        if (!native_workflow_argument(
                target->as.index.index, &key, &argument_strings,
                lowering->iteration_item_name, lowering->iteration_item_name_length,
                &lowering->inputs, lowering, statement, block_id, statement_index) ||
            key.kind != VJ_WORKFLOW_ARGUMENT_INPUT || key.input_type_name == nullptr ||
            key.input_type_name_length != 6 ||
            std::memcmp(key.input_type_name, "string", 6) != 0) {
            return false;
        }
    } else {
        key.kind = VJ_WORKFLOW_ARGUMENT_STRING;
        argument_strings.emplace_back(target->as.member.member, target->as.member.member_length);
        key.string_value = argument_strings.back().c_str();
        key.string_length = argument_strings.back().size();
    }

    std::vector<VjWorkflowArgumentSpec> getter_arguments = {base, key};
    for (std::string& text : argument_strings) {
        lowering->local_argument_storage.push_back(std::move(text));
    }
    size_t stored_string_index = 0;
    for (size_t index = 0; index < getter_arguments.size(); ++index) {
        VjWorkflowArgumentSpec& argument = getter_arguments[index];
        if (argument.kind != VJ_WORKFLOW_ARGUMENT_STRING &&
            argument.kind != VJ_WORKFLOW_ARGUMENT_JSON) continue;
        const std::string& stored = lowering->local_argument_storage[
            lowering->local_argument_storage.size() - argument_strings.size() +
            stored_string_index++];
        argument.string_value = stored.c_str();
        argument.string_length = stored.size();
    }
    key = getter_arguments[1];

    std::vector<std::string> rhs_strings;
    VjWorkflowArgumentSpec rhs{};
    if (!native_workflow_argument(
            assignment.as.assign.value, &rhs, &rhs_strings,
            lowering->iteration_item_name, lowering->iteration_item_name_length,
            &lowering->inputs, lowering, statement, block_id, statement_index)) {
        return false;
    }
    const WorkflowBinaryValueKind rhs_kind = workflow_binary_value_kind(rhs, lowering->workflow);
    const VjWorkflowEvaluateResultKind result_kind =
        rhs_kind == WorkflowBinaryValueKind::Integer
            ? VJ_WORKFLOW_EVALUATE_RESULT_INTEGER
            : rhs_kind == WorkflowBinaryValueKind::Float
                ? VJ_WORKFLOW_EVALUATE_RESULT_FLOAT
                : VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
    if (result_kind == VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN) return false;
    if (!rhs_strings.empty()) {
        for (std::string& text : rhs_strings) {
            lowering->local_argument_storage.push_back(std::move(text));
        }
        const std::string& stored = lowering->local_argument_storage.back();
        if (rhs.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
            rhs.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            rhs.string_value = stored.c_str();
            rhs.string_length = stored.size();
        }
    }
    constexpr const char* getter_binding = "__vj.workflow.object.member.get";
    lowering->expression_binding_storage.emplace_back(getter_binding);
    const std::string& stable_getter_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId getter_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec getter{
        getter_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_getter_binding.c_str(), stable_getter_binding.size(), result_kind,
        getter_arguments.data(), getter_arguments.size(), 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &getter);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, getter_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }

    VjWorkflowArgumentSpec current{};
    current.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    current.integer_value = static_cast<int64_t>(getter_id);
    VjWorkflowArgumentSpec binary_arguments[2] = {current, rhs};
    std::string binary_binding =
        result_kind == VJ_WORKFLOW_EVALUATE_RESULT_INTEGER
            ? "__vj.workflow.binary.int." : "__vj.workflow.binary.float.";
    binary_binding.append(operation_name);
    lowering->expression_binding_storage.push_back(std::move(binary_binding));
    const std::string& stable_binary_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId binary_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec binary{
        binary_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binary_binding.c_str(), stable_binary_binding.size(), result_kind,
        binary_arguments, 2, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    error = vj_workflow_ir_add_operation(lowering->workflow, &binary);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, binary_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }

    VjWorkflowArgumentSpec setter_result{};
    setter_result.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    setter_result.integer_value = static_cast<int64_t>(binary_id);
    std::vector<VjWorkflowArgumentSpec> setter_arguments = {base, key, setter_result};
    constexpr const char* setter_binding = "__vj.workflow.object.member.set";
    lowering->expression_binding_storage.emplace_back(setter_binding);
    const std::string& stable_setter_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId setter_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec setter{
        setter_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_setter_binding.c_str(), stable_setter_binding.size(),
        VJ_WORKFLOW_EVALUATE_RESULT_JSON, setter_arguments.data(), setter_arguments.size(),
        0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    error = vj_workflow_ir_add_operation(lowering->workflow, &setter);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, setter_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    binding->argument = VjWorkflowArgumentSpec{};
    binding->argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    binding->argument.integer_value = static_cast<int64_t>(setter_id);
    return true;
}

bool lower_workflow_nested_aggregate_path_assignment(
    WorkflowLowering* lowering, const ASTExpr& assignment, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index) {
    if (lowering == nullptr || assignment.type != EXPR_ASSIGNMENT ||
        assignment.as.assign.target == nullptr ||
        assignment.as.assign.value == nullptr ||
        (assignment.as.assign.target->type != EXPR_MEMBER &&
         assignment.as.assign.target->type != EXPR_INDEX)) {
        return false;
    }
    const bool compound = assignment.as.assign.op != ast_token_kind(TOKEN_ASSIGN);
    const char* operation_name = nullptr;
    switch (assignment.as.assign.op) {
        case ast_token_kind(TOKEN_ASSIGN): break;
        case ast_token_kind(TOKEN_PLUS_ASSIGN): operation_name = "add"; break;
        case ast_token_kind(TOKEN_MINUS_ASSIGN): operation_name = "sub"; break;
        case ast_token_kind(TOKEN_STAR_ASSIGN): operation_name = "mul"; break;
        case ast_token_kind(TOKEN_SLASH_ASSIGN): operation_name = "div"; break;
        case ast_token_kind(TOKEN_MODULO_ASSIGN): operation_name = "mod"; break;
        default: return false;
    }
    struct PathSegment {
        const ASTExpr* expression;
        bool is_index;
        bool is_dynamic;
        bool dynamic_is_string;
    };
    std::vector<PathSegment> path;
    const ASTExpr* root = assignment.as.assign.target;
    while (root != nullptr &&
           (root->type == EXPR_MEMBER || root->type == EXPR_INDEX)) {
        if (root->type == EXPR_MEMBER) {
            if (root->as.member.member == nullptr || root->as.member.member_length == 0) {
                return false;
            }
            path.push_back(PathSegment{root, false, false, false});
            root = root->as.member.object;
        } else {
            const ASTExpr* index = root->as.index.index;
            if (index == nullptr) {
                return false;
            }
            if (index->type == EXPR_INTEGER) {
                if (index->as.integer_lit.requires_unary_minus ||
                    index->as.integer_lit.value < 0) return false;
                path.push_back(PathSegment{root, true, false, false});
            } else if (index->type == EXPR_IDENTIFIER) {
                path.push_back(PathSegment{root, true, true, false});
            } else {
                return false;
            }
            root = root->as.index.array;
        }
    }
    if (root == nullptr || root->type != EXPR_IDENTIFIER || path.size() < 2) return false;
    std::reverse(path.begin(), path.end());

    WorkflowLowering::LocalBinding* binding = nullptr;
    for (auto it = lowering->local_bindings.rbegin(); it != lowering->local_bindings.rend(); ++it) {
        if (it->name_length == root->as.identifier.length &&
            std::memcmp(it->name, root->as.identifier.name, it->name_length) == 0) {
            binding = &*it;
            break;
        }
    }
    if (binding == nullptr || !binding->is_mutable ||
        (binding->argument.kind != VJ_WORKFLOW_ARGUMENT_JSON &&
         binding->argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT)) {
        return false;
    }

    std::vector<std::string> value_strings;
    VjWorkflowArgumentSpec value{};
    if (!native_workflow_argument(
            assignment.as.assign.value, &value, &value_strings,
            lowering->iteration_item_name, lowering->iteration_item_name_length,
            &lowering->inputs, lowering, statement, block_id, statement_index) ||
        !workflow_mutable_aggregate_assignment_value_supported(value)) {
        return false;
    }
    for (std::string& text : value_strings) {
        lowering->local_argument_storage.push_back(std::move(text));
    }
    if ((value.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
         value.kind == VJ_WORKFLOW_ARGUMENT_JSON) && !value_strings.empty()) {
        const std::string& stored = lowering->local_argument_storage.back();
        value.string_value = stored.c_str();
        value.string_length = stored.size();
    }
    WorkflowBinaryValueKind rhs_kind = WorkflowBinaryValueKind::Invalid;
    VjWorkflowEvaluateResultKind scalar_result_kind = VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
    if (compound) {
        rhs_kind = workflow_binary_value_kind(value, lowering->workflow);
        scalar_result_kind =
            rhs_kind == WorkflowBinaryValueKind::Integer
                ? VJ_WORKFLOW_EVALUATE_RESULT_INTEGER
                : rhs_kind == WorkflowBinaryValueKind::Float
                    ? VJ_WORKFLOW_EVALUATE_RESULT_FLOAT
                    : VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
        if (scalar_result_kind == VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN) return false;
    }

    for (PathSegment& segment : path) {
        if (!segment.is_dynamic) continue;
        std::vector<std::string> selector_strings;
        VjWorkflowArgumentSpec selector{};
        if (!native_workflow_argument(
                segment.expression->as.index.index, &selector, &selector_strings,
                lowering->iteration_item_name, lowering->iteration_item_name_length,
                &lowering->inputs, lowering, statement, block_id, statement_index) ||
            selector.kind != VJ_WORKFLOW_ARGUMENT_INPUT || selector.input_type_name == nullptr ||
            ((selector.input_type_name_length != 6 && selector.input_type_name_length != 3) ||
             (selector.input_type_name_length == 6 &&
              std::memcmp(selector.input_type_name, "string", 6) != 0) ||
             (selector.input_type_name_length == 3 &&
              std::memcmp(selector.input_type_name, "int", 3) != 0))) {
            return false;
        }
        segment.dynamic_is_string = selector.input_type_name_length == 6;
    }

    auto make_selector = [&](const PathSegment& segment) {
        VjWorkflowArgumentSpec selector{};
        if (segment.is_dynamic) {
            std::vector<std::string> selector_strings;
            native_workflow_argument(
                segment.expression->as.index.index, &selector, &selector_strings,
                lowering->iteration_item_name, lowering->iteration_item_name_length,
                &lowering->inputs, lowering, statement, block_id, statement_index);
            return selector;
        }
        if (segment.is_index) {
            selector.kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
            selector.integer_value = segment.expression->as.index.index->as.integer_lit.value;
            return selector;
        }
        lowering->local_argument_storage.emplace_back(
            segment.expression->as.member.member,
            segment.expression->as.member.member_length);
        const std::string& stored = lowering->local_argument_storage.back();
        selector.kind = VJ_WORKFLOW_ARGUMENT_STRING;
        selector.string_value = stored.c_str();
        selector.string_length = stored.size();
        return selector;
    };
    auto selector_binding = [](const PathSegment& segment, bool setter) {
        if (segment.is_dynamic && segment.dynamic_is_string) {
            return setter ? "__vj.workflow.object.member.set"
                          : "__vj.workflow.object.member.get";
        }
        if (segment.is_index) {
            return setter ? "__vj.workflow.array.index.set"
                          : "__vj.workflow.array.index.get";
        }
        return setter ? "__vj.workflow.object.member.set"
                      : "__vj.workflow.object.member.get";
    };
    auto add_operation = [&](const char* binding_name, size_t argument_count,
                             const VjWorkflowArgumentSpec* arguments,
                             VjWorkflowEvaluateResultKind result_kind,
                             VjWorkflowOperationId* out_id) {
        lowering->expression_binding_storage.emplace_back(binding_name);
        const std::string& stable_binding = lowering->expression_binding_storage.back();
        const VjWorkflowOperationId id = lowering->next_operation_id++;
        const VjWorkflowOperationSpec operation{
            id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
            stable_binding.c_str(), stable_binding.size(), result_kind,
            arguments, argument_count, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
        VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
        if (error == VJ_WORKFLOW_IR_OK) {
            error = vj_workflow_ir_append_operation(lowering->workflow, block_id, id);
        }
        if (error != VJ_WORKFLOW_IR_OK) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                               statement_index);
            return false;
        }
        *out_id = id;
        return true;
    };

    VjWorkflowArgumentSpec current = binding->argument;
    std::vector<VjWorkflowArgumentSpec> path_bases;
    path_bases.push_back(current);
    for (size_t index = 0; index + 1 < path.size(); ++index) {
        const VjWorkflowArgumentSpec selector = make_selector(path[index]);
        VjWorkflowArgumentSpec arguments[2] = {current, selector};
        VjWorkflowOperationId operation_id = VJ_WORKFLOW_INVALID_ID;
        if (!add_operation(selector_binding(path[index], false), 2, arguments,
                           VJ_WORKFLOW_EVALUATE_RESULT_JSON, &operation_id)) {
            return false;
        }
        current = VjWorkflowArgumentSpec{};
        current.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        current.integer_value = static_cast<int64_t>(operation_id);
        path_bases.push_back(current);
    }

    const VjWorkflowArgumentSpec final_selector = make_selector(path.back());
    if (compound) {
        const VjWorkflowArgumentSpec final_base = current;
        VjWorkflowArgumentSpec getter_arguments[2] = {current, final_selector};
        VjWorkflowOperationId getter_id = VJ_WORKFLOW_INVALID_ID;
        if (!add_operation(selector_binding(path.back(), false), 2, getter_arguments,
                           scalar_result_kind, &getter_id)) {
            return false;
        }
        VjWorkflowArgumentSpec current_value{};
        current_value.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        current_value.integer_value = static_cast<int64_t>(getter_id);
        VjWorkflowArgumentSpec binary_arguments[2] = {current_value, value};
        std::string binary_binding =
            scalar_result_kind == VJ_WORKFLOW_EVALUATE_RESULT_INTEGER
                ? "__vj.workflow.binary.int." : "__vj.workflow.binary.float.";
        binary_binding.append(operation_name);
        VjWorkflowOperationId binary_id = VJ_WORKFLOW_INVALID_ID;
        if (!add_operation(binary_binding.c_str(), 2, binary_arguments,
                            scalar_result_kind, &binary_id)) {
            return false;
        }
        current = VjWorkflowArgumentSpec{};
        current.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        current.integer_value = static_cast<int64_t>(binary_id);
        VjWorkflowArgumentSpec setter_arguments[3] = {final_base, final_selector, current};
        VjWorkflowOperationId setter_id = VJ_WORKFLOW_INVALID_ID;
        if (!add_operation(selector_binding(path.back(), true), 3, setter_arguments,
                            VJ_WORKFLOW_EVALUATE_RESULT_JSON, &setter_id)) {
            return false;
        }
        current = VjWorkflowArgumentSpec{};
        current.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        current.integer_value = static_cast<int64_t>(setter_id);
    } else {
        VjWorkflowArgumentSpec setter_arguments[3] = {current, final_selector, value};
        VjWorkflowOperationId operation_id = VJ_WORKFLOW_INVALID_ID;
        if (!add_operation(selector_binding(path.back(), true), 3, setter_arguments,
                            VJ_WORKFLOW_EVALUATE_RESULT_JSON, &operation_id)) {
            return false;
        }
        current = VjWorkflowArgumentSpec{};
        current.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        current.integer_value = static_cast<int64_t>(operation_id);
    }

    for (size_t index = path.size() - 1; index-- > 0;) {
        const VjWorkflowArgumentSpec parent_selector = make_selector(path[index]);
        const VjWorkflowArgumentSpec parent_base = path_bases[index];
        VjWorkflowArgumentSpec arguments[3] = {parent_base, parent_selector, current};
        VjWorkflowOperationId operation_id = VJ_WORKFLOW_INVALID_ID;
        if (!add_operation(selector_binding(path[index], true), 3, arguments,
                           VJ_WORKFLOW_EVALUATE_RESULT_JSON, &operation_id)) {
            return false;
        }
        current = VjWorkflowArgumentSpec{};
        current.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        current.integer_value = static_cast<int64_t>(operation_id);
    }
    binding->argument = current;
    return true;
}

bool lower_workflow_object_member_assignment(
    WorkflowLowering* lowering, const ASTExpr& assignment, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index) {
    if (lowering == nullptr || assignment.type != EXPR_ASSIGNMENT ||
        assignment.as.assign.op != ast_token_kind(TOKEN_ASSIGN) || assignment.as.assign.target == nullptr ||
        assignment.as.assign.value == nullptr ||
        (assignment.as.assign.target->type != EXPR_MEMBER &&
         assignment.as.assign.target->type != EXPR_INDEX)) {
        return false;
    }
    const ASTExpr* target = assignment.as.assign.target;
    const bool dynamic_key = target->type == EXPR_INDEX;
    const ASTExpr* object = dynamic_key ? target->as.index.array : target->as.member.object;
    if (object == nullptr || object->type != EXPR_IDENTIFIER ||
        (!dynamic_key && (target->as.member.member == nullptr ||
                          target->as.member.member_length == 0)) ||
        (dynamic_key && (target->as.index.index == nullptr ||
                         target->as.index.index->type != EXPR_IDENTIFIER))) {
        return false;
    }

    WorkflowLowering::LocalBinding* binding = nullptr;
    for (auto it = lowering->local_bindings.rbegin(); it != lowering->local_bindings.rend(); ++it) {
        if (it->name_length == object->as.identifier.length &&
            std::memcmp(it->name, object->as.identifier.name, it->name_length) == 0) {
            binding = &*it;
            break;
        }
    }
    if (binding == nullptr || !binding->is_mutable ||
        (binding->argument.kind != VJ_WORKFLOW_ARGUMENT_JSON &&
         binding->argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT)) {
        return false;
    }

    std::vector<std::string> argument_strings;
    VjWorkflowArgumentSpec base{};
    if (!native_workflow_argument(
            object, &base, &argument_strings, lowering->iteration_item_name,
            lowering->iteration_item_name_length, &lowering->inputs, lowering, statement,
            block_id, statement_index)) {
        return false;
    }
    VjWorkflowArgumentSpec key{};
    if (dynamic_key) {
        if (!native_workflow_argument(
                target->as.index.index, &key, &argument_strings,
                lowering->iteration_item_name, lowering->iteration_item_name_length,
                &lowering->inputs, lowering, statement, block_id, statement_index) ||
            key.kind != VJ_WORKFLOW_ARGUMENT_INPUT || key.input_type_name == nullptr ||
            key.input_type_name_length != 6 ||
            std::memcmp(key.input_type_name, "string", 6) != 0) {
            return false;
        }
    } else {
        key.kind = VJ_WORKFLOW_ARGUMENT_STRING;
        argument_strings.emplace_back(target->as.member.member, target->as.member.member_length);
        key.string_value = argument_strings.back().c_str();
        key.string_length = argument_strings.back().size();
    }
    VjWorkflowArgumentSpec value{};
    if (!native_workflow_argument(
            assignment.as.assign.value, &value, &argument_strings,
            lowering->iteration_item_name, lowering->iteration_item_name_length,
            &lowering->inputs, lowering, statement, block_id, statement_index)) {
        return false;
    }
    if (!workflow_mutable_aggregate_assignment_value_supported(value)) return false;

    std::vector<VjWorkflowArgumentSpec> arguments = {base, key, value};
    for (std::string& text : argument_strings) {
        lowering->local_argument_storage.push_back(std::move(text));
    }
    size_t string_index = 0;
    auto rebind_string = [&](VjWorkflowArgumentSpec* argument) {
        if (argument->kind != VJ_WORKFLOW_ARGUMENT_STRING &&
            argument->kind != VJ_WORKFLOW_ARGUMENT_JSON) return;
        const std::string& stored = lowering->local_argument_storage[
            lowering->local_argument_storage.size() - argument_strings.size() + string_index++];
        argument->string_value = stored.c_str();
        argument->string_length = stored.size();
    };
    for (VjWorkflowArgumentSpec& argument : arguments) rebind_string(&argument);

    constexpr const char* binding_name = "__vj.workflow.object.member.set";
    lowering->expression_binding_storage.emplace_back(binding_name);
    const std::string& stable_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId operation_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec operation{
        operation_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binding.c_str(), stable_binding.size(),
        VJ_WORKFLOW_EVALUATE_RESULT_JSON, arguments.data(), arguments.size(),
        0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, operation_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    binding->argument = VjWorkflowArgumentSpec{};
    binding->argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    binding->argument.integer_value = static_cast<int64_t>(operation_id);
    return true;
}

bool lower_workflow_array_index_compound_assignment(
    WorkflowLowering* lowering, const ASTExpr& assignment, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index) {
    if (lowering == nullptr || assignment.type != EXPR_ASSIGNMENT ||
        assignment.as.assign.op == ast_token_kind(TOKEN_ASSIGN) || assignment.as.assign.target == nullptr ||
        assignment.as.assign.value == nullptr ||
        assignment.as.assign.target->type != EXPR_INDEX) {
        return false;
    }
    const ASTExpr* target = assignment.as.assign.target;
    if (target->as.index.array == nullptr ||
        target->as.index.array->type != EXPR_IDENTIFIER ||
        target->as.index.index == nullptr) {
        return false;
    }
    const ASTExpr* array = target->as.index.array;
    const ASTExpr* index_expression = target->as.index.index;
    const char* operation_name = nullptr;
    switch (assignment.as.assign.op) {
        case ast_token_kind(TOKEN_PLUS_ASSIGN): operation_name = "add"; break;
        case ast_token_kind(TOKEN_MINUS_ASSIGN): operation_name = "sub"; break;
        case ast_token_kind(TOKEN_STAR_ASSIGN): operation_name = "mul"; break;
        case ast_token_kind(TOKEN_SLASH_ASSIGN): operation_name = "div"; break;
        case ast_token_kind(TOKEN_MODULO_ASSIGN): operation_name = "mod"; break;
        default: return false;
    }

    WorkflowLowering::LocalBinding* binding = nullptr;
    for (auto it = lowering->local_bindings.rbegin(); it != lowering->local_bindings.rend(); ++it) {
        if (it->name_length == array->as.identifier.length &&
            std::memcmp(it->name, array->as.identifier.name, it->name_length) == 0) {
            binding = &*it;
            break;
        }
    }
    if (binding == nullptr || !binding->is_mutable ||
        (binding->argument.kind != VJ_WORKFLOW_ARGUMENT_JSON &&
         binding->argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT)) {
        return false;
    }

    std::vector<std::string> argument_strings;
    VjWorkflowArgumentSpec base{};
    if (!native_workflow_argument(
            array, &base, &argument_strings, lowering->iteration_item_name,
            lowering->iteration_item_name_length, &lowering->inputs, lowering, statement,
            block_id, statement_index)) {
        return false;
    }
    VjWorkflowArgumentSpec index{};
    if (index_expression->type == EXPR_INTEGER) {
        if (index_expression->as.integer_lit.requires_unary_minus ||
            index_expression->as.integer_lit.value < 0) {
            return false;
        }
        index.kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        index.integer_value = index_expression->as.integer_lit.value;
    } else {
        if (index_expression->type != EXPR_IDENTIFIER ||
            !native_workflow_argument(
                index_expression, &index, &argument_strings,
                lowering->iteration_item_name, lowering->iteration_item_name_length,
                &lowering->inputs, lowering, statement, block_id, statement_index) ||
            index.kind != VJ_WORKFLOW_ARGUMENT_INPUT || index.input_type_name == nullptr ||
            index.input_type_name_length != 3 ||
            std::memcmp(index.input_type_name, "int", 3) != 0) {
            return false;
        }
    }
    VjWorkflowArgumentSpec rhs{};
    if (!native_workflow_argument(
            assignment.as.assign.value, &rhs, &argument_strings,
            lowering->iteration_item_name, lowering->iteration_item_name_length,
            &lowering->inputs, lowering, statement, block_id, statement_index)) {
        return false;
    }
    const WorkflowBinaryValueKind rhs_kind = workflow_binary_value_kind(rhs, lowering->workflow);
    const VjWorkflowEvaluateResultKind result_kind =
        rhs_kind == WorkflowBinaryValueKind::Integer
            ? VJ_WORKFLOW_EVALUATE_RESULT_INTEGER
            : rhs_kind == WorkflowBinaryValueKind::Float
                ? VJ_WORKFLOW_EVALUATE_RESULT_FLOAT
                : VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
    if (result_kind == VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN) return false;

    for (std::string& text : argument_strings) {
        lowering->local_argument_storage.push_back(std::move(text));
    }
    size_t string_index = 0;
    auto rebind_string = [&](VjWorkflowArgumentSpec* argument) {
        if (argument->kind != VJ_WORKFLOW_ARGUMENT_STRING &&
            argument->kind != VJ_WORKFLOW_ARGUMENT_JSON) return;
        const std::string& stored = lowering->local_argument_storage[
            lowering->local_argument_storage.size() - argument_strings.size() + string_index++];
        argument->string_value = stored.c_str();
        argument->string_length = stored.size();
    };
    rebind_string(&base);
    rebind_string(&rhs);

    VjWorkflowArgumentSpec getter_arguments[2] = {base, index};
    constexpr const char* getter_binding = "__vj.workflow.array.index.get";
    lowering->expression_binding_storage.emplace_back(getter_binding);
    const std::string& stable_getter_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId getter_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec getter{
        getter_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_getter_binding.c_str(), stable_getter_binding.size(), result_kind,
        getter_arguments, 2, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &getter);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, getter_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }

    VjWorkflowArgumentSpec current{};
    current.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    current.integer_value = static_cast<int64_t>(getter_id);
    VjWorkflowArgumentSpec binary_arguments[2] = {current, rhs};
    std::string binary_binding =
        result_kind == VJ_WORKFLOW_EVALUATE_RESULT_INTEGER
            ? "__vj.workflow.binary.int." : "__vj.workflow.binary.float.";
    binary_binding.append(operation_name);
    lowering->expression_binding_storage.push_back(std::move(binary_binding));
    const std::string& stable_binary_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId binary_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec binary{
        binary_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binary_binding.c_str(), stable_binary_binding.size(), result_kind,
        binary_arguments, 2, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    error = vj_workflow_ir_add_operation(lowering->workflow, &binary);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, binary_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }

    VjWorkflowArgumentSpec setter_result{};
    setter_result.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    setter_result.integer_value = static_cast<int64_t>(binary_id);
    VjWorkflowArgumentSpec setter_arguments[3] = {base, index, setter_result};
    constexpr const char* setter_binding = "__vj.workflow.array.index.set";
    lowering->expression_binding_storage.emplace_back(setter_binding);
    const std::string& stable_setter_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId setter_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec setter{
        setter_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_setter_binding.c_str(), stable_setter_binding.size(),
        VJ_WORKFLOW_EVALUATE_RESULT_JSON, setter_arguments, 3,
        0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    error = vj_workflow_ir_add_operation(lowering->workflow, &setter);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, setter_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    binding->argument = VjWorkflowArgumentSpec{};
    binding->argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    binding->argument.integer_value = static_cast<int64_t>(setter_id);
    return true;
}

bool lower_workflow_array_index_assignment(
    WorkflowLowering* lowering, const ASTExpr& assignment, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index) {
    if (lowering == nullptr || assignment.type != EXPR_ASSIGNMENT ||
        assignment.as.assign.op != ast_token_kind(TOKEN_ASSIGN) || assignment.as.assign.target == nullptr ||
        assignment.as.assign.value == nullptr ||
        assignment.as.assign.target->type != EXPR_INDEX) {
        return false;
    }
    const ASTExpr* target = assignment.as.assign.target;
    if (target->as.index.array == nullptr ||
        target->as.index.array->type != EXPR_IDENTIFIER ||
        target->as.index.index == nullptr) {
        return false;
    }
    const ASTExpr* array = target->as.index.array;
    const ASTExpr* index_expression = target->as.index.index;

    WorkflowLowering::LocalBinding* binding = nullptr;
    for (auto it = lowering->local_bindings.rbegin(); it != lowering->local_bindings.rend(); ++it) {
        if (it->name_length == array->as.identifier.length &&
            std::memcmp(it->name, array->as.identifier.name, it->name_length) == 0) {
            binding = &*it;
            break;
        }
    }
    if (binding == nullptr || !binding->is_mutable ||
        (binding->argument.kind != VJ_WORKFLOW_ARGUMENT_JSON &&
         binding->argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT)) {
        return false;
    }

    std::vector<std::string> argument_strings;
    VjWorkflowArgumentSpec base{};
    if (!native_workflow_argument(
            array, &base, &argument_strings, lowering->iteration_item_name,
            lowering->iteration_item_name_length, &lowering->inputs, lowering, statement,
            block_id, statement_index)) {
        return false;
    }
    VjWorkflowArgumentSpec index{};
    if (index_expression->type == EXPR_INTEGER) {
        if (index_expression->as.integer_lit.requires_unary_minus ||
            index_expression->as.integer_lit.value < 0) {
            return false;
        }
        index.kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        index.integer_value = index_expression->as.integer_lit.value;
    } else {
        if (index_expression->type != EXPR_IDENTIFIER ||
            !native_workflow_argument(
                index_expression, &index, &argument_strings,
                lowering->iteration_item_name, lowering->iteration_item_name_length,
                &lowering->inputs, lowering, statement, block_id, statement_index) ||
            index.kind != VJ_WORKFLOW_ARGUMENT_INPUT || index.input_type_name == nullptr ||
            index.input_type_name_length != 3 ||
            std::memcmp(index.input_type_name, "int", 3) != 0) {
            return false;
        }
    }
    VjWorkflowArgumentSpec value{};
    if (!native_workflow_argument(
            assignment.as.assign.value, &value, &argument_strings,
            lowering->iteration_item_name, lowering->iteration_item_name_length,
            &lowering->inputs, lowering, statement, block_id, statement_index) ||
        !workflow_mutable_aggregate_assignment_value_supported(value)) {
        return false;
    }

    std::vector<VjWorkflowArgumentSpec> arguments = {base, index, value};
    for (std::string& text : argument_strings) {
        lowering->local_argument_storage.push_back(std::move(text));
    }
    size_t string_index = 0;
    for (VjWorkflowArgumentSpec& argument : arguments) {
        if (argument.kind != VJ_WORKFLOW_ARGUMENT_STRING &&
            argument.kind != VJ_WORKFLOW_ARGUMENT_JSON) continue;
        const std::string& stored = lowering->local_argument_storage[
            lowering->local_argument_storage.size() - argument_strings.size() + string_index++];
        argument.string_value = stored.c_str();
        argument.string_length = stored.size();
    }

    constexpr const char* binding_name = "__vj.workflow.array.index.set";
    lowering->expression_binding_storage.emplace_back(binding_name);
    const std::string& stable_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId operation_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec operation{
        operation_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binding.c_str(), stable_binding.size(),
        VJ_WORKFLOW_EVALUATE_RESULT_JSON, arguments.data(), arguments.size(),
        0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, operation_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    binding->argument = VjWorkflowArgumentSpec{};
    binding->argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    binding->argument.integer_value = static_cast<int64_t>(operation_id);
    return true;
}

bool lower_workflow_int_to_float_argument(
    WorkflowLowering* lowering, const VjWorkflowArgumentSpec& operand,
    const ASTStmt* statement, VjWorkflowBlockId block_id, size_t statement_index,
    VjWorkflowArgumentSpec* out_argument) {
    if (lowering == nullptr || out_argument == nullptr ||
        workflow_binary_value_kind(operand, lowering->workflow) !=
            WorkflowBinaryValueKind::Integer) {
        return false;
    }
    constexpr const char* binding = "__vj.workflow.cast.int_to_float";
    lowering->expression_binding_storage.emplace_back(binding);
    const std::string& stable_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId evaluator_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec evaluator{
        evaluator_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binding.c_str(), stable_binding.size(), 0, &operand, 1, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &evaluator);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, evaluator_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    out_argument->integer_value = static_cast<int64_t>(evaluator_id);
    return true;
}

bool lower_workflow_ternary_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_TERNARY ||
        expression->as.ternary.condition == nullptr || expression->as.ternary.then_expr == nullptr ||
        expression->as.ternary.else_expr == nullptr || out_argument == nullptr ||
        out_strings == nullptr) return false;

    VjWorkflowArgumentSpec arguments[3]{};
    const ASTExpr* sources[3] = {
        expression->as.ternary.condition,
        expression->as.ternary.then_expr,
        expression->as.ternary.else_expr,
    };
    for (size_t index = 0; index < 3; ++index) {
        if (!native_workflow_argument(
                sources[index], &arguments[index], out_strings, iteration_item_name,
                iteration_item_name_length, inputs, lowering, statement, block_id,
                statement_index)) return false;
    }
    if (workflow_binary_value_kind(arguments[0], lowering->workflow) !=
        WorkflowBinaryValueKind::Boolean) return false;

    WorkflowBinaryValueKind then_kind =
        workflow_binary_value_kind(arguments[1], lowering->workflow);
    WorkflowBinaryValueKind else_kind =
        workflow_binary_value_kind(arguments[2], lowering->workflow);
    const bool mixed_numeric =
        (then_kind == WorkflowBinaryValueKind::Integer &&
         else_kind == WorkflowBinaryValueKind::Float) ||
        (then_kind == WorkflowBinaryValueKind::Float &&
         else_kind == WorkflowBinaryValueKind::Integer);
    if (mixed_numeric) {
        if (then_kind == WorkflowBinaryValueKind::Integer &&
            !lower_workflow_int_to_float_argument(
                lowering, arguments[1], statement, block_id, statement_index, &arguments[1])) {
            return false;
        }
        if (else_kind == WorkflowBinaryValueKind::Integer &&
            !lower_workflow_int_to_float_argument(
                lowering, arguments[2], statement, block_id, statement_index, &arguments[2])) {
            return false;
        }
        then_kind = WorkflowBinaryValueKind::Float;
        else_kind = WorkflowBinaryValueKind::Float;
    }
    if (then_kind == WorkflowBinaryValueKind::Invalid || then_kind != else_kind) return false;

    const char* type_name = nullptr;
    switch (then_kind) {
        case WorkflowBinaryValueKind::Integer: type_name = "int"; break;
        case WorkflowBinaryValueKind::Float: type_name = "float"; break;
        case WorkflowBinaryValueKind::Boolean: type_name = "bool"; break;
        case WorkflowBinaryValueKind::String: type_name = "string"; break;
        case WorkflowBinaryValueKind::Null: type_name = "null"; break;
        case WorkflowBinaryValueKind::Json: type_name = "any"; break;
        default: return false;
    }
    std::string binding = "__vj.workflow.ternary.";
    binding.append(type_name);
    lowering->expression_binding_storage.push_back(std::move(binding));
    const std::string& stable_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId evaluator_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec evaluator{
        evaluator_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binding.c_str(), stable_binding.size(), 0, arguments, 3, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &evaluator);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, evaluator_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    out_argument->integer_value = static_cast<int64_t>(evaluator_id);
    return true;
}

bool lower_workflow_binary_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_BINARY ||
        expression->as.binary.left == nullptr || expression->as.binary.right == nullptr ||
        out_argument == nullptr || out_strings == nullptr) return false;

    const char* operation_name = nullptr;
    switch (expression->as.binary.op) {
        case ast_token_kind(TOKEN_PLUS): operation_name = "add"; break;
        case ast_token_kind(TOKEN_MINUS): operation_name = "sub"; break;
        case ast_token_kind(TOKEN_STAR): operation_name = "mul"; break;
        case ast_token_kind(TOKEN_SLASH): operation_name = "div"; break;
        case ast_token_kind(TOKEN_MODULO): operation_name = "mod"; break;
        case ast_token_kind(TOKEN_AND): operation_name = "and"; break;
        case ast_token_kind(TOKEN_OR): operation_name = "or"; break;
        case ast_token_kind(TOKEN_EQUAL): operation_name = "eq"; break;
        case ast_token_kind(TOKEN_NOT_EQUAL): operation_name = "ne"; break;
        case ast_token_kind(TOKEN_LESS): operation_name = "lt"; break;
        case ast_token_kind(TOKEN_LESS_EQUAL): operation_name = "le"; break;
        case ast_token_kind(TOKEN_GREATER): operation_name = "gt"; break;
        case ast_token_kind(TOKEN_GREATER_EQUAL): operation_name = "ge"; break;
        default: return false;
    }

    VjWorkflowArgumentSpec operands[2]{};
    const ASTExpr* sources[2] = {
        expression->as.binary.left, expression->as.binary.right};
    for (size_t index = 0; index < 2; ++index) {
        if (!native_workflow_argument(
                sources[index], &operands[index], out_strings, iteration_item_name,
                iteration_item_name_length, inputs, lowering, statement, block_id,
                statement_index)) return false;
        const WorkflowBinaryValueKind kind =
            workflow_binary_value_kind(operands[index], lowering->workflow);
        if (kind == WorkflowBinaryValueKind::Invalid) return false;
    }

    WorkflowBinaryValueKind kind =
        workflow_binary_value_kind(operands[0], lowering->workflow);
    WorkflowBinaryValueKind right_kind =
        workflow_binary_value_kind(operands[1], lowering->workflow);
    const ASTTokenKind binary_op = expression->as.binary.op;
    const ASTTokenKind canonical_binary_op = binary_op;
    const bool arithmetic = canonical_binary_op == ast_token_kind(TOKEN_PLUS) ||
                            canonical_binary_op == ast_token_kind(TOKEN_MINUS) ||
                            canonical_binary_op == ast_token_kind(TOKEN_STAR) ||
                            canonical_binary_op == ast_token_kind(TOKEN_SLASH) ||
                            canonical_binary_op == ast_token_kind(TOKEN_MODULO);
    const bool integer_ordering = canonical_binary_op == ast_token_kind(TOKEN_LESS) ||
                                  canonical_binary_op == ast_token_kind(TOKEN_LESS_EQUAL) ||
                                  canonical_binary_op == ast_token_kind(TOKEN_GREATER) ||
                                  canonical_binary_op == ast_token_kind(TOKEN_GREATER_EQUAL);
    if (arithmetic && kind != right_kind &&
        ((kind == WorkflowBinaryValueKind::Integer &&
          right_kind == WorkflowBinaryValueKind::Float) ||
         (kind == WorkflowBinaryValueKind::Float &&
          right_kind == WorkflowBinaryValueKind::Integer))) {
        if (kind == WorkflowBinaryValueKind::Integer &&
            !lower_workflow_int_to_float_argument(
                lowering, operands[0], statement, block_id, statement_index, &operands[0])) {
            return false;
        }
        if (right_kind == WorkflowBinaryValueKind::Integer &&
            !lower_workflow_int_to_float_argument(
                lowering, operands[1], statement, block_id, statement_index, &operands[1])) {
            return false;
        }
        kind = WorkflowBinaryValueKind::Float;
        right_kind = WorkflowBinaryValueKind::Float;
    }
    if (right_kind != kind) return false;
    if (integer_ordering && kind != WorkflowBinaryValueKind::Integer) return false;
    if (binary_op == ast_token_kind(TOKEN_MODULO) &&
        kind != WorkflowBinaryValueKind::Integer &&
        kind != WorkflowBinaryValueKind::Float) {
        return false;
    }
    if ((binary_op == ast_token_kind(TOKEN_AND) || binary_op == ast_token_kind(TOKEN_OR)) &&
        kind != WorkflowBinaryValueKind::Boolean) {
        return false;
    }
    const bool json_equality = binary_op == ast_token_kind(TOKEN_EQUAL) ||
                               binary_op == ast_token_kind(TOKEN_NOT_EQUAL);
    if (json_equality && (kind != WorkflowBinaryValueKind::Json ||
                          right_kind != WorkflowBinaryValueKind::Json)) {
        return false;
    }
    std::string binding;
    if (json_equality) {
        binding = "__vj.workflow.binary.json.";
    } else if (integer_ordering) {
        binding = "__vj.workflow.binary.int.";
    } else if (kind == WorkflowBinaryValueKind::Float) {
        binding = "__vj.workflow.binary.float.";
    } else if (kind == WorkflowBinaryValueKind::Boolean) {
        binding = "__vj.workflow.binary.bool.";
    } else {
        binding = "__vj.workflow.binary.int.";
    }
    binding.append(operation_name);
    lowering->expression_binding_storage.push_back(std::move(binding));
    const std::string& stable_binding = lowering->expression_binding_storage.back();
    const VjWorkflowSourceLocation source = statement != nullptr
        ? source_anchor(statement) : VjWorkflowSourceLocation{0, 0, 0, 0};
    const VjWorkflowOperationId evaluator_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec evaluator{
        evaluator_id, VJ_WORKFLOW_OPERATION_EVALUATE, source,
        stable_binding.c_str(), stable_binding.size(), 0, operands, 2, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &evaluator);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, evaluator_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    out_argument->integer_value = static_cast<int64_t>(evaluator_id);
    return true;
}

bool lower_workflow_boolean_not_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_UNARY ||
        expression->as.unary.op != ast_token_kind(TOKEN_NOT) || !expression->as.unary.prefix ||
        expression->as.unary.operand == nullptr || out_argument == nullptr ||
        out_strings == nullptr) return false;

    VjWorkflowArgumentSpec operand{};
    if (!native_workflow_argument(
            expression->as.unary.operand, &operand, out_strings, iteration_item_name,
            iteration_item_name_length, inputs, lowering, statement, block_id, statement_index) ||
        workflow_binary_value_kind(operand, lowering->workflow) !=
            WorkflowBinaryValueKind::Boolean) {
        return false;
    }

    constexpr const char* binding = "__vj.workflow.unary.bool.not";
    lowering->expression_binding_storage.emplace_back(binding);
    const std::string& stable_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId evaluator_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec evaluator{
        evaluator_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binding.c_str(), stable_binding.size(), 0, &operand, 1, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &evaluator);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, evaluator_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    out_argument->integer_value = static_cast<int64_t>(evaluator_id);
    return true;
}

bool lower_workflow_numeric_negation_expression(
    WorkflowLowering* lowering, const ASTExpr* expression, const ASTStmt* statement,
    VjWorkflowBlockId block_id, size_t statement_index, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const char* iteration_item_name,
    size_t iteration_item_name_length,
    const std::vector<WorkflowLowering::InputBinding>* inputs) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_UNARY ||
        expression->as.unary.op != ast_token_kind(TOKEN_MINUS) || !expression->as.unary.prefix ||
        expression->as.unary.operand == nullptr || out_argument == nullptr ||
        out_strings == nullptr) return false;

    VjWorkflowArgumentSpec operand{};
    if (!native_workflow_argument(
            expression->as.unary.operand, &operand, out_strings, iteration_item_name,
            iteration_item_name_length, inputs, lowering, statement, block_id, statement_index)) {
        return false;
    }
    const WorkflowBinaryValueKind kind = workflow_binary_value_kind(operand, lowering->workflow);
    const char* binding = nullptr;
    if (kind == WorkflowBinaryValueKind::Integer) {
        binding = "__vj.workflow.unary.int.neg";
    } else if (kind == WorkflowBinaryValueKind::Float) {
        binding = "__vj.workflow.unary.float.neg";
    } else {
        return false;
    }
    lowering->expression_binding_storage.emplace_back(binding);
    const std::string& stable_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationId evaluator_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec evaluator{
        evaluator_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        stable_binding.c_str(), stable_binding.size(), 0, &operand, 1, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &evaluator);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, evaluator_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    out_argument->integer_value = static_cast<int64_t>(evaluator_id);
    return true;
}

bool native_activity_arguments(const ASTExpr* expression,
                               std::vector<VjWorkflowArgumentSpec>* out_arguments,
                               std::vector<std::string>* out_strings,
                               const char* iteration_item_name,
                               size_t iteration_item_name_length,
                               const std::vector<WorkflowLowering::InputBinding>* inputs,
                               WorkflowLowering* lowering) {
    if (expression == nullptr || out_arguments == nullptr || out_strings == nullptr) return false;
    if (expression->type != EXPR_CALL) return true;
    const ASTCallExpr& call = expression->as.call;
    for (size_t index = 0; index < call.arg_count; ++index) {
        VjWorkflowArgumentSpec spec{};
        if (!native_workflow_argument(call.arguments[index], &spec, out_strings,
                                      iteration_item_name, iteration_item_name_length,
                                      inputs, lowering)) {
            return false;
        }
        out_arguments->push_back(spec);
    }
    return true;
}

void append_json_string(const char* text, size_t length, std::string* output) {
    output->push_back('"');
    for (size_t index = 0; index < length; ++index) {
        const unsigned char character = static_cast<unsigned char>(text[index]);
        switch (character) {
            case '"': output->append("\\\""); break;
            case '\\': output->append("\\\\"); break;
            case '\b': output->append("\\b"); break;
            case '\f': output->append("\\f"); break;
            case '\n': output->append("\\n"); break;
            case '\r': output->append("\\r"); break;
            case '\t': output->append("\\t"); break;
            default:
                if (character < 0x20U) {
                    char escaped[7];
                    std::snprintf(escaped, sizeof(escaped), "\\u%04x", character);
                    output->append(escaped);
                } else {
                    output->push_back(static_cast<char>(character));
                }
                break;
        }
    }
    output->push_back('"');
}

bool append_workflow_json_literal(const ASTExpr* expression, std::string* output) {
    if (expression == nullptr || output == nullptr) return false;
    switch (expression->type) {
        case EXPR_INTEGER: {
            char buffer[64];
            int written = std::snprintf(buffer, sizeof(buffer), "%lld",
                                        static_cast<long long>(expression->as.integer_lit.value));
            if (expression->as.integer_lit.requires_unary_minus) {
                if (expression->as.integer_lit.value == INT64_MIN) return false;
                written = std::snprintf(buffer, sizeof(buffer), "-%lld",
                                        static_cast<long long>(expression->as.integer_lit.value));
            }
            if (written < 0 || static_cast<size_t>(written) >= sizeof(buffer)) return false;
            output->append(buffer, static_cast<size_t>(written));
            return true;
        }
        case EXPR_FLOAT: {
            char buffer[128];
            const int written = std::snprintf(buffer, sizeof(buffer), "%.17g",
                                              expression->as.float_lit.value);
            if (written < 0 || static_cast<size_t>(written) >= sizeof(buffer)) return false;
            output->append(buffer, static_cast<size_t>(written));
            return true;
        }
        case EXPR_BOOL:
            output->append(expression->as.bool_lit.value ? "true" : "false");
            return true;
        case EXPR_NULL:
            output->append("null");
            return true;
        case EXPR_STRING:
            append_json_string(expression->as.string_lit.value,
                               expression->as.string_lit.length, output);
            return true;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            output->push_back('[');
            for (size_t index = 0; index < expression->as.array.count; ++index) {
                if (expression->as.array.is_spread != nullptr &&
                    expression->as.array.is_spread[index]) return false;
                if (index != 0) output->push_back(',');
                if (!append_workflow_json_literal(expression->as.array.elements[index], output)) {
                    return false;
                }
            }
            output->push_back(']');
            return true;
        case EXPR_OBJECT:
            output->push_back('{');
            for (size_t index = 0; index < expression->as.object_lit.field_count; ++index) {
                const ASTStructField& field = expression->as.object_lit.fields[index];
                if (field.is_spread || field.name == nullptr) return false;
                for (size_t prior = 0; prior < index; ++prior) {
                    const ASTStructField& previous = expression->as.object_lit.fields[prior];
                    if (previous.name != nullptr && previous.name_length == field.name_length &&
                        std::memcmp(previous.name, field.name, field.name_length) == 0) return false;
                }
                if (index != 0) output->push_back(',');
                append_json_string(field.name, field.name_length, output);
                output->push_back(':');
                if (!append_workflow_json_literal(field.value, output)) return false;
            }
            output->push_back('}');
            return true;
        case EXPR_STRUCT:
            // A typed struct literal crossing a workflow host boundary has the
            // same canonical JSON representation as an object literal. Semantic
            // analysis has already validated the named type and every field;
            // the workflow ABI intentionally carries the value, not the source
            // type spelling.
            if (expression->as.struct_lit.type_name == nullptr ||
                expression->as.struct_lit.type_name_length == 0) return false;
            output->push_back('{');
            for (size_t index = 0; index < expression->as.struct_lit.field_count; ++index) {
                const ASTStructField& field = expression->as.struct_lit.fields[index];
                if (field.is_spread || field.name == nullptr || field.name_length == 0 ||
                    field.value == nullptr) return false;
                for (size_t prior = 0; prior < index; ++prior) {
                    const ASTStructField& previous = expression->as.struct_lit.fields[prior];
                    if (previous.name != nullptr && previous.name_length == field.name_length &&
                        std::memcmp(previous.name, field.name, field.name_length) == 0) {
                        return false;
                    }
                }
                if (index != 0) output->push_back(',');
                append_json_string(field.name, field.name_length, output);
                output->push_back(':');
                if (!append_workflow_json_literal(field.value, output)) return false;
            }
            output->push_back('}');
            return true;
        default:
            return false;
    }
}

bool native_workflow_output_argument(
    const ASTExpr* expression, VjWorkflowArgumentSpec* out_argument,
    std::vector<std::string>* out_strings, const std::vector<WorkflowLowering::InputBinding>* inputs,
    bool allow_json) {
    if (expression == nullptr || out_argument == nullptr || out_strings == nullptr) return false;
    VjWorkflowArgumentSpec spec{};
    switch (expression->type) {
        case EXPR_INTEGER:
            spec.kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
            spec.integer_value = expression->as.integer_lit.value;
            if (expression->as.integer_lit.requires_unary_minus) {
                if (spec.integer_value == INT64_MIN) return false;
                spec.integer_value = -spec.integer_value;
            }
            break;
        case EXPR_FLOAT:
            spec.kind = VJ_WORKFLOW_ARGUMENT_FLOAT;
            spec.float_value = expression->as.float_lit.value;
            break;
        case EXPR_BOOL:
            spec.kind = VJ_WORKFLOW_ARGUMENT_BOOLEAN;
            spec.boolean_value = expression->as.bool_lit.value;
            break;
        case EXPR_STRING:
            spec.kind = VJ_WORKFLOW_ARGUMENT_STRING;
            out_strings->emplace_back(expression->as.string_lit.value,
                                      expression->as.string_lit.length);
            spec.string_value = out_strings->back().c_str();
            spec.string_length = out_strings->back().size();
            break;
        case EXPR_NULL:
            spec.kind = VJ_WORKFLOW_ARGUMENT_NULL;
            break;
        case EXPR_IDENTIFIER:
            if (inputs != nullptr) {
                for (const WorkflowLowering::InputBinding& input : *inputs) {
                    if (input.name_length == expression->as.identifier.length &&
                        std::memcmp(input.name, expression->as.identifier.name,
                                    input.name_length) == 0) {
                        spec.kind = VJ_WORKFLOW_ARGUMENT_INPUT;
                        spec.string_value = input.name;
                        spec.string_length = input.name_length;
                        spec.input_type_name = input.source_type_name;
                        spec.input_type_name_length = input.source_type_name_length;
                        spec.canonical_input_type_name = input.type_name;
                        spec.canonical_input_type_name_length = input.type_name_length;
                        break;
                    }
                }
            }
            if (spec.kind == VJ_WORKFLOW_ARGUMENT_INVALID) return false;
            break;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
        case EXPR_STRUCT:
        case EXPR_OBJECT:
            if (!allow_json) return false;
            spec.kind = VJ_WORKFLOW_ARGUMENT_JSON;
            out_strings->emplace_back();
            if (!append_workflow_json_literal(expression, &out_strings->back())) return false;
            spec.string_value = out_strings->back().c_str();
            spec.string_length = out_strings->back().size();
            break;
        default:
            return false;
    }
    *out_argument = spec;
    return true;
}

bool workflow_sink_requires_runtime_lowering(const ASTExpr* expression) {
    if (expression == nullptr) return false;
    if (expression->type == EXPR_GROUPING) {
        return workflow_sink_requires_runtime_lowering(expression->as.grouping.expr);
    }
    if (expression->type == EXPR_MEMBER) {
        return workflow_sink_requires_runtime_lowering(expression->as.member.object);
    }
    if (expression->type == EXPR_INDEX) {
        return workflow_sink_requires_runtime_lowering(expression->as.index.array);
    }
    return expression->type == EXPR_CALL || expression->type == EXPR_BINARY ||
           expression->type == EXPR_UNARY || expression->type == EXPR_TERNARY;
}

bool workflow_local_literal_initializer(const ASTExpr* expression) {
    if (expression == nullptr) return false;
    if (expression->type == EXPR_GROUPING) {
        return workflow_local_literal_initializer(expression->as.grouping.expr);
    }
    switch (expression->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_BOOL:
        case EXPR_STRING:
        case EXPR_NULL:
        case EXPR_ARRAY:
        case EXPR_TUPLE:
        case EXPR_STRUCT:
        case EXPR_OBJECT:
            return true;
        default:
            return false;
    }
}

bool workflow_evaluator_has_workflow_result(const ASTFuncDecl* declaration,
                                            const ASTCallExpr* call);

bool workflow_mutable_local_initializer_allowed(const WorkflowLowering* lowering,
                                                const ASTExpr* expression) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_CALL ||
        expression->as.call.callee == nullptr ||
        expression->as.call.callee->type != EXPR_IDENTIFIER) {
        return false;
    }
    const WorkflowFunctionResolution resolution = find_workflow_function(
        lowering, expression->as.call.callee->as.identifier.name,
        expression->as.call.callee->as.identifier.length);
    const ASTFuncDecl* declaration = resolution.declaration;
    return declaration != nullptr && declaration->body != nullptr &&
           workflow_evaluator_has_workflow_result(declaration, &expression->as.call);
}

bool lower_native_output(WorkflowLowering* lowering, const ASTStmt* statement,
                         VjWorkflowBlockId block_id, size_t statement_index) {
    if (lowering == nullptr || statement == nullptr || statement->type != STMT_RETURN ||
        (!statement->as.return_stmt.is_workflow_output &&
         !statement->as.return_stmt.is_workflow_publish &&
         !statement->as.return_stmt.is_workflow_artifact) ||
        statement->as.return_stmt.value == nullptr ||
        (lowering->scope_depth != 2 && lowering->choose_arm_depth == 0)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    std::vector<std::string> argument_strings;
    VjWorkflowArgumentSpec argument{};
    const ASTExpr* value = statement->as.return_stmt.value;
    // Use the full workflow argument lowering path for sinks as well as
    // Activities.  A member expression can be a runtime-resolved object
    // member even when it has no call/binary syntax that would otherwise
    // require runtime lowering.
    const bool lowered = native_workflow_argument(
        value, &argument, &argument_strings, lowering->iteration_item_name,
        lowering->iteration_item_name_length, &lowering->inputs, lowering, statement,
        block_id, statement_index);
    if (!lowered) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    if ((argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
         argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) && !argument_strings.empty()) {
        argument.string_value = argument_strings[0].c_str();
        argument.string_length = argument_strings[0].size();
    }
    const bool is_output = statement->as.return_stmt.is_workflow_output;
    const bool is_publish = statement->as.return_stmt.is_workflow_publish;
    const char* name = is_output ? statement->as.return_stmt.workflow_output_name
                                 : (is_publish ? statement->as.return_stmt.workflow_publish_name
                                               : statement->as.return_stmt.workflow_artifact_name);
    const size_t name_length = is_output ? statement->as.return_stmt.workflow_output_name_length
                                         : (is_publish ? statement->as.return_stmt.workflow_publish_name_length
                                                       : statement->as.return_stmt.workflow_artifact_name_length);
    if (name == nullptr || name_length == 0) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++,
        is_output ? VJ_WORKFLOW_OPERATION_OUTPUT
                  : (is_publish ? VJ_WORKFLOW_OPERATION_PUBLISH : VJ_WORKFLOW_OPERATION_ARTIFACT),
        source_anchor(statement), name, name_length, 0, &argument, 1, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, operation.id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    return true;
}

bool lower_native_compensation(WorkflowLowering* lowering, const ASTStmt* statement,
                               VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (lowering == nullptr || statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_COMPENSATE ||
        statement->as.block.count == 0) {
        if (lowering != nullptr) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                               VJ_WORKFLOW_IR_OK, statement_index);
        }
        return false;
    }
    const auto owner_it = lowering->last_activity_by_block.find(parent_block_id);
    if (owner_it == lowering->last_activity_by_block.end() ||
        owner_it->second == VJ_WORKFLOW_INVALID_ID) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_COMPENSATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowBlockId compensation_block = lowering->next_block_id++;
    VjWorkflowIrError error = vj_workflow_ir_add_block(lowering->workflow, compensation_block);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_add_child_block(lowering->workflow, owner_it->second,
                                               VJ_WORKFLOW_CHILD_COMPENSATION,
                                               compensation_block);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    lowering->last_activity_by_block.erase(parent_block_id);
    for (size_t index = 0; index < statement->as.block.count; ++index) {
        if (!lower_native_scope(lowering, statement->as.block.statements[index],
                                compensation_block, index)) return false;
    }
    return true;
}

bool workflow_evaluator_has_workflow_result(const ASTFuncDecl* declaration,
                                            const ASTCallExpr* call) {
    if (declaration == nullptr || call == nullptr) return false;
    // Generic helper evaluation uses the same emitted function identity as the
    // ordinary VJ call path.  Require a complete explicit instantiation here so
    // the workflow lowering contract never invents a runtime type argument or
    // silently accepts an unresolved generic call.
    if (declaration->type_param_count != 0 &&
        call->type_arg_count != declaration->type_param_count) {
        return false;
    }
    std::string type_name;
    const ASTTypeExpr* result_type = declaration->return_type_expr;
    while (result_type != nullptr && result_type->kind == AST_TYPE_NULLABLE) {
        result_type = result_type->as.nullable.inner;
    }
    if (declaration->return_type_expr != nullptr) {
        if (!append_workflow_type_name(declaration->return_type_expr, &type_name)) {
            return false;
        }
    } else if (declaration->return_type != nullptr &&
               declaration->return_type_length != 0) {
        type_name.assign(declaration->return_type, declaration->return_type_length);
    } else {
        return false;
    }
    if (type_name == "void") return false;
    if (type_name == "int" || type_name == "float" || type_name == "bool" ||
        type_name == "string" || type_name == "null" || type_name == "any" ||
        type_name == "object") {
        return true;
    }
    if (result_type != nullptr) {
        return result_type->kind == AST_TYPE_ARRAY ||
               result_type->kind == AST_TYPE_APPLIED ||
               result_type->kind == AST_TYPE_NAMED ||
               result_type->kind == AST_TYPE_GENERIC_PARAM;
    }
    return false;
}

bool resolve_workflow_call_result_type(const WorkflowLowering* lowering,
                                       const WorkflowFunctionResolution& resolution,
                                       const ASTCallExpr* call,
                                       WorkflowResolvedType* out_type) {
    const ASTFuncDecl* declaration = resolution.declaration;
    if (lowering == nullptr || declaration == nullptr || call == nullptr || out_type == nullptr) {
        return false;
    }
    const ASTProgram* owner_program = resolution.owner_program != nullptr
        ? resolution.owner_program : lowering->program;
    const char* owner_path = resolution.owner_path != nullptr
        ? resolution.owner_path
        : (lowering->context != nullptr ? lowering->context->source_path : nullptr);
    if (declaration->return_type_expr == nullptr &&
        (declaration->return_type == nullptr || declaration->return_type_length == 0)) {
        return false;
    }
    if (declaration->type_param_count == 0) {
        if (declaration->return_type_expr != nullptr) {
            const std::vector<WorkflowTypeBinding> no_bindings;
            return resolve_workflow_type(
                declaration->return_type_expr, no_bindings, owner_program, owner_path,
                out_type);
        }
        out_type->kind = WorkflowResolvedTypeKind::Named;
        out_type->name.assign(declaration->return_type, declaration->return_type_length);
        out_type->arguments.clear();
        out_type->array_size = -1;
        out_type->scope_program = owner_program;
        out_type->scope_path = owner_path;
        return true;
    }
    if (call->type_arg_count != declaration->type_param_count || call->type_args == nullptr) {
        return false;
    }

    const char* source_path = lowering->context != nullptr
        ? lowering->context->source_path : nullptr;
    const std::vector<WorkflowTypeBinding> no_bindings;
    std::vector<WorkflowTypeBinding> bindings;
    bindings.reserve(declaration->type_param_count);
    for (size_t index = 0; index < declaration->type_param_count; ++index) {
        WorkflowResolvedType argument;
        if (!resolve_workflow_type(call->type_args[index], no_bindings, lowering->program,
                                   source_path, &argument)) {
            return false;
        }
        const ASTTypeParam& parameter = declaration->type_params[index];
        if (parameter.name == nullptr || parameter.name_length == 0) return false;
        bindings.push_back(WorkflowTypeBinding{
            std::string(parameter.name, parameter.name_length), std::move(argument)});
    }

    WorkflowResolvedType resolved_return;
    if (declaration->return_type_expr != nullptr) {
        if (!resolve_workflow_type(declaration->return_type_expr, bindings,
                                   owner_program, owner_path, &resolved_return)) {
            return false;
        }
    } else {
        resolved_return.kind = WorkflowResolvedTypeKind::Named;
        resolved_return.name.assign(declaration->return_type,
                                    declaration->return_type_length);
        resolved_return.scope_program = owner_program;
        resolved_return.scope_path = owner_path;
    }
    if ((resolved_return.kind != WorkflowResolvedTypeKind::Named &&
         resolved_return.kind != WorkflowResolvedTypeKind::Applied) ||
        resolved_return.name.empty()) {
        return false;
    }
    *out_type = std::move(resolved_return);
    return true;
}

bool resolve_workflow_declaration_result_type(
    const WorkflowLowering* lowering, const WorkflowFunctionResolution& resolution,
    WorkflowResolvedType* out_type) {
    const ASTFuncDecl* declaration = resolution.declaration;
    if (lowering == nullptr || declaration == nullptr || out_type == nullptr ||
        declaration->type_param_count != 0) {
        return false;
    }
    const ASTProgram* owner_program = resolution.owner_program != nullptr
        ? resolution.owner_program : lowering->program;
    const char* owner_path = resolution.owner_path != nullptr
        ? resolution.owner_path
        : (lowering->context != nullptr ? lowering->context->source_path : nullptr);
    if (declaration->return_type_expr != nullptr) {
        const std::vector<WorkflowTypeBinding> no_bindings;
        return resolve_workflow_type(declaration->return_type_expr, no_bindings,
                                     owner_program, owner_path, out_type);
    }
    if (declaration->return_type == nullptr || declaration->return_type_length == 0) {
        return false;
    }
    out_type->kind = WorkflowResolvedTypeKind::Named;
    out_type->name.assign(declaration->return_type, declaration->return_type_length);
    out_type->arguments.clear();
    out_type->array_size = -1;
    out_type->scope_program = owner_program;
    out_type->scope_path = owner_path;
    return true;
}

uint64_t workflow_evaluator_result_kind(const ASTFuncDecl* declaration,
                                        const ASTCallExpr* call) {
    if (declaration == nullptr || call == nullptr) {
        return VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
    }
    if (declaration->type_param_count == 0) {
        std::string return_type;
        const ASTTypeExpr* result_type = declaration->return_type_expr;
        if (result_type != nullptr &&
            (result_type->kind == AST_TYPE_PRIMITIVE || result_type->kind == AST_TYPE_NAMED) &&
            result_type->as.named.name != nullptr && result_type->as.named.length == 4 &&
            std::memcmp(result_type->as.named.name, "null", 4) == 0) {
            return VJ_WORKFLOW_EVALUATE_RESULT_NULL;
        }
        if (result_type == nullptr && declaration->return_type != nullptr &&
            declaration->return_type_length == 4 &&
            std::memcmp(declaration->return_type, "null", 4) == 0) {
            return VJ_WORKFLOW_EVALUATE_RESULT_NULL;
        }
        while (result_type != nullptr && result_type->kind == AST_TYPE_NULLABLE) {
            result_type = result_type->as.nullable.inner;
        }
        if (declaration->return_type_expr != nullptr &&
            append_workflow_type_name(declaration->return_type_expr, &return_type)) {
            if (return_type == "int") return VJ_WORKFLOW_EVALUATE_RESULT_INTEGER;
            if (return_type == "float") return VJ_WORKFLOW_EVALUATE_RESULT_FLOAT;
            if (return_type == "bool") return VJ_WORKFLOW_EVALUATE_RESULT_BOOLEAN;
            if (return_type == "string") return VJ_WORKFLOW_EVALUATE_RESULT_STRING;
            if (return_type == "any" || return_type == "object" ||
                (result_type != nullptr &&
                 (result_type->kind == AST_TYPE_ARRAY ||
                  result_type->kind == AST_TYPE_APPLIED ||
                  result_type->kind == AST_TYPE_NAMED))) {
                return VJ_WORKFLOW_EVALUATE_RESULT_JSON;
            }
        } else if (declaration->return_type != nullptr &&
                   declaration->return_type_length != 0 &&
                   ((declaration->return_type_length == 3 &&
                     std::memcmp(declaration->return_type, "int", 3) == 0))) {
            return VJ_WORKFLOW_EVALUATE_RESULT_INTEGER;
        } else if (declaration->return_type != nullptr &&
                   declaration->return_type_length != 0 &&
                   ((declaration->return_type_length == 5 &&
                     std::memcmp(declaration->return_type, "float", 5) == 0))) {
            return VJ_WORKFLOW_EVALUATE_RESULT_FLOAT;
        } else if (declaration->return_type != nullptr &&
                   declaration->return_type_length != 0 &&
                   ((declaration->return_type_length == 4 &&
                     std::memcmp(declaration->return_type, "bool", 4) == 0))) {
            return VJ_WORKFLOW_EVALUATE_RESULT_BOOLEAN;
        } else if (declaration->return_type != nullptr &&
                   declaration->return_type_length != 0 &&
                   ((declaration->return_type_length == 6 &&
                     std::memcmp(declaration->return_type, "string", 6) == 0))) {
            return VJ_WORKFLOW_EVALUATE_RESULT_STRING;
        } else if (declaration->return_type != nullptr &&
                   declaration->return_type_length != 0 &&
                   ((declaration->return_type_length == 3 &&
                     std::memcmp(declaration->return_type, "any", 3) == 0) ||
                    (declaration->return_type_length == 6 &&
                     std::memcmp(declaration->return_type, "object", 6) == 0))) {
            return VJ_WORKFLOW_EVALUATE_RESULT_JSON;
        }
        return VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
    }
    if (call->type_arg_count != declaration->type_param_count || call->type_args == nullptr) {
        return VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
    }
    const char* return_name = nullptr;
    size_t return_name_length = 0;
    if (declaration->return_type_expr != nullptr &&
        (declaration->return_type_expr->kind == AST_TYPE_GENERIC_PARAM ||
         declaration->return_type_expr->kind == AST_TYPE_NAMED)) {
        return_name = declaration->return_type_expr->as.named.name;
        return_name_length = declaration->return_type_expr->as.named.length;
    } else if (declaration->return_type != nullptr && declaration->return_type_length != 0) {
        return_name = declaration->return_type;
        return_name_length = declaration->return_type_length;
    }
    if (return_name == nullptr || return_name_length == 0) {
        return VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
    }
    for (size_t index = 0; index < declaration->type_param_count; ++index) {
        const ASTTypeParam& parameter = declaration->type_params[index];
        if (parameter.name_length == return_name_length &&
            std::memcmp(parameter.name, return_name, parameter.name_length) == 0) {
            const ASTTypeExpr* concrete = call->type_args[index];
            if (concrete != nullptr &&
                (concrete->kind == AST_TYPE_PRIMITIVE || concrete->kind == AST_TYPE_NAMED) &&
                concrete->as.named.name != nullptr) {
                const char* name = concrete->as.named.name;
                const size_t length = concrete->as.named.length;
                if (length == 3 && std::memcmp(name, "int", 3) == 0) {
                    return VJ_WORKFLOW_EVALUATE_RESULT_INTEGER;
                }
                if (length == 5 && std::memcmp(name, "float", 5) == 0) {
                    return VJ_WORKFLOW_EVALUATE_RESULT_FLOAT;
                }
                if (length == 4 && std::memcmp(name, "bool", 4) == 0) {
                    return VJ_WORKFLOW_EVALUATE_RESULT_BOOLEAN;
                }
                if (length == 6 && std::memcmp(name, "string", 6) == 0) {
                    return VJ_WORKFLOW_EVALUATE_RESULT_STRING;
                }
            }
            std::string concrete_name;
            if (concrete != nullptr && append_workflow_type_name(concrete, &concrete_name) &&
                (concrete_name == "any" || concrete_name == "object" ||
                 concrete->kind == AST_TYPE_NULLABLE ||
                 concrete->kind == AST_TYPE_ARRAY || concrete->kind == AST_TYPE_APPLIED ||
                 concrete->kind == AST_TYPE_NAMED)) {
                return VJ_WORKFLOW_EVALUATE_RESULT_JSON;
            }
            break;
        }
    }
    return VJ_WORKFLOW_EVALUATE_RESULT_UNKNOWN;
}

bool ensure_workflow_call_result_schema(WorkflowLowering* lowering,
                                        const WorkflowResolvedType& result_type) {
    if (lowering == nullptr) return false;
    size_t result_array_depth = 0;
    const WorkflowResolvedType* result_leaf = workflow_resolved_leaf(
        result_type, &result_array_depth);
    if (result_leaf == nullptr || result_leaf->name.empty()) return false;
    std::string result_type_name;
    std::string result_schema_name;
    if (!append_resolved_workflow_type(result_type, &result_type_name) ||
        !append_resolved_workflow_type(*result_leaf, &result_schema_name)) {
        return false;
    }
    const VjWorkflowInputTypeIdentity result_identity =
        vj_workflow_parse_input_type_identity(result_type_name.c_str(), result_type_name.size());
    if (result_identity.leaf != VjWorkflowInputLeafKind::Invalid) return true;
    return ensure_resolved_workflow_schema(
        lowering,
        result_leaf->scope_program != nullptr ? result_leaf->scope_program : lowering->program,
        result_leaf->scope_path != nullptr
            ? result_leaf->scope_path
            : (lowering->context != nullptr ? lowering->context->source_path : nullptr),
        result_type, result_schema_name, nullptr);
}

bool lower_member_result_argument(WorkflowLowering* lowering, const ASTExpr* expression,
                                  const ASTStmt* statement, VjWorkflowBlockId block_id,
                                  size_t statement_index,
                                  VjWorkflowArgumentSpec* out_argument) {
    if (lowering == nullptr || expression == nullptr || out_argument == nullptr) return false;
    const ASTExpr* call_expression = nullptr;
    std::string path;
    if (!append_member_result_path(expression, &call_expression, &path) ||
        call_expression == nullptr ||
        (call_expression->type != EXPR_CALL && call_expression->type != EXPR_IDENTIFIER) ||
        path.empty()) {
        return false;
    }
    VjWorkflowArgumentSpec result_argument{};
    WorkflowResolvedType result_type;
    std::string member_type;
    if (call_expression->type == EXPR_CALL) {
        std::string binding;
        if (!native_activity_binding(call_expression, &binding)) return false;
        const WorkflowFunctionResolution resolution = find_workflow_function(
            lowering, binding.c_str(), binding.size());
        const ASTFuncDecl* declaration = resolution.declaration;
        if (declaration == nullptr || declaration->is_activity || declaration->body == nullptr ||
            declaration->param_count != call_expression->as.call.arg_count ||
            !workflow_evaluator_has_workflow_result(declaration, &call_expression->as.call) ||
            !resolve_workflow_call_result_type(lowering, resolution,
                                               &call_expression->as.call, &result_type) ||
            !lower_runtime_call_argument(lowering, call_expression, statement, block_id,
                                          statement_index, &result_argument)) {
            return false;
        }
    } else if (!workflow_local_result_binding(lowering, call_expression, &result_argument,
                                              &result_type)) {
        return false;
    }
    std::string result_type_name;
    if (!append_resolved_workflow_type(result_type, &result_type_name)) return false;
    const VjWorkflowInputTypeIdentity result_identity =
        vj_workflow_parse_input_type_identity(result_type_name.data(), result_type_name.size());
    if (result_identity.leaf == VjWorkflowInputLeafKind::Object ||
        result_identity.leaf == VjWorkflowInputLeafKind::Any) {
        // A local MAP/REDUCE binding carries the same runtime JSON contract as
        // a direct evaluator result.  `object` and `any` intentionally do not
        // have source-declared fields, so static member reads are dynamically
        // typed rather than routed through named-schema lookup.
        member_type = "any";
    } else if (!ensure_workflow_call_result_schema(lowering, result_type) ||
               !workflow_resolved_schema_member_type(lowering, std::move(result_type), path,
                                                      &member_type)) {
        return false;
    }
    if (result_argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
        return false;
    }
    lowering->result_member_path_storage.push_back(path);
    lowering->result_member_type_storage.push_back(member_type);
    const std::string& stored_path = lowering->result_member_path_storage.back();
    const std::string& stored_type = lowering->result_member_type_storage.back();
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT;
    out_argument->integer_value = result_argument.integer_value;
    out_argument->member_path = stored_path.c_str();
    out_argument->member_path_length = stored_path.size();
    out_argument->member_type_name = stored_type.c_str();
    out_argument->member_type_name_length = stored_type.size();
    return true;
}

bool lower_runtime_call_argument(WorkflowLowering* lowering, const ASTExpr* expression,
                                 const ASTStmt* statement, VjWorkflowBlockId block_id,
                                 size_t statement_index,
                                 VjWorkflowArgumentSpec* out_argument) {
    if (lowering == nullptr || expression == nullptr || expression->type != EXPR_CALL ||
        statement == nullptr || out_argument == nullptr) {
        return false;
    }
    std::string binding;
    if (!native_activity_binding(expression, &binding)) return false;
    const WorkflowFunctionResolution resolution = find_workflow_function(
        lowering, binding.c_str(), binding.size());
    const ASTFuncDecl* declaration = resolution.declaration;
    if (declaration == nullptr || declaration->param_count != expression->as.call.arg_count ||
        (!declaration->is_activity && declaration->body == nullptr)) {
        return false;
    }

    // A returning Activity is a workflow operation with a result, not a
    // helper-language evaluator. Reuse the ordinary Activity lowering path so
    // its effect, signature, host-bound metadata, and argument ABI remain one
    // contract on both VM and native execution.
    if (declaration->is_activity) {
        if (declaration->return_type_expr == nullptr &&
            (declaration->return_type == nullptr || declaration->return_type_length == 0)) {
            return false;
        }
        std::string return_type;
        if (declaration->return_type_expr != nullptr) {
            if (!append_workflow_type_name(declaration->return_type_expr, &return_type)) {
                return false;
            }
        } else {
            return_type.assign(declaration->return_type, declaration->return_type_length);
        }
        if (return_type == "void") return false;

        ASTStmt activity_statement = *statement;
        activity_statement.type = STMT_EXPRESSION;
        activity_statement.as.expression.expr = const_cast<ASTExpr*>(expression);
        if (!lower_native_activity(lowering, &activity_statement, block_id, statement_index)) {
            return false;
        }
        const auto activity_it = lowering->last_activity_by_block.find(block_id);
        if (activity_it == lowering->last_activity_by_block.end()) return false;
        *out_argument = VjWorkflowArgumentSpec{};
        out_argument->kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        out_argument->integer_value = static_cast<int64_t>(activity_it->second);
        return true;
    }
    if (declaration->body == nullptr ||
        !workflow_evaluator_has_workflow_result(declaration, &expression->as.call)) {
        return false;
    }

    std::vector<VjWorkflowArgumentSpec> arguments;
    std::vector<std::string> argument_strings;
    const ASTCallExpr& call = expression->as.call;
    arguments.reserve(call.arg_count);
    for (size_t index = 0; index < call.arg_count; ++index) {
        const ASTExpr* argument_expression = call.arguments[index];
        VjWorkflowArgumentSpec argument{};
        const bool lowered = argument_expression != nullptr &&
            argument_expression->type == EXPR_CALL
            ? lower_runtime_call_argument(lowering, argument_expression, statement,
                                          block_id, statement_index, &argument)
            : native_workflow_argument(argument_expression, &argument, &argument_strings,
                                       lowering->iteration_item_name,
                                       lowering->iteration_item_name_length,
                                       &lowering->inputs, lowering, statement, block_id,
                                       statement_index);
        if (!lowered) return false;
        arguments.push_back(argument);
    }
    size_t string_index = 0;
    for (VjWorkflowArgumentSpec& argument : arguments) {
        if (argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
            argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            if (string_index < argument_strings.size()) {
                argument.string_value = argument_strings[string_index].c_str();
                argument.string_length = argument_strings[string_index].size();
                ++string_index;
            } else if (argument.string_value == nullptr) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
        }
    }
    const VjWorkflowOperationId evaluator_id = lowering->next_operation_id++;
    const VjWorkflowOperationSpec evaluator{
        evaluator_id, VJ_WORKFLOW_OPERATION_EVALUATE, source_anchor(statement),
        resolution.runtime_binding.c_str(), resolution.runtime_binding.size(),
        workflow_evaluator_result_kind(declaration, &call),
        arguments.empty() ? nullptr : arguments.data(), arguments.size(), 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &evaluator);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, evaluator_id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                           statement_index);
        return false;
    }
    *out_argument = VjWorkflowArgumentSpec{};
    out_argument->kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    out_argument->integer_value = static_cast<int64_t>(evaluator_id);
    return true;
}

bool lower_native_activity(WorkflowLowering* lowering, const ASTStmt* statement,
                           VjWorkflowBlockId block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_EXPRESSION) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_STATEMENT,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    if (statement->as.expression.expr == nullptr) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    std::string binding;
    std::vector<VjWorkflowArgumentSpec> arguments;
    std::vector<std::string> argument_strings;
    if (!native_activity_binding(statement->as.expression.expr, &binding)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const WorkflowFunctionResolution activity_resolution = find_workflow_function(
        lowering, binding.c_str(), binding.size());
    const ASTFuncDecl* declaration = activity_resolution.declaration;
    if (declaration == nullptr || !declaration->is_activity) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    if (statement->as.expression.expr->type == EXPR_CALL) {
        const ASTCallExpr& call = statement->as.expression.expr->as.call;
        arguments.reserve(call.arg_count);
        for (size_t index = 0; index < call.arg_count; ++index) {
            const ASTExpr* argument_expression = call.arguments[index];
            if (index < declaration->param_count &&
                !workflow_static_array_literal_matches_type(
                    declaration->params[index].type_expr, argument_expression)) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if (index < declaration->param_count && argument_expression != nullptr &&
                argument_expression->type == EXPR_IDENTIFIER) {
                VjWorkflowArgumentSpec local_argument{};
                WorkflowResolvedType source_type;
                WorkflowResolvedType target_type;
                const bool has_local_type = workflow_local_result_binding(
                    lowering, argument_expression, &local_argument, &source_type);
                const std::vector<WorkflowTypeBinding> no_bindings;
                const bool has_target_type = declaration->params[index].type_expr != nullptr &&
                    resolve_workflow_type(
                        declaration->params[index].type_expr, no_bindings, lowering->program,
                        lowering->context != nullptr ? lowering->context->source_path : nullptr,
                        &target_type);
                if (has_local_type && (!has_target_type ||
                    !workflow_resolved_type_assignable(target_type, source_type))) {
                    lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                       VJ_WORKFLOW_IR_OK, statement_index);
                    return false;
                }
            }
            VjWorkflowArgumentSpec argument{};
            const bool lowered = argument_expression != nullptr &&
                argument_expression->type == EXPR_CALL
                ? lower_runtime_call_argument(lowering, argument_expression, statement,
                                              block_id, statement_index, &argument)
                : native_workflow_argument(argument_expression, &argument, &argument_strings,
                                           lowering->iteration_item_name,
                                           lowering->iteration_item_name_length,
                                           &lowering->inputs, lowering, statement, block_id,
                                           statement_index);
            if (!lowered) {
                if (lowering->failure.error == VJ_WORKFLOW_COMPILE_OK) {
                    lowering->failure = compile_result(
                        VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                        VJ_WORKFLOW_IR_OK, statement_index);
                }
                return false;
            }
            arguments.push_back(argument);
        }
    }
    size_t string_index = 0;
    for (VjWorkflowArgumentSpec& argument : arguments) {
        if (argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
            argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            if (string_index < argument_strings.size()) {
                argument.string_value = argument_strings[string_index].c_str();
                argument.string_length = argument_strings[string_index].size();
                ++string_index;
            } else if (argument.string_value == nullptr) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
        }
    }
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_TASK,
        source_anchor(statement), binding.c_str(), binding.size(), 0,
        arguments.empty() ? nullptr : arguments.data(), arguments.size(), 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, block_id, operation.id);
    }
    std::vector<std::string> parameter_types;
    std::vector<std::string> canonical_parameter_types;
    std::vector<const char*> parameter_type_names;
    std::vector<size_t> parameter_type_lengths;
    std::vector<const char*> canonical_parameter_type_names;
    std::vector<size_t> canonical_parameter_type_lengths;
    std::string result_type;
    std::string canonical_result_type;
    if (error == VJ_WORKFLOW_IR_OK && declaration->param_count != arguments.size()) {
        error = VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    }
    if (error == VJ_WORKFLOW_IR_OK) {
        parameter_types.reserve(declaration->param_count);
        canonical_parameter_types.reserve(declaration->param_count);
        for (size_t index = 0; index < declaration->param_count; ++index) {
            const ASTParam& parameter = declaration->params[index];
            std::string type_name;
            std::string canonical_type_name;
            if (parameter.type_expr != nullptr) {
                const bool source_ready = declaration->body != nullptr
                    ? append_workflow_type_name(parameter.type_expr, &type_name)
                    : append_workflow_activity_type_names(
                        lowering, parameter.type_expr, &type_name, &canonical_type_name);
                const bool canonical_ready = declaration->body != nullptr
                    ? (canonical_type_name = type_name, true) : true;
                const bool type_ready = source_ready && canonical_ready;
                if (!type_ready) {
                    error = VJ_WORKFLOW_IR_INVALID_ARGUMENT;
                    break;
                }
            } else if (parameter.type_name != nullptr && parameter.type_name_length != 0) {
                type_name.assign(parameter.type_name, parameter.type_name_length);
                canonical_type_name = type_name;
            } else {
                error = VJ_WORKFLOW_IR_INVALID_ARGUMENT;
                break;
            }
            if (parameter.type_expr == nullptr && declaration->body == nullptr &&
                !ensure_workflow_schema(lowering, type_name.c_str(), type_name.size())) {
                error = VJ_WORKFLOW_IR_INVALID_ARGUMENT;
                break;
            }
            parameter_types.push_back(std::move(type_name));
            canonical_parameter_types.push_back(std::move(canonical_type_name));
        }
    }
    if (error == VJ_WORKFLOW_IR_OK) {
        if (declaration->return_type_expr != nullptr) {
            const bool source_ready = declaration->body != nullptr
                ? append_workflow_type_name(declaration->return_type_expr, &result_type)
                : append_workflow_activity_type_names(
                    lowering, declaration->return_type_expr,
                    &result_type, &canonical_result_type);
            const bool canonical_ready = declaration->body != nullptr
                ? (canonical_result_type = result_type, true) : true;
            const bool type_ready = source_ready && canonical_ready;
            if (!type_ready) {
                error = VJ_WORKFLOW_IR_INVALID_ARGUMENT;
            }
        } else if (declaration->return_type != nullptr && declaration->return_type_length != 0) {
            result_type.assign(declaration->return_type, declaration->return_type_length);
            canonical_result_type = result_type;
        } else {
            result_type = "void";
            canonical_result_type = result_type;
        }
        if (error == VJ_WORKFLOW_IR_OK && declaration->return_type_expr == nullptr &&
            declaration->body == nullptr && result_type != "void" &&
            !ensure_workflow_schema(lowering, result_type.c_str(), result_type.size())) {
            error = VJ_WORKFLOW_IR_INVALID_ARGUMENT;
        }
    }
    if (error == VJ_WORKFLOW_IR_OK) {
        parameter_type_names.reserve(parameter_types.size());
        parameter_type_lengths.reserve(parameter_types.size());
        for (const std::string& type_name : parameter_types) {
            parameter_type_names.push_back(type_name.c_str());
            parameter_type_lengths.push_back(type_name.size());
        }
        canonical_parameter_type_names.reserve(canonical_parameter_types.size());
        canonical_parameter_type_lengths.reserve(canonical_parameter_types.size());
        for (const std::string& type_name : canonical_parameter_types) {
            canonical_parameter_type_names.push_back(type_name.c_str());
            canonical_parameter_type_lengths.push_back(type_name.size());
        }
        const VjWorkflowActivitySpec activity{
            declaration->activity_effect, declaration->activity_effect_length,
            result_type.c_str(), result_type.size(),
            parameter_type_names.empty() ? nullptr : parameter_type_names.data(),
            parameter_type_lengths.empty() ? nullptr : parameter_type_lengths.data(),
            parameter_types.size(), declaration->body == nullptr,
            canonical_result_type.c_str(), canonical_result_type.size(),
            canonical_parameter_type_names.empty() ? nullptr : canonical_parameter_type_names.data(),
            canonical_parameter_type_lengths.empty() ? nullptr : canonical_parameter_type_lengths.data()};
        error = vj_workflow_ir_set_activity_spec(lowering->workflow, operation.id, &activity);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    lowering->last_activity_by_block[block_id] = operation.id;
    if (result_type != "void") {
        WorkflowResolvedType resolved_result_type;
        if (!resolve_workflow_declaration_result_type(lowering, activity_resolution,
                                                       &resolved_result_type) ||
            !ensure_workflow_call_result_schema(lowering, resolved_result_type)) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                               VJ_WORKFLOW_IR_OK, statement_index);
            return false;
        }
        VjWorkflowArgumentSpec result_argument{};
        result_argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        result_argument.integer_value = static_cast<int64_t>(operation.id);
        lowering->local_bindings.push_back(WorkflowLowering::LocalBinding{
            operation.binding, operation.binding_length, false, result_argument,
            std::move(resolved_result_type), true});
    }
    return true;
}

bool lower_native_branching(WorkflowLowering* lowering, const ASTStmt* statement,
                            VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        (statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_PARALLEL &&
         statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_JOIN &&
         statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_RACE)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_STATEMENT,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const bool is_join = statement->as.block.workflow_control == AST_WORKFLOW_CONTROL_JOIN;
    const bool is_race = statement->as.block.workflow_control == AST_WORKFLOW_CONTROL_RACE;
    if (is_join && statement->as.block.workflow_join_mode != ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ALL &&
        statement->as.block.workflow_join_mode != ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ANY) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const ASTBlockStmt& block = statement->as.block;
    if (block.count < 2) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++,
        is_join ? VJ_WORKFLOW_OPERATION_JOIN :
            (is_race ? VJ_WORKFLOW_OPERATION_RACE : VJ_WORKFLOW_OPERATION_PARALLEL),
        source_anchor(statement), nullptr, 0,
        is_join ? static_cast<uint64_t>(
            statement->as.block.workflow_join_mode == ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ANY
                ? VJ_WORKFLOW_JOIN_MODE_ANY : VJ_WORKFLOW_JOIN_MODE_ALL) :
            (is_race ? static_cast<uint64_t>(VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS)
                     : static_cast<uint64_t>(VJ_WORKFLOW_JOIN_MODE_NONE)), nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }

    for (size_t child_index = 0; child_index < block.count; ++child_index) {
        const ASTStmt* child = block.statements[child_index];
        const VjWorkflowBlockId child_block = lowering->next_block_id++;
        error = vj_workflow_ir_add_block(lowering->workflow, child_block);
        if (error == VJ_WORKFLOW_IR_OK) {
            error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id,
                                                   VJ_WORKFLOW_CHILD_BRANCH, child_block);
        }
        if (error != VJ_WORKFLOW_IR_OK) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error,
                                               statement_index);
            return false;
        }
        const bool enters_parallel_scope =
            statement->as.block.workflow_control == AST_WORKFLOW_CONTROL_PARALLEL;
        if (enters_parallel_scope) ++lowering->parallel_scope_depth;
        const bool lowered = lower_native_scope(lowering, child, child_block, child_index);
        if (enters_parallel_scope) --lowering->parallel_scope_depth;
        if (!lowered) return false;
    }
    return true;
}

bool lower_native_retry(WorkflowLowering* lowering, const ASTStmt* statement,
                        VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_RETRY ||
        statement->as.block.workflow_retry_max_attempts == 0 || statement->as.block.count == 0) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    std::string predicate_binding;
    if (statement->as.block.workflow_retry_predicate != nullptr &&
        !native_choice_binding(statement->as.block.workflow_retry_predicate, &predicate_binding)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    lowering->expression_binding_storage.push_back(std::move(predicate_binding));
    const std::string& stable_predicate_binding = lowering->expression_binding_storage.back();
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_RETRY,
        source_anchor(statement), stable_predicate_binding.empty() ? nullptr : stable_predicate_binding.c_str(),
        stable_predicate_binding.size(),
        statement->as.block.workflow_retry_max_attempts, nullptr, 0,
        statement->as.block.workflow_retry_backoff_ms,
        static_cast<VjWorkflowRetryBackoffKind>(statement->as.block.workflow_retry_backoff_kind)};
    const VjWorkflowBlockId body_block = lowering->next_block_id++;
    VjWorkflowIrError error = vj_workflow_ir_add_block(lowering->workflow, body_block);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    }
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id,
                                               VJ_WORKFLOW_CHILD_BODY, body_block);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    ++lowering->non_parallel_owner_depth;
    for (size_t index = 0; index < statement->as.block.count; ++index) {
        if (!lower_native_scope(lowering, statement->as.block.statements[index], body_block, index)) {
            --lowering->non_parallel_owner_depth;
            return false;
        }
    }
    --lowering->non_parallel_owner_depth;
    return true;
}

bool statement_contains_once_unsupported_control(const ASTStmt* statement) {
    if (statement == nullptr) return false;
    switch (statement->type) {
        case STMT_BLOCK: {
            const ASTBlockStmt& block = statement->as.block;
            if (block.workflow_control == AST_WORKFLOW_CONTROL_WAIT ||
                block.workflow_control == AST_WORKFLOW_CONTROL_TIMEOUT ||
                block.workflow_control == AST_WORKFLOW_CONTROL_COMPENSATE ||
                block.workflow_control == AST_WORKFLOW_CONTROL_CANCEL) {
                return true;
            }
            for (size_t index = 0; index < block.count; ++index) {
                if (statement_contains_once_unsupported_control(block.statements[index])) return true;
            }
            if (statement_contains_once_unsupported_control(block.workflow_timeout_handler) ||
                statement_contains_once_unsupported_control(block.workflow_compensation_handler)) {
                return true;
            }
            for (size_t index = 0; index < block.workflow_choice_arm_count; ++index) {
                if (statement_contains_once_unsupported_control(block.workflow_choice_arms[index].body)) return true;
            }
            return false;
        }
        case STMT_IF:
            return statement_contains_once_unsupported_control(statement->as.if_stmt.then_branch) ||
                   statement_contains_once_unsupported_control(statement->as.if_stmt.else_branch);
        case STMT_WHILE:
            return statement_contains_once_unsupported_control(statement->as.while_stmt.body);
        case STMT_FOR:
            return statement_contains_once_unsupported_control(statement->as.for_stmt.body);
        case STMT_FOR_IN:
            return statement_contains_once_unsupported_control(statement->as.for_in.body);
        case STMT_TRY:
            if (statement_contains_once_unsupported_control(statement->as.try_catch.try_body) ||
                statement_contains_once_unsupported_control(statement->as.try_catch.finally_body)) {
                return true;
            }
            for (size_t index = 0; index < statement->as.try_catch.catch_count; ++index) {
                if (statement_contains_once_unsupported_control(statement->as.try_catch.catch_clauses[index].body)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

bool lower_native_once(WorkflowLowering* lowering, const ASTStmt* statement,
                       VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_ONCE ||
        statement->as.block.workflow_idempotency_key == nullptr ||
        statement->as.block.workflow_idempotency_key->type != EXPR_STRING ||
        statement->as.block.workflow_idempotency_key->as.string_lit.value == nullptr ||
        statement->as.block.workflow_idempotency_key->as.string_lit.length == 0 ||
        statement->as.block.count == 0 || statement_contains_once_unsupported_control(statement)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const ASTExpr* key = statement->as.block.workflow_idempotency_key;
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_ONCE,
        source_anchor(statement), key->as.string_lit.value, key->as.string_lit.length,
        0, nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowBlockId body_block = lowering->next_block_id++;
    VjWorkflowIrError error = vj_workflow_ir_add_block(lowering->workflow, body_block);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_append_operation(
        lowering->workflow, parent_block_id, operation.id);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_child_block(
        lowering->workflow, operation.id, VJ_WORKFLOW_CHILD_BODY, body_block);
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    for (size_t index = 0; index < statement->as.block.count; ++index) {
        if (!lower_native_scope(lowering, statement->as.block.statements[index],
                                body_block, index)) return false;
    }
    return true;
}

bool lower_native_try(WorkflowLowering* lowering, const ASTStmt* statement,
                      VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_TRY ||
        statement->as.try_catch.try_body == nullptr ||
        statement->as.try_catch.try_body->type != STMT_BLOCK ||
        (statement->as.try_catch.catch_count == 0 && statement->as.try_catch.finally_body == nullptr) ||
        (statement->as.try_catch.catch_count > 0 &&
         (statement->as.try_catch.catch_clauses == nullptr ||
          std::any_of(statement->as.try_catch.catch_clauses,
                      statement->as.try_catch.catch_clauses +
                          statement->as.try_catch.catch_count,
                      [](const ASTCatchClause& clause) {
                          return clause.body == nullptr || clause.body->type != STMT_BLOCK;
                      }))) ||
        (statement->as.try_catch.finally_body != nullptr &&
         statement->as.try_catch.finally_body->type != STMT_BLOCK)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_TRY,
        source_anchor(statement), nullptr, 0, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowBlockId body_block = lowering->next_block_id++;
    std::vector<VjWorkflowBlockId> catch_blocks;
    catch_blocks.reserve(statement->as.try_catch.catch_count);
    for (size_t index = 0; index < statement->as.try_catch.catch_count; ++index) {
        catch_blocks.push_back(lowering->next_block_id++);
    }
    const VjWorkflowBlockId finally_block = statement->as.try_catch.finally_body != nullptr
        ? lowering->next_block_id++ : VJ_WORKFLOW_INVALID_ID;
    VjWorkflowIrError error = vj_workflow_ir_add_block(lowering->workflow, body_block);
    for (const VjWorkflowBlockId catch_block : catch_blocks) {
        if (error != VJ_WORKFLOW_IR_OK) break;
        error = vj_workflow_ir_add_block(lowering->workflow, catch_block);
    }
    if (error == VJ_WORKFLOW_IR_OK && finally_block != VJ_WORKFLOW_INVALID_ID) {
        error = vj_workflow_ir_add_block(lowering->workflow, finally_block);
    }
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id, VJ_WORKFLOW_CHILD_BODY, body_block);
    for (size_t index = 0; error == VJ_WORKFLOW_IR_OK && index < catch_blocks.size(); ++index) {
        error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id,
                                               VJ_WORKFLOW_CHILD_CATCH, catch_blocks[index]);
        if (error == VJ_WORKFLOW_IR_OK) {
            const ASTCatchClause& clause = statement->as.try_catch.catch_clauses[index];
            const char* type_name = clause.type_name;
            const size_t type_name_length = clause.type_name_length;
            error = vj_workflow_ir_set_catch_type(
                lowering->workflow, operation.id, index, type_name, type_name_length);
        }
    }
    if (error == VJ_WORKFLOW_IR_OK && finally_block != VJ_WORKFLOW_INVALID_ID) error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id, VJ_WORKFLOW_CHILD_FINALLY, finally_block);
    const auto lower_scope_block = [lowering](const ASTStmt* scope, VjWorkflowBlockId target_block) {
        const ASTBlockStmt& block = scope->as.block;
        for (size_t index = 0; index < block.count; ++index) {
            if (!lower_native_scope(lowering, block.statements[index], target_block, index)) {
                return false;
            }
        }
        return true;
    };
    const bool body_lowered = error == VJ_WORKFLOW_IR_OK &&
        lower_scope_block(statement->as.try_catch.try_body, body_block);
    bool catch_blocks_lowered = body_lowered;
    for (size_t index = 0; catch_blocks_lowered && index < catch_blocks.size(); ++index) {
        catch_blocks_lowered = lower_scope_block(
            statement->as.try_catch.catch_clauses[index].body, catch_blocks[index]);
    }
    const bool finally_lowered = catch_blocks_lowered &&
        (finally_block == VJ_WORKFLOW_INVALID_ID ||
         lower_scope_block(statement->as.try_catch.finally_body, finally_block));
    if (error != VJ_WORKFLOW_IR_OK || !body_lowered || !catch_blocks_lowered ||
        !finally_lowered) {
        if (lowering->failure.error == VJ_WORKFLOW_COMPILE_OK) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        }
        return false;
    }
    return true;
}

bool lower_native_timeout(WorkflowLowering* lowering, const ASTStmt* statement,
                          VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_TIMEOUT ||
        statement->as.block.workflow_timeout_ms == 0 || statement->as.block.count == 0 ||
        statement->as.block.workflow_timeout_handler == nullptr ||
        statement->as.block.workflow_timeout_handler->type != STMT_BLOCK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowOperationSpec operation{lowering->next_operation_id++,
        VJ_WORKFLOW_OPERATION_TIMEOUT, source_anchor(statement), nullptr, 0,
        statement->as.block.workflow_timeout_ms, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowBlockId body_block = lowering->next_block_id++;
    const VjWorkflowBlockId handler_block = lowering->next_block_id++;
    VjWorkflowIrError error = vj_workflow_ir_add_block(lowering->workflow, body_block);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_block(lowering->workflow, handler_block);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id, VJ_WORKFLOW_CHILD_BODY, body_block);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id, VJ_WORKFLOW_CHILD_TIMEOUT, handler_block);
    if (error != VJ_WORKFLOW_IR_OK) { lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index); return false; }
    const auto lower_scope = [lowering](const ASTBlockStmt& block, VjWorkflowBlockId target) {
        for (size_t index = 0; index < block.count; ++index) {
            if (!lower_native_scope(lowering, block.statements[index], target, index)) return false;
        }
        return true;
    };
    return lower_scope(statement->as.block, body_block) &&
           lower_scope(statement->as.block.workflow_timeout_handler->as.block, handler_block);
}

bool lower_native_wait(WorkflowLowering* lowering, const ASTStmt* statement,
                       VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (lowering == nullptr || statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_WAIT ||
        statement->as.block.workflow_collection == nullptr) {
        if (lowering != nullptr) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                               VJ_WORKFLOW_IR_OK, statement_index);
        }
        return false;
    }
    std::string binding;
    const ASTExpr* target = statement->as.block.workflow_collection;
    if (target->type == EXPR_STRING && target->as.string_lit.value != nullptr) {
        binding.assign(target->as.string_lit.value, target->as.string_lit.length);
    } else if (!native_activity_binding(target, &binding)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                            VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    if (binding.empty()) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                            VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_WAIT,
        source_anchor(statement), binding.c_str(), binding.size(), 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    return true;
}

bool lower_native_delay_timer(WorkflowLowering* lowering, const ASTStmt* statement,
                              VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (lowering == nullptr || statement == nullptr || statement->type != STMT_BLOCK ||
        (statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_DELAY &&
         statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_TIMER) ||
        statement->as.block.workflow_duration_ms == 0) {
        if (lowering != nullptr) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                               VJ_WORKFLOW_IR_OK, statement_index);
        }
        return false;
    }
    const VjWorkflowOperationKind kind =
        statement->as.block.workflow_control == AST_WORKFLOW_CONTROL_DELAY
            ? VJ_WORKFLOW_OPERATION_DELAY : VJ_WORKFLOW_OPERATION_TIMER;
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, kind, source_anchor(statement), nullptr, 0,
        statement->as.block.workflow_duration_ms, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    return true;
}

bool lower_native_await_event(WorkflowLowering* lowering, const ASTStmt* statement,
                              VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (lowering == nullptr || statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_AWAIT_EVENT ||
        statement->as.block.workflow_event_selector == nullptr) {
        if (lowering != nullptr) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                               VJ_WORKFLOW_IR_OK, statement_index);
        }
        return false;
    }
    std::string binding;
    const ASTExpr* selector = statement->as.block.workflow_event_selector;
    if (selector->type == EXPR_STRING && selector->as.string_lit.value != nullptr) {
        binding.assign(selector->as.string_lit.value, selector->as.string_lit.length);
    } else if (!native_event_selector_binding(selector, &binding)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    if (binding.empty() || statement->as.block.workflow_timeout_ms == UINT64_MAX) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_AWAIT_EVENT,
        source_anchor(statement), binding.c_str(), binding.size(),
        statement->as.block.workflow_timeout_ms, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    return true;
}

bool lower_native_cancel(WorkflowLowering* lowering, const ASTStmt* statement,
                         VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (lowering == nullptr || statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_CANCEL ||
        statement->as.block.workflow_collection == nullptr) {
        if (lowering != nullptr) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                               VJ_WORKFLOW_IR_OK, statement_index);
        }
        return false;
    }
    std::string binding;
    const ASTExpr* target = statement->as.block.workflow_collection;
    if (target->type == EXPR_IDENTIFIER && target->as.identifier.length == 12 &&
        std::memcmp(target->as.identifier.name, "currentScope", 12) == 0) {
        binding = "workflow";
    } else if (target->type == EXPR_IDENTIFIER && target->as.identifier.length == 11 &&
               std::memcmp(target->as.identifier.name, "parentScope", 11) == 0) {
        if (lowering->parallel_scope_depth == 0 || lowering->non_parallel_owner_depth != 0) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                               VJ_WORKFLOW_IR_OK, statement_index);
            return false;
        }
        binding = "parent";
    } else if (!native_activity_binding(target, &binding) || binding.empty()) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                            VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_CANCEL,
        source_anchor(statement), binding.c_str(), binding.size(), 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    return true;
}

bool lower_native_choose(WorkflowLowering* lowering, const ASTStmt* statement,
                         VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_CHOOSE ||
        statement->as.block.workflow_choice_arms == nullptr ||
        statement->as.block.workflow_choice_arm_count == 0) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const ASTBlockStmt& block = statement->as.block;
    struct LoweredChoiceCondition {
        std::string binding;
        VjWorkflowOperationId condition_operation_id = 0;
    };
    std::vector<LoweredChoiceCondition> conditions;
    conditions.reserve(block.workflow_choice_arm_count);
    for (size_t index = 0; index < block.workflow_choice_arm_count; ++index) {
        const ASTWorkflowChoiceArm& source_arm = block.workflow_choice_arms[index];
        LoweredChoiceCondition condition;
        if (!source_arm.is_else && native_choice_binding(source_arm.condition, &condition.binding)) {
            const WorkflowFunctionResolution resolution = find_workflow_function(
                lowering, condition.binding.c_str(), condition.binding.size());
            if (resolution.declaration != nullptr &&
                resolution.declaration->param_count == 0 &&
                !resolution.declaration->is_variadic &&
                !resolution.runtime_binding.empty()) {
                condition.binding = resolution.runtime_binding;
            }
        } else if (!source_arm.is_else) {
            std::vector<std::string> condition_strings;
            VjWorkflowArgumentSpec condition_argument{};
            if (!native_workflow_argument(
                    source_arm.condition, &condition_argument, &condition_strings,
                    lowering->iteration_item_name, lowering->iteration_item_name_length,
                    &lowering->inputs, lowering, statement, parent_block_id, statement_index) ||
                condition_argument.kind != VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT ||
                workflow_binary_value_kind(condition_argument, lowering->workflow) !=
                    WorkflowBinaryValueKind::Boolean) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                    VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            condition.condition_operation_id = static_cast<VjWorkflowOperationId>(
                condition_argument.integer_value);
        }
        conditions.push_back(std::move(condition));
    }
    const VjWorkflowOperationSpec operation{lowering->next_operation_id++,
        VJ_WORKFLOW_OPERATION_CHOOSE, source_anchor(statement), block.workflow_result_name,
        block.workflow_result_name_length, 0, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }

    const bool has_result_binding = block.workflow_result_name != nullptr &&
        block.workflow_result_name_length != 0;
    bool merged_result_ready = false;
    WorkflowResolvedType merged_result_type;
    std::string merged_result_identity;
    // Each arm is an exclusive branch. Mutations of an outer aggregate are
    // branch-local until a future explicit merge contract exists; do not let
    // operation-result bindings from one arm become inputs to another arm or
    // to the enclosing block.
    const std::vector<WorkflowLowering::LocalBinding> branch_bindings =
        lowering->local_bindings;
    for (size_t index = 0; index < block.workflow_choice_arm_count; ++index) {
        lowering->local_bindings = branch_bindings;
        const size_t arm_binding_start = lowering->local_bindings.size();
        const ASTWorkflowChoiceArm& source_arm = block.workflow_choice_arms[index];
        if (source_arm.body == nullptr || source_arm.body->type != STMT_BLOCK) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                               VJ_WORKFLOW_IR_OK, statement_index);
            return false;
        }
        const VjWorkflowBlockId arm_block = lowering->next_block_id++;
        error = vj_workflow_ir_add_block(lowering->workflow, arm_block);
        if (error == VJ_WORKFLOW_IR_OK) {
            const VjWorkflowChoiceArm arm{static_cast<uint32_t>(index), source_arm.is_else,
                                          source_arm.is_else ||
                                                  conditions[index].condition_operation_id != 0
                                              ? nullptr : conditions[index].binding.c_str(),
                                          source_arm.is_else ||
                                                  conditions[index].condition_operation_id != 0
                                              ? 0 : conditions[index].binding.size(), arm_block,
                                          conditions[index].condition_operation_id};
            error = vj_workflow_ir_add_choice_arm(lowering->workflow, operation.id, &arm);
        }
        if (error != VJ_WORKFLOW_IR_OK) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
            return false;
        }
        const size_t previous_choose_arm_depth = lowering->choose_arm_depth;
        lowering->choose_arm_depth = previous_choose_arm_depth + 1;
        for (size_t child_index = 0; child_index < source_arm.body->as.block.count; ++child_index) {
            if (!lower_native_scope(lowering, source_arm.body->as.block.statements[child_index],
                                    arm_block, child_index)) {
                lowering->choose_arm_depth = previous_choose_arm_depth;
                return false;
            }
        }
        if (has_result_binding) {
            const WorkflowLowering::LocalBinding* arm_result = nullptr;
            for (size_t binding_index = lowering->local_bindings.size();
                 binding_index > arm_binding_start; --binding_index) {
                const WorkflowLowering::LocalBinding& candidate =
                    lowering->local_bindings[binding_index - 1];
                if (candidate.has_result_type &&
                    candidate.argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
                    arm_result = &candidate;
                    break;
                }
            }
            if (arm_result == nullptr) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            std::string arm_identity;
            if (!append_resolved_workflow_type(arm_result->result_type, &arm_identity)) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if (!merged_result_ready) {
                merged_result_type = arm_result->result_type;
                merged_result_identity = std::move(arm_identity);
                merged_result_ready = true;
            } else if (arm_identity != merged_result_identity) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
        }
        lowering->choose_arm_depth = previous_choose_arm_depth;
    }
    lowering->local_bindings = branch_bindings;
    if (has_result_binding) {
        if (!merged_result_ready) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                               VJ_WORKFLOW_IR_OK, statement_index);
            return false;
        }
        VjWorkflowArgumentSpec result_argument{};
        result_argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        result_argument.integer_value = static_cast<int64_t>(operation.id);
        lowering->local_bindings.push_back(WorkflowLowering::LocalBinding{
            block.workflow_result_name, block.workflow_result_name_length, false,
            result_argument, std::move(merged_result_type), true});
    }
    return true;
}

bool lower_native_for_each(WorkflowLowering* lowering, const ASTStmt* statement,
                           VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_FOR_EACH) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const ASTBlockStmt& block = statement->as.block;
    if (block.workflow_collection == nullptr || block.workflow_collection->type != EXPR_IDENTIFIER ||
        block.workflow_collection->as.identifier.name == nullptr ||
        block.workflow_collection->as.identifier.length == 0 ||
        block.workflow_max_concurrency == 0) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const auto& collection = block.workflow_collection->as.identifier;
    const uint64_t max_concurrency = block.workflow_parallel_for
        ? block.workflow_max_concurrency : 1;
    const VjWorkflowOperationSpec operation{
        lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_FOR_EACH,
        source_anchor(statement), collection.name, collection.length, max_concurrency, nullptr, 0, 0,
        VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowBlockId body_block = lowering->next_block_id++;
    VjWorkflowIrError error = vj_workflow_ir_add_block(lowering->workflow, body_block);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    }
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id,
                                               VJ_WORKFLOW_CHILD_BODY, body_block);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    const char* const previous_item_name = lowering->iteration_item_name;
    const size_t previous_item_name_length = lowering->iteration_item_name_length;
    lowering->iteration_item_name = block.workflow_item_name;
    lowering->iteration_item_name_length = block.workflow_item_name_length;
    ++lowering->non_parallel_owner_depth;
    bool lowered = true;
    for (size_t index = 0; index < block.count; ++index) {
        if (!lower_native_scope(lowering, block.statements[index], body_block, index)) {
            lowered = false;
            break;
        }
    }
    --lowering->non_parallel_owner_depth;
    lowering->iteration_item_name = previous_item_name;
    lowering->iteration_item_name_length = previous_item_name_length;
    return lowered;
}

bool lower_native_map(WorkflowLowering* lowering, const ASTStmt* statement,
                      VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_MAP) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const ASTBlockStmt& block = statement->as.block;
    if (block.workflow_collection == nullptr || block.workflow_collection->type != EXPR_IDENTIFIER ||
        block.workflow_collection->as.identifier.name == nullptr ||
        block.workflow_collection->as.identifier.length == 0 ||
        block.workflow_result_name == nullptr || block.workflow_result_name_length == 0 ||
        (block.count != 1 && block.count != 2) ||
        (block.count == 2 &&
         (block.statements[1] == nullptr || block.statements[1]->type != STMT_BLOCK ||
          block.statements[1]->as.block.workflow_control != AST_WORKFLOW_CONTROL_COMPENSATE))) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const auto& collection = block.workflow_collection->as.identifier;
    const VjWorkflowOperationSpec operation{lowering->next_operation_id++, VJ_WORKFLOW_OPERATION_MAP,
        source_anchor(statement), collection.name, collection.length,
        block.workflow_max_concurrency, nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    const VjWorkflowBlockId body_block = lowering->next_block_id++;
    VjWorkflowIrError error = vj_workflow_ir_add_block(lowering->workflow, body_block);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_add_child_block(lowering->workflow, operation.id, VJ_WORKFLOW_CHILD_BODY, body_block);
    const VjWorkflowMapSpec map_spec{block.workflow_result_name, block.workflow_result_name_length};
    if (error == VJ_WORKFLOW_IR_OK) error = vj_workflow_ir_set_map_spec(lowering->workflow, operation.id, &map_spec);
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    const char* const previous_item_name = lowering->iteration_item_name;
    const size_t previous_item_name_length = lowering->iteration_item_name_length;
    lowering->iteration_item_name = block.workflow_item_name;
    lowering->iteration_item_name_length = block.workflow_item_name_length;
    ++lowering->non_parallel_owner_depth;
    bool lowered = lower_native_scope(lowering, block.statements[0], body_block, 0);
    if (lowered && block.count == 2) {
        lowered = lower_native_scope(lowering, block.statements[1], body_block, 1);
    }
    --lowering->non_parallel_owner_depth;
    lowering->iteration_item_name = previous_item_name;
    lowering->iteration_item_name_length = previous_item_name_length;
    if (lowered) {
        const ASTExpr* body_expression = block.statements[0]->as.expression.expr;
        std::string binding;
        WorkflowResolvedType result_type;
        const bool result_type_ready = body_expression != nullptr &&
            body_expression->type == EXPR_CALL &&
            native_activity_binding(body_expression, &binding);
        const WorkflowFunctionResolution resolution = result_type_ready
            ? find_workflow_function(lowering, binding.c_str(), binding.size())
            : WorkflowFunctionResolution{nullptr, {}, nullptr, nullptr};
        if (!result_type_ready || resolution.declaration == nullptr ||
            !resolve_workflow_call_result_type(
                lowering, resolution, &body_expression->as.call, &result_type) ||
            !ensure_workflow_call_result_schema(lowering, result_type)) {
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                               VJ_WORKFLOW_IR_OK, statement_index);
            return false;
        }
        WorkflowResolvedType collection_type;
        collection_type.kind = WorkflowResolvedTypeKind::Array;
        collection_type.name = "array";
        collection_type.arguments.push_back(std::move(result_type));
        collection_type.scope_program = lowering->program;
        collection_type.scope_path = lowering->context != nullptr
            ? lowering->context->source_path : nullptr;
        VjWorkflowArgumentSpec operation_result_argument{};
        operation_result_argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
        operation_result_argument.integer_value = static_cast<int64_t>(operation.id);
        lowering->local_bindings.push_back(WorkflowLowering::LocalBinding{
            block.workflow_result_name, block.workflow_result_name_length, false,
            operation_result_argument, std::move(collection_type), true});
    }
    return lowered;
}

bool lower_native_reduce(WorkflowLowering* lowering, const ASTStmt* statement,
                         VjWorkflowBlockId parent_block_id, size_t statement_index) {
    if (statement == nullptr || statement->type != STMT_BLOCK ||
        statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_REDUCE) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const ASTBlockStmt& block = statement->as.block;
    if (block.workflow_collection == nullptr || block.workflow_collection->type != EXPR_IDENTIFIER ||
        block.workflow_collection->as.identifier.name == nullptr ||
        block.workflow_collection->as.identifier.length == 0 ||
        block.workflow_reducer_name == nullptr || block.workflow_reducer_name_length == 0 ||
        block.workflow_result_name == nullptr || block.workflow_result_name_length == 0 ||
        block.count != 0) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    const auto& collection = block.workflow_collection->as.identifier;
    const VjWorkflowOperationSpec operation{lowering->next_operation_id++,
        VJ_WORKFLOW_OPERATION_REDUCE, source_anchor(statement), collection.name,
        collection.length, 0, nullptr, 0, 0, VJ_WORKFLOW_RETRY_BACKOFF_NONE};
    VjWorkflowIrError error = vj_workflow_ir_add_operation(lowering->workflow, &operation);
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_append_operation(lowering->workflow, parent_block_id, operation.id);
    }
    const VjWorkflowReduceSpec reduce_spec{block.workflow_reducer_name,
        block.workflow_reducer_name_length, block.workflow_result_name, block.workflow_result_name_length};
    if (error == VJ_WORKFLOW_IR_OK) {
        error = vj_workflow_ir_set_reduce_spec(lowering->workflow, operation.id, &reduce_spec);
    }
    if (error != VJ_WORKFLOW_IR_OK) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, error, statement_index);
        return false;
    }
    const WorkflowFunctionResolution reducer_resolution = find_workflow_function(
        lowering, block.workflow_reducer_name, block.workflow_reducer_name_length);
    WorkflowResolvedType result_type;
    if (reducer_resolution.declaration == nullptr ||
        !resolve_workflow_declaration_result_type(lowering, reducer_resolution, &result_type) ||
        !ensure_workflow_call_result_schema(lowering, result_type)) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    VjWorkflowArgumentSpec operation_result_argument{};
    operation_result_argument.kind = VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT;
    operation_result_argument.integer_value = static_cast<int64_t>(operation.id);
    lowering->local_bindings.push_back(WorkflowLowering::LocalBinding{
        block.workflow_result_name, block.workflow_result_name_length, false,
        operation_result_argument, std::move(result_type), true});
    return true;
}

bool lower_native_scope(WorkflowLowering* lowering, const ASTStmt* statement,
                        VjWorkflowBlockId block_id, size_t statement_index) {
    if (statement == nullptr) {
        lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_STATEMENT,
                                           VJ_WORKFLOW_IR_OK, statement_index);
        return false;
    }
    WorkflowScopeDepthGuard const scope_guard(lowering);
    const bool is_entry_body = lowering->scope_depth == 2;
    if (statement->type == STMT_BLOCK &&
        statement->as.block.workflow_control == AST_WORKFLOW_CONTROL_COMPENSATE) {
        return lower_native_compensation(lowering, statement, block_id, statement_index);
    }
    if (statement->type != STMT_EXPRESSION) {
        lowering->last_activity_by_block.erase(block_id);
    }
    if (statement->type != STMT_BLOCK) {
        if (statement->type == STMT_DECL && statement->as.decl_stmt.decl != nullptr &&
            statement->as.decl_stmt.decl->type == DECL_DESTRUCTURE) {
            if (lower_workflow_shallow_destructure(
                    lowering, statement, block_id, statement_index)) {
                return true;
            }
            lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                               VJ_WORKFLOW_IR_OK, statement_index);
            return false;
        }
        if (statement->type == STMT_DECL && statement->as.decl_stmt.decl != nullptr &&
            statement->as.decl_stmt.decl->type == DECL_VARIABLE &&
            statement->as.decl_stmt.decl->as.var.is_workflow_input) {
            if (!is_entry_body) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            return true;
        }
        if (statement->type == STMT_DECL && statement->as.decl_stmt.decl != nullptr &&
            statement->as.decl_stmt.decl->type == DECL_VARIABLE) {
            const ASTVarDecl& local = statement->as.decl_stmt.decl->as.var;
            if (!is_entry_body || local.is_workflow_input || local.name == nullptr ||
                local.name_length == 0 || local.initializer == nullptr ||
                (local.is_mutable &&
                 !workflow_mutable_local_initializer_allowed(lowering, local.initializer)) ||
                (local.initializer->type != EXPR_CALL &&
                 local.initializer->type != EXPR_IDENTIFIER &&
                 !workflow_local_literal_initializer(local.initializer))) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_STATEMENT,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            std::vector<std::string> argument_strings;
            VjWorkflowArgumentSpec argument{};
            if (!native_workflow_argument(
                local.initializer, &argument, &argument_strings,
                    lowering->iteration_item_name, lowering->iteration_item_name_length,
                    &lowering->inputs, lowering, statement, block_id, statement_index)) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if ((argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
                 argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) && argument_strings.size() != 1) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if (!argument_strings.empty()) {
                lowering->local_argument_storage.push_back(std::move(argument_strings.front()));
                const std::string& stored = lowering->local_argument_storage.back();
                argument.string_value = stored.c_str();
                argument.string_length = stored.size();
            }
            lowering->local_bindings.push_back(
                WorkflowLowering::LocalBinding{local.name, local.name_length,
                                               local.is_mutable, argument,
                                               WorkflowResolvedType{}, false});
            return true;
        }
        if (statement->type == STMT_EXPRESSION && statement->as.expression.expr != nullptr &&
            statement->as.expression.expr->type == EXPR_ASSIGNMENT) {
            const ASTExpr& assignment = *statement->as.expression.expr;
            ASTTokenKind compound_binary_operator = ast_token_kind(TOKEN_ASSIGN);
            switch (assignment.as.assign.op) {
                case ast_token_kind(TOKEN_PLUS_ASSIGN): compound_binary_operator = ast_token_kind(TOKEN_PLUS); break;
                case ast_token_kind(TOKEN_MINUS_ASSIGN): compound_binary_operator = ast_token_kind(TOKEN_MINUS); break;
                case ast_token_kind(TOKEN_STAR_ASSIGN): compound_binary_operator = ast_token_kind(TOKEN_STAR); break;
                case ast_token_kind(TOKEN_SLASH_ASSIGN): compound_binary_operator = ast_token_kind(TOKEN_SLASH); break;
                case ast_token_kind(TOKEN_MODULO_ASSIGN): compound_binary_operator = ast_token_kind(TOKEN_MODULO); break;
                case ast_token_kind(TOKEN_ASSIGN): break;
                default:
                    lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                       VJ_WORKFLOW_IR_OK, statement_index);
                    return false;
            }
            if (assignment.as.assign.target != nullptr &&
                (assignment.as.assign.target->type == EXPR_MEMBER ||
                 assignment.as.assign.target->type == EXPR_INDEX)) {
                if (lower_workflow_nested_aggregate_path_assignment(
                        lowering, assignment, statement, block_id, statement_index)) {
                    return true;
                }
            }
            if (assignment.as.assign.target != nullptr &&
                assignment.as.assign.target->type == EXPR_MEMBER) {
                if (lower_workflow_object_member_compound_assignment(
                        lowering, assignment, statement, block_id, statement_index)) {
                    return true;
                }
                if (lower_workflow_object_member_assignment(
                        lowering, assignment, statement, block_id, statement_index)) {
                    return true;
                }
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if (assignment.as.assign.target != nullptr &&
                assignment.as.assign.target->type == EXPR_INDEX) {
                if (lower_workflow_object_member_compound_assignment(
                        lowering, assignment, statement, block_id, statement_index)) {
                    return true;
                }
                if (lower_workflow_object_member_assignment(
                        lowering, assignment, statement, block_id, statement_index)) {
                    return true;
                }
                if (lower_workflow_array_index_compound_assignment(
                        lowering, assignment, statement, block_id, statement_index)) {
                    return true;
                }
                if (lower_workflow_array_index_assignment(
                        lowering, assignment, statement, block_id, statement_index)) {
                    return true;
                }
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if (assignment.as.assign.target == nullptr ||
                assignment.as.assign.target->type != EXPR_IDENTIFIER ||
                assignment.as.assign.value == nullptr) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            const ASTExpr* target = assignment.as.assign.target;
            WorkflowLowering::LocalBinding* binding = nullptr;
            for (auto it = lowering->local_bindings.rbegin();
                 it != lowering->local_bindings.rend(); ++it) {
                if (it->name_length == target->as.identifier.length &&
                    std::memcmp(it->name, target->as.identifier.name, it->name_length) == 0) {
                    binding = &*it;
                    break;
                }
            }
            if (binding == nullptr || !binding->is_mutable) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            std::vector<std::string> argument_strings;
            VjWorkflowArgumentSpec argument{};
            ASTExpr compound_expression{};
            const ASTExpr* assignment_value = assignment.as.assign.value;
            if (compound_binary_operator != ast_token_kind(TOKEN_ASSIGN)) {
                compound_expression.type = EXPR_BINARY;
                compound_expression.location = assignment.location;
                compound_expression.as.binary.left = assignment.as.assign.target;
                compound_expression.as.binary.right = assignment.as.assign.value;
                compound_expression.as.binary.op = compound_binary_operator;
                assignment_value = &compound_expression;
            }
            if (!native_workflow_argument(
                    assignment_value, &argument, &argument_strings,
                    lowering->iteration_item_name, lowering->iteration_item_name_length,
                    &lowering->inputs, lowering, statement, block_id, statement_index)) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_UNSUPPORTED_OPERATION,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if ((argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
                 argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) && argument_strings.size() != 1) {
                lowering->failure = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                                   VJ_WORKFLOW_IR_OK, statement_index);
                return false;
            }
            if (!argument_strings.empty()) {
                lowering->local_argument_storage.push_back(std::move(argument_strings.front()));
                const std::string& stored = lowering->local_argument_storage.back();
                argument.string_value = stored.c_str();
                argument.string_length = stored.size();
            }
            binding->argument = argument;
            return true;
        }
        if (statement->type == STMT_RETURN &&
            (statement->as.return_stmt.is_workflow_output ||
             statement->as.return_stmt.is_workflow_publish ||
             statement->as.return_stmt.is_workflow_artifact)) {
            return lower_native_output(lowering, statement, block_id, statement_index);
        }
        if (statement->type == STMT_TRY) {
            return lower_native_try(lowering, statement, block_id, statement_index);
        }
        return lower_native_activity(lowering, statement, block_id, statement_index);
    }
    const ASTBlockStmt& block = statement->as.block;
    if (block.workflow_control == AST_WORKFLOW_CONTROL_PARALLEL ||
        block.workflow_control == AST_WORKFLOW_CONTROL_JOIN ||
        block.workflow_control == AST_WORKFLOW_CONTROL_RACE) {
        return lower_native_branching(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_RETRY) {
        return lower_native_retry(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_ONCE) {
        return lower_native_once(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_TIMEOUT) {
        return lower_native_timeout(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_WAIT) {
        return lower_native_wait(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_DELAY ||
        block.workflow_control == AST_WORKFLOW_CONTROL_TIMER) {
        return lower_native_delay_timer(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_AWAIT_EVENT) {
        return lower_native_await_event(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_CANCEL) {
        return lower_native_cancel(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) {
        return lower_native_choose(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_FOR_EACH) {
        return lower_native_for_each(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_MAP) {
        return lower_native_map(lowering, statement, block_id, statement_index);
    }
    if (block.workflow_control == AST_WORKFLOW_CONTROL_REDUCE) {
        return lower_native_reduce(lowering, statement, block_id, statement_index);
    }
    for (size_t index = 0; index < block.count; ++index) {
        if (!lower_native_scope(lowering, block.statements[index], block_id, index)) return false;
    }
    return true;
}

bool lower_block(WorkflowLowering* lowering, const ASTStmt* statement, // NOLINT(readability-function-size): recursive lowering preserves source order and shared IR failure context in one pass.
                 VjWorkflowBlockId block_id, size_t statement_index) {
    // Workflow lowering is native-syntax-only. Structured VJ controls are
    // represented by AST workflow-control blocks; no member-call namespace is
    // interpreted here.
    return lower_native_scope(lowering, statement, block_id, statement_index);
}

} // namespace

VjWorkflowIr* vj_workflow_compile_program_with_context(
    const ASTProgram* program, const char* function_name, size_t function_name_length,
    const VjWorkflowCompileContext* context, VjWorkflowCompileResult* out_result) {
    VjWorkflowCompileResult const result = compile_result(VJ_WORKFLOW_COMPILE_INVALID_ARGUMENT);
    if (out_result != nullptr) {
        *out_result = result;
    }
    if (program == nullptr || function_name == nullptr || function_name_length == 0 ||
        out_result == nullptr) {
        return nullptr;
    }

    const ASTFuncDecl* function = find_function(program, function_name, function_name_length);
    if (function == nullptr) {
        *out_result = compile_result(VJ_WORKFLOW_COMPILE_FUNCTION_NOT_FOUND);
        return nullptr;
    }
    if (function->body == nullptr || function->body->type != STMT_BLOCK) {
        *out_result = compile_result(VJ_WORKFLOW_COMPILE_INVALID_FUNCTION_BODY);
        return nullptr;
    }

    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    if (workflow == nullptr) {
        *out_result = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR,
                                     VJ_WORKFLOW_IR_INVALID_ARGUMENT);
        return nullptr;
    }
    VjWorkflowIrError ir_error = vj_workflow_ir_add_block(workflow, 1);
    if (ir_error == VJ_WORKFLOW_IR_OK) {
        ir_error = vj_workflow_ir_set_root_block(workflow, 1);
    }
    if (ir_error != VJ_WORKFLOW_IR_OK) {
        vj_workflow_ir_destroy(workflow);
        *out_result = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, ir_error);
        return nullptr;
    }

    WorkflowLowering lowering{};
    lowering.workflow = workflow;
    lowering.program = program;
    lowering.context = context;
    lowering.next_operation_id = 1;
    lowering.next_block_id = 2;
    lowering.failure = compile_result(VJ_WORKFLOW_COMPILE_OK);
    for (size_t index = 0; index < function->body->as.block.count; ++index) {
        const ASTStmt* statement = function->body->as.block.statements[index];
        if (statement == nullptr || statement->type != STMT_DECL ||
            statement->as.decl_stmt.decl == nullptr ||
            statement->as.decl_stmt.decl->type != DECL_VARIABLE ||
            !statement->as.decl_stmt.decl->as.var.is_workflow_input) {
            continue;
        }
        const ASTVarDecl& input = statement->as.decl_stmt.decl->as.var;
        if (input.name == nullptr || input.name_length == 0 ||
            (input.type_name == nullptr && input.type_expr == nullptr) ||
            (input.type_name != nullptr && input.type_name_length == 0)) {
            vj_workflow_ir_destroy(workflow);
            *out_result = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                         VJ_WORKFLOW_IR_OK, index);
            return nullptr;
        }
        const char* input_type_name = input.type_name;
        size_t input_type_name_length = input.type_name_length;
        const char* source_type_name = input.type_name;
        size_t source_type_name_length = input.type_name_length;
        if (input.type_expr != nullptr) {
            std::string source_type;
            if (!append_workflow_type_name(input.type_expr, &source_type)) {
                vj_workflow_ir_destroy(workflow);
                *out_result = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                             VJ_WORKFLOW_IR_OK, index);
                return nullptr;
            }
            lowering.input_source_type_storage.push_back(std::move(source_type));
            source_type_name = lowering.input_source_type_storage.back().c_str();
            source_type_name_length = lowering.input_source_type_storage.back().size();
            std::string canonical_type;
            if (!ensure_workflow_schema_expr(&lowering, input.type_expr, &canonical_type)) {
                vj_workflow_ir_destroy(workflow);
                *out_result = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                             VJ_WORKFLOW_IR_OK, index);
                return nullptr;
            }
            lowering.input_type_storage.push_back(std::move(canonical_type));
            input_type_name = lowering.input_type_storage.back().c_str();
            input_type_name_length = lowering.input_type_storage.back().size();
        } else if (input_type_name == nullptr ||
                   !ensure_workflow_schema(&lowering, input_type_name,
                                           input_type_name_length)) {
            vj_workflow_ir_destroy(workflow);
            *out_result = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                         VJ_WORKFLOW_IR_OK, index);
            return nullptr;
        }
        for (const WorkflowLowering::InputBinding& existing : lowering.inputs) {
            if (existing.name_length == input.name_length &&
                std::memcmp(existing.name, input.name, input.name_length) == 0) {
                vj_workflow_ir_destroy(workflow);
                *out_result = compile_result(VJ_WORKFLOW_COMPILE_INVALID_OPERATION_ARGUMENTS,
                                             VJ_WORKFLOW_IR_OK, index);
                return nullptr;
            }
        }
        lowering.inputs.push_back(WorkflowLowering::InputBinding{
            input.name, input.name_length, input_type_name, input_type_name_length,
            source_type_name, source_type_name_length, input.type_expr});
    }
    if (!lower_block(&lowering, function->body, 1, 0)) {
        vj_workflow_ir_destroy(workflow);
        *out_result = lowering.failure;
        return nullptr;
    }

    const VjWorkflowValidationResult validation = vj_workflow_ir_validate(workflow);
    if (validation.error != VJ_WORKFLOW_IR_OK) {
        vj_workflow_ir_destroy(workflow);
        *out_result = compile_result(VJ_WORKFLOW_COMPILE_IR_ERROR, validation.error);
        return nullptr;
    }
    *out_result = compile_result(VJ_WORKFLOW_COMPILE_OK);
    return workflow;
}

VjWorkflowIr* vj_workflow_compile_program(const ASTProgram* program,
                                                       const char* function_name,
                                                       size_t function_name_length,
                                                       VjWorkflowCompileResult* out_result) {
    return vj_workflow_compile_program_with_context(
        program, function_name, function_name_length, nullptr, out_result);
}
