#pragma once

#include "vj/component_baseline_code.hpp"
#include "vj/component_trace_plan.hpp"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <memory>
#include <new>
#include <string>
#include <future>
#include <vector>

namespace vj::engine::cpp {

// One immutable execution owner for all tiers attached to a checked program.
// Tiers share the checked program, value representation, frame, scheduler,
// and lifecycle contract; a tier is only a code artifact.
class ComponentExecutionTiers final {
public:
    // Tier thresholds are deliberately distinct.  A baseline promotion is
    // cheap enough to sample early, while JIT and trace construction are
    // materially more expensive and must require sustained feedback.  This
    // follows the tier separation used by V8/JVM rather than treating every
    // optimization as a first-hot-call action.
    static constexpr std::uint32_t native_promotion_threshold = 8;
    // A long-running checked activation may be cancelled before it reaches
    // another invocation.  With 4096-step feedback quanta, the computation
    // workload produces roughly fifty samples in one activation; publishing
    // JIT at 32 filters the short-lived helper calls that otherwise create a
    // compiler storm during one HTTP startup/request lifecycle, while still
    // admitting sustained loops asynchronously.
    static constexpr std::uint32_t jit_promotion_threshold = 32;
    // JIT publication and optimized execution are separate admission events.
    // Keep the optimizing tier above the JIT threshold so a freshly published
    // JIT is not mislabeled as optimized in the same activation. The 64-sample
    // post-publication window is retained until a matched workload proves a
    // smaller window safe; publication, generation checks and checked fallback
    // remain unchanged.
    static constexpr std::uint32_t optimized_promotion_threshold = 64;
    // Trace specialization is admitted after the generic optimizing tier has
    // had a publication window. Keeping trace strictly above the optimized
    // threshold gives source/program lanes observable optimized execution;
    // trace remains the more specific owner once its own proof completes.
    // Keep trace admission above the generic function hotness cutoff. Trace
    // publication is optional work and must not add compile/switch overhead
    // to ordinary source/program requests; checked/native tiers remain the
    // fallback until this higher, sustained threshold is reached.
    static constexpr std::uint32_t trace_promotion_threshold = 128;
    // A trace candidate also receives explicit checked backedge feedback. A
    // A real loop backedge is stronger evidence than entry hotness, so it may
    // admit trace at 64 without removing the 128-entry publication window.
    // The trace builder still proves the immutable region before publication.
    static constexpr std::uint32_t trace_backedge_threshold = 64;
    // Service workers commonly complete dozens of checked await/resume cycles
    // during one ordinary observation window. Admit async-continuation trace
    // feedback before those real loops are torn down, while keeping the
    // stricter synchronous CFG-backedge threshold unchanged.
    static constexpr std::uint32_t trace_async_continuation_threshold = 32;

    enum class Kind : std::uint8_t {
        TypedSlotInterpreter,
        NativeBaseline,
        TieredJit,
        TraceSpecialized,
        NativeOptimized,
        AotPackage,
    };

private:
    std::shared_ptr<const CheckedComponentProgram> program_;
    // Published code and traces are retained by this checked-program
    // generation. Readers pin the generation and use raw dispatch pointers,
    // avoiding atomic shared_ptr reference-count locks on the hot path.
    mutable std::vector<std::shared_ptr<const ComponentBaselineCode>> retained_catalogs_;
    mutable std::vector<std::shared_ptr<const ComponentTracePlan>> retained_traces_;
    mutable std::atomic<const ComponentBaselineCode*> native_baseline_owner_{nullptr};
    mutable std::atomic<const ComponentBaselineCode*> native_optimized_owner_{nullptr};
    mutable std::atomic<const ComponentBaselineCode*> native_baseline_dispatch_{nullptr};
    mutable std::atomic<const ComponentBaselineCode*> native_optimized_dispatch_{nullptr};
    enum class BackgroundResult : std::uint8_t { Settled, Retryable };
    enum class TraceScheduleResult : std::uint8_t { Rejected, Busy, Submitted, Existing };

    // Optimizing entries are versions inside the single native catalog.
    mutable std::vector<std::shared_future<BackgroundResult>> jit_tasks_;
    // Attempt owners prevent plan-address reuse while a completed task is cached.
    mutable std::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>> jit_attempt_plans_;
    mutable std::shared_future<BackgroundResult> baseline_task_;
    // Shared owners pin immutable traces for the tier generation. Hot dispatch
    // only needs the publication state, so it reads this raw pointer instead
    // of entering libc++'s atomic shared_ptr reference-count lock path.
    mutable std::unique_ptr<std::atomic<const ComponentTracePlan*>[]> trace_dispatch_;
    mutable std::vector<std::shared_future<BackgroundResult>> trace_tasks_;
    // A trace request that crosses its feedback threshold while the single
    // compiler slot is occupied must survive until that slot drains.
    mutable std::unique_ptr<std::atomic<bool>[]> trace_pending_;
    VjCppStartupTraceEventFn trace_ = nullptr;
    void* trace_context_ = nullptr;
    mutable std::mutex baseline_mutex_;
    mutable std::mutex optimized_mutex_;
    mutable std::mutex trace_mutex_;
    mutable std::mutex jit_mutex_;
    // Task admission cannot wait for a worker holding the code catalog lock.
    mutable std::mutex jit_tasks_mutex_;
    // Serializes the final check-and-publish step with retirement. Compilation
    // itself remains outside this lock; only publication is serialized.
    mutable std::mutex publication_mutex_;
    mutable bool baseline_attempted_ = false;
    mutable bool optimized_attempted_ = false;
    // Entry samples plus completed execution-budget samples, not literal
    // invocation statistics. Remainders make feedback independent of quantum.
    std::unique_ptr<std::atomic<std::uint32_t>[]> invocations_;
    std::unique_ptr<std::atomic<std::uint32_t>[]> work_remainders_;
    std::unique_ptr<std::atomic<std::uint32_t>[]> trace_backedges_;
    std::unique_ptr<std::atomic<std::uint32_t>[]> trace_async_continuations_;
    std::unique_ptr<std::atomic<bool>[]> promotion_reported_;
    std::unique_ptr<std::atomic<bool>[]> jit_published_;
    std::unique_ptr<std::atomic<const CheckedComponentProgram::FunctionPlan*>[]> jit_published_plans_;
    // Once a JIT task is admitted, scheduler boundaries use this guard and
    // avoid contending on jit_tasks_mutex_ until a retryable failure clears it.
    std::unique_ptr<std::atomic<bool>[]> jit_scheduled_;
    // A hot function can cross the JIT threshold while the single compiler
    // slot is occupied by another function or by baseline publication. Keep
    // that request durable and drain it after the current job releases the
    // slot instead of waiting for another user invocation.
    std::unique_ptr<std::atomic<bool>[]> jit_pending_;
    std::size_t invocation_count_ = 0;
    mutable std::atomic<bool> promotion_enabled_{false};
    // Durable checked feedback for the runtime's whole-program promoter.
    // It remains set until this tier owner retires; transient submission
    // failure must not require another threshold crossing to retry.
    mutable std::atomic<bool> optimized_generation_hot_{false};
    // A tier owner is immutable for its checked generation. When a product
    // publishes a replacement generation, the old owner may remain alive for
    // frames that still hold it, but it must no longer be eligible for
    // promotion or publication. Lifetime and eligibility are separate
    // concerns, as in mature JIT epoch invalidation.
    mutable std::atomic<bool> retired_{false};
    // Monotonic publication epoch used by resumable cursors to refresh tier
    // selection only when an immutable artifact or generation state changes.
    mutable std::atomic<std::uint64_t> publication_epoch_{1};
    // Feedback epoch is independent from artifact publication. A long-lived
    // checked activation can cross the optimized threshold after JIT has
    // already published; cursors must observe that durable heat transition
    // without re-running promotion checks at every scheduler boundary.
    mutable std::atomic<std::uint64_t> feedback_epoch_{1};
    mutable std::atomic<bool> traces_prepared_{false};
    // Compiler work is deliberately single-filed. Two concurrent native
    // compilations can saturate the host while a product request is still
    // running, turning asynchronous promotion into visible p95 jitter. A
    // single worker preserves non-blocking publication and lets the checked
    // fallback keep serving requests while promotion drains in order.
    static constexpr std::uint32_t max_background_jobs = 1;
    mutable std::atomic<std::uint32_t> background_jobs_{0};
    const bool aot_package_ = false;

