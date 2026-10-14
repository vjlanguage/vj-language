/**
 * @file test_cpp20_public_api.cpp
 * @brief Compile and link examples for the maintained C++20 public views.
 */

#include "vj/async_view.hpp"
#include "vj/allocator_view.hpp"
#include "vj/ast.hpp"
#include "vj/ast_factory.hpp"
#include "vj/backend_view.hpp"
#include "vj/bytecode_view.hpp"
#include "vj/benchmark_view.hpp"
#include "vj/bytecode.hpp"
#include "vj/buffer_view.hpp"
#include "vj/cfg.hpp"
#include "vj/sandbox_view.hpp"
#include "vj/secure_random_view.hpp"
#include "vj/str_compress_view.hpp"
#include "vj/testing_view.hpp"
#include "vj/token_stream_view.hpp"
#include "vj/type_infer_view.hpp"
#include "vj/type_view.hpp"
#include "vj/type_checker_view.hpp"
#include "vj/value.hpp"
#include "vj/build_view.hpp"
#include "vj/cache_opt.hpp"
#include "vj/compiler_worker_view.hpp"
#include "vj/compiler_worker.hpp"
#include "vj/ffi_view.hpp"
#include "vj/monomorph_view.hpp"
#include "vj/pgo_view.hpp"
#include "vj/ir_utils_view.hpp"
#include "vj/comptime_eval_view.hpp"
#include "vj/collections_view.hpp"
#include "vj/concurrency_view.hpp"
#include "vj/crypto_view.hpp"
#include "vj/json_view.hpp"
#include "vj/xml_view.hpp"
#include "vj/dce_view.hpp"
#include "vj/debug_server_view.hpp"
#include "vj/error_suggest_view.hpp"
#include "vj/exception_view.hpp"
#include "vj/db_view.hpp"
#include "vj/db_sqlite.hpp"
#include "vj/dfa_state_view.hpp"
#include "vj/ast_decl_view.hpp"
#include "vj/ast_expr_view.hpp"
#include "vj/ast_literal_view.hpp"
#include "vj/ast_visitor.hpp"
#include "vj/workflow_runtime.hpp"
#include "vj/workflow_native.hpp"
#include "vj/workflow_state_store_view.hpp"
#include "vj/ssa_opt.hpp"
#include "vj/ast_mutate_view.hpp"
#include "vj/docgen.hpp"
#include "vj/devirt_view.hpp"
#include "vj/event_loop_view.hpp"
#include "vj/escape_view.hpp"
#include "vj/hashtable_view.hpp"
#include "vj/http_view.hpp"
#include "vj/hot_reload_view.hpp"
#include "vj/io_view.hpp"
#include "vj/ir.hpp"
#include "vj/logging_view.hpp"
#include "vj/js_promise_view.hpp"
#include "vj/lazy_init.hpp"
#include "vj/linker_diagnostics_view.hpp"
#include "vj/linker_view.hpp"
#include "vj/linter_view.hpp"
#include "vj/leak_detect_view.hpp"
#include "vj/l5_view.hpp"
#include "vj/llstar_view.hpp"
#include "vj/llvm_backend_view.hpp"
#include "vj/lockfree_view.hpp"
#include "vj/runtime_ds_view.hpp"
#include "vj/semantic_error_view.hpp"
#include "vj/semantic_analyzer_view.hpp"
#include "vj/symbol_table_view.hpp"
#include "vj/scope_view.hpp"
#include "vj/resolver_view.hpp"
#include "vj/regex_view.hpp"
#include "vj/regalloc_view.hpp"
#include "vj/repl_view.hpp"
#include "vj/module_view.hpp"
#include "vj/monomorph.hpp"
#include "vj/mem_compact_view.hpp"
#include "vj/mem_profile_view.hpp"
#include "vj/memo_table_view.hpp"
#include "vj/module.hpp"
#include "vj/native_codegen_view.hpp"
#include "vj/native.hpp"
#include "vj/obj_size.hpp"
#include "vj/opt_pass_view.hpp"
#include "vj/opt_bench.hpp"
#include "vj/object_file_view.hpp"
#include "vj/parallel_view.hpp"
#include "vj/path.hpp"
#include "vj/shape.hpp"
#include "vj/shape_view.hpp"
#include "vj/stdlib.hpp"
#include "vj/grammar.hpp"
#include "vj/grammar_view.hpp"
#include "vj/gen_gc_view.hpp"
#include "vj/token.hpp"
#include "vj/optimizer_view.hpp"
#include "vj/optimizer_state_view.hpp"
#include "vj/package_view.hpp"
#include "vj/platform_guard.hpp"
#include "vj/perf_tracker_view.hpp"
#include "vj/profiler_view.hpp"
#include "vj/test_runner_view.hpp"
#include "vj/types_view.hpp"
#include "vj/vector_view.hpp"
#include "vj/vm_debug.hpp"
#include "vj/vm_result.hpp"
#include "vj/workflow_durable_result_view.hpp"
#include "vj/workflow_callback_view.hpp"
#include "vj/workflow_runtime_view.hpp"
#include "vj/workflow_ir_view.hpp"
#include "vj/workflow_artifact_view.hpp"
#include "vj/workflow_vm_view.hpp"
#include "vj/workflow_result_view.hpp"
#include "vj/wasm_view.hpp"
#include "vj/parser/parse_state.hpp"
#include "vj/parser/parser_session.hpp"

#include <type_traits>

static_assert(!std::is_copy_constructible_v<vj::ParallelContextGuard>);
static_assert(std::is_move_constructible_v<vj::ParallelContextGuard>);
static_assert(std::is_trivially_copyable_v<vj::ParallelArrayView>);
static_assert(!std::is_copy_constructible_v<vj::ParallelArrayGuard>);
static_assert(std::is_move_constructible_v<vj::ParallelArrayGuard>);
static_assert(std::is_trivially_copyable_v<vj::ScopeView>);
static_assert(!std::is_copy_constructible_v<vj::ResolverGuard>);
static_assert(std::is_move_constructible_v<vj::ResolverGuard>);
static_assert(!std::is_copy_constructible_v<vj::TypeCheckerGuard>);
static_assert(std::is_move_constructible_v<vj::TypeCheckerGuard>);
static_assert(std::is_same_v<decltype(std::declval<vj::TypeCheckerView>().errors()),
                             std::span<const TypeError>>);
static_assert(std::is_trivially_copy_constructible_v<vj::GenericContextView>);
static_assert(!std::is_copy_constructible_v<vj::TypeInferGuard>);
static_assert(std::is_move_constructible_v<vj::TypeInferGuard>);
static_assert(!std::is_copy_constructible_v<vj::GenGcGuard>);
static_assert(std::is_move_constructible_v<vj::GenGcGuard>);
static_assert(!std::is_copy_constructible_v<vj::ShapeRegistryGuard>);
static_assert(std::is_move_constructible_v<vj::ShapeRegistryGuard>);
static_assert(!std::is_copy_constructible_v<vj::ShapedObjectGuard>);
static_assert(std::is_move_constructible_v<vj::ShapedObjectGuard>);
static_assert(!std::is_copy_constructible_v<vj::FastAllocatorGuard>);
static_assert(std::is_move_constructible_v<vj::FastAllocatorGuard>);
static_assert(!std::is_copy_constructible_v<vj::ObjectPoolGuard>);
static_assert(std::is_move_constructible_v<vj::ObjectPoolGuard>);
static_assert(std::is_move_constructible_v<vj::SchedulerGuard>);
static_assert(std::is_move_constructible_v<vj::ChannelGuard>);
static_assert(std::is_move_constructible_v<vj::MutexGuard>);
static_assert(std::is_move_constructible_v<vj::SemaphoreGuard>);
static_assert(std::is_move_constructible_v<vj::BarrierGuard>);
static_assert(std::is_move_constructible_v<vj::CondVarGuard>);
static_assert(std::is_move_constructible_v<vj::WaitGroupGuard>);
static_assert(std::is_move_constructible_v<vj::BytecodeModuleGuard>);
static_assert(std::is_move_constructible_v<vj::CodeBufferGuard>);
static_assert(std::is_move_constructible_v<vj::BackendOutputGuard>);
static_assert(std::is_enum_v<PropertyAttributes>);
static_assert(!std::is_convertible_v<PropertyAttributes, int>);
using AstBinaryTypedConstructor = ASTExpr* (*)(Arena*, ASTExpr*, ASTTokenKind, ASTExpr*, Location);
using AstUnaryTypedConstructor = ASTExpr* (*)(Arena*, ASTTokenKind, ASTExpr*, bool, Location);
using AstAssignTypedConstructor = ASTExpr* (*)(Arena*, ASTExpr*, ASTTokenKind, ASTExpr*, Location);
using AstFuncTypedConstructor = ASTDecl* (*)(Arena*, const char*, size_t, ASTParam*, size_t,
                                             ASTStmt*, const char*, size_t, bool, bool,
                                             ASTTokenKind, const char*, size_t, Location);
