# VJ Language IR Specification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Version**: 1.0  
**Last Updated**: January 16, 2026  
**Status**: Draft

## Table of Contents

1. [Overview](#overview)
2. [Design Principles](#design-principles)
3. [IR Structure](#ir-structure)
4. [Type System](#type-system)
5. [Value System](#value-system)
6. [Instruction Set](#instruction-set)
7. [Control Flow](#control-flow)
8. [SSA Form](#ssa-form)
9. [Calling Conventions](#calling-conventions)
10. [Memory Model](#memory-model)
11. [Examples](#examples)

## Overview

The VJ Language Intermediate Representation (IR) is a low-level, platform-independent representation used as the internal format for compilation, optimization, and code generation. The IR uses **three-address code** in **Static Single Assignment (SSA) form**.

### Key Characteristics

- **Three-Address Code**: Instructions have at most three operands (result, operand1, operand2)
- **SSA Form**: Each variable is assigned exactly once, with phi nodes at control flow merge points
- **Typed**: All values and operations have explicit types
- **Platform-Independent**: Abstract machine model, no platform-specific details
- **Explicit Control Flow**: Basic blocks with explicit terminators and edges

### Design Goals

1. **Simplicity**: Easy to generate from AST and transform into target code
2. **Analyzability**: Support for control flow and data flow analysis
3. **Optimizability**: Enable powerful optimization passes
4. **Portability**: Support multiple backend targets (bytecode, native, WASM)

## Design Principles

### 1. Explicit is Better Than Implicit

All operations are explicit:
- Memory loads/stores are explicit
- Type conversions are explicit
- Control flow is explicit with terminators
- Function calls are explicit with calling conventions

### 2. Static Single Assignment

Every value has a single static definition point:
```
// SSA form
%1 = add i32 %a, %b
%2 = mul i32 %1, %c

// Not SSA (same variable assigned twice)
%x = add i32 %a, %b  // ❌ Invalid in SSA
%x = mul i32 %x, %c  // ❌ Invalid in SSA
```

### 3. Typed Operations

Every instruction and value has an explicit type:
```
%1 = add i32 %a, %b      // i32 addition
%2 = add f64 %x, %y      // f64 addition (different instruction)
```

### 4. Basic Block Structure

Code is organized into basic blocks:
- Single entry point (first instruction)
- Single exit point (terminator instruction)
- No branches except at the end
- Labels for block identification

## IR Structure

### Module

The top-level container for IR code:

```
Module
├── Functions
│   ├── Function 1
│   ├── Function 2
│   └── ...
├── Global Variables
├── String Constants
└── Type Definitions
```

**Fields**:
- `name`: Module identifier
- `functions`: List of function definitions
- `globals`: Global variable declarations
- `strings`: String constant pool
- `types`: Custom type definitions

### Function

A callable unit of code:

```
Function "add"
├── Parameters: %a (i32), %b (i32)
├── Return Type: i32
└── Basic Blocks
    ├── entry:
    │   └── Instructions...
    └── exit:
        └── ret %result
```

**Fields**:
- `name`: Function identifier
- `type`: Function type (parameters + return type)
- `params`: Formal parameters
- `blocks`: List of basic blocks
- `entry_block`: First block (entry point)

### Basic Block

A sequence of non-branching instructions:

```
bb1:
    %1 = load i32* %ptr
    %2 = add i32 %1, 42
    %3 = cmp_lt i32 %2, 100
    branch %3, bb2, bb3
```

**Fields**:
- `id`: Unique block identifier
- `name`: Optional label
- `instructions`: Ordered list of instructions
- `predecessors`: Blocks that can jump here
- `successors`: Blocks this can jump to

### Instruction

A single operation:

**Format**: `[%result =] opcode [type] operands...`

**Fields**:
- `opcode`: Operation to perform
- `type`: Result type
- `result`: Destination value (can be NULL for void)
- `operands`: Source values (0-4 operands)

## Type System

### Primitive Types

| Type | Description | Size | Alignment |
|------|-------------|------|-----------|
| `void` | No value | 0 | - |
| `i1` | Boolean / 1-bit integer | 1 bit | 1 byte |
| `i8` | 8-bit signed integer | 1 byte | 1 byte |
| `i16` | 16-bit signed integer | 2 bytes | 2 bytes |
| `i32` | 32-bit signed integer | 4 bytes | 4 bytes |
| `i64` | 64-bit signed integer | 8 bytes | 8 bytes |
| `f32` | 32-bit IEEE float | 4 bytes | 4 bytes |
| `f64` | 64-bit IEEE double | 8 bytes | 8 bytes |

### Composite Types

#### Pointer Type

```
ptr<T>     // Pointer to type T
```

Examples:
```
ptr<i32>        // Pointer to i32
ptr<ptr<f64>>   // Pointer to pointer to f64
```

#### Array Type

```
[N x T]    // Array of N elements of type T
```

Examples:
```
[10 x i32]      // Array of 10 integers
[5 x f64]       // Array of 5 doubles
```

#### Struct Type

```
{ T1, T2, ..., TN }    // Structure with N fields
```

Examples:
```
{ i32, i32 }           // Pair of integers
{ ptr<i8>, i64 }       // Pointer and size (string-like)
```

#### Function Type

```
T (T1, T2, ..., TN)    // Function returning T, taking N parameters
```

Examples:
```
i32 (i32, i32)         // int foo(int, int)
void ()                // void bar()
ptr<i8> (i32)          // char* baz(int)
```

## Value System

### Value Categories

1. **Register** (SSA value)
   - Result of an instruction
   - Has single definition point
   - Notation: `%name` or `%id`

2. **Constant**
   - Immediate values
   - Notation: `42`, `3.14`, `"hello"`

3. **Global**
   - Module-level variables
   - Notation: `@name`

4. **Function**
   - Function references
   - Notation: `@function_name`

5. **Basic Block**
   - Block labels
   - Notation: `label` or `bbN`

### Value Naming

```
%temp1 = add i32 %a, %b      // Named register
%5 = mul i32 %temp1, %c      // Numbered register
@global_var                   // Global variable
@strlen                       // Function name
bb1                          // Basic block label
```

## Instruction Set

### Arithmetic Instructions

#### Integer Arithmetic

```
%result = add i32 %a, %b        // Addition
%result = sub i32 %a, %b        // Subtraction
%result = mul i32 %a, %b        // Multiplication
%result = div i32 %a, %b        // Division (signed)
%result = mod i32 %a, %b        // Modulo (signed)
%result = neg i32 %a            // Negation
```

#### Floating-Point Arithmetic

```
%result = add f64 %x, %y        // FP addition
%result = sub f64 %x, %y        // FP subtraction
%result = mul f64 %x, %y        // FP multiplication
%result = div f64 %x, %y        // FP division
%result = neg f64 %x            // FP negation
```

### Bitwise Instructions

```
%result = and i32 %a, %b        // Bitwise AND
%result = or i32 %a, %b         // Bitwise OR
%result = xor i32 %a, %b        // Bitwise XOR
%result = not i32 %a            // Bitwise NOT
%result = shl i32 %a, %b        // Shift left
%result = shr i32 %a, %b        // Logical shift right
%result = sar i32 %a, %b        // Arithmetic shift right
```

### Comparison Instructions

```
%result = eq i32 %a, %b         // Equal
%result = ne i32 %a, %b         // Not equal
%result = lt i32 %a, %b         // Less than
%result = le i32 %a, %b         // Less or equal
%result = gt i32 %a, %b         // Greater than
%result = ge i32 %a, %b         // Greater or equal
```

Result is `i1` (boolean).

### Logical Instructions

```
%result = land i1 %a, %b        // Logical AND (short-circuit)
%result = lor i1 %a, %b         // Logical OR (short-circuit)
%result = lnot i1 %a            // Logical NOT
```

### Memory Instructions

```
%value = load ptr<i32> %ptr              // Load from memory
store ptr<i32> %ptr, i32 %value          // Store to memory
%ptr = alloca i32                        // Allocate on stack
%ptr = gep ptr<T> %base, i64 %offset     // Get element pointer
```

**GEP (Get Element Pointer)**:
- Computes address without accessing memory
- Used for array/struct indexing

### Control Flow Instructions

#### Jump (Unconditional)

```
jump label                      // Jump to label
```

#### Branch (Conditional)

```
branch i1 %cond, label1, label2   // If %cond goto label1 else label2
```

#### Function Call

```
%result = call T @func(T1 %arg1, T2 %arg2, ...)
```

#### Return

```
ret T %value                    // Return value
ret void                        // Return (no value)
```

### Type Conversion Instructions

```
%result = cast T1 %value to T2      // Generic cast
%result = trunc i64 %value to i32   // Truncate integer
%result = zext i32 %value to i64    // Zero extend
%result = sext i32 %value to i64    // Sign extend
%result = itof i32 %value to f64    // Int to float
%result = ftoi f64 %value to i32    // Float to int
```

### SSA-Specific Instructions

#### Phi Node

```
%result = phi T [%value1, bb1], [%value2, bb2], ...
```

Selects value based on predecessor block:
- If control came from `bb1`, use `%value1`
- If control came from `bb2`, use `%value2`

### Array Operations

```
%arr = array.new T, i64 %size           // Create array
%elem = array.get [N x T] %arr, i64 %idx   // Get element
array.set [N x T] %arr, i64 %idx, T %val   // Set element
%len = array.len [N x T] %arr            // Get length
```

### String Operations

```
%str = string.new ptr<i8> %data, i64 %len
%str = string.concat string %s1, string %s2
%ch = string.get string %str, i64 %idx
%len = string.len string %str
```

### Struct Operations

```
%obj = struct.new {T1, T2, ...}
%val = struct.get {T1, T2, ...} %obj, i32 %field_idx
struct.set {T1, T2, ...} %obj, i32 %field_idx, T %value
```

### Special Instructions

```
nop                             // No operation
%result = copy T %value         // Copy value
%result = undef T               // Undefined value
%result = null ptr<T>           // Null pointer
```

## Control Flow

### Basic Block Structure

Every basic block must:
1. Have a unique label
2. Contain zero or more non-branching instructions
3. End with exactly one terminator instruction

### Terminators

Valid terminator instructions:
- `jump label`
- `branch cond, label1, label2`
- `ret [value]`
- `ret_void`

### Control Flow Graph (CFG)

Basic blocks form a directed graph:
- **Nodes**: Basic blocks
- **Edges**: Control flow between blocks
- **Entry**: First block of function
- **Exit**: Blocks with `ret` instructions

### Example

```
function i32 @factorial(i32 %n) {
entry:
    %cond = le i32 %n, 1
    branch %cond, base_case, recursive

base_case:
    ret i32 1

recursive:
    %n_minus_1 = sub i32 %n, 1
    %rec_result = call i32 @factorial(i32 %n_minus_1)
    %result = mul i32 %n, %rec_result
    ret i32 %result
}
```

## SSA Form

### SSA Properties

1. **Single Assignment**: Each variable defined exactly once
2. **Phi Nodes**: Merge values at control flow joins
3. **Domination**: Definition dominates all uses

### Phi Node Placement

Phi nodes are placed at **dominance frontiers**:

```
entry:
    %x = alloca i32
    %cond = ...
    branch %cond, then_bb, else_bb

then_bb:
    %a = 10
    jump merge

else_bb:
    %b = 20
    jump merge

merge:
    %value = phi i32 [%a, then_bb], [%b, else_bb]
    ret i32 %value
```

### SSA Construction Algorithm

1. Insert phi nodes at dominance frontiers
2. Rename variables to unique names
3. Update phi node operands

## Calling Conventions

IR function calls are target-independent. Target ABI lowering, register
assignment, frame layout, and FFI marshaling are owned by the native backend
and its LLVM/LLD integration. VJ does not publish a separate generic
calling-convention C ABI because the former descriptor layer was not connected
to code generation.

## Memory Model

### Address Spaces

1. **Stack**: Function-local allocation (alloca)
2. **Heap**: Dynamic allocation (malloc/gc)
3. **Global**: Module-level data
4. **Constant**: Read-only data

### Memory Operations

```
// Stack allocation (automatic cleanup)
%ptr = alloca i32

// Load/Store
%value = load ptr<i32> %ptr
store ptr<i32> %ptr, i32 %value

// Pointer arithmetic
%elem_ptr = gep ptr<i32> %array_ptr, i64 %index
```

### Memory Safety

- No automatic bounds checking in IR (added by frontend)
- Pointer arithmetic is explicit
- Type system helps prevent type confusion

## Examples

### Example 1: Simple Arithmetic

Source:
```vj
func add(a: i32, b: i32) -> i32 {
    return a + b
}
```

IR:
```
function i32 @add(i32 %a, i32 %b) {
entry:
    %result = add i32 %a, %b
    ret i32 %result
}
```

### Example 2: Conditional

Source:
```vj
func max(a: i32, b: i32) -> i32 {
    if (a > b) {
        return a
    } else {
        return b
    }
}
```

IR:
```
function i32 @max(i32 %a, i32 %b) {
entry:
    %cond = gt i32 %a, %b
    branch %cond, then_bb, else_bb

then_bb:
    ret i32 %a

else_bb:
    ret i32 %b
}
```

### Example 3: Loop with SSA

Source:
```vj
func sum_to_n(n: i32) -> i32 {
    var sum = 0
    var i = 0
    while (i <= n) {
        sum = sum + i
        i = i + 1
    }
    return sum
}
```

IR:
```
function i32 @sum_to_n(i32 %n) {
entry:
    jump loop_head

loop_head:
    %sum = phi i32 [0, entry], [%sum_next, loop_body]
    %i = phi i32 [0, entry], [%i_next, loop_body]
    %cond = le i32 %i, %n
    branch %cond, loop_body, loop_exit

loop_body:
    %sum_next = add i32 %sum, %i
    %i_next = add i32 %i, 1
    jump loop_head

loop_exit:
    ret i32 %sum
}
```

### Example 4: Array Access

Source:
```vj
func get_element(arr: [10 x i32], idx: i32) -> i32 {
    return arr[idx]
}
```

IR:
```
function i32 @get_element([10 x i32] %arr, i32 %idx) {
entry:
    %idx64 = sext i32 %idx to i64
    %elem = array.get [10 x i32] %arr, i64 %idx64
    ret i32 %elem
}
```

### Example 5: Struct Access

Source:
```vj
struct Point { x: i32, y: i32 }

func get_x(p: Point) -> i32 {
    return p.x
}
```

IR:
```
function i32 @get_x({i32, i32} %p) {
entry:
    %x = struct.get {i32, i32} %p, i32 0
    ret i32 %x
}
```

## IR Verification

### Verification Rules

1. **Well-Formedness**
   - Every value has a type
   - Every basic block ends with terminator
   - Phi nodes only at block start

2. **Type Consistency**
   - Operand types match instruction requirements
   - Phi node values have same type
   - Function calls match signatures

3. **SSA Property**
   - Each register defined once
   - All uses dominated by definition
   - Phi nodes at merge points

4. **Control Flow**
   - All blocks reachable from entry
   - No unreachable code after terminator
   - Predecessor/successor consistency

### Verification Process

```c
bool ir_verify_module(IRModule* module) {
    for each function in module {
        verify_function_structure(function);
        verify_ssa_property(function);
        verify_type_consistency(function);
        verify_control_flow(function);
    }
}
```

## IR Optimization

### Optimization Opportunities

The IR design enables:

1. **Local Optimizations**
   - Constant folding
   - Algebraic simplifications
   - Dead code elimination

2. **Global Optimizations**
   - Common subexpression elimination
   - Copy propagation
   - Loop invariant code motion

3. **SSA-Based Optimizations**
   - Sparse conditional constant propagation
   - Global value numbering
   - Dead code elimination

4. **Control Flow Optimizations**
   - Branch simplification
   - Block merging
   - Unreachable code elimination

## Implementation Notes

### Memory Management

- Arena allocation for IR nodes during compilation
- Efficient bulk deallocation
- Minimal fragmentation

### Performance Considerations

- Instruction lists use doubly-linked lists for easy insertion/deletion
- CFG edges stored as arrays for fast iteration
- Type checking uses caching for expensive operations

### Extensibility

- New instructions can be added without breaking existing code
- Calling conventions are pluggable
- Backend targets are independent modules

## Future Extensions

1. **SIMD Instructions**: Vector operations
2. **Exception Handling**: Try/catch/finally
3. **Coroutines**: Async/await support
4. **Debug Information**: Source location mapping
5. **Metadata**: Attributes and annotations

## References

- **LLVM IR**: https://llvm.org/docs/LangRef.html
- **SSA Book**: "SSA-based Compiler Design" by Rastello & Bouchez
- **Dragon Book**: "Compilers: Principles, Techniques, and Tools"
- **Engineering a Compiler**: Cooper & Torczon

## Revision History

| Version | Date | Changes |
|---------|------|---------|
| 1.0 | 2026-01-16 | Initial specification |
