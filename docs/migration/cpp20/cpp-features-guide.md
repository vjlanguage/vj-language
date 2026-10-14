# VJ Language C++ Migration - Modern C++ Features Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

## 1️⃣ Memory Management: From Manual to Automatic

### Problem: Manual Memory Management in C

```c
// Existing C code
ASTNode* node = malloc(sizeof(ASTNode));
node->left = malloc(sizeof(ASTNode));
node->right = malloc(sizeof(ASTNode));

// Process...

// Manual release (easy to forget or leave incomplete)
free_ast_tree(node);  // requires recursive release
```

### C++ RAII + Smart Pointers

```cpp
// C++ approach - automatic lifetime management
namespace vj::parser {

class ASTNode {
public:
    std::unique_ptr<ASTNode> left;   // exclusive ownership
    std::unique_ptr<ASTNode> right;
    // Destructor is called automatically; no manual free is needed.
    ~ASTNode() = default;
};

void parse_expression() {
    auto node = std::make_unique<BinaryExpr>();
    node->left = std::make_unique<BinaryExpr>();
    node->right = std::make_unique<BinaryExpr>();
    
    // All nodes are released automatically when the function ends.
    // No manual free is needed.
} // automatic destruction; all unique_ptr values are released

}
```

### Smart-Pointer Use Cases

#### 1. **`std::unique_ptr<T>` - Exclusive Ownership**

```cpp
// ✅ Use case: a parent node owns its child nodes.
class ASTNode {
    std::unique_ptr<ASTNode> parent;      // single owner
    std::vector<std::unique_ptr<ASTNode>> children;
};

// ✅ Objects returned from functions.
std::unique_ptr<IRFunction> create_function() {
    return std::make_unique<IRFunction>();
}

// ✅ Move semantics.
void register_function(std::unique_ptr<IRFunction> func) {
    functions.push_back(std::move(func));
}
```

#### 2. **`std::shared_ptr<T>` - Shared Ownership**

```cpp
// ✅ Multiple owners (relatively uncommon).
class IRValue {
    std::shared_ptr<IRType> type;  // multiple values share a type definition
};

// ⚠️ Avoid excessive shared_ptr use (it introduces overhead).
```

#### 3. **References vs Pointers vs Smart Pointers**

```cpp
// Conventions:
class IRBuilder {
    // Non-owning and must be valid: use a raw pointer or reference.
    void emit(IRInstruction* inst);
    void set_insert_point(IRBasicBlock& block);
    
    // Owning and exclusive: use unique_ptr.
    std::unique_ptr<IRInstruction> build_add(IRValue* left, IRValue* right);
    
    // Owning and shared: use shared_ptr (rare).
    std::shared_ptr<IRType> get_shared_type();
};
```

---

## 2️⃣ Containers and STL Algorithms

### Replacing C vector/hashtable Implementations

#### 1. **Dynamic Array: `std::vector<T>`**

```cpp
// C approach: manual growth
typedef struct {
    int* data;
    size_t size;
    size_t capacity;
} Vector;

Vector* vec_create() {
    Vector* v = malloc(sizeof(Vector));
    v->data = malloc(16 * sizeof(int));
    v->size = 0;
    v->capacity = 16;
    return v;
}

void vec_push(Vector* v, int val) {
    if (v->size == v->capacity) {
        v->capacity *= 2;
        v->data = realloc(v->data, v->capacity * sizeof(int));
    }
    v->data[v->size++] = val;
}

// C++ approach: automatic management
std::vector<int> vec;
vec.push_back(42);  // grows automatically
```

#### 2. **Hash Table: `std::unordered_map<K, V>`**

```cpp
// C approach: hand-written hash function
typedef struct {
    char* key;
    IRValue* value;
} HashEntry;

// ... hand-written hash-table implementation

// C++ approach: ready to use
namespace vj::ir {

class VariableEnvironment {
    std::unordered_map<std::string, IRValue*> variables;
    
public:
    void declare(const std::string& name, IRValue* value) {
        variables[name] = value;
    }
    
    IRValue* lookup(const std::string& name) const {
        auto it = variables.find(name);
        return it != variables.end() ? it->second : nullptr;
    }
    
    bool contains(const std::string& name) const {
        return variables.count(name) > 0;
    }
};

}
```

#### 3. **Sets: `std::set<T>` / `std::unordered_set<T>`**

```cpp
// Type set
std::set<IRType*> reachable_types;

// Visited nodes
std::unordered_set<ASTNode*> visited;

// Lookup and deduplication
if (visited.find(node) == visited.end()) {
    visited.insert(node);
    // Process unvisited nodes.
}
```

