/**
 * @file opt_pass_test.cpp
 * @brief Tests for optimization pass registration and execution.
 */

#include <doctest/doctest.h>

#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>

#include "vj/ir.hpp"
#include "vj/opt_pass.hpp"
#include "vj/opt_pass_view.hpp"
#include "vj/codegen/codegen.hpp"

namespace {

class CountingTypedPass final : public vj::codegen::OptPass {
   public:
    explicit CountingTypedPass(int& count) : count_(count) {}

    std::string name() const override { return "counting-typed-pass"; }

    bool run(IRModule&) override {
        ++count_;
        return true;
    }

   private:
    int& count_;
};

TEST_CASE("raii_ownership") {
    vj::PassManagerGuard manager(pass_manager_create());
    REQUIRE((manager.raw() != nullptr));

    vj::OptPassGuard pass(opt_pass_create(OPT_PASS_CUSTOM, "raii", PASS_TYPE_MODULE));
    REQUIRE((pass.raw() != nullptr));
    OptPass* transferred = pass.release();
    REQUIRE((pass.raw() == nullptr));
    REQUIRE((pass_manager_register(manager.raw(), transferred)));

    vj::PassManagerGuard moved(std::move(manager));
    REQUIRE((manager.raw() == nullptr));
    REQUIRE((moved.raw() != nullptr));
}

TEST_CASE("typed_pass_manager_view") {
    vj::PassManagerGuard manager(pass_manager_create());
    REQUIRE((manager.raw() != nullptr));
    vj::PassManagerView view(manager.raw());
    REQUIRE((view));

    vj::OptPassGuard pass(opt_pass_create(OPT_PASS_CUSTOM, "typed", PASS_TYPE_MODULE));
    REQUIRE((pass.raw() != nullptr));
    REQUIRE((view.register_pass(pass.release())));
    REQUIRE((view.find(vj::PassId::Custom) != nullptr));
    view.set_enabled(vj::PassId::Custom, false);
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST_CASE("config_o0") {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O0);

    REQUIRE((config.level == OPT_LEVEL_O0));
    REQUIRE((config.run_dce == false));
    REQUIRE((config.run_cse == false));
    REQUIRE((config.run_copy_prop == false));
    REQUIRE((config.run_const_fold == false));
}

TEST_CASE("config_o1") {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O1);

    REQUIRE((config.level == OPT_LEVEL_O1));
    REQUIRE((config.run_dce == true));
    REQUIRE((config.run_const_fold == true));
    REQUIRE((config.run_copy_prop == true));
    REQUIRE((config.run_cse == false));  // Not in O1
}

TEST_CASE("config_o2") {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O2);

    REQUIRE((config.level == OPT_LEVEL_O2));
    REQUIRE((config.run_dce == true));
    REQUIRE((config.run_cse == true));
    REQUIRE((config.run_copy_prop == true));
    REQUIRE((config.run_const_fold == true));
    REQUIRE((config.run_const_prop == true));
    REQUIRE((config.run_algebraic == true));
    REQUIRE((config.run_strength == true));
}

TEST_CASE("config_o3") {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O3);

    REQUIRE((config.level == OPT_LEVEL_O3));
    REQUIRE((config.run_dce == true));
    REQUIRE((config.run_cse == true));
    REQUIRE((config.max_iterations == 20));  // More iterations in O3
}

// ============================================================================
// Pass Manager Lifecycle Tests
// ============================================================================

TEST_CASE("create_default") {
    PassManager* pm = pass_manager_create();
    
    REQUIRE((pm != nullptr));
    REQUIRE((pm->initialized == true));
    REQUIRE((pm->pass_count == 0));
    REQUIRE((pm->passes == nullptr));
    
    pass_manager_destroy(pm);
}

TEST_CASE("create_with_config") {
    PassManagerConfig config = opt_pass_config_for_level(OPT_LEVEL_O1);
    config.debug_output = true;
    
    PassManager* pm = pass_manager_create_with_config(&config);
    
    REQUIRE((pm != nullptr));
    REQUIRE((pm->config.level == OPT_LEVEL_O1));
    REQUIRE((pm->config.debug_output == true));
    
    pass_manager_destroy(pm);
}

TEST_CASE("create_null_config") {
    PassManager const* pm = pass_manager_create_with_config(nullptr);
    REQUIRE((pm == nullptr));
}

