/**
 * VJ Language Register Allocation
 *
 * This module implements register allocation for targeting register-based
 * machines (native code generation or register-based VMs).
 *
 * Features:
 * - Virtual register system with unlimited virtual registers
 * - Linear scan register allocation algorithm
 * - Register spilling with stack slot assignment
 * - Live range analysis and interval computation
 * - Move coalescing for optimization
 * - Support for multiple target architectures
 */

#ifndef VJ_REGALLOC_HPP
#define VJ_REGALLOC_HPP

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// Forward declarations
struct IRFunction;
struct IRInstruction;
struct IRValue;

// ============================================================================
// Constants
// ============================================================================

#define REG_MAX_PHYSICAL        64      // Maximum physical registers
#define REG_MAX_VIRTUAL         4096    // Maximum virtual registers per function
#define REG_MAX_LIVE_INTERVALS  4096    // Maximum live intervals
#define REG_INVALID             0xFFFF  // Invalid register marker
#define REG_SPILLED             0xFFFE  // Spilled to stack marker

// ============================================================================
// Register Classes
// ============================================================================

/**
 * Register class - groups of registers with similar properties
 */
enum RegClass {
    REG_CLASS_NONE = 0,
    REG_CLASS_GPR,          // General purpose registers
    REG_CLASS_FPR,          // Floating point registers
    REG_CLASS_VEC,          // Vector/SIMD registers
    REG_CLASS_SPECIAL,      // Special purpose (SP, FP, etc.)
    REG_CLASS_COUNT
};

/**
 * Register flags for physical registers
 */
enum RegFlags {
    REG_FLAG_NONE       = 0,
    REG_FLAG_CALLEE_SAVED = 1 << 0,     // Preserved across calls
    REG_FLAG_CALLER_SAVED = 1 << 1,     // Clobbered by calls
    REG_FLAG_RESERVED   = 1 << 2,       // Reserved (SP, FP, etc.)
    REG_FLAG_ARGUMENT   = 1 << 3,       // Used for argument passing
    REG_FLAG_RETURN     = 1 << 4,       // Used for return values
    REG_FLAG_SCRATCH    = 1 << 5,       // Temporary scratch register
    REG_FLAG_CALLER_SAVED_RESERVED = REG_FLAG_CALLER_SAVED | REG_FLAG_RESERVED,
    REG_FLAG_CALLEE_SAVED_RESERVED = REG_FLAG_CALLEE_SAVED | REG_FLAG_RESERVED
};

// ============================================================================
// Virtual Register
// ============================================================================

/**
 * Virtual register - unlimited registers before allocation
 */
struct VReg {
    uint16_t id;                // Virtual register ID
    RegClass reg_class;         // Required register class
    uint8_t size;               // Size in bytes (1, 2, 4, 8)
    bool is_fixed;              // Must be in specific physical register
    uint16_t fixed_preg;        // Fixed physical register (if is_fixed)

    // Source information
    IRValue* ir_value;          // Associated IR value (if any)
    const char* name;           // Debug name
};

/**
 * Virtual register file - collection of virtual registers
 */
struct VRegFile {
    VReg* regs;                 // Array of virtual registers
    size_t count;               // Number of virtual registers
    size_t capacity;            // Allocated capacity
    uint16_t next_id;           // Next virtual register ID
};

// ============================================================================
// Physical Register
// ============================================================================

/**
 * Physical register descriptor
 */
struct PReg {
    uint16_t id;                // Physical register ID
    const char* name;           // Register name (e.g., "rax", "r0")
    RegClass reg_class;         // Register class
    uint8_t size;               // Size in bytes
    RegFlags flags;             // Register flags

    // Aliasing information
    uint16_t alias_of;          // Parent register (if sub-register)
    uint16_t* aliases;          // Sub-registers
    uint8_t alias_count;        // Number of aliases
};

/**
 * Physical register file - target machine registers
 */
struct PRegFile {
    PReg* regs;                 // Array of physical registers
    size_t count;               // Number of registers