    ComponentExecutionTiers(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentBaselineCode> native_baseline,
        VjCppStartupTraceEventFn trace, void* trace_context, bool aot_package)
        : program_(std::move(program)),
          trace_(trace), trace_context_(trace_context),
          invocation_count_(program_->functions().size()), aot_package_(aot_package) {
        if (native_baseline) {
            const auto* initial_catalog = native_baseline.get();
            retained_catalogs_.push_back(std::move(native_baseline));
            native_baseline_owner_.store(initial_catalog, std::memory_order_relaxed);
            native_baseline_dispatch_.store(initial_catalog, std::memory_order_relaxed);
        }
        // An AOT package already owns a complete immutable native catalog.
        // Publish that exact owner as the highest optimized tier instead of
        // compiling the checked program a second time. The baseline name is
        // retained as the safe fallback, while both tiers share one code
        // lifetime and one checked-program identity.
        if (aot_package_ && native_baseline_dispatch_.load(std::memory_order_relaxed)) {
            native_optimized_owner_.store(
                native_baseline_owner_.load(std::memory_order_relaxed),
                std::memory_order_relaxed);
            native_optimized_dispatch_.store(
                native_baseline_dispatch_.load(std::memory_order_relaxed),
                std::memory_order_relaxed);
            report("cpp.component-tier.native-optimized-published");
            for (std::uint32_t function = 0;
                 function < invocation_count_; ++function)
                report_function("cpp.component-tier.native-optimized-published", function);
        }
        trace_tasks_.resize(invocation_count_);
        jit_tasks_.resize(invocation_count_);
        jit_attempt_plans_.resize(invocation_count_);
        if (invocation_count_) {
            trace_dispatch_ = std::make_unique<std::atomic<const ComponentTracePlan*>[]>(invocation_count_);
            invocations_ = std::make_unique<std::atomic<std::uint32_t>[]>(invocation_count_);
            work_remainders_ = std::make_unique<std::atomic<std::uint32_t>[]>(invocation_count_);
            trace_backedges_ = std::make_unique<std::atomic<std::uint32_t>[]>(invocation_count_);
            trace_async_continuations_ = std::make_unique<std::atomic<std::uint32_t>[]>(invocation_count_);
            promotion_reported_ = std::make_unique<std::atomic<bool>[]>(invocation_count_);
            jit_published_ = std::make_unique<std::atomic<bool>[]>(invocation_count_);
            jit_published_plans_ = std::make_unique<std::atomic<const CheckedComponentProgram::FunctionPlan*>[]>(invocation_count_);
            jit_scheduled_ = std::make_unique<std::atomic<bool>[]>(invocation_count_);
            jit_pending_ = std::make_unique<std::atomic<bool>[]>(invocation_count_);
            trace_pending_ = std::make_unique<std::atomic<bool>[]>(invocation_count_);
            for (std::size_t index = 0; index < invocation_count_; ++index) {
                trace_dispatch_[index].store(nullptr, std::memory_order_relaxed);
                invocations_[index].store(0, std::memory_order_relaxed);
                work_remainders_[index].store(0, std::memory_order_relaxed);
                trace_backedges_[index].store(0, std::memory_order_relaxed);
                trace_async_continuations_[index].store(0, std::memory_order_relaxed);
            }
            for (std::size_t index = 0; index < invocation_count_; ++index)
                promotion_reported_[index].store(false, std::memory_order_relaxed);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                jit_published_[index].store(false, std::memory_order_relaxed);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                jit_published_plans_[index].store(nullptr, std::memory_order_relaxed);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                jit_scheduled_[index].store(false, std::memory_order_relaxed);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                jit_pending_[index].store(false, std::memory_order_relaxed);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                trace_pending_[index].store(false, std::memory_order_relaxed);
        }
    }

    void report(const char* phase, double duration_ms = 0.0) const noexcept {
        if (trace_ && phase) trace_(trace_context_, phase, duration_ms);
    }
    void report_function(const char* phase, std::uint32_t function) const noexcept {
        if (!trace_ || !phase) return;
        try {
            std::string event = phase;
            event += ".function.";
            if (program_ && program_->source() &&
                function < program_->source()->function_names().size())
                event += program_->source()->function_names()[function];
            else
                event += "<unknown>";
            trace_(trace_context_, event.c_str(), 0.0);
        } catch (...) {
            // Diagnostics must not make optional tier publication fail.
        }
    }
    void report_jit_failure(std::uint32_t function, const std::string& error) const noexcept {
        const char* category = "unknown";
        if (error.find("baseline") != std::string::npos) category = "baseline-unavailable";
        else if (error.find("profitable") != std::string::npos) category = "no-profitable-version";
        else if (error.find("assembler") != std::string::npos || error.find("encoding") != std::string::npos)
            category = "encoder-rejected";
        else if (error.find("outside") != std::string::npos || error.find("generation") != std::string::npos)
            category = "identity-rejected";
        else if (error.find("retired") != std::string::npos) category = "retired-owner";
        try {
            std::string phase = "cpp.component-tier.jit-failed.";
            phase += category;
            report_function(phase.c_str(), function);
        } catch (...) {
            // Failure diagnostics are advisory and cannot affect fallback.
        }
    }
    bool reserve_background_job() const noexcept {
        auto count = background_jobs_.load(std::memory_order_relaxed);
        while (count < max_background_jobs &&
               !background_jobs_.compare_exchange_weak(
                   count, count + 1, std::memory_order_acq_rel, std::memory_order_relaxed)) {}
        return count < max_background_jobs;
    }
    void release_background_job() const noexcept {
        background_jobs_.fetch_sub(1, std::memory_order_acq_rel);
        report("cpp.component-tier.background-job-released");
    }
    // Called only under the task's admission mutex. Keep running and terminal
    // tasks for lifetime/drain and no-profit suppression; reap only completed
    // retryable work. Never wait for a compiler on the invoking thread.
    static bool task_blocks_retry(std::shared_future<BackgroundResult>& task) noexcept {
        if (!task.valid()) return false;
        try {
            if (task.wait_for(std::chrono::seconds(0)) != std::future_status::ready ||
                task.get() != BackgroundResult::Retryable) return true;
            task = {};
            return false;
        } catch (...) { return true; }
    }

