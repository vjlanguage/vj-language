/**
 * VJ Language Optimization Pass Manager Tests
 */

#include "vj/ir.hpp"
#include "vj/opt_pass.hpp"
#include "vj/opt_pass_view.hpp"
#include "vj/codegen/codegen.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>


static int tests_passed = 0;
static int tests_failed = 0;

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

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running test_%s... ", #name); \
    test_##name(); \
    printf("PASSED\n"); \
    tests_passed++; \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED at line %d: %s\n", __LINE__, #cond); \
        tests_failed++; \
        return; \
    } \
} while(0)

TEST(raii_ownership) {
    vj::PassManagerGuard manager(pass_manager_create());
    ASSERT(manager.raw() != nullptr);

    vj::OptPassGuard pass(opt_pass_create(OPT_PASS_CUSTOM, "raii", PASS_TYPE_MODULE));
    ASSERT(pass.raw() != nullptr);
    OptPass* transferred = pass.release();
    ASSERT(pass.raw() == nullptr);
    ASSERT(pass_manager_register(manager.raw(), transferred));

    vj::PassManagerGuard moved(std::move(manager));
    ASSERT(manager.raw() == nullptr);
    ASSERT(moved.raw() != nullptr);
}

TEST(typed_pass_manager_view) {
    vj::PassManagerGuard manager(pass_manager_create());
    ASSERT(manager.raw() != nullptr);
    vj::PassManagerView view(manager.raw());
    ASSERT(view);

    vj::OptPassGuard pass(opt_pass_create(OPT_PASS_CUSTOM, "typed", PASS_TYPE_MODULE));
    ASSERT(pass.raw() != nullptr);
    ASSERT(view.register_pass(pass.release()));
    ASSERT(view.find(vj::PassId::Custom) != nullptr);
    view.set_enabled(vj::PassId::Custom, false);
}

// ============================================================================
// Configuration Tests
// ============================================================================

TEST(config_o0) {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O0);

    ASSERT(config.level == OPT_LEVEL_O0);
    ASSERT(config.run_dce == false);
    ASSERT(config.run_cse == false);
    ASSERT(config.run_copy_prop == false);
    ASSERT(config.run_const_fold == false);
}

TEST(config_o1) {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O1);

    ASSERT(config.level == OPT_LEVEL_O1);
    ASSERT(config.run_dce == true);
    ASSERT(config.run_const_fold == true);
    ASSERT(config.run_copy_prop == true);
    ASSERT(config.run_cse == false);  // Not in O1
}

TEST(config_o2) {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O2);

    ASSERT(config.level == OPT_LEVEL_O2);
    ASSERT(config.run_dce == true);
    ASSERT(config.run_cse == true);
    ASSERT(config.run_copy_prop == true);
    ASSERT(config.run_const_fold == true);
    ASSERT(config.run_const_prop == true);
    ASSERT(config.run_algebraic == true);
    ASSERT(config.run_strength == true);
}

TEST(config_o3) {
    PassManagerConfig const config = opt_pass_config_for_level(OPT_LEVEL_O3);

    ASSERT(config.level == OPT_LEVEL_O3);
    ASSERT(config.run_dce == true);
    ASSERT(config.run_cse == true);
    ASSERT(config.max_iterations == 20);  // More iterations in O3
}

// ============================================================================
// Pass Manager Lifecycle Tests
// ============================================================================

TEST(create_default) {
    PassManager* pm = pass_manager_create();
    
    ASSERT(pm != nullptr);
    ASSERT(pm->initialized == true);
    ASSERT(pm->pass_count == 0);
    ASSERT(pm->passes == nullptr);
    
    pass_manager_destroy(pm);
}

TEST(create_with_config) {
    PassManagerConfig config = opt_pass_config_for_level(OPT_LEVEL_O1);
    config.debug_output = true;
    
    PassManager* pm = pass_manager_create_with_config(&config);
    
    ASSERT(pm != nullptr);
    ASSERT(pm->config.level == OPT_LEVEL_O1);
    ASSERT(pm->config.debug_output == true);
    
    pass_manager_destroy(pm);
}

TEST(create_null_config) {
    PassManager const* pm = pass_manager_create_with_config(nullptr);
    ASSERT(pm == nullptr);
}

TEST(destroy_null) {
    // Should not crash
    pass_manager_destroy(nullptr);
}

// ============================================================================
// Pass Creation Tests
// ============================================================================

