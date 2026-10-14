#ifndef VJ_CHECKED_SOURCE_PROGRAM_HPP
#define VJ_CHECKED_SOURCE_PROGRAM_HPP
#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_body_discovery.hpp"
#include "vj/checked_execution_instances.hpp"
#include "vj/checked_variant_payloads.hpp"
#include <memory>
#include <array>
#include <chrono>
#include <algorithm>
#include <future>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <atomic>

#include <cstdio>
#include <cstdlib>
#include "vj/checked_type_graph.hpp"
#include "vj/checked_program_metadata_admission.hpp"
#include "vj/checked_program_cfg_admission.hpp"
#include "vj/checked_forwarding_calls.hpp"
#include "vj/checked_leaf_inlining.hpp"
#include "vj/checked_region_inlining.hpp"
#include "vj/checked_host_nominal_shapes.hpp"
#include "vj/checked_function_signature_admission.hpp"
#include "vj/checked_host_signature_admission.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/checked_value_layout.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/component_native_instruction.hpp"
#include "vj/ast_visitor.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/checked_compilation_graph.hpp"
#include "vj/checked_source_nominals.hpp"
#include "vj/module.hpp"
#include "vj/checked_program_tables_linker.hpp"
#include "vj/checked_executable_body_jobs.hpp"
#include "vj/module.hpp"

