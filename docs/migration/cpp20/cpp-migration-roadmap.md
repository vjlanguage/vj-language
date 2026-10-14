# VJ Language C → C++ Migration Roadmap

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## 📅 Detailed Weekly Schedule (20 Weeks Total)

### **Week 1-2: Foundation Preparation**

**Goal**: Establish the C++ compilation foundation, namespace structure, and interoperability layer.

#### Week 1

**Day 1-2: Build-System Upgrade**
```
☐ Update build.zig
  - Configure C++20 compiler flags.
  - Set include paths (`include/vj`).
  - Link the C++ standard library.
  ☐ Test compilation with a simple `.cpp` file.

☐ Create the directory structure.
  - mkdir -p include/vj/{common,ir,parser,codegen,vm,runtime}
  - mkdir -p src/cpp/{common,ir,parser,codegen,vm,runtime}

☐ Write interoperability headers.
  - include/vj/compat.hpp
    - Define macros for `extern "C"` blocks.
    - Add C ↔ C++ conversion functions.
  - Test mixed compilation.
```

**Day 3-4: Core Types and Namespaces**
```
☐ include/vj/vj.hpp
  - Include all public headers.
  - Define `namespace vj { ... }`.
  
☐ include/vj/common/types.hpp
  - Define core types.
  - Define constants.
  - Define the error-code enum.

☐ include/vj/common/error.hpp
  - Define error types.
  - Add `Result<T, E>` or `Optional<T>`.
  - Add error-handling macros.
```

**Day 5: First Integration Test**
```
☐ Write a small program to test C ↔ C++ calls.
☐ Verify that build.zig compiles successfully.
☐ Run an existing C test to ensure backward compatibility.
```

#### Week 2

**Day 1-2: Convert Core Utilities to RAII**
```
☐ src/cpp/common/arena.cpp + include/vj/common/arena.hpp
  - Convert C `arena_create/destroy` into an RAII class.
  - Constructor: `arena_create`.
  - Destructor: `arena_destroy`.
  - Template method: `alloc<T>(...)`.
  
☐ src/cpp/common/vector.cpp + include/vj/common/vector.hpp
  - Convert to a `std::vector`-compatible template.
  - push_back, pop_back, operator[]
  
☐ src/cpp/common/hashtable.cpp + include/vj/common/hash_map.hpp
  - Convert to a `std::unordered_map` wrapper.
  - get, insert, contains
```

**Day 3-4: Unit Tests and Verification**
```
☐ Write test cases.
  - `test_arena_cpp.c` → call the C++ Arena.
  - `test_vector_cpp.c` → call the C++ Vector.
  - `test_hashtable_cpp.c` → call the C++ HashMap.

☐ Run tests to ensure functional equivalence.
☐ Compare performance: C vs C++ (should be equal or better).
```

**Day 5: Milestone Check**
```
✅ Week 1-2 deliverables:
  - build.zig supports C++20.
  - Core RAII classes are usable.
  - Mixed compilation is verified.
  - Arena, Vector, and HashMap are usable.
```

---

### **Week 3-4: Utils and Platform Fully Migrated**

**Day 1-2: Remaining utils conversion**
```
☐ string.c → include/vj/common/string.hpp
- std::string wrappers and utility functions

☐ list.c → include/vj/common/list.hpp
- std::list wrapper

☐ Other tool classes: matrix.c, queue.c, etc.
```

**Day 3-4: Platform migration**
```
☐ src/cpp/platform/platform.cpp
- Create vj::Platform singleton class
- Platform detection: Windows/macOS/Linux
- File system operations (path, IO)
-Threading model
- memory mapping

☐ include/vj/platform.hpp
- Platform API definition
```

**Day 5: Full test**
```
✅ Week 3-4 results:
- Convert all utils to C++
- platform singleton is available
- 233+ existing tests all passed
```

---

### **Week 5: Lexer Migration**

**Day 1-3: Core Transformation**
```
☐ include/vj/lexer/token.hpp
  - enum class TokenType
- struct Token (POD compatible)
- operator<< overloaded for debugging

☐ include/vj/lexer/lexer.hpp
  - class Lexer : Noncopyable
- Constructor (source code)
    - next_token() → Token
    - peek() → Token
- Attributes: row number, column number, position

☐ src/cpp/lexer/lexer.cpp
- Complete implementation

☐ src/cpp/lexer/keywords.cpp
- Keyword mapping table (std::unordered_map available)

☐ include/vj/lexer/preprocessor.hpp
  - class Preprocessor
- Instruction processing
```

