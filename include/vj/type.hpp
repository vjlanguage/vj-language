/**
 * @file type.h
 * @brief Type System Definitions for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header defines the type system for vjlanguage, including:
 * - Primitive types (int, float, bool, string, null, void)
 * - Compound types (array, function, struct)
 * - Type utilities (comparison, printing, compatibility)
 */

#ifndef VJ_TYPE_HPP
#define VJ_TYPE_HPP

#include "vj/arena.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Interface types retain a non-owning back-reference to their AST declaration.
// Keep the AST definition out of this low-level type header.
struct ASTInterfaceDecl;
struct ASTEnumDecl;
struct ASTDecl;
struct ASTExpr;
struct ASTParam;

// ============================================================================
// Type Categories
// ============================================================================

/**
 * @brief Primary type categories
 */
enum class TypeKind : unsigned char {
    // Primitive types
    TYPE_VOID,          // void - no value
    TYPE_NULL,          // null - null value
    TYPE_BOOL,          // bool - true/false
    TYPE_INT,           // int - 64-bit signed integer
    TYPE_FLOAT,         // float - 64-bit floating point
    TYPE_STRING,        // string - UTF-8 string
    
    // Compound types
    TYPE_ARRAY,         // array - homogeneous collection
    TYPE_FUNCTION,      // function - callable
    TYPE_STRUCT,        // struct - user-defined type
    TYPE_INTERFACE,     // interface - abstract type (behavior specification)
    TYPE_UNION,         // union - sum type (A | B | C)
    TYPE_POINTER,       // pointer - raw pointer type (*T)
    TYPE_REFERENCE,     // reference - safe reference (&T)
    
    // Special types
    TYPE_ANY,           // any - accepts any type (for interop)
    TYPE_OBJECT,        // object - open JSON-shaped dynamic object (<: any)
    TYPE_NEVER,         // never - function never returns
    TYPE_UNKNOWN,       // unknown - type not yet determined
    TYPE_ERROR,         // error - type error marker
    
    // Type variables (for generics/inference)
    TYPE_VAR,           // type variable for inference
    TYPE_ALIAS,         // type alias - named reference to another type
    TYPE_TASK,          // opaque asynchronous computation with an exact result type
    TYPE_BYTES,         // immutable binary sequence, distinct from UTF-8 String
};

// ============================================================================
// Type Flags
// ============================================================================

/**
 * @brief Type modifier flags
 */
enum class TypeFlags : uint32_t {
    TYPE_FLAG_NONE       = 0,
    TYPE_FLAG_NULLABLE   = 1 << 0,  // Type can be null (T?)
    TYPE_FLAG_CONST      = 1 << 1,  // Type is const/immutable
    TYPE_FLAG_REFERENCE  = 1 << 2,  // Type is a reference
    TYPE_FLAG_OPTIONAL   = 1 << 3,  // Type is optional
    TYPE_FLAG_INFERRED   = 1 << 4,  // Type was inferred
    TYPE_FLAG_GENERIC    = 1 << 5,  // Type has generic parameters
    TYPE_FLAG_BUILTIN    = 1 << 6,  // Built-in type
};

[[nodiscard]] constexpr uint32_t type_flag_bits(TypeFlags flags) noexcept {
    return static_cast<uint32_t>(flags);
}

[[nodiscard]] constexpr uint32_t operator&(uint32_t flags, TypeFlags mask) noexcept {
    return flags & type_flag_bits(mask);
}

[[nodiscard]] constexpr uint32_t operator|(uint32_t flags, TypeFlags mask) noexcept {
    return flags | type_flag_bits(mask);
}

[[nodiscard]] constexpr uint32_t operator~(TypeFlags mask) noexcept {
    return ~type_flag_bits(mask);
}

constexpr uint32_t& operator|=(uint32_t& flags, TypeFlags mask) noexcept {
    flags |= type_flag_bits(mask);
    return flags;
}

constexpr uint32_t& operator&=(uint32_t& flags, TypeFlags mask) noexcept {
    flags &= type_flag_bits(mask);
    return flags;
}

// ============================================================================
// Forward Declarations
// ============================================================================

struct Type;
struct TypeContext;
struct TypeParam;
struct TypeField;

// ============================================================================
// Type Structures
// ============================================================================