namespace vj::engine::cpp {

// Owns direct-source scalar program tables. Input symbols are borrowed only
// during lowering from the completely checked compilation session.
class CheckedProgramInstance;

class CheckedSourceProgram final {
    friend class CheckedProgramInstance;
public:
    struct FrameBaseline {
        std::vector<std::vector<std::uint32_t>> type_words;
        std::vector<std::vector<std::uint8_t>> shared_locals;
    };
    // Process-independent execution metadata published with a checked image.
    // These records deliberately contain only scalar identities and offsets;
    // runtime pointers, host resources, and scheduler ownership are restored
    // after the image is authenticated.
    struct ExecutionImage {
        struct Operation {
            std::uint8_t kind = 0;
            std::uint32_t function = 0;
            std::uint32_t instruction = 0;
            std::uint32_t result = UINT32_MAX;
            std::uint32_t result_shape = 0;
            std::uint32_t aggregate_shape = 0;
            std::uint32_t module = 0;
            std::int64_t literal = 0;
            VJCompilerHostIdentity string = static_cast<VJCompilerHostIdentity>(0);
            // Keep the runtime ABI record itself so hydrated operation plans
            // can borrow this immutable storage without a second conversion
            // vector during artifact startup.
            std::vector<VjCppScalarCfgCallArgument> operands;
        };
        using NativeInstruction = ComponentNativeInstruction;
        struct Frame {
            std::vector<ValueRange> ranges;
            std::uint32_t words = 0;
            std::vector<std::uint32_t> binding_indices;
        };
        struct Block {
            std::uint32_t first_non_phi = 0;
            std::vector<std::pair<std::uint32_t, std::vector<std::pair<std::uint32_t, std::uint32_t>>>> incoming;
        };
        struct CallSite {
            std::uint8_t kind = 0;
            std::uint32_t caller = 0;
            std::uint32_t instruction = 0;
            std::uint32_t target = UINT32_MAX;
            std::uint32_t function_value = UINT32_MAX;
            std::uint32_t signature = 0;
            std::uint32_t receiver = UINT32_MAX;
            bool continuation_fusion_candidate = false;
            bool native_activation_candidate = false;
            std::vector<std::uint32_t> arguments;
            struct Capture { std::uint32_t source_local = 0; std::uint32_t target_local = 0; std::uint32_t type_word = 0; bool shared = false; std::uint32_t offset = 0; std::uint32_t words = 0; };
            std::vector<Capture> captures;
        };
        std::vector<std::vector<Block>> blocks;
        std::vector<Frame> frames;
        std::vector<CallSite> call_sites;
        std::vector<std::vector<Operation>> operations;
        std::vector<std::vector<NativeInstruction>> native_instructions;
    };
    struct LoweringProfile {
        void (*event)(void*, const char*, double) = nullptr;
        void* context = nullptr;
        void (*counter)(void*, const char*, unsigned long long) = nullptr;
    };
    // Baseline publication preserves the checked CFG exactly. Optimized
    // publication is an explicit later-tier choice; it must not make ordinary
    // source startup re-admit the entire program after each rewrite.
    enum class PublicationTier : std::uint8_t { Baseline, Optimized };
    // Immutable source-owned inputs for future per-body lowering. All pointers
    // in these maps are authenticated against compilation_graph_ and remain
    // valid for the lifetime of the checked source generation.
    struct LoweringContext final {
        struct LambdaDescriptor final {
            const ASTLambdaExpr* body = nullptr;
            CheckedInstanceTypeView* types = nullptr;
            std::uint32_t identity = UINT32_MAX;
            std::size_t owner = 0;
            bool global = false;
        };
        std::shared_ptr<CheckedExecutionInstances> instances;
        CheckedExpressionCfg::FunctionIdentities function_identities;
        CheckedExpressionCfg::GlobalIdentities global_identities;
        CheckedExpressionCfg::HostTypes host_types;
        CheckedExpressionCfg::TypeIdentities type_identities;
        CheckedExpressionCfg::RecordLayouts record_layouts;
        CheckedExpressionCfg::VariantPayloads variant_payloads;
        std::vector<CheckedExpressionCfg::LambdaIdentities> function_lambdas;
        CheckedExpressionCfg::LambdaIdentities global_lambdas;
        std::vector<LambdaDescriptor> lambdas;
        std::unordered_map<std::uint32_t, std::size_t> lambda_index_by_identity;
    };
    struct DeferredBody final {
        CheckedFunctionTables body;
        CheckedProgramLiterals literals;
        std::vector<VjCppScalarCfgCapture> captures;
        std::vector<std::uint32_t> capture_types;
    };
private:
    // Diagnostic-only sequential scopes; disabled profiling performs no clock reads.
    class ProfileCursor final {
        using Clock = std::chrono::steady_clock;
        const LoweringProfile* profile_;
        Clock::time_point started_;
    public:
        explicit ProfileCursor(const LoweringProfile* profile) noexcept
            : profile_(profile), started_(profile && profile->event ? Clock::now() : Clock::time_point{}) {}
        void finish(const char* phase) {
            if (!profile_ || !profile_->event) return;
            const auto stopped = Clock::now();
            profile_->event(profile_->context, phase,
                std::chrono::duration<double, std::milli>(stopped - started_).count());
            // Exclude synchronous diagnostic publication from the next scope.
            started_ = Clock::now();
        }
    };
public:
    struct HostNominal { VJCompilerHostType identity; const Type* type; };
    struct PackageSource final {
        CheckedPackageId identity;
        // Digest of the encoded owner tables, transfer facts, and function
        // certificates. This is a package-generation identity, not a source
        // invalidation decision by itself.
        std::array<std::uint8_t, 32> generation_digest{};
        std::shared_ptr<const CheckedSourceProgram> program;
    };
    [[nodiscard]] std::optional<uint32_t> host_nominal_node(VJCompilerHostType identity) const noexcept {
        const auto found = owned_.host_nominals_.find(static_cast<uint32_t>(identity));
        return found == owned_.host_nominals_.end() ? std::nullopt : std::optional<uint32_t>(found->second);
    }
    [[nodiscard]] std::optional<uint32_t> host_signature(VjHostFunctionId identity) const noexcept {
        const auto* contract = vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(identity.function_ordinal));
        if (!contract || contract->module != identity.module_index) return std::nullopt;
        const auto found = owned_.host_signatures_.find(identity.function_ordinal);
        return found == owned_.host_signatures_.end() ? std::nullopt : std::optional<uint32_t>(found->second);
    }
    CheckedSourceProgram() = default;
    CheckedSourceProgram(CheckedSourceProgram&&) noexcept = default;
    CheckedSourceProgram& operator=(CheckedSourceProgram&&) noexcept = default;
    CheckedSourceProgram(const CheckedSourceProgram&) = delete;
    CheckedSourceProgram& operator=(const CheckedSourceProgram&) = delete;
    [[nodiscard]] const CheckedProgramTables& owned_tables() const noexcept { return owned_; }
    [[nodiscard]] const std::shared_ptr<const CheckedLinkedProgramMetadata>& linked_metadata() const noexcept {
        return linked_metadata_;
    }
    [[nodiscard]] std::span<const PackageSource> package_sources() const noexcept {
        return package_sources_;
    }
    // Pins the complete source generation that produced these immutable
    // executable tables. The token is intentionally opaque to the runtime:
    // deferred lowering may retain it, but only an owner-specific provider may
    // interpret the underlying analyzer/session state.
    void attach_source_generation(std::shared_ptr<const void> generation) const noexcept {
        source_generation_ = std::move(generation);
    }
    [[nodiscard]] const std::shared_ptr<const void>& source_generation() const noexcept {
        return source_generation_;
    }
    // Deferred bodies replace a placeholder in the source table during the
    // publication transaction. Runtime readers must never alias that mutable
    // slot: a concurrent reader would observe a partially replaced vector and
    // derive inconsistent frame or capture identities. Keep an immutable
    // shared snapshot for the component owner instead.
    [[nodiscard]] std::shared_ptr<const CheckedFunctionTables>
    published_materialized_body(std::uint32_t function) const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        if (function >= materialized_body_snapshots_.size()) return {};
        return materialized_body_snapshots_[function];
    }
    [[nodiscard]] std::shared_ptr<const CheckedFunctionTables>
    snapshot_function(std::uint32_t function) const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        if (function >= owned_.functions_.size()) return {};
        return std::make_shared<const CheckedFunctionTables>(owned_.functions_[function]);
    }
    [[nodiscard]] bool function_is_lazy(std::uint32_t function) const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return function < owned_.functions_.size() &&
            owned_.functions_[function].descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
    }
    [[nodiscard]] std::shared_ptr<const std::vector<VjCppScalarCfgCapture>>
    capture_table_snapshot() const {
        std::lock_guard guard(*materialized_body_mutex_);
        return std::make_shared<const std::vector<VjCppScalarCfgCapture>>(owned_.captures_);
    }
    void attach_compilation_graph(std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph) const noexcept {
        compilation_graph_ = std::move(graph);
    }
    // The source owner retains the checked execution-instance/type-substitution
    // graph after publication.  Deferred lowering providers may use this
    // immutable admission context without borrowing the stack frame that ran
    // lower_impl().  The context contains no runtime handles or mutable
    // execution state.
    [[nodiscard]] const std::shared_ptr<CheckedExecutionInstances>&
    lowering_instances() const noexcept { return lowering_instances_; }
    [[nodiscard]] const std::shared_ptr<const LoweringContext>&
    lowering_context() const noexcept { return lowering_context_; }
    // Lower one already statically checked function into private pools. The
    // result is not executable until its pool indices are relocated and the
    // complete body is published through the generation registry.
    [[nodiscard]] std::optional<DeferredBody> lower_deferred_body(
        std::uint32_t function, std::string& error) const {
        error.clear();
        // A lowering context is only a compiler-owned input.  It is not an
        // admission certificate: interface packs and partially checked
        // owners can also carry one.  Refuse to turn such a context into
        // executable state; the complete body owner must be established first.
        if (!body_owner_complete()) {
            error = "deferred body lowering requires a body-complete owner";
            return std::nullopt;
        }
        if (!lowering_context_ || !lowering_context_->instances) {
            error = "deferred body has no source-owned lowering context";
            return std::nullopt;
        }
        const auto instance_count = lowering_context_->instances->functions.size();
        if (function >= instance_count) {
            const auto lambda_index = static_cast<std::size_t>(function) - instance_count;
            if (lambda_index >= lowering_context_->lambdas.size()) {
                error = "deferred body identity is outside the source generation (function=" +
                    std::to_string(function) + ", instances=" + std::to_string(instance_count) +
                    ", lambdas=" + std::to_string(lowering_context_->lambdas.size()) + ")";
                return std::nullopt;
            }
            return lower_deferred_lambda(lowering_context_->lambdas[lambda_index].identity, error);
        }
        if (function >= lowering_context_->function_lambdas.size()) {
            error = "deferred body has no source-owned lambda identity map";
            return std::nullopt;
        }
        const auto& instance = *lowering_context_->instances->functions[function];
        if (!instance.definition || !instance.definition->declaration || !instance.signature) {
            error = "deferred body has no authenticated function instance";
            return std::nullopt;
        }
        const auto* typed_owner = &instance.definition->declaration->as.func;
        const auto typed_body = lowering_context_->instances->typed_body_for(typed_owner, error);
        if (!typed_body) {
            if (error.empty()) error = "deferred body has no materialized typed-body owner";
            return std::nullopt;
        }
        const auto lowering_view = instance.types ? instance.types->lowering_snapshot() : nullptr;
        DeferredBody result;
        const auto& declaration = instance.definition->declaration->as.func;
        auto body = CheckedExpressionCfg::lower_function(
            declaration, *instance.signature, error,
            &lowering_context_->function_identities, &result.literals,
            &lowering_context_->record_layouts, {},
            &lowering_context_->function_lambdas[function], &result.captures,
            &lowering_context_->global_identities, &lowering_context_->host_types,
            &lowering_context_->type_identities, &lowering_context_->variant_payloads,
            &result.capture_types, lowering_view.get(), typed_body.get());
        if (!body) {
            if (error.empty()) error = "deferred body lowering produced no checked CFG (function=" +
                std::to_string(function) + ", name=" +
                std::string(declaration.name ? declaration.name : "<anonymous>", declaration.name_length) +
                ", line=" + std::to_string(instance.definition->declaration->location.line) + ")";
            return std::nullopt;
        }
        result.body = std::move(*body);
        return result;
    }
    // Convert one private lowering result into the registry payload without
    // dropping the pools that its instruction indices refer to.  The caller
    // still has to relocate those indices into the package's authenticated
    // address space before exposing the result to a component runtime.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result lower_deferred_body_result(
        std::uint32_t function, std::string& error) const {
        auto deferred = lower_deferred_body(function, error);
        if (!deferred) return {nullptr, error, false, {}};
        auto literals = std::make_shared<const CheckedProgramLiterals>(std::move(deferred->literals));
        auto captures = std::make_shared<const std::vector<VjCppScalarCfgCapture>>(
            std::move(deferred->captures));
        auto capture_types = std::make_shared<const std::vector<std::uint32_t>>(
            std::move(deferred->capture_types));
        auto body = std::make_shared<const CheckedFunctionTables>(std::move(deferred->body));
        if (body->descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "source lowerer returned a lazy CFG descriptor";
            return {nullptr, error, false, {}};
        }
        return {std::move(body), {}, false,
            CheckedExecutableBodyResources{std::move(literals), std::move(captures),
                std::move(capture_types)}};
    }
    // Direct source generations do not have a package identity that can be
    // used by CheckedExecutableBodyJobRegistry. They still need the same
    // single-owner rule when multiple components demand one body together.
    // Keep the in-flight result on the immutable source generation; callers
    // receive the same body/resources and no second AST walk is started.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result request_deferred_body_result(
        std::uint32_t function,
        const std::function<CheckedExecutableBodyJobRegistry::Result()>& lower) const {
        std::shared_future<CheckedExecutableBodyJobRegistry::Result> future;
        std::shared_ptr<std::promise<CheckedExecutableBodyJobRegistry::Result>> owner;
        {
            std::lock_guard guard(*deferred_body_jobs_mutex_);
            if (const auto found = deferred_body_jobs_.find(function);
                found != deferred_body_jobs_.end()) {
                future = found->second;
            } else {
                owner = std::make_shared<std::promise<CheckedExecutableBodyJobRegistry::Result>>();
                future = owner->get_future().share();
                deferred_body_jobs_.emplace(function, future);
            }
        }
        if (owner) {
            CheckedExecutableBodyJobRegistry::Result result;
            try {
                result = lower();
            } catch (const std::exception& exception) {
                result.error = exception.what();
            } catch (...) {
                result.error = "deferred source body lowering failed with an unknown exception";
            }
            owner->set_value(result);
        }
        return future.get();
    }
    // Lower and relocate one body in a single owner transaction.  The bases
    // are supplied by the authenticated component/package linker; no caller
    // may publish a private-pool index without passing through this boundary.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result lower_deferred_body_result(
        std::uint32_t function,
        const CheckedProgramTablesLinker::FunctionRelocationBases& bases,
        std::string& error) const {
        auto deferred = lower_deferred_body(function, error);
        if (!deferred) return {nullptr, error, false, {}};
        if (deferred->body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "linked source lowerer produced a lazy CFG before relocation";
            return {nullptr, error, false, {}};
        }
        auto publication = CheckedProgramTablesLinker::relocate_deferred_body(
            deferred->body, deferred->literals, deferred->captures,
            deferred->capture_types, bases, error);
        if (!publication) return {nullptr, error, false, {}};
        auto literals = std::make_shared<const CheckedProgramLiterals>(
            std::move(publication->literals));
        auto captures = std::make_shared<const std::vector<VjCppScalarCfgCapture>>(
            std::move(publication->captures));
        auto capture_types = std::make_shared<const std::vector<std::uint32_t>>(
            std::move(publication->capture_types));
        auto body = std::make_shared<const CheckedFunctionTables>(
            std::move(publication->body));
        if (body->descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "linked source lowerer returned a lazy CFG descriptor";
            return {nullptr, error, false, {}};
        }
        return {std::move(body), {}, false,
            CheckedExecutableBodyResources{std::move(literals), std::move(captures),
                std::move(capture_types)}};
    }
    // Package publication is the durable boundary for source-owned deferred
    // bodies. A standalone package must persist complete checked bodies so a
    // later linked consumer can materialize plans without retaining an
    // analyzer or lowering context. This is deliberately separate from
    // ordinary run startup, which remains demand-driven.
    [[nodiscard]] bool materialize_all_bodies_for_artifact(std::string& error) const {
        error.clear();
        if (!body_owner_complete()) {
            error = "artifact body publication requires a body-complete owner";
            return false;
        }
        if (!lowering_context_) {
            error = "artifact body publication requires a source-owned lowering context";
            return false;
        }
        const auto count = function_count();
        for (std::uint32_t function = 0; function < count; ++function) {
            if (!function_is_lazy(function)) continue;
            auto lowered = lower_deferred_body_result(function, error);
            if (!lowered.succeeded() || !lowered.body) {
                if (error.empty()) error = lowered.error.empty()
                    ? "artifact body publication produced no deferred body (function=" +
                        std::to_string(function) + ")" : lowered.error;
                return false;
            }
            if (!publish_materialized_body(function, *lowered.body, lowered.resources, error)) return false;
            // The complete owner admission below recomputes transfer roots
            // from the now-materialized canonical tables. Do not publish
            // provisional roots into a declaration-only transfer catalogue:
            // package owners may intentionally begin with no per-function
            // transfer rows.
        }
        CheckedTypeTransferResult refreshed_types;
        CheckedAggregateLayoutPlan refreshed_layouts;
        auto refreshed_functions = admit_program_functions(owned_, error,
            &refreshed_types, &refreshed_layouts);
        if (!refreshed_functions) return false;
        {
            std::lock_guard guard(*admitted_types_mutex_);
            admitted_types_ = std::move(refreshed_types);
        }
        layout_plan_ = std::move(refreshed_layouts);
        admitted_functions_ = std::move(*refreshed_functions);
        return true;
    }
    [[nodiscard]] std::optional<DeferredBody> lower_deferred_lambda(
        std::uint32_t identity, std::string& error) const {
        error.clear();
        if (!body_owner_complete()) {
            error = "deferred lambda lowering requires a body-complete owner";
            return std::nullopt;
        }
        if (!lowering_context_) {
            error = "deferred lambda has no source-owned lowering context";
            return std::nullopt;
        }
        const auto indexed = lowering_context_->lambda_index_by_identity.find(identity);
        if (indexed == lowering_context_->lambda_index_by_identity.end() ||
            indexed->second >= lowering_context_->lambdas.size()) {
            error = "deferred lambda identity is not authenticated";
            return std::nullopt;
        }
        const auto& found = lowering_context_->lambdas[indexed->second];
        if (!found.body || !found.types) {
            error = "deferred lambda identity has incomplete owner data";
            return std::nullopt;
        }
        const CheckedTypedBody* typed_body = nullptr;
        const ASTFuncDecl* typed_owner = nullptr;
        if (!found.global) {
            if (!lowering_context_->instances || found.owner >= lowering_context_->instances->functions.size() ||
                !lowering_context_->instances->functions[found.owner] ||
                !lowering_context_->instances->functions[found.owner]->definition ||
                !lowering_context_->instances->functions[found.owner]->definition->declaration) {
                error = "deferred lambda has no authenticated enclosing function owner";
                return std::nullopt;
            }
            typed_owner = &lowering_context_->instances->functions[found.owner]->definition->declaration->as.func;
            const auto typed = lowering_context_->instances->typed_body_for(typed_owner, error);
            if (!typed) {
                if (error.empty()) error = "deferred lambda has no materialized typed-body owner";
                return std::nullopt;
            }
            typed_body = typed.get();
        }
        const auto* identities = &lowering_context_->global_lambdas;
        if (!found.global) {
            if (found.owner >= lowering_context_->function_lambdas.size()) {
                error = "deferred lambda has no authenticated function lambda identity map";
                return std::nullopt;
            }
            identities = &lowering_context_->function_lambdas[found.owner];
        } else {
            const auto global_identity = lowering_context_->global_lambdas.find(found.body);
            if (global_identity == lowering_context_->global_lambdas.end() ||
                global_identity->second != found.identity) {
                error = "deferred global lambda identity is not authenticated";
                return std::nullopt;
            }
        }
        const auto lowering_view = found.types ? found.types->lowering_snapshot() : nullptr;
        DeferredBody result;
        auto body = CheckedExpressionCfg::lower_lambda(
            *found.body, error, &lowering_context_->function_identities,
            &result.literals, &lowering_context_->record_layouts, identities,
            &result.captures, &lowering_context_->global_identities,
            &lowering_context_->host_types, &lowering_context_->type_identities,
            &lowering_context_->variant_payloads, &result.capture_types,
            lowering_view.get(), typed_body, typed_owner);
        if (!body) return std::nullopt;
        result.body = std::move(*body);
        return result;
    }
    // One registry belongs to one immutable checked source generation. It is
    // shared by managed callers and future tier providers; it never owns raw
    // source pointers or compiler objects. Publications without an
    // authenticated package-owner generation return null until that owner is
    // available; they must not expose a registry that rejects every request.
    [[nodiscard]] const std::shared_ptr<CheckedExecutableBodyJobRegistry>&
    executable_body_jobs() const noexcept { return executable_body_jobs_; }
    // Resolve one executable body through the generation-owned publication
    // boundary.  Callers supply an owner-authenticated body fingerprint and a
    // compiler-owned lowerer; concurrent tiers share the same in-flight job.
    // This API deliberately does not expose AST, analyzer, or arena state to
    // the runtime.  Source publication currently pre-publishes the bodies,
    // so this is also the compatibility seam that lets the eager path be
    // retired without changing function identities or frame ownership.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result request_executable_body(
        const CheckedFunctionId& function,
        const std::array<std::uint8_t, 32>& body_fingerprint,
        const CheckedExecutableBodyJobRegistry::Lowerer& lower) const {
        if (!executable_body_jobs_ || !linked_metadata_ ||
            !linked_metadata_->contains_body(function)) {
            return {nullptr, "executable body has no authenticated package owner", false, {}};
        }
        std::array<std::uint8_t, 32> generation{};
        bool found_generation = false;
        for (const auto& owner : package_sources_) {
            if (owner.identity == function.package) {
                generation = owner.generation_digest;
                found_generation = true;
                break;
            }
        }
        if (!found_generation)
            return {nullptr, "executable body has no current package generation", true, {}};
        return executable_body_jobs_->get_or_lower(
            CheckedBodyRequest{function.package, generation, function, body_fingerprint}, lower);
    }
    // Runtime-facing overload. Providers are registered by the component
    // publication transaction; runtime code cannot inject an alternate
    // lowerer or bypass package-generation authentication.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result request_executable_body(
        const CheckedFunctionId& function,
        const std::array<std::uint8_t, 32>& body_fingerprint) const {
        if (!executable_body_jobs_ || !linked_metadata_ ||
            !linked_metadata_->contains_body(function))
            return {nullptr, "executable body has no authenticated package owner", false, {}};
        std::array<std::uint8_t, 32> generation{};
        for (const auto& owner : package_sources_)
            if (owner.identity == function.package) {
                generation = owner.generation_digest;
                return executable_body_jobs_->request(
                    CheckedBodyRequest{function.package, generation, function, body_fingerprint});
            }
        return {nullptr, "executable body has no current package generation", true, {}};
    }
    // Build an optimized immutable generation from the same authenticated
    // package owners.  This is deliberately a publication operation rather
    // than a runtime selector: the rewritten tables are re-admitted, then
    // linked again with the original package identities and certificates.
    // The resulting generation can therefore own a separate native image
    // without changing value layouts, host contracts, or GC/root semantics.
    [[nodiscard]] std::shared_ptr<const CheckedSourceProgram> republish_optimized(
        std::string& error, const LoweringProfile* profile = nullptr) const {
        error.clear();
        if (!execution_admitted_) {
            error = "optimized publication requires an admitted source program";
            return {};
        }
        if (package_sources_.empty()) {
            auto tables = owned_;
            auto optimized = publish_tables(std::move(tables), error, profile,
                PublicationTier::Optimized);
            if (!optimized) return {};
            if (!linked_metadata_ || linked_metadata_->packages().size() != 1) {
                error = "optimized single-package publication has invalid package metadata";
                return {};
            }
            const auto package = *linked_metadata_->packages().begin();
            auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
            if (!metadata->add_package(package, error)) return {};
            const auto functions = optimized->functions();
            const auto signatures = optimized->function_signature_indices();
            if (functions.size() != signatures.size()) {
                error = "optimized single-package publication has mismatched signatures";
                return {};
            }
            for (std::size_t index = 0; index < functions.size(); ++index)
                if (!metadata->add_body(CheckedFunctionId{package, index}, error)) return {};
            metadata->set_primary_package(package, static_cast<std::uint32_t>(functions.size()));
            for (std::size_t caller = 0; caller < functions.size(); ++caller) {
                for (std::size_t instruction = 0; instruction < functions[caller].instructions.size(); ++instruction) {
                    const auto& operation = functions[caller].instructions[instruction];
                    if (operation.opcode != VJ_CPP_OPCODE_CALL_DIRECT ||
                        operation.target_function >= functions.size() ||
                        signatures[operation.target_function] == 0) {
                        if (operation.opcode == VJ_CPP_OPCODE_CALL_DIRECT) {
                            error = "optimized single-package publication has an invalid direct target";
                            return {};
                        }
                        continue;
                    }
                    if (!metadata->add_relocation(CheckedFunctionRelocation{
                            CheckedFunctionId{package, caller},
                            CheckedFunctionId{package, operation.target_function},
                            static_cast<std::uint32_t>(instruction),
                            signatures[operation.target_function], operation.call_argument_count,
                            functions[operation.target_function].descriptor.asynchronous != 0}, error)) return {};
                }
            }
            return publish_tables(std::move(optimized->owned_), error, profile,
                PublicationTier::Baseline, nullptr, nullptr, {}, {}, {},
                std::move(metadata), {});
        }
        if (!linked_metadata_) {
            error = "optimized linked publication requires authenticated package metadata";
            return {};
        }
        std::vector<CheckedProgramTablesLinker::PackageInput> packages;
        packages.reserve(package_sources_.size());
        for (const auto& source : package_sources_) {
            // The application owner can be an unpublished member of the same
            // linked publication transaction.  It already owns the complete
            // semantic body product and authenticated tables, but has no
            // standalone execution_admitted flag until the transaction is
            // committed.  Requiring that flag here would force a duplicate
            // package admission and reject valid linked AOT publication.
            if (!source.program || !source.program->body_owner_complete()) {
                error = "optimized publication encountered an incomplete package owner";
                return {};
            }
            const bool has_certificates =
                source.program->admitted_functions().size() == source.program->functions().size() &&
                source.program->admitted_types().values.size() == source.program->functions().size() &&
                source.program->admitted_types().locals.size() == source.program->functions().size();
            packages.push_back({source.identity, &source.program->owned_tables(),
                has_certificates ? &source.program->admitted_function_storage() : nullptr,
                has_certificates ? &source.program->admitted_types() : nullptr});
        }
        auto linked = CheckedProgramTablesLinker::link_closure(packages, *linked_metadata_, error);
        if (!linked) return {};
        // Rewrite the linked table generation before attaching identity
        // metadata. Rewrites can remove or move direct-call instructions, so
        // carrying the pre-rewrite relocation table into optimized admission
        // would authenticate the wrong instruction shape.
        auto optimized = publish_tables(std::move(*linked), error, profile,
            PublicationTier::Optimized);
        if (!optimized) return {};
        const auto bodies = optimized->functions();
        const auto signatures = optimized->function_signature_indices();
        if (bodies.size() != signatures.size()) {
            error = "optimized linked publication produced mismatched function signatures";
            return {};
        }
        auto metadata = std::make_shared<CheckedLinkedProgramMetadata>();
        std::vector<std::pair<std::size_t, std::size_t>> package_ranges;
        package_ranges.reserve(package_sources_.size());
        std::size_t base = 0;
        for (const auto& source : package_sources_) {
            if (!source.program) {
                error = "optimized linked publication contains a null package owner";
                return {};
            }
            const auto count = source.program->functions().size();
            if (count > bodies.size() - base || !metadata->add_package(source.identity, error)) return {};
            package_ranges.emplace_back(base, base + count);
            for (std::size_t symbol = 0; symbol < count; ++symbol)
                if (!metadata->add_body(CheckedFunctionId{source.identity, symbol}, error)) return {};
            base += count;
        }
        if (base != bodies.size()) {
            error = "optimized linked publication package ranges do not cover the linked body set";
            return {};
        }
        const auto locate = [&](std::size_t function) -> std::optional<std::pair<std::size_t, std::size_t>> {
            for (std::size_t package = 0; package < package_ranges.size(); ++package) {
                const auto [begin, end] = package_ranges[package];
                if (function >= begin && function < end) return std::pair{package, function - begin};
            }
            return std::nullopt;
        };
        const auto primary = linked_metadata_->primary_package().value_or(package_sources_.front().identity);
        std::size_t primary_count = 0;
        for (const auto& source : package_sources_)
            if (source.identity == primary) { primary_count = source.program->functions().size(); break; }
        metadata->set_primary_package(primary, static_cast<std::uint32_t>(primary_count));
        for (std::size_t caller = 0; caller < bodies.size(); ++caller) {
            const auto caller_owner = locate(caller);
            if (!caller_owner) { error = "optimized linked publication cannot locate a caller owner"; return {}; }
            for (std::size_t instruction = 0; instruction < bodies[caller].instructions.size(); ++instruction) {
                const auto& operation = bodies[caller].instructions[instruction];
                if (operation.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
                if (operation.target_function >= bodies.size() || operation.target_function >= signatures.size()) {
                    error = "optimized linked publication contains an invalid direct target";
                    return {};
                }
                const auto target_owner = locate(operation.target_function);
                if (!target_owner) {
                    error = "optimized linked publication cannot authenticate a direct target";
                    return {};
                }
                const auto& target_source = package_sources_[target_owner->first];
                if (!target_source.program ||
                    target_owner->second >= target_source.program->function_signature_indices().size() ||
                    target_source.program->function_signature_indices()[target_owner->second] == 0) {
                    error = "optimized linked publication cannot authenticate a package-local target";
                    return {};
                }
                if (!metadata->add_relocation(CheckedFunctionRelocation{
                        CheckedFunctionId{package_sources_[caller_owner->first].identity, caller_owner->second},
                        CheckedFunctionId{package_sources_[target_owner->first].identity, target_owner->second},
                        static_cast<std::uint32_t>(instruction),
                        target_source.program->function_signature_indices()[target_owner->second],
                        operation.call_argument_count,
                        target_source.program->functions()[target_owner->second].descriptor.asynchronous != 0}, error)) return {};
            }
        }
        return publish_tables(std::move(optimized->owned_), error, profile,
            PublicationTier::Baseline, nullptr, nullptr, {}, {}, {},
            std::move(metadata),
            std::make_shared<const std::vector<PackageSource>>(package_sources_));
    }
    [[nodiscard]] bool execution_admitted() const noexcept { return execution_admitted_; }
    [[nodiscard]] bool product_entry_admitted() const noexcept { return product_entry_admitted_; }

    // Deferred executable lowering is allowed only after the complete
    // semantic body product has been published. A non-null lowering context
    // alone is not sufficient for package or component admission.
    [[nodiscard]] bool body_owner_complete() const noexcept {
        if (execution_admitted_) return true;
        const auto cached = body_owner_state_->load(std::memory_order_acquire);
        if (cached == 1) return true;
        if (cached == 2) return false;
        bool complete = true;
        if (!lowering_context_ || !lowering_context_->instances) {
            complete = false;
        } else {
            const auto& functions = lowering_context_->instances->functions;
            if (lowering_context_->function_lambdas.size() < functions.size()) {
                complete = false;
            } else {
                for (const auto& instance : functions) {
                    if (!instance || !instance->definition || !instance->definition->declaration) {
                        complete = false;
                        break;
                    }
                    const auto owner = &instance->definition->declaration->as.func;
                    if (!lowering_context_->instances->has_complete_body_product(owner)) {
                        complete = false;
                        break;
                    }
                }
            }
        }
        // Incomplete is a transient state while a source owner is being
        // materialized.  Do not cache it as a permanent rejection: deferred
        // body publication and package admission may complete the same owner
        // later, and must be able to re-evaluate the certificate.  Only the
        // positive certificate is monotonic and safe to cache.
        if (complete) body_owner_state_->store(1, std::memory_order_release);
        return complete;
    }
private:
    // Source construction and decoded transport converge here. This validates
    // the executable data contract, not artifact compatibility or producer trust.
    // The artifact owner must establish those before calling this boundary.
    [[nodiscard]] static std::shared_ptr<const CheckedSourceProgram> publish_tables_internal(
        CheckedProgramTables tables, std::string& error,
        const LoweringProfile* profile,
        PublicationTier tier,
        CheckedTypeTransferResult* precomputed_types,
        std::vector<Function>* precomputed_functions,
        std::shared_ptr<const std::vector<ValueLayout>> precomputed_value_layouts,
        std::shared_ptr<const FrameBaseline> precomputed_frame_baseline,
        std::shared_ptr<const ExecutionImage> precomputed_execution_image,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata,
        std::shared_ptr<const std::vector<PackageSource>> package_sources,
        bool precomputed_functions_validated,
        std::shared_ptr<const LoweringContext> lowering_context = {}) {
        ProfileCursor timing(profile);
        error.clear();
        CheckedTypeTransferResult admitted_types;
        CheckedAggregateLayoutPlan admitted_layouts;
        auto functions = (precomputed_types || precomputed_functions)
            ? admit_program_functions_mode<true>(tables, error, &admitted_types, &admitted_layouts,
                profile ? profile->event : nullptr, profile ? profile->context : nullptr,
                precomputed_types, precomputed_functions, precomputed_functions_validated)
            : admit_program_functions_mode<false>(tables, error, &admitted_types, &admitted_layouts,
                profile ? profile->event : nullptr, profile ? profile->context : nullptr,
                nullptr, nullptr);
        if (!functions) return {};
        timing.finish("cpp.admission.initial");
        if (tier == PublicationTier::Optimized) {
            if (fold_checked_forwarding_calls(tables.functions_)) {
                timing.finish("cpp.admission.forwarding-rewrite");
                functions = admit_program_functions(tables, error, &admitted_types,
                    &admitted_layouts, profile ? profile->event : nullptr,
                    profile ? profile->context : nullptr);
                if (!functions) return {};
                timing.finish("cpp.admission.forwarding-recheck");
            }
            std::size_t leaf_rewrites = 0;
            if (fold_checked_leaf_inlines(tables.functions_, &leaf_rewrites)) {
                timing.finish("cpp.admission.leaf-rewrite");
                functions = admit_program_functions(tables, error, &admitted_types,
                    &admitted_layouts, profile ? profile->event : nullptr,
                    profile ? profile->context : nullptr);
                if (!functions) return {};
                timing.finish("cpp.admission.leaf-recheck");
            }
            std::vector<std::vector<std::uint8_t>> shared_locals(tables.functions_.size());
            for (std::size_t index = 0; index < tables.functions_.size(); ++index)
                shared_locals[index].assign(tables.functions_[index].descriptor.local_count, 0);
            for (std::size_t caller = 0; caller < tables.functions_.size(); ++caller) {
                for (const auto& operation : tables.functions_[caller].instructions) {
                    if (operation.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE) continue;
                    if (operation.target_function >= shared_locals.size() ||
                        operation.reserved > tables.captures_.size() ||
                        operation.reserved2 > tables.captures_.size() - operation.reserved) {
                        error = "region inline shared-local classification found an invalid closure capture";
                        return {};
                    }
                    for (std::uint32_t capture_index = 0; capture_index < operation.reserved2; ++capture_index) {
                        const auto& capture = tables.captures_[operation.reserved + capture_index];
                        if (capture.mode != VJ_CPP_CAPTURE_SHARED_CELL) continue;
                        if (capture.source_local_slot >= shared_locals[caller].size() ||
                            capture.target_local_slot >= shared_locals[operation.target_function].size()) {
                            error = "region inline shared-local classification found an out-of-range capture";
                            return {};
                        }
                        shared_locals[caller][capture.source_local_slot] = 1;
                        shared_locals[operation.target_function][capture.target_local_slot] = 1;
                    }
                }
            }
            CheckedRegionInlineStats region_stats;
            const auto region_rewrites = fold_checked_region_inlines(tables.functions_, &region_stats, shared_locals);
            if (const char* diagnostic_path = std::getenv("VJ_REGION_INLINE_DIAGNOSTIC_FILE");
                diagnostic_path && *diagnostic_path) {
                if (FILE* diagnostic = std::fopen(diagnostic_path, "ab")) {
                    std::fprintf(diagnostic,
                        "{\"schema\":\"vj.region-inline-admission/v1\",\"functions\":%zu,\"plannedFunctions\":%zu,\"planRejectedAsync\":%zu,\"planRejectedSize\":%zu,\"planRejectedOpcode\":%zu,\"planRejectedControl\":%zu,\"planRejectedMultipleReturn\":%zu,\"planRejectedTask\":%zu,\"directCalls\":%zu,\"targetWithoutPlan\":%zu,\"asyncTarget\":%zu,\"cyclicTarget\":%zu,\"asyncDescendant\":%zu,\"unauthenticated\":%zu,\"growthRejected\":%zu,\"mappingRejected\":%zu,\"rewrites\":%zu,\"leafRewrites\":%zu}\n",
                        region_stats.functions, region_stats.planned_functions, region_stats.plan_rejected_async,
                        region_stats.plan_rejected_size, region_stats.plan_rejected_opcode, region_stats.plan_rejected_control,
                        region_stats.plan_rejected_multiple_return, region_stats.plan_rejected_task,
                        region_stats.direct_calls,
                        region_stats.target_without_plan, region_stats.async_target, region_stats.cyclic_target,
                        region_stats.async_descendant, region_stats.unauthenticated, region_stats.growth_rejected,
                        region_stats.mapping_rejected, region_stats.rewrites, leaf_rewrites);
                    std::fprintf(diagnostic, "{\"schema\":\"vj.region-inline-opcodes/v1\",\"counts\":{");
                    bool first_opcode = true;
                    for (std::size_t opcode = 0; opcode < region_stats.unsupported_opcode_counts.size(); ++opcode) {
                        const auto count = region_stats.unsupported_opcode_counts[opcode];
                        if (!count) continue;
                        std::fprintf(diagnostic, "%s\"%zu\":%zu", first_opcode ? "" : ",", opcode, count);
                        first_opcode = false;
                    }
                    std::fprintf(diagnostic, "}}\n");
                    std::fclose(diagnostic);
                }
            }
            if (region_rewrites) {
                timing.finish("cpp.admission.region-rewrite");
                functions = admit_program_functions(tables, error, &admitted_types,
                    &admitted_layouts, profile ? profile->event : nullptr,
                    profile ? profile->context : nullptr);
                if (!functions) return {};
                timing.finish("cpp.admission.region-recheck");
            }
        }
        CheckedSourceProgram program;
        program.owned_ = std::move(tables);
        program.layout_plan_ = std::move(admitted_layouts);
        program.admitted_types_ = std::move(admitted_types);
        program.admitted_functions_ = std::move(*functions);
        program.precomputed_value_layouts_ = std::move(precomputed_value_layouts);
        program.precomputed_frame_baseline_ = std::move(precomputed_frame_baseline);
        program.precomputed_execution_image_ = std::move(precomputed_execution_image);
        program.linked_metadata_ = std::move(linked_metadata);
        program.lowering_context_ = std::move(lowering_context);
        if (package_sources && !package_sources->empty()) {
            program.executable_body_jobs_ = std::make_shared<CheckedExecutableBodyJobRegistry>();
            if (!program.linked_metadata_ || package_sources->size() != program.linked_metadata_->packages().size()) {
                error = "package source owners do not match linked metadata";
                return {};
            }
            std::unordered_set<CheckedPackageId, CheckedPackageIdHash> seen_packages;
            for (std::size_t package_index = 0; package_index < package_sources->size(); ++package_index) {
                const auto& package_source = (*package_sources)[package_index];
                const bool owner_ready = package_source.program &&
                    package_source.program->body_owner_complete();
                if (!owner_ready ||
                    !program.linked_metadata_->contains_package(package_source.identity) ||
                    !seen_packages.insert(package_source.identity).second) {
                    error = "package source owner is missing, unauthenticated, or duplicated (index=" +
                        std::to_string(package_index) + ")";
                    return {};
                }
                std::size_t body_count = 0;
                std::uint64_t max_symbol = 0;
                for (const auto& body : program.linked_metadata_->bodies()) {
                    if (body.package != package_source.identity) continue;
                    ++body_count;
                    max_symbol = std::max(max_symbol, body.symbol);
                }
                if (body_count != package_source.program->functions().size() ||
                    (body_count && max_symbol + 1 != body_count)) {
                    error = "package source owner function table differs from linked metadata (index=" +
                        std::to_string(package_index) + ")";
                    return {};
                }
                for (std::uint64_t symbol = 0; symbol < body_count; ++symbol)
                    if (!program.linked_metadata_->contains_body(
                            CheckedFunctionId{package_source.identity, symbol})) {
                        error = "package source owner has an unauthenticated function symbol (index=" +
                            std::to_string(package_index) + ")";
                        return {};
                    }
            }
            if (seen_packages.size() != program.linked_metadata_->packages().size()) {
                error = "package source owner set is incomplete";
                return {};
            }
            program.package_sources_ = std::move(*package_sources);
            for (const auto& package_source : program.package_sources_) {
                if (!program.executable_body_jobs_->register_generation(
                        package_source.identity, package_source.generation_digest, error)) return {};
            }
        }
        program.execution_admitted_ = true;
        program.product_entry_admitted_ = !program.admitted_functions_[program.owned_.entry_].closure_code &&
            program.admitted_functions_[program.owned_.entry_].parameters.empty();
        return std::make_shared<const CheckedSourceProgram>(std::move(program));
    }
public:
    // Public publication always uses the conservative verifier. The internal
    // linked-publication helper receives its skip capability only after owner
    // identity has been checked in publish_linked_packages.
    [[nodiscard]] static std::shared_ptr<const CheckedSourceProgram> publish_tables(
        CheckedProgramTables tables, std::string& error,
        const LoweringProfile* profile = nullptr,
        PublicationTier tier = PublicationTier::Baseline,
        CheckedTypeTransferResult* precomputed_types = nullptr,
        std::vector<Function>* precomputed_functions = nullptr,
        std::shared_ptr<const std::vector<ValueLayout>> precomputed_value_layouts = {},
        std::shared_ptr<const FrameBaseline> precomputed_frame_baseline = {},
        std::shared_ptr<const ExecutionImage> precomputed_execution_image = {},
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {},
        std::shared_ptr<const std::vector<PackageSource>> package_sources = {},
        bool precomputed_functions_validated = false) {
        return publish_tables_internal(std::move(tables), error, profile, tier,
            precomputed_types, precomputed_functions, std::move(precomputed_value_layouts),
            std::move(precomputed_frame_baseline), std::move(precomputed_execution_image),
            std::move(linked_metadata), std::move(package_sources), precomputed_functions_validated);
    }
    [[nodiscard]] std::shared_ptr<const CheckedSourceProgram> publish(
        std::string& error, const LoweringProfile* profile = nullptr,
        PublicationTier tier = PublicationTier::Baseline,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {},
        std::shared_ptr<const std::vector<PackageSource>> package_sources = {}) && {
        return publish_tables_internal(std::move(owned_), error, profile, tier,
            nullptr, nullptr, {}, {}, {}, std::move(linked_metadata), std::move(package_sources),
            false, std::move(lowering_context_));
    }
    [[nodiscard]] const CheckedTypeGraph& checked_types() const noexcept { return owned_.checked_types_; }
    [[nodiscard]] const std::shared_ptr<const std::vector<ValueLayout>>& precomputed_value_layouts() const noexcept {
        return precomputed_value_layouts_;
    }
    [[nodiscard]] std::shared_ptr<const FrameBaseline> build_frame_baseline() const {
        auto baseline = std::make_shared<FrameBaseline>();
        const auto bodies = functions();
        baseline->type_words.resize(bodies.size());
        baseline->shared_locals.resize(bodies.size());
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            baseline->type_words[index] = admitted_types_.values[index];
            baseline->type_words[index].insert(baseline->type_words[index].end(),
                admitted_types_.locals[index].begin(), admitted_types_.locals[index].end());
            baseline->shared_locals[index].assign(bodies[index].descriptor.local_count, 0);
        }
        for (std::size_t caller = 0; caller < bodies.size(); ++caller)
            for (const auto& op : bodies[caller].instructions)
                if (op.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE)
                    for (std::uint32_t index = 0; index < op.reserved2; ++index) {
                        const auto& capture = owned_.captures_[op.reserved + index];
                        if (capture.mode != VJ_CPP_CAPTURE_SHARED_CELL) continue;
                        baseline->shared_locals[caller][capture.source_local_slot] = 1;
                        baseline->shared_locals[op.target_function][capture.target_local_slot] = 1;
                    }
        return baseline;
    }
    [[nodiscard]] const std::shared_ptr<const FrameBaseline>& precomputed_frame_baseline() const noexcept {
        return precomputed_frame_baseline_;
    }
    [[nodiscard]] const std::shared_ptr<const ExecutionImage>& precomputed_execution_image() const noexcept {
        return precomputed_execution_image_;
    }
    // Image metadata is a one-shot hydration input. Once the component owner
    // has been restored, release the serialized vectors so the live program
    // retains only its canonical tables and runtime owners. This method is
    // intentionally const because the published program is shared immutable
    // state; the release is part of the loader's single-threaded publication
    // transaction and must happen before the owner becomes observable.
    void release_precomputed_execution_image() const noexcept {
        precomputed_execution_image_.reset();
    }
    [[nodiscard]] std::shared_ptr<const std::vector<ValueLayout>>
    release_precomputed_value_layouts() const noexcept {
        // Keep the immutable vector shared until the source owner is
        // destroyed. Resetting it during artifact hydration can synchronously
        // destroy thousands of nested child-offset vectors on the startup
        // thread; the component owner already shares the same storage.
        return precomputed_value_layouts_;
    }
    [[nodiscard]] const CheckedAggregateLayoutPlan& layout_plan() const noexcept { return layout_plan_; }
    // Exact program-local type words derived during complete CFG admission.
    // Runtime binding must translate them through its own type catalogue.
    [[nodiscard]] const CheckedTypeTransferResult& admitted_types() const noexcept { return admitted_types_; }
    [[nodiscard]] std::size_t function_count() const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return owned_.functions_.size();
    }
    [[nodiscard]] std::size_t literal_count() const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return owned_.literals_.strings().size();
    }
    [[nodiscard]] std::size_t capture_count() const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return owned_.captures_.size();
    }
    [[nodiscard]] std::size_t global_type_count() const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return owned_.global_types_.size();
    }
    [[nodiscard]] std::vector<std::uint32_t> global_types_snapshot() const {
        std::lock_guard guard(*materialized_body_mutex_);
        return owned_.global_types_;
    }
    [[nodiscard]] std::vector<std::string> literal_strings_snapshot() const {
        std::lock_guard guard(*materialized_body_mutex_);
        const auto strings = owned_.literals_.strings();
        return {strings.begin(), strings.end()};
    }
    [[nodiscard]] std::optional<std::string> literal_string(std::size_t index) const {
        std::lock_guard guard(*materialized_body_mutex_);
        const auto& strings = owned_.literals_.strings();
        if (index >= strings.size()) return std::nullopt;
        return strings[index];
    }
    [[nodiscard]] std::vector<std::uint32_t> initializers_snapshot() const {
        std::lock_guard guard(*materialized_body_mutex_);
        return owned_.initializers_;
    }
    [[nodiscard]] std::uint32_t entry_function() const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return owned_.entry_;
    }
    [[nodiscard]] bool function_has_parameters(std::uint32_t function) const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return function < owned_.functions_.size() && !owned_.functions_[function].parameters.empty();
    }
    [[nodiscard]] CheckedTypeTransferResult admitted_types_snapshot() const {
        std::lock_guard guard(*admitted_types_mutex_);
        return admitted_types_;
    }
    // Checked type-transfer rows are immutable for published bodies. Runtime
    // planners borrow the selected row instead of copying the complete
    // transfer graph for every first function entry.
    [[nodiscard]] std::span<const std::uint32_t> admitted_value_roots_view(
        std::uint32_t function) const noexcept {
        return function < admitted_types_.values.size() ? admitted_types_.values[function] : std::span<const std::uint32_t>{};
    }
    [[nodiscard]] std::span<const std::uint32_t> admitted_local_roots_view(
        std::uint32_t function) const noexcept {
        return function < admitted_types_.locals.size() ? admitted_types_.locals[function] : std::span<const std::uint32_t>{};
    }
    // A source-lazy declaration publishes parameter roots only. The first
    // executable body supplies its complete SSA slot roots at the demand
    // boundary; update the authenticated transfer facts atomically before a
    // frame or operation plan consumes them.
    [[nodiscard]] bool publish_deferred_type_roots(std::uint32_t function,
        std::span<const std::uint32_t> values, std::span<const std::uint32_t> locals) const {
        std::lock_guard guard(*admitted_types_mutex_);
        if (function >= admitted_types_.values.size() || function >= admitted_types_.locals.size()) return false;
        admitted_types_.values[function].assign(values.begin(), values.end());
        admitted_types_.locals[function].assign(locals.begin(), locals.end());
        return true;
    }
    // Close a source package's lazy table entry after its body has been
    // authenticated and lowered. The package table remains the canonical
    // artifact owner; private literal/capture pools are relocated here before
    // the component can serialize an execution image.
    [[nodiscard]] bool publish_materialized_body(std::uint32_t function,
        const CheckedFunctionTables& body, const CheckedExecutableBodyResources& resources,
        std::string& error, bool resources_relocated = false) const {
        error.clear();
        if (!body_owner_complete()) {
            error = "deferred body publication requires a body-complete owner";
            return false;
        }
        std::lock_guard guard(*materialized_body_mutex_);
        if (function >= owned_.functions_.size()) {
            error = "deferred body is outside the source table owner";
            return false;
        }
        if (owned_.functions_[function].descriptor.entry_block != VJ_CPP_LAZY_FUNCTION_ENTRY)
            return true;
        if (body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "source materialized-body publication received a lazy descriptor";
            return false;
        }
        if (!resources.coherent()) {
            error = "deferred body resources are incoherent";
            return false;
        }
        auto relocated = body;
        const auto literal_base = owned_.literals_.strings().size();
        if (resources.literals) {
            if (!owned_.literals_.append_from(resources.literals->strings(), error)) return false;
        }
        const auto capture_base = owned_.captures_.size();
        if (resources.captures) {
            if (resources.capture_types->size() != resources.captures->size()) {
                error = "deferred body capture resource counts differ";
                return false;
            }
            owned_.captures_.insert(owned_.captures_.end(), resources.captures->begin(), resources.captures->end());
            owned_.capture_types_.insert(owned_.capture_types_.end(), resources.capture_types->begin(), resources.capture_types->end());
        }
        for (auto& instruction : relocated.instructions) {
            if (!resources_relocated && instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT) {
                if (instruction.immediate < 0 || static_cast<std::uint64_t>(instruction.immediate) > UINT32_MAX ||
                    literal_base > static_cast<std::size_t>(INT64_MAX) - static_cast<std::uint64_t>(instruction.immediate)) {
                    error = "deferred body literal identity is invalid";
                    return false;
                }
                instruction.immediate += static_cast<std::int64_t>(literal_base);
            } else if (!resources_relocated && instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                if (capture_base > UINT32_MAX - instruction.reserved) {
                    error = "deferred body capture identity overflows";
                    return false;
                }
                instruction.reserved += static_cast<std::uint32_t>(capture_base);
            }
            // A function value's representation is the authenticated target
            // callable, not the source-level alias used at the call site.
            // Re-anchor its SSA value to the target function signature after
            // package relocation so generic aliases cannot publish a foreign
            // storage identity.
            if (instruction.opcode == VJ_CPP_OPCODE_FUNCTION_ID &&
                instruction.result != UINT32_MAX &&
                instruction.target_function < owned_.function_signatures_.size() &&
                instruction.result < relocated.value_type_roots.size()) {
                relocated.value_type_roots[instruction.result] =
                    owned_.function_signatures_[instruction.target_function];
            }
        }
        owned_.functions_[function] = std::move(relocated);
        if (materialized_body_snapshots_.size() < owned_.functions_.size())
            materialized_body_snapshots_.resize(owned_.functions_.size());
        materialized_body_snapshots_[function] =
            std::make_shared<const CheckedFunctionTables>(owned_.functions_[function]);
        return true;
    }
    [[nodiscard]] const std::vector<Function>& admitted_function_storage() const noexcept {
        return admitted_functions_;
    }
    [[nodiscard]] std::span<const Function> admitted_functions() const noexcept { return admitted_functions_; }
    [[nodiscard]] std::span<const CheckedFunctionTables> functions() const noexcept { return owned_.functions_; }
    [[nodiscard]] const CheckedProgramLiterals& literals() const noexcept { return owned_.literals_; }
    [[nodiscard]] std::span<const uint32_t> function_signature_indices() const noexcept { return owned_.function_signatures_; }
    [[nodiscard]] std::span<const uint32_t> function_result_type_indices() const noexcept { return owned_.function_results_; }
    [[nodiscard]] std::span<const std::string> function_names() const noexcept { return owned_.function_names_; }

    // Establish the immutable certificate for a freshly lowered source
    // package before it enters a multi-package link transaction.  The
    // certificate is owned by this exact table owner, so the linker can reuse
    // it without treating a dependency package as untrusted merely because
    // the application package was compiled in the same launch.
    [[nodiscard]] bool prepare_admission_certificate(std::string& error) {
        error.clear();
        if (!body_owner_complete()) {
            error = "source package admission requires a body-complete owner";
            if (!lowering_context_ || !lowering_context_->instances) {
                error += ": missing lowering instances";
            } else {
                const auto& functions = lowering_context_->instances->functions;
                if (lowering_context_->function_lambdas.size() < functions.size()) {
                    error += ": function lambda identity map is incomplete";
                } else {
                    for (std::size_t index = 0; index < functions.size(); ++index) {
                        const auto& instance = functions[index];
                        if (!instance || !instance->definition || !instance->definition->declaration) {
                            error += ": missing function owner at index " + std::to_string(index);
                            break;
                        }
                        const auto* owner = &instance->definition->declaration->as.func;
                        if (!lowering_context_->instances->has_complete_body_product(owner)) {
                            error += ": incomplete body at index " + std::to_string(index);
                            if (owner->name) {
                                error += " (" + std::string(owner->name, owner->name_length) + ")";
                            }
                            error += ": " + lowering_context_->instances->body_product_diagnostic(owner);
                            break;
                        }
                    }
                }
            }
            return false;
        }
        CheckedTypeTransferResult admitted_types;
        CheckedAggregateLayoutPlan admitted_layouts;
        auto admitted = admit_program_functions(owned_, error, &admitted_types,
            &admitted_layouts);
        if (!admitted) return false;
        admitted_types_ = std::move(admitted_types);
        layout_plan_ = std::move(admitted_layouts);
        admitted_functions_ = std::move(*admitted);
        execution_admitted_ = true;
        product_entry_admitted_ = !admitted_functions_[owned_.entry_].closure_code &&
            admitted_functions_[owned_.entry_].parameters.empty();
        return true;
    }
    // Consume the graph published by semantic admission. Module discovery and
    // source-path resolution have no owner in executable lowering.
    static std::optional<CheckedSourceProgram> lower_admitted_graph(
        const vj::semantic::CheckedCompilationGraph& graph,
        const Symbol& entry, std::string& error, const LoweringProfile* profile = nullptr,
        const CheckedExpressionCfg::FunctionIdentities* external_functions = nullptr,
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {}) {
        return lower_checked_sessions_impl(graph.initialization_sessions(), entry,
            error, true, profile, &graph, external_functions, std::move(graph_owner));
    }
    // Scopes must come from a fully checked compilation session. Discovery
    // retains imported aliases; the instance collector authenticates their definitions.
    static std::optional<CheckedSourceProgram> lower_checked_sessions(
        std::span<const SemanticAnalyzer* const> sessions, const Symbol& entry, std::string& error) {
        return lower_checked_sessions_impl(sessions, entry, error, false);
    }