using AstVarLocationConstructor = ASTDecl* (*)(Arena*, const char*, size_t, ASTExpr*, bool,
                                               vj::parser::ParserTokenLocation);
using AstFuncLocationConstructor = ASTDecl* (*)(Arena*, const char*, size_t, ASTParam*, size_t,
                                                ASTStmt*, const char*, size_t, bool, bool,
                                                ASTTokenKind, const char*, size_t,
                                                vj::parser::ParserTokenLocation);
using AstDestructLocationConstructor = ASTDecl* (*)(Arena*, ASTPattern*, ASTExpr*, bool,
                                                    vj::parser::ParserTokenLocation);
static_assert(std::is_same_v<decltype(static_cast<AstBinaryTypedConstructor>(&ast_binary_expr)),
                             AstBinaryTypedConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstUnaryTypedConstructor>(&ast_unary_expr)),
                             AstUnaryTypedConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstAssignTypedConstructor>(&ast_assign_expr)),
                             AstAssignTypedConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstFuncTypedConstructor>(&ast_func_decl)),
                             AstFuncTypedConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstVarLocationConstructor>(&ast_var_decl)),
                             AstVarLocationConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstFuncLocationConstructor>(&ast_func_decl)),
                             AstFuncLocationConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstDestructLocationConstructor>(
                                 &ast_destruct_decl)), AstDestructLocationConstructor>);
using AstExprLocationConstructor = ASTExpr* (*)(Arena*, ASTExpr*, ASTTokenKind, ASTExpr*,
                                                vj::parser::ParserTokenLocation);
using AstUnaryLocationConstructor = ASTExpr* (*)(Arena*, ASTTokenKind, ASTExpr*, bool,
                                                 vj::parser::ParserTokenLocation);
using AstAssignLocationConstructor = ASTExpr* (*)(Arena*, ASTExpr*, ASTTokenKind, ASTExpr*,
                                                  vj::parser::ParserTokenLocation);
static_assert(std::is_same_v<decltype(static_cast<AstExprLocationConstructor>(&ast_binary_expr)),
                             AstExprLocationConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstUnaryLocationConstructor>(&ast_unary_expr)),
                             AstUnaryLocationConstructor>);
static_assert(std::is_same_v<decltype(static_cast<AstAssignLocationConstructor>(&ast_assign_expr)),
                             AstAssignLocationConstructor>);
using AstLiteralLocation = ASTExpr* (*)(Arena*, long long,
                                        vj::parser::ParserTokenLocation);
using AstFloatLocation = ASTExpr* (*)(Arena*, double,
                                      vj::parser::ParserTokenLocation);
using AstStringLocation = ASTExpr* (*)(Arena*, const char*, size_t,
                                       vj::parser::ParserTokenLocation);
using AstBoolLocation = ASTExpr* (*)(Arena*, bool, vj::parser::ParserTokenLocation);
using AstNullLocation = ASTExpr* (*)(Arena*, vj::parser::ParserTokenLocation);
using AstIdentifierLocation = ASTExpr* (*)(Arena*, const char*, size_t,
                                           vj::parser::ParserTokenLocation);
static_assert(std::is_same_v<decltype(static_cast<AstLiteralLocation>(&ast_integer_lit)),
                             AstLiteralLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstFloatLocation>(&ast_float_lit)),
                             AstFloatLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstStringLocation>(&ast_string_lit)),
                             AstStringLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstBoolLocation>(&ast_bool_lit)),
                             AstBoolLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstNullLocation>(&ast_null_lit)),
                             AstNullLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstIdentifierLocation>(&ast_identifier)),
                             AstIdentifierLocation>);
using AstCallLocation = ASTExpr* (*)(Arena*, ASTExpr*, ASTExpr**, size_t,
                                     vj::parser::ParserTokenLocation);
using AstIndexLocation = ASTExpr* (*)(Arena*, ASTExpr*, ASTExpr*,
                                      vj::parser::ParserTokenLocation);
using AstMemberLocation = ASTExpr* (*)(Arena*, ASTExpr*, const char*, size_t,
                                       vj::parser::ParserTokenLocation);
using AstArrayLocation = ASTExpr* (*)(Arena*, ASTExpr**, size_t,
                                      vj::parser::ParserTokenLocation);
using AstTupleLocation = ASTExpr* (*)(Arena*, ASTExpr**, size_t,
                                      vj::parser::ParserTokenLocation);
using AstInterpolatedLocation = ASTExpr* (*)(Arena*, ASTInterpPart*, size_t,
                                             vj::parser::ParserTokenLocation);
using AstTernaryLocation = ASTExpr* (*)(Arena*, ASTExpr*, ASTExpr*, ASTExpr*,
                                        vj::parser::ParserTokenLocation);
using AstGroupingLocation = ASTExpr* (*)(Arena*, ASTExpr*,
                                         vj::parser::ParserTokenLocation);
using AstGenericCallLocation = ASTExpr* (*)(Arena*, ASTExpr*, ASTTypeExpr**, size_t,
                                            ASTExpr**, size_t,
                                            vj::parser::ParserTokenLocation);
using AstDestructAssignLocation = ASTExpr* (*)(Arena*, ASTPattern*, ASTExpr*,
                                               vj::parser::ParserTokenLocation);
using AstLambdaLocation = ASTExpr* (*)(Arena*, ASTParam*, size_t, ASTExpr*, ASTStmt*,
                                       vj::parser::ParserTokenLocation);
using AstComptimeLocation = ASTExpr* (*)(Arena*, ASTExpr*, ASTStmt*, bool,
                                         vj::parser::ParserTokenLocation);
using AstMacroCallLocation = ASTExpr* (*)(Arena*, const char*, size_t, ASTExpr**, size_t,
                                          vj::parser::ParserTokenLocation);
using AstMatchLocation = ASTExpr* (*)(Arena*, ASTExpr*, ASTMatchArm*, size_t,
                                      vj::parser::ParserTokenLocation);
using AstCastLocation = ASTExpr* (*)(Arena*, ASTExpr*, ASTTypeExpr*,
                                     vj::parser::ParserTokenLocation);
static_assert(std::is_same_v<decltype(static_cast<AstCallLocation>(&ast_call_expr)),
                             AstCallLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstIndexLocation>(&ast_index_expr)),
                             AstIndexLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstMemberLocation>(&ast_member_expr)),
                             AstMemberLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstArrayLocation>(&ast_array_lit)),
                             AstArrayLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstTupleLocation>(&ast_tuple_lit)),
                             AstTupleLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstInterpolatedLocation>(&ast_interpolated_str)),
                             AstInterpolatedLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstTernaryLocation>(&ast_ternary_expr)),
                             AstTernaryLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstGroupingLocation>(&ast_grouping_expr)),
                             AstGroupingLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstGenericCallLocation>(
                                 &ast_call_expr_with_type_args)), AstGenericCallLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstDestructAssignLocation>(
                                 &ast_destruct_assign_expr)), AstDestructAssignLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstLambdaLocation>(&ast_lambda_expr)),
                             AstLambdaLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstComptimeLocation>(&ast_comptime_expr)),
                             AstComptimeLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstMacroCallLocation>(&ast_macro_call_expr)),
                             AstMacroCallLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstMatchLocation>(&ast_match_expr)),
                             AstMatchLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstCastLocation>(&ast_cast_expr)),
                             AstCastLocation>);