/**
 * @brief Generic type parameter
 */
struct TypeParam {
    const char* name;       // Parameter name (e.g., "T")
    size_t name_length;
    Type* constraint;       // Optional type constraint
    Type* default_type;     // Optional default type
    // Stable position within the declaring template.  Names are diagnostic
    // text only; package consumers use this ordinal when reconstructing the
    // ordered parameter environment (including unused/phantom parameters).
    uint32_t ordinal;
};

/**
 * @brief Struct field definition
 */
struct TypeField {
    const char* name;       // Field name
    size_t name_length;
    Type* type;             // Field type
    bool is_optional;       // Optional field?
    bool is_readonly;       // Readonly field?
    enum class DefaultKind : uint8_t {
        None,
        Null,
        Boolean,
        Integer,
        Float,
        String,
        Unsupported,
    } default_kind;
    int64_t default_integer;
    double default_float;
    const char* default_string;
    size_t default_string_length;
    bool default_boolean;
};

namespace vj::semantic {
void type_field_set_default(TypeField& field, const ASTExpr* expression);
}

/**
 * @brief Array type data
 */
struct TypeArray {
    Type* element_type;     // Type of array elements
    int64_t size;           // Fixed size (-1 for dynamic)
};

/** Opaque computation with an exact completion type. */
struct TypeTask {
    Type* result_type;
};

/** Function type data. */
struct TypeFunction {
    const ASTParam* default_parameters; // Borrowed from the declaring function or lambda in the compilation arena.
    Type** param_types;     // Parameter types
    size_t param_count;
    size_t min_arity;       // Required positional arguments before defaults/varargs
    Type* return_type;      // Return type
    bool is_variadic;       // Has variadic parameter?
    TypeParam* type_params; // Generic type parameters (NULL if not generic)
    size_t type_param_count;
    // Declaration binders, in parameter order; never inferred from names or
    // signature occurrences. The retained type generation owns these nodes.
    Type** type_param_variables;
};

/**
 * @brief Struct type data
 */
struct TypeStruct {
    // Borrowed canonical source owner; the compilation arena must outlive use.
    const ASTDecl* definition_declaration;
    const ASTEnumDecl* enum_declaration; // Borrowed from the owning compilation session.
    Type** checked_enum_constructors; // Arena-owned signatures in declaration order.
    size_t checked_enum_constructor_count;
    const char* name;       // Struct name
    size_t name_length;
    const char* defining_module_path; // Arena-owned source declaration owner
    size_t declaration_offset; // Byte offset in the defining source snapshot
    bool has_declaration_offset;
    TypeField* fields;      // Struct fields
    size_t field_count;
    TypeParam* type_params; // Generic type parameters
    size_t type_param_count;
    Type** applied_args;    // Concrete arguments for an instantiated generic type
    size_t applied_arg_count;
    struct TypeStructMethod* methods; // Method set available to structural interface checks
    size_t method_count;
    Type** implemented_interfaces;  // Interfaces this struct implements (via impl blocks)
    size_t implemented_interface_count;
};

/** A method signature attached to a struct's method set. */
struct TypeStructMethod {
    const char* name;
    size_t name_length;
    Type* function_type;
};

/**
 * @brief Interface method signature for type system
 */
struct TypeInterfaceMethod {
    const char* name;       // Method name
    size_t name_length;
    Type** param_types;     // Parameter types
    size_t param_count;
    Type* return_type;      // Return type
    bool is_static;         // Whether this is a static method
    bool is_variadic;       // Whether the final parameter is variadic
};

/**
 * @brief Interface field signature for type system
 */
struct TypeInterfaceField {
    const char* name;       // Field name
    size_t name_length;
    Type* type;             // Field type
    bool is_readonly;       // Whether field is readonly
};

/**
 * @brief Interface type data
 */
struct TypeInterface {
    const char* name;           // Interface name
    size_t name_length;
    const char* defining_module_path; // Arena-owned source declaration owner
    size_t declaration_offset; // Byte offset in the defining source snapshot
    bool has_declaration_offset;
    TypeInterfaceMethod* methods;  // Required methods
    size_t method_count;
    TypeInterfaceField* fields;    // Required fields (for structural matching)
    size_t field_count;
    Type** base_interfaces;     // Parent interfaces
    size_t base_count;
    TypeParam* type_params;     // Generic type parameters
    size_t type_param_count;
    ASTInterfaceDecl* decl;     // Non-owning AST declaration back-reference
    Type** applied_args;        // Concrete arguments for an instantiated interface
    size_t applied_arg_count;
    bool generic_abi;            // Implementation entry points use tagged-any ABI
};