TEST_CASE("destroy_null") {
    // Should not crash
    pass_manager_destroy(nullptr);
}

// ============================================================================
// Pass Creation Tests
// ============================================================================

TEST_CASE("pass_create") {
    OptPass* pass = opt_pass_create(OPT_PASS_DCE, "test-dce", PASS_TYPE_MODULE);
    
    REQUIRE((pass != nullptr));
    REQUIRE((pass->id == OPT_PASS_DCE));
    REQUIRE((strcmp(pass->name, "test-dce") == 0));
    REQUIRE((pass->type == PASS_TYPE_MODULE));
    REQUIRE((pass->enabled == true));
    REQUIRE((pass->priority == 100));
    
    free(pass);
}

TEST_CASE("pass_create_default_name") {
    OptPass* pass = opt_pass_create(OPT_PASS_CSE, nullptr, PASS_TYPE_MODULE);
    
    REQUIRE((pass != nullptr));
    REQUIRE((strcmp(pass->name, "cse") == 0));
    
    free(pass);
}

TEST_CASE("pass_add_dependency") {
    OptPass* pass = opt_pass_create(OPT_PASS_CONST_PROP, "const-prop", PASS_TYPE_MODULE);
    
    opt_pass_add_dependency(pass, OPT_PASS_CONST_FOLD);
    
    REQUIRE((pass->dependency_count == 1));
    REQUIRE((pass->dependencies[0] == OPT_PASS_CONST_FOLD));
    
    opt_pass_add_dependency(pass, OPT_PASS_COPY_PROP);
    
    REQUIRE((pass->dependency_count == 2));
    REQUIRE((pass->dependencies[1] == OPT_PASS_COPY_PROP));
    
    free(pass->dependencies);
    free(pass);
}

// ============================================================================
// Pass Registration Tests
// ============================================================================

TEST_CASE("register_pass") {
    PassManager* pm = pass_manager_create();
    OptPass* pass = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);

    bool const result = pass_manager_register(pm, pass);

    REQUIRE((result == true));
    REQUIRE((pm->pass_count == 1));
    REQUIRE((pm->passes == pass));
    
    pass_manager_destroy(pm);
}

TEST_CASE("register_multiple_passes") {
    PassManager* pm = pass_manager_create();
    
    OptPass* dce = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);
    dce->priority = 200;
    
    OptPass* cse = opt_pass_create(OPT_PASS_CSE, "cse", PASS_TYPE_MODULE);
    cse->priority = 100;
    
    pass_manager_register(pm, dce);
    pass_manager_register(pm, cse);
    
    REQUIRE((pm->pass_count == 2));
    // CSE should be first (lower priority)
    REQUIRE((pm->passes == cse));
    REQUIRE((pm->passes->next == dce));
    
    pass_manager_destroy(pm);
}

TEST_CASE("register_duplicate") {
    PassManager* pm = pass_manager_create();
    
    OptPass* pass1 = opt_pass_create(OPT_PASS_DCE, "dce1", PASS_TYPE_MODULE);
    OptPass* pass2 = opt_pass_create(OPT_PASS_DCE, "dce2", PASS_TYPE_MODULE);
    
    REQUIRE((pass_manager_register(pm, pass1) == true));
    REQUIRE((pass_manager_register(pm, pass2) == false));  // Duplicate ID
    REQUIRE((pm->pass_count == 1));
    
    free(pass2);  // Not registered, so free manually
    pass_manager_destroy(pm);
}

TEST_CASE("register_standard_passes") {
    PassManager* pm = pass_manager_create();

    bool const result = pass_manager_register_standard_passes(pm);

    REQUIRE((result == true));
    REQUIRE((pm->pass_count == 7));  // DCE, CSE, Copy Prop, Const Fold, Const Prop, Algebraic, Strength
    
    // Verify passes are registered
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_DCE) != nullptr));
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_CSE) != nullptr));
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_COPY_PROP) != nullptr));
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_CONST_FOLD) != nullptr));
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_CONST_PROP) != nullptr));
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_ALGEBRAIC) != nullptr));
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_STRENGTH_REDUCE) != nullptr));
    
    pass_manager_destroy(pm);
}

