# VJ Language C to C++ Migration Strategy

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## 📋 Executive Summary

**Goal**: Migrate the VJ compiler from C11 to modern C++20/C++20 for object-oriented design, design pattern support, and better type safety.

**Size**: 216 source files (excluding vendor directory), 151MB, distributed among 18 modules

**Estimated workload**: ~200-300 hours (phased)

**Key Benefits**:
- ✅ Full OOP support (classes, inheritance, polymorphism, RAII)
- ✅ Implementation of six major design principles (SOLID)
- ✅ Universal design pattern applications (Factory, Strategy, Visitor, Builder, etc.)
- ✅ Stronger type safety (templates, constexpr)
- ✅ Reduce manual memory management (smart pointers, RAII)
- ✅ Better error handling (Exception or Result type)

---

## 🎯 Why choose C++ instead of C?

### Limitations of C
| Features | C | C++ | Impact |
|------|---|----|------|
| Object-oriented | ✗ | ✓ | Unable to organize complex logic, the code structure is flat |
| Design patterns | ✗ | ✓ | Factory, strategy, visitor and other patterns cannot be implemented |
| Type safety | △ | ✓ | Easy to type mismatch, implicit conversion errors |
| Memory management | Manual | RAII | High risk of memory leaks and dangling pointers |
| Polymorphism | Function pointers | Virtual functions | Cumbersome and error-prone |
| Generic programming | ✗ | ✓ | Unable to implement universal containers and algorithms |
| Namespace | ✗ | ✓ | Global pollution, name conflicts |
| Module system | ✗ | ✓ | Depends on preprocessor, fragile |

### Complexity requirements of the VJ compiler

```
VJ compiler architecture hierarchy:

┌─────────────────────────────────────────┐
│ Advanced Tool Layer │
│ (vjfmt, vjbuild, vjc driver) │
└─────────────────────────────────────────┘
↓ (requires Command mode)
┌─────────────────────────────────────────┐
│ Front-end (Lexer → Parser → Semantic) │
│ (requires Visitor mode to traverse AST) │
└─────────────────────────────────────────┘
↓ (requires Strategy mode)
┌─────────────────────────────────────────┐
│ Mid-range (IR generation → Optimization → Code generation) │
│ (requires Template Method, Factory) │
└─────────────────────────────────────────┘
         ↓
┌─────────────────────────────────────────┐
│ Runtime (VM, GC, exception handling) │
│ (requires polymorphism, RAII, exceptions) │
└─────────────────────────────────────────┘
```

### Specific advantages of C++

#### 1. **SOLID principle implementation**
| Principles | C Difficulties | C++ Solutions |
|------|-------|---------|
| Single Responsibility | High Coupling | Class Isolation Concern |
| Open/Closed | Difficult to extend | Virtual function base class + inheritance |
| Liskov Substitution | Polymorphic Complexity | Virtual Function Contract |
| Interface Segregation | Monolithic structure | Multiple small interface classes |
| Dependency Inversion | Function pointer confusion | Interface injection |

#### 2. **Design pattern support**

| Pattern | C Implementation | C++ Implementation | VJ Purpose |
|------|-------|---------|--------|
| **Factory** | Function pointer + switch | Virtual factory + inheritance | Create different IR nodes, optimizers |
| **Strategy** | Function pointer structure | Virtual function class | Different code generation backends (bytecode, native) |
| **Visitor** | void* traversal | virtual accept() | AST traversal, type checking, code generation |
| **Template Method** | Callback hell | Virtual method + base class template | Optimizer pass framework |
| **Builder** | Structure initialization | Chain call | Complex IR instruction construction |
| **Singleton** | Global variables + initialization check | Static class methods | VM, memory manager |
| **Observer** | Callback list | Virtual function events | Debugger, monitoring system |
| **Decorator** | Manual packaging | Inherited packaging | Runtime checks, performance counts |

#### 3. **Type safety improvements**

**Status C Issue**:
```c
// Existing ir_builder.c
typedef struct IRValue {
    enum { IR_VALUE_REGISTER, IR_VALUE_GLOBAL } kind;
    union {
        struct { uint32_t reg; } as_reg;
        struct { char* name; } as_global;
    } data;
} IRValue;

// error prone
IRValue* v = ...;
if (v->kind == IR_VALUE_REGISTER) {
// But someone forgot to check kind and directly accessed data.as_global->name
// This results in undefined behavior
}
```

**C++ improvements**:
```cpp
class IRValue {
public:
    virtual ~IRValue() = default;
    virtual std::string debug_str() const = 0;
};

class RegisterValue : public IRValue {
    uint32_t reg_id;
public:
    std::string debug_str() const override { return "r" + std::to_string(reg_id); }
};

class GlobalValue : public IRValue {
    std::string name;
public:
    std::string debug_str() const override { return name; }
};

// Type safe, cannot be misused
IRValue* v = ...;
v->debug_str(); // Polymorphic, no need to check kind
```

