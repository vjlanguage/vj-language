#pragma once

#include "../../src/ir/string_accumulation_analysis.hpp"
#include "../../src/ir/string_accumulation_lowering.hpp"
#include "vj/module.hpp"
#include "vj/compiler_host_identity.hpp"
#include <string>
#include <string_view>

namespace {
struct AccumulationFixture {
    IRModule* module = ir_module_create("accumulation-analysis");
    IRType* text = ir_type_create_primitive(IR_TYPE_STRING);
    IRFunction* function = ir_function_create(module, "collect",
        ir_type_create_function(text, nullptr, 0));
    IRBasicBlock* block = ir_block_create(function, "entry");
    IRInstruction* local = nullptr;
    IRValue* concat = nullptr;
    std::vector<const IRValue*> targets;

    IRInstruction* instruction(IROpcode op, IRType* type = nullptr) {
        auto* inst = ir_inst_create(op, type);
        if (type) {
            inst->result = ir_value_create_register(type, "value");
            inst->result->reg.def = inst;
        }
        ir_block_append_inst(block, inst);
        return inst;
    }
    void store(IRValue* value) {
        auto* inst = instruction(IR_STORE);
        ir_inst_add_operand(inst, value);
        ir_inst_add_operand(inst, local->result);
    }
    IRValue* load() {
        auto* inst = instruction(IR_LOAD, text);
        ir_inst_add_operand(inst, local->result);
        return inst->result;
    }
    IRInstruction* append(IRValue* value, IRValue* loaded = nullptr) {
        if (!loaded) loaded = load();
        auto* inst = instruction(IR_CALL, text);
        inst->call.function = concat;
        inst->call.arg_count = 2;
        inst->call.args = static_cast<IRValue**>(vj_heap_alloc(2 * sizeof(IRValue*)));
        inst->call.args[0] = loaded;
        inst->call.args[1] = value;
        store(inst->result);
        return inst;
    }
    void finish(IRValue* value = nullptr) {
        if (!value) value = load();
        ir_inst_add_operand(instruction(IR_RET), value);
    }
    AccumulationFixture() {
        IRType* parameters[] = {text, text};
        concat = ir_value_create_register(ir_type_create_function(text, parameters, 2), "concat");
        concat->kind = IR_VALUE_FUNCTION;
        ir_module_register_owned_value(module, concat);
        targets.push_back(concat);
        local = instruction(IR_ALLOCA, ir_type_create_pointer(text));
        store(ir_value_create_const_string(""));
    }
    ~AccumulationFixture() { ir_module_destroy(module); }
    auto analyze() {
        return vj::ir::string_accumulation::analyze(function, local, targets);
    }
};
}

