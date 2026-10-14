/**
 * @file monomorph.cpp
 * @brief Generic Monomorphization Implementation
 * 
 * Implements compile-time specialization of generic functions and structs.
 */

#include <cstdint>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "../utils/vj_alloc.hpp"
#include "vj/arena.hpp"
#include "vj/symbol_table.hpp"
#include "vj/ast.hpp"

using enum ASTTypeExprKind;
#include "vj/ir.hpp"
#include "vj/monomorph.hpp"
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
#include "vj/monomorph_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#define monomorph_context_create monomorph_context_create_impl
#define monomorph_context_destroy monomorph_context_destroy_impl
#define monomorph_context_reset monomorph_context_reset_impl
#define monomorph_mangle_type monomorph_mangle_type_impl
#define monomorph_mangle_name monomorph_mangle_name_impl
#define monomorph_cache_hash monomorph_cache_hash_impl
#define monomorph_cache_lookup monomorph_cache_lookup_impl
#define monomorph_cache_insert monomorph_cache_insert_impl
#define monomorph_type_to_ir monomorph_type_to_ir_impl
#define monomorph_get_or_create_function monomorph_get_or_create_function_impl
#define monomorph_specialize_function monomorph_specialize_function_impl
#define monomorph_queue_function monomorph_queue_function_impl
#define monomorph_process_pending monomorph_process_pending_impl
#define monomorph_get_or_create_struct monomorph_get_or_create_struct_impl
#define monomorph_specialize_struct monomorph_specialize_struct_impl
#define monomorph_resolve_type_args monomorph_resolve_type_args_impl
#define monomorph_infer_type_args monomorph_infer_type_args_impl
#define monomorph_get_stats monomorph_get_stats_impl
#define monomorph_print_stats monomorph_print_stats_impl
#define monomorph_print_cache monomorph_print_cache_impl
#define monomorph_has_error monomorph_has_error_impl
#define monomorph_get_error monomorph_get_error_impl

