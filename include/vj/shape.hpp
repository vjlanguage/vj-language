// Object Shapes (Hidden Classes) for VJ Language
// Implements V8-style hidden classes for efficient property access and inline caching

#ifndef VJ_SHAPE_HPP
#define VJ_SHAPE_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// ============================================================================
// Constants
// ============================================================================

#ifdef __cplusplus
inline constexpr size_t SHAPE_MAX_PROPERTIES = 256;       // Max properties per shape
inline constexpr size_t SHAPE_TRANSITION_CACHE = 8;       // Cached transitions per shape
inline constexpr size_t SHAPE_HASH_TABLE_SIZE = 1024;     // Shape registry hash table size
inline constexpr size_t SHAPE_STRING_INTERN_SIZE = 4096;  // Interned property name table size
#else
#define SHAPE_MAX_PROPERTIES     256       // Max properties per shape
#define SHAPE_TRANSITION_CACHE   8         // Cached transitions per shape
#define SHAPE_HASH_TABLE_SIZE    1024      // Shape registry hash table size
#define SHAPE_STRING_INTERN_SIZE 4096      // Interned property name table size
#endif

// ============================================================================
// Property Attributes
// ============================================================================

#ifdef __cplusplus
enum class PropertyAttributes : uint8_t {
    None = 0,
    Writable = 1 << 0,
    Enumerable = 1 << 1,
    Configurable = 1 << 2,
    Accessor = 1 << 3,
};
inline constexpr uint8_t PROP_ATTR_NONE = static_cast<uint8_t>(PropertyAttributes::None);
inline constexpr uint8_t PROP_ATTR_WRITABLE = static_cast<uint8_t>(PropertyAttributes::Writable);
inline constexpr uint8_t PROP_ATTR_ENUMERABLE = static_cast<uint8_t>(PropertyAttributes::Enumerable);
inline constexpr uint8_t PROP_ATTR_CONFIGURABLE = static_cast<uint8_t>(PropertyAttributes::Configurable);
inline constexpr uint8_t PROP_ATTR_ACCESSOR = static_cast<uint8_t>(PropertyAttributes::Accessor);
inline constexpr uint8_t PROP_ATTR_DEFAULT =
    PROP_ATTR_WRITABLE | PROP_ATTR_ENUMERABLE | PROP_ATTR_CONFIGURABLE;
#else
typedef enum {
    PROP_ATTR_NONE       = 0,
    PROP_ATTR_WRITABLE   = 1 << 0,    // Property can be written
    PROP_ATTR_ENUMERABLE = 1 << 1,    // Property appears in for-in
    PROP_ATTR_CONFIGURABLE = 1 << 2,  // Property can be deleted/modified
    PROP_ATTR_ACCESSOR   = 1 << 3,    // Property is getter/setter
    PROP_ATTR_DEFAULT    = PROP_ATTR_WRITABLE | PROP_ATTR_ENUMERABLE | PROP_ATTR_CONFIGURABLE
} PropertyAttributes;
#endif

// ============================================================================
// Property Descriptor
// ============================================================================

// Describes a single property in a shape
struct PropertyDescriptor {
    const char* name;          // Interned property name
    uint32_t name_hash;        // Hash of property name
    uint16_t offset;           // Offset in object's property storage
    uint8_t attributes;        // PropertyAttributes
    uint8_t slot_type;         // Type hint for the slot (for optimization)
};

// Slot types for type-specialized access
#ifdef __cplusplus
enum class SlotType : uint8_t {
    Unknown = 0, Int, Float, Bool, String, Object, Array, Function, Polymorphic
};
inline constexpr SlotType SLOT_TYPE_UNKNOWN = SlotType::Unknown;
inline constexpr SlotType SLOT_TYPE_INT = SlotType::Int;
inline constexpr SlotType SLOT_TYPE_FLOAT = SlotType::Float;
inline constexpr SlotType SLOT_TYPE_BOOL = SlotType::Bool;
inline constexpr SlotType SLOT_TYPE_STRING = SlotType::String;
inline constexpr SlotType SLOT_TYPE_OBJECT = SlotType::Object;
inline constexpr SlotType SLOT_TYPE_ARRAY = SlotType::Array;
inline constexpr SlotType SLOT_TYPE_FUNCTION = SlotType::Function;
inline constexpr SlotType SLOT_TYPE_POLYMORPHIC = SlotType::Polymorphic;
#else
typedef enum {
    SLOT_TYPE_UNKNOWN = 0,     // No type information
    SLOT_TYPE_INT,             // Always contains an integer
    SLOT_TYPE_FLOAT,           // Always contains a float
    SLOT_TYPE_BOOL,            // Always contains a boolean
    SLOT_TYPE_STRING,          // Always contains a string
    SLOT_TYPE_OBJECT,          // Always contains an object
    SLOT_TYPE_ARRAY,           // Always contains an array
    SLOT_TYPE_FUNCTION,        // Always contains a function
    SLOT_TYPE_POLYMORPHIC      // Contains multiple types
} SlotType;
#endif