using GrammarTokenConstructor = RuleElement* (*)(Arena*, GrammarTokenKind);
using GrammarTokenTextConstructor = RuleElement* (*)(Arena*, GrammarTokenKind, const char*);
using GrammarPredictor = int (*)(Grammar*, int, GrammarTokenKind);
static_assert(std::is_same_v<decltype(static_cast<GrammarTokenConstructor>(&element_token)),
                             GrammarTokenConstructor>);
static_assert(std::is_same_v<decltype(static_cast<GrammarTokenTextConstructor>(&element_token_text)),
                             GrammarTokenTextConstructor>);
static_assert(std::is_same_v<decltype(static_cast<GrammarPredictor>(&grammar_predict_unique_alternative)),
                             GrammarPredictor>);
using TypeBinaryResult = Type* (*)(TypeChecker*, ASTTokenKind, const Type*, const Type*);
using TypeUnaryResult = Type* (*)(TypeChecker*, ASTTokenKind, const Type*);
static_assert(std::is_same_v<decltype(static_cast<TypeBinaryResult>(&type_binary_result)),
                             TypeBinaryResult>);
static_assert(std::is_same_v<decltype(static_cast<TypeUnaryResult>(&type_unary_result)),
                             TypeUnaryResult>);
using TypedVarCheck = bool (*)(TypeChecker*, const ASTVarDecl*,
                               vj::parser::ParserTokenLocation);
using TypedFuncCheck = bool (*)(TypeChecker*, const ASTFuncDecl*,
                                vj::parser::ParserTokenLocation);
using TypedDestructCheck = bool (*)(TypeChecker*, const ASTDestructDecl*,
                                    vj::parser::ParserTokenLocation);
static_assert(std::is_same_v<decltype(static_cast<TypedVarCheck>(&type_check_var_decl)),
                             TypedVarCheck>);
static_assert(std::is_same_v<decltype(static_cast<TypedFuncCheck>(&type_check_func_decl)),
                             TypedFuncCheck>);
static_assert(std::is_same_v<decltype(static_cast<TypedDestructCheck>(&type_check_destruct_decl)),
                             TypedDestructCheck>);
using TypedAddError = void (*)(TypeChecker*, TypeErrorSeverity, TypeErrorCode, const char*,
                               vj::parser::ParserTokenLocation, const Type*, const Type*);
using TypedAddErrorFmt = void (*)(TypeChecker*, TypeErrorSeverity, TypeErrorCode,
                                  vj::parser::ParserTokenLocation, const Type*, const Type*,
                                  const char*, ...);
using TypedGenericError = void (*)(TypeChecker*, TypeErrorCode,
                                   vj::parser::ParserTokenLocation, const char*, ...);
static_assert(std::is_same_v<decltype(static_cast<TypedAddError>(&type_checker_add_error)),
                             TypedAddError>);
static_assert(std::is_same_v<decltype(static_cast<TypedAddErrorFmt>(&type_checker_add_error_fmt)),
                             TypedAddErrorFmt>);
static_assert(std::is_same_v<decltype(static_cast<TypedGenericError>(&type_checker_generic_error)),
                             TypedGenericError>);
using LlstarMatch = bool (*)(LLStarParser*, vj::parser::ParserTokenKind);
using LlstarMatchText = bool (*)(LLStarParser*, vj::parser::ParserTokenKind, const char*);
using LlstarExpected = void (*)(LLStarParser*, vj::parser::ParserTokenKind);
static_assert(std::is_same_v<decltype(static_cast<LlstarMatch>(&llstar_match)), LlstarMatch>);
static_assert(std::is_same_v<decltype(static_cast<LlstarMatchText>(&llstar_match_text)),
                             LlstarMatchText>);
static_assert(std::is_same_v<decltype(static_cast<LlstarExpected>(&llstar_error_expected)),
                             LlstarExpected>);
using DfaAddTransition = bool (*)(DFAState*, DFATokenKind, DFAState*, Arena*);
using DfaGetTransition = DFAState* (*)(const DFAState*, DFATokenKind);
static_assert(std::is_same_v<decltype(static_cast<DfaAddTransition>(&dfa_state_add_transition)),
                             DfaAddTransition>);
static_assert(std::is_same_v<decltype(static_cast<DfaGetTransition>(&dfa_state_get_transition)),
                             DfaGetTransition>);
using FriendlyName = const char* (*)(vj::parser::ParserTokenKind);
using CommonlyConfused = bool (*)(vj::parser::ParserTokenKind,
                                  vj::parser::ParserTokenKind);
using MatchingDelimiter = vj::parser::ParserTokenKind (*)(vj::parser::ParserTokenKind);
using LikelyTypo = bool (*)(vj::parser::ParserTokenKind, const char*, size_t,
                            vj::parser::ParserTokenKind);
using SuggestMissing = void (*)(const vj::parser::SuggestionContextView&, SuggestionResult*);
using SuggestUnexpected = void (*)(const vj::parser::SuggestionContextView&, SuggestionResult*);
using SuggestContext = void (*)(const vj::parser::SuggestionContextView&, int, SuggestionResult*);
using SuggestError = void (*)(const vj::parser::SuggestionContextView&, std::string_view,
                              SuggestionResult*);
static_assert(std::is_same_v<decltype(static_cast<FriendlyName>(&token_friendly_name)),
                             FriendlyName>);
static_assert(std::is_same_v<decltype(static_cast<CommonlyConfused>(&are_commonly_confused)),
                             CommonlyConfused>);
static_assert(std::is_same_v<decltype(static_cast<MatchingDelimiter>(&get_matching_delimiter)),
                             MatchingDelimiter>);
static_assert(std::is_same_v<decltype(static_cast<LikelyTypo>(&is_likely_typo)), LikelyTypo>);
static_assert(std::is_same_v<decltype(static_cast<SuggestMissing>(&suggest_for_missing_token)),
                             SuggestMissing>);
static_assert(std::is_same_v<decltype(static_cast<SuggestUnexpected>(&suggest_for_unexpected_token)),
                             SuggestUnexpected>);
static_assert(std::is_same_v<decltype(static_cast<SuggestContext>(&suggest_for_context_error)),
                             SuggestContext>);
static_assert(std::is_same_v<decltype(static_cast<SuggestError>(&suggest_for_error)), SuggestError>);
using LlstarCurrentView = vj::parser::ParserTokenView (*)(LLStarParser*);
using LlstarLookaheadView = vj::parser::ParserTokenView (*)(LLStarParser*, int);
using LlstarHistoryView = vj::parser::ParserTokenView (*)(LLStarParser*, int);
static_assert(std::is_same_v<decltype(&llstar_current_token_view), LlstarCurrentView>);
static_assert(std::is_same_v<decltype(&llstar_lookahead_view), LlstarLookaheadView>);
static_assert(std::is_same_v<decltype(&llstar_history_token_view), LlstarHistoryView>);
using LlstarErrorLocationView = vj::parser::ParserTokenLocation (*)(LLStarParser*);
using LlstarErrorLexemeView = std::string_view (*)(LLStarParser*);
static_assert(std::is_same_v<decltype(&llstar_error_location_view), LlstarErrorLocationView>);
static_assert(std::is_same_v<decltype(&llstar_error_lexeme_view), LlstarErrorLexemeView>);
using AstMutateOp = ASTMutateResult (*)(ASTExpr*, ASTTokenKind);
using AstMutateExprLocation = ASTMutateResult (*)(ASTExpr*,
                                                  vj::parser::ParserTokenLocation);