namespace vj::codegen {


// ============================================================================
// Constants
// ============================================================================

#define INITIAL_BUCKET_COUNT 64
#define INITIAL_PENDING_CAPACITY 16
#define MAX_MANGLED_NAME_LENGTH 512
#define LOAD_FACTOR_THRESHOLD 0.75

// ============================================================================
// Internal Helpers
// ============================================================================

// NOLINTNEXTLINE(cert-dcl50-cpp): internal printf-style diagnostic formatter
static void monomorph_set_error(MonomorphContext* ctx, const char* format, ...) {
    if (!ctx) return;
    ctx->has_error = true;
    
    va_list args;
    va_start(args, format);
    vsnprintf(ctx->error_message, sizeof(ctx->error_message), format, args);
    va_end(args);
}

static MonomorphEntry* monomorph_entry_create(MonomorphContext* ctx) {
    MonomorphEntry* entry = static_cast<MonomorphEntry*>(arena_alloc(ctx->arena, sizeof(MonomorphEntry)));
    if (entry) {
        memset(entry, 0, sizeof(MonomorphEntry));
    }
    return entry;
}

static bool types_array_equal(Type** a, Type** b, size_t count) {
    if (!a && !b) return true;
    if (!a || !b) return false;
    
    for (size_t i = 0; i < count; i++) {
        if (!type_equal(a[i], b[i])) return false;
    }
    return true;
}

/**
 * @brief Resolve a built-in type by name
 */
static Type* monomorph_resolve_builtin_type(MonomorphContext* ctx, 
                                             const char* name, size_t length) {
    if (!ctx || !ctx->types || !name || length == 0) return nullptr;
    
    // Match common built-in types
    if (length == 3 && strncmp(name, "int", 3) == 0) {
        return type_int(ctx->types);
    }
    if (length == 5 && strncmp(name, "float", 5) == 0) {
        return type_float(ctx->types);
    }
    if (length == 4 && strncmp(name, "bool", 4) == 0) {
        return type_bool(ctx->types);
    }
    if (length == 6 && strncmp(name, "string", 6) == 0) {
        return type_string(ctx->types);
    }
    if (length == 4 && strncmp(name, "void", 4) == 0) {
        return type_void(ctx->types);
    }
    if (length == 3 && strncmp(name, "any", 3) == 0) {
        return type_any(ctx->types);
    }
    
    // Also check for i32, i64, f32, f64 variants
    if (length == 3 && strncmp(name, "i32", 3) == 0) {
        return type_int(ctx->types);
    }
    if (length == 3 && strncmp(name, "i64", 3) == 0) {
        return type_int(ctx->types);
    }
    if (length == 3 && strncmp(name, "f32", 3) == 0) {
        return type_float(ctx->types);
    }
    if (length == 3 && strncmp(name, "f64", 3) == 0) {
        return type_float(ctx->types);
    }

    if (length == 3 && strncmp(name, "str", 3) == 0) {
        return type_string(ctx->types);
    }

    if (length > 2 && name[0] == '[' && name[length - 1] == ']') {
        Type* element = monomorph_resolve_builtin_type(ctx, name + 1, length - 2);
        return element ? type_array(ctx->types, element, -1) : nullptr;
    }

    if (length > 1 && name[0] == '*') {
        Type* pointee = monomorph_resolve_builtin_type(ctx, name + 1, length - 1);
        return pointee ? type_pointer(ctx->types, pointee, false) : nullptr;
    }

    if (ctx->symbols) {
        char type_name[256];
        size_t const copy_len = length < sizeof(type_name) - 1 ? length : sizeof(type_name) - 1;
        memcpy(type_name, name, copy_len);
        type_name[copy_len] = '\0';

        Symbol const* sym = symbol_table_lookup(ctx->symbols, type_name);
        if (sym && sym->type) {
            return sym->type;
        }
    }
    
    return nullptr;  // Not a built-in type
}

/**
 * @brief Resolve an AST type expression to a Type*
 * 
 * Converts a parsed type expression (e.g., from a default type parameter)
 * into the corresponding Type* for use in monomorphization.
 */
static Type* monomorph_resolve_type_expr(MonomorphContext* ctx, ASTTypeExpr* type_expr) {
    if (!ctx || !type_expr) return nullptr;
    
    switch (type_expr->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            // Resolve by name
            return monomorph_resolve_builtin_type(ctx, 
                type_expr->as.named.name, 
                type_expr->as.named.length);
            
        case AST_TYPE_ARRAY:
            // Resolve array type: [T]
            if (type_expr->as.array.element_type) {
                Type* elem = monomorph_resolve_type_expr(ctx, type_expr->as.array.element_type);
                if (elem) {
                    return type_array(ctx->types, elem, -1);
                }
            }
            return nullptr;
            
        case AST_TYPE_NULLABLE:
            // Resolve nullable type: T?
            if (type_expr->as.nullable.inner) {
                Type* inner = monomorph_resolve_type_expr(ctx, type_expr->as.nullable.inner);
                if (inner) {
                    return type_nullable(ctx->types, inner);
                }
            }
            return nullptr;
            
        case AST_TYPE_FUNCTION:
            // Resolve function type: (A, B) -> C
            {
                size_t const param_count = type_expr->as.function.param_count;
                Type** param_types = nullptr;
                
                if (param_count > 0) {
                    param_types = static_cast<decltype(param_types)>(arena_alloc(ctx->arena, param_count * sizeof(Type*)));
                    if (!param_types) return nullptr;
                    
                    for (size_t i = 0; i < param_count; i++) {
                        param_types[i] = monomorph_resolve_type_expr(ctx, 
                            type_expr->as.function.param_types[i]);
                        if (!param_types[i]) return nullptr;
                    }
                }
                
                Type* ret_type = type_void(ctx->types);
                if (type_expr->as.function.return_type) {
                    ret_type = monomorph_resolve_type_expr(ctx, type_expr->as.function.return_type);
                    if (!ret_type) return nullptr;
                }
                
                return type_function(ctx->types, param_types, param_count, ret_type, false);
            }
            
        case AST_TYPE_APPLIED:
            // Generic type application (e.g., List<int>) - not fully supported yet
            // Fall through to named resolution of base type
            if (type_expr->as.applied.base) {
                return monomorph_resolve_type_expr(ctx, type_expr->as.applied.base);
            }
            return nullptr;
            
        case AST_TYPE_UNION:
            // Union types - return first member type for now
            if (type_expr->as.union_type.member_count > 0 && 
                type_expr->as.union_type.members) {
                return monomorph_resolve_type_expr(ctx, type_expr->as.union_type.members[0]);
            }
            return nullptr;
            
        default:
            return nullptr;
    }
}

// ============================================================================
// Context Management
// ============================================================================

MonomorphContext* monomorph_context_create(Arena* arena, TypeContext* types,
                                            SymbolTable* symbols, IRModule* module) {
    if (!arena) return nullptr;
    
    MonomorphContext* ctx = static_cast<MonomorphContext*>(arena_alloc(arena, sizeof(MonomorphContext)));
    if (!ctx) return nullptr;
    
    memset(ctx, 0, sizeof(MonomorphContext));
    ctx->arena = arena;
    ctx->types = types;
    ctx->symbols = symbols;
    ctx->module = module;
    
    // Initialize hash table
    ctx->bucket_count = INITIAL_BUCKET_COUNT;
    ctx->buckets = static_cast<decltype(ctx->buckets)>(arena_alloc(arena, ctx->bucket_count * sizeof(MonomorphEntry*)));
    if (!ctx->buckets) return nullptr;
    memset(reinterpret_cast<void*>(ctx->buckets), 0,
           ctx->bucket_count * sizeof(MonomorphEntry*));
    
    // Initialize pending queue
    ctx->pending.capacity = INITIAL_PENDING_CAPACITY;
    ctx->pending.decls = static_cast<decltype(ctx->pending.decls)>(arena_alloc(arena, ctx->pending.capacity * sizeof(ASTDecl*)));
    ctx->pending.type_args = static_cast<decltype(ctx->pending.type_args)>(arena_alloc(arena, ctx->pending.capacity * sizeof(Type**)));
    ctx->pending.arg_counts = static_cast<decltype(ctx->pending.arg_counts)>(arena_alloc(arena, ctx->pending.capacity * sizeof(size_t)));
    
    if (!ctx->pending.decls || !ctx->pending.type_args || !ctx->pending.arg_counts) {
        return nullptr;
    }
    
    return ctx;
}

void monomorph_context_destroy(MonomorphContext* ctx) {
    // Arena handles memory - nothing to free explicitly
    (void)ctx;
}

void monomorph_context_reset(MonomorphContext* ctx) {
    if (!ctx) return;
    
    // Reset hash table
    memset(reinterpret_cast<void*>(ctx->buckets), 0,
           ctx->bucket_count * sizeof(MonomorphEntry*));
    ctx->entry_count = 0;
    
    // Reset pending queue
    ctx->pending.count = 0;
    
    // Reset statistics
    memset(&ctx->stats, 0, sizeof(MonomorphStats));
    
    // Reset error state
    ctx->has_error = false;
    ctx->error_message[0] = '\0';
}

// ============================================================================
// Name Mangling
// ============================================================================

void monomorph_mangle_type(MonomorphContext* ctx, Type* type,
                           char* buffer, size_t buf_size, size_t* offset) {
    if (!type || *offset >= buf_size - 1) return;
    
    const auto type_view = vj::TypeView{type};
    switch (type_view.c_kind()) {
        case TYPE_INT:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "int");
            break;
        case TYPE_FLOAT:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "float");
            break;
        case TYPE_BOOL:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "bool");
            break;
        case TYPE_STRING:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "string");
            break;
        case TYPE_VOID:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "void");
            break;
        case TYPE_ARRAY: {
            *offset += snprintf(buffer + *offset, buf_size - *offset, "Array$");
            const auto* array = type_view.as_array();
            monomorph_mangle_type(ctx, const_cast<Type*>(array->element_type), buffer, buf_size, offset);
            *offset += snprintf(buffer + *offset, buf_size - *offset, "$");
            break;
        }
        case TYPE_STRUCT: {
            const auto* structure = type_view.as_struct();
            const char* name = structure->name;
            size_t const len = structure->name_length;
            if (name && len > 0) {
                *offset += snprintf(buffer + *offset, buf_size - *offset, "%.*s", (int)len, name);
            } else {
                *offset += snprintf(buffer + *offset, buf_size - *offset, "struct");
            }
            
            // If struct was instantiated with type args, include them
            if (structure->type_param_count > 0) {
                *offset += snprintf(buffer + *offset, buf_size - *offset, "$");
                for (size_t i = 0; i < structure->type_param_count; i++) {
                    if (structure->type_params[i].default_type) {
                        monomorph_mangle_type(ctx, const_cast<Type*>(structure->type_params[i].default_type),
                                              buffer, buf_size, offset);
                        if (i < structure->type_param_count - 1) {
                            *offset += snprintf(buffer + *offset, buf_size - *offset, "$");
                        }
                    }
                }
                *offset += snprintf(buffer + *offset, buf_size - *offset, "$");
            }
            break;
        }
        case TYPE_POINTER:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "ptr$");
            monomorph_mangle_type(ctx, const_cast<Type*>(type_view.as_pointer()->pointee_type),
                                  buffer, buf_size, offset);
            *offset += snprintf(buffer + *offset, buf_size - *offset, "$");
            break;
        case TYPE_FUNCTION:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "fn$");
            // Add return type
            monomorph_mangle_type(ctx, const_cast<Type*>(type_view.as_function()->return_type),
                                  buffer, buf_size, offset);
            *offset += snprintf(buffer + *offset, buf_size - *offset, "$");
            break;
        default:
            *offset += snprintf(buffer + *offset, buf_size - *offset, "unknown");
            break;
    }
}