// ============================================================================
// Shape Transition
// ============================================================================

// Represents a transition from one shape to another
struct ShapeTransition {
    const char* property_name;    // Property that triggers transition
    uint32_t name_hash;           // Hash of property name
    struct Shape* target_shape;   // Shape after adding this property
};

// ============================================================================
// Shape (Hidden Class)
// ============================================================================

struct Shape {
    // Shape identity
    uint32_t id;                   // Unique shape ID
    uint32_t hash;                 // Hash for quick comparison
    
    // Property layout
    PropertyDescriptor* properties;  // Array of property descriptors
    uint16_t property_count;         // Number of properties
    uint16_t property_capacity;      // Capacity of properties array
    uint16_t inline_capacity;        // Number of inline property slots
    
    // Transitions (for property additions)
    ShapeTransition* transitions;    // Cached transitions
    uint16_t transition_count;       // Number of cached transitions
    uint16_t transition_capacity;    // Capacity of transitions array
    
    // Shape hierarchy
    struct Shape* parent;            // Parent shape (before last property added)
    struct Shape* prototype_shape;   // Shape of the prototype object
    
    // Class information
    const char* class_name;          // Name of the class/constructor
    uint32_t class_id;               // Class identifier
    
    // Flags
    uint32_t is_frozen    : 1;       // Object is frozen (no modifications)
    uint32_t is_sealed    : 1;       // Object is sealed (no add/delete)
    uint32_t is_extensible: 1;       // Can add new properties
    uint32_t has_accessor : 1;       // Has getter/setter properties
    uint32_t is_dictionary: 1;       // Fell back to dictionary mode
    uint32_t reserved     : 27;
    
    // Statistics (for optimization decisions)
    uint32_t instance_count;         // Number of objects with this shape
    uint32_t ic_hit_count;           // Inline cache hits
    uint32_t ic_miss_count;          // Inline cache misses
};

// ============================================================================
// Object with Shape
// ============================================================================

// Object header that includes shape pointer
struct ShapedObject {
    Shape* shape;                    // Object's hidden class
    uint64_t* inline_slots;          // Inline property storage
    uint64_t* overflow_slots;        // Overflow storage (for many properties)
    void* elements;                  // Array elements (if array-like)
    uint32_t element_count;          // Number of array elements
    uint32_t element_capacity;       // Capacity of elements array
};

// ============================================================================
// Inline Cache Entry
// ============================================================================

// Polymorphic inline cache entry
struct ICEntry {
    Shape* shape;                    // Expected shape
    uint16_t offset;                 // Property offset
    uint8_t slot_type;               // Expected slot type
    uint8_t hit_count;               // Number of hits
};

// Polymorphic inline cache
struct PolymorphicIC {
    ICEntry entries[4];              // Up to 4 cached shapes
    uint8_t entry_count;             // Number of valid entries
    uint8_t state;                   // Cache state (uninitialized, mono, poly, mega)
};

// IC states
#ifdef __cplusplus
enum class ICState : uint8_t { Uninitialized = 0, Monomorphic, Polymorphic, Megamorphic };
inline constexpr ICState IC_UNINITIALIZED = ICState::Uninitialized;
inline constexpr ICState IC_MONOMORPHIC = ICState::Monomorphic;
inline constexpr ICState IC_POLYMORPHIC = ICState::Polymorphic;
inline constexpr ICState IC_MEGAMORPHIC = ICState::Megamorphic;
#else
typedef enum {
    IC_UNINITIALIZED = 0,
    IC_MONOMORPHIC,                  // Single shape
    IC_POLYMORPHIC,                  // 2-4 shapes
    IC_MEGAMORPHIC                   // Too many shapes - use generic lookup
} ICState;
#endif

// ============================================================================
// Shape Registry
// ============================================================================

// Global registry of all shapes (for deduplication)
struct ShapeRegistry {
    Shape** shapes;                  // Array of shapes
    size_t count;                    // Number of shapes
    size_t capacity;                 // Capacity of array
    
    // Hash table for fast lookup
    Shape** hash_table;              // Hash table buckets
    size_t hash_size;                // Size of hash table
    
    // Interned property names
    const char** interned_names;     // Array of interned strings
    size_t intern_count;             // Number of interned names
    size_t intern_capacity;          // Capacity of intern array
    
    // Root shapes for common types
    Shape* empty_object_shape;       // Shape for {}
    Shape* array_shape;              // Shape for []
    Shape* function_shape;           // Shape for functions
    
    // Statistics
    size_t total_shapes;
    size_t total_transitions;
    size_t transition_cache_hits;
    size_t transition_cache_misses;
    size_t ic_total_hits;
    size_t ic_total_misses;
};

// ============================================================================
// Shape Registry API
// ============================================================================

// Create a shape registry
ShapeRegistry* shape_registry_create(void);

// Destroy a shape registry and all shapes
void shape_registry_destroy(ShapeRegistry* registry);

// Get or create the empty object shape
Shape* shape_get_empty(ShapeRegistry* registry);

