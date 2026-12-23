#include <type_traits>
#ifndef VJ_CHECKED_SOURCE_PROGRAM_HPP
#define VJ_CHECKED_SOURCE_PROGRAM_HPP
#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_storage_unit_identity.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/component_candidate_allocator.hpp"
#include "vj/checked_module_initialization_binding.hpp"
#include "vj/checked_source_function_origin.hpp"
#include "vj/checked_body_discovery.hpp"
#include "vj/checked_execution_instances.hpp"
#include "vj/checked_variant_payloads.hpp"
#include <memory>
#include <array>
#include <chrono>
#include <algorithm>
#include <future>
#include <functional>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <atomic>
#include <span>
#include <map>
#include <memory_resource>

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

namespace vj { class PackageTypedProduct; }

namespace vj::engine::cpp {

using CheckedFunctionRelocationCatalog = std::vector<CheckedFunctionRelocation,
    ComponentCandidateAllocator<CheckedFunctionRelocation>>;

class CheckedStorageUnit;

class CheckedSourceProgram final {
public:
    [[nodiscard]] const std::optional<CheckedStorageUnitId>& construction_identity() const noexcept {
        return construction_identity_;
    }
    [[nodiscard]] const std::optional<CheckedModuleOwner>& module_owner() const noexcept { return module_owner_; }
    [[nodiscard]] const std::shared_ptr<const CheckedModuleInitializationBinding>& module_initialization() const noexcept {
        if (linked_metadata_) return linked_metadata_->module_initialization();
        static const std::shared_ptr<const CheckedModuleInitializationBinding> empty;
        return empty;
    }
    [[nodiscard]] std::span<const Symbol* const> source_global_origins() const noexcept {
        return source_global_origins_;
    }
    template<class Allocator>
    [[nodiscard]] bool bind_semantic_global_identities(
        std::vector<CheckedGlobalBinding, Allocator> bindings, std::string& error) {
        if (execution_admitted_ || !owned_.global_bindings_.empty() ||
            bindings.size() != owned_.globals_.size() || bindings.size() != source_global_origins_.size()) {
            error = "source global publication requires exact unpublished declaration rows"; return false;
        }
        std::unordered_set<CheckedGlobalId, CheckedGlobalIdHash> seen;
        for (const auto& binding : bindings)
            if (binding.role > CheckedGlobalRole::Import || !seen.insert(binding.id).second) {
                error = "source global publication repeats a declaration or has an invalid role"; return false;
            }
        if constexpr (std::is_same_v<Allocator, ComponentCandidateAllocator<CheckedGlobalBinding>>)
            owned_.global_bindings_ = std::move(bindings);
        else
            owned_.global_bindings_.assign(bindings.begin(), bindings.end());
        return true;
    }
    using SourceFunctionOrigin = CheckedSourceFunctionOrigin;
    using AdmittedFunctionRows = FunctionRows;
    struct SourceFunctionCatalog final {
        std::vector<SourceFunctionOrigin> origins;
        std::vector<CheckedFunctionId> identities;
        std::vector<CheckedFunctionExport> exports;
    };
    [[nodiscard]] std::span<const SourceFunctionOrigin> source_function_origins() const noexcept {
        return source_function_catalog_ ? std::span<const SourceFunctionOrigin>(source_function_catalog_->origins)
                                        : std::span<const SourceFunctionOrigin>(source_function_origins_);
    }
    [[nodiscard]] std::span<const CheckedFunctionId> semantic_function_identities() const noexcept {
        return source_function_catalog_ ? std::span<const CheckedFunctionId>(source_function_catalog_->identities)
                                        : std::span<const CheckedFunctionId>{};
    }
    [[nodiscard]] std::span<const CheckedFunctionExport> semantic_function_exports() const noexcept {
        return source_function_catalog_ ? std::span<const CheckedFunctionExport>(source_function_catalog_->exports)
                                        : std::span<const CheckedFunctionExport>{};
    }
    // Construction-only binding. Logical package symbols are separate from
    // the physical table index; publication cannot reassign a source owner.
    [[nodiscard]] bool bind_semantic_function_identities(
        std::vector<CheckedFunctionId> identities, std::string& error,
        std::vector<CheckedFunctionExport> exports = {},
        std::vector<std::string> source_paths = {}) {
        if (source_function_catalog_ || identities.size() != owned_.functions_.size() ||
            source_function_origins_.size() != identities.size() || identities.empty() ||
            (!source_paths.empty() && source_paths.size() != identities.size())) {
            error = "semantic function binding requires a complete unbound source generation"; return false;
        }
        std::unordered_set<CheckedFunctionId, CheckedFunctionIdHash> unique;
        unique.reserve(identities.size());
        for (const auto& identity : identities)
            if (!unique.insert(identity).second) {
                error = "semantic function binding contains a duplicate package symbol"; return false;
            }
        auto catalog = std::make_shared<SourceFunctionCatalog>();
        catalog->identities = std::move(identities);
        catalog->exports = std::move(exports);
        catalog->origins = std::move(source_function_origins_);
        owned_.function_source_paths_.reserve(source_paths.size());
        for (const auto& path : source_paths)
            CheckedProgramTables::append_candidate_string(owned_.function_source_paths_, path);
        source_function_catalog_ = std::move(catalog);
        return true;
    }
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
        using NativeInstruction = ComponentNativeInstructionImageRecord;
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
        // These keys enter type_identities just like source-arena Type keys.
        // Keep them at stable addresses until the last deferred lowerer exits.
        struct GeneratedTypes final {
            Type initializer_completion{};
            Type initializer_signature{};
            Type integer{};
            Type boolean{};
            Type dynamic_any{};
            Type dynamic_array{};
            Type dynamic_null{};
            Type dynamic_float{};
            Type dynamic_string{};
            GeneratedTypes() {
                initializer_completion.kind = TypeKind::TYPE_VOID;
                initializer_signature.kind = TypeKind::TYPE_FUNCTION;
                initializer_signature.as.function.return_type = &initializer_completion;
                integer.kind = TypeKind::TYPE_INT;
                boolean.kind = TypeKind::TYPE_BOOL;
                dynamic_any.kind = TypeKind::TYPE_ANY;
                dynamic_array.kind = TypeKind::TYPE_ARRAY;
                dynamic_array.as.array.element_type = &dynamic_any;
                dynamic_array.as.array.size = -1;
                dynamic_null.kind = TypeKind::TYPE_NULL;
                dynamic_float.kind = TypeKind::TYPE_FLOAT;
                dynamic_string.kind = TypeKind::TYPE_STRING;
            }
            GeneratedTypes(const GeneratedTypes&) = delete;
            GeneratedTypes& operator=(const GeneratedTypes&) = delete;
            GeneratedTypes(GeneratedTypes&&) = delete;
            GeneratedTypes& operator=(GeneratedTypes&&) = delete;
        } generated_types;
        std::vector<std::unique_ptr<Type>> generated_variadic_arrays;
        struct LambdaDescriptor final {
            CheckedLambdaIdentity body;
            CheckedInstanceTypeView* types = nullptr;
            std::uint32_t identity = UINT32_MAX;
            std::size_t owner = 0;
            bool global = false;
            std::shared_ptr<const CheckedTypedBody> body_owner;
            std::uint32_t structure_index = UINT32_MAX;
            std::size_t source_offset = SIZE_MAX;
            [[nodiscard]] const CheckedExpressionStructure* checked_entry() const noexcept {
                if (!body_owner || body.owner != body_owner.get() ||
                    body.expression >= body_owner->expression_structure_indices.size() ||
                    structure_index >= body_owner->expression_structures.size() ||
                    body_owner->expression_structure_indices[body.expression] != structure_index) return nullptr;
                const auto& entry = body_owner->expression_structures[structure_index];
                return entry.kind == ASTExprType::EXPR_LAMBDA ? &entry : nullptr;
            }
        };
        std::shared_ptr<CheckedExecutionInstances> instances;
        std::vector<std::uint32_t> named_instances;
        std::vector<std::shared_ptr<CheckedInstanceTypeView>> placed_views;
        std::vector<std::shared_ptr<CheckedInstanceTypeView>> placed_views_by_instance;
        std::vector<std::shared_ptr<CheckedInstanceTypeView>> initializer_views;
        CheckedExpressionCfg::FunctionIdentities function_identities;
        CheckedExpressionCfg::FunctionInstances function_instances;
        CheckedExpressionCfg::InstanceSignatures instance_signatures;
        CheckedExpressionCfg::ExternalCompletionDeclarations external_completion_declarations;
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
        CheckedExecutableBodyResources::CandidateCaptures captures;
        CheckedExecutableBodyResources::CandidateCaptureTypeRoots capture_types;
        explicit DeferredBody(const std::shared_ptr<ComponentCandidateMemory>& memory = {})
            : body(memory), literals(memory),
              captures(ComponentCandidateAllocator<VjCppScalarCfgCapture>{memory}),
              capture_types(ComponentCandidateAllocator<std::uint32_t>{memory}) {}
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
    using StorageUnitCatalog = std::vector<std::shared_ptr<const CheckedStorageUnit>,
        ComponentCandidateAllocator<std::shared_ptr<const CheckedStorageUnit>>>;
    struct StorageTypePathRelocation final {
        CheckedStorageUnitId unit;
        CheckedModuleOwner target_owner;
        std::string source_path;
        std::string installed_path;
        friend bool operator==(const StorageTypePathRelocation&, const StorageTypePathRelocation&) = default;
    };
    using StorageTypePathRelocations = std::vector<StorageTypePathRelocation>;
    // Canonical construction units survive optimized executable publication.
    // The catalog is assigned privately before its generation is exposed.
    [[nodiscard]] const std::shared_ptr<const StorageUnitCatalog>& storage_unit_catalog() const noexcept {
        return storage_unit_catalog_;
    }
    [[nodiscard]] const std::shared_ptr<const StorageTypePathRelocations>&
    storage_type_path_relocations() const noexcept {
        return storage_type_path_relocations_;
    }
    struct SourceUnitBase final {
        std::vector<std::uint8_t> deferred;
        std::size_t literals = 0;
        std::size_t captures = 0;
    };
    [[nodiscard]] const std::shared_ptr<const SourceUnitBase>& source_unit_base() const noexcept {
        return source_unit_base_;
    }
    struct HostNominal { VJCompilerHostType identity; const Type* type; };
    struct StorageSource final {
        // Placement generation, distinct from any semantic package generation.
        std::array<std::uint8_t,32> generation_digest{};
        std::shared_ptr<const CheckedSourceProgram> program;
        std::shared_ptr<const CheckedLinkedProgramMetadata> layout;
    };
    using StorageSources = std::vector<StorageSource, ComponentCandidateAllocator<StorageSource>>;
    using StorageRelocationBases = std::vector<
        CheckedProgramTablesLinker::FunctionRelocationBases,
        ComponentCandidateAllocator<CheckedProgramTablesLinker::FunctionRelocationBases>>;
    using StorageTypeRemaps = CheckedTypeGraphRemaps;
    [[nodiscard]] const std::shared_ptr<const StorageTypeRemaps>& storage_type_remaps() const noexcept {
        return storage_type_remaps_;
    }
    struct StorageLocation final {
        const StorageSource* source;
        std::size_t index;
        std::uint32_t local;
        CheckedProgramTablesLinker::FunctionRelocationBases bases;
    };
    [[nodiscard]] std::optional<StorageLocation> locate_storage_function(std::uint32_t physical) const noexcept {
        const auto end = std::upper_bound(storage_bases_.begin(),storage_bases_.end(),physical,
            [](auto slot,const auto& bases) { return slot < bases.function; });
        if (end == storage_bases_.begin()) return {};
        const auto index = static_cast<std::size_t>(end-storage_bases_.begin()-1);
        const auto& bases = storage_bases_[index]; const auto& source = storage_sources_[index];
        const auto local = physical-bases.function;
        if (local >= source.layout->body_order().size()) return {};
        return StorageLocation{&source,index,local,bases};
    }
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
    CheckedSourceProgram();
    explicit CheckedSourceProgram(std::shared_ptr<ComponentCandidateMemory> memory);
    CheckedSourceProgram(CheckedSourceProgram&&) noexcept = default;
    CheckedSourceProgram& operator=(CheckedSourceProgram&&) noexcept = default;
    CheckedSourceProgram(const CheckedSourceProgram&) = delete;
    CheckedSourceProgram& operator=(const CheckedSourceProgram&) = delete;
    [[nodiscard]] const CheckedProgramTables& owned_tables() const noexcept { return owned_; }
    [[nodiscard]] const std::shared_ptr<const CheckedLinkedProgramMetadata>& linked_metadata() const noexcept {
        return linked_metadata_;
    }
    [[nodiscard]] std::span<const StorageSource> storage_sources() const noexcept {
        return storage_sources_;
    }
    [[nodiscard]] bool storage_provenance_uses_candidate_memory(
        const ComponentCandidateMemory* memory) const noexcept {
        return !storage_sources_.empty() && !storage_bases_.empty() &&
            storage_sources_.get_allocator().memory().get() == memory &&
            storage_bases_.get_allocator().memory().get() == memory &&
            std::all_of(storage_bases_.begin(), storage_bases_.end(), [memory](const auto& bases) {
                return bases.global_map && bases.global_map->get_allocator().memory().get() == memory;
            });
    }
    // Pins the complete source generation that produced these immutable
    // executable tables. The token is intentionally opaque to the runtime:
    // deferred lowering may retain it, but only an owner-specific provider may
    // interpret the underlying analyzer/session state.
    void attach_source_generation(std::shared_ptr<const void> generation) const noexcept {
        source_generation_ = std::move(generation);
    }
    // Exact imported closure retained by compiler binding. Numeric tokens are
    // private lowering indices and never select a runtime package by shape.
    void attach_external_closure(std::shared_ptr<const CheckedLinkedProgram> closure) {
        external_closure_ = std::move(closure);
    }
    [[nodiscard]] std::optional<CheckedFunctionId> external_function_identity(std::uint32_t token) const noexcept {
        if (token < CheckedExecutionInstances::external_function_base) return {};
        if (construction_references_) {
            const auto index = token - CheckedExecutionInstances::external_function_base;
            return index < construction_references_->size()
                ? std::optional{(*construction_references_)[index]} : std::nullopt;
        }
        if (!external_closure_) return {};
        return external_closure_->function_identity(token - CheckedExecutionInstances::external_function_base);
    }
    [[nodiscard]] const std::shared_ptr<const void>& source_generation() const noexcept {
        return source_generation_;
    }
    // Deferred bodies replace a placeholder in the source table during the
    // publication transaction. Runtime readers must never alias that mutable
    // slot: a concurrent reader would observe a partially replaced vector and
    // derive inconsistent frame or capture identities. Keep an immutable
    // shared snapshot for the component owner instead.
    class BodyOrigin final {
        friend class CheckedComponentProgram;
        std::shared_ptr<const CheckedFunctionTables> body_;
        CheckedExecutableBodyResources resources_;
        BodyOrigin(std::shared_ptr<const CheckedFunctionTables> body,CheckedExecutableBodyResources resources)
            :body_(std::move(body)),resources_(std::move(resources)){}
    public:
        [[nodiscard]] const std::shared_ptr<const CheckedFunctionTables>& body() const noexcept{return body_;}
        [[nodiscard]] const CheckedExecutableBodyResources& resources() const noexcept{return resources_;}
        [[nodiscard]] bool matches(const CheckedExecutableBodyJobRegistry::Result& result) const noexcept {
            return body_ && result.succeeded() && body_.get()==result.body.get() &&
                resources_.literals.get()==result.resources.literals.get() &&
                resources_.captures.get()==result.resources.captures.get() &&
                resources_.capture_types.get()==result.resources.capture_types.get() &&
                resources_.candidate_capture_types.get()==result.resources.candidate_capture_types.get();
        }
    };
    struct MaterializedBody final {
        std::shared_ptr<const CheckedFunctionTables> body;
        std::shared_ptr<const CheckedFunctionRelocationCatalog> references;
        std::shared_ptr<const BodyOrigin> origin;
    };
    using MaterializedBodyRows = std::vector<MaterializedBody,
        ComponentCandidateAllocator<MaterializedBody>>;
    // A freeze reads a consistent catalog and type-fact generation. Lock order
    // matches publication; no lowering or runtime callbacks run in this scope.
    class PublicationView final {
        const CheckedSourceProgram& source_;
        std::unique_lock<std::mutex> bodies_;
        std::unique_lock<std::mutex> facts_;
    public:
        explicit PublicationView(const CheckedSourceProgram& source)
            : source_(source), bodies_(*source.materialized_body_mutex_), facts_(*source.admitted_types_mutex_) {}
        [[nodiscard]] MaterializedBody materialized(std::uint32_t function) const noexcept {
            return function < source_.materialized_body_snapshots_.size()
                ? source_.materialized_body_snapshots_[function] : MaterializedBody{};
        }
        // The publication lock selects one independent eager payload across
        // concurrent freezes and retries interrupted during registry install.
        [[nodiscard]] std::shared_ptr<const CheckedFunctionTables> eager_body(std::uint32_t function) const {
            if (function>=source_.owned_.functions_.size() ||
                source_.owned_.functions_[function].descriptor.entry_block==VJ_CPP_LAZY_FUNCTION_ENTRY) return {};
            if (auto published=materialized(function).body) return published;
            std::shared_ptr<const CheckedFunctionTables> body;
            if (source_.candidate_memory_owner_) {
                auto owned = source_.owned_.functions_[function].clone_into(source_.candidate_memory_owner_);
                body = component_candidate_make_shared<CheckedFunctionTables>(
                    source_.candidate_memory_owner_, std::move(owned));
            } else {
                body = std::make_shared<const CheckedFunctionTables>(source_.owned_.functions_[function]);
            }
            if (source_.materialized_body_snapshots_.size()<=function)
                source_.materialized_body_snapshots_.resize(function+1);
            source_.materialized_body_snapshots_[function].body=body;
            return body;
        }
    };
    [[nodiscard]] PublicationView publication_view() const { return PublicationView(*this); }
private:
    // All borrowers of several mutable source generations use one total order.
    // Deduplicate aliases before locking so the same mutex is never reacquired.
    class PublicationSet final {
        std::pmr::vector<PublicationView> views_;
    public:
        template<class Allocator>
        explicit PublicationSet(std::vector<const CheckedSourceProgram*, Allocator> owners,
            std::pmr::memory_resource* memory = std::pmr::get_default_resource())
            : views_(memory) {
            std::sort(owners.begin(), owners.end(), std::less<const CheckedSourceProgram*>{});
            owners.erase(std::unique(owners.begin(), owners.end()), owners.end());
            views_.reserve(owners.size());
            for (const auto* owner : owners) views_.emplace_back(*owner);
        }
        void release() noexcept { views_.clear(); }
    };
public:
    [[nodiscard]] MaterializedBody published_materialization(std::uint32_t function) const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return function < materialized_body_snapshots_.size()
            ? materialized_body_snapshots_[function] : MaterializedBody{};
    }
    [[nodiscard]] std::shared_ptr<const CheckedFunctionTables>
    published_materialized_body(std::uint32_t function) const noexcept {
        return published_materialization(function).body;
    }
    [[nodiscard]] bool function_is_lazy(std::uint32_t function) const noexcept {
        std::lock_guard guard(*materialized_body_mutex_);
        return function < owned_.functions_.size() &&
            owned_.functions_[function].descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
    }
    [[nodiscard]] bool deferred_body_may_create_closure(std::uint32_t function) const noexcept {
        if (!lowering_context_) {
            const auto location = locate_storage_function(function);
            return location && location->source->program->deferred_body_may_create_closure(location->local);
        }
        const auto& context = *lowering_context_;
        if (function < context.named_instances.size())
            return !context.function_lambdas[context.named_instances[function]].empty();
        const auto index = function - context.named_instances.size();
        if (index >= context.lambdas.size()) return false;
        const auto& lambda = context.lambdas[index];
        // The lexical owner includes this lambda and every nested lambda.
        // A singleton owner cannot produce another closure from this body.
        const auto& identities = lambda.global ? context.global_lambdas : context.function_lambdas[lambda.owner];
        return identities.size() > 1;
    }
    [[nodiscard]] std::shared_ptr<const CheckedExecutableBodyResources::CandidateCaptures>
    capture_table_snapshot(const std::shared_ptr<ComponentCandidateMemory>& memory = {}) const {
        std::lock_guard guard(*materialized_body_mutex_);
        auto captures = component_candidate_make_shared<CheckedExecutableBodyResources::CandidateCaptures>(
            memory, ComponentCandidateAllocator<VjCppScalarCfgCapture>{memory});
        captures->assign(owned_.captures_.begin(), owned_.captures_.end());
        return captures;
    }
    [[nodiscard]] bool copy_capture_range(std::size_t first, std::size_t count,
        CheckedExecutableBodyResources::CandidateCaptures& captures) const {
        std::lock_guard guard(*materialized_body_mutex_);
        if (first > owned_.captures_.size() || count > owned_.captures_.size() - first)
            return false;
        const auto begin = owned_.captures_.begin() + first;
        captures.assign(begin, begin + count);
        return true;
    }
    // Lexical input sharing is a checked-owner fact, independent of when
    // the closure creator's executable body is materialized.
    template<class Allocator>
    [[nodiscard]] bool lexical_shared_capture_slots(std::uint32_t function,
        std::vector<std::uint32_t, Allocator>& slots, std::string& error) const {
        error.clear();
        std::vector<std::uint32_t, Allocator> prepared{slots.get_allocator()};
        if (!lowering_context_) { slots.swap(prepared); return true; }
        const auto found = lowering_context_->lambda_index_by_identity.find(function);
        if (found == lowering_context_->lambda_index_by_identity.end()) { slots.swap(prepared); return true; }
        if (found->second >= lowering_context_->lambdas.size()) {
            error = "shared-local lambda identity is outside its checked owner"; return false;
        }
        const auto& lambda = lowering_context_->lambdas[found->second];
        if (!lambda.body) { error = "shared-local lambda has no checked capture owner"; return false; }
        const auto append = [&](std::size_t parameter_count, std::size_t index,
                                const Symbol* binding, bool shared) {
            if (!shared || (binding && lowering_context_->global_identities.contains(binding))) return true;
            if (!binding || parameter_count > UINT32_MAX || index > UINT32_MAX - parameter_count) {
                error = "shared-local lexical capture slot is invalid"; return false;
            }
            prepared.push_back(static_cast<std::uint32_t>(parameter_count + index)); return true;
        };
        const auto* facts = lambda.checked_entry();
        if (lambda.identity != function || !facts) {
            error = "shared-local lambda lacks its retained checked entry"; return false;
        }
        for (std::size_t index = 0; index < facts->captures.size(); ++index) {
            const auto& capture = facts->captures[index];
            if (!append(facts->lambda_parameter_count, index, capture.binding, capture.is_mutable)) return false;
        }
        slots.swap(prepared); return true;
    }
    // Read body and capture rows at the canonical publisher's linearization
    // boundary. Runtime call-site objects never provide frame sharing facts.
    template<class Allocator>
    [[nodiscard]] bool shared_local_bitmap(std::uint32_t function,
        std::span<const std::uint32_t> lexical_slots, std::vector<std::uint8_t, Allocator>& value,
        std::string& error) const {
        error.clear();
        std::lock_guard guard(*materialized_body_mutex_);
        if (function >= owned_.functions_.size()) { error = "shared-local function is outside its source owner"; return false; }
        const auto& body = owned_.functions_[function];
        if (body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "shared-local facts require a complete executable body"; return false;
        }
        std::uint32_t extent = body.descriptor.local_count;
        for (const auto& instruction : body.instructions)
            if ((instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL || instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL) &&
                instruction.local_slot < UINT32_MAX) extent = std::max(extent, instruction.local_slot + 1);
        std::vector<std::uint8_t, Allocator> prepared(extent, 0, value.get_allocator());
        const auto mark = [&](std::uint32_t local) {
            if (local >= prepared.size()) { error = "shared-local capture slot is outside its complete body"; return false; }
            prepared[local] = 1; return true;
        };
        for (const auto local : lexical_slots) if (!mark(local)) return false;
        for (std::uint32_t caller = 0; caller < owned_.functions_.size(); ++caller) {
            for (const auto& instruction : owned_.functions_[caller].instructions) {
                if (instruction.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE ||
                    (caller != function && instruction.target_function != function)) continue;
                if (instruction.target_function >= owned_.functions_.size() || instruction.reserved > owned_.captures_.size() ||
                    instruction.reserved2 > owned_.captures_.size() - instruction.reserved) {
                    error = "shared-local capture range is outside its canonical owner"; return false;
                }
                for (std::uint32_t index = 0; index < instruction.reserved2; ++index) {
                    const auto& capture = owned_.captures_[static_cast<std::size_t>(instruction.reserved) + index];
                    if (capture.mode != VJ_CPP_CAPTURE_SHARED_CELL) continue;
                    if (caller == function && !mark(capture.source_local_slot)) return false;
                    if (instruction.target_function == function && !mark(capture.target_local_slot)) return false;
                }
            }
        }
        value.swap(prepared); return true;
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
        std::uint32_t function, std::string& error,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) const {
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
        const auto instance_count = lowering_context_->named_instances.size();
        if (function >= instance_count) {
            const auto lambda_index = static_cast<std::size_t>(function) - instance_count;
            if (lambda_index >= lowering_context_->lambdas.size()) {
                error = "deferred body identity is outside the source generation (function=" +
                    std::to_string(function) + ", instances=" + std::to_string(instance_count) +
                    ", lambdas=" + std::to_string(lowering_context_->lambdas.size()) + ")";
                return std::nullopt;
            }
            return lower_deferred_lambda(lowering_context_->lambdas[lambda_index].identity, error, memory);
        }
        const auto source_index = lowering_context_->named_instances[function];
        if (source_index >= lowering_context_->function_lambdas.size() ||
            source_index >= lowering_context_->instances->functions.size()) {
            error = "deferred body has no source-owned lambda identity map";
            return std::nullopt;
        }
        const auto& instance = *lowering_context_->instances->functions[source_index];
        if (!instance.definition || !instance.definition->declaration || !instance.signature) {
            error = "deferred body has no authenticated function instance";
            return std::nullopt;
        }
        const auto* typed_owner = &instance.definition->declaration->as.func;
        const auto typed_body = lowering_context_->instances->retained_typed_body_for(typed_owner);
        if (!typed_body) {
            if (error.empty()) error = "deferred body has no materialized typed-body owner";
            return std::nullopt;
        }
        const auto lowering_view = source_index < lowering_context_->placed_views_by_instance.size() &&
            lowering_context_->placed_views_by_instance[source_index]
            ? lowering_context_->placed_views_by_instance[source_index]
            : (function < lowering_context_->placed_views.size()
                ? lowering_context_->placed_views[function]
                : (instance.types ? instance.types->lowering_snapshot(memory) : nullptr));
        if (instance.types && !lowering_view) {
            error="deferred body lacks its complete checked type snapshot";
            return std::nullopt;
        }
        DeferredBody result(memory);
        const auto& declaration = instance.definition->declaration->as.func;
        auto body = CheckedCandidateExpressionCfg::lower_function(
            *typed_body, *instance.signature, error,
            &lowering_context_->function_identities, &result.literals,
            &lowering_context_->record_layouts,
            &lowering_context_->function_lambdas[source_index], &result.captures,
            &lowering_context_->global_identities, &lowering_context_->host_types,
            &lowering_context_->type_identities, &lowering_context_->variant_payloads,
            &result.capture_types, lowering_view.get(), memory,
            &lowering_context_->function_instances, &lowering_context_->instance_signatures,
            &lowering_context_->external_completion_declarations);
        if (!body) {
            if (error.empty()) error = "deferred body lowering produced no checked CFG (function=" +
                std::to_string(function) + ", name=" +
                std::string(declaration.name ? declaration.name : "<anonymous>", declaration.name_length) +
                ", line=" + std::to_string(instance.definition->declaration->location.line) + ")";
            return std::nullopt;
        }
        for (std::size_t instruction = 0; instruction < body->instructions.size(); ++instruction) {
            const auto& op = body->instructions[instruction];
            const bool uses_left = op.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_STORE_LOCAL || op.opcode == VJ_CPP_OPCODE_ADD_INT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT ||
                op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_INT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL || op.opcode == VJ_CPP_OPCODE_ADD_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT || op.opcode == VJ_CPP_OPCODE_NEGATE_INT ||
                op.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT || op.opcode == VJ_CPP_OPCODE_NOT_BOOL ||
                op.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT || op.opcode == VJ_CPP_OPCODE_CALL_DIRECT;
            const bool uses_right = op.opcode == VJ_CPP_OPCODE_ADD_INT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT ||
                op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_INT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL || op.opcode == VJ_CPP_OPCODE_ADD_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT;
            if ((uses_left && op.left >= body->descriptor.value_count) ||
                (uses_right && op.right >= body->descriptor.value_count) ||
                (op.result != UINT32_MAX && op.result >= body->descriptor.value_count)) {
                error = "deferred lowerer emitted an out-of-range SSA value (function=" +
                    std::to_string(function) + ", instruction=" + std::to_string(instruction) +
                    ", opcode=" + std::to_string(op.opcode) + ", left=" + std::to_string(op.left) +
                    ", right=" + std::to_string(op.right) + ", result=" + std::to_string(op.result) +
                    ", values=" + std::to_string(body->descriptor.value_count) + ")";
                return std::nullopt;
            }
        }
        result.body = std::move(*body);
        return result;
    }
    // Convert one private lowering result into the registry payload without
    // dropping the pools that its instruction indices refer to.  The caller
    // still has to relocate those indices into the package's authenticated
    // address space before exposing the result to a component runtime.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result lower_deferred_body_result(
        std::uint32_t function, std::string& error,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) const {
        auto deferred = lower_deferred_body(function, error, memory);
        if (!deferred) return {nullptr, error, false, {}};
        auto owner = component_candidate_make_shared<DeferredBody>(memory, std::move(*deferred));
        std::shared_ptr<const CheckedProgramLiterals> literals(owner, &owner->literals);
        std::shared_ptr<const CheckedExecutableBodyResources::CandidateCaptures> captures(owner, &owner->captures);
        std::shared_ptr<const CheckedExecutableBodyResources::CandidateCaptureTypeRoots> capture_types(owner, &owner->capture_types);
        std::shared_ptr<const CheckedFunctionTables> body(owner, &owner->body);
        if (body->descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "source lowerer returned a lazy CFG descriptor";
            return {nullptr, error, false, {}};
        }
        for (std::size_t instruction = 0; instruction < body->instructions.size(); ++instruction) {
            const auto& op = body->instructions[instruction];
            const bool uses_left = op.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_STORE_LOCAL || op.opcode == VJ_CPP_OPCODE_ADD_INT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT ||
                op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_INT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL || op.opcode == VJ_CPP_OPCODE_ADD_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT || op.opcode == VJ_CPP_OPCODE_NEGATE_INT ||
                op.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT || op.opcode == VJ_CPP_OPCODE_NOT_BOOL ||
                op.opcode == VJ_CPP_OPCODE_CALL_DIRECT;
            const bool uses_right = op.opcode == VJ_CPP_OPCODE_ADD_INT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT ||
                op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_INT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL || op.opcode == VJ_CPP_OPCODE_ADD_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT;
            if ((uses_left && op.left >= body->descriptor.value_count) ||
                (uses_right && op.right >= body->descriptor.value_count) ||
                (op.result != UINT32_MAX && op.result >= body->descriptor.value_count)) {
                error = "linked deferred lowerer emitted an out-of-range SSA value (function=" +
                    std::to_string(function) + ", instruction=" + std::to_string(instruction) +
                    ", opcode=" + std::to_string(op.opcode) + ", left=" + std::to_string(op.left) +
                    ", right=" + std::to_string(op.right) + ", result=" + std::to_string(op.result) +
                    ", values=" + std::to_string(body->descriptor.value_count) + ")";
                return {nullptr, error, false, {}};
            }
        }
        return {std::move(body), {}, false,
            CheckedExecutableBodyResources{std::move(literals), std::move(captures),
                {}, std::move(capture_types)}};
    }
    // Direct source generations do not have a package identity that can be
    // used by CheckedExecutableBodyJobRegistry. They still need the same
    // single-owner rule when multiple components demand one body together.
    // Keep the in-flight result on the immutable source generation; callers
    // receive the same body/resources and no second AST walk is started.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result request_deferred_body_result(
        std::uint32_t function,
        const std::function<CheckedExecutableBodyJobRegistry::Result()>& lower) const {
        using Job = CheckedExecutableBodyJobRegistry::LoweringJob;
        std::shared_ptr<Job> job;
        bool owner = false;
        {
            std::lock_guard guard(*deferred_body_jobs_mutex_);
            if (const auto found = deferred_body_jobs_.find(function);
                found != deferred_body_jobs_.end()) job = found->second;
            else {
                job = component_candidate_make_shared<Job>(
                    candidate_memory_owner_, candidate_memory_owner_);
                deferred_body_jobs_.emplace(function, job);
                owner = true;
            }
        }
        if (owner) {
            job->complete([&] { return Job::lower(lower); }, [&](std::exception_ptr failure) {
                std::lock_guard guard(*deferred_body_jobs_mutex_);
                job->promise.set_exception(std::move(failure));
                const auto found = deferred_body_jobs_.find(function);
                if (found != deferred_body_jobs_.end() && found->second == job)
                    deferred_body_jobs_.erase(found);
            });
        }
        return job->result.get();
    }
    // Snapshot capture may consume an already completed canonical private job,
    // but may not start a second lowerer or wait while holding publication locks.
    [[nodiscard]] std::optional<CheckedExecutableBodyJobRegistry::Result> published_private_body_result(
        std::uint32_t function) const {
        std::shared_ptr<CheckedExecutableBodyJobRegistry::LoweringJob> job;
        {
            std::lock_guard guard(*deferred_body_jobs_mutex_);
            const auto found = deferred_body_jobs_.find(function);
            if (found == deferred_body_jobs_.end()) return {};
            job = found->second;
        }
        return job->result.get();
    }
    // Refresh every derived admission fact from one complete canonical view.
    // Keep preparation and the nonallocating commit in publisher lock order.
    [[nodiscard]] bool refresh_materialized_admission(std::string& error) const {
        error.clear();
        const auto publication = publication_view();
        if (!body_owner_complete() || std::any_of(owned_.functions_.begin(), owned_.functions_.end(),
                [](const auto& body) { return body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY; })) {
            error = "complete admission refresh requires materialized checked bodies"; return false;
        }
        CheckedTypeTransferResult refreshed_types;
        CheckedAggregateLayoutPlan refreshed_layouts;
        auto refreshed_functions = admit_program_functions(owned_, error,
            &refreshed_types, &refreshed_layouts, nullptr, nullptr,
            std::pmr::get_default_resource(), candidate_memory_owner_);
        if (!refreshed_functions) return false;
        auto refreshed_storage = extract_cfg_storage_types(*refreshed_functions,
            candidate_memory_owner_);
        static_assert(std::is_nothrow_move_assignable_v<CheckedTypeTransferResult>);
        static_assert(std::is_nothrow_move_assignable_v<CheckedAggregateLayoutPlan>);
        admitted_types_ = std::move(refreshed_types);
        layout_plan_ = std::move(refreshed_layouts);
        admitted_storage_types_ = std::move(refreshed_storage);
        return true;
    }
    [[nodiscard]] std::optional<DeferredBody> lower_deferred_lambda(
        std::uint32_t identity, std::string& error,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) const {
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
        if (!found.checked_entry()) {
            error = "deferred lambda has no retained checked callable entry"; return std::nullopt;
        }
        const auto* typed_body = found.body_owner.get();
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
        const auto lowering_view = found.types ? found.types->lowering_snapshot(memory) : nullptr;
        if (found.types && !lowering_view) {
            error="deferred lambda lacks its complete checked type snapshot";
            return std::nullopt;
        }
        DeferredBody result(memory);
        auto body = CheckedCandidateExpressionCfg::lower_lambda(
            *typed_body, found.structure_index, error, &lowering_context_->function_identities,
            &result.literals, &lowering_context_->record_layouts, identities,
            &result.captures, &lowering_context_->global_identities,
            &lowering_context_->host_types, &lowering_context_->type_identities,
            &lowering_context_->variant_payloads, &result.capture_types,
            lowering_view.get(), memory, &lowering_context_->function_instances,
            &lowering_context_->instance_signatures,
            &lowering_context_->external_completion_declarations);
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
    // The generation registry owns compiler jobs without exposing AST or arena
    // state to execution. Results remain private until canonical body publication.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result request_executable_body(
        const CheckedFunctionId& function,
        const std::array<std::uint8_t, 32>& body_fingerprint,
        const CheckedExecutableBodyJobRegistry::Lowerer& lower) const {
        if (!executable_body_jobs_ || !linked_metadata_ ||
            !linked_metadata_->contains_body(function)) {
            return {nullptr, "executable body has no authenticated package owner", false, {}};
        }
        return executable_body_jobs_->get_or_lower(
            CheckedBodyRequest{function.package, function.package.digest, function, body_fingerprint}, lower);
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
        return executable_body_jobs_->request(
            CheckedBodyRequest{function.package,function.package.digest,function,body_fingerprint});
    }
    // Build an optimized immutable generation from the same authenticated
    // package owners.  This is deliberately a publication operation rather
    // than a runtime selector: the rewritten tables are re-admitted, then
    // published with the original logical binding rows and retained source lifetimes.
    // The resulting generation can therefore own a separate native image
    // without changing value layouts, host contracts, or GC/root semantics.
    [[nodiscard]] std::shared_ptr<const CheckedSourceProgram> republish_optimized(
        std::string& error, const LoweringProfile* profile = nullptr,
        const std::function<bool()>& cancelled = {},
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {}) const {
        error.clear();
        if (candidate_memory) scratch = candidate_memory.get();
        if (cancelled && cancelled()) { error = "optimized publication cancelled"; return {}; }
        ProfileCursor timing(profile);
        if (!execution_admitted_) {
            error = "optimized publication requires an admitted source program";
            return {};
        }
        {
            CheckedProgramTables tables;
            CheckedTypeTransferResult reusable_type_facts;
            CheckedStorageTypeRows reusable_storage{
                ComponentCandidateAllocator<CheckedStorageTypeRow>{candidate_memory}};
            std::shared_ptr<const AdmittedFunctionRows> reusable_functions;
            {
                std::pmr::vector<const CheckedSourceProgram*> owners{scratch};
                owners.push_back(this);
                for (const auto& source : storage_sources_)
                    if (source.program) owners.push_back(source.program.get());
                const PublicationSet publication(std::move(owners), scratch);
                // The type facts and function rows describe the same publication.
                reusable_type_facts = admitted_types_;
                if (admitted_functions_ && admitted_storage_types_.size() == admitted_functions_->size()) {
                    reusable_storage.reserve(admitted_storage_types_.size());
                    for (const auto& storage : admitted_storage_types_) {
                        auto& row = reusable_storage.emplace_back(
                            ComponentCandidateAllocator<ScalarType>{candidate_memory});
                        row.assign(storage.begin(), storage.end());
                    }
                }
                reusable_functions = admitted_functions_;
                tables = candidate_memory
                    ? owned_.clone_function_rows_into(candidate_memory)
                    : owned_;
            }
            auto optimized = publish_tables_internal(std::move(tables), error, profile,
                PublicationTier::Optimized, nullptr, nullptr, {}, {}, {}, {}, {},
                lowering_context_, source_function_catalog_, compilation_graph_, source_generation_, {}, {}, cancelled, scratch,
                // The copy was taken under this generation's publication
                // locks. Admit only the rewritten output, not this same input again.
                candidate_memory, true, reusable_functions.get(), &reusable_type_facts, &reusable_storage);
            if (!optimized) return {};
            timing.finish("artifact.optimized.publish-pass");
            if (!linked_metadata_ || linked_metadata_->body_order().size() != optimized->functions().size()) {
                error = "optimized publication has no exact logical binding layout"; return {};
            }
            const auto& identities = linked_metadata_->body_order();
            // Rebuilt metadata belongs to this candidate generation. Reusing
            // the source metadata's owner can silently route PMR allocations
            // through the default resource when that source predates bounded
            // candidate publication.
            auto metadata = component_candidate_make_shared<CheckedLinkedProgramMetadata>(candidate_memory, candidate_memory);
            metadata->module_initialization_=linked_metadata_->module_initialization();
            for (const auto& package : linked_metadata_->packages())
                if (!metadata->add_package(package, error)) return {};
            for (const auto& owner : linked_metadata_->module_owners())
                if (!metadata->add_module_owner(owner,error)) return {};
            const auto functions = optimized->functions();
            const auto signatures = optimized->function_signature_indices();
            if (functions.size() != signatures.size()) {
                error = "optimized shared-table publication has mismatched signatures";
                return {};
            }
            for (std::size_t index = 0; index < functions.size(); ++index)
                if (!metadata->add_body(identities[index], error)) return {};
            for (const auto& exported : linked_metadata_->exports())
                if (!metadata->add_export(exported, error)) return {};
            if (const auto primary = linked_metadata_->primary_package())
                metadata->set_primary_package(*primary, linked_metadata_->primary_function_count());
            for (std::size_t caller = 0; caller < functions.size(); ++caller) {
                if (cancelled && cancelled()) { error = "optimized publication cancelled"; return {}; }
                for (std::size_t instruction = 0; instruction < functions[caller].instructions.size(); ++instruction) {
                    const auto& operation = functions[caller].instructions[instruction];
                    if ((operation.opcode != VJ_CPP_OPCODE_CALL_DIRECT && operation.opcode != VJ_CPP_OPCODE_FUNCTION_ID) ||
                        operation.target_function >= functions.size() ||
                        signatures[operation.target_function] == 0) {
                        if (operation.opcode == VJ_CPP_OPCODE_CALL_DIRECT || operation.opcode == VJ_CPP_OPCODE_FUNCTION_ID) {
                            error = "optimized shared-table publication has an invalid direct target";
                            return {};
                        }
                        continue;
                    }
                    if (!metadata->add_relocation(CheckedFunctionRelocation{
                            identities[caller], identities[operation.target_function],
                            static_cast<std::uint32_t>(instruction),
                            signatures[operation.target_function], operation.call_argument_count,
                            functions[operation.target_function].descriptor.asynchronous != 0,
                            operation.opcode == VJ_CPP_OPCODE_FUNCTION_ID ? CheckedFunctionReferenceKind::FunctionValue : CheckedFunctionReferenceKind::DirectCall}, error)) return {};
                }
            }
            timing.finish("artifact.optimized.metadata-rebuild");
            if (!optimized->admitted_functions_) {
                error = "optimized publication has no retained admitted function graph";
                return {};
            }
            // The intermediate optimized generation is private to this call.
            // Transfer its already-admitted graph and type facts into the
            // baseline publication instead of deep-cloning the whole program.
            auto admitted_types = std::move(optimized->admitted_types_);
            auto admitted_functions = std::move(*optimized->admitted_functions_);
            // Ordinary publication transfers scalar facts into separate storage
            // rows. Rejoin the two parts of this private graph before passing
            // it to admission, which requires dense per-function scalar facts.
            if (optimized->admitted_storage_types_.size() == admitted_functions.size()) {
                for (std::size_t index = 0; index < admitted_functions.size(); ++index) {
                    auto& function = admitted_functions[index];
                    auto& storage = optimized->admitted_storage_types_[index];
                    if (function.value_types.empty() && storage.size() == function.value_count)
                        function.value_types = std::move(storage);
                }
            }
            const bool complete_canonical_bodies = std::all_of(
                optimized->owned_.functions_.begin(), optimized->owned_.functions_.end(),
                [](const auto& body) {
                    return body.descriptor.entry_block != VJ_CPP_LAZY_FUNCTION_ENTRY;
                });
            // Preserve source-mode lazy declarations while transferring the graph
            // already admitted against these exact, unchanged tables.
            struct RepublishProfile {
                const LoweringProfile* parent;
                static void event(void* context, const char* phase, double duration) {
                    const auto* parent = static_cast<RepublishProfile*>(context)->parent;
                    constexpr std::string_view prefix = "cpp.admission.";
                    const std::string_view name{phase};
                    if (name.starts_with(prefix)) {
                        const auto scoped = std::string{"artifact.optimized.baseline-republish."} +
                            std::string{name.substr(prefix.size())};
                        parent->event(parent->context, scoped.c_str(), duration);
                    } else {
                        parent->event(parent->context, phase, duration);
                    }
                }
                static void counter(void* context, const char* key, unsigned long long value) {
                    const auto* parent = static_cast<RepublishProfile*>(context)->parent;
                    parent->counter(parent->context, key, value);
                }
            } republish_context{profile};
            const LoweringProfile republish_profile{
                profile && profile->event ? RepublishProfile::event : nullptr, &republish_context,
                profile && profile->counter ? RepublishProfile::counter : nullptr};
            auto published = publish_tables_internal(std::move(optimized->owned_), error,
                profile ? &republish_profile : nullptr,
                PublicationTier::Baseline,
                &admitted_types, &admitted_functions, {}, {}, {},
                std::move(metadata),
                std::span<const StorageSource>{storage_sources_.data(), storage_sources_.size()},
                lowering_context_, source_function_catalog_,
                compilation_graph_, source_generation_,
                std::span<const CheckedProgramTablesLinker::FunctionRelocationBases>{
                    storage_bases_.data(), storage_bases_.size()},
                storage_type_remaps_, cancelled, scratch, candidate_memory,
                false, nullptr, nullptr, nullptr, !complete_canonical_bodies, &optimized->layout_plan_);
            timing.finish("artifact.optimized.baseline-republish");
            if (published) {
                published->construction_references_ = construction_references_;
                published->storage_unit_catalog_ = storage_unit_catalog_;
                published->storage_type_path_relocations_ = storage_type_path_relocations_;
                published->construction_identity_ = construction_identity_;
                published->module_owner_ = module_owner_;
            }
            return published;
        }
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
                for (const auto index : lowering_context_->named_instances) {
                    if (index >= functions.size()) { complete = false; break; }
                    const auto& instance = functions[index];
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
    [[nodiscard]] static std::shared_ptr<CheckedSourceProgram> publish_tables_internal(
        CheckedProgramTables tables, std::string& error,
        const LoweringProfile* profile,
        PublicationTier tier,
        CheckedTypeTransferResult* precomputed_types,
        FunctionRows* precomputed_functions,
        std::shared_ptr<const std::vector<ValueLayout>> precomputed_value_layouts,
        std::shared_ptr<const FrameBaseline> precomputed_frame_baseline,
        std::shared_ptr<const ExecutionImage> precomputed_execution_image,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata,
        std::span<const StorageSource> storage_sources,
        std::shared_ptr<const LoweringContext> lowering_context = {},
        std::shared_ptr<const SourceFunctionCatalog> source_function_catalog = {},
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {},
        std::shared_ptr<const void> source_generation = {},
        std::span<const CheckedProgramTablesLinker::FunctionRelocationBases> storage_bases = {},
        std::shared_ptr<const StorageTypeRemaps> storage_type_remaps = {},
        const std::function<bool()>& cancelled = {},
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
        // Set only when tables are cloned from a live admitted owner under its
        // PublicationView. Optimized output still receives complete admission.
        bool reuse_admitted_input = false,
        const FunctionRows* reusable_functions = nullptr,
        const CheckedTypeTransferResult* reusable_types = nullptr,
        const CheckedStorageTypeRows* reusable_storage = nullptr,
        bool exact_source_republish = false,
        // Only the private optimized-to-baseline handoff carries the layout
        // and host admission for the same rows, type graph and host table.
        CheckedAggregateLayoutPlan* private_admitted_layouts = nullptr) {
        ProfileCursor timing(profile);
        error.clear();
        const auto cancellation_requested = [&] {
            if (!cancelled || !cancelled()) return false;
            error = "optimized publication cancelled";
            return true;
        };
        if (cancellation_requested()) return {};
        if (linked_metadata && linked_metadata->module_initialization()) {
            const auto& initialization=linked_metadata->module_initialization();
            if (!initialization->matches_metadata(*linked_metadata,error,scratch)) return {};
            const auto& ids=linked_metadata->body_order();
            if (ids.size()!=tables.functions_.size() || tables.entry_>=ids.size() ||
                ids[tables.entry_]!=initialization->entry()) {
                error="checked publication changes its storage-bound execution entry";return {};
            }
            const auto expected=initialization->graph().schedule_candidate(initialization->root(),error,scratch);
            if (!expected || expected->size()!=tables.initializers_.size()) {
                if (error.empty()) error="checked publication changes its storage-bound initializer schedule";
                return {};
            }
            for (std::size_t i=0;i<expected->size();++i) {
                const auto row=tables.initializers_[i];
                if (row>=ids.size() || ids[row]!=(*expected)[i]) {
                    error="checked publication changes its storage-bound initializer schedule";return {};
                }
            }
        }
        for (const auto& source : storage_sources) {
            if (source.program && source.program->module_initialization() &&
                (!linked_metadata || !linked_metadata->module_initialization() ||
                 !linked_metadata->module_initialization()->includes(*source.program->module_initialization(),error) ||
                 !source.layout || source.layout->module_initialization()!=source.program->module_initialization())) {
                error="checked publication discards retained module initialization authority";return {};
            }
        }
        if (std::any_of(tables.global_bindings_.begin(), tables.global_bindings_.end(),
                [](const auto& binding) { return binding.role == CheckedGlobalRole::Import; })) {
            error = "executable publication requires resolved global definitions"; return {};
        }
        if (source_function_catalog &&
            (source_function_catalog->origins.size() != tables.functions_.size() ||
             source_function_catalog->identities.size() != tables.functions_.size())) {
            error = "checked publication source function catalog differs from its physical table"; return {};
        }
        CheckedTypeTransferResult admitted_types;
        CheckedAggregateLayoutPlan admitted_layouts;
        const bool optimized_input_is_admitted = tier == PublicationTier::Optimized && reuse_admitted_input;
        std::optional<FunctionRows> functions;
        if (!optimized_input_is_admitted) {
            const auto initial_admission_started = profile && profile->event
                ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
            const auto admission = [&]<CfgAdmissionMode mode> {
                return admit_program_functions_mode<mode>(tables, error, &admitted_types, &admitted_layouts,
                    profile ? profile->event : nullptr, profile ? profile->context : nullptr,
                    precomputed_types, precomputed_functions, scratch, candidate_memory,
                    nullptr, {}, nullptr, nullptr, nullptr, private_admitted_layouts, cancelled);
            };
            if (exact_source_republish)
                functions = admission.template operator()<CfgAdmissionMode::ExactSourceRepublish>();
            else if (precomputed_types || precomputed_functions)
                functions = admission.template operator()<CfgAdmissionMode::ImageRestore>();
            else
                functions = admission.template operator()<CfgAdmissionMode::Source>();
            if (!functions) return {};
            if (tier == PublicationTier::Optimized && profile && profile->event)
                profile->event(profile->context, "artifact.optimized.initial-admission",
                    std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - initial_admission_started).count());
        }
        if (cancellation_requested()) return {};
        timing.finish(optimized_input_is_admitted
            ? "cpp.admission.input-reused" : "cpp.admission.initial");
        const auto optimized_rewrite_started = profile && profile->event
            ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        if (tier == PublicationTier::Optimized) {
            std::pmr::vector<std::uint8_t> rewritten_callers{scratch};
            const bool can_reuse_function_admission = optimized_input_is_admitted && reusable_functions &&
                reusable_functions->size() == tables.functions_.size();
            if (can_reuse_function_admission) rewritten_callers.resize(tables.functions_.size(), 0);
            const auto validate_rewritten_slots = [&](const char* stage) {
                for (std::size_t function = 0; function < tables.functions_.size(); ++function) {
                    if (can_reuse_function_admission && !rewritten_callers[function]) continue;
                    const auto& body = tables.functions_[function];
                    const auto valid = [&](std::uint32_t value) {
                        return value == UINT32_MAX || value < body.descriptor.value_count;
                    };
                    for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                        const auto& op = body.instructions[instruction];
                        const bool uses_left = op.opcode == VJ_CPP_OPCODE_STORE_LOCAL ||
                            op.opcode == VJ_CPP_OPCODE_ADD_INT || op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT ||
                            op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT ||
                            op.opcode == VJ_CPP_OPCODE_EQUAL_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL ||
                            op.opcode == VJ_CPP_OPCODE_ADD_FLOAT || op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT || op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT || op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_NEGATE_INT || op.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_NOT_BOOL || op.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_CALL_DIRECT;
                        const bool uses_right = op.opcode == VJ_CPP_OPCODE_ADD_INT ||
                            op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT ||
                            op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_INT ||
                            op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL || op.opcode == VJ_CPP_OPCODE_ADD_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ||
                            op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT;
                        if ((uses_left && !valid(op.left)) || (uses_right && !valid(op.right)) || !valid(op.result)) {
                            error = "optimized CFG rewrite produced an out-of-range value (stage=" +
                                std::string(stage) + ", function=" + std::to_string(function) +
                                ", instruction=" + std::to_string(instruction) + ", left=" +
                                std::to_string(op.left) + ", right=" + std::to_string(op.right) +
                                ", result=" + std::to_string(op.result) + ", values=" +
                                std::to_string(body.descriptor.value_count) + ")";
                            return false;
                        }
                    }
                }
                return true;
            };
            bool optimized_rewrites = false;
            if (fold_checked_forwarding_calls(tables.functions_, cancelled, scratch, rewritten_callers)) {
                timing.finish("cpp.admission.forwarding-rewrite");
                optimized_rewrites = true;
            }
            if (cancellation_requested()) return {};
            std::size_t leaf_rewrites = 0;
            const auto leaf_changed = fold_checked_leaf_inlines(
                tables.functions_, &leaf_rewrites, cancelled, scratch, rewritten_callers);
            if (cancellation_requested()) return {};
            if (leaf_changed) {
                timing.finish("cpp.admission.leaf-rewrite");
                optimized_rewrites = true;
                if (!validate_rewritten_slots("leaf")) return {};
            }
            std::pmr::vector<std::pmr::vector<std::uint8_t>> shared_local_rows{scratch};
            shared_local_rows.reserve(tables.functions_.size());
            for (std::size_t index = 0; index < tables.functions_.size(); ++index) {
                shared_local_rows.emplace_back();
                shared_local_rows.back().assign(tables.functions_[index].descriptor.local_count, 0);
            }
            for (std::size_t caller = 0; caller < tables.functions_.size(); ++caller) {
                for (const auto& operation : tables.functions_[caller].instructions) {
                    if (operation.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE) continue;
                    if (operation.target_function >= shared_local_rows.size() ||
                        operation.reserved > tables.captures_.size() ||
                        operation.reserved2 > tables.captures_.size() - operation.reserved) {
                        error = "region inline shared-local classification found an invalid closure capture";
                        return {};
                    }
                    for (std::uint32_t capture_index = 0; capture_index < operation.reserved2; ++capture_index) {
                        const auto& capture = tables.captures_[operation.reserved + capture_index];
                        if (capture.mode != VJ_CPP_CAPTURE_SHARED_CELL) continue;
                        if (capture.source_local_slot >= shared_local_rows[caller].size() ||
                            capture.target_local_slot >= shared_local_rows[operation.target_function].size()) {
                            error = "region inline shared-local classification found an out-of-range capture";
                            return {};
                        }
                        shared_local_rows[caller][capture.source_local_slot] = 1;
                        shared_local_rows[operation.target_function][capture.target_local_slot] = 1;
                    }
                }
            }
            std::pmr::vector<std::span<const std::uint8_t>> shared_locals{scratch};
            shared_locals.reserve(shared_local_rows.size());
            for (const auto& row : shared_local_rows) shared_locals.emplace_back(row);
            CheckedRegionInlineStats region_stats;
            const auto region_rewrites = fold_checked_region_inlines(
                tables.functions_, &region_stats, shared_locals, cancelled, scratch, rewritten_callers);
            if (cancellation_requested()) return {};
            if (region_rewrites && !validate_rewritten_slots("region")) return {};
            if (const char* diagnostic_path = std::getenv("VJ_REGION_INLINE_DIAGNOSTIC_FILE");
                diagnostic_path && *diagnostic_path) {
                if (FILE* diagnostic = std::fopen(diagnostic_path, "ab")) {
                    std::fprintf(diagnostic,
                        "{\"schema\":\"vj.region-inline-admission/v2\",\"functions\":%zu,\"plannedFunctions\":%zu,\"planRejectedAsync\":%zu,\"planRejectedSize\":%zu,\"planRejectedOpcode\":%zu,\"planRejectedControl\":%zu,\"planRejectedMultipleReturn\":%zu,\"planRejectedTask\":%zu,\"directCalls\":%zu,\"targetWithoutPlan\":%zu,\"asyncTarget\":%zu,\"cyclicTarget\":%zu,\"asyncDescendant\":%zu,\"unauthenticated\":%zu,\"growthRejected\":%zu,\"mappingRejected\":%zu,\"rewrites\":%zu,\"leafRewrites\":%zu,\"mappingFailures\":{",
                        region_stats.functions, region_stats.planned_functions, region_stats.plan_rejected_async,
                        region_stats.plan_rejected_size, region_stats.plan_rejected_opcode, region_stats.plan_rejected_control,
                        region_stats.plan_rejected_multiple_return, region_stats.plan_rejected_task,
                        region_stats.direct_calls,
                        region_stats.target_without_plan, region_stats.async_target, region_stats.cyclic_target,
                        region_stats.async_descendant, region_stats.unauthenticated, region_stats.growth_rejected,
                        region_stats.mapping_rejected, region_stats.rewrites, leaf_rewrites);
                    bool first_failure = true;
                    for (std::size_t reason = 1; reason < region_stats.mapping_failure_counts.size(); ++reason) {
                        const auto count = region_stats.mapping_failure_counts[reason];
                        if (!count) continue;
                        std::fprintf(diagnostic, "%s\"%s\":%zu", first_failure ? "" : ",",
                            kCheckedRegionInlineFailureNames[reason], count);
                        first_failure = false;
                    }
                    std::fprintf(diagnostic, "}}\n");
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
                optimized_rewrites = true;
            }
            if (profile && profile->event)
                profile->event(profile->context, "artifact.optimized.rewrite-pass",
                    std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - optimized_rewrite_started).count());
            if (optimized_rewrites || optimized_input_is_admitted) {
                const auto optimized_recheck_started = profile && profile->event
                    ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
                functions = admit_program_functions(tables, error, &admitted_types,
                    &admitted_layouts, profile ? profile->event : nullptr,
                    profile ? profile->context : nullptr, scratch, candidate_memory,
                    can_reuse_function_admission ? reusable_functions : nullptr,
                    can_reuse_function_admission
                        ? std::span<const std::uint8_t>{rewritten_callers.data(), rewritten_callers.size()}
                        : std::span<const std::uint8_t>{},
                    can_reuse_function_admission ? reusable_types : nullptr,
                    can_reuse_function_admission ? reusable_functions : nullptr,
                    can_reuse_function_admission ? reusable_storage : nullptr, cancelled);
                if (!functions) return {};
                if (profile && profile->event)
                    profile->event(profile->context, "artifact.optimized.recheck",
                        std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - optimized_recheck_started).count());
                timing.finish("cpp.admission.optimized-recheck");
            }
        }
        // Source admission derives complete local facts even when embedding
        // callers omit annotation roots. Seal one dense checked-table contract
        // before publication; image admission still rejects incomplete roots.
        for (std::size_t index = 0; index < tables.functions_.size(); ++index) {
            if (!(*functions)[index].body_materialized) continue;
            auto& body = tables.functions_[index];
            if (index >= admitted_types.values.size() || index >= admitted_types.locals.size() ||
                admitted_types.values[index].size() != body.descriptor.value_count ||
                admitted_types.locals[index].size() != body.descriptor.local_count) {
                error = "checked source publication has incomplete inferred root dimensions";
                return {};
            }
            if (body.value_type_roots.empty()) body.value_type_roots.assign(admitted_types.values[index].begin(), admitted_types.values[index].end());
            if (body.local_type_roots.empty()) body.local_type_roots.assign(admitted_types.locals[index].begin(), admitted_types.locals[index].end());
        }
        CheckedSourceProgram program{candidate_memory};
        if (cancellation_requested()) return {};
        program.owned_ = std::move(tables);
        program.layout_plan_ = std::move(admitted_layouts);
        program.admitted_types_ = std::move(admitted_types);
        // Retain every candidate Function graph allocation under its owner.
        // Ordinary publication keeps its established move path. Admission's
        // temporary candidate graph is still separately owned and may use
        // ordinary allocation; this clone establishes retained-table quota.
        AdmittedFunctionRows admitted_rows{
            ComponentCandidateAllocator<Function>{candidate_memory}};
        admitted_rows.reserve(functions->size());
        if (candidate_memory) {
            for (auto& function : *functions) {
                if (candidate_function_uses_memory(function, candidate_memory))
                    admitted_rows.push_back(std::move(function));
                else
                    admitted_rows.push_back(clone_candidate_function(function, candidate_memory));
            }
        } else {
            for (auto& function : *functions) admitted_rows.push_back(std::move(function));
        }
        program.admitted_functions_ = component_candidate_make_shared<AdmittedFunctionRows>(
            candidate_memory, std::move(admitted_rows));
        program.admitted_storage_types_ = extract_cfg_storage_types(
            *program.admitted_functions_, program.candidate_memory_owner_);
        program.precomputed_value_layouts_ = std::move(precomputed_value_layouts);
        program.precomputed_frame_baseline_ = std::move(precomputed_frame_baseline);
        program.precomputed_execution_image_ = std::move(precomputed_execution_image);
        program.linked_metadata_ = std::move(linked_metadata);
        program.lowering_context_ = std::move(lowering_context);
        program.source_function_catalog_ = std::move(source_function_catalog);
        program.compilation_graph_ = std::move(graph_owner);
        program.source_generation_ = std::move(source_generation);
        if (!storage_sources.empty()) {
            program.storage_sources_ = StorageSources{
                ComponentCandidateAllocator<StorageSource>{candidate_memory}};
            program.storage_bases_ = StorageRelocationBases{
                ComponentCandidateAllocator<CheckedProgramTablesLinker::FunctionRelocationBases>{candidate_memory}};
            program.executable_body_jobs_ = component_candidate_make_shared<CheckedExecutableBodyJobRegistry>(
                program.candidate_memory_owner_, program.candidate_memory_owner_);
            if (!program.linked_metadata_ || storage_bases.size()!=storage_sources.size() ||
                !storage_type_remaps || storage_type_remaps->size()!=storage_sources.size()) { error = "storage publication requires locked placement facts"; return {}; }
            std::pmr::unordered_set<const CheckedSourceProgram*> seen{scratch};
            std::pmr::map<std::array<std::uint8_t,32>,CheckedModuleOwner> admitted_modules{scratch};
            CheckedProgramTablesLinker::FunctionRelocationBases bases;
            for (const auto& source : storage_sources) {
                if (!source.program || !source.program->body_owner_complete() || !source.layout ||
                    !source.program->storage_sources_.empty() ||
                    !seen.insert(source.program.get()).second || source.layout->body_order().empty() ||
                    source.layout->body_order().size() != source.program->functions().size() ||
                    bases.function > program.linked_metadata_->body_order().size() ||
                    source.layout->body_order().size() > program.linked_metadata_->body_order().size()-bases.function ||
                    !std::equal(source.layout->body_order().begin(),source.layout->body_order().end(),
                        program.linked_metadata_->body_order().begin()+bases.function)) {
                    error = "retained storage layout differs from the exact linked body placement"; return {};
                }
                const auto index=program.storage_bases_.size();
                if (storage_bases[index].function!=bases.function) { error="storage function base differs from its binding rows"; return {}; }
                const auto& type_remap=(*storage_type_remaps)[index];
                if (type_remap.size()!=source.program->checked_types().nodes().size() ||
                    std::any_of(type_remap.begin(),type_remap.end(),[&](auto node) {
                        return node>=program.checked_types().nodes().size();
                    })) {
                    error="retained storage type remap differs from its checked graphs"; return {};
                }
                const auto semantic_rows=source.program->semantic_function_identities();
                const auto& admitted_layout=source.program->linked_metadata();
                const auto& single_owner=source.program->module_owner();
                const auto expected_modules=admitted_layout?admitted_layout->module_owners().size():(single_owner?1:0);
                if (source.layout->module_owners().size()!=expected_modules) {
                    error="retained storage changes its admitted module catalog";return {};
                }
                for (const auto& owner:source.layout->module_owners()) {
                    const auto* expected=admitted_layout?admitted_layout->module_owner(owner.identity):
                        (single_owner && single_owner->identity==owner.identity?&*single_owner:nullptr);
                    const auto* root=program.linked_metadata_->module_owner(owner.identity);
                    if (!expected || *expected!=owner || !root || *root!=owner) {
                        error="retained storage changes its admitted module generation";return {};
                    }
                    admitted_modules.emplace(owner.identity,owner);
                }
                if (const auto& owner=source.program->module_owner()) {
                    const auto* local=source.layout->module_owner(owner->identity);
                    const auto* root=program.linked_metadata_->module_owner(owner->identity);
                    if (!local || !root || *local!=*owner || *root!=*owner) {
                        error="retained storage differs from its sealed module generation";return {};
                    }
                }
                if ((!semantic_rows.empty() && !std::equal(semantic_rows.begin(),semantic_rows.end(),
                        source.layout->body_order().begin(),source.layout->body_order().end())) ||
                    (admitted_layout && admitted_layout->body_order()!=source.layout->body_order())) {
                    error="retained storage reassigns its sealed source or artifact identities"; return {};
                }
                auto retained_bases = storage_bases[index];
                if (retained_bases.global_map) {
                    auto retained_global_map = component_candidate_make_shared<
                        CheckedProgramTablesLinker::CandidateGlobalMap>(candidate_memory,
                        ComponentCandidateAllocator<std::uint32_t>{candidate_memory});
                    retained_global_map->assign(retained_bases.global_map->begin(),
                        retained_bases.global_map->end());
                    retained_bases.global_map = std::move(retained_global_map);
                }
                program.storage_bases_.push_back(std::move(retained_bases));
                bases.function += static_cast<std::uint32_t>(source.layout->body_order().size());
            }
            if (bases.function != program.functions().size()) { error = "retained storage does not cover the checked closure"; return {}; }
            if (const auto& binding=program.module_initialization())
                for (const auto& row:binding->graph().modules()) admitted_modules.emplace(row.owner.identity,row.owner);
            if (admitted_modules.size()!=program.linked_metadata_->module_owners().size()) {
                error="linked storage has module generations without retained owners";return {};
            }
            program.storage_sources_.assign(storage_sources.begin(), storage_sources.end());
            program.storage_type_remaps_ = std::move(storage_type_remaps);
            for (const auto& package : program.linked_metadata_->packages())
                if (!program.executable_body_jobs_->register_generation(package,package.digest,error)) return {};
        }

        program.execution_admitted_ = true;
        program.product_entry_admitted_ = program.owned_.entry_ < program.admitted_functions_->size() &&
            !(*program.admitted_functions_)[program.owned_.entry_].closure_code &&
            (*program.admitted_functions_)[program.owned_.entry_].parameters.empty();
        if (program.candidate_memory_owner_ && tier==PublicationTier::Baseline &&
            std::any_of(program.owned_.functions_.begin(),program.owned_.functions_.end(),
                [](const auto& body) { return body.descriptor.entry_block==VJ_CPP_LAZY_FUNCTION_ENTRY; }))
            program.rebind_private_mutable_storage();
        return component_candidate_make_shared<CheckedSourceProgram>(
            candidate_memory, std::move(program));
    }