char* monomorph_mangle_name(MonomorphContext* ctx, const char* base_name,
                            Type** type_args, size_t arg_count) {
    if (!ctx || !base_name) return nullptr;
    
    char buffer[MAX_MANGLED_NAME_LENGTH];
    size_t offset = 0;
    
    // Start with base name
    offset += snprintf(buffer + offset, sizeof(buffer) - offset, "%s$", base_name);
    
    // Add each type argument
    for (size_t i = 0; i < arg_count; i++) {
        monomorph_mangle_type(ctx, type_args[i], buffer, sizeof(buffer), &offset);
        if (i < arg_count - 1) {
            offset += snprintf(buffer + offset, sizeof(buffer) - offset, "$");
        }
    }
    
    // Terminate with $
    offset += snprintf(buffer + offset, sizeof(buffer) - offset, "$");
    
    // Allocate and copy result
    size_t const len = strlen(buffer);
    char* result = static_cast<char*>(arena_alloc(ctx->arena, len + 1));
    if (result) {
        memcpy(result, buffer, len + 1);
    }
    return result;
}

// ============================================================================
// Cache Operations
// ============================================================================

uint32_t monomorph_cache_hash(const char* generic_name,
                               Type** type_args, size_t arg_count) {
    uint32_t hash = 5381;
    
    // Hash the name
    if (generic_name) {
        for (const char* p = generic_name; *p; p++) {
            hash = ((hash << 5) + hash) + (uint32_t)*p;
        }
    }
    
    // Hash the type pointers
    for (size_t i = 0; i < arg_count; i++) {
        hash = ((hash << 5) + hash) + (uint32_t)(uintptr_t)type_args[i];
    }
    
    return hash;
}

