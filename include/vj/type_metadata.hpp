#ifndef VJ_TYPE_METADATA_HPP
#define VJ_TYPE_METADATA_HPP

// Shared reflection metadata domains without runtime descriptor dependencies.
/**
 * Fundamental type kinds in VJ.
 */
enum VjTypeKind {
    VJ_TYPE_VOID,
    VJ_TYPE_NULL,
    VJ_TYPE_BOOL,
    VJ_TYPE_INT,
    VJ_TYPE_FLOAT,
    VJ_TYPE_STRING,
    VJ_TYPE_ARRAY,
    VJ_TYPE_MAP,
    VJ_TYPE_FUNCTION,
    VJ_TYPE_CLOSURE,
    VJ_TYPE_CLASS,
    VJ_TYPE_INSTANCE,
    VJ_TYPE_MODULE,
    VJ_TYPE_ANY,
    // Extended descriptor kinds. Appended to preserve existing ABI values.
    VJ_TYPE_STRUCT,
    VJ_TYPE_ENUM,
    VJ_TYPE_INTERFACE,
    VJ_TYPE_UNION,
    VJ_TYPE_OPAQUE,
    VJ_TYPE_COUNT,
    VJ_TYPE_INVALID = 999
};

/** Metadata visibility for a reflected declaration. */
enum VjMetadataVisibility {
    VJ_METADATA_PRIVATE = 0,
    VJ_METADATA_PUBLIC = 1,
    VJ_METADATA_INTERNAL = 2,
};

#endif
