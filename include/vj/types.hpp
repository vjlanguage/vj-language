/**
 * @file types.h
 * @brief Runtime type information
 * 
 * Provides runtime type information (RTTI) and type metadata
 * for the VJ language type system.
 */

#ifndef VJ_TYPES_HPP
#define VJ_TYPES_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Type Kinds
// ============================================================================

#include "vj/type_metadata.hpp"

/** An exclusive source range retained only by full metadata artifacts. */
struct VjSourceSpan {
    uint32_t start_line;
    uint32_t start_column;
    uint32_t start_offset;
    uint32_t end_line;
    uint32_t end_column;
    uint32_t end_offset;
};

/** Flags describing a reflected field. */
enum VjTypeFieldFlags {
    VJ_TYPEFIELD_NONE       = 0,
    VJ_TYPEFIELD_READABLE   = 1 << 0,
    VJ_TYPEFIELD_WRITABLE   = 1 << 1,
    VJ_TYPEFIELD_READONLY   = 1 << 2,
    VJ_TYPEFIELD_OPTIONAL   = 1 << 3,
    VJ_TYPEFIELD_STATIC     = 1 << 4,
    VJ_TYPEFIELD_COMPUTED   = 1 << 5,
    VJ_TYPEFIELD_OPAQUE     = 1 << 6,
};

/** Internal metadata encoding for field visibility in serialized flags. */
#define VJ_TYPEFIELD_VISIBILITY_SHIFT 16U
#define VJ_TYPEFIELD_VISIBILITY_MASK (3U << VJ_TYPEFIELD_VISIBILITY_SHIFT)

/** Safe literal defaults retained for full-profile struct field metadata. */
enum VjFieldDefaultKind {
    VJ_FIELD_DEFAULT_NONE = 0,
    VJ_FIELD_DEFAULT_NULL,
    VJ_FIELD_DEFAULT_BOOL,
    VJ_FIELD_DEFAULT_INT,
    VJ_FIELD_DEFAULT_FLOAT,
    VJ_FIELD_DEFAULT_STRING,
    VJ_FIELD_DEFAULT_UNSUPPORTED,
};

/** A field edge in the canonical runtime type metadata graph. */
struct VjTypeFieldInfo {
    const char* name;
    uint32_t type_id;
    uint32_t index;
    VjMetadataVisibility visibility;
    uint32_t flags;
    /** Full-profile leading documentation comment, when retained. */
    const char* documentation;
    /** Full-profile safe literal default classification, when retained. */
    VjFieldDefaultKind default_kind;
    int64_t default_int;
    double default_float;
    const char* default_string;
    uint32_t default_source_line;
    uint32_t default_source_column;
    uint32_t default_source_offset;
    uint32_t default_source_end_offset;
};

/** A generic parameter edge in the canonical runtime type metadata graph. */
struct VjTypeParameterInfo {
    const char* name;
    uint32_t constraint_type_id;
    uint32_t default_type_id;
};

/** A concrete argument applied to a generic type, in declaration order. */
struct VjTypeArgumentInfo {
    uint32_t type_id;
    uint32_t index;
};


/** A declaration-ordered enum variant descriptor. */
struct VjTypeVariantInfo {
    const char* name;
    uint32_t index;
    /** First payload type for compatibility with the original L2 query. */
    uint32_t payload_type_id;
    uint32_t flags;
    /** Complete ordered payload type IDs for tuple/struct variants. */
    const uint32_t* payload_type_ids;
    size_t payload_type_count;
};

/** A method edge owned by a type descriptor. */
struct VjTypeMethodInfo {
    const char* name;
    uint32_t function_id;
    VjMetadataVisibility visibility;
    uint32_t flags;
};