MonomorphEntry* monomorph_cache_lookup(MonomorphContext* ctx,
                                        const char* generic_name,
                                        Type** type_args, size_t arg_count) {
    if (!ctx || !generic_name) return nullptr;

    uint32_t const hash = monomorph_cache_hash(generic_name, type_args, arg_count);
    size_t const bucket = hash % ctx->bucket_count;

    for (MonomorphEntry* entry = ctx->buckets[bucket]; entry; entry = entry->next) {
        // Check name match
        if (strcmp(entry->generic_name, generic_name) != 0) continue;
        
        // Check type arg count
        if (entry->arg_count != arg_count) continue;
        
        // Check type arg equality
        if (types_array_equal(entry->type_args, type_args, arg_count)) {
            ctx->stats.cache_hits++;
            return entry;
        }
    }
    
    ctx->stats.cache_misses++;
    return nullptr;
}

bool monomorph_cache_insert(MonomorphContext* ctx, MonomorphEntry* entry) {
    if (!ctx || !entry) return false;

    uint32_t const hash =
        monomorph_cache_hash(entry->generic_name, entry->type_args, entry->arg_count);
    size_t const bucket = hash % ctx->bucket_count;

    // Insert at head of chain
    entry->next = ctx->buckets[bucket];
    ctx->buckets[bucket] = entry;
    ctx->entry_count++;
    
    return true;
}

// ============================================================================
// Type Conversion
// ============================================================================