**Day 4-5: Testing and Compatibility**
```
☐ Writing lexical analysis tests
☐ Compare C version output (should be identical)
☐ Performance Benchmarks

✅ Week 5 results:
- Lexer completely C++
- Lexical analysis is reliable
```

---

### **Week 6-7: Parser migration (most difficult)**

**Day 1-2: AST polymorphic system**
```
☐ include/vj/parser/ast.hpp
- class ASTNode (virtual base class)
    - virtual ~ASTNode() = default
    - virtual std::string to_string() const = 0
    - virtual void accept(ASTVisitor* v) = 0
    
- Concrete node class (inherits ASTNode)
    - class BinaryExpr : public ASTNode
    - class UnaryExpr : public ASTNode
    - class FunctionDecl : public ASTNode
    - class CallExpr : public ASTNode
- ... and so on (corresponding to the original union type)

☐ include/vj/parser/visitor.hpp
- class ASTVisitor (visitor base class)
    - virtual void visit(BinaryExpr*) = 0
    - virtual void visit(UnaryExpr*) = 0
    - virtual void visit(FunctionDecl*) = 0
- ... etc
```

**Day 3-4: Parser class and Builder**
```
☐ include/vj/parser/parser.hpp
  - class Parser
- Constructor (Lexer& lexer)
    - parse() → std::unique_ptr<ASTNode>
    - parse_expression() → std::unique_ptr<ASTExpr>
    - parse_statement() → std::unique_ptr<ASTStmt>
    - ...
    
- Simplify AST building using Builder pattern
    class ASTBuilder {
    public:
        auto binary_expr(Op op, ASTExpr* l, ASTExpr* r) {
            return std::make_unique<BinaryExpr>(op, l, r);
        }
        // ...
    };

☐ src/cpp/parser/parser.cpp
- Convert analytic functions one by one
- Use std::unique_ptr to manage AST nodes

☐ src/cpp/parser/hybrid_parser.cpp
- HybridParser inherits Parser
- Reuse existing hybrid logic
```

**Day 5: Integrated Verification**
```
☐ Writing Parser tests
- Parse various expressions, statements, and statements
- Visitor mode validation

✅ Week 6-7 Results:
- Parser completely C++
- AST polymorphic system ready
- Visitor mode available
```

---

### **Week 8: Semantic Analysis Migration**

**Day 1-2: Symbol tables and type systems**
```
☐ include/vj/semantic/symbol.hpp
  - class Symbol
  - enum class SymbolKind { Variable, Function, Type, ... }
  
☐ include/vj/semantic/symbol_table.hpp
  - class SymbolTable
    - push_scope() / pop_scope()
    - define(name, symbol)
    - lookup(name) → Symbol*
- Scope stack management

☐ include/vj/semantic/type.hpp
- Convert type system to class system
- class Type: public ASTNode (polymorphic)
    - class PrimitiveType : public Type（i32, i64, string, ...）
    - class FunctionType : public Type
    - class PointerType : public Type
    - class StructType : public Type
```

**Day 3-4: Type Checker and Inference**
```
☐ include/vj/semantic/type_checker.hpp
  - class TypeChecker : public ASTVisitor
- override visit(BinaryExpr*) { type checking }
- override visit(CallExpr*) { function type check }
    - ...
    
☐ include/vj/semantic/type_inference.hpp
  - class TypeInference
- Constraint solver

☐ src/cpp/semantic/*.cpp
- Implement all checking logic
```

**Day 5: Verification**
```
✅ Week 8 results:
- Semantic analysis completely C++
- Type checking is correct
```

---

### **Week 9-11: IR and Code Generation Migrations (Core)**

#### Week 9: IR Infrastructure

**Day 1-2: Polymorphic IR value system**
```
☐ include/vj/ir/value.hpp
- class IRValue (virtual base class)
    - virtual std::string to_string() const = 0
- type information
    
  - class RegisterValue : public IRValue
  - class GlobalValue : public IRValue
  - class ConstantValue : public IRValue
  - class FunctionValue : public IRValue
```

