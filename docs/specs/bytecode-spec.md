# Historical Bytecode Format 1.0.0

The 1.0.0 tables below are retained as a historical format record. The current
reader accepts version 1.7.0 only. Current wire structures, limits and opcodes
are defined in [`bytecode.hpp`](../../include/vj/bytecode.hpp); serialization is
implemented in [`bytecode_serial.cpp`](../../src/codegen/bytecode_serial.cpp),
and decoded-module validation in
[`bytecode_verify.cpp`](../../src/codegen/bytecode_verify.cpp).

The current codec and verification behavior is covered by
[`bytecode_test.cpp`](../../tests/doctest/codegen/bytecode_test.cpp). The old
1.0.0 assignments `0xF9`, `0xFA` and `0xFD` were later reused, so this document
must not be used to construct current bytecode.