IRType* monomorph_type_to_ir(MonomorphContext* ctx, Type* type) {
    if (!ctx || !type) return nullptr;
    
    const auto type_view = vj::TypeView{type};
    switch (type_view.c_kind()) {
        case TYPE_VOID:
            return ir_type_create_primitive(IR_TYPE_VOID);
        case TYPE_BOOL:
            return ir_type_create_primitive(IR_TYPE_I1);
        case TYPE_INT:
            return ir_type_create_primitive(IR_TYPE_I64);
        case TYPE_FLOAT:
            return ir_type_create_primitive(IR_TYPE_F64);
        case TYPE_STRING:
            return ir_type_create_primitive(IR_TYPE_STRING);
            
        case TYPE_ARRAY: {
            const auto* array = type_view.as_array();
            IRType* elem = monomorph_type_to_ir(ctx, const_cast<Type*>(array->element_type));
            if (!elem) return nullptr;
            return ir_type_create_array(elem, array->size >= 0 ? (size_t)array->size : 0);
        }
        
        case TYPE_POINTER: {
            IRType* pointee = monomorph_type_to_ir(
                ctx, const_cast<Type*>(type_view.as_pointer()->pointee_type));
            if (!pointee) return nullptr;
            return ir_type_create_pointer(pointee);
        }
        
        case TYPE_FUNCTION: {
            const auto* function = type_view.as_function();
            IRType* ret = monomorph_type_to_ir(
                ctx, const_cast<Type*>(function->return_type));
            if (!ret) return nullptr;

            size_t const count = function->param_count;
            IRType** params = nullptr;
            if (count > 0) {
                params = static_cast<decltype(params)>(vj_heap_alloc(count * sizeof(IRType*)));
                if (!params) return nullptr;
                
                for (size_t i = 0; i < count; i++) {
                    params[i] = monomorph_type_to_ir(
                        ctx, const_cast<Type*>(function->param_types[i]));
                    if (!params[i]) {
                        vj_heap_free(params);
                        return nullptr;
                    }
                }
            }
            
            IRType* result =
                ir_type_create_function_ex(ret, params, count, function->is_variadic);
            vj_heap_free(params);
            return result;
        }
        
        case TYPE_STRUCT: {
            // For structs, create IR struct type with field types
            const auto* structure = type_view.as_struct();
            size_t const field_count = structure->field_count;
            IRType** field_types = nullptr;
            char** field_names = nullptr;
            
            if (field_count > 0) {
                field_types = static_cast<decltype(field_types)>(
                    vj_heap_calloc(field_count, sizeof(IRType*)));
                field_names = static_cast<decltype(field_names)>(
                    vj_heap_calloc(field_count, sizeof(char*)));
                if (!field_types || !field_names) {
                    vj_heap_free(field_types);
                    vj_heap_free(field_names);
                    return nullptr;
                }

                // IRModule owns and frees the IR field-name strings. Semantic
                // TypeField names belong to the semantic arena, so copy them
                // before attaching them to an IR type.
                for (size_t i = 0; i < field_count; i++) {
                    TypeField const* field = &structure->fields[i];
                    if (!field->name || field->name_length == 0) continue;
                    if (field->name_length == SIZE_MAX) {
                        for (size_t previous = 0; previous < i; ++previous)
                            vj_heap_free(field_names[previous]);
                        vj_heap_free(field_types);
                        vj_heap_free(field_names);
                        return nullptr;
                    }
                    field_names[i] = static_cast<char*>(
                        vj_heap_alloc(field->name_length + 1));
                    if (!field_names[i]) {
                        for (size_t previous = 0; previous < i; ++previous)
                            vj_heap_free(field_names[previous]);
                        vj_heap_free(field_types);
                        vj_heap_free(field_names);
                        return nullptr;
                    }
                    std::memcpy(field_names[i], field->name, field->name_length);
                    field_names[i][field->name_length] = '\0';
                }

                for (size_t i = 0; i < field_count; i++) {
                    TypeField const* field = &structure->fields[i];
                    field_types[i] = monomorph_type_to_ir(
                        ctx, const_cast<Type*>(field->type));
                    if (!field_types[i]) {
                        for (size_t previous = 0; previous < field_count; ++previous)
                            vj_heap_free(field_names[previous]);
                        vj_heap_free(field_types);
                        vj_heap_free(field_names);
                        return nullptr;
                    }
                }
            }
            
            // Create IR struct type
            IRType* result = ir_type_create_primitive(IR_TYPE_STRUCT);
            if (result) {
                result->struct_type.field_types = field_types;
                result->struct_type.field_count = field_count;
                result->struct_type.field_names = field_names;
            } else {
                for (size_t i = 0; i < field_count; ++i)
                    vj_heap_free(field_names[i]);
                vj_heap_free(field_types);
                vj_heap_free(field_names);
            }
            return result;
        }
        
        case TYPE_ANY:
        case TYPE_OBJECT:
            return ir_type_create_primitive(IR_TYPE_ANY);

        case TYPE_VAR:
            // TYPE_VAR should have been substituted by now
            monomorph_set_error(ctx, "Unresolved type variable in monomorphization");
            return nullptr;
            
        default:
            monomorph_set_error(ctx, "Unsupported type kind %d in monomorphization",
                                static_cast<int>(type_view.c_kind()));
            return nullptr;
    }
}

// ============================================================================
// Function Specialization
// ============================================================================

IRFunction* monomorph_get_or_create_function(MonomorphContext* ctx,
                                              ASTDecl* generic_decl,
                                              Type** type_args, size_t arg_count) {
    if (!ctx || !generic_decl || generic_decl->type != DECL_FUNCTION) {
        return nullptr;
    }

    ASTFuncDecl const* func = &generic_decl->as.func;

    // Check cache first
    MonomorphEntry const* cached = monomorph_cache_lookup(ctx, func->name, type_args, arg_count);
    if (cached && cached->specialized_func) {
        return cached->specialized_func;
    }
    
    // Generate mangled name
    char* mangled = monomorph_mangle_name(ctx, func->name, type_args, arg_count);
    if (!mangled) {
        monomorph_set_error(ctx, "Failed to generate mangled name");
        return nullptr;
    }
    
    // Create specialization
    IRFunction* specialized = monomorph_specialize_function(ctx, generic_decl,
                                                             type_args, arg_count, mangled);
    if (!specialized) {
        return nullptr;
    }
    
    // Cache the result
    MonomorphEntry* entry = monomorph_entry_create(ctx);
    if (entry) {
        entry->generic_name = func->name;
        entry->generic_name_length = func->name_length;
        entry->type_args = type_args;
        entry->arg_count = arg_count;
        entry->mangled_name = mangled;
        entry->specialized_func = specialized;
        monomorph_cache_insert(ctx, entry);
    }
    
    ctx->stats.functions_specialized++;
    return specialized;
}

