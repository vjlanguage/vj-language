# VJ Language C++ Migration - Key Architecture Decision Records (ADR)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## ADR-001: Error-Handling Strategy

### Decision
During migration, the VJ compiler uses a **module-specific error-handling strategy**:
- **Parser and Semantic**: exceptions (`std::exception`)
- **Codegen and VM**: result types (`Result<T>`)
- **Runtime**: result types (performance-critical)

### Background
The VJ compiler contains multiple modules with different error-handling needs:

1. **Parser/Semantic** - compiler front end
   - Errors are relatively uncommon.
   - Immediate interruption and detailed reporting are needed.
   - The exception model is suitable.

2. **Codegen/VM** - compiler back end and runtime
   - High performance is required.
   - All kinds of source code must be handled.
   - Exception overhead is unacceptable.

### Options

#### Option A: Exceptions Everywhere
```cpp
// Advantage: concise; automatic propagation
// Disadvantage: runtime overhead and less predictable performance
try {
    auto ast = parser.parse();
    auto ir = codegen.generate(ast);
    vm.execute(ir);
} catch (const std::exception& e) {
    std::cerr << e.what() << std::endl;
}
```

#### Option B: Error Codes Everywhere
```cpp
// Advantage: zero overhead and predictable behavior
// Disadvantage: verbose and easy to ignore errors
Result<IR*> result = codegen.generate(ast);
if (!result.is_ok()) {
    report_error(result.get_error());
    return;
}
IR* ir = result.get_value();
```

#### Option C: Hybrid (**Selected**)
```cpp
// Use exceptions on the Parser side.
try {
    auto ast = parser.parse();  // may throw
} catch (const ParseException& e) {
    report_error(e);
}

// Use result types on the VM side.
Result<Value> res = vm.execute_instruction(inst);
if (!res.is_ok()) {
    handle_runtime_error(res.get_error());
}
```

### Result
- **Adopted**: Hybrid strategy.
- **Rationale**: Balance front-end clarity with back-end performance.
- **Risk**: Conversion between exceptions and result types requires care.
- **Mitigation**: Use an explicit boundary between the compiler and VM.

### Follow-Up
- Parser/Semantic exceptions are defined in `include/vj/parser/exceptions.hpp`.
- The Result class is defined in `include/vj/result.hpp`.
- Boundary conversion logic is in each module's `src/*/*_interop.cpp` (see `src/interop/README.md`).

---

## ADR-002: Memory-Management Strategy

### Decision
Use **RAII + smart pointers** as the primary memory-management approach, while retaining the C-style Arena allocator for the Runtime.

### Background
The C version uses manual `malloc`/`free`, which is error-prone. C++ should use safer memory management.

### Options

#### Option A: Full RAII (smart pointers)
```cpp
// Manage lifetimes automatically.
std::unique_ptr<ASTNode> ast(new BinaryExpr(...));
std::vector<std::unique_ptr<IRInstruction>> instrs;
```
- Advantage: automatic release with no leaks.
- Disadvantage: overhead (usually negligible); unsuitable for frequent allocation/release.

#### Option B: Arena Allocator (Retain C)
```c
// Suitable for bulk allocation.
Arena* arena = arena_create(64 * 1024);
IRInstruction* inst = arena_alloc(arena, sizeof(IRInstruction));
// Release as a group.
arena_destroy(arena);
```
- Advantage: high performance and suitable for many temporary objects.
- Disadvantage: manual lifetime management.

#### Option C: Hybrid (**Selected**)
```cpp
// Compiler (Parser/Semantic): RAII + smart pointers
std::unique_ptr<ASTNode> ast = parser.parse();

// Runtime (VM): Arena allocator (retain C)
Arena* frame_arena = arena_create(64 * 1024);
Value* local = arena_alloc(frame_arena, sizeof(Value));
```

### Result
- **Adopted**: Hybrid strategy.
- **Rationale**: The compiler front end needs a complex ownership model; the VM needs high-performance allocation.
- **Implementation**:
  - Compiler modules use `std::unique_ptr` and `std::shared_ptr`.
  - The Runtime retains the existing Arena allocator.
  - Boundaries are wrapped with `extern "C"`.

### Follow-Up
- Smart-pointer conventions are in `docs/memory-management.md`.
- The Arena allocator remains in `src/runtime/arena.cpp`.
- The Runtime C++ wrapper is in `src/runtime/runtime.cpp`.

---

## ADR-003: Namespace Structure

### Decision
Organize code with **hierarchical namespaces** that reflect module layers.

### Design