/**
 * @brief Union type data (sum type: A | B | C)
 */
struct TypeUnion {
    Type** variants;        // Variant types
    size_t variant_count;
    const char* name;       // Optional union name (for named unions)
    size_t name_length;
};

/**
 * @brief Pointer type data (*T)
 */
struct TypePointer {
    Type* pointee_type;     // Type being pointed to
    bool is_mutable;        // Can the pointed-to value be modified?
};

/**
 * @brief Reference type data (&T)
 */
struct TypeReference {
    Type* referenced_type;  // Type being referenced
    bool is_mutable;        // Is this a mutable reference?
};

/**
 * @brief Type variable data (for inference)
 */
struct TypeVar {
    uint32_t id;            // Unique ID for this type variable
    const Type* origin;     // Canonical arena-owned variable; modifiers preserve this identity.
    Type* resolved;         // Resolved type (NULL if unresolved)
    const char* name;       // Optional name (for error messages)
};

/**
 * @brief Type alias data (named reference to another type)
 */
struct TypeAlias {
    const char* name;       // Alias name
    size_t name_length;
    Type* aliased_type;     // The type this alias refers to
    TypeParam* type_params; // Generic type parameters (for generic aliases)
    size_t type_param_count;
    bool is_resolved;       // Whether the alias has been resolved
};

/**
 * @brief Main type structure
 */
struct Type {
    TypeKind kind;          // Type category
    uint32_t flags;         // Type flags (TypeFlags)
    uint32_t id;            // Unique type ID
    
    union {
        TypeArray array;        // For TYPE_ARRAY
        TypeTask task;          // For TYPE_TASK
        TypeFunction function;  // For TYPE_FUNCTION
        TypeStruct structure;   // For TYPE_STRUCT
        TypeInterface interface_type; // For TYPE_INTERFACE
        TypeUnion union_type;   // For TYPE_UNION
        TypePointer pointer;    // For TYPE_POINTER
        TypeReference reference; // For TYPE_REFERENCE
        TypeVar var;            // For TYPE_VAR
        TypeAlias alias;        // For TYPE_ALIAS
    } as;
};

namespace vj::semantic {
Type* type_task(TypeContext* ctx, Type* result_type);
}

// ============================================================================
// Type Context
// ============================================================================

/**
 * @brief Cache entry for generic type instantiation
 */
struct TypeInstantiationCacheEntry {
    Type* generic_type;         // The generic type being instantiated
    Type** type_args;           // Type arguments used
    size_t arg_count;           // Number of type arguments
    Type* instantiated_type;    // The resulting instantiated type
    struct TypeInstantiationCacheEntry* next; // Hash chain
};

/**
 * @brief Cache for generic type instantiations to avoid duplicate work
 */
struct TypeInstantiationCache {
    TypeInstantiationCacheEntry** buckets;
    size_t bucket_count;
    size_t entry_count;
};

/**
 * @brief Type context for managing types and type variables
 */
struct TypeContext {
    Arena* arena;           // Arena for type allocations
    Type** types;           // All registered types
    size_t type_count;
    size_t type_capacity;
    uint32_t next_type_id;
    uint32_t next_var_id;
    
    // Cached primitive types
    Type* type_void;
    Type* type_null;
    Type* type_bool;
    Type* type_int;
    Type* type_float;
    Type* type_string;
    Type* type_bytes;
    Type* type_any;
    Type* type_object;
    Type* type_never;
    Type* type_unknown;
    Type* type_error;
    
    // Instantiation cache for generics
    TypeInstantiationCache* instantiation_cache;
    
    // Constraint error diagnostics (populated by type_instantiate on failure)
    struct TypeConstraintError {
        char message[512];
        bool has_error;
    } last_constraint_error;
};

// ============================================================================
// Type Context Management
// ============================================================================

/**
 * @brief Initialize a type context
 * @param ctx The context to initialize
 * @param arena Arena for allocations
 * @return true on success
 */
