# VJ Language C++ Migration - Detailed Design-Pattern Guide

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## 1️⃣ Visitor Pattern - AST Traversal and Processing

**Scenario**: The VJ compiler performs many operations on the AST (type checking, code generation, formatting, static analysis, and more).

### Problems in the Current C Implementation
```c
// Current approach: many switches and function pointers
void process_ast(ASTNode* node) {
    switch (node->type) {
        case AST_BINARY_EXPR:
            handle_binary((BinaryExpr*)node);
            break;
        case AST_CALL_EXPR:
            handle_call((CallExpr*)node);
            break;
        // ... 50+ case branches
    }
}

// Adding a new operation requires changing every processing function.
// Extending for a new node type is difficult.
```

### C++ Visitor Pattern Implementation

```cpp
// include/vj/parser/visitor.hpp
namespace vj::parser {

class ASTVisitor {
public:
    virtual ~ASTVisitor() = default;
    
    // Visit each node type.
    virtual void visit(BinaryExpr* node) = 0;
    virtual void visit(UnaryExpr* node) = 0;
    virtual void visit(CallExpr* node) = 0;
    virtual void visit(IfStmt* node) = 0;
    virtual void visit(WhileStmt* node) = 0;
    virtual void visit(FunctionDecl* node) = 0;
    virtual void visit(VarDecl* node) = 0;
    // ... more node types
};

// AST base class
class ASTNode {
public:
    virtual ~ASTNode() = default;
    virtual void accept(ASTVisitor* visitor) = 0;
    virtual std::string to_string() const = 0;
};

// Concrete node implementation
class BinaryExpr : public ASTNode {
    TokenType op;
    std::unique_ptr<ASTExpr> left;
    std::unique_ptr<ASTExpr> right;
    
public:
    void accept(ASTVisitor* visitor) override {
        visitor->visit(this);
    }
    
    std::string to_string() const override {
        return "BinaryExpr(...)";
    }
};

}  // namespace vj::parser
```

### Concrete Visitor Examples

#### 1. **TypeChecker Visitor** (type checking)

```cpp
// include/vj/semantic/type_checker.hpp
namespace vj::semantic {

class TypeChecker : public ASTVisitor {
    SymbolTable* symbols;
    std::map<ASTNode*, Type*> node_types;  // annotations
    std::vector<Error> errors;
    
public:
    TypeChecker(SymbolTable* syms) : symbols(syms) {}
    
    void visit(BinaryExpr* node) override {
        // Recursively visit child nodes.
        node->left->accept(this);
        node->right->accept(this);
        
        // Get operand types.
        Type* left_type = get_node_type(node->left);
        Type* right_type = get_node_type(node->right);
        
        // Check whether the operation is valid.
        Type* result_type = check_binary_op(node->op, left_type, right_type);
        
        if (!result_type) {
            errors.push_back(Error("Type mismatch", node->location()));
        } else {
            node_types[node] = result_type;
        }
    }
    
    void visit(CallExpr* node) override {
        // Check that the function exists.
        Symbol* func_sym = symbols->lookup(node->function_name());
        if (!func_sym) {
            errors.push_back(Error("Undefined function", node->location()));
            return;
        }
        
        // Check parameter types.
        FunctionType* func_type = cast<FunctionType>(func_sym->type());
        
        for (size_t i = 0; i < node->args.size(); ++i) {
            node->args[i]->accept(this);
            Type* arg_type = get_node_type(node->args[i]);
            Type* param_type = func_type->param_types[i];
            
            if (!is_compatible(arg_type, param_type)) {
                errors.push_back(Error("Argument type mismatch", node->location()));
            }
        }
        
        node_types[node] = func_type->return_type();
    }
    
    void visit(IfStmt* node) override {
        node->condition->accept(this);
        Type* cond_type = get_node_type(node->condition);
        
        if (!is_bool(cond_type)) {
            errors.push_back(Error("Condition must be boolean", node->location()));
        }
        
        node->then_block->accept(this);
        if (node->else_block) {
            node->else_block->accept(this);
        }
    }
    
    // ... visit methods for other nodes
    
    std::vector<Error> get_errors() const { return errors; }
    Type* get_node_type(ASTNode* node) const {
        auto it = node_types.find(node);
        return it != node_types.end() ? it->second : nullptr;
    }
};

}  // namespace vj::semantic
```