using AstMutateStmtLocation = ASTMutateResult (*)(ASTStmt*,
                                                  vj::parser::ParserTokenLocation);
using AstMutateDeclLocation = ASTMutateResult (*)(ASTDecl*,
                                                  vj::parser::ParserTokenLocation);
static_assert(std::is_same_v<decltype(static_cast<AstMutateOp>(&ast_mutate_binary_op)),
                             AstMutateOp>);
static_assert(std::is_same_v<decltype(static_cast<AstMutateOp>(&ast_mutate_unary_op)),
                             AstMutateOp>);
static_assert(std::is_same_v<decltype(static_cast<AstMutateExprLocation>(
                                 &ast_mutate_expr_location)), AstMutateExprLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstMutateStmtLocation>(
                                 &ast_mutate_stmt_location)), AstMutateStmtLocation>);
static_assert(std::is_same_v<decltype(static_cast<AstMutateDeclLocation>(
                                 &ast_mutate_decl_location)), AstMutateDeclLocation>);
using TokenNameLookup = const char* (*)(vj::lexer::TokenType);
using TokenSemiLookup = bool (*)(vj::lexer::TokenType);
using TokenArityLookup = vj::lexer::OperatorOverloadArity (*)(vj::lexer::TokenType);
static_assert(std::is_same_v<decltype(static_cast<TokenNameLookup>(&token_type_to_string)),
                             TokenNameLookup>);
static_assert(std::is_same_v<decltype(static_cast<TokenSemiLookup>(&token_should_insert_semicolon)),
                             TokenSemiLookup>);
static_assert(std::is_same_v<decltype(static_cast<TokenArityLookup>(&token_operator_overload_arity)),
                             TokenArityLookup>);
static_assert(std::is_enum_v<vj::codegen::OptimizerPass>);
static_assert(!std::is_convertible_v<vj::codegen::OptimizerPass, int>);
using OptimizerPassName = const char* (*)(vj::codegen::OptimizerPass);
static_assert(std::is_same_v<decltype(static_cast<OptimizerPassName>(&vj_opt_pass_name)),
                             OptimizerPassName>);
static_assert(std::is_enum_v<BackendPassKind>);
static_assert(!std::is_convertible_v<BackendPassKind, int>);
static_assert(sizeof(BackendPassKind) == sizeof(uint8_t));
static_assert(sizeof(PropertyAttributes) == sizeof(uint8_t));
static_assert(!std::is_copy_constructible_v<vj::TestSuiteGuard>);
static_assert(!std::is_copy_constructible_v<vj::TestResultsGuard>);
static_assert(std::is_trivially_copyable_v<vj::TestContextView>);
static_assert(!std::is_copy_constructible_v<vj::BenchmarkGuard>);
static_assert(!std::is_copy_constructible_v<vj::LeakDetectorGuard>);
static_assert(std::is_move_constructible_v<vj::LeakDetectorGuard>);
static_assert(std::is_trivially_copyable_v<vj::LeakDetectorView>);
static_assert(!std::is_copy_constructible_v<vj::ModuleLoaderReadOnlyGuard>);
static_assert(std::is_move_constructible_v<vj::ModuleLoaderReadOnlyGuard>);
static_assert(std::is_trivially_copyable_v<vj::ModuleLoaderView>);
static_assert(std::is_same_v<decltype(std::declval<vj::ModuleView>().exported_symbols()),
                             std::span<const VJModuleSymbol>>);
static_assert(std::is_same_v<decltype(std::declval<vj::ModuleView>().dependencies()),
                             vj::ModuleViewRange>);
static_assert(!std::is_copy_constructible_v<vj::L5CapabilityGuard>);
static_assert(std::is_move_constructible_v<vj::L5ArtifactGuard>);
static_assert(std::is_constructible_v<vj::L5ErrorView, const VjL5Error*>);
static_assert(std::is_constructible_v<vj::L5ExecutionResultView,
                                     const VjL5ExecutionResult*>);
static_assert(std::is_constructible_v<vj::L5PolicyView, const VjL5Policy*>);
static_assert(std::is_constructible_v<vj::SemanticErrorView, const SemanticError*>);
static_assert(std::is_constructible_v<vj::TypeInferErrorView, const InferError*>);
static_assert(std::is_constructible_v<vj::TypeInferSubstitutionView, const Substitution*>);
static_assert(!std::is_copy_constructible_v<vj::WorkflowArtifactGuard>);
static_assert(std::is_move_constructible_v<vj::WorkflowArtifactGuard>);
static_assert(std::is_constructible_v<vj::WorkflowArtifactView, const VjWorkflowArtifact*>);
static_assert(std::is_constructible_v<vj::WorkflowArtifactIdentityView,
                                     const VjWorkflowArtifactIdentity*>);
static_assert(std::is_constructible_v<vj::ComptimeValueView, const ComptimeValue*>);
static_assert(static_cast<int>(vj::IRInterpreterStatus::Stepped) == IR_INTERP_STEPPED);
static_assert(std::is_move_constructible_v<vj::IrValidatorGuard>);
static_assert(std::is_move_constructible_v<vj::IrInterpreterGuard>);
static_assert(std::is_move_constructible_v<vj::IrDebugSessionGuard>);
static_assert(!std::is_copy_constructible_v<vj::SemanticAnalyzerGuard>);
static_assert(std::is_move_constructible_v<vj::SemanticAnalyzerGuard>);
static_assert(!std::is_copy_constructible_v<vj::ReplGuard>);
static_assert(std::is_move_constructible_v<vj::ReplGuard>);
static_assert(!std::is_copy_constructible_v<vj::LinterGuard>);
static_assert(std::is_move_constructible_v<vj::LinterGuard>);
static_assert(std::is_move_constructible_v<vj::ConstPropStateGuard>);
static_assert(std::is_move_constructible_v<vj::CopyTableGuard>);
static_assert(std::is_move_constructible_v<vj::AvailableExpressionsGuard>);
static_assert(std::is_move_constructible_v<vj::RegAllocGuard>);
static_assert(std::is_move_constructible_v<vj::TargetMachineGuard>);
static_assert(std::is_move_constructible_v<vj::FileWatcherGuard>);
static_assert(std::is_move_constructible_v<vj::HotReloadGuard>);
static_assert(!std::is_copy_constructible_v<vj::DebugServerGuard>);
static_assert(std::is_move_constructible_v<vj::DebugServerGuard>);
static_assert(!std::is_copy_constructible_v<vj::PerfTrackerGuard>);
static_assert(std::is_move_constructible_v<vj::PerfTrackerGuard>);
static_assert(std::is_enum_v<vj::ExceptionType>);
static_assert(std::is_function_v<VjTestFunc>);
static_assert(std::is_function_v<VjTestFixtureFunc>);
static_assert(std::is_function_v<VjTestParamFunc>);
static_assert(std::is_enum_v<VjTestStatus>);
static_assert(std::is_enum_v<VjAssertType>);
static_assert(std::is_function_v<VjMicrotaskFn>);
static_assert(std::is_function_v<VjNextTickFn>);
static_assert(std::is_function_v<VjEventLoopHostPumpFn>);
static_assert(std::is_function_v<VjAsyncCallback>);
static_assert(std::is_function_v<VjAsyncTaskFn>);
static_assert(std::is_function_v<VjPollFn>);
static_assert(std::is_function_v<VjJsPromiseCallFn>);
static_assert(std::is_function_v<VjJsPromiseSettleFn>);
static_assert(std::is_function_v<VjFutureMapper>);
static_assert(std::is_function_v<VjFutureErrorHandler>);
static_assert(std::is_function_v<VJBenchFunc>);
static_assert(std::is_function_v<VJBenchSetupFunc>);
static_assert(std::is_function_v<VjStdlibFn>);
static_assert(std::is_function_v<VjTaskFunc>);
static_assert(std::is_function_v<VjDebugCallback>);
static_assert(std::is_function_v<VJHookCallback>);
static_assert(std::is_function_v<BackendFactory>);
static_assert(std::is_function_v<CFGBlockVisitor>);
static_assert(std::is_function_v<VjWalkCallback>);
static_assert(std::is_function_v<VjHttpHandler>);
static_assert(!std::is_copy_constructible_v<vj::ExceptionGuard>);
static_assert(std::is_move_constructible_v<vj::ExceptionGuard>);
static_assert(std::is_trivially_copyable_v<vj::ExceptionView>);
static_assert(std::is_constructible_v<vj::IRValidationResultView,
                                     const IRValidationResult*>);