// Use the benchmark source and the real module/semantic/IR pipeline. A change
// that makes the product chain invisible to eligibility must fail this test.
TEST(accumulation_analysis_recognizes_source_header_chain) {
    struct SourceFixture {
        Arena* arena = arena_create(1024 * 1024);
        VJModuleLoader* loader = nullptr;
        IRBuilder* builder = nullptr;
        IRModule* module = nullptr;
        ~SourceFixture() {
            if (module) ir_module_destroy(module);
            if (builder) ir_builder_destroy(builder);
            // The loader and its cache are arena-owned.
            arena_destroy(arena);
        }
    } fixture;
    char cwd[4096];
    ASSERT(getcwd(cwd, sizeof(cwd)), "resolve repository root");
    const char* paths[] = {cwd};
    VJModuleResolverConfig config = {
        .search_paths = paths, .search_path_count = 1,
#ifdef VJ_CPP_PRODUCT_EXECUTION
        .std_lib_path = "engine/stdlib/std",
#else
        .std_lib_path = "stdlib/std",
#endif
        .project_root = cwd,
        .allow_relative = true, .allow_absolute = true,
    };
    fixture.loader = module_loader_create(fixture.arena, &config);
    ASSERT(fixture.loader, "create source loader");
    const std::string path = std::string(cwd) + "/tests/misc/testStringConcatChainCost.vj";
    auto* entry = module_loader_load(fixture.loader, path.c_str(), nullptr);
    ASSERT(entry && entry->ast && entry->semantic_symbol_table, "load real header-chain source");
    fixture.builder = ir_builder_create("source-accumulation-analysis");
    ASSERT(fixture.builder, "create source IR builder");
    const bool built = ir_builder_build_program(fixture.builder, entry->ast,
        static_cast<SymbolTable*>(entry->semantic_symbol_table), fixture.loader);
    fixture.module = ir_builder_get_module(fixture.builder);
    ASSERT(built && fixture.module, "build real header-chain IR");
    IRFunction* chain = nullptr;
    for (auto* fn = fixture.module->first_function; fn; fn = fn->next) {
        if (std::string_view(fn->name).ends_with("::renderHeaderChain") ||
            std::string_view(fn->name) == "renderHeaderChain") chain = fn;
    }
    ASSERT(chain, "find source header-chain function");
    std::vector<const IRValue*> targets;
    for (auto* block = chain->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_CALL && inst->call.function &&
                inst->call.function->function_effect == IR_CALL_EFFECT_STRING_CONCAT) {
                ASSERT_EQ(inst->call.effect, IR_CALL_EFFECT_STRING_CONCAT,
                          "call retains the resolved operation identity");
                targets.push_back(inst->call.function);
            }
        }
    }
    ASSERT_EQ(targets.size(), 4U, "four direct std.string concat call sites");
    size_t candidates = 0;
    for (auto* inst = chain->entry_block->first_inst; inst; inst = inst->next) {
        if (inst->opcode != IR_ALLOCA) continue;
        const auto candidate = vj::ir::string_accumulation::analyze(chain, inst);
        if (!candidate.structurally_valid) continue;
        ++candidates;
        ASSERT_EQ(candidate.appends.size(), 4U, "retain all header fragments");
        ASSERT_EQ(candidate.returns.size(), 1U, "one final materialization");
        ASSERT_EQ(candidate.operands_requiring_guards.size(), 2U,
                  "key and value remain representation obligations");
    }
    ASSERT_EQ(candidates, 1U, "recognize the actual benchmark accumulator");
    ASSERT(vj::ir::string_accumulation::lower_module(fixture.module) > 0,
           "lower the real header chain to deferred materialization");
    size_t guard_count = 0;
    size_t original_calls = 0;
    for (auto* block = chain->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            ASSERT_EQ(inst->parent, block, "instruction ownership survives block splitting");
            if (inst->opcode == IR_TYPE_IS) ++guard_count;
            if (inst->opcode == IR_CALL && inst->call.function &&
                inst->call.function->function_effect == IR_CALL_EFFECT_STRING_CONCAT)
                ++original_calls;
        }
        for (size_t i = 0; i < block->succ_count; ++i) {
            auto* successor = block->successors[i];
            ASSERT(std::find(successor->predecessors,
                             successor->predecessors + successor->pred_count, block) !=
                       successor->predecessors + successor->pred_count,
                   "successor and predecessor edges agree after splitting");
        }
    }
    ASSERT_EQ(guard_count, 2U, "check each nonliteral fragment at its append site");
    ASSERT_EQ(original_calls, 4U, "preserve original calls for exact guarded recovery");
    ASSERT_EQ(vj::ir::string_accumulation::lower_module(fixture.module), 0U,
              "emission through another backend must not lower the region twice");

    SourceFixture shadow;
    shadow.loader = module_loader_create(shadow.arena, &config);
    ASSERT(shadow.loader, "create shadow source loader");
    const char* source =
        "import string from \"std.string\";\n"
        "import impostor from \"./fixtures/stringConcatImpostor\";\n"
        "func concat(a: string, b: string) -> string { return a; }\n"
        "func collectLocal(a: string, b: string) -> string { return concat(a, b); }\n"
        "func collectImpostor(a: string, b: string) -> string { return impostor.concat(a, b); }\n"
        "func collectImported(a: string, b: string) -> string { return string.concat(a, b); }\n";
    const std::string shadow_path = std::string(cwd) + "/tests/misc/concatIdentity.vj";
    auto* shadow_entry = module_loader_load_source(shadow.loader, source, strlen(source),
                                                  shadow_path.c_str());
    ASSERT(shadow_entry && shadow_entry->semantic_symbol_table, "load shadow source");
    shadow.builder = ir_builder_create("source-concat-identity");
    ASSERT(shadow.builder, "create shadow IR builder");
    const bool shadow_built = ir_builder_build_program(shadow.builder, shadow_entry->ast,
        static_cast<SymbolTable*>(shadow_entry->semantic_symbol_table), shadow.loader);
    shadow.module = ir_builder_get_module(shadow.builder);
    ASSERT(shadow_built && shadow.module, "build shadow IR");
    size_t checked = 0;
    for (auto* fn = shadow.module->first_function; fn; fn = fn->next) {
        const std::string_view name(fn->name);
        if (name != "collectLocal" && name != "collectImported" && name != "collectImpostor") continue;
        for (auto* block = fn->first_block; block; block = block->next) {
            for (auto* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode != IR_CALL) continue;
                ++checked;
                const auto expected = name == "collectImported" ? IR_CALL_EFFECT_STRING_CONCAT
                                                               : IR_CALL_EFFECT_UNKNOWN;
                ASSERT_EQ(inst->call.function->function_effect, expected,
                          "only the resolved stdlib owner receives concat identity");
                ASSERT_EQ(inst->call.effect, expected, "call retains owner identity");
            }
        }
    }
    ASSERT_EQ(checked, 3U, "check standard, local and imported-impostor callees");
}

