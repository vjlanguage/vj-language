#pragma once

#include "vj/checked_source_program.hpp"
#include "vj/checked_cfg_feedback.hpp"
#include "vj/checked_local_array_append.hpp"
#include "vj/checked_direct_result.hpp"
#include "vj/checked_storage_unit.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/component_call_site.hpp"
#include "vj/component_reference_owner.hpp"
#include "vj/component_root_liveness.hpp"
#include "vj/component_operation_plan.hpp"
#include "vj/component_native_instruction.hpp"
#include "vj/checked_linked_program.hpp"
#include "vj/checked_package_unit.hpp"
#include "vj/checked_program_tables.hpp"
#include "vj/component_candidate_allocator.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/native_worker_sizing.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include <chrono>
#include <atomic>
#include <charconv>
#include <condition_variable>
#include <exception>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>
#if defined(__APPLE__) || defined(__linux__)
#include <pthread.h>
#endif

namespace vj::engine::cpp {

// Indexed publication table for call-site metadata. Site objects have
// component lifetime; readers use an immutable pointer snapshot, while a
// deferred body publishes an append-only index. Readers acquire the visible
// prefix. Superseded buffers live until the table is destroyed, and geometric
// growth bounds their total capacity.
template <typename T>
class StableSiteTable final {
    struct Index final {
        std::vector<T*, ComponentCandidateAllocator<T*>> slots;
        std::atomic<std::size_t> visible{0};

        Index(std::size_t capacity, const ComponentCandidateAllocator<T*>& allocator)
            : slots(capacity, nullptr, allocator) {}
    };
    using IndexOwner = std::shared_ptr<Index>;
    struct EntryDeleter final {
        std::shared_ptr<ComponentCandidateMemory> memory;
        void operator()(T* value) const noexcept {
            if (!value) return;
            if (!memory) { delete value; return; }
            std::destroy_at(value);
            memory->deallocate(value, sizeof(T), alignof(T));
        }
    };
    using Entry = std::unique_ptr<T, EntryDeleter>;
    using EntryVector = std::vector<Entry, ComponentCandidateAllocator<Entry>>;
    std::shared_ptr<ComponentCandidateMemory> memory_;
    mutable std::mutex mutex_;
    EntryVector storage_;
    std::vector<IndexOwner, ComponentCandidateAllocator<IndexOwner>> indexes_;
    std::atomic<Index*> current_;

    template<class... Args>
    [[nodiscard]] Entry make_entry(Args&&... args) const {
        if (!memory_) return Entry{new T(std::forward<Args>(args)...), EntryDeleter{}};
        void* storage = memory_->allocate(sizeof(T), alignof(T));
        T* value = nullptr;
        try { value = ::new (storage) T(std::forward<Args>(args)...); }
        catch (...) { memory_->deallocate(storage, sizeof(T), alignof(T)); throw; }
        return Entry{value, EntryDeleter{memory_}};
    }
    [[nodiscard]] IndexOwner make_index(std::size_t capacity) const {
        const ComponentCandidateAllocator<T*> allocator{memory_};
        if (memory_) return component_candidate_make_shared<Index>(memory_, capacity, allocator);
        return std::make_shared<Index>(capacity, allocator);
    }
public:
    explicit StableSiteTable(std::shared_ptr<ComponentCandidateMemory> memory = {})
        : memory_(std::move(memory)),
          storage_(ComponentCandidateAllocator<Entry>{memory_}),
          indexes_(ComponentCandidateAllocator<IndexOwner>{memory_}),
          current_(nullptr) {
        indexes_.push_back(make_index(0));
        current_.store(indexes_.back().get(), std::memory_order_relaxed);
    }
    void set_future_allocation_owner(const std::shared_ptr<ComponentCandidateMemory>& memory) {
        std::lock_guard guard(mutex_);
        EntryVector storage{ComponentCandidateAllocator<Entry>{memory}};
        std::vector<IndexOwner, ComponentCandidateAllocator<IndexOwner>> indexes{
            ComponentCandidateAllocator<IndexOwner>{memory}};
        storage.reserve(storage_.capacity());
        indexes.reserve(indexes_.capacity());
        for (auto& entry : storage_) storage.push_back(std::move(entry));
        for (auto& index : indexes_) indexes.push_back(std::move(index));
        storage_.swap(storage);
        indexes_.swap(indexes);
        memory_ = memory;
    }
    StableSiteTable(const StableSiteTable&) = delete;
    StableSiteTable& operator=(const StableSiteTable&) = delete;

    [[nodiscard]] std::size_t size() const noexcept {
        return current_.load(std::memory_order_acquire)->visible.load(std::memory_order_acquire);
    }
    [[nodiscard]] T& operator[](std::size_t index) const noexcept {
        return *get_if_present(index);
    }
    [[nodiscard]] T* get_if_present(std::size_t index) const noexcept {
        const auto* current = current_.load(std::memory_order_acquire);
        if (index >= current->visible.load(std::memory_order_acquire)) return nullptr;
        return current->slots[index];
    }
    class PreparedAppend final {
        friend class StableSiteTable;
        StableSiteTable& owner_;
        std::unique_lock<std::mutex> guard_;
        EntryVector added_;
        IndexOwner next_;
        std::size_t base_;
        template<class Make>
        PreparedAppend(StableSiteTable& owner, std::size_t count, Make&& make)
            : owner_(owner), guard_(owner.mutex_),
              added_(ComponentCandidateAllocator<Entry>{owner.memory_}), base_(owner.size()) {
            if (!count) return;
            if (count > SIZE_MAX - base_) throw std::length_error("site publication size overflow");
            added_.reserve(count);
            for (std::size_t n = 0; n < count; ++n) added_.push_back(make());
            const auto size = base_ + count;
            auto* current = owner.current_.load(std::memory_order_relaxed);
            const auto capacity = current->slots.size();
            if (size > capacity) {
                const auto grown = capacity <= SIZE_MAX / 2 ? capacity * 2 : size;
                next_ = owner.make_index(std::max(size, grown));
                std::copy_n(current->slots.begin(), base_, next_->slots.begin());
                owner.indexes_.reserve(owner.indexes_.size() + 1);
            }
            if (next_) owner.storage_.reserve(next_->slots.size());
        }
    public:
        PreparedAppend(const PreparedAppend&) = delete;
        PreparedAppend& operator=(const PreparedAppend&) = delete;
        [[nodiscard]] std::size_t base() const noexcept { return base_; }
        void commit() noexcept {
            if (added_.empty()) return;
            auto* index = next_ ? next_.get() : owner_.current_.load(std::memory_order_relaxed);
            auto offset = base_;
            for (auto& site : added_) {
                index->slots[offset++] = site.get();
                owner_.storage_.push_back(std::move(site));
            }
            index->visible.store(offset, std::memory_order_release);
            if (next_) {
                owner_.indexes_.push_back(std::move(next_));
                owner_.current_.store(index, std::memory_order_release);
            }
            added_.clear();
        }
    };
    [[nodiscard]] PreparedAppend prepare_append(std::size_t count) {
        return PreparedAppend(*this, count, [&] { return make_entry(); });
    }
    template <typename... Args>
    std::size_t emplace_back(Args&&... args) {
        auto pending = PreparedAppend(*this, 1, [&] { return make_entry(std::forward<Args>(args)...); });
        const auto index = pending.base(); pending.commit(); return index;
    }
    void resize(std::size_t size) {
        // resize is used during private construction; active writers use batches.
        const auto current = this->size();
        if (size > current) { auto pending = prepare_append(size - current); pending.commit(); }
    }

    struct Sentinel {};
    class const_iterator {
        const Index* index_buffer_;
        std::size_t visible_;
        std::size_t index_ = 0;
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        using pointer = const T*;
        using reference = const T&;
        explicit const_iterator(const Index* buffer)
            : index_buffer_(buffer), visible_(buffer->visible.load(std::memory_order_acquire)) {}
        reference operator*() const noexcept { return *index_buffer_->slots[index_]; }
        pointer operator->() const noexcept { return &operator*(); }
        const_iterator& operator++() noexcept { ++index_; return *this; }
        bool operator==(const const_iterator& other) const noexcept {
            return index_ == other.index_;
        }
        bool operator!=(const const_iterator& other) const noexcept { return !(*this == other); }
        bool operator==(Sentinel) const noexcept { return index_ >= visible_; }
        bool operator!=(Sentinel end) const noexcept { return !(*this == end); }
    };
    [[nodiscard]] const_iterator begin() const noexcept {
        return const_iterator(current_.load(std::memory_order_acquire));
    }
    [[nodiscard]] Sentinel end() const noexcept { return {}; }
};

// Closure authority can be learned when a deferred caller is activated.
// Retained plans and certificates share that atomic fact with the descriptor.
class ComponentClosureCodeFlag final {
    std::shared_ptr<std::atomic<bool>> value_;
public:
    explicit ComponentClosureCodeFlag(std::shared_ptr<ComponentCandidateMemory> memory = {})
        : value_(component_candidate_make_shared<std::atomic<bool>>(memory, false)) {}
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
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    struct NormalizedExecutionOperation final {
        std::uint8_t kind = 0;
        std::uint32_t function = 0;
        std::uint32_t instruction = 0;
        std::uint32_t result = UINT32_MAX;
        std::uint32_t result_shape = 0;
        std::uint32_t aggregate_shape = 0;
        std::uint32_t module = 0;
        std::int64_t literal = 0;
        VJCompilerHostIdentity string = static_cast<VJCompilerHostIdentity>(0);
        CandidateVector<VjCppScalarCfgCallArgument> operands;
        NormalizedExecutionOperation(
            const CheckedSourceProgram::ExecutionImage::Operation& source,
            std::shared_ptr<ComponentCandidateMemory> memory)
            : kind(source.kind), function(source.function), instruction(source.instruction),
              result(source.result), result_shape(source.result_shape),
              aggregate_shape(source.aggregate_shape), module(source.module), literal(source.literal),
              string(source.string),
              operands(ComponentCandidateAllocator<VjCppScalarCfgCallArgument>{std::move(memory)}) {
            operands.assign(source.operands.begin(), source.operands.end());
        }
    };
    template<class Key, class Value, class Hash>
    using CandidateMap = std::unordered_map<Key, Value, Hash, std::equal_to<Key>,
        ComponentCandidateAllocator<std::pair<const Key, Value>>>;
    template<class Key, class Hash>
    using CandidateSet = std::unordered_set<Key, Hash, std::equal_to<Key>,
        ComponentCandidateAllocator<Key>>;
    struct RootState {
        mutable std::mutex mutex;
        std::shared_ptr<const ComponentRootLiveness> value;
        ComponentCandidateString error;
        double build_millis = 0.0;
        bool attempted = false;
        explicit RootState(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : error(ComponentCandidateAllocator<char>{std::move(memory)}) {}
    };
    struct BlockPlan {
        using TransferVector = CandidateVector<ComponentTransfer>;
        using IncomingMap = std::unordered_map<std::uint32_t, TransferVector,
            std::hash<std::uint32_t>, std::equal_to<std::uint32_t>,
            ComponentCandidateAllocator<std::pair<const std::uint32_t, TransferVector>>>;
        std::uint32_t first_non_phi;
        IncomingMap incoming;
        explicit BlockPlan(std::uint32_t first,
            std::shared_ptr<ComponentCandidateMemory> memory = {})
            : first_non_phi(first),
              incoming(0, std::hash<std::uint32_t>{}, std::equal_to<std::uint32_t>{},
                  ComponentCandidateAllocator<std::pair<const std::uint32_t, TransferVector>>{std::move(memory)}) {}
    };
    // Per-caller publication gate for call-site metadata. A state is retained
    // independently from FunctionLayout so the latter remains a compact,
    // immutable descriptor and remains movable while build() assembles it.
    struct CallSiteState {
        using Builder = ComponentCandidateFunction<bool(std::uint32_t, std::uint32_t, std::string&,
            std::shared_ptr<ComponentCandidateMemory>)>;
        enum class Status : std::uint8_t { Unbuilt, Published, Rejected, OutOfMemory };
        using ErrorRecord = std::pair<std::uint32_t, ComponentCandidateString>;
        mutable std::mutex mutex;
        mutable std::condition_variable ready;
        mutable bool building = false;
        mutable CandidateVector<Status> statuses;
        // The first 64 call sites cover the normal compact function shapes.
        // This release mask is only a read fast path; the vector and mutex
        // remain authoritative for construction and for larger functions.
        mutable std::atomic<std::uint64_t> published_mask{0};
        // Only rejected sites retain a diagnostic. Successful and untouched
        // instructions have no error storage beyond their existing status.
        mutable CandidateVector<ErrorRecord> errors;
        std::shared_ptr<const Builder> builder;
        explicit CallSiteState(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : statuses(ComponentCandidateAllocator<Status>{memory}),
              errors(ComponentCandidateAllocator<ErrorRecord>{std::move(memory)}) {}
    };
    struct FunctionPlan;
    // Per-function synchronization boundary for executable-plan publication.
    // Descriptors retain immutable identity/admission facts and a const plan
    // owner; mutable construction state never escapes this boundary.
    struct FunctionPlanState {
        using Builder = ComponentCandidateFunction<bool(std::uint32_t, std::string&,
            std::shared_ptr<ComponentCandidateMemory>)>;
        mutable std::mutex mutex;
        mutable std::condition_variable ready;
        mutable bool building = false;
        mutable std::atomic<bool> published{false};
        // The immutable plan is published separately from the construction
        // flag so hot callers can acquire it without taking the state mutex.
        // The mutex and functions_[function].executable remain authoritative
        // for construction and invalidation; this pointer is only a
        // generation-bound read fast path.
        mutable std::shared_ptr<const FunctionPlan> published_plan;
        mutable std::atomic<const FunctionPlan*> published_identity{nullptr};
        mutable ComponentCandidateString error;
        std::shared_ptr<const Builder> builder;
        explicit FunctionPlanState(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : error(ComponentCandidateAllocator<char>{std::move(memory)}) {}
    };
    // Lowering is compiler work and may require a deep native stack. Keep a
    // small component-owned pool alive across body requests instead of
    // creating and joining one 8 MiB pthread per deferred body. Jobs operate
    // on immutable lowering snapshots and return private publication data;
    // the component thread remains the sole owner of relocation/publication.
    class CompilerPool final {
        using Result = CheckedExecutableBodyJobRegistry::Result;
    public:
        enum class WorkKind : std::uint8_t { Compiler, Candidate, Tier };
    private:
        struct Completion final {
            mutable std::mutex mutex;
            std::condition_variable ready;
            std::atomic<bool> settled{false};
            std::exception_ptr failure;
            std::shared_ptr<const CheckedFunctionTables> body;
            ComponentCandidateString error;
            bool stale_generation = false;
            CheckedExecutableBodyResources resources;

            explicit Completion(std::shared_ptr<ComponentCandidateMemory> memory)
                : error(ComponentCandidateAllocator<char>{std::move(memory)}) {}
            void resolve(Result result) {
                {
                    std::lock_guard lock(mutex);
                    body = std::move(result.body);
                    error.assign(result.error.data(), result.error.size());
                    stale_generation = result.stale_generation;
                    resources = std::move(result.resources);
                    settled.store(true, std::memory_order_release);
                }
                ready.notify_all();
            }
            void reject(std::exception_ptr exception) noexcept {
                {
                    std::lock_guard lock(mutex);
                    failure = std::move(exception);
                    settled.store(true, std::memory_order_release);
                }
                ready.notify_all();
            }
            [[nodiscard]] bool is_ready() const {
                return settled.load(std::memory_order_acquire);
            }
            [[nodiscard]] Result get() {
                std::unique_lock lock(mutex);
                ready.wait(lock, [&] { return settled.load(std::memory_order_acquire); });
                if (failure) std::rethrow_exception(failure);
                Result result;
                result.body = std::move(body);
                result.error.assign(error.data(), error.size());
                result.stale_generation = stale_generation;
                result.resources = std::move(resources);
                return result;
            }
        };
    public:
        // Candidate-allocator-owned completion handle. The compiler worker
        // retains the completion while queued/running; the runtime owner may
        // poll without blocking and consume the result only after settlement.
        class AsyncResult final {
            std::shared_ptr<Completion> completion_;
            explicit AsyncResult(std::shared_ptr<Completion> completion)
                : completion_(std::move(completion)) {}
            friend class CompilerPool;
        public:
            AsyncResult() = default;
            AsyncResult(AsyncResult&&) noexcept = default;
            AsyncResult& operator=(AsyncResult&&) noexcept = default;
            AsyncResult(const AsyncResult&) = delete;
            AsyncResult& operator=(const AsyncResult&) = delete;
            [[nodiscard]] bool valid() const noexcept { return static_cast<bool>(completion_); }
            [[nodiscard]] bool ready() const { return completion_ && completion_->is_ready(); }
            [[nodiscard]] Result get() {
                auto completion = std::move(completion_);
                if (!completion) throw std::logic_error("compiler result already consumed");
                return completion->get();
            }
        };
    private:
        struct Task final {
            ComponentCandidateFunction<void()> execute;
            std::shared_ptr<Task> next;
            WorkKind kind = WorkKind::Compiler;
            explicit Task(ComponentCandidateFunction<void()> operation, WorkKind work_kind)
                : execute(std::move(operation)), kind(work_kind) {}
        };
        using TaskPointer = std::shared_ptr<Task>;
        using StackReservation = ComponentCandidateMemory::ExternalReservation;
        std::shared_ptr<ComponentCandidateMemory> memory_;
        mutable std::mutex mutex_;
        std::condition_variable ready_;
        TaskPointer queue_head_, queue_tail_;
        std::size_t queued_tasks_ = 0;
        std::size_t active_workers_ = 0;
        std::size_t worker_limit_ = 0;
        inline static thread_local bool compiler_worker_ = false;
        inline static thread_local WorkKind current_work_kind_ = WorkKind::Compiler;
#if defined(__APPLE__) || defined(__linux__)
        using Worker = pthread_t;
#else
        using Worker = int;
#endif
        CandidateVector<Worker> workers_;
        CandidateVector<StackReservation> stack_reservations_;
        bool stopping_ = false;

#if defined(__APPLE__) || defined(__linux__)
        bool start_worker() {
            StackReservation stack_charge;
            if (memory_) stack_charge = memory_->reserve_external(worker_stack_size_bytes);
            pthread_attr_t attributes{};
            if (pthread_attr_init(&attributes) != 0) return false;
            const bool configured = pthread_attr_setstacksize(&attributes, worker_stack_size_bytes) == 0;
            pthread_t worker{};
            const bool started = configured &&
                pthread_create(&worker, &attributes, &CompilerPool::worker_entry, this) == 0;
            pthread_attr_destroy(&attributes);
            if (!started) return false;
            workers_.push_back(worker);
            stack_reservations_.push_back(std::move(stack_charge));
            return true;
        }

        void grow_for_demand_locked() noexcept {
            if (stopping_) return;
            while (workers_.size() < worker_limit_ &&
                   workers_.size() < active_workers_ + queued_tasks_) {
                try { if (!start_worker()) break; }
                catch (const std::bad_alloc&) { break; }
            }
        }
#else
        void grow_for_demand_locked() noexcept {}
#endif

        static void* worker_entry(void* opaque) noexcept {
            static_cast<CompilerPool*>(opaque)->run();
            return nullptr;
        }
        void run() noexcept {
            compiler_worker_ = true;
            for (;;) {
                std::shared_ptr<Task> task;
                {
                    std::unique_lock lock(mutex_);
                    ready_.wait(lock, [&] { return stopping_ || static_cast<bool>(queue_head_); });
                    if (!queue_head_) {
                        if (stopping_) return;
                        continue;
                    }
                    task = std::move(queue_head_);
                    queue_head_ = std::move(task->next);
                    if (!queue_head_) queue_tail_.reset();
                    if (!queued_tasks_) std::terminate();
                    --queued_tasks_;
                    ++active_workers_;
                }
                const auto previous_kind = current_work_kind_;
                current_work_kind_ = task->kind;
                task->execute();
                current_work_kind_ = previous_kind;
                {
                    std::lock_guard lock(mutex_);
                    --active_workers_;
                }
            }
        }
    public:
        static constexpr std::size_t worker_stack_size_bytes = 8U * 1024U * 1024U;