public:
    // Public publication always constructs verification graphs from canonical
    // tables. Only the internal linker supplies freshly constructed graphs.
    [[nodiscard]] static std::shared_ptr<const CheckedSourceProgram> publish_tables(
        CheckedProgramTables tables, std::string& error,
        const LoweringProfile* profile = nullptr,
        PublicationTier tier = PublicationTier::Baseline,
        CheckedTypeTransferResult* precomputed_types = nullptr,
        std::shared_ptr<const std::vector<ValueLayout>> precomputed_value_layouts = {},
        std::shared_ptr<const FrameBaseline> precomputed_frame_baseline = {},
        std::shared_ptr<const ExecutionImage> precomputed_execution_image = {},
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {}) {
        return publish_tables_internal(std::move(tables), error, profile, tier,
            precomputed_types, nullptr, std::move(precomputed_value_layouts),
            std::move(precomputed_frame_baseline), std::move(precomputed_execution_image),
            std::move(linked_metadata), {});
    }
    [[nodiscard]] std::shared_ptr<const CheckedSourceProgram> publish(
        std::string& error, const LoweringProfile* profile = nullptr,
        PublicationTier tier = PublicationTier::Baseline,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {}) && {
        auto published = publish_tables_internal(std::move(owned_), error, profile, tier,
            nullptr, nullptr, {}, {}, {}, std::move(linked_metadata), {},
            std::move(lowering_context_), std::move(source_function_catalog_),
            std::move(compilation_graph_), std::move(source_generation_));
        // Baseline source capture uses the original resource prefix. Optimized
        // generations require a retained canonical unit catalog instead.
        if (published) {
            published->construction_identity_ = construction_identity_;
            published->module_owner_ = module_owner_;
            published->construction_references_ = std::move(construction_references_);
        }
        if (published && tier == PublicationTier::Baseline)
            published->source_unit_base_ = std::move(source_unit_base_);
        return published;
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
            baseline->type_words[index].assign(admitted_types_.values[index].begin(),
                admitted_types_.values[index].end());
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
    [[nodiscard]] AdmittedFunctionRows admitted_functions_snapshot(
        std::shared_ptr<ComponentCandidateMemory> memory = {}) const {
        AdmittedFunctionRows snapshot{ComponentCandidateAllocator<Function>{std::move(memory)}};
        if (admitted_functions_) {
            snapshot.reserve(admitted_functions_->size());
            for (const auto& function : *admitted_functions_)
                snapshot.push_back(clone_candidate_function(function, snapshot.get_allocator().memory()));
        }
        return snapshot;
    }
    [[nodiscard]] const AdmittedFunctionRows& admitted_function_rows() const noexcept {
        return *admitted_functions_;
    }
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
        return {owned_.global_types_.begin(), owned_.global_types_.end()};
    }
    [[nodiscard]] bool same_global_types(const CheckedSourceProgram& other) const {
        if (materialized_body_mutex_ == other.materialized_body_mutex_) {
            std::lock_guard guard(*materialized_body_mutex_);
            return owned_.global_types_ == other.owned_.global_types_;
        }
        std::scoped_lock guard(*materialized_body_mutex_, *other.materialized_body_mutex_);
        return owned_.global_types_ == other.owned_.global_types_;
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
        return std::string{strings[index].data(), strings[index].size()};
    }
    [[nodiscard]] std::vector<std::uint32_t> initializers_snapshot() const {
        std::lock_guard guard(*materialized_body_mutex_);
        return {owned_.initializers_.begin(), owned_.initializers_.end()};
    }
    // Published initializer rows are immutable. Candidate derivation retains
    // this source owner while consuming the view, avoiding an unbudgeted
    // snapshot copy on the compiler worker.
    [[nodiscard]] std::span<const std::uint32_t> initializers_view() const noexcept {
        return owned_.initializers_;
    }
    [[nodiscard]] std::uint32_t entry_function() const noexcept {
        // Linking fixes the entry identity before body materialization can begin.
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
    // A source-lazy declaration publishes parameter and capture-prefix roots.
    // The first executable body supplies its complete SSA roots at the demand
    // boundary; update the authenticated transfer facts atomically before a
    // frame or operation plan consumes them.
    [[nodiscard]] bool publish_deferred_type_roots(std::uint32_t function,
        std::span<const std::uint32_t> values, std::span<const std::uint32_t> locals) const {
        std::lock_guard guard(*admitted_types_mutex_);
        if (function >= admitted_types_.values.size() || function >= admitted_types_.locals.size()) return false;
        CheckedTypeTransferResult::Row prepared_values{
            admitted_types_.values[function].get_allocator()};
        CheckedTypeTransferResult::Row prepared_locals{
            admitted_types_.locals[function].get_allocator()};
        prepared_values.assign(values.begin(), values.end());
        prepared_locals.assign(locals.begin(), locals.end());
        admitted_types_.values[function].swap(prepared_values);
        admitted_types_.locals[function].swap(prepared_locals);
        return true;
    }
    // Close a source package's lazy table entry after its body has been
    // authenticated and lowered. The package table remains the canonical
    // artifact owner; private literal/capture pools are relocated here before
    // the component can serialize an execution image.
private:
    friend class CheckedComponentProgram;
    void rebind_private_mutable_storage() {
        const auto memory=candidate_memory_owner_;
        const auto transfer = [&memory](auto& values) {
            using Vector=std::remove_reference_t<decltype(values)>;
            Vector replacement{typename Vector::allocator_type{memory}};
            replacement.reserve(values.capacity());
            for(auto& value:values)replacement.push_back(std::move(value));
            values.swap(replacement);
        };
        transfer(owned_.captures_);
        transfer(owned_.capture_types_);
        owned_.literals_.rebind_private_allocator(memory);
        for(auto& row:admitted_types_.values)transfer(row);
        for(auto& row:admitted_types_.locals)transfer(row);
        for(auto& row:admitted_storage_types_)transfer(row);
        admitted_types_.memory_owner=memory;
    }
    [[nodiscard]] std::shared_ptr<ComponentCandidateMemory> runtime_budget_owner(
        const std::shared_ptr<ComponentCandidateMemory>& proposed) const {
        if (!candidate_memory_owner_) return proposed;
        if (auto existing=candidate_memory_owner_->transferred_budget_owner()) return existing;
        if (candidate_memory_owner_->transfer_budget_to(proposed)) return proposed;
        return candidate_memory_owner_->transferred_budget_owner();
    }
    template<class Body>
    [[nodiscard]] bool publish_materialized_body_impl(std::uint32_t function,
        Body&& body, const CheckedExecutableBodyResources& resources,
        std::string& error, bool resources_relocated,
        std::shared_ptr<const CheckedFunctionRelocationCatalog> references,
        std::shared_ptr<const BodyOrigin> origin) const {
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
        if (body.descriptor.local_count < owned_.functions_[function].descriptor.local_count) {
            error = "materialized body shrinks its published local prefix";
            return false;
        }
        if (!resources.coherent()) {
            error = "deferred body resources are incoherent";
            return false;
        }
        auto relocated = candidate_memory_owner_
            ? body.clone_into(candidate_memory_owner_)
            : CheckedFunctionTables(std::forward<Body>(body));
        // These bases and their appends are one source-generation transaction;
        // different components can publish into the same owner concurrently.
        const auto literal_base = owned_.literals_.strings().size();
        const auto capture_base = owned_.captures_.size();
        CheckedProgramTables::CandidateVector<VjCppScalarCfgCapture> prepared_captures{
            ComponentCandidateAllocator<VjCppScalarCfgCapture>{candidate_memory_owner_}};
        CheckedProgramTables::CandidateVector<std::uint32_t> prepared_capture_types{
            ComponentCandidateAllocator<std::uint32_t>{candidate_memory_owner_}};
        if (resources.captures) {
            if (capture_base > UINT32_MAX || resources.captures->size() > UINT32_MAX - capture_base) {
                error = "deferred capture table exceeds its identity limit";
                return false;
            }
            prepared_captures.assign(resources.captures->begin(), resources.captures->end());
            const auto capture_type_roots = resources.capture_type_roots();
            prepared_capture_types.assign(capture_type_roots.begin(), capture_type_roots.end());
        }
        if (resources.captures) {
            if (relocated.local_type_roots.size() < relocated.descriptor.local_count)
                relocated.local_type_roots.resize(relocated.descriptor.local_count, 0);
            for (std::size_t i = 0; i < prepared_captures.size(); ++i) {
                const auto& capture = prepared_captures[i];
                if (capture.target_local_slot < relocated.descriptor.local_count &&
                    capture.target_local_slot < relocated.local_type_roots.size() &&
                    !relocated.local_type_roots[capture.target_local_slot] &&
                    i < prepared_capture_types.size())
                    relocated.local_type_roots[capture.target_local_slot] = prepared_capture_types[i];
            }
        }
        for (auto& instruction : relocated.instructions) {
            if (!resources_relocated && resources.literals &&
                instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT) {
                if (instruction.immediate < 0 || static_cast<std::uint64_t>(instruction.immediate) > UINT32_MAX ||
                    literal_base > static_cast<std::size_t>(INT64_MAX) - static_cast<std::uint64_t>(instruction.immediate)) {
                    error = "deferred body literal identity is invalid";
                    return false;
                }
                instruction.immediate += static_cast<std::int64_t>(literal_base);
            } else if (!resources_relocated && resources.captures &&
                instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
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
        // Refresh compact scalar facts before the body transaction commits.
        // Full CFG validation stays at the canonical admission boundary.
        CheckedStorageTypeRow prepared_storage(
            relocated.descriptor.value_count, ScalarType::Void,
            ComponentCandidateAllocator<ScalarType>{candidate_memory_owner_});
        const auto storage = [&](std::uint32_t value, std::uint32_t type) {
            if (value == UINT32_MAX) return true;
            if (value >= prepared_storage.size() || type > VJ_CPP_SCALAR_NULLABLE_HANDLE) {
                error = "deferred body scalar storage identity is invalid"; return false;
            }
            prepared_storage[value] = static_cast<ScalarType>(type); return true;
        };
        for (const auto& parameter : relocated.parameters)
            if (!storage(parameter.value, parameter.scalar_type)) return false;
        for (const auto& instruction : relocated.instructions)
            if (!storage(instruction.result, instruction.result_type)) return false;
        auto snapshot = candidate_memory_owner_
            ? component_candidate_make_shared<CheckedFunctionTables>(candidate_memory_owner_,
                relocated.clone_into(candidate_memory_owner_))
            : std::make_shared<const CheckedFunctionTables>(relocated);
        std::lock_guard facts_guard(*admitted_types_mutex_);
        const bool indexed_roots = function < admitted_types_.values.size() &&
            function < admitted_types_.locals.size();
        CheckedTypeTransferResult::Row prepared_values{
            admitted_types_.values[function].get_allocator()};
        CheckedTypeTransferResult::Row prepared_locals{
            admitted_types_.locals[function].get_allocator()};
        if (indexed_roots) {
            prepared_values.assign(relocated.value_type_roots.begin(), relocated.value_type_roots.end());
            prepared_locals.assign(relocated.local_type_roots.begin(), relocated.local_type_roots.end());
        }
        owned_.captures_.reserve(capture_base + prepared_captures.size());
        owned_.capture_types_.reserve(owned_.capture_types_.size() + prepared_capture_types.size());
        if (materialized_body_snapshots_.size() < owned_.functions_.size())
            materialized_body_snapshots_.resize(owned_.functions_.size());
        if (resources.literals && !owned_.literals_.append_from(resources.literals->strings(), error)) return false;
        // No allocating operation follows the strong literal append.
        static_assert(std::is_nothrow_move_assignable_v<CheckedFunctionTables>);
        static_assert(std::is_trivially_copyable_v<VjCppScalarCfgCapture>);
        owned_.captures_.insert(owned_.captures_.end(), prepared_captures.begin(), prepared_captures.end());
        owned_.capture_types_.insert(owned_.capture_types_.end(), prepared_capture_types.begin(), prepared_capture_types.end());
        if (indexed_roots) {
            admitted_types_.values[function].swap(prepared_values);
            admitted_types_.locals[function].swap(prepared_locals);
        }
        if (function < admitted_storage_types_.size()) admitted_storage_types_[function].swap(prepared_storage);
        owned_.functions_[function] = std::move(relocated);
        materialized_body_snapshots_[function] = {std::move(snapshot), std::move(references), std::move(origin)};
        return true;
    }
public:
    [[nodiscard]] bool publish_materialized_body(std::uint32_t function,
        const CheckedFunctionTables& body, const CheckedExecutableBodyResources& resources,
        std::string& error, bool resources_relocated = false,
        std::shared_ptr<const CheckedFunctionRelocationCatalog> references = {}) const {
        return publish_materialized_body_impl(function,body,resources,error,resources_relocated,std::move(references),{});
    }
    // Scalar argument facts only. Canonical tables are the sole retained CFG.
    [[nodiscard]] const CheckedStorageTypeRows& admitted_storage_types() const noexcept {
        return admitted_storage_types_;
    }
    [[nodiscard]] std::span<const CheckedFunctionTables> functions() const noexcept { return owned_.functions_; }
    [[nodiscard]] const CheckedProgramLiterals& literals() const noexcept { return owned_.literals_; }
    [[nodiscard]] std::span<const uint32_t> function_signature_indices() const noexcept { return owned_.function_signatures_; }
    [[nodiscard]] std::span<const uint32_t> function_result_type_indices() const noexcept { return owned_.function_results_; }
    [[nodiscard]] std::span<const CheckedProgramTables::CandidateString> function_names() const noexcept { return owned_.function_names_; }
    [[nodiscard]] std::span<const std::uint64_t> function_source_offsets() const noexcept { return owned_.function_source_offsets_; }
    [[nodiscard]] std::span<const CheckedProgramTables::CandidateString> function_source_paths() const noexcept { return owned_.function_source_paths_; }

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
        auto storage = extract_cfg_storage_types(*admitted, candidate_memory_owner_);
        admitted_types_ = std::move(admitted_types);
        layout_plan_ = std::move(admitted_layouts);
        admitted_storage_types_ = std::move(storage);
        execution_admitted_ = true;
        product_entry_admitted_ = owned_.entry_ < admitted->size() &&
            !(*admitted)[owned_.entry_].closure_code &&
            (*admitted)[owned_.entry_].parameters.empty();
        return true;
    }
    // Consume the graph published by semantic admission. Module discovery and
    // source-path resolution have no owner in executable lowering.
    static std::optional<CheckedSourceProgram> lower_admitted_graph(
        const vj::semantic::CheckedCompilationGraph& graph,
        const Symbol& entry, std::string& error, const LoweringProfile* profile = nullptr,
        const CheckedExpressionCfg::FunctionIdentities* external_functions = nullptr,
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {},
        std::optional<CheckedStorageUnitId> construction_identity = {}) {
        return lower_checked_sessions_impl(graph.initialization_sessions(), entry,
            error, true, profile, &graph, external_functions, std::move(graph_owner), construction_identity);
    }
    // Admitted once before resource lowering. Concrete callable identity is
    // derived from sealed declarations and argument construction keys, never
    // from a caller-selected row or a signature-equivalence test.
    class ConstructionCatalog final {
        friend class CheckedSourceProgram;
        const vj::semantic::CheckedCompilationGraph* graph_ = nullptr;
        std::shared_ptr<const CheckedExecutionInstances> instances_;
        std::shared_ptr<const CheckedSourceProgram> external_;
        std::vector<CheckedFunctionId> functions_, initializers_, external_functions_;
        std::vector<std::optional<std::uint32_t>> provider_instances_;
        std::vector<const Symbol*> definitions_, initializer_definitions_;
        std::vector<std::vector<const Type*>> arguments_;
        CheckedExpressionCfg::FunctionIdentities external_placements_;
        std::unordered_map<const ASTDecl*,CheckedModuleOwner> module_owners_;
        std::optional<CheckedModuleInitializationGraph> initialization_;
        CheckedModuleOwner initialization_root_;
        CheckedFunctionId entry_;
        ConstructionCatalog() = default;
        bool matches(const vj::semantic::CheckedCompilationGraph& graph,
                     const std::shared_ptr<CheckedExecutionInstances>& instances) const {
            if (graph_ != &graph || instances_.get() != instances.get() ||
                instances->external_functions()!=external_placements_ ||
                instances->functions.size() != definitions_.size() ||
                provider_instances_.size() != definitions_.size() ||
                instances->global_initializers.size() != initializers_.size()) return false;
            for (std::size_t i=0;i<definitions_.size();++i) {
                if (!instances->functions[i]) return false;
                const auto& instance=*instances->functions[i];
                if (instance.definition!=definitions_[i] || instance.arguments.size()!=arguments_[i].size()) return false;
                for (std::size_t a=0;a<arguments_[i].size();++a)
                    if (instance.arguments[a].value!=arguments_[i][a]) return false;
            }
            for (std::size_t i=0;i<initializer_definitions_.size();++i)
                if (!instances->global_initializers[i] ||
                    instances->global_initializers[i]->definition!=initializer_definitions_[i]) return false;
            return true;
        }
    public:
        [[nodiscard]] const auto& functions() const noexcept { return functions_; }
        [[nodiscard]] const auto& provider_instances() const noexcept { return provider_instances_; }
        [[nodiscard]] const Symbol* definition(std::size_t index) const noexcept {
            return index<definitions_.size()?definitions_[index]:nullptr;
        }
        [[nodiscard]] const auto& initializers() const noexcept { return initializers_; }
        [[nodiscard]] const CheckedModuleOwner* module_owner(const ASTDecl* declaration) const noexcept {
            const auto found=module_owners_.find(declaration);
            return found==module_owners_.end()?nullptr:&found->second;
        }
    };
    static std::shared_ptr<const ConstructionCatalog> admit_construction_catalog(
        const vj::semantic::CheckedCompilationGraph& graph,
        const vj::PackageTypedProduct& product,
        const std::shared_ptr<CheckedExecutionInstances>& instances, std::string& error,
        std::shared_ptr<const CheckedSourceProgram> external = {});
    struct ConstructionUnit final {
        std::shared_ptr<CheckedExecutionInstances> instances;
        std::shared_ptr<const ConstructionCatalog> catalog;
        std::optional<std::uint32_t> entry_instance;
        std::vector<std::uint32_t> functions;
        std::vector<std::uint32_t> initializers;
        std::vector<const Symbol*> imported_globals;
        std::vector<CheckedGlobalBinding> global_bindings;
        std::vector<const Symbol*> global_aliases;
        std::vector<std::uint32_t> callable_placements;
        std::uint32_t external_offset = 0;
        std::shared_ptr<const std::vector<CheckedFunctionId>> references;
        CheckedStorageUnitId identity;
        CheckedModuleOwner module_owner;
    };
    static std::optional<CheckedSourceProgram> lower_construction_unit(
        const vj::semantic::CheckedCompilationGraph& graph, const Symbol& entry,
        std::string& error, const ConstructionUnit& unit,
        std::span<const HostNominal> nominals = {}, const LoweringProfile* profile = nullptr,
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {}) {
        if (!unit.instances || !unit.catalog || !unit.catalog->matches(graph,unit.instances) || !unit.identity.valid() ||
            !unit.module_owner.valid() ||
            unit.callable_placements.size()!=unit.instances->functions.size() ||
            (unit.functions.empty() && unit.initializers.empty())) {
            error="source construction unit lacks its exact checked plan";return {};
        }
        const auto matches_module=[&](const Symbol* symbol) {
            const auto* owner=symbol?unit.catalog->module_owner(symbol->declaration):nullptr;
            return owner && *owner==unit.module_owner;
        };
        for (const auto i:unit.functions)
            if (i>=unit.catalog->definitions_.size() || unit.catalog->provider_instances_[i] ||
                !matches_module(unit.catalog->definitions_[i])) {
                error="source construction callable differs from its sealed module owner";return {};
            }
        for (const auto i:unit.initializers)
            if (i>=unit.catalog->initializer_definitions_.size() || !matches_module(unit.catalog->initializer_definitions_[i])) {
                error="source construction initializer differs from its sealed module owner";return {};
            }
        std::unordered_set<std::uint32_t> selected;
        std::vector<const Symbol*> functions,globals;
        for (std::uint32_t local=0;local<unit.functions.size();++local) {
            const auto index=unit.functions[local];
            if (index>=unit.instances->functions.size() || !selected.insert(index).second ||
                unit.callable_placements[index]!=local) {
                error="source construction has invalid named instance placement";return {};
            }
            functions.push_back(unit.instances->functions[index]->definition);
        }
        for (std::uint32_t index=0;index<unit.callable_placements.size();++index)
            if (!selected.contains(index) && unit.callable_placements[index]<CheckedExecutionInstances::external_function_base) {
                error="source construction imports a callable through a local row";return {};
            }
        if (unit.entry_instance && !selected.contains(*unit.entry_instance)) {
            error="source construction entry is not an owned named instance";return {};
        }
        for (std::uint32_t index=0;index<unit.callable_placements.size();++index) {
            const auto token=unit.callable_placements[index];
            if (token<CheckedExecutionInstances::external_function_base) continue;
            const auto row=token-CheckedExecutionInstances::external_function_base;
            if (!unit.references || row>=unit.references->size() ||
                (*unit.references)[row]!=unit.catalog->functions_[index]) {
                error="source construction import changes its concrete callable identity";return {};
            }
        }
        for (std::size_t index=0;index<unit.catalog->external_functions_.size();++index) {
            if (unit.external_offset>UINT32_MAX-index) {
                error="source construction external callable placement overflows";return {};
            }
            const auto row=unit.external_offset+index;
            if (!unit.references || row>=unit.references->size() ||
                (*unit.references)[row]!=unit.catalog->external_functions_[index]) {
                error="source construction import changes its external callable owner";return {};
            }
        }
        selected.clear();
        for (const auto index:unit.initializers) {
            if (index>=unit.instances->global_initializers.size() || !selected.insert(index).second) {
                error="source construction has invalid initializer placement";return {};
            }
            globals.push_back(unit.instances->global_initializers[index]->definition);
        }
        CheckedExpressionCfg::FunctionIdentities external_functions;
        for (const auto& [symbol,row]:unit.catalog->external_placements_) {
            if (row>=unit.catalog->external_functions_.size() || unit.external_offset>UINT32_MAX-row) {
                error="source construction external binding lacks its exact admitted owner";return {};
            }
            external_functions.emplace(symbol,unit.external_offset+row);
        }
        return lower_impl(functions,entry,error,globals,unit.global_aliases,nominals,
            profile,&graph,external_functions.empty()?nullptr:&external_functions,
            std::move(graph_owner),{},unit.identity,&unit);
    }

    // Scopes must come from a fully checked compilation session. Discovery
    // retains imported aliases; the instance collector authenticates their definitions.
    static std::optional<CheckedSourceProgram> lower_checked_sessions(
        std::span<const SemanticAnalyzer* const> sessions, const Symbol& entry, std::string& error) {
        return lower_checked_sessions_impl(sessions, entry, error, false);
    }
private:
    static std::vector<const Symbol*> public_execution_roots(
        std::span<const SemanticAnalyzer* const> sessions,
        std::span<const Symbol* const> candidates) {
        // Export surfaces retain canonical declarations after their hash table
        // transfers to the module. Reexports point at the original declaration.
        std::unordered_set<const ASTDecl*> public_functions;
        std::unordered_set<const ASTDecl*> public_types;
        std::unordered_map<const ASTDecl*, const SemanticAnalyzer*> owners;
        for (const auto* session : sessions) {
            for (const auto& record : session->declarations.entries())
                owners.emplace(record.declaration, session);
            const auto* surface = session->checked_export_surface;
            if (!surface) continue;
            for (std::size_t index = 0; index < surface->symbol_count; ++index) {
                const auto& exported = surface->symbols[index];
                if (!exported.declaration) continue;
                if (exported.is_function) public_functions.insert(exported.declaration);
                if (exported.is_type) public_types.insert(exported.declaration);
            }
        }
        std::unordered_set<const Symbol*> selected;
        for (const auto* declaration : public_functions) {
            const auto owner = owners.find(declaration);
            if (owner == owners.end()) continue; // Authenticated external owner.
            const auto* origin = owner->second->declarations.find(declaration);
            if (!origin || !origin->symbol) continue; // Host capability, no local body.
            const auto* name = origin->symbol->name;
            if (!name) continue;
            // The public binding names an overload set in this exact lexical
            // owner, not functions with the same spelling in other modules.
            for (const auto& record : owner->second->declarations.entries()) {
                const auto* symbol = record.symbol;
                if (symbol && symbol->kind == SYMBOL_FUNCTION && symbol->name &&
                    record.lexical_scope == origin->lexical_scope &&
                    std::string_view(symbol->name) == name)
                    selected.insert(symbol);
            }
        }
        for (const auto* candidate : candidates) {
            if (!candidate || candidate->visibility != Visibility::VISIBILITY_PUBLIC) continue;
            const auto owner = owners.find(candidate->declaration);
            if (owner == owners.end()) continue;
            const auto* record = owner->second->declarations.find(candidate->declaration);
            const auto* enclosing = record ? record->enclosing_declaration : nullptr;
            if (!enclosing) continue;
            if (public_types.contains(enclosing)) {
                selected.insert(candidate);
            } else if (enclosing->type == ASTDeclType::DECL_IMPL) {
                const auto* type_name = enclosing->as.impl.type_name;
                const auto* impl = owner->second->declarations.find(enclosing);
                const auto* binding = type_name && impl && impl->lexical_scope
                    ? symbol_table_lookup_in_scope(impl->lexical_scope, type_name) : nullptr;
                const auto normalized = resolve_checked_source_type(binding ? binding->type : nullptr);
                const auto* type = normalized ? normalized->type : nullptr;
                if (type && type->kind == TypeKind::TYPE_STRUCT &&
                    public_types.contains(type->as.structure.definition_declaration))
                    selected.insert(candidate);
            }
        }
        std::vector<const Symbol*> roots;
        roots.reserve(selected.size());
        for (const auto* candidate : candidates)
            if (selected.contains(candidate)) roots.push_back(candidate);
        return roots;
    }

public:
    struct SourceInventory final {
        std::vector<const Symbol*> functions, globals, global_aliases;
        std::vector<const Symbol*> external_globals;
        std::vector<HostNominal> nominals;
    };
    static std::optional<SourceInventory> discover_admitted_graph(
        const vj::semantic::CheckedCompilationGraph& graph, std::string& error,
        const LoweringProfile* profile = nullptr,
        const CheckedExpressionCfg::FunctionIdentities* external_functions = nullptr) {
        SourceInventory inventory;
        if (!discover_checked_sessions(graph.initialization_sessions(), inventory, error,
                true, profile, &graph, external_functions)) return {};
        return inventory;
    }
private:
    static bool discover_checked_sessions(
        std::span<const SemanticAnalyzer* const> sessions, SourceInventory& inventory,
        std::string& error, bool dependency_ordered, const LoweringProfile* profile,
        const vj::semantic::CheckedCompilationGraph* sources,
        const CheckedExpressionCfg::FunctionIdentities* external_functions) {
        ProfileCursor timing(profile);
        error.clear();
        auto& candidate_functions = inventory.functions;
        std::unordered_set<const ASTDecl*> candidate_declarations;
        for (const auto* session : sessions) {
            if (!session || !session->analysis_complete || session->has_errors ||
                session->config.defer_function_bodies ||
                session->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status != PASS_STATUS_COMPLETED ||
                session->pass_results[SEMANTIC_PASS_VALIDATION].status != PASS_STATUS_COMPLETED) {
                error = "direct source discovery requires complete successful checking sessions";
                return false;
            }
            if (sources && !session->declarations.complete()) {
                error = "direct source admission requires complete declaration checking";
                return false;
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
                    return false;
                }
                if (candidate_declarations.insert(binding->declaration).second)
                    candidate_functions.push_back(binding);
            }
        }
        auto& globals = inventory.globals;
        for (const auto* session : sessions) {
            const auto installed_stdlib = external_functions && session->source_path &&
                (std::string_view(session->source_path).find("/stdlib/std/") != std::string_view::npos ||
                 std::string_view(session->source_path).find("/engine/vj/cpp/product/std/") != std::string_view::npos ||
                 std::string_view(session->source_path).find("/engine/vj/cpp/std/") != std::string_view::npos ||
                 std::string_view(session->source_path).starts_with("std/"));
            if (installed_stdlib) continue;
            const auto* program = session->current_program;
            if (!program || program->stmt_count || (program->decl_count && !program->declarations)) {
                error = "direct source session has unsupported top-level statements"; return false;
            }
            for (size_t index = 0; index < program->decl_count; ++index) {
                const auto* declaration = program->declarations[index];
                if (declaration && declaration->type == ASTDeclType::DECL_EXPORT && declaration->as.export_decl &&
                    declaration->as.export_decl->kind == EXPORT_DECLARATION)
                    declaration = declaration->as.export_decl->as.decl.declaration;
                if (!declaration || declaration->type != ASTDeclType::DECL_VARIABLE) continue;
                const auto* binding = declaration->as.var.checked_binding;
                if (!binding || binding->declaration != declaration) {
                    error = "direct source global declaration lacks canonical checked identity"; return false;
                }
                globals.push_back(binding);
            }
        }
        if (!globals.empty() && sessions.size() != 1 && !dependency_ordered) {
            error = "direct source multi-module initialization ordering is not implemented"; return false;
        }
        auto& global_aliases = inventory.global_aliases;
        for (const auto* session : sessions)
            scope_foreach(session->symbol_table->global_scope, [](Symbol* binding, void* context) {
                if ((binding->flags & SYMBOL_FLAG_IMPORTED) &&
                    (binding->kind == SYMBOL_VARIABLE || binding->kind == SYMBOL_CONSTANT))
                    static_cast<std::vector<const Symbol*>*>(context)->push_back(binding);
            }, &global_aliases);
        auto& nominals = inventory.nominals;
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
            return false;
        }
        return true;
    }

    static std::optional<CheckedSourceProgram> lower_checked_sessions_impl(
        std::span<const SemanticAnalyzer* const> sessions, const Symbol& entry, std::string& error,
        bool dependency_ordered, const LoweringProfile* profile = nullptr,
        const vj::semantic::CheckedCompilationGraph* sources = nullptr,
        const CheckedExpressionCfg::FunctionIdentities* external_functions = nullptr,
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {},
        std::optional<CheckedStorageUnitId> construction_identity = {}) {
        SourceInventory inventory;
        if (!discover_checked_sessions(sessions, inventory, error, dependency_ordered,
                profile, sources, external_functions)) return {};
        const auto& candidate_functions = inventory.functions;
        const auto& globals = inventory.globals;
        const auto& global_aliases = inventory.global_aliases;
        const auto& nominals = inventory.nominals;
        const auto public_roots = public_execution_roots(sessions, candidate_functions);
        return lower_impl(candidate_functions, entry, error, globals, global_aliases, nominals,
            profile, sources, external_functions, std::move(graph_owner), public_roots, construction_identity);
    }