private:
    static std::optional<CheckedSourceProgram> lower_checked_sessions_impl(
        std::span<const SemanticAnalyzer* const> sessions, const Symbol& entry, std::string& error,
        bool dependency_ordered, const LoweringProfile* profile = nullptr,
        const vj::semantic::CheckedCompilationGraph* sources = nullptr,
        const CheckedExpressionCfg::FunctionIdentities* external_functions = nullptr,
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {}) {
        ProfileCursor timing(profile);
        error.clear();
        std::vector<const Symbol*> candidate_functions;
        std::unordered_set<const ASTDecl*> candidate_declarations;
        for (const auto* session : sessions) {
            if (!session || !session->analysis_complete || session->has_errors ||
                session->config.defer_function_bodies ||
                session->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status != PASS_STATUS_COMPLETED ||
                session->pass_results[SEMANTIC_PASS_VALIDATION].status != PASS_STATUS_COMPLETED) {
                error = "direct source discovery requires complete successful checking sessions";
                return std::nullopt;
            }
            if (sources && !session->declarations.complete()) {
                error = "direct source admission requires complete declaration checking";
                return std::nullopt;
            }
            // A stdlib path is not an installed executable identity. ABI-
            // mismatched wrappers retain checked source bodies and must join
            // the candidate set. The per-record compiler_host_identity guard
            // below excludes wrappers actually published as host capabilities.
            // The declaration catalogue is the complete checked candidate set.
            // Reachability is deliberately left to CheckedExecutionInstances:
            // it already walks entry/global roots, authenticates every callable
            // use, and expands generic instances. Keeping a second AST visitor
            // here duplicated that work without adding a semantic guarantee.
            for (const auto& record : session->declarations.entries()) {
                const auto* binding = record.symbol;
                if (!binding || binding->kind != SYMBOL_FUNCTION ||
                    !binding->declaration || binding->declaration->type != ASTDeclType::DECL_FUNCTION)
                    continue;
                // Host identities can remain attached to checked source aliases.
                // Only a consumed body proves this declaration was committed as
                // a host owner; a retained body still owns its source ABI.
                if (binding->compiler_host_identity && !binding->declaration->as.func.body)
                    continue;
                if (sources && (!record.signature_resolved || !record.body_checked)) {
                    error = "direct source candidate function lacks complete checked ownership";
                    return std::nullopt;
                }
                if (candidate_declarations.insert(binding->declaration).second)
                    candidate_functions.push_back(binding);
            }
        }
        std::vector<const Symbol*> globals;
        for (const auto* session : sessions) {
            const auto installed_stdlib = external_functions && session->source_path &&
                (std::string_view(session->source_path).find("/stdlib/std/") != std::string_view::npos ||
                 std::string_view(session->source_path).starts_with("std/"));
            if (installed_stdlib) continue;
            const auto* program = session->current_program;
            if (!program || program->stmt_count || (program->decl_count && !program->declarations)) {
                error = "direct source session has unsupported top-level statements"; return std::nullopt;
            }
            for (size_t index = 0; index < program->decl_count; ++index) {
                const auto* declaration = program->declarations[index];
                if (declaration && declaration->type == ASTDeclType::DECL_EXPORT && declaration->as.export_decl &&
                    declaration->as.export_decl->kind == EXPORT_DECLARATION)
                    declaration = declaration->as.export_decl->as.decl.declaration;
                if (!declaration || declaration->type != ASTDeclType::DECL_VARIABLE) continue;
                const auto* binding = declaration->as.var.checked_binding;
                if (!binding || binding->declaration != declaration) {
                    error = "direct source global declaration lacks canonical checked identity"; return std::nullopt;
                }
                globals.push_back(binding);
            }
        }
        if (!globals.empty() && sessions.size() != 1 && !dependency_ordered) {
            error = "direct source multi-module initialization ordering is not implemented"; return std::nullopt;
        }
        std::vector<const Symbol*> global_aliases;
        for (const auto* session : sessions)
            scope_foreach(session->symbol_table->global_scope, [](Symbol* binding, void* context) {
                if ((binding->flags & SYMBOL_FLAG_IMPORTED) &&
                    (binding->kind == SYMBOL_VARIABLE || binding->kind == SYMBOL_CONSTANT))
                    static_cast<std::vector<const Symbol*>*>(context)->push_back(binding);
            }, &global_aliases);
        std::vector<HostNominal> nominals;
        for (const auto* session : sessions) {
            if (!session->module_loader) continue;
            for (size_t index = 0; index < std::size(vj_compiler_host_type_nodes); ++index) {
                const auto identity = static_cast<VJCompilerHostType>(index + 1);
                const auto kind = vj_compiler_host_type_nodes[index].kind;
                if (kind != VJCompilerHostTypeKind::Nominal && kind != VJCompilerHostTypeKind::Enum) continue;
                if (const auto* type = vj::semantic::resolve_compiler_host_nominal_type(session->module_loader, identity))
                    nominals.push_back({identity, type});
            }
        }
        timing.finish("cpp.lowering.binding-discovery");
        if (candidate_functions.empty()) {
            error = "direct source candidate set contains no checked functions";
            return std::nullopt;
        }
        return lower_impl(candidate_functions, entry, error, globals, global_aliases, nominals,
            profile, sources, external_functions, std::move(graph_owner));
    }
