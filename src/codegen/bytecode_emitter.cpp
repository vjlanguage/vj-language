/**
 * @file bytecode_emitter.c
 * @brief VJ Language Bytecode Emitter - Translates IR to Bytecode
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ir.hpp"
#include "vj/ir_view.hpp"
#include "../ir/string_accumulation_lowering.hpp"

#include "vj/bytecode.hpp"
#include "vj/bytecode_impl.hpp"
#include "vj/bytecode_impl.hpp"
#include "call_type_graph.hpp"
#include "vj/exceptions.hpp"
#include "vj/types.hpp"
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
#include "vj/ast.hpp"
#include "vj/bytecode_emitter_impl.hpp"

using enum ASTTypeExprKind;

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <cstdint>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#define bc_emit_module_with_metadata_profile bc_emit_module_with_metadata_profile_impl
#define bc_emit_module bc_emit_module_impl
#define bc_emit_lazy_module bc_emit_lazy_module_impl
#define bc_materialize_function_body bc_materialize_function_body_impl
#define bc_begin_function bc_begin_function_impl
#define bc_end_function bc_end_function_impl
#define bc_emit_load_int bc_emit_load_int_impl
#define bc_emit_load_float bc_emit_load_float_impl
#define bc_emit_load_string bc_emit_load_string_impl
#define bc_emit_call bc_emit_call_impl
#define bc_emit_return bc_emit_return_impl
#define bc_emit_return_void bc_emit_return_void_impl
#define bc_module_add_async_resume_point bc_module_add_async_resume_point_impl
#define bc_module_remove_async_resume_points bc_module_remove_async_resume_points_impl

namespace vj::codegen {

// ============================================================================
// Canonical Introspection Metadata Emission
// ============================================================================

static void metadata_write_u8(std::vector<uint8_t>* data, uint8_t value) {
    data->push_back(value);
}

static void metadata_write_u32(std::vector<uint8_t>* data, uint32_t value) {
    data->push_back(static_cast<uint8_t>(value & 0xFFU));
    data->push_back(static_cast<uint8_t>((value >> 8U) & 0xFFU));
    data->push_back(static_cast<uint8_t>((value >> 16U) & 0xFFU));
    data->push_back(static_cast<uint8_t>((value >> 24U) & 0xFFU));
}

static void metadata_write_u16(std::vector<uint8_t>* data, uint16_t value) {
    data->push_back(static_cast<uint8_t>(value & 0xFFU));
    data->push_back(static_cast<uint8_t>((value >> 8U) & 0xFFU));
}

static void metadata_write_u64(std::vector<uint8_t>* data, uint64_t value) {
    metadata_write_u32(data, static_cast<uint32_t>(value & 0xFFFFFFFFULL));
    metadata_write_u32(data, static_cast<uint32_t>(value >> 32U));
}

static uint64_t metadata_identity(const std::vector<uint8_t>& data) {
    uint64_t hash = 1469598103934665603ULL;
    for (size_t index = 0; index < data.size(); index++) {
        if (index >= 12 && index < 20) continue;
        hash ^= data[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

static bool metadata_write_string(std::vector<uint8_t>* data, const char* value) {
    size_t const length = value ? strlen(value) : 0;
    if (length > UINT32_MAX) return false;
    metadata_write_u32(data, static_cast<uint32_t>(length));
    if (length > 0) data->insert(data->end(), value, value + length);
    return true;
}

static bool metadata_write_string_n(std::vector<uint8_t>* data, const char* value,
                                    size_t length) {
    if (length > UINT32_MAX || (length > 0 && !value)) return false;
    metadata_write_u32(data, static_cast<uint32_t>(length));
    if (length > 0) data->insert(data->end(), value, value + length);
    return true;
}

static std::string metadata_documentation(const CommentTrivia* comments) {
    if (!comments) return {};
    std::string result;
    for (size_t index = 0; index < comments->leading_count; index++) {
        const Comment& comment = comments->leading[index];
        const char* text = comment.text;
        size_t length = comment.length;
        if (!text || length == 0) continue;
        bool is_documentation = false;
        size_t prefix = 0;
        if (comment.is_line_comment && length >= 3 && text[0] == '/' && text[1] == '/') {
            is_documentation = text[2] == '/' || text[2] == '!';
            prefix = is_documentation ? 3 : 2;
        } else if (!comment.is_line_comment && length >= 3 && text[0] == '/' &&
                   text[1] == '*' && (text[2] == '*' || text[2] == '!')) {
            is_documentation = true;
            prefix = 3;
        }
        if (!is_documentation) continue;
        while (prefix < length && (text[prefix] == ' ' || text[prefix] == '\t')) prefix++;
        if (!result.empty()) result.push_back('\n');
        result.append(text + prefix, length - prefix);
    }
    return result;
}

static std::string metadata_documentation(const ASTDecl* declaration) {
    return declaration ? metadata_documentation(&declaration->comments) : std::string();
}

static uint32_t metadata_semantic_type_id(const IRModule* module, const Type* semantic);
static const char* metadata_type_name(const IRType* type);
static bool metadata_nominal_has_origin(const Type* type);

static const Type* metadata_semantic_type(const IRType* type) {
    return vj::IRTypeView{type}.semantic_type();
}

static uint32_t metadata_type_id(const IRModule* module, const IRType* type) {
    if (!module || !type) return 0;
    auto const types = vj::IRModuleView{module}.types();
    for (size_t i = 0; i < types.size(); i++) {
        if (types[i] == type) return static_cast<uint32_t>(i + 1);
    }
    // Function signatures may reference a compiler-created IR wrapper rather
    // than the canonical module type object. Resolve that edge through the
    // semantic type identity before emitting a zero edge.
    if (const Type* semantic = metadata_semantic_type(type)) {
        uint32_t const semantic_id = metadata_semantic_type_id(module, semantic);
        if (semantic_id != 0) return semantic_id;
        if (metadata_nominal_has_origin(semantic)) return 0;
    }
    const char* name = metadata_type_name(type);
    if (name && name[0] != '\0') {
        for (size_t i = 0; i < types.size(); i++) {
            const IRType* candidate = types[i];
            if (candidate && strcmp(metadata_type_name(candidate), name) == 0) {
                return static_cast<uint32_t>(i + 1);
            }
        }
    }
    return 0;
}

static const char* metadata_type_name(const IRType* type) {
    if (!type) return "unknown";
    auto const type_view = vj::IRTypeView{type};
    if (!type_view.name().empty()) return type_view.name().data();
    switch (static_cast<IRTypeKind>(type_view.kind())) {
        case IR_TYPE_VOID: return "void";
        case IR_TYPE_I1: return "bool";
        case IR_TYPE_I8: return "i8";
        case IR_TYPE_I16: return "i16";
        case IR_TYPE_I32: return "i32";
        case IR_TYPE_I64: return "int";
        case IR_TYPE_ANY: return "any";
        case IR_TYPE_F32: return "f32";
        case IR_TYPE_F64: return "float";
        case IR_TYPE_PTR: return "pointer";
        case IR_TYPE_ARRAY: return "array";
        case IR_TYPE_STRUCT: return "struct";
        case IR_TYPE_FUNCTION: return "function";
        case IR_TYPE_STRING: return "string";
    }
    return "unknown";
}

static uint32_t metadata_debug_local_type_id(const BCModule* module,
                                             const IRModule* ir_module,
                                             const BCLocalInfo* local) {
    if (!module || !ir_module || !local || local->type_idx >= module->const_pool.count) return 0;
    const BCConstant* constant = &module->const_pool.entries[local->type_idx];
    const char* descriptor = bc_const_get_string(module, constant);
    if (!descriptor || strncmp(descriptor, "type:", 5) != 0) return 0;
    const char* separator = strchr(descriptor + 5, ':');
    if (!separator || !separator[1]) return 0;
    const char* name = separator + 1;
    auto const types = vj::IRModuleView{ir_module}.types();
    for (size_t index = 0; index < types.size(); index++) {
        const IRType* candidate = types[index];
        if (candidate && strcmp(metadata_type_name(candidate), name) == 0) {
            return static_cast<uint32_t>(index + 1);
        }
    }
    return 0;
}

static bool metadata_is_map_semantic(const Type* semantic) {
    if (!semantic) return false;
    const auto view = vj::TypeView{semantic};
    return view.kind() == vj::TypeKindEnum::Struct && view.name() == "Map";
}

static const char* metadata_export_name(const char* name, size_t* length_out) {
    if (length_out) *length_out = 0;
    if (!name) return nullptr;
    const char* display = strrchr(name, ':');
    if (display && display > name && display[-1] == ':') {
        display++;
    } else {
        display = name;
    }
    size_t display_length = strlen(display);
    const char* overload = strstr(display, "$overload");
    if (overload && overload > display && overload[9] != '\0') {
        bool digits = true;
        for (const char* cursor = overload + 9; *cursor; ++cursor) {
            if (*cursor < '0' || *cursor > '9') {
                digits = false;
                break;
            }
        }
        if (digits) display_length = static_cast<size_t>(overload - display);
    }
    if (length_out) *length_out = display_length;
    return display;
}

static uint32_t metadata_function_id(const IRModule* module, const IRFunction* target) {
    if (!module || !target) return 0;
    uint32_t id = 0;
    auto function_view = vj::IRModuleView{module}.first_function();
    while (function_view) {
        if (function_view.is_declaration() || function_view.is_external()) {
            function_view = function_view.next();
            continue;
        }
        id++;
        if (function_view.raw() == target) return id;
        function_view = function_view.next();
    }
    return 0;
}

static bool is_generic_source_function(const IRFunction* function) {
    if (!function || !function->metadata_declaration) return false;
    const auto* declaration =
        static_cast<const ASTDecl*>(function->metadata_declaration);
    return declaration->type == ASTDeclType::DECL_FUNCTION &&
           declaration->as.func.type_param_count > 0;
}

static bool is_known_generic_source_name(const char* name) {
    if (!name) return false;
    constexpr std::string_view prefix = "stdlib/std/array.vj::";
    return std::string_view{name}.starts_with(prefix) &&
           std::string_view{name} != "stdlib/std/array.vj::newArray";
}

static bool is_generic_function_value(const IRValue* value) {
    if (!value || !value->type) return false;
    auto const type_view = vj::IRTypeView{value->type};
    const Type* semantic_type = type_view.semantic_type();
    return semantic_type &&
           !vj::TypeView(semantic_type).function_type_parameters().empty();
}

static VjTypeKind metadata_runtime_kind(const IRType* type);

static bool source_type_has_managed_boundary(const ASTTypeExpr* type_expr,
                                             const char* type_name,
                                             size_t type_name_length) {
    const char* name = type_name;
    size_t length = type_name_length;
    if (type_expr && type_expr->kind == AST_TYPE_NAMED) {
        name = type_expr->as.named.name;
        length = type_expr->as.named.length;
    }
    if (!name || length == 0) return false;
    if ((length == 3 && strncmp(name, "int", 3) == 0) ||
        (length == 4 && strncmp(name, "bool", 4) == 0) ||
        (length == 5 && strncmp(name, "float", 5) == 0) ||
        (length == 6 && strncmp(name, "double", 6) == 0) ||
        (length == 4 && strncmp(name, "byte", 4) == 0) ||
        (length == 4 && strncmp(name, "void", 4) == 0)) {
        return false;
    }
    // Named source types, including App/Request/Response and object/any,
    // carry managed identity even when their lowered IR representation is a
    // handle-shaped integer with no retained metadata kind. The parser keeps
    // some declarations in the legacy textual type-name slots, so do not
    // require an AST_TYPE_NAMED node here.
    return true;
}

static bool is_managed_aggregate_type(const IRType* type) {
    if (!type) return false;
    switch (static_cast<IRTypeKind>(vj::IRTypeView{type}.kind())) {
        case IR_TYPE_ARRAY:
        case IR_TYPE_STRUCT:
        case IR_TYPE_FUNCTION:
            return true;
        default:
            break;
    }
    const VjTypeKind runtime_kind = metadata_runtime_kind(type);
    return runtime_kind == VJ_TYPE_ARRAY || runtime_kind == VJ_TYPE_STRUCT ||
           runtime_kind == VJ_TYPE_INTERFACE || runtime_kind == VJ_TYPE_MAP ||
           runtime_kind == VJ_TYPE_UNION || runtime_kind == VJ_TYPE_FUNCTION ||
           runtime_kind == VJ_TYPE_ANY || runtime_kind == VJ_TYPE_OPAQUE;
}

static bool has_managed_aggregate_boundary(const IRFunction* function) {
    if (!function) return false;
    const auto function_type = vj::IRFunctionView{function}.type();
    if (is_managed_aggregate_type(function_type.function_return_type().raw())) {
        return true;
    }
    for (const IRType* parameter : function_type.function_parameters()) {
        if (is_managed_aggregate_type(parameter)) return true;
    }
    if (function->metadata_declaration) {
        const auto* declaration =
            static_cast<const ASTDecl*>(function->metadata_declaration);
        if (declaration->type == ASTDeclType::DECL_FUNCTION) {
            const ASTFuncDecl& source = declaration->as.func;
            if (source_type_has_managed_boundary(source.return_type_expr,
                                                 source.return_type,
                                                 source.return_type_length)) {
                return true;
            }
            for (size_t index = 0; index < source.param_count; ++index) {
                const ASTParam& parameter = source.params[index];
                if (source_type_has_managed_boundary(parameter.type_expr,
                                                     parameter.type_name,
                                                     parameter.type_name_length)) {
                    return true;
                }
            }
        }
    }
    return false;
}

static VjTypeKind metadata_runtime_kind(const IRType* type) {
    auto const type_view = vj::IRTypeView{type};
    if (type_view.metadata_kind() != 0) {
        return static_cast<VjTypeKind>(type_view.metadata_kind() - 1);
    }
    if (const Type* semantic = metadata_semantic_type(type)) {
        if (semantic) {
            if (metadata_is_map_semantic(semantic)) return VJ_TYPE_MAP;
            switch (vj::TypeView{semantic}.c_kind()) {
                case TYPE_STRUCT: return VJ_TYPE_STRUCT;
                case TYPE_INTERFACE: return VJ_TYPE_INTERFACE;
                case TYPE_UNION: return VJ_TYPE_UNION;
                default: break;
            }
        }
    }
    if (!type) return VJ_TYPE_OPAQUE;
    switch (static_cast<IRTypeKind>(vj::IRTypeView{type}.kind())) {
        case IR_TYPE_VOID: return VJ_TYPE_VOID;
        case IR_TYPE_I1: return VJ_TYPE_BOOL;
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32:
        case IR_TYPE_I64: return VJ_TYPE_INT;
        case IR_TYPE_ANY: return VJ_TYPE_ANY;
        case IR_TYPE_F32:
        case IR_TYPE_F64: return VJ_TYPE_FLOAT;
        case IR_TYPE_PTR: return VJ_TYPE_OPAQUE;
        case IR_TYPE_ARRAY: return VJ_TYPE_ARRAY;
        case IR_TYPE_STRUCT: return VJ_TYPE_STRUCT;
        case IR_TYPE_FUNCTION: return VJ_TYPE_FUNCTION;
        case IR_TYPE_STRING: return VJ_TYPE_STRING;
    }
    return VJ_TYPE_OPAQUE;
}

static const TypeParam* metadata_type_params(const IRType* type, size_t* count_out) {
    if (count_out) *count_out = 0;
    const Type* semantic = metadata_semantic_type(type);
    if (!semantic) return nullptr;
    const auto view = vj::TypeView{semantic};
    if (view.kind() == vj::TypeKindEnum::Struct) {
        auto const params = view.struct_type_parameters();
        if (count_out) *count_out = params.size();
        return params.empty() ? nullptr : params.data();
    }
    if (view.kind() == vj::TypeKindEnum::Interface) {
        auto const params = view.interface_type_parameters();
        if (count_out) *count_out = params.size();
        return params.empty() ? nullptr : params.data();
    }
    return nullptr;
}

static bool metadata_nominal_has_origin(const Type* type) {
    if (!type) return false;
    if (type->kind == TYPE_STRUCT) {
        return type->as.structure.defining_module_path ||
               type->as.structure.has_declaration_offset;
    }
    if (type->kind == TYPE_INTERFACE) {
        return type->as.interface_type.defining_module_path ||
               type->as.interface_type.has_declaration_offset;
    }
    return false;
}

static bool metadata_same_nominal_declaration(const Type* left, const Type* right) {
    if (!left || !right || left->kind != right->kind) return false;
    if (left->kind != TYPE_STRUCT && left->kind != TYPE_INTERFACE) return true;
    const char* left_owner = left->kind == TYPE_STRUCT
            ? left->as.structure.defining_module_path
            : left->as.interface_type.defining_module_path;
    const char* right_owner = right->kind == TYPE_STRUCT
            ? right->as.structure.defining_module_path
            : right->as.interface_type.defining_module_path;
    bool const left_has_offset = left->kind == TYPE_STRUCT
            ? left->as.structure.has_declaration_offset
            : left->as.interface_type.has_declaration_offset;
    bool const right_has_offset = right->kind == TYPE_STRUCT
            ? right->as.structure.has_declaration_offset
            : right->as.interface_type.has_declaration_offset;
    if (!left_owner && !right_owner && !left_has_offset && !right_has_offset) return true;
    if (!left_owner || !right_owner || !left_has_offset || !right_has_offset ||
        strcmp(left_owner, right_owner) != 0) return false;
    size_t const left_offset = left->kind == TYPE_STRUCT
                ? left->as.structure.declaration_offset
                : left->as.interface_type.declaration_offset;
    size_t const right_offset = right->kind == TYPE_STRUCT
                ? right->as.structure.declaration_offset
                : right->as.interface_type.declaration_offset;
    return left_offset == right_offset;
}

static bool metadata_semantic_shape_equal(const Type* left, const Type* right, size_t depth = 0) {
    if (left == right) return true;
    if (!left || !right || depth > 16) return false;
    const auto left_view = vj::TypeView{left};
    const auto right_view = vj::TypeView{right};
    if (left_view.kind() != right_view.kind() ||
        !metadata_same_nominal_declaration(left, right)) return false;
    auto const left_name = left_view.name();
    auto const right_name = right_view.name();
    auto const left_args = left_view.kind() == vj::TypeKindEnum::Struct
                               ? left_view.struct_applied_arguments()
                               : left_view.interface_applied_arguments();
    auto const right_args = right_view.kind() == vj::TypeKindEnum::Struct
                                ? right_view.struct_applied_arguments()
                                : right_view.interface_applied_arguments();
    if (!left_name.empty() || !right_name.empty()) {
        if (left_name != right_name || left_args.size() != right_args.size()) {
            return false;
        }
        for (size_t index = 0; index < left_args.size(); index++) {
            if (!metadata_semantic_shape_equal(left_args[index], right_args[index], depth + 1)) {
                return false;
            }
        }
    }
    return true;
}

static uint32_t metadata_semantic_type_id(const IRModule* module, const Type* semantic) {
    if (!module || !semantic) return 0;
    auto const types = vj::IRModuleView{module}.types();
    for (size_t index = 0; index < types.size(); index++) {
        const IRType* candidate = types[index];
        if (candidate && metadata_semantic_type(candidate) == semantic) {
            return static_cast<uint32_t>(index + 1);
        }
    }
    const char* expected_name = nullptr;
    size_t expected_length = 0;
    VjTypeKind expected_kind = VJ_TYPE_OPAQUE;
    const auto semantic_view = vj::TypeView{semantic};
    switch (semantic_view.c_kind()) {
        case TYPE_VOID: expected_name = "void"; expected_length = 4; expected_kind = VJ_TYPE_VOID; break;
        case TYPE_NULL: expected_name = "null"; expected_length = 4; expected_kind = VJ_TYPE_NULL; break;
        case TYPE_BOOL: expected_name = "bool"; expected_length = 4; expected_kind = VJ_TYPE_BOOL; break;
        case TYPE_INT: expected_name = "int"; expected_length = 3; expected_kind = VJ_TYPE_INT; break;
        case TYPE_FLOAT: expected_name = "float"; expected_length = 5; expected_kind = VJ_TYPE_FLOAT; break;
        case TYPE_STRING: expected_name = "string"; expected_length = 6; expected_kind = VJ_TYPE_STRING; break;
        case TYPE_ANY: expected_name = "any"; expected_length = 3; expected_kind = VJ_TYPE_ANY; break;
        case TYPE_STRUCT:
            expected_name = semantic_view.name().data();
            expected_length = semantic_view.name().size();
            expected_kind = metadata_is_map_semantic(semantic) ? VJ_TYPE_MAP : VJ_TYPE_STRUCT;
            break;
        case TYPE_INTERFACE:
            expected_name = semantic_view.name().data();
            expected_length = semantic_view.name().size();
            expected_kind = VJ_TYPE_INTERFACE;
            break;
        default: return 0;
    }
    for (size_t index = 0; index < types.size(); index++) {
        const IRType* candidate = types[index];
        if (!candidate || metadata_runtime_kind(candidate) != expected_kind) continue;
        if (metadata_semantic_type(candidate) == semantic) {
            return static_cast<uint32_t>(index + 1);
        }
        const char* name = metadata_type_name(candidate);
        if (expected_name && name && strlen(name) == expected_length &&
            memcmp(name, expected_name, expected_length) == 0) {
            if (const Type* candidate_semantic = metadata_semantic_type(candidate);
                candidate_semantic &&
                !metadata_semantic_shape_equal(semantic, candidate_semantic)) {
                continue;
            }
            if (!metadata_semantic_type(candidate) &&
                metadata_nominal_has_origin(semantic)) {
                continue;
            }
            return static_cast<uint32_t>(index + 1);
        }
    }

    // A generic parent such as Readable<T> can be present only as a semantic
    // instantiation while the artifact owns the canonical declaration Readable.
    // Parent edges describe declaration identity, so retain that canonical
    // descriptor when no instantiated IR type was emitted.
    if (semantic_view.c_kind() == TYPE_INTERFACE && expected_name) {
        for (size_t index = 0; index < types.size(); index++) {
            const IRType* candidate = types[index];
            if (!candidate || metadata_runtime_kind(candidate) != expected_kind) continue;
            const char* name = metadata_type_name(candidate);
            if (name && strlen(name) == expected_length &&
                memcmp(name, expected_name, expected_length) == 0 &&
                (metadata_semantic_type(candidate)
                     ? metadata_same_nominal_declaration(
                           semantic, metadata_semantic_type(candidate))
                     : !metadata_nominal_has_origin(semantic))) {
                return static_cast<uint32_t>(index + 1);
            }
        }
    }
    return 0;
}

static uint32_t metadata_element_type_id(const IRModule* module, const IRType* type) {
    if (!module || !type) return 0;
    auto const type_view = vj::IRTypeView{type};
    if (type_view.kind() == vj::IRTypeKindEnum::Array) {
        return metadata_type_id(module, type_view.array_element_type().raw());
    }
    if (type_view.kind() == vj::IRTypeKindEnum::Ptr) {
        return metadata_type_id(module, type_view.pointee_type().raw());
    }
    if (const Type* semantic = metadata_semantic_type(type)) {
        const auto semantic_view = vj::TypeView{semantic};
        if (const auto* array = semantic_view.as_array()) {
            return metadata_semantic_type_id(module, array->element_type);
        }
        if (const auto* pointer = semantic_view.as_pointer()) {
            return metadata_semantic_type_id(module, pointer->pointee_type);
        }
        if (const auto* reference = semantic_view.as_reference()) {
            return metadata_semantic_type_id(module, reference->referenced_type);
        }
    }
    return 0;
}

static const IRFunction* metadata_find_function(const IRModule* module, const char* name) {
    if (!module || !name) return nullptr;
    auto function_view = vj::IRModuleView{module}.first_function();
    while (function_view) {
        if (function_view.is_declaration() || function_view.is_external()) {
            function_view = function_view.next();
            continue;
        }
        size_t length = 0;
        const char* display = metadata_export_name(
            function_view.name().empty() ? nullptr : function_view.name().data(), &length);
        if (display && strcmp(display, name) == 0) return function_view.raw();
        function_view = function_view.next();
    }
    return nullptr;
}

static bool metadata_function_has_reflection_export(const IRModule* module,
                                                    const IRFunction* function) {
    auto const function_view = vj::IRFunctionView{function};
    if (!module || !function_view || function_view.name().empty()) return false;
    for (const IRReflectionExport& entry : vj::IRModuleView{module}.reflection_exports()) {
        if (entry.kind != VJ_MODULE_EXPORT_FUNCTION) continue;
        if ((entry.link_name && strcmp(entry.link_name, function_view.name().data()) == 0) ||
            (entry.origin_name && strcmp(entry.origin_name, function_view.name().data()) == 0)) {
            return true;
        }
    }
    return false;
}

static uint32_t metadata_reflection_type_id(const IRModule* module,
                                            const IRReflectionExport* export_entry) {
    if (!module || !export_entry) return 0;
    if (export_entry->semantic_type) {
        uint32_t id = metadata_semantic_type_id(module, export_entry->semantic_type);
        if (id != 0) return id;
    }
    const char* name = export_entry->origin_name ? export_entry->origin_name : export_entry->name;
    auto const types = vj::IRModuleView{module}.types();
    for (size_t i = 0; i < types.size(); i++) {
        const IRType* type = types[i];
        if (!type || (metadata_runtime_kind(type) != VJ_TYPE_STRUCT &&
                      metadata_runtime_kind(type) != VJ_TYPE_ENUM &&
                      metadata_runtime_kind(type) != VJ_TYPE_INTERFACE)) continue;
        size_t length = 0;
        const char* display = metadata_export_name(metadata_type_name(type), &length);
        if (display && name && strcmp(display, name) == 0) return static_cast<uint32_t>(i + 1);
    }
    return 0;
}

static bool metadata_reflection_has_name(const IRModule* module, const char* name) {
    if (!module || !name) return false;
    for (const IRReflectionExport& entry : vj::IRModuleView{module}.reflection_exports()) {
        if (entry.name && strcmp(entry.name, name) == 0) return true;
    }
    return false;
}

static const char* metadata_ast_type_name(const ASTTypeExpr* type, size_t* length_out) {
    if (length_out) *length_out = 0;
    if (!type) return nullptr;
    if (type->kind == AST_TYPE_NAMED || type->kind == AST_TYPE_GENERIC_PARAM) {
        if (length_out) *length_out = type->as.named.length;
        return type->as.named.name;
    }
    return nullptr;
}

static uint32_t metadata_ast_type_id(const IRModule* module, const ASTTypeExpr* type) {
    size_t length = 0;
    const char* name = metadata_ast_type_name(type, &length);
    if (!module || !name) return 0;
    auto const types = vj::IRModuleView{module}.types();
    for (size_t index = 0; index < types.size(); index++) {
        const IRType* candidate = types[index];
        const char* candidate_name = metadata_type_name(candidate);
        if (candidate_name && strlen(candidate_name) == length &&
            memcmp(candidate_name, name, length) == 0) {
            return static_cast<uint32_t>(index + 1);
        }
    }
    return 0;
}

static const char* metadata_source_file(const IRModule* ir_module) {
    if (!ir_module) return nullptr;
    auto function_view = vj::IRModuleView{ir_module}.first_function();
    while (function_view) {
        auto block_view = function_view.first_block();
        while (block_view) {
            auto instruction_view = block_view.first_instruction();
            while (instruction_view) {
                const IRInstruction* instruction = instruction_view.raw();
                if (instruction->debug_loc.file && instruction->debug_loc.file[0] != '\0') {
                    return instruction->debug_loc.file;
                }
                instruction_view = instruction_view.next();
            }
            block_view = block_view.next();
        }
        function_view = function_view.next();
    }
    return nullptr;
}

static bool metadata_read_source_snapshot(const char* source_file,
                                          std::vector<uint8_t>* snapshot,
                                          uint64_t* identity) {
    if (!source_file || !snapshot || !identity) return false;
    snapshot->clear();
    *identity = 1469598103934665603ULL;
    std::ifstream input(source_file, std::ios::binary | std::ios::ate);
    if (!input) return false;
    std::streampos const end = input.tellg();
    if (end < 0 || static_cast<uint64_t>(end) > BC_MAX_EMBEDDED_SOURCE_SNAPSHOT_SIZE) {
        return false;
    }
    size_t const size = static_cast<size_t>(end);
    snapshot->resize(size);
    input.seekg(0, std::ios::beg);
    if (size > 0 && !input.read(reinterpret_cast<char*>(snapshot->data()),
                                static_cast<std::streamsize>(size))) {
        snapshot->clear();
        return false;
    }
    for (uint8_t byte : *snapshot) {
        *identity ^= byte;
        *identity *= 1099511628211ULL;
    }
    if (*identity == 0) *identity = 1;
    return true;
}

/* Return the exclusive source bound of a default expression without parsing
 * or evaluating it. The lexer has already validated the artifact; this small
 * scanner only respects strings and balanced delimiters so callers can use
 * moduleSourceSlice(start, end) to retrieve the original expression. */