    // Register counts by class
    size_t gpr_count;           // General purpose register count
    size_t fpr_count;           // Floating point register count
    size_t vec_count;           // Vector register count

    // Allocatable registers (excluding reserved)
    uint16_t* allocatable;      // Allocatable register IDs
    size_t allocatable_count;   // Number of allocatable registers

    // Callee-saved registers
    uint16_t* callee_saved;     // Callee-saved register IDs
    size_t callee_saved_count;  // Number of callee-saved registers
};

// ============================================================================
// Live Range and Intervals
// ============================================================================

/**
 * Program point - position in instruction stream
 */
struct ProgramPoint {
    uint32_t block_id;          // Basic block ID
    uint32_t instr_idx;         // Instruction index within block
    bool is_def;                // Definition point (vs use point)
};

/**
 * Live range segment - contiguous range where value is live
 */
struct LiveSegment {
    uint32_t start;             // Start position (instruction number)
    uint32_t end;               // End position (exclusive)
};

/**
 * Live interval - complete lifetime of a virtual register
 */
struct LiveInterval {
    uint16_t vreg;              // Virtual register

    // Segments
    LiveSegment* segments;      // Array of live segments
    size_t segment_count;       // Number of segments
    size_t segment_capacity;    // Allocated capacity

    // Use positions
    uint32_t* use_positions;    // Instruction positions where used
    size_t use_count;           // Number of uses
    size_t use_capacity;        // Allocated capacity

    // Computed properties
    uint32_t first_use;         // First use position
    uint32_t last_use;          // Last use position
    uint32_t spill_weight;      // Weight for spill decisions

    // Allocation result
    uint16_t assigned_reg;      // Assigned physical register (or REG_INVALID)
    int32_t spill_slot;         // Stack slot if spilled (-1 if not)

    // Flags
    bool is_split;              // Has been split
    struct LiveInterval* split_parent;  // Parent if split
    struct LiveInterval* split_child;   // Child if split
};

/**
 * Live interval collection
 */
struct LiveIntervals {
    LiveInterval* intervals;    // Array of intervals
    size_t count;               // Number of intervals
    size_t capacity;            // Allocated capacity
};

// ============================================================================
// Interference Graph (for graph coloring)
// ============================================================================

/**
 * Interference graph node
 */
struct IGNode {
    uint16_t vreg;              // Virtual register
    uint32_t degree;            // Number of neighbors
    uint16_t* neighbors;        // Neighbor virtual registers
    size_t neighbor_count;      // Number of neighbors
    size_t neighbor_capacity;   // Allocated capacity

    // Coloring state
    bool is_precolored;         // Has fixed physical register
    bool is_spilled;            // Marked for spilling
    int16_t color;              // Assigned color (physical register)

    // Move coalescing
    uint16_t* move_neighbors;   // Connected by move instructions
    size_t move_neighbor_count; // Number of move neighbors
};

/**
 * Interference graph
 */
struct InterferenceGraph {
    IGNode* nodes;              // Array of nodes
    size_t count;               // Number of nodes
    size_t capacity;            // Allocated capacity

    // Index by virtual register
    int32_t* vreg_to_node;      // vreg -> node index (-1 if none)
    size_t vreg_to_node_size;   // Size of mapping array
};

// ============================================================================
// Spill Slot
// ============================================================================

/**
 * Spill slot on the stack
 */
struct SpillSlot {
    int32_t offset;             // Offset from frame pointer
    uint8_t size;               // Size in bytes
    uint16_t vreg;              // Virtual register using this slot
    bool is_free;               // Available for reuse
};

/**
 * Spill slot manager
 */
struct SpillSlots {
    SpillSlot* slots;           // Array of spill slots
    size_t count;               // Number of slots
    size_t capacity;            // Allocated capacity
    int32_t next_offset;        // Next available offset
    size_t total_size;          // Total spill area size
};

// ============================================================================
// Register Allocation Context
// ============================================================================

/**
 * Allocation algorithm choice
 */
enum RegAllocAlgorithm {
    REG_ALLOC_LINEAR_SCAN,      // Linear scan algorithm
    REG_ALLOC_GRAPH_COLORING,   // Graph coloring algorithm
    REG_ALLOC_SIMPLE            // Simple allocation (for debugging)
};

