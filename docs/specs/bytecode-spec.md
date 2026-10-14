# VJ Language Bytecode Specification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

Version 1.0.0

## Overview

VJ Bytecode is a compact, stack-based instruction set designed for efficient interpretation. The bytecode is platform-independent and includes support for debugging, serialization, and verification.

## Design Goals

1. **Compact Representation**: Minimize bytecode size for efficient loading
2. **Stack-Based Execution**: Simple stack machine for easy interpretation
3. **Type Safety**: Runtime type checking for value operations
4. **Debugging Support**: Line numbers and local variable information
5. **Platform Independence**: Binary format works across all platforms

## File Format

VJ bytecode files use the `.vjbc` extension and follow this structure:

```
+------------------+
| Header           | 16 bytes
+------------------+
| Constant Pool    | variable
+------------------+
| Function Table   | variable
+------------------+
| Code Section     | variable
+------------------+
| Debug Info       | optional
+------------------+
```

### Magic Number

All VJ bytecode files begin with the magic number `0x56424A43` (ASCII: "VJBC").

### Header (16 bytes)

| Offset | Size | Field         | Description                    |
|--------|------|---------------|--------------------------------|
| 0      | 4    | magic         | Magic number (0x56424A43)      |
| 4      | 1    | version_major | Major version number           |
| 5      | 1    | version_minor | Minor version number           |
| 6      | 1    | version_patch | Patch version number           |
| 7      | 1    | flags         | File flags                     |
| 8      | 4    | checksum      | CRC32 of content after header  |
| 12     | 4    | file_size     | Total file size in bytes       |

### Flags

| Bit | Name          | Description                    |
|-----|---------------|--------------------------------|
| 0   | DEBUG_INFO    | Contains debug information     |
| 1   | OPTIMIZED     | Optimized bytecode             |
| 2-7 | Reserved      | Reserved for future use        |

## Constant Pool

The constant pool stores literals and string data used by the bytecode.

### Constant Pool Header

| Size | Field        | Description                    |
|------|--------------|--------------------------------|
| 4    | count        | Number of constant entries     |
| 4    | string_size  | Total size of string table     |

### Constant Entry

Each constant entry has a type tag followed by type-specific data:

| Type Tag | Type    | Data Size | Description                  |
|----------|---------|-----------|------------------------------|
| 0        | NULL    | 0         | Null value                   |
| 1        | BOOL    | 1         | Boolean (0 or 1)             |
| 2        | I8      | 1         | 8-bit signed integer         |
| 3        | I16     | 2         | 16-bit signed integer        |
| 4        | I32     | 4         | 32-bit signed integer        |
| 5        | I64     | 8         | 64-bit signed integer        |
| 6        | F32     | 4         | 32-bit IEEE 754 float        |
| 7        | F64     | 8         | 64-bit IEEE 754 double       |
| 8        | STRING  | 8         | String (offset32, length32)  |
| 9        | ARRAY   | varies    | Array type descriptor        |
| 10       | OBJECT  | varies    | Object type descriptor       |
| 11       | FUNCTION| 4         | Function reference           |
| 12       | CLOSURE | varies    | Closure reference            |

### String Table

Immediately after the constant entries, the string table contains null-terminated string data. String constants reference offsets within this table.

## Function Table

### Function Table Header

| Size | Field | Description                    |
|------|-------|--------------------------------|
| 4    | count | Number of function definitions |

### Function Definition (20 bytes)

| Offset | Size | Field       | Description                    |
|--------|------|-------------|--------------------------------|
| 0      | 4    | name_idx    | Constant pool index for name   |
| 4      | 4    | code_offset | Offset in code section         |
| 8      | 4    | code_size   | Size of function code          |
| 12     | 2    | max_stack   | Maximum stack depth            |
| 14     | 2    | max_locals  | Maximum local variables        |
| 16     | 1    | param_count | Number of parameters           |
| 17     | 1    | flags       | Function flags                 |
| 18     | 2    | reserved    | Reserved for alignment         |

### Function Flags

| Bit | Name     | Description                    |
|-----|----------|--------------------------------|
| 0   | NATIVE   | Native function (no bytecode)  |
| 1   | VARARGS  | Variadic function              |
| 2   | EXPORTED | Exported symbol                |
| 3   | CLOSURE  | Can capture variables          |

## Code Section

### Code Section Header

