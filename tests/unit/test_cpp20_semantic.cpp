/**
 * @file test_cpp20_semantic.cpp
 * @brief Phase 6 smoke tests for C++20 semantic wrapper headers
 *
 * Tests:
 *   - symbol_table_view.hpp: SymbolKindEnum values, ScopeHandle RAII,
 *                             SymbolTableView define/lookup
 *   - type_view.hpp:          TypeKindEnum values, TypeView predicates
 *   - semantic_diag.hpp:      DiagCollectorView has_errors / iteration
 *
 * Exit 0 on all-pass, 1 on any failure.
 */

#include "vj/scope.hpp"
#include "vj/symbol_table_view.hpp"
#include "vj/token.hpp"
#include "vj/type_view.hpp"
#include "vj/type_checker_view.hpp"
#include "vj/ast_clone.hpp"
#include "vj/types_view.hpp"
#include "vj/compiler_worker_view.hpp"
#include "vj/startup_state.hpp"
#include "vj/vm_result.hpp"
#include "vj/test_runner_view.hpp"
#include "vj/build_view.hpp"
#include "vj/async_view.hpp"
#include "vj/module_view.hpp"
#include "vj/workflow_result_view.hpp"
#include "vj/workflow_durable_result_view.hpp"
#include "vj/logging_view.hpp"
#include "vj/parallel_view.hpp"
#include "vj/semantic_diag.hpp"
#include "vj/semantic/semantic_guard.hpp"

// C headers for the runtime support needed by the wrappers
// ast.hpp (included transitively via symbol_table.h) uses a param named `mutable`
// which is a C++ keyword; shadow it before any C header pull-in.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define MUTABLE vj_mutable_
#include "vj/semantic_error.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
using enum TypeKind;

#undef mutable
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

static_assert(std::is_enum_v<VjStartupStateStatus>);
static_assert(!std::is_convertible_v<VjStartupStateStatus, uint32_t>);
static_assert(std::is_enum_v<VjWorkflowRuntimeStatus>);
static_assert(!std::is_convertible_v<VjWorkflowRuntimeStatus, int>);

// ---------------------------------------------------------------------------
// Minimal test harness
// ---------------------------------------------------------------------------

static int g_tests = 0;
static int g_failures = 0;

#define CHECK(cond, msg)                                                          \
    do {                                                                          \
        ++g_tests;                                                                \
        if (!(cond)) {                                                            \
            std::fprintf(stderr, "FAIL [%s:%d] %s\n", __FILE__, __LINE__, (msg)); \
            ++g_failures;                                                         \
        }                                                                         \
    } while (0)

#define CHECK_EQ(a, b, msg)                                                                     \
    do {                                                                                        \
        ++g_tests;                                                                              \
        if ((a) != (b)) {                                                                       \
            std::fprintf(stderr, "FAIL [%s:%d] %s  (got %d expected %d)\n", __FILE__, __LINE__, \
                         (msg), static_cast<int>(a), static_cast<int>(b));                      \
            ++g_failures;                                                                       \
        }                                                                                       \
    } while (0)

// ---------------------------------------------------------------------------
// Tests: symbol_table_view.hpp
// ---------------------------------------------------------------------------

static void test_symbol_kind_enum() {
    using vj::SymbolKindEnum;

    // Underlying int values must match the C enum
    CHECK_EQ(static_cast<int>(SymbolKindEnum::Variable), static_cast<int>(SYMBOL_VARIABLE),
             "SymbolKindEnum::Variable == SYMBOL_VARIABLE");
    CHECK_EQ(static_cast<int>(SymbolKindEnum::Function), static_cast<int>(SYMBOL_FUNCTION),
             "SymbolKindEnum::Function == SYMBOL_FUNCTION");
    CHECK_EQ(static_cast<int>(SymbolKindEnum::Module), static_cast<int>(SYMBOL_MODULE),
             "SymbolKindEnum::Module == SYMBOL_MODULE");
}