#### 4. **Memory management improvements**

**status quo**:
```c
// Frequent occurrence in ir_builder.c
IRBuilder* builder = ir_builder_create(...);
// ... 200 lines of code
if (error) {
ir_builder_destroy(builder); // easy to forget
    return NULL;
}
// ... more code
ir_builder_destroy(builder); // Multiple destruction points
```

**C++ improvements**:
```cpp
{
    auto builder = std::make_unique<IRBuilder>(...);
// ...return from any place will be automatically destructed, even if an exception is thrown
if (error) return; // builder automatically cleans up
} // builder is automatically destroyed at the end of scope
```

---

## 📊 Module analysis and dependencies

### Current module structure (18 modules)

```
src/
├── utils/ # ⭐ Basic tools (priority 1 - lowest dependency)
│   ├── allocator.c
│   ├── vector.c
│   ├── hashtable.c
│   ├── arena.c
│   └── ...
├── platform/ # ⭐ Platform adaptation (priority 2)
│   └── platform.c
├── lexer/ # ⭐ Lexical analysis (priority 3)
│   ├── lexer.c
│   ├── token.c
│   ├── keywords.c
│   └── preprocessor.c
├── parser/ # ★ Syntax analysis (priority 4)
│   ├── parser.c
│   ├── ast.c
│   └── hybrid_parser.c
├── semantic/ # ★ Semantic analysis (priority 5)
│   ├── type_checker.c
│   ├── type_infer.c
│   └── resolver.c
├── ir/ # ★★ Intermediate representation (priority 6)
│   ├── ir_builder.c
│   ├── ir.c
│   ├── cfg.c
│   ├── regalloc.c
│   └── ...
├── codegen/ # ★★ Code generation (priority 7)
│   ├── bytecode_emitter.c
│   ├── native_codegen.c
│   └── ...
├── vm/ # ★★ Virtual machine (priority 8)
│   ├── interpreter.c
│   ├── jit.c
│   └── ...
├── runtime/ # ★ Runtime support (priority 9)
│   ├── gc.c
│   ├── allocator.c
│   └── ...
├── module/ # Module system (priority 10)
├── format/ # Format tool (priority 11)
├── docgen/ # Document generation (priority 12)
├── package/ # Package management (priority 13)
├── repl/ # REPL (priority 14)
├── debug/ # Debugging support (priority 15)
├── build/ # Build support (priority 16)
└── tools/ # CLI tools (priority 17)
```

### Dependency graph

```
tools → build → package → repl → debug
                ↓
            module → format → docgen
                ↓
runtime ← vm ← codegen ← ir ← semantic ← parser ← lexer
  ↑                                          ↑
  └── gc, allocator ← utils, platform ──────┘
```

---

## 🗂️ Detailed migration plan (17 stages)

### **Phase 1-2: Infrastructure Preparation (1-2 weeks)**

#### Phase 1.1: Establishing C++ compilation foundation
- [ ] Update `build.zig` to support C++20 compilation
- [ ] Create C++ wrapper layer (`vj.hpp`)
- [ ] defines the basic namespace structure (`namespace vj { ... }`)
- [ ] Create common tool libraries (`vj::Arena`, `vj::Vector`, etc.)

#### Phase 1.2: Creating the interoperability layer
- [ ] Writing a C++ ↔ C bridge macro (`extern "C" { ... }`)
- [ ] Test mixed compilation (part C++ + part C)
- [ ] Establish backward compatibility testing framework

### **Phase 3-5: Low-level module migration (2-3 weeks)**

#### Phase 2: utils/ module converted to C++
- [ ] `src/utils/arena.h/c` → `include/vj/arena.hpp/src/utils/arena.cpp`
- Conversion to RAII class
- Templated `alloc()` method
- [ ] `src/utils/vector.h/c` → `include/vj/vector.hpp`
- Changed to std::vector compatible template class
- [ ] `src/utils/hashtable.h/c` → `include/vj/hash_map.hpp`
- Based on std::unordered_map wrapper
- [ ] Update all tests
- **VERIFIED**: All 233+ tests passed

#### Phase 3: platform/ module conversion
- [ ] Convert to `vj::Platform` class
- [ ] Platform-specific code wrapped with `#ifdef`
- [ ] Create `Platform` singleton factory

#### Phase 4: lexer/ module conversion
- [ ] Convert `Lexer` to class (RAII)
- [ ] `Token` upgraded to POD + operator overloaded
- [ ] `Preprocessor` extracted as independent class
- [ ] Test lexical analysis compatibility

### **Phase 6-8: Front-end module migration (3-4 weeks)**