    void drain_pending_jit() const noexcept {
        if (retired_.load(std::memory_order_acquire) || !jit_pending_) return;
        std::uint32_t selected = UINT32_MAX;
        std::uint32_t selected_score = 0;
        for (std::uint32_t function = 0; function < invocation_count_; ++function) {
            if (!jit_pending_[function].load(std::memory_order_acquire) ||
                !jit_candidate(function) ||
                (jit_published_plans_ && program_->is_current_function_plan(function,
                    jit_published_plans_[function].load(std::memory_order_acquire))))
                continue;
            // Prefer durable work over a short entry-only helper. This is only
            // queue ordering; admission and publication remain per-function
            // authenticated operations in the same checked generation.
            const auto score = invocations_[function].load(std::memory_order_relaxed);
            if (selected == UINT32_MAX || score > selected_score) {
                selected = function;
                selected_score = score;
            }
        }
        if (selected == UINT32_MAX) return;
        jit_pending_[selected].store(false, std::memory_order_release);
        if (!schedule_jit(selected))
            jit_pending_[selected].store(true, std::memory_order_release);
    }
    void drain_pending_trace() const noexcept {
        if (retired_.load(std::memory_order_acquire) || !trace_pending_) return;
        // Scan each function once. An active retryable candidate is left
        // queued while later candidates still get a chance in this same
        // owner boundary; a busy slot stops the pass without recursion.
        for (std::uint32_t function = 0; function < invocation_count_; ++function) {
            if (!trace_pending_[function].load(std::memory_order_acquire) ||
                has_trace(function) || !promotion_enabled_.load(std::memory_order_acquire))
                continue;
            trace_pending_[function].store(false, std::memory_order_release);
            const auto result = schedule_trace_result(function);
            if (result == TraceScheduleResult::Busy) {
                trace_pending_[function].store(true, std::memory_order_release);
                return;
            }
            if (result == TraceScheduleResult::Rejected) {
                // A still-running retryable task cannot be replaced from its
                // own completion path. Preserve the queue bit; a later
                // feedback/owner boundary will reap the ready task and
                // submit it without recursive scheduling.
                bool active = false;
                {
                    std::lock_guard lock(trace_mutex_);
                    active = trace_tasks_[function].valid() &&
                        trace_tasks_[function].wait_for(std::chrono::seconds(0)) != std::future_status::ready;
                }
                if (active) {
                    trace_pending_[function].store(true, std::memory_order_release);
                    continue;
                }
                // Creation failed or the candidate reached a terminal
                // rejection. It has already had one attempt in this drain;
                // clear the bit so an allocator failure cannot spin on the
                // same candidate. A later feedback boundary may request it
                // again through the normal fallback path.
                trace_pending_[function].store(false, std::memory_order_release);
            }
        }
    }
    void reap_baseline_retry() const noexcept {
        if (baseline_task_.valid() && !task_blocks_retry(baseline_task_))
            baseline_attempted_ = false;
    }
    bool baseline_can_retry() const noexcept {
        std::lock_guard lock(baseline_mutex_);
        if (retired_.load(std::memory_order_acquire)) return false;
        if (!baseline_attempted_) return true;
        if (baseline_task_.valid()) {
            try {
                if (baseline_task_.wait_for(std::chrono::seconds(0)) != std::future_status::ready ||
                    baseline_task_.get() == BackgroundResult::Retryable) return true;
            } catch (...) { return false; }
        }
        // A task may publish between the failed prerequisite check and ready
        // observation. Read the snapshot after completion synchronization.
        return native_baseline_dispatch_.load(std::memory_order_acquire) != nullptr;
    }

public:
    std::uint64_t publication_epoch() const noexcept {
        return publication_epoch_.load(std::memory_order_acquire);
    }
    std::uint64_t feedback_epoch() const noexcept {
        return feedback_epoch_.load(std::memory_order_acquire);
    }
    ComponentExecutionTiers(const ComponentExecutionTiers&) = delete;
    ComponentExecutionTiers& operator=(const ComponentExecutionTiers&) = delete;
    ~ComponentExecutionTiers() {
        // Futures capture this. Drain before counters, mutexes, checked input
        // and trace context become unavailable through member destruction.
        retire();
        // A hot-tier worker may reap a completed baseline task. Snapshot each
        // future under its admission mutex, then drain without that mutex.
        std::shared_future<BackgroundResult> task;
        {
            std::lock_guard lock(baseline_mutex_);
            task = baseline_task_;
        }
        if (task.valid()) task.wait();
        for (std::size_t function = 0; function < invocation_count_; ++function) {
            {
                std::lock_guard lock(jit_tasks_mutex_);
                task = jit_tasks_[function];
            }
            if (task.valid()) task.wait();
        }
        for (std::size_t function = 0; function < invocation_count_; ++function) {
            {
                std::lock_guard lock(trace_mutex_);
                task = trace_tasks_[function];
            }
            if (task.valid()) task.wait();
        }
    }

    static std::shared_ptr<const ComponentExecutionTiers> create(
        std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentBaselineCode> native_baseline,
        std::string& error, VjCppStartupTraceEventFn trace = nullptr,
        void* trace_context = nullptr, bool aot_package = false) {
        error.clear();
        if (!program) {
            error = "execution tiers require an immutable checked program";
            return {};
        }
        if (native_baseline && native_baseline->program().get() != program.get()) {
            error = "execution tier baseline belongs to a foreign checked program";
            return {};
        }
        try {
            return std::shared_ptr<const ComponentExecutionTiers>(
                new ComponentExecutionTiers(std::move(program), std::move(native_baseline),
                                            trace, trace_context, aot_package));
        } catch (const std::bad_alloc&) {
            error = "execution tiers cannot allocate invocation counters";
            return {};
        }
    }