**Day 3-4: IR instructions and basic blocks**
```
☐ include/vj/ir/instruction.hpp
  - class IRInstruction
  - enum class Opcode { Add, Sub, Mul, Load, Store, ... }
  
☐ include/vj/ir/basic_block.hpp
  - class BasicBlock
- command list
- Successor/predecessor block

☐ include/vj/ir/function.hpp
  - class IRFunction
- List of basic blocks
- Parameters, return type
```

**Day 5: Builder Mode**
```
☐ include/vj/ir/builder.hpp
- class IRBuider (fluent interface)
    - build_add(l, r) → IRValue*
    - build_mul(l, r) → IRValue*
    - build_load(ptr) → IRValue*
    - build_store(val, ptr) → void
    - build_branch(...) → void
    - ...
    
- Simplify IR building with Builder

✅ Week 9 results:
- IR architecture ready
- Builder mode available
```

#### Week 10: IR generation and optimization

**Day 1-2: Generate IR from AST**
```
☐ include/vj/ir/ir_generator.hpp
  - class IRGenerator : public ASTVisitor
- override visit(BinaryExpr*) { generate IR_Add etc. }
- override visit(CallExpr*) { generate IR_Call }
    - ...

☐ src/cpp/ir/ir_generator.cpp
- Implement access methods one by one
```

**Day 3-4: Optimize the Pass framework**
```
☐ include/vj/ir/optimization.hpp
- class OptimizationPass (Template Method mode)
    - virtual void run(IRFunction*) = 0
    - virtual std::string name() const = 0
    
  - class ConstantFolding : public OptimizationPass
  - class DeadCodeElimination : public OptimizationPass
  - class LoopUnrolling : public OptimizationPass
- ... etc

☐ include/vj/ir/pass_manager.hpp
  - class PassManager
- Manage optimization passes
- Execution order
- Result verification
```

**Day 5: IR Verification**
```
✅ Week 10 results:
- IR generation complete
- Optimization framework ready
```

#### Week 11: Code Generation (Multiple Backends)

**Day 1-2: Emitter strategy base class**
```
☐ include/vj/codegen/emitter.hpp
- class Emitter (Strategy pattern base class)
    - virtual void emit_function(IRFunction*) = 0
    - virtual void emit_instruction(IRInstruction*) = 0
    - virtual std::vector<uint8_t> get_result() = 0
    
☐ include/vj/codegen/bytecode_emitter.hpp
  - class BytecodeEmitter : public Emitter
  
☐ include/vj/codegen/native_emitter.hpp
- class NativeEmitter : public Emitter (LLVM or x86-64)

☐ include/vj/codegen/emitter_factory.hpp
  - class EmitterFactory
    - static std::unique_ptr<Emitter> create(EmitterType type)
```

**Day 3-4: Specific backend implementation**
```
☐ src/cpp/codegen/bytecode_emitter.cpp
- Bytecode generation (based on conversion of existing C code)
  
☐ src/cpp/codegen/native_emitter.cpp
- Native code generation (if required)
```

**Day 5: Verification**
```
✅ Week 11 results:
- Complete compilation pipeline: AST → IR → Bytecode
- Multi-backend architecture ready
```

---

### **Week 12-13: Virtual Machines and Runtimes**

#### Week 12: VM Migration

```
☐ include/vj/vm/interpreter.hpp
  - class Interpreter
- Virtual machine status (PC, stack, heap)
    - execute(bytecode) → Result<VjValue>
- Instruction distribution

☐ include/vj/vm/runtime.hpp
  - class Runtime : public Singleton<Runtime>
- Global runtime resources
- Memory manager
- Garbage collector
- Exception handling

☐ src/cpp/vm/interpreter.cpp
- Virtual machine implementation (converted from C)

✅ Week 12 results:
- VM completely C++
- Runtime singleton ready
```

#### Week 13: Garbage Collection and Memory Management

```
☐ include/vj/runtime/gc.hpp
  - class GarbageCollector : public Singleton
- mark_sweep() algorithm
- Object tracking
    
☐ include/vj/runtime/allocator.hpp
  - class MemoryAllocator : public Singleton
- Arena allocation
- Object pool

☐ include/vj/runtime/value.hpp
- class VjValue (runtime value)
- Supports all VJ types

✅ Week 13 results:
- Complete runtime ready
- Robust memory management
```