static uint32_t metadata_expression_end_offset(const std::vector<uint8_t>& source,
                                               uint32_t start) {
    if (start >= source.size()) return 0;
    size_t index = start;
    size_t depth = 0;
    char quote = 0;
    bool escaped = false;
    for (; index < source.size(); index++) {
        char c = static_cast<char>(source[index]);
        if (quote != 0) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == quote) quote = 0;
            continue;
        }
        if (c == '"' || c == '\'') { quote = c; continue; }
        if (c == '(' || c == '[' || c == '{') { depth++; continue; }
        if (c == ')' || c == ']' || c == '}') {
            if (depth == 0) break;
            depth--;
            continue;
        }
        if (depth == 0 && (c == ',' || c == ';' || c == '\n' || c == '\r')) break;
    }
    while (index > start && (source[index - 1] == ' ' || source[index - 1] == '\t')) index--;
    return static_cast<uint32_t>(index);
}

static void metadata_write_source_span(std::vector<uint8_t>* data, const ASTDecl* declaration) {
    Location const start = declaration ? declaration->location : Location{};
    Location const end = declaration ? declaration->end_location : Location{};
    metadata_write_u32(data, static_cast<uint32_t>(start.line));
    metadata_write_u32(data, static_cast<uint32_t>(start.column));
    metadata_write_u32(data, static_cast<uint32_t>(start.offset));
    metadata_write_u32(data, static_cast<uint32_t>(end.line));
    metadata_write_u32(data, static_cast<uint32_t>(end.column));
    metadata_write_u32(data, static_cast<uint32_t>(end.offset));
}

static uint32_t metadata_function_flags(const IRFunction* function) {
    auto const function_view = vj::IRFunctionView{function};
    if (!function_view) return VJ_FUNCTION_NONE;
    // Public export is the current explicit reflection opt-in. Private
    // implementation functions remain callable through normal typed code but
    // cannot pass the L3 reflection authorization gate.
    uint32_t flags = function_view.is_exported() ? VJ_FUNCTION_REFLECTABLE : VJ_FUNCTION_NONE;
    if (function_view.is_closure()) flags |= VJ_FUNCTION_CLOSURE;
    if (function_view.is_async()) flags |= VJ_FUNCTION_ASYNC;
    if (function_view.type().is_variadic()) {
        flags |= VJ_FUNCTION_VARIADIC;
    }
    return flags;
}

static bool metadata_method_owner_matches(const IRType* type, const IRFunction* function,
                                          const char** method_name_out) {
    auto const type_view = vj::IRTypeView{type};
    auto const function_view = vj::IRFunctionView{function};
    if (!type_view || !function_view || !type_view.is_struct() || type_view.name().empty() ||
        function_view.name().empty()) {
        return false;
    }
    size_t const owner_length = type_view.name().size();
    const char* function_name = function_view.name().data();
    const char* owner = function_name;
    while ((owner = strstr(owner, type_view.name().data())) != nullptr) {
        bool const starts_at_boundary = owner == function_name ||
                                       (owner - function_name >= 2 && owner[-1] == ':' &&
                                        owner[-2] == ':');
        if (starts_at_boundary && owner[owner_length] == ':' &&
            owner[owner_length + 1] == ':') {
            if (method_name_out) *method_name_out = owner + owner_length + 2;
            return true;
        }
        owner += owner_length;
    }
    return false;
}