TEST(pass_create) {
    OptPass* pass = opt_pass_create(OPT_PASS_DCE, "test-dce", PASS_TYPE_MODULE);
    
    ASSERT(pass != nullptr);
    ASSERT(pass->id == OPT_PASS_DCE);
    ASSERT(strcmp(pass->name, "test-dce") == 0);
    ASSERT(pass->type == PASS_TYPE_MODULE);
    ASSERT(pass->enabled == true);
    ASSERT(pass->priority == 100);
    
    free(pass);
}

TEST(pass_create_default_name) {
    OptPass* pass = opt_pass_create(OPT_PASS_CSE, nullptr, PASS_TYPE_MODULE);
    
    ASSERT(pass != nullptr);
    ASSERT(strcmp(pass->name, "cse") == 0);
    
    free(pass);
}

TEST(pass_add_dependency) {
    OptPass* pass = opt_pass_create(OPT_PASS_CONST_PROP, "const-prop", PASS_TYPE_MODULE);
    
    opt_pass_add_dependency(pass, OPT_PASS_CONST_FOLD);
    
    ASSERT(pass->dependency_count == 1);
    ASSERT(pass->dependencies[0] == OPT_PASS_CONST_FOLD);
    
    opt_pass_add_dependency(pass, OPT_PASS_COPY_PROP);
    
    ASSERT(pass->dependency_count == 2);
    ASSERT(pass->dependencies[1] == OPT_PASS_COPY_PROP);
    
    free(pass->dependencies);
    free(pass);
}

// ============================================================================
// Pass Registration Tests
// ============================================================================

TEST(register_pass) {
    PassManager* pm = pass_manager_create();
    OptPass* pass = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);

    bool const result = pass_manager_register(pm, pass);

    ASSERT(result == true);
    ASSERT(pm->pass_count == 1);
    ASSERT(pm->passes == pass);
    
    pass_manager_destroy(pm);
}

TEST(register_multiple_passes) {
    PassManager* pm = pass_manager_create();
    
    OptPass* dce = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);
    dce->priority = 200;
    
    OptPass* cse = opt_pass_create(OPT_PASS_CSE, "cse", PASS_TYPE_MODULE);
    cse->priority = 100;
    
    pass_manager_register(pm, dce);
    pass_manager_register(pm, cse);
    
    ASSERT(pm->pass_count == 2);
    // CSE should be first (lower priority)
    ASSERT(pm->passes == cse);
    ASSERT(pm->passes->next == dce);
    
    pass_manager_destroy(pm);
}

TEST(register_duplicate) {
    PassManager* pm = pass_manager_create();
    
    OptPass* pass1 = opt_pass_create(OPT_PASS_DCE, "dce1", PASS_TYPE_MODULE);
    OptPass* pass2 = opt_pass_create(OPT_PASS_DCE, "dce2", PASS_TYPE_MODULE);
    
    ASSERT(pass_manager_register(pm, pass1) == true);
    ASSERT(pass_manager_register(pm, pass2) == false);  // Duplicate ID
    ASSERT(pm->pass_count == 1);
    
    free(pass2);  // Not registered, so free manually
    pass_manager_destroy(pm);
}

TEST(register_standard_passes) {
    PassManager* pm = pass_manager_create();

    bool const result = pass_manager_register_standard_passes(pm);

    ASSERT(result == true);
    ASSERT(pm->pass_count == 7);  // DCE, CSE, Copy Prop, Const Fold, Const Prop, Algebraic, Strength
    
    // Verify passes are registered
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_DCE) != nullptr);
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_CSE) != nullptr);
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_COPY_PROP) != nullptr);
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_CONST_FOLD) != nullptr);
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_CONST_PROP) != nullptr);
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_ALGEBRAIC) != nullptr);
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_STRENGTH_REDUCE) != nullptr);
    
    pass_manager_destroy(pm);
}

TEST(unregister_pass) {
    PassManager* pm = pass_manager_create();
    
    OptPass* dce = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);
    pass_manager_register(pm, dce);
    
    ASSERT(pm->pass_count == 1);

    bool const result = pass_manager_unregister(pm, OPT_PASS_DCE);

    ASSERT(result == true);
    ASSERT(pm->pass_count == 0);
    ASSERT(pass_manager_find_pass(pm, OPT_PASS_DCE) == nullptr);
    
    pass_manager_destroy(pm);
}

TEST(find_pass) {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    OptPass const* found = pass_manager_find_pass(pm, OPT_PASS_CSE);
    ASSERT(found != nullptr);
    ASSERT(found->id == OPT_PASS_CSE);

    OptPass const* not_found = pass_manager_find_pass(pm, OPT_PASS_INLINE);
    ASSERT(not_found == nullptr);
    
    pass_manager_destroy(pm);
}