static void test_symbol_table_view_define_lookup() {
    vj::SymbolTableGuard owner(symbol_table_create());
    CHECK(owner.get() != nullptr, "symbol_table_create returns non-null");
    if (!owner.get()) {
        return;
    }

    vj::SymbolTableView st(owner.get());

    SourceLocation loc{};
    loc.filename = "test.vj";
    loc.line = 1;
    loc.column = 1;
    loc.offset = 0;

    Symbol const* sym = st.define("my_var", vj::SymbolKindEnum::Variable, 0, loc);
    CHECK(sym != nullptr, "define('my_var') returns non-null");

    Symbol const* found = st.lookup("my_var");
    CHECK(found != nullptr, "lookup('my_var') finds the symbol");
    CHECK(found == sym, "lookup returns the same symbol pointer");

    Symbol const* missing = st.lookup("no_such_symbol");
    CHECK(missing == nullptr, "lookup of undefined symbol returns null");

    auto const view = st.find_view("my_var");
    CHECK(view.has_value(), "find_view returns a typed symbol view");
    if (view) {
        CHECK(view->kind() == vj::SymbolKindEnum::Variable,
              "SymbolView exposes scoped symbol kind");
        CHECK(view->name() == "my_var", "SymbolView exposes symbol name");
        CHECK(view->raw() == sym, "SymbolView raw escape hatch preserves identity");
    }

    size_t view_count = 0;
    st.for_each_view([&view_count](vj::SymbolView item) {
        if (item.name() == "my_var") {
            ++view_count;
        }
    });
    CHECK_EQ(view_count, static_cast<size_t>(1), "for_each_view exposes typed symbol views");

}

static void test_scope_handle_raii() {
    vj::SymbolTableGuard owner(symbol_table_create());
    CHECK(owner.get() != nullptr, "symbol_table_create for scope test");
    if (!owner.get()) {
        return;
    }

    vj::SymbolTableView st(owner.get());

    {
        auto h = st.enter_scope(SCOPE_FUNCTION, "fn_a");
        CHECK(bool(h), "ScopeHandle is active after enter");
        // exit is called when h destructs at end of block
    }

    // After destructor, enter another scope to confirm table still works
    {
        auto h2 = st.enter_scope(SCOPE_BLOCK, "block_b");
        CHECK(bool(h2), "ScopeHandle 2 is active");
        h2.exit();
        CHECK(!bool(h2), "ScopeHandle not active after explicit exit()");
    }

}

// ---------------------------------------------------------------------------
// Tests: type_view.hpp
// ---------------------------------------------------------------------------

static void test_type_kind_enum() {
    using vj::TypeKindEnum;

    CHECK_EQ(static_cast<int>(TypeKindEnum::Int), static_cast<int>(TYPE_INT),
             "TypeKindEnum::Int == TYPE_INT");
    CHECK_EQ(static_cast<int>(TypeKindEnum::Void), static_cast<int>(TYPE_VOID),
             "TypeKindEnum::Void == TYPE_VOID");
    CHECK_EQ(static_cast<int>(TypeKindEnum::Struct), static_cast<int>(TYPE_STRUCT),
             "TypeKindEnum::Struct == TYPE_STRUCT");
}

static void check_primitive_type_view_predicates(TypeContext* ctx) {
    Type const* int_ty = type_int(ctx);
    CHECK(int_ty != nullptr, "type_int returns non-null");
    if (int_ty) {
        vj::TypeView const tv(int_ty);
        CHECK(tv.kind() == vj::TypeKindEnum::Int, "TypeView::kind() == Int");
        CHECK(tv.is_primitive(), "int is_primitive()");
        CHECK(tv.is_numeric(), "int is_numeric()");
        CHECK(!tv.is_compound(), "int !is_compound()");
        CHECK(!tv.is_special(), "int !is_special()");
        CHECK(tv.as_struct() == nullptr, "int as_struct() == nullptr");
        CHECK(tv.as_function() == nullptr, "int as_function() == nullptr");
        CHECK(tv.as_array() == nullptr, "int as_array() == nullptr");
    }
}

static void check_textual_type_view_predicates(TypeContext* ctx) {
    Type const* str_ty = type_string(ctx);
    if (str_ty) {
        vj::TypeView const sv(str_ty);
        CHECK(sv.is_primitive(), "string is_primitive()");
        CHECK(!sv.is_numeric(), "string !is_numeric()");
    }

    Type const* void_ty = type_void(ctx);
    if (void_ty) {
        vj::TypeView const vv(void_ty);
        CHECK(vv.kind() == vj::TypeKindEnum::Void, "TypeView::kind() == Void");
        CHECK(vv.is_primitive(), "void is_primitive()");
    }
}

