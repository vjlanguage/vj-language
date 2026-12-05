# AOT object code-generation policy

LLVM object emission in `src/codegen/llvm_backend.cpp` maps the selected backend
`opt_level` to LLVM's None, Less, Aggressive or Default code-generation level
before creating the target machine. This is the executable policy boundary;
object emission does not introduce a separate AOT optimization selector.

The linked 2026 timing and product comparison records are historical. They are
tied to their captured producer and workload and do not establish current AOT
performance or full application qualification.