#### 2. **CodeGenerator Visitor** (code generation)

```cpp
// include/vj/codegen/code_generator.hpp
namespace vj::codegen {

class CodeGenerator : public ASTVisitor {
    IRBuilder* ir_builder;
    std::map<std::string, IRValue*> var_slots;  // variable -> IR value mapping
    
public:
    CodeGenerator(IRBuilder* builder) : ir_builder(builder) {}
    
    void visit(BinaryExpr* node) override {
        // Recursively generate code for both operands.
        node->left->accept(this);
        IRValue* left_val = last_value;
        
        node->right->accept(this);
        IRValue* right_val = last_value;
        
        // Generate the corresponding IR instruction.
        IROpcode op = translate_op(node->op);
        last_value = ir_builder->build_binary(op, left_val, right_val);
    }
    
    void visit(VarDecl* node) override {
        IRValue* var = ir_builder->build_alloca(node->type, node->name);
        var_slots[node->name] = var;
    }
    
    void visit(CallExpr* node) override {
        std::vector<IRValue*> args;
        for (auto& arg : node->args) {
            arg->accept(this);
            args.push_back(last_value);
        }
        
        IRValue* func = ir_builder->get_function(node->function_name());
        last_value = ir_builder->build_call(func, args);
    }
    
    // ... processing for other nodes
    
private:
    IRValue* last_value = nullptr;
};

}  // namespace vj::codegen
```

#### 3. **Formatter Visitor** (code formatting)

```cpp
// include/vj/format/formatter.hpp
namespace vj::format {

class Formatter : public ASTVisitor {
    std::stringstream output;
    int indent_level = 0;
    
public:
    void visit(BinaryExpr* node) override {
        output << "(";
        node->left->accept(this);
        output << " " << op_to_string(node->op) << " ";
        node->right->accept(this);
        output << ")";
    }
    
    void visit(IfStmt* node) override {
        emit_indent();
        output << "if (";
        node->condition->accept(this);
        output << ") {\n";
        
        indent_level++;
        node->then_block->accept(this);
        indent_level--;
        
        emit_indent();
        output << "}\n";
        
        if (node->else_block) {
            emit_indent();
            output << "else {\n";
            indent_level++;
            node->else_block->accept(this);
            indent_level--;
            emit_indent();
            output << "}\n";
        }
    }
    
    std::string get_output() const { return output.str(); }
    
private:
    void emit_indent() {
        for (int i = 0; i < indent_level; ++i) {
            output << "  ";
        }
    }
};

}  // namespace vj::format
```

### Advantages
- ✅ **Open/closed principle**: add new visitors without modifying AST classes.
- ✅ **Single responsibility**: each visitor focuses on one operation.
- ✅ **Easy extension**: a new AST node only needs corresponding visit methods.
- ✅ **Decoupling**: AST structure is separated from operations.

---

## 2️⃣ Strategy Pattern - Code-Generation Backends

**Scenario**: VJ supports multiple code-generation backends (bytecode, native code, and more).

### Implementation