| Size | Field     | Description                    |
|------|-----------|--------------------------------|
| 4    | code_size | Total code size in bytes       |

### Bytecode Instructions

All instructions begin with a single-byte opcode, optionally followed by immediate operands. All multi-byte values are stored in little-endian format.

## Instruction Set

### Stack Operations (0x00-0x0F)

| Opcode | Mnemonic | Operands | Stack Effect | Description          |
|--------|----------|----------|--------------|----------------------|
| 0x00   | NOP      | -        | [] → []      | No operation         |
| 0x01   | POP      | -        | [a] → []     | Discard top of stack |
| 0x02   | DUP      | -        | [a] → [a, a] | Duplicate top        |
| 0x03   | DUP2     | -        | [a,b] → [a,b,a,b] | Duplicate top two |
| 0x04   | SWAP     | -        | [a,b] → [b,a] | Swap top two       |
| 0x05   | ROT      | -        | [a,b,c] → [b,c,a] | Rotate top three |

### Load Constants (0x10-0x1F)

| Opcode | Mnemonic    | Operands | Stack Effect    | Description          |
|--------|-------------|----------|-----------------|----------------------|
| 0x10   | CONST_NULL  | -        | [] → [null]     | Push null            |
| 0x11   | CONST_TRUE  | -        | [] → [true]     | Push true            |
| 0x12   | CONST_FALSE | -        | [] → [false]    | Push false           |
| 0x13   | CONST_I8    | imm8     | [] → [int]      | Push 8-bit integer   |
| 0x14   | CONST_I16   | imm16    | [] → [int]      | Push 16-bit integer  |
| 0x15   | CONST_I32   | imm32    | [] → [int]      | Push 32-bit integer  |
| 0x16   | CONST_I64   | imm64    | [] → [int]      | Push 64-bit integer  |
| 0x17   | CONST_F32   | imm32    | [] → [float]    | Push 32-bit float    |
| 0x18   | CONST_F64   | imm64    | [] → [double]   | Push 64-bit float    |
| 0x19   | CONST       | idx16    | [] → [value]    | Load from const pool |
| 0x1A   | CONST_W     | idx32    | [] → [value]    | Load (wide index)    |

### Local Variable Operations (0x20-0x2F)

| Opcode | Mnemonic       | Operands | Stack Effect    | Description          |
|--------|----------------|----------|-----------------|----------------------|
| 0x20   | LOAD_LOCAL     | idx8     | [] → [value]    | Load local variable  |
| 0x21   | LOAD_LOCAL_W   | idx16    | [] → [value]    | Load local (wide)    |
| 0x22   | STORE_LOCAL    | idx8     | [value] → []    | Store local variable |
| 0x23   | STORE_LOCAL_W  | idx16    | [value] → []    | Store local (wide)   |
| 0x24   | LOAD_LOCAL_0   | -        | [] → [local0]   | Fast load local 0    |
| 0x25   | LOAD_LOCAL_1   | -        | [] → [local1]   | Fast load local 1    |
| 0x26   | LOAD_LOCAL_2   | -        | [] → [local2]   | Fast load local 2    |
| 0x27   | LOAD_LOCAL_3   | -        | [] → [local3]   | Fast load local 3    |
| 0x28   | STORE_LOCAL_0  | -        | [value] → []    | Fast store local 0   |
| 0x29   | STORE_LOCAL_1  | -        | [value] → []    | Fast store local 1   |
| 0x2A   | STORE_LOCAL_2  | -        | [value] → []    | Fast store local 2   |
| 0x2B   | STORE_LOCAL_3  | -        | [value] → []    | Fast store local 3   |

### Global Variable Operations (0x30-0x3F)

| Opcode | Mnemonic        | Operands | Stack Effect    | Description           |
|--------|-----------------|----------|-----------------|----------------------|
| 0x30   | LOAD_GLOBAL     | idx16    | [] → [value]    | Load global variable  |
| 0x31   | STORE_GLOBAL    | idx16    | [value] → []    | Store global variable |
| 0x32   | LOAD_GLOBAL_W   | idx32    | [] → [value]    | Load global (wide)    |
| 0x33   | STORE_GLOBAL_W  | idx32    | [value] → []    | Store global (wide)   |

### Integer Arithmetic (0x40-0x4F)