bool type_context_init(TypeContext* ctx, Arena* arena);

/**
 * @brief Destroy a type context (frees internal structures, not arena)
 * @param ctx The context to destroy
 */
void type_context_destroy(TypeContext* ctx);

// ============================================================================
// Primitive Type Accessors
// ============================================================================

/**
 * @brief Get the void type
 */
Type* type_void(TypeContext* ctx);

/**
 * @brief Get the null type
 */
Type* type_null(TypeContext* ctx);

/**
 * @brief Get the bool type
 */
Type* type_bool(TypeContext* ctx);

/**
 * @brief Get the int type
 */
Type* type_int(TypeContext* ctx);

/**
 * @brief Get the float type
 */
Type* type_float(TypeContext* ctx);

/**
 * @brief Get the string type
 */
Type* type_string(TypeContext* ctx);

/**
 * @brief Get the any type
 */
Type* type_any(TypeContext* ctx);

/**
 * @brief Get the open dynamic object type
 */
Type* type_object(TypeContext* ctx);

/**
 * @brief Get the never type
 */
Type* type_never(TypeContext* ctx);

/**
 * @brief Get the unknown type
 */
Type* type_unknown(TypeContext* ctx);

/**
 * @brief Get the error type
 */
Type* type_error(TypeContext* ctx);

// ============================================================================
// Compound Type Constructors
// ============================================================================

/**
 * @brief Create an array type
 * @param ctx Type context
 * @param element_type Type of array elements
 * @param size Fixed size (-1 for dynamic array)
 * @return New array type
 */
Type* type_array(TypeContext* ctx, Type* element_type, int64_t size);

/**
 * @brief Create a function type
 * @param ctx Type context
 * @param param_types Array of parameter types
 * @param param_count Number of parameters
 * @param return_type Return type
 * @param is_variadic Whether function is variadic
 * @return New function type
 */
Type* type_function(TypeContext* ctx, Type** param_types, size_t param_count,
                    Type* return_type, bool is_variadic);
void type_function_set_min_arity(Type* type, size_t min_arity);
size_t type_function_min_arity(const Type* type);

/**
 * @brief Create a struct type
 * @param ctx Type context
 * @param name Struct name
 * @param name_length Length of name
 * @param fields Array of fields
 * @param field_count Number of fields
 * @return New struct type
 */
Type* type_struct(TypeContext* ctx, const char* name, size_t name_length,
                  TypeField* fields, size_t field_count);

/**
 * @brief Create a generic struct type with type parameters
 * @param ctx Type context
 * @param name Struct name
 * @param name_length Length of name
 * @param fields Array of fields
 * @param field_count Number of fields
 * @param type_params Array of type parameters
 * @param type_param_count Number of type parameters
 * @return New generic struct type
 */
Type* type_struct_generic(TypeContext* ctx, const char* name, size_t name_length,
                          TypeField* fields, size_t field_count,
                          TypeParam* type_params, size_t type_param_count);

/**
 * @brief Create an interface type
 * @param ctx Type context
 * @param name Interface name
 * @param name_length Length of name
 * @param methods Array of method signatures
 * @param method_count Number of methods
 * @param fields Array of field signatures
 * @param field_count Number of fields
 * @param base_interfaces Array of base interface types
 * @param base_count Number of base interfaces
 * @param decl Pointer to AST declaration (for back-reference)
 * @return New interface type
 */
Type* type_interface(TypeContext* ctx, const char* name, size_t name_length,
                     TypeInterfaceMethod* methods, size_t method_count,
                     TypeInterfaceField* fields, size_t field_count,
                     Type** base_interfaces, size_t base_count,
                     void* decl);

/**
 * @brief Create a generic interface type
 * @param ctx Type context
 * @param name Interface name
 * @param name_length Length of name
 * @param methods Array of method signatures
 * @param method_count Number of methods
 * @param fields Array of field signatures
 * @param field_count Number of fields
 * @param base_interfaces Array of base interface types
 * @param base_count Number of base interfaces
 * @param type_params Generic type parameters
 * @param type_param_count Number of type parameters
 * @param decl Pointer to AST declaration (for back-reference)
 * @return New generic interface type
 */
