# VJ Language C++ Migration - Quick Reference Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## 🚀 Quick Start

### Build and Test
```bash
# First build
zig build

# Run tests
zig build test

# Run the program
$VJ_ARTIFACT_ROOT/bin/vj run hello.vj

# Release build
make release
```

### Code Conventions

#### Naming Rules
| Type | Rule | Example |
|------|------|------|
| Class name | `PascalCase` | `class BinaryExpr` |
| Method | `snake_case` | `void visit_node()` |
| Constant | `UPPER_SNAKE_CASE` | `const int MAX_SIZE = 256;` |
| Variable | `snake_case` | `auto value = ...;` |
| Namespace | `snake_case` | `namespace vj::lexer` |

#### Comment Rules
```cpp
/// Function documentation (Doxygen style)
/// @param name parameter description
/// @return return-value description
void function(const std::string& name);

// Brief comment
int x = 0;

/* Multiline comment
   can span multiple lines
 */
```

---

## 📚 Common Patterns

### 1. Creating and Using Smart Pointers

```cpp
// unique_ptr: exclusive ownership
std::unique_ptr<Parser> parser(new Parser(lexer));
// Or
auto parser = std::make_unique<Parser>(lexer);

// Transfer ownership (move)
void register_parser(std::unique_ptr<Parser> p) {
    parsers.push_back(std::move(p));  // transfer ownership
}

// Access members
parser->parse();
(*parser).parse();
```

### 2. Range-Based Loops

```cpp
// Simple traversal
for (const auto& token : tokens) {
    process(token);
}

// With an index (C++20)
for (size_t i = 0; auto& token : tokens) {
    std::cout << i++ << ": " << token.value << std::endl;
}

// Read-only
for (const Token& token : tokens) {
    print(token);
}
```

### 3. Container Operations

```cpp
std::vector<int> nums = {1, 2, 3};

// Add an element
nums.push_back(4);
nums.insert(nums.end(), {5, 6});

// Remove an element
nums.erase(nums.begin());  // remove the first element
nums.erase(nums.begin() + 2);  // remove by index

// Query
if (std::find(nums.begin(), nums.end(), 3) != nums.end()) {
    std::cout << "Found 3" << std::endl;
}

// Transform
std::vector<std::string> strs;
std::transform(nums.begin(), nums.end(), std::back_inserter(strs),
    [](int n) { return std::to_string(n); });
```

### 4. Error Handling

#### Using Exceptions (Parser/Semantic)
```cpp
try {
    auto ast = parser.parse();
} catch (const ParseException& e) {
    std::cerr << "Parse error at " << e.location() << ": " 
              << e.what() << std::endl;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
}
```

#### Using Result Types (Codegen/VM)
```cpp
Result<IRValue*> result = builder.build_add(left, right);
if (!result.is_ok()) {
    log_error(result.get_error());
    return Result<IRValue*>::error("Failed to generate add instruction");
}
auto value = result.get_value();
```

### 5. Visitor Pattern

```cpp
class MyVisitor : public ASTVisitor {
public:
    void visit(BinaryExpr* node) override {
        // Visit a binary expression.
        node->left->accept(this);
        node->right->accept(this);
    }
    
    void visit(CallExpr* node) override {
        // Visit a call expression.
    }
};

// Usage
MyVisitor visitor;
ast->accept(&visitor);
```

### 6. Building IR Instructions

```cpp
vj::ir::IRBuilder builder(current_block);

// Generate a binary operation.
auto left = builder.build_load(var_x);
auto right = builder.build_load(var_y);
auto result = builder.build_add(left, right);

// Generate a store.
builder.build_store(result, var_sum);

// Generate a branch.
auto cond = builder.build_cmp(var_x, var_y);
builder.build_cond_branch(cond, true_block, false_block);
```

---

## 🔍 Debugging Tips

### Debugging with GDB

