#pragma once

#include "vj/checked_source_program.hpp"
#include "vj/checked_storage_unit.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/component_call_site.hpp"
#include "vj/component_root_liveness.hpp"
#include "vj/component_operation_plan.hpp"
#include "vj/component_native_instruction.hpp"
#include "vj/checked_linked_program.hpp"
#include "vj/checked_package_unit.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include <chrono>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <future>
#include <iterator>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#if defined(__APPLE__) || defined(__linux__)
#include <pthread.h>
#endif

namespace vj::engine::cpp {

// Indexed publication table for call-site metadata. Site objects have
// component lifetime; readers use an immutable pointer snapshot, while a
// deferred body publishes a new index vector with one atomic swap. This keeps
// hot index/size reads lock-free and prevents container reallocation races.
template <typename T>
class StableSiteTable final {
    using Index = std::vector<T*>;
    mutable std::mutex mutex_;
    std::vector<std::unique_ptr<T>> storage_;
    mutable std::shared_ptr<const Index> snapshot_ = std::make_shared<const Index>();
public:
    StableSiteTable() = default;
    StableSiteTable(const StableSiteTable&) = delete;
    StableSiteTable& operator=(const StableSiteTable&) = delete;

    [[nodiscard]] std::size_t size() const noexcept {
        const auto snapshot = std::atomic_load_explicit(&snapshot_, std::memory_order_acquire);
        return snapshot->size();
    }
    [[nodiscard]] T& operator[](std::size_t index) const noexcept {
        const auto snapshot = std::atomic_load_explicit(&snapshot_, std::memory_order_acquire);
        return *(*snapshot)[index];
    }
    class PreparedAppend final {
        friend class StableSiteTable;
        StableSiteTable& owner_;
        std::unique_lock<std::mutex> guard_;
        std::vector<std::unique_ptr<T>> added_;
        std::shared_ptr<Index> next_;
        std::size_t base_;
        template<class Make>
        PreparedAppend(StableSiteTable& owner, std::size_t count, Make&& make)
            : owner_(owner), guard_(owner.mutex_), base_(owner.size()) {
            if (!count) return;
            if (count > SIZE_MAX - base_) throw std::length_error("site publication size overflow");
            added_.reserve(count);
            for (std::size_t n = 0; n < count; ++n) added_.push_back(make());
            next_ = std::make_shared<Index>(*std::atomic_load_explicit(&owner.snapshot_, std::memory_order_acquire));
            next_->reserve(base_ + count);
            for (const auto& site : added_) next_->push_back(site.get());
            owner.storage_.reserve(base_ + count);
        }
    public:
        PreparedAppend(const PreparedAppend&) = delete;
        PreparedAppend& operator=(const PreparedAppend&) = delete;
        [[nodiscard]] std::size_t base() const noexcept { return base_; }
        void commit() noexcept {
            if (!next_) return;
            for (auto& site : added_) owner_.storage_.push_back(std::move(site));
            std::atomic_store_explicit(&owner_.snapshot_, std::shared_ptr<const Index>(std::move(next_)), std::memory_order_release);
        }
    };
    [[nodiscard]] PreparedAppend prepare_append(std::size_t count) {
        return PreparedAppend(*this, count, [] { return std::make_unique<T>(); });
    }
    template <typename... Args>
    std::size_t emplace_back(Args&&... args) {
        auto pending = PreparedAppend(*this, 1, [&] { return std::make_unique<T>(std::forward<Args>(args)...); });
        const auto index = pending.base(); pending.commit(); return index;
    }
    void resize(std::size_t size) {
        // resize is used during private construction; active writers use batches.
        const auto current = this->size();
        if (size > current) { auto pending = prepare_append(size - current); pending.commit(); }
    }

    struct Sentinel {};
    class const_iterator {
        std::shared_ptr<const Index> snapshot_;
        std::size_t index_ = 0;
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = const T*;
        using reference = const T&;
        const_iterator(std::shared_ptr<const Index> snapshot, std::size_t index)
            : snapshot_(std::move(snapshot)), index_(index) {}
        reference operator*() const noexcept { return *(*snapshot_)[index_]; }
        pointer operator->() const noexcept { return &operator*(); }
        const_iterator& operator++() noexcept { ++index_; return *this; }
        bool operator==(const const_iterator& other) const noexcept {
            return index_ == other.index_;
        }
        bool operator!=(const const_iterator& other) const noexcept { return !(*this == other); }
        bool operator==(Sentinel) const noexcept { return index_ >= snapshot_->size(); }
        bool operator!=(Sentinel end) const noexcept { return !(*this == end); }
    };
    [[nodiscard]] const_iterator begin() const noexcept {
        return const_iterator(std::atomic_load_explicit(&snapshot_, std::memory_order_acquire), 0);
    }
    [[nodiscard]] Sentinel end() const noexcept { return {}; }
};

// Closure authority can be learned when a deferred caller is activated.
// Retained plans and certificates share that atomic fact with the descriptor.
class ComponentClosureCodeFlag final {
    std::shared_ptr<std::atomic<bool>> value_ = std::make_shared<std::atomic<bool>>(false);
public:
    operator bool() const noexcept { return value_->load(std::memory_order_acquire); }
    ComponentClosureCodeFlag& operator=(bool value) noexcept {
        value_->store(value, std::memory_order_release); return *this;
    }
};

// Binds replacement frame metadata to actual admitted source/artifact bodies.
// This owner is not an execution selector or a second semantic checker.
class CheckedComponentProgram final {
public:
    enum class BuildMode : std::uint8_t { SourcePublication, ImageHydration };
    using NativeInstruction = ComponentNativeInstruction;
    struct RootState {
        mutable std::mutex mutex;
        std::shared_ptr<const ComponentRootLiveness> value;
        std::string error;
        double build_millis = 0.0;
        bool attempted = false;
    };
    struct BlockPlan {
        std::uint32_t first_non_phi;
        std::unordered_map<std::uint32_t, std::vector<ComponentTransfer>> incoming;
    };
    // Per-caller publication gate for call-site metadata. A state is retained
    // independently from FunctionLayout so the latter remains a compact,
    // immutable descriptor and remains movable while build() assembles it.
    struct CallSiteState {
        using Builder = std::function<bool(std::uint32_t, std::uint32_t, std::string&)>;
        mutable std::mutex mutex;
        mutable std::condition_variable ready;
        mutable bool building = false;
        mutable std::vector<std::uint8_t> published;
        // The first 64 call sites cover the normal compact function shapes.
        // This release mask is only a read fast path; the vector and mutex
        // remain authoritative for construction and for larger functions.
        mutable std::atomic<std::uint64_t> published_mask{0};
        mutable std::vector<std::string> errors;
        std::shared_ptr<const Builder> builder;
    };
    // Per-function synchronization boundary for executable-plan publication.
    // Descriptors retain immutable identity/admission facts and a const plan
    // owner; mutable construction state never escapes this boundary.
    struct FunctionPlanState {
        using Builder = std::function<bool(std::uint32_t, std::string&)>;
        mutable std::mutex mutex;
        mutable std::condition_variable ready;
        mutable bool building = false;
        mutable std::atomic<bool> published{false};
        mutable std::string error;
        std::shared_ptr<const Builder> builder;
    };
    // Lowering is compiler work and may require a deep native stack. Keep a
    // small component-owned pool alive across body requests instead of
    // creating and joining one 8 MiB pthread per deferred body. Jobs operate
    // on immutable lowering snapshots and return private publication data;
    // the component thread remains the sole owner of relocation/publication.
    class CompilerPool final {
        using Result = CheckedExecutableBodyJobRegistry::Result;
        using Task = std::packaged_task<Result()>;
        mutable std::mutex mutex_;
        std::condition_variable ready_;
        std::deque<std::shared_ptr<Task>> queue_;
#if defined(__APPLE__) || defined(__linux__)
        std::vector<pthread_t> workers_;
#else
        std::vector<int> workers_;
#endif
        bool stopping_ = false;

        static void* worker_entry(void* opaque) noexcept {
            static_cast<CompilerPool*>(opaque)->run();
            return nullptr;
        }
        void run() noexcept {
            for (;;) {
                std::shared_ptr<Task> task;
                {
                    std::unique_lock lock(mutex_);
                    ready_.wait(lock, [&] { return stopping_ || !queue_.empty(); });
                    if (queue_.empty()) {
                        if (stopping_) return;
                        continue;
                    }
                    task = std::move(queue_.front());
                    queue_.pop_front();
                }
                (*task)();
            }
        }
    public:
        explicit CompilerPool(std::size_t count = 0) {
#if defined(__APPLE__) || defined(__linux__)
            constexpr std::size_t compiler_stack_size = 8U * 1024U * 1024U;
            if (count == 0) {
                const auto hardware = std::thread::hardware_concurrency();
                count = std::clamp<std::size_t>(hardware ? hardware : 2U, 2U, 8U);
            }
            for (std::size_t index = 0; index < count; ++index) {
                pthread_attr_t attributes{};
                if (pthread_attr_init(&attributes) != 0) break;
                const bool configured = pthread_attr_setstacksize(&attributes, compiler_stack_size) == 0;
                pthread_t worker{};
                const bool started = configured &&
                    pthread_create(&worker, &attributes, &CompilerPool::worker_entry, this) == 0;
                pthread_attr_destroy(&attributes);
                if (!started) break;
                workers_.push_back(worker);
            }
#else
            (void)count;
#endif
        }
        ~CompilerPool() {
#if defined(__APPLE__) || defined(__linux__)
            {
                std::lock_guard lock(mutex_);
                stopping_ = true;
            }
            ready_.notify_all();
            for (const auto worker : workers_) pthread_join(worker, nullptr);
#endif
        }
        CompilerPool(const CompilerPool&) = delete;
        CompilerPool& operator=(const CompilerPool&) = delete;