TEST(accumulation_analysis_records_runtime_guards) {
    AccumulationFixture fixture;
    auto* parameter = ir_value_create_register(fixture.text, "input");
    ir_function_add_param(fixture.function, parameter);
    fixture.append(parameter);
    fixture.append(ir_value_create_const_string("!"));
    fixture.finish();
    const auto result = fixture.analyze();
    ASSERT(result.structurally_valid, "non-escaping chain is structurally recognizable");
    ASSERT_EQ(result.appends.size(), 2U, "retain both append sites");
    ASSERT_EQ(result.returns.size(), 1U, "retain terminal materialization site");
    ASSERT_EQ(result.operands_requiring_guards.size(), 1U, "annotation is not runtime evidence");
    ASSERT_EQ(result.operands_requiring_guards[0], parameter, "guard the actual unproven value");
    ASSERT_EQ(fixture.local->result->type->pointer.pointee_type, fixture.text,
              "analysis must not rewrite or detach owned IR types");
}

#ifndef VJ_CPP_PRODUCT_EXECUTION
TEST(accumulation_analysis_recognizes_real_response_header_builder) {
    struct SourceOwner {
        Arena* arena = arena_create(1024 * 1024);
        IRBuilder* builder = nullptr;
        IRModule* module = nullptr;
        ~SourceOwner() {
            if (module) ir_module_destroy(module);
            if (builder) ir_builder_destroy(builder);
            arena_destroy(arena);
        }
    } owner;
    char cwd[4096];
    ASSERT(getcwd(cwd, sizeof(cwd)), "resolve repository root");
    const char* paths[] = {cwd};
    VJModuleResolverConfig config = {
        .search_paths = paths, .search_path_count = 1,
#ifdef VJ_CPP_PRODUCT_EXECUTION
        .std_lib_path = "engine/stdlib/std",
#else
        .std_lib_path = "stdlib/std",
#endif
        .project_root = cwd,
        .allow_relative = true, .allow_absolute = true,
    };
    auto* loader = module_loader_create(owner.arena, &config);
    const auto path = std::string(cwd) + "/stdlib/express/responseCore.vj";
    auto* entry = module_loader_load(loader, path.c_str(), nullptr);
    if (!entry || !entry->ast || !entry->semantic_symbol_table) {
        fprintf(stderr, "Response module load failed: %s\n", module_loader_get_error(loader));
    }
    ASSERT(entry && entry->ast && entry->semantic_symbol_table, "load unchanged response module");
    owner.builder = ir_builder_create("real-response-accumulation");
    const bool built = ir_builder_build_program(owner.builder, entry->ast,
        static_cast<SymbolTable*>(entry->semantic_symbol_table), loader);
    owner.module = ir_builder_get_module(owner.builder);
    ASSERT(built && owner.module, "build actual response IR");
    IRFunction* target = nullptr;
    for (auto* fn = owner.module->first_function; fn; fn = fn->next)
        if (std::string_view(fn->name) == "buildCustomHeaders" ||
            std::string_view(fn->name).ends_with("::buildCustomHeaders")) target = fn;
    ASSERT(target, "find real header builder");
    size_t candidates = 0;
    for (auto* block = target->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_ALLOCA) {
                const auto candidate = vj::ir::string_accumulation::analyze(target, inst);
                if (candidate.structurally_valid) ++candidates;
            }
        }
    }
    ASSERT_EQ(candidates, 1U, "real early-return header builder is an accumulation region");
    ASSERT(vj::ir::string_accumulation::lower_module(owner.module) > 0,
           "lower the real module rather than a rewritten framework fixture");
    size_t materializers = 0;
    size_t guards = 0;
    for (auto* block = target->first_block; block; block = block->next)
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_STRING_CONCAT_PARTS) ++materializers;
            if (inst->opcode == IR_STRING_CONCAT_GUARD) ++guards;
            if (block == target->entry_block || std::string_view(block->name) == "if.then")
                ASSERT(inst->opcode != IR_ARRAY_NEW, "early return must not allocate parts");
        }
    ASSERT_EQ(guards, 4U, "guard each original concat target");
    ASSERT_EQ(materializers, 5U, "four guard exits and one final result");
}
#endif