TEST_CASE("unregister_pass") {
    PassManager* pm = pass_manager_create();
    
    OptPass* dce = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);
    pass_manager_register(pm, dce);
    
    REQUIRE((pm->pass_count == 1));

    bool const result = pass_manager_unregister(pm, OPT_PASS_DCE);

    REQUIRE((result == true));
    REQUIRE((pm->pass_count == 0));
    REQUIRE((pass_manager_find_pass(pm, OPT_PASS_DCE) == nullptr));
    
    pass_manager_destroy(pm);
}

TEST_CASE("find_pass") {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    OptPass const* found = pass_manager_find_pass(pm, OPT_PASS_CSE);
    REQUIRE((found != nullptr));
    REQUIRE((found->id == OPT_PASS_CSE));

    OptPass const* not_found = pass_manager_find_pass(pm, OPT_PASS_INLINE);
    REQUIRE((not_found == nullptr));
    
    pass_manager_destroy(pm);
}

TEST_CASE("set_pass_enabled") {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    OptPass const* dce = pass_manager_find_pass(pm, OPT_PASS_DCE);
    REQUIRE((dce->enabled == true));
    
    pass_manager_set_pass_enabled(pm, OPT_PASS_DCE, false);
    REQUIRE((dce->enabled == false));
    
    pass_manager_set_pass_enabled(pm, OPT_PASS_DCE, true);
    REQUIRE((dce->enabled == true));
    
    pass_manager_destroy(pm);
}

// ============================================================================
// Running Pass Tests
// ============================================================================

// Custom test pass that just counts invocations
static int test_pass_count = 0;
static bool test_module_pass(IRModule* module, void* context) {
    (void)module;
    (void)context;
    test_pass_count++;
    return true;  // Report change
}