static void test_type_view_predicates() {
    Arena* arena = arena_create(static_cast<size_t>(64) * 1024);
    CHECK(arena != nullptr, "arena_create for type test");
    if (!arena) {
        return;
    }

    TypeContext ctx{};
    bool const ok = type_context_init(&ctx, arena);
    CHECK(ok, "type_context_init succeeds");
    if (!ok) {
        arena_destroy(arena);
        return;
    }

    check_primitive_type_view_predicates(&ctx);
    check_textual_type_view_predicates(&ctx);

    Type* params[] = {type_int(&ctx), type_string(&ctx)};
    Type const* function = type_function(&ctx, params, 2, type_bool(&ctx), false);
    if (function) {
        vj::TypeView const function_view(function);
        auto const function_params = function_view.function_parameters();
        CHECK_EQ(function_params.size(), static_cast<size_t>(2),
                 "TypeView function parameter span preserves count");
        CHECK(function_params[0] == params[0], "TypeView function parameter span preserves order");
        CHECK(function_view.union_variants().empty(),
              "TypeView union span is empty for non-union type");
    }

    Type* variants[] = {type_int(&ctx), type_string(&ctx)};
    Type const* union_type = type_union(&ctx, variants, 2, nullptr, 0);
    if (union_type) {
        vj::TypeView const union_view(union_type);
        auto const union_variants = union_view.union_variants();
        CHECK_EQ(union_variants.size(), static_cast<size_t>(2),
                 "TypeView union variant span preserves count");
        CHECK(union_variants[1] == variants[1], "TypeView union variant span preserves order");
        CHECK(union_view.function_parameters().empty(),
              "TypeView function span is empty for non-function type");
    }

    const char* parameter_names[] = {"T"};
    size_t parameter_lengths[] = {1};
    Type* parameter_types[] = {type_string(&ctx)};
    TypeSubstitution* substitution = type_substitution_create(
        &ctx, parameter_names, parameter_lengths, parameter_types, 1);
    vj::TypeSubstitutionView substitution_view(substitution);
    CHECK(substitution_view, "TypeSubstitutionView preserves substitution lifetime contract");
    CHECK_EQ(substitution_view.size(), static_cast<size_t>(1),
             "TypeSubstitutionView exposes substitution count");
    CHECK(substitution_view.parameter_name(0) == "T",
          "TypeSubstitutionView exposes parameter name as string_view");
    CHECK(substitution_view.parameter_type(0) == parameter_types[0],
          "TypeSubstitutionView exposes borrowed parameter type");
    CHECK(substitution_view.find("T") == parameter_types[0],
          "TypeSubstitutionView finds borrowed parameter type");
    CHECK(substitution_view.find("U") == nullptr,
          "TypeSubstitutionView reports missing parameter");

    type_context_destroy(&ctx);
    arena_destroy(arena);
}

static void test_runtime_type_info_view() {
    VjTypeInfo info{};
    info.kind = VJ_TYPE_STRUCT;
    info.name = "Widget";
    info.module_name = "demo";
    info.flags = VJ_TYPEFLAG_REFERENCE | VJ_TYPEFLAG_BUILTIN;
    info.id = 42;
    info.field_count = 3;
    info.method_count = 2;
    info.variant_count = 1;

    vj::RuntimeTypeInfoView view(&info);
    CHECK(view.is(vj::RuntimeTypeKind::Struct), "runtime type kind is struct");
    CHECK_EQ(static_cast<int>(view.c_kind()), static_cast<int>(VJ_TYPE_STRUCT),
             "runtime view preserves C kind");
    CHECK(view.has_flag(vj::RuntimeTypeFlag::Reference), "runtime view sees reference flag");
    CHECK(view.has_flag(vj::RuntimeTypeFlag::Builtin), "runtime view sees builtin flag");
    CHECK(!view.has_flag(vj::RuntimeTypeFlag::Nullable), "runtime view rejects missing flag");
    CHECK(view.name() == "Widget", "runtime view exposes type name");
    CHECK(view.module_name() == "demo", "runtime view exposes module name");
    CHECK_EQ(view.id(), 42, "runtime view exposes stable id");
    CHECK_EQ(view.field_count(), 3, "runtime view exposes field count");
    CHECK_EQ(view.method_count(), 2, "runtime view exposes method count");
    CHECK_EQ(view.variant_count(), 1, "runtime view exposes variant count");
    CHECK(view.raw() == &info, "runtime view exposes borrowed descriptor");
}

static void test_compiler_worker_ownership_contract() {
    CHECK_EQ(static_cast<int>(vj::CompilerWorkerState::Idle), 0,
             "compiler worker idle state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(vj::CompilerWorkerState::Running), 1,
             "compiler worker running state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(vj::CompilerWorkerState::Invalid), 2,
             "compiler worker invalid state keeps its ABI discriminant");
    CHECK(!std::is_copy_constructible_v<vj::CompilerArtifactGuard>,
          "compiler artifact guard is move-only");
    CHECK(std::is_move_constructible_v<vj::CompilerArtifactGuard>,
          "compiler artifact guard is movable");
    CHECK(!std::is_copy_constructible_v<vj::CompilerWorkerPoolGuard>,
          "compiler worker pool guard is move-only");
    CHECK(std::is_move_constructible_v<vj::CompilerWorkerPoolGuard>,
          "compiler worker pool guard is movable");
}