// Intern a property name
const char* shape_intern_name(ShapeRegistry* registry, const char* name);

// ============================================================================
// Shape API
// ============================================================================

// Create a new shape (usually via transition)
Shape* shape_create(ShapeRegistry* registry, Shape* parent, const char* class_name);

// Get the shape for adding a property (transition or create new)
Shape* shape_add_property(ShapeRegistry* registry, Shape* current,
                          const char* name, PropertyAttributes attrs);

// Get the shape for deleting a property
Shape* shape_delete_property(ShapeRegistry* registry, Shape* current,
                             const char* name);

// Look up a property in a shape
const PropertyDescriptor* shape_lookup_property(const Shape* shape, const char* name);

// Look up by hash (faster)
const PropertyDescriptor* shape_lookup_property_hash(const Shape* shape, 
                                                      const char* name, 
                                                      uint32_t hash);

// Check if shapes are compatible for IC
bool shape_compatible(const Shape* a, const Shape* b, const char* property);

// Get property offset (-1 if not found)
int32_t shape_get_offset(const Shape* shape, const char* name);

// Freeze a shape (no more modifications)
Shape* shape_freeze(ShapeRegistry* registry, Shape* shape);

// Seal a shape (no add/delete)
Shape* shape_seal(ShapeRegistry* registry, Shape* shape);

// Mark shape as non-extensible
Shape* shape_prevent_extensions(ShapeRegistry* registry, Shape* shape);

// ============================================================================
// Shaped Object API
// ============================================================================

// Create a shaped object with a given shape
ShapedObject* shaped_object_create(Shape* shape, size_t inline_slots);

// Destroy a shaped object
void shaped_object_destroy(ShapedObject* object);

// Get property value by offset (fast path)
static inline uint64_t shaped_object_get_slot(ShapedObject* obj, uint16_t offset) {
    if (offset < obj->shape->inline_capacity) {
        return obj->inline_slots[offset];
    }
    return obj->overflow_slots[offset - obj->shape->inline_capacity];
}

// Set property value by offset (fast path)
static inline void shaped_object_set_slot(ShapedObject* obj, uint16_t offset, uint64_t value) {
    if (offset < obj->shape->inline_capacity) {
        obj->inline_slots[offset] = value;
    } else {
        obj->overflow_slots[offset - obj->shape->inline_capacity] = value;
    }
}

// Get property by name (slow path)
bool shaped_object_get(ShapedObject* obj, const char* name, uint64_t* out_value);

// Set property by name (may transition shape)
bool shaped_object_set(ShapedObject* obj, ShapeRegistry* registry,
                       const char* name, uint64_t value);

// Delete property by name (may transition shape)
bool shaped_object_delete(ShapedObject* obj, ShapeRegistry* registry,
                          const char* name);

// Has own property
bool shaped_object_has_own(const ShapedObject* obj, const char* name);

// Transition object to new shape (after property add/delete)
void shaped_object_transition(ShapedObject* obj, Shape* new_shape);

// ============================================================================
// Inline Cache API
// ============================================================================

// Initialize an inline cache
void ic_init(PolymorphicIC* ic);

// Look up in inline cache (returns true if hit)
bool ic_lookup(PolymorphicIC* ic, Shape* shape, uint16_t* out_offset);

// Update inline cache after a miss
void ic_update(PolymorphicIC* ic, Shape* shape, uint16_t offset, SlotType type);

// Get IC state
ICState ic_get_state(const PolymorphicIC* ic);

// Reset inline cache
void ic_reset(PolymorphicIC* ic);

// ============================================================================
// Property Access with IC (combined lookup)
// ============================================================================

// Get property with inline cache
bool ic_get_property(PolymorphicIC* ic, ShapeRegistry* registry,
                     ShapedObject* obj, const char* name, uint64_t* out_value);

// Set property with inline cache
bool ic_set_property(PolymorphicIC* ic, ShapeRegistry* registry,
                     ShapedObject* obj, const char* name, uint64_t value);

// ============================================================================
// Shape Statistics
// ============================================================================

// Get shape statistics
void shape_get_stats(const ShapeRegistry* registry,
                     size_t* total_shapes,
                     size_t* total_transitions,
                     size_t* ic_hits,
                     size_t* ic_misses);

// Print shape statistics
void shape_print_stats(const ShapeRegistry* registry);

// Dump shape tree (for debugging)
void shape_dump(const Shape* shape, int indent);

// ============================================================================
// Utility Functions
// ============================================================================

// Hash a property name
uint32_t shape_hash_name(const char* name);

// Compare shapes by structure
bool shape_equals(const Shape* a, const Shape* b);

// Get the depth of the shape tree
size_t shape_depth(const Shape* shape);

// Check if shape is in dictionary mode
bool shape_is_dictionary(const Shape* shape);

// Convert to dictionary mode (for too many properties/deletions)
Shape* shape_to_dictionary(ShapeRegistry* registry, Shape* shape);

#endif // VJ_SHAPE_H