```cpp
namespace vj {
    // Top-level namespace
    
    namespace lexer {
        // Lexer module
        class Token { };
        class Lexer { };
        enum class TokenType { };
    }
    
    namespace parser {
        // Parser module
        class ASTNode { };
        class Parser { };
        class Visitor { };
    }
    
    namespace semantic {
        // Semantic-analysis module
        class TypeChecker { };
        class SymbolTable { };
        class Type { };
    }
    
    namespace ir {
        // Intermediate representation
        class IRValue { };
        class IRInstruction { };
        class IRBuilder { };
        class IRFunction { };
        
        namespace optimization {
            // Optimization passes
            class OptimizationPass { };
            class ConstantFoldingPass { };
        }
    }
    
    namespace codegen {
        // Code generation
        class Emitter { };
        class BytecodeEmitter { };
        
        namespace backend {
            class Backend { };
            class X86Backend { };
        }
    }
    
    namespace runtime {
        // Runtime
        class VM { };
        class StackFrame { };
        class GarbageCollector { };
    }
    
    namespace utils {
        // Utility functions
        template<typename T> using Vector = std::vector<T>;
        std::string format(const char* fmt, ...);
    }
}
```

### Usage Example

```cpp
// Full path
auto lexer = std::make_unique<vj::lexer::Lexer>(source);
auto tokens = lexer->tokenize_all();

auto parser = std::make_unique<vj::parser::Parser>(tokens);
auto ast = parser->parse();

vj::semantic::TypeChecker checker;
ast->accept(&checker);

// Simplify with using
using namespace vj::parser;
auto visitor = std::make_unique<Formatter>();
ast->accept(visitor.get());
```

### Advantages
- ✅ Clear module boundaries.
- ✅ Avoid name collisions.
- ✅ Easier documentation organization.
- ✅ IDE autocomplete support.

### Disadvantages
- ⚠️ Verbose (can be simplified with `using`).
- ⚠️ Difficult to read and write when nesting is too deep.

### Result
- **Adopted**: Hierarchical namespaces.
- **Convention**: Maximum depth of three levels.
- **Exception**: Runtime retains an `extern "C"` interface.

---

## ADR-004: Inheritance vs Composition

### Decision
**Prefer composition**; use inheritance only when polymorphism is clearly required.

### Example

#### ❌ Excessive Inheritance (Not Recommended)
```cpp
class Value {};
class IntValue : public Value {};
class StringValue : public Value {};
class StructValue : public Value {};
```
Problem: The Value class is too generic, forcing derived classes to define too many virtual functions.

#### ✅ Composition (Recommended)
```cpp
class Value {
    std::variant<int64_t, std::string, StructData*> data;
    Type* type;
};
```
Advantage: More flexible, with no virtual-function overhead.

#### ✅ Inheritance (Only When Necessary)
```cpp
// Inheritance in the Visitor pattern
class ASTVisitor {
    virtual void visit(BinaryExpr*) = 0;
    virtual void visit(CallExpr*) = 0;
    // ... multiple virtual functions
};

class TypeChecker : public ASTVisitor {
    void visit(BinaryExpr*) override;
    void visit(CallExpr*) override;
};
```
Reasonable: clear polymorphic contract.

### Result
- **Adopted**: Prefer composition and use inheritance selectively.
- **Virtual-function overhead**: Use virtual functions only when necessary.
- **Design tool**: Use `std::variant` for polymorphic data.

---

## ADR-005: STL vs Custom Containers

### Decision
**Adopt STL throughout**, replacing all custom containers.

### Migration Mapping

| C implementation | Replacement | Rationale |
|------|--------|------|
| `Vector` | `std::vector<T>` | Full replacement with better optimization. |
| `Hashtable` | `std::unordered_map<K, V>` | Same functionality; validated. |
| `LinkedList` | `std::list<T>` | Standardized and reliable performance. |
| `String` | `std::string` | Includes COW optimization. |
| `Arena` | Retain C implementation | Performance-critical; unchanged. |

### Performance Considerations

```cpp
// Performance comparison: resize operation
// Custom vector: O(n) copy
// std::vector: O(1) amortized when preallocated

std::vector<IRValue*> values;
values.reserve(1024);  // preallocate
for (auto v : large_collection) {
    values.push_back(v);  // efficient
}
```

### Result
- **Adopted**: Use STL containers throughout.
- **Exception**: Retain the existing C implementation for the Arena allocator.
- **Performance verification**: Benchmarks ensure no regression.

---

## ADR-006: C++ Standard Selection

### Decision
Adopt **C++20** as the minimum standard.

### Options

| Standard | Advantages | Disadvantages | Compatibility |
|------|------|------|--------|
| C++14 | Broad support | No modules or concepts | ✅ Broad |
| C++20 | Balanced | No modules or concepts | ✅ Good |
| **C++20** | Modern features | Partial compiler support | ⚠️ Moderate |
| C++23 | Latest features | Incomplete compiler support | ❌ Poor |

### C++20 Features Used