static void test_startup_restore_state_enum() {
    using Status = VjStartupStateStatus;
    CHECK_EQ(static_cast<int>(Status::VJ_STARTUP_STATE_OK), 0,
             "startup restore ok state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::VJ_STARTUP_STATE_INVALID_ARGUMENT), 1,
             "startup restore invalid-argument state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::VJ_STARTUP_STATE_UNSUPPORTED_VALUE), 2,
             "startup restore unsupported-value state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::VJ_STARTUP_STATE_MALFORMED), 3,
             "startup restore malformed state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::VJ_STARTUP_STATE_OUT_OF_MEMORY), 4,
             "startup restore out-of-memory state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::VJ_STARTUP_STATE_GLOBAL_RESTORE_FAILED), 5,
             "startup restore global-failure state keeps its ABI discriminant");
}

static void test_workflow_runtime_status_enum() {
    using Status = VjWorkflowRuntimeStatus;
    CHECK_EQ(static_cast<int>(Status::Created), 0,
             "workflow created state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::Running), 1,
             "workflow running state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::Suspended), 2,
             "workflow suspended state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::Cancelled), 3,
             "workflow cancelled state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::Succeeded), 4,
             "workflow succeeded state keeps its ABI discriminant");
    CHECK_EQ(static_cast<int>(Status::Failed), 5,
             "workflow failed state keeps its ABI discriminant");
    CHECK(VJ_WORKFLOW_RUNTIME_SUCCEEDED == Status::Succeeded,
          "legacy workflow success spelling remains the typed ABI constant");
}

static void test_vm_result_view_complete_codes() {
    CHECK(vj::VmResultView{VJ_RESULT_TASK_TIMEOUT}.is_task_timeout(),
          "VM result view covers task timeout");
    CHECK(vj::VmResultView{VJ_RESULT_INVALID_ARGUMENT}.is_invalid_argument(),
          "VM result view covers invalid argument");
    CHECK(vj::VmResultView{VJ_RESULT_FRAME_RETURN}.is_control_flow(),
          "VM result view covers frame return control flow");
    CHECK(vj::VmResultView{VJ_RESULT_AWAIT_SUSPENDED}.is_control_flow(),
          "VM result view covers await suspension control flow");
    CHECK(!vj::VmResultView{VJ_RESULT_FRAME_RETURN}.is_error(),
          "frame return is not an error");
    CHECK(vj::VmResultView{VJ_RESULT_TASK_TIMEOUT}.is_error(),
          "task timeout is an error");
    CHECK(vj::VmResultView{VJ_RESULT_FRAME_RETURN}.name() == "frame_return",
          "frame return has a typed name");
}

static void test_test_runner_ownership_contract() {
    CHECK(!std::is_copy_constructible_v<vj::TestRunnerGuard>,
          "test runner guard is move-only");
    CHECK(std::is_move_constructible_v<vj::TestRunnerGuard>,
          "test runner guard is movable");
}

static void test_build_ownership_contract() {
    CHECK(!std::is_copy_constructible_v<vj::BuildConfigGuard>,
          "build config guard is move-only");
    CHECK(std::is_move_constructible_v<vj::BuildConfigGuard>,
          "build config guard is movable");
    CHECK(!std::is_copy_constructible_v<vj::BuildSystemGuard>,
          "build system guard is move-only");
    CHECK(std::is_move_constructible_v<vj::BuildSystemGuard>,
          "build system guard is movable");
}

static void test_async_typed_enums() {
    CHECK(static_cast<int>(vj::FutureState::Resolved) == VJ_FUTURE_RESOLVED,
          "FutureState mirrors public enum");
    CHECK(static_cast<int>(vj::FutureWaitResult::TimedOut) == VJ_FUTURE_WAIT_TIMED_OUT,
          "FutureWaitResult mirrors public enum");
    CHECK(static_cast<int>(vj::AsyncTaskState::Suspended) == VJ_ASYNC_TASK_SUSPENDED,
          "AsyncTaskState mirrors public enum");
    CHECK(static_cast<int>(vj::ExecutorType::ThreadPool) == VJ_EXECUTOR_THREAD_POOL,
          "ExecutorType mirrors public enum");
}

// ---------------------------------------------------------------------------
// Tests: semantic_diag.hpp
// ---------------------------------------------------------------------------

static void test_diag_severity_enum() {
    using vj::SemanticSeverityEnum;

    CHECK_EQ(static_cast<int>(SemanticSeverityEnum::Error),
             static_cast<int>(SEMANTIC_SEVERITY_ERROR),
             "SemanticSeverityEnum::Error == SEMANTIC_SEVERITY_ERROR");
    CHECK_EQ(static_cast<int>(SemanticSeverityEnum::Warning),
             static_cast<int>(SEMANTIC_SEVERITY_WARNING),
             "SemanticSeverityEnum::Warning == SEMANTIC_SEVERITY_WARNING");
}