TEST_CASE("run_custom_pass") {
    PassManager* pm = pass_manager_create();
    
    OptPass* custom = opt_pass_create(OPT_PASS_CUSTOM, "test-pass", PASS_TYPE_MODULE);
    opt_pass_set_module_fn(custom, test_module_pass);
    pass_manager_register(pm, custom);
    
    // Create a minimal module
    IRModule* module = ir_module_create("test");
    
    test_pass_count = 0;
    pm->config.max_iterations = 3;
    pass_manager_run(pm, module);
    
    // Should run multiple times until no changes
    REQUIRE((test_pass_count > 0));
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

TEST_CASE("run_null_module") {
    PassManager* pm = pass_manager_create();

    bool const result = pass_manager_run(pm, nullptr);
    REQUIRE((result == false));
    
    pass_manager_destroy(pm);
}

TEST_CASE("run_null_manager") {
    IRModule* module = ir_module_create("test");

    bool const result = pass_manager_run(nullptr, module);
    REQUIRE((result == false));
    
    ir_module_destroy(module);
}

TEST_CASE("run_specific_pass") {
    PassManager* pm = pass_manager_create();
    
    OptPass* custom = opt_pass_create(OPT_PASS_CUSTOM, "test-pass", PASS_TYPE_MODULE);
    opt_pass_set_module_fn(custom, test_module_pass);
    pass_manager_register(pm, custom);
    
    IRModule* module = ir_module_create("test");
    
    test_pass_count = 0;
    bool const result = pass_manager_run_pass(pm, OPT_PASS_CUSTOM, module);

    REQUIRE((result == true));
    REQUIRE((test_pass_count == 1));
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

TEST_CASE("run_level") {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    IRModule* module = ir_module_create("test");
    
    // Run O0 (no optimizations)
    bool const result = pass_manager_run_level(pm, OPT_LEVEL_O0, module);

    // Nothing should run
    REQUIRE((result == false));
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("get_stats") {
    PassManager* pm = pass_manager_create();

    PassManagerStats const stats = pass_manager_get_stats(pm);

    REQUIRE((stats.total_passes_run == 0));
    REQUIRE((stats.total_changes == 0));
    
    pass_manager_destroy(pm);
}

TEST_CASE("get_stats_null") {
    PassManagerStats const stats = pass_manager_get_stats(nullptr);

    REQUIRE((stats.total_passes_run == 0));
}

TEST_CASE("reset_stats") {
    PassManager* pm = pass_manager_create();
    
    // Run something to generate stats
    OptPass* custom = opt_pass_create(OPT_PASS_CUSTOM, "test", PASS_TYPE_MODULE);
    opt_pass_set_module_fn(custom, test_module_pass);
    pass_manager_register(pm, custom);
    
    IRModule* module = ir_module_create("test");
    pm->config.max_iterations = 1;
    pass_manager_run(pm, module);
    
    REQUIRE((pm->stats.total_passes_run > 0));
    
    pass_manager_reset_stats(pm);
    
    REQUIRE((pm->stats.total_passes_run == 0));
    REQUIRE((pm->stats.total_changes == 0));
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

TEST_CASE("print_stats") {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    // Just verify it doesn't crash
    pass_manager_print_stats(pm);
    
    pass_manager_destroy(pm);
}

TEST_CASE("print_stats_null") {
    pass_manager_print_stats(nullptr);
    // Should not crash
}

TEST_CASE("print_passes") {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    // Just verify it doesn't crash
    pass_manager_print_passes(pm);
    
    pass_manager_destroy(pm);
}

TEST_CASE("print_pass_info") {
    OptPass* pass = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);
    
    // Just verify it doesn't crash
    opt_pass_print_info(pass);
    opt_pass_print_info(nullptr);
    
    free(pass);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE("pass_get_name") {
    REQUIRE((strcmp(opt_pass_get_name(OPT_PASS_DCE), "dce") == 0));
    REQUIRE((strcmp(opt_pass_get_name(OPT_PASS_CSE), "cse") == 0));
    REQUIRE((strcmp(opt_pass_get_name(OPT_PASS_COPY_PROP), "copy-prop") == 0));
    REQUIRE((strcmp(opt_pass_get_name(OPT_PASS_CONST_FOLD), "const-fold") == 0));
}

TEST_CASE("level_get_name") {
    REQUIRE((strcmp(opt_level_get_name(OPT_LEVEL_O0), "O0") == 0));
    REQUIRE((strcmp(opt_level_get_name(OPT_LEVEL_O1), "O1") == 0));
    REQUIRE((strcmp(opt_level_get_name(OPT_LEVEL_O2), "O2") == 0));
    REQUIRE((strcmp(opt_level_get_name(OPT_LEVEL_O3), "O3") == 0));
    REQUIRE((strcmp(opt_level_get_name(OPT_LEVEL_Os), "Os") == 0));
    REQUIRE((strcmp(opt_level_get_name(OPT_LEVEL_Oz), "Oz") == 0));
}

TEST_CASE("pass_enabled_for_level") {
    // O0 - nothing enabled
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_DCE, OPT_LEVEL_O0) == false));
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_CSE, OPT_LEVEL_O0) == false));
    
    // O1 - basic passes
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_DCE, OPT_LEVEL_O1) == true));
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_CONST_FOLD, OPT_LEVEL_O1) == true));
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_CSE, OPT_LEVEL_O1) == false));
    
    // O2 - all standard passes
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_DCE, OPT_LEVEL_O2) == true));
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_CSE, OPT_LEVEL_O2) == true));
    REQUIRE((opt_pass_enabled_for_level(OPT_PASS_STRENGTH_REDUCE, OPT_LEVEL_O2) == true));
}

TEST_CASE("verify_module") {
    IRModule* module = ir_module_create("test");

    bool const valid = opt_pass_verify_module(module);
    REQUIRE((valid == true));
    
    REQUIRE((opt_pass_verify_module(nullptr) == false));
    
    ir_module_destroy(module);
}

// ============================================================================
// Main
// ============================================================================

TEST_CASE("typed_pass_manager") {
    IRModule* module = ir_module_create("typed-pass-manager");
    REQUIRE((module != nullptr));

    int run_count = 0;
    vj::codegen::PassManager manager;
    manager.add_pass(std::make_unique<CountingTypedPass>(run_count));
    REQUIRE((manager.pass_count() == 1));
    REQUIRE((manager.run_once(*module)));
    REQUIRE((run_count == 1));

    ir_module_destroy(module);
}

TEST_CASE("lambda_pass_manager") {
    IRModule* module = ir_module_create("lambda-pass-manager");
    REQUIRE((module != nullptr));

    int run_count = 0;
    vj::codegen::PassManager manager;
    manager.add_pass(std::make_unique<vj::codegen::LambdaPass>(
        "lambda-pass", [&run_count](IRModule&) {
            ++run_count;
            return true;
        }));
    REQUIRE((manager.pass_count() == 1));
    REQUIRE((manager.run_once(*module)));
    REQUIRE((run_count == 1));

    ir_module_destroy(module);
}


} // namespace
