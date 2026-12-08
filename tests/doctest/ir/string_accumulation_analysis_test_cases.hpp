#pragma once

#include "../../../src/ir/string_accumulation_analysis.hpp"
#include "../../../src/ir/string_accumulation_lowering.hpp"
#include "vj/module.hpp"
#include "vj/compiler_host_identity.hpp"
#include <string>
#include <string_view>
#include <cstdlib>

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
TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_recognizes_source_header_chain") {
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
    const char* repository_root = std::getenv("VJ_GA_TEST_SOURCE_ROOT");
    REQUIRE(repository_root != nullptr);
    const std::string cwd(repository_root);
    const char* paths[] = {cwd.c_str()};
    VJModuleResolverConfig config = {
        .search_paths = paths, .search_path_count = 1,
#ifdef VJ_CPP_PRODUCT_EXECUTION
        .std_lib_path = "engine/vj/cpp/std",
#else
        .std_lib_path = "engine/vj/cpp/std",
#endif
        .project_root = cwd.c_str(),
        .allow_relative = true, .allow_absolute = true,
    };
    fixture.loader = module_loader_create(fixture.arena, &config);
    do { INFO("create source loader"); REQUIRE(static_cast<bool>(fixture.loader)); } while (false);;
    const std::string path = cwd + "/tests/misc/testStringConcatChainCost.vj";
    auto* entry = module_loader_load(fixture.loader, path.c_str(), nullptr);
    if (!entry || !entry->ast || !entry->semantic_symbol_table) {
        fprintf(stderr, "Header-chain source load failed: %s\n",
                module_loader_get_error(fixture.loader));
    }
    do { INFO("load real header-chain source"); REQUIRE(static_cast<bool>(entry && entry->ast && entry->semantic_symbol_table)); } while (false);;
    fixture.builder = ir_builder_create("source-accumulation-analysis");
    do { INFO("create source IR builder"); REQUIRE(static_cast<bool>(fixture.builder)); } while (false);;
    const bool built = ir_builder_build_program(fixture.builder, entry->ast,
        static_cast<SymbolTable*>(entry->semantic_symbol_table), fixture.loader);
    fixture.module = ir_builder_get_module(fixture.builder);
    do { INFO("build real header-chain IR"); REQUIRE(static_cast<bool>(built && fixture.module)); } while (false);;
    IRFunction* chain = nullptr;
    for (auto* fn = fixture.module->first_function; fn; fn = fn->next) {
        if (std::string_view(fn->name).ends_with("::renderHeaderChain") ||
            std::string_view(fn->name) == "renderHeaderChain") chain = fn;
    }
    do { INFO("find source header-chain function"); REQUIRE(static_cast<bool>(chain)); } while (false);;
    std::vector<const IRValue*> targets;
    for (auto* block = chain->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_CALL && inst->call.function &&
                inst->call.function->function_effect == IR_CALL_EFFECT_STRING_CONCAT) {
                do { INFO("call retains the resolved operation identity"); REQUIRE(static_cast<bool>(((inst->call.effect) == (IR_CALL_EFFECT_STRING_CONCAT)))); } while (false);;
                targets.push_back(inst->call.function);
            }
        }
    }
    do { INFO("four direct std.string concat call sites"); REQUIRE(static_cast<bool>(((targets.size()) == (4U)))); } while (false);;
    size_t candidates = 0;
    for (auto* inst = chain->entry_block->first_inst; inst; inst = inst->next) {
        if (inst->opcode != IR_ALLOCA) continue;
        const auto candidate = vj::ir::string_accumulation::analyze(chain, inst);
        if (!candidate.structurally_valid) continue;
        ++candidates;
        do { INFO("retain all header fragments"); REQUIRE(static_cast<bool>(((candidate.appends.size()) == (4U)))); } while (false);;
        do { INFO("one final materialization"); REQUIRE(static_cast<bool>(((candidate.returns.size()) == (1U)))); } while (false);;
        do { INFO("key and value remain representation obligations"); REQUIRE(static_cast<bool>(((candidate.operands_requiring_guards.size()) == (2U)))); } while (false);;
    }
    do { INFO("recognize the actual benchmark accumulator"); REQUIRE(static_cast<bool>(((candidates) == (1U)))); } while (false);;
    do { INFO("lower the real header chain to deferred materialization"); REQUIRE(static_cast<bool>(vj::ir::string_accumulation::lower_module(fixture.module) > 0)); } while (false);;
    size_t guard_count = 0;
    size_t original_calls = 0;
    for (auto* block = chain->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            do { INFO("instruction ownership survives block splitting"); REQUIRE(static_cast<bool>(((inst->parent) == (block)))); } while (false);;
            if (inst->opcode == IR_TYPE_IS) ++guard_count;
            if (inst->opcode == IR_CALL && inst->call.function &&
                inst->call.function->function_effect == IR_CALL_EFFECT_STRING_CONCAT)
                ++original_calls;
        }
        for (size_t i = 0; i < block->succ_count; ++i) {
            auto* successor = block->successors[i];
            do { INFO("successor and predecessor edges agree after splitting"); REQUIRE(static_cast<bool>(std::find(successor->predecessors,
                             successor->predecessors + successor->pred_count, block) !=
                       successor->predecessors + successor->pred_count)); } while (false);;
        }
    }
    do { INFO("check each nonliteral fragment at its append site"); REQUIRE(static_cast<bool>(((guard_count) == (2U)))); } while (false);;
    do { INFO("preserve original calls for exact guarded recovery"); REQUIRE(static_cast<bool>(((original_calls) == (4U)))); } while (false);;
    do { INFO("emission through another backend must not lower the region twice"); REQUIRE(static_cast<bool>(((vj::ir::string_accumulation::lower_module(fixture.module)) == (0U)))); } while (false);;

    SourceFixture shadow;
    shadow.loader = module_loader_create(shadow.arena, &config);
    do { INFO("create shadow source loader"); REQUIRE(static_cast<bool>(shadow.loader)); } while (false);;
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
    do { INFO("load shadow source"); REQUIRE(static_cast<bool>(shadow_entry && shadow_entry->semantic_symbol_table)); } while (false);;
    shadow.builder = ir_builder_create("source-concat-identity");
    do { INFO("create shadow IR builder"); REQUIRE(static_cast<bool>(shadow.builder)); } while (false);;
    const bool shadow_built = ir_builder_build_program(shadow.builder, shadow_entry->ast,
        static_cast<SymbolTable*>(shadow_entry->semantic_symbol_table), shadow.loader);
    shadow.module = ir_builder_get_module(shadow.builder);
    do { INFO("build shadow IR"); REQUIRE(static_cast<bool>(shadow_built && shadow.module)); } while (false);;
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
                do { INFO("only the resolved stdlib owner receives concat identity"); REQUIRE(static_cast<bool>(((inst->call.function->function_effect) == (expected)))); } while (false);;
                do { INFO("call retains owner identity"); REQUIRE(static_cast<bool>(((inst->call.effect) == (expected)))); } while (false);;
            }
        }
    }
    do { INFO("check standard, local and imported-impostor callees"); REQUIRE(static_cast<bool>(((checked) == (3U)))); } while (false);;
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_records_runtime_guards") {
    AccumulationFixture fixture;
    auto* parameter = ir_value_create_register(fixture.text, "input");
    ir_function_add_param(fixture.function, parameter);
    fixture.append(parameter);
    fixture.append(ir_value_create_const_string("!"));
    fixture.finish();
    const auto result = fixture.analyze();
    do { INFO("non-escaping chain is structurally recognizable"); REQUIRE(static_cast<bool>(result.structurally_valid)); } while (false);;
    do { INFO("retain both append sites"); REQUIRE(static_cast<bool>(((result.appends.size()) == (2U)))); } while (false);;
    do { INFO("retain terminal materialization site"); REQUIRE(static_cast<bool>(((result.returns.size()) == (1U)))); } while (false);;
    do { INFO("annotation is not runtime evidence"); REQUIRE(static_cast<bool>(((result.operands_requiring_guards.size()) == (1U)))); } while (false);;
    do { INFO("guard the actual unproven value"); REQUIRE(static_cast<bool>(((result.operands_requiring_guards[0]) == (parameter)))); } while (false);;
    do { INFO("analysis must not rewrite or detach owned IR types"); REQUIRE(static_cast<bool>(((fixture.local->result->type->pointer.pointee_type) == (fixture.text)))); } while (false);;
}