/**
 * Allocation options
 */
struct RegAllocOptions {
    RegAllocAlgorithm algorithm;    // Algorithm to use
    bool enable_coalescing;         // Enable move coalescing
    bool enable_splitting;          // Enable live range splitting
    bool minimize_spills;           // Prioritize reducing spills
    bool optimize_for_size;         // Optimize for code size
    uint32_t max_iterations;        // Max coalescing iterations
};

/**
 * Allocation statistics
 */
struct RegAllocStats {
    size_t virtual_regs;        // Number of virtual registers
    size_t physical_regs_used;  // Number of physical registers used
    size_t spills;              // Number of spills
    size_t reloads;             // Number of reloads
    size_t moves_inserted;      // Number of moves inserted
    size_t moves_coalesced;     // Number of moves coalesced
    size_t splits;              // Number of live range splits
    size_t spill_slot_bytes;    // Total spill slot size
};

/**
 * Register allocation result
 */
struct RegAllocResult {
    bool success;               // Allocation succeeded

    // Register assignments
    uint16_t* vreg_to_preg;     // Virtual -> physical mapping
    size_t vreg_count;          // Number of virtual registers

    // Spill information
    int32_t* vreg_to_slot;      // Virtual -> spill slot (-1 if not spilled)
    SpillSlots spill_slots;     // Spill slot information

    // Statistics
    RegAllocStats stats;        // Allocation statistics

    // Error information
    const char* error_msg;      // Error message if failed
};

/**
 * Register allocator context
 */
struct RegAllocContext {
    // Input
    IRFunction* function;       // Function to allocate
    const PRegFile* pregs;      // Target physical registers
    RegAllocOptions options;    // Allocation options

    // Virtual registers
    VRegFile vregs;             // Virtual register file

    // Liveness analysis
    LiveIntervals intervals;    // Live intervals

    // Graph coloring (if used)
    InterferenceGraph ig;       // Interference graph

    // Spilling
    SpillSlots spills;          // Spill slots

    // Working state
    uint16_t* active;           // Active intervals (linear scan)
    size_t active_count;        // Number of active intervals
    size_t active_capacity;     // Active capacity

    // Free registers
    bool* reg_available;        // Physical register availability

    // Result
    RegAllocResult result;      // Allocation result
};

// ============================================================================
// Target Machine Description
// ============================================================================

/**
 * Common target architectures
 */
enum TargetArch {
    TARGET_ARCH_GENERIC,        // Generic (for testing)
    TARGET_ARCH_X86_64,         // x86-64
    TARGET_ARCH_ARM64,          // AArch64
    TARGET_ARCH_RISCV64,        // RISC-V 64-bit
    TARGET_ARCH_VJ_REG_VM       // VJ register-based VM
};

/**
 * Target machine description
 */
struct TargetMachine {
    TargetArch arch;            // Target architecture
    const char* name;           // Architecture name
    PRegFile pregs;             // Physical registers
    uint8_t pointer_size;       // Pointer size in bytes
    uint8_t stack_alignment;    // Stack alignment
    bool has_fpu;               // Has floating point unit
    bool has_simd;              // Has SIMD support
};

// ============================================================================
// Virtual Register API
// ============================================================================

/**
 * Initialize virtual register file
 */
void vreg_file_init(VRegFile* file);

/**
 * Destroy virtual register file
 */
void vreg_file_destroy(VRegFile* file);

/**
 * Create a new virtual register
 */
uint16_t vreg_create(VRegFile* file, RegClass reg_class, uint8_t size);

/**
 * Create a fixed virtual register (must be in specific physical register)
 */
uint16_t vreg_create_fixed(VRegFile* file, uint16_t preg, RegClass reg_class, uint8_t size);

/**
 * Get virtual register by ID
 */
VReg* vreg_get(VRegFile* file, uint16_t id);

/**
 * Set virtual register name (for debugging)
 */
void vreg_set_name(VRegFile* file, uint16_t id, const char* name);