Type* type_interface_generic(TypeContext* ctx, const char* name, size_t name_length,
                             TypeInterfaceMethod* methods, size_t method_count,
                             TypeInterfaceField* fields, size_t field_count,
                             Type** base_interfaces, size_t base_count,
                             TypeParam* type_params, size_t type_param_count,
                             void* decl);

/**
 * @brief Get the deterministic runtime identity of an interface type.
 *
 * The identity is derived from the canonical interface name rather than an
 * allocation address or context-local type id. It is carried into interface-
 * call IR and bytecode so independently compiled module artifacts agree on
 * the same interface contract.
 */
uint32_t type_interface_id(const Type* interface_type);

/**
 * @brief Create a type variable (for inference)
 * @param ctx Type context
 * @param name Optional name for error messages
 * @return New type variable
 */
Type* type_var_new(TypeContext* ctx, const char* name);

/**
 * @brief Create a union type (sum type: A | B | C)
 * @param ctx Type context
 * @param variants Array of variant types
 * @param variant_count Number of variants
 * @param name Optional union name
 * @param name_length Length of name
 * @return New union type
 */
Type* type_union(TypeContext* ctx, Type** variants, size_t variant_count,
                 const char* name, size_t name_length);

/**
 * @brief Create a pointer type (*T)
 * @param ctx Type context
 * @param pointee_type Type being pointed to
 * @param is_mutable Whether the pointed-to value can be modified
 * @return New pointer type
 */
Type* type_pointer(TypeContext* ctx, Type* pointee_type, bool is_mutable);

/**
 * @brief Create a reference type (&T)
 * @param ctx Type context
 * @param referenced_type Type being referenced
 * @param is_mutable Whether this is a mutable reference
 * @return New reference type
 */
Type* type_reference(TypeContext* ctx, Type* referenced_type, bool is_mutable);

/**
 * @brief Create a type alias
 * @param ctx Type context
 * @param name Alias name
 * @param name_length Length of name
 * @param aliased_type The type this alias refers to
 * @param type_params Generic type parameters (can be NULL)
 * @param type_param_count Number of type parameters
 * @return New type alias
 */
Type* type_alias(TypeContext* ctx, const char* name, size_t name_length,
                 Type* aliased_type, TypeParam* type_params, size_t type_param_count);

/**
 * @brief Resolve a type alias to its underlying type
 * @param type The type to resolve (may be an alias)
 * @return The underlying type (resolves through alias chains)
 */
Type* type_alias_resolve(Type* type);

// ============================================================================
// Generic Type Support (Monomorphization)
// ============================================================================

/**
 * @brief Substitution map for type parameter instantiation
 */
struct TypeSubstitution {
    // Identity entries never fall back to names. Null while a legacy caller
    // still supplies declaration names rather than checked variable anchors.
    const Type** parameter_variables;
    const char** param_names;   // Type parameter names
    size_t* param_name_lengths; // Lengths of parameter names
    Type** param_types;         // Corresponding concrete types
    size_t count;               // Number of substitutions
};

namespace vj::semantic {
// Compares authenticated nominal owners, independently of applied arguments.
bool type_struct_same_declaration(const Type* left, const Type* right);
TypeSubstitution* type_substitution_for_variables(TypeContext* ctx,
    const Type* const* variables, Type* const* replacements, size_t count);
}

/**
 * @brief Create a type substitution map
 * @param ctx Type context
 * @param param_names Array of parameter names
 * @param param_name_lengths Lengths of parameter names
 * @param param_types Array of concrete types
 * @param count Number of entries
 * @return New substitution map
 */
TypeSubstitution* type_substitution_create(TypeContext* ctx,
                                            const char** param_names,
                                            size_t* param_name_lengths,
                                            Type** param_types,
                                            size_t count);

/**
 * @brief Look up a type parameter in a substitution map
 * @param subst The substitution map
 * @param name Parameter name
 * @param name_length Length of name
 * @return Concrete type for parameter, or NULL if not found
 */
Type* type_substitution_lookup(const TypeSubstitution* subst,
                               const char* name, size_t name_length);

/**
 * @brief Instantiate a generic type with concrete type arguments
 * 
 * Supports default type parameters: if fewer type arguments are provided
 * than the generic type has parameters, default types (if specified) are used.
 * Results are cached to avoid duplicate instantiations.
 * 
 * @param ctx Type context
 * @param generic_type The generic type to instantiate
 * @param type_args Array of type arguments (can be fewer than params if defaults exist)
 * @param arg_count Number of type arguments
 * @return Instantiated type, or error type on failure
 */