static bool metadata_emit_module(BCModule* module, const IRModule* ir_module) {
    if (!module || !ir_module) return false;
    const char* source_file = metadata_source_file(ir_module);
    if (module->metadata_profile == BC_METADATA_PROFILE_FULL && !source_file) {
        return false;
    }
    std::vector<uint8_t> source_snapshot;
    uint64_t source_snapshot_identity = 0;
    if (module->metadata_profile == BC_METADATA_PROFILE_FULL &&
        !metadata_read_source_snapshot(source_file, &source_snapshot, &source_snapshot_identity)) {
        return false;
    }

    std::vector<uint8_t> data;
    data.reserve(128);
    metadata_write_u32(&data, BC_METADATA_MAGIC);
    metadata_write_u32(&data, BC_METADATA_VERSION);
    metadata_write_u8(&data, static_cast<uint8_t>(module->metadata_profile));
    metadata_write_u8(&data, 0);
    metadata_write_u8(&data, 0);
    metadata_write_u8(&data, 0);
    metadata_write_u64(&data, 0); // Filled after the complete artifact is emitted.

    bool const retain_graph = module->metadata_profile != BC_METADATA_PROFILE_MINIMAL;
    uint32_t emitted_function_count = 0;
    auto function_view = vj::IRModuleView{ir_module}.first_function();
    while (function_view) {
        if (!function_view.is_declaration() && !function_view.is_external()) {
            emitted_function_count++;
        }
        function_view = function_view.next();
    }
    auto const module_types = vj::IRModuleView{ir_module}.types();
    auto const module_exports = vj::IRModuleView{ir_module}.reflection_exports();
    metadata_write_u32(&data, retain_graph ? static_cast<uint32_t>(module_types.size()) : 0);
    metadata_write_u32(&data, retain_graph ? emitted_function_count : 0);

    uint32_t export_count = 0;
    if (!module_exports.empty()) {
        for (const IRReflectionExport& entry : module_exports) {
            if (entry.kind <= VJ_MODULE_EXPORT_MODULE) {
                export_count++;
            }
        }
    }
    function_view = vj::IRModuleView{ir_module}.first_function();
    while (function_view) {
        if (!function_view.is_declaration() && !function_view.is_external() &&
            function_view.is_exported()) {
            if (!metadata_function_has_reflection_export(ir_module, function_view.raw())) {
                export_count++;
            }
        }
        function_view = function_view.next();
    }
    for (size_t type = 0; type < module_types.size(); type++) {
        const IRType* reflected = module_types[type];
        if (reflected &&
            vj::IRTypeView{reflected}.metadata_visibility() == VJ_METADATA_PUBLIC &&
            (metadata_runtime_kind(reflected) == VJ_TYPE_STRUCT ||
             metadata_runtime_kind(reflected) == VJ_TYPE_ENUM ||
             metadata_runtime_kind(reflected) == VJ_TYPE_INTERFACE)) {
            size_t name_length = 0;
            const char* name = metadata_export_name(metadata_type_name(reflected), &name_length);
            if (!metadata_reflection_has_name(ir_module, name)) {
                export_count++;
            }
        }
    }
    metadata_write_u32(&data, retain_graph ? export_count : 0);
    auto const ir_module_view = vj::IRModuleView{ir_module};
    if (!metadata_write_string(&data, ir_module_view.name().data())) return false;

    for (size_t i = 0; retain_graph && i < module_types.size(); i++) {
        const IRType* type = module_types[i];
        if (!type) return false;
        metadata_write_u32(&data, static_cast<uint32_t>(i + 1));
        metadata_write_u8(&data, static_cast<uint8_t>(metadata_runtime_kind(type)));
        metadata_write_u32(&data, 0);
        if (!metadata_write_string(&data, metadata_type_name(type))) return false;
        if ((type->defining_module_path != nullptr) !=
            type->has_declaration_offset ||
            (type->defining_module_path && type->defining_module_path[0] == '\0')) return false;
        if (!metadata_write_string(&data, type->defining_module_path)) return false;
        metadata_write_u8(&data, type->has_declaration_offset ? 1 : 0);
        metadata_write_u64(&data, type->has_declaration_offset
                                      ? static_cast<uint64_t>(type->declaration_offset) : 0);
        metadata_write_u32(&data, metadata_element_type_id(ir_module, type));
        uint32_t key_type_id = 0;
        uint32_t value_type_id = 0;
        const Type* semantic_type = metadata_semantic_type(type);
        std::optional<vj::TypeView> semantic_view;
        if (semantic_type) semantic_view.emplace(semantic_type);
        const bool is_semantic_struct =
            semantic_view && semantic_view->kind() == vj::TypeKindEnum::Struct;
        const bool is_semantic_interface =
            semantic_view && semantic_view->kind() == vj::TypeKindEnum::Interface;
        const auto struct_args = is_semantic_struct
                                     ? semantic_view->struct_applied_arguments()
                                     : std::span<const Type* const>{};
        const auto interface_bases = is_semantic_interface
                                         ? semantic_view->interface_bases()
                                         : std::span<const Type* const>{};
        const auto interface_fields = is_semantic_interface
                                          ? semantic_view->interface_fields()
                                          : std::span<const TypeInterfaceField>{};
        const auto interface_methods = is_semantic_interface
                                           ? semantic_view->interface_methods()
                                           : std::span<const TypeInterfaceMethod>{};
        if (is_semantic_struct && metadata_is_map_semantic(semantic_type) &&
            struct_args.size() >= 2) {
            key_type_id = metadata_semantic_type_id(
                ir_module, struct_args[0]);
            value_type_id = metadata_semantic_type_id(
                ir_module, struct_args[1]);
        }
        metadata_write_u32(&data, key_type_id);
        metadata_write_u32(&data, value_type_id);
        metadata_write_u32(&data, 0); // parent type: multiple interface bases remain ordered edges
        size_t parent_count = 0;
        const Type* const* parents = nullptr;
        if (is_semantic_interface) {
            parent_count = interface_bases.size();
            parents = interface_bases.data();
        }
        metadata_write_u32(&data, static_cast<uint32_t>(parent_count));
        for (size_t parent = 0; parent < parent_count; parent++) {
            metadata_write_u32(&data, metadata_semantic_type_id(ir_module, parents[parent]));
        }
        if (module->metadata_profile == BC_METADATA_PROFILE_FULL) {
            metadata_write_source_span(
                &data, static_cast<const ASTDecl*>(
                           vj::IRTypeView{type}.metadata_owner_declaration()));
        }

        size_t field_count = vj::IRTypeView{type}.is_struct()
                                 ? vj::IRTypeView{type}.struct_fields().size()
                                 : 0;
        if (is_semantic_interface) {
            field_count = interface_fields.size();
        }
        metadata_write_u32(&data, static_cast<uint32_t>(field_count));
        for (size_t field = 0; field < field_count; field++) {
            const char* field_name = nullptr;
            size_t field_name_length = 0;
            if (field < interface_fields.size()) {
                field_name = interface_fields[field].name;
                field_name_length = interface_fields[field].name_length;
            } else if (auto const field_names = vj::IRTypeView{type}.struct_field_names();
                       field < field_names.size()) {
                field_name = field_names[field];
                field_name_length = field_name ? strlen(field_name) : 0;
            }
            if (!metadata_write_string_n(&data, field_name, field_name_length)) return false;
            uint32_t field_type_id = 0;
            if (field < interface_fields.size()) {
                field_type_id = metadata_semantic_type_id(
                    ir_module, interface_fields[field].type);
            } else if (auto const field_types = vj::IRTypeView{type}.struct_fields();
                       field < field_types.size()) {
                const IRType* field_type = field_types[field];
                if (const Type* field_semantic = metadata_semantic_type(field_type)) {
                    field_type_id = metadata_semantic_type_id(ir_module, field_semantic);
                } else {
                    field_type_id = metadata_type_id(ir_module, field_type);
                }
            }
            metadata_write_u32(&data, field_type_id);
            uint32_t field_flags = VJ_TYPEFIELD_READABLE | VJ_TYPEFIELD_WRITABLE;
            VjMetadataVisibility field_visibility = VJ_METADATA_INTERNAL;
            const ASTStructDecl* struct_decl = nullptr;
            if (vj::IRTypeView{type}.metadata_declaration() &&
                metadata_runtime_kind(type) == VJ_TYPE_STRUCT) {
                struct_decl = static_cast<const ASTStructDecl*>(
                    vj::IRTypeView{type}.metadata_declaration());
                if (field < struct_decl->field_count && struct_decl->fields[field].is_public) {
                    field_visibility = VJ_METADATA_PUBLIC;
                }
                if (field < struct_decl->field_count && struct_decl->fields[field].is_readonly) {
                    field_flags = VJ_TYPEFIELD_READABLE | VJ_TYPEFIELD_READONLY;
                }
            }
            if (field < interface_fields.size() && interface_fields[field].is_readonly) {
                field_flags = VJ_TYPEFIELD_READABLE | VJ_TYPEFIELD_READONLY;
                field_visibility = VJ_METADATA_PUBLIC;
            }
            field_flags |= static_cast<uint32_t>(field_visibility)
                           << VJ_TYPEFIELD_VISIBILITY_SHIFT;
            metadata_write_u32(&data, field_flags);
            if (module->metadata_profile == BC_METADATA_PROFILE_FULL) {
                const CommentTrivia* comments = nullptr;
                if (vj::IRTypeView{type}.metadata_declaration() &&
                    metadata_runtime_kind(type) == VJ_TYPE_STRUCT) {
                    const ASTStructDecl* struct_decl =
                        static_cast<const ASTStructDecl*>(
                            vj::IRTypeView{type}.metadata_declaration());
                    if (field < struct_decl->field_count) {
                        comments = &struct_decl->fields[field].comments;
                    }
                } else if (vj::IRTypeView{type}.metadata_declaration() &&
                           metadata_runtime_kind(type) == VJ_TYPE_INTERFACE) {
                    const ASTInterfaceDecl* interface_decl =
                        static_cast<const ASTInterfaceDecl*>(
                            vj::IRTypeView{type}.metadata_declaration());
                    if (field < interface_decl->field_count) {
                        comments = &interface_decl->fields[field].comments;
                    }
                }
                std::string const documentation = metadata_documentation(comments);
                if (!metadata_write_string(&data, documentation.c_str())) return false;
                const ASTExpr* default_expression =
                    struct_decl && field < struct_decl->field_count
                        ? struct_decl->fields[field].default_value
                        : nullptr;
                uint8_t default_kind = VJ_FIELD_DEFAULT_NONE;
                if (default_expression) {
                    switch (default_expression->type) {
                        case EXPR_NULL: default_kind = VJ_FIELD_DEFAULT_NULL; break;
                        case EXPR_BOOL: default_kind = VJ_FIELD_DEFAULT_BOOL; break;
                        case EXPR_INTEGER: default_kind = VJ_FIELD_DEFAULT_INT; break;
                        case EXPR_FLOAT: default_kind = VJ_FIELD_DEFAULT_FLOAT; break;
                        case EXPR_STRING: default_kind = VJ_FIELD_DEFAULT_STRING; break;
                        default: default_kind = VJ_FIELD_DEFAULT_UNSUPPORTED; break;
                    }
                }
                metadata_write_u8(&data, default_kind);
                switch (default_kind) {
                    case VJ_FIELD_DEFAULT_BOOL:
                        metadata_write_u64(&data, default_expression->as.bool_lit.value ? 1 : 0);
                        break;
                    case VJ_FIELD_DEFAULT_INT:
                        metadata_write_u64(&data,
                                           static_cast<uint64_t>(
                                               default_expression->as.integer_lit.value));
                        break;
                    case VJ_FIELD_DEFAULT_FLOAT: {
                        uint64_t bits = 0;
                        memcpy(&bits, &default_expression->as.float_lit.value, sizeof(bits));
                        metadata_write_u64(&data, bits);
                        break;
                    }
                    case VJ_FIELD_DEFAULT_STRING:
                        if (!metadata_write_string_n(&data,
                                                     default_expression->as.string_lit.value,
                                                     default_expression->as.string_lit.length)) {
                            return false;
                        }
                        break;
                    default:
                        break;
                }
                metadata_write_u32(&data, default_expression
                                               ? static_cast<uint32_t>(default_expression->location.line)
                                               : 0);
                metadata_write_u32(&data, default_expression
                                               ? static_cast<uint32_t>(default_expression->location.column)
                                               : 0);
                metadata_write_u32(&data, default_expression
                                               ? static_cast<uint32_t>(default_expression->location.offset)
                                               : 0);
                metadata_write_u32(&data, default_expression
                                               ? metadata_expression_end_offset(
                                                     source_snapshot,
                                                     static_cast<uint32_t>(default_expression->location.offset))
                                               : 0);
            }
        }
        size_t method_count = 0;
        if (is_semantic_interface) {
            method_count = interface_methods.size();
        } else {
            auto method_function_view = vj::IRModuleView{ir_module}.first_function();
            while (method_function_view) {
                if (!method_function_view.is_declaration() &&
                    !method_function_view.is_external() &&
                    metadata_method_owner_matches(type, method_function_view.raw(), nullptr)) {
                    method_count++;
                }
                method_function_view = method_function_view.next();
            }
        }
        metadata_write_u32(&data, static_cast<uint32_t>(method_count));
        if (is_semantic_interface) {
            for (size_t method = 0; method < method_count; method++) {
                const TypeInterfaceMethod& entry = interface_methods[method];
                if (!metadata_write_string_n(&data, entry.name, entry.name_length)) return false;
                metadata_write_u32(&data, 0);
                metadata_write_u8(&data, VJ_METADATA_PUBLIC);
                metadata_write_u32(&data, VJ_FUNCTION_REFLECTABLE | VJ_FUNCTION_METHOD);
            }
        } else {
            auto method_function_view = vj::IRModuleView{ir_module}.first_function();
            while (method_function_view) {
                const IRFunction* function = method_function_view.raw();
                const char* method_name = nullptr;
                if (method_function_view.is_declaration() || method_function_view.is_external() ||
                    !metadata_method_owner_matches(type, function, &method_name)) {
                    method_function_view = method_function_view.next();
                    continue;
                }
                uint32_t function_id = 0;
                auto candidate_view = vj::IRModuleView{ir_module}.first_function();
                while (candidate_view) {
                    if (candidate_view.is_declaration() || candidate_view.is_external()) {
                        candidate_view = candidate_view.next();
                        continue;
                    }
                    function_id++;
                    if (candidate_view.raw() == function) break;
                    candidate_view = candidate_view.next();
                }
                if (!metadata_write_string(&data, method_name)) return false;
                metadata_write_u32(&data, function_id);
                metadata_write_u8(&data, method_function_view.is_exported() ? VJ_METADATA_PUBLIC
                                                                              : VJ_METADATA_INTERNAL);
                metadata_write_u32(&data, metadata_function_flags(function) | VJ_FUNCTION_METHOD);
                method_function_view = method_function_view.next();
            }
        }
        size_t generic_count = 0;
        const TypeParam* type_params = metadata_type_params(type, &generic_count);
        metadata_write_u32(&data, static_cast<uint32_t>(generic_count));
        for (size_t parameter = 0; parameter < generic_count; parameter++) {
            const TypeParam& entry = type_params[parameter];
            if (!metadata_write_string_n(&data, entry.name, entry.name_length)) return false;
            metadata_write_u32(&data, metadata_semantic_type_id(ir_module, entry.constraint));
            metadata_write_u32(&data, metadata_semantic_type_id(ir_module, entry.default_type));
        }
        size_t applied_count = 0;
        const Type* applied_owner = semantic_type;
        std::span<const Type* const> applied_arguments;
        if (applied_owner) {
            const auto applied_view = vj::TypeView{applied_owner};
            if (applied_view.kind() == vj::TypeKindEnum::Struct) {
                applied_arguments = applied_view.struct_applied_arguments();
            } else if (applied_view.kind() == vj::TypeKindEnum::Interface) {
                applied_arguments = applied_view.interface_applied_arguments();
            }
        }
        applied_count = applied_arguments.size();
        metadata_write_u32(&data, static_cast<uint32_t>(applied_count));
        for (size_t argument = 0; argument < applied_count; argument++) {
            const Type* applied = applied_arguments[argument];
            metadata_write_u32(&data, metadata_semantic_type_id(ir_module, applied));
        }
        size_t variant_count = 0;
        const ASTEnumDecl* enum_decl = nullptr;
        if (vj::IRTypeView{type}.metadata_declaration() &&
            metadata_runtime_kind(type) == VJ_TYPE_ENUM) {
            enum_decl = static_cast<const ASTEnumDecl*>(
                vj::IRTypeView{type}.metadata_declaration());
            variant_count = enum_decl->variant_count;
        }
        metadata_write_u32(&data, static_cast<uint32_t>(variant_count));
        for (size_t variant = 0; variant < variant_count; variant++) {
            const ASTEnumVariant& entry = enum_decl->variants[variant];
            if (!metadata_write_string_n(&data, entry.name, entry.name_length)) return false;
            size_t payload_count = entry.is_struct_variant ? entry.field_count
                                                            : entry.tuple_type_count;
            metadata_write_u32(&data, static_cast<uint32_t>(payload_count));
            if (entry.is_struct_variant && entry.field_count > 0) {
                for (size_t payload = 0; payload < entry.field_count; payload++) {
                    metadata_write_u32(&data, metadata_ast_type_id(
                        ir_module, entry.fields[payload].type_expr));
                }
            } else {
                for (size_t payload = 0; payload < entry.tuple_type_count; payload++) {
                    metadata_write_u32(&data, metadata_ast_type_id(
                        ir_module, entry.tuple_types[payload]));
                }
            }
            metadata_write_u32(&data, entry.has_data ? 1U : 0U);
        }
        if (module->metadata_profile == BC_METADATA_PROFILE_FULL) {
            std::string const documentation = metadata_documentation(
                static_cast<const ASTDecl*>(
                    vj::IRTypeView{type}.metadata_owner_declaration()));
            if (!metadata_write_string(&data, documentation.c_str())) return false;
        }
    }

    uint32_t function_id = 0;
    function_view = retain_graph ? vj::IRModuleView{ir_module}.first_function()
                                 : vj::IRFunctionView{};
    while (function_view) {
        if (function_view.is_declaration() || function_view.is_external()) {
            function_view = function_view.next();
            continue;
        }
        const IRFunction* function = function_view.raw();
        function_id++;
        metadata_write_u32(&data, function_id);
        metadata_write_u32(&data, metadata_function_flags(function));
        metadata_write_u8(&data, function_view.is_exported() ? VJ_METADATA_PUBLIC
                                                              : VJ_METADATA_PRIVATE);
        if (!metadata_write_string(
                &data, function_view.name().empty() ? nullptr : function_view.name().data()))
            return false;
        auto const function_type = function_view.type();
        auto const return_type = function_type.function_return_type();
        if (!metadata_write_string(&data, return_type ? metadata_type_name(return_type.raw())
                                                       : "unknown")) {
            return false;
        }
        uint32_t return_type_id = return_type ? metadata_type_id(ir_module, return_type.raw()) : 0;
        metadata_write_u32(&data, return_type_id);
        if (module->metadata_profile == BC_METADATA_PROFILE_FULL) {
            metadata_write_source_span(
                &data, static_cast<const ASTDecl*>(function->metadata_declaration));
        }
        auto const parameters = function_view.parameters();
        auto const parameter_types = function_type.function_parameters();
        size_t param_count = function_type.is_function() ? parameter_types.size() : parameters.size();
        metadata_write_u32(&data, static_cast<uint32_t>(param_count));
        auto const defaults = function_view.default_values();
        for (size_t param = 0; param < param_count; param++) {
            const IRValue* value = param < parameters.size() ? parameters[param] : nullptr;
            const IRType* param_type = param < parameter_types.size()
                                           ? parameter_types[param]
                                           : vj::IRValueView{value}.type().raw();
            auto const value_view = vj::IRValueView{value};
            if (!metadata_write_string(
                    &data, value_view.name().empty() ? nullptr : value_view.name().data()))
                return false;
            metadata_write_u32(&data, metadata_type_id(ir_module, param_type));
            const IRDefaultValue* default_value = param < defaults.size() ? &defaults[param] : nullptr;
            uint32_t parameter_flags = VJ_FUNCTION_PARAMETER_NONE;
            if (default_value && default_value->kind != IR_DEFAULT_NONE) {
                parameter_flags |= VJ_FUNCTION_PARAMETER_OPTIONAL;
            }
            metadata_write_u32(&data, parameter_flags);
            uint8_t default_kind = VJ_FUNCTION_DEFAULT_NONE;
            if (default_value) {
                default_kind = static_cast<uint8_t>(default_value->kind);
            }
            data.push_back(default_kind);
            switch (default_kind) {
                case VJ_FUNCTION_DEFAULT_BOOL:
                case VJ_FUNCTION_DEFAULT_INT:
                    metadata_write_u64(&data, static_cast<uint64_t>(default_value->integer));
                    break;
                case VJ_FUNCTION_DEFAULT_FLOAT: {
                    uint64_t bits = 0;
                    memcpy(&bits, &default_value->floating, sizeof(bits));
                    metadata_write_u64(&data, bits);
                    break;
                }
                case VJ_FUNCTION_DEFAULT_STRING:
                    if (!metadata_write_string(&data, default_value->string)) return false;
                    break;
                default:
                    break;
            }
            if (module->metadata_profile == BC_METADATA_PROFILE_FULL) {
                metadata_write_u32(&data, default_value ? default_value->source_line : 0);
                metadata_write_u32(&data, default_value ? default_value->source_column : 0);
                metadata_write_u32(&data, default_value ? default_value->source_offset : 0);
                metadata_write_u32(
                    &data, default_value
                               ? metadata_expression_end_offset(source_snapshot,
                                                                default_value->source_offset)
                               : 0);
            }
        }
        if (module->metadata_profile == BC_METADATA_PROFILE_FULL) {
            size_t const metadata_capture_count = function_view.metadata_capture_count();
            auto const capture_names = function_view.metadata_capture_names();
            auto const capture_types = function_view.metadata_capture_types();
            metadata_write_u32(&data, static_cast<uint32_t>(metadata_capture_count));
            for (size_t capture = 0; capture < metadata_capture_count; capture++) {
                if (!metadata_write_string(
                        &data, capture < capture_names.size() ? capture_names[capture] : nullptr)) {
                    return false;
                }
                metadata_write_u32(
                    &data, metadata_type_id(ir_module,
                                            capture < capture_types.size() ? capture_types[capture]
                                                                            : nullptr));
            }
            std::string const documentation = metadata_documentation(
                static_cast<const ASTDecl*>(function->metadata_declaration));
            if (!metadata_write_string(&data, documentation.c_str())) return false;
        }
        function_view = function_view.next();
    }

    if (!module_exports.empty()) {
        for (const IRReflectionExport& entry : module_exports) {
            if (!retain_graph) break;
            if (entry.kind > VJ_MODULE_EXPORT_MODULE) {
                continue;
            }
            if (!metadata_write_string(&data, entry.name)) return false;
            metadata_write_u8(&data, entry.kind);
            uint32_t type_id = (entry.kind == VJ_MODULE_EXPORT_TYPE ||
                                entry.kind == VJ_MODULE_EXPORT_VARIABLE)
                                   ? metadata_reflection_type_id(ir_module, &entry) : 0;
            uint32_t function_id = 0;
            if (entry.kind == VJ_MODULE_EXPORT_FUNCTION) {
                const IRFunction* function = metadata_find_function(
                    ir_module, entry.link_name ? entry.link_name : entry.name);
                function_id = metadata_function_id(ir_module, function);
            }
            metadata_write_u32(&data, type_id);
            metadata_write_u32(&data, function_id);
            if (!metadata_write_string(&data, entry.origin_module_name) ||
                !metadata_write_string(&data, entry.origin_name) ||
                !metadata_write_string(&data, entry.owner_module_name)) return false;
        }
    }
    function_view = retain_graph ? vj::IRModuleView{ir_module}.first_function()
                                 : vj::IRFunctionView{};
    while (function_view) {
        if (function_view.is_declaration() || function_view.is_external() ||
            !function_view.is_exported()) {
            function_view = function_view.next();
            continue;
        }
        size_t export_name_length = 0;
        const char* export_name = metadata_export_name(
            function_view.name().empty() ? nullptr : function_view.name().data(), &export_name_length);
        if (metadata_function_has_reflection_export(ir_module, function_view.raw())) {
            function_view = function_view.next();
            continue;
        }
        if (!metadata_write_string_n(&data, export_name, export_name_length)) return false;
        metadata_write_u8(&data, VJ_MODULE_EXPORT_FUNCTION);
        metadata_write_u32(&data, 0);
        metadata_write_u32(&data, metadata_function_id(ir_module, function_view.raw()));
        if (!metadata_write_string(&data, vj::IRModuleView{ir_module}.name().data()) ||
            !metadata_write_string(&data, export_name) ||
            !metadata_write_string(&data, vj::IRModuleView{ir_module}.name().data())) return false;
        function_view = function_view.next();
    }
    for (size_t type = 0; retain_graph && type < module_types.size(); type++) {
        const IRType* reflected = module_types[type];
        if (!reflected ||
            vj::IRTypeView{reflected}.metadata_visibility() != VJ_METADATA_PUBLIC ||
            (metadata_runtime_kind(reflected) != VJ_TYPE_STRUCT &&
             metadata_runtime_kind(reflected) != VJ_TYPE_ENUM &&
             metadata_runtime_kind(reflected) != VJ_TYPE_INTERFACE)) continue;
        size_t export_name_length = 0;
        const char* export_name = metadata_export_name(metadata_type_name(reflected), &export_name_length);
        if (metadata_reflection_has_name(ir_module, export_name)) continue;
        if (!metadata_write_string_n(&data, export_name, export_name_length)) return false;
        metadata_write_u8(&data, VJ_MODULE_EXPORT_TYPE);
        metadata_write_u32(&data, static_cast<uint32_t>(type + 1));
        metadata_write_u32(&data, 0);
        if (!metadata_write_string(&data, vj::IRModuleView{ir_module}.name().data()) ||
            !metadata_write_string(&data, export_name) ||
            !metadata_write_string(&data, vj::IRModuleView{ir_module}.name().data())) return false;
    }

    if (module->metadata_profile == BC_METADATA_PROFILE_FULL) {
        if (!metadata_write_string(&data, source_file)) return false;
        metadata_write_u32(&data, static_cast<uint32_t>(source_snapshot.size()));
        metadata_write_u64(&data, source_snapshot_identity);
        data.insert(data.end(), source_snapshot.begin(), source_snapshot.end());
        const ASTProgram* program =
            static_cast<const ASTProgram*>(ir_module->metadata_declaration);
        std::string const module_documentation =
            program ? metadata_documentation(&program->module_comments) : std::string{};
        if (!metadata_write_string(&data, module_documentation.c_str())) return false;
        metadata_write_u32(&data, static_cast<uint32_t>(module->debug_count));
        for (size_t debug = 0; debug < module->debug_count; debug++) {
            const BCDebugInfo* info = &module->debug_info[debug];
            metadata_write_u32(&data, info->func_idx);
            metadata_write_u32(&data, static_cast<uint32_t>(info->line_count));
            for (size_t line = 0; line < info->line_count; line++) {
                metadata_write_u32(&data, info->lines[line].pc);
                metadata_write_u32(&data, info->lines[line].line);
            }
            metadata_write_u32(&data, static_cast<uint32_t>(info->local_count));
            for (size_t local = 0; local < info->local_count; local++) {
                const BCLocalInfo* entry = &info->locals[local];
                const BCConstant* name_constant = bc_const_get(module, entry->name_idx);
                const char* name = name_constant ? bc_const_get_string(module, name_constant) : nullptr;
                if (!metadata_write_string(&data, name)) return false;
                metadata_write_u16(&data, entry->slot);
                metadata_write_u16(&data, entry->type_idx);
                metadata_write_u32(&data, metadata_debug_local_type_id(module, ir_module, entry));
                metadata_write_u32(&data, entry->start_pc);
                metadata_write_u32(&data, entry->end_pc);
            }
        }
    }

    if (data.size() > BC_MAX_BYTECODE_FILE_SIZE) return false;
    uint64_t const identity = metadata_identity(data);
    for (size_t byte = 0; byte < sizeof(identity); byte++) {
        data[12 + byte] = static_cast<uint8_t>((identity >> (byte * 8U)) & 0xFFU);
    }
    uint8_t* owned = static_cast<uint8_t*>(vj_heap_alloc(data.size()));
    if (!owned) return false;
    memcpy(owned, data.data(), data.size());
    vj_heap_free(module->metadata);
    module->metadata = owned;
    module->metadata_size = data.size();
    module->metadata_profile = static_cast<BCMetadataProfile>(data[8]);
    module->metadata_identity = identity;
    return true;
}