IRFunction* monomorph_specialize_function(MonomorphContext* ctx,
                                           ASTDecl* generic_decl,
                                           Type** type_args, size_t arg_count,
                                           const char* mangled_name) {
    if (!ctx || !generic_decl || !mangled_name) return nullptr;

    ASTFuncDecl const* func = &generic_decl->as.func;

    // Validate type argument count
    if (arg_count != func->type_param_count) {
        monomorph_set_error(ctx, "Type argument count mismatch: expected %zu, got %zu",
                           func->type_param_count, arg_count);
        return nullptr;
    }
    
    // Build arrays for type substitution
    const char** param_names = static_cast<const char**>(arena_alloc(ctx->arena, arg_count * sizeof(const char*)));
    size_t* param_lengths = static_cast<size_t*>(arena_alloc(ctx->arena, arg_count * sizeof(size_t)));
    
    if (!param_names || !param_lengths) {
        monomorph_set_error(ctx, "Failed to allocate substitution arrays");
        return nullptr;
    }
    
    for (size_t i = 0; i < arg_count; i++) {
        param_names[i] = func->type_params[i].name;
        param_lengths[i] = func->type_params[i].name_length;
    }
    
    // Create type substitution map
    TypeSubstitution const* subst =
        type_substitution_create(ctx->types, param_names, param_lengths, type_args, arg_count);
    if (!subst) {
        monomorph_set_error(ctx, "Failed to create type substitution");
        return nullptr;
    }
    
    // Helper function to resolve a type name (either a type param or primitive)
    // For now, we only support type parameters and built-in types
    Type* return_type = nullptr;
    if (func->return_type_expr) {
        return_type = monomorph_resolve_type_expr(ctx, func->return_type_expr);
        if (!return_type) {
            return_type = type_void(ctx->types);
        }
    } else if (func->return_type && func->return_type_length > 0) {
        // Check if return type is a type parameter
        Type* ret_var = type_substitution_lookup(subst, func->return_type, func->return_type_length);
        if (ret_var) {
            return_type = ret_var;
        } else {
            // Try to match built-in type names
            return_type = monomorph_resolve_builtin_type(ctx, func->return_type, func->return_type_length);
            if (!return_type) {
                return_type = type_void(ctx->types);
            }
        }
    } else {
        return_type = type_void(ctx->types);
    }
    
    // Convert to IR types
    IRType* ir_return_type = monomorph_type_to_ir(ctx, return_type);
    if (!ir_return_type) {
        return nullptr;
    }
    
    // Build parameter IR types
    IRType** param_ir_types = nullptr;
    if (func->param_count > 0) {
        param_ir_types = static_cast<decltype(param_ir_types)>(vj_heap_alloc(func->param_count * sizeof(IRType*)));
        if (!param_ir_types) {
            return nullptr;
        }
        
        for (size_t i = 0; i < func->param_count; i++) {
            ASTParam const* param = &func->params[i];
            Type* param_type = nullptr;
            
            if (param->type_expr) {
                param_type = monomorph_resolve_type_expr(ctx, param->type_expr);
                if (!param_type) {
                    param_type = type_int(ctx->types);
                }
            } else if (param->type_name && param->type_name_length > 0) {
                // Check if parameter type is a type parameter
                Type* param_var = type_substitution_lookup(subst, param->type_name, param->type_name_length);
                if (param_var) {
                    param_type = param_var;
                } else {
                    param_type = monomorph_resolve_builtin_type(ctx, param->type_name, param->type_name_length);
                    if (!param_type) {
                        param_type = type_int(ctx->types);  // Default
                    }
                }
            } else {
                param_type = type_int(ctx->types);  // Default
            }
            
            param_ir_types[i] = monomorph_type_to_ir(ctx, param_type);
            if (!param_ir_types[i]) {
                vj_heap_free(param_ir_types);
                return nullptr;
            }
        }
    }
    
    // Create function type
    IRType* func_type = ir_type_create_function_ex(
        ir_return_type, param_ir_types, func->param_count,
        func->is_variadic);
    vj_heap_free(param_ir_types);
    
    if (!func_type) {
        return nullptr;
    }
    
    // Create IR function with mangled name
    IRFunction* ir_func = ir_function_create(ctx->module, mangled_name, func_type);
    if (!ir_func) {
        return nullptr;
    }
    
    // Note: The function body translation will be handled by the IR builder
    // when it processes the specialized function. We just create the shell here.
    
    return ir_func;
}