| Opcode | Mnemonic | Operands | Stack Effect      | Description          |
|--------|----------|----------|-------------------|----------------------|
| 0x40   | I_ADD    | -        | [a,b] → [a+b]     | Integer addition     |
| 0x41   | I_SUB    | -        | [a,b] → [a-b]     | Integer subtraction  |
| 0x42   | I_MUL    | -        | [a,b] → [a*b]     | Integer multiply     |
| 0x43   | I_DIV    | -        | [a,b] → [a/b]     | Integer division     |
| 0x44   | I_MOD    | -        | [a,b] → [a%b]     | Integer modulo       |
| 0x45   | I_NEG    | -        | [a] → [-a]        | Integer negate       |
| 0x46   | I_INC    | -        | [a] → [a+1]       | Integer increment    |
| 0x47   | I_DEC    | -        | [a] → [a-1]       | Integer decrement    |

### Float Arithmetic (0x50-0x5F)

| Opcode | Mnemonic | Operands | Stack Effect      | Description          |
|--------|----------|----------|-------------------|----------------------|
| 0x50   | F_ADD    | -        | [a,b] → [a+b]     | Float addition       |
| 0x51   | F_SUB    | -        | [a,b] → [a-b]     | Float subtraction    |
| 0x52   | F_MUL    | -        | [a,b] → [a*b]     | Float multiply       |
| 0x53   | F_DIV    | -        | [a,b] → [a/b]     | Float division       |
| 0x54   | F_NEG    | -        | [a] → [-a]        | Float negate         |

### Bitwise Operations (0x60-0x6F)

| Opcode | Mnemonic | Operands | Stack Effect      | Description          |
|--------|----------|----------|-------------------|----------------------|
| 0x60   | BIT_AND  | -        | [a,b] → [a&b]     | Bitwise AND          |
| 0x61   | BIT_OR   | -        | [a,b] → [a\|b]    | Bitwise OR           |
| 0x62   | BIT_XOR  | -        | [a,b] → [a^b]     | Bitwise XOR          |
| 0x63   | BIT_NOT  | -        | [a] → [~a]        | Bitwise NOT          |
| 0x64   | SHL      | -        | [a,b] → [a<<b]    | Shift left           |
| 0x65   | SHR      | -        | [a,b] → [a>>b]    | Logical shift right  |
| 0x66   | SAR      | -        | [a,b] → [a>>b]    | Arithmetic shift right|

### Comparison Operations (0x70-0x7F)

| Opcode | Mnemonic  | Operands | Stack Effect      | Description          |
|--------|-----------|----------|-------------------|----------------------|
| 0x70   | CMP_EQ    | -        | [a,b] → [a==b]    | Equal                |
| 0x71   | CMP_NE    | -        | [a,b] → [a!=b]    | Not equal            |
| 0x72   | CMP_LT    | -        | [a,b] → [a<b]     | Less than            |
| 0x73   | CMP_LE    | -        | [a,b] → [a<=b]    | Less or equal        |
| 0x74   | CMP_GT    | -        | [a,b] → [a>b]     | Greater than         |
| 0x75   | CMP_GE    | -        | [a,b] → [a>=b]    | Greater or equal     |
| 0x76   | CMP_EQ_F  | -        | [a,b] → [a==b]    | Float equal          |
| 0x77   | CMP_LT_F  | -        | [a,b] → [a<b]     | Float less than      |

### Logical Operations (0x80-0x8F)

| Opcode | Mnemonic | Operands | Stack Effect      | Description          |
|--------|----------|----------|-------------------|----------------------|
| 0x80   | LOG_AND  | -        | [a,b] → [a&&b]    | Logical AND          |
| 0x81   | LOG_OR   | -        | [a,b] → [a\|\|b]  | Logical OR           |
| 0x82   | LOG_NOT  | -        | [a] → [!a]        | Logical NOT          |

### Control Flow (0x90-0x9F)

| Opcode | Mnemonic          | Operands | Stack Effect   | Description              |
|--------|-------------------|----------|----------------|--------------------------|
| 0x90   | JUMP              | off16    | [] → []        | Unconditional jump       |
| 0x91   | JUMP_W            | off32    | [] → []        | Jump (wide offset)       |
| 0x92   | JUMP_IF_TRUE      | off16    | [cond] → []    | Jump if true             |
| 0x93   | JUMP_IF_FALSE     | off16    | [cond] → []    | Jump if false            |
| 0x94   | JUMP_IF_NULL      | off16    | [ref] → []     | Jump if null             |
| 0x95   | JUMP_IF_NOT_NULL  | off16    | [ref] → []     | Jump if not null         |