#### 4. **Ordered Map: `std::map<K, V>`**

```cpp
// C approach: array plus binary search
// C++ approach: automatic ordering
std::map<int, std::string> error_messages;
error_messages[1001] = "Type mismatch";
error_messages[1002] = "Undefined variable";
// ... automatically ordered by key
```

### STL Algorithm Examples

```cpp
namespace vj::ir {

class OptimizationPipeline {
    std::vector<std::unique_ptr<OptimizationPass>> passes;
    
public:
    void run(IRModule& module) {
        // Sort passes by name (deterministic output).
        std::sort(passes.begin(), passes.end(),
            [](const auto& a, const auto& b) {
                return a->get_name() < b->get_name();
            });
        
        // Run all passes.
        for (auto& pass : passes) {
            pass->run(module);
        }
    }
    
    std::vector<std::string> get_pass_names() const {
        std::vector<std::string> names;
        
        // Transform: pass object -> name.
        std::transform(passes.begin(), passes.end(),
            std::back_inserter(names),
            [](const auto& pass) { return pass->get_name(); });
        
        return names;
    }
};

// Remove unused functions from IRModule.
void cleanup_module(IRModule& module) {
    // Mark used functions.
    std::unordered_set<IRFunction*> used_functions;
    for (auto& func : module.functions) {
        for (auto& inst : func.instructions) {
            if (auto* call = dynamic_cast<CallInstruction*>(inst.get())) {
                used_functions.insert(call->callee);
            }
        }
    }
    
    // Remove unused functions.
    module.functions.erase(
        std::remove_if(module.functions.begin(), module.functions.end(),
            [&used_functions](const auto& func) {
                return used_functions.find(func.get()) == used_functions.end()
                    && func->name != "main";  // keep main
            }),
        module.functions.end()
    );
}

}
```

---

## 3️⃣ Iterators and Range-Based Loops

### C++11 Range-Based Loops vs C

```cpp
namespace vj::codegen {

// C approach: manual indexing
for (size_t i = 0; i < module->func_count; ++i) {
    IRFunction* func = module->functions[i];
    emit_function(func);
}

// C++ range-based loop: more concise
for (const auto& func : module->functions) {
    emit_function(func.get());
}

// C++ indexed range-based loop
for (size_t i = 0; auto& func : module->functions) {
    std::cout << "Function " << i++ << ": " << func->name << std::endl;
}

// Read-only iteration
for (const IRValue* value : values) {
    print_value(value);
}

}
```

---

## 4️⃣ String Handling: `std::string`

### C String Problems vs C++

```cpp
namespace vj::parser {

// ❌ C problem: buffer-overflow risk
char buffer[256];
strcpy(buffer, very_long_string);  // may overflow

// ✅ C++ approach: automatic management
std::string str = very_long_string;  // allocates automatically

// String operations
class Identifier {
    std::string name;
    
public:
    explicit Identifier(std::string n) : name(std::move(n)) {}
    
    std::string get_qualified_name(const std::string& prefix) const {
        return prefix + "::" + name;
    }
    
    bool starts_with(const std::string& prefix) const {
        return name.find(prefix) == 0;
    }
};

// String construction
std::string format_error(int line, const std::string& message) {
    return "Error at line " + std::to_string(line) + ": " + message;
}

}
```

---

## 5️⃣ Exceptions vs Error Codes

### Error Handling in C

```c
// C approach: return an error code
int parse_file(const char* path, ASTNode** out) {
    FILE* f = fopen(path, "r");
    if (!f) return ERROR_FILE_NOT_FOUND;
    
    ASTNode* root = parse_tokens(f, &error_code);
    if (error_code != 0) {
        fclose(f);
        return error_code;
    }
    
    *out = root;
    return SUCCESS;
}

// The return value must be checked by the caller.
ASTNode* root;
int err = parse_file("main.vj", &root);
if (err != SUCCESS) {
    handle_error(err);
    return;
}
process(root);
```

### Two C++ Approaches

#### Approach 1: Exceptions (compiler front end)