public:
    static std::optional<CheckedSourceProgram> lower(
        std::span<const Symbol* const> functions, const Symbol& entry, std::string& error,
        std::span<const Symbol* const> globals = {},
        std::span<const Symbol* const> global_aliases = {}) {
        return lower_impl(functions, entry, error, globals, global_aliases, {});
    }

    // Canonical publication boundary for independently compiled package
    // tables. Linking and semantic publication are one transaction: callers
    // cannot expose a partially relocated catalogue to the runtime.
    static std::shared_ptr<const CheckedSourceProgram> publish_linked_packages(
        std::span<const CheckedProgramTablesLinker::PackageInput> packages,
        const CheckedLinkedProgramMetadata& metadata, std::string& error,
        const LoweringProfile* profile = nullptr,
        PublicationTier tier = PublicationTier::Baseline,
        std::shared_ptr<const std::vector<PackageSource>> package_sources = {}) {
        ProfileCursor timing(profile);
        std::vector<CheckedProgramTablesLinker::PackageInput> linker_packages(packages.begin(), packages.end());
        std::vector<Function> precomputed_functions;
        CheckedTypeTransferResult precomputed_types;
        // A raw pair of certificate pointers is not a capability.  Only skip
        // the package-body verifier when every pointer is exactly the
        // immutable owner supplied in package_sources.  Otherwise the linker
        // receives no precomputed certificates and the conservative full
        // admission path remains active.
        bool has_package_certificates = !packages.empty() && package_sources != nullptr;
        if (has_package_certificates) {
            for (auto& package : linker_packages) {
                const auto found = std::find_if(package_sources->begin(), package_sources->end(),
                    [&](const PackageSource& source) { return source.identity == package.identity; });
                has_package_certificates = has_package_certificates && found != package_sources->end() &&
                    package.tables &&
                    found->program && found->program->body_owner_complete() &&
                    found->program->admitted_functions().size() == package.tables->functions_.size() &&
                    found->program->admitted_types().values.size() == package.tables->functions_.size() &&
                    found->program->admitted_types().locals.size() == package.tables->functions_.size() &&
                    package.tables == &found->program->owned_tables() &&
                    package.admitted_functions == &found->program->admitted_function_storage() &&
                    package.admitted_types == &found->program->admitted_types();
            }
        }
        if (!has_package_certificates) {
            for (auto& package : linker_packages) {
                package.admitted_functions = nullptr;
                package.admitted_types = nullptr;
            }
        }
        auto linked = CheckedProgramTablesLinker::link_closure(linker_packages, metadata, error,
            has_package_certificates ? &precomputed_functions : nullptr,
            has_package_certificates ? &precomputed_types : nullptr);
        if (!linked) return {};
        timing.finish("cpp.admission.link-closure");
        if (has_package_certificates) timing.finish("cpp.admission.relocated-certificates");
        if (packages.empty()) {
            error = "linked package publication requires at least one package";
            return {};
        }
        auto mutable_metadata = std::make_shared<CheckedLinkedProgramMetadata>(metadata);
        if (const auto declared_primary = metadata.primary_package()) {
            if (*declared_primary != packages[0].identity) {
                error = "linked package primary owner must be the first publication package";
                return {};
            }
            if (metadata.primary_function_count() != packages[0].tables->functions_.size()) {
                error = "linked package primary function count differs from its package table";
                return {};
            }
        } else if (packages.size() == 1) {
            // A single package has an unambiguous owner; materialize that
            // fact once in the authenticated metadata instead of making each
            // runtime infer it independently.
            mutable_metadata->set_primary_package(packages[0].identity,
                static_cast<std::uint32_t>(packages[0].tables->functions_.size()));
        } else {
            error = "multi-package publication requires an explicit primary owner";
            return {};
        }
        auto metadata_owner = std::move(mutable_metadata);
        auto published = publish_tables_internal(std::move(*linked), error, profile, tier,
            has_package_certificates ? &precomputed_types : nullptr,
            has_package_certificates ? &precomputed_functions : nullptr,
            {}, {}, {}, std::move(metadata_owner), std::move(package_sources),
            has_package_certificates);
        timing.finish("cpp.admission.linked-publication");
        return published;
    }