```cpp
// include/vj/codegen/emitter.hpp
namespace vj::codegen {

// Strategy base class
class Emitter {
public:
    virtual ~Emitter() = default;
    
    virtual void begin_function(const IRFunction* func) = 0;
    virtual void emit_instruction(const IRInstruction* inst) = 0;
    virtual void end_function() = 0;
    
    virtual std::vector<uint8_t> get_result() const = 0;
    virtual std::string get_output_format() const = 0;
};

// Concrete strategy 1: bytecode
class BytecodeEmitter : public Emitter {
    std::vector<uint8_t> bytecode;
    std::vector<std::string> constants;
    
public:
    void begin_function(const IRFunction* func) override {
        // Initialize function bytecode generation.
    }
    
    void emit_instruction(const IRInstruction* inst) override {
        switch (inst->opcode) {
            case IR_ADD:
                bytecode.push_back(BC_ADD);
                break;
            case IR_LOAD:
                bytecode.push_back(BC_LOAD);
                // Encode operands...
                break;
            // ... other instructions
        }
    }
    
    void end_function() override {
        bytecode.push_back(BC_RETURN);
    }
    
    std::vector<uint8_t> get_result() const override {
        return bytecode;
    }
    
    std::string get_output_format() const override {
        return "bytecode";
    }
};

// Concrete strategy 2: native x86-64 code
class NativeEmitter : public Emitter {
    std::vector<uint8_t> machine_code;
    int stack_offset = 0;
    
public:
    void begin_function(const IRFunction* func) override {
        // Generate the function prologue.
        machine_code.push_back(0x55);  // push rbp
        machine_code.push_back(0x48);  // mov rsp, rbp
        machine_code.push_back(0x89);
        machine_code.push_back(0xe5);
    }
    
    void emit_instruction(const IRInstruction* inst) override {
        switch (inst->opcode) {
            case IR_ADD: {
                // mov rax, [rsp]
                // mov rbx, [rsp + 8]
                // add rax, rbx
                // mov [rsp], rax
                generate_native_add();
                break;
            }
            // ... native generation for other instructions
        }
    }
    
    void end_function() override {
        // Generate the function epilogue.
        machine_code.push_back(0x5d);  // pop rbp
        machine_code.push_back(0xc3);  // ret
    }
    
    std::vector<uint8_t> get_result() const override {
        return machine_code;
    }
    
    std::string get_output_format() const override {
        return "x86-64";
    }
    
private:
    void generate_native_add() {
        // Generate a concrete x86-64 ADD instruction.
    }
};

// Factory class
class EmitterFactory {
public:
    static std::unique_ptr<Emitter> create(const std::string& format) {
        if (format == "bytecode") {
            return std::make_unique<BytecodeEmitter>();
        } else if (format == "x86-64") {
            return std::make_unique<NativeEmitter>();
        }
        throw std::invalid_argument("Unknown emitter format: " + format);
    }
};

// Usage example
class Compiler {
    std::unique_ptr<Emitter> emitter;
    
public:
    Compiler(const std::string& output_format) {
        emitter = EmitterFactory::create(output_format);
    }
    
    std::vector<uint8_t> compile(const IRModule& ir_module) {
        for (const auto& func : ir_module.functions) {
            emitter->begin_function(&func);
            for (const auto& inst : func.instructions) {
                emitter->emit_instruction(&inst);
            }
            emitter->end_function();
        }
        return emitter->get_result();
    }
};

}  // namespace vj::codegen
```

### Advantages
- ✅ **Runtime selection**: choose the output format at compile time.
- ✅ **Easy backend addition**: inherit from `Emitter` to implement a new backend.
- ✅ **Independent testing**: each backend can be tested independently.
- ✅ **Multiple backends**: one IR can generate multiple code formats.

---

## 3️⃣ Builder Pattern - IR Construction

**Scenario**: Constructing complex IR instruction sequences.

### Problem: Complex Construction in C

```c
// Existing C approach
IRInstruction* inst = ir_inst_create(IR_BINARY_OP);
ir_inst_set_opcode(inst, IR_ADD);
IRValue* left_operand = ir_value_create_register(0);
IRValue* right_operand = ir_value_create_register(1);
ir_inst_add_operand(inst, left_operand);
ir_inst_add_operand(inst, right_operand);
IRValue* result = ir_value_create_register(2);
ir_inst_set_result(inst, result);
ir_block_append_inst(current_block, inst);
// ... verbose and error-prone
```

### C++ Builder Pattern