    const std::shared_ptr<const CheckedComponentProgram>& program() const noexcept { return program_; }
    // Start the existing optional publisher while the admitted runtime is
    // finishing initialization. Packaged catalogs are already available;
    // unsuccessful admission leaves checked execution as the fallback.
    void request_baseline_after_admission() const noexcept {
        (void)schedule_native_baseline();
    }
    bool validate_function_identity(std::uint32_t function,
        const CheckedFunctionId& identity, std::string& error) const noexcept {
        error.clear();
        if (!program_) return true;
        const auto expected = program_->function_owner(function);
        if (expected) {
            const auto package_owner = program_->package_unit_contains(identity);
            if (package_owner && !*package_owner) {
                error = "execution tier function identity is outside its authenticated package unit";
                return false;
            }
        }
        if (!expected || *expected != identity) {
            error = "execution tier function identity differs from its authenticated package owner";
            return false;
        }
        return true;
    }
    bool has(Kind kind) const noexcept {
        if (retired_.load(std::memory_order_acquire))
            return kind == Kind::TypedSlotInterpreter;
        return kind == Kind::TypedSlotInterpreter ||
            (kind == Kind::NativeBaseline && native_baseline_dispatch_.load(std::memory_order_acquire) != nullptr) ||
            (kind == Kind::TieredJit && [&] {
                if (!jit_published_) return false;
                for (std::size_t function = 0; function < invocation_count_; ++function)
                    if (jit_published_[function].load(std::memory_order_acquire)) return true;
                return false;
            }()) ||
            (kind == Kind::NativeOptimized && native_optimized_dispatch_.load(std::memory_order_acquire) != nullptr) ||
            (kind == Kind::AotPackage && aot_package_) ||
            (kind == Kind::TraceSpecialized && [&] {
                for (std::size_t function = 0; function < invocation_count_; ++function)
                    if (has_trace(static_cast<std::uint32_t>(function))) return true;
                return false;
            }());
    }
    // Borrowed catalog pointers are valid only while this generation owner is
    // pinned. They remain readable after retirement for in-flight owners, but
    // dispatch accessors below are cleared to force future calls to fallback.
    const ComponentBaselineCode* native_baseline() const noexcept {
        return native_baseline_owner_.load(std::memory_order_acquire);
    }
    const ComponentBaselineCode* native_optimized() const noexcept {
        return native_optimized_owner_.load(std::memory_order_acquire);
    }
    // Borrowed pointers are valid only while this tier owner remains pinned.
    const ComponentBaselineCode* native_baseline_dispatch() const noexcept {
        return native_baseline_dispatch_.load(std::memory_order_acquire);
    }
    const ComponentBaselineCode* native_optimized_dispatch() const noexcept {
        return native_optimized_dispatch_.load(std::memory_order_acquire);
    }
    bool aot_package() const noexcept { return aot_package_; }
    const ComponentBaselineCode* jit_for(std::uint32_t function) const noexcept {
        if (function >= invocation_count_ || !jit_published_ ||
            !jit_published_[function].load(std::memory_order_acquire)) return {};
        return native_baseline_dispatch();
    }
    const ComponentBaselineCode* jit_dispatch(std::uint32_t function) const noexcept {
        if (function >= invocation_count_ || !jit_published_ ||
            !jit_published_[function].load(std::memory_order_acquire)) return nullptr;
        return native_baseline_dispatch_.load(std::memory_order_acquire);
    }

    bool prepare_jit(std::uint32_t function, std::string& error) const noexcept {
        error.clear();
        if (retired_.load(std::memory_order_acquire)) {
            error = "jit owner belongs to a retired checked generation";
            return false;
        }
        if (function >= invocation_count_) {
            error = "jit function is outside the tier owner";
            return false;
        }
        std::lock_guard lock(jit_mutex_);
        if (function >= invocation_count_ || !jit_published_) {
            error = "jit function is outside the tier owner";
            return false;
        }
        if (program_->is_current_function_plan(function,
                jit_published_plans_[function].load(std::memory_order_acquire))) return true;
        try {
            if (!prepare_native_baseline(error)) return false;
            const auto catalog = native_baseline();
            if (!catalog || !catalog->ensure_compiled(function,error)) return false;
            auto version = catalog->prepare_version(function,error);
            if (!version) return false;
            const auto* version_plan = ComponentBaselineCode::version_plan(*version);
            std::lock_guard publication_lock(publication_mutex_);
            if (retired_.load(std::memory_order_acquire)) {
                error = "jit owner was retired during compilation";
                return false;
            }
            if (!catalog->publish_version(function,std::move(version))) {
                error = "jit version is stale or exceeds its retention limit"; return false;
            }
            // Synchronous JIT preparation publishes the immutable catalog
            // shared by the later optimizing tier, but optimized execution
            // remains feedback-gated by optimized_promotion_threshold.
            if (!aot_package_ &&
                !native_optimized_dispatch_.load(std::memory_order_acquire)) {
                native_optimized_owner_.store(catalog, std::memory_order_release);
                native_optimized_dispatch_.store(catalog, std::memory_order_release);
                report("cpp.component-tier.native-optimized-published");
                report_function("cpp.component-tier.native-optimized-published", function);
            }
            jit_published_plans_[function].store(version_plan, std::memory_order_release);
            jit_published_[function].store(true, std::memory_order_release);
            publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
            report("cpp.component-tier.jit-published");
            report_function("cpp.component-tier.jit-published", function);
        } catch (const std::exception& exception) {
            error = exception.what();
            return false;
        } catch (...) {
            error = "component JIT preparation failed";
            return false;
        }
        return true;
    }

