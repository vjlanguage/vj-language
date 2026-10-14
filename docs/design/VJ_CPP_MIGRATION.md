# VJ Language Implementation: C to C++ Migration Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

**Created:** 2026-04-10  
**Status:** Design Proposal  
**Goal:** Migrate VJ compiler/VM implementation from C11 to modern C++

---

## Executive Summary

Migrate the VJ language implementation from C to C++ to leverage:
- **RAII** for automatic resource management (no more manual cleanup)
- **Classes** for better encapsulation (Parser, Lexer, VM as objects)
- **Templates** for type-safe generic data structures
- **Smart pointers** for memory safety
- **Exceptions** for cleaner error handling (optional)
- **STL** for proven containers and algorithms
- **Namespaces** for better code organization

**Estimated effort:** 8-12 weeks for full migration  
**Build system:** Zig supports C++ compilation (no changes needed)

---

## Current C Implementation Analysis

### Strengths
- Performance: C11 is fast, minimal overhead
- Explicit memory management: Full control
- Simple build: No C++ ABI issues
- Portable: C11 works everywhere

### Pain Points
1. **Manual memory management:** Tons of `free()` calls, arena cleanup
2. **Error handling:** Return codes everywhere, hard to track
3. **Polymorphism:** Function pointers in structs (ugly)
4. **Generic containers:** Macros or void* (not type-safe)
5. **String handling:** Manual length tracking, buffer management
6. **File I/O:** Manual fclose() calls, easy to leak

### Key Files to Migrate (by priority)

```
High Priority (Core Compiler):
├── src/parser/parser.c              → parser.cpp
├── src/lexer/lexer.c                → lexer.cpp
├── src/semantic/semantic_analyzer.c → semantic_analyzer.cpp
├── src/ir/ir_builder.c              → ir_builder.cpp
├── src/codegen/bytecode_emitter.c   → bytecode_emitter.cpp

Medium Priority (Runtime):
├── src/vm/interpreter.c             → vm.cpp
├── src/runtime/gc.c                 → gc.cpp
├── src/runtime/memory.c             → memory.cpp
├── src/module/module.c              → module.cpp

Low Priority (Utilities):
├── src/utils/vector.c               → Use std::vector
├── src/utils/hashtable.c            → Use std::unordered_map
├── src/utils/arena.c                → arena.cpp (keep custom)
└── src/utils/string_builder.c       → Use std::stringstream
```

---

## C++ Design Principles

### 1. Modern C++ (C++20/20)
- Use RAII everywhere
- Prefer `std::unique_ptr` over raw pointers
- Use `std::optional` instead of NULL returns
- Use `std::string_view` for zero-copy string refs
- Use structured bindings for cleaner code

### 2. Memory Management Strategy
```cpp
// Use RAII for automatic cleanup
class Parser {
    std::unique_ptr<Arena> arena;     // Auto-freed on destruction
    std::vector<ASTNode*> ast_nodes;  // Auto-freed
    
public:
    ~Parser() {
        // No manual cleanup needed!
    }
};

// Arena allocator stays (performance critical)
class Arena {
    std::vector<std::unique_ptr<char[]>> blocks;
    
public:
    template<typename T>
    T* alloc() {
        // Type-safe allocation
        return new (alloc_bytes(sizeof(T))) T();
    }
};
```

### 3. Error Handling Options

**Option A: Exceptions (cleaner but overhead)**
```cpp
class ParseError : public std::runtime_error {
    Location location;
public:
    ParseError(const std::string& msg, Location loc)
        : runtime_error(msg), location(loc) {}
};

ASTNode* Parser::parse_expression() {
    if (error) {
        throw ParseError("Expected expression", current_location());
    }
    // No need to check every return value!
}
```

**Option B: Result<T, E> type (Rust-style, no exceptions)**
```cpp
template<typename T, typename E>
class Result {
    std::variant<T, E> value;
    
public:
    bool is_ok() const;
    T& unwrap();
    E& error();
};

Result<ASTNode*, ParseError> parse_expression() {
    if (error) {
        return Err(ParseError{"Expected expression", loc});
    }
    return Ok(node);
}
```

**Recommendation:** Start with exceptions, can switch to Result<T> later if needed.

---

## Phase-by-Phase Migration Plan