TEST(set_pass_enabled) {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    OptPass const* dce = pass_manager_find_pass(pm, OPT_PASS_DCE);
    ASSERT(dce->enabled == true);
    
    pass_manager_set_pass_enabled(pm, OPT_PASS_DCE, false);
    ASSERT(dce->enabled == false);
    
    pass_manager_set_pass_enabled(pm, OPT_PASS_DCE, true);
    ASSERT(dce->enabled == true);
    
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

TEST(run_custom_pass) {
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
    ASSERT(test_pass_count > 0);
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

TEST(run_null_module) {
    PassManager* pm = pass_manager_create();

    bool const result = pass_manager_run(pm, nullptr);
    ASSERT(result == false);
    
    pass_manager_destroy(pm);
}

TEST(run_null_manager) {
    IRModule* module = ir_module_create("test");

    bool const result = pass_manager_run(nullptr, module);
    ASSERT(result == false);
    
    ir_module_destroy(module);
}

TEST(run_specific_pass) {
    PassManager* pm = pass_manager_create();
    
    OptPass* custom = opt_pass_create(OPT_PASS_CUSTOM, "test-pass", PASS_TYPE_MODULE);
    opt_pass_set_module_fn(custom, test_module_pass);
    pass_manager_register(pm, custom);
    
    IRModule* module = ir_module_create("test");
    
    test_pass_count = 0;
    bool const result = pass_manager_run_pass(pm, OPT_PASS_CUSTOM, module);

    ASSERT(result == true);
    ASSERT(test_pass_count == 1);
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

TEST(run_level) {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    IRModule* module = ir_module_create("test");
    
    // Run O0 (no optimizations)
    bool const result = pass_manager_run_level(pm, OPT_LEVEL_O0, module);

    // Nothing should run
    ASSERT(result == false);
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(get_stats) {
    PassManager* pm = pass_manager_create();

    PassManagerStats const stats = pass_manager_get_stats(pm);

    ASSERT(stats.total_passes_run == 0);
    ASSERT(stats.total_changes == 0);
    
    pass_manager_destroy(pm);
}

TEST(get_stats_null) {
    PassManagerStats const stats = pass_manager_get_stats(nullptr);

    ASSERT(stats.total_passes_run == 0);
}

TEST(reset_stats) {
    PassManager* pm = pass_manager_create();
    
    // Run something to generate stats
    OptPass* custom = opt_pass_create(OPT_PASS_CUSTOM, "test", PASS_TYPE_MODULE);
    opt_pass_set_module_fn(custom, test_module_pass);
    pass_manager_register(pm, custom);
    
    IRModule* module = ir_module_create("test");
    pm->config.max_iterations = 1;
    pass_manager_run(pm, module);
    
    ASSERT(pm->stats.total_passes_run > 0);
    
    pass_manager_reset_stats(pm);
    
    ASSERT(pm->stats.total_passes_run == 0);
    ASSERT(pm->stats.total_changes == 0);
    
    ir_module_destroy(module);
    pass_manager_destroy(pm);
}

TEST(print_stats) {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    // Just verify it doesn't crash
    pass_manager_print_stats(pm);
    
    pass_manager_destroy(pm);
}

TEST(print_stats_null) {
    pass_manager_print_stats(nullptr);
    // Should not crash
}

TEST(print_passes) {
    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);
    
    // Just verify it doesn't crash
    pass_manager_print_passes(pm);
    
    pass_manager_destroy(pm);
}

TEST(print_pass_info) {
    OptPass* pass = opt_pass_create(OPT_PASS_DCE, "dce", PASS_TYPE_MODULE);
    
    // Just verify it doesn't crash
    opt_pass_print_info(pass);
    opt_pass_print_info(nullptr);
    
    free(pass);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(pass_get_name) {
    ASSERT(strcmp(opt_pass_get_name(OPT_PASS_DCE), "dce") == 0);
    ASSERT(strcmp(opt_pass_get_name(OPT_PASS_CSE), "cse") == 0);
    ASSERT(strcmp(opt_pass_get_name(OPT_PASS_COPY_PROP), "copy-prop") == 0);
    ASSERT(strcmp(opt_pass_get_name(OPT_PASS_CONST_FOLD), "const-fold") == 0);
}

TEST(level_get_name) {
    ASSERT(strcmp(opt_level_get_name(OPT_LEVEL_O0), "O0") == 0);
    ASSERT(strcmp(opt_level_get_name(OPT_LEVEL_O1), "O1") == 0);
    ASSERT(strcmp(opt_level_get_name(OPT_LEVEL_O2), "O2") == 0);
    ASSERT(strcmp(opt_level_get_name(OPT_LEVEL_O3), "O3") == 0);
    ASSERT(strcmp(opt_level_get_name(OPT_LEVEL_Os), "Os") == 0);
    ASSERT(strcmp(opt_level_get_name(OPT_LEVEL_Oz), "Oz") == 0);
}

TEST(pass_enabled_for_level) {
    // O0 - nothing enabled
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_DCE, OPT_LEVEL_O0) == false);
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_CSE, OPT_LEVEL_O0) == false);
    
    // O1 - basic passes
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_DCE, OPT_LEVEL_O1) == true);
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_CONST_FOLD, OPT_LEVEL_O1) == true);
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_CSE, OPT_LEVEL_O1) == false);
    
    // O2 - all standard passes
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_DCE, OPT_LEVEL_O2) == true);
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_CSE, OPT_LEVEL_O2) == true);
    ASSERT(opt_pass_enabled_for_level(OPT_PASS_STRENGTH_REDUCE, OPT_LEVEL_O2) == true);
}