---

### **Week 14: Remaining module migration**

```
☐ module/ → ModuleSystem class
☐ format/ → Formatter visitor
☐ debug/ → Debugger singleton
☐ docgen/ → DocumentationGenerator
☐ package/ → PackageManager
☐ repl/ → REPL command loop

✅ Week 14 results:
- All modules are converted to C++
```

---

### **Week 15: Tool layer migration**

```
☐ tools/vjc.c → vjc.cpp
- main() function
- Compiler driver class
- Command line parameter parsing
  
☐ tools/vjfmt.c → vjfmt.cpp
- FormatterTool command
  
☐ tools/vjbuild.c → vjbuild.cpp
-BuildTool command

☐ Create CLI framework
- Command interface
- Parameter parsing library

✅ Week 15 results:
- All tools converted to C++
```

---

### **Week 16-17: Integration, testing, optimization**

#### Week 16: Full integration and testing

```
☐ Remove all C code (except vendor)
☐ Complete verification of hybrid compilation
☐ All 233+ tests passed
☐ Integration testing (compile real VJ program)
☐ Performance Benchmark Comparison

✅ Week 16 results:
- Fully C++ compiler ready
- Functional equivalence verified
```

#### Week 17: Cleanup, Optimization, Documentation

```
☐ Code review and cleanup
☐ C++20 feature optimization
- Structured binding
- constexpr extension
- std::optional use
  
☐ Clear compile warnings
☐ Static analysis passed
☑ Update documentation
- Architecture overview
- API Reference (Doxygen)
- Contributor Guide/Test Documentation
- link checking script
  
☑ Performance optimization (completed in Week 16)
- Binary size
- Compilation speed
- Runtime speed

✅ Week 17 results (document track):
- C++20 dual-rail architecture documentation is complete
- Doxygen + CONTRIBUTING + TESTING update
- `check-links.sh --scope migration` passed
```

---

### **Week 18-20: Buffering and iteration improvements**

```
☐ Week 18: In-depth optimization and regression testing
☐ Week 19: Performance fine-tuning and final review
☐ Week 20: Preparing for launch and community feedback

✅ Final result:
- VJ Language v2.0 (C++ version)
- Complete test coverage (90%+)
- No performance regression
- Complete documentation
- Maintainability significantly improved
```

---

## 🎯 Key checkpoints

| Week | Milestones | Checklists |
|------|--------|--------|
| 2 | Basic preparation | ✅ Compilation passed, RAII working |
| 4 | Utils + Platform | ✅ Performance comparison, test passed |
| 5 | Lexer completed | ✅ Lexical analysis compatibility verification |
| 7 | Parser completed | ✅ AST polymorphic system ready |
| 8 | Semantic Done | ✅ Type checking correct |
| 11 | Compilation pipeline | ✅ AST → IR → Bytecode |
| 13 | Runtime | ✅ VM and GC working |
| 15 | Tools complete | ✅ CLI working |
| 17 | Function completed | ✅ 233+ tested |
| 20 | Production ready | ✅ Release ready |

---

## 📊 Resource allocation suggestions

**Team Requirements**:
- 1 architect (overall design, decision-making)
- 2-3 senior engineers (core modules: parser, IR, codegen)
- 2 mid-level engineers (support modules: utils, platform, tools)
- 1 Test Engineer (Test Automation, Performance Benchmarking)

**Weekly workload estimate**:
- Week 1-4: 30 hours/person
- Week 5-11: 40 hours/person (peak)
- Week 12-15: 35 hours/person
- Week 16-20: 20 hours/person (ending)

**Total: Approximately 650-750 person-hours**

---

## 🚨 Risks and Mitigations

| Risk | Impact | Mitigation |
|------|------|------|
| C++ long compilation time | slow build | use forward declaration, Pimpl, split compilation |
| Increased binary size | Release size | Removed debugging symbols, link optimization (-lto) |
| Performance regression | Runtime slowdown | Benchmark verification, inline optimization |
| Learning curve | Team efficiency | Training, guidance documents, code review |
| Compatibility issues | Functional breakage | Comprehensive regression testing, gradual migration |