// ============================================================================
// Emitter Context
// ============================================================================

#define MAX_LABELS 2048
#define MAX_LOCAL_MAP 4096
#define MAX_TRY_PATCHES 64

struct LabelEntry {
    IRBasicBlock* block;
    uint32_t offset;
    bool resolved;
};

struct LocalMapping {
    IRValue* ir_value;
    uint16_t slot;
};

struct PendingJumpPatch {
    uint32_t code_offset;
    IRBasicBlock* target;
    bool is_wide;
};

struct PendingTryPatch {
    uint32_t catch_offset_pos;
    uint32_t finally_offset_pos;
    IRBasicBlock* catch_block;
    IRBasicBlock* finally_block;
};

struct BCEmitterContext {
    BCModule* module;
    IRModule* ir_module;
    uint64_t nominal_graph_identity;

    // Current function being emitted
    IRFunction* current_func;
    uint32_t current_func_idx;
    uint32_t func_code_start;

    // Label management (for jumps)
    LabelEntry labels[MAX_LABELS];
    size_t label_count;

    // Pending jump patches
    PendingJumpPatch pending_jumps[MAX_LABELS];
    size_t pending_jump_count;

    // Local variable mapping
    LocalMapping locals[MAX_LOCAL_MAP];
    size_t local_count;
    uint16_t next_local_slot;
    uint16_t max_stack;
    uint16_t current_stack;

    // Pending try-catch patches
    PendingTryPatch pending_try_patches[MAX_TRY_PATCHES];
    size_t pending_try_count;

    // Error handling
    bool has_error;
    bool emit_all_bodies;
    char error_msg[256];

};

static void emitter_error(BCEmitterContext* ctx, const char* msg);
static void stack_pop(BCEmitterContext* ctx, int count);
static void emit_load_value(BCEmitterContext* ctx, IRValue* value);
static void emit_store_result(BCEmitterContext* ctx, IRValue* result);

struct BytecodeDbTypedRowSource {
    IRValue* result_value = nullptr;
    IRInstruction* producer = nullptr;
    std::vector<int64_t> field_specs;
};

static bool bytecode_db_call_is(const IRInstruction* instruction,
                                const char* qualified_name,
                                const char* builtin_name) {
    if (!instruction || instruction->opcode != IR_CALL ||
        !instruction->call.function || !instruction->call.function->name) {
        return false;
    }
    const char* const name = instruction->call.function->name;
    return (qualified_name && strcmp(name, qualified_name) == 0) ||
           (builtin_name && strcmp(name, builtin_name) == 0);
}

static bool bytecode_db_value_is_function_parameter(IRFunction* function, IRValue* value,
                                                    uint32_t parameter_index,
                                                    size_t depth = 0) {
    if (!function || !value || depth > 32) return false;
    if (parameter_index < function->param_count && value == function->params[parameter_index]) {
        return true;
    }
    if (value->kind == IR_VALUE_ARGUMENT) {
        return value->arg.function == function && value->arg.index == parameter_index;
    }
    if (value->kind != IR_VALUE_REGISTER || !value->reg.def) return false;
    IRInstruction* const definition = value->reg.def;
    if ((definition->opcode == IR_COPY || definition->opcode == IR_CAST) &&
        definition->operand_count > 0) {
        return bytecode_db_value_is_function_parameter(
            function, definition->operands[0], parameter_index, depth + 1);
    }
    if (definition->opcode != IR_LOAD || definition->operand_count == 0 ||
        !definition->operands[0]) {
        return false;
    }
    IRValue* const slot = definition->operands[0];
    IRValue* stored = nullptr;
    for (IRBasicBlock* block = function->first_block; block; block = block->next) {
        for (IRInstruction* instruction = block->first_inst; instruction;
             instruction = instruction->next) {
            if (instruction->opcode != IR_STORE || instruction->operand_count < 2 ||
                instruction->operands[1] != slot) {
                continue;
            }
            if (stored) return false;
            stored = instruction->operands[0];
        }
    }
    return stored && bytecode_db_value_is_function_parameter(
        function, stored, parameter_index, depth + 1);
}

static bool bytecode_db_row_field_source(IRFunction* row_function, IRValue* value,
                                         int64_t* field_spec, size_t depth = 0) {
    if (!row_function || !value || !field_spec || depth > 32 ||
        value->kind != IR_VALUE_REGISTER || !value->reg.def) {
        return false;
    }
    IRInstruction* const definition = value->reg.def;
    bool const is_get_string = bytecode_db_call_is(
        definition, "stdlib/std/db.vj::getStr", "_db_get_str");
    bool const is_get_integer = bytecode_db_call_is(
        definition, "stdlib/std/db.vj::getInt", "_db_get_int");
    if ((is_get_string || is_get_integer) && definition->call.arg_count == 2 &&
        definition->call.args[0] && definition->call.args[1] &&
        bytecode_db_value_is_function_parameter(row_function, definition->call.args[0], 0)) {
        vj::IRValueView const column(definition->call.args[1]);
        if (!column.is_constant() || column.constant_int() < 0 ||
            column.constant_int() > UINT32_MAX) {
            return false;
        }
        *field_spec = (is_get_integer ? INT64_C(1) << 32 : 0) |
                      static_cast<uint32_t>(column.constant_int());
        return true;
    }
    bool const is_string_conversion = bytecode_db_call_is(
        definition, "stdlib/std/string.vj::str", "_string_str");
    if (is_string_conversion && definition->call.arg_count == 1 && definition->call.args[0]) {
        int64_t nested_spec = 0;
        if (!bytecode_db_row_field_source(row_function, definition->call.args[0],
                                          &nested_spec, depth + 1) ||
            (static_cast<uint64_t>(nested_spec) >> 32) == 0) {
            return false;
        }
        *field_spec = nested_spec;
        return true;
    }
    return false;
}

static IRFunction* bytecode_db_find_function(IRModule* module, const char* name) {
    if (!module || !name) return nullptr;
    for (IRFunction* function = module->first_function; function; function = function->next) {
        if (function->name && strcmp(function->name, name) == 0) return function;
    }
    return nullptr;
}

static bool bytecode_db_typed_row_source(IRFunction* caller, IRValue* value,
                                         BytecodeDbTypedRowSource* source) {
    if (!caller || !value || !source || value->kind != IR_VALUE_REGISTER ||
        !value->reg.def || value->reg.def->opcode != IR_CALL ||
        !value->reg.def->call.function || !value->reg.def->call.function->name ||
        !caller->parent || !value->type ||
        !vj::IRTypeView{value->type}.is_struct()) {
        return false;
    }
    IRFunction* const row_function = bytecode_db_find_function(
        caller->parent, value->reg.def->call.function->name);
    if (!row_function || row_function->param_count != 1 || !row_function->params[0] ||
        value->reg.def->call.arg_count != 1 || !value->reg.def->call.args[0]) {
        return false;
    }
    auto const row_type = vj::IRTypeView{value->type};
    auto const fields = row_type.struct_fields();
    if (fields.empty()) return false;

    size_t row_push_use_count = 0;
    for (IRBasicBlock* block = caller->first_block; block; block = block->next) {
        for (IRInstruction* instruction = block->first_inst; instruction;
             instruction = instruction->next) {
            bool uses_row_value = false;
            for (size_t operand = 0; operand < instruction->operand_count; ++operand) {
                if (instruction->operands[operand] == value) {
                    uses_row_value = true;
                    break;
                }
            }
            if (instruction->opcode == IR_CALL) {
                for (size_t argument = 0; !uses_row_value &&
                                            argument < instruction->call.arg_count; ++argument) {
                    uses_row_value = instruction->call.args[argument] == value;
                }
            }
            if (!uses_row_value) continue;
            bool const is_array_push = instruction->opcode == IR_CALL &&
                instruction->call.arg_count == 2 && instruction->call.function &&
                instruction->call.function->name &&
                (strcmp(instruction->call.function->name, "stdlib/std/array.vj::push") == 0 ||
                 strcmp(instruction->call.function->name, "_array_push") == 0 ||
                 strcmp(instruction->call.function->name, "vj_array_push") == 0) &&
                instruction->call.args[1] == value;
            if (!is_array_push || ++row_push_use_count != 1) return false;
        }
    }
    if (row_push_use_count != 1) return false;

    BytecodeDbTypedRowSource candidate;
    candidate.result_value = value->reg.def->call.args[0];
    candidate.producer = value->reg.def;
    candidate.field_specs.assign(fields.size(), -1);
    std::vector<bool> seen(fields.size(), false);
    size_t struct_new_count = 0;
    IRValue* struct_value = nullptr;
    for (IRBasicBlock* block = row_function->first_block; block; block = block->next) {
        for (IRInstruction* instruction = block->first_inst; instruction;
             instruction = instruction->next) {
            if (instruction->opcode == IR_STRUCT_NEW) {
                if (++struct_new_count != 1 || !instruction->result) return false;
                struct_value = instruction->result;
                continue;
            }
            if (instruction->opcode == IR_STRUCT_SET) {
                if (instruction->operand_count < 3 || !instruction->operands[0] ||
                    !instruction->operands[1] || !instruction->operands[2] ||
                    instruction->operands[0] != struct_value ||
                    !vj::IRValueView{instruction->operands[1]}.is_constant()) {
                    return false;
                }
                int64_t const field =
                    vj::IRValueView{instruction->operands[1]}.constant_int();
                bool const source_ok = field >= 0 && static_cast<size_t>(field) < fields.size() &&
                    !seen[static_cast<size_t>(field)] &&
                    vj::IRTypeView{fields[static_cast<size_t>(field)]}.kind() ==
                        vj::IRTypeKindEnum::String &&
                    bytecode_db_row_field_source(row_function, instruction->operands[2],
                                                 &candidate.field_specs[static_cast<size_t>(field)]);
                if (!source_ok) return false;
                seen[static_cast<size_t>(field)] = true;
                continue;
            }
            if (instruction->opcode == IR_CALL &&
                !bytecode_db_call_is(instruction, "stdlib/std/db.vj::getStr", "_db_get_str") &&
                !bytecode_db_call_is(instruction, "stdlib/std/db.vj::getInt", "_db_get_int") &&
                !bytecode_db_call_is(instruction, "stdlib/std/string.vj::str", "_string_str")) {
                return false;
            }
        }
    }
    if (struct_new_count != 1 || std::find(seen.begin(), seen.end(), false) != seen.end()) {
        return false;
    }
    *source = std::move(candidate);
    return true;
}

static bool bytecode_db_array_push_call(const IRInstruction* instruction) {
    if (!instruction || instruction->opcode != IR_CALL ||
        instruction->call.arg_count != 2 || !instruction->call.function ||
        !instruction->call.function->name) return false;
    const char* const name = instruction->call.function->name;
    return strcmp(name, "stdlib/std/array.vj::push") == 0 ||
           strcmp(name, "_array_push") == 0 || strcmp(name, "vj_array_push") == 0;
}

static void mark_bytecode_db_typed_row_calls(IRFunction* function) {
    if (!function) return;
    for (IRBasicBlock* block = function->first_block; block; block = block->next) {
        for (IRInstruction* instruction = block->first_inst; instruction;
             instruction = instruction->next) {
            if (!bytecode_db_array_push_call(instruction) || !instruction->call.args[1]) continue;
            BytecodeDbTypedRowSource source;
            if (bytecode_db_typed_row_source(function, instruction->call.args[1], &source) &&
                source.producer) {
                source.producer->bytecode_db_typed_row_source_elided = true;
            }
        }
    }
}

static bool emit_bytecode_db_typed_row_push(BCEmitterContext* ctx, IRInstruction* instruction) {
    auto const instruction_view = vj::IRInstructionView{instruction};
    auto const arguments = instruction_view.call_arguments();
    if (!ctx || !instruction || !bytecode_db_array_push_call(instruction) ||
        arguments.size() != 2 || !arguments[0] || !arguments[1]) return false;
    BytecodeDbTypedRowSource source;
    if (!bytecode_db_typed_row_source(ctx->current_func, arguments[1], &source)) return false;

    auto const type_view = vj::IRTypeView{arguments[1]->type};
    auto const fields = type_view.struct_fields();
    auto const field_names = type_view.struct_field_names();
    std::string descriptor = "struct_" + std::to_string(fields.size()) + "_id_0";
    for (size_t index = 0; index < fields.size(); ++index) {
        const char* const name = index < field_names.size() ? field_names[index] : nullptr;
        if (!name) return false;
        descriptor += index == 0 ? ":" : ",";
        descriptor += name;
    }
    uint32_t const schema_index = bc_const_add_type(
        ctx->module, BC_TYPE_OBJECT, descriptor.c_str());
    uint32_t const local_type_id = metadata_type_id(ctx->ir_module, arguments[1]->type);
    uint32_t const type_index = schema_index == UINT32_MAX ||
        ctx->nominal_graph_identity == 0 || local_type_id == 0
        ? UINT32_MAX
        : bc_const_add_nominal_object_impl(
              ctx->module, ctx->nominal_graph_identity, local_type_id, schema_index);
    if (type_index == UINT32_MAX || type_index > UINT16_MAX) {
        emitter_error(ctx, "Failed to encode DB row object type descriptor");
        return true;
    }
    std::string specs;
    for (size_t index = 0; index < source.field_specs.size(); ++index) {
        if (index != 0) specs.push_back(',');
        specs += std::to_string(source.field_specs[index]);
    }
    uint32_t const spec_index = bc_const_add_string(ctx->module, specs.data(), specs.size());
    if (spec_index == UINT32_MAX || spec_index > UINT16_MAX) {
        emitter_error(ctx, "Failed to encode DB row field specifications");
        return true;
    }

    emit_load_value(ctx, arguments[0]);
    emit_load_value(ctx, source.result_value);
    bc_emit_op(ctx->module, BC_A_PUSH_DB_ROW);
    bc_emit_u16_raw(ctx->module, static_cast<uint16_t>(type_index));
    bc_emit_u16_raw(ctx->module, static_cast<uint16_t>(spec_index));
    stack_pop(ctx, 1);
    if (instruction_view.result()) {
        emit_store_result(ctx, const_cast<IRValue*>(instruction_view.result().raw()));
    } else {
        bc_emit_op(ctx->module, BC_POP);
        stack_pop(ctx, 1);
    }
    return true;
}

// ============================================================================
// Emitter Context Management
// ============================================================================

static void emitter_init(BCEmitterContext* ctx, BCModule* module, IRModule* ir_module) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->module = module;
    ctx->ir_module = ir_module;
    if (!module) return;
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        if (module->call_type_graphs[index].identity == module->metadata_identity) {
            ctx->nominal_graph_identity = module->metadata_identity;
            return;
        }
    }
    if (module->call_type_graph_count == 1) {
        ctx->nominal_graph_identity = module->call_type_graphs[0].identity;
    }
}

static void emitter_error(BCEmitterContext* ctx, const char* msg) {
    if (!ctx->has_error) {
        ctx->has_error = true;
        strncpy(ctx->error_msg, msg, sizeof(ctx->error_msg) - 1);
    }
}

static void emitter_errorf(BCEmitterContext* ctx, const char* fmt, const char* detail) {
    if (!ctx->has_error) {
        ctx->has_error = true;
        snprintf(ctx->error_msg, sizeof(ctx->error_msg), fmt, detail ? detail : "<null>");
    }
}

static bool emit_global_name_operand(BCEmitterContext* ctx, BCOpcode narrow_op, BCOpcode wide_op,
                                     const char* name) {
    if (!ctx || !ctx->module || !name) {
        emitter_error(ctx, "Missing global name");
        return false;
    }

    uint32_t const name_idx = bc_const_add_string(ctx->module, name, strlen(name));
    if (name_idx == UINT32_MAX) {
        emitter_errorf(ctx, "Failed to add global name constant: %s", name);
        return false;
    }

    if (name_idx <= 0xFFFF) {
        bc_emit_op_u16(ctx->module, narrow_op, (uint16_t)name_idx);
    } else {
        bc_emit_op_u32(ctx->module, wide_op, name_idx);
    }

    return true;
}

static void emitter_reset_function(BCEmitterContext* ctx) {
    ctx->label_count = 0;
    ctx->pending_jump_count = 0;
    ctx->pending_try_count = 0;
    ctx->local_count = 0;
    ctx->next_local_slot = 0;
    ctx->max_stack = 0;
    ctx->current_stack = 0;
}

// ============================================================================
// Stack Tracking
// ============================================================================

static void stack_push(BCEmitterContext* ctx, int count) {
    ctx->current_stack += count;
    ctx->max_stack = std::max(ctx->current_stack, ctx->max_stack);
}

static void stack_pop(BCEmitterContext* ctx, int count) {
    if ((int)ctx->current_stack < count) {
        emitter_error(ctx, "Stack underflow");
        ctx->current_stack = 0;
    } else {
        ctx->current_stack -= count;
    }
}

static bool is_valid_ir_value(const IRValue* value) {
    if (!value) {
        return false;
    }

    if (reinterpret_cast<uintptr_t>(value) % alignof(IRValue) != 0) {
        return false;
    }

    auto const kind = vj::IRValueView{value}.kind();
    return kind >= vj::IRValueKindEnum::Undef && kind <= vj::IRValueKindEnum::Argument;
}

static bool is_alloca_register_value(const IRValue* value) {
    vj::IRValueView const value_view{value};
    if (!value_view || value_view.kind() != vj::IRValueKindEnum::Register) {
        return false;
    }
    vj::IRInstructionView const definition = value_view.definition();
    return definition && definition.opcode() == vj::IROpcodeEnum::Alloca;
}

static bool same_local_mapping_key(const IRValue* lhs, const IRValue* rhs) {
    if (lhs == rhs) {
        return true;
    }
    if (!is_valid_ir_value(lhs) || !is_valid_ir_value(rhs)) {
        return false;
    }

    if (vj::IRValueView{lhs}.kind() == vj::IRValueKindEnum::Argument &&
        vj::IRValueView{rhs}.kind() == vj::IRValueKindEnum::Argument) {
        return vj::IRValueView{lhs}.argument_index() == vj::IRValueView{rhs}.argument_index();
    }

    if (is_alloca_register_value(lhs) && is_alloca_register_value(rhs)) {
        return lhs->reg.def == rhs->reg.def;
    }

    return false;
}

// ============================================================================
// Local Variable Management
// ============================================================================

static uint16_t get_or_create_local(BCEmitterContext* ctx, IRValue* value) {
    if (!is_valid_ir_value(value)) {
        emitter_error(ctx, "Invalid IR value in local allocation");
        return UINT16_MAX;
    }

    // Look for existing mapping
    for (size_t i = 0; i < ctx->local_count; i++) {
        if (same_local_mapping_key(ctx->locals[i].ir_value, value)) {
            return ctx->locals[i].slot;
        }
    }

    // Create new mapping
    if (ctx->local_count >= MAX_LOCAL_MAP) {
        emitter_error(ctx, "Too many local variables");
        return 0;
    }

    uint16_t const slot = ctx->next_local_slot++;
    ctx->locals[ctx->local_count].ir_value = value;
    ctx->locals[ctx->local_count].slot = slot;
    ctx->local_count++;

    return slot;
}