### Phase 0: Preparation (1 week)
**Goal:** Set up C++ build infrastructure

**Tasks:**
1. Rename `.c` → `.cpp` for one test file
2. Update `build.zig` to compile C++ code
3. Add C++ compiler flags: `-std=c++20 -Wall -Wextra`
4. Test that Zig can build C++ successfully
5. Create C++ coding standards document

**Validation:** One `.cpp` file compiles and links with existing C code

---

### Phase 1: Utility Classes (2 weeks)
**Goal:** Replace manual data structures with C++ equivalents

**Replace:**
```c
// OLD: src/utils/vector.c (manual, void* based)
typedef struct {
    void** data;
    size_t size;
    size_t capacity;
} Vector;

Vector* vector_create();
void vector_push(Vector* v, void* item);
void vector_free(Vector* v);
```

**With:**
```cpp
// NEW: Just use std::vector
#include <vector>

std::vector<ASTNode*> nodes;
nodes.push_back(node);  // Automatic growth
// Automatic cleanup on destruction
```

**Files to migrate:**
- `src/utils/vector.c` → Delete, use `std::vector`
- `src/utils/hashtable.c` → Delete, use `std::unordered_map`
- `src/utils/string_builder.c` → Delete, use `std::stringstream`
- `src/utils/arena.c` → `arena.cpp` (keep, add templates)

**Example: Arena with templates**
```cpp
// include/vj/arena.hpp
namespace vj {

class Arena {
    struct Block {
        std::unique_ptr<char[]> data;
        size_t size;
        size_t used;
    };
    
    std::vector<Block> blocks;
    size_t block_size;
    
public:
    Arena(size_t block_size = 1024 * 64);
    
    template<typename T>
    T* alloc() {
        void* ptr = alloc_bytes(sizeof(T), alignof(T));
        return new (ptr) T();  // Placement new
    }
    
    template<typename T, typename... Args>
    T* create(Args&&... args) {
        void* ptr = alloc_bytes(sizeof(T), alignof(T));
        return new (ptr) T(std::forward<Args>(args)...);
    }
    
    void* alloc_bytes(size_t size, size_t align = 8);
    void reset();
    
    ~Arena() = default;  // Auto-cleanup via vector
};

} // namespace vj
```

**Validation:** All tests pass using new C++ utilities

---

### Phase 2: Lexer (1 week)
**Goal:** Convert Lexer to C++ class

**Current C structure:**
```c
typedef struct {
    const char* source;
    size_t current;
    int line;
    // ...
} Lexer;

Lexer* lexer_create(const char* source);
Token lexer_next_token(Lexer* lexer);
void lexer_free(Lexer* lexer);
```

**New C++ class:**
```cpp
// include/vj/lexer.hpp
namespace vj {

class Lexer {
    std::string_view source;  // Zero-copy view
    size_t current = 0;
    int line = 1;
    int column = 1;
    
public:
    explicit Lexer(std::string_view src) : source(src) {}
    
    Token next_token();
    Token peek() const;
    
    Location current_location() const {
        return {line, column};
    }
    
private:
    char advance();
    char peek_char() const { return source[current]; }
    bool is_at_end() const { return current >= source.size(); }
    
    Token make_token(TokenType type);
    Token make_string();
    Token make_number();
    Token make_identifier();
};

} // namespace vj
```

**Benefits:**
- RAII: No `lexer_free()` needed
- Encapsulation: Private methods for internal logic
- `std::string_view`: Zero-copy, safe string handling
- Cleaner interface: Methods instead of lexer_* functions

**Files:**
- `src/lexer/lexer.c` → `src/lexer/lexer.cpp`
- `include/vj/lexer.hpp` → `include/vj/lexer.hpp`

**Validation:** All lexer tests pass

---

### Phase 3: Parser (2 weeks)
**Goal:** Convert Parser to C++ class with RAII