Type* type_instantiate(TypeContext* ctx, Type* generic_type,
                       Type** type_args, size_t arg_count);

/**
 * @brief Initialize the instantiation cache
 * @param ctx Type context
 * @return true on success
 */
bool type_instantiation_cache_init(TypeContext* ctx);

/**
 * @brief Clear all entries from the instantiation cache
 * @param ctx Type context
 */
void type_instantiation_cache_clear(TypeContext* ctx);

/**
 * @brief Get statistics about the instantiation cache
 * @param ctx Type context
 * @param hit_count Output: number of cache hits (can be NULL)
 * @param entry_count Output: number of cached entries (can be NULL)
 */
void type_instantiation_cache_stats(TypeContext* ctx, size_t* hit_count, size_t* entry_count);

/**
 * @brief Apply a substitution to a type, replacing type parameters with concrete types
 * @param ctx Type context
 * @param type Type to substitute in
 * @param subst Substitution map
 * @return Substituted type
 */
Type* type_substitute(TypeContext* ctx, Type* type, const TypeSubstitution* subst);

/**
 * @brief Check if a type is a generic type (has unsubstituted type parameters)
 * @param type The type to check
 * @return true if the type is generic
 */
bool type_is_generic(const Type* type);

/**
 * @brief Check if a type satisfies a constraint
 * 
 * This function checks if a given type satisfies a type constraint.
 * Constraints can be:
 * - Interface types: The type must implement the interface
 * - Union types: The type must satisfy ALL variants (intersection constraint)
 * - Struct types: The type must be the same struct or inherit from it
 * 
 * @param ctx Type context
 * @param type The type to check
 * @param constraint The constraint type
 * @return true if the type satisfies the constraint, false otherwise
 */
bool type_satisfies_constraint(TypeContext* ctx, const Type* type, const Type* constraint);

/**
 * @brief Register that a struct type implements an interface
 * 
 * This function records that a struct type implements a specific interface,
 * which is used during constraint validation to determine if a struct
 * satisfies interface constraints.
 * 
 * New relation storage requires the target Type to belong to ctx->arena.
 * An identical existing relation succeeds without allocating or modifying it.
 *
 * @param ctx Type context
 * @param struct_type The struct type
 * @param interface_type The interface being implemented
 * @return true on success, false on failure (e.g., allocation failed)
 */
bool type_struct_add_interface(TypeContext* ctx, Type* struct_type, Type* interface_type);

/** Add a method signature to a struct's method set. */
bool type_struct_add_method(TypeContext* ctx, Type* struct_type, const char* name,
                            size_t name_length, Type* function_type);

/**
 * @brief Check if a struct type implements a specific interface
 * 
 * @param struct_type The struct type to check
 * @param interface_type The interface to check for
 * @return true if the struct implements the interface
 */
bool type_struct_implements(const Type* struct_type, const Type* interface_type);

// Assign once; a record cannot be rebound to another checked declaration.
namespace vj::semantic {
bool type_struct_set_definition_declaration(Type* type, const ASTDecl* declaration);
}

/**
 * @brief Get the type parameters of a generic struct type
 * @param type Struct type
 * @return Type parameters, or NULL if not a generic struct
 */
TypeParam* type_struct_type_params(const Type* type);

/**
 * @brief Get the number of type parameters of a generic struct type
 * @param type Struct type
 * @return Number of type parameters, or 0 if not generic
 */
size_t type_struct_type_param_count(const Type* type);

// ============================================================================
// Type Modifiers
// ============================================================================

/**
 * @brief Make a type nullable (T?)
 * @param ctx Type context
 * @param type Base type
 * @return Nullable version of type
 */
Type* type_nullable(TypeContext* ctx, Type* base);

/**
 * @brief Make a type const
 * @param ctx Type context
 * @param type Base type
 * @return Const version of type
 */
Type* type_const(TypeContext* ctx, Type* base);

// ============================================================================
// Type Queries
// ============================================================================

/**
 * @brief Check if type is a primitive type
 */
bool type_is_primitive(const Type* type);