public:
    static std::optional<CheckedSourceProgram> lower(
        std::span<const Symbol* const> functions, const Symbol& entry, std::string& error,
        std::span<const Symbol* const> globals = {},
        std::span<const Symbol* const> global_aliases = {}) {
        return lower_impl(functions, entry, error, globals, global_aliases, {});
    }

    // Canonical publication boundary for independently compiled storage
    // tables. Linking and semantic publication are one transaction: callers
    // cannot expose a partially relocated catalogue to the runtime.
    struct ExecutionOrder final {
        using InitializerVector = std::vector<CheckedFunctionId,
            ComponentCandidateAllocator<CheckedFunctionId>>;
        CheckedFunctionId entry;
        InitializerVector initializers;

        ExecutionOrder() = default;
        ExecutionOrder(CheckedFunctionId selected_entry,
            std::vector<CheckedFunctionId> selected_initializers = {},
            std::shared_ptr<ComponentCandidateMemory> memory = {})
            : entry(selected_entry), initializers(ComponentCandidateAllocator<CheckedFunctionId>{std::move(memory)}) {
            initializers.assign(std::make_move_iterator(selected_initializers.begin()),
                std::make_move_iterator(selected_initializers.end()));
        }

        template<class Allocator>
        ExecutionOrder(CheckedFunctionId selected_entry,
            std::vector<CheckedFunctionId, Allocator> selected_initializers,
            std::shared_ptr<ComponentCandidateMemory> memory)
            : entry(selected_entry), initializers(ComponentCandidateAllocator<CheckedFunctionId>{std::move(memory)}) {
            initializers.assign(std::make_move_iterator(selected_initializers.begin()),
                std::make_move_iterator(selected_initializers.end()));
        }

        [[nodiscard]] bool matches_initializers(std::span<const CheckedFunctionId> rows) const noexcept {
            return initializers.size() == rows.size() &&
                std::equal(initializers.begin(), initializers.end(), rows.begin());
        }
        friend bool operator==(const ExecutionOrder& left, const ExecutionOrder& right) noexcept {
            return left.entry == right.entry && left.matches_initializers(right.initializers);
        }
    };
    struct SourceConstructionPlan final {
        struct PackageConstructionPlan final {
            CheckedPackageId package;
            std::vector<std::uint32_t> units;
            std::vector<CheckedGlobalBinding> global_bindings;
            std::array<std::uint8_t,32> identity{};
        };
        std::shared_ptr<const ConstructionCatalog> catalog;
        std::vector<ConstructionUnit> units;
        // Package ownership is sealed above individual lowering units. The
        // linker may still combine packages into one executable closure, but
        // publication cannot silently omit or duplicate a package's units.
        std::vector<PackageConstructionPlan> packages;
        std::vector<HostNominal> nominals;
        ExecutionOrder order;
    };
    static std::optional<SourceConstructionPlan> plan_admitted_graph(
        const vj::semantic::CheckedCompilationGraph& graph,
        const vj::PackageTypedProduct& product, const Symbol& entry, std::string& error,
        const LoweringProfile* profile = nullptr,
        const CheckedExpressionCfg::FunctionIdentities* external_functions = nullptr,
        std::shared_ptr<const CheckedSourceProgram> external = {});
    static std::shared_ptr<const CheckedSourceProgram> publish_construction(
        const SourceConstructionPlan& plan,
        std::span<const std::shared_ptr<CheckedSourceProgram>> sources,
        std::span<const CheckedProgramTablesLinker::StorageInput> packages,
        const CheckedLinkedProgramMetadata& metadata, std::string& error,
        std::shared_ptr<const std::vector<StorageSource>> storage_sources,
        const LoweringProfile* profile = nullptr,
        std::shared_ptr<const StorageTypePathRelocations> type_path_relocations = {});
    static std::shared_ptr<const CheckedSourceProgram> publish_linked_storage(
        std::span<const CheckedProgramTablesLinker::StorageInput> packages,
        const CheckedLinkedProgramMetadata& metadata, std::string& error,
        const LoweringProfile* profile = nullptr,
        PublicationTier tier = PublicationTier::Baseline,
        std::shared_ptr<const std::vector<StorageSource>> storage_sources = {},
        const ExecutionOrder* execution_order = nullptr,
        std::shared_ptr<const CheckedModuleInitializationBinding> initialization = {},
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
        std::shared_ptr<const StorageTypePathRelocations> type_path_relocations = {}) {
        auto* scratch = candidate_memory
            ? static_cast<std::pmr::memory_resource*>(candidate_memory.get())
            : std::pmr::get_default_resource();
        if (metadata.module_initialization()) {
            if (initialization && initialization!=metadata.module_initialization()) {
                error="linked publication cannot replace retained initialization authority";return {};
            }
            initialization=metadata.module_initialization();
        }
        if (storage_sources) for (const auto& source:*storage_sources) {
            if (source.program && source.program->module_initialization() &&
                (!initialization || !initialization->includes(*source.program->module_initialization(),error) ||
                 !source.layout || source.layout->module_initialization()!=source.program->module_initialization())) {
                error="retained program cannot discard its module initialization authority";return {};
            }
        }
        if (initialization) {
            if (!initialization->matches_metadata(metadata,error,scratch)) return {};
            const auto& graph=initialization->graph();
            const auto schedule=graph.schedule(initialization->root(),error);
            if (!schedule || !execution_order || execution_order->entry!=initialization->entry() ||
                !execution_order->matches_initializers(std::span<const CheckedFunctionId>{*schedule})) {
                if (error.empty()) error="linked execution order differs from its storage-bound module graph";
                return {};
            }
        }
        // Retained graph capabilities authenticate complete membership even
        // when their selected root tables omit dormant initializers. Raw inputs
        // still establish membership from their actual initializer rows.
        std::pmr::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> initializer_authority{scratch};
        if (initialization) {
            const auto add=[&](const CheckedFunctionId& id) {
                if (!metadata.contains_body(id) || !initializer_authority.insert(id).second) {
                    error="linked inputs duplicate or lose initializer ownership";return false;
                }
                return true;
            };
            for (const auto& input:packages) {
                const StorageSource* retained=nullptr;
                if (storage_sources) for (const auto& source:*storage_sources)
                    if (source.program && &source.program->owned_tables()==input.tables) {retained=&source;break;}
                if (retained && retained->program->module_initialization()) {
                    for (const auto& row:retained->program->module_initialization()->graph().modules())
                        for (const auto& id:row.initializers) if (!add(id)) return {};
                } else {
                    if (!input.tables) {error="linked initializer input has no tables";return {};}
                    for (const auto row:input.tables->initializers_)
                        if (row>=input.function_identities.size() || !add(input.function_identities[row])) {
                            if (error.empty()) error="linked initializer exceeds its defining input";
                            return {};
                        }
                }
            }
            // Graph admission guarantees unique initializer identities. Compare
            // membership and cardinality without allocating a second owner set.
            std::size_t observed_initializers=0;
            for (const auto& row:initialization->graph().modules())
                for (const auto& id:row.initializers) {
                    if (!initializer_authority.contains(id)) {
                        error="linked graph changes admitted initializer membership";return {};
                    }
                    ++observed_initializers;
                }
            if (observed_initializers!=initializer_authority.size()) {
                error="linked graph omits admitted initializer membership";return {};
            }
        }
        ProfileCursor timing(profile);
        std::pmr::vector<CheckedProgramTablesLinker::StorageInput> linker_packages{scratch};
        linker_packages.assign(packages.begin(), packages.end());
        std::pmr::vector<const CheckedSourceProgram*> owner_pointers{scratch};
        std::pmr::vector<StorageSource> ordered_storage_sources{scratch};
        std::span<const StorageSource> storage_sources_view;
        const bool has_storage_sources = storage_sources != nullptr;
        if (has_storage_sources) storage_sources_view = *storage_sources;
        if (storage_sources) {
            owner_pointers.reserve(storage_sources->size());
            for (const auto& source : *storage_sources) {
                if (!source.program) continue;
                const auto* tables = &source.program->owned_tables();
                if (std::any_of(linker_packages.begin(), linker_packages.end(),
                        [tables](const auto& package) { return package.tables == tables; }))
                    owner_pointers.push_back(source.program.get());
            }
        }
        if (storage_sources) {
            if (storage_sources->size() != packages.size()) { error = "retained storage input count differs"; return {}; }
            ordered_storage_sources.reserve(packages.size());
            for (const auto& input : packages) {
                const auto found = std::find_if(storage_sources_view.begin(),storage_sources_view.end(),
                    [&](const auto& source) { return source.program && &source.program->owned_tables()==input.tables; });
                if (found==storage_sources_view.end() || !found->layout ||
                    !std::equal(input.function_identities.begin(),input.function_identities.end(),
                        found->layout->body_order().begin(),found->layout->body_order().end())) {
                    error = "retained storage binding rows differ from the linker input"; return {};
                }
                ordered_storage_sources.push_back(*found);
            }
            storage_sources_view = ordered_storage_sources;
        }
        // Normalization may drop intermediate output owners. Original inputs
        // must survive every borrowed lock, table and metadata row in this transaction.
        [[maybe_unused]] const auto input_lifetimes=storage_sources;
        PublicationSet publication(std::move(owner_pointers), scratch);
        FunctionRows precomputed_functions{ComponentCandidateAllocator<Function>{candidate_memory}};
        CheckedTypeTransferResult precomputed_types{candidate_memory};
        // A raw pair of certificate pointers is not a capability.  Only skip
        // the package-body verifier when every pointer is exactly the
        // immutable owner supplied in storage_sources.  Otherwise the linker
        // receives no precomputed certificates and the conservative full
        // admission path remains active.
        bool has_package_certificates = !packages.empty() && has_storage_sources;
        if (has_package_certificates) {
            for (auto& package : linker_packages) {
                const auto found = std::find_if(storage_sources_view.begin(), storage_sources_view.end(),
                    [&](const StorageSource& source) { return source.program && &source.program->owned_tables() == package.tables; });
                has_package_certificates = has_package_certificates && found != storage_sources_view.end() &&
                    package.tables &&
                    found->program && found->program->body_owner_complete() &&
                    found->program->admitted_storage_types().size() == package.tables->functions_.size() &&
                    found->program->admitted_types().values.size() == package.tables->functions_.size() &&
                    found->program->admitted_types().locals.size() == package.tables->functions_.size() &&
                    package.tables == &found->program->owned_tables() &&
                    package.admitted_storage_types == &found->program->admitted_storage_types() &&
                    package.admitted_types == &found->program->admitted_types();
            }
        }
        if (!has_package_certificates) {
            for (auto& package : linker_packages) {
                package.admitted_storage_types = nullptr;
                package.admitted_types = nullptr;
            }
        }
        auto type_remaps = has_storage_sources
            ? component_candidate_make_shared<StorageTypeRemaps>(candidate_memory,
                ComponentCandidateAllocator<CheckedTypeGraphRemapRow>{candidate_memory})
            : nullptr;
        CheckedProgramTablesLinker::CandidateGlobalMaps global_maps{
            ComponentCandidateAllocator<CheckedProgramTablesLinker::CandidateGlobalMap>{candidate_memory}};
        auto linked = CheckedProgramTablesLinker::link_closure(linker_packages, metadata, error,
            has_package_certificates ? &precomputed_functions : nullptr,
            has_package_certificates ? &precomputed_types : nullptr, type_remaps.get(), &global_maps,
            candidate_memory);
        StorageRelocationBases staged_bases{
            ComponentCandidateAllocator<CheckedProgramTablesLinker::FunctionRelocationBases>{candidate_memory}};
        StorageSources normalized_storage_sources{
            ComponentCandidateAllocator<StorageSource>{candidate_memory}};
        bool storage_sources_normalized = false;
        if (linked && has_storage_sources) {
            StorageRelocationBases staged{
                ComponentCandidateAllocator<CheckedProgramTablesLinker::FunctionRelocationBases>{candidate_memory}};
            staged.reserve(packages.size()); CheckedProgramTablesLinker::FunctionRelocationBases base;
            for (std::size_t index = 0; index < packages.size(); ++index) {
                const auto& input = packages[index];
                auto placement = base;
                if (index >= global_maps.size() || global_maps[index].size() != input.tables->globals_.size()) {
                    error = "retained storage has incomplete global placement facts"; return {};
                }
                placement.global_map = component_candidate_make_shared<
                    CheckedProgramTablesLinker::CandidateGlobalMap>(candidate_memory,
                    std::move(global_maps[index]));
                staged.push_back(std::move(placement));
                base.function+=static_cast<std::uint32_t>(input.tables->functions_.size());
                base.global+=static_cast<std::uint32_t>(input.tables->globals_.size());
                base.capture+=static_cast<std::uint32_t>(input.tables->captures_.size());
                base.literal+=input.tables->literals_.strings().size();
            }
            if (std::all_of(storage_sources_view.begin(),storage_sources_view.end(),[](const auto& source) {
                    return source.program->storage_sources_.empty();
                })) {
                staged_bases=std::move(staged);
            } else {
                // Canonical tables were linked from the authenticated inputs.
                // Normalize only compiler provenance, never link their tables again.
                StorageSources leaves{
                    ComponentCandidateAllocator<StorageSource>{candidate_memory}};
                StorageRelocationBases leaf_bases{
                    ComponentCandidateAllocator<CheckedProgramTablesLinker::FunctionRelocationBases>{candidate_memory}};
                auto leaf_remaps=component_candidate_make_shared<StorageTypeRemaps>(candidate_memory,
                    ComponentCandidateAllocator<CheckedTypeGraphRemapRow>{candidate_memory});
                const auto compose_bases=[&](const auto& parent,const auto& child,
                                             auto& result) {
                    if (child.function>UINT32_MAX-parent.function ||
                        child.capture>UINT32_MAX-parent.capture ||
                        child.literal>SIZE_MAX-parent.literal) {
                        error="nested storage placement overflow"; return false;
                    }
                    result.function=parent.function+child.function;
                    if (parent.global_map && child.global_map) {
                        auto map = component_candidate_make_shared<
                            CheckedProgramTablesLinker::CandidateGlobalMap>(candidate_memory,
                            ComponentCandidateAllocator<std::uint32_t>{candidate_memory});
                        map->reserve(child.global_map->size());
                        for (const auto local : *child.global_map) {
                            if (local >= parent.global_map->size()) {
                                error = "nested global placement exceeds its parent binding map"; return false;
                            }
                            map->push_back((*parent.global_map)[local]);
                        }
                        result.global_map = std::move(map);
                    } else {
                        error = "nested storage requires exact retained global binding maps"; return false;
                    }
                    result.capture=parent.capture+child.capture;
                    result.literal=parent.literal+child.literal;
                    return true;
                };
                for (std::size_t input=0;input<storage_sources_view.size();++input) {
                    const auto& source=storage_sources_view[input];
                    const auto& owner=*source.program;
                    const auto& parent_map=(*type_remaps)[input];
                    if (owner.storage_sources_.empty()) {
                        leaves.push_back(source); leaf_bases.push_back(staged[input]);
                        CheckedTypeGraphRemapRow retained_remap(
                            (*type_remaps)[input].begin(), (*type_remaps)[input].end(),
                            ComponentCandidateAllocator<std::uint32_t>{candidate_memory});
                        leaf_remaps->push_back(std::move(retained_remap));
                        continue;
                    }
                    if (owner.storage_bases_.size()!=owner.storage_sources_.size() ||
                        !owner.storage_type_remaps_ ||
                        owner.storage_type_remaps_->size()!=owner.storage_sources_.size()) {
                        error="nested storage has incomplete published provenance"; return {};
                    }
                    for (std::size_t child=0;child<owner.storage_sources_.size();++child) {
                        const auto& leaf=owner.storage_sources_[child];
                        if (!leaf.program || !leaf.program->storage_sources_.empty()) {
                            error="nested storage leaf is not normalized"; return {};
                        }
                        CheckedProgramTablesLinker::FunctionRelocationBases combined;
                        if (!compose_bases(staged[input],owner.storage_bases_[child],combined)) return {};
                        CheckedTypeGraphRemapRow composed{
                            ComponentCandidateAllocator<std::uint32_t>{candidate_memory}};
                        const auto& child_map=(*owner.storage_type_remaps_)[child];
                        composed.reserve(child_map.size());
                        for (const auto raw : child_map) {
                            if (raw>=parent_map.size()) {
                                error="nested storage type relocation exceeds its input graph"; return {};
                            }
                            composed.push_back(parent_map[raw]);
                        }
                        leaves.push_back(leaf); leaf_bases.push_back(combined);
                        leaf_remaps->push_back(std::move(composed));
                    }
                }
                staged_bases=std::move(leaf_bases);
                normalized_storage_sources=std::move(leaves);
                storage_sources_normalized = true;
                type_remaps=std::move(leaf_remaps);
            }
        }
        publication.release();
        if (!linked) return {};
        timing.finish("cpp.admission.link-closure");
        if (has_package_certificates) timing.finish("cpp.admission.relocated-certificates");
        if (packages.empty()) {
            error = "linked package publication requires at least one package";
            return {};
        }
        auto mutable_metadata = component_candidate_make_shared<CheckedLinkedProgramMetadata>(
            candidate_memory, candidate_memory);
        mutable_metadata->module_initialization_=initialization;
        std::pmr::vector<CheckedFunctionId> binding_order{scratch};
        binding_order.reserve(linked->functions_.size());
        for (const auto& input : packages)
            binding_order.insert(binding_order.end(), input.function_identities.begin(), input.function_identities.end());
        std::pmr::unordered_map<CheckedFunctionId,std::uint32_t,CheckedFunctionIdHash> slots{scratch};
        slots.reserve(binding_order.size());
        for (std::uint32_t slot=0;slot<binding_order.size();++slot)
            slots.emplace(binding_order[slot],slot);
        if (execution_order) {
            const auto entry=slots.find(execution_order->entry);
            if (entry==slots.end()) {error="linked execution entry has no owned callable";return {};}
            std::pmr::unordered_set<std::uint32_t> available{scratch};
            available.insert(linked->initializers_.begin(), linked->initializers_.end());
            if (initialization) {
                available.clear();
                for (std::uint32_t row=0;row<binding_order.size();++row)
                    if (initializer_authority.contains(binding_order[row])) available.insert(row);
            }
            CheckedProgramTables::CandidateVector<std::uint32_t> schedule;
            for (const auto& id:execution_order->initializers) {
                const auto found=slots.find(id);
                if (found==slots.end() || available.erase(found->second)!=1) {
                    error="linked initializer schedule changes its owned declaration set";return {};
                }
                schedule.push_back(found->second);
            }
            if (!available.empty() && !initialization) {error="linked initializer schedule omits an owned declaration";return {};}
            linked->entry_=entry->second;
            linked->initializers_ = std::move(schedule);
        }
        const auto primary = metadata.primary_package();
        if (!primary || linked->entry_ >= binding_order.size() ||
            binding_order[linked->entry_].package != *primary) {
            error = "linked storage entry requires an explicit matching primary package";
            return {};
        }
        const auto primary_count = std::count_if(binding_order.begin(), binding_order.end(),
            [&](const auto& id) { return id.package == *primary; });
        if (metadata.primary_function_count() != primary_count) {
            error = "linked storage primary count differs from its logical body set";
            return {};
        }
        for (const auto& package : metadata.packages())
            if (!mutable_metadata->add_package(package,error)) return {};
        for (const auto& owner : metadata.module_owners())
            if (!mutable_metadata->add_module_owner(owner,error)) return {};
        for (const auto& id:binding_order)
            if (!mutable_metadata->add_body(id,error)) return {};
        mutable_metadata->set_primary_package(*primary,metadata.primary_function_count());
        for (const auto& item : metadata.exports())
            if (!mutable_metadata->add_export(item,error)) return {};
        for (auto reference : metadata.relocations()) {
            reference.signature_word = linked->function_signatures_[slots.at(reference.target)];
            if (!mutable_metadata->add_relocation(reference,error)) return {};
        }
        auto metadata_owner = std::move(mutable_metadata);
        const auto retained_storage_span = storage_sources_normalized
            ? std::span<const StorageSource>{normalized_storage_sources.data(), normalized_storage_sources.size()}
            : (!storage_sources_view.empty()
                ? storage_sources_view
                : std::span<const StorageSource>{});
        auto published = publish_tables_internal(std::move(*linked), error, profile, tier,
            has_package_certificates ? &precomputed_types : nullptr,
            has_package_certificates ? &precomputed_functions : nullptr,
            {}, {}, {}, std::move(metadata_owner),
            retained_storage_span,
            {}, {}, {}, {},
            std::span<const CheckedProgramTablesLinker::FunctionRelocationBases>{
                staged_bases.data(), staged_bases.size()},
            std::move(type_remaps), {}, scratch, candidate_memory);
        if (published) published->storage_type_path_relocations_ = std::move(type_path_relocations);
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
        std::shared_ptr<const vj::semantic::CheckedCompilationGraph> graph_owner = {},
        std::span<const Symbol* const> public_roots = {},
        std::optional<CheckedStorageUnitId> construction_identity = {},
        const ConstructionUnit* unit = nullptr) {
        ProfileCursor timing(profile);
        error.clear();
        if ((!unit && functions.empty()) || functions.size() > UINT32_MAX) {
            error = "direct source program requires a bounded checked function graph";
            return std::nullopt;
        }
        auto instances = unit ? unit->instances : std::make_shared<CheckedExecutionInstances>(sources,
            CheckedExecutionInstances::Profile{
                profile ? profile->event : nullptr,
                profile ? profile->context : nullptr,
                profile ? profile->counter : nullptr});
        const auto collect_started = std::chrono::steady_clock::now();
        if (!unit && !instances->collect(functions, entry, globals, external_functions,
                                public_roots)) {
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
        if (construction_identity && !construction_identity->valid()) {
            error = "source construction requires a nonzero sealed generation"; return std::nullopt;
        }
        std::vector<std::uint32_t> named_indices,initializer_indices;
        if (unit) {named_indices=unit->functions;initializer_indices=unit->initializers;}
        else {
            for (std::uint32_t i=0;i<instances->functions.size();++i) named_indices.push_back(i);
            for (std::uint32_t i=0;i<instances->global_initializers.size();++i) initializer_indices.push_back(i);
        }
        std::vector<const Symbol*> all_globals(globals.begin(),globals.end());
        if (unit) all_globals.insert(all_globals.end(),unit->imported_globals.begin(),unit->imported_globals.end());
        CheckedSourceProgram result;
        result.construction_identity_ = construction_identity;
        if (unit) result.module_owner_=unit->module_owner;
        if (unit && unit->references)
            result.construction_references_=std::make_shared<const std::vector<CheckedFunctionId>>(*unit->references);
        result.source_global_origins_.reserve(all_globals.size());
        if (graph_owner)
            result.compilation_graph_ = std::move(graph_owner);
        // The deferred body owner is required for every source publication,
        // including the direct API. It must not depend on a compilation-graph
        // wrapper being present: request-time lowering owns the same immutable
        // checked instances and maps in both entry paths.
        result.lowering_instances_ = instances;
        result.owned_.entry_ = unit ? UINT32_MAX : instances->entry;
        if (unit && unit->entry_instance)
            result.owned_.entry_=static_cast<std::uint32_t>(std::find(named_indices.begin(),named_indices.end(),
                *unit->entry_instance)-named_indices.begin());
        CheckedExpressionCfg::FunctionIdentities function_identities;
        CheckedExpressionCfg::FunctionInstances function_instances;
        CheckedExpressionCfg::InstanceSignatures instance_signatures;
        function_identities.reserve(instances->functions.size() +
            (external_functions ? external_functions->size() : 0));
        function_instances.reserve(instances->functions.size());
        instance_signatures.reserve(instances->functions.size());
        for (std::size_t index = 0; index < instances->functions.size(); ++index) {
            const auto identity = unit ? unit->callable_placements[index] : static_cast<std::uint32_t>(index);
            const auto& instance = instances->functions[index];
            function_identities.emplace(instance->definition, identity);
            function_instances[instance->definition].push_back(identity);
            instance_signatures.emplace(identity, instance->signature);
        }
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
        for (const auto index : named_indices) {
            const auto& instance=instances->functions[index];
            signatures.push_back(instance->signature);
            // A phantom argument need not occur in the executable signature
            // or body roots, but still distinguishes concrete construction.
            for (const auto& argument : instance->arguments) signatures.push_back(argument.value);
            const auto typed = instances->typed_body_for(&instance->definition->declaration->as.func, error);
            if (!typed) return std::nullopt;
            for (const auto& formal : typed->function_entry.formals) {
                const auto* type = instance->types->resolve(formal.type);
                if (!type) { error = "direct source formal instance resolution failed"; return std::nullopt; }
                signatures.push_back(type);
            }
        }
        for (const auto index : instances->interface_method_instances()) {
            if (index >= instances->functions.size()) {
                error = "direct source interface method instance is outside the checked function graph";
                return std::nullopt;
            }
            signatures.push_back(instances->functions[index]->signature);
        }
        CheckedExpressionCfg::GlobalIdentities global_ids;
        for (const auto* global : all_globals) {
            if (!global || !global->type || !global->declaration || global->declaration->type != ASTDeclType::DECL_VARIABLE ||
                (global->kind != SYMBOL_VARIABLE && global->kind != SYMBOL_CONSTANT) ||
                global_ids.contains(global) || global_ids.size() >= UINT32_MAX) {
                error = "direct source globals require unique checked declaration identities"; return std::nullopt;
            }
            global_ids.emplace(global, static_cast<uint32_t>(result.source_global_origins_.size()));
            result.source_global_origins_.insert(result.source_global_origins_.end(),
                1 + CheckedExpressionCfg::global_default_count(global->type), global);
            signatures.push_back(global->type);
        }
        for (const auto* alias : global_aliases) {
            const auto found = std::find_if(all_globals.begin(), all_globals.end(), [&](const Symbol* global) {
                return alias && alias->declaration && alias->declaration == global->declaration;
            });
            if (found == all_globals.end() || !type_equal(alias->type, (*found)->type)) {
                error = "direct source global alias lacks a matching definition identity"; return std::nullopt;
            }
            global_ids.emplace(alias, global_ids.at(*found));
        }
        timing.finish("cpp.lowering.identities");
        std::vector<LoweringContext::LambdaDescriptor> lambda_bodies;
        std::vector<CheckedExpressionCfg::LambdaIdentities> function_lambdas(instances->functions.size());
        CheckedExpressionCfg::LambdaIdentities global_lambdas;
        std::unordered_map<uint32_t, const Type*> host_signatures;
        bool needs_dynamic_object = false;
        bool needs_dynamic_call = false;
        std::vector<const Type*> variadic_any_rest_types;
        const auto is_variadic_any_signature = [](const Type* candidate) {
            const auto* signature = candidate
                ? type_resolve(const_cast<Type*>(candidate)) : nullptr;
            if (!signature || signature->kind != TypeKind::TYPE_FUNCTION ||
                !signature->as.function.is_variadic || signature->as.function.param_count == 0 ||
                !signature->as.function.param_types) return false;
            const auto* rest = type_resolve(const_cast<Type*>(
                signature->as.function.param_types[signature->as.function.param_count - 1]));
            return rest && rest->kind == TypeKind::TYPE_ANY;
        };
        const auto consume_discovery = [&](const CheckedBodyDiscovery& discovery,
                                            CheckedInstanceTypeView& types,
                                            CheckedExpressionCfg::LambdaIdentities& lambdas,
                                            std::size_t owner, bool global, std::shared_ptr<const CheckedTypedBody> body_owner) {
            signatures.insert(signatures.end(), discovery.roots.begin(), discovery.roots.end());
            if (body_owner && !needs_dynamic_object) {
                needs_dynamic_object = std::any_of(body_owner->expression_structures.begin(),
                    body_owner->expression_structures.end(), [](const auto& expression) {
                        const auto* type = expression.checked_type
                            ? type_resolve(const_cast<Type*>(expression.checked_type)) : nullptr;
                        return expression.kind == ASTExprType::EXPR_OBJECT ||
                            (type && type->kind == TypeKind::TYPE_OBJECT);
                    });
            }
            if (body_owner) {
                for (const auto& expression : body_owner->expression_structures) {
                    if (expression.kind != ASTExprType::EXPR_CALL) continue;
                    const Type* signature = expression.call_signature;
                    if (!signature && expression.call_has_callee_operand && !expression.operand_expression_indices.empty()) {
                        const auto operand = expression.operand_expression_indices.front();
                        if (operand < body_owner->expressions.size()) {
                            const auto* callee = type_resolve(const_cast<Type*>(body_owner->expressions[operand].type));
                            if (callee && callee->kind == TypeKind::TYPE_ANY) needs_dynamic_call = true;
                        }
                    }
                    if (!is_variadic_any_signature(signature) && expression.call_target)
                        signature = expression.call_target->type;
                    if (!is_variadic_any_signature(signature) && expression.call_variant)
                        signature = expression.call_variant->type;
                    if (!is_variadic_any_signature(signature)) continue;
                    signatures.push_back(signature);
                    const auto* function = type_resolve(const_cast<Type*>(signature));
                    const auto* rest = type_resolve(const_cast<Type*>(
                        function->as.function.param_types[function->as.function.param_count - 1]));
                    variadic_any_rest_types.push_back(rest);
                }
            }
            for (const auto& [identity, signature] : discovery.host_signatures) {
                const auto [found, inserted] = host_signatures.emplace(identity, signature);
                if (!inserted && !type_equal(found->second, signature)) {
                    error = "direct source host instances disagree on the checked signature"; return false;
                }
            }
            for (const auto& lambda : discovery.lambda_bodies) {
                if (named_indices.size() + lambda_bodies.size() >= UINT32_MAX) {
                    error = "direct source lambda instance table exceeds ABI limits"; return false;
                }
                lambdas.emplace(lambda.body, static_cast<uint32_t>(named_indices.size() + lambda_bodies.size()));
                if (!body_owner || lambda.body.owner != body_owner.get() ||
                    lambda.body.expression >= body_owner->expression_structure_indices.size()) {
                    error = "discovered lambda lacks its retained checked structure"; return false;
                }
                const auto structure = body_owner->expression_structure_indices[lambda.body.expression];
                if (structure >= body_owner->expression_structures.size() ||
                    body_owner->expression_structures[structure].kind != ASTExprType::EXPR_LAMBDA) {
                    error = "discovered lambda has an invalid checked structure"; return false;
                }
                lambda_bodies.push_back({lambda.body, &types, UINT32_MAX, owner, global,
                    body_owner, structure, lambda.source_offset});
            }
            return true;
        };
        const auto discovery_started = std::chrono::steady_clock::now();
        for (const auto index : named_indices) {
            auto& instance = *instances->functions[index];
            const auto body_owner = instances->typed_body_for(&instance.definition->declaration->as.func, error);
            if (!body_owner || !consume_discovery(instance.body_discovery, *instance.types,
                                   function_lambdas[index], index, false, body_owner)) return std::nullopt;
            // The finalized body roots already close over every executable
            // aggregate. Substitution memoization also contains declaration
            // templates and is not an execution-root publication contract.
        }
        for (const auto index : initializer_indices) {
            auto& initializer=*instances->global_initializers[index];
            if (!consume_discovery(initializer.discovery, initializer.types,
                                   global_lambdas, index, true, initializer.body)) return std::nullopt;
        }

        if (profile && profile->event)
            profile->event(profile->context, "cpp.lowering.discovery-publication",
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - discovery_started).count());
        auto lowering_context = std::make_shared<LoweringContext>();
        if (sources) {
            const auto module_nodes = sources->nodes();
            for (const auto& declaration : sources->declarations()) {
                const auto* node_owner = declaration.owner < module_nodes.size()
                    ? module_nodes[declaration.owner].analyzer : nullptr;
                const auto* item = declaration.declaration;
                if (!node_owner || !node_owner->source_path || !item ||
                    item->type != ASTDeclType::DECL_FUNCTION || !item->as.func.name ||
                    std::string_view(item->as.func.name, item->as.func.name_length) != "externalCompletion")
                    continue;
                const std::string_view module_path(node_owner->source_path);
                if (module_path.ends_with("/std/eventLoop.vj") ||
                    module_path.ends_with("\\std\\eventLoop.vj"))
                    lowering_context->external_completion_declarations.insert(item);
            }
        }
        auto& initializer_signature = lowering_context->generated_types.initializer_signature;
        if (!globals.empty()) signatures.push_back(&initializer_signature);
        // Lowering creates loop counters and comparison results even when the
        // source declarations/expressions do not mention these builtin types.
        signatures.push_back(&lowering_context->generated_types.integer);
        signatures.push_back(&lowering_context->generated_types.boolean);
        if (needs_dynamic_object || needs_dynamic_call) {
            signatures.push_back(&lowering_context->generated_types.dynamic_any);
            signatures.push_back(&lowering_context->generated_types.dynamic_array);
        }
        if (needs_dynamic_object || needs_dynamic_call)
            signatures.push_back(&lowering_context->generated_types.dynamic_null);
        if (needs_dynamic_object) {
            signatures.push_back(&lowering_context->generated_types.dynamic_float);
            signatures.push_back(&lowering_context->generated_types.dynamic_string);
        }
        for (const auto identity : {VJCompilerHostIdentity::JsonLegacyParseValue,
                                    VJCompilerHostIdentity::JsonObjectGetValue,
                                    VJCompilerHostIdentity::JsonArrayGetValue,
                                    VJCompilerHostIdentity::JsonGetValuePath,
                                    VJCompilerHostIdentity::JsonArrayCreate}) {
            if (!host_signatures.contains(static_cast<std::uint32_t>(identity))) continue;
            signatures.push_back(&lowering_context->generated_types.dynamic_array);
            signatures.push_back(&lowering_context->generated_types.dynamic_null);
            signatures.push_back(&lowering_context->generated_types.dynamic_float);
            signatures.push_back(&lowering_context->generated_types.dynamic_string);
            for (const auto& nominal : nominals)
                if (nominal.identity == VJCompilerHostType::JsonObject)
                    signatures.push_back(nominal.type);
            break;
        }
        std::unordered_set<const Type*> published_variadic_any_rests;
        for (const auto* rest : variadic_any_rest_types) {
            if (!rest || !published_variadic_any_rests.insert(rest).second) continue;
            const bool has_source_array = std::any_of(signatures.begin(), signatures.end(), [&](const Type* candidate) {
                const auto* array = candidate ? type_resolve(const_cast<Type*>(candidate)) : nullptr;
                if (!array || type_is_nullable(array) || array->kind != TypeKind::TYPE_ARRAY ||
                    array->as.array.size >= 0 ||
                    !array->as.array.element_type) return false;
                return type_resolve(array->as.array.element_type) == rest;
            });
            if (has_source_array) continue;
            auto array = std::make_unique<Type>();
            array->kind = TypeKind::TYPE_ARRAY;
            array->as.array.element_type = const_cast<Type*>(rest);
            array->as.array.size = -1;
            signatures.push_back(array.get());
            lowering_context->generated_variadic_arrays.push_back(std::move(array));
        }
        timing.finish("cpp.lowering.body-type-discovery");
        std::unordered_map<const Type*, uint32_t> type_ids;
        std::vector<SourceNominalOrigin> origins;
        auto types = CheckedTypeGraph::capture_source(signatures, error, &type_ids,
            sources ? &origins : nullptr,sources);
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
        if (needs_dynamic_object && !types->ensure_dynamic_object(error)) return std::nullopt;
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
        // These maps are immutable publication inputs for the remainder of
        // this construction unit. Reserve them from the captured graph size
        // before populating identity/layout bindings to avoid repeated hash
        // table growth on the source-cold path.
        type_identities.reserve(type_ids.size());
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
        // Interface tables store executable function values. Their type root
        // must be the same captured signature identity published for the
        // corresponding function instance, even when the source declaration
        // and instantiated signature are equivalent but separately allocated.
        for (const auto index : named_indices) {
            const auto& instance = *instances->functions[index];
            const auto* declared = instance.definition ? instance.definition->type : nullptr;
            if (!instance.arguments.empty() || !declared || declared->kind != TypeKind::TYPE_FUNCTION ||
                declared->as.function.type_param_count != 0) continue;
            const auto signature = type_ids.find(instance.signature);
            if (signature == type_ids.end()) continue;
            const auto identity = result.owned_.checked_types_.identity(signature->second);
            if (!identity) {
                error = "direct source executable function signature has no checked type identity";
                return std::nullopt;
            }
            type_identities.insert_or_assign(declared, *identity);
        }
        CheckedExpressionCfg::RecordLayouts record_layouts;
        record_layouts.reserve(type_ids.size());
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
            CheckedProgramTables::append_candidate_string(result.owned_.function_names_, name);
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
        lowering_context->instances = instances;
        lowering_context->named_instances = named_indices;
        lowering_context->function_identities = std::move(function_identities);
        lowering_context->function_instances = std::move(function_instances);
        lowering_context->instance_signatures = std::move(instance_signatures);
        lowering_context->global_identities = std::move(global_ids);
        lowering_context->host_types = std::move(host_types);
        lowering_context->type_identities = std::move(type_identities);
        lowering_context->record_layouts = std::move(record_layouts);
        lowering_context->variant_payloads = std::move(variant_payloads);
        lowering_context->function_lambdas = std::move(function_lambdas);
        lowering_context->global_lambdas = std::move(global_lambdas);
        lowering_context->lambdas.reserve(lambda_bodies.size());
        for (const auto& lambda : lambda_bodies) {
            const auto* identities = lambda.global ? &lowering_context->global_lambdas
                : (lambda.owner < lowering_context->function_lambdas.size()
                    ? &lowering_context->function_lambdas[lambda.owner] : nullptr);
            if (!identities) { error = "deferred lambda has no retained function identity owner"; return std::nullopt; }
            const auto found = identities->find(lambda.body);
            if (found == identities->end()) {
                error = "deferred lambda identity disappeared before publication";
                return std::nullopt;
            }
            lowering_context->lambdas.push_back(lambda);
            lowering_context->lambdas.back().identity = found->second;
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
        result.owned_.functions_.reserve(named_indices.size() + lambda_bodies.size());
        // Publish only an authenticated lazy declaration for source-owned
        // functions. Semantic checking and instance collection already proved
        // the complete transitive graph; executable CFG is materialized by the
        // source-owned deferred provider when a function first crosses an
        // execution boundary. This is the same separation used by mature
        // runtimes between module admission and function compilation.
        for (const auto index : named_indices) {
            auto& instance = *instances->functions[index];
            const auto* symbol = instance.definition;
            const auto typed = instances->typed_body_for(&symbol->declaration->as.func, error);
            if (!typed) return std::nullopt;
            const auto& entry = typed->function_entry;
            if (!entry.published || entry.formals.size() != instance.signature->as.function.param_count) {
                error = "lazy function entry disagrees with its checked signature"; return std::nullopt;
            }
            result.source_function_origins_.push_back({symbol->declaration, SourceFunctionOrigin::Kind::Instance, symbol, !instance.arguments.empty(), {}, SIZE_MAX, UINT32_MAX});
            auto& origin=result.source_function_origins_.back();
            for (const auto& argument : instance.arguments) {
                const auto node=type_ids.find(argument.value);
                const auto word=node==type_ids.end()?std::nullopt:result.owned_.checked_types_.identity(node->second);
                if (!word) {error="source instance argument lacks a canonical construction root";return std::nullopt;}
                origin.argument_types.push_back(*word);
            }
            auto& lazy = result.owned_.functions_.emplace_back();
            lazy.descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
            lazy.descriptor.asynchronous = entry.is_async ? 1U : 0U;
            const auto parameter_count = entry.formals.size();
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
            if (entry.is_async && completion && completion->kind == TypeKind::TYPE_TASK)
                completion = completion->as.task.result_type;
            const auto result_scalar = completion
                ? CheckedExpressionCfg::storage_type(
                    instance.types->resolve(completion), &lowering_context->record_layouts)
                : std::nullopt;
            if (!result_scalar) {
                error = "direct source lazy function lacks an admitted result storage identity";
                error += " [function=" + qualify_function_name(symbol) + ", type=";
                char type_name[512]{};
                type_to_string(const_cast<Type*>(completion), type_name, sizeof(type_name));
                error += type_name;
                error += "]";
                return std::nullopt;
            }
            lazy.descriptor.result_type = *result_scalar;
            std::string published_name = qualify_function_name(symbol);
            if (!publish_signature(instance.signature, std::move(published_name), entry.is_async)) {
                error = "direct source function lacks an owned instance signature identity";
                return std::nullopt;
            }
        }
        timing.finish("cpp.lowering.function-declarations");
        // Lambdas use the same lazy executable-body contract as named
        // functions. Publish the checked environment prefix now so a complete
        // parent can refer to a still-lazy target. Executable CFG/SSA lowering
        // remains deferred; the ordered capture facts already belong to the
        // checked source generation.
        for (const auto& lambda : lambda_bodies) {
            const auto* entry = lambda.checked_entry();
            if (!entry || !lambda.types) {
                error = "direct source lambda lacks its retained checked entry"; return std::nullopt;
            }
            const auto* signature = lambda.types->resolve(entry->checked_type);
            if (!signature || signature->kind != TypeKind::TYPE_FUNCTION ||
                signature->as.function.param_count != entry->lambda_formals.size() ||
                entry->lambda_parameter_count != entry->lambda_formals.size()) {
                error = "direct source lambda lacks an admitted function signature"; return std::nullopt;
            }
            const ASTDecl* origin = nullptr;
            if (lambda.global) {
                if (lambda.owner < instances->global_initializers.size())
                    origin = instances->global_initializers[lambda.owner]->definition->declaration;
            } else if (lambda.owner < instances->functions.size()) {
                origin = instances->functions[lambda.owner]->definition->declaration;
            }
            if (!origin) { error = "source lambda has no checked declaration provenance"; return std::nullopt; }
            result.source_function_origins_.push_back({origin, SourceFunctionOrigin::Kind::Lambda, nullptr, false, {}, SIZE_MAX, UINT32_MAX});
            result.source_function_origins_.back().source_offset=lambda.source_offset;
            if (!lambda.global) {
                const auto parent=std::find(named_indices.begin(),named_indices.end(),lambda.owner);
                if (parent==named_indices.end()) {error="lambda escaped its construction instance";return {};}
                result.source_function_origins_.back().parent_instance=static_cast<std::uint32_t>(parent-named_indices.begin());
            }
            auto& lazy = result.owned_.functions_.emplace_back();
            lazy.descriptor.entry_block = VJ_CPP_LAZY_FUNCTION_ENTRY;
            lazy.descriptor.asynchronous = entry->lambda_asynchronous ? 1U : 0U;
            const auto parameter_count = entry->lambda_formals.size();
            if (parameter_count > UINT32_MAX) {
                error = "direct source lazy lambda parameter table exceeds ABI limits";
                return std::nullopt;
            }
            const auto& sealed_captures = entry->captures;
            const auto capture_count = sealed_captures.size();
            if (capture_count > UINT32_MAX - parameter_count) {
                error = "direct source lazy lambda environment prefix exceeds ABI limits";
                return std::nullopt;
            }
            const auto local_count = parameter_count + capture_count;
            lazy.descriptor.value_count = static_cast<std::uint32_t>(parameter_count);
            lazy.descriptor.local_count = static_cast<std::uint32_t>(local_count);
            lazy.parameters.reserve(parameter_count);
            lazy.value_type_roots.resize(parameter_count);
            lazy.local_type_roots.resize(local_count);
            for (std::size_t index = 0; index < capture_count; ++index) {
                const auto* binding = sealed_captures[index].binding;
                // Preserve each ordered index, including unused global holes.
                if (binding && lowering_context->global_identities.contains(binding)) continue;
                const auto* type = binding ? lambda.types->resolve(binding->type) : nullptr;
                const auto scalar = type
                    ? CheckedExpressionCfg::storage_type(type, &lowering_context->record_layouts)
                    : std::nullopt;
                const auto identity = type ? lowering_context->type_identities.find(type)
                                           : lowering_context->type_identities.end();
                if (!scalar || *scalar == VJ_CPP_SCALAR_VOID ||
                    identity == lowering_context->type_identities.end()) {
                    error = "direct source lazy lambda capture lacks an admitted storage identity";
                    return std::nullopt;
                }
                lazy.local_type_roots[parameter_count + index] = identity->second;
            }
            for (std::size_t parameter = 0; parameter < parameter_count; ++parameter) {
                const auto* source_type = lambda.types->resolve(
                    entry->lambda_formals[parameter].type);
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
            if (entry->lambda_asynchronous && completion &&
                completion->kind == TypeKind::TYPE_TASK)
                completion = completion->as.task.result_type;
            const auto result_scalar = completion
                ? CheckedExpressionCfg::storage_type(lambda.types->resolve(completion),
                    &lowering_context->record_layouts)
                : std::nullopt;
            if (!result_scalar) {
                error = "direct source lazy lambda lacks an admitted result storage identity";
                return std::nullopt;
            }
            lazy.descriptor.result_type = *result_scalar;
            if (!publish_signature(signature, "<lambda>", entry->lambda_asynchronous)) {
                error = "direct source lambda lacks an owned instance signature identity";
                return std::nullopt;
            }
        }
        timing.finish("cpp.lowering.lambda-bodies");
        if (profile && profile->counter)
            profile->counter(profile->context, "cpp.lowering.lambda-instance-count",
                static_cast<unsigned long long>(lambda_bodies.size()));
        std::unordered_map<CheckedInstanceTypeView*,std::shared_ptr<CheckedInstanceTypeView>> placed_views;
        lowering_context->placed_views_by_instance.resize(instances->functions.size());
        if (unit) {
            const auto placement=[&](std::uint32_t token)->std::optional<std::uint32_t> {
                std::uint32_t placed=0;
                if (token<CheckedExecutionInstances::external_function_base) {
                    if (token>=unit->callable_placements.size()) return {};
                    placed=unit->callable_placements[token];
                } else {
                    const auto external_index=token-CheckedExecutionInstances::external_function_base;
                    if (external_index>=unit->catalog->external_functions_.size() ||
                        unit->external_offset>UINT32_MAX-token) return {};
                    placed=token+unit->external_offset;
                }
                if (placed>=CheckedExecutionInstances::external_function_base &&
                    (!unit->references || placed-CheckedExecutionInstances::external_function_base>=unit->references->size())) return {};
                return placed;
            };
            const auto snapshot=[&](CheckedInstanceTypeView& view) {
                auto placed=view.placed_snapshot(placement);
                if (placed) placed_views.emplace(&view,placed);
                return placed;
            };
            for (const auto index:named_indices) {
                auto placed=snapshot(*instances->functions[index]->types);
                if (!placed) {error="source unit has an unowned callable placement";return {};}
                if (index >= lowering_context->placed_views_by_instance.size()) {
                    error = "source callable placement escaped its instance table"; return {};
                }
                lowering_context->placed_views_by_instance[index] = placed;
                lowering_context->placed_views.push_back(std::move(placed));
            }
            for (const auto index:initializer_indices) {
                auto placed=snapshot(instances->global_initializers[index]->types);
                if (!placed) {error="source initializer has an unowned callable placement";return {};}
                lowering_context->initializer_views.push_back(std::move(placed));
            }
        }
        if (unit) for (auto& lambda:lowering_context->lambdas) {
            const auto view=placed_views.find(lambda.types);
            if (view==placed_views.end()) {error="source lambda escaped its placed type view";return {};}
            lambda.types=view->second.get();
        }
        if (initializer_indices.size()!=globals.size()) {
            error = "initializer construction differs from its global declaration inventory"; return std::nullopt;
        }
        CheckedCandidateExpressionCfg::GlobalIdentities initialized_string_literals;
        const auto append_defaults = [&](const Type* type) {
            const auto count = CheckedExpressionCfg::global_default_count(type);
            for (size_t i = 0; i < count; ++i) {
                const auto* parameter = type->as.function.param_types[type->as.function.min_arity + i];
                const auto storage = CheckedExpressionCfg::storage_type(parameter, &lowering_context->record_layouts);
                const auto node = type_ids.find(parameter);
                const auto word = node == type_ids.end() ? std::nullopt : result.owned_.checked_types_.identity(node->second);
                if (!storage || !word) { error = "global default lacks its exact type root"; return false; }
                result.owned_.globals_.push_back({*storage, 0, {}});
                result.owned_.global_types_.push_back(*word);
            }
            return true;
        };
        for (std::size_t global_index=0;global_index<globals.size();++global_index) {
            const auto* global=globals[global_index];
            auto& construction=*instances->global_initializers[initializer_indices[global_index]];
            if (construction.definition!=global) {
                error = "initializer construction changed its canonical declaration order"; return std::nullopt;
            }
            if (!construction.body || construction.body->initializer_owner != global->declaration) {
                error = "direct source global lacks its sealed initializer body";
                return std::nullopt;
            }
            auto initializer = CheckedCandidateExpressionCfg::lower_global_initializer(*global, *construction.body, error, owner_global_identities,
                &lowering_context->function_identities, &result.owned_.literals_,
                &lowering_context->record_layouts, &lowering_context->global_lambdas,
                &result.owned_.captures_, &lowering_context->host_types,
                &lowering_context->type_identities, &lowering_context->variant_payloads,
                &result.owned_.capture_types_, unit ? lowering_context->initializer_views[global_index].get() : &construction.types,
                &initialized_string_literals, &lowering_context->function_instances,
                &lowering_context->instance_signatures);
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
            if (!append_defaults(global->type)) return {};
            result.owned_.initializers_.push_back(static_cast<uint32_t>(result.owned_.functions_.size()));
            if (!publish_signature(&initializer_signature,
                    std::string("<initialize:") + (global->name ? global->name : "<unnamed>") + ">")) {
                error = "direct source initializer lacks an owned signature identity"; return std::nullopt;
            }
            // Only completed immutable initializers in this construction unit
            // can supply a literal to a later initializer.
            if (global->declaration->type == ASTDeclType::DECL_VARIABLE &&
                global->declaration->as.var.binding_kind == ASTBindingKind::AST_BINDING_CONST &&
                initializer->blocks.size() == 1 && initializer->instructions.size() == 2) {
                const auto& literal = initializer->instructions[0];
                const auto& store = initializer->instructions[1];
                if (literal.opcode == VJ_CPP_OPCODE_STRING_CONSTANT &&
                    store.opcode == VJ_CPP_OPCODE_STORE_GLOBAL && store.left == literal.result &&
                    literal.immediate >= 0 &&
                    static_cast<std::size_t>(literal.immediate) < result.owned_.literals_.strings().size())
                    initialized_string_literals.emplace(global, static_cast<std::uint32_t>(literal.immediate));
            }
            result.owned_.functions_.push_back(std::move(*initializer));
            result.source_function_origins_.push_back({global->declaration, SourceFunctionOrigin::Kind::Initializer, nullptr, false, {}, SIZE_MAX, UINT32_MAX});
        }
        for (std::size_t index=globals.size();index<all_globals.size();++index) {
            const auto* global=all_globals[index];
            const auto scalar=CheckedExpressionCfg::storage_type(global->type,&lowering_context->record_layouts);
            const auto node=type_ids.find(global->type);
            const auto word=node==type_ids.end()?std::nullopt:result.owned_.checked_types_.identity(node->second);
            if (!scalar || !word) {error="source global import lacks its exact type root";return {};}
            result.owned_.globals_.push_back({*scalar,0,{}});
            result.owned_.global_types_.push_back(*word);
            if (!append_defaults(global->type)) return {};
        }
        result.owned_.function_source_offsets_.assign(result.owned_.functions_.size(), UINT64_MAX);
        const auto provenance_count = std::min(result.source_function_origins_.size(),
            result.owned_.function_source_offsets_.size());
        for (std::size_t index = 0; index < provenance_count; ++index) {
            const auto& origin = result.source_function_origins_[index];
            result.owned_.function_source_offsets_[index] =
                origin.source_offset == SIZE_MAX ? UINT64_MAX : static_cast<std::uint64_t>(origin.source_offset);
        }
        if (unit) {
            if (unit->global_bindings.size()!=result.source_global_origins_.size()) {
                error="source construction has incomplete global ownership rows";return {};
            }
            const auto definition_slots = globals.size() == all_globals.size()
                ? result.source_global_origins_.size() : owner_global_identities.at(all_globals[globals.size()]);
            for (std::size_t i=0;i<unit->global_bindings.size();++i)
                if (unit->global_bindings[i].role!=(i<definition_slots?CheckedGlobalRole::Definition:CheckedGlobalRole::Import)) {
                    error="source construction global ownership differs from its selected declarations";return {};
                }
            if (!result.bind_semantic_global_identities(unit->global_bindings,error)) return {};
        }
        timing.finish("cpp.lowering.initializer-bodies");
        if (!validate_program_metadata(result.owned_, error) ||
            !validate_host_nominal_shapes(result.owned_.checked_types_, result.owned_.host_nominals_, error)) return std::nullopt;
        auto base = std::make_shared<SourceUnitBase>();
        base->literals = result.owned_.literals_.strings().size();
        base->captures = result.owned_.captures_.size();
        base->deferred.reserve(result.owned_.functions_.size());
        for (const auto& body : result.owned_.functions_)
            base->deferred.push_back(body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY);
        result.source_unit_base_ = std::move(base);
        timing.finish("cpp.lowering.program-publication");
        return result;
    }
private:
    friend class CheckedStorageUnit;
    friend class CheckedProgramArtifact;
    mutable std::optional<CheckedStorageUnitId> construction_identity_;
    mutable std::optional<CheckedModuleOwner> module_owner_;
    mutable std::shared_ptr<const StorageUnitCatalog> storage_unit_catalog_;
    std::shared_ptr<const StorageTypePathRelocations> storage_type_path_relocations_;
    mutable std::shared_ptr<const SourceUnitBase> source_unit_base_;
    mutable CheckedProgramTables owned_;
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_owner_;
    std::shared_ptr<std::mutex> materialized_body_mutex_;
    mutable MaterializedBodyRows materialized_body_snapshots_;
    mutable CheckedAggregateLayoutPlan layout_plan_;
    mutable CheckedTypeTransferResult admitted_types_;
    std::shared_ptr<AdmittedFunctionRows> admitted_functions_;
    std::shared_ptr<std::mutex> admitted_types_mutex_;
    mutable std::shared_ptr<const std::vector<CheckedFunctionId>> construction_references_;
    std::shared_ptr<const CheckedLinkedProgram> external_closure_;
    mutable CheckedStorageTypeRows admitted_storage_types_;
    mutable std::shared_ptr<const std::vector<ValueLayout>> precomputed_value_layouts_;
    std::shared_ptr<const FrameBaseline> precomputed_frame_baseline_;
    mutable std::shared_ptr<const ExecutionImage> precomputed_execution_image_;
    std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata_;
    StorageSources storage_sources_;
    StorageRelocationBases storage_bases_;
    std::shared_ptr<const StorageTypeRemaps> storage_type_remaps_;
    std::vector<SourceFunctionOrigin> source_function_origins_;
    std::vector<const Symbol*> source_global_origins_;
    std::shared_ptr<const SourceFunctionCatalog> source_function_catalog_;
    mutable std::shared_ptr<const void> source_generation_;
    mutable std::shared_ptr<const vj::semantic::CheckedCompilationGraph> compilation_graph_;
    std::shared_ptr<CheckedExecutionInstances> lowering_instances_;
    std::shared_ptr<const LoweringContext> lowering_context_;
    std::shared_ptr<CheckedExecutableBodyJobRegistry> executable_body_jobs_;
    std::shared_ptr<std::mutex> deferred_body_jobs_mutex_;
    mutable std::pmr::unordered_map<std::uint32_t,
        std::shared_ptr<CheckedExecutableBodyJobRegistry::LoweringJob>> deferred_body_jobs_;
    bool execution_admitted_ = false;
    bool product_entry_admitted_ = false;
    mutable std::shared_ptr<std::atomic<std::uint8_t>> body_owner_state_;
};

inline CheckedSourceProgram::CheckedSourceProgram()
    : CheckedSourceProgram(std::shared_ptr<ComponentCandidateMemory>{}) {}

inline CheckedSourceProgram::CheckedSourceProgram(
    std::shared_ptr<ComponentCandidateMemory> memory)
    : candidate_memory_owner_(memory ? ComponentCandidateMemory::create_transferable_child_owner(memory) : nullptr),
      materialized_body_mutex_(component_candidate_make_shared<std::mutex>(candidate_memory_owner_)),
      materialized_body_snapshots_(ComponentCandidateAllocator<MaterializedBody>{candidate_memory_owner_}),
      admitted_types_mutex_(component_candidate_make_shared<std::mutex>(candidate_memory_owner_)),
      deferred_body_jobs_mutex_(component_candidate_make_shared<std::mutex>(candidate_memory_owner_)),
      deferred_body_jobs_(candidate_memory_owner_
          ? static_cast<std::pmr::memory_resource*>(candidate_memory_owner_.get())
          : std::pmr::get_default_resource()),
      body_owner_state_(component_candidate_make_shared<std::atomic<std::uint8_t>>(
          candidate_memory_owner_, std::uint8_t{0})) {
    if (memory && !candidate_memory_owner_) throw std::bad_alloc{};
}

} // namespace vj::engine::cpp
#endif