**New C++ class:**
```cpp
// include/vj/parser.hpp
namespace vj {

class Parser {
    Lexer& lexer;
    Token current;
    Token previous;
    Arena arena;  // RAII: auto-cleanup
    std::vector<ParseError> errors;
    
public:
    explicit Parser(Lexer& lex) : lexer(lex) {
        advance();
    }
    
    // Main API
    std::unique_ptr<AST> parse();
    
    // Expression parsing
    ASTExpr* expression();
    ASTExpr* assignment();
    ASTExpr* logic_or();
    // ... Pratt parser methods
    
    // Statement parsing
    ASTStmt* statement();
    ASTStmt* declaration();
    ASTStmt* if_statement();
    // ...
    
    // Error handling
    const std::vector<ParseError>& get_errors() const { 
        return errors; 
    }
    bool had_error() const { return !errors.empty(); }
    
private:
    void advance();
    bool check(TokenType type) const;
    bool match(TokenType type);
    Token consume(TokenType type, const char* message);
    
    void error(const std::string& message);
    void synchronize();
    
    // Allocate on arena
    template<typename T, typename... Args>
    T* alloc(Args&&... args) {
        return arena.create<T>(std::forward<Args>(args)...);
    }
};

} // namespace vj
```

**Benefits:**
- No manual `parser_free()` calls
- Automatic error collection
- Type-safe arena allocation
- Cleaner method chaining

**Files:**
- `src/parser/parser.c` → `src/parser/parser.cpp`
- `src/parser/hybrid_parser.c` → `src/parser/hybrid_parser.cpp`
- `include/vj/parser.h` → `include/vj/parser.hpp`

**Validation:** All parser tests pass, no memory leaks

---

### Phase 4: Semantic Analyzer (2 weeks)
**Goal:** Convert semantic analysis to C++ with better organization

**New C++ class:**
```cpp
// include/vj/semantic_analyzer.hpp
namespace vj {

class SemanticAnalyzer {
    SymbolTable global_scope;
    std::vector<SymbolTable*> scope_stack;
    std::vector<SemanticError> errors;
    ModuleManager& modules;
    
public:
    SemanticAnalyzer(ModuleManager& mods) : modules(mods) {}
    
    bool analyze(AST& ast);
    
    const std::vector<SemanticError>& get_errors() const {
        return errors;
    }
    
private:
    // Pass 1: Collect declarations
    void collect_declarations(AST& ast);
    void collect_struct(ASTStructDecl* decl);
    void collect_function(ASTFuncDecl* decl);
    
    // Pass 2: Type resolution
    void resolve_types(AST& ast);
    Type* resolve_type(const std::string& name);
    
    // Pass 3: Type checking
    void check_types(AST& ast);
    Type* check_expr(ASTExpr* expr);
    void check_stmt(ASTStmt* stmt);
    
    // Scope management
    void push_scope();
    void pop_scope();
    Symbol* lookup_symbol(const std::string& name);
    
    void error(const std::string& msg, Location loc);
};

} // namespace vj
```

**Symbol Table with C++:**
```cpp
class SymbolTable {
    std::unordered_map<std::string, Symbol> symbols;
    SymbolTable* parent = nullptr;
    
public:
    void insert(const std::string& name, Symbol sym);
    std::optional<Symbol> lookup(const std::string& name);
    std::optional<Symbol> lookup_local(const std::string& name);
};
```

**Benefits:**
- `std::unordered_map`: Type-safe, fast lookups
- `std::optional`: Clear "not found" semantics
- RAII: Automatic cleanup of all tables
- Better error accumulation

**Files:**
- `src/semantic/semantic_analyzer.c` → `semantic_analyzer.cpp`
- `src/semantic/symbol_table.c` → `symbol_table.cpp`
- `src/semantic/type_checker.c` → `type_checker.cpp`

**Validation:** All semantic analysis tests pass

---

### Phase 5: IR Builder (1-2 weeks)
**Goal:** Convert IR generation to C++

**New C++ class:**
```cpp
class IRBuilder {
    std::vector<std::unique_ptr<IRFunction>> functions;
    std::vector<std::unique_ptr<IRBasicBlock>> blocks;
    IRBasicBlock* current_block = nullptr;
    
public:
    IRModule build(AST& ast);
    
    IRFunction* create_function(const std::string& name);
    IRBasicBlock* create_block(const std::string& name);
    
    void emit_instruction(IRInstruction inst);
    void emit_return(IRValue* value);
    void emit_br(IRBasicBlock* target);
    // ...
    
private:
    IRValue* translate_expr(ASTExpr* expr);
    void translate_stmt(ASTStmt* stmt);
};
```