```cpp
// include/vj/ir/builder.hpp
namespace vj::ir {

class IRBuilder {
    IRBasicBlock* current_block;
    int next_reg_id = 0;
    
public:
    explicit IRBuilder(IRBasicBlock* block) : current_block(block) {}
    
    // Chained calls (fluent interface)
    IRValue* build_add(IRValue* left, IRValue* right) {
        auto inst = std::make_unique<IRInstruction>();
        inst->opcode = IR_ADD;
        inst->operands.push_back(left);
        inst->operands.push_back(right);
        
        auto result = std::make_unique<RegisterValue>(next_reg_id++);
        inst->result = result.get();
        
        current_block->append(std::move(inst));
        return result.get();
    }
    
    IRValue* build_mul(IRValue* left, IRValue* right) {
        return build_binary(IR_MUL, left, right);
    }
    
    IRValue* build_load(IRValue* address) {
        auto inst = std::make_unique<IRInstruction>();
        inst->opcode = IR_LOAD;
        inst->operands.push_back(address);
        
        auto result = std::make_unique<RegisterValue>(next_reg_id++);
        inst->result = result.get();
        
        current_block->append(std::move(inst));
        return result.get();
    }
    
    void build_store(IRValue* value, IRValue* address) {
        auto inst = std::make_unique<IRInstruction>();
        inst->opcode = IR_STORE;
        inst->operands.push_back(value);
        inst->operands.push_back(address);
        
        current_block->append(std::move(inst));
    }
    
    void build_branch(IRBasicBlock* target) {
        auto inst = std::make_unique<IRInstruction>();
        inst->opcode = IR_BR;
        inst->targets.push_back(target);
        
        current_block->append(std::move(inst));
    }
    
    void build_cond_branch(IRValue* cond, 
                          IRBasicBlock* true_target,
                          IRBasicBlock* false_target) {
        auto inst = std::make_unique<IRInstruction>();
        inst->opcode = IR_BR_COND;
        inst->operands.push_back(cond);
        inst->targets.push_back(true_target);
        inst->targets.push_back(false_target);
        
        current_block->append(std::move(inst));
    }
    
    // Set the current block.
    void set_insert_point(IRBasicBlock* block) {
        current_block = block;
    }
};

// Usage example
void generate_add_function(IRBuilder& builder) {
    // Generate x = a + b * c.
    auto* param_a = create_param("a");
    auto* param_b = create_param("b");
    auto* param_c = create_param("c");
    
    auto* temp1 = builder.build_mul(param_b, param_c);
    auto* result = builder.build_add(param_a, temp1);
    
    builder.build_return(result);
}

}  // namespace vj::ir
```

### Advantages
- ✅ **Chained calls**: readable code.
- ✅ **Safety**: type checking.
- ✅ **Flexibility**: supports complex construction sequences.
- ✅ **Maintainability**: centralized construction logic.

---

## 4️⃣ Factory Pattern - Object Creation

### IR Value Factory

```cpp
// include/vj/ir/value_factory.hpp
namespace vj::ir {

class ValueFactory {
    int next_reg_id = 0;
    
public:
    std::unique_ptr<IRValue> create_register(IRType* type) {
        return std::make_unique<RegisterValue>(next_reg_id++, type);
    }
    
    std::unique_ptr<IRValue> create_global(const std::string& name, IRType* type) {
        return std::make_unique<GlobalValue>(name, type);
    }
    
    std::unique_ptr<IRValue> create_constant(int64_t value) {
        return std::make_unique<ConstantValue>(value);
    }
    
    std::unique_ptr<IRValue> create_function(const std::string& name, 
                                            IRType* func_type) {
        return std::make_unique<FunctionValue>(name, func_type);
    }
};

}  // namespace vj::ir
```

---

## 5️⃣ Singleton Pattern - Global Resources

```cpp
// include/vj/runtime/runtime.hpp
namespace vj::runtime {

class Runtime {
    static Runtime* instance;
    
    MemoryAllocator allocator;
    GarbageCollector gc;
    SymbolTable global_symbols;
    std::vector<Module*> loaded_modules;
    
    // Private constructor.
    Runtime() {}
    
public:
    // Disable copying.
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
    
    // Get the singleton.
    static Runtime& get_instance() {
        if (!instance) {
            instance = new Runtime();
        }
        return instance;
    }
    
    MemoryAllocator& get_allocator() { return allocator; }
    GarbageCollector& get_gc() { return gc; }
    
    void load_module(const std::string& path) {
        auto module = std::make_unique<Module>(path);
        loaded_modules.push_back(module.get());
        // ...
    }
    
    void shutdown() {
        loaded_modules.clear();
        gc.collect();  // Final garbage collection.
    }
};

}  // namespace vj::runtime

// Usage
auto& runtime = vj::runtime::Runtime::get_instance();
auto& gc = runtime.get_gc();
```

---

## 6️⃣ Template Method Pattern - Optimization Passes