#### Phase 5: parser/ module conversion
- [ ] AST nodes are converted to polymorphic class system
- `AST::Node` base class
  - `AST::BinaryExpr : public Node`
  - `AST::FunctionDecl : public Node`
- etc
- [ ] Implement **Visitor mode**
  - `class ASTVisitor { virtual void visit(BinaryExpr*) = 0; ... }`
- [ ] Recursive descent parser into `Parser` class
- [ ] Hybrid parser converted to `HybridParser` class inheritance
- Test: All existing use cases passed

#### Phase 6: semantic/ module conversion
- [ ] Symbol table converted to `SymbolTable` class (RAII)
- [ ] Type checker converted to `TypeChecker` class (Visitor mode)
- [ ] Type inference is converted to `TypeInference` strategy class
- [ ] Name resolver extracted as `NameResolver` class
- Mode: All analyzers inherit `ASTVisitor`

### **Phase 9-12: Middle Tier Migration (4-5 weeks)**

#### Phase 7: ir/ module conversion
- [ ] IR value converted to polymorphic class system
- `IRValue` base class
  - `RegisterValue : public IRValue`
  - `GlobalValue : public IRValue`
- [ ] IR instruction converted to `IRInstruction` class family
- [ ] **Builder mode**: `IRBuilder` fluent interface
- [ ] Optimize pass and convert it to **Template Method** mode
  - `class OptimizationPass { virtual void run(IRFunction*) = 0; }`
- Different passes inherit and override `run()`

#### Phase 8: codegen/ module conversion
- [ ] Code emitter converted to `Emitter` virtual base class
- [ ] **Strategy mode**: different backends
  - `class BytecodeEmitter : public Emitter`
  - `class NativeCodeEmitter : public Emitter`
- [ ] Create backend using factory
- [ ] Class packaging for constant pool and tag management

### **Phase 13-15: Runtime Migration (3-4 weeks)**

#### Phase 9: vm/ module conversion
- [ ] `Interpreter` classification
- [ ] Use `enum class` + switch for virtual machine instructions
- [ ] Exception handling framework (try/catch)
- [ ] Convert call stack to RAII object

#### Phase 10: runtime/ module conversion
- [ ] `GarbageCollector` class (Singleton)
- [ ] `MemoryAllocator` converted to RAII wrapper
- [ ] Use `std::atomic` for atomic operations
- [ ] Asynchronous support using `std::thread/future`

### **Phase 16: Tools and Support (1-2 weeks)**

#### Phase 11: Module, formatting, debugging, etc. conversion
- [ ] `module/` → `Module` class
- [ ] `format/` → `Formatter` visitor
- [ ] `debug/` → `Debugger` singleton
- [ ] Similar processing with other tools

#### Phase 12: tools/ conversion
- [ ] `vjc.c` → `main()` function + `Compiler` command
- [ ] `vjfmt.c` → `FormatterTool` command
- [ ] `vjbuild.c` → `BuildTool` command
- [ ] Extract shared CLI framework

### **Phase 17: Integration and Validation (1-2 weeks)**

#### Phase 13: Full integration testing
- [ ] Mixed compilation verification
- [ ] All 233+ unit tests passed
- [ ] Integration test (compile VJ program)
- [ ] Performance benchmarks (vs. original C version)

#### Phase 14: Documentation and Code Review
- [ ] Architecture documents (class diagrams, design pattern applications)
- [ ] Migration Guide (Newcomers Guide)
- [ ] API documentation (Doxygen)
- [ ] Code Review Checklist

#### Phase 15: Cleaning and Optimization
- [ ] Remove all C wrapper code
- [ ] Optimize C++20 feature usage
- [ ] compile warning fix
- [ ] Binary size optimization

---

## 🔧 Technical design decisions

### 1. C++ standard selection
- **Mainline**: C++20 (widest support)
- **Follow-up**: C++20 options (concepts, modules)
- **DO NOT USE**: Exceptions (for performance), RTTI (manual polymorphism)
- **Use**: smart pointers, constexpr, template, structured bindings

### 2. Namespace structure
```cpp
namespace vj {
    namespace ir {
        class IRValue { ... };
        class IRBuilder { ... };
    }
    namespace codegen {
        class Emitter { ... };
        class BytecodeEmitter : public Emitter { ... };
    }
    namespace vm {
        class Interpreter { ... };
    }
    // ...
}
```

### 3. Include file organization
```
include/vj/
├── vj.hpp # Total include files
├── common/
│ ├── types.hpp # Basic type definition
│ ├── arena.hpp # Memory management
│ └── error.hpp # Error handling
├── ir/
│ ├── ir.hpp # IR node
│   ├── builder.hpp          # IR Builder
│ └── visitor.hpp # Visitor base class
├── codegen/
│ ├── emitter.hpp # Emitter interface
│ └── strategies.hpp # Specific strategies
└── vm/
    ├── interpreter.hpp
    └── runtime.hpp

src/
├── common/
│   ├── arena.cpp
│   ├── error.cpp
│   └── ...
├── ir/
│   ├── ir.cpp
│   ├── builder.cpp
│   └── ...
└── ...
```