**Validation:** All IR tests pass

---

### Phase 6: VM & Runtime (2 weeks)
**Goal:** Convert interpreter and GC to C++

**VM with C++:**
```cpp
class VM {
    std::vector<Value> stack;
    std::vector<CallFrame> frames;
    std::unique_ptr<GC> gc;
    std::unordered_map<std::string, NativeFunction> natives;
    
public:
    VM();
    
    InterpretResult run(BytecodeModule& module);
    
    void register_native(const std::string& name, NativeFunction fn);
    
private:
    void execute_instruction(Opcode op);
    Value pop() { return stack.back(); stack.pop_back(); }
    void push(Value v) { stack.push_back(v); }
};
```

**GC with C++:**
```cpp
class GC {
    std::vector<Object*> objects;
    std::vector<Object*> gray_stack;
    size_t bytes_allocated = 0;
    size_t next_gc = 1024 * 1024;
    
public:
    template<typename T, typename... Args>
    T* allocate(Args&&... args) {
        if (bytes_allocated > next_gc) {
            collect();
        }
        T* obj = new T(std::forward<Args>(args)...);
        track(obj);
        return obj;
    }
    
    void collect();
    
private:
    void mark_roots(VM& vm);
    void trace();
    void sweep();
};
```

**Files:**
- `src/vm/interpreter.c` → `vm.cpp`
- `src/runtime/gc.c` → `gc.cpp`
- `src/runtime/memory.c` → Delete, use GC

**Validation:** All VM tests pass, GC works correctly

---

### Phase 7: Module System (1 week)
**Goal:** Convert module loading to C++

**Module Manager:**
```cpp
class ModuleManager {
    std::unordered_map<std::string, std::unique_ptr<Module>> modules;
    std::vector<std::string> search_paths;
    
public:
    Module* load_module(const std::string& name);
    Module* get_module(const std::string& name);
    
    void add_search_path(const std::string& path);
    
private:
    std::optional<std::string> resolve_module_path(const std::string& name);
};

class Module {
    std::string name;
    std::string path;
    std::unique_ptr<AST> ast;
    SymbolTable exports;
    
public:
    Module(std::string name, std::string path);
    
    bool load();
    bool compile();
    
    std::optional<Symbol> get_export(const std::string& name);
};
```

**Benefits:**
- RAII: Files auto-close via RAII file handles
- `std::unique_ptr`: Clear ownership
- Exception-safe file loading

**Files:**
- `src/module/module.c` → `module.cpp`
- `src/module/resolver.c` → `resolver.cpp`

---

### Phase 8: Main & REPL (1 week)
**Goal:** Convert entry points

**Main with C++:**
```cpp
int main(int argc, char** argv) {
    try {
        vj::CommandLineArgs args(argc, argv);
        
        if (args.mode == Mode::REPL) {
            vj::REPL repl;
            return repl.run();
        }
        
        vj::Compiler compiler;
        auto result = compiler.compile_file(args.input_file);
        
        if (!result) {
            std::cerr << "Compilation failed\n";
            return 1;
        }
        
        vj::VM vm;
        return vm.run(*result) == InterpretResult::OK ? 0 : 1;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
```

**Files:**
- `src/main.c` → `main.cpp`
- `src/repl/repl.c` → `repl.cpp`

---

## C++ Code Organization

### Namespace Structure
```
vj::
  ├── lexer::
  │   └── Lexer
  ├── parser::
  │   ├── Parser
  │   ├── HybridParser
  │   └── LLStarParser
  ├── semantic::
  │   ├── SemanticAnalyzer
  │   ├── TypeChecker
  │   └── SymbolTable
  ├── ir::
  │   ├── IRBuilder
  │   └── IROptimizer
  ├── codegen::
  │   └── BytecodeEmitter
  ├── vm::
  │   ├── VM
  │   └── Interpreter
  ├── runtime::
  │   ├── GC
  │   └── Memory
  └── util::
      └── Arena
```

### Header Organization
```
include/vj/
  ├── vj.hpp           // Main header (includes all)
  ├── common.hpp       // Common types, macros
  ├── lexer.hpp
  ├── parser.hpp
  ├── ast.hpp
  ├── semantic.hpp
  ├── ir.hpp
  ├── codegen.hpp
  ├── vm.hpp
  └── runtime.hpp
```