```cpp
// include/vj/ir/optimization.hpp
namespace vj::ir {

class OptimizationPass {
public:
    virtual ~OptimizationPass() = default;
    
    // Template Method
    void run(IRModule& module) {
        on_before_pass(&module);
        
        for (auto& func : module.functions) {
            optimize_function(&func);
        }
        
        on_after_pass(&module);
    }
    
    virtual std::string get_name() const = 0;
    
protected:
    // Subclasses implement these methods.
    virtual void optimize_function(IRFunction* func) = 0;
    
    virtual void on_before_pass(IRModule* module) {}
    virtual void on_after_pass(IRModule* module) {}
};

// Concrete pass 1: constant folding
class ConstantFoldingPass : public OptimizationPass {
    std::string get_name() const override {
        return "ConstantFolding";
    }
    
protected:
    void optimize_function(IRFunction* func) override {
        for (auto& block : func->blocks) {
            for (auto& inst : block.instructions) {
                if (auto* binary = dynamic_cast<BinaryInstruction*>(inst.get())) {
                    auto* left_const = dynamic_cast<ConstantValue*>(binary->left);
                    auto* right_const = dynamic_cast<ConstantValue*>(binary->right);
                    
                    if (left_const && right_const) {
                        // Compute at compile time.
                        int64_t result = compute(binary->op, 
                                               left_const->value,
                                               right_const->value);
                        
                        // Replace with a constant.
                        binary->result = std::make_unique<ConstantValue>(result);
                    }
                }
            }
        }
    }
};

// Concrete pass 2: dead-code elimination
class DeadCodeEliminationPass : public OptimizationPass {
    std::string get_name() const override {
        return "DeadCodeElimination";
    }
    
protected:
    void optimize_function(IRFunction* func) override {
        // Mark live instructions.
        std::set<IRInstruction*> live_instrs;
        mark_live_instructions(func, live_instrs);
        
        // Remove dead instructions.
        for (auto& block : func->blocks) {
            auto& instrs = block.instructions;
            instrs.erase(
                std::remove_if(instrs.begin(), instrs.end(),
                    [&live_instrs](const auto& inst) {
                        return live_instrs.find(inst.get()) == live_instrs.end();
                    }),
                instrs.end()
            );
        }
    }
    
private:
    void mark_live_instructions(IRFunction* func, 
                               std::set<IRInstruction*>& live) {
        // Use DFS to mark all reachable instructions.
        // ...
    }
};

// Pass Manager
class PassManager {
    std::vector<std::unique_ptr<OptimizationPass>> passes;
    
public:
    void add_pass(std::unique_ptr<OptimizationPass> pass) {
        passes.push_back(std::move(pass));
    }
    
    void run_all(IRModule& module) {
        for (auto& pass : passes) {
            std::cout << "Running pass: " << pass->get_name() << std::endl;
            pass->run(module);
        }
    }
};

}  // namespace vj::ir
```

---

## Design-Pattern Summary

| Pattern | Location | Purpose | Benefit |
|------|------|------|------|
| **Visitor** | Parser/Semantic/Codegen | AST traversal | Separate operations from structure |
| **Strategy** | Codegen | Multiple backends | Pluggable backends |
| **Builder** | IR construction | Complex instruction sequences | Chained calls and type safety |
| **Factory** | Object creation | Unified creation | Easy extension |
| **Singleton** | Runtime, GC, Allocator | Global resources | Resource uniqueness |
| **Template Method** | Optimization passes | Pass framework | Code reuse |
| **Decorator** | Runtime checks | Feature enhancement | Non-invasive extension |
| **Command** | CLI tools | Command handling | Parameterization |

---

## SOLID Principle Mapping

| Principle | VJ application | Implementation |
|------|--------|--------|
| **S**ingle Responsibility | One responsibility per class | Separate Parser, TypeChecker, and CodeGenerator |
| **O**pen/Closed | Open to extension | Visitor implementations and Strategy base classes |
| **L**iskov Substitution | Derived types substitute for base types | Emitter subclasses are interchangeable |
| **I**nterface Segregation | Small interfaces | Multiple focused visitors instead of one huge interface |
| **D**ependency Inversion | Depend on abstractions | Inject IRBuilder, SymbolTable, and related abstractions |