static uint16_t lookup_local(BCEmitterContext* ctx, IRValue* value) {
    if (!is_valid_ir_value(value)) {
        return UINT16_MAX;
    }

    for (size_t i = 0; i < ctx->local_count; i++) {
        if (same_local_mapping_key(ctx->locals[i].ir_value, value)) {
            return ctx->locals[i].slot;
        }
    }
    return UINT16_MAX;  // Not found
}

static bool should_record_debug_local(const IRValue* value) {
    if (!is_valid_ir_value(value)) {
        return false;
    }

    if (vj::IRValueView{value}.name().empty()) {
        return false;
    }

    return true;
}

static BCTypeTag debug_local_type_tag(const IRType* type) {
    if (!type) return BC_TYPE_NULL;
    switch (static_cast<IRTypeKind>(vj::IRTypeView{type}.kind())) {
        case IR_TYPE_I1: return BC_TYPE_BOOL;
        case IR_TYPE_I8:
        case IR_TYPE_I16:
        case IR_TYPE_I32: return BC_TYPE_I32;
        case IR_TYPE_I64: return BC_TYPE_I64;
        case IR_TYPE_F32: return BC_TYPE_F32;
        case IR_TYPE_F64: return BC_TYPE_F64;
        case IR_TYPE_STRING: return BC_TYPE_STRING;
        case IR_TYPE_ARRAY: return BC_TYPE_ARRAY;
        case IR_TYPE_STRUCT: return BC_TYPE_OBJECT;
        case IR_TYPE_FUNCTION: return BC_TYPE_FUNCTION;
        default: return BC_TYPE_NULL;
    }
}

static bool should_record_debug_line(const IRInstruction* inst) {
    return inst != nullptr;
}

// ============================================================================
// Label Management
// ============================================================================

static void register_label(BCEmitterContext* ctx, IRBasicBlock* block, uint32_t offset) {
    if (ctx->label_count >= MAX_LABELS) {
        emitter_error(ctx, "Too many labels");
        return;
    }

    ctx->labels[ctx->label_count].block = block;
    ctx->labels[ctx->label_count].offset = offset;
    ctx->labels[ctx->label_count].resolved = true;
    ctx->label_count++;
}

static uint32_t get_label_offset(BCEmitterContext* ctx, IRBasicBlock* block) {
    for (size_t i = 0; i < ctx->label_count; i++) {
        if (ctx->labels[i].block == block && ctx->labels[i].resolved) {
            return ctx->labels[i].offset;
        }
    }
    return UINT32_MAX;  // Not yet resolved
}

static void add_pending_jump(BCEmitterContext* ctx, uint32_t code_offset, IRBasicBlock* target,
                             bool is_wide) {
    if (ctx->pending_jump_count >= MAX_LABELS) {
        emitter_error(ctx, "Too many pending jumps");
        return;
    }

    ctx->pending_jumps[ctx->pending_jump_count].code_offset = code_offset;
    ctx->pending_jumps[ctx->pending_jump_count].target = target;
    ctx->pending_jumps[ctx->pending_jump_count].is_wide = is_wide;
    ctx->pending_jump_count++;
}

static void resolve_pending_try_patches(BCEmitterContext* ctx) {
    for (size_t i = 0; i < ctx->pending_try_count; i++) {
        // Patch catch offset
        if (ctx->pending_try_patches[i].catch_block) {
            uint32_t const catch_target =
                get_label_offset(ctx, ctx->pending_try_patches[i].catch_block);
            if (catch_target == UINT32_MAX) {
                emitter_error(ctx, "Unresolved catch block target");
                continue;
            }
            // BC_TRY operands are read after opcode: opcode(1) + catch_offset(2) + finally_offset(2)
            // After reading both shorts, vm->ip is at opcode+5
            // catch_ip = vm->ip + catch_offset - 2
            // So: catch_offset = catch_target - (opcode_pos + 5) + 2 = catch_target - opcode_pos - 3
            uint32_t const opcode_pos = ctx->pending_try_patches[i].catch_offset_pos -
                                        1;  // catch_offset_pos is 1 byte after opcode
            int32_t const catch_offset = (int32_t)catch_target - (int32_t)opcode_pos - 3;
            if (catch_offset < 0 || catch_offset > UINT16_MAX) {
                emitter_error(ctx, "Catch block offset out of range");
                continue;
            }
            bc_patch_u16(ctx->module, ctx->pending_try_patches[i].catch_offset_pos,
                         (uint16_t)catch_offset);
        }
        // Patch finally offset
        if (ctx->pending_try_patches[i].finally_block) {
            uint32_t const finally_target =
                get_label_offset(ctx, ctx->pending_try_patches[i].finally_block);
            if (finally_target == UINT32_MAX) {
                emitter_error(ctx, "Unresolved finally block target");
                continue;
            }
            uint32_t const opcode_pos = ctx->pending_try_patches[i].catch_offset_pos - 1;
            int32_t const finally_offset = (int32_t)finally_target - (int32_t)opcode_pos - 3;
            if (finally_offset < 0 || finally_offset > UINT16_MAX) {
                emitter_error(ctx, "Finally block offset out of range");
                continue;
            }
            bc_patch_u16(ctx->module, ctx->pending_try_patches[i].finally_offset_pos,
                         (uint16_t)finally_offset);
        }
    }
}

static uint8_t bc_function_flags_from_ir(const IRFunction* func) {
    if (!func) {
        return 0;
    }

    auto const function_view = vj::IRFunctionView{func};
    uint8_t flags = 0;
    if (function_view.is_exported()) {
        flags |= BC_FUNC_FLAG_EXPORTED;
    }
    if (function_view.type().is_variadic()) {
        flags |= BC_FUNC_FLAG_VARARGS;
    }
    if (function_view.is_closure()) {
        flags |= BC_FUNC_FLAG_CLOSURE;
    }
    if (function_view.is_async()) {
        flags |= BC_FUNC_FLAG_ASYNC;
    }
    if (func->has_async_calls) {
        flags |= BC_FUNC_FLAG_ASYNC_CALL;
    }
    if (func->is_async_wrapper) {
        flags |= BC_FUNC_FLAG_ASYNC_WRAPPER;
    }
    return flags;
}

static void resolve_pending_jumps(BCEmitterContext* ctx) {
    for (size_t i = 0; i < ctx->pending_jump_count; i++) {
        uint32_t const offset = get_label_offset(ctx, ctx->pending_jumps[i].target);
        if (offset == UINT32_MAX) {
            char msg[256];
            auto const function_view = vj::IRFunctionView{ctx->current_func};
            auto const block_view =
                vj::IRBlockView{ctx->pending_jumps[i].target};
            std::string const func_name = function_view.name().empty()
                                              ? "<unknown>"
                                              : std::string{function_view.name()};
            std::string const block_name = block_view.name().empty()
                                               ? "<unnamed>"
                                               : std::string{block_view.name()};
            std::snprintf(msg, sizeof(msg),
                          "Unresolved jump target in %s -> %s (patch=%u, pending=%zu)",
                          func_name.c_str(), block_name.c_str(),
                          ctx->pending_jumps[i].code_offset, i);
            if (ctx->current_func) {
                fprintf(stderr, "IR dump for unresolved jump target:\n");
                ir_print_function(ctx->current_func);
            }
            emitter_error(ctx, msg);
            continue;
        }

        // Calculate relative offset from the instruction after the jump
        uint32_t const from = ctx->pending_jumps[i].code_offset;
        int32_t const relative = (int32_t)offset - (int32_t)(from + 2);

        if (ctx->pending_jumps[i].is_wide) {
            bc_patch_u32(ctx->module, from, (uint32_t)relative);
        } else {
            if (relative > INT16_MAX || relative < INT16_MIN) {
                emitter_error(ctx, "Jump offset too large for 16-bit");
                continue;
            }
            bc_patch_u16(ctx->module, from, (uint16_t)(int16_t)relative);
        }
    }
}

// ============================================================================
// Value Emission
// ============================================================================

static void emit_load_value(BCEmitterContext* ctx, IRValue* value) {
    if (!is_valid_ir_value(value)) {
        emitter_error(ctx, "Invalid IR value in emit_load_value");
        bc_emit_op(ctx->module, BC_CONST_NULL);
        stack_push(ctx, 1);
        return;
    }

    vj::IRValueView const value_view{value};
    switch (static_cast<IRValueKind>(value_view.kind())) {
        case IR_VALUE_CONSTANT: {
            // Determine constant type
            if (value_view.type()) {
                switch (static_cast<IRTypeKind>(value_view.type().kind())) {
                    case IR_TYPE_I1:
                        if (value_view.constant_int()) {
                            bc_emit_op(ctx->module, BC_CONST_TRUE);
                        } else {
                            bc_emit_op(ctx->module, BC_CONST_FALSE);
                        }
                        break;
                    case IR_TYPE_I8:
                        bc_emit_op_u8(ctx->module, BC_CONST_I8, static_cast<uint8_t>(value_view.constant_int()));
                        break;
                    case IR_TYPE_I16: {
                        bc_emit_op_u16(ctx->module, BC_CONST_I16, static_cast<uint16_t>(value_view.constant_int()));
                        break;
                    }
                    case IR_TYPE_I32: {
                        int64_t const v = value_view.constant_int();
                        if (v >= INT8_MIN && v <= INT8_MAX) {
                            bc_emit_op_u8(ctx->module, BC_CONST_I8, (uint8_t)(int8_t)v);
                        } else if (v >= INT16_MIN && v <= INT16_MAX) {
                            bc_emit_op_u16(ctx->module, BC_CONST_I16, (uint16_t)(int16_t)v);
                        } else {
                            bc_emit_op_u32(ctx->module, BC_CONST_I32, (uint32_t)v);
                        }
                        break;
                    }
                    case IR_TYPE_I64: {
                        // Add to constant pool
                        uint32_t const idx = bc_const_add_int(ctx->module, value_view.constant_int());
                        if (idx <= 0xFFFF) {
                            bc_emit_op_u16(ctx->module, BC_CONST, (uint16_t)idx);
                        } else {
                            bc_emit_op_u32(ctx->module, BC_CONST_W, idx);
                        }
                        break;
                    }
                    case IR_TYPE_F32:
                    case IR_TYPE_F64: {
                        uint32_t const idx = bc_const_add_float(ctx->module, value_view.constant_float());
                        if (idx <= 0xFFFF) {
                            bc_emit_op_u16(ctx->module, BC_CONST, (uint16_t)idx);
                        } else {
                            bc_emit_op_u32(ctx->module, BC_CONST_W, idx);
                        }
                        break;
                    }
                    case IR_TYPE_STRING: {
                        std::string_view const str = value_view.constant_string();
                        uint32_t const idx =
                            bc_const_add_string(ctx->module, str.data(), str.size());
                        if (idx == UINT32_MAX) {
                            emitter_error(ctx, "Failed to add string constant");
                            break;
                        }
                        if (idx > UINT16_MAX) {
                            emitter_error(ctx, "String constant pool exceeds BC_S_NEW index width");
                            break;
                        }
                        bc_emit_op_u16(ctx->module, BC_S_NEW, (uint16_t)idx);
                        break;
                    }
                    default:
                        bc_emit_op(ctx->module, BC_CONST_NULL);
                        break;
                }
            } else {
                // Unknown type, treat as 64-bit int
                uint32_t const idx = bc_const_add_int(ctx->module, value_view.constant_int());
                bc_emit_op_u16(ctx->module, BC_CONST, (uint16_t)idx);
            }
            stack_push(ctx, 1);
            break;
        }

        case IR_VALUE_REGISTER: {
            uint16_t slot = lookup_local(ctx, value);
            if (slot == UINT16_MAX) {
                // Value not yet assigned - allocate slot
                slot = get_or_create_local(ctx, value);
            }

            // Use fast load for common slots
            if (slot <= 3) {
                bc_emit_op(ctx->module, (BCOpcode)(BC_LOAD_LOCAL_0 + slot));
            } else if (slot <= 255) {
                bc_emit_op_u8(ctx->module, BC_LOAD_LOCAL, (uint8_t)slot);
            } else {
                bc_emit_op_u16(ctx->module, BC_LOAD_LOCAL_W, slot);
            }
            stack_push(ctx, 1);
            break;
        }

        case IR_VALUE_ARGUMENT: {
            // Arguments are stored in the first N local slots
            uint16_t const slot = static_cast<uint16_t>(value_view.argument_index());
            if (slot <= 3) {
                bc_emit_op(ctx->module, (BCOpcode)(BC_LOAD_LOCAL_0 + slot));
            } else if (slot <= 255) {
                bc_emit_op_u8(ctx->module, BC_LOAD_LOCAL, (uint8_t)slot);
            } else {
                bc_emit_op_u16(ctx->module, BC_LOAD_LOCAL_W, slot);
            }
            stack_push(ctx, 1);
            break;
        }

        case IR_VALUE_GLOBAL:
        case IR_VALUE_FUNCTION: {
            if (!emit_global_name_operand(ctx, BC_LOAD_GLOBAL, BC_LOAD_GLOBAL_W,
                                          value_view.name().data())) {
                bc_emit_op(ctx->module, BC_CONST_NULL);
            }
            stack_push(ctx, 1);
            break;
        }

        case IR_VALUE_UNDEF:
            bc_emit_op(ctx->module, BC_CONST_NULL);
            stack_push(ctx, 1);
            break;

        default:
            emitter_error(ctx, "Unknown value kind");
            bc_emit_op(ctx->module, BC_CONST_NULL);
            stack_push(ctx, 1);
            break;
    }
}

static void emit_store_result(BCEmitterContext* ctx, IRValue* result) {
    if (!is_valid_ir_value(result)) {
        emitter_error(ctx, "Invalid IR value in emit_store_result");
        bc_emit_op(ctx->module, BC_POP);
        stack_pop(ctx, 1);
        return;
    }

    uint16_t const slot = get_or_create_local(ctx, result);
    if (slot == UINT16_MAX) {
        bc_emit_op(ctx->module, BC_POP);
        stack_pop(ctx, 1);
        return;
    }

    // Use fast store for common slots
    if (slot <= 3) {
        bc_emit_op(ctx->module, (BCOpcode)(BC_STORE_LOCAL_0 + slot));
    } else if (slot <= 255) {
        bc_emit_op_u8(ctx->module, BC_STORE_LOCAL, (uint8_t)slot);
    } else {
        bc_emit_op_u16(ctx->module, BC_STORE_LOCAL_W, slot);
    }
    stack_pop(ctx, 1);
}

// ============================================================================
// Instruction Emission
// ============================================================================

static bool is_float_type(vj::IRTypeView type) {
    return type.is_float();
}

static void emit_binary_op(BCEmitterContext* ctx, IRInstruction* inst, BCOpcode int_op,
                           BCOpcode float_op) {
    auto const instruction_view = vj::IRInstructionView{inst};
    auto const operands = instruction_view.operands();
    auto const instruction_type = instruction_view.type();
    IRValue* const result = const_cast<IRValue*>(instruction_view.result().raw());
    // Load operands
    emit_load_value(ctx, operands[0]);
    emit_load_value(ctx, operands[1]);

    // Check for string concatenation (ADD with string type)
    if (instruction_view.opcode() == vj::IROpcodeEnum::Add && instruction_type &&
        instruction_type.kind() == vj::IRTypeKindEnum::String) {
        bc_emit_op(ctx->module, BC_S_CONCAT);
        stack_pop(ctx, 1);
        emit_store_result(ctx, result);
        return;
    }

    // Emit operation
    bool const is_float = is_float_type(instruction_type);
    bc_emit_op(ctx->module, is_float ? float_op : int_op);
    stack_pop(ctx, 1);  // Two operands become one result

    // Store result
    emit_store_result(ctx, result);
}

static void emit_unary_op(BCEmitterContext* ctx, IRInstruction* inst, BCOpcode int_op,
                          BCOpcode float_op) {
    auto const instruction_view = vj::IRInstructionView{inst};
    auto const operands = instruction_view.operands();
    auto const instruction_type = instruction_view.type();
    emit_load_value(ctx, operands[0]);
    bool const is_float = is_float_type(instruction_type);
    bc_emit_op(ctx->module, is_float ? float_op : int_op);
    // Stack effect is 0 for unary ops
    emit_store_result(ctx, const_cast<IRValue*>(instruction_view.result().raw()));
}

static void emit_comparison(BCEmitterContext* ctx, IRInstruction* inst, BCOpcode op) {
    auto const instruction_view = vj::IRInstructionView{inst};
    auto const operands = instruction_view.operands();
    emit_load_value(ctx, operands[0]);
    emit_load_value(ctx, operands[1]);
    bc_emit_op(ctx->module, op);
    stack_pop(ctx, 1);
    emit_store_result(ctx, const_cast<IRValue*>(instruction_view.result().raw()));
}