```bash
# Build the debug version
make debug

# Start the debugger
gdb $VJ_ARTIFACT_ROOT/bin/vj

# GDB commands
(gdb) break parser.cpp:42      # set a breakpoint
(gdb) run test.vj              # run the program
(gdb) step                      # step into
(gdb) next                      # step over
(gdb) print variable            # print a variable
(gdb) backtrace                 # print the stack
(gdb) continue                  # continue execution
```

### AddressSanitizer

```bash
# AddressSanitizer is enabled in build.zig (DEBUG mode)
make debug

# Run the program and detect memory errors automatically
$VJ_ARTIFACT_ROOT/bin/vj run test.vj

# Example output:
# ERROR: AddressSanitizer: heap-use-after-free on address 0x... at pc ...
```

### Checking for Memory Leaks with Valgrind

```bash
make release

valgrind --leak-check=full \
         --show-leak-kinds=all \
         --track-origins=yes \
         $VJ_ARTIFACT_ROOT/bin/vj run test.vj
```

---

## 📋 Migration Checklist

### Before Migrating a Module

- [ ] Understand every exported function in the module.
- [ ] Draw the module dependency graph.
- [ ] Design the C++ class structure.
- [ ] Prepare test cases.
- [ ] Back up the original C code.

### During Migration

- [ ] Create the `.hpp` header.
- [ ] Create the `.cpp` implementation.
- [ ] Implement the interoperability layer if needed.
- [ ] Update `build.zig`.
- [ ] Check compilation.
- [ ] Pass unit tests.

### After Migration

- [ ] Run the complete test suite.
- [ ] Confirm no benchmark regression.
- [ ] Pass sanitizer checks.
- [ ] Pass code review.
- [ ] Update documentation.
- [ ] Remove the old C code.

---

## 🔗 Common Files and Paths

| File/Directory | Purpose |
|----------|------|
| `build.zig` | Build configuration |
| `include/vj/` | C++ headers |
| `src/utils/arena_interop.cpp`, etc. | C/C++ interoperability (`-Dcpp20_*`) |
| `src/lexer/` | Lexer module |
| `src/parser/` | Parser module |
| `src/semantic/` | Semantic-analysis module |
| `src/ir/` | Intermediate-representation module |
| `src/codegen/` | Code-generation module |
| `src/runtime/` | Runtime module |
| `tests/` | Test code |
| `docs/migration/cpp20/` | C++20 migration documentation |

---

## 💡 Common Pitfalls

### Pitfall 1: Forgetting `std::move`

```cpp
// ❌ Wrong: copy instead of move
auto node = create_node();
children.push_back(node);  // copy

// ✅ Correct: move
children.push_back(std::move(node));
```

### Pitfall 2: Dangling Pointers

```cpp
// ❌ Wrong
std::unique_ptr<Node> node(new Node());
Node* raw = node.get();
delete node.release();  // ← manual delete is unnecessary
use(raw);  // dangling pointer

// ✅ Correct
auto node = std::make_unique<Node>();
use(node.get());
// node is destroyed automatically
```

### Pitfall 3: Exceptions in Destructors

```cpp
// ❌ Wrong: destructor throws
~Parser() {
    throw std::runtime_error("Cleanup failed");  // dangerous!
}

// ✅ Correct: destructor does not throw
~Parser() noexcept {
    // Cleanup code
}
```

### Pitfall 4: Forgetting `#pragma once`

```cpp
// ❌ Error-prone
#ifndef VJ_PARSER_HPP
#define VJ_PARSER_HPP
// ...
#endif

// ✅ More concise
#pragma once
// ...
```

### Pitfall 5: C/C++ Linkage Confusion

```cpp
// ❌ Wrong: C code cannot call a C++ class
void process(Parser* p) {  // ← cannot be called from C
    p->parse();
}

// ✅ Correct: wrapper
extern "C" {
void cpp_parse(void* parser_handle) {
    auto p = static_cast<Parser*>(parser_handle);
    p->parse();
}
}
```

---

## 📊 Performance Optimization Tips