#ifdef VJ_CPP_PRODUCT_EXECUTION
TEST(product_http_publishes_checked_host_identity) {
    struct SourceOwner {
        Arena* arena = arena_create(1024 * 1024);
        VJModuleLoader* loader = nullptr;
        IRBuilder* builder = nullptr;
        IRModule* module = nullptr;
        ~SourceOwner() {
            if (module) ir_module_destroy(module);
            if (builder) ir_builder_destroy(builder);
            if (loader) module_loader_free(loader);
            arena_destroy(arena);
        }
    } owner;
    char cwd[4096];
    ASSERT(getcwd(cwd, sizeof(cwd)), "resolve repository root");
    const char* paths[] = {cwd};
    VJModuleResolverConfig config = {
        .search_paths = paths, .search_path_count = 1,
        .std_lib_path = "engine/stdlib/std", .project_root = cwd,
        .allow_relative = true, .allow_absolute = true,
    };
    owner.loader = module_loader_create(owner.arena, &config);
    ASSERT(owner.loader, "create product source loader");
    const auto path = std::string(cwd) + "/engine/stdlib/std/http.vj";
    auto* entry = module_loader_load(owner.loader, path.c_str(), nullptr);
    if (!entry) fprintf(stderr, "Product HTTP load failed: %s\n",
                         module_loader_get_error(owner.loader));
    ASSERT(entry && entry->ast && entry->semantic_symbol_table,
           "check actual product HTTP source");
    auto* symbols = static_cast<SymbolTable*>(entry->semantic_symbol_table);
    ASSERT_NULL(symbol_table_lookup(symbols, "_getenv"),
                "product must not advertise the legacy environment entry point");
    ASSERT_NULL(symbol_table_lookup(symbols, "_promise_new"),
                "product must not advertise legacy VM Promise construction");
    ASSERT_NULL(symbol_table_lookup(symbols, "_task_spawn"),
                "product must not advertise legacy task-pool execution");
    ASSERT_NOT_NULL(symbol_table_lookup(symbols, "assert"),
                    "product retains existing source-level assertion declaration");
    ASSERT_NOT_NULL(symbol_table_lookup(symbols, "int"),
                    "product retains language primitive declarations");
    owner.builder = ir_builder_create("product-http-contract");
    ASSERT(owner.builder, "create product HTTP IR builder");
    const bool built = ir_builder_build_program(owner.builder, entry->ast,
        static_cast<SymbolTable*>(entry->semantic_symbol_table), owner.loader);
    owner.module = ir_builder_get_module(owner.builder);
    ASSERT(built && owner.module, "build actual checked HTTP IR");
    size_t hosts = 0;
    for (auto* fn = owner.module->first_function; fn; fn = fn->next) {
        if (fn->compiler_host_identity == static_cast<uint32_t>(VJCompilerHostIdentity::HttpServe))
            ++hosts;
    }
    ASSERT_EQ(hosts, 1U, "publish one authenticated HTTP serving declaration");
    ASSERT(owner.module->compiler_host_nominal_count > 0,
           "retain canonical HTTP nominal contracts");
}
#endif

TEST(accumulation_initialization_must_dominate_without_reentry) {
    for (unsigned mode = 0; mode < 4; ++mode) {
        AccumulationFixture fixture;
        auto* entry = fixture.block;
        auto* init = ir_block_create(fixture.function, "init");
        auto* early = ir_block_create(fixture.function, "early");
        auto* body = ir_block_create(fixture.function, "body");
        // Move the existing empty initialization, leaving its alloca in entry.
        auto* store = fixture.local->next;
        fixture.local->next = nullptr;
        entry->last_inst = fixture.local;
        --entry->inst_count;
        store->prev = store->next = nullptr;
        ir_block_append_inst(init, store);
        auto* branch = fixture.instruction(IR_BRANCH);
        branch->branch.condition = ir_value_create_const_int(1, IR_TYPE_I1);
        branch->branch.true_block = init;
        branch->branch.false_block = mode == 1 ? body : early;
        ir_block_add_successor(entry, init);
        ir_block_add_successor(entry, branch->branch.false_block);
        fixture.block = early;
        fixture.finish(ir_value_create_const_string(""));
        fixture.block = init;
        if (mode == 3) {
            // A same-block load before initialization is still invalid.
            auto* load = ir_inst_create(IR_LOAD, fixture.text);
            load->result = ir_value_create_register(fixture.text, "premature");
            load->result->reg.def = load;
            ir_inst_add_operand(load, fixture.local->result);
            ir_block_prepend_inst(init, load);
            fixture.finish(load->result);
        } else {
            fixture.instruction(IR_JUMP)->branch.true_block = body;
            ir_block_add_successor(init, body);
        }
        fixture.block = body;
        fixture.append(ir_value_create_const_string("x"));
        if (mode == 2) {
            auto* exit = ir_block_create(fixture.function, "exit");
            auto* repeat = fixture.instruction(IR_BRANCH);
            repeat->branch.condition = ir_value_create_const_int(0, IR_TYPE_I1);
            repeat->branch.true_block = init;
            repeat->branch.false_block = exit;
            ir_block_add_successor(body, init);
            ir_block_add_successor(body, exit);
            fixture.block = exit;
        }
        fixture.finish();
        ASSERT_EQ(fixture.analyze().structurally_valid, mode == 0,
                  "accept dominated initialization; reject bypass, reentry and premature load");
    }
}