    // JIT promotion is feedback-driven background work. Reaching the hot
    // threshold must not turn the first hot request into a synchronous
    // compiler pause; callers continue on the interpreter or baseline until
    // this immutable catalog is published.
    bool schedule_jit(std::uint32_t function) const noexcept {
        if (retired_.load(std::memory_order_acquire)) return false;
        if (function >= invocation_count_ || !jit_published_) return false;
        auto requested = program_->current_function_plan(function);
        if (requested && jit_published_plans_[function].load(std::memory_order_acquire) == requested.get()) return true;
        if (jit_scheduled_ && jit_scheduled_[function].load(std::memory_order_acquire)) {
            if (jit_pending_) jit_pending_[function].store(true, std::memory_order_release);
            return false;
        }
        std::lock_guard lock(jit_tasks_mutex_);
        requested = program_->current_function_plan(function);
        if (requested && jit_published_plans_[function].load(std::memory_order_acquire) == requested.get()) return true;
        auto& task = jit_tasks_[function];
        if (task.valid()) {
            try {
                if (task.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
                if (task.get() != BackgroundResult::Retryable &&
                    jit_attempt_plans_[function].get() == requested.get()) return false;
                task = {};
            } catch (...) { return false; }
        }
        if (!reserve_background_job()) {
            if (jit_pending_) jit_pending_[function].store(true, std::memory_order_release);
            return false;
        }
        if (jit_pending_) jit_pending_[function].store(false, std::memory_order_release);
        if (jit_scheduled_ && jit_scheduled_[function].exchange(true, std::memory_order_acq_rel)) {
            release_background_job();
            return false;
        }
        try {
            jit_attempt_plans_[function] = requested;
            const auto queued_at = std::chrono::steady_clock::now();
            jit_tasks_[function] = std::async(std::launch::async, [this, function, queued_at, requested]() mutable {
                auto outcome = BackgroundResult::Settled;
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        release_background_job();
                        return BackgroundResult::Settled;
                    }
                    const auto compile_started = std::chrono::steady_clock::now();
                    const auto queue_delay = std::chrono::duration<double, std::milli>(
                        compile_started - queued_at).count();
                    report("cpp.component-tier.jit-queue-delay", queue_delay);
                    // Private compilation and checked retirement publication
                    // upgrade the existing catalog; no second memory owner.
                    std::lock_guard catalog_guard(jit_mutex_);
                    std::string compile_error;
                    const bool admitted = prepare_native_baseline(compile_error);
                    if (!admitted && baseline_can_retry()) outcome = BackgroundResult::Retryable;
                    const auto catalog = native_baseline();
                    const bool compiled = admitted && catalog && catalog->ensure_compiled(function,compile_error);
                    auto version = compiled ? catalog->prepare_version(function,compile_error) : nullptr;
                    if (compiled && !requested) {
                        requested = program_->current_function_plan(function);
                        std::lock_guard tasks_lock(jit_tasks_mutex_);
                        jit_attempt_plans_[function] = requested;
                    }
                    const auto* version_plan = version ? ComponentBaselineCode::version_plan(*version) : nullptr;
                    if (version && requested && version_plan != requested.get()) {
                        version.reset();
                        outcome = BackgroundResult::Retryable;
                        compile_error = "function plan changed during compilation";
                    }
                    std::lock_guard publication_lock(publication_mutex_);
                    if (version && !retired_.load(std::memory_order_acquire) &&
                        catalog->publish_version(function,version)) {
                        // The JIT version is the ordinary package's
                        // optimizing version. Publish the same immutable
                        // catalog as the optimized tier so source/program
                        // lanes can select it after feedback crosses the
                        // optimization boundary; no second runtime or value
                        // owner is introduced.
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - compile_started).count();
                        report("cpp.component-tier.jit-compile-duration", elapsed);
                        if (!aot_package_) {
                            native_optimized_owner_.store(catalog, std::memory_order_release);
                            native_optimized_dispatch_.store(catalog, std::memory_order_release);
                            report("cpp.component-tier.native-optimized-published", elapsed);
                            report_function("cpp.component-tier.native-optimized-published", function);
                        }
                        jit_published_plans_[function].store(version_plan, std::memory_order_release);
                        jit_published_[function].store(true, std::memory_order_release);
                        publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
                        report("cpp.component-tier.jit-published", elapsed);
                        report_function("cpp.component-tier.jit-published", function);
                    } else {
                        if (version && !program_->is_current_function_plan(function, version_plan))
                            outcome = BackgroundResult::Retryable;
                        report("cpp.component-tier.jit-failed");
                        report_jit_failure(function, compile_error);
                    }
                } catch (const std::bad_alloc&) {
                    outcome = BackgroundResult::Retryable;
                    report("cpp.component-tier.jit-failed");
                    report_jit_failure(function, "allocation");
                } catch (...) {
                    report("cpp.component-tier.jit-failed");
                    report_jit_failure(function, "unknown");
                }
                if (jit_scheduled_)
                    jit_scheduled_[function].store(false, std::memory_order_release);
                release_background_job();
                drain_pending_jit();
                drain_pending_trace();
                return outcome;
            }).share();
            return false;
        } catch (...) {
            if (jit_scheduled_) jit_scheduled_[function].store(false, std::memory_order_release);
            release_background_job();
            drain_pending_jit();
            drain_pending_trace();
            return false;
        }
    }
    const ComponentTracePlan* trace_for(std::uint32_t function) const noexcept {
        if (function >= invocation_count_ || retired_.load(std::memory_order_acquire) || !trace_dispatch_) return nullptr;
        return trace_dispatch_[function].load(std::memory_order_acquire);
    }
    bool has_trace(std::uint32_t function) const noexcept {
        return function < invocation_count_ && trace_dispatch_ &&
            trace_dispatch_[function].load(std::memory_order_acquire) != nullptr;
    }

    bool prepare_trace(std::uint32_t function, std::string& error) const noexcept {
        error.clear();
        if (retired_.load(std::memory_order_acquire)) {
            error = "trace owner belongs to a retired checked generation";
            return false;
        }
        if (function >= invocation_count_) { error = "trace function is outside the tier owner"; return false; }
        if (has_trace(function)) return true;
        std::lock_guard lock(trace_mutex_);
        if (has_trace(function)) return true;
        if (task_blocks_retry(trace_tasks_[function])) return false;
        try {
            ComponentTracePlan::BuildStatus status;
            auto trace = ComponentTracePlan::build(program_, function, error,&status);
            if (!trace) {report_function(ComponentTracePlan::rejection_phase(status),function);return false;}
            if (!prepare_native_baseline(error)) {report_function("cpp.component-tier.trace-baseline-unavailable",function);return false;}
            const auto catalog=native_baseline();
            if (!catalog || !catalog->ensure_compiled(function,error)) {
                report_function("cpp.component-tier.trace-code-unavailable",function);return false;
            }
            auto version=catalog->prepare_version(function,error,trace);
            if (!version) {report_function("cpp.component-tier.trace-code-unavailable",function);return false;}
            std::lock_guard publication_lock(publication_mutex_);
            if (retired_.load(std::memory_order_acquire)) {
                error = "trace owner was retired during compilation";
                return false;
            }
            if (!catalog->publish_version(function,std::move(version))) {
                error="trace version differs from its native catalog"; return false;
            }
            if (catalog->removed_scalar_loads(function) && !jit_published_[function].exchange(true,std::memory_order_acq_rel)) {
                publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
                report("cpp.component-tier.jit-published");report_function("cpp.component-tier.jit-published",function);
            }
            const auto* published_trace = trace.get();
            retained_traces_.push_back(std::move(trace));
            trace_dispatch_[function].store(published_trace, std::memory_order_release);
            report("cpp.component-tier.trace-published");
            report_function("cpp.component-tier.trace-published", function);
            return true;
        } catch (const std::exception& exception) { error = exception.what(); }
        catch (...) { error = "component trace preparation failed"; }
        return false;
    }

    bool prepare_native_baseline(std::string& error) const noexcept {
        error.clear();
        if (retired_.load(std::memory_order_acquire)) {
            error = "baseline owner belongs to a retired checked generation";
            return false;
        }
        if (native_baseline_dispatch_.load(std::memory_order_acquire)) return true;
        std::lock_guard lock(baseline_mutex_);
        if (native_baseline_dispatch_.load(std::memory_order_relaxed)) return true;
        reap_baseline_retry();
        if (baseline_attempted_) return false;
        baseline_attempted_ = true;
        try {
            auto baseline = ComponentBaselineCode::compile(program_, error, trace_, trace_context_);
            if (!baseline) return false;
            std::lock_guard publication_lock(publication_mutex_);
            if (retired_.load(std::memory_order_acquire)) {
                error = "baseline owner was retired during compilation";
                return false;
            }
            const auto* published = baseline.get();
            retained_catalogs_.push_back(std::move(baseline));
            native_baseline_owner_.store(published, std::memory_order_release);
            native_baseline_dispatch_.store(published, std::memory_order_release);
            publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
            report("cpp.component-tier.native-baseline-published");
            return true;
        } catch (const std::bad_alloc& exception) {
            baseline_attempted_ = false;
            error = exception.what();
        } catch (const std::exception& exception) {
            error = exception.what();
        } catch (...) {
            error = "component native baseline preparation failed";
        }
        return false;
    }

    // Schedule baseline publication without extending an HTTP or product
    // request. The checked program is immutable and the published artifact is
    // installed atomically, so the interpreter remains the safe fallback while
    // compilation is in flight.
    bool schedule_native_baseline() const noexcept {
        if (retired_.load(std::memory_order_acquire)) return false;
        if (native_baseline_dispatch_.load(std::memory_order_acquire)) return true;
        std::lock_guard lock(baseline_mutex_);
        if (native_baseline_dispatch_.load(std::memory_order_relaxed)) return true;
        reap_baseline_retry();
        if (baseline_task_.valid() || baseline_attempted_) return false;
        if (!reserve_background_job()) return false;
        baseline_attempted_ = true;
        try {
            baseline_task_ = std::async(std::launch::async, [this] {
                auto outcome = BackgroundResult::Settled;
                bool published = false;
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        release_background_job();
                        return BackgroundResult::Settled;
                    }
                    const auto started = std::chrono::steady_clock::now();
                    std::string compile_error;
                    auto baseline = ComponentBaselineCode::compile(
                        program_, compile_error, trace_, trace_context_);
                    std::lock_guard publication_lock(publication_mutex_);
                    if (baseline && !retired_.load(std::memory_order_acquire)) {
                        const auto* published_catalog = baseline.get();
                        retained_catalogs_.push_back(std::move(baseline));
                        native_baseline_owner_.store(published_catalog, std::memory_order_release);
                        native_baseline_dispatch_.store(published_catalog, std::memory_order_release);
                        publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
                        published = true;
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - started).count();
                        report("cpp.component-tier.native-baseline-published", elapsed);
                    } else {
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - started).count();
                        report("cpp.component-tier.native-baseline-failed", elapsed);
                    }
                } catch (const std::bad_alloc&) {
                    outcome = BackgroundResult::Retryable;
                    report("cpp.component-tier.native-baseline-failed");
                } catch (...) {
                    // Baseline publication is optional; the typed-slot tier
                    // remains the correctness fallback.
                }
                // Baseline publication is a dependency edge for optimizing
                // compilation.  Wake hot functions here so a JIT task that
                // raced the baseline admission is retried by the compiler
                // owner itself, without manufacturing another request or
                // blocking the request thread on a lower-tier future.
                if (published && !retired_.load(std::memory_order_acquire)) {
                    for (std::uint32_t function = 0;
                         function < invocation_count_; ++function) {
                        if (jit_candidate(function)) (void)schedule_jit(function);
                    }
                }
                release_background_job();
                drain_pending_jit();
                drain_pending_trace();
                return outcome;
            }).share();
            return false;
        } catch (...) {
            baseline_attempted_ = false;
            release_background_job();
            return false;
        }
    }

    // Trace construction is optional hot-tier work. Never run it on the
    // request or scheduler thread after feedback crosses the threshold; the
    // typed-slot interpreter and any published baseline remain valid while
    // this immutable plan is built and atomically installed.
    TraceScheduleResult schedule_trace_result(std::uint32_t function) const noexcept {
        if (retired_.load(std::memory_order_acquire)) return TraceScheduleResult::Rejected;
        if (function >= invocation_count_) return TraceScheduleResult::Rejected;
        if (has_trace(function)) return TraceScheduleResult::Existing;
        std::unique_lock lock(trace_mutex_);
        if (has_trace(function) ||
            task_blocks_retry(trace_tasks_[function])) return TraceScheduleResult::Rejected;
        if (!reserve_background_job()) {
            if (trace_pending_) trace_pending_[function].store(true, std::memory_order_release);
            // The worker may have completed its drain just before the pending
            // bit became visible. Re-run the drain only after releasing this
            // mutex, closing that publication/slot-release window.
            lock.unlock();
            if (background_jobs_.load(std::memory_order_acquire) == 0)
                drain_pending_trace();
            return TraceScheduleResult::Busy;
        }
        if (trace_pending_) trace_pending_[function].store(false, std::memory_order_release);
        try {
            trace_tasks_[function] = std::async(std::launch::async, [this, function] {
                auto outcome = BackgroundResult::Settled;
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        release_background_job();
                        return BackgroundResult::Settled;
                    }
                    const auto started = std::chrono::steady_clock::now();
                    std::string build_error;
                    ComponentTracePlan::BuildStatus status;
                    auto plan = ComponentTracePlan::build(program_, function, build_error,&status);
                    report("cpp.component-trace.plan-built",
                           std::chrono::duration<double, std::milli>(
                               std::chrono::steady_clock::now() - started).count());
                    if(!plan)report_function(ComponentTracePlan::rejection_phase(status),function);
                    const bool admitted=plan && prepare_native_baseline(build_error);
                    if(plan && !admitted)report_function("cpp.component-tier.trace-baseline-unavailable",function);
                    if (plan && !admitted && baseline_can_retry()) outcome = BackgroundResult::Retryable;
                    const auto catalog=native_baseline();
                    auto version=admitted && catalog && catalog->ensure_compiled(function,build_error)
                        ? catalog->prepare_version(function,build_error,plan) : nullptr;
                    if(admitted && !version)report_function("cpp.component-tier.trace-code-unavailable",function);
                    std::lock_guard publication_lock(publication_mutex_);
                    if (version && !retired_.load(std::memory_order_acquire) &&
                        catalog->publish_version(function,std::move(version))) {
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - started).count();
                        if (catalog->removed_scalar_loads(function) && !jit_published_[function].exchange(true,std::memory_order_acq_rel)) {
                            publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
                            report("cpp.component-tier.jit-published", elapsed);report_function("cpp.component-tier.jit-published",function);
                        }
                        const auto* published_trace = plan.get();
                        retained_traces_.push_back(std::move(plan));
                        trace_dispatch_[function].store(published_trace, std::memory_order_release);
                        publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
                        report("cpp.component-tier.trace-published", elapsed);
                        report_function("cpp.component-tier.trace-published", function);
                    }
                } catch (const std::bad_alloc&) {
                    outcome = BackgroundResult::Retryable;
                } catch (...) {
                    // A failed optional trace leaves the interpreter and
                    // native tiers as the valid execution owners.
                }
                release_background_job();
                drain_pending_jit();
                drain_pending_trace();
                return outcome;
            }).share();
            return TraceScheduleResult::Submitted;
        } catch (...) {
            if (trace_pending_) trace_pending_[function].store(true, std::memory_order_release);
            lock.unlock();
            release_background_job();
            // Keep the request durable for the next owner boundary. Do not
            // drain recursively from an allocation failure: repeated async
            // creation failures must not form an unbounded retry chain.
            return TraceScheduleResult::Rejected;
        }
    }

    bool schedule_trace(std::uint32_t function) const noexcept {
        return schedule_trace_result(function) == TraceScheduleResult::Existing;
    }

    bool prepare_native_optimized(std::string& error) const noexcept {
        error.clear();
        if (retired_.load(std::memory_order_acquire)) {
            error = "optimized owner belongs to a retired checked generation";
            return false;
        }
        // Explicit AOT packages may materialize the complete catalog before
        // startup. Ordinary packages publish optimizing function versions
        // asynchronously from feedback in schedule_jit(); both paths keep
        // the same checked generation and catalog owner.
        if (!aot_package_) {
            error = "optimized native tier requires an authenticated optimized package";
            return false;
        }
        if (native_optimized_dispatch_.load(std::memory_order_acquire)) return true;
        std::lock_guard lock(optimized_mutex_);
        if (native_optimized_dispatch_.load(std::memory_order_relaxed)) return true;
        if (optimized_attempted_) return false;
        try {
            // A declared AOT package materializes the complete native catalog
            // at admission.  The branch is retained for recovery when an
            // image was not carried by the artifact, but it still compiles
            // only the authenticated AOT generation.
            if (!prepare_native_baseline(error)) return false;
            const auto optimized = native_baseline();
            if (!optimized) return false;
            optimized_attempted_ = true;
            for (std::uint32_t function=0;function<invocation_count_;++function)
                if (!optimized->ensure_compiled(function,error)) return false;
            std::lock_guard publication_lock(publication_mutex_);
            if (retired_.load(std::memory_order_acquire)) {
                error = "optimized owner was retired during compilation";
                return false;
            }
            native_optimized_owner_.store(optimized, std::memory_order_release);
            native_optimized_dispatch_.store(optimized, std::memory_order_release);
            publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
            report("cpp.component-tier.native-optimized-published");
            return true;
        } catch (const std::bad_alloc& exception) {
            optimized_attempted_ = false;
            error = exception.what();
        } catch (const std::exception& exception) { error = exception.what(); }
        catch (...) { error = "component optimized native preparation failed"; }
        return false;
    }

    bool promotion_enabled() const noexcept {
        return promotion_enabled_.load(std::memory_order_acquire);
    }

    // Retire this immutable tier owner after a replacement checked generation
    // is published. Existing frames may keep the object alive, but every
    // optional tier becomes ineligible immediately and in-flight background
    // publication is discarded by its generation check.
    void retire() const noexcept {
        std::lock_guard publication_lock(publication_mutex_);
        retired_.store(true, std::memory_order_release);
        publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
        promotion_enabled_.store(false, std::memory_order_release);
        native_baseline_dispatch_.store(nullptr, std::memory_order_release);
        native_optimized_dispatch_.store(nullptr, std::memory_order_release);
        for (std::size_t function = 0; function < invocation_count_; ++function) {
            if (jit_published_) jit_published_[function].store(false, std::memory_order_release);
            if (trace_pending_) trace_pending_[function].store(false, std::memory_order_release);
            if (promotion_reported_) promotion_reported_[function].store(false, std::memory_order_release);
            if (trace_dispatch_) trace_dispatch_[function].store(nullptr, std::memory_order_release);
        }
    }

    bool retired() const noexcept {
        return retired_.load(std::memory_order_acquire);
    }

    // Admission/initializers precede feedback for every product. Optional
    // compilation is driven by real hot work, never by response/result counts.
    void enable_native_promotion() const noexcept {
        std::lock_guard publication_lock(publication_mutex_);
        if (retired_.load(std::memory_order_acquire)) return;
        if (!promotion_enabled_.exchange(true, std::memory_order_acq_rel))
            report("cpp.component-tier.promotion-enabled");
    }

    void prepare_traces() const noexcept {
        if (traces_prepared_.exchange(true, std::memory_order_acq_rel)) return;
        for (std::uint32_t function = 0; function < invocation_count_; ++function) {
            std::string ignored;
            (void)prepare_trace(function, ignored);
        }
    }

    static constexpr std::uint32_t work_feedback_quantum = 4096;