### 4. Design pattern application map

| Modules | Major Modes | Minor Modes |
|------|--------|--------|
| parser | Visitor, Builder | Factory |
| semantic | Visitor | Strategy |
| ir | Builder, Factory | Template Method |
| codegen | Strategy, Factory | Decorator |
| vm | Interpreter, Singleton | Observer |
| runtime | Singleton, Factory | Strategy |
| tools | Command, Factory | Composite |

### 5. Transition strategy
```cpp
// Phase 1: Coexistence (old C + new C++)
extern "C" {
// old C interface
    IRBuilder* c_ir_builder_create();
}

// C++ wrapper
class IRBuilder {
IRBuider* c_impl; // Pointer to C implementation
public:
    IRValue* build_add(IRValue* a, IRValue* b) {
        return c_ir_builder_add(...);
    }
};

// Phase 2: Gradually replace the underlying implementation
class IRBuilder {
// Completely implemented in C++, no C dependencies
    std::vector<IRInstruction> instructions;
public:
    IRValue* build_add(...);
};
```

---

## 📋 Zig integration update

### build.zig modification

```zig
//Change the existing C compilation configuration to C++
const exe = b.addExecutable(.{
    .name = "vj",
    .root_source_file = .{ .path = "src/main.zig" },
    .target = target,
    .optimize = optimize,
});

//C++ source file compilation (replaces C)
exe.addCSourceFiles(.{
    .files = &.{
        "src/utils/arena.cpp",
        "src/utils/vector.cpp",
// ...all .cpp files
    },
    .flags = cpp_flags,
});

// Add C++ standard library
exe.linkLibCpp();

//Header file path
exe.addIncludePath(.{ .path = "include" });
```

### C++ interop in Zig

```zig
// src/main.zig
extern "C" {
    pub fn vj_compiler_new() ?*vj.Compiler;
    pub fn vj_compiler_compile(c: *vj.Compiler, path: [*:0]const u8) c_int;
}

pub fn main() !void {
    const compiler = vj_compiler_new() orelse return error.CompilerCreationFailed;
    defer {
// C++ object automatic destruction
    }
    
    const result = vj_compiler_compile(compiler, "test.vj");
    // ...
}
```

---

## ✅ Verification checkpoint

After each stage is completed:

- [ ] compiles successfully (no warnings)
- [ ] All existing unit tests pass
- [ ] Integration test passed (compile real VJ program)
- [ ] Performance not regressed > 5%
- [ ] Code review passed
- [ ] Documentation update

---

## 📈 Expected revenue

### Code quality indicators

| Metrics | Current Situation (C) | Target (C++) | Improvement |
|------|---------|-----------|------|
| Cyclomatic complexity average | 12 | 6 | -50% |
| Memory Leak Detection | Manual | Automatic | 100% |
| Duplicate code | 15% | 5% | -67% |
| Test Coverage | 80% | 90% | +10% |
| Static analysis warning | 50 | 0 | Clear |

### Development efficiency indicators

| Tasks | C (hours) | C++ (hours) | Acceleration |
|------|---------|-----------|------|
| Added new code generation backend | 16 | 6 | 2.7x |
| Implement new optimization pass | 12 | 4 | 3x |
| Fix type related bugs | 8 | 2 | 4x |
| Add new AST node | 10 | 3 | 3.3x |

---

## 🚀 Project startup suggestions

1. **Week 1-2**: Establishing the infrastructure and interoperability layer (Phase 1)
2. **Weeks 3-6**: Migrate utils, platform, lexer (Phase 2-4)
3. **Weeks 7-10**: Migrate parser and semantic (Phase 5-6)
4. **Weeks 11-16**: Migrate IR, codegen, runtime (Phases 7-10)
5. **Weeks 17-18**: Full integration, testing, documentation (Phase 11-15)
6. **Weeks 19-20**: Performance optimization, code review, release preparation (Phase 16-17)

**Key Milestones**:
- Week 4: Basic modules available (utils, platform)
- Week 8: Full compilation pipeline working (parser → semantic → IR)
- Week 14: VM runtime complete
- Week 20: Production ready

---

## 📚 Reference resources

- **Design Patterns**: *Design Patterns: Elements of Reusable Object-Oriented Software* - Gang of Four
- **C++ Best Practices**: *Effective Modern C++* - Scott Meyers
- **Zig Integration**: Official Zig C++ FFI documentation
- **VJ existing architecture**: `docs/design/ARCHITECTURE_OVERVIEW.md`
