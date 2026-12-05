# Historical Bytecode Format 1.0.0

**Status:** Historical format reference. The 1.0.0 wire-layout, limits, operand, and stack-effect tables are not the retained format contract.

The retained writer and reader use version 1.7.0 and the structures and limits in [`bytecode.hpp`](../../include/vj/bytecode.hpp). The reader rejects any other version. Serialization is implemented in [`bytecode_serial.cpp`](../../src/codegen/bytecode_serial.cpp); decoded-module verification is implemented in [`bytecode_verify.cpp`](../../src/codegen/bytecode_verify.cpp) and covered by [`bytecode_test.cpp`](../../tests/doctest/codegen/bytecode_test.cpp).

Three 1.0.0 opcode assignments were later reused: `0xF9 DEBUG_LINE` became `BC_FINALLY`, `0xFA ASSERT` became `BC_FINALLY_END`, and `0xFD RESERVED` became `BC_RETHROW`. Current opcode values, operands, and stack effects are owned by `bytecode.hpp`.