### Avoid Unnecessary Copies

```cpp
// ❌ Inefficient
void process(std::vector<Token> tokens) {
    // tokens are copied
}

// ✅ Efficient: use a reference
void process(const std::vector<Token>& tokens) {
    // tokens are referenced; no copy
}
```

### Preallocate Containers

```cpp
// ❌ Inefficient: frequent reallocations
std::vector<IRInstruction*> instrs;
for (int i = 0; i < 10000; ++i) {
    instrs.push_back(create_instruction());  // repeated reallocations
}

// ✅ Efficient: preallocate
std::vector<IRInstruction*> instrs;
instrs.reserve(10000);  // one allocation
for (int i = 0; i < 10000; ++i) {
    instrs.push_back(create_instruction());  // no reallocation
}
```

### Use `std::move`

```cpp
// ❌ Inefficient: copy
std::string get_name() {
    std::string name = "variable";
    return name;  // copy
}

// ✅ Efficient: move (RVO/NRVO)
std::string get_name() {
    std::string name = "variable";
    return std::move(name);  // move
}
```

---

## 📞 Getting Help

### Documentation
- [Design-pattern guide](../../design/design-patterns-guide.md)
- [C++ features guide](cpp-features-guide.md)
- [Migration steps](cpp-migration-steps.md)
- [Build system](build-system-guide.md)
- [Architecture decisions](../../design/architecture-decisions.md)

### Tools
- Build: `zig build`
- Test: `zig build test`
- Format: `make format`
- Lint: `make lint`

### Common Command Reference

```bash
# Build
make debug          # debug build
make release        # release build

# Test
make test           # run all tests
make check          # full verification (tests + lint)

# Clean
make clean          # remove build artifacts

# Code quality
make format         # format automatically
make lint           # run the linter
```

---

## 🎯 Workflow Example

### Scenario: Migrating the Utils Module

```bash
# 1. Create a plan
cat > docs/migration/cpp20/utils-migration.md << 'EOF'
# Utils module migration

## Tasks
- [ ] Analyze utils/vector.c
- [ ] Implement include/vj/utils/vector.hpp
- [ ] Implement src/utils/vector.cpp
- [ ] Update build.zig
- [ ] Run tests
EOF

# 2. Create source files
touch include/vj/utils/vector.hpp
touch src/utils/vector.cpp

# 3. Edit files
# ... implement the code ...

# 4. Compile
zig build

# 5. Test
zig build test -- test-utils

# 6. Benchmark
make benchmark

# 7. Code review
git diff src/utils/ include/vj/utils/

# 8. Commit
git add -A
git commit -m "refactor: migrate utils module to C++"
```

---

## 📈 Progress-Tracking Template

Use the following template to track weekly progress:

```markdown
## Week X Progress Report

### Completed
- [x] Utils module migration (80%)
  - [x] vector.hpp implementation
  - [x] hashtable.hpp design
  - [ ] string.cpp implementation
- [x] Parser base-class design

### In Progress
- [ ] Complete Lexer implementation (40%)

### Blocked
- [ ] Compiler version does not support C++20 (compiler upgrade required)

### Next Week's Plan
- [ ] Complete Lexer implementation
- [ ] Start Parser migration
- [ ] Run performance benchmarks

### Metrics
- Lines of code: +1,200 C++ lines
- Test pass rate: 98% (232/233 passed)
- Compile time: +15% (acceptable)
- Binary size: +8% (expected)
```

---

## 🎓 Learning Resources

### C++20 Learning
- https://en.cppreference.com/ - C++ standard-library documentation
- https://isocpp.org/std/the-standard - C++ standard
- Scott Meyers, *Effective Modern C++*

### Design Patterns
- *Design Patterns: Elements of Reusable Object-Oriented Software*
- https://refactoring.guru/design-patterns

### VJ Language
- Repository documentation: `docs/`
- Architecture overview: `docs/design/architecture-overview.md`
- Design documentation: `docs/design/`