private:
    static std::optional<CheckedSourceProgram> lower_impl(
        std::span<const Symbol* const> functions, const Symbol& entry, std::string& error,
        std::span<const Symbol* const> globals,
        std::span<const Symbol* const> global_aliases,
        std::span<const HostNominal> nominals, const LoweringProfile* profile = nullptr,
        const vj::semantic::CheckedCompilationGraph* sources = nullptr,
        const CheckedExpressionCfg::FunctionIdentities* external_functions = nullptr,
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {}) {
        ProfileCursor timing(profile);
        error.clear();
        if (functions.empty() || functions.size() > UINT32_MAX) {
            error = "direct source program requires a bounded checked function graph";
            return std::nullopt;
        }
        auto instances = std::make_shared<CheckedExecutionInstances>(sources,
            CheckedExecutionInstances::Profile{
                profile ? profile->event : nullptr,
                profile ? profile->context : nullptr,
                profile ? profile->counter : nullptr});
        const bool package_build_all_functions = std::getenv("VJ_PACKAGE_ALL_FUNCTIONS") != nullptr;
        const auto collect_started = std::chrono::steady_clock::now();
        if (!instances->collect(functions, entry, globals, external_functions,
                                package_build_all_functions)) {
            error = instances->diagnostic();
            return std::nullopt;
        }
        if (profile && profile->event)
            profile->event(profile->context, "cpp.lowering.execution-instances.collect",
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - collect_started).count());
        if (profile && profile->counter)
            profile->counter(profile->context, "cpp.lowering.execution-instance-count",
                static_cast<unsigned long long>(instances->functions.size()));
        CheckedSourceProgram result;
        if (graph_owner)
            result.compilation_graph_ = std::move(graph_owner);
        // The deferred body owner is required for every source publication,
        // including the direct API. It must not depend on a compilation-graph
        // wrapper being present: request-time lowering owns the same immutable
        // checked instances and maps in both entry paths.
        result.lowering_instances_ = instances;
        result.owned_.entry_ = instances->entry;
        CheckedExpressionCfg::FunctionIdentities function_identities;
        function_identities.reserve(instances->functions.size() +
            (external_functions ? external_functions->size() : 0));
        for (std::size_t index = 0; index < instances->functions.size(); ++index)
            function_identities.emplace(instances->functions[index]->definition,
                static_cast<std::uint32_t>(index));
        if (external_functions) {
            const auto base = CheckedExecutionInstances::external_function_base;
            for (const auto& [symbol, index] : *external_functions) {
                if (index > UINT32_MAX - base) {
                    error = "direct source external function identity overflows the local package range";
                    return std::nullopt;
                }
                function_identities.emplace(symbol, base + index);
            }
        }
        std::vector<const Type*> signatures;
        for (const auto& instance : instances->functions) {
            signatures.push_back(instance->signature);
            const auto& declaration = instance->definition->declaration->as.func;
            if (!declaration.checked_formals_published ||
                (declaration.checked_formal_count && !declaration.checked_formals)) {
                error = "direct source function lacks published checked formals";
                return std::nullopt;
            }
            for (size_t i = 0; i < declaration.checked_formal_count; ++i) {
                const auto* type = instance->types->resolve(declaration.checked_formals[i].type);
                if (!type) { error = "direct source formal instance resolution failed"; return std::nullopt; }
                signatures.push_back(type);
            }
        }
        CheckedExpressionCfg::GlobalIdentities global_ids;
        for (const auto* global : globals) {
            if (!global || !global->type || !global->declaration || global->declaration->type != ASTDeclType::DECL_VARIABLE ||
                (global->kind != SYMBOL_VARIABLE && global->kind != SYMBOL_CONSTANT) ||
                global_ids.contains(global) || global_ids.size() >= UINT32_MAX) {
                error = "direct source globals require unique checked declaration identities"; return std::nullopt;
            }
            global_ids.emplace(global, static_cast<uint32_t>(global_ids.size()));
            signatures.push_back(global->type);
        }
        for (const auto* alias : global_aliases) {
            const auto found = std::find_if(globals.begin(), globals.end(), [&](const Symbol* global) {
                return alias && alias->declaration && alias->declaration == global->declaration;
            });
            if (found == globals.end() || !type_equal(alias->type, (*found)->type)) {
                error = "direct source global alias lacks a matching definition identity"; return std::nullopt;
            }
            global_ids.emplace(alias, global_ids.at(*found));
        }
        timing.finish("cpp.lowering.identities");
        struct LambdaInstance {
            const ASTLambdaExpr* body;
            CheckedInstanceTypeView* types;
            CheckedExpressionCfg::LambdaIdentities* identities;
            std::size_t owner = 0;
            bool global = false;
        };
        std::vector<LambdaInstance> lambda_bodies;
        std::vector<CheckedExpressionCfg::LambdaIdentities> function_lambdas(instances->functions.size());
        CheckedExpressionCfg::LambdaIdentities global_lambdas;
        std::unordered_map<uint32_t, const Type*> host_signatures;
        const auto consume_discovery = [&](const CheckedBodyDiscovery& discovery,
                                            CheckedInstanceTypeView& types,
                                            CheckedExpressionCfg::LambdaIdentities& lambdas,
                                            std::size_t owner, bool global) {
            signatures.insert(signatures.end(), discovery.roots.begin(), discovery.roots.end());
            for (const auto& [identity, signature] : discovery.host_signatures) {
                const auto [found, inserted] = host_signatures.emplace(identity, signature);
                if (!inserted && !type_equal(found->second, signature)) {
                    error = "direct source host instances disagree on the checked signature"; return false;
                }
            }
            for (const auto* lambda : discovery.lambda_bodies) {
                if (instances->functions.size() + lambda_bodies.size() >= UINT32_MAX) {
                    error = "direct source lambda instance table exceeds ABI limits"; return false;
                }
                lambdas.emplace(lambda, static_cast<uint32_t>(instances->functions.size() + lambda_bodies.size()));
                lambda_bodies.push_back({lambda, &types, &lambdas, owner, global});
            }
            return true;
        };
        const auto discovery_started = std::chrono::steady_clock::now();
        for (size_t index = 0; index < instances->functions.size(); ++index) {
            auto& instance = *instances->functions[index];
            if (!consume_discovery(instance.body_discovery, *instance.types,
                                   function_lambdas[index], index, false)) return std::nullopt;
            // Generic instance substitution can materialize concrete aggregate
            // types that do not exist in the declaration signature graph. Keep
            // those resolved bodies in the same canonical type graph before
            // CFG lowering publishes runtime roots.
            for (const auto& [source, resolved] : instance.types->resolved_types()) {
                (void)source;
                if (resolved) signatures.push_back(resolved);
            }
        }
        if (!consume_discovery(instances->global_discovery, instances->globals,
                               global_lambdas, 0, true)) return std::nullopt;
        for (const auto& [source, resolved] : instances->globals.resolved_types()) {
            (void)source;
            if (resolved) signatures.push_back(resolved);
        }
        if (profile && profile->event)
            profile->event(profile->context, "cpp.lowering.discovery-publication",
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - discovery_started).count());
        Type initializer_completion{}; initializer_completion.kind = TypeKind::TYPE_VOID;
        Type initializer_signature{}; initializer_signature.kind = TypeKind::TYPE_FUNCTION;
        initializer_signature.as.function.return_type = &initializer_completion;
        if (!globals.empty()) signatures.push_back(&initializer_signature);
        // Lowering creates loop counters and comparison results even when the
        // source declarations/expressions do not mention these builtin types.
        Type generated_integer{}; generated_integer.kind = TypeKind::TYPE_INT;
        Type generated_boolean{}; generated_boolean.kind = TypeKind::TYPE_BOOL;
        signatures.push_back(&generated_integer);
        signatures.push_back(&generated_boolean);
        timing.finish("cpp.lowering.body-type-discovery");
        std::unordered_map<const Type*, uint32_t> type_ids;
        std::vector<SourceNominalOrigin> origins;
        auto types = CheckedTypeGraph::capture_source(signatures, error, &type_ids,
            sources ? &origins : nullptr);
        if (!types) return std::nullopt;
        for (const auto& [source, node] : type_ids) {
            const auto address = reinterpret_cast<std::uintptr_t>(source);
            if (!source || address < alignof(Type) || address % alignof(Type) != 0) {
                error = "direct source type graph returned an invalid semantic type pointer";
                return std::nullopt;
            }
            if (node >= types->nodes().size()) {
                error = "direct source type graph returned an invalid node identity";
                return std::nullopt;
            }
        }
        if (sources && !authenticate_source_nominals(*sources, *types, origins, error))
            return std::nullopt;
        result.owned_.checked_types_ = std::move(*types);
        timing.finish("cpp.lowering.type-capture");
        for (const auto& [identity, signature] : host_signatures) {
            const auto node = type_ids.find(signature);
            if (node == type_ids.end()) {
                error = "direct source host signature is absent from the owned type graph";
                return std::nullopt;
            }
            result.owned_.host_signatures_.emplace(identity, node->second);
        }
        CheckedExpressionCfg::HostTypes host_types;
        for (const auto& nominal : nominals) {
            const auto found = type_ids.find(nominal.type);
            if (found == type_ids.end()) continue; // Unused host types add no graph work.
            const auto key = static_cast<uint32_t>(nominal.identity);
            const auto existing = result.owned_.host_nominals_.find(key);
            if (existing != result.owned_.host_nominals_.end() &&
                !result.owned_.checked_types_.equivalent(existing->second, found->second)) {
                error = "direct source host nominal identity has conflicting checked definitions"; return std::nullopt;
            }
            result.owned_.host_nominals_.emplace(key, found->second);
            host_types.emplace(key, nominal.type);
        }
        timing.finish("cpp.lowering.host-type-binding");
        auto layouts = CheckedAggregateLayoutPlan::capture(result.owned_.checked_types_, error);
        if (!layouts) return std::nullopt;
        result.layout_plan_ = std::move(*layouts);
        timing.finish("cpp.lowering.aggregate-plan");
        CheckedExpressionCfg::TypeIdentities type_identities;
        for (const auto& [source, node] : type_ids) {
            const auto address = reinterpret_cast<std::uintptr_t>(source);
            if (!source || address < alignof(Type) || address % alignof(Type) != 0) {
                error = "direct source type identity table contains an invalid semantic type pointer";
                return std::nullopt;
            }
            const auto identity = result.owned_.checked_types_.identity(node);
            if (!identity) { error = "direct source checked type identity is absent"; return std::nullopt; }
            type_identities.emplace(source, *identity);
        }
        CheckedExpressionCfg::RecordLayouts record_layouts;
        for (const auto& [source, node] : type_ids) {
            const auto& checked = result.owned_.checked_types_.nodes()[node];
            const auto layout_node = checked.kind == IR_TYPE_NULLABLE && checked.children.size() == 1 ? checked.children[0] : node;
            if (const auto layout = result.layout_plan_.layout(layout_node))
                record_layouts.emplace(source, *layout);
        }
        auto payloads = checked_variant_payloads(type_ids, result.owned_.checked_types_,
            [&](uint32_t node) { return result.layout_plan_.layout(node); }, error);
        if (!payloads) return std::nullopt;
        const auto& variant_payloads = *payloads;
        const auto publish_signature = [&](const Type* signature, std::string name, bool asynchronous = false) {
            if (!signature || signature->kind != TypeKind::TYPE_FUNCTION) return false;
            const auto sig = type_ids.find(signature);
            const auto* result_type = signature->as.function.return_type;
            if (asynchronous) {
                if (!result_type || result_type->kind != TypeKind::TYPE_TASK) return false;
                result_type = result_type->as.task.result_type;
            }
            const auto completion = type_ids.find(result_type);
            if (sig == type_ids.end() || completion == type_ids.end()) return false;
            const auto sig_identity = result.owned_.checked_types_.identity(sig->second);
            const auto completion_identity = result.owned_.checked_types_.identity(completion->second);
            if (!sig_identity || !completion_identity) return false;
            result.owned_.function_signatures_.push_back(*sig_identity);
            result.owned_.function_results_.push_back(*completion_identity);
            result.owned_.function_names_.push_back(std::move(name));
            return true;
        };
        const auto qualify_function_name = [&](const Symbol* symbol) {
            std::string name = symbol && symbol->name ? symbol->name : "<unnamed>";
            if (name.find("::") != std::string::npos || !sources || !symbol || !symbol->declaration)
                return name;
            const auto* owner_analyzer = sources->declaration_owner(symbol->declaration);
            if (!owner_analyzer) return name;
            for (const auto& node : sources->nodes()) {
                if (node.analyzer != owner_analyzer || !node.definition_owner ||
                    !node.definition_owner->name || !node.definition_owner->name[0]) continue;
                return std::string(node.definition_owner->name) + "::" +
                    (symbol->link_name && symbol->link_name[0] ? symbol->link_name : name);
            }
            return name;
        };
        timing.finish("cpp.lowering.runtime-type-maps");
        // Build the complete immutable lowering owner before lowering any
        // executable body.  The old path kept these maps in lower_impl's
        // stack frame and only copied them into a deferred context after all
        // bodies had already been lowered.  That made a request-time lowerer
        // impossible without borrowing dangling compiler state.  The owner
        // now pins the admission graph, identity maps, type/layout maps and
        // lambda identities for the entire source generation.
        auto lowering_context = std::make_shared<LoweringContext>();
        lowering_context->instances = instances;
        lowering_context->function_identities = std::move(function_identities);
        lowering_context->global_identities = std::move(global_ids);
        lowering_context->host_types = std::move(host_types);
        lowering_context->type_identities = std::move(type_identities);
        lowering_context->record_layouts = std::move(record_layouts);
        lowering_context->variant_payloads = std::move(variant_payloads);
        lowering_context->function_lambdas = std::move(function_lambdas);
        lowering_context->global_lambdas = std::move(global_lambdas);
        lowering_context->lambdas.reserve(lambda_bodies.size());
        for (const auto& lambda : lambda_bodies) {
            const auto found = lambda.identities->find(lambda.body);
            if (found == lambda.identities->end()) {
                error = "deferred lambda identity disappeared before publication";
                return std::nullopt;
            }
            lowering_context->lambdas.push_back({lambda.body, lambda.types,
                found->second, lambda.owner, lambda.global});
            const auto identity = found->second;
            const auto descriptor_index = lowering_context->lambdas.size() - 1;
            const auto [_, inserted] = lowering_context->lambda_index_by_identity.emplace(
                identity, descriptor_index);
            if (!inserted) {
                error = "deferred lambda identities are not unique";
                return std::nullopt;
            }
        }
        result.lowering_context_ = lowering_context;
        if (profile && profile->event)
            profile->event(profile->context, "cpp.lowering.owner-publication", 0.0);
        const auto& owner_global_identities = lowering_context->global_identities;
        result.owned_.functions_.reserve(instances->functions.size() + lambda_bodies.size());
        // Publish only an authenticated lazy declaration for source-owned
        // functions. Semantic checking and instance collection already proved
        // the complete transitive graph; executable CFG is materialized by the
        // source-owned deferred provider when a function first crosses an
        // execution boundary. This is the same separation used by mature
        // runtimes between module admission and function compilation.
        for (std::size_t index = 0; index < instances->functions.size(); ++index) {
            auto& instance = *instances->functions[index];
            const auto* symbol = instance.definition;
            const auto& declaration = symbol->declaration->as.func;
            auto& lazy = result.owned_.functions_.emplace_back();
            lazy.descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
            lazy.descriptor.asynchronous = declaration.is_async ? 1U : 0U;
            const auto parameter_count = declaration.checked_formal_count;
            if (parameter_count > UINT32_MAX) {
                error = "direct source lazy function parameter table exceeds ABI limits";
                return std::nullopt;
            }
            lazy.descriptor.value_count = static_cast<std::uint32_t>(parameter_count);
            lazy.descriptor.local_count = static_cast<std::uint32_t>(parameter_count);
            lazy.parameters.reserve(parameter_count);
            lazy.value_type_roots.resize(parameter_count);
            lazy.local_type_roots.resize(parameter_count);
            for (std::size_t parameter = 0; parameter < parameter_count; ++parameter) {
                const auto* source_type = instance.types->resolve(
                    instance.signature->as.function.param_types[parameter]);
                const auto scalar = source_type
                    ? CheckedExpressionCfg::storage_type(source_type, &lowering_context->record_layouts)
                    : std::nullopt;
                const auto identity = source_type
                    ? lowering_context->type_identities.find(source_type)
                    : lowering_context->type_identities.end();
                if (!scalar || *scalar == VJ_CPP_SCALAR_VOID ||
                    identity == lowering_context->type_identities.end()) {
                    error = "direct source lazy function parameter lacks an admitted storage identity";
                    return std::nullopt;
                }
                lazy.parameters.push_back({static_cast<std::uint32_t>(parameter), *scalar,
                    static_cast<std::uint32_t>(parameter)});
                lazy.value_type_roots[parameter] = identity->second;
                lazy.local_type_roots[parameter] = identity->second;
            }
            const auto* completion = instance.signature->as.function.return_type;
            if (declaration.is_async && completion && completion->kind == TypeKind::TYPE_TASK)
                completion = completion->as.task.result_type;
            const auto result_scalar = completion
                ? CheckedExpressionCfg::storage_type(
                    instance.types->resolve(completion), &lowering_context->record_layouts)
                : std::nullopt;
            if (!result_scalar) {
                error = "direct source lazy function lacks an admitted result storage identity";
                return std::nullopt;
            }
            lazy.descriptor.result_type = *result_scalar;
            std::string published_name = qualify_function_name(symbol);
            if (!publish_signature(instance.signature, std::move(published_name), declaration.is_async)) {
                error = "direct source function lacks an owned instance signature identity";
                return std::nullopt;
            }
        }
        timing.finish("cpp.lowering.function-declarations");
        // Lambdas use the same lazy executable-body contract as named
        // functions. Their capture layout is established when the enclosing
        // body materializes; publishing a partial lambda CFG here would force
        // the caller's body and closure sites back into the startup path.
        for (const auto& lambda : lambda_bodies) {
            if (!lambda.body || !lambda.types || !lambda.body->checked_formals_published ||
                (lambda.body->checked_formal_count && !lambda.body->checked_formals)) {
                error = "direct source lambda lacks published checked formals";
                return std::nullopt;
            }
            const auto* signature = lambda.types->resolve(lambda.body->inferred_type);
            if (!signature || signature->kind != TypeKind::TYPE_FUNCTION) {
                error = "direct source lambda lacks an admitted function signature";
                return std::nullopt;
            }
            auto& lazy = result.owned_.functions_.emplace_back();
            lazy.descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
            lazy.descriptor.asynchronous = 0;
            const auto parameter_count = lambda.body->checked_formal_count;
            if (parameter_count > UINT32_MAX) {
                error = "direct source lazy lambda parameter table exceeds ABI limits";
                return std::nullopt;
            }
            lazy.descriptor.value_count = static_cast<std::uint32_t>(parameter_count);
            lazy.descriptor.local_count = static_cast<std::uint32_t>(parameter_count);
            lazy.parameters.reserve(parameter_count);
            lazy.value_type_roots.resize(parameter_count);
            lazy.local_type_roots.resize(parameter_count);
            for (std::size_t parameter = 0; parameter < parameter_count; ++parameter) {
                const auto* source_type = lambda.types->resolve(
                    lambda.body->checked_formals[parameter].type);
                const auto scalar = source_type
                    ? CheckedExpressionCfg::storage_type(source_type, &lowering_context->record_layouts)
                    : std::nullopt;
                const auto identity = source_type
                    ? lowering_context->type_identities.find(source_type)
                    : lowering_context->type_identities.end();
                if (!scalar || *scalar == VJ_CPP_SCALAR_VOID ||
                    identity == lowering_context->type_identities.end()) {
                    error = "direct source lazy lambda parameter lacks an admitted storage identity";
                    return std::nullopt;
                }
                lazy.parameters.push_back({static_cast<std::uint32_t>(parameter), *scalar,
                    static_cast<std::uint32_t>(parameter)});
                lazy.value_type_roots[parameter] = identity->second;
                lazy.local_type_roots[parameter] = identity->second;
            }
            const auto* completion = signature->as.function.return_type;
            const auto result_scalar = completion
                ? CheckedExpressionCfg::storage_type(lambda.types->resolve(completion),
                    &lowering_context->record_layouts)
                : std::nullopt;
            if (!result_scalar) {
                error = "direct source lazy lambda lacks an admitted result storage identity";
                return std::nullopt;
            }
            lazy.descriptor.result_type = *result_scalar;
            if (!publish_signature(signature, "<lambda>")) {
                error = "direct source lambda lacks an owned instance signature identity";
                return std::nullopt;
            }
        }
        timing.finish("cpp.lowering.lambda-bodies");
        if (profile && profile->counter)
            profile->counter(profile->context, "cpp.lowering.lambda-instance-count",
                static_cast<unsigned long long>(lambda_bodies.size()));
        for (const auto* global : globals) {
            const auto* global_analyzer = sources ? sources->declaration_owner(global->declaration) : nullptr;
            const CheckedBodySummary* global_summary = nullptr;
            if (global_analyzer) {
                const auto found = global_analyzer->checked_global_summaries.find(global->declaration);
                if (found != global_analyzer->checked_global_summaries.end())
                    global_summary = &found->second;
            }
            if (!global_summary) {
                error = "direct source global lacks its semantic initializer summary";
                return std::nullopt;
            }
            auto initializer = CheckedExpressionCfg::lower_global_initializer(*global, *global_summary, error, owner_global_identities,
                &lowering_context->function_identities, &result.owned_.literals_,
                &lowering_context->record_layouts, &lowering_context->global_lambdas,
                &result.owned_.captures_, &lowering_context->host_types,
                &lowering_context->type_identities, &lowering_context->variant_payloads,
                &result.owned_.capture_types_, &instances->globals);
            if (!initializer || result.owned_.functions_.size() >= UINT32_MAX) return std::nullopt;
            const auto type = CheckedExpressionCfg::storage_type(global->type, &lowering_context->record_layouts);
            if (!type) { error = "direct source global storage type is unsupported"; return std::nullopt; }
            const auto global_node = type_ids.find(global->type);
            const auto global_type = global_node == type_ids.end() ? std::nullopt :
                result.owned_.checked_types_.identity(global_node->second);
            if (!global_type) {
                error = "direct source global lacks an owned canonical type identity"; return std::nullopt;
            }
            result.owned_.globals_.push_back({*type, 0, {}});
            result.owned_.global_types_.push_back(*global_type);
            result.owned_.initializers_.push_back(static_cast<uint32_t>(result.owned_.functions_.size()));
            if (!publish_signature(&initializer_signature,
                    std::string("<initialize:") + (global->name ? global->name : "<unnamed>") + ">")) {
                error = "direct source initializer lacks an owned signature identity"; return std::nullopt;
            }
            result.owned_.functions_.push_back(std::move(*initializer));
        }
        timing.finish("cpp.lowering.initializer-bodies");
        if (!validate_program_metadata(result.owned_, error) ||
            !validate_host_nominal_shapes(result.owned_.checked_types_, result.owned_.host_nominals_, error)) return std::nullopt;
        timing.finish("cpp.lowering.program-publication");
        return result;
    }