static void test_diag_collector_view_empty() {
    Arena* arena = arena_create(static_cast<size_t>(64) * 1024);
    CHECK(arena != nullptr, "arena_create for diag test");
    if (!arena) {
        return;
    }

    SemanticErrorCollector col{};
    bool const ok = semantic_error_collector_init(&col, arena);
    CHECK(ok, "semantic_error_collector_init succeeds");
    if (!ok) {
        arena_destroy(arena);
        return;
    }

    vj::DiagCollectorView const dcv(&col);
    CHECK(dcv.empty(), "fresh collector is empty");
    CHECK(!dcv.has_errors(), "fresh collector has no errors");
    CHECK_EQ((int)dcv.size(), 0, "fresh collector size == 0");

    // range-for should iterate zero times
    int iter_count = 0;
    for (vj::DiagView const d : dcv) {
        (void)d;
        ++iter_count;
    }
    CHECK_EQ(iter_count, 0, "range-for over empty collector iterates 0 times");

    semantic_error_collector_destroy(&col);
    arena_destroy(arena);
}

static void test_diag_collector_view_with_error() {
    Arena* arena = arena_create(static_cast<size_t>(64) * 1024);
    if (!arena) {
        return;
    }

    SemanticErrorCollector col{};
    if (!semantic_error_collector_init(&col, arena)) {
        arena_destroy(arena);
        return;
    }

    Location loc{};
    loc.line = 5;
    loc.column = 10;
    loc.offset = 0;

    // Add one error
    SemanticError const* err = semantic_error_add(
        &col, SEMANTIC_SEVERITY_ERROR, SEM_ERR_TYPE_MISMATCH, loc, "type mismatch in test");
    CHECK(err != nullptr, "semantic_error_add returns non-null");

    vj::DiagCollectorView const dcv(&col);
    CHECK(!dcv.empty(), "collector not empty after add");
    CHECK(dcv.has_errors(), "collector has_errors() after adding an error");
    CHECK_EQ((int)dcv.size(), 1, "collector size == 1");

    int iter_count = 0;
    for (vj::DiagView const d : dcv) {
        CHECK(d.is_error(), "DiagView::is_error() for SEVERITY_ERROR");
        CHECK(!d.is_warning(), "DiagView::!is_warning() for ERROR");
        ++iter_count;
    }
    CHECK_EQ(iter_count, 1, "range-for iterates exactly 1 time");

    semantic_error_collector_destroy(&col);
    arena_destroy(arena);
}

static void test_module_view() {
    VJModule module{};
    module.name = "entry";
    module.status = MODULE_STATUS_LOADED;
    module.compile_phase = MODULE_COMPILE_PHASE_FINALIZED;

    vj::ModuleView const view(&module);
    CHECK(view.status() == vj::ModuleStatus::Loaded, "module view exposes status");
    CHECK(view.compile_phase() == vj::ModuleCompilePhase::Finalized,
          "module view exposes compile phase");
    CHECK(view.name() == "entry", "module view exposes name");
    CHECK(view.semantic_symbols() == nullptr,
          "module view does not invent semantic ownership");
    CHECK(view.raw() == &module, "module view exposes borrowed raw module");
}

static void test_workflow_result_views() {
    VjWorkflowCompileResult compile{};
    compile.error = VJ_WORKFLOW_COMPILE_OK;
    vj::WorkflowCompileResultView const compile_view(&compile);
    CHECK(compile_view.succeeded(), "workflow compile view reports success");
    CHECK(!compile_view.has_ir_error(), "workflow compile view reports no IR error");

    VjWorkflowVmExecutionResult execution{
        VJ_WORKFLOW_RUNTIME_SUCCEEDED, VJ_RESULT_OK, VJ_WORKFLOW_INVALID_ID};
    vj::WorkflowVmExecutionResultView const execution_view(execution);
    CHECK(execution_view.succeeded(), "workflow VM view reports success");
    CHECK(execution_view.vm_result().is_ok(), "workflow VM view exposes VM result");
}

static void test_workflow_durable_result_views() {
    CHECK(vj::durable_timer_result(VJ_WORKFLOW_DURABLE_TIMER_DELIVERED) ==
              vj::DurableTimerResult::Delivered,
          "durable timer result is scoped");
    CHECK(vj::durable_replay_result(VJ_WORKFLOW_DURABLE_REPLAY_NO_SNAPSHOT) ==
              vj::DurableReplayResult::NoSnapshot,
          "durable replay result is scoped");
    CHECK(vj::durable_event_result(VJ_WORKFLOW_DURABLE_EVENT_RETRYABLE_FAILURE) ==
              vj::DurableEventResult::RetryableFailure,
          "durable event result is scoped");
}