private:
    bool accepts_feedback(std::uint32_t function) const noexcept {
        return !retired_.load(std::memory_order_acquire) &&
            promotion_enabled_.load(std::memory_order_acquire) &&
            function < invocation_count_ && invocations_;
    }
    std::uint32_t record_feedback(std::uint32_t function, std::uint64_t samples) const noexcept {
        auto& count = invocations_[function];
        auto previous = count.load(std::memory_order_relaxed);
        std::uint32_t next;
        do {
            // Feedback is deliberately saturating. Once a function has
            // crossed the trace boundary, later work must remain hot without
            // wrapping the counter when `trace_promotion_threshold -
            // previous` would underflow.
            if (previous >= trace_promotion_threshold) {
                next = previous;
            } else {
                const auto room = static_cast<std::uint64_t>(trace_promotion_threshold - previous);
                next = previous + static_cast<std::uint32_t>(std::min(samples, room));
            }
        } while (!count.compare_exchange_weak(previous, next,
                     std::memory_order_relaxed, std::memory_order_relaxed));
        if (previous < native_promotion_threshold && next >= native_promotion_threshold &&
            trace_ && promotion_reported_ &&
            !promotion_reported_[function].exchange(true, std::memory_order_acq_rel)) {
            report("cpp.component-tier.native-promotion");
            report_function("cpp.component-tier.native-promotion", function);
        }
        // A single long-lived activation can cross the JIT threshold without
        // reaching another invocation boundary (for example, a cancellable
        // computation loop).  Feedback itself is the durable promotion
        // boundary, so start the asynchronous compiler here rather than
        // requiring a second call to manufacture heat.  The caller continues
        // on the checked/native tier until the immutable version publishes.
        // An AOT package already carries the complete immutable native
        // catalog. Starting a second JIT compilation for that same checked
        // generation only creates an asynchronous worker and publication
        // race; keep JIT feedback/promotion for source/program lanes while
        // retaining the independent trace tier for AOT.
        if (!aot_package_ && previous < jit_promotion_threshold && next >= jit_promotion_threshold) {
            report("cpp.component-tier.jit-feedback-threshold");
            report_function("cpp.component-tier.jit-feedback-threshold", function);
            (void)schedule_jit(function);
        }
        // The feedback counter is the durable promotion boundary for trace
        // specialization as well. Trigger compilation at the crossing so a
        // long-lived activation does not need another scheduler quantum to
        // discover that it is hot; execution remains on checked/native code
        // until the immutable trace publishes.
        if (previous < trace_promotion_threshold && next >= trace_promotion_threshold) {
            report("cpp.component-tier.trace-feedback-threshold");
            report_function("cpp.component-tier.trace-feedback-threshold", function);
            (void)schedule_trace(function);
        }
        if (previous < optimized_promotion_threshold && next >= optimized_promotion_threshold) {
            if(!aot_package_)optimized_generation_hot_.store(true,std::memory_order_release);
            feedback_epoch_.fetch_add(1, std::memory_order_acq_rel);
        }
        return previous;
    }