        explicit CompilerPool(std::shared_ptr<ComponentCandidateMemory> memory,
            std::size_t count = 0)
            : memory_(std::move(memory)),
              workers_(ComponentCandidateAllocator<Worker>{memory_}),
              stack_reservations_(ComponentCandidateAllocator<StackReservation>{memory_}) {
#if defined(__APPLE__) || defined(__linux__)
            if (count == 0) {
                count = bounded_native_worker_count(8);
            }
            // Reserve all fallible worker-index storage before starting any
            // thread. A budget failure must not strand an untracked worker.
            workers_.reserve(count);
            stack_reservations_.reserve(count);
            worker_limit_ = count;
            // Keep one worker available for the first submission. The same
            // demand rule applies with or without a candidate memory budget.
            (void)start_worker();
#else
            workers_.reserve(count);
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

        [[nodiscard]] bool available() const { std::lock_guard lock(mutex_); return !workers_.empty(); }
        [[nodiscard]] std::size_t worker_count() const { std::lock_guard lock(mutex_); return workers_.size(); }
        [[nodiscard]] std::size_t worker_capacity() const noexcept { return worker_limit_; }
        [[nodiscard]] ComponentCandidateMemory::ExternalReservation reserve_candidate_worker_stack(
            const std::shared_ptr<ComponentCandidateMemory>& candidate_memory) const {
            if (!candidate_memory || candidate_memory.get() == memory_.get()) return {};
            return candidate_memory->reserve_external(worker_stack_size_bytes);
        }
        [[nodiscard]] std::size_t pending_jobs() const {
            std::lock_guard lock(mutex_);
            return queued_tasks_;
        }
        [[nodiscard]] static bool on_compiler_worker() noexcept { return compiler_worker_; }
        [[nodiscard]] static bool on_candidate_worker_task() noexcept {
            return compiler_worker_ && current_work_kind_ == WorkKind::Candidate;
        }
        template<class Operation>
        void submit_task(Operation&& operation,
            std::shared_ptr<ComponentCandidateMemory> job_memory = {},
            WorkKind kind = WorkKind::Tier) {
            auto memory = job_memory ? std::move(job_memory) : memory_;
            ComponentCandidateFunction<void()> execute(memory,
                std::forward<Operation>(operation));
            auto task = component_candidate_make_shared<Task>(memory, std::move(execute), kind);
            {
                std::lock_guard lock(mutex_);
                if (task->next) std::terminate();
                if (queue_tail_) queue_tail_->next = task;
                else queue_head_ = task;
                queue_tail_ = std::move(task);
                ++queued_tasks_;
                grow_for_demand_locked();
            }
            ready_.notify_one();
        }
        template<class Lower>
        [[nodiscard]] AsyncResult submit_async(const Lower& lower,
            std::shared_ptr<ComponentCandidateMemory> job_memory = {},
            WorkKind kind = WorkKind::Compiler,
            void (*settled)(void*) noexcept = nullptr, void* settled_context = nullptr) {
            auto memory = job_memory ? std::move(job_memory) : memory_;
            auto completion = component_candidate_make_shared<Completion>(memory, memory);
            ComponentCandidateFunction<void()> operation(memory, [completion, lower, settled, settled_context] {
                try { completion->resolve(lower()); }
                catch (...) { completion->reject(std::current_exception()); }
                if (settled) settled(settled_context);
            });
            auto task = component_candidate_make_shared<Task>(memory, std::move(operation), kind);
            {
                std::lock_guard lock(mutex_);
                if (task->next) std::terminate();
                if (queue_tail_) queue_tail_->next = task;
                else queue_head_ = task;
                queue_tail_ = std::move(task);
                ++queued_tasks_;
                grow_for_demand_locked();
            }
            ready_.notify_one();
            return AsyncResult{std::move(completion)};
        }
        template<class Lower>
        [[nodiscard]] Result submit(const Lower& lower,
            std::shared_ptr<ComponentCandidateMemory> job_memory = {}) {
            return submit_async(lower, std::move(job_memory)).get();
        }
    };
    struct CallSiteIndexStorage final {
        CandidateVector<std::uint32_t> by_instruction;
        explicit CallSiteIndexStorage(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : by_instruction(ComponentCandidateAllocator<std::uint32_t>{std::move(memory)}) {}
    };
    struct SiteIndexView final {
        std::shared_ptr<const CallSiteIndexStorage> owner;
        [[nodiscard]] std::size_t size() const noexcept {
            return owner ? owner->by_instruction.size() : 0;
        }
        [[nodiscard]] bool empty() const noexcept { return size() == 0; }
        [[nodiscard]] std::uint32_t operator[](std::size_t index) const noexcept {
            return owner->by_instruction[index];
        }
    };
    struct FunctionPlan {
        std::shared_ptr<const CheckedFunctionTables> body_owner;
        std::shared_ptr<const ComponentFrameLayout> frame;
        std::uint32_t signature = 0;
        std::uint32_t local_base = 0;
        CandidateVector<std::uint32_t> block_indices;
        CandidateVector<BlockPlan> blocks;
        CheckedCfgBackedges cfg_feedback;
        CandidateVector<std::uint8_t> shared_locals;
        CandidateVector<std::uint8_t> local_transfer_admitted;
        CandidateVector<CheckedLocalArrayAppend> local_array_appends;
        CandidateVector<DirectResult> direct_results;
        // Parameter order matches the frozen target. Aliasing proofs are
        // memoized only when a native edge needs to inspect that slot.
        mutable CandidateVector<std::uint8_t> parameter_write_proofs;
        // A call instruction has exactly one opcode, so one per-instruction
        // slot identifies its direct, closure, or indirect site. The opcode is
        // the discriminator; three parallel indices duplicated the same
        // sentinel/value space in every immutable candidate plan.
        SiteIndexView site_indices;
        ComponentClosureCodeFlag closure_code;
        std::shared_ptr<const ComponentCallTarget> target = {};
        ComponentOperationTable operations = {};
        // Publication-time dispatch classes for the native synchronous tier.
        // The interpreter must not rediscover operation ownership from raw
        // opcodes and plans on every invocation.
        CandidateVector<NativeInstruction> native_storage;
        std::span<const NativeInstruction> native_instructions = {};
        [[nodiscard]] const CheckedLocalArrayAppend* certified_local_array_append(
            std::uint32_t instruction) const noexcept {
            const auto found = std::lower_bound(local_array_appends.begin(), local_array_appends.end(),
                instruction, [](const auto& site, auto index) { return site.instruction < index; });
            return found != local_array_appends.end() && found->instruction == instruction ? &*found : nullptr;
        }
        explicit FunctionPlan(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : block_indices(ComponentCandidateAllocator<std::uint32_t>{memory}),
              blocks(ComponentCandidateAllocator<BlockPlan>{memory}),
              shared_locals(ComponentCandidateAllocator<std::uint8_t>{memory}),
              local_transfer_admitted(ComponentCandidateAllocator<std::uint8_t>{memory}),
              local_array_appends(ComponentCandidateAllocator<CheckedLocalArrayAppend>{memory}),
              direct_results(ComponentCandidateAllocator<DirectResult>{memory}),
              parameter_write_proofs(ComponentCandidateAllocator<std::uint8_t>{memory}),
              closure_code(memory),
              operations(memory),
              native_storage(ComponentCandidateAllocator<NativeInstruction>{std::move(memory)}) {}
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
        mutable std::shared_ptr<const CheckedFunctionRelocationCatalog> references = {};
        // Source snapshot from which this component's immutable body was
        // admitted. It is published with body under the generation mutex.
        mutable std::shared_ptr<const CheckedFunctionTables> source_body = {};
    };
    struct FunctionDescriptor {
        using SharedLocalVector = std::vector<std::uint8_t,
            ComponentCandidateAllocator<std::uint8_t>>;
        std::uint32_t signature = 0;
        std::uint32_t completion = 0;
        std::uint32_t local_base = 0;
        SharedLocalVector shared_locals;
        std::shared_ptr<const CallSiteIndexStorage> site_indices;
        ComponentClosureCodeFlag closure_code;
        std::shared_ptr<RootState> root_state;
        // Immutable semantic/body facts shared by all execution tiers. This
        // certificate is valid before a frame or operation plan exists.
        std::shared_ptr<const BodyCertificate> certificate;
        std::shared_ptr<const FunctionPlan> executable;
        // The execution image index is an optimization detail; this identity
        // is the immutable package owner of the frame layout.
        std::optional<CheckedFunctionId> owner = {};