TEST(verify_module) {
    IRModule* module = ir_module_create("test");

    bool const valid = opt_pass_verify_module(module);
    ASSERT(valid == true);
    
    ASSERT(opt_pass_verify_module(nullptr) == false);
    
    ir_module_destroy(module);
}

// ============================================================================
// Main
// ============================================================================

TEST(typed_pass_manager) {
    IRModule* module = ir_module_create("typed-pass-manager");
    ASSERT(module != nullptr);

    int run_count = 0;
    vj::codegen::PassManager manager;
    manager.add_pass(std::make_unique<CountingTypedPass>(run_count));
    ASSERT(manager.pass_count() == 1);
    ASSERT(manager.run_once(*module));
    ASSERT(run_count == 1);

    ir_module_destroy(module);
}

TEST(lambda_pass_manager) {
    IRModule* module = ir_module_create("lambda-pass-manager");
    ASSERT(module != nullptr);

    int run_count = 0;
    vj::codegen::PassManager manager;
    manager.add_pass(std::make_unique<vj::codegen::LambdaPass>(
        "lambda-pass", [&run_count](IRModule&) {
            ++run_count;
            return true;
        }));
    ASSERT(manager.pass_count() == 1);
    ASSERT(manager.run_once(*module));
    ASSERT(run_count == 1);

    ir_module_destroy(module);
}

static void run_opt_pass_configuration_tests(void) {
    RUN_TEST(config_o0);
    RUN_TEST(config_o1);
    RUN_TEST(config_o2);
    RUN_TEST(config_o3);
}

static void run_opt_pass_lifecycle_tests(void) {
    RUN_TEST(create_default);
    RUN_TEST(create_with_config);
    RUN_TEST(create_null_config);
    RUN_TEST(destroy_null);
}

static void run_opt_pass_creation_tests(void) {
    RUN_TEST(pass_create);
    RUN_TEST(pass_create_default_name);
    RUN_TEST(pass_add_dependency);
}

static void run_opt_pass_registration_tests(void) {
    RUN_TEST(register_pass);
    RUN_TEST(register_multiple_passes);
    RUN_TEST(register_duplicate);
    RUN_TEST(register_standard_passes);
    RUN_TEST(unregister_pass);
    RUN_TEST(find_pass);
    RUN_TEST(set_pass_enabled);
}

static void run_opt_pass_execution_tests(void) {
    RUN_TEST(run_custom_pass);
    RUN_TEST(run_null_module);
    RUN_TEST(run_null_manager);
    RUN_TEST(run_specific_pass);
    RUN_TEST(run_level);
}

static void run_opt_pass_statistics_tests(void) {
    RUN_TEST(get_stats);
    RUN_TEST(get_stats_null);
    RUN_TEST(reset_stats);
    RUN_TEST(print_stats);
    RUN_TEST(print_stats_null);
    RUN_TEST(print_passes);
    RUN_TEST(print_pass_info);
}

static void run_opt_pass_utility_tests(void) {
    // Utility tests
    RUN_TEST(pass_get_name);
    RUN_TEST(level_get_name);
    RUN_TEST(pass_enabled_for_level);
    RUN_TEST(verify_module);
}

int main(void) {
    printf("=== Optimization Pass Manager Tests ===\n\n");
    run_opt_pass_configuration_tests();
    run_opt_pass_lifecycle_tests();
    run_opt_pass_creation_tests();
    run_opt_pass_registration_tests();
    run_opt_pass_execution_tests();
    run_opt_pass_statistics_tests();
    run_opt_pass_utility_tests();
    RUN_TEST(typed_pass_manager);
    RUN_TEST(lambda_pass_manager);
    RUN_TEST(raii_ownership);
    
    printf("\n=== Results: %d/%d tests passed ===\n",
           tests_passed, tests_passed + tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}