/** Flags describing a function or callable declaration. */
enum VjFunctionFlags {
    VJ_FUNCTION_NONE          = 0,
    VJ_FUNCTION_REFLECTABLE   = 1 << 0,
    VJ_FUNCTION_NATIVE        = 1 << 1,
    VJ_FUNCTION_VARIADIC      = 1 << 2,
    VJ_FUNCTION_ASYNC         = 1 << 3,
    VJ_FUNCTION_THROWS        = 1 << 4,
    VJ_FUNCTION_METHOD        = 1 << 5,
    VJ_FUNCTION_MACRO         = 1 << 6,
    VJ_FUNCTION_COMPTIME      = 1 << 7,
    VJ_FUNCTION_CLOSURE       = 1 << 8,
};

/** Flags describing a function parameter. */
enum VjFunctionParameterFlags {
    VJ_FUNCTION_PARAMETER_NONE    = 0,
    VJ_FUNCTION_PARAMETER_OPTIONAL = 1 << 0,
    VJ_FUNCTION_PARAMETER_VARIADIC = 1 << 1,
    VJ_FUNCTION_PARAMETER_RECEIVER = 1 << 2,
};

/** Literal default values retained for safe reflected invocation. */
enum VjFunctionDefaultKind {
    VJ_FUNCTION_DEFAULT_NONE = 0,
    VJ_FUNCTION_DEFAULT_NULL,
    VJ_FUNCTION_DEFAULT_BOOL,
    VJ_FUNCTION_DEFAULT_INT,
    VJ_FUNCTION_DEFAULT_FLOAT,
    VJ_FUNCTION_DEFAULT_STRING,
    VJ_FUNCTION_DEFAULT_UNSUPPORTED,
};

/** A function parameter descriptor. */
struct VjFunctionParameterInfo {
    const char* name;
    uint32_t type_id;
    uint32_t flags;
    VjFunctionDefaultKind default_kind;
    int64_t default_int;
    double default_float;
    const char* default_string;
    /** Full-profile source location of the default expression. */
    uint32_t default_source_line;
    uint32_t default_source_column;
    uint32_t default_source_offset;
    uint32_t default_source_end_offset;
};

/** A retained full-profile bytecode PC-to-source-line mapping. */
struct VjFunctionDebugLineInfo {
    uint32_t pc;
    uint32_t line;
};

/** A retained full-profile local descriptor.
 *
 * type_index is the bytecode-local type-table index from the debug artifact.
 * type_id is the canonical cross-artifact VjTypeId. It is zero when the
 * compiler cannot prove a canonical identity for the local.
 */
struct VjFunctionDebugLocalInfo {
    const char* name;
    uint32_t slot;
    uint32_t type_index;
    uint32_t type_id;
    uint32_t start_pc;
    uint32_t end_pc;
};

/** A retained full-profile closure capture descriptor. */
struct VjFunctionCaptureInfo {
    const char* name;
    uint32_t type_id;
    uint32_t index;
};

/** A canonical function descriptor. */
struct VjFunctionInfo {
    const char* name;
    const char* module_name;
    uint32_t return_type_id;
    const VjFunctionParameterInfo* parameters;
    size_t parameter_count;
    uint32_t flags;
    VjMetadataVisibility visibility;
    uint32_t id;
    uint32_t metadata_version;
    uint32_t artifact_id;
    uint64_t artifact_identity;
    const char* source_file;
    const VjFunctionDebugLineInfo* debug_lines;
    size_t debug_line_count;
    const VjFunctionDebugLocalInfo* debug_locals;
    size_t debug_local_count;
    const VjFunctionCaptureInfo* captures;
    size_t capture_count;
    /** Full-profile leading documentation comment, when retained. */
    const char* documentation;
    /** Full-profile declaration source range. All zeros when not retained. */
    VjSourceSpan source_span;
    /** Metadata profile that produced this descriptor (0=minimal, 1=standard, 2=full). */
    uint8_t metadata_profile;
};

/** Runtime profiler counters owned by the canonical function registry. */
struct VjFunctionProfileInfo {
    uint64_t call_count;
    uint64_t total_time_ns;
    uint64_t allocation_count;
    uint64_t allocation_slots;
};

