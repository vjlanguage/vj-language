# VJ Language IR Examples

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This directory contains example IR code demonstrating various features of the VJ Language Intermediate Representation.

## Files

### 01_simple_arithmetic.vj.ir
Basic arithmetic operations:
- Addition, multiplication
- Negation
- Simple function calls

### 02_conditionals.vj.ir
Conditional branching:
- If-else statements
- Comparison operations
- Multiple branches

### 03_loops_ssa.vj.ir
Loops with SSA form:
- While loops with phi nodes
- Loop counters
- Accumulation patterns

### 04_recursion.vj.ir
Recursive functions:
- Factorial (recursive)
- Fibonacci
- Greatest common divisor (GCD)

### 05_arrays.vj.ir
Array operations:
- Array iteration
- Element access
- Array searching

### 06_structs.vj.ir
Structure operations:
- Field access
- Struct computations
- Boolean logic with structs

### 07_type_conversions.vj.ir
Type conversion instructions:
- Integer to float
- Float to integer
- Sign/zero extension
- Truncation

### 08_bitwise_ops.vj.ir
Bitwise operations:
- Bit manipulation
- Bit testing
- Shift operations
- Bit rotation

## IR Syntax Reference

### Function Declaration
```
function return_type @name(param_type %param, ...) {
    ...
}
```

### Instructions
```
%result = opcode type operand1, operand2
```

### Control Flow
```
branch condition, true_label, false_label
jump label
ret [value]
```

### SSA Phi Nodes
```
%value = phi type [value1, block1], [value2, block2], ...
```

## How to Use

1. **Learning**: Study these examples to understand IR structure
2. **Testing**: Use as test cases for IR implementation
3. **Reference**: Refer to when implementing IR generation from AST
4. **Validation**: Verify IR printer/parser correctness

## See Also

- [IR Specification](../../docs/design/ir-specification.md) - Complete IR documentation
- [Architecture](../../docs/design/architecture.md) - Overall compiler architecture