/**
 * @brief Check if type is a numeric type (int or float)
 */
bool type_is_numeric(const Type* type);

/**
 * @brief Check if type is nullable
 */
bool type_is_nullable(const Type* type);

/**
 * @brief Check if type is const
 */
bool type_is_const(const Type* type);

/**
 * @brief Check if type is a function type
 */
bool type_is_function(const Type* type);

/**
 * @brief Check if type is an array type
 */
bool type_is_array(const Type* type);

/**
 * @brief Check if type is a struct type
 */
bool type_is_struct(const Type* type);

/**
 * @brief Check if type is a union type
 */
bool type_is_union(const Type* type);

/**
 * @brief Check if type is a pointer type
 */
bool type_is_pointer(const Type* type);

/**
 * @brief Check if type is a reference type
 */
bool type_is_reference(const Type* type);

/**
 * @brief Check if type is a type variable
 */
bool type_is_var(const Type* type);

/**
 * @brief Check if type is resolved (not a variable or unknown)
 */
bool type_is_resolved(const Type* type);

/**
 * @brief Check if type is an error type
 */
bool type_is_error(const Type* type);

/**
 * @brief Check if type is an unknown type
 */
bool type_is_unknown(const Type* type);

// ============================================================================
// Type Comparison
// ============================================================================

/**
 * @brief Check if two types are equal
 * @param a First type
 * @param b Second type
 * @return true if types are structurally equal
 */
bool type_equal(const Type* a, const Type* b);

/**
 * @brief Check if a type is compatible with another (for assignment)
 * @param target Target type (left-hand side)
 * @param source Source type (right-hand side)
 * @return true if source can be assigned to target
 */
bool type_compatible(const Type* target, const Type* source);

/**
 * @brief Get the common type of two types (for binary operations)
 * @param ctx Type context
 * @param a First type
 * @param b Second type
 * @return Common type, or error type if incompatible
 */
Type* type_common(TypeContext* ctx, const Type* a, const Type* b);

// ============================================================================
// Type Utilities
// ============================================================================

/**
 * @brief Get the name of a type kind
 * @param kind Type kind
 * @return String name of the kind
 */
const char* type_kind_name(TypeKind kind);

/**
 * @brief Get a string representation of a type
 * @param type The type
 * @param buffer Output buffer
 * @param size Buffer size
 * @return Number of characters written (excluding null terminator)
 */
size_t type_to_string(const Type* type, char* buffer, size_t size);

/**
 * @brief Print a type to stdout (for debugging)
 * @param type The type to print
 */
void type_print(const Type* type);

/**
 * @brief Get the size of a type in bytes (for codegen)
 * @param type The type
 * @return Size in bytes, or 0 for unsized types
 */
size_t type_size(const Type* type);

/**
 * @brief Get the alignment of a type in bytes
 * @param type The type
 * @return Alignment in bytes
 */
size_t type_alignment(const Type* type);

// ============================================================================
// Type Inference Support
// ============================================================================

/**
 * @brief Resolve a type variable to a concrete type
 * @param type_var The type variable
 * @param resolved The resolved type
 * @return true on success, false if already resolved to different type
 */
bool type_var_resolve(Type* type_var, Type* resolved);

/**
 * @brief Get the resolved type (following type variable chains)
 * @param type The type (may be a type variable)
 * @return The resolved type, or the original if not a variable
 */
Type* type_resolve(Type* type);

/**
 * @brief Check if a type contains unresolved type variables
 * @param type The type to check
 * @return true if type contains unresolved variables
 */
bool type_has_unresolved_vars(const Type* type);

// ============================================================================
// Array Type Utilities
// ============================================================================

/**
 * @brief Get the element type of an array
 * @param type Array type
 * @return Element type, or NULL if not an array
 */
Type* type_array_element(const Type* type);

/**
 * @brief Get the size of an array (-1 for dynamic)
 * @param type Array type
 * @return Array size, or -1 for dynamic, or 0 if not an array
 */
int64_t type_array_size(const Type* type);

// ============================================================================
// Function Type Utilities
// ============================================================================

/**
 * @brief Get the return type of a function
 * @param type Function type
 * @return Return type, or NULL if not a function
 */
Type* type_function_return(const Type* type);