#if defined(VJ_USE_LIBSODIUM) || defined(VJ_USE_MBEDTLS)
static_assert(static_cast<int>(vj::JwtValidationStatus::Ok) == VJ_JWT_OK);
#endif
static_assert(static_cast<int>(vj::LLVMTargetArchitecture::Host) == LLVM_TARGET_HOST);
static_assert(static_cast<int>(vj::LLVMOutputFileType::Object) == LLVM_OUTPUT_OBJECT);
static_assert(static_cast<int>(vj::LLVMOptimizationPass::Sroa) == LLVM_PASS_SROA);
static_assert(static_cast<int>(vj::LinkerSymbolVisibility::Public) == SYM_PUBLIC);
static_assert(static_cast<int>(vj::ObjectFileFormat::MachO) == OBJ_FORMAT_MACHO);
static_assert(std::is_trivially_copyable_v<vj::BenchResultView>);
static_assert(!std::is_copy_constructible_v<vj::BufferGuard>);
static_assert(!std::is_copy_constructible_v<vj::FileGuard>);
static_assert(std::is_move_constructible_v<vj::FileGuard>);
static_assert(std::is_trivially_copyable_v<vj::FileView>);
static_assert(std::is_trivially_copyable_v<vj::BufferView>);
static_assert(!std::is_copy_constructible_v<vj::DylibGuard>);
static_assert(std::is_move_constructible_v<vj::DylibGuard>);
static_assert(!std::is_copy_constructible_v<vj::SocketGuard>);
static_assert(std::is_move_constructible_v<vj::SocketGuard>);
static_assert(std::is_constructible_v<vj::ParallelMapCallback, void (*)(void*, void*)>);
static_assert(std::is_move_constructible_v<vj::WorkflowFailureTypeCallback>);
static_assert(std::is_move_constructible_v<vj::WorkflowIdempotencyLoadCallback>);
static_assert(std::is_move_constructible_v<vj::WorkflowChildCancellationCallback>);
static_assert(std::is_move_constructible_v<vj::WorkflowRaceTransitionAuditCallback>);
static_assert(std::is_move_constructible_v<vj::WorkflowRuntimeGuard>);
static_assert(std::is_move_constructible_v<vj::WorkflowMapReduceSnapshotGuard>);
static_assert(std::is_move_constructible_v<vj::WorkflowIrGuard>);
static_assert(std::is_constructible_v<vj::WorkflowOperationView,
                                     const VjWorkflowOperationSpec*>);
static_assert(std::is_constructible_v<vj::WorkflowArgumentView,
                                      const VjWorkflowArgumentSpec*>);
static_assert(std::is_constructible_v<vj::WorkflowChildBlockView,
                                      const VjWorkflowChildBlock*>);
static_assert(std::is_constructible_v<vj::WorkflowChoiceArmView,
                                      const VjWorkflowChoiceArm*>);
static_assert(std::is_constructible_v<vj::WorkflowMapView, const VjWorkflowMapSpec*>);
static_assert(std::is_constructible_v<vj::WorkflowReduceView, const VjWorkflowReduceSpec*>);
static_assert(std::is_constructible_v<vj::WorkflowActivityView,
                                      const VjWorkflowActivitySpec*>);
static_assert(std::is_constructible_v<vj::WorkflowSchemaView, const VjWorkflowSchemaSpec*>);
static_assert(std::is_constructible_v<vj::WorkflowValidationResultView,
                                      const VjWorkflowValidationResult*>);
static_assert(std::is_move_constructible_v<vj::WorkflowVmInstanceGuard>);
static_assert(!std::is_copy_constructible_v<vj::parser::ParseStateHandle>);
static_assert(std::is_move_constructible_v<vj::parser::ParseStateHandle>);
static_assert(std::is_constructible_v<vj::parser::ParseStateView, ParseState*>);
static_assert(std::is_same_v<decltype(std::declval<vj::parser::ParseStateView>().current_token()),
                             vj::parser::ParserTokenView>);
static_assert(std::is_same_v<decltype(std::declval<vj::parser::ParseStateView>().lookahead(1)),
                             vj::parser::ParserTokenView>);
static_assert(std::is_trivially_copyable_v<vj::parser::ParserDiagnosticView>);
static_assert(std::is_trivially_copyable_v<vj::FutureResultView>);
static_assert(std::is_trivially_copyable_v<vj::FutureWaitView>);
static_assert(!std::is_copy_constructible_v<vj::TokenStreamGuard>);
static_assert(std::is_move_constructible_v<vj::TokenStreamGuard>);
static_assert(!std::is_copy_constructible_v<vj::MemoTableGuard>);
static_assert(std::is_move_constructible_v<vj::MemoTableGuard>);
static_assert(!std::is_copy_constructible_v<vj::FfiContextGuard>);
static_assert(std::is_move_constructible_v<vj::FfiContextGuard>);
static_assert(std::is_trivially_copyable_v<vj::FfiResultView>);
static_assert(!std::is_copy_constructible_v<vj::MonomorphContextGuard>);
static_assert(std::is_move_constructible_v<vj::MonomorphContextGuard>);
static_assert(!std::is_copy_constructible_v<vj::ProfileManagerGuard>);
static_assert(std::is_move_constructible_v<vj::ProfileManagerGuard>);
static_assert(!std::is_copy_constructible_v<vj::TypeContextGuard>);
static_assert(std::is_move_constructible_v<vj::TypeContextGuard>);
static_assert(!std::is_copy_constructible_v<vj::HashTableGuard>);
static_assert(!std::is_copy_constructible_v<vj::PackageGuard>);
static_assert(std::is_move_constructible_v<vj::PackageGuard>);
static_assert(!std::is_copy_constructible_v<vj::PackageManagerGuard>);
static_assert(std::is_move_constructible_v<vj::PackageManagerGuard>);
static_assert(std::is_trivially_copyable_v<vj::PackageView>);
static_assert(vj::RandomResult(VJ_RANDOM_OK).is_ok());
static_assert(vj::RandomResult(VJ_RANDOM_ERROR_INVALID_RANGE).is_error());
static_assert(vj::RandomResult(VJ_RANDOM_ERROR_INVALID_RANGE).raw() ==
              VJ_RANDOM_ERROR_INVALID_RANGE);
static_assert(std::is_move_constructible_v<vj::HashTableGuard>);
static_assert(std::is_trivially_copyable_v<vj::SymbolView>);
static_assert(std::is_same_v<decltype(std::declval<vj::SymbolView>().typed_payload()),
                             vj::SymbolTypedPayload>);
static_assert(!std::is_copy_constructible_v<vj::WasmBackendGuard>);
static_assert(std::is_move_constructible_v<vj::WasmBackendGuard>);
static_assert(!std::is_copy_constructible_v<vj::WasmModuleGuard>);
static_assert(std::is_move_constructible_v<vj::WasmModuleGuard>);
static_assert(!std::is_copy_constructible_v<vj::NativeCompilerGuard>);
static_assert(std::is_move_constructible_v<vj::NativeCompilerGuard>);
static_assert(!std::is_copy_constructible_v<vj::NativeLinkerGuard>);
static_assert(std::is_move_constructible_v<vj::NativeLinkerGuard>);
static_assert(std::is_constructible_v<vj::NativeCompileResultView,
                                     const NativeCompileResult*>);