/** Result of deterministic public-function candidate selection. */
enum VjFunctionSelectionStatus {
    VJ_FUNCTION_SELECTION_NONE = 0,
    VJ_FUNCTION_SELECTION_SELECTED = 1,
    VJ_FUNCTION_SELECTION_AMBIGUOUS = 2,
    VJ_FUNCTION_SELECTION_INVALID_ARGUMENTS = 3,
};

/** Kinds of public module export. */
enum VjModuleExportKind {
    VJ_MODULE_EXPORT_FUNCTION = 0,
    VJ_MODULE_EXPORT_TYPE,
    VJ_MODULE_EXPORT_VARIABLE,
    VJ_MODULE_EXPORT_MODULE,
};

/** A canonical module export descriptor. */
struct VjModuleExportInfo {
    const char* name;
    VjModuleExportKind kind;
    uint32_t type_id;
    uint32_t function_id;
    VjMetadataVisibility visibility;
    const char* origin_module_name;
    const char* origin_name;
    const char* owner_module_name;
};

/** A canonical module descriptor. */
struct VjModuleInfo {
    const char* name;
    const char* path;
    const VjModuleExportInfo* exports;
    size_t export_count;
    uint32_t id;
    uint32_t metadata_version;
    uint32_t artifact_id;
    uint64_t artifact_identity;
    /** Full-profile leading documentation comment, when retained. */
    const char* documentation;
    /** Bounded full-profile source snapshot embedded in the artifact. */
    const uint8_t* source_snapshot;
    size_t source_snapshot_size;
    uint64_t source_snapshot_identity;
};

/**
 * Runtime type information structure.
 */
struct VjTypeInfo {
    VjTypeKind kind;               /**< Type kind */
    const char* name;              /**< Type name */
    size_t size;                   /**< Size in bytes */
    size_t alignment;              /**< Alignment requirement */
    struct VjTypeInfo* element;    /**< Element type (for arrays) */
    struct VjTypeInfo* key;        /**< Key type (for maps) */
    struct VjTypeInfo* value;      /**< Value type (for maps) */
    struct VjTypeInfo* parent;     /**< Parent class (for inheritance) */
    /** Ordered parent/interface edges for multiple inheritance. */
    const uint32_t* parent_type_ids;
    size_t parent_count;
    uint32_t flags;                /**< Type flags */

    // Appended descriptor metadata preserves existing aggregate initializers.
    uint32_t id;                             /**< Registry-owned stable ID */
    const char* module_name;                 /**< Owning module name, optional */
    const VjTypeFieldInfo* fields;           /**< Field descriptors */
    size_t field_count;                      /**< Number of field descriptors */
    const VjTypeMethodInfo* methods;         /**< Method descriptors */
    size_t method_count;                     /**< Number of method descriptors */
    const VjTypeParameterInfo* parameters;   /**< Generic parameter descriptors */
    size_t parameter_count;                  /**< Number of parameter descriptors */
    const VjTypeArgumentInfo* arguments;     /**< Applied generic argument descriptors */
    size_t argument_count;                   /**< Number of applied arguments */
    const VjTypeVariantInfo* variants;       /**< Enum variant descriptors */
    size_t variant_count;                    /**< Number of enum variants */
    uint32_t metadata_version;               /**< Descriptor schema version */
    uint32_t artifact_id;                    /**< Stable ID within artifact */
    uint64_t artifact_identity;              /**< Stable artifact digest */
    /** Full-profile leading documentation comment, when retained. */
    const char* documentation;
    /** Full-profile declaration source range. All zeros when not retained. */
    VjSourceSpan source_span;
    /** Defining source path for a nominal declaration, when available. */
    const char* defining_module_path;
    /** Byte offset within the defining source; valid only when flagged. */
    uint64_t declaration_offset;
    bool has_declaration_offset;
};

/** Current canonical type descriptor schema version. */
#define VJ_TYPE_METADATA_VERSION 1u

/**
 * Type flags.
 */