#ifndef VJ_CPP_PRODUCT_EXECUTION
TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_recognizes_real_response_header_builder") {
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
    const char* repository_root = std::getenv("VJ_GA_TEST_SOURCE_ROOT");
    REQUIRE(repository_root != nullptr);
    const std::string cwd(repository_root);
    const char* paths[] = {cwd.c_str()};
    VJModuleResolverConfig config = {
        .search_paths = paths, .search_path_count = 1,
#ifdef VJ_CPP_PRODUCT_EXECUTION
        .std_lib_path = "engine/vj/rust/std",
#else
        .std_lib_path = "engine/vj/cpp/std",
#endif
        .project_root = cwd.c_str(),
        .allow_relative = true, .allow_absolute = true,
    };
    auto* loader = module_loader_create(owner.arena, &config);
    const auto path = cwd + "/engine/vj/cpp/std/http.vj";
    auto* entry = module_loader_load(loader, path.c_str(), nullptr);
    if (!entry || !entry->ast || !entry->semantic_symbol_table) {
        fprintf(stderr, "Response module load failed: %s\n", module_loader_get_error(loader));
    }
    do { INFO("load unchanged response module"); REQUIRE(static_cast<bool>(entry && entry->ast && entry->semantic_symbol_table)); } while (false);;
    owner.builder = ir_builder_create("real-response-accumulation");
    const bool built = ir_builder_build_program(owner.builder, entry->ast,
        static_cast<SymbolTable*>(entry->semantic_symbol_table), loader);
    owner.module = ir_builder_get_module(owner.builder);
    do { INFO("build actual response IR"); REQUIRE(static_cast<bool>(built && owner.module)); } while (false);;
    IRFunction* target = nullptr;
    for (auto* fn = owner.module->first_function; fn; fn = fn->next)
        if (std::string_view(fn->name) == "buildCustomHeaders" ||
            std::string_view(fn->name).ends_with("::buildCustomHeaders")) target = fn;
    do { INFO("find real header builder"); REQUIRE(static_cast<bool>(target)); } while (false);;
    size_t candidates = 0;
    for (auto* block = target->first_block; block; block = block->next) {
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_ALLOCA) {
                const auto candidate = vj::ir::string_accumulation::analyze(target, inst);
                if (candidate.structurally_valid) ++candidates;
            }
        }
    }
    do { INFO("real early-return header builder is an accumulation region"); REQUIRE(static_cast<bool>(((candidates) == (1U)))); } while (false);;
    do { INFO("lower the real module rather than a rewritten framework fixture"); REQUIRE(static_cast<bool>(vj::ir::string_accumulation::lower_module(owner.module) > 0)); } while (false);;
    size_t materializers = 0;
    size_t guards = 0;
    for (auto* block = target->first_block; block; block = block->next)
        for (auto* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_STRING_CONCAT_PARTS) ++materializers;
            if (inst->opcode == IR_STRING_CONCAT_GUARD) ++guards;
            if (block == target->entry_block || std::string_view(block->name) == "if.then")
                do { INFO("early return must not allocate parts"); REQUIRE(static_cast<bool>(inst->opcode != IR_ARRAY_NEW)); } while (false);;
        }
    do { INFO("guard each original concat target"); REQUIRE(static_cast<bool>(((guards) == (4U)))); } while (false);;
    do { INFO("four guard exits and one final result"); REQUIRE(static_cast<bool>(((materializers) == (5U)))); } while (false);;
}
#endif