static_assert(std::is_standard_layout_v<NativeCompileDiagnostics>);
static_assert(std::is_standard_layout_v<NativeCompileStats>);
static_assert(std::is_standard_layout_v<VjNativeStats>);
static_assert(std::is_standard_layout_v<WasmImportLimits>);
static_assert(std::is_standard_layout_v<WasmImportGlobal>);
static_assert(std::is_standard_layout_v<WasmLocalMap>);
static_assert(std::is_standard_layout_v<WasmBlockStack>);
static_assert(std::is_standard_layout_v<TypeConstraintField>);
static_assert(std::is_standard_layout_v<TypeConstraintParam>);
static_assert(std::is_standard_layout_v<TypeContext::TypeConstraintError>);
static_assert(std::is_standard_layout_v<ComptimeStringValue>);
static_assert(std::is_standard_layout_v<ComptimeArrayValue>);
static_assert(std::is_standard_layout_v<ComptimeObjectValue>);
static_assert(std::is_standard_layout_v<ComptimeFunctionValue>);
static_assert(std::is_standard_layout_v<ComptimeErrorValue>);
static_assert(std::is_standard_layout_v<VjDbStringValue>);
static_assert(std::is_standard_layout_v<VjDbBlobValue>);
static_assert(std::is_standard_layout_v<FFITypeStructInfo>);
static_assert(std::is_standard_layout_v<FFITypeCallbackInfo>);
static_assert(std::is_standard_layout_v<FFITypeArrayInfo>);
static_assert(std::is_standard_layout_v<FFITypeBufferInfo>);
static_assert(std::is_standard_layout_v<VjRopeLeafData>);
static_assert(std::is_standard_layout_v<VjRopeConcatData>);
static_assert(std::is_standard_layout_v<VjCompressedStringRaw>);
static_assert(std::is_standard_layout_v<RopeLeafData>);
static_assert(std::is_standard_layout_v<RopeConcatData>);
static_assert(std::is_standard_layout_v<VjOptStringHeap>);
static_assert(std::is_standard_layout_v<VjOptStringSmall>);
static_assert(std::is_standard_layout_v<VjOptArrayHeap>);
static_assert(std::is_standard_layout_v<VjOptArraySmall>);
static_assert(std::is_standard_layout_v<BCStringConstant>);
static_assert(std::is_standard_layout_v<BCFunctionConstant>);
static_assert(std::is_standard_layout_v<MonomorphPendingQueue>);
static_assert(std::is_standard_layout_v<VjDocFunctionData>);
static_assert(std::is_standard_layout_v<VjDocStructData>);
static_assert(std::is_standard_layout_v<VjDocEnumData>);
static_assert(std::is_standard_layout_v<VjDocVariableData>);
static_assert(std::is_standard_layout_v<VJExportNamedData>);
static_assert(std::is_standard_layout_v<VJExportDeclarationData>);
static_assert(std::is_standard_layout_v<VJExportReexportData>);
static_assert(std::is_standard_layout_v<VjBreakpointInstructionLocation>);
static_assert(std::is_standard_layout_v<VjBreakpointLineLocation>);
static_assert(std::is_standard_layout_v<VjBreakpointFunctionLocation>);
static_assert(std::is_standard_layout_v<VjBreakpointConditionalLocation>);
static_assert(std::is_standard_layout_v<VjBreakpointWatchpointLocation>);
static_assert(std::is_standard_layout_v<VjMemProfileAllocation>);
static_assert(std::is_standard_layout_v<LLVMBackendBlockMap>);
static_assert(std::is_standard_layout_v<LLVMBackendDebugState>);
static_assert(std::is_standard_layout_v<LLVMBackendStats>);
static_assert(std::is_standard_layout_v<IRTypeArrayData>);
static_assert(std::is_standard_layout_v<IRTypeStructData>);
static_assert(std::is_standard_layout_v<IRTypeFunctionData>);
static_assert(std::is_standard_layout_v<IRTypePointerData>);
static_assert(std::is_standard_layout_v<IRConstantData>);
static_assert(std::is_standard_layout_v<IRRegisterData>);
static_assert(std::is_standard_layout_v<IRArgumentData>);
static_assert(std::is_standard_layout_v<IRBasicBlockData>);
static_assert(std::is_standard_layout_v<IRPhiData>);
static_assert(std::is_standard_layout_v<IRCallData>);
static_assert(std::is_standard_layout_v<IRInterfaceCallData>);
static_assert(std::is_standard_layout_v<IRInterfaceWrapData>);
static_assert(std::is_standard_layout_v<IRBranchData>);
static_assert(std::is_standard_layout_v<IRDebugLocationData>);
static_assert(std::is_standard_layout_v<ASTTypeNamedData>);
static_assert(std::is_standard_layout_v<ASTTypeAppliedData>);
static_assert(std::is_standard_layout_v<ASTTypeArrayData>);
static_assert(std::is_standard_layout_v<ASTTypeFunctionData>);
static_assert(std::is_standard_layout_v<ASTTypeNullableData>);
static_assert(std::is_standard_layout_v<ASTTypeUnionData>);
static_assert(std::is_standard_layout_v<ASTTypePointerData>);
static_assert(std::is_standard_layout_v<ASTInterpStringData>);
static_assert(std::is_standard_layout_v<ASTPatternLiteralData>);
static_assert(std::is_standard_layout_v<ASTPatternIdentifierData>);
static_assert(std::is_standard_layout_v<ASTPatternArrayData>);
static_assert(std::is_standard_layout_v<ASTPatternStructData>);
static_assert(std::is_standard_layout_v<ASTPatternVariantData>);
static_assert(std::is_standard_layout_v<ASTPatternRangeData>);
static_assert(std::is_standard_layout_v<ASTPatternOrData>);
static_assert(std::is_standard_layout_v<ASTPatternGuardData>);
static_assert(std::is_standard_layout_v<VjMatchGroup>);
static_assert(std::is_trivially_copyable_v<vj::parser::DfaStateView>);
static_assert(std::is_trivially_copyable_v<vj::parser::FunctionDeclView>);
static_assert(!std::is_copy_constructible_v<vj::NativeLinkResult>);
static_assert(std::is_move_constructible_v<vj::NativeLinkResult>);
static_assert(std::is_standard_layout_v<VjExecHotspot>);
static_assert(std::is_standard_layout_v<VjMemProfileTypeStats>);
static_assert(std::is_trivially_copyable_v<vj::DbDriverView>);
static_assert(std::is_standard_layout_v<WasmCustomSection>);
static_assert(vj::BackendResult(BACKEND_OK).is_ok());
static_assert(vj::BackendResult(BACKEND_ERR_IO_FAILED).is_error());
static_assert(std::is_trivially_copyable_v<vj::parser::TokenStreamView>);
static_assert(std::is_trivially_copyable_v<vj::parser::MemoTableView>);
static_assert(std::is_constructible_v<vj::MicrotaskCallback, void (*)()>);
static_assert(std::is_move_constructible_v<vj::MicrotaskCallback>);
static_assert(std::is_trivially_copyable_v<vj::EscapeConfigView>);
static_assert(std::is_constructible_v<vj::EscapeContextView, const EscapeContext*>);
static_assert(!std::is_copy_constructible_v<vj::LivenessInfoGuard>);
static_assert(std::is_move_constructible_v<vj::LivenessInfoGuard>);
static_assert(!std::is_copy_constructible_v<vj::VectorGuard>);
static_assert(std::is_move_constructible_v<vj::VectorGuard>);
static_assert(!std::is_copy_constructible_v<vj::CompactorGuard>);
static_assert(std::is_move_constructible_v<vj::CompactorGuard>);
static_assert(!std::is_copy_constructible_v<vj::ForwardingTableGuard>);
static_assert(std::is_move_constructible_v<vj::ForwardingTableGuard>);
static_assert(!std::is_copy_constructible_v<vj::ProfilerGuard>);
static_assert(std::is_move_constructible_v<vj::ProfilerGuard>);
static_assert(!std::is_copy_constructible_v<vj::MemProfilerGuard>);
static_assert(std::is_move_constructible_v<vj::MemProfilerGuard>);
static_assert(!std::is_copy_constructible_v<vj::ClassHierarchyGuard>);
static_assert(std::is_move_constructible_v<vj::ClassHierarchyGuard>);
static_assert(!std::is_copy_constructible_v<vj::DevirtContextGuard>);
static_assert(std::is_move_constructible_v<vj::DevirtContextGuard>);
static_assert(std::is_move_constructible_v<vj::LinkerErrorGuard>);
static_assert(std::is_move_constructible_v<vj::SymbolReportGuard>);
static_assert(std::is_move_constructible_v<vj::LinkMapGuard>);
static_assert(std::is_move_constructible_v<vj::LinkerStatsGuard>);
static_assert(std::is_move_constructible_v<vj::LinkerWarningsGuard>);
static_assert(!std::is_copy_constructible_v<vj::MpmcQueueGuard>);
static_assert(!std::is_copy_constructible_v<vj::LockFreeStackGuard>);
static_assert(!std::is_copy_constructible_v<vj::LockFreeListGuard>);
static_assert(!std::is_copy_constructible_v<vj::ConcurrentMapGuard>);
static_assert(!std::is_copy_constructible_v<vj::WorkStealingDequeGuard>);
static_assert(!std::is_copy_constructible_v<vj::SmallMapGuard>);
static_assert(!std::is_copy_constructible_v<vj::CompactArrayGuard>);
static_assert(!std::is_copy_constructible_v<vj::RopeGuard>);
static_assert(!std::is_copy_constructible_v<vj::BitVectorGuard>);
static_assert(!std::is_copy_constructible_v<vj::SparseSetGuard>);
static_assert(!std::is_copy_constructible_v<vj::DequeGuard>);
static_assert(!std::is_copy_constructible_v<vj::RingBufferGuard>);
static_assert(!std::is_copy_constructible_v<vj::ICCachePoolGuard>);
static_assert(!std::is_copy_constructible_v<vj::SecureRandomGuard>);
static_assert(std::is_move_constructible_v<vj::SecureRandomGuard>);
static_assert(std::is_trivially_copyable_v<vj::SecureRandomView>);
static_assert(vj::to_random_error(VJ_RANDOM_ERROR_INVALID_RANGE) ==
              vj::RandomError::invalid_range);