Jump offsets are relative to the end of the jump instruction and are signed.

### Function Calls (0xA0-0xAF)

| Opcode | Mnemonic    | Operands      | Stack Effect           | Description          |
|--------|-------------|---------------|------------------------|----------------------|
| 0xA0   | CALL        | func16, argc8 | [args...] → [result]   | Function call        |
| 0xA1   | CALL_W      | func32, argc8 | [args...] → [result]   | Call (wide index)    |
| 0xA2   | CALL_NATIVE | nat16, argc8  | [args...] → [result]   | Native function call |
| 0xA3   | TAIL_CALL   | func16, argc8 | [args...] → [result]   | Tail call            |
| 0xA4   | RETURN      | -             | [value] → []           | Return with value    |
| 0xA5   | RETURN_VOID | -             | [] → []                | Return void          |

### Type Conversions (0xB0-0xBF)

| Opcode | Mnemonic    | Operands | Stack Effect      | Description          |
|--------|-------------|----------|-------------------|----------------------|
| 0xB0   | I32_TO_I64  | -        | [i32] → [i64]     | Widen to 64-bit      |
| 0xB1   | I64_TO_I32  | -        | [i64] → [i32]     | Truncate to 32-bit   |
| 0xB2   | I32_TO_F64  | -        | [i32] → [f64]     | Int to float         |
| 0xB3   | I64_TO_F64  | -        | [i64] → [f64]     | Int to float         |
| 0xB4   | F64_TO_I32  | -        | [f64] → [i32]     | Float to int         |
| 0xB5   | F64_TO_I64  | -        | [f64] → [i64]     | Float to int         |
| 0xB6   | F32_TO_F64  | -        | [f32] → [f64]     | Float precision      |
| 0xB7   | F64_TO_F32  | -        | [f64] → [f32]     | Float precision      |

### Array Operations (0xC0-0xCF)

| Opcode | Mnemonic | Operands | Stack Effect            | Description          |
|--------|----------|----------|-------------------------|----------------------|
| 0xC0   | A_NEW    | type16   | [size] → [array]        | Create new array     |
| 0xC1   | A_GET    | -        | [arr, idx] → [value]    | Get array element    |
| 0xC2   | A_SET    | -        | [arr, idx, val] → []    | Set array element    |
| 0xC3   | A_LEN    | -        | [arr] → [length]        | Get array length     |
| 0xC4   | A_SLICE  | -        | [arr, s, e] → [slice]   | Create slice         |

### String Operations (0xD0-0xDF)

| Opcode | Mnemonic  | Operands | Stack Effect            | Description          |
|--------|-----------|----------|-------------------------|----------------------|
| 0xD0   | S_NEW     | str16    | [] → [string]           | Create string        |
| 0xD1   | S_CONCAT  | -        | [s1, s2] → [s1+s2]      | Concatenate          |
| 0xD2   | S_GET     | -        | [str, idx] → [char]     | Get character        |
| 0xD3   | S_LEN     | -        | [str] → [length]        | Get string length    |
| 0xD4   | S_SUBSTR  | -        | [str, s, e] → [substr]  | Get substring        |
| 0xD5   | S_EQ      | -        | [s1, s2] → [bool]       | String equality      |

### Object/Struct Operations (0xE0-0xEF)

| Opcode | Mnemonic     | Operands | Stack Effect          | Description          |
|--------|--------------|----------|-----------------------|----------------------|
| 0xE0   | O_NEW        | type16   | [] → [object]         | Create object        |
| 0xE1   | O_GET        | field16  | [obj] → [value]       | Get field            |
| 0xE2   | O_SET        | field16  | [obj, val] → []       | Set field            |
| 0xE3   | O_INSTANCEOF | type16   | [obj] → [bool]        | Type check           |

### Closure Operations (0xF0-0xF7)

| Opcode | Mnemonic     | Operands      | Stack Effect            | Description          |
|--------|--------------|---------------|-------------------------|----------------------|
| 0xF0   | CLOSURE_NEW  | func16, cap8  | [caps...] → [closure]   | Create closure       |
| 0xF1   | CLOSURE_CALL | argc8         | [cls, args...] → [res]  | Call closure         |
| 0xF2   | LOAD_CAPTURE | idx8          | [] → [value]            | Load captured var    |
| 0xF3   | STORE_CAPTURE| idx8          | [value] → []            | Store captured var   |