/**
 * @brief Get the parameter count of a function
 * @param type Function type
 * @return Parameter count, or 0 if not a function
 */
size_t type_function_param_count(const Type* type);

/**
 * @brief Get a parameter type of a function
 * @param type Function type
 * @param index Parameter index
 * @return Parameter type, or NULL if not a function or index out of bounds
 */
Type* type_function_param(const Type* type, size_t index);

/**
 * @brief Check if function is variadic
 * @param type Function type
 * @return true if variadic, false otherwise
 */
bool type_function_is_variadic(const Type* type);

/**
 * @brief Check if two function types are compatible
 * @param target Target function type
 * @param source Source function type
 * @return true if compatible (can assign source to target)
 */
bool type_function_compatible(const Type* target, const Type* source);

/**
 * @brief Check if function type matches signature
 * @param func_type Function type to check
 * @param param_types Expected parameter types
 * @param param_count Number of parameters
 * @param return_type Expected return type
 * @return true if matches
 */
bool type_function_matches_signature(const Type* func_type, Type** param_types,
                                      size_t param_count, Type* return_type);

/**
 * @brief Create a generic function type with type parameters
 * @param ctx Type context
 * @param type_params Type parameters
 * @param type_param_count Number of type parameters
 * @param param_types Parameter types (may reference type params)
 * @param param_count Number of parameters
 * @param return_type Return type (may reference type params)
 * @param is_variadic Whether function is variadic
 * @return New generic function type
 */
Type* type_function_generic(TypeContext* ctx, TypeParam* type_params,
                             size_t type_param_count, Type** param_types,
                             size_t param_count, Type* return_type, bool is_variadic);

// ============================================================================
// Struct Type Utilities
// ============================================================================

/**
 * @brief Get the name of a struct type
 * @param type Struct type
 * @return Struct name, or NULL if not a struct
 */
const char* type_struct_name(const Type* type);

/**
 * @brief Get the field count of a struct
 * @param type Struct type
 * @return Field count, or 0 if not a struct
 */
size_t type_struct_field_count(const Type* type);

/**
 * @brief Get a field by index
 * @param type Struct type
 * @param index Field index
 * @return Field pointer, or NULL if not a struct or index out of bounds
 */
const TypeField* type_struct_field(const Type* type, size_t index);

/**
 * @brief Find a field by name
 * @param type Struct type
 * @param name Field name
 * @param name_length Length of name
 * @return Field pointer, or NULL if not found
 */
const TypeField* type_struct_find_field(const Type* type, const char* name, size_t name_length);

// ============================================================================
// Union Type Utilities
// ============================================================================

/**
 * @brief Get the variant count of a union type
 * @param type Union type
 * @return Variant count, or 0 if not a union
 */
size_t type_union_variant_count(const Type* type);

/**
 * @brief Get a variant type by index
 * @param type Union type
 * @param index Variant index
 * @return Variant type, or NULL if not a union or index out of bounds
 */
Type* type_union_variant(const Type* type, size_t index);

/**
 * @brief Check if a type is a variant of a union
 * @param union_type Union type
 * @param variant_type Type to check
 * @return true if variant_type is a valid variant of union_type
 */
bool type_union_has_variant(const Type* union_type, const Type* variant_type);

// ============================================================================
// Pointer Type Utilities
// ============================================================================

/**
 * @brief Get the pointee type of a pointer
 * @param type Pointer type
 * @return Pointee type, or NULL if not a pointer
 */
Type* type_pointer_pointee(const Type* type);

/**
 * @brief Check if pointer is nullable
 * @param type Pointer type
 * @return true if nullable, false if non-null or not a pointer
 */
bool type_pointer_is_nullable(const Type* type);

/**
 * @brief Check if pointer is mutable
 * @param type Pointer type
 * @return true if mutable, false if const or not a pointer
 */
bool type_pointer_is_mutable(const Type* type);

// ============================================================================
// Reference Type Utilities
// ============================================================================

/**
 * @brief Get the target type of a reference
 * @param type Reference type
 * @return Target type, or NULL if not a reference
 */
Type* type_reference_target(const Type* type);

/**
 * @brief Check if reference is mutable
 * @param type Reference type
 * @return true if mutable, false if const or not a reference
 */
bool type_reference_is_mutable(const Type* type);

#endif // VJ_TYPE_H