static void test_logging_record_view() {
    VjLogRecord record{};
    record.level = VJ_LOG_WARN;
    record.logger_name = "runtime";
    record.message = "warning";
    record.file = "runtime.cpp";
    record.line = 42;
    record.thread_id = 7;
    vj::LogRecordView const view(&record);
    CHECK(view.level() == vj::LogLevel::Warn, "log view exposes scoped level");
    CHECK(view.logger_name() == "runtime", "log view exposes logger name");
    CHECK(view.message() == "warning", "log view exposes message");
    CHECK(view.file() == "runtime.cpp" && view.line() == 42,
          "log view exposes source location");
    CHECK(view.thread_id() == 7, "log view exposes thread id");
}

static void test_parallel_views() {
    VjParallelConfig config{4, 8, 64, true, false};
    vj::ParallelConfigView const config_view(&config);
    CHECK(config_view.thread_count() == 4 && config_view.min_chunk_size() == 8,
          "parallel view exposes configuration");
    CHECK(config_view.work_stealing() && !config_view.affinity(),
          "parallel view exposes scheduler flags");

    VjPipeline pipeline{};
    pipeline.stage_count = 2;
    pipeline.capacity = 4;
    vj::PipelineView const pipeline_view(&pipeline);
    CHECK(pipeline_view.stage_count() == 2 && pipeline_view.capacity() == 4,
          "pipeline view exposes stage counts");
    CHECK(vj::PipelineStageKind::Filter ==
              static_cast<vj::PipelineStageKind>(VJ_PIPELINE_FILTER),
          "pipeline stage kind is scoped");
    vj::ParallelContextGuard const empty_guard;
    CHECK(empty_guard.raw() == nullptr && !empty_guard.config(),
          "parallel context guard handles empty ownership");
}

static void test_semantic_analyzer_guard() {
    Arena* arena = arena_create(static_cast<size_t>(64) * 1024);
    CHECK(arena != nullptr, "arena_create for semantic analyzer guard");
    if (!arena) return;

    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    CHECK(types != nullptr && type_context_init(types, arena),
          "type context initializes for semantic analyzer guard");
    if (!types) {
        arena_destroy(arena);
        return;
    }

    auto owner = vj::semantic::SemanticAnalyzerGuard::create(nullptr, types, arena);
    CHECK(static_cast<bool>(owner), "semantic analyzer guard owns created analyzer");
    CHECK(owner.raw() != nullptr, "semantic analyzer guard exposes raw view");

    auto moved = std::move(owner);
    CHECK(!owner && moved, "semantic analyzer guard is move-only and transfers ownership");
    moved.reset();
    CHECK(!moved, "semantic analyzer guard reset releases analyzer");
    type_context_destroy(types);
    arena_destroy(arena);
}