bool monomorph_queue_function(MonomorphContext* ctx, ASTDecl* decl,
                               Type** type_args, size_t arg_count) {
    if (!ctx || !decl) return false;
    
    // Check if already queued or specialized
    ASTFuncDecl const* func = &decl->as.func;
    MonomorphEntry const* existing = monomorph_cache_lookup(ctx, func->name, type_args, arg_count);
    if (existing) return true;  // Already handled
    
    // Grow queue if needed
    if (ctx->pending.count >= ctx->pending.capacity) {
        size_t const new_cap = ctx->pending.capacity * 2;
        ASTDecl** new_decls = static_cast<ASTDecl**>(arena_alloc(ctx->arena, new_cap * sizeof(ASTDecl*)));
        Type*** new_args = static_cast<Type***>(arena_alloc(ctx->arena, new_cap * sizeof(Type**)));
        size_t* new_counts = static_cast<size_t*>(arena_alloc(ctx->arena, new_cap * sizeof(size_t)));
        
        if (!new_decls || !new_args || !new_counts) return false;
        
        memcpy(reinterpret_cast<void*>(new_decls), reinterpret_cast<const void*>(ctx->pending.decls),
               ctx->pending.count * sizeof(ASTDecl*));
        memcpy(reinterpret_cast<void*>(new_args), reinterpret_cast<const void*>(ctx->pending.type_args),
               ctx->pending.count * sizeof(Type**));
        memcpy(new_counts, ctx->pending.arg_counts, ctx->pending.count * sizeof(size_t));
        
        ctx->pending.decls = new_decls;
        ctx->pending.type_args = new_args;
        ctx->pending.arg_counts = new_counts;
        ctx->pending.capacity = new_cap;
    }
    
    // Copy type args to arena
    Type** args_copy = static_cast<Type**>(arena_alloc(ctx->arena, arg_count * sizeof(Type*)));
    if (!args_copy) return false;
    memcpy(reinterpret_cast<void*>(args_copy), reinterpret_cast<const void*>(type_args),
           arg_count * sizeof(Type*));
    
    // Add to queue
    ctx->pending.decls[ctx->pending.count] = decl;
    ctx->pending.type_args[ctx->pending.count] = args_copy;
    ctx->pending.arg_counts[ctx->pending.count] = arg_count;
    ctx->pending.count++;
    
    return true;
}

bool monomorph_process_pending(MonomorphContext* ctx) {
    if (!ctx) return false;
    
    while (ctx->pending.count > 0) {
        // Pop from queue
        ctx->pending.count--;
        ASTDecl* decl = ctx->pending.decls[ctx->pending.count];
        Type** type_args = ctx->pending.type_args[ctx->pending.count];
        size_t const arg_count = ctx->pending.arg_counts[ctx->pending.count];

        // Specialize
        IRFunction const* specialized =
            monomorph_get_or_create_function(ctx, decl, type_args, arg_count);
        if (!specialized && ctx->has_error) {
            return false;
        }
    }
    
    return true;
}

// ============================================================================
// Struct Specialization
// ============================================================================

IRType* monomorph_get_or_create_struct(MonomorphContext* ctx,
                                        Type* generic_type,
                                        Type** type_args, size_t arg_count) {
    if (!ctx || !generic_type ||
        vj::TypeView(generic_type).kind() != vj::TypeKindEnum::Struct) {
        return nullptr;
    }

    const auto generic_name = vj::TypeView(generic_type).name();
    if (generic_name.empty()) return nullptr;
    const char* name = generic_name.data();
    
    // Check cache first
    MonomorphEntry const* cached = monomorph_cache_lookup(ctx, name, type_args, arg_count);
    if (cached && cached->specialized_struct) {
        return cached->specialized_struct;
    }
    
    // Instantiate the type (substitute type parameters)
    Type* instantiated = type_instantiate(ctx->types, generic_type, type_args, arg_count);
    if (!instantiated) {
        monomorph_set_error(ctx, "Failed to instantiate generic struct");
        return nullptr;
    }
    
    // Convert to IR type
    IRType* ir_struct = monomorph_specialize_struct(ctx, instantiated);
    if (!ir_struct) {
        return nullptr;
    }
    
    // Cache the result
    char* mangled = monomorph_mangle_name(ctx, name, type_args, arg_count);
    
    MonomorphEntry* entry = monomorph_entry_create(ctx);
    if (entry) {
        entry->generic_name = name;
        entry->generic_name_length = generic_name.size();
        entry->type_args = type_args;
        entry->arg_count = arg_count;
        entry->mangled_name = mangled;
        entry->specialized_struct = ir_struct;
        entry->specialized_type = instantiated;
        monomorph_cache_insert(ctx, entry);
    }
    
    ctx->stats.structs_specialized++;
    return ir_struct;
}

IRType* monomorph_specialize_struct(MonomorphContext* ctx, Type* instantiated_type) {
    if (!ctx || !instantiated_type || instantiated_type->kind != TYPE_STRUCT) {
        return nullptr;
    }
    
    return monomorph_type_to_ir(ctx, instantiated_type);
}

// ============================================================================
// Type Argument Resolution
// ============================================================================

bool monomorph_resolve_type_args(MonomorphContext* ctx, ASTExpr* call_expr,
                                  Type*** out_types, size_t* out_count) {
    if (!ctx || !call_expr || !out_types || !out_count) return false;
    
    // Check if the call has explicit type arguments
    if (call_expr->type != EXPR_CALL) return false;

    ASTCallExpr const* call = &call_expr->as.call;

    // Check for type arguments on the callee
    if (call->callee && call->callee->type == EXPR_INDEX) {
        // Generic call syntax: func<T, U>(args) is parsed as func[T, U](args)
        // This is a simplification - real parser may use different representation
        // For now, return false to indicate no explicit type args
    }
    
    // No explicit type arguments found
    *out_types = nullptr;
    *out_count = 0;
    return true;
}