```cpp
// 1. Concepts (constrained templates)
template<typename T>
concept Iterable = requires(T t) {
    t.begin();
    t.end();
};

template<Iterable Container>
void process(const Container& c) { }

// 2. Ranges (range operations)
#include <ranges>
std::vector<int> nums = {1, 2, 3, 4, 5};
auto evens = nums | std::views::filter([](int n) { return n % 2 == 0; });

// 3. Modules (optional)
// export module vj.parser;
// export class Parser { };

// 4. Three-way comparison operator
class Version {
    int major, minor;
public:
    auto operator<=>(const Version&) const = default;
};
```

### Result
- **Adopted**: C++20.
- **Minimum compiler versions**: GCC 10 and Clang 10.
- **Optional feature**: Modules (not currently used).
- **Compatibility checks**: CI tests multiple compiler versions.

---

## ADR-007: Exception-Safety Level

### Decision
Use the **strong exception-safety guarantee** for Parser/Semantic.

### Exception-Safety Levels

#### 1. No Exception Safety
```cpp
// Provides no exception safety.
void process() {
    resources.push_back(allocate());  // resource leak if the next line throws
    do_something();  // may throw
}
```

#### 2. Basic Exception Safety
```cpp
// Object remains valid but in an unspecified state.
void process() {
    auto resource = std::make_unique<Resource>();
    do_something();  // object is destroyed if this throws
}
```

#### 3. Strong Exception Safety (**Selected**)
```cpp
// The operation either succeeds completely or rolls back completely.
class SymbolTable {
    std::unordered_map<std::string, Symbol*> symbols;
    
public:
    void add_symbol(const std::string& name, Symbol* sym) {
        // If insert fails, nothing changes.
        auto [it, inserted] = symbols.insert({name, sym});
        if (!inserted) {
            throw std::runtime_error("Duplicate symbol: " + name);
        }
    }
};
```

#### 4. No-Throw Guarantee
```cpp
void cleanup() noexcept {
    // Guaranteed not to throw.
    resources.clear();  // noexcept operation
}
```

### Usage Guidelines

```cpp
namespace vj::parser {

// Strong guarantee: restore the original state when parsing fails.
class Parser {
public:
    std::unique_ptr<ASTNode> parse() {
        // Use copy-and-swap or transactional updates internally.
        // Ensure that a failed parse leaves no partial state changes.
        auto result = parse_impl();  // may throw
        return result;
    }
};

// No-throw: cleanup function
class Parser {
public:
    ~Parser() noexcept {
        // Destructors must not throw.
        // All cleanup is noexcept.
    }
};

}  // namespace vj::parser
```

### Result
- **Adopted**: Strong exception-safety guarantee (Parser/Semantic).
- **Implementation technique**: Use smart pointers and RAII.
- **Testing**: Exception tests cover every exception path.

---

## ADR-008: Multithreading Support

### Decision
**Do not use multithreading** in the compiler's main path; keep a single-threaded design. Runtime support may be added later.

### Rationale
1. **Compilation is usually fast**: the VJ compiler is optimized; one thread is sufficient.
2. **Complexity**: multithreaded AST processing introduces synchronization overhead.
3. **Debugging difficulty**: multithreaded errors are hard to reproduce.
4. **Future extension**: parallelism can be added at the Module level.

### Follow-Up
- If performance requires it, parallelize Module loading.
- The Runtime VM may use a thread pool in future work.

### Result
- **Adopted**: Single-threaded compiler.
- **Concurrency libraries**: Do not currently use `<thread>`, `<mutex>`, and similar facilities.
- **Atomic operations**: Used only by Runtime GC.

---

## Summary Table

| ADR | Decision | Choice | Risk |
|-----|------|------|------|
| ADR-001 | Error handling | Hybrid (exceptions + results) | Complex boundary handling |
| ADR-002 | Memory management | RAII + Arena | Two modes coexist |
| ADR-003 | Namespaces | Hierarchical structure | Verbosity |
| ADR-004 | Inheritance vs composition | Prefer composition | Requires a variant library |
| ADR-005 | Container selection | STL throughout | Compiler-dependent performance |
| ADR-006 | C++ standard | C++20 | Compiler support |
| ADR-007 | Exception safety | Strong guarantee | Implementation complexity |
| ADR-008 | Multithreading | Not used | Future extension is difficult |

---

## Review and Updates

### Follow-Up Review Plan
- Week 5: Review decision application during Parser/Lexer migration.
- Week 10: Review exception handling during Codegen/IR work.
- Week 15: Compare performance benchmarks and assess decision impact.
- Week 20: Final summary and record any deviations from the decisions.

### Decision-Change Process
1. Propose a new ADR (architecture decision record).
2. Record the background, options, result, and follow-up.
3. Pass code review.
4. Update all affected documentation.
5. Update this summary table.