private:
    mutable CheckedProgramTables owned_;
    std::shared_ptr<std::mutex> materialized_body_mutex_ = std::make_shared<std::mutex>();
    mutable std::vector<std::shared_ptr<const CheckedFunctionTables>> materialized_body_snapshots_;
    mutable CheckedAggregateLayoutPlan layout_plan_;
    mutable CheckedTypeTransferResult admitted_types_;
    std::shared_ptr<std::mutex> admitted_types_mutex_ = std::make_shared<std::mutex>();
    mutable std::vector<Function> admitted_functions_;
    mutable std::shared_ptr<const std::vector<ValueLayout>> precomputed_value_layouts_;
    std::shared_ptr<const FrameBaseline> precomputed_frame_baseline_;
    mutable std::shared_ptr<const ExecutionImage> precomputed_execution_image_;
    std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata_;
    std::vector<PackageSource> package_sources_;
    mutable std::shared_ptr<const void> source_generation_;
    mutable std::shared_ptr<const vj::semantic::CheckedCompilationGraph> compilation_graph_;
    std::shared_ptr<CheckedExecutionInstances> lowering_instances_;
    std::shared_ptr<const LoweringContext> lowering_context_;
    std::shared_ptr<CheckedExecutableBodyJobRegistry> executable_body_jobs_;
    std::shared_ptr<std::mutex> deferred_body_jobs_mutex_ = std::make_shared<std::mutex>();
    mutable std::unordered_map<std::uint32_t,
        std::shared_future<CheckedExecutableBodyJobRegistry::Result>> deferred_body_jobs_;
    bool execution_admitted_ = false;
    bool product_entry_admitted_ = false;
    mutable std::shared_ptr<std::atomic<std::uint8_t>> body_owner_state_ =
        std::make_shared<std::atomic<std::uint8_t>>(0);
};
} // namespace vj::engine::cpp
#endif