```cpp
namespace vj::parser {

class ParseException : public std::exception {
    std::string message;
    int line, column;
    
public:
    ParseException(const std::string& msg, int l, int c)
        : message(msg), line(l), column(c) {}
    
    const char* what() const noexcept override {
        return message.c_str();
    }
    
    int get_line() const { return line; }
    int get_column() const { return column; }
};

std::unique_ptr<ASTNode> parse_file(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        throw ParseException("Cannot open file: " + path, 0, 0);
    }
    
    auto tokens = tokenize(file);
    if (tokens.empty()) {
        throw ParseException("Empty file", 1, 0);
    }
    
    return parse_tokens(tokens);  // may throw
}

// Usage
try {
    auto ast = parse_file("main.vj");
    process(ast.get());
} catch (const ParseException& e) {
    std::cerr << "Parse error at line " << e.get_line() << ": " 
              << e.what() << std::endl;
}

}
```

#### Approach 2: Result Types (performance-critical VM)

```cpp
namespace vj::runtime {

// Templated result type
template<typename T>
class Result {
    std::variant<T, std::string> data;  // success value or error message
    
public:
    static Result success(T value) {
        Result r;
        r.data = value;
        return r;
    }
    
    static Result error(const std::string& msg) {
        Result r;
        r.data = msg;
        return r;
    }
    
    bool is_ok() const {
        return std::holds_alternative<T>(data);
    }
    
    T get_value() const {
        return std::get<T>(data);
    }
    
    std::string get_error() const {
        return std::get<std::string>(data);
    }
    
    // Chained-call support
    template<typename F>
    Result flat_map(F fn) const {
        if (!is_ok()) {
            return error(get_error());
        }
        return fn(get_value());
    }
};

// Usage: exception-free error handling
Result<IRValue*> evaluate(const IRInstruction* inst) {
    auto left_result = evaluate_operand(inst->left);
    if (!left_result.is_ok()) {
        return Result<IRValue*>::error(left_result.get_error());
    }
    
    auto right_result = evaluate_operand(inst->right);
    if (!right_result.is_ok()) {
        return Result<IRValue*>::error(right_result.get_error());
    }
    
    auto result = compute(left_result.get_value(), 
                         right_result.get_value(),
                         inst->op);
    return Result<IRValue*>::success(result);
}

}
```

### Recommended Hybrid Strategy

| Module | Error-handling approach | Rationale |
|------|-----------|------|
| Parser | Exceptions | Few syntax errors; exception model is clear. |
| Semantic | Exceptions | Type errors can accumulate; exceptions simplify reporting. |
| Codegen | Result types | Must handle all kinds of source code. |
| VM | Result types | High performance; avoid exception overhead. |
| Runtime | Result types | Production environment requires predictability. |

---

## 6️⃣ Move Semantics and Perfect Forwarding

### Avoid Unnecessary Copies

```cpp
namespace vj::ir {

// ❌ Inefficient: copy the parameter
void add_instruction(IRInstruction inst) {
    instructions.push_back(inst);  // copy
}

// ✅ Accept an rvalue reference: supports moving
void add_instruction(IRInstruction&& inst) {
    instructions.push_back(std::move(inst));
}

// ✅ Most flexible: perfect forwarding
template<typename Inst>
void add_instruction(Inst&& inst) {
    instructions.push_back(std::forward<Inst>(inst));
}

// Usage
builder.add_instruction(std::make_unique<AddInstruction>(...));  // move; no copy
}
```

### Move Constructor

```cpp
class IRFunction {
    std::string name;
    std::vector<std::unique_ptr<IRInstruction>> instructions;
    
public:
    // Move construction: transfer ownership.
    IRFunction(IRFunction&& other) noexcept
        : name(std::move(other.name)),
          instructions(std::move(other.instructions)) {}
    
    // Disable copying.
    IRFunction(const IRFunction&) = delete;
    IRFunction& operator=(const IRFunction&) = delete;
};
```

---

## 7️⃣ Templates and Generic Programming

### Generic Algorithms

```cpp
namespace vj::ir {

// Generic traversal algorithm
template<typename NodeType, typename Visitor>
void traverse(NodeType* node, Visitor& visitor) {
    if (!node) return;
    
    visitor.visit(node);
    
    for (auto* child : node->children) {
        traverse(child, visitor);
    }
}

// Usage example
TypeChecker checker;
traverse(root, checker);

Formatter formatter;
traverse(root, formatter);

// Generic map function: transform a collection
template<typename InputIt, typename OutputIt, typename Func>
OutputIt transform_copy(InputIt first, InputIt last, OutputIt out, Func fn) {
    return std::transform(first, last, out, fn);
}

// Usage
std::vector<IRValue*> values = ...;
std::vector<IRType*> types;
transform_copy(values.begin(), values.end(),
    std::back_inserter(types),
    [](IRValue* v) { return v->type; });

}
```