static_assert(!std::is_copy_constructible_v<vj::RleStringGuard>);
static_assert(std::is_move_constructible_v<vj::RleStringGuard>);
static_assert(!std::is_copy_constructible_v<vj::RopeStringGuard>);
static_assert(!std::is_copy_constructible_v<vj::StringDedupGuard>);
static_assert(!std::is_copy_constructible_v<vj::CompressedStringGuard>);
static_assert(!std::is_copy_constructible_v<vj::CryptoRandomGuard>);
static_assert(std::is_move_constructible_v<vj::CryptoRandomGuard>);
static_assert(std::is_trivially_copyable_v<vj::CryptoRandomView>);
static_assert(std::is_function_v<VjNativeFn>);
static_assert(std::is_function_v<VjInitFn>);
static_assert(std::is_function_v<VjDestroyFn>);
static_assert(std::is_function_v<VjElemInitFn>);
static_assert(std::is_function_v<VjCompilerPayloadDestroyFn>);
static_assert(std::is_function_v<VjCompilerWorkerExecuteFn>);
static_assert(std::is_function_v<VjCompilerWorkerInputDestroyFn>);
static_assert(std::is_function_v<GCMarkCallback>);
static_assert(std::is_function_v<GCFinalizer>);
static_assert(std::is_function_v<VjDbSqliteFuncCallback>);
static_assert(std::is_function_v<VjDbSqliteAggregateStep>);
static_assert(std::is_function_v<VjDbSqliteAggregateFinal>);
static_assert(std::is_function_v<VjLeakCallback>);
static_assert(std::is_function_v<VjMapFn>);
static_assert(std::is_function_v<VjFilterFn>);
static_assert(std::is_function_v<VjReduceFn>);
static_assert(std::is_function_v<VjForEachFn>);
static_assert(std::is_function_v<VjCompareFn>);
static_assert(std::is_function_v<VjGenerateFn>);
static_assert(std::is_function_v<VjScanFn>);
static_assert(std::is_function_v<ModulePassFn>);
static_assert(std::is_function_v<FunctionPassFn>);
static_assert(std::is_function_v<BlockPassFn>);
static_assert(std::is_function_v<InstructionPassFn>);
static_assert(std::is_function_v<PassAnalysisFn>);
static_assert(std::is_function_v<PassCleanupFn>);
static_assert(std::is_function_v<VjLintExprVisitor>);
static_assert(std::is_function_v<VjLintStmtVisitor>);
static_assert(std::is_function_v<VjLintDeclVisitor>);
static_assert(std::is_function_v<VjFileChangeCallback>);
static_assert(std::is_function_v<VjHotReloadNotificationCallback>);
static_assert(std::is_function_v<VjHotReloadPreCallback>);
static_assert(std::is_function_v<VjHotReloadPostCallback>);
static_assert(std::is_function_v<VjHotReloadCompileCallback>);
static_assert(std::is_function_v<VjViolationHandler>);
static_assert(std::is_function_v<SymbolIterator>);
static_assert(std::is_function_v<ScopeSymbolIterator>);
static_assert(std::is_function_v<ScopeChildIterator>);
static_assert(std::is_function_v<HashTableIterator>);
static_assert(std::is_function_v<SparseSetIterator>);
static_assert(std::is_function_v<VjCacheHashFn>);
static_assert(std::is_function_v<VjCacheEqualityFn>);
static_assert(std::is_same_v<ASTExprVisitorFn,
                             ASTCallback<ASTVisitorResult(ASTExpr*, void*)>>);