TEST(accumulation_analysis_rejects_retained_snapshot) {
    AccumulationFixture fixture;
    fixture.append(ir_value_create_const_string("a"));
    auto* snapshot = fixture.load();
    fixture.append(ir_value_create_const_string("b"));
    fixture.finish(snapshot);
    ASSERT(!fixture.analyze().structurally_valid,
           "returning a pre-append snapshot cannot observe mutable accumulated parts");
}

TEST(accumulation_analysis_requires_compiler_identity) {
    AccumulationFixture fixture;
    fixture.append(ir_value_create_const_string("a"));
    fixture.finish();
    ASSERT(!vj::ir::string_accumulation::analyze(fixture.function, fixture.local).structurally_valid,
           "concat spelling alone does not authorize accumulation");
    fixture.concat->function_effect = IR_CALL_EFFECT_STRING_CONCAT;
    ASSERT(vj::ir::string_accumulation::analyze(fixture.function, fixture.local).structurally_valid,
           "compiler identity supplies the immutable concat target");
    fixture.concat->kind = IR_VALUE_GLOBAL;
    ASSERT(!vj::ir::string_accumulation::analyze(fixture.function, fixture.local).structurally_valid,
           "a rebindable target remains invalid even with a stale operation tag");
}

TEST(accumulation_analysis_accepts_loop_with_terminal_materialization) {
    AccumulationFixture fixture;
    auto* loop = ir_block_create(fixture.function, "loop");
    auto* exit = ir_block_create(fixture.function, "exit");
    fixture.instruction(IR_JUMP)->branch.true_block = loop;
    ir_block_add_successor(fixture.block, loop);
    fixture.block = loop;
    fixture.append(ir_value_create_const_string("x"));
    fixture.append(ir_value_create_const_string("!"));
    auto* branch = fixture.instruction(IR_BRANCH);
    branch->branch.condition = ir_value_create_const_int(0, IR_TYPE_I64);
    branch->branch.true_block = loop;
    branch->branch.false_block = exit;
    ir_block_add_successor(loop, loop);
    ir_block_add_successor(loop, exit);
    fixture.block = exit;
    fixture.finish();
    const auto result = fixture.analyze();
    ASSERT(result.structurally_valid, "loop accumulation retains a terminal materialization site");
    ASSERT_EQ(result.appends.size(), 2U, "both loop append instructions are included");
    ASSERT(result.operands_requiring_guards.empty(), "literal fragments carry representation evidence");
}

TEST(accumulation_analysis_rejects_escape_and_untrusted_target) {
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        auto* escaped = fixture.instruction(IR_STORE);
        ir_inst_add_operand(escaped, fixture.local->result);
        ir_inst_add_operand(escaped, ir_value_create_const_ptr(nullptr));
        fixture.finish();
        ASSERT(!fixture.analyze().structurally_valid, "escaping local address is not private accumulation");
    }
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.finish();
        fixture.targets.clear();
        ASSERT(!fixture.analyze().structurally_valid, "callee spelling does not establish identity");
    }
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.finish();
        fixture.concat->kind = IR_VALUE_GLOBAL;
        ASSERT(!fixture.analyze().structurally_valid, "rebindable globals are not immutable call targets");
    }
}

TEST(accumulation_analysis_rejects_reinitialization_and_hidden_state) {
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.store(ir_value_create_const_string(""));
        fixture.finish();
        ASSERT(!fixture.analyze().structurally_valid, "a reset is not append-only accumulation");
    }
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.instruction(IR_CLOSURE);
        fixture.finish();
        ASSERT(!fixture.analyze().structurally_valid, "unmodeled capture state must reject eligibility");
    }
}