### Type Traits

```cpp
namespace vj::ir {

// Check whether this is an IRInstruction subclass.
template<typename T>
struct is_instruction : std::is_base_of<IRInstruction, T> {};

template<typename T>
constexpr bool is_instruction_v = is_instruction<T>::value;

// Accept instruction types only.
template<typename T>
std::enable_if_t<is_instruction_v<T>, void>
process_instruction(T* inst) {
    // Process the instruction.
}

}
```

---

## 8️⃣ Constant Expressions (`constexpr`)

```cpp
namespace vj::ir {

// Compute at compile time.
constexpr int get_max_registers() { return 256; }
constexpr int get_max_locals() { return 65536; }

// Compile-time magic number
constexpr uint8_t MAGIC_BYTECODE = 0xVJ;
constexpr uint16_t VERSION = 0x0100;

// Compile-time initialization
constexpr std::array<std::string_view, 5> error_messages = {
    "Type mismatch",
    "Undefined variable",
    "Invalid operation",
    "Out of memory",
    "Stack overflow"
};

// Use in the type system.
template<int MaxRegisters>
class RegisterAllocator {
    // ...
};

RegisterAllocator<get_max_registers()> allocator;

}
```

---

## 9️⃣ Type-Safety Enhancements

### `std::optional<T>` - Optional Values

```cpp
namespace vj::semantic {

class SymbolTable {
    std::unordered_map<std::string, Symbol*> symbols;
    
public:
    // Return an optional value (may be absent).
    std::optional<Symbol*> lookup(const std::string& name) const {
        auto it = symbols.find(name);
        if (it != symbols.end()) {
            return it->second;
        }
        return std::nullopt;  // not found
    }
};

// Usage
if (auto symbol = table.lookup("foo")) {
    process_symbol(*symbol);
} else {
    report_undefined("foo");
}

// Chained processing
auto type = table.lookup("x")
    .and_then([](Symbol* s) { return s->type(); })
    .or_else([]() { return default_type(); });

}
```

### `std::variant<T, U, ...>` - Type-Safe Union

```cpp
namespace vj::ir {

// Replace the C union.
using IRValueData = std::variant<
    int64_t,           // ConstantValue
    std::string,       // StringValue
    RegisterId,        // RegisterValue
    VariableRef        // VariableValue
>;

class IRValue {
    IRValueData data;
    IRType* type;
    
public:
    // Type-safe access.
    int64_t get_constant() const {
        return std::get<int64_t>(data);
    }
    
    std::string get_string() const {
        return std::get<std::string>(data);
    }
    
    // Generic access (Visitor pattern).
    void visit(ValueVisitor& v) const {
        std::visit([&v](const auto& val) {
            v.visit(val);
        }, data);
    }
};

}
```

---

## 🔟 Other Modern C++ Highlights

### Use `auto` to Reduce Verbosity

```cpp
// ❌ Verbose
std::unordered_map<std::string, std::unique_ptr<IRFunction>>::iterator it = 
    functions.find("main");

// ✅ Concise
auto it = functions.find("main");

// In a range-based loop
for (auto& [name, func] : functions) {
    std::cout << name << ": " << func->size() << " instructions" << std::endl;
}
```

### Lambda Functions Instead of Function Pointers

```cpp
// C approach: function pointer
typedef int (*Compare)(const void* a, const void* b);

// C++ approach: lambda
auto compare = [](const IRValue* a, const IRValue* b) {
    return a->priority < b->priority;
};

std::sort(values.begin(), values.end(), compare);
```

### Structured Bindings

```cpp
// C++20
auto [name, type, value] = parse_variable_decl(tokens);

// In a map
for (auto& [key, value] : symbol_table) {
    process(key, value);
}
```

---

## C++ Feature Migration Checklist

| Feature | Priority | VJ application |
|------|--------|--------|
| Smart pointers | ⭐⭐⭐ | AST, IR, and ownership management |
| STL containers | ⭐⭐⭐ | Replace custom vector/hash types |
| Exceptions (selective) | ⭐⭐⭐ | Parser/Semantic errors |
| Move semantics | ⭐⭐⭐ | Avoid unnecessary copies |
| Range-based loops | ⭐⭐ | Concise code |
| Templates | ⭐⭐ | Generic algorithms and types |
| Structured bindings | ⭐⭐ | Code readability |
| `std::optional` | ⭐⭐ | Optional return values |
| `std::variant` | ⭐ | Type-safe unions |