public:
    [[nodiscard]] bool optimized_generation_hot() const noexcept {
        return !retired_.load(std::memory_order_acquire) &&
            optimized_generation_hot_.load(std::memory_order_acquire);
    }
    // Each durable invocation contributes one entry sample. Completed work
    // adds only full quanta below, so a short activation is not charged twice.
    // Once the immutable baseline catalog is already published, a cold
    // authenticated function may enter it immediately. The emitter still
    // returns to the checked cursor for any unsupported operation, so this
    // only removes repeated interpreter entries; it does not bypass the
    // native eligibility, root, host-effect, cancellation, or deoptimization
    // boundaries. When the catalog is absent, the normal hot threshold still
    // controls compilation admission.
    bool promote_native_for_invocation(std::uint32_t function,
                                       bool allow_published_cold = false) const noexcept {
        if (!accepts_feedback(function)) return false;
        const auto previous = record_feedback(function, 1);
        // A checked AOT catalog is already available. Hotness justifies new
        // compilation; it must not withhold code paid for at package build.
        // Source/program generations must cross the feedback threshold before
        // entering emitted native code.  A published catalog is availability,
        // not proof that a cold activation is safe to promote; checked
        // execution remains the first invocation boundary. AOT packages are
        // already admitted as immutable native artifacts and retain their
        // direct entry.
        return (aot_package_ || allow_published_cold || previous >= native_promotion_threshold) &&
            native_for_progress(function, allow_published_cold);
    }

    // Includes completed checked/native work charged to this frame. Division
    // before addition keeps even UINT64_MAX inputs free from overflow.
    void observe_execution(std::uint32_t function, std::uint64_t budget,
                           bool entry_already_sampled = false) const noexcept {
        if (!budget || !accepts_feedback(function) || !work_remainders_) return;
        auto& remainder = work_remainders_[function];
        auto previous = remainder.load(std::memory_order_relaxed);
        std::uint32_t total;
        do {
            total = previous + static_cast<std::uint32_t>(budget % work_feedback_quantum);
        } while (!remainder.compare_exchange_weak(previous, total % work_feedback_quantum,
                     std::memory_order_relaxed, std::memory_order_relaxed));
        const auto samples = budget / work_feedback_quantum + total / work_feedback_quantum;
        if (samples) (void)record_feedback(function, samples);
        else if (!entry_already_sampled) (void)record_feedback(function, 1);
    }

    // Backedge feedback is advisory optimization data only. The trace builder
    // still proves the immutable checked region before publication, and every
    // failed or retired candidate falls back to checked execution.
    void observe_backedge(std::uint32_t function) const noexcept {
        if (!accepts_feedback(function) || !trace_backedges_) return;
        // A synchronous loop backedge is also durable execution feedback.
        // Previously record_feedback() ran only after the native activation
        // returned, so a long activation could publish a trace from this
        // callback while its JIT request arrived only at shutdown. Feed the
        // existing checked-program counter here; this schedules the same
        // asynchronous JIT publisher during the loop without changing tier
        // thresholds, value/root ownership, or checked fallback semantics.
        // Once the entry-feedback counter reaches the trace saturation point,
        // additional backedges cannot change JIT/optimized/trace admission.
        // Avoid an atomic CAS on every iteration of a long native loop; the
        // separate backedge counter below still records the trace threshold
        // and the immutable publication contract is unchanged.
        if (invocations_[function].load(std::memory_order_relaxed) <
            trace_promotion_threshold)
            (void)record_feedback(function, 1);
        auto& count = trace_backedges_[function];
        auto previous = count.load(std::memory_order_relaxed);
        std::uint32_t next = previous;
        do {
            next = previous == UINT32_MAX ? previous : previous + 1;
        } while (previous != next &&
                 !count.compare_exchange_weak(previous, next,
                     std::memory_order_relaxed, std::memory_order_relaxed));
        const auto observed = count.load(std::memory_order_relaxed);
        if ((previous < trace_backedge_threshold && next >= trace_backedge_threshold) ||
            (observed >= trace_backedge_threshold && previous < trace_backedge_threshold)) {
            report("cpp.component-tier.trace-backedge-threshold");
            report_function("cpp.component-tier.trace-backedge-threshold", function);
            (void)schedule_trace(function);
        }
    }

    // An async await-resume is a checked continuation boundary rather than a
    // scalar CFG branch. It is still durable hot-work feedback: the trace
    // builder must prove the immutable region before publication, and all
    // execution remains on checked/native fallback until then.
    void observe_async_continuation(std::uint32_t function) const noexcept {
        if (!accepts_feedback(function) || !trace_async_continuations_) return;
        auto& count = trace_async_continuations_[function];
        auto previous = count.load(std::memory_order_relaxed);
        std::uint32_t next = previous;
        do {
            next = previous == UINT32_MAX ? previous : previous + 1;
        } while (previous != next &&
                 !count.compare_exchange_weak(previous, next,
                     std::memory_order_relaxed, std::memory_order_relaxed));
        const auto observed = count.load(std::memory_order_relaxed);
        if ((previous < trace_async_continuation_threshold && next >= trace_async_continuation_threshold) ||
            (observed >= trace_async_continuation_threshold && previous < trace_async_continuation_threshold)) {
            report("cpp.component-tier.trace-async-resume-threshold");
            report_function("cpp.component-tier.trace-async-resume-threshold", function);
            (void)schedule_trace(function);
        }
    }

    bool native_for_progress(std::uint32_t function,
                             bool allow_published_cold = false) const noexcept {
        if (!accepts_feedback(function)) return false;
        // The baseline is one immutable catalog for the checked program, not
        // a separately compiled artifact per function. Once that catalog is
        // published, a cold authenticated callee may execute through it; the
        // per-function threshold only decides when to schedule publication.
        if (native_baseline_dispatch_.load(std::memory_order_acquire) &&
            (aot_package_ || allow_published_cold ||
             invocations_[function].load(std::memory_order_relaxed) > native_promotion_threshold)) return true;
        if (invocations_[function].load(std::memory_order_relaxed) <= native_promotion_threshold) return false;
        if (!native_baseline_dispatch_.load(std::memory_order_acquire))
            (void)schedule_native_baseline();
        return native_baseline_dispatch_.load(std::memory_order_acquire) != nullptr;
    }

    bool promote_optimized_for_invocation(std::uint32_t function) const noexcept {
        if (retired_.load(std::memory_order_acquire) ||
            !native_optimized_dispatch_.load(std::memory_order_acquire) ||
            !promotion_enabled_.load(std::memory_order_acquire) ||
            function >= invocation_count_ || !invocations_) return false;
        // Trace and generic optimizing code are independently retained and
        // selected by ComponentNativeEntryTier. A published trace must not
        // hide a still-useful generic optimized version or its feedback.
        return aot_package_ || (jit_published_[function].load(std::memory_order_acquire) &&
            invocations_[function].load(std::memory_order_relaxed) >= optimized_promotion_threshold);
    }

    bool jit_candidate(std::uint32_t function) const noexcept {
        return !aot_package_ && !retired_.load(std::memory_order_acquire) &&
            promotion_enabled_.load(std::memory_order_acquire) && function < invocation_count_ &&
            invocations_ && invocations_[function].load(std::memory_order_relaxed) >= jit_promotion_threshold;
    }

    bool promote_jit_for_invocation(std::uint32_t function) const noexcept {
        return jit_candidate(function) && jit_dispatch(function) != nullptr;
    }

    bool promote_trace_for_invocation(std::uint32_t function) const noexcept {
        if (retired_.load(std::memory_order_acquire) ||
            !promotion_enabled_.load(std::memory_order_acquire) ||
            function >= invocation_count_ || !invocations_ ||
            (invocations_[function].load(std::memory_order_relaxed) < trace_promotion_threshold &&
             (!trace_backedges_ || trace_backedges_[function].load(std::memory_order_relaxed) < trace_backedge_threshold) &&
             (!trace_async_continuations_ || trace_async_continuations_[function].load(std::memory_order_relaxed) <
                 trace_async_continuation_threshold)))
            return false;
        if (!has_trace(function)) {
            (void)schedule_trace(function);
        }
        return has_trace(function);
    }
};

} // namespace vj::engine::cpp