static void test_checked_conversion_evidence() {
    Arena* arena = arena_create(static_cast<size_t>(64) * 1024);
    CHECK(arena != nullptr, "conversion evidence arena");
    if (!arena) return;
    TypeContext types{};
    const bool types_ready = type_context_init(&types, arena);
    CHECK(types_ready, "conversion evidence types");
    if (!types_ready) { arena_destroy(arena); return; }
    SymbolTable* symbols = symbol_table_create();
    CHECK(symbols != nullptr, "conversion evidence symbols");
    if (!symbols) { type_context_destroy(&types); arena_destroy(arena); return; }
    TypeChecker checker{};
    const bool checker_ready = type_checker_init(&checker, &types, symbols, arena);
    CHECK(checker_ready, "conversion evidence checker");
    if (!checker_ready) {
        symbol_table_destroy(symbols); type_context_destroy(&types); arena_destroy(arena); return;
    }
    const Location location{};
    ASTExpr* input = ast_integer_lit(arena, 42, location);
    ASTDecl* declaration = ast_var_decl(arena, "wrapped", 7, input, true, location);
    declaration->as.var.type_expr = ast_type_nullable(arena,
        ast_type_named(arena, "int", 3, location), location);
    CHECK(type_check_var_decl(&checker, &declaration->as.var, location), "checked nullable declaration");
    const auto* conversion = input->checked_conversion;
    CHECK(conversion && conversion->kind == ASTCheckedConversionKind::Contextual,
        "nullable initialization retains its accepted use-site conversion");
    CHECK(conversion && type_equal(conversion->source_type, type_int(&types)) &&
        type_equal(conversion->target_type, declaration->as.var.checked_binding->type),
        "conversion borrows exact checked source and target types");
    CHECK(type_equal(input->inferred_type, type_int(&types)), "source expression type is not rewritten");
    ASTExpr* absent = ast_null_lit(arena, location);
    ASTDecl* absent_declaration = ast_var_decl(arena, "absent", 6, absent, false, location);
    absent_declaration->as.var.type_expr = declaration->as.var.type_expr;
    CHECK(type_check_var_decl(&checker, &absent_declaration->as.var, location), "checked absent declaration");
    CHECK(absent->checked_conversion &&
        absent->checked_conversion->source_type->kind == TYPE_NULL,
        "absence conversion retains its original null type");

    TypeGuard guard{};
    guard.kind = TypeGuardKind::GUARD_NULL_CHECK;
    guard.dir = TypeGuardDirection::GUARD_POSITIVE;
    guard.var_name = "wrapped"; guard.var_name_len = 7;
    guard.original_type = declaration->as.var.checked_binding->type;
    guard.narrowed_type = type_int(&types);
    type_guard_enter_scope(&checker.guard_context);
    type_guard_apply(&checker.guard_context, &guard);
    ASTExpr* read = ast_identifier(arena, "wrapped", 7, location);
    CHECK(type_equal(type_check_expr(&checker, read), type_int(&types)), "checked guarded identifier");
    CHECK(read->checked_conversion &&
        read->checked_conversion->kind == ASTCheckedConversionKind::FlowNarrowing &&
        read->checked_conversion->storage_binding == declaration->as.var.checked_binding,
        "flow proof retains its canonical storage binding");
    ASTDecl* reinjected = ast_var_decl(arena, "reinjected", 10, read, false, location);
    reinjected->as.var.type_expr = declaration->as.var.type_expr;
    CHECK(type_check_var_decl(&checker, &reinjected->as.var, location), "checked reinjection");
    CHECK(read->checked_conversion && read->checked_conversion->previous &&
        read->checked_conversion->kind == ASTCheckedConversionKind::Contextual &&
        read->checked_conversion->previous->kind == ASTCheckedConversionKind::FlowNarrowing,
        "narrowing and use-site conversion retain ordered evidence");
    ASTExpr* clone = ast_clone_expr(arena, read, ASTCloneFlags::AST_CLONE_DEFAULT);
    CHECK(clone && !clone->checked_conversion && !clone->as.identifier.checked_binding,
        "clones cannot retain session conversion or storage evidence");
    ASTExpr* grouped_read = ast_identifier(arena, "wrapped", 7, location);
    ASTExpr* grouping = ast_grouping_expr(arena, grouped_read, location);
    CHECK(type_equal(type_check_expr(&checker, grouping), type_int(&types)) &&
        grouped_read->checked_conversion, "guarded grouping checks its child proof");
    type_guard_exit_scope(&checker.guard_context);
    CHECK(type_equal(type_check_expr(&checker, read), guard.original_type) &&
        !read->checked_conversion, "unguarded recheck clears stale narrowing evidence");
    CHECK(type_equal(type_check_expr(&checker, grouping), guard.original_type) &&
        !grouped_read->checked_conversion,
        "grouping recheck after guard exit cannot reuse a narrowed child type");

    ASTExpr* target = ast_identifier(arena, "wrapped", 7, location);
    ASTExpr* value = ast_integer_lit(arena, 7, location);
    ASTExpr* assignment = ast_assign_expr(arena, target, ASTTokenKind::ASSIGN, value, location);
    CHECK(type_equal(type_check_expr(&checker, assignment), type_int(&types)),
        "assignment expression preserves original input type");
    CHECK(assignment->as.assign.checked_storage_conversion &&
        !value->checked_conversion && !assignment->checked_conversion,
        "assignment storage conversion does not convert its expression result");
    ASTExpr* assignment_clone = ast_clone_expr(arena, assignment, ASTCloneFlags::AST_CLONE_DEFAULT);
    CHECK(assignment_clone && !assignment_clone->as.assign.checked_storage_conversion,
        "assignment clones clear storage conversion evidence");

    symbol_set_type(declaration->as.var.checked_binding, type_int(&types));
    CHECK(type_equal(type_check_expr(&checker, assignment), type_int(&types)) &&
        !assignment->as.assign.checked_storage_conversion,
        "assignment recheck rebuilds evidence after target storage type changes");

    declaration->as.var.type_expr = ast_type_named(arena, "int", 3, location);
    CHECK(type_check_var_decl(&checker, &declaration->as.var, location) && !input->checked_conversion,
        "identity-context recheck clears old injection evidence");
    ASTExpr* elements[]{ast_integer_lit(arena, 13, location), ast_null_lit(arena, location)};
    ASTExpr* array = ast_array_lit(arena, elements, 2, location);
    ASTDecl* array_declaration = ast_var_decl(arena, "values", 6, array, true, location);
    array_declaration->as.var.type_expr = ast_type_array(arena,
        ast_type_nullable(arena, ast_type_named(arena, "int", 3, location), location), location);
    CHECK(type_check_var_decl(&checker, &array_declaration->as.var, location),
        "nullable array declaration records element conversions");
    const auto* element_conversion = elements[0]->checked_conversion;
    ASTExpr* index = ast_index_expr(arena, ast_identifier(arena, "values", 6, location),
        ast_integer_lit(arena, 0, location), location);
    CHECK(type_equal(type_check_expr(&checker, index),
        array_declaration->as.var.checked_binding->type->as.array.element_type),
        "constant array indexing preserves the declared nullable element type");
    CHECK(element_conversion && elements[0]->checked_conversion == element_conversion,
        "array indexing cannot recheck and erase initializer conversion evidence");

    CHECK(checker.error_count == 0, "conversion evidence does not introduce semantic errors");
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    type_context_destroy(&types);
    arena_destroy(arena);
}