### Debug/Special (0xF8-0xFF)

| Opcode | Mnemonic    | Operands | Stack Effect   | Description              |
|--------|-------------|----------|----------------|--------------------------|
| 0xF8   | BREAKPOINT  | -        | [] → []        | Debugger breakpoint      |
| 0xF9   | DEBUG_LINE  | line16   | [] → []        | Set source line          |
| 0xFA   | ASSERT      | -        | [cond] → []    | Assertion check          |
| 0xFB   | PRINT       | -        | [value] → []   | Debug print              |
| 0xFC   | HALT        | -        | [] → []        | Stop execution           |
| 0xFD   | RESERVED    | -        | -              | Reserved                 |
| 0xFE   | EXTENDED    | sub8     | varies         | Extended opcode          |
| 0xFF   | INVALID     | -        | -              | Invalid (trap)           |

## Debug Information

Debug information is optional and follows the code section.

### Debug Section Header

| Size | Field       | Description                    |
|------|-------------|--------------------------------|
| 4    | debug_count | Number of debug info entries   |

### Debug Info Entry

| Size | Field     | Description                    |
|------|-----------|--------------------------------|
| 4    | func_idx  | Function index                 |
| 4    | line_count| Number of line entries         |
| ...  | lines     | Array of line entries          |
| 4    | local_count| Number of local entries       |
| ...  | locals    | Array of local entries         |

### Line Entry (8 bytes)

| Size | Field | Description                    |
|------|-------|--------------------------------|
| 4    | pc    | Bytecode offset                |
| 4    | line  | Source line number             |

### Local Entry (16 bytes)

| Size | Field    | Description                    |
|------|----------|--------------------------------|
| 4    | name_idx | Name in constant pool          |
| 2    | slot     | Local variable slot            |
| 2    | type_idx | Type in constant pool          |
| 4    | start_pc | Scope start                    |
| 4    | end_pc   | Scope end                      |

## Execution Model

### Stack Machine

VJ bytecode uses a stack-based execution model:

1. **Operand Stack**: Each function has its own operand stack for computations
2. **Local Variables**: Array of slots for parameters and local variables
3. **Constant Pool**: Shared pool of constants for the module

### Function Calls

When a function is called:

1. Arguments are pushed onto the caller's stack
2. A new frame is created with its own operand stack
3. Arguments are copied to local variable slots 0..n-1
4. The function body executes
5. Return value (if any) is left on the caller's stack

### Exception Handling

Exceptions use a handler table (not currently implemented):

1. Try blocks register handlers
2. When an exception occurs, the VM searches for a matching handler
3. If found, execution continues at the handler
4. If not found, the exception propagates to the caller

## Limits

| Limit              | Value      | Description                    |
|--------------------|------------|--------------------------------|
| MAX_CONSTANTS      | 65,536     | Maximum constants per module   |
| MAX_FUNCTIONS      | 4,096      | Maximum functions per module   |
| MAX_LOCALS         | 256        | Maximum locals per function    |
| MAX_STACK          | 1,024      | Maximum stack depth            |
| MAX_ARGS           | 32         | Maximum function arguments     |
| MAX_CODE_SIZE      | 1 MB       | Maximum code per function      |

## Verification

Bytecode modules are verified before execution:

1. **Header Check**: Valid magic number and version
2. **Constant Pool**: Valid type tags and string references
3. **Function Table**: Valid name indices and code ranges
4. **Instruction Validity**: Known opcodes and valid operands
5. **Stack Balance**: Consistent stack depth at each point
6. **Control Flow**: Valid jump targets within function bounds

## Example

Simple function that adds two numbers:

```
func add(a, b):
    return a + b
```

Bytecode:

```
; Function add (args=2, locals=2, stack=2)
0000: load_local_0      ; Push a
0001: load_local_1      ; Push b
0002: i_add             ; Add
0003: return            ; Return result
```

Binary representation:

```
24 25 40 A4
```

## Version History

| Version | Date       | Changes                        |
|---------|------------|--------------------------------|
| 1.0.0   | 2026       | Initial specification          |