---

## Build System Changes

### build.zig modifications
```zig
const exe = b.addExecutable(.{
    .name = "vj",
    .target = target,
    .optimize = optimize,
});

// Add C++ support
exe.linkLibCpp();  // Link C++ standard library

// Add C++ source files
exe.addCSourceFiles(.{
    .files = &.{
        "src/main.cpp",
        "src/lexer/lexer.cpp",
        "src/parser/parser.cpp",
        // ... all .cpp files
    },
    .flags = &.{
        "-std=c++20",
        "-Wall",
        "-Wextra",
        "-fno-exceptions",  // Optional: disable exceptions
        "-fno-rtti",        // Optional: disable RTTI
    },
});
```

### Makefile updates
```makefile
CXX := clang++
CXXFLAGS := -std=c++20 -Wall -Wextra -O2

release:
	zig build -Doptimize=ReleaseFast --summary all
	
# C++ specific targets
format-cpp:
	clang-format -i src/**/*.cpp include/**/*.hpp
```

---

## Testing Strategy

### 1. Parallel Development
- Keep C code working while migrating
- Tests must pass at every phase
- Use `extern "C"` for C/C++ interop during transition

### 2. Memory Leak Detection
```bash
# Use valgrind/sanitizers
zig build -Doptimize=Debug -Dsanitize=address
$VJ_ARTIFACT_ROOT/bin/vj run test.vj
```

### 3. Regression Tests
- All existing tests must pass
- No performance degradation allowed
- Document any API changes

---

## Performance Considerations

### Potential Wins
1. **Move semantics:** Avoid copies (AST nodes, IR)
2. **std::vector reserve:** Pre-allocate, reduce reallocations
3. **std::string_view:** Zero-copy string handling
4. **Inline methods:** Better optimization

### Potential Losses
1. **Exception overhead:** Use `-fno-exceptions` if needed
2. **RTTI overhead:** Use `-fno-rtti`
3. **std::vector bounds checking:** Use `.data()` in hot paths
4. **Template bloat:** Watch binary size

### Benchmark Critical Paths
```cpp
// Before migration
benchmark("parse_expression", []() {
    // C version
});

// After migration
benchmark("parse_expression_cpp", []() {
    // C++ version
});
```

---

## Risk Mitigation

### Risk 1: Performance regression
**Mitigation:** Benchmark every phase, keep C version until proven

### Risk 2: Binary size increase
**Mitigation:** Use `-fno-exceptions -fno-rtti`, measure with `size` command

### Risk 3: Compile time increase
**Mitigation:** Use forward declarations, minimize template use in headers

### Risk 4: Portability issues
**Mitigation:** Stick to C++20/20 standard features, test on multiple platforms

---

## Timeline

| Phase | Duration | Deliverable |
|-------|----------|-------------|
| 0. Preparation | 1 week | C++ builds successfully |
| 1. Utilities | 2 weeks | std::vector, std::unordered_map working |
| 2. Lexer | 1 week | Lexer as C++ class |
| 3. Parser | 2 weeks | Parser with RAII |
| 4. Semantic | 2 weeks | Semantic analyzer in C++ |
| 5. IR Builder | 2 weeks | IR generation in C++ |
| 6. VM & Runtime | 2 weeks | VM and GC in C++ |
| 7. Module System | 1 week | Module loading in C++ |
| 8. Main & REPL | 1 week | Entry points in C++ |
| **Total** | **14 weeks** | Fully C++ codebase |

---

## Success Criteria

1. ✅ All 500+ tests pass
2. ✅ No memory leaks (valgrind clean)
3. ✅ Performance within 5% of C version
4. ✅ Binary size within 20% of C version
5. ✅ Code is more maintainable (subjective, but important)

---

## Recommended Reading

- "Effective Modern C++" - Scott Meyers
- "C++ Core Guidelines" - Bjarne Stroustrup
- "The C++ Programming Language" (4th ed)
- LLVM Coding Standards (good C++ practices)

---

## Next Steps

1. Review this design with team
2. Run phase 0 experiment (build one .cpp file)
3. Benchmark critical paths in C (baseline)
4. Start phase 1 (utilities) if approved