static_assert(std::is_function_v<VjWorkflowTaskExecutor>);
static_assert(std::is_function_v<VjWorkflowFailureTypeResolver>);
static_assert(std::is_function_v<VjWorkflowTaskResultExecutor>);
static_assert(std::is_function_v<VjWorkflowReducerExecutor>);
static_assert(std::is_function_v<VjWorkflowConditionEvaluator>);
static_assert(std::is_function_v<VjWorkflowChoiceArmEvaluator>);
static_assert(std::is_function_v<VjWorkflowForEachEnumerator>);
static_assert(std::is_function_v<VjWorkflowForEachItemResolver>);
static_assert(std::is_function_v<VjWorkflowInputResolver>);
static_assert(std::is_function_v<VjWorkflowActivityExecutor>);
static_assert(std::is_function_v<VjWorkflowOutputSink>);
static_assert(std::is_function_v<VjWorkflowOutputEmitter>);
static_assert(std::is_function_v<VjWorkflowSuspensionRegistrar>);
static_assert(std::is_function_v<VjWorkflowTimerRegistrar>);
static_assert(std::is_function_v<VjWorkflowSuspensionCanceller>);
static_assert(std::is_function_v<VjWorkflowRetryScheduler>);
static_assert(std::is_function_v<VjWorkflowIdempotencyClaimer>);
static_assert(std::is_function_v<VjWorkflowIdempotencyResultRecorder>);
static_assert(std::is_function_v<VjWorkflowIdempotencyResultLoader>);
static_assert(std::is_function_v<VjWorkflowCancellationHandler>);
static_assert(std::is_function_v<VjWorkflowChildCancellationHandler>);
static_assert(std::is_function_v<VjWorkflowTransitionAuditSink>);
static_assert(std::is_function_v<VjWorkflowRaceTransitionAuditSink>);
static_assert(std::is_function_v<VjLogHandlerFunc>);
static_assert(std::is_function_v<VjLogHandlerFreeFunc>);
static_assert(std::is_function_v<VjLogHandlerFlushFunc>);
static_assert(std::is_function_v<VjLogFormatterFunc>);
static_assert(std::is_function_v<VjLintRuleInit>);
static_assert(std::is_function_v<VjLintRuleFinalize>);
static_assert(std::is_function_v<BenchFunc>);
static_assert(std::is_function_v<VjHotReloadPollHook>);
static_assert(std::is_function_v<OptimizationPass>);
static_assert(std::is_function_v<IRNativeFunction>);
static_assert(std::is_function_v<JITFunction>);
static_assert(std::is_function_v<VjWorkflowNativeTask>);
static_assert(std::is_function_v<VjWorkflowNativeTaskWithInputs>);
static_assert(std::is_function_v<VjWorkflowNativeTaskWithResult>);
static_assert(std::is_function_v<VjWorkflowNativeReducer>);
static_assert(std::is_function_v<VjWorkflowNativeCondition>);
static_assert(!std::is_copy_constructible_v<vj::WorkflowStateStoreGuard>);
static_assert(std::is_move_constructible_v<vj::WorkflowStateStoreGuard>);
static_assert(!std::is_copy_constructible_v<vj::WorkflowStateStoreAuditBindingGuard>);
static_assert(std::is_move_constructible_v<vj::WorkflowStateStoreAuditBindingGuard>);
static_assert(static_cast<int>(vj::HashAlgorithm::sha256) == VJ_HASH_SHA256);
static_assert(static_cast<int>(vj::AesMode::gcm) == VJ_AES_MODE_GCM);
static_assert(!std::is_copy_constructible_v<vj::JsonValueGuard>);
static_assert(std::is_move_constructible_v<vj::JsonValueGuard>);
static_assert(!std::is_copy_constructible_v<vj::JsonResultGuard>);
static_assert(std::is_move_constructible_v<vj::JsonResultGuard>);
static_assert(std::is_trivially_copyable_v<vj::JsonValueView>);
static_assert(!std::is_copy_constructible_v<vj::XmlNodeGuard>);
static_assert(std::is_move_constructible_v<vj::XmlNodeGuard>);
static_assert(!std::is_copy_constructible_v<vj::XmlResultGuard>);
static_assert(std::is_move_constructible_v<vj::XmlResultGuard>);
static_assert(std::is_trivially_copyable_v<vj::XmlNodeView>);
static_assert(!std::is_copy_constructible_v<vj::DbConnectionGuard>);
static_assert(std::is_move_constructible_v<vj::DbConnectionGuard>);
static_assert(!std::is_copy_constructible_v<vj::DbStatementGuard>);
static_assert(!std::is_copy_constructible_v<vj::DbResultGuard>);
static_assert(!std::is_copy_constructible_v<vj::DbPoolGuard>);
static_assert(!std::is_copy_constructible_v<vj::DbValueGuard>);
static_assert(std::is_move_constructible_v<vj::DbValueGuard>);
static_assert(std::is_trivially_copyable_v<vj::DbConnectionView>);
static_assert(!std::is_copy_constructible_v<vj::HttpHeadersGuard>);
static_assert(std::is_move_constructible_v<vj::HttpHeadersGuard>);
static_assert(!std::is_copy_constructible_v<vj::UrlGuard>);
static_assert(!std::is_copy_constructible_v<vj::QueryParamsGuard>);
static_assert(!std::is_copy_constructible_v<vj::HttpRequestGuard>);
static_assert(!std::is_copy_constructible_v<vj::HttpResponseGuard>);
static_assert(!std::is_copy_constructible_v<vj::HttpServerGuard>);
static_assert(std::is_trivially_copyable_v<vj::HttpRequestView>);
static_assert(static_cast<int>(vj::HttpMethod::get) == VJ_HTTP_GET);
static_assert(!std::is_copy_constructible_v<vj::RegexGuard>);
static_assert(std::is_move_constructible_v<vj::RegexGuard>);
static_assert(std::is_trivially_copyable_v<vj::RegexView>);
static_assert(std::is_trivially_copyable_v<vj::MatchView>);
static_assert((vj::RegexFlag::ignore_case | vj::RegexFlag::multiline) ==
              (VJ_REGEX_IGNORE_CASE | VJ_REGEX_MULTILINE));
static_assert(!std::is_copy_constructible_v<vj::ListGuard>);
static_assert(std::is_move_constructible_v<vj::ListGuard>);
static_assert(!std::is_copy_constructible_v<vj::SetGuard>);
static_assert(!std::is_copy_constructible_v<vj::MapGuard>);
static_assert(std::is_trivially_copyable_v<vj::ListView>);

int main() {
    VJModule module_data{};
    VjTypeInfo type_info_data{};
    vj::ModuleView module(&module_data);
    vj::LogRecordView record(nullptr);
    vj::ParallelConfigView config(nullptr);
    vj::PipelineView pipeline(nullptr);
    vj::RuntimeTypeInfoView type_info(&type_info_data);
    vj::WorkflowCompileResultView compile_result(nullptr);
    vj::parser::ParseStateView parse_state_view(nullptr);
    vj::HashTableView hash_view(static_cast<const HashTable*>(nullptr));
    EscapeConfig escape_config{};
    EscapeStats escape_stats{};
    EscapeContext escape_context{};
    vj::EscapeConfigView escape_config_view(escape_config);
    vj::EscapeStatsView escape_stats_view(&escape_stats);
    vj::EscapeContextView escape_context_view(&escape_context);
    vj::ParallelContextGuard context;
    int mapped = 0;
    vj::ParallelMapCallback map_callback = [&mapped](void*, void*) { ++mapped; };
    map_callback.c_function()(nullptr, nullptr, map_callback.user_data());
    vj::JsPromiseSettleCallback settle_callback([&mapped](bool, uint64_t) { ++mapped; });
    settle_callback.c_function()(settle_callback.user_data(), true, 0);
    vj::MicrotaskCallback microtask_callback([&mapped] { ++mapped; });
    microtask_callback.c_function()(microtask_callback.user_data());
    vj::LogHandlerCallback log_callback([&mapped](vj::LogRecordView) { ++mapped; });
    VjLogHandler log_handler{};
    log_handler.user_data = log_callback.user_data();
    log_callback.c_function()(&log_handler, nullptr);
    vj::LogFormatterCallback formatter_callback(
        [](vj::LogRecordView, char*, size_t) { return 0; });
    VjLogRecord log_record{};
    log_record.context = formatter_callback.user_data();
    formatter_callback.c_function()(&log_record, nullptr, 0);
    vj::WorkflowTaskCallback workflow_callback(
        [&mapped](const VjWorkflowOperationSpec*, const VjWorkflowExecutionContext*) {
            ++mapped;
            return true;
        });
    workflow_callback.c_function()(workflow_callback.user_data(), nullptr, nullptr);
    vj::WorkflowHostCallbackSet host_callbacks;
    host_callbacks.set_emit_output([&mapped](std::string_view name, const VjWorkflowArgumentSpec*) {
        ++mapped;
        return name == "out";
    });
    const auto* raw_host_callbacks = host_callbacks.raw();
    raw_host_callbacks->emit_output(raw_host_callbacks->context, "out", 3, nullptr);
    vj::ModulePassCallback pass_callback =
        vj::ModulePassCallback([&mapped](IRModule*) { ++mapped; return true; });
    pass_callback.c_function()(nullptr, pass_callback.user_data());

    if (!module.raw() || !type_info.raw() || record.raw() || config.raw() || pipeline.raw() ||
        compile_result.raw() || context.raw() || parse_state_view.valid() || hash_view.valid() ||
        mapped != 7 ||
        !settle_callback ||
        !log_callback || !formatter_callback || !workflow_callback ||
        !escape_stats_view || !escape_context_view || escape_config_view.max_depth() != 0 ||
        escape_context_view.allocation_count() != 0) {
        return 1;
    }
    return 0;
}