enum VjTypeFlags {
    VJ_TYPEFLAG_NONE       = 0,
    VJ_TYPEFLAG_PRIMITIVE  = 1 << 0,   /**< Primitive type */
    VJ_TYPEFLAG_REFERENCE  = 1 << 1,   /**< Reference type */
    VJ_TYPEFLAG_NULLABLE   = 1 << 2,   /**< Can be null */
    VJ_TYPEFLAG_IMMUTABLE  = 1 << 3,   /**< Immutable type */
    VJ_TYPEFLAG_BUILTIN    = 1 << 4,   /**< Built-in type */
};

// ============================================================================
// Type Registry
// ============================================================================

/**
 * Initialize the type registry.
 * @return true on success
 */
bool vj_types_init(void);

/**
 * Shutdown the type registry.
 */
void vj_types_shutdown(void);

/**
 * Register a new type.
 * @param info Type information
 * @return Type ID or 0 on failure
 */
uint32_t vj_type_register(const VjTypeInfo* info);

/** Replace the owned graph edges of an existing type descriptor. */
bool vj_type_update_metadata(uint32_t type_id, const VjTypeInfo* info);

/** Register a compiler-emitted introspection metadata artifact. */
#ifdef __cplusplus
extern "C" {
#endif
bool vj_metadata_register_artifact(const uint8_t* data, size_t size);

/**
 * Render a validated metadata artifact as a canonical JSON manifest.
 *
 * The returned string is heap allocated by the VJ runtime and must be freed
 * with vj_metadata_free_json(). The manifest is intended for tools
 * such as the language server; it is not a runtime reflection handle.
 */
char* vj_metadata_render_json(const uint8_t* data, size_t size);
/** Release a string returned by vj_metadata_render_json(). */
void vj_metadata_free_json(char* json);

/**
 * Register metadata from a deployed artifact file.
 *
 * The file is a standalone metadata sidecar containing the bytes returned by
 * `bc_metadata_data`. Use `vj_metadata_register_bytecode_file` for `.vjbc`.
 */
bool vj_metadata_register_artifact_file(const char* filename);
#ifdef __cplusplus
}  // extern "C"
#endif

/**
 * Get type info by ID.
 * @param type_id Type ID
 * @return Type info or NULL
 */
const VjTypeInfo* vj_type_get(uint32_t type_id);

/**
 * Get type info by name.
 * @param name Type name
 * @return Type info or NULL
 */
const VjTypeInfo* vj_type_find(const char* name);

/** Resolve one registered type by metadata graph identity and local type ID. */
const VjTypeInfo* vj_type_find_by_artifact_identity(uint64_t artifact_identity,
                                                   uint32_t artifact_id);

/** Find a type addressable through the public reflection surface. */
const VjTypeInfo* vj_type_find_public(const char* name);
bool vj_type_is_public(const VjTypeInfo* type);

/** Resolve the legacy name-hash identity used by older object constructors. */
uint32_t vj_type_resolve_legacy_id(uint32_t legacy_id);

/** Find the first canonical descriptor for a runtime kind. */
const VjTypeInfo* vj_type_find_kind(VjTypeKind kind);

/** Get the registry-owned ID for a descriptor. */
uint32_t vj_type_id(const VjTypeInfo* type);

/** Get the owning module name, or NULL when unqualified. */
const char* vj_type_module_name(const VjTypeInfo* type);
uint32_t vj_type_artifact_id(const VjTypeInfo* type);
uint64_t vj_type_artifact_identity(const VjTypeInfo* type);

/** Get a field descriptor by declaration index. */
const VjTypeFieldInfo* vj_type_field(const VjTypeInfo* type, size_t index);

/** Find a field descriptor by name. */
const VjTypeFieldInfo* vj_type_find_field(const VjTypeInfo* type,
                                          const char* name);

/** Get a method descriptor by declaration index. */
const VjTypeMethodInfo* vj_type_method(const VjTypeInfo* type, size_t index);

/** Get a generic parameter descriptor by declaration index. */
const VjTypeParameterInfo* vj_type_parameter(const VjTypeInfo* type,
                                             size_t index);
const VjTypeVariantInfo* vj_type_variant(const VjTypeInfo* type, size_t index);
uint32_t vj_type_variant_payload_type_id(const VjTypeVariantInfo* variant, size_t index);