bool monomorph_infer_type_args(MonomorphContext* ctx, ASTDecl* generic_decl,
                                Type** arg_types, size_t arg_count,
                                Type*** out_types, size_t* out_count) {
    if (!ctx || !generic_decl || !out_types || !out_count) return false;

    ASTFuncDecl const* func = &generic_decl->as.func;
    size_t const type_param_count = func->type_param_count;

    if (type_param_count == 0) {
        *out_types = nullptr;
        *out_count = 0;
        return true;
    }
    
    // Allocate result array
    Type** inferred = static_cast<Type**>(arena_alloc(ctx->arena, type_param_count * sizeof(Type*)));
    if (!inferred) return false;
    
    // Initialize all to nullptr
    for (size_t i = 0; i < type_param_count; i++) {
        inferred[i] = nullptr;
    }
    
    // Simple positional inference: match parameter types to argument types
    size_t const params_to_check = arg_count < func->param_count ? arg_count : func->param_count;

    for (size_t i = 0; i < params_to_check; i++) {
        ASTParam const* param = &func->params[i];
        Type* arg_type = arg_types[i];
        
        if (!param->type_name || param->type_name_length == 0) continue;
        
        // Check if parameter type is a type parameter
        for (size_t j = 0; j < type_param_count; j++) {
            ASTTypeParam const* tp = &func->type_params[j];

            if (tp->name_length == param->type_name_length &&
                strncmp(tp->name, param->type_name, tp->name_length) == 0) {
                // Found a match: this parameter uses type param j
                if (inferred[j] == nullptr) {
                    inferred[j] = arg_type;
                } else if (!type_equal(inferred[j], arg_type)) {
                    monomorph_set_error(ctx, "Conflicting type inference for %.*s",
                                       (int)tp->name_length, tp->name);
                    return false;
                }
                break;
            }
        }
    }
    
    // Check for any unresolved type parameters, use defaults if available
    for (size_t i = 0; i < type_param_count; i++) {
        if (inferred[i] == nullptr) {
            ASTTypeParam const* tp = &func->type_params[i];
            if (tp->default_type) {
                // Resolve the default type expression to a Type*
                Type* resolved = monomorph_resolve_type_expr(ctx, tp->default_type);
                if (resolved) {
                    inferred[i] = resolved;
                } else {
                    monomorph_set_error(ctx, "Cannot resolve default type for parameter %.*s",
                                       (int)tp->name_length, tp->name);
                    return false;
                }
            } else {
                monomorph_set_error(ctx, "Cannot infer type for parameter %.*s",
                                   (int)tp->name_length, tp->name);
                return false;
            }
        }
    }
    
    *out_types = inferred;
    *out_count = type_param_count;
    return true;
}

// ============================================================================
// Statistics & Debugging
// ============================================================================

MonomorphStats monomorph_get_stats(MonomorphContext* ctx) {
    if (!ctx) {
        MonomorphStats empty = {};
        return empty;
    }
    return ctx->stats;
}

void monomorph_print_stats(MonomorphContext* ctx) {
    if (!ctx) return;
    
    printf("=== Monomorphization Statistics ===\n");
    printf("  Functions specialized: %zu\n", ctx->stats.functions_specialized);
    printf("  Structs specialized:   %zu\n", ctx->stats.structs_specialized);
    printf("  Cache hits:            %zu\n", ctx->stats.cache_hits);
    printf("  Cache misses:          %zu\n", ctx->stats.cache_misses);
    printf("  Deduplications:        %zu\n", ctx->stats.deduplications);
    printf("  Total cache entries:   %zu\n", ctx->entry_count);
}

void monomorph_print_cache(MonomorphContext* ctx) {
    if (!ctx) return;
    
    printf("=== Monomorphization Cache ===\n");
    
    for (size_t i = 0; i < ctx->bucket_count; i++) {
        for (MonomorphEntry const* entry = ctx->buckets[i]; entry; entry = entry->next) {
            printf("  %s -> %s", entry->generic_name, entry->mangled_name);
            if (entry->specialized_func) {
                printf(" [function]");
            }
            if (entry->specialized_struct) {
                printf(" [struct]");
            }
            printf("\n");
        }
    }
}

// ============================================================================
// Error Handling
// ============================================================================

bool monomorph_has_error(MonomorphContext* ctx) {
    return (ctx != nullptr) && ctx->has_error;
}

const char* monomorph_get_error(MonomorphContext* ctx) {
    if (!ctx || !ctx->has_error) return nullptr;
    return ctx->error_message;
}

} // namespace vj::codegen