        [[nodiscard]] bool available() const noexcept { return !workers_.empty(); }
        [[nodiscard]] std::future<Result> submit(std::function<Result()> lower) {
            auto task = std::make_shared<Task>(std::move(lower));
            auto future = task->get_future();
            {
                std::lock_guard lock(mutex_);
                queue_.push_back(task);
            }
            ready_.notify_one();
            return future;
        }
    };
    struct FunctionPlan {
        std::shared_ptr<const ComponentFrameLayout> frame;
        std::uint32_t signature = 0;
        std::uint32_t local_base = 0;
        std::vector<std::size_t> block_indices;
        std::vector<BlockPlan> blocks;
        std::vector<std::uint8_t> shared_locals;
        std::vector<std::size_t> direct_indices;
        std::vector<std::size_t> closure_indices;
        std::vector<std::size_t> indirect_indices;
        ComponentClosureCodeFlag closure_code;
        std::shared_ptr<const ComponentCallTarget> target = {};
        ComponentOperationTable operations = {};
        // Publication-time dispatch classes for the native synchronous tier.
        // The interpreter must not rediscover operation ownership from raw
        // opcodes and plans on every invocation.
        std::vector<NativeInstruction> native_storage = {};
        std::span<const NativeInstruction> native_instructions = {};
    };
    using FunctionLayout = FunctionPlan;
    struct BodyCertificate final {
        std::uint32_t signature = 0;
        std::uint32_t completion = 0;
        std::uint32_t local_base = 0;
        bool asynchronous = false;
        ComponentClosureCodeFlag closure_code;
        std::optional<CheckedFunctionId> owner = {};
        // Published exactly once per generation; mutable only so readers can
        // atomically observe the immutable body after certificate admission.
        mutable std::shared_ptr<const CheckedFunctionTables> body;
        mutable std::shared_ptr<const std::vector<CheckedFunctionRelocation>> references = {};
    };
    struct FunctionDescriptor {
        std::uint32_t signature = 0;
        std::uint32_t completion = 0;
        std::uint32_t local_base = 0;
        std::vector<std::uint8_t> shared_locals;
        std::vector<std::size_t> direct_indices;
        std::vector<std::size_t> closure_indices;
        std::vector<std::size_t> indirect_indices;
        ComponentClosureCodeFlag closure_code;
        std::shared_ptr<RootState> root_state;
        // Immutable semantic/body facts shared by all execution tiers. This
        // certificate is valid before a frame or operation plan exists.
        std::shared_ptr<const BodyCertificate> certificate;
        std::shared_ptr<const FunctionPlan> executable;
        // The execution image index is an optimization detail; this identity
        // is the immutable package owner of the frame layout.
        std::optional<CheckedFunctionId> owner = {};
    };
    struct NativeParameterMove {
        std::uint32_t source_value;
        std::uint32_t destination;
        std::uint32_t source_binding = UINT32_MAX;
        std::uint32_t destination_binding = UINT32_MAX;
        std::size_t source_offset;
        std::size_t destination_offset;
        std::size_t words;
    };
    // Semantic behavior stays independent of execution tier availability.
    enum class DirectDispatchClass : std::uint8_t {
        Synchronous,
        Asynchronous = 2,
    };
    struct NativeCallPlan {
        std::uint32_t caller = UINT32_MAX;
        std::uint32_t target = UINT32_MAX;
        bool activation_candidate = false;
        std::shared_ptr<const FunctionPlan> caller_plan;
        std::shared_ptr<const FunctionPlan> target_plan;
        std::vector<NativeParameterMove> parameter_moves;
        std::vector<std::uint32_t> scalar_parameter_sources;
    };
    struct NativeCallState {
        mutable std::mutex mutex;
        std::shared_ptr<const NativeCallPlan> published;
    };
    struct DirectSite {
        std::uint32_t caller;
        std::uint32_t instruction;
        std::uint32_t target;
        std::uint32_t function_value; // Execution must still validate target identity.
        // Checked-CFG fact: this call is the final instruction in its block
        // and its Task result is consumed directly by that block's suspend
        // terminator. Runtime fusion must still authenticate all owners.
        bool continuation_fusion_candidate = false;
        DirectDispatchClass dispatch_class = DirectDispatchClass::Synchronous;
        std::shared_ptr<NativeCallState> native_state;
        std::shared_ptr<const ComponentCallSite> site;
        // Stable identities are publication facts; local target remains only
        // as an internal index into this linked component.
        std::optional<CheckedFunctionId> caller_identity;
        std::optional<CheckedFunctionId> target_identity;
        // Source-lazy callers may carry an authenticated external symbol
        // before package metadata has a relocation record. The publication
        // builder records that package-owner proof once; runtime resolution
        // must not rediscover or guess it.
        // Resolved once at package publication. Runtime CALL_DIRECT must not
        // repeat package-closure or linked-symbol lookup on every invocation.
        std::uint32_t resolved_target = UINT32_MAX;
    };
    struct IndirectSite {
        std::uint32_t caller, instruction, function_value;
        std::shared_ptr<const ComponentCallSite> site;
        std::optional<CheckedFunctionId> caller_identity;
    };
    struct Capture {
        std::uint32_t source_local, target_local, type_word; bool shared;
        std::uint32_t offset=0, words=0;
    };
    struct ClosureSite {
        std::uint32_t caller, instruction, target, signature;
        std::vector<Capture> captures;
        std::uint32_t payload_words=0;
        std::optional<CheckedFunctionId> caller_identity;
        std::optional<CheckedFunctionId> target_identity;
        bool published = false;
    };
private:
    struct PreparedCallIndices final {
        const CheckedComponentProgram& owner;
        std::uint32_t function;
        const CheckedFunctionTables& body;
        std::unique_lock<std::mutex> index_guard;
        std::unique_lock<std::mutex> state_guard;
        std::vector<std::size_t> direct, closure, indirect;
        std::vector<std::uint8_t> kinds, published;
        std::vector<std::string> errors;
        StableSiteTable<DirectSite>::PreparedAppend direct_batch;
        StableSiteTable<ClosureSite>::PreparedAppend closure_batch;
        StableSiteTable<IndirectSite>::PreparedAppend indirect_batch;
        static std::size_t count(const CheckedFunctionTables& body, std::uint32_t opcode) {
            return std::count_if(body.instructions.begin(), body.instructions.end(),
                [&](const auto& instruction) { return instruction.opcode == opcode; });
        }
        PreparedCallIndices(const CheckedComponentProgram& owner, std::uint32_t function,
            const CheckedFunctionTables& body, std::unique_lock<std::mutex> guard)
            : owner(owner), function(function), body(body), index_guard(std::move(guard)),
              state_guard(owner.call_site_states_[function]->mutex),
              direct(body.instructions.size(), SIZE_MAX), closure(body.instructions.size(), SIZE_MAX),
              indirect(body.instructions.size(), SIZE_MAX), kinds(body.instructions.size(), 0),
              published(body.instructions.size(), 0), errors(body.instructions.size()),
              direct_batch(owner.direct_sites_.prepare_append(count(body, VJ_CPP_OPCODE_CALL_DIRECT))),
              closure_batch(owner.closure_sites_.prepare_append(count(body, VJ_CPP_OPCODE_MAKE_CLOSURE))),
              indirect_batch(owner.indirect_sites_.prepare_append(count(body, VJ_CPP_OPCODE_CALL_INDIRECT))) {
            auto d = direct_batch.base(), c = closure_batch.base(), i = indirect_batch.base();
            for (std::size_t n = 0; n < body.instructions.size(); ++n) {
                switch (body.instructions[n].opcode) {
                    case VJ_CPP_OPCODE_CALL_DIRECT: kinds[n] = 1; direct[n] = d++; break;
                    case VJ_CPP_OPCODE_MAKE_CLOSURE: kinds[n] = 2; closure[n] = c++; break;
                    case VJ_CPP_OPCODE_CALL_INDIRECT: kinds[n] = 3; indirect[n] = i++; break;
                    default: break;
                }
            }
        }
        void commit() noexcept {
            direct_batch.commit(); closure_batch.commit(); indirect_batch.commit();
            auto& descriptor = owner.functions_[function];
            descriptor.direct_indices.swap(direct); descriptor.closure_indices.swap(closure);
            descriptor.indirect_indices.swap(indirect); owner.call_site_instruction_kinds_[function].swap(kinds);
            auto& state = *owner.call_site_states_[function];
            state.published.swap(published); state.errors.swap(errors);
            state.published_mask.store(0, std::memory_order_release);
            for (const auto& instruction : body.instructions)
                if (instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE && instruction.target_function < owner.functions_.size())
                    owner.functions_[instruction.target_function].closure_code = true;
        }
    };
    std::shared_ptr<const CheckedSourceProgram> source_;
    // Package ownership is the semantic authority for a function body.  The
    // component index remains an execution detail while callers migrate to
    // identity-based resolution.
    std::shared_ptr<const CheckedPackageUnit> primary_package_unit_;
    std::unordered_map<CheckedPackageId, std::shared_ptr<const CheckedPackageUnit>,
        CheckedPackageIdHash> package_units_;
    // Frozen deterministic registry order for artifact publication and runtime
    // diagnostics. The hash map remains an identity lookup index only.
    std::vector<std::shared_ptr<const CheckedPackageUnit>> package_catalog_;
    // Retained only for image hydration. Operation plans borrow immutable
    // operand records from this authenticated image instead of materializing
    // a second per-function operand array.
    std::shared_ptr<const CheckedSourceProgram::ExecutionImage> execution_image_;
    std::shared_ptr<const CheckedLinkedProgram> linked_program_;
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    mutable std::vector<FunctionDescriptor> functions_;
    std::vector<std::shared_ptr<FunctionPlanState>> function_plan_states_;
    // Component-local indices are derived from package-owned function
    // identities once at publication. Runtime calls resolve through this
    // immutable map instead of asking the flattened linked image for a slot.
    // Deferred body publication can add call-site slots after source freeze.
    // Individually owned pointees retain stable references; immutable index
    // snapshots protect readers while ownership storage reserves for a batch.
    // No guessed whole-program reservation is needed.
    mutable StableSiteTable<DirectSite> direct_sites_;
    mutable StableSiteTable<ClosureSite> closure_sites_;
    mutable StableSiteTable<IndirectSite> indirect_sites_;
    std::vector<std::shared_ptr<CallSiteState>> call_site_states_;
    // Each instruction has its own publication bit. A caller may contain
    // many direct/indirect/closure sites, but entering one site must not
    // construct the others or mark them as ready.
    mutable std::vector<std::vector<std::uint8_t>> call_site_instruction_kinds_;
    mutable std::mutex call_site_index_mutex_;
    mutable std::mutex materialization_error_mutex_;
    mutable std::string last_materialization_error_;
    std::uint32_t callsite_max_words_ = 0;
    // Set only by the explicit AOT/image emission boundary. Ordinary source
    // publication keeps callee targets lazy; image serialization requires the
    // complete target catalog and asks the same call-site builder to bind it.
    // Bodies produced after source publication are retained here together
    // with their private resources.  The map is intentionally separate from
    // FunctionPlanState: publishing a body must not imply frame/operation
    // materialization, and the two gates have different lifetimes.
    mutable std::mutex deferred_body_mutex_;
    mutable std::condition_variable deferred_body_ready_;
    mutable std::mutex compiler_pool_mutex_;
    mutable std::unique_ptr<CompilerPool> compiler_pool_;
    // Body publication relocates package-owned captures and type roots into
    // the component generation. Those tables are shared by all call-site
    // builders, so publication is one component transaction rather than a
    // set of independently interleaved append operations.
    mutable std::mutex deferred_publication_mutex_;
    mutable std::unordered_set<std::uint32_t> deferred_body_building_;
    mutable std::unordered_map<std::uint32_t, CheckedExecutableBodyJobRegistry::Result>
        deferred_bodies_;
    struct SharedLocalsState {
        mutable std::mutex mutex;
        bool attempted = false;
        std::vector<std::uint8_t> value;
    };
    mutable std::vector<std::shared_ptr<SharedLocalsState>> shared_local_states_;
    explicit CheckedComponentProgram(std::shared_ptr<const CheckedSourceProgram> source)
        : source_(std::move(source)) {}
public:
    // Restore an authenticated execution image. Source publication must use
    // freeze(); artifact loading must use this boundary so runtime restoration
    // can be replaced independently of semantic/source admission.
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> restore(
        std::shared_ptr<const CheckedSourceProgram> source, std::uint32_t max_words,
        std::string& error, const CheckedSourceProgram::LoweringProfile* profile = nullptr,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {}) {
        if (!source || !source->precomputed_execution_image()) {
            error = "execution image restore requires authenticated runtime metadata";
            return {};
        }
        return build<BuildMode::ImageHydration>(std::move(source), max_words, error, profile,
            std::move(linked_metadata));
    }
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> freeze(
        std::shared_ptr<const CheckedSourceProgram> source, std::uint32_t max_words,
        std::string& error,
        const CheckedSourceProgram::LoweringProfile* profile = nullptr,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {}) {
        return build<BuildMode::SourcePublication>(std::move(source), max_words, error, profile,
            std::move(linked_metadata));
    }
    [[nodiscard]] const std::shared_ptr<const CheckedPackageUnit>& primary_package_unit() const noexcept {
        return primary_package_unit_;
    }
    [[nodiscard]] std::shared_ptr<const CheckedPackageUnit> package_unit(
        const CheckedPackageId& identity) const noexcept {
        const auto found = package_units_.find(identity);
        return found == package_units_.end() ? std::shared_ptr<const CheckedPackageUnit>{} : found->second;
    }
    [[nodiscard]] std::span<const std::shared_ptr<const CheckedPackageUnit>> package_catalog() const noexcept {
        return package_catalog_;
    }
    // A null result means this component was restored from a legacy artifact
    // that has identity metadata but no independent owner tables.  Callers
    // may retain the authenticated linked fallback in that case; a boolean
    // result is authoritative for v13/source components.
    [[nodiscard]] std::optional<bool> package_unit_contains(
        const CheckedFunctionId& identity) const noexcept {
        const auto unit = package_unit(identity.package);
        if (!unit) return std::nullopt;
        return unit->contains_symbol(identity.symbol);
    }
    [[nodiscard]] bool function_matches_owner(std::uint32_t function,
        const CheckedFunctionId& identity) const noexcept {
        if (function >= functions_.size() || !functions_[function].owner ||
            *functions_[function].owner != identity) return false;
        const auto package_owner = package_unit_contains(identity);
        return !package_owner || *package_owner;
    }
private:
    template <BuildMode mode>
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> build(
        std::shared_ptr<const CheckedSourceProgram> source, std::uint32_t max_words,
        std::string& error,
        const CheckedSourceProgram::LoweringProfile* profile = nullptr,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {}) {
        using Clock = std::chrono::steady_clock;
        auto profile_started = Clock::now();
        constexpr bool image_restore = mode == BuildMode::ImageHydration;
        if constexpr (image_restore) if (!source || !source->precomputed_execution_image()) {
            error = "image hydration requires an authenticated execution image";
            return {};
        }
        if constexpr (image_restore) if (!source->precomputed_value_layouts()) {
            error = "image hydration requires serialized value layouts";
            return {};
        }
        auto profile_phase = [&](const char* phase) {
            if (!profile || !profile->event) return;
            const auto now = Clock::now();
            std::string restore_phase;
            if constexpr (image_restore) if (std::string_view(phase).starts_with("cpp.freeze.")) {
                restore_phase = "cpp.restore.";
                restore_phase.append(phase + 11);
                phase = restore_phase.c_str();
            }
            profile->event(profile->context, phase,
                std::chrono::duration<double, std::milli>(now - profile_started).count());
            profile_started = now;
        };
        error.clear();
        if (!source || !source->body_owner_complete()) {
            error = "component program requires a complete immutable body generation"; return {};
        }
        if (!linked_metadata) linked_metadata = source->linked_metadata();
        auto result = std::shared_ptr<CheckedComponentProgram>(new CheckedComponentProgram(std::move(source)));
        const auto publication = result->source_->publication_view();
        if constexpr (image_restore)
            result->execution_image_ = result->source_->precomputed_execution_image();
        if (linked_metadata) {
            const auto declared_primary = linked_metadata->primary_package();
            const auto single_package = linked_metadata->single_package();
            if (!declared_primary && !single_package) {
                error = "multi-package linked component requires an explicit primary owner";
                return {};
            }
            const auto primary = declared_primary ? *declared_primary : *single_package;
            if (!linked_metadata->contains_package(primary)) {
                error = "linked component has no authenticated primary package owner";
                return {};
            }
            auto closure = CheckedLinkedProgram::from_metadata(linked_metadata, error);
            if (!closure) return {};
            profile_phase("cpp.freeze.linked-program.metadata");
            if (result->source_->functions().size() > UINT32_MAX) {
                error = "linked component requires a bounded package function owner";
                return {};
            }
            std::vector<CheckedPackageId> ordered_packages;
            const auto& bindings = linked_metadata->body_order();
            if (bindings.size() != result->source_->functions().size()) {
                error = "linked binding row count differs from its physical function table"; return {};
            }
            std::unordered_map<CheckedPackageId, std::uint32_t, CheckedPackageIdHash> body_counts;
            for (const auto& binding : bindings) ++body_counts[binding.package];
            if (declared_primary && linked_metadata->primary_function_count() != body_counts[primary]) {
                error = "linked primary body count differs from its explicit binding layout"; return {};
            }
            std::unordered_set<CheckedPackageId, CheckedPackageIdHash> encountered;
            std::vector<CheckedPackageId> binding_packages;
            for (std::uint32_t index = 0; index < bindings.size(); ++index) {
                if (!closure->bind_function_index(bindings[index], index, error)) return {};
                if (encountered.insert(bindings[index].package).second)
                    binding_packages.push_back(bindings[index].package);
            }
            const auto& initialization=linked_metadata->module_initialization();
            if (initialization && !initialization->matches_metadata(*linked_metadata,error)) return {};
            if (!initialization && encountered.size() != linked_metadata->packages().size()) {
                error = "linked package catalog contains an owner without a body"; return {};
            }
            if (ordered_packages.empty()) ordered_packages = std::move(binding_packages);
            profile_phase("cpp.freeze.linked-program.bindings");
            if (!closure->freeze(error)) return {};
            profile_phase("cpp.freeze.linked-program.freeze");
            result->linked_program_ = std::move(closure);
            if (result->package_units_.empty()) {
                for (const auto& package : ordered_packages) {
                    const auto count = body_counts.at(package);
                    if (count == 0) {
                        error = "linked component package view has no authenticated entry"; return {};
                    }
                    std::vector<CheckedPackageUnit::Binding> slots; slots.reserve(count);
                    for (std::uint32_t index=0;index<bindings.size();++index)
                        if (bindings[index].package==package) slots.push_back({bindings[index].symbol,index});
                    std::vector<CheckedGlobalBinding> globals;
                    if (const auto& catalog = result->source_->storage_unit_catalog(); catalog && !catalog->empty() && std::any_of(catalog->begin(), catalog->end(), [](const auto& unit) { return unit->has_explicit_global_authority(); })) {
                        std::unordered_set<CheckedGlobalId, CheckedGlobalIdHash> canonical;
                        std::unordered_set<CheckedPackageId, CheckedPackageIdHash> explicit_packages;
                        for (const auto& storage : (*catalog)) if (storage->has_explicit_global_authority()) {
                            for (const auto& id : storage->canonical_global_owners()) canonical.insert(id);
                            if (storage->module_owner()) explicit_packages.insert(storage->module_owner()->package);
                            else if (!storage->identities().empty()) explicit_packages.insert(storage->identities().front().package);
                        }
                        for (const auto& global : result->source_->owned_tables().global_bindings_)
                            if (global.role == CheckedGlobalRole::Definition && global.id.package == package &&
                                (canonical.count(global.id) || !explicit_packages.count(package))) globals.push_back(global);
                    } else {
                        for (const auto& global : result->source_->owned_tables().global_bindings_)
                            if (global.role == CheckedGlobalRole::Definition && global.id.package == package)
                                globals.push_back(global);
                    }
                    auto unit = CheckedPackageUnit::create_view(
                        package, result->source_, std::move(slots), error, std::move(globals));
                    if (!unit || !result->package_units_.emplace(package, unit).second) {
                        if (error.empty()) error = "linked component package view is duplicated";
                        return {};
                    }
                }
                result->primary_package_unit_ = result->package_units_.at(primary);
            }
            result->package_catalog_.reserve(result->package_units_.size());
            for (const auto& [package, unit] : result->package_units_) {
                if (!unit || unit->identity() != package) {
                    error = "linked component package registry contains an identity mismatch";
                    return {};
                }
                result->package_catalog_.push_back(unit);
            }
            std::sort(result->package_catalog_.begin(), result->package_catalog_.end(),
                [](const auto& left, const auto& right) {
                    return left->identity().digest < right->identity().digest;
                });
            for (std::size_t index = 1; index < result->package_catalog_.size(); ++index) {
                if (result->package_catalog_[index - 1]->identity() == result->package_catalog_[index]->identity()) {
                    error = "linked component package registry contains a duplicate identity";
                    return {};
                }
            }
        }
        profile_phase("cpp.freeze.linked-program");
        // The admitted map describes representation requirements; it does not
        // authenticate a NativeResource. Publication/use still require the
        // execution owner's exact-kind and concrete capability validator.
        std::vector<ValueResourceShape> resources;
        for (const auto& [identity, node] : result->source_->owned_tables().host_nominals_) {
            const auto type = static_cast<VJCompilerHostType>(identity);
            const auto* contract = vj_compiler_host_type_node(type);
            if (contract && contract->native_resource) resources.push_back({node, type});
        }
        std::optional<CheckedValueLayouts> shape_owner;
        if constexpr (image_restore) {
            // The authenticated source owner already retains the checked type
            // graph. Alias that graph into the runtime layout owner instead of
            // copying the complete graph during every artifact startup.
            std::shared_ptr<const CheckedTypeGraph> graph_owner(
                result->source_, &result->source_->checked_types());
            auto serialized_layouts = result->source_->release_precomputed_value_layouts();
            const auto layout_call_started = std::chrono::steady_clock::now();
            shape_owner = CheckedValueLayouts::from_serialized_shared(std::move(graph_owner),
                std::move(serialized_layouts), max_words, error,
                profile ? profile->event : nullptr, profile ? profile->context : nullptr);
            if (profile && profile->event)
                profile->event(profile->context, "cpp.restore.value-layouts.call",
                    std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - layout_call_started).count());
        } else {
            shape_owner = CheckedValueLayouts::build(result->source_->checked_types(), max_words, error, resources);
        }
        auto shapes = std::move(shape_owner);
        if (!shapes) return {};
        const auto shape_owner_move_started = std::chrono::steady_clock::now();
        result->shapes_ = std::make_shared<const CheckedValueLayouts>(std::move(*shapes));
        result->callsite_max_words_ = max_words;
        if (profile && profile->event)
            profile->event(profile->context, "cpp.restore.value-layouts.owner",
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - shape_owner_move_started).count());
        profile_phase("cpp.freeze.value-layouts");
        const auto bodies = result->source_->functions();
        if (profile && profile->event) {
            const auto phase="cpp.runtime-function.count."+std::to_string(bodies.size());
            profile->event(profile->context,phase.c_str(),0.0);
        }
        // A deferred body is executable only when one authenticated owner can
        // lower it.  Source publications retain their complete semantic
        // lowering context; linked publications retain package generations
        // and the generation-owned body registry.  An artifact that carries
        // a lazy placeholder without either owner is malformed and must be
        // rejected during admission, rather than surviving until the first
        // request reaches the runtime.
        if (!result->source_->lowering_context() && result->source_->storage_sources().empty()) {
            const auto deferred = std::find_if(bodies.begin(), bodies.end(), [](const auto& body) {
                return body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
            });
            if (deferred != bodies.end()) {
                error = "component deferred body has no authenticated source or package owner";
                return {};
            }
        }
        if constexpr (image_restore) {
            const auto& image = *result->execution_image_;
            if (image.frames.size() != bodies.size() || image.operations.size() != bodies.size() ||
                image.native_instructions.size() != bodies.size()) {
                error = "image hydration requires frame, operation, and native records for every function";
                return {};
            }
            for (std::size_t function = 0; function < bodies.size(); ++function) {
            if ((!image.operations[function].empty() &&
                    image.operations[function].size() != bodies[function].instructions.size()) ||
                (!image.native_instructions[function].empty() &&
                    image.native_instructions[function].size() != bodies[function].instructions.size())) {
                    error = "image hydration instruction metadata does not cover every function instruction";
                    return {};
                }
            }
        }
        const auto& facts = result->source_->admitted_types();
        const auto signature_words = result->source_->function_signature_indices();
        std::vector<std::uint32_t> signatures(signature_words.begin(), signature_words.end());
        const auto completions = result->source_->function_result_type_indices();
        if (facts.values.size() != bodies.size() || facts.locals.size() != bodies.size() ||
            signatures.size() != bodies.size() || completions.size() != bodies.size()) {
            error = "component program body and admitted type tables differ"; return {};
        }
        // Closure bodies may not have a declaration-level function signature:
        // their canonical callable shape is carried by the MAKE_CLOSURE result
        // in the enclosing body. Publish that shape once, before descriptors
        // and lazy plans are created, so closure sites, frames, and root
        // admission all authenticate the same immutable signature.
        for (std::size_t caller = 0; caller < bodies.size(); ++caller) {
            for (const auto& instruction : bodies[caller].instructions) {
                if (instruction.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE ||
                    instruction.target_function >= signatures.size() ||
                    instruction.result >= facts.values[caller].size()) continue;
                const auto inferred = instruction.result < bodies[caller].value_type_roots.size() &&
                    bodies[caller].value_type_roots[instruction.result]
                    ? bodies[caller].value_type_roots[instruction.result]
                    : facts.values[caller][instruction.result];
                if (!inferred) continue;
                if (!signatures[instruction.target_function]) {
                    signatures[instruction.target_function] = inferred;
                } else if (!result->shapes_->graph().structurally_equivalent(
                               signatures[instruction.target_function] - 1, inferred - 1)) {
                    error = "closure target has conflicting admitted callable signatures";
                    return {};
                }
            }
        }
        // Restore serialized shared-local facts or install lazy source state gates.
        std::vector<std::vector<std::uint8_t>> shared_locals;
        if constexpr (image_restore) {
            const auto& image = *result->execution_image_;
            if (image.frames.size() != bodies.size()) {
                error = "serialized image frames do not match admitted bodies";
                return {};
            }
            shared_locals.resize(bodies.size());
            for (std::size_t index = 0; index < bodies.size(); ++index) {
                const auto& frame = image.frames[index];
                const auto expected = bodies[index].descriptor.value_count + bodies[index].descriptor.local_count;
                if ((!frame.ranges.empty() && frame.ranges.size() != expected) ||
                    (!frame.binding_indices.empty() && frame.binding_indices.size() != frame.ranges.size())) {
                    error = "serialized image frame state count differs from admitted body";
                    return {};
                }
                shared_locals[index].assign(bodies[index].descriptor.local_count, 0);
                if (!frame.binding_indices.empty())
                    for (std::size_t local = 0; local < shared_locals[index].size(); ++local)
                        if (frame.binding_indices[bodies[index].descriptor.value_count + local] != UINT32_MAX)
                            shared_locals[index][local] = 1;
            }
        } else if (const auto& baseline = result->source_->precomputed_frame_baseline()) {
            if (baseline->type_words.size() != bodies.size() || baseline->shared_locals.size() != bodies.size()) {
                error = "serialized frame baseline does not match admitted bodies";
                return {};
            }
            shared_locals = baseline->shared_locals;
        } else {
            // Source publication does not inspect every executable body just to
            // classify shared locals. The relationship is derived at the same
            // demand boundary as the frame plan, so an unentered function does
            // not force CFG/capture traversal during startup.
            shared_locals.resize(bodies.size());
        }
        profile_phase("cpp.freeze.shared-local-state-gates");
        result->functions_.resize(bodies.size());
        result->shared_local_states_.resize(bodies.size());
        for (auto& state : result->shared_local_states_)
            state = std::make_shared<SharedLocalsState>();
        result->call_site_states_.reserve(bodies.size());
        result->call_site_instruction_kinds_.reserve(bodies.size());
        result->function_plan_states_.reserve(bodies.size());
        auto shared_locals_owner = std::make_shared<std::vector<std::vector<std::uint8_t>>>(std::move(shared_locals));
        for (std::size_t index = 0; index < bodies.size(); ++index) {
            const auto& body = bodies[index];
            const bool lazy_body = body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
            if (!lazy_body && (facts.values[index].size() != body.descriptor.value_count ||
                facts.locals[index].size() != body.descriptor.local_count ||
                facts.values[index].size() + facts.locals[index].size() > UINT32_MAX)) {
                error = "component body state counts differ from admitted type facts"; return {};
            }
            FunctionDescriptor descriptor{};
            descriptor.signature = signatures[index];
            descriptor.completion = completions[index];
            descriptor.local_base = lazy_body
                ? static_cast<std::uint32_t>(facts.values[index].size())
                : body.descriptor.value_count;
            descriptor.shared_locals = (*shared_locals_owner)[index];
            descriptor.direct_indices.assign(body.instructions.size(), SIZE_MAX);
            descriptor.closure_indices.assign(body.instructions.size(), SIZE_MAX);
            descriptor.indirect_indices.assign(body.instructions.size(), SIZE_MAX);
            descriptor.root_state = std::make_shared<RootState>();
            if (result->linked_program_)
                descriptor.owner = result->linked_program_->function_identity(static_cast<std::uint32_t>(index));
            if (profile && profile->event && descriptor.owner) {
                constexpr char hex[]="0123456789abcdef"; std::string digest; digest.reserve(64);
                for (auto byte : descriptor.owner->package.digest) { digest.push_back(hex[byte>>4]); digest.push_back(hex[byte&15]); }
                const auto phase="cpp.runtime-function.owner."+std::to_string(index)+"."+digest+"."+std::to_string(descriptor.owner->symbol);
                profile->event(profile->context,phase.c_str(),0.0);
            }
            if (result->linked_program_ && !descriptor.owner) {
                error = "component frame layout lacks an authenticated package owner"; return {};
            }
            if (descriptor.owner) {
                const auto owner_unit = result->package_unit(descriptor.owner->package);
                if (owner_unit && !owner_unit->contains_symbol(descriptor.owner->symbol)) {
                    error = "component frame layout owner is outside its package unit"; return {};
                }
            }
            // Non-lazy bodies are already immutable source/artifact products.
            // Bind them once at certificate publication so the hot execution
            // path never falls through to source snapshots or deferred-body
            // mutexes. Lazy bodies intentionally keep an empty slot until
            // their single authenticated publication completes.
            std::shared_ptr<const CheckedFunctionTables> published_body;
            const auto materialized = publication.materialized(static_cast<std::uint32_t>(index));
            if (!lazy_body)
                published_body = materialized.body ? materialized.body :
                    std::shared_ptr<const CheckedFunctionTables>(result->source_, &bodies[index]);
            descriptor.certificate = std::make_shared<const BodyCertificate>(BodyCertificate{
                descriptor.signature, descriptor.completion, descriptor.local_base,
                body.descriptor.asynchronous != 0, descriptor.closure_code, descriptor.owner,
                std::move(published_body), materialized.references});
            result->functions_[index] = std::move(descriptor);
            auto call_state = std::make_shared<CallSiteState>();
            call_state->published.assign(body.instructions.size(), 0);
            call_state->published_mask.store(0, std::memory_order_relaxed);
            call_state->errors.resize(body.instructions.size());
            result->call_site_states_.push_back(std::move(call_state));
            std::vector<std::uint8_t> instruction_kinds(body.instructions.size(), 0);
            for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                switch (body.instructions[instruction].opcode) {
                case VJ_CPP_OPCODE_CALL_DIRECT: instruction_kinds[instruction] = 1; break;
                case VJ_CPP_OPCODE_MAKE_CLOSURE: instruction_kinds[instruction] = 2; break;
                case VJ_CPP_OPCODE_CALL_INDIRECT: instruction_kinds[instruction] = 3; break;
                default: break;
                }
            }
            result->call_site_instruction_kinds_.push_back(std::move(instruction_kinds));
            result->function_plan_states_.push_back(std::make_shared<FunctionPlanState>());
        }
        std::weak_ptr<CheckedComponentProgram> weak_plan_owner = result;
        auto function_plan_builder = std::make_shared<const FunctionPlanState::Builder>(
            [weak_plan_owner, source = result->source_, shared_locals_owner, max_words, signatures]
            (std::uint32_t selected_function, std::string& error) -> bool {
            auto result = weak_plan_owner.lock();
            if (!result) { error = "function plan owner retired before materialization"; return false; }
            const auto completions = source->function_result_type_indices();
            const std::size_t index = selected_function;
            if (index >= source->functions().size() || index >= signatures.size() || index >= completions.size()) {
                error = "function plan index is outside authenticated source tables"; return false;
            }
            auto body_owner = result->executable_body(selected_function);
            if (selected_function == source->entry_function())
                vj::runtime::startup_trace_process_event("cpp.plan.entry-body", 0.0);
            if (!body_owner) {
                if (!result->materialize_deferred_body(selected_function, error)) return false;
                body_owner = result->executable_body(selected_function);
                if (!body_owner || body_owner->descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
                    error = "function plan deferred body did not publish a materialized CFG (function=" +
                        std::to_string(selected_function) + ", body=" +
                        (body_owner ? std::to_string(body_owner->descriptor.entry_block) : "missing") + ")";
                    return false;
                }
            }
            const auto& body = *body_owner;
            // A lazy body publishes its complete SSA roots during the body
            // transaction above. Snapshot type facts only after that commit;
            // taking the provisional parameter-only table earlier can leave
            // host results with root zero and make a valid frame look
            // unshaped during ReleaseFast artifact construction.
            const auto admitted_values = source->admitted_value_roots_view(index);
            const auto admitted_locals = source->admitted_local_roots_view(index);
            std::vector<std::uint32_t> value_words(admitted_values.begin(), admitted_values.end());
            std::vector<std::uint32_t> local_words(admitted_locals.begin(), admitted_locals.end());
            // A deferred body is the authority for its complete slot roots.
            // Use those roots after materialization so linked package-local
            // certificates cannot leave newly published locals unresolved in
            // the component frame.
            if (body.value_type_roots.size() == body.descriptor.value_count)
                for (std::size_t slot = 0; slot < value_words.size(); ++slot)
                    if (body.value_type_roots[slot]) value_words[slot] = body.value_type_roots[slot];
            if (body.local_type_roots.size() == body.descriptor.local_count)
                for (std::size_t slot = 0; slot < local_words.size(); ++slot)
                    if (body.local_type_roots[slot]) local_words[slot] = body.local_type_roots[slot];
            std::vector<std::uint8_t> demanded_shared_locals;
            if (!result->ensure_shared_locals(selected_function, demanded_shared_locals, error))
                return false;
            if (selected_function == source->entry_function())
                vj::runtime::startup_trace_process_event("cpp.plan.entry-shared-locals", 0.0);
            const bool measure_function_parts = false;
            const auto elapsed_ms = [](const auto started, const auto stopped) {
                return std::chrono::duration<double, std::milli>(stopped - started).count();
            };
            double frame_block_ms = 0.0;
            double frame_restore_ms = 0.0;
            double block_plan_ms = 0.0;
            double call_target_ms = 0.0;
            double operation_plan_ms = 0.0;
            double operation_restore_ms = 0.0;
            double native_decode_ms = 0.0;
            if (value_words.size() != body.descriptor.value_count ||
                local_words.size() != body.descriptor.local_count ||
                value_words.size() + local_words.size() > UINT32_MAX) {
                error = "component body state counts differ from admitted type facts (function=" +
                    std::to_string(index) + ", values=" + std::to_string(value_words.size()) +
                    ", body_values=" + std::to_string(body.descriptor.value_count) +
                    ", locals=" + std::to_string(local_words.size()) +
                    ", body_locals=" + std::to_string(body.descriptor.local_count) + ")";
                return false;
            }
            const auto frame_started = measure_function_parts ? Clock::now() : Clock::time_point{};
            std::vector<std::uint32_t> words;
            if constexpr (image_restore) {
                const auto& image = *result->execution_image_;
                if (index >= image.frames.size() ||
                    (!image.frames[index].ranges.empty() && image.frames[index].ranges.size() !=
                        body.descriptor.value_count + body.descriptor.local_count)) {
                    error = "execution image frame shape count differs from admitted body";
                    return false;
                }
            }
            words = value_words;
            words.insert(words.end(), local_words.begin(), local_words.end());
            if (words.size() != body.descriptor.value_count + body.descriptor.local_count) {
                error = "current checked frame state count differs from admitted body";
                return false;
            }
            std::vector<std::uint32_t> shared_values;
            for(std::size_t local=0;local<demanded_shared_locals.size();++local)
                if(demanded_shared_locals[local])shared_values.push_back(body.descriptor.value_count+static_cast<std::uint32_t>(local));
            std::shared_ptr<const ComponentFrameLayout> frame;
            if constexpr (image_restore) {
                const auto& image = *result->execution_image_;
                if (index >= image.frames.size()) {
                    error = "image hydration requires a serialized frame for every function";
                    return false;
                }
                const auto& encoded = image.frames[index];
                if ((!encoded.ranges.empty() && encoded.ranges.size() !=
                        body.descriptor.value_count + body.descriptor.local_count) ||
                    encoded.words > max_words) {
                    error = "execution image frame shape count differs from admitted body";
                    return false;
                }
                // Image blocks and operations are reusable execution metadata;
                // frame shapes are rebuilt from the current body roots so a
                // stale serialized eager range cannot bypass root admission.
                frame = ComponentFrameLayout::freeze(result->shapes_, words, max_words, error,shared_values);
            } else {
                frame = ComponentFrameLayout::freeze(result->shapes_, words, max_words, error,shared_values);
            }
            if (!frame) return false;
            if (selected_function == source->entry_function())
                vj::runtime::startup_trace_process_event("cpp.plan.entry-frame", 0.0);
            for (std::size_t instruction_index = 0; instruction_index < body.instructions.size(); ++instruction_index) {
                const auto result = body.instructions[instruction_index].result;
                if (result != UINT32_MAX &&
                    (result >= frame->ranges().values.size() ||
                     frame->ranges().values[result].shape == UINT32_MAX)) {
                    error = "component frame admitted an executable value without a shape (function=" +
                        std::to_string(index) + ", instruction=" + std::to_string(instruction_index) +
                        ", value=" + std::to_string(result) + ", opcode=" +
                        std::to_string(body.instructions[instruction_index].opcode) + ", roots=" +
                        std::to_string(body.value_type_roots.size()) + ", root=" +
                        std::to_string(result < body.value_type_roots.size() ? body.value_type_roots[result] : 0U) +
                        ", resultType=" + std::to_string(body.instructions[instruction_index].result_type) +
                        ", hostModule=" + std::to_string(body.instructions[instruction_index].host_module_index) +
                        ", hostOrdinal=" + std::to_string(body.instructions[instruction_index].host_function_ordinal) +
                        ", name=" + (index < source->function_names().size() ? source->function_names()[index] : std::string("<unknown>")) + ")";
                    return false;
                }
            }
            if (measure_function_parts) frame_restore_ms += elapsed_ms(frame_started, Clock::now());
            FunctionPlan function{};
            function.frame = std::move(frame);
            function.signature = signatures[index];
            function.local_base = result->functions_[index].local_base;
            function.shared_locals = std::move(demanded_shared_locals);
            function.direct_indices = result->functions_[index].direct_indices;
            function.closure_indices = result->functions_[index].closure_indices;
            function.indirect_indices = result->functions_[index].indirect_indices;
            function.closure_code = result->functions_[index].closure_code;
            function.block_indices.resize(body.blocks.size());
            // Call-site slots and closure-code authority are descriptor data
            // published before any per-function plan can be demanded.
            const auto& descriptor = result->functions_[index];
            if (result->linked_program_ && !descriptor.owner) {
                error = "component frame layout lacks an authenticated package owner";
                return false;
            }
            if (descriptor.owner) {
                const auto owner_unit = result->package_unit(descriptor.owner->package);
                if (owner_unit && !owner_unit->contains_symbol(descriptor.owner->symbol)) {
                    error = "component frame layout owner is outside its package unit";
                    return false;
                }
            }
            bool restore_blocks = false;
            if constexpr (image_restore) {
                const auto& image = *result->execution_image_;
                restore_blocks = index < image.blocks.size() && !image.blocks[index].empty();
                if (restore_blocks && image.blocks[index].size() != body.blocks.size()) {
                    error = "execution image block count differs from admitted body";
                    return false;
                }
            }
            const auto& image = result->execution_image_;
            const auto block_started = measure_function_parts ? Clock::now() : Clock::time_point{};
            function.blocks.reserve(body.blocks.size());
            for (std::size_t b = 0; b < body.blocks.size(); ++b) {
                const auto& block = body.blocks[b];
                function.block_indices[block.id] = b;
                BlockPlan plan{block.first_instruction, {}};
                if constexpr (image_restore) {
                    if (restore_blocks) {
                    const auto& encoded = result->execution_image_->blocks[index][b];
                    if (encoded.first_non_phi < block.first_instruction ||
                        encoded.first_non_phi > block.first_instruction + block.instruction_count) {
                        error = "execution image block first-non-phi index is invalid";
                        return false;
                    }
                    plan.first_non_phi = encoded.first_non_phi;
                    for (const auto& [predecessor, transfers] : encoded.incoming) {
                        if (predecessor >= body.blocks.size()) {
                            error = "execution image block predecessor is invalid";
                            return false;
                        }
                        auto& destination = plan.incoming[predecessor];
                        for (const auto [value, source] : transfers) {
                            if (value >= body.descriptor.value_count || source >= body.descriptor.value_count) {
                                error = "execution image block transfer value is invalid";
                                return false;
                            }
                            destination.push_back({value, source});
                        }
                    }
                    } else {
                        const auto end = block.first_instruction + block.instruction_count;
                        while (plan.first_non_phi < end && body.instructions[plan.first_non_phi].opcode == VJ_CPP_OPCODE_PHI) {
                            const auto& phi = body.instructions[plan.first_non_phi++];
                            for (std::uint32_t input = 0; input < phi.phi_input_count; ++input) {
                                const auto incoming = body.phi_inputs[phi.first_phi_input + input];
                                plan.incoming[incoming.predecessor].push_back({phi.result, incoming.value});
                            }
                        }
                    }
                } else {
                    const auto end = block.first_instruction + block.instruction_count;
                    while (plan.first_non_phi < end && body.instructions[plan.first_non_phi].opcode == VJ_CPP_OPCODE_PHI) {
                        const auto& phi = body.instructions[plan.first_non_phi++];
                        for (std::uint32_t input = 0; input < phi.phi_input_count; ++input) {
                            const auto incoming = body.phi_inputs[phi.first_phi_input + input];
                            plan.incoming[incoming.predecessor].push_back({phi.result, incoming.value});
                        }
                    }
                }
                function.blocks.push_back(std::move(plan));
            }
            if (measure_function_parts) block_plan_ms += elapsed_ms(block_started, Clock::now());
            if (measure_function_parts) frame_block_ms += elapsed_ms(frame_started, Clock::now());
            std::vector<ComponentParameter> parameters;
            for(std::size_t arg=0;arg<body.parameters.size();++arg){
                const auto& parameter=body.parameters[arg];
                parameters.push_back({static_cast<std::uint32_t>(arg),result->functions_[index].local_base+parameter.local_slot});
                if(parameter.value!=UINT32_MAX)parameters.push_back({static_cast<std::uint32_t>(arg),parameter.value});
            }
            const auto target_started = measure_function_parts ? Clock::now() : Clock::time_point{};
            function.target = ComponentCallTarget::freeze(function.frame, signatures[index], parameters, error,
                body.descriptor.asynchronous ? std::optional(completions[index]) : std::nullopt);
            if(!function.target) {
                error = "function plan target failed for function=" + std::to_string(index) +
                    " (params=" + std::to_string(body.parameters.size()) +
                    ", values=" + std::to_string(body.descriptor.value_count) +
                    ", locals=" + std::to_string(body.descriptor.local_count) +
                    ", local_base=" + std::to_string(result->functions_[index].local_base) + "): " + error;
                return false;
            }
            if (measure_function_parts) call_target_ms += elapsed_ms(target_started, Clock::now());
            // Root maps are materialized on first collection use. Complete
            // static validation remains eager; this only moves execution-only
            // GC metadata out of ordinary startup.
            const auto operations_started = measure_function_parts ? Clock::now() : Clock::time_point{};
            bool image_records_complete = false;
            if constexpr (image_restore) {
                image_records_complete = image &&
                    image->operations[index].size() == body.instructions.size() &&
                    image->native_instructions[index].size() == body.instructions.size();
            }
            if (image_records_complete) {
                if (!image->operations[index].empty() &&
                    image->operations[index].size() != body.instructions.size()) {
                    error = "execution image operation count differs from admitted body";
                    return false;
                }
                if (!image->native_instructions[index].empty() &&
                    image->native_instructions[index].size() != body.instructions.size()) {
                    error = "execution image native instruction count differs from admitted body";
                    return false;
                }
                // Validate every immutable record before publication, but do
                // not allocate runtime operation objects for unused functions.
                const auto slot_for = [&](std::uint32_t value) {
                    NativeValueSlot slot;
                    slot.value = value;
                    if (value == UINT32_MAX || value >= function.frame->ranges().values.size()) return slot;
                    const auto range = function.frame->ranges().values[value];
                    if (range.shape == UINT32_MAX) return slot;
                    const auto& owner = *function.frame->owner();
                    slot.shape = range.shape;
                    slot.offset = range.offset;
                    slot.words = owner.layouts()[range.shape].words;
                    slot.binding = function.frame->binding_index(value);
                    slot.scalar = owner.layouts()[range.shape].kind == ValueLayoutKind::Scalar;
                    slot.boolean = owner.graph().nodes()[range.shape].kind == IR_TYPE_I1;
                    return slot;
                };
                std::vector<NativeInstruction> restored_native;
                restored_native.reserve(image->native_instructions[index].size());
                auto normalized_operations = std::make_shared<std::vector<CheckedSourceProgram::ExecutionImage::Operation>>();
                normalized_operations->reserve(image->operations[index].size());
                for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                    const auto operation_restore_started = measure_function_parts ? Clock::now() : Clock::time_point{};
                    auto encoded = image->operations[index][instruction];
                    if (encoded.function != index || encoded.instruction != instruction ||
                        encoded.kind > static_cast<std::uint8_t>(ComponentOperationPlan::Kind::String)) {
                        error = "execution image operation identity or kind is invalid";
                        return false;
                    }
                    const auto& ranges = function.frame->ranges().values;
                    if (encoded.result < ranges.size()) encoded.result_shape = ranges[encoded.result].shape;
                    const auto kind = static_cast<ComponentOperationPlan::Kind>(encoded.kind);
                    const bool constructs_without_operands = kind == ComponentOperationPlan::Kind::RecordBuild ||
                        kind == ComponentOperationPlan::Kind::ArrayBuild || kind == ComponentOperationPlan::Kind::VariantBuild ||
                        kind == ComponentOperationPlan::Kind::OptionalNone || kind == ComponentOperationPlan::Kind::OptionalWrap;
                    const bool aggregate_operation=kind!=ComponentOperationPlan::Kind::Boundary &&
                        kind!=ComponentOperationPlan::Kind::Literal && kind!=ComponentOperationPlan::Kind::String;
                    if (aggregate_operation) {
                        if (!constructs_without_operands && !encoded.operands.empty() && encoded.operands.front().value < ranges.size())
                            encoded.aggregate_shape = ranges[encoded.operands.front().value].shape;
                        else if (encoded.result < ranges.size()) encoded.aggregate_shape = ranges[encoded.result].shape;
                    }
                    const std::span<const VjCppScalarCfgCallArgument> restored_operands(
                        encoded.operands.data(), encoded.operands.size());
                    if (!ComponentOperationPlan::restore(
                            encoded.function, encoded.instruction,
                            static_cast<ComponentOperationPlan::Kind>(encoded.kind),
                            encoded.result, encoded.result_shape, encoded.aggregate_shape,
                            encoded.literal, encoded.string, encoded.module, *function.frame,
                            restored_operands, error)) return false;
                    if (measure_function_parts)
                        operation_restore_ms += elapsed_ms(operation_restore_started, Clock::now());
                    const auto native_decode_started = measure_function_parts ? Clock::now() : Clock::time_point{};
                    NativeInstruction native = image->native_instructions[index][instruction];
                    // Slots are derived from the authenticated current frame;
                    // the image stores instruction identity, not stale offsets
                    // from an earlier frame packing generation.
                    native.result_slot = slot_for(native.result);
                    native.left_slot = slot_for(native.left);
                    native.right_slot = slot_for(native.right);
                    native.result_binding = native.result_slot.binding;
                    native.left_binding = native.left_slot.binding;
                    native.right_binding = native.right_slot.binding;
                    if (!native.valid_tags()) {
                        error = "execution image native instruction kind is invalid";
                        return false;
                    }
                    const auto valid_slot = [&](const NativeValueSlot& slot) {
                        if (slot.value == UINT32_MAX || slot.shape == UINT32_MAX) return true;
                        const auto& ranges = function.frame->ranges().values;
                        if (slot.value >= ranges.size() || ranges[slot.value].shape == UINT32_MAX ||
                            ranges[slot.value].shape != slot.shape) return false;
                        const auto& layout = function.frame->owner()->layouts()[slot.shape];
                        return slot.offset == ranges[slot.value].offset && slot.words == layout.words &&
                            slot.binding == function.frame->binding_index(slot.value);
                    };
                    // Boundary instructions are dispatched through the
                    // checked host/runtime contract and do not consume native
                    // value slots. Their result may intentionally be a
                    // semantic handle whose frame shape is resolved by the
                    // boundary executor rather than this scalar fast path.
                    const bool slots_required = native.kind != NativeInstruction::Kind::Boundary;
                    if (slots_required && (!valid_slot(native.result_slot) || !valid_slot(native.left_slot) ||
                        !valid_slot(native.right_slot))) {
                        error = "execution image native slot differs from its frame (function=" +
                            std::to_string(index) + ", instruction=" + std::to_string(instruction) +
                            ", result=" + std::to_string(native.result_slot.value) + "/" +
                            std::to_string(native.result_slot.shape) + ", left=" +
                            std::to_string(native.left_slot.value) + "/" +
                            std::to_string(native.left_slot.shape) + ", right=" +
                            std::to_string(native.right_slot.value) + "/" +
                            std::to_string(native.right_slot.shape) + ")";
                        return false;
                    }
                    if (measure_function_parts)
                        native_decode_ms += elapsed_ms(native_decode_started, Clock::now());
                    restored_native.push_back(native);
                    normalized_operations->push_back(std::move(encoded));
                }
                const auto frame = function.frame;
                function.operations.set_lazy(body.instructions.size(),
                    [frame, normalized_operations](auto& materialized) {
                        for (const auto& encoded : *normalized_operations) {
                            const std::span<const VjCppScalarCfgCallArgument> operands(
                                encoded.operands.data(), encoded.operands.size());
                            materialized.push_back(ComponentOperationPlan::restore_authenticated(
                                encoded.function, encoded.instruction,
                                static_cast<ComponentOperationPlan::Kind>(encoded.kind),
                                encoded.result, encoded.result_shape, encoded.aggregate_shape,
                                encoded.literal, encoded.string, encoded.module, *frame, operands));
                        }
                    });
                function.native_storage = std::move(restored_native);
                function.native_instructions = std::span<const NativeInstruction>(function.native_storage);
            if (selected_function == source->entry_function())
                vj::runtime::startup_trace_process_event("cpp.plan.entry-operations", 0.0);
            } else {
                function.operations.reserve(body.instructions.size());
                function.native_storage.reserve(body.instructions.size());
                for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                    const auto operation_restore_started = measure_function_parts ? Clock::now() : Clock::time_point{};
                    auto operation = ComponentOperationPlan::resolve(static_cast<std::uint32_t>(index),
                        static_cast<std::uint32_t>(instruction), body.instructions[instruction],
                        body.call_arguments, *function.frame, error);
                    if (!operation) return false;
                    if (measure_function_parts)
                        operation_restore_ms += elapsed_ms(operation_restore_started, Clock::now());
                    const auto& op = body.instructions[instruction];
                    const auto kind = operation->kind();
                    const auto native_decode_started = measure_function_parts ? Clock::now() : Clock::time_point{};
                    NativeInstruction decoded;
                    decoded.result = op.result; decoded.left = op.left; decoded.right = op.right;
                    if (op.result_type == VJ_CPP_SCALAR_VOID)
                        decoded.result = UINT32_MAX;
                    decoded.target = op.target_function;
                    if (op.opcode == VJ_CPP_OPCODE_STORE_LOCAL) {
                        decoded.result = result->functions_[index].local_base + op.local_slot;
                    } else if (op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL) {
                        decoded.left = result->functions_[index].local_base + op.local_slot;
                    } else if ((kind == ComponentOperationPlan::Kind::RecordCopy ||
                                kind == ComponentOperationPlan::Kind::ArrayCopy) &&
                               operation->operands().size() == 1) {
                        decoded.left = operation->operands()[0].value;
                    }
                    const auto binding_for = [&](std::uint32_t value) {
                        return value == UINT32_MAX ? UINT32_MAX : function.frame->binding_index(value);
                    };
                    const auto slot_for = [&](std::uint32_t value) {
                        NativeValueSlot slot;
                        slot.value = value;
                        if (value == UINT32_MAX || value >= function.frame->ranges().values.size()) return slot;
                        const auto range = function.frame->ranges().values[value];
                        if (range.shape == UINT32_MAX) return slot;
                        const auto& owner = *function.frame->owner();
                        slot.shape = range.shape; slot.offset = range.offset;
                        slot.words = owner.layouts()[range.shape].words;
                        slot.binding = function.frame->binding_index(value);
                        slot.scalar = owner.layouts()[range.shape].kind == ValueLayoutKind::Scalar;
                        slot.boolean = owner.graph().nodes()[range.shape].kind == IR_TYPE_I1;
                        return slot;
                    };
                    decoded.result_binding = binding_for(decoded.result);
                    decoded.left_binding = binding_for(decoded.left);
                    decoded.right_binding = binding_for(decoded.right);
                    decoded.result_slot = slot_for(decoded.result);
                    decoded.left_slot = slot_for(decoded.left);
                    decoded.right_slot = slot_for(decoded.right);
                    switch (op.opcode) {
                    case VJ_CPP_OPCODE_CALL_DIRECT: decoded.kind = NativeInstruction::Kind::DirectCall; break;
                    case VJ_CPP_OPCODE_STORE_LOCAL: decoded.kind = NativeInstruction::Kind::StoreLocal; break;
                    case VJ_CPP_OPCODE_LOAD_LOCAL: decoded.kind = NativeInstruction::Kind::LoadLocal; break;
                    case VJ_CPP_OPCODE_LOAD_GLOBAL: decoded.kind = NativeInstruction::Kind::LoadGlobal; break;
                    case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                    case VJ_CPP_OPCODE_FLOAT_CONSTANT: decoded.kind = NativeInstruction::Kind::ScalarConstant; break;
                    case VJ_CPP_OPCODE_FUNCTION_ID: decoded.kind = NativeInstruction::Kind::FunctionConstant; break;
                    case VJ_CPP_OPCODE_ADD_INT: decoded.kind = NativeInstruction::Kind::ScalarBinary; decoded.binary = NativeInstruction::Binary::AddInt; break;
                    case VJ_CPP_OPCODE_SUBTRACT_INT: decoded.kind = NativeInstruction::Kind::ScalarBinary; decoded.binary = NativeInstruction::Binary::SubtractInt; break;
                    case VJ_CPP_OPCODE_MULTIPLY_INT: decoded.kind = NativeInstruction::Kind::ScalarBinary; decoded.binary = NativeInstruction::Binary::MultiplyInt; break;
                    case VJ_CPP_OPCODE_LESS_THAN_INT: decoded.kind = NativeInstruction::Kind::ScalarBinary; decoded.binary = NativeInstruction::Binary::LessThanInt; break;
                    case VJ_CPP_OPCODE_EQUAL_INT: decoded.kind = NativeInstruction::Kind::ScalarBinary; decoded.binary = NativeInstruction::Binary::EqualInt; break;
                    case VJ_CPP_OPCODE_EQUAL_BOOL: decoded.kind = NativeInstruction::Kind::ScalarBinary; decoded.binary = NativeInstruction::Binary::EqualBool; break;
                    case VJ_CPP_OPCODE_ADD_FLOAT: decoded.kind = NativeInstruction::Kind::FloatBinary; decoded.binary = NativeInstruction::Binary::AddFloat; break;
                    case VJ_CPP_OPCODE_SUBTRACT_FLOAT: decoded.kind = NativeInstruction::Kind::FloatBinary; decoded.binary = NativeInstruction::Binary::SubtractFloat; break;
                    case VJ_CPP_OPCODE_MULTIPLY_FLOAT: decoded.kind = NativeInstruction::Kind::FloatBinary; decoded.binary = NativeInstruction::Binary::MultiplyFloat; break;
                    case VJ_CPP_OPCODE_DIVIDE_FLOAT: decoded.kind = NativeInstruction::Kind::FloatBinary; decoded.binary = NativeInstruction::Binary::DivideFloat; break;
                    case VJ_CPP_OPCODE_LESS_THAN_FLOAT: decoded.kind = NativeInstruction::Kind::FloatBinary; decoded.binary = NativeInstruction::Binary::LessThanFloat; break;
                    case VJ_CPP_OPCODE_EQUAL_FLOAT: decoded.kind = NativeInstruction::Kind::ScalarBinary; decoded.binary = NativeInstruction::Binary::EqualFloat; break;
                    case VJ_CPP_OPCODE_INT_TO_FLOAT: decoded.kind = NativeInstruction::Kind::ScalarUnary; break;
                    default:
                        if ((kind == ComponentOperationPlan::Kind::RecordCopy ||
                             kind == ComponentOperationPlan::Kind::ArrayCopy) &&
                            operation->operands().size() == 1)
                            decoded.kind = NativeInstruction::Kind::AggregateCopy;
                        else if (operation->nonallocating())
                            decoded.kind = NativeInstruction::Kind::NonallocatingPlan;
                        else if (kind == ComponentOperationPlan::Kind::String &&
                                 ComponentStringContract::baseline_safe(operation->string_identity()))
                            decoded.kind = NativeInstruction::Kind::InlineString;
                        else if (kind == ComponentOperationPlan::Kind::Boundary)
                            decoded.kind = NativeInstruction::Kind::Boundary;
                        break;
                    }
                    function.native_storage.push_back(decoded);
                    if (measure_function_parts)
                        native_decode_ms += elapsed_ms(native_decode_started, Clock::now());
                    function.operations.push_back(std::move(*operation));
                }
                function.native_instructions = std::span<const NativeInstruction>(function.native_storage);
            }
            if (measure_function_parts) operation_plan_ms += elapsed_ms(operations_started, Clock::now());
            auto published = std::make_shared<FunctionPlan>(std::move(function));
            if constexpr (!image_restore) {
                // The native span borrows the owned vector. Rebind it after
                // moving the local plan into its stable descriptor slot rather
                // than relying on allocator-dependent move address stability.
                published->native_instructions = std::span<const NativeInstruction>(published->native_storage);
            }
            result->functions_[index].executable = std::move(published);
            return true;

        });
        for (const auto& state : result->function_plan_states_) {
            std::lock_guard guard(state->mutex);
            state->builder = function_plan_builder;
        }
        // Validate package capabilities against the one frozen closure index.
        // Every package view borrows the one linked checked program.
        if (linked_metadata && !result->package_units_.empty()) {
            std::unordered_set<CheckedPackageId,CheckedPackageIdHash> executable_packages;
            for (const auto& id:linked_metadata->body_order()) executable_packages.insert(id.package);
            if (result->package_units_.size()!=executable_packages.size()) {
                error="component package views do not cover their executable owners";return {};
            }
            const auto primary = linked_metadata->primary_package();
            if (primary) {
                // PublicationView already holds the source body lock. Read
                // its protected table rather than reacquiring that mutex.
                const auto entry=result->linked_program_->function_identity(result->source_->owned_tables().entry_);
                if (!entry || entry->package!=*primary) {
                    error="linked primary package does not own the program entry";return {};
                }
                for (const auto& [package, unit] : result->package_units_) {
                    if (!unit || !linked_metadata->contains_package(package)) {
                        error = "component package closure is missing an admitted unit";
                        return {};
                    }
                    for (const auto& binding : unit->bindings()) {
                        if (result->linked_program_->function_index({package,binding.symbol})!=binding.slot) {
                            error = "package closure contains an unauthenticated body";
                            return {};
                        }
                    }
                }
                const auto& global_rows = result->source_->owned_tables().global_bindings_;
                std::unordered_set<CheckedGlobalId, CheckedGlobalIdHash> canonical_global_ids;
                std::unordered_set<CheckedPackageId, CheckedPackageIdHash> explicit_global_packages;
                if (const auto& storage_catalog = result->source_->storage_unit_catalog(); storage_catalog && !storage_catalog->empty() && std::any_of(storage_catalog->begin(), storage_catalog->end(), [](const auto& unit) { return unit->has_explicit_global_authority(); })) {
                    for (const auto& storage : *storage_catalog) if (storage->has_explicit_global_authority()) {
                        for (const auto& id : storage->canonical_global_owners()) canonical_global_ids.insert(id);
                        if (storage->module_owner()) explicit_global_packages.insert(storage->module_owner()->package);
                        else if (!storage->identities().empty()) explicit_global_packages.insert(storage->identities().front().package);
                    }
                    for (const auto& row : global_rows)
                        if (row.role == CheckedGlobalRole::Definition && !explicit_global_packages.count(row.id.package)) canonical_global_ids.insert(row.id);
                } else
                    for (const auto& row : global_rows)
                        if (row.role == CheckedGlobalRole::Definition) canonical_global_ids.insert(row.id);
                std::vector<std::uint8_t> global_owner_seen(global_rows.size(), 0);
                for (const auto& [package, unit] : result->package_units_) {
                    for (const auto& owned : unit->global_definitions()) {
                        if (owned.slot >= global_rows.size() ||
                            global_rows[owned.slot] != owned.binding ||
                            owned.binding.role != CheckedGlobalRole::Definition ||
                            owned.binding.id.package != package || global_owner_seen[owned.slot]) {
                            error = "component package closure contains an unauthenticated global owner";
                            return {};
                        }
                        global_owner_seen[owned.slot] = 1;
                    }
                }
                for (std::size_t slot = 0; slot < global_rows.size(); ++slot) {
                    if (global_rows[slot].role == CheckedGlobalRole::Definition && canonical_global_ids.count(global_rows[slot].id) && !global_owner_seen[slot]) {
                        error = "component package closure omits a global definition owner";
                        return {};
                    }
                }
                for (const auto& relocation : linked_metadata->relocations()) {
                    const auto caller = result->package_unit(relocation.caller.package);
                    const auto target = result->package_unit(relocation.target.package);
                    if (!caller || !target || !caller->contains_symbol(relocation.caller.symbol) ||
                        !target->contains_symbol(relocation.target.symbol)) {
                        error = "package closure relocation has no authenticated body owner";
                        return {};
                    }
                    const auto signature = target->signature_word(relocation.target.symbol);
                    if (!signature || *signature != relocation.signature_word) {
                        error = "package closure relocation signature differs from its target unit";
                        return {};
                    }
                    const auto asynchronous = target->asynchronous(relocation.target.symbol);
                    if (!asynchronous || *asynchronous != relocation.asynchronous) {
                        error = "package closure relocation differs from its target asynchronous contract";
                        return {};
                    }
                }
            }
        }
        for (std::uint32_t function = 0; function < bodies.size(); ++function) {
            const auto materialized = publication.materialized(function);
            if (materialized.body && !result->validate_materialized_references(function,
                    *materialized.body, materialized.references, error)) return {};
        }
        if (linked_metadata && result->linked_program_) {
            for (const auto& reference:linked_metadata->relocations()) {
                if (reference.kind!=CheckedFunctionReferenceKind::FunctionValue) continue;
                const auto caller=result->linked_program_->function_index(reference.caller);
                const auto target=result->linked_program_->function_index(reference.target);
                if (!caller || !target || *caller>=bodies.size() || *target>=bodies.size()) {
                    error="function-value reference has no canonical owner index";return {};
                }
                const auto& body=bodies[*caller];
                if (body.descriptor.entry_block==VJ_CPP_LAZY_FUNCTION_ENTRY) continue;
                if (reference.caller_instruction>=body.instructions.size()) {
                    error="function-value reference instruction is outside its owner";return {};
                }
                const auto& op=body.instructions[reference.caller_instruction];
                if (op.opcode!=VJ_CPP_OPCODE_FUNCTION_ID || op.target_function!=*target || op.immediate!=*target) {
                    error="function-value reference differs from its canonical instruction";return {};
                }
            }
            for (std::uint32_t caller=0;caller<bodies.size();++caller) {
                const auto owner=result->linked_program_->function_identity(caller);
                for (std::uint32_t index=0;index<bodies[caller].instructions.size();++index) {
                    const auto& op=bodies[caller].instructions[index];
                    if (op.opcode!=VJ_CPP_OPCODE_FUNCTION_ID) continue;
                    const auto target=result->linked_program_->function_identity(op.target_function);
                    if (!owner || !target || op.immediate!=op.target_function) {
                        error="function value has no resolved canonical owner";return {};
                    }
                    const auto expected=linked_metadata->relocation_target(*owner,index);
                    const auto materialized = publication.materialized(caller);
                    const CheckedFunctionRelocation* deferred = nullptr;
                    if (materialized.references) {
                        const auto found = std::lower_bound(materialized.references->begin(), materialized.references->end(), index,
                            [](const auto& row, std::uint32_t instruction) { return row.caller_instruction < instruction; });
                        if (found != materialized.references->end() && found->caller_instruction == index) deferred = &*found;
                    }
                    if ((expected && (*expected!=*target || linked_metadata->reference_kind(*owner,index)!=CheckedFunctionReferenceKind::FunctionValue)) ||
                        (deferred && (deferred->caller != *owner || deferred->target != *target || deferred->kind != CheckedFunctionReferenceKind::FunctionValue)) ||
                        (!expected && !deferred && owner->package!=target->package)) {
                        error="function value has no exact authenticated package reference";return {};
                    }
                }
            }
        }
        profile_phase("cpp.freeze.function-descriptors");
        std::vector<std::pair<std::size_t, std::size_t>> call_indices;
        double call_index_collection_ms = 0.0;
        double closure_site_ms = 0.0;
        double indirect_site_ms = 0.0;
        double direct_site_ms = 0.0;
        const auto call_index_collection_started = Clock::now();
        const auto& execution_image = result->execution_image_;
        std::unordered_map<std::uint64_t, const CheckedSourceProgram::ExecutionImage::CallSite*> encoded_sites;
        if constexpr (image_restore) {
            encoded_sites.reserve(execution_image->call_sites.size());
            call_indices.reserve(execution_image->call_sites.size());
            for (const auto& encoded : execution_image->call_sites) {
                // Call-site records are an optional persisted optimization.
                // A body/table generation remains authoritative; stale or
                // partial records are discarded and rebuilt at the first real
                // entry instead of making image hydration fail before launch.
                if (encoded.caller >= bodies.size() ||
                    encoded.instruction >= bodies[encoded.caller].instructions.size()) continue;
                const auto opcode = bodies[encoded.caller].instructions[encoded.instruction].opcode;
                const auto expected = encoded.kind == 0 ? VJ_CPP_OPCODE_CALL_DIRECT :
                    (encoded.kind == 1 ? VJ_CPP_OPCODE_CALL_INDIRECT : VJ_CPP_OPCODE_MAKE_CLOSURE);
                if (opcode != expected) continue;
                const auto key = (static_cast<std::uint64_t>(encoded.caller) << 32) | encoded.instruction;
                if (!encoded_sites.emplace(key, &encoded).second) {
                    error = "execution image contains duplicate call-site identities";
                    return {};
                }
                call_indices.emplace_back(encoded.caller, encoded.instruction);
            }
            // An ordinary checked image may intentionally omit its call-site
            // catalog.  Preserve the stable slot/index contract for every
            // admitted call, but leave the site itself demand-driven.  This
            // lets the first real entry materialize its own site without
            // rebuilding every frame/call edge during image load.
            for (std::size_t caller = 0; caller < bodies.size(); ++caller) {
                for (std::size_t index = 0; index < bodies[caller].instructions.size(); ++index) {
                    const auto opcode = bodies[caller].instructions[index].opcode;
                    if (opcode != VJ_CPP_OPCODE_MAKE_CLOSURE &&
                        opcode != VJ_CPP_OPCODE_CALL_INDIRECT &&
                        opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
                    const auto key = (static_cast<std::uint64_t>(caller) << 32) | index;
                    if (!encoded_sites.contains(key)) call_indices.emplace_back(caller, index);
                }
            }
        } else {
            for (std::size_t caller = 0; caller < bodies.size(); ++caller)
                for (std::size_t index = 0; index < bodies[caller].instructions.size(); ++index)
                    if (bodies[caller].instructions[index].opcode == VJ_CPP_OPCODE_MAKE_CLOSURE ||
                        bodies[caller].instructions[index].opcode == VJ_CPP_OPCODE_CALL_INDIRECT ||
                        bodies[caller].instructions[index].opcode == VJ_CPP_OPCODE_CALL_DIRECT)
                        call_indices.emplace_back(caller, index);
        }
        // Reserve deterministic, stable slots up front. Per-caller builders
        // may then publish into disjoint elements without resizing a vector
        // that execution code can concurrently read.
        std::size_t direct_count = 0, closure_count = 0, indirect_count = 0;
        for (const auto [caller, index] : call_indices) {
            const auto& call = bodies[caller].instructions[index];
            auto& function = result->functions_[caller];
            if (call.opcode == VJ_CPP_OPCODE_CALL_DIRECT)
                function.direct_indices[index] = direct_count++;
            else if (call.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                function.closure_indices[index] = closure_count++;
                if (call.target_function < result->functions_.size())
                    result->functions_[call.target_function].closure_code = true;
            } else if (call.opcode == VJ_CPP_OPCODE_CALL_INDIRECT)
                function.indirect_indices[index] = indirect_count++;
        }
        result->direct_sites_.resize(direct_count);
        result->closure_sites_.resize(closure_count);
        result->indirect_sites_.resize(indirect_count);
        call_index_collection_ms = std::chrono::duration<double, std::milli>(
            Clock::now() - call_index_collection_started).count();
        // Plan publication follows call-site index admission, but remains
        // demand-driven for both source and artifact execution. Function plans
        // copy the stable direct/closure/indirect index vectors; installing
        // their builders here preserves that snapshot without constructing
        // frames for functions that are never entered.
        auto call_indices_owner = std::make_shared<const std::vector<std::pair<std::size_t, std::size_t>>>(call_indices);
        auto encoded_sites_owner = std::make_shared<const decltype(encoded_sites)>(std::move(encoded_sites));
        std::weak_ptr<CheckedComponentProgram> weak_result = result;
        auto call_site_builder = std::make_shared<const CallSiteState::Builder>(
            [weak_result, source = result->source_, bodies, signatures,
             call_indices_owner, encoded_sites_owner, max_words]
            (std::uint32_t selected_caller, std::uint32_t selected_instruction, std::string& error) -> bool {
        auto result = weak_result.lock();
        if (!result) { error = "call-site owner retired before materialization"; return false; }
        // Planning is the demand boundary; body lookup never returns a lazy
        // declaration or performs allocating metadata copies.
        if (!result->ensure_function_plan(selected_caller, error)) return false;
        const auto caller_owner = result->executable_body(selected_caller);
        if (!caller_owner) { error = "call-site caller has no executable body"; return false; }
        // Source-owned lazy declarations retain only parameter facts. Once a
        // caller is materialized, its body roots are authoritative for the
        // complete local frame and may include locals introduced by the body.
        // A source-lazy declaration starts with parameter roots only.  The
        // executable body can add physical locals for scoped bindings and
        // closure captures, so accepting the shorter provisional root table
        // here makes a valid capture address a different frame shape at
        // runtime.  Materialize one complete root vector per body and fill
        // any missing slots from the body's canonical STORE_LOCAL facts.
        std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> complete_local_roots;
        const auto local_extent = [](const CheckedFunctionTables& body) {
            std::uint32_t extent = body.descriptor.local_count;
            for (const auto& instruction : body.instructions) {
                if ((instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ||
                     instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL) &&
                    instruction.local_slot < UINT32_MAX)
                    extent = std::max(extent, instruction.local_slot + 1);
            }
            return extent;
        };
        const auto local_words_for = [&](std::uint32_t function,
            const std::shared_ptr<const CheckedFunctionTables>& body)
            -> std::span<const std::uint32_t> {
            if (!body) return {};
            const auto extent = local_extent(*body);
            auto [it, inserted] = complete_local_roots.try_emplace(function);
            if (inserted) {
                auto& roots = it->second;
                roots.assign(extent, 0);
                const auto admitted_locals = source->admitted_local_roots_view(function);
                std::copy_n(admitted_locals.begin(),
                    std::min(admitted_locals.size(), roots.size()), roots.begin());
                std::copy_n(body->local_type_roots.begin(),
                    std::min(body->local_type_roots.size(), roots.size()), roots.begin());
                for (const auto& instruction : body->instructions) {
                    if (instruction.opcode != VJ_CPP_OPCODE_STORE_LOCAL ||
                        instruction.local_slot >= roots.size() ||
                        instruction.left >= body->value_type_roots.size()) continue;
                    if (body->value_type_roots[instruction.left])
                        roots[instruction.local_slot] = body->value_type_roots[instruction.left];
                }
            }
            return it->second;
        };
        const auto caller_local_words = local_words_for(selected_caller, caller_owner);
        // Materialized bodies are published with capture indices relocated into
        // the generation-owned table.  The private resource slice is retained
        // for provenance and must never be indexed by an instruction after
        // publication; doing so mixes two identity domains and can read a
        // different closure's source local.  Call-site admission therefore
        // resolves every capture row through the canonical generation owner.
        // Published bodies use one generation-owned capture address space.
        // Private lowering pools remain provenance only and are never indexed
        // by admission or execution after publication.
        // Deferred publication appends capture records to the source owner's
        // canonical table. Snapshot that table under the same publication
        // lock so another function's lowering cannot reallocate the vector
        // while this call-site admission reads a capture range.
        const auto captures_owner = source->capture_table_snapshot();
        const auto* captures = captures_owner.get();
        double closure_site_ms = 0.0, indirect_site_ms = 0.0, direct_site_ms = 0.0;
        bool admitted_call = false;
        {
            std::lock_guard index_guard(result->call_site_index_mutex_);
            admitted_call = selected_caller < result->call_site_instruction_kinds_.size() &&
                selected_instruction < result->call_site_instruction_kinds_[selected_caller].size() &&
                result->call_site_instruction_kinds_[selected_caller][selected_instruction] != 0;
        }
        if (selected_instruction >= caller_owner->instructions.size() || !admitted_call) {
            error = "requested call-site instruction is not an admitted call";
            return false;
        }
        for (const auto [caller, index] : std::array<std::pair<std::size_t, std::size_t>, 1>{{
                 {selected_caller, selected_instruction}}}) {
                const auto site_started = Clock::now();
                const auto& call = caller_owner->instructions[index];
                if (call.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                    // A closure capture validates the caller immediately. The
                    // target is deliberately not materialized here: function
                    // objects and target code are separate runtime products.
                    // The target's final capture slots are validated when the
                    // closure is invoked, after its body has been admitted.
                    if (call.target_function >= result->functions_.size()) {
                        error = "closure target is outside the admitted component";
                        return {};
                    }
                    const auto target_body = result->executable_body(call.target_function);
                    if (!result->body_certificate(call.target_function)) {
                        error = "closure target has no admitted declaration";
                        return {};
                    }
                    const bool target_lazy = !target_body;
                    const auto closure_signature =
                        call.result < caller_owner->value_type_roots.size() &&
                        caller_owner->value_type_roots[call.result]
                        ? caller_owner->value_type_roots[call.result]
                        : signatures[call.target_function];
                    if (!closure_signature) {
                        error = "closure site has no admitted callable signature (caller=" +
                            std::to_string(caller) + ", instruction=" + std::to_string(index) +
                            ", target=" + std::to_string(call.target_function) +
                            ", result=" + std::to_string(call.result) + ")";
                        return {};
                    }
                    ClosureSite site{static_cast<std::uint32_t>(caller), static_cast<std::uint32_t>(index),
                        call.target_function, closure_signature, {}, 0, {}, {}};
                    if (result->linked_program_) {
                        const auto caller_identity = result->linked_program_->function_identity(caller);
                        const auto target_identity = result->linked_program_->function_identity(call.target_function);
                    if (!caller_identity || !target_identity) {
                            error = "linked closure lacks authenticated caller or target body owner";
                            return {};
                        }
                        site.caller_identity = *caller_identity;
                        site.target_identity = *target_identity;
                    }
                    const CheckedSourceProgram::ExecutionImage::CallSite* encoded_closure = nullptr;
                    if constexpr (image_restore) {
                        const auto key = (static_cast<std::uint64_t>(caller) << 32) | index;
                        const auto found = encoded_sites_owner->find(key);
                        if (found != encoded_sites_owner->end() && found->second->kind == 2)
                            encoded_closure = found->second;
                        if (encoded_closure && encoded_closure->captures.size() != call.reserved2) {
                            error = "execution image closure capture count differs from admitted instruction";
                            return {};
                        }
                    }
                    for (std::uint32_t c = 0; c < call.reserved2; ++c) {
                        const auto& encoded = encoded_closure ? encoded_closure->captures[c]
                            : CheckedSourceProgram::ExecutionImage::CallSite::Capture{};
                        std::uint32_t source_local = 0, target_local = 0, source_word = 0, width = 0;
                        bool shared = false;
                        if (encoded_closure) {
                            source_local = encoded.source_local;
                            target_local = encoded.target_local;
                            source_word = encoded.type_word;
                            shared = encoded.shared;
                            width = encoded.words;
                        } else {
                            const auto target_local_words = local_words_for(call.target_function, target_body);
                            if (call.reserved > captures->size() ||
                                call.reserved2 > captures->size() - call.reserved) {
                                error = "closure capture range is outside the generation capture table";
                                return {};
                            }
                            const auto capture_index = static_cast<std::size_t>(call.reserved) + c;
                            if (capture_index >= captures->size()) {
                                error = "closure capture index escaped the generation capture table";
                                return {};
                            }
                            const auto& capture = captures->at(capture_index);
                            if (capture.source_local_slot >= caller_local_words.size() ||
                                (!target_lazy && capture.target_local_slot >= target_local_words.size())) {
                                error = "closure capture slot is outside the admitted body";
                                error += " (caller=" + std::to_string(caller) +
                                    ", instruction=" + std::to_string(index) +
                                    ", target=" + std::to_string(call.target_function) +
                                    ", capture=" + std::to_string(c) +
                                    ", sourceSlot=" + std::to_string(capture.source_local_slot) +
                                    ", sourceWords=" + std::to_string(caller_local_words.size()) +
                                    ", targetSlot=" + std::to_string(capture.target_local_slot) +
                                    ", targetWords=" + std::to_string(target_local_words.size()) +
                                    ", targetLazy=" + (target_lazy ? "1" : "0") + ")";
                                return {};
                            }
                            source_local = capture.source_local_slot;
                            target_local = capture.target_local_slot;
                            source_word = caller_local_words[source_local];
                            shared = capture.mode == VJ_CPP_CAPTURE_SHARED_CELL;
                            width = shared ? std::uint32_t{1} : result->shapes_->layouts()[source_word - 1].words;
                        }
                        if (source_local >= caller_local_words.size()) {
                            error = "execution image closure local is outside admitted frame";
                            return {};
                        }
                        if (source_word != caller_local_words[source_local]) {
                            error = "frozen capture source/target canonical types differ"; return {};
                        }
                        const auto target_local_words = local_words_for(
                            call.target_function, target_body);
                        if (!target_lazy &&
                            (target_local >= target_local_words.size() ||
                             source_word != target_local_words[target_local])) {
                            error = "frozen capture source/target canonical types differ"; return {};
                        }
                        if(!source_word || source_word-1>=result->shapes_->layouts().size() ||
                            result->shapes_->graph().identity(source_word-1)!=std::optional(source_word)){
                            error="frozen capture requires an admitted canonical type";return {};
                        }
                        if (encoded_closure) {
                            if (encoded.offset != site.payload_words || encoded.words != width) {
                                error = "execution image closure capture differs from admitted capture";
                                return {};
                            }
                        }
                        if(width>max_words-site.payload_words){
                            error="closure capture payload exceeds its admitted budget";return {};
                        }
                        site.captures.push_back({source_local,target_local,
                            source_word,shared,site.payload_words,width});
                        site.payload_words+=width;
                    }
                    site.published = true;
                    result->closure_sites_[result->functions_[caller].closure_indices[index]] = std::move(site);
                    closure_site_ms += std::chrono::duration<double, std::milli>(
                        Clock::now() - site_started).count();
                    continue;
                }
                if (call.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
                    std::vector<std::uint32_t> arguments;
                    for (std::uint32_t arg = 0; arg < call.call_argument_count; ++arg)
                        arguments.push_back(caller_owner->call_arguments[call.first_call_argument + arg].value);
                    std::shared_ptr<const ComponentCallSite> site;
                    const auto caller_values = source->admitted_value_roots_view(caller);
                    if (call.left >= caller_values.size()) {
                        error = "indirect call signature value is outside admitted caller roots";
                        return false;
                    }
                    if constexpr (image_restore) {
                        site = ComponentCallSite::restore_unbound_authenticated(result->functions_[caller].executable->frame,
                            caller_values[call.left], arguments,
                            call.result == UINT32_MAX ? std::nullopt : std::optional<std::uint32_t>(call.result), error);
                    } else {
                        site = ComponentCallSite::freeze_caller(result->functions_[caller].executable->frame,
                            caller_values[call.left], arguments,
                            call.result == UINT32_MAX ? std::nullopt : std::optional<std::uint32_t>(call.result), error);
                    }
                    if (!site) return {};
                    const auto slot=result->functions_[caller].indirect_indices[index];
                    result->indirect_sites_[slot]={static_cast<std::uint32_t>(caller),
                        static_cast<std::uint32_t>(index), call.left, std::move(site), {}};
                    if (result->linked_program_) {
                        const auto caller_identity = result->linked_program_->function_identity(caller);
                    if (!caller_identity) {
                            error = "linked indirect call lacks authenticated caller body owner";
                            return {};
                        }
                        result->indirect_sites_[slot].caller_identity = *caller_identity;
                    }
                    indirect_site_ms += std::chrono::duration<double, std::milli>(
                        Clock::now() - site_started).count();
                    continue;
                }
                if (call.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
                auto target = call.target_function;
                        if (target >= bodies.size() && result->linked_program_ &&
                    caller < result->functions_.size() && result->functions_[caller].executable) {
                    const auto caller_identity = result->linked_program_->function_identity(caller);
                    if (caller_identity) {
                        if (const auto* target_identity = result->linked_program_->relocation_target(
                                *caller_identity, static_cast<std::uint32_t>(index))) {
                            if (const auto resolved_index = result->linked_program_->function_index(*target_identity))
                                target = *resolved_index;
                        }
                    }

                }
                if (target >= bodies.size()) {
                    error = "component call target is outside admitted bodies (caller=" +
                        std::to_string(caller) + ", target=" + std::to_string(target) +
                        ", bodies=" + std::to_string(bodies.size()) + ")";
                    return {};
                }
                // Semantic publication uses the checked signature and package
                // relocation in every input mode. Callee frames belong to
                // actual entry or native-plan demand, never site identity.
                std::vector<std::uint32_t> arguments;
                for (std::uint32_t arg = 0; arg < call.call_argument_count; ++arg)
                    arguments.push_back(caller_owner->call_arguments[call.first_call_argument + arg].value);
                const std::optional<std::uint32_t> receiver = call.result == UINT32_MAX
                    ? std::nullopt : std::optional<std::uint32_t>(call.result);
                auto site=ComponentCallSite::freeze_caller(result->functions_[caller].executable->frame,
                    signatures[target],arguments,receiver,error,nullptr,
                    bodies[target].descriptor.asynchronous!=0);
                if (!site) return {};
                bool continuation_fusion_candidate = false;
                if (caller_owner->descriptor.asynchronous &&
                    bodies[target].descriptor.asynchronous) {
                    // Checked await lowers to a suspend terminator followed
                    // by RESUME_VALUE. Only the exact call-to-terminator
                    // shape is classified; aliases, branches, host effects,
                    // and intervening operations keep the ordinary protocol.
                    for (const auto& block : bodies[caller].blocks) {
                        const auto block_end = block.first_instruction + block.instruction_count;
                        if (index + 1 == block_end &&
                            block.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND &&
                            block.terminator.value == call.result) {
                            continuation_fusion_candidate = true;
                            break;
                        }
                    }
                }
                const auto direct_slot=result->functions_[caller].direct_indices[index];
                const auto dispatch_class = bodies[target].descriptor.asynchronous
                    ? DirectDispatchClass::Asynchronous : DirectDispatchClass::Synchronous;
                result->direct_sites_[direct_slot]=DirectSite{static_cast<std::uint32_t>(caller),
                    static_cast<std::uint32_t>(index), target, call.left,
                    continuation_fusion_candidate, dispatch_class,
                    std::make_shared<NativeCallState>(), std::move(site), {}, {}};
                auto& published_site = result->direct_sites_[direct_slot];
                if (result->linked_program_) {
                    const auto caller_identity = result->linked_program_->function_identity(caller);
                    const auto target_identity = result->linked_program_->function_identity(target);
                    if (!caller_identity || !target_identity) {
                        error = "linked direct call lacks authenticated caller or target body owner";
                        return {};
                    }
                    published_site.caller_identity = *caller_identity;
                    published_site.target_identity = *target_identity;
                }
                std::string resolved_target_error;
                const auto resolved_target = result->resolve_direct_target(
                    direct_slot, resolved_target_error);
                if (!resolved_target) {
                    error = resolved_target_error.empty()
                        ? "direct call target publication failed"
                        : resolved_target_error;
                    return {};
                }
                published_site.resolved_target = *resolved_target;
                direct_site_ms += std::chrono::duration<double, std::milli>(
                    Clock::now() - site_started).count();
                continue;
        }
        (void)closure_site_ms;
        (void)indirect_site_ms;
        (void)direct_site_ms;
        return true;
        });
        for (const auto& state : result->call_site_states_) {
            std::lock_guard guard(state->mutex);
            state->builder = call_site_builder;
        }
        // Image records are authenticated and retained as immutable input;
        // frame, operation, native-plan, and call-site objects are published
        // only when their function/caller crosses an execution boundary.
        if (const auto& jobs = result->source_->executable_body_jobs()) {
            const auto generation_for = [&](const CheckedPackageId& package)
                -> std::optional<std::array<std::uint8_t, 32>> {
                if (result->source_->linked_metadata()->contains_package(package)) return package.digest;
                return std::nullopt;
            };
            for (std::size_t index = 0; index < result->functions_.size(); ++index) {
                const auto& owner = result->functions_[index].owner;
                if (!owner) {
                    error = "executable body provider requires an authenticated function owner";
                    return {};
                }
                // A source/link publication may intentionally retain a lazy
                // declaration in this slot. Never register that placeholder
                // as an existing executable body: doing so makes the body
                // registry satisfy a later demand with UINT32_MAX entry data
                // and bypasses the compiler lowerer entirely.
                if (bodies[index].descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY)
                    continue;
                const auto generation = generation_for(owner->package);
                if (!generation) {
                    error = "executable body provider has no authenticated package generation";
                    return {};
                }
                // A compiler job owns its private lowering result/resources.
                // Canonical source publication is a projection of that result;
                // a later component must not republish it as a different job.
                CheckedBodyRequest existing_request{};
                existing_request.package = owner->package;
                existing_request.function = *owner;
                existing_request.package_generation = *generation;
                const auto existing = jobs->published_result(existing_request);
                if (existing.stale_generation) { error = existing.error; return {}; }
                if (existing.succeeded()) continue;
                // The source owns this registry. Its payload must not alias
                // the source control block. The existing publication lock
                // retains one independent winner even if registration fails.
                auto body = publication.eager_body(static_cast<std::uint32_t>(index));
                if (!body) {error="eager body provider lacks its canonical snapshot";return {}; }
                // Install the provider before publishing the eager body. The
                // provider captures only the immutable body owner; later
                // demand-driven lowering can replace this registration with
                // an owner-specific compiler job without changing the
                // runtime request boundary or function identity.
                const auto provider_body = body;
                if (!jobs->register_lowerer(*owner, *generation,
                        [provider_body](const CheckedBodyRequest&) {
                            return CheckedExecutableBodyJobRegistry::Result{
                                provider_body, {}, false, {}};
                        }, error)) return {};
                const CheckedBodyPublication body_publication(*owner, provider_body.get());
                if (!jobs->publish_existing(body_publication, *generation, std::move(body), error)) return {};
            }
        }
        if (profile && profile->event) {
            const char* prefix = image_restore ? "cpp.restore." : "cpp.freeze.";
            std::string phase;
            phase = prefix; phase += "call-site-index";
            profile->event(profile->context, phase.c_str(), call_index_collection_ms);
            phase = prefix; phase += "closure-sites";
            profile->event(profile->context, phase.c_str(), closure_site_ms);
            phase = prefix; phase += "indirect-sites";
            profile->event(profile->context, phase.c_str(), indirect_site_ms);
            phase = prefix; phase += "direct-sites";
            profile->event(profile->context, phase.c_str(), direct_site_ms);
        }
        profile_phase("cpp.freeze.call-sites");
        return result;
    }
public:
    [[nodiscard]] std::span<const FunctionDescriptor> functions() const noexcept { return functions_; }
    [[nodiscard]] std::shared_ptr<const BodyCertificate> body_certificate(
        std::uint32_t function) const noexcept {
        return function < functions_.size() ? functions_[function].certificate
                                             : std::shared_ptr<const BodyCertificate>{};
    }
    [[nodiscard]] bool ensure_shared_locals(std::uint32_t function,
        std::vector<std::uint8_t>& value, std::string& error) const {
        error.clear();
        if (function >= functions_.size() || function >= shared_local_states_.size()) {
            error = "shared-local state is outside the admitted component";
            return false;
        }
        const auto local_extent = [](const CheckedFunctionTables& body) {
            std::uint32_t extent = body.descriptor.local_count;
            for (const auto& instruction : body.instructions) {
                if ((instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ||
                     instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL) &&
                    instruction.local_slot < UINT32_MAX)
                    extent = std::max(extent, instruction.local_slot + 1);
            }
            return extent;
        };
        if (execution_image_) {
            const auto body = executable_body(function);
            auto expected = body ? local_extent(*body) : 0U;
            if (function < execution_image_->frames.size()) {
                const auto value_count = body ? body->descriptor.value_count : 0U;
                const auto frame_count = execution_image_->frames[function].ranges.size();
                if (frame_count >= value_count && frame_count - value_count <= UINT32_MAX)
                    expected = std::max(expected, static_cast<std::uint32_t>(frame_count - value_count));
            }
            if (function < execution_image_->frames.size() &&
                !execution_image_->frames[function].ranges.empty() &&
                functions_[function].shared_locals.size() == expected) {
                value = functions_[function].shared_locals;
                return true;
            }
        }
        auto& state = *shared_local_states_[function];
        std::lock_guard state_guard(state.mutex);
        if (!state.attempted) {
            std::vector<std::uint32_t> lexical_slots;
            const CheckedSourceProgram* lexical_owner = source_.get();
            auto lexical_function = function;
            if (!source_->lowering_context() && functions_[function].owner) {
                if (const auto location = source_->locate_storage_function(function)) {
                    lexical_owner = location->source->program.get(); lexical_function = location->local;
                }
            }
            if (!lexical_owner->lexical_shared_capture_slots(lexical_function, lexical_slots, error)) return false;
            std::vector<std::uint8_t> built;
            if (!source_->shared_local_bitmap(function, lexical_slots, built, error)) return false;
            state.value = std::move(built);
            state.attempted = true;
        }
        value = state.value;
        return true;
    }
    [[nodiscard]] bool ensure_function_plan(std::uint32_t function, std::string& error) const {
        error.clear();
        if (function >= function_plan_states_.size()) {
            error = "function plan is outside the admitted component";
            return false;
        }
        // A lazy declaration carries only parameter facts until its body is
        // published.  A frame plan is consumed by direct and closure entry,
        // so allowing it to freeze against that provisional descriptor shifts
        // capture destinations and corrupts aggregate values at runtime.
        // Make body publication the single prerequisite for every plan owner,
        // including closure targets reached through a different caller.
        if (functions_[function].certificate &&
            !std::atomic_load_explicit(&functions_[function].certificate->body, std::memory_order_acquire)) {
            if (!materialize_deferred_body(function, error)) return false;
        }
        const auto& state = *function_plan_states_[function];
        const bool trace_entry = function == source_->entry_function();
        if (trace_entry)
            vj::runtime::startup_trace_process_event("cpp.plan.entry-gate", 0.0);
        if (state.published.load(std::memory_order_acquire)) return true;
        std::unique_lock lock(state.mutex);
        if (trace_entry)
            vj::runtime::startup_trace_process_event("cpp.plan.entry-wait-begin", 0.0);
        state.ready.wait(lock, [&] { return !state.building; });
        if (trace_entry)
            vj::runtime::startup_trace_process_event("cpp.plan.entry-wait-end", 0.0);
        if (state.published.load(std::memory_order_acquire)) return true;
        if (!state.error.empty()) { error = state.error; return false; }
        if (!state.builder) { error = "function plan has no admitted builder"; return false; }
        state.building = true;
        const auto builder = state.builder;
        lock.unlock();
        const auto materialization_started = std::chrono::steady_clock::now();
        bool built = false;
        try { built = (*builder)(function, error); }
        // Preserve bad_alloc as a typed runtime failure.  The scheduler owns
        // producer settlement and must classify this as OutOfMemory rather
        // than converting it into an ordinary plan-admission error.
        catch (const std::bad_alloc&) {
            // Never leave a failed producer marked as building. A concurrent
            // caller must be released before the typed OOM propagates to its
            // scheduler owner.
            lock.lock();
            state.building = false;
            // Allocation pressure is not a semantic rejection of this
            // immutable body. The local builder publishes only on completion;
            // leave admission retryable and avoid allocating during cleanup.
            state.ready.notify_all();
            throw;
        }
        catch (...) { error = "function plan materialization failed"; }
        lock.lock();
        state.building = false;
        state.published.store(built, std::memory_order_release);
        if (!built) state.error = error.empty() ? "function plan materialization failed" : error;
        state.ready.notify_all();
        if (!built && error.empty()) error = state.error;
        if (!built) {
            std::lock_guard error_guard(materialization_error_mutex_);
            last_materialization_error_ = error;
        }
        const auto materialization_elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - materialization_started).count();
        vj::runtime::startup_trace_process_event("cpp.function-plan.materialize", materialization_elapsed);
        return built;
    }
    [[nodiscard]] bool ensure_all_function_plans(std::string& error) const {
        for (std::uint32_t function = 0; function < function_plan_states_.size(); ++function)
            if (!ensure_function_plan(function, error)) return false;
        error.clear();
        return true;
    }
    // Artifact publication persists complete checked bodies but may leave
    // frame/operation/native plans demand-driven. This is the package boundary
    // that removes any runtime dependency on a source analyzer or package
    // owner after restore.
    [[nodiscard]] bool materialize_all_bodies_for_artifact(std::string& error) const {
        error.clear();
        for (std::uint32_t function = 0; function < functions_.size(); ++function) {
            const auto body = executable_body(function);
            if (body) continue;
            if (!materialize_deferred_body(function, error)) return false;
        }
        error.clear();
        return true;
    }
    [[nodiscard]] std::shared_ptr<const FunctionPlan> function_plan(
        std::uint32_t function, std::string& error) const {
        if (!ensure_function_plan(function, error)) return {};
        std::lock_guard guard(function_plan_states_[function]->mutex);
        const auto plan = functions_[function].executable;
        if (!plan) error = "published function plan is missing";
        else error.clear();
        return plan;
    }
    // Runtime boundary for the caller's immutable call-site catalog. Kept as
    // an explicit gate so ordinary source/artifact paths can move catalog
    // materialization out of build() without changing scheduler ownership.
    [[nodiscard]] bool ensure_call_site(std::uint32_t caller, std::uint32_t instruction,
        std::string& error) const {
        error.clear();
        {
            std::lock_guard index_guard(call_site_index_mutex_);
            if (caller >= call_site_states_.size() ||
                instruction >= call_site_instruction_kinds_[caller].size() ||
                call_site_instruction_kinds_[caller][instruction] == 0) {
                error = "call-site instruction is outside the admitted component";
                return false;
            }
        }
        const auto& state = *call_site_states_[caller];
        if (instruction < 64 &&
            (state.published_mask.load(std::memory_order_acquire) &
             (std::uint64_t{1} << instruction))) return true;
        std::unique_lock lock(state.mutex);
        state.ready.wait(lock, [&] { return !state.building; });
        if (state.published[instruction]) return true;
        if (!state.errors[instruction].empty()) { error = state.errors[instruction]; return false; }
        if (!state.builder) { error = "call-site catalog has no admitted builder"; return false; }
        state.building = true;
        const auto builder = state.builder;
        lock.unlock();
        bool built = false;
        try { built = (*builder)(caller, instruction, error); }
        // Call-site publication is part of the running producer's allocation
        // boundary; let bad_alloc reach that owner for typed settlement.
        catch (const std::bad_alloc&) {
            lock.lock();
            state.building = false;
            state.errors[instruction] = "call-site catalog materialization ran out of memory";
            state.ready.notify_all();
            throw;
        }
        catch (...) { error = "call-site catalog materialization failed"; }
        lock.lock();
        state.building = false;
        if (built) {
            state.published[instruction] = 1;
            if (instruction < 64)
                state.published_mask.fetch_or(std::uint64_t{1} << instruction,
                    std::memory_order_release);
        }
        if (!built) state.errors[instruction] = error.empty()
            ? "call-site catalog materialization failed" : error;
        state.ready.notify_all();
        if (!built && error.empty()) error = state.errors[instruction];
        if (!built) {
            std::lock_guard error_guard(materialization_error_mutex_);
            last_materialization_error_ = error;
        }
        return built;
    }
    // Promotion metadata is built once per reached site in this exact checked
    // generation. It grants no runtime execution authority or GC permission.
    [[nodiscard]] std::shared_ptr<const NativeCallPlan> native_call_plan(
        std::uint32_t caller, std::uint32_t instruction, std::string& error) const {
        if (!ensure_function_plan(caller,error) || !ensure_call_site(caller,instruction,error)) return {};
        const auto caller_plan=functions_[caller].executable;
        if (instruction>=caller_plan->direct_indices.size() ||
            caller_plan->direct_indices[instruction]==SIZE_MAX) {
            error="native call plan requires an admitted direct site";return {};
        }
        const auto& site=direct_sites_[caller_plan->direct_indices[instruction]];
        if (!site.site || !site.native_state || site.resolved_target==UINT32_MAX) {
            error="native call plan lacks its semantic publication";return {};
        }
        auto& state=*site.native_state;
        if (auto published=std::atomic_load_explicit(&state.published,std::memory_order_acquire))
            return published;
        std::lock_guard guard(state.mutex);
        if (auto published=std::atomic_load_explicit(&state.published,std::memory_order_acquire))
            return published;
        auto plan=std::make_shared<NativeCallPlan>();
        plan->caller=caller;plan->target=site.resolved_target;plan->caller_plan=caller_plan;
        if (site.dispatch_class==DirectDispatchClass::Synchronous) {
            if (!ensure_function_plan(plan->target,error)) return {};
            plan->target_plan=functions_[plan->target].executable;
            const auto body_owner=executable_body(plan->target);
            const auto caller_body=executable_body(caller);
            if (!body_owner || !caller_body || instruction>=caller_body->instructions.size()) {
                error="native call plan has no published checked body";return {};
            }
            const auto& body=*body_owner;
            const auto& target=*plan->target_plan;
            const auto& call=caller_body->instructions[instruction];
            plan->activation_candidate=!body.descriptor.asynchronous && !body.blocks.empty() &&
                std::none_of(target.shared_locals.begin(),target.shared_locals.end(),
                    [](std::uint8_t shared){return shared!=0;}) &&
                target.operations.size()==body.instructions.size() && target.target &&
                target.target->parameters().size()<=64;
            if (plan->activation_candidate) {
                plan->parameter_moves.reserve(target.target->parameters().size());
                for (const auto parameter:target.target->parameters()) {
                    if (parameter.argument>=call.call_argument_count ||
                        call.first_call_argument+parameter.argument>=caller_body->call_arguments.size()) {
                        error="native parameter transfer is outside its admitted arguments";return {};
                    }
                    const auto source=caller_body->call_arguments[call.first_call_argument+parameter.argument].value;
                    const auto& from=caller_plan->frame->ranges().values[source];
                    const auto& to=target.frame->ranges().values[parameter.destination];
                    plan->parameter_moves.push_back({source,parameter.destination,
                        caller_plan->frame->binding_index(source),target.frame->binding_index(parameter.destination),
                        from.offset,to.offset,shapes_->layouts()[to.shape].words});
                }
                const auto* block=body.blocks.size()==1?&body.blocks.front():nullptr;
                if (block && !body.instructions.empty() && body.instructions.size()<=32 &&
                    body.descriptor.result_type!=VJ_CPP_SCALAR_VOID &&
                    body.descriptor.result_type!=VJ_CPP_SCALAR_STRING &&
                    body.descriptor.result_type!=VJ_CPP_SCALAR_HANDLE &&
                    block->terminator.kind==VJ_CPP_TERMINATOR_RETURN &&
                    block->terminator.value!=UINT32_MAX && block->first_instruction==0 &&
                    block->instruction_count==body.instructions.size()) {
                    plan->scalar_parameter_sources.assign(body.parameters.size(),UINT32_MAX);
                    for (std::size_t index=0;index<body.parameters.size();++index) {
                        const auto destination=target.local_base+body.parameters[index].local_slot;
                        const auto move=std::find_if(plan->parameter_moves.begin(),plan->parameter_moves.end(),
                            [&](const auto& item){return item.destination==destination;});
                        if (move==plan->parameter_moves.end()) {plan->scalar_parameter_sources.clear();break;}
                        plan->scalar_parameter_sources[index]=move->source_value;
                    }
                }
            }
        }
        std::shared_ptr<const NativeCallPlan> published=std::move(plan);
        std::atomic_store_explicit(&state.published,published,std::memory_order_release);
        return published;
    }
    [[nodiscard]] bool ensure_call_sites(std::uint32_t caller, std::string& error) const {
        error.clear();
        std::vector<std::uint32_t> admitted;
        {
            std::lock_guard index_guard(call_site_index_mutex_);
            if (caller >= call_site_instruction_kinds_.size()) {
                error = "call-site caller is outside the admitted component";
                return false;
            }
            const auto& kinds = call_site_instruction_kinds_[caller];
            admitted.reserve(kinds.size());
            for (std::uint32_t instruction = 0; instruction < kinds.size(); ++instruction)
                if (kinds[instruction] != 0) admitted.push_back(instruction);
        }
        for (const auto instruction : admitted) {
            if (!ensure_call_site(caller, instruction, error)) return false;
        }
        return true;
    }
    [[nodiscard]] bool ensure_all_call_sites(std::string& error) const {
        for (std::uint32_t caller = 0; caller < call_site_states_.size(); ++caller)
            if (!ensure_call_sites(caller, error)) {
                error = "call-site materialization failed for caller=" +
                    std::to_string(caller) + ": " + error;
                return false;
            }
        error.clear();
        return true;
    }
    [[nodiscard]] const std::optional<CheckedFunctionId>& function_owner(
        std::uint32_t function) const noexcept {
        static const std::optional<CheckedFunctionId> none;
        return function < functions_.size() ? functions_[function].owner : none;
    }
    [[nodiscard]] const auto& linked_program() const noexcept { return linked_program_; }
    [[nodiscard]] std::string last_materialization_error() const {
        std::lock_guard error_guard(materialization_error_mutex_);
        return last_materialization_error_;
    }
    [[nodiscard]] const ComponentRootLiveness* root_liveness(std::uint32_t function,
        std::string& error) const {
        error.clear();
        if (function >= functions_.size()) {
            error = "component root map function is outside its generation";
            return nullptr;
        }
        // Plan publication materializes a deferred body before root authority
        // can be cached. A provisional frame/body is never a root-map owner.
        if(!ensure_function_plan(function,error))return nullptr;
        const auto body=executable_body(function);
        if(!body || body->descriptor.entry_block==VJ_CPP_LAZY_FUNCTION_ENTRY){
            error="component root map has no complete body owner";return nullptr;
        }
        const auto& state = functions_[function].root_state;
        if (!state) {
            error = "component root map has no lazy owner";
            return nullptr;
        }
        std::lock_guard guard(state->mutex);
        if (!state->attempted) {
            const auto started = std::chrono::steady_clock::now();
            std::string detail;
            const auto captures = source_->capture_table_snapshot();
            auto built = ComponentRootLiveness::build(*body, *captures, detail);
            if (built) {
                built->body_owner=body;
                // All throwing construction precedes publication. OOM leaves
                // the empty state retryable under this same mutex.
                auto published=std::make_shared<const ComponentRootLiveness>(std::move(*built));
                state->value = std::move(published);
                state->build_millis = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - started).count();
            } else {
                state->error = std::move(detail);
            }
            state->attempted = true;
        }
        if (state->value && state->value->body_owner.get()!=body.get()){
            error="component root map differs from its complete body generation";return nullptr;
        }
        if (!state->value) {
            error = state->error.empty() ? "component root map materialization failed" : state->error;
            return nullptr;
        }
        return state->value.get();
    }
    [[nodiscard]] double root_liveness_build_millis(std::uint32_t function) const {
        if (function >= functions_.size() || !functions_[function].root_state) return 0.0;
        const auto& state = functions_[function].root_state;
        std::lock_guard guard(state->mutex);
        return state->build_millis;
    }
    [[nodiscard]] bool root_liveness_materialized(std::uint32_t function) const {
        if (function >= functions_.size() || !functions_[function].root_state) return false;
        const auto& state = functions_[function].root_state;
        std::lock_guard guard(state->mutex);
        return static_cast<bool>(state->value);
    }
    [[nodiscard]] const auto& source() const noexcept { return source_; }
    [[nodiscard]] CompilerPool* compiler_pool() const {
        std::lock_guard lock(compiler_pool_mutex_);
        if (!compiler_pool_) compiler_pool_ = std::make_unique<CompilerPool>();
        return compiler_pool_->available() ? compiler_pool_.get() : nullptr;
    }
    [[nodiscard]] bool materialize_deferred_body(std::uint32_t function,
        std::string& error) const {
        const auto materialize_started = std::chrono::steady_clock::now();
        // Keep the deferred-body trace attributable to a concrete admitted
        // function.  A phase-only aggregate cannot distinguish a genuine
        // entry dependency from a closure/call-site accidentally forcing an
        // unrelated body during startup.
        const std::string function_phase =
            "cpp.deferred-body.function." + std::to_string(function);
        vj::runtime::startup_trace_process_event(function_phase.c_str(), 0.0);
        if (source_ && function < source_->function_names().size()) {
            const std::string symbol_phase =
                "cpp.deferred-body.symbol." + source_->function_names()[function];
            vj::runtime::startup_trace_process_event(symbol_phase.c_str(), 0.0);
        }
        vj::runtime::startup_trace_process_event("cpp.deferred-body.begin", 0.0);
        error.clear();
        if (function >= functions_.size()) {
            error = "deferred body is outside the admitted component";
            return false;
        }
        {
            std::unique_lock guard(deferred_body_mutex_);
            deferred_body_ready_.wait(guard, [&] {
                return !deferred_body_building_.contains(function);
            });
            const auto found = deferred_bodies_.find(function);
            if (found != deferred_bodies_.end()) return found->second.succeeded();
            deferred_body_building_.insert(function);
        }
        struct BuildGuard {
            const CheckedComponentProgram* owner;
            std::uint32_t function;
            ~BuildGuard() {
                std::lock_guard guard(owner->deferred_body_mutex_);
                owner->deferred_body_building_.erase(function);
                owner->deferred_body_ready_.notify_all();
            }
        } build_guard{this, function};
        if (!source_) {
            error = "deferred body has no source owner";
            return false;
        }
        // A checked source generation is the single owner of its immutable
        // executable body. A second component attached to that generation
        // must consume the published body instead of walking the source AST
        // and lowering the same function again. This is a generation cache
        // boundary, not a benchmark-only shortcut; the body registry remains
        // responsible for invalidation and its resources are reused as well.
        if (const auto published = source_->published_materialized_body(function)) {
            CheckedExecutableBodyJobRegistry::Result reused;
            reused.body = published;
            reused.resources = executable_body_resources(function);
            if (!publish_deferred_body(function, reused, error)) return false;
            vj::runtime::startup_trace_process_event("cpp.deferred-body.reuse", 0.0);
            vj::runtime::startup_trace_process_event(
                "cpp.deferred-body.complete",
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - materialize_started).count());
            return true;
        }
        CheckedExecutableBodyJobRegistry::Result lowered;
        const auto linked_location=source_->lowering_context()
            ? std::optional<CheckedSourceProgram::StorageLocation>{} : source_->locate_storage_function(function);
        if (!source_->lowering_context() && !linked_location) {
            error="linked deferred body has no retained storage location"; return false;
        }
        const auto linked_literal_base=linked_location ? linked_location->bases.literal : 0;
        const auto linked_capture_base=linked_location ? linked_location->bases.capture : 0;
        const auto lower_body = [this, function, &error, linked_location]()
            -> CheckedExecutableBodyJobRegistry::Result {
            CheckedExecutableBodyJobRegistry::Result result;
            if (source_->lowering_context()) {
                result = source_->lower_deferred_body_result(function, error);
            } else {
                const auto& leaf = *linked_location->source->program;
                result = leaf.request_deferred_body_result(linked_location->local, [&] {
                    return leaf.lower_deferred_body_result(linked_location->local, error);
                });
            }
            return result;
        };
        // Body lowering is compiler work, not runtime work.  In particular,
        // expression lowering has a deliberately large temporary frame at
        // the current C++ implementation level.  Running it on the runtime
        // worker's small pthread stack turns a valid deep call tree into a
        // SIGBUS before the body can be published.  Keep lazy publication,
        // but give the compiler transaction an explicit stack, as mature
        // runtimes do for compiler workers.
        if (!source_->lowering_context() && function < functions_.size() && functions_[function].owner) {
            // Linked package generations have an authenticated body identity.
            // Route the compiler transaction through the generation registry
            // so concurrent components and tiers share one lowering job and
            // one immutable result. The generation digest is also the body
            // fingerprint for this owner: function identity distinguishes
            // bodies within the generation, while generation invalidation
            // rejects every stale request.
            std::array<std::uint8_t, 32> body_fingerprint{};
            const auto owner = *functions_[function].owner;
            body_fingerprint = linked_location->source->generation_digest;
            lowered = source_->request_executable_body(
                owner, body_fingerprint,
                [&](const CheckedBodyRequest&) {
                    if (auto* pool = compiler_pool()) return pool->submit(lower_body).get();
                    return lower_body();
                });
        } else if (source_->lowering_context()) {
            lowered = source_->request_deferred_body_result(
                function,
                [&]() {
                    if (auto* pool = compiler_pool()) return pool->submit(lower_body).get();
                    return lower_body();
                });
        } else if (auto* pool = compiler_pool()) {
            lowered = pool->submit(lower_body).get();
        } else {
            lowered = lower_body();
        }
        if (!lowered.succeeded()) {
            if (error.empty()) error = lowered.error.empty()
                ? "deferred body lowering failed" : lowered.error;
            return false;
        }
        // Lowering consumes only the immutable per-instance snapshot. Keep
        // the publication lock out of compiler work; acquire it only while
        // relocating private pools and publishing the authenticated body.
        std::lock_guard publication_guard(deferred_publication_mutex_);
        std::optional<CheckedFunctionTables> relocated_deferred_body;
        if (lowered.body) relocated_deferred_body = *lowered.body;
        if (relocated_deferred_body && linked_location) {
            // Registries retain the same placement-independent private job as
            // the compiler leaf. Placement belongs to this publication only.
            relocated_deferred_body = CheckedProgramTablesLinker::relocate_function(
                *lowered.body, lowered.resources.literals ? lowered.resources.literals->strings().size() : 0,
                linked_location->bases, error, lowered.resources.captures ? lowered.resources.captures->size() : 0);
            if (!relocated_deferred_body) return false;
        }
        if (relocated_deferred_body && source_->lowering_context()) {
            // Source lowering returns indices into private pools. Relocate them
            // exactly once into the source generation's canonical pools before
            // publishing the body. This is the same ownership rule used by the
            // linked path below; the runtime never interprets private offsets.
            const auto literal_base = source_->literal_count();
            const auto capture_base = source_->capture_count();
            if (lowered.resources.literals) {
                for (auto& instruction : relocated_deferred_body->instructions) {
                    if (instruction.opcode != VJ_CPP_OPCODE_STRING_CONSTANT) continue;
                    if (instruction.immediate < 0 ||
                        static_cast<std::uint64_t>(instruction.immediate) >= lowered.resources.literals->strings().size() ||
                        literal_base > static_cast<std::size_t>(INT64_MAX) -
                            static_cast<std::uint64_t>(instruction.immediate)) {
                        error = "deferred body literal identity exceeds its publication table";
                        return false;
                    }
                    instruction.immediate += static_cast<std::int64_t>(literal_base);
                }
            }
            if (lowered.resources.captures) {
                for (auto& instruction : relocated_deferred_body->instructions) {
                    if (instruction.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE) continue;
                    if (instruction.reserved > lowered.resources.captures->size() ||
                        instruction.reserved2 > lowered.resources.captures->size() - instruction.reserved ||
                        capture_base > static_cast<std::size_t>(UINT32_MAX) - instruction.reserved) {
                        error = "deferred body capture identity exceeds its publication table";
                        return false;
                    }
                    instruction.reserved += static_cast<std::uint32_t>(capture_base);
                }
            }
        }
        if (relocated_deferred_body && !source_->lowering_context()) {
            // Package-owned lowering keeps type identities in the package
            // graph.  The flattened linked component has a relocated graph;
            // relocate the deferred body's canonical roots before publishing
            // its frame facts, just as the eager linker does for certificates.
            const auto& location=linked_location;
            const auto& source_types = location->source->program->checked_types();
            const auto& linked_types = source_->checked_types();
            const auto& linked_type_remaps_value = source_->storage_type_remaps();
            if (!linked_type_remaps_value) {
                error = "linked deferred body has no published type relocations";
                return false;
            }
            const auto& linked_type_remap_table = *linked_type_remaps_value;
            const auto owner_graph = location->index;
            if (owner_graph == SIZE_MAX || owner_graph >= linked_type_remap_table.size()) {
                error = "linked deferred body type owner has no authenticated remap";
                return false;
            }
            const auto& owner_remap = linked_type_remap_table[owner_graph];
            if (lowered.resources.literals) {
                const auto literal_base = source_->literal_count();
                for (auto& instruction : relocated_deferred_body->instructions) {
                    if (instruction.opcode != VJ_CPP_OPCODE_STRING_CONSTANT) continue;
                    if (instruction.immediate < static_cast<std::int64_t>(linked_literal_base)) {
                        error = "linked deferred body literal identity precedes its relocation base";
                        return false;
                    }
                    const auto local = static_cast<std::size_t>(instruction.immediate -
                        static_cast<std::int64_t>(linked_literal_base));
                    if (local >= lowered.resources.literals->strings().size() ||
                        literal_base > static_cast<std::size_t>(INT64_MAX) - local) {
                        error = "linked deferred body literal identity exceeds its publication table";
                        return false;
                    }
                    instruction.immediate = static_cast<std::int64_t>(literal_base + local);
                }
            }
            if (lowered.resources.captures) {
                const auto capture_base = source_->capture_count();
                for (auto& instruction : relocated_deferred_body->instructions) {
                    if (instruction.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE) continue;
                    if (instruction.reserved < linked_capture_base) {
                        error = "linked deferred body capture identity precedes its relocation base";
                        return false;
                    }
                    const auto local = static_cast<std::size_t>(instruction.reserved - linked_capture_base);
                    if (local > lowered.resources.captures->size() ||
                        instruction.reserved2 > lowered.resources.captures->size() - local ||
                        capture_base > static_cast<std::size_t>(UINT32_MAX) - local) {
                        error = "linked deferred body capture identity exceeds its publication table";
                        return false;
                    }
                    instruction.reserved = static_cast<std::uint32_t>(capture_base + local);
                }
            }
            const auto relocate_root = [&](std::uint32_t root) -> std::optional<std::uint32_t> {
                if (!root) return 0u;
                const auto source_node=source_types.canonical_node(root);
                if (!source_node || *source_node>=owner_remap.size()) return std::nullopt;
                const auto linked_node = owner_remap[*source_node];
                if (linked_node >= linked_types.nodes().size()) return std::nullopt;
                const auto identity = linked_types.identity(linked_node);
                if (identity) return *identity;
                return std::nullopt;
            };
            if (!CheckedProgramTablesLinker::relocate_function_types(*relocated_deferred_body,
                    source_types,linked_types,owner_remap,location->source->program->layout_plan(),
                    source_->layout_plan(),error)) return false;
            if (lowered.resources.capture_types && !lowered.resources.capture_types->empty()) {
                auto capture_types=std::make_shared<std::vector<std::uint32_t>>();
                capture_types->reserve(lowered.resources.capture_types->size());
                for (const auto root : *lowered.resources.capture_types) {
                    const auto relocated=relocate_root(root);
                    if (!relocated || !*relocated) {
                        error="linked deferred capture type identity cannot be relocated"; return false;
                    }
                    capture_types->push_back(*relocated);
                }
                lowered.resources.capture_types=std::move(capture_types);
            }
            const auto owner_base=location->bases.function;
            for (auto& instruction : relocated_deferred_body->instructions) {
                if (instruction.opcode!=VJ_CPP_OPCODE_FUNCTION_ID && instruction.opcode!=VJ_CPP_OPCODE_CALL_DIRECT) continue;
                if (instruction.target_function < CheckedExecutionInstances::external_function_base) continue;
                if (instruction.target_function < owner_base) { error="deferred compiler token is invalid";return false; }
                const auto target=location->source->program->external_function_identity(instruction.target_function-owner_base);
                const auto index=target ? linked_program_->function_index(*target) : std::nullopt;
                if (!index) { error="deferred compiler reference has no exact admitted owner";return false; }
                instruction.target_function=*index;
                if (instruction.opcode==VJ_CPP_OPCODE_FUNCTION_ID) {
                    const auto root=instruction.result<relocated_deferred_body->value_type_roots.size()
                        ? relocated_deferred_body->value_type_roots[instruction.result] : 0u;
                    if (!root || !functions_[*index].signature ||
                        (!source_->checked_types().equivalent(root-1,functions_[*index].signature-1) &&
                         !source_->checked_types().relocatable_equivalent(root-1,functions_[*index].signature-1))) {
                        error="deferred function value differs from its exact target signature";return false;
                    }
                    instruction.immediate=*index;
                }
            }
        }
        // The flattened linked source owns the artifact's canonical table as
        // well.  Publish the relocated body there for both single-package and
        // linked lowering owners; otherwise artifact encoding would retain a
        // lazy descriptor even though the component has already materialized
        // its executable plan, producing an incomplete function certificate.
        if (relocated_deferred_body &&
            relocated_deferred_body->descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "component relocation produced a lazy descriptor (function=" +
                std::to_string(function) + ", lowered=" +
                (lowered.body ? std::to_string(lowered.body->descriptor.entry_block) : "missing") +
                ", source_context=" + (source_->lowering_context() ? "yes" : "no") + ")";
            return false;
        }
        auto references=std::make_shared<std::vector<CheckedFunctionRelocation>>();
        if (linked_program_ && functions_[function].owner) {
            const auto& instructions=relocated_deferred_body->instructions;
            for (std::uint32_t index=0;index<instructions.size();++index) {
                const auto& op=instructions[index];
                if (op.opcode!=VJ_CPP_OPCODE_CALL_DIRECT && op.opcode!=VJ_CPP_OPCODE_FUNCTION_ID) continue;
                const auto target=linked_program_->function_identity(op.target_function);
                if (!target || op.target_function>=functions_.size() || !functions_[op.target_function].signature) {
                    error="canonical deferred reference has no admitted target";return false;
                }
                if (op.opcode==VJ_CPP_OPCODE_FUNCTION_ID && op.immediate!=op.target_function) {
                    error="canonical deferred function value is unresolved";return false;
                }
                references->push_back({*functions_[function].owner,*target,index,functions_[op.target_function].signature,
                    op.call_argument_count,functions_[op.target_function].certificate->asynchronous,
                    op.opcode==VJ_CPP_OPCODE_FUNCTION_ID ? CheckedFunctionReferenceKind::FunctionValue : CheckedFunctionReferenceKind::DirectCall});
            }
        }
        if (relocated_deferred_body &&
            !source_->publish_materialized_body(function, *relocated_deferred_body, lowered.resources, error,
                true, std::move(references))) {
            return false;
        }
        lowered.body = source_->published_materialized_body(function);
        if (!publish_deferred_body(function, std::move(lowered), error)) return false;
        vj::runtime::startup_trace_process_event(
            "cpp.deferred-body.complete",
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - materialize_started).count());
        return true;
    }
    // A body capability exists only after complete CFG publication. Lookup
    // retains its owner without allocating or starting lowering; checked lazy
    // declarations remain available through the existing body certificate.
    [[nodiscard]] std::shared_ptr<const CheckedFunctionTables> executable_body(
        std::uint32_t function) const noexcept {
        if (!source_ || function >= source_->functions().size()) return {};
        if (function < functions_.size() && functions_[function].certificate)
            if (const auto body = std::atomic_load_explicit(&functions_[function].certificate->body,
                    std::memory_order_acquire)) return body;
        if (const auto published = source_->published_materialized_body(function))
            return published;
        {
            std::lock_guard guard(deferred_body_mutex_);
            const auto deferred = deferred_bodies_.find(function);
            if (deferred != deferred_bodies_.end() && deferred->second.succeeded())
                return deferred->second.body;
        }
        if (function < functions_.size() && functions_[function].owner) {
            if (const auto& jobs = source_->executable_body_jobs())
                if (const auto body = jobs->published_body(*functions_[function].owner))
                    return body;
        }
        if (source_->function_is_lazy(function)) return {};
        // Publication may have completed after the first snapshot lookup.
        // Preserve its canonical pointer identity before aliasing an eager body.
        if (const auto published = source_->published_materialized_body(function)) return published;
        return std::shared_ptr<const CheckedFunctionTables>(
            source_, &source_->functions()[function]);
    }
    [[nodiscard]] CheckedExecutableBodyResources executable_body_resources(
        std::uint32_t function) const {
        {
            std::lock_guard guard(deferred_body_mutex_);
            const auto deferred = deferred_bodies_.find(function);
            if (deferred != deferred_bodies_.end()) return deferred->second.resources;
        }
        if (source_ && function < functions_.size() && functions_[function].owner)
            if (const auto& jobs = source_->executable_body_jobs())
                return jobs->published_resources(*functions_[function].owner);
        return {};
    }
    // Commit a relocated body payload to the component owner. This is the
    // atomic handoff point for future request-time lowering; plan/frame gates
    // remain untouched until the body is actually activated.
    [[nodiscard]] bool validate_materialized_references(std::uint32_t function,
        const CheckedFunctionTables& body,
        const std::shared_ptr<const std::vector<CheckedFunctionRelocation>>& references,
        std::string& error) const {
        if (!references) return true;
        if (!linked_program_ || function >= functions_.size() || !functions_[function].owner) {
            if (references->empty()) return true;
            error = "materialized references have no linked caller"; return false;
        }
        std::size_t row = 0;
        for (std::uint32_t index = 0; index < body.instructions.size(); ++index) {
            const auto& op = body.instructions[index];
            if (op.opcode != VJ_CPP_OPCODE_CALL_DIRECT && op.opcode != VJ_CPP_OPCODE_FUNCTION_ID) continue;
            if (row >= references->size() || op.target_function >= functions_.size()) {
                error = "materialized reference catalog is incomplete"; return false;
            }
            const auto& reference = (*references)[row++];
            const auto target = linked_program_->function_identity(op.target_function);
            const auto& descriptor = functions_[op.target_function];
            const auto kind = op.opcode == VJ_CPP_OPCODE_FUNCTION_ID
                ? CheckedFunctionReferenceKind::FunctionValue : CheckedFunctionReferenceKind::DirectCall;
            if (!target || reference.caller != *functions_[function].owner || reference.target != *target ||
                reference.caller_instruction != index || reference.kind != kind ||
                reference.signature_word != descriptor.signature ||
                reference.argument_count != op.call_argument_count ||
                reference.asynchronous != descriptor.certificate->asynchronous ||
                (kind == CheckedFunctionReferenceKind::FunctionValue &&
                    (op.immediate != op.target_function || reference.argument_count != 0))) {
                error = "materialized reference differs from its checked instruction or target"; return false;
            }
        }
        if (row != references->size()) { error = "materialized reference catalog has extra rows"; return false; }
        return true;
    }
    [[nodiscard]] bool publish_deferred_body(
        std::uint32_t function, CheckedExecutableBodyJobRegistry::Result result,
        std::string& error) const {
        error.clear();
        if (function >= functions_.size() || !result.succeeded() ||
            !result.resources.coherent()) {
            error = "component deferred body publication is invalid";
            return false;
        }
        if (result.body->descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY) {
            error = "component deferred body publication received a lazy descriptor (function=" +
                std::to_string(function) + ")";
            return false;
        }
        const auto materialized = source_->published_materialization(function);
        const auto& canonical = materialized.body;
        const auto certificate_body = std::atomic_load_explicit(&functions_[function].certificate->body, std::memory_order_acquire);
        if (certificate_body) {
            if (certificate_body == result.body || canonical == result.body) return true;
            error = "component deferred body identity was published twice"; return false;
        }
        if (canonical != result.body) {
            error = "component activation requires its canonical source body"; return false;
        }
        if (!validate_materialized_references(function, *result.body, materialized.references, error)) return false;
        std::unique_lock index_guard(call_site_index_mutex_);
        std::lock_guard guard(deferred_body_mutex_);
        if (const auto found = deferred_bodies_.find(function); found != deferred_bodies_.end()) {
            if (found->second.body != result.body) { error = "component deferred body identity was published twice"; return false; }
            return true;
        }
        if (function >= call_site_instruction_kinds_.size() || function >= call_site_states_.size()) {
            error = "materialized call-site state is outside the admitted component"; return false;
        }
        PreparedCallIndices pending(*this, function, *result.body, std::move(index_guard));
        const auto body = result.body;
        deferred_bodies_.emplace(function, std::move(result));
        pending.commit();
        functions_[function].local_base = body->descriptor.value_count;
        std::atomic_store_explicit(&functions_[function].certificate->references,
            materialized.references, std::memory_order_release);
        std::atomic_store_explicit(&functions_[function].certificate->body, body, std::memory_order_release);
        return true;
    }
    // Demand boundary for tiers that cannot use a published body directly.
    // The component owns function/frame identities, while the source owner
    // owns generation authentication and the shared lowering job registry.
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result request_executable_body(
        std::uint32_t function, const std::array<std::uint8_t, 32>& body_fingerprint,
        const CheckedExecutableBodyJobRegistry::Lowerer& lower) const {
        if (!source_ || function >= functions_.size() || !functions_[function].owner)
            return {nullptr, "component executable body has no authenticated owner", false, {}};
        return source_->request_executable_body(*functions_[function].owner,
            body_fingerprint, lower);
    }
    [[nodiscard]] CheckedExecutableBodyJobRegistry::Result request_executable_body(
        std::uint32_t function,
        const std::array<std::uint8_t, 32>& body_fingerprint) const {
        if (!source_ || function >= functions_.size() || !functions_[function].owner)
            return {nullptr, "component executable body has no authenticated owner", false, {}};
        return source_->request_executable_body(*functions_[function].owner,
            body_fingerprint);
    }
    [[nodiscard]] const auto& shapes() const noexcept { return shapes_; }
    [[nodiscard]] const auto& direct_sites() const noexcept { return direct_sites_; }
    [[nodiscard]] std::optional<std::uint32_t> resolve_direct_target(
        std::size_t site_index, std::string& error) const {
        error.clear();
        if (site_index >= direct_sites_.size()) {
            error = "linked direct call site is outside its owner";
            return std::nullopt;
        }
        const auto& site = direct_sites_[site_index];
        if (site.target >= functions_.size()) {
            error = "linked direct call target index is outside its owner";
            return std::nullopt;
        }
        if (linked_program_) {
            if (!site.target_identity) {
                error = "linked direct call target has no authenticated body owner";
                return std::nullopt;
            }
            const auto owner_unit = package_unit(site.target_identity->package);
            if (owner_unit) {
                if (!owner_unit->contains_symbol(site.target_identity->symbol)) {
                    error = "package-local direct call target is outside its owner unit";
                    return std::nullopt;
                }
                const auto local = linked_program_->function_index(*site.target_identity);
                if (!local) {
                    error = "package-local direct call target has no component slot";
                    return std::nullopt;
                }
                if (!site.caller_identity || !linked_program_->contains(*site.caller_identity)) {
                    error = "linked direct call has no authenticated caller owner";
                    return std::nullopt;
                }
                const auto expected = linked_program_->relocation_target(
                    *site.caller_identity, site.instruction);
                if (!expected) {
                    // A lazy body's immutable reference proof is published with
                    // its canonical body, never inferred from package shape.
                    const auto references=std::atomic_load_explicit(&functions_[site.caller].certificate->references,std::memory_order_acquire);
                    if (references) {
                        const auto found=std::lower_bound(references->begin(),references->end(),site.instruction,
                            [](const auto& ref,std::uint32_t instruction){return ref.caller_instruction<instruction;});
                        if (found!=references->end() && found->caller_instruction==site.instruction &&
                            found->kind==CheckedFunctionReferenceKind::DirectCall && found->caller==*site.caller_identity &&
                            found->target==*site.target_identity) return *local;
                    }
                }
                if (!linked_program_->validate_call(*site.caller_identity,
                        site.instruction, *site.target_identity, error))
                    return std::nullopt;
                return *local;
            }
            if (!linked_program_->contains(*site.target_identity) ||
                !linked_program_->function_index(*site.target_identity)) {
                error = "linked direct call target has no authenticated body owner";
                return std::nullopt;
            }
            if (site.caller_identity && !linked_program_->validate_call(
                    *site.caller_identity, site.instruction, *site.target_identity, error))
                return std::nullopt;
            return linked_program_->function_index(*site.target_identity);
        }
        return site.target;
    }
    [[nodiscard]] const auto& indirect_sites() const noexcept { return indirect_sites_; }
    [[nodiscard]] const auto& closure_sites() const noexcept { return closure_sites_; }
    [[nodiscard]] std::shared_ptr<const CheckedSourceProgram::ExecutionImage>
    build_execution_image(bool materialize_all = false) const {
        std::string call_site_error;
        const auto fail = [&]() -> std::shared_ptr<const CheckedSourceProgram::ExecutionImage> {
            std::lock_guard guard(materialization_error_mutex_);
            last_materialization_error_ = call_site_error;
            return {};
        };
        if (materialize_all) {
            if (!ensure_all_function_plans(call_site_error)) return fail();
        } else {
            const auto entry = source_->entry_function();
            if (entry != UINT32_MAX && !ensure_function_plan(entry, call_site_error)) return fail();
            for (const auto initializer : source_->initializers_snapshot()) {
                if (initializer != UINT32_MAX && !ensure_function_plan(initializer, call_site_error)) return fail();
            }
        }
        auto image = std::make_shared<CheckedSourceProgram::ExecutionImage>();
        image->blocks.resize(functions_.size());
        image->frames.resize(functions_.size());
        image->operations.resize(functions_.size());
        image->native_instructions.resize(functions_.size());
        for (std::size_t function = 0; function < functions_.size(); ++function) {
            const auto layout = functions_[function].executable;
            if (!layout) continue;
            auto& frame = image->frames[function];
            frame.words = static_cast<std::uint32_t>(layout->frame->ranges().words);
            frame.ranges = layout->frame->ranges().values;
            frame.binding_indices.assign(frame.ranges.size(), UINT32_MAX);
            const auto bindings = layout->frame->binding_indices();
            if (!bindings.empty())
                std::copy(bindings.begin(), bindings.end(), frame.binding_indices.begin());
            auto& blocks = image->blocks[function];
            blocks.reserve(layout->blocks.size());
            for (const auto& block : layout->blocks) {
                CheckedSourceProgram::ExecutionImage::Block encoded;
                encoded.first_non_phi = block.first_non_phi;
                encoded.incoming.reserve(block.incoming.size());
                for (const auto& [predecessor, transfers] : block.incoming) {
                    std::vector<std::pair<std::uint32_t, std::uint32_t>> values;
                    values.reserve(transfers.size());
                    for (const auto transfer : transfers)
                        values.emplace_back(transfer.destination, transfer.source);
                    encoded.incoming.emplace_back(predecessor, std::move(values));
                }
                blocks.push_back(std::move(encoded));
            }
            auto& operations = image->operations[function];
            operations.reserve(layout->operations.size());
            for (const auto& operation : layout->operations) {
                CheckedSourceProgram::ExecutionImage::Operation encoded;
                encoded.kind = static_cast<std::uint8_t>(operation.kind());
                encoded.function = operation.function();
                encoded.instruction = operation.instruction();
                encoded.result = operation.result();
                encoded.result_shape = operation.result_shape();
                encoded.aggregate_shape = operation.aggregate_shape();
                encoded.module = operation.module();
                encoded.literal = operation.literal();
                encoded.string = operation.string_identity();
                for (const auto operand : operation.operands()) encoded.operands.push_back({operand.value});
                operations.push_back(std::move(encoded));
            }
            auto& native = image->native_instructions[function];
            native.reserve(layout->native_instructions.size());
            for (const auto& instruction : layout->native_instructions) {
                CheckedSourceProgram::ExecutionImage::NativeInstruction encoded;
                encoded.kind = instruction.kind;
                encoded.binary = instruction.binary;
                encoded.result = instruction.result;
                encoded.left = instruction.left;
                encoded.right = instruction.right;
                encoded.target = instruction.target;
                encoded.result_binding = instruction.result_binding;
                encoded.left_binding = instruction.left_binding;
                encoded.right_binding = instruction.right_binding;
                const auto copy_slot = [](const NativeValueSlot& source,
                    NativeValueSlot& target) {
                    target.value = source.value;
                    target.shape = source.shape;
                    target.offset = source.offset;
                    target.words = source.words;
                    target.binding = source.binding;
                    target.scalar = source.scalar;
                    target.boolean = source.boolean;
                };
                copy_slot(instruction.result_slot, encoded.result_slot);
                copy_slot(instruction.left_slot, encoded.left_slot);
                copy_slot(instruction.right_slot, encoded.right_slot);
                native.push_back(std::move(encoded));
            }
        }
        // Snapshot the mutable publication slots as one admission transaction;
        // deferred body publication must not race artifact image encoding.
        std::lock_guard site_guard(call_site_index_mutex_);
        image->call_sites.reserve(direct_sites_.size() + indirect_sites_.size() + closure_sites_.size());
        for (const auto& site : direct_sites_) {
            if (!site.site) continue;
            CheckedSourceProgram::ExecutionImage::CallSite encoded;
            encoded.kind = 0; encoded.caller = site.caller; encoded.instruction = site.instruction;
            encoded.target = site.target; encoded.function_value = site.function_value;
            encoded.continuation_fusion_candidate = site.continuation_fusion_candidate;
            const auto caller_body = executable_body(site.caller);
            if (!caller_body || site.instruction >= caller_body->instructions.size()) continue;
            const auto& call = caller_body->instructions[site.instruction];
            for (std::uint32_t arg = 0; arg < call.call_argument_count; ++arg)
                encoded.arguments.push_back(caller_body->call_arguments[call.first_call_argument + arg].value);
            if (site.site) {
                encoded.signature = site.site->target() ? site.site->target()->signature() : 0;
            }
            image->call_sites.push_back(std::move(encoded));
        }
        for (const auto& site : indirect_sites_) {
            if (!site.site) continue;
            CheckedSourceProgram::ExecutionImage::CallSite encoded;
            encoded.kind = 1; encoded.caller = site.caller; encoded.instruction = site.instruction;
            encoded.function_value = site.function_value;
            const auto caller_body = executable_body(site.caller);
            if (!caller_body || site.instruction >= caller_body->instructions.size()) continue;
            const auto& call = caller_body->instructions[site.instruction];
            for (std::uint32_t arg = 0; arg < call.call_argument_count; ++arg)
                encoded.arguments.push_back(caller_body->call_arguments[call.first_call_argument + arg].value);
            if (site.site) encoded.signature = site.site->target() ? site.site->target()->signature() : 0;
            image->call_sites.push_back(std::move(encoded));
        }
        for (const auto& site : closure_sites_) {
            if (!site.published) continue;
            CheckedSourceProgram::ExecutionImage::CallSite encoded;
            encoded.kind = 2; encoded.caller = site.caller; encoded.instruction = site.instruction;
            encoded.target = site.target; encoded.signature = site.signature;
            for (const auto& capture : site.captures)
                encoded.captures.push_back({capture.source_local, capture.target_local, capture.type_word,
                    capture.shared, capture.offset, capture.words});
            image->call_sites.push_back(std::move(encoded));
        }
        return image;
    }
};

} // namespace vj::engine::cpp