/**
 * Set associated IR value
 */
void vreg_set_ir_value(VRegFile* file, uint16_t id, IRValue* value);

// ============================================================================
// Physical Register API
// ============================================================================

/**
 * Initialize physical register file for target
 */
void preg_file_init(PRegFile* file, TargetArch arch);

/**
 * Destroy physical register file
 */
void preg_file_destroy(PRegFile* file);

/**
 * Get physical register by ID
 */
const PReg* preg_get(const PRegFile* file, uint16_t id);

/**
 * Get physical register by name
 */
const PReg* preg_get_by_name(const PRegFile* file, const char* name);

/**
 * Get allocatable registers for class
 */
size_t preg_get_allocatable(const PRegFile* file, RegClass reg_class,
                            uint16_t* out_regs, size_t max_count);

/**
 * Check if register is allocatable
 */
bool preg_is_allocatable(const PRegFile* file, uint16_t id);

/**
 * Check if register is callee-saved
 */
bool preg_is_callee_saved(const PRegFile* file, uint16_t id);

// ============================================================================
// Live Interval API
// ============================================================================

/**
 * Initialize live intervals
 */
void live_intervals_init(LiveIntervals* intervals);

/**
 * Destroy live intervals
 */
void live_intervals_destroy(LiveIntervals* intervals);

/**
 * Add a live interval for virtual register
 */
LiveInterval* live_interval_add(LiveIntervals* intervals, uint16_t vreg);

/**
 * Get live interval for virtual register
 */
LiveInterval* live_interval_get(LiveIntervals* intervals, uint16_t vreg);

/**
 * Add a live segment to interval
 */
void live_interval_add_segment(LiveInterval* interval, uint32_t start, uint32_t end);

/**
 * Add a use position to interval
 */
void live_interval_add_use(LiveInterval* interval, uint32_t position);

/**
 * Check if two intervals interfere (overlap)
 */
bool live_interval_interferes(const LiveInterval* a, const LiveInterval* b);

/**
 * Check if interval covers a position
 */
bool live_interval_covers(const LiveInterval* interval, uint32_t position);

/**
 * Get next use position after given position
 */
uint32_t live_interval_next_use(const LiveInterval* interval, uint32_t after);

/**
 * Split live interval at position
 */
LiveInterval* live_interval_split(LiveIntervals* intervals,
                                  LiveInterval* interval, uint32_t position);

/**
 * Compute spill weight for interval
 */
uint32_t live_interval_compute_weight(const LiveInterval* interval);

// ============================================================================
// Interference Graph API
// ============================================================================

/**
 * Initialize interference graph
 */
void ig_init(InterferenceGraph* ig, size_t vreg_count);

/**
 * Destroy interference graph
 */
void ig_destroy(InterferenceGraph* ig);

/**
 * Add node for virtual register
 */
IGNode* ig_add_node(InterferenceGraph* ig, uint16_t vreg);

/**
 * Get node for virtual register
 */
IGNode* ig_get_node(InterferenceGraph* ig, uint16_t vreg);

/**
 * Add interference edge between two virtual registers
 */
void ig_add_edge(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2);

/**
 * Add move edge (for coalescing)
 */
void ig_add_move_edge(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2);

/**
 * Check if two virtual registers interfere
 */
bool ig_interferes(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2);

// ============================================================================
// Spill Slot API
// ============================================================================

/**
 * Initialize spill slots
 */
void spill_slots_init(SpillSlots* slots);

/**
 * Destroy spill slots
 */
void spill_slots_destroy(SpillSlots* slots);

/**
 * Allocate a spill slot
 */
int32_t spill_slot_alloc(SpillSlots* slots, uint8_t size, uint16_t vreg);

/**
 * Free a spill slot for reuse
 */
void spill_slot_free(SpillSlots* slots, int32_t slot_id);

/**
 * Get spill slot by ID
 */
SpillSlot* spill_slot_get(SpillSlots* slots, int32_t slot_id);

// ============================================================================
// Register Allocation API
// ============================================================================

/**
 * Create register allocator context
 */