#ifdef VJ_CPP_PRODUCT_EXECUTION
TEST_CASE_FIXTURE(IRBuilderTestFixture, "product_http_publishes_checked_host_identity") {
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
    const char* repository_root = std::getenv("VJ_GA_TEST_SOURCE_ROOT");
    REQUIRE(repository_root != nullptr);
    const std::string cwd(repository_root);
    const char* paths[] = {cwd.c_str()};
    VJModuleResolverConfig config = {
        .search_paths = paths, .search_path_count = 1,
        .std_lib_path = "engine/vj/rust/std", .project_root = cwd.c_str(),
        .allow_relative = true, .allow_absolute = true,
    };
    owner.loader = module_loader_create(owner.arena, &config);
    do { INFO("create product source loader"); REQUIRE(static_cast<bool>(owner.loader)); } while (false);;
    const auto path = cwd + "/engine/vj/rust/std/http.vj";
    auto* entry = module_loader_load(owner.loader, path.c_str(), nullptr);
    if (!entry) fprintf(stderr, "Product HTTP load failed: %s\n",
                         module_loader_get_error(owner.loader));
    do { INFO("check actual product HTTP source"); REQUIRE(static_cast<bool>(entry && entry->ast && entry->semantic_symbol_table)); } while (false);;
    auto* symbols = static_cast<SymbolTable*>(entry->semantic_symbol_table);
    do { INFO("product must not advertise the legacy environment entry point"); REQUIRE(static_cast<bool>(((symbol_table_lookup(symbols, "_getenv")) == nullptr))); } while (false);;
    do { INFO("product must not advertise legacy VM Promise construction"); REQUIRE(static_cast<bool>(((symbol_table_lookup(symbols, "_promise_new")) == nullptr))); } while (false);;
    do { INFO("product must not advertise legacy task-pool execution"); REQUIRE(static_cast<bool>(((symbol_table_lookup(symbols, "_task_spawn")) == nullptr))); } while (false);;
    do { INFO("product retains existing source-level assertion declaration"); REQUIRE(static_cast<bool>(((symbol_table_lookup(symbols, "assert")) != nullptr))); } while (false);;
    do { INFO("product retains language primitive declarations"); REQUIRE(static_cast<bool>(((symbol_table_lookup(symbols, "int")) != nullptr))); } while (false);;
    owner.builder = ir_builder_create("product-http-contract");
    do { INFO("create product HTTP IR builder"); REQUIRE(static_cast<bool>(owner.builder)); } while (false);;
    const bool built = ir_builder_build_program(owner.builder, entry->ast,
        static_cast<SymbolTable*>(entry->semantic_symbol_table), owner.loader);
    owner.module = ir_builder_get_module(owner.builder);
    do { INFO("build actual checked HTTP IR"); REQUIRE(static_cast<bool>(built && owner.module)); } while (false);;
    size_t hosts = 0;
    for (auto* fn = owner.module->first_function; fn; fn = fn->next) {
        if (fn->compiler_host_identity == static_cast<uint32_t>(VJCompilerHostIdentity::HttpServe))
            ++hosts;
    }
    do { INFO("publish one authenticated HTTP serving declaration"); REQUIRE(static_cast<bool>(((hosts) == (1U)))); } while (false);;
    do { INFO("retain canonical HTTP nominal contracts"); REQUIRE(static_cast<bool>(owner.module->compiler_host_nominal_count > 0)); } while (false);;
}
#endif

TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_initialization_must_dominate_without_reentry") {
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
        do { INFO("accept dominated initialization; reject bypass, reentry and premature load"); REQUIRE(static_cast<bool>(((fixture.analyze().structurally_valid) == (mode == 0)))); } while (false);;
    }
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_rejects_retained_snapshot") {
    AccumulationFixture fixture;
    fixture.append(ir_value_create_const_string("a"));
    auto* snapshot = fixture.load();
    fixture.append(ir_value_create_const_string("b"));
    fixture.finish(snapshot);
    do { INFO("returning a pre-append snapshot cannot observe mutable accumulated parts"); REQUIRE(static_cast<bool>(!fixture.analyze().structurally_valid)); } while (false);;
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_requires_compiler_identity") {
    AccumulationFixture fixture;
    fixture.append(ir_value_create_const_string("a"));
    fixture.finish();
    do { INFO("concat spelling alone does not authorize accumulation"); REQUIRE(static_cast<bool>(!vj::ir::string_accumulation::analyze(fixture.function, fixture.local).structurally_valid)); } while (false);;
    fixture.concat->function_effect = IR_CALL_EFFECT_STRING_CONCAT;
    do { INFO("compiler identity supplies the immutable concat target"); REQUIRE(static_cast<bool>(vj::ir::string_accumulation::analyze(fixture.function, fixture.local).structurally_valid)); } while (false);;
    fixture.concat->kind = IR_VALUE_GLOBAL;
    do { INFO("a rebindable target remains invalid even with a stale operation tag"); REQUIRE(static_cast<bool>(!vj::ir::string_accumulation::analyze(fixture.function, fixture.local).structurally_valid)); } while (false);;
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_accepts_loop_with_terminal_materialization") {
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
    do { INFO("loop accumulation retains a terminal materialization site"); REQUIRE(static_cast<bool>(result.structurally_valid)); } while (false);;
    do { INFO("both loop append instructions are included"); REQUIRE(static_cast<bool>(((result.appends.size()) == (2U)))); } while (false);;
    do { INFO("literal fragments carry representation evidence"); REQUIRE(static_cast<bool>(result.operands_requiring_guards.empty())); } while (false);;
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_rejects_escape_and_untrusted_target") {
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        auto* escaped = fixture.instruction(IR_STORE);
        ir_inst_add_operand(escaped, fixture.local->result);
        ir_inst_add_operand(escaped, ir_value_create_const_ptr(nullptr));
        fixture.finish();
        do { INFO("escaping local address is not private accumulation"); REQUIRE(static_cast<bool>(!fixture.analyze().structurally_valid)); } while (false);;
    }
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.finish();
        fixture.targets.clear();
        do { INFO("callee spelling does not establish identity"); REQUIRE(static_cast<bool>(!fixture.analyze().structurally_valid)); } while (false);;
    }
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.finish();
        fixture.concat->kind = IR_VALUE_GLOBAL;
        do { INFO("rebindable globals are not immutable call targets"); REQUIRE(static_cast<bool>(!fixture.analyze().structurally_valid)); } while (false);;
    }
}

TEST_CASE_FIXTURE(IRBuilderTestFixture, "accumulation_analysis_rejects_reinitialization_and_hidden_state") {
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.store(ir_value_create_const_string(""));
        fixture.finish();
        do { INFO("a reset is not append-only accumulation"); REQUIRE(static_cast<bool>(!fixture.analyze().structurally_valid)); } while (false);;
    }
    {
        AccumulationFixture fixture;
        fixture.append(ir_value_create_const_string("a"));
        fixture.instruction(IR_CLOSURE);
        fixture.finish();
        do { INFO("unmodeled capture state must reject eligibility"); REQUIRE(static_cast<bool>(!fixture.analyze().structurally_valid)); } while (false);;
    }
}