/** Register and retrieve canonical function descriptors. */
uint32_t vj_function_register(const VjFunctionInfo* info);
bool vj_function_update_metadata(uint32_t function_id, const VjFunctionInfo* info);
const VjFunctionInfo* vj_function_get(uint32_t function_id);
const VjFunctionInfo* vj_function_find_by_artifact(uint64_t artifact_identity,
                                                    uint32_t artifact_id);
const VjFunctionInfo* vj_function_find_runtime_name(const char* name);
const VjFunctionInfo* vj_function_find(const char* module_name,
                                      const char* name);
const VjFunctionInfo* vj_function_find_public(const char* name);
size_t vj_function_public_candidate_count(const char* name);
const VjFunctionInfo* vj_function_public_candidate(const char* name, size_t index);
VjFunctionSelectionStatus vj_function_select_public(const char* name,
                                                    const uint32_t* argument_type_ids,
                                                    size_t argument_count,
                                                    uint32_t* out_function_id);
bool vj_function_is_public(const VjFunctionInfo* function);
uint32_t vj_function_artifact_id(const VjFunctionInfo* function);
uint64_t vj_function_artifact_identity(const VjFunctionInfo* function);
const VjFunctionParameterInfo* vj_function_parameter(const VjFunctionInfo* info,
                                                     size_t index);
uint64_t vj_function_profile_enter(uint32_t function_id);
void vj_function_profile_leave(uint32_t function_id, uint64_t start_time_ns);
bool vj_function_profile_enabled(void);
bool vj_function_profile_snapshot(uint32_t function_id, VjFunctionProfileInfo* out);
void vj_function_profile_record_allocation(uint32_t function_id, uint64_t slots);

/** Register and retrieve canonical module descriptors. */
uint32_t vj_module_register(const VjModuleInfo* info);
bool vj_module_update_metadata(uint32_t module_id, const VjModuleInfo* info);
const VjModuleInfo* vj_module_get(uint32_t module_id);
const VjModuleInfo* vj_module_find(const char* name);
uint32_t vj_module_artifact_id(const VjModuleInfo* module);
uint64_t vj_module_artifact_identity(const VjModuleInfo* module);
const VjModuleExportInfo* vj_module_export(const VjModuleInfo* info,
                                            size_t index);
const VjModuleExportInfo* vj_module_find_export(const VjModuleInfo* info,
                                                const char* name);

/**
 * Get type kind name.
 * @param kind Type kind
 * @return Kind name string
 */
const char* vj_type_kind_name(int kind);

// ============================================================================
// Built-in Types
// ============================================================================

/**
 * Get built-in type IDs.
 */
uint32_t vj_type_void(void);
uint32_t vj_type_null(void);
uint32_t vj_type_bool(void);
uint32_t vj_type_int(void);
uint32_t vj_type_float(void);
uint32_t vj_type_string(void);
uint32_t vj_type_any(void);

// ============================================================================
// Type Checking
// ============================================================================

/**
 * Check if types are equal.
 * @param a First type
 * @param b Second type
 * @return true if equal
 */
bool vj_type_equals(const VjTypeInfo* a, const VjTypeInfo* b);

/**
 * Check if type is assignable.
 * @param target Target type
 * @param source Source type
 * @return true if source can be assigned to target
 */
bool vj_type_assignable(const VjTypeInfo* target, const VjTypeInfo* source);

/**
 * Check if type is subtype.
 * @param super Super type
 * @param sub Sub type
 * @return true if sub is subtype of super
 */
bool vj_type_is_subtype(const VjTypeInfo* super, const VjTypeInfo* sub);

/**
 * Check if type is primitive.
 * @param type Type to check
 * @return true if primitive
 */
bool vj_type_is_primitive(const VjTypeInfo* type);

/**
 * Check if type is reference.
 * @param type Type to check
 * @return true if reference type
 */
bool vj_type_is_reference(const VjTypeInfo* type);

#endif /* VJ_TYPES_H */