static void emit_instruction(BCEmitterContext* ctx, IRInstruction* inst) { // NOLINT(readability-function-size): bytecode opcode emission is one exhaustive instruction dispatch.
    if (ctx->has_error) {
        return;
    }

    if (inst && inst->bytecode_db_typed_row_source_elided) {
        return;
    }

    auto const instruction_view = vj::IRInstructionView{inst};
    auto const operands = instruction_view.operands();
    auto const instruction_type = instruction_view.type();
    IRValue* const instruction_result =
        const_cast<IRValue*>(instruction_view.result().raw());

    // Add debug line info if available
    if (should_record_debug_line(inst) && instruction_view.debug_line() > 0) {
        bc_debug_add_line(ctx->module, ctx->current_func_idx,
                          bc_get_code_pos(ctx->module) - ctx->func_code_start,
                          instruction_view.debug_line());
    }

    auto const opcode = static_cast<IROpcode>(instruction_view.opcode());
    switch (opcode) {
        // ---- Arithmetic ----
        case IR_ADD:
            emit_binary_op(ctx, inst, BC_I_ADD, BC_F_ADD);
            break;
        case IR_SUB:
            emit_binary_op(ctx, inst, BC_I_SUB, BC_F_SUB);
            break;
        case IR_MUL:
            emit_binary_op(ctx, inst, BC_I_MUL, BC_F_MUL);
            break;
        case IR_DIV:
            emit_binary_op(ctx, inst, BC_I_DIV, BC_F_DIV);
            break;
        case IR_MOD:
            emit_load_value(ctx, operands[0]);
            emit_load_value(ctx, operands[1]);
            bc_emit_op(ctx->module, BC_I_MOD);
            stack_pop(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        case IR_NEG:
            emit_unary_op(ctx, inst, BC_I_NEG, BC_F_NEG);
            break;

        // ---- Bitwise ----
        case IR_AND:
            emit_binary_op(ctx, inst, BC_BIT_AND, BC_BIT_AND);
            break;
        case IR_OR:
            emit_binary_op(ctx, inst, BC_BIT_OR, BC_BIT_OR);
            break;
        case IR_XOR:
            emit_binary_op(ctx, inst, BC_BIT_XOR, BC_BIT_XOR);
            break;
        case IR_SHL:
            emit_binary_op(ctx, inst, BC_SHL, BC_SHL);
            break;
        case IR_SHR:
            emit_binary_op(ctx, inst, BC_SHR, BC_SHR);
            break;
        case IR_SAR:
            emit_binary_op(ctx, inst, BC_SAR, BC_SAR);
            break;
        case IR_NOT:
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_BIT_NOT);
            emit_store_result(ctx, instruction_result);
            break;

        // ---- Comparisons ----
        case IR_CMP_EQ:
            emit_comparison(ctx, inst, BC_CMP_EQ);
            break;
        case IR_CMP_NE:
            emit_comparison(ctx, inst, BC_CMP_NE);
            break;
        case IR_CMP_LT:
            emit_comparison(ctx, inst,
                            vj::IRValueView{operands[0]}.type().is_float() ? BC_CMP_LT_F
                                                                            : BC_CMP_LT);
            break;
        case IR_CMP_LE:
            emit_comparison(ctx, inst, BC_CMP_LE);
            break;
        case IR_CMP_GT:
            emit_comparison(ctx, inst, BC_CMP_GT);
            break;
        case IR_CMP_GE:
            emit_comparison(ctx, inst, BC_CMP_GE);
            break;

        // ---- Logical ----
        case IR_LOG_AND:
            emit_binary_op(ctx, inst, BC_LOG_AND, BC_LOG_AND);
            break;
        case IR_LOG_OR:
            emit_binary_op(ctx, inst, BC_LOG_OR, BC_LOG_OR);
            break;
        case IR_LOG_NOT:
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_LOG_NOT);
            emit_store_result(ctx, instruction_result);
            break;

        // ---- Memory ----
        case IR_LOAD:
            emit_load_value(ctx, operands[0]);  // Load address
            // For stack VM, just load the value at address
            emit_store_result(ctx, instruction_result);
            break;

        case IR_STORE: {
            emit_load_value(ctx, operands[0]);  // Value to store

            // Check if storing to a global
            IRValue* dest = operands[1];
            if (vj::IRValueView{dest}.kind() == vj::IRValueKindEnum::Global) {
                if (!emit_global_name_operand(ctx, BC_STORE_GLOBAL, BC_STORE_GLOBAL_W,
                                              vj::IRValueView{dest}.name().data())) {
                    break;
                }
                stack_pop(ctx, 1);
            } else {
                // Store to local
                emit_store_result(ctx, dest);
            }
            break;
        }

        case IR_ALLOCA:
            // Allocate local slot
            get_or_create_local(ctx, instruction_result);
            break;

        case IR_COPY:
            emit_load_value(ctx, operands[0]);
            emit_store_result(ctx, instruction_result);
            break;

        // ---- Control Flow ----
        case IR_JUMP: {
            auto const target_view = instruction_view.branch_true_block();
            IRBasicBlock* target = const_cast<IRBasicBlock*>(target_view.raw());
            uint32_t const target_offset = get_label_offset(ctx, target);

            if (target_offset != UINT32_MAX) {
                // Target already known, can emit directly
                int32_t const relative =
                    (int32_t)target_offset - (int32_t)(bc_get_code_pos(ctx->module) + 3);
                bc_emit_op_i16(ctx->module, BC_JUMP, (int16_t)relative);
            } else {
                // Need to patch later
                bc_emit_op_i16(ctx->module, BC_JUMP, 0);
                add_pending_jump(ctx, bc_get_code_pos(ctx->module) - 2, target, false);
            }
            break;
        }

        case IR_BRANCH: {
            // Conditional branch
            IRValue* const condition =
                const_cast<IRValue*>(instruction_view.branch_condition().raw());
            emit_load_value(ctx, condition);

            IRBasicBlock* true_target = const_cast<IRBasicBlock*>(
                instruction_view.branch_true_block().raw());
            IRBasicBlock* false_target = const_cast<IRBasicBlock*>(
                instruction_view.branch_false_block().raw());

            // Emit: jump_if_false to false_target, then fall through to true code
            // or jump to true_target

            // Jump if false to false block
            bc_emit_op_i16(ctx->module, BC_JUMP_IF_FALSE, 0);
            add_pending_jump(ctx, bc_get_code_pos(ctx->module) - 2, false_target, false);
            stack_pop(ctx, 1);

            // Jump to true block
            bc_emit_op_i16(ctx->module, BC_JUMP, 0);
            add_pending_jump(ctx, bc_get_code_pos(ctx->module) - 2, true_target, false);
            break;
        }

        case IR_CALL: {
            if (emit_bytecode_db_typed_row_push(ctx, inst)) {
                break;
            }
            // Get function info
            auto const function_view = instruction_view.call_function();
            IRValue* func = const_cast<IRValue*>(function_view.raw());
            auto const call_arguments = instruction_view.call_arguments();
            uint32_t direct_function_index = UINT32_MAX;
            uint32_t linked_name_index = UINT32_MAX;
            const bool intrinsic_array_push_call =
                call_arguments.size() == 2 && ctx->current_func &&
                ctx->current_func->name &&
                std::string_view{ctx->current_func->name} ==
                    "stdlib/std/array.vj::push";
            const IRFunction* linked_ir_target = nullptr;
            if (function_view && function_view.kind() == vj::IRValueKindEnum::Function &&
                !function_view.name().empty()) {
                uint32_t const candidate =
                    bc_func_find(ctx->module, function_view.name().data());
                const BCFuncDef* definition = bc_func_get(ctx->module, candidate);
                if (ctx->ir_module) {
                    for (const IRFunction* candidate_function = ctx->ir_module->first_function;
                         candidate_function; candidate_function = candidate_function->next) {
                        if (candidate_function->name &&
                            strcmp(candidate_function->name, function_view.name().data()) == 0) {
                            linked_ir_target = candidate_function;
                            break;
                        }
                    }
                }
                // Split modules retain declaration-only entries for imported
                // functions. They have a function-table identity but no code
                // owned by this module; emitting BC_CALL_W for them jumps
                // into an empty slot instead of resolving the owning module.
                // A body-backed entry or an explicit lazy entry is safe for a
                // direct call; every other declaration must use the named
                // global path so the lazy module provider can load its owner.
                const bool has_local_body = definition &&
                    (ctx->emit_all_bodies || definition->code_size != 0 ||
                     definition->reserved == BC_FUNC_BODY_LAZY);
                if (definition && has_local_body &&
                    (!linked_ir_target || !is_generic_source_function(linked_ir_target)) &&
                    !is_generic_function_value(function_view.raw()) &&
                    !is_known_generic_source_name(function_view.name().data()) &&
                    (definition->flags & BC_FUNC_FLAG_CLOSURE) == 0) {
                    direct_function_index = candidate;
                }
            }

            // A qualified compiler-owned function identity may belong to a
            // different authenticated module. It cannot use BC_CALL_W because
            // that opcode indexes only the current module's function table.
            // Preserve the identity as a constant-pool operand so the VM can
            // resolve it once through the function-identity index and then
            // enter the owning closure without materializing a callee value on
            // every call.
            if (!intrinsic_array_push_call && direct_function_index == UINT32_MAX && function_view &&
                function_view.kind() == vj::IRValueKindEnum::Function &&
                !function_view.name().empty() &&
                function_view.name().find("::") != std::string_view::npos) {
                linked_name_index = bc_const_add_string(
                    ctx->module, function_view.name().data(), function_view.name().size());
                if (linked_name_index == UINT32_MAX) {
                    emitter_errorf(ctx, "Failed to add linked function name: %s",
                                   function_view.name().data());
                }
            }

            // Dynamic and imported calls retain the value-based ABI. A local,
            // closure-free declaration has an immutable function-table target
            // and can use the direct call-site opcode without a global lookup.
            if (!intrinsic_array_push_call && direct_function_index == UINT32_MAX &&
                linked_name_index == UINT32_MAX &&
                function_view &&
                function_view.kind() == vj::IRValueKindEnum::Function &&
                !function_view.name().empty()) {
                // Load named function by name from globals
                if (!emit_global_name_operand(ctx, BC_LOAD_GLOBAL, BC_LOAD_GLOBAL_W,
                                              function_view.name().data())) {
                    bc_emit_op(ctx->module, BC_CONST_NULL);
                }
                stack_push(ctx, 1);
            } else if (direct_function_index == UINT32_MAX &&
                       linked_name_index == UINT32_MAX &&
                       !intrinsic_array_push_call && func) {
                // Load function from IR value (handles locals, arguments, registers)
                emit_load_value(ctx, func);
            }

            // Push arguments after the function
            for (IRValue* argument : call_arguments) {
                emit_load_value(ctx, argument);
            }

            const uint32_t suspend_offset = bc_get_code_pos(ctx->module);
            if (direct_function_index != UINT32_MAX) {
                bc_emit_op_u32(ctx->module, BC_CALL_W, direct_function_index);
                bc_emit_u8_raw(ctx->module, (uint8_t)call_arguments.size());
            } else if (linked_name_index != UINT32_MAX) {
                bc_emit_op_u32(ctx->module, BC_CALL_LINKED, linked_name_index);
                bc_emit_u8_raw(ctx->module, (uint8_t)call_arguments.size());
            } else if (intrinsic_array_push_call) {
                bc_emit_op(ctx->module, BC_A_PUSH);
            } else {
                bc_emit_op_u8(ctx->module, BC_CALL, (uint8_t)call_arguments.size());
            }

            // Await is lowered to promise.awaitValue, but its call boundary
            // remains a first-class continuation point in the artifact. Keep
            // the absolute pre/post-call offsets so a mapped startup image can
            // validate resume state without rediscovering source semantics.
            // The semantic await rewrite normally calls the public
            // `promise.awaitValue` wrapper, while the wrapper itself calls the
            // runtime intrinsic `_promise_await_value`.  The old name-only
            // check recorded a point only in std.promise.vj and dropped the
            // continuation owner from every importing module.  Match the
            // compiler-owned wrapper identity as well as the intrinsic; do
            // not infer suspension from the broad async effect because
            // promise.fromAsyncBody schedules a body but does not park this
            // frame.
            const std::string_view callee_name = function_view
                ? function_view.name() : std::string_view{};
            const bool is_await_wrapper = callee_name == "awaitValue" ||
                (callee_name.size() >= 12 &&
                 callee_name.substr(callee_name.size() - 12) == "::awaitValue");
            const bool is_await_call_wrapper = callee_name == "awaitCall" ||
                (callee_name.size() >= 11 &&
                 callee_name.substr(callee_name.size() - 11) == "::awaitCall");
            const bool is_await_call = function_view &&
                (callee_name == "_promise_await_value" ||
                 callee_name == "_promise_await_call" ||
                 is_await_wrapper || is_await_call_wrapper);
            const uint32_t resume_offset = bc_get_code_pos(ctx->module);
            if (is_await_call) {
                BCAsyncResumePoint point{
                    ctx->current_func_idx,
                    suspend_offset,
                    resume_offset,
                    ctx->current_stack,
                    ctx->next_local_slot,
                    0,
                    0,
                };
                if (!bc_module_add_async_resume_point(ctx->module, &point)) {
                    emitter_error(ctx, "Failed to record async resume point");
                }
            }

            // Every call ABI leaves one result on the operand stack, including
            // a null result for a void-returning function.  Keep the emitter's
            // logical stack model identical to the bytecode verifier: consume
            // the callee/arguments, publish the result, then store or discard
            // that result.  The old path omitted the result for direct calls,
            // which under-reported max_stack and made valid zero-local entry
            // functions fail baseline compilation as invalid control flow.
            const int input_stack_count =
                (!intrinsic_array_push_call && direct_function_index == UINT32_MAX &&
                 linked_name_index == UINT32_MAX ? 1 : 0) +
                static_cast<int>(call_arguments.size());
            stack_pop(ctx, input_stack_count);
            stack_push(ctx, 1);
            if (instruction_result) {
                emit_store_result(ctx, instruction_result);
            } else {
                bc_emit_op(ctx->module, BC_POP);
                stack_pop(ctx, 1);
            }
            break;
        }

        case IR_CALL_INTERFACE: {
            auto const interface_id_view = instruction_view.interface_call_interface_id();
            auto const method_index_view = instruction_view.interface_call_method_index();
            auto const interface_arguments = instruction_view.interface_call_arguments();
            if (!interface_id_view ||
                interface_id_view.kind() != vj::IRValueKindEnum::Constant ||
                !method_index_view ||
                method_index_view.kind() != vj::IRValueKindEnum::Constant ||
                interface_id_view.constant_int() < 0 ||
                interface_id_view.constant_int() > UINT16_MAX ||
                method_index_view.constant_int() < 0 ||
                method_index_view.constant_int() > UINT16_MAX ||
                interface_arguments.size() > UINT8_MAX) {
                emitter_error(ctx, "Interface call requires 16-bit constant ids and <=255 args");
                break;
            }

            emit_load_value(
                ctx, const_cast<IRValue*>(instruction_view.interface_call_receiver().raw()));
            for (IRValue* argument : interface_arguments) {
                emit_load_value(ctx, argument);
            }

            bc_emit_op(ctx->module, BC_CALL_INTERFACE);
            bc_emit_u16_raw(ctx->module, (uint16_t)interface_id_view.constant_int());
            bc_emit_u16_raw(ctx->module, (uint16_t)method_index_view.constant_int());
            bc_emit_u8_raw(ctx->module, (uint8_t)interface_arguments.size());

            stack_pop(ctx, 1 + (int)interface_arguments.size());
            if (instruction_result) {
                stack_push(ctx, 1);
                emit_store_result(ctx, instruction_result);
            } else {
                bc_emit_op(ctx->module, BC_POP);
            }
            break;
        }

        case IR_INTERFACE_WRAP: {
            auto const interface_id_view = instruction_view.interface_wrap_interface_id();
            auto const wrap_methods = instruction_view.interface_wrap_methods();
            if (!interface_id_view ||
                interface_id_view.kind() != vj::IRValueKindEnum::Constant ||
                interface_id_view.constant_int() < 0 ||
                interface_id_view.constant_int() > UINT16_MAX ||
                wrap_methods.size() > UINT8_MAX) {
                emitter_error(ctx, "Interface wrap requires a 16-bit id and <=255 methods");
                break;
            }
            emit_load_value(
                ctx, const_cast<IRValue*>(instruction_view.interface_wrap_concrete().raw()));
            for (IRValue* method : wrap_methods) {
                emit_load_value(ctx, method);
            }
            bc_emit_op(ctx->module, BC_INTERFACE_WRAP);
            bc_emit_u16_raw(ctx->module, (uint16_t)interface_id_view.constant_int());
            bc_emit_u8_raw(ctx->module, (uint8_t)wrap_methods.size());
            stack_pop(ctx, 1 + (int)wrap_methods.size());
            stack_push(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_RET:
            if (!operands.empty() && operands[0]) {
                emit_load_value(ctx, operands[0]);
                bc_emit_op(ctx->module, BC_RETURN);
                stack_pop(ctx, 1);
            } else {
                bc_emit_op(ctx->module, BC_RETURN_VOID);
            }
            break;

        case IR_RET_VOID:
            bc_emit_op(ctx->module, BC_RETURN_VOID);
            break;

        // ---- Defer Operations ----
        // NOTE: Defer is implemented via IR-level inlining in ir_builder.c.
        // These BC_DEFER_* opcodes are dead code, kept for potential future use.
        case IR_DEFER_PUSH:
        case IR_DEFER_POP_EXEC:
            // Defer is implemented via IR-level inlining.
            bc_emit_op(ctx->module, BC_NOP);
            break;

        // ---- Type Conversions ----
        case IR_CAST:
        case IR_TRUNC:
        case IR_ZEXT:
        case IR_SEXT:
            emit_load_value(ctx, operands[0]);
            // Most conversions are implicit in stack VM
            if (instruction_type) {
                auto const from = vj::IRValueView{operands[0]}.type();
                auto const to = instruction_type;

                if (from && to) {
                    if (from.kind() == vj::IRTypeKindEnum::I32 &&
                        to.kind() == vj::IRTypeKindEnum::I64) {
                        bc_emit_op(ctx->module, BC_I32_TO_I64);
                    } else if (from.kind() == vj::IRTypeKindEnum::I64 &&
                               to.kind() == vj::IRTypeKindEnum::I32) {
                        bc_emit_op(ctx->module, BC_I64_TO_I32);
                    }
                    // Add more conversions as needed
                }
            }
            emit_store_result(ctx, instruction_result);
            break;

        case IR_ITOF:
            emit_load_value(ctx, operands[0]);
            if (vj::IRValueView{operands[0]}.type().kind() == vj::IRTypeKindEnum::I32) {
                bc_emit_op(ctx->module, BC_I32_TO_F64);
            } else {
                bc_emit_op(ctx->module, BC_I64_TO_F64);
            }
            emit_store_result(ctx, instruction_result);
            break;

        case IR_FTOI:
            emit_load_value(ctx, operands[0]);
            if (instruction_type && instruction_type.kind() == vj::IRTypeKindEnum::I32) {
                bc_emit_op(ctx->module, BC_F64_TO_I32);
            } else {
                bc_emit_op(ctx->module, BC_F64_TO_I64);
            }
            emit_store_result(ctx, instruction_result);
            break;

        // ---- Array Operations ----
        case IR_STRING_CONCAT_GUARD:
            bc_emit_op(ctx->module, BC_S_CONCAT_GUARD);
            stack_push(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        case IR_ARRAY_PUSH:
            emit_load_value(ctx, operands[0]);
            emit_load_value(ctx, operands[1]);
            bc_emit_op(ctx->module, BC_A_PUSH);
            stack_pop(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        case IR_STRING_CONCAT_PARTS:
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_S_CONCAT_PARTS);
            emit_store_result(ctx, instruction_result);
            break;
        case IR_ARRAY_NEW: {
            emit_load_value(ctx, operands[0]);  // Size

            // Get element type from the instruction's type (array type)
            uint16_t type_idx = 0;
            if (instruction_type && instruction_type.is_array()) {
                auto const elem_type = instruction_type.array_element_type();
                BCTypeTag tag = BC_TYPE_NULL;
                switch (elem_type.kind()) {
                    case vj::IRTypeKindEnum::I32:
                        tag = BC_TYPE_I32;
                        break;
                    case vj::IRTypeKindEnum::I64:
                        tag = BC_TYPE_I64;
                        break;
                    case vj::IRTypeKindEnum::F32:
                        tag = BC_TYPE_F32;
                        break;
                    case vj::IRTypeKindEnum::F64:
                        tag = BC_TYPE_F64;
                        break;
                    case vj::IRTypeKindEnum::I1:
                        tag = BC_TYPE_BOOL;
                        break;
                    case vj::IRTypeKindEnum::String:
                        tag = BC_TYPE_STRING;
                        break;
                    case vj::IRTypeKindEnum::Array:
                        tag = BC_TYPE_ARRAY;
                        break;
                    case vj::IRTypeKindEnum::Struct:
                        tag = BC_TYPE_OBJECT;
                        break;
                    default:
                        tag = BC_TYPE_NULL;
                        break;
                }
                uint32_t const idx = bc_const_add_type(ctx->module, tag, nullptr);
                if (idx == UINT32_MAX || idx > UINT16_MAX) {
                    emitter_error(ctx, "Failed to encode array element type reference");
                    break;
                }
                type_idx = static_cast<uint16_t>(idx);
            }

            bc_emit_op_u16(ctx->module, BC_A_NEW, type_idx);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_ARRAY_GET:
            emit_load_value(ctx, operands[0]);  // Array
            emit_load_value(ctx, operands[1]);  // Index
            bc_emit_op(ctx->module, BC_A_GET);
            stack_pop(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_ARRAY_SET:
            emit_load_value(ctx, operands[0]);  // Array
            emit_load_value(ctx, operands[1]);  // Index
            emit_load_value(ctx, operands[2]);  // Value
            bc_emit_op(ctx->module, BC_A_SET);
            stack_pop(ctx, 3);
            break;

        case IR_ARRAY_LEN:
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_A_LEN);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_ARRAY_SLICE:
            // [array, start, end] -> [slice]
            emit_load_value(ctx, operands[0]);  // array
            emit_load_value(ctx, operands[1]);  // start
            emit_load_value(ctx, operands[2]);  // end
            bc_emit_op(ctx->module, BC_A_SLICE);
            stack_pop(ctx, 2);  // Pop 3, push 1 = net -2
            emit_store_result(ctx, instruction_result);
            break;

        // ---- Iterator Operations ----
        case IR_ITER_NEW:
            // [collection] -> [iterator]
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_ITER_NEW);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_ITER_NEXT: {
            // [iterator] -> [has_value, value]
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_ITER_NEXT);
            stack_push(ctx, 1);  // BC_ITER_NEXT net effect: iterator -> bool, value
            // BC_ITER_NEXT pushes has_value first and the current element second,
            // so the secondary result is the stack top and must be stored first.
            IRValue* const secondary_result =
                const_cast<IRValue*>(instruction_view.secondary_result().raw());
            if (secondary_result) {
                emit_store_result(ctx, secondary_result);
            }
            emit_store_result(ctx, instruction_result);  // Store has_value
            break;
        }

        case IR_ITER_UNPACK:
            // [value, index] -> [element]
            emit_load_value(ctx, operands[0]);  // Value to unpack
            emit_load_value(ctx, operands[1]);  // Index
            bc_emit_op(ctx->module, BC_ITER_UNPACK);
            stack_pop(ctx, 1);  // Pop index, keep element
            emit_store_result(ctx, instruction_result);
            break;

        case IR_ITER_CLOSE:
            // [iterator] -> []
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_ITER_CLOSE);
            stack_pop(ctx, 1);
            break;

        // ---- String Operations ----
        case IR_STRING_NEW:
            emit_load_value(ctx, operands[0]);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_STRING_CONCAT:
            emit_load_value(ctx, operands[0]);
            emit_load_value(ctx, operands[1]);
            bc_emit_op(ctx->module, BC_S_CONCAT);
            stack_pop(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_STRING_GET:
            emit_load_value(ctx, operands[0]);
            emit_load_value(ctx, operands[1]);
            bc_emit_op(ctx->module, BC_S_GET);
            stack_pop(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_STRING_LEN:
            emit_load_value(ctx, operands[0]);
            bc_emit_op(ctx->module, BC_S_LEN);
            emit_store_result(ctx, instruction_result);
            break;

        // ---- Object/Struct Operations ----
        case IR_STRUCT_NEW: {
            auto const type_view = instruction_view.type();
            if (!type_view.is_struct()) {
                bc_emit_op(ctx->module, BC_O_NEW_DYNAMIC);
                stack_push(ctx, 1);
                emit_store_result(ctx, instruction_result);
                break;
            }
            // Get struct type info and add to constant pool
            uint16_t type_idx = 0;
            {
                // Preserve field names so dynamic `any.field` access can resolve
                // generic objects after they cross an array or runtime index.
                auto const fields = type_view.struct_fields();
                auto const field_names = type_view.struct_field_names();
                std::string struct_desc = "struct_" + std::to_string(fields.size()) +
                    "_id_0";
                for (size_t i = 0; i < fields.size(); i++) {
                    const char* field_name = i < field_names.size() ? field_names[i] : nullptr;
                    if (!field_name) continue;
                    struct_desc += (i == 0 ? ":" : ",");
                    struct_desc += field_name;
                }
                uint32_t const schema_idx = bc_const_add_type(
                    ctx->module, BC_TYPE_OBJECT, struct_desc.c_str());
                uint32_t const local_type_id = metadata_type_id(
                    ctx->ir_module, instruction_view.type().raw());
                uint32_t const idx = schema_idx == UINT32_MAX ||
                    ctx->nominal_graph_identity == 0 || local_type_id == 0
                    ? UINT32_MAX
                    : bc_const_add_nominal_object_impl(
                          ctx->module, ctx->nominal_graph_identity,
                          local_type_id, schema_idx);
                if (idx == UINT32_MAX || idx > UINT16_MAX) {
                    emitter_error(ctx, "Failed to encode object type reference");
                    break;
                }
                type_idx = static_cast<uint16_t>(idx);
            }

            bc_emit_op_u16(ctx->module, BC_O_NEW, type_idx);
            stack_push(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_STRUCT_GET: {
            emit_load_value(ctx, operands[0]);  // Object
            // Field index in operand[1] or as immediate
            uint16_t field_idx = 0;
            auto const field_index = vj::IRValueView{operands[1]};
            if (field_index.kind() == vj::IRValueKindEnum::Constant) {
                field_idx = (uint16_t)field_index.constant_int();
            }
            bc_emit_op_u16(ctx->module, BC_O_GET, field_idx);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_STRUCT_SET: {
            emit_load_value(ctx, operands[0]);  // Object
            emit_load_value(ctx, operands[2]);  // Value
            uint16_t field_idx = 0;
            auto const field_index = vj::IRValueView{operands[1]};
            if (field_index.kind() == vj::IRValueKindEnum::Constant) {
                field_idx = (uint16_t)field_index.constant_int();
            }
            bc_emit_op_u16(ctx->module, BC_O_SET, field_idx);
            stack_pop(ctx, 2);
            break;
        }

        // ---- Variant/Enum Operations ----
        case IR_VARIANT_NEW: {
            // Create a new variant with tag and optional payload
            // operands[0] = tag (constant int), operands[1] = payload (optional)
            // Bytecode format: BC_VARIANT_NEW has_payload8 type_id32
            bool const has_payload = operands.size() > 1 && operands[1] != nullptr;
            uint32_t variant_type_id = 0;
            auto const variant_type = vj::IRTypeView{
                instruction_result ? instruction_result->type : nullptr};
            auto const variant_name = variant_type.name();
            if (!variant_name.empty()) {
                variant_type_id = vj_user_exception_type_id(variant_name.data(),
                                                            variant_name.size());
            }
            if (has_payload) {
                emit_load_value(ctx, operands[1]);  // Payload first
            }
            emit_load_value(ctx, operands[0]);  // Tag value
            bc_emit_op_u8(ctx->module, BC_VARIANT_NEW, has_payload ? 1 : 0);
            bc_emit_u16_raw(ctx->module, static_cast<uint16_t>(variant_type_id & 0xFFFFU));
            bc_emit_u16_raw(ctx->module, static_cast<uint16_t>(variant_type_id >> 16U));
            if (has_payload) {
                stack_pop(ctx,
                          1);  // Consumes payload (tag handled by variant_new producing variant)
            }
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_VARIANT_GET_TAG: {
            // Get the discriminant/tag from a variant
            emit_load_value(ctx, operands[0]);  // Variant
            bc_emit_op(ctx->module, BC_VARIANT_TAG);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_VARIANT_GET_PAYLOAD: {
            // Extract the payload from a variant
            emit_load_value(ctx, operands[0]);  // Variant
            bc_emit_op(ctx->module, BC_VARIANT_PAYLOAD);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_VARIANT_IS: {
            // Check if variant matches a specific tag
            emit_load_value(ctx, operands[0]);  // Variant
            emit_load_value(ctx, operands[1]);  // Expected tag
            bc_emit_op(ctx->module, BC_VARIANT_IS);
            stack_pop(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_TYPE_IS: {
            emit_load_value(ctx, operands[0]);
            emit_load_value(ctx, operands[1]);
            bc_emit_op(ctx->module, BC_TYPE_IS);
            stack_pop(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        }

        // ---- Closure Operations ----
        case IR_CLOSURE: {
            size_t const cap_count = operands.size() > 0 ? operands.size() - 1 : 0;

            // Per-capture flags: closed value, current-frame slot, or an existing
            // upvalue from the current closure.
            // Allocate on the stack; cap_count <= 255 (u8 operand).
            uint8_t flags[256];
            memset(flags, 0, sizeof(flags));

            // Push capture operands and record whether each is an open (alloca) capture.
            for (size_t i = 0; i < cap_count; i++) {
                IRValue* cap = operands[i + 1];
                auto const capture_view = vj::IRValueView{cap};
                auto const definition_view = capture_view.definition();
                auto const definition_operands = definition_view.operands();
                auto const capture_index_view = definition_operands.empty()
                                                   ? vj::IRValueView{}
                                                   : vj::IRValueView{definition_operands[0]};
                if (capture_view.is_register() && definition_view &&
                    definition_view.opcode() == vj::IROpcodeEnum::LoadCapture &&
                    capture_index_view.kind() == vj::IRValueKindEnum::Constant) {
                    uint32_t const cp_idx =
                        bc_const_add_int(ctx->module, capture_index_view.constant_int());
                    if (cp_idx <= 0xFFFF) {
                        bc_emit_op_u16(ctx->module, BC_CONST, (uint16_t)cp_idx);
                    } else {
                        bc_emit_op_u32(ctx->module, BC_CONST_W, cp_idx);
                    }
                    stack_push(ctx, 1);
                    flags[i] = BC_CAPTURE_UPVALUE;
                    continue;
                }
                if (capture_view.is_register() && definition_view &&
                    definition_view.opcode() == vj::IROpcodeEnum::Alloca) {
                    // Mutable local: push its slot index so the VM can create an
                    // open upvalue pointing to the outer frame's stack slot.
                    uint16_t slot = lookup_local(ctx, cap);
                    if (slot == UINT16_MAX) {
                        slot = get_or_create_local(ctx, cap);
                    }
                    // Emit slot index via the constant pool (BC_CONST handles int64).
                    uint32_t const cp_idx = bc_const_add_int(ctx->module, (int64_t)slot);
                    if (cp_idx <= 0xFFFF) {
                        bc_emit_op_u16(ctx->module, BC_CONST, (uint16_t)cp_idx);
                    } else {
                        bc_emit_op_u32(ctx->module, BC_CONST_W, cp_idx);
                    }
                    stack_push(ctx, 1);
                    flags[i] = BC_CAPTURE_OPEN;
                } else {
                    emit_load_value(ctx, cap);
                    flags[i] = BC_CAPTURE_CLOSED;
                }
            }

            // Find function
            uint16_t func_idx = 0;
            auto const function_value_view = vj::IRValueView{operands[0]};
            if (!function_value_view.name().empty()) {
                func_idx = (uint16_t)bc_func_find(ctx->module,
                                                  function_value_view.name().data());
            }

            // Emit closure: opcode + func16 + capture_count8 + [cap_count flag bytes]
            bc_emit_op(ctx->module, BC_CLOSURE_NEW);
            bc_emit_u16_raw(ctx->module, func_idx);
            bc_emit_u8_raw(ctx->module, (uint8_t)cap_count);
            // Append per-capture open/closed flags
            for (size_t i = 0; i < cap_count; i++) {
                bc_emit_u8_raw(ctx->module, flags[i]);
            }

            stack_pop(ctx, (int)cap_count);
            stack_push(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;
        }

        case IR_LOAD_CAPTURE: {
            // Load a captured variable from the current closure's upvalues
            // operand[0] is the upvalue index
            if (!operands.empty() && operands[0]) {
                uint8_t idx = 0;
                auto const index_view = vj::IRValueView{operands[0]};
                if (index_view.kind() == vj::IRValueKindEnum::Constant) {
                    idx = (uint8_t)index_view.constant_int();
                }
                bc_emit_op_u8(ctx->module, BC_LOAD_CAPTURE, idx);
                stack_push(ctx, 1);
                emit_store_result(ctx, instruction_result);
            }
            break;
        }

        case IR_STORE_CAPTURE: {
            // Store a value to a captured variable in the current closure's upvalues
            // operand[0] is the upvalue index, operand[1] is the value
            if (operands.size() >= 2) {
                emit_load_value(ctx, operands[1]);

                uint8_t idx = 0;
                auto const index_view = vj::IRValueView{operands[0]};
                if (index_view.kind() == vj::IRValueKindEnum::Constant) {
                    idx = (uint8_t)index_view.constant_int();
                }
                bc_emit_op_u8(ctx->module, BC_STORE_CAPTURE, idx);
                stack_pop(ctx, 1);
            }
            break;
        }

        case IR_CAPTURE_LOCAL: {
            // This is a marker instruction used during IR generation
            // to indicate a local should be captured. No bytecode needed.
            break;
        }

        // ---- PHI nodes ----
        case IR_PHI:
            // PHI nodes should be eliminated before bytecode generation
            // For now, just load from the first incoming value
            if (!instruction_view.phi_values().empty()) {
                emit_load_value(ctx, instruction_view.phi_values()[0]);
                emit_store_result(ctx, instruction_result);
            }
            break;

        // ---- Special ----
        case IR_NOP:
            bc_emit_op(ctx->module, BC_NOP);
            break;

        case IR_NULL:
        case IR_UNDEF:
            bc_emit_op(ctx->module, BC_CONST_NULL);
            stack_push(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_DEBUG_LOC:
            // Debug line info is stored in debug tables, not as bytecode
            // The line info is captured via bc_debug_add_line() during function emission
        case IR_COMMENT:
            // Comments are ignored in bytecode
            break;

        // ---- Exception Handling ----
        case IR_TRY_BEGIN: {
            // Emit BC_TRY with placeholder offsets for catch and finally
            // Look up the exception handler to find catch/finally blocks
            IRBasicBlock* catch_block = nullptr;
            IRBasicBlock* finally_block = nullptr;

            auto const exception_table =
                vj::IRFunctionView{ctx->current_func}.exception_table();
            for (IRExceptionHandler* handler : exception_table.handlers()) {
                auto const handler_view = vj::IRExceptionHandlerView{handler};
                if (handler_view.try_begin().raw() == instruction_view.parent_block().raw()) {
                    auto const catch_blocks = handler_view.catch_blocks();
                    if (!catch_blocks.empty()) {
                        catch_block = const_cast<IRBasicBlock*>(catch_blocks[0]);
                        }
                    finally_block = const_cast<IRBasicBlock*>(
                        handler_view.finally_block().raw());
                    break;
                }
            }

            bc_emit_op(ctx->module, BC_TRY);

            if (ctx->pending_try_count >= MAX_TRY_PATCHES) {
                emitter_error(ctx, "Too many try blocks");
                break;
            }

            uint32_t const catch_pos = bc_get_code_pos(ctx->module);
            // Emit placeholder catch_offset (2 bytes)
            bc_emit_u16_raw(ctx->module, 0);
            uint32_t const finally_pos = bc_get_code_pos(ctx->module);
            // Emit placeholder finally_offset (2 bytes)
            bc_emit_u16_raw(ctx->module, 0);

            ctx->pending_try_patches[ctx->pending_try_count].catch_offset_pos = catch_pos;
            ctx->pending_try_patches[ctx->pending_try_count].finally_offset_pos = finally_pos;
            ctx->pending_try_patches[ctx->pending_try_count].catch_block = catch_block;
            ctx->pending_try_patches[ctx->pending_try_count].finally_block = finally_block;
            ctx->pending_try_count++;
            break;
        }

        case IR_TRY_END:
            bc_emit_op(ctx->module, BC_TRY_END);
            break;

        case IR_TRY_DISARM:
            bc_emit_op(ctx->module, BC_TRY_DISARM);
            break;

        case IR_LANDINGPAD:
            // Landing pad receives exception — BC_CATCH pushes exception value
            bc_emit_op(ctx->module, BC_CATCH);
            stack_push(ctx, 1);
            emit_store_result(ctx, instruction_result);
            break;

        case IR_CATCH_BEGIN:
        case IR_CATCH_END:
            // Marker only, no bytecode needed
            break;

        case IR_FINALLY_BEGIN:
            bc_emit_op(ctx->module, BC_FINALLY);
            break;

        case IR_FINALLY_END:
            bc_emit_op(ctx->module, BC_FINALLY_END);
            break;

        case IR_THROW:
            if (!operands.empty() && operands[0]) {
                emit_load_value(ctx, operands[0]);
            } else {
                // Throw null if no operand
                bc_emit_op(ctx->module, BC_CONST_NULL);
                stack_push(ctx, 1);
            }
            bc_emit_op(ctx->module, BC_THROW);
            stack_pop(ctx, 1);
            break;

        default:
            emitter_errorf(ctx, "Unsupported IR instruction: %s",
                           ir_opcode_to_string(inst->opcode));
            break;
    }
}

// ============================================================================
// Basic Block Emission
// ============================================================================

static void emit_basic_block(BCEmitterContext* ctx, IRBasicBlock* block) {
    if (ctx->has_error || !block) {
        return;
    }

    // Register block's starting offset as a label (using absolute code position)
    register_label(ctx, block, bc_get_code_pos(ctx->module));

    // Emit all instructions in the block
    for (auto instruction_view = vj::IRBlockView{block}.first_instruction(); instruction_view;
         instruction_view = instruction_view.next()) {
        emit_instruction(ctx, const_cast<IRInstruction*>(instruction_view.raw()));
    }
}

// ============================================================================
// Function Emission
// ============================================================================


// Similar to emit_function, but updates an existing function table entry
// Used when functions are pre-registered in the first pass for forward references
static void emit_function_at_index(BCEmitterContext* ctx, IRFunction* func, size_t func_idx) {
    if (ctx->has_error || !func) {
        return;
    }
    auto const function_view = vj::IRFunctionView{func};
    if (function_view.is_declaration() || function_view.is_external()) {
        return;
    }

    emitter_reset_function(ctx);
    ctx->current_func = func;
    ctx->current_func_idx = (uint32_t)func_idx;
    bc_module_remove_async_resume_points(ctx->module, static_cast<uint32_t>(func_idx));
    bc_debug_reset_function(ctx->module, ctx->current_func_idx);

    // Reserve local slots for parameters
    auto const parameters = function_view.parameters();
    for (IRValue* parameter : parameters) {
        if (parameter) {
            get_or_create_local(ctx, parameter);
        }
    }
    ctx->next_local_slot = (uint16_t)parameters.size();

    // Function name already in constants from first pass
    // Get the name_idx from the existing function entry
    BCFuncDef* existing = &ctx->module->func_table.functions[func_idx];
    uint32_t const name_idx = existing->name_idx;

    // Record code start
    ctx->func_code_start = bc_get_code_pos(ctx->module);

    // Emit all basic blocks in order
    for (auto block_view = function_view.first_block(); block_view;
         block_view = block_view.next()) {
        emit_basic_block(ctx, const_cast<IRBasicBlock*>(block_view.raw()));
    }

    // Ensure function ends with a return
    if (ctx->module->code_size > 0) {
        BCOpcode const last_op = (BCOpcode)ctx->module->code[ctx->module->code_size - 1];
        if (last_op != BC_RETURN && last_op != BC_RETURN_VOID) {
            bc_emit_op(ctx->module, BC_RETURN_VOID);
        }
    }

    // Resolve jump targets
    resolve_pending_jumps(ctx);

    // Resolve try-catch patches
    resolve_pending_try_patches(ctx);

    // Calculate code size
    uint32_t const code_size = bc_get_code_pos(ctx->module) - ctx->func_code_start;

    // Update existing function entry
    existing->name_idx = name_idx;
    existing->code_offset = ctx->func_code_start;
    existing->code_size = code_size;
    existing->max_stack = ctx->max_stack;
    existing->max_locals = ctx->next_local_slot;
    existing->param_count = (uint8_t)parameters.size();
    existing->return_type = debug_local_type_tag(
        function_view.type().function_return_type().raw());
    existing->flags = bc_function_flags_from_ir(func);
    existing->reserved = BC_FUNC_BODY_READY;

    // Add debug info for locals
    for (size_t i = 0; i < ctx->local_count; i++) {
        IRValue const* val = ctx->locals[i].ir_value;
        if (should_record_debug_local(val)) {
            bc_debug_add_local_typed(ctx->module, ctx->current_func_idx, val->name,
                                     ctx->locals[i].slot, debug_local_type_tag(val->type),
                                     val->type ? metadata_type_name(val->type) : nullptr, 0,
                                     code_size);
        }
    }
}

// ============================================================================
// Module Emission
// ============================================================================

static BCModule* emit_module_artifacts(IRModule* ir_module, BCMetadataProfile profile,
                                       bool emit_bytecode,
                                       uint32_t eager_function_index = UINT32_MAX,
                                       bool lazy_function_bodies = false,
                                       const char* const* eager_function_names = nullptr,
                                       size_t eager_function_name_count = 0) {
    if (!ir_module) {
        return nullptr;
    }

    std::string const module_name{vj::IRModuleView{ir_module}.name()};
    BCModule* module = bc_module_create(module_name.c_str());
    if (!module) {
        return nullptr;
    }
    module->metadata_profile = profile;

    BCEmitterContext ctx;
    emitter_init(&ctx, module, ir_module);
    ctx.emit_all_bodies = !lazy_function_bodies;

    const auto is_entry_owned_function = [lazy_function_bodies](
                                             const vj::IRFunctionView& function_view) {
        (void)function_view;
        if (!lazy_function_bodies) return true;
        // A source-run lazy entry has no separately loaded dependency module.
        // Keep every compiler-owned function identity in its table, including
        // module-qualified imports, while leaving its body lazy. This is the
        // V8-style SharedFunctionInfo slot: route closures and direct calls
        // need a stable identity before the body is materialized on demand.
        return true;
    };

    for (auto candidate = vj::IRModuleView{ir_module}.first_function(); candidate;
         candidate = candidate.next()) {
        if (!candidate.is_declaration() && !candidate.is_external()) {
            mark_bytecode_db_typed_row_calls(const_cast<IRFunction*>(candidate.raw()));
        }
    }

    // First pass: register all functions (for forward references in closures)
    // Add placeholder entries to the function table so bc_func_find works
    auto function_view = vj::IRModuleView{ir_module}.first_function();
    while (function_view) {
        if (!function_view.is_declaration() && !function_view.is_external() &&
            is_entry_owned_function(function_view)) {
            IRFunction const* func = function_view.raw();
            // Add function name to constants
            uint32_t const name_idx = bc_const_add_string(
                module, function_view.name().data(), function_view.name().size());

            // Add placeholder function entry (will be updated in second pass)
            BCFuncDef const func_def = {.name_idx = name_idx,
                                        .code_offset = 0,
                                        .code_size = 0,
                                        .max_stack = 0,
                                        .max_locals = 0,
                                         .param_count = static_cast<uint8_t>(function_view.param_count()),
                                         .return_type = static_cast<uint8_t>(
                                             debug_local_type_tag(
                                                 function_view.type().function_return_type().raw())),
                                        .flags = bc_function_flags_from_ir(func),
                                        .reserved = 0};
            bc_func_add(module, &func_def);
        }
        function_view = function_view.next();
    }

    if (lazy_function_bodies && eager_function_index == UINT32_MAX) {
        eager_function_index = bc_func_find(module, "__vj_init");
        if (eager_function_index == UINT32_MAX) {
            eager_function_index = bc_func_find(module, "main");
        }
        // Source module qualification is part of the canonical identity for
        // imported functions, but the entry selector must still recognize a
        // qualified runtime hook when a module builder owns the root name.
        if (eager_function_index == UINT32_MAX) {
            for (size_t index = 0; index < module->func_table.count; ++index) {
                const BCFuncDef* definition = bc_func_get(module,
                                                          static_cast<uint32_t>(index));
                if (!definition || definition->name_idx >= module->const_pool.count) {
                    continue;
                }
                const char* name = bc_const_get_string(
                    module, bc_const_get(module, definition->name_idx));
                if (!name) continue;
                const char* separator = strrchr(name, ':');
                const char* base_name = separator && separator > name && separator[-1] == ':'
                    ? separator + 1 : name;
                if (strcmp(base_name, "__vj_init") == 0 || strcmp(base_name, "main") == 0) {
                    eager_function_index = static_cast<uint32_t>(index);
                    break;
                }
            }
        }
    }

    // Executable bodies refer to artifact-local type IDs in this immutable
    // graph. Publish its identity before emitting bodies so constructor
    // references can use the same owner as invocation constraints.
    BCModule graph_module{};
    graph_module.metadata_profile = BC_METADATA_PROFILE_STANDARD;
    if (!metadata_emit_module(&graph_module, ir_module) ||
        !append_call_type_graph(module, graph_module.metadata, graph_module.metadata_size)) {
        vj_heap_free(graph_module.metadata);
        bc_module_destroy(module);
        return nullptr;
    }
    const uint64_t graph_identity = graph_module.metadata_identity;
    ctx.nominal_graph_identity = graph_identity;
    vj_heap_free(graph_module.metadata);

    // Second pass: emit all functions (update existing entries)
    function_view = vj::IRModuleView{ir_module}.first_function();
    size_t func_idx = 0;
    while (emit_bytecode && function_view) {
        if (!function_view.is_declaration() && !function_view.is_external() &&
            is_entry_owned_function(function_view)) {
            // Compiler-generated startup helpers have no source declaration
            // that the lazy source provider can materialize. Keep those
            // runtime stubs eager; only source-owned functions participate in
            // the deferred-body state machine.
            // A synthetic IR module has no AST declarations, but its retained
            // IR is still the authoritative source for lazy materialization.
            // Real compiler-generated helpers live in an AST-backed module and
            // remain eager when they have no declaration of their own.
            const bool source_owned_body =
                function_view.raw()->metadata_declaration != nullptr ||
                ir_module->metadata_declaration == nullptr;
            // Generic bodies are source-owned templates. They must remain
            // deferred until their owning module/function identity is
            // resolved; treating a declaration-only generic template as an
            // eager body can publish a READY zero-size placeholder before
            // the specialization has an executable owner.
            // Managed aggregates cross a call-frame boundary in both
            // directions. The current lazy source provider can materialize
            // scalar bodies, but it does not yet carry the complete aggregate
            // parameter/return ABI for App, Request, Response, arrays, or
            // dynamic values. Keep those boundaries eager until that protocol
            // is explicit rather than allowing a valid aggregate to become
            // null at a deferred call site.
            const bool aggregate_boundary_body =
                function_view.raw()->first_block != nullptr &&
                has_managed_aggregate_boundary(function_view.raw());
            // Async wrappers and their suspendable bodies are part of the
            // startup execution graph.  The VM has no retained IR provider
            // for split dependency artifacts, so deferring them would make
            // the initializer/first-await boundary unmaterializable.
            const bool async_execution_body =
                function_view.raw()->is_async || function_view.raw()->is_async_wrapper ||
                function_view.raw()->has_async_calls;
            bool profile_selected_eager = false;
            if (lazy_function_bodies && eager_function_names &&
                eager_function_name_count != 0) {
                const std::string_view function_name = function_view.name();
                for (size_t name_index = 0; name_index < eager_function_name_count;
                     ++name_index) {
                    const char* selected_name = eager_function_names[name_index];
                    if (selected_name && function_name == selected_name) {
                        profile_selected_eager = true;
                        break;
                    }
                }
            }
            if (!lazy_function_bodies || func_idx == eager_function_index ||
                profile_selected_eager ||
                !source_owned_body || aggregate_boundary_body ||
                async_execution_body) {
                emit_function_at_index(&ctx, const_cast<IRFunction*>(function_view.raw()), func_idx);
            } else {
                module->func_table.functions[func_idx].reserved = BC_FUNC_BODY_LAZY;
            }
            func_idx++;
        }
        function_view = function_view.next();
    }

    if (!metadata_emit_module(module, ir_module)) {
        bc_module_destroy(module);
        return nullptr;
    }

    // Invocation constraints and future nominal constructor references share
    // the execution graph, independently of reflection retention.
    size_t contract_index = 0;
    for (auto callable = vj::IRModuleView{ir_module}.first_function(); callable;
         callable = callable.next()) {
        if (callable.is_declaration() || callable.is_external() ||
            !is_entry_owned_function(callable)) {
            continue;
        }
        BCFuncDef& definition = module->func_table.functions[contract_index++];
        auto parameter_types = callable.type().function_parameters();
        if (parameter_types.size() != definition.param_count) {
            bc_module_destroy(module);
            return nullptr;
        }
        definition.has_call_contract = true;
        definition.constraint_owner_identity = graph_identity;
        definition.constraint_count = definition.param_count;
        if (!definition.constraint_count) continue;
        definition.parameter_constraints = static_cast<BCCallParameterConstraint*>(
            vj_heap_calloc(definition.constraint_count, sizeof(BCCallParameterConstraint)));
        if (!definition.parameter_constraints) {
            bc_module_destroy(module);
            return nullptr;
        }
        for (size_t parameter = 0; parameter < parameter_types.size(); ++parameter) {
            const IRType* type = parameter_types[parameter];
            definition.parameter_constraints[parameter] = {
                metadata_type_id(ir_module, type), static_cast<uint32_t>(metadata_runtime_kind(type))};
        }

        // Preserve the authenticated HTTP frame contract in the executable
        // function table.  This is intentionally derived from IR types and
        // trusted call effects, never from a printable function name.
        uint8_t request_parameter = 0xFF;
        uint8_t response_parameter = 0xFF;
        for (size_t parameter = 0; parameter < parameter_types.size(); ++parameter) {
            const std::string_view type_name = metadata_type_name(parameter_types[parameter]);
            if (type_name == "Request") {
                if (request_parameter != 0xFF) {
                    request_parameter = 0xFF;
                    break;
                }
                request_parameter = static_cast<uint8_t>(parameter);
            } else if (type_name == "Response") {
                if (response_parameter != 0xFF) {
                    response_parameter = 0xFF;
                    break;
                }
                response_parameter = static_cast<uint8_t>(parameter);
            }
        }
        if (request_parameter != 0xFF || response_parameter != 0xFF) {
            // A typed Request/Response parameter is itself an authenticated
            // capability boundary.  Preserve that fact for helpers whose
            // body only reads/writes frame fields and therefore has no direct
            // HTTP call-effect instruction of its own.
            uint8_t frame_flags = BC_HTTP_FRAME_HELPER_PRESERVING;
            for (const IRBasicBlock* block = callable.raw()->first_block; block;
                 block = block->next) {
                for (const IRInstruction* instruction = block->first_inst; instruction;
                     instruction = instruction->next) {
                    if (instruction->opcode != IR_CALL) continue;
                    if (instruction->call.effect == IR_CALL_EFFECT_HTTP_REQUEST_FRAME_READ) {
                        frame_flags = static_cast<uint8_t>(
                            frame_flags | BC_HTTP_FRAME_REQUEST_READ);
                    } else if (instruction->call.effect == IR_CALL_EFFECT_HTTP_RESPONSE_TERMINAL) {
                        frame_flags = static_cast<uint8_t>(
                            frame_flags | BC_HTTP_FRAME_RESPONSE_TERMINAL |
                            BC_HTTP_FRAME_HELPER_PRESERVING);
                    }
                }
            }
            if (frame_flags != BC_HTTP_FRAME_CONTRACT_NONE) {
                const uint32_t request_type_id = request_parameter == 0xFF
                    ? 0U : definition.parameter_constraints[request_parameter].type_id;
                const uint32_t response_type_id = response_parameter == 0xFF
                    ? 0U : definition.parameter_constraints[response_parameter].type_id;
                definition.http_frame_contract = BCHttpFrameContract{
                    frame_flags,
                    request_parameter,
                    response_parameter,
                    1,
                    (request_type_id * 16777619U) ^ response_type_id,
                    graph_identity,
                };
            }
        }
    }

    // Finalize header
    module->header.file_size = sizeof(BCHeader) + (module->const_pool.count * sizeof(BCConstant)) +
                               module->const_pool.string_size +
                               (module->func_table.count * sizeof(BCFuncDef)) + module->code_size +
                               module->metadata_size + sizeof(uint32_t);

    if (ctx.has_error) {
        fprintf(stderr, "Bytecode emission error: %s\n", ctx.error_msg);
        // Never publish a partially emitted module. Callers use a null module
        // as the transaction failure signal for build, cache, and hot reload.
        bc_module_destroy(module);
        return nullptr;
    }

    return module;
}

BCModule* bc_emit_call_contracts_impl(IRModule* ir_module) {
    return emit_module_artifacts(ir_module, BC_METADATA_PROFILE_STANDARD, false);
}

BCModule* bc_emit_metadata_with_profile_impl(IRModule* ir_module,
                                             BCMetadataProfile profile) {
    return emit_module_artifacts(ir_module, profile, false);
}

BCModule* bc_emit_module_with_metadata_profile(IRModule* ir_module, BCMetadataProfile profile) {
    // Deferred storage starts with IR_ARRAY_NEW, never a rebindable global.
    vj::ir::string_accumulation::lower_module(ir_module);
    return emit_module_artifacts(ir_module, profile, true);
}

BCModule* bc_emit_module(IRModule* ir_module) {
    return bc_emit_module_with_metadata_profile(ir_module, BC_METADATA_PROFILE_STANDARD);
}

BCModule* bc_emit_lazy_module(IRModule* ir_module, uint32_t eager_function_index) {
    BCModule* module = emit_module_artifacts(ir_module, BC_METADATA_PROFILE_STANDARD, true,
                                             eager_function_index, true);
    if (!module || !bc_module_retain_ir(module, ir_module)) {
        if (module) bc_module_destroy(module);
        return nullptr;
    }
    return module;
}

BCModule* bc_emit_lazy_module_with_eager_names_impl(
    IRModule* ir_module, const char* const* eager_function_names,
    size_t eager_function_name_count) {
    BCModule* module = emit_module_artifacts(
        ir_module, BC_METADATA_PROFILE_STANDARD, true, UINT32_MAX, true,
        eager_function_names, eager_function_name_count);
    if (!module || !bc_module_retain_ir(module, ir_module)) {
        if (module) bc_module_destroy(module);
        return nullptr;
    }
    return module;
}

bool bc_materialize_function_body(BCModule* module, IRModule* ir_module,
                                  uint32_t function_index) {
    if (!module || !ir_module || function_index >= module->func_table.count ||
        module->func_table.functions[function_index].reserved != BC_FUNC_BODY_LAZY) {
        return false;
    }
    const BCFuncDef& definition = module->func_table.functions[function_index];
    const char* requested_name = nullptr;
    if (definition.name_idx < module->const_pool.count) {
        requested_name = bc_const_get_string(module,
                                              bc_const_get(module, definition.name_idx));
    }
    size_t current_index = 0;
    IRFunction* target = nullptr;
    IRFunction* indexed_target = nullptr;
    IRFunction* unique_local_name_match = nullptr;
    size_t local_name_matches = 0;
    for (auto function_view = vj::IRModuleView{ir_module}.first_function(); function_view;
         function_view = function_view.next()) {
        if (function_view.is_declaration() || function_view.is_external()) continue;
        const std::string_view function_name = function_view.name();
        if (requested_name && function_name == requested_name) {
            // Materialization replaces the metadata-only lazy slot with a
            // newly built function carrying the same qualified name. Prefer
            // the body-backed replacement; selecting the old slot here emits
            // zero bytes and makes a valid lazy function appear unmaterializable.
            if (!function_view.raw()->has_lazy_body && function_view.first_block()) {
                target = const_cast<IRFunction*>(function_view.raw());
                break;
            }
            continue;
        }
        if (requested_name) {
            const size_t separator = function_name.rfind("::");
            const size_t requested_separator = std::string_view(requested_name).rfind("::");
            const std::string_view local_name =
                separator == std::string_view::npos ? function_name
                                                     : function_name.substr(separator + 2);
            const std::string_view requested_local_name =
                requested_separator == std::string_view::npos
                    ? std::string_view(requested_name)
                    : std::string_view(requested_name).substr(requested_separator + 2);
            if (local_name == requested_local_name) {
                unique_local_name_match = const_cast<IRFunction*>(function_view.raw());
                local_name_matches++;
            }
        }
        if (current_index++ == function_index) {
            indexed_target = const_cast<IRFunction*>(function_view.raw());
        }
    }
    if (!target) {
        target = local_name_matches == 1 ? unique_local_name_match : indexed_target;
    }
    if (!target) {
        module->func_table.functions[function_index].reserved = BC_FUNC_BODY_FAILED;
        return false;
    }

    // Lazy source functions can create lambda IR functions while their body is
    // being materialized. Those functions did not exist during the initial
    // lazy module table pass, but BC_CLOSURE_NEW still requires a stable
    // function-table identity. Register the newly materialized IR functions
    // before emitting the owner body so closure lookup remains authoritative.
    const size_t registered_function_count = module->func_table.count;
    for (auto function_view = vj::IRModuleView{ir_module}.first_function(); function_view;
         function_view = function_view.next()) {
        if (function_view.is_declaration() || function_view.is_external() ||
            bc_func_find(module, function_view.name().data()) != UINT32_MAX) {
            continue;
        }
        uint32_t const name_idx = bc_const_add_string(
            module, function_view.name().data(), function_view.name().size());
        BCFuncDef const func_def = {
            .name_idx = name_idx,
            .code_offset = 0,
            .code_size = 0,
            .max_stack = 0,
            .max_locals = 0,
            .param_count = static_cast<uint8_t>(function_view.param_count()),
            .return_type = static_cast<uint8_t>(debug_local_type_tag(
                function_view.type().function_return_type().raw())),
            .flags = bc_function_flags_from_ir(function_view.raw()),
            .reserved = 0,
        };
        if (bc_func_add(module, &func_def) == UINT32_MAX) {
            module->func_table.functions[function_index].reserved = BC_FUNC_BODY_FAILED;
            return false;
        }
    }
    BCEmitterContext context;
    emitter_init(&context, module, ir_module);
    emit_function_at_index(&context, target, function_index);
    if (context.has_error || module->func_table.functions[function_index].code_size == 0) {
        module->func_table.functions[function_index].reserved = BC_FUNC_BODY_FAILED;
        return false;
    }
    // The owner emission may reference every nested lambda already present in
    // the retained IR. Emit those newly registered bodies into their stable
    // table slots before the closure can be invoked.
    for (size_t index = registered_function_count; index < module->func_table.count;
         ++index) {
        const char* name = bc_const_get_string(
            module, bc_const_get(module, module->func_table.functions[index].name_idx));
        IRFunction* nested = nullptr;
        if (name) {
            for (auto function_view = vj::IRModuleView{ir_module}.first_function(); function_view;
                 function_view = function_view.next()) {
                if (!function_view.is_declaration() && !function_view.is_external() &&
                    function_view.name() == name) {
                    nested = const_cast<IRFunction*>(function_view.raw());
                    break;
                }
            }
        }
        if (!nested) {
            module->func_table.functions[index].reserved = BC_FUNC_BODY_FAILED;
            return false;
        }
        emit_function_at_index(&context, nested, index);
        if (context.has_error || module->func_table.functions[index].code_size == 0) {
            module->func_table.functions[index].reserved = BC_FUNC_BODY_FAILED;
            return false;
        }
    }
    return true;
}


// ============================================================================
// Direct Emission API (for building bytecode without IR)
// ============================================================================

void bc_begin_function(BCModule* module, const char* name, uint8_t param_count,
                       uint16_t max_stack) {
    (void)param_count;  // Reserved for future use
    (void)max_stack;    // Reserved for future use

    if (!module || !name) {
        return;
    }

    // Store metadata for later bc_end_function
    // For now, just add name to constants
    bc_const_add_string(module, name, strlen(name));
}

void bc_end_function(BCModule* module) {
    (void)module;  // Reserved for future use
    // Finalize function - called after all instructions emitted
    // Implementation depends on tracking state
}

// Convenience functions for common patterns
void bc_emit_load_int(BCModule* module, int64_t value) {
    if (!module) {
        return;
    }

    if (value >= -128 && value <= 127) {
        bc_emit_op_u8(module, BC_CONST_I8, (uint8_t)(int8_t)value);
    } else if (value >= -32768 && value <= 32767) {
        bc_emit_op_u16(module, BC_CONST_I16, (uint16_t)(int16_t)value);
    } else if (value >= INT32_MIN && value <= INT32_MAX) {
        bc_emit_op_u32(module, BC_CONST_I32, (uint32_t)(int32_t)value);
    } else {
        uint32_t const idx = bc_const_add_int(module, value);
        bc_emit_op_u16(module, BC_CONST, (uint16_t)idx);
    }
}

void bc_emit_load_float(BCModule* module, double value) {
    if (!module) {
        return;
    }
    uint32_t const idx = bc_const_add_float(module, value);
    bc_emit_op_u16(module, BC_CONST, (uint16_t)idx);
}

void bc_emit_load_string(BCModule* module, const char* str) {
    if (!module || !str) {
        return;
    }
    uint32_t const idx = bc_const_add_string(module, str, strlen(str));
    bc_emit_op_u16(module, BC_S_NEW, (uint16_t)idx);
}

void bc_emit_call(BCModule* module, uint16_t func_idx, uint8_t arg_count) {
    if (!module) {
        return;
    }
    bc_emit_op_u32(module, BC_CALL_W, (uint32_t)func_idx);
    bc_emit_u8_raw(module, arg_count);
}

void bc_emit_return(BCModule* module) {
    if (!module) {
        return;
    }
    bc_emit_op(module, BC_RETURN);
}

void bc_emit_return_void(BCModule* module) {
    if (!module) {
        return;
    }
    bc_emit_op(module, BC_RETURN_VOID);
}

} // namespace vj::codegen