RegAllocContext* regalloc_create(IRFunction* function, const PRegFile* pregs);

/**
 * Destroy register allocator context
 */
void regalloc_destroy(RegAllocContext* ctx);

/**
 * Set allocation options
 */
void regalloc_set_options(RegAllocContext* ctx, const RegAllocOptions* options);

/**
 * Run register allocation
 */
bool regalloc_run(RegAllocContext* ctx);

/**
 * Get allocation result
 */
const RegAllocResult* regalloc_get_result(const RegAllocContext* ctx);

/**
 * Get physical register for virtual register
 */
uint16_t regalloc_get_preg(const RegAllocContext* ctx, uint16_t vreg);

/**
 * Check if virtual register is spilled
 */
bool regalloc_is_spilled(const RegAllocContext* ctx, uint16_t vreg);

/**
 * Get spill slot for virtual register
 */
int32_t regalloc_get_spill_slot(const RegAllocContext* ctx, uint16_t vreg);

// ============================================================================
// Liveness Analysis API
// ============================================================================

/**
 * Compute live intervals for function
 */
bool regalloc_compute_liveness(RegAllocContext* ctx);

/**
 * Build interference graph from live intervals
 */
bool regalloc_build_interference_graph(RegAllocContext* ctx);

// ============================================================================
// Linear Scan Allocation API
// ============================================================================

/**
 * Run linear scan register allocation
 */
bool regalloc_linear_scan(RegAllocContext* ctx);

/**
 * Expire old intervals (linear scan helper)
 */
void regalloc_expire_old_intervals(RegAllocContext* ctx, uint32_t position);

/**
 * Spill at interval (linear scan helper)
 */
void regalloc_spill_at_interval(RegAllocContext* ctx, LiveInterval* interval);

// ============================================================================
// Graph Coloring Allocation API
// ============================================================================

/**
 * Run graph coloring register allocation
 */
bool regalloc_graph_coloring(RegAllocContext* ctx);

/**
 * Simplify interference graph
 */
void regalloc_simplify(RegAllocContext* ctx);

/**
 * Coalesce move-related nodes
 */
bool regalloc_coalesce(RegAllocContext* ctx);

/**
 * Freeze nodes that can't be coalesced
 */
void regalloc_freeze(RegAllocContext* ctx);

/**
 * Select potential spill
 */
void regalloc_select_spill(RegAllocContext* ctx);

/**
 * Assign colors to nodes
 */
bool regalloc_assign_colors(RegAllocContext* ctx);

// ============================================================================
// Target Machine API
// ============================================================================

/**
 * Create target machine description
 */
TargetMachine* target_machine_create(TargetArch arch);

/**
 * Destroy target machine description
 */
void target_machine_destroy(TargetMachine* tm);

/**
 * Get target machine name
 */
const char* target_machine_name(const TargetMachine* tm);

/**
 * Create generic target (for testing)
 */
TargetMachine* target_machine_create_generic(size_t gpr_count, size_t fpr_count);

// ============================================================================
// Predefined Target Machines
// ============================================================================

/**
 * Create x86-64 target
 */
TargetMachine* target_machine_x86_64(void);

/**
 * Create ARM64 target
 */
TargetMachine* target_machine_arm64(void);

/**
 * Create RISC-V 64 target
 */
TargetMachine* target_machine_riscv64(void);

/**
 * Create VJ register VM target
 */
TargetMachine* target_machine_vj_reg_vm(void);

// ============================================================================
// Debugging and Visualization
// ============================================================================

/**
 * Print virtual register file
 */
void vreg_file_print(const VRegFile* file);

/**
 * Print live intervals
 */
void live_intervals_print(const LiveIntervals* intervals);

/**
 * Print interference graph in DOT format
 */
void ig_print_dot(const InterferenceGraph* ig, const VRegFile* vregs);

/**
 * Print allocation result
 */
void regalloc_print_result(const RegAllocContext* ctx);

/**
 * Print allocation statistics
 */
void regalloc_print_stats(const RegAllocStats* stats);

#endif // VJ_REGALLOC_H