static void test_type_checker_view() {
    TypeError errors[2]{};
    errors[0].code = TYPE_ERR_TYPE_MISMATCH;
    errors[1].code = TYPE_ERR_UNDEFINED_VARIABLE;
    TypeChecker checker{};
    checker.errors = errors;
    checker.error_count = 2;
    TypeCacheEntry type_cache[1]{{1, 2, true, 3}};
    VarInitCacheEntry initializer_cache[1]{{nullptr, nullptr}};
    checker.type_cache = type_cache;
    checker.type_cache_size = 1;
    checker.var_init_cache = initializer_cache;
    checker.var_init_cache_size = 1;

    vj::TypeCheckerView const view(&checker);
    CHECK(view && view.errors().size() == 2, "type checker view exposes error span");
    CHECK(view.error(0) == &errors[0] && view.error(1) == &errors[1],
          "type checker view preserves error order");
    CHECK(view.error(2) == nullptr, "type checker view rejects out-of-range error");
    CHECK(view.type_cache().size() == 1 && view.type_cache()[0].type1_id == 1,
          "type checker view exposes type cache");

    CHECK(view.variable_initializers().size() == 1,
          "type checker view exposes initializer cache");
    CHECK(vj::TypeCheckerView{}.errors().empty(), "empty type checker view has no errors");
}

static void test_generic_context_view() {
    const char* names[] = {"T", "U"};
    size_t lengths[] = {1, 1};
    Type* types[] = {reinterpret_cast<Type*>(0x10), reinterpret_cast<Type*>(0x20)};
    Type* constraints[] = {nullptr, reinterpret_cast<Type*>(0x30)};
    GenericContext context{};
    context.param_names = names;
    context.param_name_lengths = lengths;
    context.param_types = types;
    context.param_constraints = constraints;
    context.param_count = 2;

    vj::GenericContextView const view(&context);
    CHECK(view.size() == 2 && view.name(0) == "T" && view.name(1) == "U",
          "generic context view exposes bounded names");
    CHECK(view.type(0) == types[0] && view.constraint(1) == constraints[1],
          "generic context view exposes typed entries");
    CHECK(view.name(2).empty() && view.type(2) == nullptr && view.constraint(2) == nullptr,
          "generic context view rejects out-of-range entries");
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

int main() {
    std::printf("=== Phase 6 C++20 Semantic Wrapper Tests ===\n");

    // symbol_table_view.hpp
    test_symbol_kind_enum();
    test_symbol_table_view_define_lookup();
    test_scope_handle_raii();

    // type_view.hpp
    test_type_kind_enum();
    test_type_view_predicates();
    test_runtime_type_info_view();
    test_compiler_worker_ownership_contract();
    test_startup_restore_state_enum();
    test_workflow_runtime_status_enum();
    test_vm_result_view_complete_codes();
    test_test_runner_ownership_contract();
    test_build_ownership_contract();
    test_async_typed_enums();
    test_module_view();
    test_workflow_result_views();
    test_workflow_durable_result_views();
    test_logging_record_view();
    test_parallel_views();
    test_semantic_analyzer_guard();
    test_type_checker_view();
    test_checked_conversion_evidence();
    test_generic_context_view();

    // semantic_diag.hpp
    test_diag_severity_enum();
    test_diag_collector_view_empty();
    test_diag_collector_view_with_error();

    if (g_failures == 0) {
        std::printf("PASSED  %d/%d tests\n", g_tests, g_tests);
        return 0;
    }
    std::printf("FAILED  %d/%d tests\n", g_tests - g_failures, g_tests);
    return 1;
}