        explicit FunctionDescriptor(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : shared_locals(ComponentCandidateAllocator<std::uint8_t>{memory}),
              closure_code(std::move(memory)) {}
    };
    struct NativeParameterMove {
        std::uint32_t source_value;
        std::uint32_t destination;
        std::uint32_t source_binding = UINT32_MAX;
        std::uint32_t destination_binding = UINT32_MAX;
        // Shape identities are generation-bound with the caller/target frame
        // owners.  Keeping them in the immutable move avoids repeating range
        // and shape-table lookups on every admitted native call.
        std::uint32_t source_shape = UINT32_MAX;
        std::uint32_t destination_shape = UINT32_MAX;
        std::size_t source_offset;
        std::size_t destination_offset;
        std::size_t words;
        // A flat record/reference shape has no runtime discriminator. Freeze
        // its leaf offsets once with the call proof so owner-copy does not
        // rescan the immutable type graph on every native call. Completeness
        // distinguishes a flat value with no checks from a dynamic shape that
        // requires the checked traversal.
        std::size_t first_reference_leaf = 0;
        std::size_t reference_leaf_count = 0;
        bool reference_leaf_map_complete = false;
        NativeParameterMove(std::uint32_t source, std::uint32_t target,
            std::uint32_t source_slot, std::uint32_t target_slot,
            std::uint32_t source_value_shape, std::uint32_t target_value_shape,
            std::size_t source_byte_offset, std::size_t target_byte_offset,
            std::size_t word_count)
            : source_value(source), destination(target), source_binding(source_slot),
              destination_binding(target_slot), source_shape(source_value_shape),
              destination_shape(target_value_shape), source_offset(source_byte_offset),
              destination_offset(target_byte_offset), words(word_count) {}
    };
    // Semantic behavior stays independent of execution tier availability.
    enum class DirectDispatchClass : std::uint8_t {
        Synchronous,
        Asynchronous = 2,
    };
    struct NativeCallPlan {
        struct StringPrefixLeaf {
            std::uint32_t instruction;
            std::array<std::uint32_t, 2> sources;
        };
        std::uint32_t caller = UINT32_MAX;
        std::uint32_t instruction = UINT32_MAX;
        std::uint32_t target = UINT32_MAX;
        bool activation_candidate = false;
        bool scalar_leaf_candidate = false;
        // A stricter scalar-leaf proof permits the inline caller-frame path to
        // borrow immutable parameter words instead of staging copies. The
        // proof excludes references, bindings, and parameter-slot redefinition.
        bool scalar_leaf_borrow_candidate = false;
        // The semantic call site is immutable and generation-bound. Retain it
        // with the authenticated plan so native callers do not repeat the
        // caller direct-index/catalog lookup on every invocation.
        std::shared_ptr<const ComponentCallSite> site;
        // Exact immutable body owners used to prove this edge. Authenticated
        // runtime calls can compare these owners directly without re-entering
        // deferred-body lookup on every invocation.
        std::shared_ptr<const CheckedFunctionTables> caller_body;
        std::shared_ptr<const CheckedFunctionTables> target_body;
        std::shared_ptr<const FunctionPlan> caller_plan;
        std::shared_ptr<const FunctionPlan> target_plan;
        CandidateVector<NativeParameterMove> parameter_moves;
        CandidateVector<ComponentReferenceTransferLeaf> reference_leaves;
        [[nodiscard]] std::span<const ComponentReferenceTransferLeaf> leaves_for(
            const NativeParameterMove& move) const noexcept {
            return std::span<const ComponentReferenceTransferLeaf>{reference_leaves}.subspan(
                move.first_reference_leaf, move.reference_leaf_count);
        }
        bool reference_leaf_map_complete = false;
        CandidateVector<std::uint32_t> scalar_parameter_sources;
        // Generation-bound proof for the non-reference, one-word transfer
        // path. Runtime calls still validate storage ownership and initialized
        // bits, but do not repeat immutable shape/offset/binding checks.
        bool direct_scalar_transfer_candidate = false;
        // Immutable shape proof for the transactional reference-owner-copy
        // path.  Runtime calls still validate initialized bits and every
        // reference edge, but do not repeat generation-bound layout checks.
        bool reference_transfer_candidate = false;
        // Immutable proof that synchronous parameter slots may initially alias
        // their live caller slots. Native and checked writes detach the slot
        // into the callee frame before publishing a new value.
        bool borrowed_parameter_candidate = false;
        std::optional<StringPrefixLeaf> string_prefix_leaf;
        explicit NativeCallPlan(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : parameter_moves(ComponentCandidateAllocator<NativeParameterMove>{memory}),
              reference_leaves(ComponentCandidateAllocator<ComponentReferenceTransferLeaf>{memory}),
              scalar_parameter_sources(ComponentCandidateAllocator<std::uint32_t>{std::move(memory)}) {}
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
        CandidateVector<Capture> captures;
        std::uint32_t payload_words=0;
        std::optional<CheckedFunctionId> caller_identity;
        std::optional<CheckedFunctionId> target_identity;
        bool published = false;
        ClosureSite()
            : caller(0), instruction(0), target(0), signature(0),
              captures(ComponentCandidateAllocator<Capture>{}) {}
        ClosureSite(std::uint32_t caller_index, std::uint32_t call_instruction,
            std::uint32_t target_index, std::uint32_t callable_signature,
            std::shared_ptr<ComponentCandidateMemory> memory = {})
            : caller(caller_index), instruction(call_instruction), target(target_index),
              signature(callable_signature),
              captures(ComponentCandidateAllocator<Capture>{std::move(memory)}) {}
    };
private:
    struct PreparedCallIndices final {
        const CheckedComponentProgram& owner;
        std::uint32_t function;
        const CheckedFunctionTables& body;
        std::unique_lock<std::mutex> index_guard;
        std::unique_lock<std::mutex> state_guard;
        std::shared_ptr<CallSiteIndexStorage> site_indices;
        CandidateVector<std::uint8_t> kinds;
        CandidateVector<CallSiteState::Status> statuses;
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
              site_indices(component_candidate_make_shared<CallSiteIndexStorage>(
                  owner.runtime_allocation_memory(), owner.runtime_allocation_memory())),
              kinds(ComponentCandidateAllocator<std::uint8_t>{owner.runtime_allocation_memory()}),
              statuses(ComponentCandidateAllocator<CallSiteState::Status>{owner.runtime_allocation_memory()}),
              direct_batch(owner.direct_sites_.prepare_append(count(body, VJ_CPP_OPCODE_CALL_DIRECT))),
              closure_batch(owner.closure_sites_.prepare_append(count(body, VJ_CPP_OPCODE_MAKE_CLOSURE))),
              indirect_batch(owner.indirect_sites_.prepare_append(count(body, VJ_CPP_OPCODE_CALL_INDIRECT))) {
            const auto direct_count = count(body, VJ_CPP_OPCODE_CALL_DIRECT);
            const auto closure_count = count(body, VJ_CPP_OPCODE_MAKE_CLOSURE);
            const auto indirect_count = count(body, VJ_CPP_OPCODE_CALL_INDIRECT);
            if (body.instructions.size() > UINT32_MAX ||
                direct_batch.base() > UINT32_MAX || direct_count > UINT32_MAX - direct_batch.base() ||
                closure_batch.base() > UINT32_MAX || closure_count > UINT32_MAX - closure_batch.base() ||
                indirect_batch.base() > UINT32_MAX || indirect_count > UINT32_MAX - indirect_batch.base())
                throw std::length_error("component call-site index exceeds compact range");
            site_indices->by_instruction.assign(body.instructions.size(), UINT32_MAX);
            kinds.assign(body.instructions.size(), 0);
            statuses.resize(body.instructions.size(), CallSiteState::Status::Unbuilt);
            auto d = direct_batch.base(), c = closure_batch.base(), i = indirect_batch.base();
            for (std::size_t n = 0; n < body.instructions.size(); ++n) {
                switch (body.instructions[n].opcode) {
                    case VJ_CPP_OPCODE_CALL_DIRECT: kinds[n] = 1; site_indices->by_instruction[n] = static_cast<std::uint32_t>(d++); break;
                    case VJ_CPP_OPCODE_MAKE_CLOSURE: kinds[n] = 2; site_indices->by_instruction[n] = static_cast<std::uint32_t>(c++); break;
                    case VJ_CPP_OPCODE_CALL_INDIRECT: kinds[n] = 3; site_indices->by_instruction[n] = static_cast<std::uint32_t>(i++); break;
                    default: break;
                }
            }
        }
        void commit() noexcept {
            direct_batch.commit(); closure_batch.commit(); indirect_batch.commit();
            auto& descriptor = owner.functions_[function];
            descriptor.site_indices = std::move(site_indices);
            owner.call_site_instruction_kinds_[function].swap(kinds);
            auto& state = *owner.call_site_states_[function];
            state.statuses.swap(statuses);
            state.errors.clear();
            state.published_mask.store(0, std::memory_order_release);
            for (const auto& instruction : body.instructions)
                if (instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE && instruction.target_function < owner.functions_.size())
                    owner.functions_[instruction.target_function].closure_code = true;
        }
    };
    // Keep the accounting resource alive until every candidate-owned member
    // has been destroyed. Candidate memory is explicitly threaded only into
    // private optimized generations; ordinary freeze/restore keeps defaults.
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_;
    mutable std::shared_ptr<ComponentCandidateMemory> runtime_memory_;
    mutable std::mutex runtime_activation_mutex_;
    mutable std::mutex promotion_memory_mutex_;
    mutable std::shared_ptr<ComponentCandidateMemory> promotion_memory_;
    std::shared_ptr<const CheckedSourceProgram> source_;
    // Package ownership is the semantic authority for a function body.  The
    // component index remains an execution detail while callers migrate to
    // identity-based resolution.
    std::shared_ptr<const CheckedPackageUnit> primary_package_unit_;
    CandidateMap<CheckedPackageId, std::shared_ptr<const CheckedPackageUnit>,
        CheckedPackageIdHash> package_units_;
    // Frozen deterministic registry order for artifact publication and runtime
    // diagnostics. The hash map remains an identity lookup index only.
    CandidateVector<std::shared_ptr<const CheckedPackageUnit>> package_catalog_;
    // Retained only for image hydration. Operation plans borrow immutable
    // operand records from this authenticated image instead of materializing
    // a second per-function operand array.
    std::shared_ptr<const CheckedSourceProgram::ExecutionImage> execution_image_;
    std::shared_ptr<const CheckedLinkedProgram> linked_program_;
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    mutable std::vector<FunctionDescriptor, ComponentCandidateAllocator<FunctionDescriptor>> functions_;
    CandidateVector<std::shared_ptr<FunctionPlanState>> function_plan_states_;
    // Publication leases never acquire a plan, index, or body lock while
    // holding this mutex. Mutators take it last, only for their commit.
    mutable std::mutex generation_publication_mutex_;
    // Retry hint only. Publication still requires exact generation proofs.
    // Saturation disables further epoch-based retries instead of wrapping.
    mutable std::atomic<std::uint64_t> candidate_retry_epoch_{0};
    // Closure-generation proofs track invalidation separately from lazy plan
    // publication so they can avoid materializing unrelated source plans.
    mutable std::atomic<std::uint64_t> candidate_plan_invalidation_epoch_{0};
    // Candidate work also watches source-body publication, which can precede
    // any plan and therefore need not advance the invalidation epoch.
    mutable std::atomic<std::uint64_t> candidate_source_body_epoch_{0};
    mutable std::uint32_t last_candidate_source_body_function_ = UINT32_MAX;
    void note_candidate_retry_mutation() const noexcept {
        auto value = candidate_retry_epoch_.load(std::memory_order_relaxed);
        while (value != UINT64_MAX && !candidate_retry_epoch_.compare_exchange_weak(
            value, value + 1, std::memory_order_release, std::memory_order_relaxed)) {}
    }
    void note_candidate_plan_invalidation() const noexcept {
        auto value = candidate_plan_invalidation_epoch_.load(std::memory_order_relaxed);
        while (value != UINT64_MAX && !candidate_plan_invalidation_epoch_.compare_exchange_weak(
            value, value + 1, std::memory_order_release, std::memory_order_relaxed)) {}
    }
    void note_candidate_source_body_publication(std::uint32_t function) const noexcept {
        // Paired with candidate_source_body_change_since under the publication lock.
        last_candidate_source_body_function_ = function;
        auto value = candidate_source_body_epoch_.load(std::memory_order_relaxed);
        while (value != UINT64_MAX && !candidate_source_body_epoch_.compare_exchange_weak(
            value, value + 1, std::memory_order_release, std::memory_order_relaxed)) {}
    }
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
    CandidateVector<std::shared_ptr<CallSiteState>> call_site_states_;
    // Each instruction has its own publication bit. A caller may contain
    // many direct/indirect/closure sites, but entering one site must not
    // construct the others or mark them as ready.
    mutable CandidateVector<CandidateVector<std::uint8_t>> call_site_instruction_kinds_;
    mutable std::mutex call_site_index_mutex_;
    mutable std::mutex materialization_error_mutex_;
    mutable ComponentCandidateString last_materialization_error_;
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
    mutable std::shared_ptr<CompilerPool> compiler_pool_;
    mutable std::shared_ptr<CompilerPool> runtime_compiler_pool_;
    // Body publication relocates package-owned captures and type roots into
    // the component generation. Those tables are shared by all call-site
    // builders, so publication is one component transaction rather than a
    // set of independently interleaved append operations.
    mutable std::mutex deferred_publication_mutex_;
    mutable CandidateSet<std::uint32_t, std::hash<std::uint32_t>> deferred_body_building_;
    mutable CandidateMap<std::uint32_t, CheckedExecutableBodyJobRegistry::Result,
        std::hash<std::uint32_t>> deferred_bodies_;
    struct SharedLocalsState {
        mutable std::mutex mutex;
        bool attempted = false;
        CandidateVector<std::uint8_t> value;
        explicit SharedLocalsState(std::shared_ptr<ComponentCandidateMemory> memory = {})
            : value(ComponentCandidateAllocator<std::uint8_t>{std::move(memory)}) {}
    };
    mutable CandidateVector<std::shared_ptr<SharedLocalsState>> shared_local_states_;
    explicit CheckedComponentProgram(std::shared_ptr<const CheckedSourceProgram> source,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {})
        : candidate_memory_(std::move(candidate_memory)), source_(std::move(source)),
          package_units_(0, CheckedPackageIdHash{}, std::equal_to<CheckedPackageId>{},
              ComponentCandidateAllocator<std::pair<const CheckedPackageId,
                  std::shared_ptr<const CheckedPackageUnit>>>{candidate_memory_}),
          package_catalog_(ComponentCandidateAllocator<std::shared_ptr<const CheckedPackageUnit>>{candidate_memory_}),
          functions_(ComponentCandidateAllocator<FunctionDescriptor>{candidate_memory_}),
          function_plan_states_(ComponentCandidateAllocator<std::shared_ptr<FunctionPlanState>>{candidate_memory_}),
          direct_sites_(candidate_memory_), closure_sites_(candidate_memory_),
          indirect_sites_(candidate_memory_),
          call_site_states_(ComponentCandidateAllocator<std::shared_ptr<CallSiteState>>{candidate_memory_}),
          call_site_instruction_kinds_(ComponentCandidateAllocator<CandidateVector<std::uint8_t>>{candidate_memory_}),
          last_materialization_error_(ComponentCandidateAllocator<char>{candidate_memory_}),
          deferred_body_building_(0, std::hash<std::uint32_t>{}, std::equal_to<std::uint32_t>{},
              ComponentCandidateAllocator<std::uint32_t>{candidate_memory_}),
          deferred_bodies_(0, std::hash<std::uint32_t>{}, std::equal_to<std::uint32_t>{},
              ComponentCandidateAllocator<std::pair<const std::uint32_t,
                  CheckedExecutableBodyJobRegistry::Result>>{candidate_memory_}),
          shared_local_states_(ComponentCandidateAllocator<std::shared_ptr<SharedLocalsState>>{candidate_memory_}) {}
    [[nodiscard]] static std::shared_ptr<CheckedComponentProgram> create_owner(
        std::shared_ptr<const CheckedSourceProgram> source,
        std::shared_ptr<ComponentCandidateMemory> memory) {
        if (!memory) return std::shared_ptr<CheckedComponentProgram>(
            new CheckedComponentProgram(std::move(source)));
        void* storage = memory->allocate(sizeof(CheckedComponentProgram), alignof(CheckedComponentProgram));
        CheckedComponentProgram* owner = nullptr;
        try {
            owner = ::new (storage) CheckedComponentProgram(std::move(source), memory);
        } catch (...) {
            memory->deallocate(storage, sizeof(CheckedComponentProgram), alignof(CheckedComponentProgram));
            throw;
        }
        const auto destroy = [memory](CheckedComponentProgram* value) noexcept {
            std::destroy_at(value);
            memory->deallocate(value, sizeof(CheckedComponentProgram), alignof(CheckedComponentProgram));
        };
        return std::shared_ptr<CheckedComponentProgram>(owner, destroy,
            ComponentCandidateAllocator<std::byte>(memory));
    }
    friend class CheckedOptimizedGeneration;
    // Only private generation derivation may request shared value authority.
    // This does not authorize execution against any existing runtime owner.
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> freeze_shared_values(
        std::shared_ptr<const CheckedSourceProgram> source, std::uint32_t max_words,
        const CheckedSourceProgram& value_source,
        std::shared_ptr<const CheckedValueLayouts> value_owner, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {}) {
        if (!value_owner) {
            error = "shared value admission requires its original owner";
            return {};
        }
        if (!source || value_source.owned_tables().host_nominals_ !=
                source->owned_tables().host_nominals_) {
            error = "optimized generation has different host catalogue identities";
            return {};
        }
        if (!CheckedValueLayouts::reusable_for_graph(*value_owner, source->checked_types(),
                max_words, error)) return {};
        return build<BuildMode::SourcePublication>(std::move(source), max_words, error,
            nullptr, {}, std::move(value_owner), std::move(candidate_memory));
    }
public:
    // Restore persisted runtime data on the already admitted checked graph.
    struct RestoreImage {
        std::shared_ptr<const std::vector<ValueLayout>> layouts;
        std::shared_ptr<const CheckedSourceProgram::ExecutionImage> execution;
    };
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> restore(
        std::shared_ptr<const CheckedSourceProgram> source, RestoreImage image,
        std::uint32_t max_words, std::string& error,
        const CheckedSourceProgram::LoweringProfile* profile = nullptr) {
        return build<BuildMode::ImageHydration>(std::move(source), max_words, error, profile,
            {}, {}, {}, std::move(image));
    }
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> freeze(
        std::shared_ptr<const CheckedSourceProgram> source, std::uint32_t max_words,
        std::string& error,
        const CheckedSourceProgram::LoweringProfile* profile = nullptr,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {},
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {}) {
        return build<BuildMode::SourcePublication>(std::move(source), max_words, error, profile,
            std::move(linked_metadata), {}, std::move(candidate_memory));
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
        return function < functions_.size() && functions_[function].owner &&
            *functions_[function].owner == identity;
    }
private:
    template <BuildMode mode>
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> build(
        std::shared_ptr<const CheckedSourceProgram> source, std::uint32_t max_words,
        std::string& error,
        const CheckedSourceProgram::LoweringProfile* profile = nullptr,
        std::shared_ptr<const CheckedLinkedProgramMetadata> linked_metadata = {},
        std::shared_ptr<const CheckedValueLayouts> shared_value_owner = {},
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
        RestoreImage image = {}) {
        using Clock = std::chrono::steady_clock;
        auto profile_started = Clock::now();
        constexpr bool image_restore = mode == BuildMode::ImageHydration;
        if constexpr (image_restore) if (!source || !image.execution) {
            error = "image hydration requires an authenticated execution image";
            return {};
        }
        if constexpr (image_restore) if (!image.layouts) {
            error = "image hydration requires serialized value layouts";
            return {};
        }
        auto profile_phase = [&](const char* phase) {
            if (!profile || !profile->event) return;
            const auto now = Clock::now();
            char restore_phase[128];
            if constexpr (image_restore) if (std::string_view(phase).starts_with("cpp.freeze.")) {
                constexpr char restore_prefix[] = "cpp.restore.";
                constexpr std::size_t freeze_prefix_size = sizeof("cpp.freeze.") - 1;
                const auto suffix = std::string_view(phase + freeze_prefix_size);
                auto* output = std::copy_n(restore_prefix, sizeof(restore_prefix) - 1, restore_phase);
                output = std::copy(suffix.begin(), suffix.end(), output);
                *output = '\0';
                phase = restore_phase;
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
        auto result = create_owner(std::move(source), std::move(candidate_memory));
        const auto publication = result->source_->publication_view();
        if constexpr (image_restore)
            result->execution_image_ = std::move(image.execution);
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
            auto closure = CheckedLinkedProgram::from_metadata(linked_metadata, error,
                result->candidate_memory_);
            if (!closure) return {};
            profile_phase("cpp.freeze.linked-program.metadata");
            if (result->source_->functions().size() > UINT32_MAX) {
                error = "linked component requires a bounded package function owner";
                return {};
            }
            CandidateVector<CheckedPackageId> ordered_packages{
                ComponentCandidateAllocator<CheckedPackageId>{result->candidate_memory_}};
            const auto& bindings = linked_metadata->body_order();
            if (bindings.size() != result->source_->functions().size()) {
                error = "linked binding row count differs from its physical function table"; return {};
            }
            CandidateMap<CheckedPackageId, std::uint32_t, CheckedPackageIdHash> body_counts(
                0, CheckedPackageIdHash{}, std::equal_to<CheckedPackageId>{},
                ComponentCandidateAllocator<std::pair<const CheckedPackageId, std::uint32_t>>{
                    result->candidate_memory_});
            for (const auto& binding : bindings) ++body_counts[binding.package];
            if (declared_primary && linked_metadata->primary_function_count() != body_counts[primary]) {
                error = "linked primary body count differs from its explicit binding layout"; return {};
            }
            CandidateSet<CheckedPackageId, CheckedPackageIdHash> encountered(
                0, CheckedPackageIdHash{}, std::equal_to<CheckedPackageId>{},
                ComponentCandidateAllocator<CheckedPackageId>{result->candidate_memory_});
            CandidateVector<CheckedPackageId> binding_packages{
                ComponentCandidateAllocator<CheckedPackageId>{result->candidate_memory_}};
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
                    CandidateVector<CheckedPackageUnit::Binding> slots{
                        ComponentCandidateAllocator<CheckedPackageUnit::Binding>{result->candidate_memory_}};
                    slots.reserve(count);
                    for (std::uint32_t index=0;index<bindings.size();++index)
                        if (bindings[index].package==package) slots.push_back({bindings[index].symbol,index});
                    CandidateVector<CheckedGlobalBinding> globals{
                        ComponentCandidateAllocator<CheckedGlobalBinding>{result->candidate_memory_}};
                    if (const auto& catalog = result->source_->storage_unit_catalog(); catalog && !catalog->empty() && std::any_of(catalog->begin(), catalog->end(), [](const auto& unit) { return unit->has_explicit_global_authority(); })) {
                        CandidateSet<CheckedGlobalId, CheckedGlobalIdHash> canonical(
                            0, CheckedGlobalIdHash{}, std::equal_to<CheckedGlobalId>{},
                            ComponentCandidateAllocator<CheckedGlobalId>{result->candidate_memory_});
                        CandidateSet<CheckedPackageId, CheckedPackageIdHash> explicit_packages(
                            0, CheckedPackageIdHash{}, std::equal_to<CheckedPackageId>{},
                            ComponentCandidateAllocator<CheckedPackageId>{result->candidate_memory_});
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
                        package, result->source_, std::move(slots), error, std::move(globals),
                        result->candidate_memory_);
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
        using ValueResourceVector = std::vector<ValueResourceShape,
            ComponentCandidateAllocator<ValueResourceShape>>;
        ValueResourceVector resources{ComponentCandidateAllocator<ValueResourceShape>{result->candidate_memory_}};
        if (shared_value_owner) {
            // Shared-runtime derivation authenticated the exact graph,
            // resource-owner map, and frame limit before entering this build.
            result->shapes_ = std::move(shared_value_owner);
        } else {
            for (const auto& [identity, node] : result->source_->owned_tables().host_nominals_) {
                const auto type = static_cast<VJCompilerHostType>(identity);
                const auto* contract = vj_compiler_host_type_node(type);
                if (contract && contract->native_resource) resources.push_back({node, type});
            }
            std::optional<CheckedValueLayouts> shape_owner;
            if constexpr (image_restore) {
                // The authenticated source owner already retains the checked type
                // graph, but runtime layouts must own their graph independently so
                // retained frames do not keep unused source bodies alive.
                auto graph_owner = std::make_shared<const CheckedTypeGraph>(
                    result->source_->checked_types());
                const auto layout_call_started = std::chrono::steady_clock::now();
                shape_owner = CheckedValueLayouts::from_serialized_shared(std::move(graph_owner),
                    std::move(image.layouts), max_words, error,
                    profile ? profile->event : nullptr, profile ? profile->context : nullptr);
                if (profile && profile->event)
                    profile->event(profile->context, "cpp.restore.value-layouts.call",
                        std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - layout_call_started).count());
            } else {
                auto graph_owner = std::make_shared<const CheckedTypeGraph>(
                    result->source_->checked_types());
                shape_owner = CheckedValueLayouts::build_shared(std::move(graph_owner), max_words, error,
                    resources, result->candidate_memory_);
            }
            auto shapes = std::move(shape_owner);
            if (!shapes) return {};
            const auto shape_owner_move_started = std::chrono::steady_clock::now();
            result->shapes_ = component_candidate_make_shared<CheckedValueLayouts>(
                result->candidate_memory_, std::move(*shapes));
            if (profile && profile->event)
                profile->event(profile->context, "cpp.restore.value-layouts.owner",
                    std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - shape_owner_move_started).count());
        }
        result->callsite_max_words_ = max_words;
        profile_phase("cpp.freeze.value-layouts");
        // The publication lock is held here. Only lazy rows can be
        // replaced after source publication, and replacement never adds a
        // lazy row. An entirely eager table is immutable for its lifetime.
        const auto source_bodies = result->source_->functions();
        using StableBodies = CheckedProgramTables::CandidateVector<
            std::shared_ptr<const CheckedFunctionTables>>;
        std::shared_ptr<StableBodies> stable_bodies;
        if (std::any_of(source_bodies.begin(), source_bodies.end(), [](const auto& body) {
                return body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
            })) {
            stable_bodies = std::allocate_shared<StableBodies>(
                ComponentCandidateAllocator<StableBodies>{result->candidate_memory_},
                ComponentCandidateAllocator<std::shared_ptr<const CheckedFunctionTables>>{
                    result->candidate_memory_});
            stable_bodies->reserve(source_bodies.size());
            for (std::size_t index = 0; index < source_bodies.size(); ++index) {
                const auto& body = source_bodies[index];
                if (body.descriptor.entry_block != VJ_CPP_LAZY_FUNCTION_ENTRY) {
                    // Eager body snapshots are immutable and cached by the
                    // publication view. Reuse those owners instead of retaining
                    // a second deep copy.
                    auto snapshot = publication.eager_body(static_cast<std::uint32_t>(index));
                    if (!snapshot) {
                        error = "component eager body has no stable publication snapshot";
                        return {};
                    }
                    stable_bodies->push_back(std::move(snapshot));
                } else if (result->candidate_memory_) {
                    auto snapshot = component_candidate_make_shared<CheckedFunctionTables>(
                        result->candidate_memory_, body.clone_into(result->candidate_memory_));
                    stable_bodies->push_back(std::move(snapshot));
                } else {
                    stable_bodies->push_back(std::make_shared<const CheckedFunctionTables>(body));
                }
            }
        }
        const auto body_count = source_bodies.size();
        const auto body_at = [&](std::size_t index) -> const CheckedFunctionTables& {
            return stable_bodies ? *(*stable_bodies)[index] : source_bodies[index];
        };
        if (profile && profile->event) {
            constexpr char prefix[] = "cpp.runtime-function.count.";
            char phase[sizeof(prefix) + std::numeric_limits<std::size_t>::digits10 + 1];
            auto* number = std::copy_n(prefix, sizeof(prefix) - 1, phase);
            const auto [end, conversion_error] = std::to_chars(number,
                phase + sizeof(phase) - 1, body_count);
            if (conversion_error != std::errc{}) std::terminate();
            *end = '\0';
            profile->event(profile->context, phase, 0.0);
        }
        // A deferred body is executable only when one authenticated owner can
        // lower it.  Source publications retain their complete semantic
        // lowering context; linked publications retain package generations
        // and the generation-owned body registry.  An artifact that carries
        // a lazy placeholder without either owner is malformed and must be
        // rejected during admission, rather than surviving until the first
        // request reaches the runtime.
        if (!result->source_->lowering_context() && result->source_->storage_sources().empty()) {
            const auto deferred = std::find_if(source_bodies.begin(), source_bodies.end(), [](const auto& body) {
                return body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
            });
            if (deferred != source_bodies.end()) {
                error = "component deferred body has no authenticated source or package owner";
                return {};
            }
        }
        if constexpr (image_restore) {
            const auto& image = *result->execution_image_;
            if (image.frames.size() != body_count || image.operations.size() != body_count ||
                image.native_instructions.size() != body_count) {
                error = "image hydration requires frame, operation, and native records for every function";
                return {};
            }
            for (std::size_t function = 0; function < body_count; ++function) {
            if ((!image.operations[function].empty() &&
                    image.operations[function].size() != body_at(function).instructions.size()) ||
                (!image.native_instructions[function].empty() &&
                    image.native_instructions[function].size() != body_at(function).instructions.size())) {
                    error = "image hydration instruction metadata does not cover every function instruction";
                    return {};
                }
            }
        }
        const auto& facts = result->source_->admitted_types();
        const auto signature_words = result->source_->function_signature_indices();
        CandidateVector<std::uint32_t> signatures(signature_words.begin(), signature_words.end(),
            ComponentCandidateAllocator<std::uint32_t>{result->candidate_memory_});
        const auto completions = result->source_->function_result_type_indices();
        if (facts.values.size() != body_count || facts.locals.size() != body_count ||
            signatures.size() != body_count || completions.size() != body_count) {
            error = "component program body and admitted type tables differ"; return {};
        }
        // Closure bodies may not have a declaration-level function signature:
        // their canonical callable shape is carried by the MAKE_CLOSURE result
        // in the enclosing body. Publish that shape once, before descriptors
        // and lazy plans are created, so closure sites, frames, and root
        // admission all authenticate the same immutable signature.
        for (std::size_t caller = 0; caller < body_count; ++caller) {
            for (const auto& instruction : body_at(caller).instructions) {
                if (instruction.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE ||
                    instruction.target_function >= signatures.size() ||
                    instruction.result >= facts.values[caller].size()) continue;
                const auto inferred = instruction.result < body_at(caller).value_type_roots.size() &&
                    body_at(caller).value_type_roots[instruction.result]
                    ? body_at(caller).value_type_roots[instruction.result]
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
        CandidateVector<CandidateVector<std::uint8_t>> shared_locals{
            ComponentCandidateAllocator<CandidateVector<std::uint8_t>>{result->candidate_memory_}};
        if constexpr (image_restore) {
            const auto& image = *result->execution_image_;
            if (image.frames.size() != body_count) {
                error = "serialized image frames do not match admitted bodies";
                return {};
            }
            shared_locals.reserve(body_count);
            for (std::size_t index = 0; index < body_count; ++index) {
                const auto& frame = image.frames[index];
                const auto expected = body_at(index).descriptor.value_count + body_at(index).descriptor.local_count;
                if ((!frame.ranges.empty() && frame.ranges.size() != expected) ||
                    (!frame.binding_indices.empty() && frame.binding_indices.size() != frame.ranges.size())) {
                    error = "serialized image frame state count differs from admitted body";
                    return {};
                }
                CandidateVector<std::uint8_t> local_words(
                    ComponentCandidateAllocator<std::uint8_t>{result->candidate_memory_});
                local_words.assign(body_at(index).descriptor.local_count, 0);
                if (!frame.binding_indices.empty())
                    for (std::size_t local = 0; local < local_words.size(); ++local)
                        if (frame.binding_indices[body_at(index).descriptor.value_count + local] != UINT32_MAX)
                            local_words[local] = 1;
                shared_locals.push_back(std::move(local_words));
            }
        } else if (const auto& baseline = result->source_->precomputed_frame_baseline()) {
            if (baseline->type_words.size() != body_count || baseline->shared_locals.size() != body_count) {
                error = "serialized frame baseline does not match admitted bodies";
                return {};
            }
            shared_locals.reserve(baseline->shared_locals.size());
            for (const auto& baseline_row : baseline->shared_locals) {
                CandidateVector<std::uint8_t> local_words(
                    ComponentCandidateAllocator<std::uint8_t>{result->candidate_memory_});
                local_words.assign(baseline_row.begin(), baseline_row.end());
                shared_locals.push_back(std::move(local_words));
            }
        } else {
            // Source publication does not inspect every executable body just to
            // classify shared locals. The relationship is derived at the same
            // demand boundary as the frame plan, so an unentered function does
            // not force CFG/capture traversal during startup.
            shared_locals.resize(body_count);
        }
        profile_phase("cpp.freeze.shared-local-state-gates");
        result->functions_.resize(body_count);
        result->shared_local_states_.resize(body_count);
        for (auto& state : result->shared_local_states_)
            state = component_candidate_make_shared<SharedLocalsState>(
                result->candidate_memory_, result->candidate_memory_);
        result->call_site_states_.reserve(body_count);
        result->call_site_instruction_kinds_.reserve(body_count);
        result->function_plan_states_.reserve(body_count);
        CandidateVector<std::shared_ptr<CallSiteIndexStorage>> mutable_site_indices{
            ComponentCandidateAllocator<std::shared_ptr<CallSiteIndexStorage>>{
                result->candidate_memory_}};
        mutable_site_indices.reserve(body_count);
        auto shared_locals_owner = component_candidate_make_shared<
            CandidateVector<CandidateVector<std::uint8_t>>>(
                result->candidate_memory_, std::move(shared_locals));
        for (std::size_t index = 0; index < body_count; ++index) {
            const auto& body = body_at(index);
            const bool lazy_body = body.descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY;
            if (!lazy_body && (facts.values[index].size() != body.descriptor.value_count ||
                facts.locals[index].size() != body.descriptor.local_count ||
                facts.values[index].size() + facts.locals[index].size() > UINT32_MAX)) {
                error = "component body state counts differ from admitted type facts"; return {};
            }
            FunctionDescriptor descriptor(result->candidate_memory_);
            descriptor.signature = signatures[index];
            descriptor.completion = completions[index];
            descriptor.local_base = lazy_body
                ? static_cast<std::uint32_t>(facts.values[index].size())
                : body.descriptor.value_count;
            descriptor.shared_locals.assign((*shared_locals_owner)[index].begin(),
                (*shared_locals_owner)[index].end());
            auto site_indices = component_candidate_make_shared<CallSiteIndexStorage>(
                result->candidate_memory_, result->candidate_memory_);
            site_indices->by_instruction.assign(body.instructions.size(), UINT32_MAX);
            descriptor.site_indices = site_indices;
            mutable_site_indices.push_back(std::move(site_indices));
            descriptor.root_state = component_candidate_make_shared<RootState>(
                result->candidate_memory_, result->candidate_memory_);
            if (result->linked_program_) {
                descriptor.owner = result->linked_program_->function_identity(static_cast<std::uint32_t>(index));
                if (!descriptor.owner) {
                    error = "component frame layout lacks an authenticated package owner";
                    return {};
                }
                const auto package_owner = result->package_unit_contains(*descriptor.owner);
                if (package_owner && !*package_owner) {
                    error = "component frame layout owner is outside its package unit";
                    return {};
                }
            }
            if (profile && profile->event && descriptor.owner) {
                constexpr char hex[] = "0123456789abcdef";
                constexpr char prefix[] = "cpp.runtime-function.owner.";
                char phase[sizeof(prefix) + std::numeric_limits<std::size_t>::digits10 + 1 +
                    64 + 1 + std::numeric_limits<std::uint32_t>::digits10 + 1];
                auto* output = std::copy_n(prefix, sizeof(prefix) - 1, phase);
                const auto [index_end, index_error] = std::to_chars(output,
                    phase + sizeof(phase) - 1, index);
                if (index_error != std::errc{}) std::terminate();
                output = index_end;
                *output++ = '.';
                for (const auto byte : descriptor.owner->package.digest) {
                    *output++ = hex[byte >> 4];
                    *output++ = hex[byte & 15];
                }
                *output++ = '.';
                const auto [symbol_end, symbol_error] = std::to_chars(output,
                    phase + sizeof(phase) - 1, descriptor.owner->symbol);
                if (symbol_error != std::errc{}) std::terminate();
                *symbol_end = '\0';
                profile->event(profile->context, phase, 0.0);
            }
            // Non-lazy bodies are already immutable source/artifact products.
            // Bind them once at certificate publication so the hot execution
            // path never falls through to source snapshots or deferred-body
            // mutexes. Lazy bodies intentionally keep an empty slot until
            // their single authenticated publication completes.
            std::shared_ptr<const CheckedFunctionTables> published_body;
            const auto materialized = publication.materialized(static_cast<std::uint32_t>(index));
            const auto source_body = !lazy_body
                ? publication.eager_body(static_cast<std::uint32_t>(index)) : nullptr;
            if (!lazy_body) {
                if(!source_body){error="component eager body has no source snapshot";return {};}
                // Eager source snapshots are immutable and retained by source_.
                // Keep their existing owner instead of charging a duplicate body
                // copy to the candidate-generation quota.
                published_body = source_body;
            }
            BodyCertificate certificate{
                descriptor.signature, descriptor.completion, descriptor.local_base,
                body.descriptor.asynchronous != 0, descriptor.closure_code, descriptor.owner,
                std::move(published_body), materialized.references, source_body};
            descriptor.certificate = component_candidate_make_shared<BodyCertificate>(
                result->candidate_memory_, std::move(certificate));
            result->functions_[index] = std::move(descriptor);
            auto call_state = component_candidate_make_shared<CallSiteState>(
                result->candidate_memory_, result->candidate_memory_);
            call_state->statuses.resize(body.instructions.size(), CallSiteState::Status::Unbuilt);
            call_state->published_mask.store(0, std::memory_order_relaxed);
            result->call_site_states_.push_back(std::move(call_state));
            CandidateVector<std::uint8_t> instruction_kinds(
                ComponentCandidateAllocator<std::uint8_t>{result->candidate_memory_});
            instruction_kinds.assign(body.instructions.size(), 0);
            for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                switch (body.instructions[instruction].opcode) {
                case VJ_CPP_OPCODE_CALL_DIRECT: instruction_kinds[instruction] = 1; break;
                case VJ_CPP_OPCODE_MAKE_CLOSURE: instruction_kinds[instruction] = 2; break;
                case VJ_CPP_OPCODE_CALL_INDIRECT: instruction_kinds[instruction] = 3; break;
                default: break;
                }
            }
            result->call_site_instruction_kinds_.push_back(std::move(instruction_kinds));
            result->function_plan_states_.push_back(component_candidate_make_shared<FunctionPlanState>(
                result->candidate_memory_, result->candidate_memory_));
        }
        std::weak_ptr<CheckedComponentProgram> weak_plan_owner = result;
        auto function_plan_builder = component_candidate_make_shared<FunctionPlanState::Builder>(
            result->candidate_memory_,
            result->candidate_memory_,
            [weak_plan_owner, source = result->source_, shared_locals_owner, max_words, signatures]
            (std::uint32_t selected_function, std::string& error,
             std::shared_ptr<ComponentCandidateMemory> requested_memory) -> bool {
            auto result = weak_plan_owner.lock();
            if (!result) { error = "function plan owner retired before materialization"; return false; }
            const auto allocation_memory = requested_memory ? requested_memory : result->candidate_memory_;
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
            // The certificate/deferred registry owns an immutable body
            // generation. Keep that exact capability in the plan so frame
            // admission and execution can compare generation identity rather
            // than relying on slot counts alone.
            const auto body_snapshot = body_owner;
            const auto& body = *body_snapshot;
            // A lazy body publishes its complete SSA roots during the body
            // transaction above. Snapshot type facts only after that commit;
            // taking the provisional parameter-only table earlier can leave
            // host results with root zero and make a valid frame look
            // unshaped during ReleaseFast artifact construction.
            const auto admitted_values = source->admitted_value_roots_view(index);
            const auto admitted_locals = source->admitted_local_roots_view(index);
            CandidateVector<std::uint32_t> value_words(admitted_values.begin(), admitted_values.end(),
                ComponentCandidateAllocator<std::uint32_t>{allocation_memory});
            CandidateVector<std::uint32_t> local_words(admitted_locals.begin(), admitted_locals.end(),
                ComponentCandidateAllocator<std::uint32_t>{allocation_memory});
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
            CandidateVector<std::uint8_t> demanded_shared_locals{
                ComponentCandidateAllocator<std::uint8_t>{allocation_memory}};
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
            CandidateVector<std::uint32_t> words{
                ComponentCandidateAllocator<std::uint32_t>{allocation_memory}};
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
            CandidateVector<std::uint32_t> shared_values{
                ComponentCandidateAllocator<std::uint32_t>{allocation_memory}};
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
                frame = ComponentFrameLayout::freeze(result->shapes_, words, max_words, error,
                    shared_values, allocation_memory);
            } else {
                frame = ComponentFrameLayout::freeze(result->shapes_, words, max_words, error,
                    shared_values, allocation_memory);
            }
            if (!frame) return false;
            if (selected_function == source->entry_function())
                vj::runtime::startup_trace_process_event("cpp.plan.entry-frame", 0.0);
            for (std::size_t instruction_index = 0; instruction_index < body.instructions.size(); ++instruction_index) {
                const auto& instruction = body.instructions[instruction_index];
                const auto result = instruction.result;
                const bool uses_left = instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL ||
                    instruction.opcode == VJ_CPP_OPCODE_ADD_INT || instruction.opcode == VJ_CPP_OPCODE_SUBTRACT_INT ||
                    instruction.opcode == VJ_CPP_OPCODE_MULTIPLY_INT || instruction.opcode == VJ_CPP_OPCODE_LESS_THAN_INT ||
                    instruction.opcode == VJ_CPP_OPCODE_EQUAL_INT || instruction.opcode == VJ_CPP_OPCODE_EQUAL_BOOL ||
                    instruction.opcode == VJ_CPP_OPCODE_ADD_FLOAT || instruction.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT || instruction.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT || instruction.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_NEGATE_INT || instruction.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_NOT_BOOL || instruction.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_TASK_CLOSE ||
                    instruction.opcode == VJ_CPP_OPCODE_TASK_IS_READY ||
                    instruction.opcode == VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK ||
                    instruction.opcode == VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT ||
                    instruction.opcode == VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK ||
                    instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT ||
                    instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT;
                const bool uses_right = instruction.opcode == VJ_CPP_OPCODE_ADD_INT ||
                    instruction.opcode == VJ_CPP_OPCODE_SUBTRACT_INT || instruction.opcode == VJ_CPP_OPCODE_MULTIPLY_INT ||
                    instruction.opcode == VJ_CPP_OPCODE_LESS_THAN_INT || instruction.opcode == VJ_CPP_OPCODE_EQUAL_INT ||
                    instruction.opcode == VJ_CPP_OPCODE_EQUAL_BOOL || instruction.opcode == VJ_CPP_OPCODE_ADD_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT || instruction.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT || instruction.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ||
                    instruction.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT ||
                    (instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT && instruction.immediate > 0);
                if (instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT &&
                    (instruction.immediate < 0 || instruction.immediate > UINT32_MAX ||
                     (instruction.immediate > 0 && instruction.right == UINT32_MAX))) {
                    error = "component interface call has an invalid method marker or receiver";
                    return false;
                }
                const auto invalid_frame_slot = [&](std::uint32_t slot) {
                    return slot != UINT32_MAX && (slot >= frame->ranges().values.size() ||
                        frame->ranges().values[slot].shape == UINT32_MAX);
                };
                if ((uses_left && invalid_frame_slot(instruction.left)) ||
                    (uses_right && invalid_frame_slot(instruction.right))) {
                    error = "component frame admitted an executable operand without a shape (function=" +
                        std::to_string(index) + ", instruction=" + std::to_string(instruction_index) +
                        ", value=" + std::to_string(uses_left && invalid_frame_slot(instruction.left) ? instruction.left : instruction.right) +
                        ", opcode=" + std::to_string(instruction.opcode) + ", frame_values=" +
                        std::to_string(frame->ranges().values.size()) + ", body_values=" +
                        std::to_string(body.descriptor.value_count) + ", name=" +
                        (index < source->function_names().size()
                            ? std::string{source->function_names()[index].data(), source->function_names()[index].size()}
                            : std::string("<unknown>")) + ")";
                    return false;
                }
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
                        ", name=" + (index < source->function_names().size()
                            ? std::string{source->function_names()[index].data(), source->function_names()[index].size()}
                            : std::string("<unknown>")) + ")";
                    return false;
                }
                if (instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT) {
                    const auto root = result < body.value_type_roots.size()
                        ? body.value_type_roots[result] : 0U;
                    const auto shape = result < frame->ranges().values.size()
                        ? frame->ranges().values[result].shape : UINT32_MAX;
                    const auto root_nodes = source->checked_types().nodes();
                    const auto shape_nodes = frame->owner()->graph().nodes();
                    const auto shape_kind = shape < shape_nodes.size()
                        ? shape_nodes[shape].kind : static_cast<IRTypeKind>(UINT8_MAX);
                    if (!root || root - 1 >= root_nodes.size() ||
                        root_nodes[root - 1].kind != IR_TYPE_STRING ||
                        shape_kind != IR_TYPE_STRING) {
                        error = "string constant result type differs from its admitted body and frame "
                            "(function=" + std::to_string(index) + ", instruction=" +
                            std::to_string(instruction_index) + ", result=" + std::to_string(result) +
                            ", root=" + std::to_string(root) + ", shape=" +
                            std::to_string(shape) + ", shape_kind=" +
                            std::to_string(static_cast<unsigned>(shape_kind)) + ")";
                        return false;
                    }
                }
                const auto validate_operand = [&](std::uint32_t value, const char* role) {
                    if (value == UINT32_MAX ||
                        (value < frame->ranges().values.size() &&
                         frame->ranges().values[value].shape != UINT32_MAX)) return true;
                    error = "component instruction operand is outside its admitted frame (function=" +
                        std::to_string(index) + ", instruction=" + std::to_string(instruction_index) +
                        ", role=" + role + ", value=" + std::to_string(value) + ", opcode=" +
                        std::to_string(instruction.opcode) + ", values=" +
                        std::to_string(body.descriptor.value_count) + ", name=" +
                        (index < source->function_names().size()
                            ? std::string{source->function_names()[index].data(), source->function_names()[index].size()}
                            : std::string("<unknown>")) + ")";
                    return false;
                };
                if (!validate_operand(instruction.left, "left") ||
                    (instruction.opcode != VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP &&
                     !validate_operand(instruction.right, "right"))) return false;
            }
            for (const auto& block : body.blocks) {
                const auto terminator = block.terminator.kind;
                const bool consumes_value = terminator == VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH ||
                    terminator == VJ_CPP_TERMINATOR_SUSPEND ||
                    (terminator == VJ_CPP_TERMINATOR_RETURN && block.terminator.result_type != VJ_CPP_SCALAR_VOID);
                if (consumes_value && (block.terminator.value >= frame->ranges().values.size() ||
                    frame->ranges().values[block.terminator.value].shape == UINT32_MAX)) {
                    error = "component CFG terminator value is outside its admitted frame (function=" +
                        std::to_string(index) + ", block=" + std::to_string(block.id) +
                        ", value=" + std::to_string(block.terminator.value) + ")";
                    return false;
                }
            }
            if (measure_function_parts) frame_restore_ms += elapsed_ms(frame_started, Clock::now());
            FunctionPlan function(allocation_memory);
            // Source tables may be replaced during deferred publication.
            // Keep the plan's body as an immutable value snapshot so its
            // frame, operations, and CFG can never observe an in-place source
            // table mutation after publication.
            function.body_owner = body_snapshot;
            if (body.descriptor.asynchronous)
                function.direct_results = prove_checked_direct_results(body.descriptor.value_count,
                    body.instructions, body.call_arguments, body.phi_inputs, body.blocks,
                    allocation_memory);
            function.frame = std::move(frame);
            function.signature = signatures[index];
            function.local_base = result->functions_[index].local_base;
            function.shared_locals.assign(demanded_shared_locals.begin(), demanded_shared_locals.end());
            function.local_transfer_admitted.resize(body.instructions.size(), 0);
            const auto& local_ranges = function.frame->ranges().values;
            for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                const auto& op = body.instructions[instruction];
                if ((op.opcode != VJ_CPP_OPCODE_LOAD_LOCAL &&
                     op.opcode != VJ_CPP_OPCODE_STORE_LOCAL) ||
                    op.local_slot >= function.shared_locals.size() ||
                    function.shared_locals[op.local_slot])
                    continue;
                if (op.local_slot > UINT32_MAX - function.local_base) continue;
                const auto source = op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL
                    ? function.local_base + op.local_slot : op.left;
                const auto destination = op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL
                    ? op.result : function.local_base + op.local_slot;
                if (source < local_ranges.size() && destination < local_ranges.size() &&
                    local_ranges[source].shape != UINT32_MAX &&
                    local_ranges[source].shape == local_ranges[destination].shape &&
                    function.frame->binding_index(source) == UINT32_MAX &&
                    function.frame->binding_index(destination) == UINT32_MAX)
                    function.local_transfer_admitted[instruction] = 1;
            }
            const auto has_append = std::any_of(body.instructions.begin(), body.instructions.end(),
                [](const auto& op) {
                    return op.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE &&
                        op.immediate == static_cast<std::int64_t>(ArrayOperation::Append);
                });
            if (has_append) {
                const auto has_captures = std::any_of(body.instructions.begin(), body.instructions.end(),
                    [](const auto& op) { return op.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE && op.reserved2; });
                const auto captures = has_captures ? source->capture_table_snapshot(allocation_memory) : nullptr;
                const auto sites = prove_checked_local_array_appends(body, demanded_shared_locals,
                    captures ? std::span<const VjCppScalarCfgCapture>{*captures} :
                        std::span<const VjCppScalarCfgCapture>{});
                if (!sites.empty()) {
                    CandidateVector<std::uint8_t> exact_store(local_words.size(), 1,
                        ComponentCandidateAllocator<std::uint8_t>{allocation_memory});
                    for (const auto& op : body.instructions) {
                        if (op.opcode == VJ_CPP_OPCODE_STORE_LOCAL &&
                            value_words[op.left] != local_words[op.local_slot])
                            exact_store[op.local_slot] = 0;
                    }
                    const auto& graph = result->shapes_->graph();
                    for (const auto& site : sites) {
                        const auto shape = local_words[site.local];
                        const auto& append = body.instructions[site.instruction];
                        const auto source_slot = body.call_arguments[append.first_call_argument].value;
                        if (exact_store[site.local] && shape && shape <= graph.nodes().size() &&
                            graph.identity(shape - 1) == std::optional(shape) &&
                            graph.nodes()[shape - 1].kind == IR_TYPE_ARRAY &&
                            result->shapes_->layouts()[shape - 1].kind == ValueLayoutKind::Reference &&
                            value_words[source_slot] == shape && value_words[append.result] == shape)
                            function.local_array_appends.push_back(site);
                    }
                    std::sort(function.local_array_appends.begin(), function.local_array_appends.end(),
                        [](const auto& a, const auto& b) { return a.instruction < b.instruction; });
                }
            }
            const auto& descriptor = result->functions_[index];
            const auto has_call_site = std::any_of(body.instructions.begin(), body.instructions.end(),
                [](const auto& instruction) {
                    return instruction.opcode == VJ_CPP_OPCODE_CALL_DIRECT ||
                        instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE ||
                        instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT;
                });
            if (has_call_site) {
                if (!descriptor.site_indices || descriptor.site_indices->by_instruction.size() != body.instructions.size()) {
                    error = "component call-site index storage is missing for an admitted body";
                    return false;
                }
                function.site_indices.owner = descriptor.site_indices;
            }
            for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                const auto opcode = body.instructions[instruction].opcode;
                if (opcode != VJ_CPP_OPCODE_CALL_DIRECT && opcode != VJ_CPP_OPCODE_MAKE_CLOSURE &&
                    opcode != VJ_CPP_OPCODE_CALL_INDIRECT) continue;
                const auto site = descriptor.site_indices->by_instruction[instruction];
                if (site == UINT32_MAX) {
                    error = "component call-site index is outside its admitted compact range";
                    return false;
                }
            }
            function.closure_code = descriptor.closure_code;
            if (body.blocks.size() > static_cast<std::size_t>(UINT32_MAX) + 1U) {
                error = "component block index exceeds plan range";
                return false;
            }
            function.block_indices.resize(body.blocks.size());
            bool restore_blocks = false;
            if constexpr (image_restore) {
                const auto& image = *result->execution_image_;
                restore_blocks = function.local_array_appends.empty() &&
                    index < image.blocks.size() && !image.blocks[index].empty();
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
                function.block_indices[block.id] = static_cast<std::uint32_t>(b);
                BlockPlan plan(block.first_instruction, allocation_memory);
                const auto end = block.first_instruction + block.instruction_count;
                while (plan.first_non_phi < end && body.instructions[plan.first_non_phi].opcode == VJ_CPP_OPCODE_PHI) {
                    const auto& phi = body.instructions[plan.first_non_phi++];
                    for (std::uint32_t input = 0; input < phi.phi_input_count; ++input) {
                        const auto incoming = body.phi_inputs[phi.first_phi_input + input];
                        plan.incoming.try_emplace(incoming.predecessor,
                            ComponentCandidateAllocator<ComponentTransfer>{allocation_memory})
                            .first->second.push_back({phi.result, incoming.value});
                    }
                }
                if constexpr (image_restore) {
                    if (restore_blocks) {
                        const auto& encoded = result->execution_image_->blocks[index][b];
                        if (encoded.first_non_phi != plan.first_non_phi ||
                            encoded.incoming.size() != plan.incoming.size()) {
                            error = "execution image block plan differs from its admitted body";
                            return false;
                        }
                        for (std::size_t entry = 0; entry < encoded.incoming.size(); ++entry) {
                            const auto& [predecessor, transfers] = encoded.incoming[entry];
                            if (std::find_if(encoded.incoming.begin(), encoded.incoming.begin() + entry,
                                    [&](const auto& prior) { return prior.first == predecessor; }) !=
                                encoded.incoming.begin() + entry) {
                                error = "execution image block repeats a PHI predecessor";
                                return false;
                            }
                            const auto expected = plan.incoming.find(predecessor);
                            if (expected == plan.incoming.end() || expected->second.size() != transfers.size()) {
                                error = "execution image PHI edge differs from its admitted body";
                                return false;
                            }
                            for (std::size_t move = 0; move < transfers.size(); ++move) {
                                if (transfers[move].first != expected->second[move].destination ||
                                    transfers[move].second != expected->second[move].source) {
                                    error = "execution image PHI transfer differs from its admitted body";
                                    return false;
                                }
                            }
                        }
                    }
                }
                const auto& value_ranges = function.frame->ranges().values;
                for (const auto& [predecessor, transfers] : plan.incoming) {
                    if (predecessor >= body.blocks.size()) {
                        error = "admitted PHI predecessor is outside its function body";
                        return false;
                    }
                    for (const auto transfer : transfers) {
                        if (transfer.destination >= value_ranges.size() ||
                            transfer.source >= value_ranges.size() ||
                            value_ranges[transfer.destination].shape == UINT32_MAX ||
                            value_ranges[transfer.source].shape == UINT32_MAX ||
                            value_ranges[transfer.destination].shape != value_ranges[transfer.source].shape) {
                            error = "admitted PHI transfer has incompatible frame ranges";
                            return false;
                        }
                    }
                }
                function.blocks.push_back(std::move(plan));
            }
            if (measure_function_parts) block_plan_ms += elapsed_ms(block_started, Clock::now());
            if (measure_function_parts) frame_block_ms += elapsed_ms(frame_started, Clock::now());
            CandidateVector<ComponentParameter> parameters{
                ComponentCandidateAllocator<ComponentParameter>{allocation_memory}};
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
            function.parameter_write_proofs.resize(parameters.size(), 0);
            if (measure_function_parts) call_target_ms += elapsed_ms(target_started, Clock::now());
            // Root maps are materialized on first collection use. Complete
            // static validation remains eager; this only moves execution-only
            // GC metadata out of ordinary startup.
            const auto operations_started = measure_function_parts ? Clock::now() : Clock::time_point{};
            bool image_records_complete = false;
            if constexpr (image_restore) {
                image_records_complete = function.local_array_appends.empty() && image &&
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
                CandidateVector<NativeInstruction> restored_native(
                    ComponentCandidateAllocator<NativeInstruction>{allocation_memory});
                restored_native.reserve(image->native_instructions[index].size());
                using NormalizedOperations = CandidateVector<NormalizedExecutionOperation>;
                auto normalized_operations = component_candidate_make_shared<NormalizedOperations>(
                    allocation_memory,
                    ComponentCandidateAllocator<NormalizedExecutionOperation>{allocation_memory});
                normalized_operations->reserve(image->operations[index].size());
                for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                    const auto operation_restore_started = measure_function_parts ? Clock::now() : Clock::time_point{};
                    NormalizedExecutionOperation normalized_operation{
                        image->operations[index][instruction], allocation_memory};
                    auto& encoded = normalized_operation;
                    if (encoded.function != index || encoded.instruction != instruction ||
                        encoded.kind > static_cast<std::uint8_t>(ComponentOperationPlan::Kind::AnyMatchesCallable)) {
                        error = "execution image operation identity or kind is invalid";
                        return false;
                    }
                    const auto& ranges = function.frame->ranges().values;
                    if (encoded.result < ranges.size()) encoded.result_shape = ranges[encoded.result].shape;
                    const auto kind = static_cast<ComponentOperationPlan::Kind>(encoded.kind);
                    const auto& body_instruction = body.instructions[instruction];
                    if (kind >= ComponentOperationPlan::Kind::ObjectConstruct &&
                        kind <= ComponentOperationPlan::Kind::ObjectIndexWrite) {
                        const auto ordinal = static_cast<std::uint32_t>(kind) -
                            static_cast<std::uint32_t>(ComponentOperationPlan::Kind::ObjectConstruct) + 1;
                        if (body_instruction.opcode != VJ_CPP_OPCODE_CALL_HOST ||
                            body_instruction.host_module_index != object_runtime_module ||
                            body_instruction.host_function_ordinal != ordinal ||
                            body_instruction.result != encoded.result ||
                            body_instruction.call_argument_count != encoded.operands.size() ||
                            body_instruction.first_call_argument > body.call_arguments.size() ||
                            encoded.operands.size() > body.call_arguments.size() - body_instruction.first_call_argument) {
                            error = "execution image object operation differs from its admitted instruction";
                            return false;
                        }
                        for (std::size_t argument = 0; argument < encoded.operands.size(); ++argument)
                            if (body.call_arguments[body_instruction.first_call_argument + argument].value !=
                                encoded.operands[argument].value) {
                                error = "execution image object operand differs from its admitted instruction";
                                return false;
                            }
                    }
                    if (kind == ComponentOperationPlan::Kind::AnyMatchesCallable || kind == ComponentOperationPlan::Kind::AnyBox ||
                        kind == ComponentOperationPlan::Kind::AnyDisplay || kind == ComponentOperationPlan::Kind::AnyUnbox) {
                        const auto expected = kind == ComponentOperationPlan::Kind::AnyMatchesCallable ? AnyOperation::MatchesCallable :
                            kind == ComponentOperationPlan::Kind::AnyBox ? AnyOperation::Box :
                            kind == ComponentOperationPlan::Kind::AnyDisplay ? AnyOperation::Display : AnyOperation::Unbox;
                        if (body_instruction.opcode != VJ_CPP_OPCODE_CALL_HOST ||
                            body_instruction.host_module_index != any_runtime_module ||
                            body_instruction.host_function_ordinal != static_cast<std::uint32_t>(expected) ||
                            body_instruction.result != encoded.result ||
                            body_instruction.call_argument_count != 1 || encoded.operands.size() != 1 ||
                            body_instruction.first_call_argument >= body.call_arguments.size() ||
                            body.call_arguments[body_instruction.first_call_argument].value != encoded.operands[0].value) {
                            error = "execution image Any operation differs from its admitted instruction";
                            return false;
                        }
                    }
                    if (kind == ComponentOperationPlan::Kind::OptionalUndefined &&
                        (body_instruction.opcode != VJ_CPP_OPCODE_CALL_HOST ||
                         body_instruction.host_module_index != optional_runtime_module ||
                         body_instruction.host_function_ordinal != static_cast<std::uint32_t>(OptionalOperation::Undefined) ||
                         body_instruction.result != encoded.result || body_instruction.call_argument_count != 0 ||
                         !encoded.operands.empty())) {
                        error = "execution image undefined literal differs from its admitted instruction";
                        return false;
                    }
                    if (kind == ComponentOperationPlan::Kind::InterfaceBox ||
                        kind == ComponentOperationPlan::Kind::InterfaceMethod) {
                        const auto expected = kind == ComponentOperationPlan::Kind::InterfaceBox
                            ? InterfaceOperation::Box : InterfaceOperation::Method;
                        if (body_instruction.opcode != VJ_CPP_OPCODE_CALL_HOST ||
                            body_instruction.host_module_index != interface_runtime_module ||
                            body_instruction.host_function_ordinal != static_cast<std::uint32_t>(expected) ||
                            body_instruction.result != encoded.result) {
                            error = "execution image interface operation differs from its admitted instruction";
                            return false;
                        }
                    }
                    const bool string_constant =
                        body_instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT;
                    if (string_constant != (kind == ComponentOperationPlan::Kind::Literal)) {
                        error = "execution image literal kind differs from its admitted opcode "
                            "(function=" + std::to_string(index) + ", instruction=" +
                            std::to_string(instruction) + ", opcode=" +
                            std::to_string(body_instruction.opcode) + ", kind=" +
                            std::to_string(encoded.kind) + ")";
                        return false;
                    }
                    if (string_constant) {
                        const auto result = body_instruction.result;
                        const auto root = result < body.value_type_roots.size()
                            ? body.value_type_roots[result] : 0U;
                        const auto shape = result < ranges.size() ? ranges[result].shape : UINT32_MAX;
                        const auto root_nodes = source->checked_types().nodes();
                        const auto shape_nodes = function.frame->owner()->graph().nodes();
                        if (!root || root - 1 >= root_nodes.size() ||
                            root_nodes[root - 1].kind != IR_TYPE_STRING ||
                            shape >= shape_nodes.size() || shape_nodes[shape].kind != IR_TYPE_STRING) {
                            error = "execution image string literal has incompatible admitted types "
                                "(function=" + std::to_string(index) + ", instruction=" +
                                std::to_string(instruction) + ", result=" + std::to_string(result) +
                                ", root=" + std::to_string(root) + ", shape=" +
                                std::to_string(shape) + ")";
                            return false;
                        }
                    }
                    const bool constructs_without_operands = kind == ComponentOperationPlan::Kind::RecordBuild ||
                        kind == ComponentOperationPlan::Kind::ArrayBuild || kind == ComponentOperationPlan::Kind::VariantBuild ||
                        kind == ComponentOperationPlan::Kind::OptionalNone || kind == ComponentOperationPlan::Kind::OptionalWrap ||
                        kind == ComponentOperationPlan::Kind::OptionalUndefined;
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
                            restored_operands, error,
                            kind == ComponentOperationPlan::Kind::AnyMatchesCallable ? body_instruction.host_result_type_index :
                            body_instruction.immediate >= 0 &&
                                static_cast<std::uint64_t>(body_instruction.immediate) <= UINT32_MAX
                                ? static_cast<std::uint32_t>(body_instruction.immediate) : UINT32_MAX,
                            body_instruction.host_result_type_index)) return false;
                    if (measure_function_parts)
                        operation_restore_ms += elapsed_ms(operation_restore_started, Clock::now());
                    const auto native_decode_started = measure_function_parts ? Clock::now() : Clock::time_point{};
                    const auto& image_native = image->native_instructions[index][instruction];
                    if (!image_native.valid_tags()) {
                        error = "execution image native instruction kind is invalid";
                        return false;
                    }
                    if (measure_function_parts)
                        native_decode_ms += elapsed_ms(native_decode_started, Clock::now());
                    restored_native.push_back(NativeInstruction{
                        image_native.kind, image_native.binary, image_native.result,
                        image_native.left, image_native.right, image_native.target});
                    normalized_operations->push_back(std::move(normalized_operation));
                }
                const auto frame = function.frame;
                    function.operations.set_lazy(body.instructions.size(),
                    [frame, normalized_operations, body_snapshot](auto& materialized) {
                        for (const auto& encoded : *normalized_operations) {
                            const std::span<const VjCppScalarCfgCallArgument> operands(
                                encoded.operands.data(), encoded.operands.size());
                            const auto& instruction = body_snapshot->instructions[encoded.instruction];
                            materialized.push_back(ComponentOperationPlan::restore_authenticated(
                                encoded.function, encoded.instruction,
                                static_cast<ComponentOperationPlan::Kind>(encoded.kind),
                                encoded.result, encoded.result_shape, encoded.aggregate_shape,
                                encoded.literal, encoded.string, encoded.module, *frame, operands,
                                encoded.kind == static_cast<std::uint8_t>(ComponentOperationPlan::Kind::AnyMatchesCallable) ? instruction.host_result_type_index :
                                instruction.immediate >= 0 &&
                                    static_cast<std::uint64_t>(instruction.immediate) <= UINT32_MAX
                                    ? static_cast<std::uint32_t>(instruction.immediate) : UINT32_MAX));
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
            // Derive once from the exact immutable body before plan publication,
            // including image hydration. Activations retain these same facts.
            function.cfg_feedback = CheckedCfgBackedges::derive(
                body.blocks, std::span<const std::uint32_t>(function.block_indices),
                body.descriptor.entry_block,
                allocation_memory);
            auto published = component_candidate_make_shared<FunctionPlan>(
                allocation_memory, std::move(function));
            {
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
            CandidateSet<CheckedPackageId, CheckedPackageIdHash> executable_packages(
                0, CheckedPackageIdHash{}, std::equal_to<CheckedPackageId>{},
                ComponentCandidateAllocator<CheckedPackageId>{result->candidate_memory_});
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
                CandidateSet<CheckedGlobalId, CheckedGlobalIdHash> canonical_global_ids(
                    0, CheckedGlobalIdHash{}, std::equal_to<CheckedGlobalId>{},
                    ComponentCandidateAllocator<CheckedGlobalId>{result->candidate_memory_});
                CandidateSet<CheckedPackageId, CheckedPackageIdHash> explicit_global_packages(
                    0, CheckedPackageIdHash{}, std::equal_to<CheckedPackageId>{},
                    ComponentCandidateAllocator<CheckedPackageId>{result->candidate_memory_});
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
                CandidateVector<std::uint8_t> global_owner_seen(global_rows.size(), 0,
                    ComponentCandidateAllocator<std::uint8_t>{result->candidate_memory_});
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
        for (std::uint32_t function = 0; function < body_count; ++function) {
            const auto materialized = publication.materialized(function);
            if (materialized.body && !result->validate_materialized_references(function,
                    *materialized.body, materialized.references, error)) return {};
        }
        if (linked_metadata && result->linked_program_) {
            for (const auto& reference:linked_metadata->relocations()) {
                if (reference.kind!=CheckedFunctionReferenceKind::FunctionValue) continue;
                const auto caller=result->linked_program_->function_index(reference.caller);
                const auto target=result->linked_program_->function_index(reference.target);
                if (!caller || !target || *caller>=body_count || *target>=body_count) {
                    error="function-value reference has no canonical owner index";return {};
                }
                const auto& body=body_at(*caller);
                if (body.descriptor.entry_block==VJ_CPP_LAZY_FUNCTION_ENTRY) continue;
                if (reference.caller_instruction>=body.instructions.size()) {
                    error="function-value reference instruction is outside its owner";return {};
                }
                const auto& op=body.instructions[reference.caller_instruction];
                if (op.opcode!=VJ_CPP_OPCODE_FUNCTION_ID || op.target_function!=*target || op.immediate!=*target) {
                    error="function-value reference differs from its canonical instruction";return {};
                }
            }
            for (std::uint32_t caller=0;caller<body_count;++caller) {
                const auto owner=result->linked_program_->function_identity(caller);
                for (std::uint32_t index=0;index<body_at(caller).instructions.size();++index) {
                    const auto& op=body_at(caller).instructions[index];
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
        using CallIndex = std::pair<std::size_t, std::size_t>;
        CandidateVector<CallIndex> call_indices{
            ComponentCandidateAllocator<CallIndex>{result->candidate_memory_}};
        double call_index_collection_ms = 0.0;
        double closure_site_ms = 0.0;
        double indirect_site_ms = 0.0;
        double direct_site_ms = 0.0;
        const auto call_index_collection_started = Clock::now();
        const auto& execution_image = result->execution_image_;
        using EncodedCallSite = const CheckedSourceProgram::ExecutionImage::CallSite*;
        CandidateMap<std::uint64_t, EncodedCallSite, std::hash<std::uint64_t>> encoded_sites(
            0, std::hash<std::uint64_t>{}, std::equal_to<std::uint64_t>{},
            ComponentCandidateAllocator<std::pair<const std::uint64_t, EncodedCallSite>>{
                result->candidate_memory_});
        if constexpr (image_restore) {
            encoded_sites.reserve(execution_image->call_sites.size());
            call_indices.reserve(execution_image->call_sites.size());
            for (const auto& encoded : execution_image->call_sites) {
                // Call-site records are an optional persisted optimization.
                // A body/table generation remains authoritative; stale or
                // partial records are discarded and rebuilt at the first real
                // entry instead of making image hydration fail before launch.
                if (encoded.caller >= body_count ||
                    encoded.instruction >= body_at(encoded.caller).instructions.size()) continue;
                const auto opcode = body_at(encoded.caller).instructions[encoded.instruction].opcode;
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
            for (std::size_t caller = 0; caller < body_count; ++caller) {
                for (std::size_t index = 0; index < body_at(caller).instructions.size(); ++index) {
                    const auto opcode = body_at(caller).instructions[index].opcode;
                    if (opcode != VJ_CPP_OPCODE_MAKE_CLOSURE &&
                        opcode != VJ_CPP_OPCODE_CALL_INDIRECT &&
                        opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
                    const auto key = (static_cast<std::uint64_t>(caller) << 32) | index;
                    if (!encoded_sites.contains(key)) call_indices.emplace_back(caller, index);
                }
            }
        } else {
            for (std::size_t caller = 0; caller < body_count; ++caller)
                for (std::size_t index = 0; index < body_at(caller).instructions.size(); ++index)
                    if (body_at(caller).instructions[index].opcode == VJ_CPP_OPCODE_MAKE_CLOSURE ||
                        body_at(caller).instructions[index].opcode == VJ_CPP_OPCODE_CALL_INDIRECT ||
                        body_at(caller).instructions[index].opcode == VJ_CPP_OPCODE_CALL_DIRECT)
                        call_indices.emplace_back(caller, index);
        }
        // Reserve deterministic, stable slots up front. Per-caller builders
        // may then publish into disjoint elements without resizing a vector
        // that execution code can concurrently read.
        std::size_t direct_count = 0, closure_count = 0, indirect_count = 0;
        const auto next_index = [](std::size_t& count) -> std::uint32_t {
            if (count >= UINT32_MAX)
                throw std::length_error("component call-site catalog exceeds compact range");
            return static_cast<std::uint32_t>(count++);
        };
        for (const auto [caller, index] : call_indices) {
            const auto& call = body_at(caller).instructions[index];
            auto& site_indices = mutable_site_indices[caller];
            if (!site_indices || index >= site_indices->by_instruction.size())
                throw std::logic_error("component call-site index storage is missing");
            if (call.opcode == VJ_CPP_OPCODE_CALL_DIRECT)
                site_indices->by_instruction[index] = next_index(direct_count);
            else if (call.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE) {
                site_indices->by_instruction[index] = next_index(closure_count);
                if (call.target_function < result->functions_.size())
                    result->functions_[call.target_function].closure_code = true;
            } else if (call.opcode == VJ_CPP_OPCODE_CALL_INDIRECT)
                site_indices->by_instruction[index] = next_index(indirect_count);
        }
        result->direct_sites_.resize(direct_count);
        result->closure_sites_.resize(closure_count);
        result->indirect_sites_.resize(indirect_count);
        for (const auto [caller, index] : call_indices) {
            const auto& call = body_at(caller).instructions[index];
            if (call.opcode != VJ_CPP_OPCODE_CALL_DIRECT) continue;
            const auto slot = mutable_site_indices[caller]->by_instruction[index];
            auto& site = result->direct_sites_[slot];
            site.caller = static_cast<std::uint32_t>(caller);
            site.instruction = static_cast<std::uint32_t>(index);
            site.target = call.target_function;
            site.function_value = call.left;
        }
        call_index_collection_ms = std::chrono::duration<double, std::milli>(
            Clock::now() - call_index_collection_started).count();
        // Plan publication follows call-site index admission, but remains
        // demand-driven for both source and artifact execution. Function plans
        // retain the immutable per-instruction index snapshot without copying
        // it or constructing frames for functions that are never entered.
        auto call_indices_owner = component_candidate_make_shared<CandidateVector<CallIndex>>(
            result->candidate_memory_, std::move(call_indices));
        auto encoded_sites_owner = component_candidate_make_shared<decltype(encoded_sites)>(
            result->candidate_memory_, std::move(encoded_sites));
        std::weak_ptr<CheckedComponentProgram> weak_result = result;
        auto call_site_builder = component_candidate_make_shared<CallSiteState::Builder>(
            result->candidate_memory_,
            result->candidate_memory_,
            [weak_result, source = result->source_, stable_bodies, signatures,
             call_indices_owner, encoded_sites_owner, max_words]
            (std::uint32_t selected_caller, std::uint32_t selected_instruction, std::string& error,
             std::shared_ptr<ComponentCandidateMemory> requested_memory) -> bool {
        auto result = weak_result.lock();
        if (!result) { error = "call-site owner retired before materialization"; return false; }
        const auto allocation_memory = requested_memory ? requested_memory : result->candidate_memory_;
        const auto source_bodies = source->functions();
        const auto body_count = stable_bodies ? stable_bodies->size() : source_bodies.size();
        const auto body_at = [&](std::size_t index) -> const CheckedFunctionTables& {
            return stable_bodies ? *(*stable_bodies)[index] : source_bodies[index];
        };
        // Closure metadata depends on the checked body and stable site index,
        // not on a frame or operation plan. Keep those plans demand-driven
        // until the caller actually executes.
        auto caller_owner = result->executable_body(selected_caller);
        if (!caller_owner && !result->materialize_deferred_body(selected_caller, error)) return false;
        if (!caller_owner) caller_owner = result->executable_body(selected_caller);
        if (!caller_owner) { error = "call-site caller has no executable body"; return false; }
        if (selected_instruction >= caller_owner->instructions.size()) {
            error = "requested call-site instruction is outside its admitted body";
            return false;
        }
        const auto& requested_call = caller_owner->instructions[selected_instruction];
        std::shared_ptr<const FunctionPlan> caller_plan;
        if (requested_call.opcode != VJ_CPP_OPCODE_MAKE_CLOSURE) {
            caller_plan = result->function_plan(selected_caller, error, allocation_memory);
            if (!caller_plan) return false;
            if (caller_plan->body_owner.get() != caller_owner.get()) {
                error = "call-site plan differs from its admitted caller body";
                return false;
            }
        }
        double closure_site_ms = 0.0, indirect_site_ms = 0.0, direct_site_ms = 0.0;
        bool admitted_call = false;
        {
            std::lock_guard index_guard(result->call_site_index_mutex_);
            admitted_call = selected_caller < result->call_site_instruction_kinds_.size() &&
                selected_instruction < result->call_site_instruction_kinds_[selected_caller].size() &&
                result->call_site_instruction_kinds_[selected_caller][selected_instruction] != 0;
        }
        if (!admitted_call) {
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
                        call.target_function, closure_signature, allocation_memory};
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
                    // Lazy declarations carry parameter roots only. Recover scoped
                    // locals from the published body and its canonical stores.
                    const auto local_words_for = [&](std::uint32_t function,
                        const std::shared_ptr<const CheckedFunctionTables>& body) {
                        CandidateVector<std::uint32_t> roots{
                            ComponentCandidateAllocator<std::uint32_t>{allocation_memory}};
                        if (!body || !call.reserved2) return roots;
                        std::uint32_t extent = body->descriptor.local_count;
                        for (const auto& instruction : body->instructions) {
                            if ((instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ||
                                 instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL) &&
                                instruction.local_slot < UINT32_MAX)
                                extent = std::max(extent, instruction.local_slot + 1);
                        }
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
                        return roots;
                    };
                    const auto caller_local_words = local_words_for(selected_caller, caller_owner);
                    const auto target_words_storage = call.target_function == selected_caller
                        ? CandidateVector<std::uint32_t>{
                            ComponentCandidateAllocator<std::uint32_t>{allocation_memory}}
                        : local_words_for(call.target_function, target_body);
                    const auto& target_local_words = call.target_function == selected_caller
                        ? caller_local_words : target_words_storage;
                    // Capture indices name the generation table. Copy only this site's
                    // rows under the source owner's publication lock.
                    CheckedExecutableBodyResources::CandidateCaptures captures{
                        ComponentCandidateAllocator<VjCppScalarCfgCapture>{allocation_memory}};
                    if (call.reserved2 && !source->copy_capture_range(call.reserved, call.reserved2, captures)) {
                        error = "closure capture range is outside the generation capture table";
                        return {};
                    }
                    for (std::size_t c = 0; c < captures.size(); ++c) {
                        const auto& capture = captures[c];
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
                        const auto source_local = capture.source_local_slot;
                        const auto target_local = capture.target_local_slot;
                        const auto source_word = caller_local_words[source_local];
                        const bool shared = capture.mode == VJ_CPP_CAPTURE_SHARED_CELL;
                        if (!target_lazy &&
                            (target_local >= target_local_words.size() ||
                             source_word != target_local_words[target_local])) {
                            error = "frozen capture source/target canonical types differ (caller=" +
                                std::to_string(selected_caller) + ", target=" +
                                std::to_string(call.target_function) + ", sourceSlot=" +
                                std::to_string(source_local) + ", targetSlot=" +
                                std::to_string(target_local) + ", sourceType=" +
                                std::to_string(source_word) + ", targetType=" +
                                std::to_string(target_local < target_local_words.size()
                                    ? target_local_words[target_local] : 0) + ")";
                            error.pop_back();
                            const auto append_function_name = [&](const char* role,
                                                                  std::uint32_t function) {
                                error += ", "; error += role; error += "Name=";
                                const auto names = source->function_names();
                                if (function < names.size())
                                    error.append(names[function].data(), names[function].size());
                                else error += "<unknown>";
                            };
                            const auto append_type_name = [&](const char* role,
                                                              std::uint32_t word) {
                                error += ", "; error += role; error += "TypeName=";
                                const auto nodes = result->shapes_->graph().nodes();
                                if (word == 0 || word > nodes.size()) {
                                    error += "<unknown>";
                                    return;
                                }
                                const auto& node = nodes[word - 1];
                                error.append(node.name.data(), node.name.size());
                                error += "@";
                                error.append(node.defining_module.data(), node.defining_module.size());
                                error += "#" + std::to_string(node.nominal_declaration_id);
                            };
                            append_function_name("caller", selected_caller);
                            append_function_name("target", call.target_function);
                            append_type_name("source", source_word);
                            append_type_name("target", target_local < target_local_words.size()
                                ? target_local_words[target_local] : 0);
                            error += ")";
                            return {};
                        }
                        if(!source_word || source_word-1>=result->shapes_->layouts().size() ||
                            result->shapes_->graph().identity(source_word-1)!=std::optional(source_word)){
                            error="frozen capture requires an admitted canonical type";return {};
                        }
                        const auto width = shared ? std::uint32_t{1} :
                            result->shapes_->layouts()[source_word - 1].words;
                        if(width>max_words-site.payload_words){
                            error="closure capture payload exceeds its admitted budget";return {};
                        }
                        site.captures.push_back({source_local,target_local,
                            source_word,shared,site.payload_words,width});
                        site.payload_words+=width;
                    }
                    site.published = true;
                    result->closure_sites_[result->functions_[caller].site_indices->by_instruction[index]] = std::move(site);
                    closure_site_ms += std::chrono::duration<double, std::milli>(
                        Clock::now() - site_started).count();
                    continue;
                }
                if (call.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
                    CandidateVector<std::uint32_t> arguments{
                        ComponentCandidateAllocator<std::uint32_t>{allocation_memory}};
                    for (std::uint32_t arg = 0; arg < call.call_argument_count; ++arg)
                        arguments.push_back(caller_owner->call_arguments[call.first_call_argument + arg].value);
                    std::shared_ptr<const ComponentCallSite> site;
                    const auto caller_values = source->admitted_value_roots_view(caller);
                    if (call.left >= caller_values.size()) {
                        error = "indirect call signature value is outside admitted caller roots";
                        return false;
                    }
                    if constexpr (image_restore) {
                        site = ComponentCallSite::restore_unbound_authenticated(caller_plan->frame,
                            caller_values[call.left], arguments,
                            call.result == UINT32_MAX ? std::nullopt : std::optional<std::uint32_t>(call.result), error,
                            call.immediate > 0 && call.immediate <= UINT32_MAX
                                ? std::optional<std::uint32_t>(call.right) : std::nullopt,
                            call.immediate > 0 && call.immediate <= UINT32_MAX
                                ? static_cast<std::uint32_t>(call.immediate - 1) : UINT32_MAX);
                    } else {
                        site = ComponentCallSite::freeze_caller(caller_plan->frame,
                            caller_values[call.left], arguments,
                            call.result == UINT32_MAX ? std::nullopt : std::optional<std::uint32_t>(call.result), error,
                            {}, false,
                            call.immediate > 0 && call.immediate <= UINT32_MAX
                                ? std::optional<std::uint32_t>(call.right) : std::nullopt,
                            call.immediate > 0 && call.immediate <= UINT32_MAX
                                ? static_cast<std::uint32_t>(call.immediate - 1) : UINT32_MAX);
                    }
                    if (!site) return {};
                    const auto slot=result->functions_[caller].site_indices->by_instruction[index];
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
                if (caller >= body_count || caller >= result->functions_.size() ||
                    !result->functions_[caller].site_indices ||
                    index >= result->functions_[caller].site_indices->by_instruction.size()) {
                    error = "direct call caller has no admitted body or site index";
                    return {};
                }
                auto target = call.target_function;
                if (target >= body_count && result->linked_program_) {
                    const auto caller_identity = result->linked_program_->function_identity(caller);
                    if (caller_identity) {
                        if (const auto* target_identity = result->linked_program_->relocation_target(
                                *caller_identity, static_cast<std::uint32_t>(index))) {
                            if (const auto resolved_index = result->linked_program_->function_index(*target_identity))
                                target = *resolved_index;
                        }
                    }

                }
                if (target >= body_count) {
                    error = "component call target is outside admitted bodies (caller=" +
                        std::to_string(caller) + ", target=" + std::to_string(target) +
                        ", bodies=" + std::to_string(body_count) + ")";
                    return {};
                }
                // Semantic publication uses the checked signature and package
                // relocation in every input mode. Callee frames belong to
                // actual entry or native-plan demand, never site identity.
                CandidateVector<std::uint32_t> arguments{
                    ComponentCandidateAllocator<std::uint32_t>{allocation_memory}};
                for (std::uint32_t arg = 0; arg < call.call_argument_count; ++arg)
                    arguments.push_back(caller_owner->call_arguments[call.first_call_argument + arg].value);
                const std::optional<std::uint32_t> receiver = call.result == UINT32_MAX
                    ? std::nullopt : std::optional<std::uint32_t>(call.result);
                auto site=ComponentCallSite::freeze_caller(caller_plan->frame,
                    signatures[target],arguments,receiver,error,nullptr,
                    body_at(target).descriptor.asynchronous!=0);
                if (!site) return {};
                bool continuation_fusion_candidate = false;
                if (caller_owner->descriptor.asynchronous &&
                    body_at(target).descriptor.asynchronous) {
                    // Checked await lowers to a suspend terminator followed
                    // by RESUME_VALUE. Only the exact call-to-terminator
                    // shape is classified; aliases, branches, host effects,
                    // and intervening operations keep the ordinary protocol.
                    for (const auto& block : body_at(caller).blocks) {
                        const auto block_end = block.first_instruction + block.instruction_count;
                        if (index + 1 == block_end &&
                            block.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND &&
                            block.terminator.value == call.result) {
                            continuation_fusion_candidate = true;
                            break;
                        }
                    }
                }
                const auto direct_slot=result->functions_[caller].site_indices->by_instruction[index];
                if (direct_slot == UINT32_MAX || direct_slot >= result->direct_sites_.size()) {
                    error = "direct call site slot is outside the admitted catalog";
                    return {};
                }
                const auto dispatch_class = body_at(target).descriptor.asynchronous
                    ? DirectDispatchClass::Asynchronous : DirectDispatchClass::Synchronous;
                result->direct_sites_[direct_slot]=DirectSite{static_cast<std::uint32_t>(caller),
                    static_cast<std::uint32_t>(index), target, call.left,
                    continuation_fusion_candidate, dispatch_class,
                    component_candidate_make_shared<NativeCallState>(allocation_memory),
                    std::move(site), {}, {}};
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
                if (body_at(index).descriptor.entry_block == VJ_CPP_LAZY_FUNCTION_ENTRY)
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
            profile->event(profile->context,
                image_restore ? "cpp.restore.call-site-index" : "cpp.freeze.call-site-index",
                call_index_collection_ms);
            profile->event(profile->context,
                image_restore ? "cpp.restore.closure-sites" : "cpp.freeze.closure-sites",
                closure_site_ms);
            profile->event(profile->context,
                image_restore ? "cpp.restore.indirect-sites" : "cpp.freeze.indirect-sites",
                indirect_site_ms);
            profile->event(profile->context,
                image_restore ? "cpp.restore.direct-sites" : "cpp.freeze.direct-sites",
                direct_site_ms);
        }
        profile_phase("cpp.freeze.call-sites");
        return result;
    }
public:
    [[nodiscard]] std::span<const FunctionDescriptor> functions() const noexcept { return functions_; }
    [[nodiscard]] std::uint64_t candidate_retry_epoch() const noexcept {
        return candidate_retry_epoch_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::uint64_t candidate_plan_invalidation_epoch() const noexcept {
        return candidate_plan_invalidation_epoch_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::uint64_t candidate_source_body_epoch() const noexcept {
        return candidate_source_body_epoch_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::optional<std::uint32_t> candidate_source_body_change_since(
        std::uint64_t submitted_epoch) const {
        std::lock_guard guard(generation_publication_mutex_);
        const auto current = candidate_source_body_epoch();
        if (current == UINT64_MAX || current <= submitted_epoch || current - submitted_epoch != 1)
            return std::nullopt;
        return last_candidate_source_body_function_;
    }
    [[nodiscard]] std::shared_ptr<const BodyCertificate> body_certificate(
        std::uint32_t function) const noexcept {
        return function < functions_.size() ? functions_[function].certificate
                                             : std::shared_ptr<const BodyCertificate>{};
    }
    template<class ByteAllocator>
    [[nodiscard]] bool ensure_shared_locals(std::uint32_t function,
        std::vector<std::uint8_t, ByteAllocator>& value, std::string& error) const {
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
                value.assign(functions_[function].shared_locals.begin(),
                    functions_[function].shared_locals.end());
                return true;
            }
        }
        auto& state = *shared_local_states_[function];
        std::lock_guard state_guard(state.mutex);
        if (!state.attempted) {
            using SlotAllocator = typename std::allocator_traits<ByteAllocator>::template
                rebind_alloc<std::uint32_t>;
            std::vector<std::uint32_t, SlotAllocator> lexical_slots{
                SlotAllocator{value.get_allocator()}};
            const CheckedSourceProgram* lexical_owner = source_.get();
            auto lexical_function = function;
            if (!source_->lowering_context() && functions_[function].owner) {
                if (const auto location = source_->locate_storage_function(function)) {
                    lexical_owner = location->source->program.get(); lexical_function = location->local;
                }
            }
            if (!lexical_owner->lexical_shared_capture_slots(lexical_function, lexical_slots, error)) return false;
            std::vector<std::uint8_t, ByteAllocator> built{value.get_allocator()};
            if (!source_->shared_local_bitmap(function, lexical_slots, built, error)) return false;
            CandidateVector<std::uint8_t> retained{
                ComponentCandidateAllocator<std::uint8_t>{runtime_allocation_memory()}};
            retained.assign(built.begin(), built.end());
            state.value = std::move(retained);
            state.attempted = true;
        }
        value.assign(state.value.begin(), state.value.end());
        return true;
    }
    [[nodiscard]] std::shared_ptr<const FunctionPlan> function_plan(std::uint32_t function, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> allocation_memory = {}) const {
        error.clear();
        if (function >= function_plan_states_.size()) {
            error = "function plan is outside the admitted component";
            return {};
        }
        const auto& state = *function_plan_states_[function];
        const bool trace_entry = function == source_->entry_function();
        if (trace_entry)
            vj::runtime::startup_trace_process_event("cpp.plan.entry-gate", 0.0);
        // Return the exact plan whose body was checked. A second load after
        // validation could acquire a different publication.
        const auto pin_current = [&]() -> std::shared_ptr<const FunctionPlan> {
            auto plan = std::atomic_load_explicit(&state.published_plan, std::memory_order_acquire);
            if (!plan || !plan->frame || !plan->body_owner) return {};
            const auto body = executable_body(function);
            if (!body || plan->body_owner.get() != body.get() ||
                plan->frame->ranges().values.size() !=
                    static_cast<std::size_t>(body->descriptor.value_count) + body->descriptor.local_count)
                return {};
            return plan;
        };
        if (state.published.load(std::memory_order_acquire))
            if (auto plan = pin_current()) return plan;

        // Lazy declarations only have enough facts to describe parameters.
        // Publish their complete body before admitting its frame plan.
        if (functions_[function].certificate &&
            !std::atomic_load_explicit(&functions_[function].certificate->body, std::memory_order_acquire)) {
            if (defer_optional_lazy_body(function)) {
                error = optional_body_deferred;
                return {};
            }
            if (!materialize_deferred_body(function, error)) return {};
        }
        std::unique_lock lock(state.mutex);
        if (trace_entry)
            vj::runtime::startup_trace_process_event("cpp.plan.entry-wait-begin", 0.0);
        state.ready.wait(lock, [&] { return !state.building; });
        if (trace_entry)
            vj::runtime::startup_trace_process_event("cpp.plan.entry-wait-end", 0.0);
        if (state.published.load(std::memory_order_acquire)) {
            if (auto plan = pin_current()) return plan;
            std::lock_guard publication_guard(generation_publication_mutex_);
            state.published_identity.store(nullptr, std::memory_order_release);
            functions_[function].executable.reset();
            std::atomic_store_explicit(&state.published_plan,
                std::shared_ptr<const FunctionPlan>{}, std::memory_order_release);
            state.published.store(false, std::memory_order_release);
            note_candidate_plan_invalidation();
            note_candidate_retry_mutation();
            state.error.clear();
        }
        if (!state.error.empty()) { error.assign(state.error.data(), state.error.size()); return {}; }
        if (!state.builder) { error = "function plan has no admitted builder"; return {}; }
        state.building = true;
        const auto builder = state.builder;
        lock.unlock();
        if (!allocation_memory) allocation_memory = runtime_allocation_memory();
        const auto materialization_started = std::chrono::steady_clock::now();
        bool built = false;
        try { built = (*builder)(function, error, std::move(allocation_memory)); }
        catch (ComponentCandidateMemory::LimitExceeded& failure) {
            failure.set_function_index(function);
            lock.lock();
            state.building = false;
            state.ready.notify_all();
            throw;
        }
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
        {
            std::lock_guard publication_guard(generation_publication_mutex_);
            if (built) {
                std::atomic_store_explicit(&state.published_plan,
                    std::shared_ptr<const FunctionPlan>(functions_[function].executable),
                    std::memory_order_release);
                state.published_identity.store(functions_[function].executable.get(), std::memory_order_release);
                note_candidate_retry_mutation();
            } else {
                std::atomic_store_explicit(&state.published_plan,
                    std::shared_ptr<const FunctionPlan>{}, std::memory_order_release);
            }
            state.published.store(built, std::memory_order_release);
        }
        state.ready.notify_all();
        if (!built) {
            const auto& message = error.empty() ? std::string_view{"function plan materialization failed"}
                                                : std::string_view{error};
            state.error.assign(message.data(), message.size());
        }
        if (!built && error.empty()) error.assign(state.error.data(), state.error.size());
        if (!built) {
            std::lock_guard error_guard(materialization_error_mutex_);
            last_materialization_error_.assign(error.data(), error.size());
        }
        const auto materialization_elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - materialization_started).count();
        vj::runtime::startup_trace_process_event("cpp.function-plan.materialize", materialization_elapsed);
        return built ? functions_[function].executable : nullptr;
    }
    [[nodiscard]] bool ensure_function_plan(std::uint32_t function, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> allocation_memory = {}) const {
        return bool(function_plan(function, error, std::move(allocation_memory)));
    }
    template<class Cancelled>
    [[nodiscard]] bool ensure_all_function_plans(std::string& error,Cancelled&& cancelled) const {
        for (std::uint32_t function = 0; function < function_plan_states_.size(); ++function) {
            if(cancelled()){error="function plan preparation cancelled";return false;}
            if (!ensure_function_plan(function, error)) return false;
        }
        if(cancelled()){error="function plan preparation cancelled";return false;}
        error.clear();
        return true;
    }
    [[nodiscard]] bool ensure_all_function_plans(std::string& error) const {
        return ensure_all_function_plans(error,[]{return false;});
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
    [[nodiscard]] bool prepare_deferred_source_aot_plans(std::string& error) const {
        for (std::uint32_t function = 0; function < functions_.size(); ++function) {
            if (executable_body(function)) continue;
            if (auto* pool = deferred_body_compiler_pool()) {
                bool admitted = false;
                (void)pool->submit([&]() -> CheckedExecutableBodyJobRegistry::Result {
                    admitted = ensure_all_function_plans(error);
                    return {};
                });
                return admitted;
            }
            return true;
        }
        return true;
    }
    // Compare only against a plan pinned by the caller. This identity
    // is never dereferenced or used to acquire ownership.
    [[nodiscard]] bool matches_published_function_plan(
        std::uint32_t function, const FunctionPlan& pinned) const noexcept {
        return function < function_plan_states_.size() &&
            function_plan_states_[function]->published_identity.load(std::memory_order_acquire) == &pinned;
    }
    [[nodiscard]] bool is_current_function_plan(
        std::uint32_t function, const FunctionPlan* plan) const noexcept {
        if (!plan || function >= function_plan_states_.size()) return false;
        const auto current = current_function_plan(function);
        return current.get() == plan;
    }
    [[nodiscard]] bool is_current_function_plan(
        std::uint32_t function, const FunctionPlan& pinned) const noexcept {
        // During publication the owning slot can become visible before its
        // identity marker. Fall back to the owning slot on an identity miss.
        return matches_published_function_plan(function, pinned) ||
            is_current_function_plan(function, &pinned);
    }
    [[nodiscard]] std::shared_ptr<const FunctionPlan> current_function_plan(
        std::uint32_t function) const noexcept {
        if(function>=function_plan_states_.size())return {};
        return std::atomic_load_explicit(&function_plan_states_[function]->published_plan,
            std::memory_order_acquire);
    }
    // Body publication and plan publication are separate demand boundaries.
    // A caller may observe a newer immutable body after a provisional frame
    // plan was cached; invalidate only when the authenticated slot cardinality
    // proves that plan cannot describe the body anymore.
    bool invalidate_function_plan_if_body_shape_mismatch(
        std::uint32_t function, std::size_t value_count) const {
        if (function >= function_plan_states_.size()) return false;
        auto& state = *function_plan_states_[function];
        std::unique_lock guard(state.mutex);
        // The builder owns the executable slot while it runs outside the
        // mutex. Do not read or clear that slot until it has published (or
        // failed) and released the construction ownership.
        state.ready.wait(guard, [&] { return !state.building; });
        const auto& plan = functions_[function].executable;
        if (!plan || (plan->frame && plan->frame->ranges().values.size() == value_count)) return false;
        std::lock_guard publication_guard(generation_publication_mutex_);
        state.published_identity.store(nullptr, std::memory_order_release);
        functions_[function].executable.reset();
        std::atomic_store_explicit(&state.published_plan,
            std::shared_ptr<const FunctionPlan>{}, std::memory_order_release);
        state.published.store(false, std::memory_order_release);
        note_candidate_plan_invalidation();
        note_candidate_retry_mutation();
        state.error.clear();
        return true;
    }
    // Runtime boundary for the caller's immutable call-site catalog. Kept as
    // an explicit gate so ordinary source/artifact paths can move catalog
    // materialization out of build() without changing scheduler ownership.
    [[nodiscard]] bool ensure_call_site(std::uint32_t caller, std::uint32_t instruction,
        std::string& error, std::shared_ptr<ComponentCandidateMemory> allocation_memory = {}) const {
        error.clear();
        {
            std::lock_guard index_guard(call_site_index_mutex_);
            if (caller >= call_site_states_.size() ||
                caller >= call_site_instruction_kinds_.size() ||
                instruction >= call_site_instruction_kinds_[caller].size() ||
                call_site_instruction_kinds_[caller][instruction] == 0) {
                error = "call-site instruction is outside the admitted component";
                return false;
            }
            if (!call_site_states_[caller]) {
                error = "call-site component has no admitted state";
                return false;
            }
        }
        const auto& state = *call_site_states_[caller];
        if (instruction >= state.statuses.size()) {
            error = "call-site state is shorter than its admitted instruction catalog";
            return false;
        }
        if (instruction < 64 &&
            (state.published_mask.load(std::memory_order_acquire) &
             (std::uint64_t{1} << instruction))) return true;
        if (defer_optional_lazy_body(caller)) {
            error = optional_body_deferred;
            return false;
        }
        std::unique_lock lock(state.mutex);
        state.ready.wait(lock, [&] { return !state.building; });
        if (state.statuses[instruction] == CallSiteState::Status::Published) return true;
        if (state.statuses[instruction] == CallSiteState::Status::OutOfMemory) {
            error = "call-site catalog materialization ran out of memory";
            return false;
        }
        if (state.statuses[instruction] == CallSiteState::Status::Rejected) {
            const auto saved = std::find_if(state.errors.begin(), state.errors.end(),
                [instruction](const auto& record) { return record.first == instruction; });
            error.assign(saved->second.data(), saved->second.size());
            return false;
        }
        if (!state.builder) { error = "call-site catalog has no admitted builder"; return false; }
        state.building = true;
        const auto builder = state.builder;
        lock.unlock();
        if (!allocation_memory) allocation_memory = runtime_allocation_memory();
        bool built = false;
        try { built = (*builder)(caller, instruction, error, std::move(allocation_memory)); }
        // Call-site publication is part of the running producer's allocation
        // boundary; let bad_alloc reach that owner for typed settlement.
        catch (const ComponentCandidateMemory::LimitExceeded&) {
            lock.lock();
            state.statuses[instruction] = CompilerPool::on_compiler_worker() &&
                std::atomic_load_explicit(&runtime_memory_, std::memory_order_acquire)
                ? CallSiteState::Status::Unbuilt : CallSiteState::Status::OutOfMemory;
            state.building = false;
            state.ready.notify_all();
            throw;
        }
        catch (const std::bad_alloc&) {
            lock.lock();
            state.statuses[instruction] = CallSiteState::Status::OutOfMemory;
            state.building = false;
            state.ready.notify_all();
            throw;
        }
        catch (...) { error.clear(); }
        lock.lock();
        state.building = false;
        if (built) {
            state.statuses[instruction] = CallSiteState::Status::Published;
            if (instruction < 64)
                state.published_mask.fetch_or(std::uint64_t{1} << instruction,
                    std::memory_order_release);
        }
        state.ready.notify_all();
        if (!built) {
            const auto& message = error.empty() ? std::string_view{"call-site catalog materialization failed"}
                                                : std::string_view{error};
            state.errors.emplace_back(instruction, ComponentCandidateString(
                message.data(), message.size(), ComponentCandidateAllocator<char>{state.errors.get_allocator()}));
            state.statuses[instruction] = CallSiteState::Status::Rejected;
            if (error.empty()) error.assign(message.data(), message.size());
            std::lock_guard error_guard(materialization_error_mutex_);
            last_materialization_error_.assign(error.data(), error.size());
        }
        return built;
    }
private:
    [[nodiscard]] std::optional<NativeCallPlan::StringPrefixLeaf> prove_string_prefix_leaf(
        const NativeCallPlan& plan, const VjCppScalarCfgInstruction& call) const {
        const auto& body = *plan.target_body;
        if (!plan.borrowed_parameter_candidate || body.parameters.size() != 2 ||
            call.call_argument_count != 2 || call.result_type != VJ_CPP_SCALAR_BOOL ||
            body.descriptor.result_type != VJ_CPP_SCALAR_BOOL ||
            body.blocks.size() != 1 || body.instructions.empty() || body.instructions.size() > 3)
            return {};

        const auto& block = body.blocks.front();
        const auto& host = body.instructions.back();
        const auto host_index = static_cast<std::uint32_t>(body.instructions.size() - 1);
        const auto& target = *plan.target_plan;
        const auto& operation = target.operations[host_index];
        constexpr auto identity = VJCompilerHostIdentity::StringHostStartsWith;
        constexpr auto ordinal = static_cast<std::uint32_t>(identity);
        if (block.first_instruction != 0 || block.instruction_count != body.instructions.size() ||
            block.terminator.kind != VJ_CPP_TERMINATOR_RETURN || block.terminator.value != host.result ||
            host.opcode != VJ_CPP_OPCODE_CALL_HOST || host.host_module_index != vj_string_host_module ||
            host.host_function_ordinal != ordinal || host.result_type != VJ_CPP_SCALAR_BOOL ||
            operation.kind() != ComponentOperationPlan::Kind::String || !operation.nonallocating() ||
            operation.function() != plan.target || operation.instruction() != host_index ||
            operation.frame() != target.frame.get() || operation.result() != host.result ||
            operation.module() != vj_string_host_module || operation.string_identity() != identity ||
            operation.operands().size() != 2)
            return {};

        const auto signature = source_->host_signature({vj_string_host_module, ordinal});
        const auto& graph = shapes_->graph();
        const auto& nodes = graph.nodes();
        if (!signature || *signature >= nodes.size()) return {};
        const auto& type = nodes[*signature];
        if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 3) return {};
        const auto slot_matches = [&](const ComponentFrameLayout& frame, std::uint32_t slot,
            std::uint32_t shape, IRTypeKind kind) {
            if (slot >= frame.ranges().values.size() || frame.binding_index(slot) != UINT32_MAX)
                return false;
            const auto actual = frame.ranges().values[slot].shape;
            return actual < nodes.size() && nodes[actual].kind == kind && shapes_->layouts()[actual].words == 1 &&
                graph.identity(actual) == graph.identity(shape);
        };
        if (graph.identity(operation.result_shape()) != graph.identity(type.children[0]) ||
            !slot_matches(*target.frame, host.result, type.children[0], IR_TYPE_I1) ||
            !slot_matches(*plan.caller_plan->frame, call.result, type.children[0], IR_TYPE_I1))
            return {};

        const auto formal_for = [&](std::uint32_t destination) {
            return std::find_if(body.parameters.begin(), body.parameters.end(), [&](const auto& formal) {
                return target.local_base + formal.local_slot == destination || formal.value == destination;
            });
        };
        for (std::uint32_t i = 0; i < host_index; ++i) {
            const auto& load = body.instructions[i];
            if (load.opcode != VJ_CPP_OPCODE_LOAD_LOCAL || load.result_type != VJ_CPP_SCALAR_STRING ||
                formal_for(target.local_base + load.local_slot) == body.parameters.end())
                return {};
        }
        NativeCallPlan::StringPrefixLeaf leaf{host_index, {}};
        std::array<std::uint32_t, 2> formals{};
        for (std::size_t i = 0; i < leaf.sources.size(); ++i) {
            const auto value = operation.operands()[i].value;
            auto forwarded = value;
            for (std::uint32_t j = 0; j < host_index; ++j) {
                const auto& load = body.instructions[j];
                if (load.result == value) forwarded = target.local_base + load.local_slot;
            }
            const auto formal = formal_for(forwarded);
            const auto shape = type.children[i + 1];
            if (formal == body.parameters.end() ||
                !slot_matches(*target.frame, value, shape, IR_TYPE_STRING) ||
                !slot_matches(*target.frame, forwarded, shape, IR_TYPE_STRING))
                return {};
            const auto move = std::find_if(plan.parameter_moves.begin(), plan.parameter_moves.end(),
                [&](const auto& candidate) { return candidate.destination == forwarded; });
            if (move == plan.parameter_moves.end() ||
                !slot_matches(*plan.caller_plan->frame, move->source_value, shape, IR_TYPE_STRING)) return {};
            leaf.sources[i] = move->source_value;
            formals[i] = static_cast<std::uint32_t>(formal - body.parameters.begin());
        }
        if (formals[0] == formals[1]) return {};
        return leaf;
    }

public:
    // Promotion metadata is built once per reached site in this exact checked
    // generation. It grants no runtime execution authority or GC permission.
    [[nodiscard]] std::shared_ptr<const NativeCallPlan> native_call_plan(
        std::uint32_t caller, std::uint32_t instruction, std::string& error,
        std::shared_ptr<const FunctionPlan> authenticated_caller_plan = {},
        std::optional<std::uint32_t> authenticated_site_index = {}) const {
        std::shared_ptr<const FunctionPlan> caller_plan;
        std::uint32_t site_index = UINT32_MAX;
        const auto body = caller < functions_.size() ? executable_body(caller) : nullptr;
        const auto current_caller_plan = authenticated_caller_plan && caller < function_plan_states_.size()
            ? std::atomic_load_explicit(&function_plan_states_[caller]->published_plan,
                                        std::memory_order_acquire)
            : std::shared_ptr<const FunctionPlan>{};
        const bool authenticated = authenticated_caller_plan &&
            caller < functions_.size() &&
            current_caller_plan.get() == authenticated_caller_plan.get() &&
            authenticated_caller_plan->body_owner && body &&
            authenticated_caller_plan->body_owner.get() == body.get();
        if (authenticated) {
            caller_plan = std::move(authenticated_caller_plan);
            if (authenticated_site_index) site_index = *authenticated_site_index;
            else if (instruction < caller_plan->site_indices.size())
                site_index = caller_plan->site_indices[instruction];
        } else {
            if (!ensure_call_site(caller,instruction,error)) return {};
            caller_plan=function_plan(caller,error);
            if (!caller_plan) return {};
            if (instruction < caller_plan->site_indices.size())
                site_index = caller_plan->site_indices[instruction];
        }
        if (!caller_plan || !caller_plan->body_owner ||
            instruction >= caller_plan->body_owner->instructions.size() ||
            caller_plan->body_owner->instructions[instruction].opcode != VJ_CPP_OPCODE_CALL_DIRECT) {
            error="native call plan requires an admitted direct-call instruction";return {};
        }
        const auto* site_pointer = site_index == UINT32_MAX
            ? nullptr : direct_sites_.get_if_present(site_index);
        if (!site_pointer) {
            error="native call plan requires an admitted direct site";return {};
        }
        if (instruction >= caller_plan->site_indices.size() ||
            caller_plan->site_indices[instruction] != site_index) {
            error="native call plan site differs from its authenticated caller plan";return {};
        }
        const auto& site=*site_pointer;
        if (!site.site || !site.native_state || site.resolved_target==UINT32_MAX) {
            error="native call plan lacks its semantic publication";return {};
        }
        auto& state=*site.native_state;
        const auto is_current = [&](const std::shared_ptr<const NativeCallPlan>& published) {
            if (!published || published->caller_plan.get()!=caller_plan.get() ||
                published->caller!=caller || published->instruction!=instruction ||
                published->target!=site.resolved_target) return false;
            if (!published->target_plan) return site.dispatch_class!=DirectDispatchClass::Synchronous;
            if (published->target>=function_plan_states_.size()) return false;
            const auto target_plan = std::atomic_load_explicit(
                &function_plan_states_[published->target]->published_plan, std::memory_order_acquire);
            const auto target_body = executable_body(published->target);
            return target_plan.get()==published->target_plan.get() && body && target_body &&
                published->caller_body.get()==body.get() && published->target_body.get()==target_body.get();
        };
        if (auto published=std::atomic_load_explicit(&state.published,std::memory_order_acquire);
            is_current(published)) return published;
        std::lock_guard guard(state.mutex);
        if (auto published=std::atomic_load_explicit(&state.published,std::memory_order_acquire);
            is_current(published)) return published;
        const auto allocation_memory=runtime_allocation_memory();
        auto plan=component_candidate_make_shared<NativeCallPlan>(allocation_memory, allocation_memory);
        plan->caller=caller;plan->instruction=instruction;plan->target=site.resolved_target;plan->site=site.site;
        plan->caller_plan=caller_plan;
        if (site.dispatch_class==DirectDispatchClass::Synchronous) {
            plan->target_plan=function_plan(plan->target,error);
            if (!plan->target_plan) return {};
            const auto body_owner=executable_body(plan->target);
            const auto caller_body=executable_body(caller);
            if (!body_owner || !caller_body || instruction>=caller_body->instructions.size()) {
                error="native call plan has no published checked body";return {};
            }
            if (caller_plan->body_owner.get()!=caller_body.get() ||
                plan->target_plan->body_owner.get()!=body_owner.get()) {
                error="native call plan crossed its checked body generation";return {};
            }
            plan->caller_body=caller_body;
            plan->target_body=body_owner;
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
                const auto flatten_reference_shape = [&](auto&& self, std::uint32_t source_shape,
                    std::uint32_t destination_shape, std::uint32_t source_base,
                    std::uint32_t destination_base,
                    auto& leaves) -> bool {
                    if (source_shape >= shapes_->layouts().size() ||
                        destination_shape >= shapes_->layouts().size()) return false;
                    const auto& source_layout = shapes_->layouts()[source_shape];
                    const auto& destination_layout = shapes_->layouts()[destination_shape];
                    const auto& source_node = shapes_->graph().nodes()[source_shape];
                    const auto& destination_node = shapes_->graph().nodes()[destination_shape];
                    if (source_layout.kind == ValueLayoutKind::Reference &&
                        destination_layout.kind == ValueLayoutKind::Reference) {
                        leaves.push_back({source_base, destination_base, source_shape,
                            destination_shape, source_node.kind, true});
                        return true;
                    }
                    if (source_layout.kind == ValueLayoutKind::Scalar &&
                        destination_layout.kind == ValueLayoutKind::Scalar) {
                        // Preserve the existing bool-payload validation done
                        // by walk_component_value for flat scalar leaves.
                        if (source_node.kind == IR_TYPE_I1 || destination_node.kind == IR_TYPE_I1)
                            leaves.push_back({source_base, destination_base, source_shape,
                                destination_shape, source_node.kind, false});
                        return true;
                    }
                    if (source_layout.kind != ValueLayoutKind::Record ||
                        destination_layout.kind != ValueLayoutKind::Record ||
                        source_node.children.size() != destination_node.children.size()) return false;
                    for (std::size_t index = 0; index < source_node.children.size(); ++index) {
                        if (!self(self, source_node.children[index], destination_node.children[index],
                            source_base + source_layout.child_offsets[index],
                            destination_base + destination_layout.child_offsets[index], leaves)) return false;
                    }
                    return true;
                };
                for (const auto parameter:target.target->parameters()) {
                    if (parameter.argument>=call.call_argument_count ||
                        call.first_call_argument+parameter.argument>=caller_body->call_arguments.size()) {
                        error="native parameter transfer is outside its admitted arguments";return {};
                    }
                    const auto source=caller_body->call_arguments[call.first_call_argument+parameter.argument].value;
                    const auto& from=caller_plan->frame->ranges().values[source];
                    const auto& to=target.frame->ranges().values[parameter.destination];
                    plan->parameter_moves.emplace_back(source,parameter.destination,
                        caller_plan->frame->binding_index(source),target.frame->binding_index(parameter.destination),
                        from.shape,to.shape,
                        from.offset,to.offset,shapes_->layouts()[to.shape].words);
                    auto& move = plan->parameter_moves.back();
                    move.first_reference_leaf = plan->reference_leaves.size();
                    move.reference_leaf_map_complete = flatten_reference_shape(flatten_reference_shape,
                        from.shape, to.shape, from.offset, to.offset, plan->reference_leaves);
                    if (!move.reference_leaf_map_complete)
                        plan->reference_leaves.resize(move.first_reference_leaf);
                    move.reference_leaf_count = plan->reference_leaves.size() - move.first_reference_leaf;
                }
                // The complete call and its individual moves share the same
                // leaf storage. A move with a runtime discriminator uses the
                // checked graph traversal for that value.
                plan->reference_leaf_map_complete = !plan->parameter_moves.empty() &&
                    std::all_of(plan->parameter_moves.begin(), plan->parameter_moves.end(),
                        [](const auto& move) { return move.reference_leaf_map_complete; }) &&
                    std::any_of(plan->reference_leaves.begin(), plan->reference_leaves.end(),
                        [](const auto& leaf) { return leaf.reference; });
                if (plan->parameter_moves.size() == target.target->parameters().size()) {
                    bool candidate = !plan->parameter_moves.empty();
                    bool direct_scalar = true;
                    for (std::size_t move_index = 0; move_index < plan->parameter_moves.size(); ++move_index) {
                        const auto& move = plan->parameter_moves[move_index];
                        if (move.source_binding != UINT32_MAX || move.destination_binding != UINT32_MAX ||
                            move.source_value >= caller_plan->frame->ranges().values.size() ||
                            move.destination >= target.frame->ranges().values.size()) {
                            candidate = false;
                            direct_scalar = false;
                            break;
                        }
                        const auto source_shape = caller_plan->frame->ranges().values[move.source_value].shape;
                        const auto destination_shape = target.frame->ranges().values[move.destination].shape;
                        if (source_shape >= shapes_->layouts().size() ||
                            destination_shape >= shapes_->layouts().size() ||
                            !shapes_->layouts()[destination_shape].contains_references ||
                            shapes_->layouts()[source_shape].words != shapes_->layouts()[destination_shape].words ||
                            move.source_offset != caller_plan->frame->ranges().values[move.source_value].offset ||
                            move.destination_offset != target.frame->ranges().values[move.destination].offset ||
                            !(shapes_->graph().structurally_equivalent(destination_shape, source_shape) ||
                              shapes_->graph().relocatable_equivalent(destination_shape, source_shape))) {
                            candidate = false;
                        }
                        if (move.words != 1 ||
                            source_shape >= shapes_->layouts().size() ||
                            destination_shape >= shapes_->layouts().size() ||
                            shapes_->layouts()[source_shape].words != 1 ||
                            shapes_->layouts()[destination_shape].words != 1 ||
                            shapes_->layouts()[source_shape].contains_references ||
                            shapes_->layouts()[destination_shape].contains_references ||
                            move.source_offset != caller_plan->frame->ranges().values[move.source_value].offset ||
                            move.destination_offset != target.frame->ranges().values[move.destination].offset ||
                            !(shapes_->graph().structurally_equivalent(source_shape, destination_shape) ||
                              shapes_->graph().relocatable_equivalent(source_shape, destination_shape))) {
                            direct_scalar = false;
                        }
                        const auto parameter = target.target->parameters()[move_index];
                        if (parameter.argument >= call.call_argument_count ||
                            call.first_call_argument + parameter.argument >= caller_body->call_arguments.size() ||
                            move.source_value != caller_body->call_arguments[
                                call.first_call_argument + parameter.argument].value ||
                            move.destination != parameter.destination) {
                            direct_scalar = false;
                        }
                    }
                    plan->direct_scalar_transfer_candidate = direct_scalar;
                    plan->reference_transfer_candidate = candidate;
                }
                const auto parameter_written = [&](std::size_t index) {
                    static_assert(std::atomic_ref<std::uint8_t>::required_alignment == alignof(std::uint8_t));
                    auto cached = std::atomic_ref(target.parameter_write_proofs[index]);
                    constexpr std::uint8_t read_only = 1;
                    constexpr std::uint8_t written = 2;
                    auto proof = cached.load(std::memory_order_relaxed);
                    if (proof == 0) {
                        const auto destination = plan->parameter_moves[index].destination;
                        proof = std::any_of(body.instructions.begin(), body.instructions.end(),
                            [&](const auto& instruction) {
                                return instruction.result == destination ||
                                    (instruction.opcode == VJ_CPP_OPCODE_STORE_LOCAL &&
                                     target.local_base + instruction.local_slot == destination);
                            }) ? written : read_only;
                        cached.store(proof, std::memory_order_relaxed);
                    }
                    return proof == written;
                };
                if (!body.descriptor.asynchronous && !plan->parameter_moves.empty() &&
                    plan->parameter_moves.size() == target.target->parameters().size()) {
                    bool borrowable = true;
                    for (std::size_t index = 0; index < plan->parameter_moves.size(); ++index) {
                        const auto& move = plan->parameter_moves[index];
                        if (move.source_binding != UINT32_MAX ||
                            move.destination_binding != UINT32_MAX ||
                            move.source_value >= caller_plan->frame->ranges().values.size() ||
                            move.destination >= target.frame->ranges().values.size()) {
                            borrowable = false;
                            break;
                        }
                        const auto source_shape = caller_plan->frame->ranges().values[move.source_value].shape;
                        const auto destination_shape = target.frame->ranges().values[move.destination].shape;
                        if (source_shape >= shapes_->layouts().size() ||
                            destination_shape >= shapes_->layouts().size() ||
                            shapes_->layouts()[source_shape].words != move.words ||
                            shapes_->layouts()[destination_shape].words != move.words ||
                            !(shapes_->graph().structurally_equivalent(source_shape, destination_shape) ||
                              shapes_->graph().relocatable_equivalent(source_shape, destination_shape))) {
                            borrowable = false;
                            break;
                        }
                    }
                    plan->borrowed_parameter_candidate = borrowable;
                }
                plan->string_prefix_leaf = prove_string_prefix_leaf(*plan, call);
                const auto* block=body.blocks.size()==1?&body.blocks.front():nullptr;
                if (block && !body.instructions.empty() && body.instructions.size()<=32 &&
                    body.descriptor.result_type!=VJ_CPP_SCALAR_VOID &&
                    body.descriptor.result_type!=VJ_CPP_SCALAR_STRING &&
                    body.descriptor.result_type!=VJ_CPP_SCALAR_HANDLE &&
                    block->terminator.kind==VJ_CPP_TERMINATOR_RETURN &&
                    block->terminator.value!=UINT32_MAX && block->first_instruction==0 &&
                    block->instruction_count==body.instructions.size()) {
                    plan->scalar_parameter_sources.assign(body.parameters.size(),UINT32_MAX);
                    bool scalar_leaf = true;
                    for (std::size_t index=0;index<body.parameters.size();++index) {
                        const auto destination=target.local_base+body.parameters[index].local_slot;
                        const auto move=std::find_if(plan->parameter_moves.begin(),plan->parameter_moves.end(),
                            [&](const auto& item){return item.destination==destination;});
                        if (move==plan->parameter_moves.end()) {plan->scalar_parameter_sources.clear(); scalar_leaf=false; break;}
                        plan->scalar_parameter_sources[index]=move->source_value;
                    }
                    const auto scalar_leaf_opcode = [](std::uint32_t opcode) {
                        switch (opcode) {
                        case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                        case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_LOAD_LOCAL:
                        case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NOT_BOOL:
                        case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_INT_TO_FLOAT:
                        case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
                        case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
                        case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
                        case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                        case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                        case VJ_CPP_OPCODE_LESS_THAN_FLOAT: case VJ_CPP_OPCODE_EQUAL_FLOAT:
                            return true;
                        default: return false;
                        }
                    };
                    const bool scalar_leaf_opcodes=std::all_of(body.instructions.begin(),
                        body.instructions.end(),[&](const auto& instruction) {
                            return scalar_leaf_opcode(instruction.opcode);
                        });
                    plan->scalar_leaf_candidate = scalar_leaf && body.instructions.size()<=8 &&
                        body.descriptor.result_type!=VJ_CPP_SCALAR_VOID &&
                        body.descriptor.result_type!=VJ_CPP_SCALAR_STRING &&
                        body.descriptor.result_type!=VJ_CPP_SCALAR_HANDLE &&
                        scalar_leaf_opcodes && body.instructions.back().result==block->terminator.value;
                    if (plan->scalar_leaf_candidate && !body.parameters.empty() &&
                        target.frame->ranges().values.size() <= 16) {
                        bool borrowable = true;
                        for (std::size_t index = 0; index < plan->parameter_moves.size(); ++index) {
                            const auto& move = plan->parameter_moves[index];
                            if (move.source_binding != UINT32_MAX ||
                                move.destination_binding != UINT32_MAX ||
                                move.source_value >= caller_plan->frame->ranges().values.size() ||
                                move.destination >= target.frame->ranges().values.size() ||
                                parameter_written(index)) {
                                borrowable = false;
                                break;
                            }
                            const auto source_shape = caller_plan->frame->ranges().values[move.source_value].shape;
                            const auto destination_shape = target.frame->ranges().values[move.destination].shape;
                            if (source_shape >= shapes_->layouts().size() ||
                                destination_shape >= shapes_->layouts().size()) {
                                borrowable = false;
                                break;
                            }
                            const auto& source_layout = shapes_->layouts()[source_shape];
                            const auto& destination_layout = shapes_->layouts()[destination_shape];
                            if (source_layout.kind != ValueLayoutKind::Scalar ||
                                destination_layout.kind != ValueLayoutKind::Scalar ||
                                source_layout.words != 1 || destination_layout.words != 1 ||
                                source_layout.contains_references || destination_layout.contains_references ||
                                !(shapes_->graph().structurally_equivalent(source_shape, destination_shape) ||
                                  shapes_->graph().relocatable_equivalent(source_shape, destination_shape))) {
                                borrowable = false;
                                break;
                            }
                        }
                        plan->scalar_leaf_borrow_candidate = borrowable;
                    }
                }
            }
        }
        std::shared_ptr<const NativeCallPlan> published=std::move(plan);
        std::atomic_store_explicit(&state.published,published,std::memory_order_release);
        return published;
    }
    template<class Cancelled>
    [[nodiscard]] bool ensure_call_sites(std::uint32_t caller, std::string& error,Cancelled&& cancelled) const {
        error.clear();
        if(cancelled()){error="call-site preparation cancelled";return false;}
        CandidateVector<std::uint32_t> admitted{
            ComponentCandidateAllocator<std::uint32_t>{runtime_allocation_memory()}};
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
            if(cancelled()){error="call-site preparation cancelled";return false;}
            if (!ensure_call_site(caller, instruction, error)) return false;
        }
        return true;
    }
    [[nodiscard]] bool ensure_call_sites(std::uint32_t caller,std::string& error) const {
        return ensure_call_sites(caller,error,[]{return false;});
    }
    template<class Cancelled>
    [[nodiscard]] bool ensure_all_call_sites(std::string& error,Cancelled&& cancelled) const {
        for (std::uint32_t caller = 0; caller < call_site_states_.size(); ++caller) {
            if(cancelled()){error="call-site preparation cancelled";return false;}
            if (!ensure_call_sites(caller, error, cancelled)) {
                error = "call-site materialization failed for caller=" +
                    std::to_string(caller) + ": " + error;
                return false;
            }
        }
        if(cancelled()){error="call-site preparation cancelled";return false;}
        error.clear();
        return true;
    }
    [[nodiscard]] bool ensure_all_call_sites(std::string& error) const {
        return ensure_all_call_sites(error,[]{return false;});
    }
    [[nodiscard]] const std::optional<CheckedFunctionId>& function_owner(
        std::uint32_t function) const noexcept {
        static const std::optional<CheckedFunctionId> none;
        return function < functions_.size() ? functions_[function].owner : none;
    }
    [[nodiscard]] const auto& linked_program() const noexcept { return linked_program_; }
    [[nodiscard]] std::string last_materialization_error() const {
        std::lock_guard error_guard(materialization_error_mutex_);
        return {last_materialization_error_.data(), last_materialization_error_.size()};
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
            const auto memory = runtime_allocation_memory();
            const auto captures = source_->capture_table_snapshot(memory);
            auto built = ComponentRootLiveness::build(*body, *captures, detail, memory);
            if (built) {
                built->body_owner=body;
                // All throwing construction precedes publication. OOM leaves
                // the empty state retryable under this same mutex.
                auto published=component_candidate_make_shared<const ComponentRootLiveness>(
                    memory, std::move(*built));
                state->value = std::move(published);
                state->build_millis = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - started).count();
            } else {
                state->error.assign(detail.data(), detail.size());
            }
            state->attempted = true;
        }
        if (state->value && state->value->body_owner.get()!=body.get()){
            error="component root map differs from its complete body generation";return nullptr;
        }
        if (!state->value) {
            if (state->error.empty()) error = "component root map materialization failed";
            else error.assign(state->error.data(), state->error.size());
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
    [[nodiscard]] const auto& candidate_memory_owner() const noexcept { return candidate_memory_; }
    static constexpr std::string_view optional_body_deferred = "optional compilation awaits runtime body publication";
    [[nodiscard]] bool defer_optional_lazy_body(std::uint32_t function) const noexcept {
        if (!CompilerPool::on_compiler_worker() ||
            !std::atomic_load_explicit(&runtime_memory_, std::memory_order_acquire) ||
            function >= functions_.size() || !functions_[function].certificate) return false;
        return !std::atomic_load_explicit(&functions_[function].certificate->body, std::memory_order_acquire);
    }
    [[nodiscard]] std::shared_ptr<ComponentCandidateMemory> runtime_allocation_memory() const noexcept {
        if (CompilerPool::on_compiler_worker()) return candidate_memory_;
        auto memory = std::atomic_load_explicit(&runtime_memory_, std::memory_order_acquire);
        return memory ? memory : candidate_memory_;
    }
    void activate_runtime_allocations() const {
        if (!candidate_memory_) return;
        std::lock_guard guard(runtime_activation_mutex_);
        if (std::atomic_load_explicit(&runtime_memory_, std::memory_order_acquire)) return;
        auto memory=source_->runtime_budget_owner(
            std::make_shared<ComponentCandidateMemory>(std::numeric_limits<std::size_t>::max()));
        if (!memory) throw std::bad_alloc{};
        direct_sites_.set_future_allocation_owner(memory);
        closure_sites_.set_future_allocation_owner(memory);
        indirect_sites_.set_future_allocation_owner(memory);
        {
            std::lock_guard guard(deferred_body_mutex_);
            CandidateSet<std::uint32_t, std::hash<std::uint32_t>> building(
                0, std::hash<std::uint32_t>{}, std::equal_to<std::uint32_t>{},
                ComponentCandidateAllocator<std::uint32_t>{memory});
            CandidateMap<std::uint32_t, CheckedExecutableBodyJobRegistry::Result,
                std::hash<std::uint32_t>> bodies(
                0, std::hash<std::uint32_t>{}, std::equal_to<std::uint32_t>{},
                ComponentCandidateAllocator<std::pair<const std::uint32_t,
                    CheckedExecutableBodyJobRegistry::Result>>{memory});
            building.insert(deferred_body_building_.begin(), deferred_body_building_.end());
            bodies.insert(deferred_bodies_.begin(), deferred_bodies_.end());
            deferred_body_building_.swap(building);
            deferred_bodies_.swap(bodies);
        }
        std::atomic_store_explicit(&runtime_memory_, std::move(memory), std::memory_order_release);
    }
    [[nodiscard]] static std::shared_ptr<ComponentCandidateMemory> make_promotion_memory_owner() {
        constexpr std::size_t promotion_limit = 64U * 1024U * 1024U;
        constexpr std::size_t owner_bytes = sizeof(ComponentCandidateMemory);
        auto memory = std::make_shared<ComponentCandidateMemory>(promotion_limit - owner_bytes);
        struct AccountedOwner {
            std::shared_ptr<ComponentCandidateMemory> memory;
            ComponentCandidateMemory::ExternalReservation reservation;
        };
        auto owner = std::make_shared<AccountedOwner>(
            AccountedOwner{memory, memory->reserve_external(owner_bytes)});
        return {std::move(owner), memory.get()};
    }
    [[nodiscard]] std::shared_ptr<ComponentCandidateMemory> promotion_memory_owner() const {
        std::lock_guard guard(promotion_memory_mutex_);
        if (!promotion_memory_) promotion_memory_ = make_promotion_memory_owner();
        return promotion_memory_;
    }
    [[nodiscard]] std::shared_ptr<ComponentCandidateMemory> candidate_generation_memory_owner() const {
        return ComponentCandidateMemory::create_child_owner(promotion_memory_owner());
    }
    [[nodiscard]] CompilerPool* compiler_pool() const {
        std::lock_guard lock(compiler_pool_mutex_);
        if (!compiler_pool_) compiler_pool_ = component_candidate_make_shared<CompilerPool>(
            candidate_memory_, candidate_memory_);
        if (!compiler_pool_->available()) {
#if defined(__APPLE__) || defined(__linux__)
            compiler_pool_.reset();
#endif
            return nullptr;
        }
        return compiler_pool_.get();
    }
    [[nodiscard]] CompilerPool* deferred_body_compiler_pool() const {
        if (CompilerPool::on_compiler_worker()) return nullptr;
        auto memory=std::atomic_load_explicit(&runtime_memory_,std::memory_order_acquire);
        if (!memory) return compiler_pool();
        std::lock_guard lock(compiler_pool_mutex_);
        if (!runtime_compiler_pool_)
            runtime_compiler_pool_=component_candidate_make_shared<CompilerPool>(memory,memory);
        if (!runtime_compiler_pool_->available()) {
            runtime_compiler_pool_.reset();
            throw std::bad_alloc{};
        }
        return runtime_compiler_pool_.get();
    }
    [[nodiscard]] bool materialize_deferred_body(std::uint32_t function,
        std::string& error) const {
        if (defer_optional_lazy_body(function)) { error = optional_body_deferred; return false; }
#ifdef VJ_CHECKED_ARTIFACT_RUNNER
        const std::lock_guard guard(deferred_body_mutex_);
        const auto found = deferred_bodies_.find(function);
        if (found != deferred_bodies_.end() && found->second.succeeded()) return true;
        error = "checked artifact does not contain the requested function body";
        return false;
#else
        const auto materialize_started = std::chrono::steady_clock::now();
        const auto allocation_memory = runtime_allocation_memory();
        // Keep the deferred-body trace attributable to a concrete admitted
        // function.  A phase-only aggregate cannot distinguish a genuine
        // entry dependency from a closure/call-site accidentally forcing an
        // unrelated body during startup.
        ComponentCandidateString function_phase{
            ComponentCandidateAllocator<char>{allocation_memory}};
        function_phase.append("cpp.deferred-body.function.");
        char function_digits[std::numeric_limits<std::uint32_t>::digits10 + 1];
        const auto [function_end, function_error] = std::to_chars(
            function_digits, function_digits + sizeof(function_digits), function);
        if (function_error != std::errc{}) std::terminate();
        function_phase.append(function_digits, function_end);
        vj::runtime::startup_trace_process_event(function_phase.c_str(), 0.0);
        if (source_ && function < source_->function_names().size()) {
            ComponentCandidateString symbol_phase{
                ComponentCandidateAllocator<char>{allocation_memory}};
            symbol_phase.append("cpp.deferred-body.symbol.");
            const auto& symbol = source_->function_names()[function];
            symbol_phase.append(symbol.data(), symbol.size());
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
            // The runtime's active lowering may be queued on this same pool.
            if(CompilerPool::on_candidate_worker_task() && deferred_body_building_.contains(function)){
                error=optional_body_deferred;return false;
            }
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
        const auto lower_body = [this, function, &error, linked_location, allocation_memory]()
            -> CheckedExecutableBodyJobRegistry::Result {
            CheckedExecutableBodyJobRegistry::Result result;
            if (source_->lowering_context()) {
                result = source_->lower_deferred_body_result(function, error, allocation_memory);
            } else {
                const auto& leaf = *linked_location->source->program;
                result = leaf.request_deferred_body_result(linked_location->local, [&] {
                    return leaf.lower_deferred_body_result(linked_location->local, error, allocation_memory);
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
                    if (auto* pool = deferred_body_compiler_pool(); pool)
                        return pool->submit(lower_body, allocation_memory);
                    return lower_body();
                });
        } else if (source_->lowering_context()) {
            lowered = source_->request_deferred_body_result(
                function,
                [&]() {
                    if (auto* pool = deferred_body_compiler_pool(); pool)
                        return pool->submit(lower_body, allocation_memory);
                    return lower_body();
                });
        } else if (auto* pool = deferred_body_compiler_pool(); pool) {
            lowered = pool->submit(lower_body, allocation_memory);
        } else {
            lowered = lower_body();
        }
        if (!lowered.succeeded()) {
            if (error.empty()) error = lowered.error.empty()
                ? "deferred body lowering failed" : lowered.error;
            return false;
        }
        // Retain the exact compiler result and its private resource owners
        // before any package-specific relocation mutates the resource view.
        // The source publication transaction is the sole writer of this
        // provenance; a failed transaction exposes none of it.
        const auto body_origin=std::shared_ptr<const CheckedSourceProgram::BodyOrigin>(
            new CheckedSourceProgram::BodyOrigin(lowered.body,lowered.resources));
        // Lowering consumes only the immutable per-instance snapshot. Keep
        // the publication lock out of compiler work; acquire it only while
        // relocating private pools and publishing the authenticated body.
        std::lock_guard publication_guard(deferred_publication_mutex_);
        std::optional<CheckedFunctionTables> relocated_deferred_body;
        if (linked_location) {
            // Registries retain the same placement-independent private job as
            // the compiler leaf. Placement belongs to this publication only.
            // Literals and captures remain local until the source appends
            // their private pools at the actual publication offsets.
            auto bases = linked_location->bases;
            bases.literal = 0;
            bases.capture = 0;
            relocated_deferred_body = CheckedProgramTablesLinker::relocate_function(
                *lowered.body, lowered.resources.literals ? lowered.resources.literals->strings().size() : 0,
                bases, error, lowered.resources.captures ? lowered.resources.captures->size() : 0);
            if (!relocated_deferred_body) return false;
        } else {
            relocated_deferred_body.emplace(*lowered.body);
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
            const auto source_capture_type_roots = lowered.resources.capture_type_roots();
            if (!source_capture_type_roots.empty()) {
                auto capture_types=component_candidate_make_shared<
                    CheckedExecutableBodyResources::CandidateCaptureTypeRoots>(allocation_memory,
                    ComponentCandidateAllocator<std::uint32_t>{allocation_memory});
                capture_types->reserve(source_capture_type_roots.size());
                for (const auto root : source_capture_type_roots) {
                    const auto relocated=relocate_root(root);
                    if (!relocated || !*relocated) {
                        error="linked deferred capture type identity cannot be relocated"; return false;
                    }
                    capture_types->push_back(*relocated);
                }
                lowered.resources.capture_types.reset();
                lowered.resources.candidate_capture_types=std::move(capture_types);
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
        auto references=component_candidate_make_shared<CheckedFunctionRelocationCatalog>(
            allocation_memory, ComponentCandidateAllocator<CheckedFunctionRelocation>{allocation_memory});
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
            !source_->publish_materialized_body_impl(function, std::move(*relocated_deferred_body), lowered.resources, error,
                false, std::move(references),body_origin)) {
            return false;
        }
        lowered.body = source_->published_materialized_body(function);
        if (!publish_deferred_body(function, std::move(lowered), error)) return false;
        vj::runtime::startup_trace_process_event(
            "cpp.deferred-body.complete",
            std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - materialize_started).count());
        return true;
#endif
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
        // Never alias the mutable source table into execution. A body that
        // has not crossed certificate/registry publication is not an admitted
        // execution generation yet; forcing the caller back through the
        // materialization boundary prevents frame plans from observing a
        // different body generation on the next read.
        return {};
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
        const std::shared_ptr<const CheckedFunctionRelocationCatalog>& references,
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
        // A published body is immutable execution input. Validate every live
        // SSA operand here, after relocation/optimization and before any
        // frame or operation plan can retain it. Runtime frame checks are a
        // last defense; they must never be the first owner to reject a body.
        for (std::size_t instruction = 0; instruction < result.body->instructions.size(); ++instruction) {
            const auto& op = result.body->instructions[instruction];
            const bool uses_left = op.opcode == VJ_CPP_OPCODE_STORE_LOCAL ||
                op.opcode == VJ_CPP_OPCODE_ADD_INT || op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT ||
                op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL ||
                op.opcode == VJ_CPP_OPCODE_ADD_FLOAT || op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT || op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT || op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_NEGATE_INT || op.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_NOT_BOOL || op.opcode == VJ_CPP_OPCODE_INT_TO_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_CALL_DIRECT || op.opcode == VJ_CPP_OPCODE_CALL_INDIRECT;
            const bool uses_right = op.opcode == VJ_CPP_OPCODE_ADD_INT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_INT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_INT ||
                op.opcode == VJ_CPP_OPCODE_LESS_THAN_INT || op.opcode == VJ_CPP_OPCODE_EQUAL_INT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_BOOL || op.opcode == VJ_CPP_OPCODE_ADD_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_SUBTRACT_FLOAT || op.opcode == VJ_CPP_OPCODE_MULTIPLY_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_DIVIDE_FLOAT || op.opcode == VJ_CPP_OPCODE_LESS_THAN_FLOAT ||
                op.opcode == VJ_CPP_OPCODE_EQUAL_FLOAT ||
                (op.opcode == VJ_CPP_OPCODE_CALL_INDIRECT && op.immediate > 0);
            if (op.opcode == VJ_CPP_OPCODE_CALL_INDIRECT &&
                (op.immediate < 0 || op.immediate > UINT32_MAX ||
                 (op.immediate > 0 && op.right == UINT32_MAX))) {
                error = "component deferred interface call has an invalid method marker or receiver";
                return false;
            }
            const auto invalid = [&](std::uint32_t slot) {
                return slot != UINT32_MAX && slot >= result.body->descriptor.value_count;
            };
            if ((uses_left && invalid(op.left)) || (uses_right && invalid(op.right)) || invalid(op.result)) {
                error = "component deferred body has an out-of-range SSA value (function=" +
                    std::to_string(function) + ", instruction=" + std::to_string(instruction) +
                    ", opcode=" + std::to_string(op.opcode) + ", left=" + std::to_string(op.left) +
                    ", right=" + std::to_string(op.right) + ", result=" + std::to_string(op.result) +
                    ", values=" + std::to_string(result.body->descriptor.value_count) + ")";
                return false;
            }
        }
        const auto materialized = source_->published_materialization(function);
        const auto& canonical = materialized.body;
        const auto certificate_body = std::atomic_load_explicit(&functions_[function].certificate->body, std::memory_order_acquire);
        const auto invalidate_stale_plan = [&] {
            if (function >= function_plan_states_.size()) return;
            auto& plan_state = *function_plan_states_[function];
            std::lock_guard plan_guard(plan_state.mutex);
            // The plan builder owns the executable slot until it completes.
            // ensure_function_plan admits the immutable body before setting
            // building; duplicate publication cannot replace that identity.
            // Avoid touching the slot here, including on reentrant materialization.
            if (plan_state.building) return;
            const auto& plan = functions_[function].executable;
            const auto current_body = std::atomic_load_explicit(
                &functions_[function].certificate->body, std::memory_order_acquire);
            if (plan && (!current_body || plan->body_owner.get() != current_body.get() ||
                         !plan->frame || plan->frame->ranges().values.size() !=
                         static_cast<std::size_t>(result.body->descriptor.value_count) +
                             result.body->descriptor.local_count)) {
                std::lock_guard publication_guard(generation_publication_mutex_);
                plan_state.published_identity.store(nullptr, std::memory_order_release);
                functions_[function].executable.reset();
                std::atomic_store_explicit(&plan_state.published_plan,
                    std::shared_ptr<const FunctionPlan>{}, std::memory_order_release);
                plan_state.published.store(false, std::memory_order_release);
                note_candidate_plan_invalidation();
                note_candidate_retry_mutation();
                plan_state.error.clear();
            }
        };
        if (certificate_body) {
            if (certificate_body == result.body && (!canonical || canonical == result.body)) {
                invalidate_stale_plan();
                return true;
            }
            // The certificate owns a stable copy for deferred bodies, while
            // the source registry may still present the canonical producer
            // pointer on a duplicate publication attempt. Treat that exact
            // canonical generation as already committed.
            if (canonical && canonical == result.body &&
                certificate_body->descriptor.value_count == result.body->descriptor.value_count &&
                certificate_body->instructions.size() == result.body->instructions.size()) {
                invalidate_stale_plan();
                return true;
            }
            if (canonical && certificate_body == canonical && canonical == result.body) {
                invalidate_stale_plan();
                return true;
            }
            error = "component deferred body identity was published twice"; return false;
        }
        if (canonical != result.body) {
            error = "component activation requires its canonical source body"; return false;
        }
        if (!validate_materialized_references(function, *result.body, materialized.references, error)) return false;
        // Body publication supersedes any provisional plan built from an
        // earlier lazy descriptor. Retain the plan only when its frame shape
        // still covers the exact immutable body being published.
        invalidate_stale_plan();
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
        std::lock_guard publication_guard(generation_publication_mutex_);
        pending.commit();
        functions_[function].local_base = body->descriptor.value_count;
        std::atomic_store_explicit(&functions_[function].certificate->references,
            materialized.references, std::memory_order_release);
        std::atomic_store_explicit(&functions_[function].certificate->source_body,
            materialized.body, std::memory_order_release);
        std::atomic_store_explicit(&functions_[function].certificate->body, body, std::memory_order_release);
        note_candidate_source_body_publication(function);
        note_candidate_retry_mutation();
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
        const auto* site_pointer = direct_sites_.get_if_present(site_index);
        if (!site_pointer) {
            error = "linked direct call site is outside its owner";
            return std::nullopt;
        }
        const auto& site = *site_pointer;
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
            last_materialization_error_.assign(call_site_error.data(), call_site_error.size());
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
            const auto layout = current_function_plan(static_cast<std::uint32_t>(function));
            if (!layout) continue;
            auto& frame = image->frames[function];
            frame.words = static_cast<std::uint32_t>(layout->frame->ranges().words);
            frame.ranges.assign(layout->frame->ranges().values.begin(),
                layout->frame->ranges().values.end());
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
            const auto slot_for = [&](std::uint32_t value) {
                NativeValueSlot slot;
                slot.value = value;
                if (value == UINT32_MAX || value >= layout->frame->ranges().values.size()) return slot;
                const auto range = layout->frame->ranges().values[value];
                if (range.shape == UINT32_MAX) return slot;
                const auto& owner = *layout->frame->owner();
                slot.shape = range.shape; slot.offset = range.offset;
                slot.words = owner.layouts()[range.shape].words;
                slot.binding = layout->frame->binding_index(value);
                slot.scalar = owner.layouts()[range.shape].kind == ValueLayoutKind::Scalar;
                slot.boolean = owner.graph().nodes()[range.shape].kind == IR_TYPE_I1;
                return slot;
            };
            for (const auto& instruction : layout->native_instructions) {
                CheckedSourceProgram::ExecutionImage::NativeInstruction encoded;
                encoded.kind = instruction.kind;
                encoded.binary = instruction.binary;
                encoded.result = instruction.result;
                encoded.left = instruction.left;
                encoded.right = instruction.right;
                encoded.target = instruction.target;
                encoded.result_slot = slot_for(instruction.result);
                encoded.left_slot = slot_for(instruction.left);
                encoded.right_slot = slot_for(instruction.right);
                encoded.result_binding = encoded.result_slot.binding;
                encoded.left_binding = encoded.left_slot.binding;
                encoded.right_binding = encoded.right_slot.binding;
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
