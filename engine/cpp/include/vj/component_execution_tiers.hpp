#pragma once

#include "vj/component_baseline_code.hpp"
#include "vj/component_trace_plan.hpp"
#include "vj/component_request_tier_ledger.hpp"
#include "vj/checked_optimized_generation.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <memory>
#include <new>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <future>
#include <vector>

namespace vj::engine::cpp {

// One immutable execution owner for all tiers attached to a checked program.
// Tiers share the checked program, value representation, frame, scheduler,
// and lifecycle contract; a tier is only a code artifact.
class ComponentExecutionTiers final {
public:
    using PromotionEventRecorder = std::shared_ptr<ComponentAsyncJitTicket> (*)(
        void*, ComponentTierPromotionEvent, std::uint32_t) noexcept;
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
    // JIT is not selected as optimized in the same activation. Current Blog
    // profile evidence showed a 60-entry mutation handler missing the old
    // 64-sample gate, while a 64-entry detail handler had only two optimized
    // entries after asynchronous publication. A 48-sample post-publication
    // window is the smallest measured candidate that admits the former while
    // preserving separate JIT and optimized feedback boundaries. Publication,
    // generation checks and checked fallback remain unchanged.
    static constexpr std::uint32_t optimized_promotion_threshold = 48;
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
    struct AsyncContinuationFeedbackLineage final {
        std::mutex mutex;
        std::weak_ptr<const ComponentExecutionTiers> latest;
        std::atomic<std::uint64_t> latest_owner_id{0};
    };

    inline static std::atomic<std::uint64_t> next_diagnostic_owner_id_{1};
    std::shared_ptr<const CheckedComponentProgram> program_;
    const std::uint64_t diagnostic_owner_id_;
    // Immutable membership comes from the admitted program, not a runtime
    // selector. Only these roots may use an already-published baseline before
    // product feedback is enabled.
    std::vector<std::uint8_t, ComponentCandidateAllocator<std::uint8_t>> initializer_membership_;
    // Published code and traces are retained by this checked-program
    // generation. Readers pin the generation and use raw dispatch pointers,
    // avoiding atomic shared_ptr reference-count locks on the hot path.
    mutable std::vector<std::shared_ptr<const ComponentBaselineCode>,
        ComponentCandidateAllocator<std::shared_ptr<const ComponentBaselineCode>>> retained_catalogs_;
    mutable std::vector<std::shared_ptr<const ComponentTracePlan>,
        ComponentCandidateAllocator<std::shared_ptr<const ComponentTracePlan>>> retained_traces_;
    mutable std::atomic<const ComponentBaselineCode*> native_baseline_owner_{nullptr};
    mutable std::atomic<const ComponentBaselineCode*> native_optimized_owner_{nullptr};
    mutable std::atomic<const ComponentBaselineCode*> native_baseline_dispatch_{nullptr};
    mutable std::atomic<const ComponentBaselineCode*> native_optimized_dispatch_{nullptr};
    enum class BackgroundResult : std::uint8_t { Settled, Retryable, NoRegion };
    enum class TraceScheduleResult : std::uint8_t { Rejected, Busy, Submitted, Existing };
    struct BackgroundTaskState final {
        mutable std::mutex mutex;
        mutable std::condition_variable ready;
        std::atomic<bool> settled{false};
        std::atomic<BackgroundResult> result{BackgroundResult::Settled};
        std::exception_ptr failure;

        void complete(BackgroundResult value) noexcept {
            {
                std::lock_guard lock(mutex);
                result.store(value, std::memory_order_relaxed);
                settled.store(true, std::memory_order_release);
            }
            ready.notify_all();
        }
        void reject(std::exception_ptr value) noexcept {
            {
                std::lock_guard lock(mutex);
                failure = std::move(value);
                settled.store(true, std::memory_order_release);
            }
            ready.notify_all();
        }
        [[nodiscard]] std::future_status wait_for(std::chrono::steady_clock::duration timeout) const {
            if (settled.load(std::memory_order_acquire)) return std::future_status::ready;
            std::unique_lock lock(mutex);
            return ready.wait_for(lock, timeout, [this] {
                return settled.load(std::memory_order_acquire);
            }) ? std::future_status::ready : std::future_status::timeout;
        }
        void wait() const {
            if (settled.load(std::memory_order_acquire)) return;
            std::unique_lock lock(mutex);
            ready.wait(lock, [this] { return settled.load(std::memory_order_acquire); });
        }
        [[nodiscard]] BackgroundResult get() const {
            wait();
            // The acquire in wait observes the sole terminal publication.
            if (failure) std::rethrow_exception(failure);
            return result.load(std::memory_order_acquire);
        }
    };

    // Optimizing entries are versions inside the single native catalog.
    using BackgroundTask = std::shared_ptr<BackgroundTaskState>;
    mutable std::vector<BackgroundTask, ComponentCandidateAllocator<BackgroundTask>> jit_tasks_;
    // Attempt owners prevent plan-address reuse while a completed task is cached.
    mutable std::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>, ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>> jit_attempt_plans_;
    mutable BackgroundTask baseline_task_;
    // Shared owners pin immutable traces for the tier generation. Hot dispatch
    // only needs the publication state, so it reads this raw pointer instead
    // of entering libc++'s atomic shared_ptr reference-count lock path.
    mutable std::shared_ptr<std::atomic<const ComponentTracePlan*>[]> trace_dispatch_;
    mutable std::vector<BackgroundTask, ComponentCandidateAllocator<BackgroundTask>> trace_tasks_;
    // A trace request that crosses its feedback threshold while the single
    // compiler slot is occupied must survive until that slot drains.
    mutable std::shared_ptr<std::atomic<bool>[]> trace_pending_;
    mutable std::shared_ptr<std::atomic<std::uint64_t>[]> trace_pending_resume_sites_;
    // Promotion is checked on every hot invocation. Keep a per-generation
    // admission bit so an active or terminal trace request does not reacquire
    // trace_mutex_ on every invocation. Retryable completion clears the bit
    // after the task state is ready, allowing the next owner boundary to retry.
    mutable std::shared_ptr<std::atomic<bool>[]> trace_scheduled_;
    VjCppStartupTraceEventFn trace_ = nullptr;
    void* trace_context_ = nullptr;
    mutable std::mutex baseline_mutex_;
    mutable std::mutex optimized_mutex_;
    mutable std::mutex trace_mutex_;
    mutable std::mutex jit_mutex_;
    // Task admission cannot wait for a worker holding the code catalog lock.
    mutable std::mutex jit_tasks_mutex_;
    mutable std::mutex jit_pending_mutex_;
    // Serializes the final check-and-publish step with retirement. Compilation
    // itself remains outside this lock; only publication is serialized.
    mutable std::mutex publication_mutex_;
    mutable bool baseline_attempted_ = false;
    mutable bool optimized_attempted_ = false;
    // Entry samples plus completed execution-budget samples, not literal
    // invocation statistics. Remainders make feedback independent of quantum.
    std::shared_ptr<std::atomic<std::uint32_t>[]> invocations_;
    std::shared_ptr<std::atomic<std::uint32_t>[]> work_remainders_;
    std::shared_ptr<std::atomic<std::uint32_t>[]> trace_backedges_;
    std::shared_ptr<std::atomic<std::uint32_t>[]> trace_async_continuations_;
    // Async continuation heat is indexed by the await-result instruction in
    // each function. Counters are allocated only for functions that actually
    // resume; checked resume positions remain the dispatch key.
    using SiteCounter = std::atomic<std::uint32_t>;
    using SiteCounters = std::vector<SiteCounter, ComponentCandidateAllocator<SiteCounter>>;
    mutable std::shared_ptr<std::atomic<SiteCounters*>[]> trace_async_site_counters_;
    mutable std::vector<std::shared_ptr<SiteCounters>,
        ComponentCandidateAllocator<std::shared_ptr<SiteCounters>>> retained_trace_async_site_counters_;
    mutable std::mutex trace_async_site_mutex_;
    std::shared_ptr<std::atomic<bool>[]> promotion_reported_;
    std::shared_ptr<std::atomic<bool>[]> jit_published_;
    std::shared_ptr<std::atomic<const CheckedComponentProgram::FunctionPlan*>[]> jit_published_plans_;
    // Once a JIT task is admitted, scheduler boundaries use this guard and
    // avoid contending on jit_tasks_mutex_ until a retryable failure clears it.
    std::shared_ptr<std::atomic<bool>[]> jit_scheduled_;
    // A hot function can cross the JIT threshold while the single compiler
    // slot is occupied by another function or by baseline publication. Keep
    // that request durable and drain it after the current job releases the
    // slot instead of waiting for another user invocation.
    std::shared_ptr<std::atomic<bool>[]> jit_pending_;
    std::shared_ptr<std::shared_ptr<ComponentAsyncJitTicket>[]> jit_pending_tickets_;
    std::size_t invocation_count_ = 0;
    static constexpr std::uint64_t no_trace_resume_site = UINT64_MAX;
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
    // All generations in a replacement chain share this tiny forwarding slot.
    // Old admitted frames can send late checked-resume heat directly to the
    // newest live generation without pinning intermediate generations.
    mutable std::shared_ptr<AsyncContinuationFeedbackLineage> async_feedback_lineage_;
    // Catalog-wide changes invalidate all cursors. Function publication and
    // optimized feedback only invalidate cursors selecting that function.
    mutable std::atomic<std::uint64_t> publication_epoch_{1};
    std::shared_ptr<std::atomic<std::uint64_t>[]> function_tier_epochs_;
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
          diagnostic_owner_id_(next_diagnostic_owner_id_.fetch_add(1,std::memory_order_relaxed)),
          initializer_membership_(ComponentCandidateAllocator<std::uint8_t>{program_->candidate_memory_owner()}),
          retained_catalogs_(ComponentCandidateAllocator<std::shared_ptr<const ComponentBaselineCode>>{program_->candidate_memory_owner()}),
          retained_traces_(ComponentCandidateAllocator<std::shared_ptr<const ComponentTracePlan>>{program_->candidate_memory_owner()}),
          jit_tasks_(ComponentCandidateAllocator<BackgroundTask>{program_->candidate_memory_owner()}),
          jit_attempt_plans_(ComponentCandidateAllocator<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>>{program_->candidate_memory_owner()}),
          trace_tasks_(ComponentCandidateAllocator<BackgroundTask>{program_->candidate_memory_owner()}),
          trace_(trace), trace_context_(trace_context),
          retained_trace_async_site_counters_(ComponentCandidateAllocator<
              std::shared_ptr<SiteCounters>>{program_->candidate_memory_owner()}),
          invocation_count_(program_->functions().size()),
          async_feedback_lineage_(component_candidate_make_shared<AsyncContinuationFeedbackLineage>(
              program_->candidate_memory_owner())), aot_package_(aot_package) {
        initializer_membership_.resize(invocation_count_,0);
        for (const auto function : program_->source()->initializers_view()) {
            if (function < initializer_membership_.size()) initializer_membership_[function]=1;
        }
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
            function_tier_epochs_ = std::allocate_shared<std::atomic<std::uint64_t>[]>(
                ComponentCandidateAllocator<std::atomic<std::uint64_t>>{program_->candidate_memory_owner()},
                invocation_count_);
            trace_dispatch_ = std::allocate_shared<std::atomic<const ComponentTracePlan*>[]>(ComponentCandidateAllocator<std::atomic<const ComponentTracePlan*>>{program_->candidate_memory_owner()}, invocation_count_);
            invocations_ = std::allocate_shared<std::atomic<std::uint32_t>[]>(ComponentCandidateAllocator<std::atomic<std::uint32_t>>{program_->candidate_memory_owner()}, invocation_count_);
            work_remainders_ = std::allocate_shared<std::atomic<std::uint32_t>[]>(ComponentCandidateAllocator<std::atomic<std::uint32_t>>{program_->candidate_memory_owner()}, invocation_count_);
            trace_backedges_ = std::allocate_shared<std::atomic<std::uint32_t>[]>(ComponentCandidateAllocator<std::atomic<std::uint32_t>>{program_->candidate_memory_owner()}, invocation_count_);
            trace_async_continuations_ = std::allocate_shared<std::atomic<std::uint32_t>[]>(ComponentCandidateAllocator<std::atomic<std::uint32_t>>{program_->candidate_memory_owner()}, invocation_count_);
            trace_async_site_counters_ = std::allocate_shared<
                std::atomic<SiteCounters*>[]>(
                ComponentCandidateAllocator<std::atomic<SiteCounters*>>{
                    program_->candidate_memory_owner()}, invocation_count_);
            promotion_reported_ = std::allocate_shared<std::atomic<bool>[]>(ComponentCandidateAllocator<std::atomic<bool>>{program_->candidate_memory_owner()}, invocation_count_);
            jit_published_ = std::allocate_shared<std::atomic<bool>[]>(ComponentCandidateAllocator<std::atomic<bool>>{program_->candidate_memory_owner()}, invocation_count_);
            jit_published_plans_ = std::allocate_shared<std::atomic<const CheckedComponentProgram::FunctionPlan*>[]>(ComponentCandidateAllocator<std::atomic<const CheckedComponentProgram::FunctionPlan*>>{program_->candidate_memory_owner()}, invocation_count_);
            jit_scheduled_ = std::allocate_shared<std::atomic<bool>[]>(ComponentCandidateAllocator<std::atomic<bool>>{program_->candidate_memory_owner()}, invocation_count_);
            jit_pending_ = std::allocate_shared<std::atomic<bool>[]>(ComponentCandidateAllocator<std::atomic<bool>>{program_->candidate_memory_owner()}, invocation_count_);
            jit_pending_tickets_ = std::allocate_shared<std::shared_ptr<ComponentAsyncJitTicket>[]>(ComponentCandidateAllocator<std::shared_ptr<ComponentAsyncJitTicket>>{program_->candidate_memory_owner()}, invocation_count_);
            trace_pending_ = std::allocate_shared<std::atomic<bool>[]>(ComponentCandidateAllocator<std::atomic<bool>>{program_->candidate_memory_owner()}, invocation_count_);
            trace_pending_resume_sites_ = std::allocate_shared<std::atomic<std::uint64_t>[]>(
                ComponentCandidateAllocator<std::atomic<std::uint64_t>>{program_->candidate_memory_owner()}, invocation_count_);
            trace_scheduled_ = std::allocate_shared<std::atomic<bool>[]>(ComponentCandidateAllocator<std::atomic<bool>>{program_->candidate_memory_owner()}, invocation_count_);
            for (std::size_t index = 0; index < invocation_count_; ++index) {
                trace_dispatch_[index].store(nullptr, std::memory_order_relaxed);
                invocations_[index].store(0, std::memory_order_relaxed);
                work_remainders_[index].store(0, std::memory_order_relaxed);
                trace_backedges_[index].store(0, std::memory_order_relaxed);
                trace_async_continuations_[index].store(0, std::memory_order_relaxed);
                trace_async_site_counters_[index].store(nullptr, std::memory_order_relaxed);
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
            for (std::size_t index = 0; index < invocation_count_; ++index) {
                trace_pending_[index].store(false, std::memory_order_relaxed);
                trace_pending_resume_sites_[index].store(no_trace_resume_site, std::memory_order_relaxed);
            }
            for (std::size_t index = 0; index < invocation_count_; ++index)
                trace_scheduled_[index].store(false, std::memory_order_relaxed);
        }
    }

    void report(const char* phase, double duration_ms = 0.0) const noexcept {
        if (!trace_ || !phase) return;
        try {
            trace_(trace_context_, phase, duration_ms);
        } catch (...) {
            // Tier tracing is advisory; a failing sink must not terminate a
            // compiler worker or replace the checked execution fallback.
        }
    }
    void report_function(const char* phase, std::uint32_t function) const noexcept {
        if (!trace_ || !phase) return;
        const char* aggregate = nullptr;
        if (std::strcmp(phase, "cpp.component-tier.jit-published") == 0)
            aggregate = "cpp.component-tier.jit-published.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.jit-scheduled-to-published") == 0)
            aggregate = "cpp.component-tier.jit-scheduled-to-published.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.jit-feedback-threshold") == 0)
            aggregate = "cpp.component-tier.jit-feedback-threshold.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.optimized-feedback-threshold") == 0)
            aggregate = "cpp.component-tier.optimized-feedback-threshold.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.native-optimized-published") == 0)
            aggregate = "cpp.component-tier.native-optimized-published.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.native-promotion") == 0)
            aggregate = "cpp.component-tier.native-promotion.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.trace-published") == 0)
            aggregate = "cpp.component-tier.trace-published.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.trace-feedback-threshold") == 0)
            aggregate = "cpp.component-tier.trace-feedback-threshold.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.trace-backedge-threshold") == 0)
            aggregate = "cpp.component-tier.trace-backedge-threshold.function.total";
        else if (std::strcmp(phase, "cpp.component-tier.trace-async-resume-threshold") == 0 ||
                 std::strcmp(phase, "cpp.component-tier.trace-async-resume-site-threshold") == 0)
            aggregate = "cpp.component-tier.trace-async-resume-threshold.function.total";
        if (aggregate) trace_(trace_context_, aggregate, 0.0);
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
    void report_threshold_value(const char* phase, std::uint32_t threshold) const noexcept {
        if (!trace_ || !phase) return;
        try {
            std::string event = phase;
            event += ".value.";
            event += std::to_string(threshold);
            trace_(trace_context_, event.c_str(), 0.0);
        } catch (...) {
            // Diagnostics must not make optional tier publication fail.
        }
    }
    void report_trace_build_rejection(ComponentTracePlan::BuildStatus status) const noexcept {
        switch (status) {
            case ComponentTracePlan::BuildStatus::AsyncBody:
                report("cpp.component-tier.trace-build-rejected.async-body");
                break;
            case ComponentTracePlan::BuildStatus::NoBlocks:
                report("cpp.component-tier.trace-build-rejected.no-blocks");
                break;
            case ComponentTracePlan::BuildStatus::NoRegion:
                report("cpp.component-tier.trace-build-rejected.no-region");
                break;
            case ComponentTracePlan::BuildStatus::Unavailable:
                report("cpp.component-tier.trace-build-rejected.unavailable");
                break;
            case ComponentTracePlan::BuildStatus::Ready:
                break;
        }
    }
    static ComponentJitFailureCategory jit_failure_category(std::string_view error) noexcept {
        return component_jit_failure_category(error);
    }
    void report_jit_failure(std::uint32_t function, const std::string& error,
                            bool ticketless) const noexcept {
        const auto category = component_jit_failure_category_name(jit_failure_category(error));
        try {
            if (ticketless) report("cpp.component-tier.jit-ticketless-failed");
            std::string phase = "cpp.component-tier.jit-failed.";
            phase += category;
            report_function(phase.c_str(), function);
            phase += ".function.total";
            report(phase.c_str());
            report("cpp.component-tier.jit-failed.function.total");
        } catch (...) {
            // Failure diagnostics are advisory and cannot affect fallback.
        }
        if (jit_failure_category(error) == ComponentJitFailureCategory::Unknown) {
            try {
                constexpr char hex[] = "0123456789abcdef";
                constexpr std::size_t max_detail_bytes = 384;
                std::string detail = "cpp.component-tier.jit-failed.detail.";
                const auto count = std::min(error.size(), max_detail_bytes);
                detail.reserve(detail.size() + count * 2 + 1);
                for (std::size_t i = 0; i < count; ++i) {
                    const auto byte = static_cast<unsigned char>(error[i]);
                    detail.push_back(hex[byte >> 4]);
                    detail.push_back(hex[byte & 0x0f]);
                }
                if (count < error.size()) detail += "00";
                report(detail.c_str());
            } catch (...) {
                // Failure diagnostics are advisory and cannot affect fallback.
            }
        }
    }
    void report_native_baseline_failure(std::string_view error) const noexcept {
        const auto category = component_jit_failure_category_name(jit_failure_category(error));
        try {
            std::string phase = "cpp.component-tier.native-baseline-failed.";
            phase += category;
            report(phase.c_str());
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
    template<class Operation>
    void submit_background_task(const BackgroundTask& state, Operation&& operation) const {
        auto* pool = program_->compiler_pool();
        if (!pool) throw std::bad_alloc{};
        auto memory = program_->candidate_memory_owner();
        pool->submit_task([state, operation = std::forward<Operation>(operation)]() mutable {
            try { state->complete(operation()); }
            catch (...) { state->reject(std::current_exception()); }
        }, std::move(memory));
    }
    // Called only under the task's admission mutex. Keep running and terminal
    // tasks for lifetime/drain and no-profit suppression; reap only completed
    // retryable work. Never wait for a compiler on the invoking thread.
    static bool task_blocks_retry(BackgroundTask& task) noexcept {
        if (!task) return false;
        try {
            if (task->wait_for(std::chrono::seconds(0)) != std::future_status::ready ||
                task->get() != BackgroundResult::Retryable) return true;
            task = {};
            return false;
        } catch (...) { return true; }
    }

    static std::uint64_t pack_trace_resume_site(
        const ComponentTracePlan::HotAsyncResumeSite& site) noexcept {
        return (static_cast<std::uint64_t>(site.block_id) << 32) | site.first_instruction;
    }
    static ComponentTracePlan::HotAsyncResumeSite unpack_trace_resume_site(
        std::uint64_t packed) noexcept {
        return {static_cast<std::uint32_t>(packed >> 32), static_cast<std::uint32_t>(packed)};
    }
    bool ensure_async_site_counters(std::uint32_t function, std::size_t instruction_count,
                                    std::atomic<std::uint32_t>*& counters) const noexcept {
        counters = nullptr;
        if (function >= invocation_count_ || instruction_count == 0 || !trace_async_site_counters_)
            return false;
        auto* sites = trace_async_site_counters_[function].load(std::memory_order_acquire);
        try {
            if (!sites) {
                std::lock_guard lock(trace_async_site_mutex_);
                sites = trace_async_site_counters_[function].load(std::memory_order_relaxed);
                if (!sites) {
                    const auto& memory = program_->candidate_memory_owner();
                    auto owner = std::allocate_shared<SiteCounters>(
                        ComponentCandidateAllocator<SiteCounters>{memory}, instruction_count,
                        ComponentCandidateAllocator<SiteCounter>{memory});
                    sites = owner.get();
                    retained_trace_async_site_counters_.push_back(std::move(owner));
                    trace_async_site_counters_[function].store(sites, std::memory_order_release);
                }
            }
            if (sites->size() != instruction_count) return false;
            counters = sites->data();
            return true;
        } catch (...) {
            counters = nullptr;
            report("cpp.component-tier.trace-async-site-counters-unavailable");
            return false;
        }
    }

    void drain_pending_jit() const noexcept {
        if (!jit_pending_) return;
        std::uint32_t selected = UINT32_MAX;
        std::uint32_t selected_score = 0;
        for (std::uint32_t function = 0; function < invocation_count_; ++function) {
            if (!jit_pending_[function].load(std::memory_order_acquire)) continue;
            const bool retired = retired_.load(std::memory_order_acquire);
            const bool published = jit_published_plans_ && program_->is_current_function_plan(
                function, jit_published_plans_[function].load(std::memory_order_acquire));
            if (retired || published || !jit_candidate(function)) {
                std::shared_ptr<ComponentAsyncJitTicket> stale;
                {
                    std::lock_guard lock(jit_pending_mutex_);
                    if (jit_pending_[function].exchange(false, std::memory_order_acq_rel))
                        stale = std::move(jit_pending_tickets_[function]);
                }
                if (stale) {
                    if (retired) stale->mark_retired();
                    else stale->mark_superseded();
                }
                continue;
            }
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
        std::shared_ptr<ComponentAsyncJitTicket> ticket;
        {
            std::lock_guard lock(jit_pending_mutex_);
            if (!jit_pending_[selected].exchange(false, std::memory_order_acq_rel)) return;
            ticket = std::move(jit_pending_tickets_[selected]);
        }
        (void)schedule_jit(selected, std::move(ticket));
    }
    void drain_pending_trace(std::uint32_t skip_function = UINT32_MAX) const noexcept {
        if (retired_.load(std::memory_order_acquire) || !trace_pending_) return;
        // Scan each function once. An active retryable candidate is left
        // queued while later candidates still get a chance in this same
        // owner boundary; a busy slot stops the pass without recursion.
        for (std::uint32_t function = 0; function < invocation_count_; ++function) {
            if (function == skip_function ||
                !trace_pending_[function].exchange(false, std::memory_order_acq_rel))
                continue;
            if (has_trace(function) || !promotion_enabled_.load(std::memory_order_acquire)) {
                if (trace_pending_resume_sites_)
                    trace_pending_resume_sites_[function].store(no_trace_resume_site,
                        std::memory_order_release);
                continue;
            }
            const auto packed_site = trace_pending_resume_sites_
                ? trace_pending_resume_sites_[function].load(std::memory_order_acquire)
                : no_trace_resume_site;
            const auto hot_site = packed_site == no_trace_resume_site
                ? std::optional<ComponentTracePlan::HotAsyncResumeSite>{}
                : std::optional<ComponentTracePlan::HotAsyncResumeSite>{
                    unpack_trace_resume_site(packed_site)};
            const auto result = schedule_trace_result(function, hot_site);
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
                    active = static_cast<bool>(trace_tasks_[function]) &&
                        trace_tasks_[function]->wait_for(std::chrono::seconds(0)) != std::future_status::ready;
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
        if (baseline_task_ && !task_blocks_retry(baseline_task_))
            baseline_attempted_ = false;
    }
    bool baseline_can_retry() const noexcept {
        std::lock_guard lock(baseline_mutex_);
        if (retired_.load(std::memory_order_acquire)) return false;
        if (!baseline_attempted_) return true;
        if (baseline_task_) {
            try {
                if (baseline_task_->wait_for(std::chrono::seconds(0)) != std::future_status::ready ||
                    baseline_task_->get() == BackgroundResult::Retryable) return true;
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
    std::uint64_t function_tier_epoch(std::uint32_t function) const noexcept {
        return function_tier_epochs_[function].load(std::memory_order_acquire);
    }
    ComponentExecutionTiers(const ComponentExecutionTiers&) = delete;
    ComponentExecutionTiers& operator=(const ComponentExecutionTiers&) = delete;
    ~ComponentExecutionTiers() {
        // Futures capture this. Drain before counters, mutexes, checked input
        // and trace context become unavailable through member destruction.
        retire();
        // A hot-tier worker may reap a completed baseline task. Snapshot each
        // future under its admission mutex, then drain without that mutex.
        BackgroundTask task;
        {
            std::lock_guard lock(baseline_mutex_);
            task = baseline_task_;
        }
        if (task) task->wait();
        for (std::size_t function = 0; function < invocation_count_; ++function) {
            {
                std::lock_guard lock(jit_tasks_mutex_);
                task = jit_tasks_[function];
            }
            if (task) task->wait();
        }
        for (std::size_t function = 0; function < invocation_count_; ++function) {
            {
                std::lock_guard lock(trace_mutex_);
                task = trace_tasks_[function];
            }
            if (task) task->wait();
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
            const auto memory = program->candidate_memory_owner();
            if (memory) {
                void* storage = memory->allocate(sizeof(ComponentExecutionTiers), alignof(ComponentExecutionTiers));
                ComponentExecutionTiers* tiers = nullptr;
                try {
                    tiers = ::new (storage) ComponentExecutionTiers(std::move(program),
                        std::move(native_baseline), trace, trace_context, aot_package);
                } catch (...) {
                    memory->deallocate(storage, sizeof(ComponentExecutionTiers), alignof(ComponentExecutionTiers));
                    throw;
                }
                const auto destroy = [memory](const ComponentExecutionTiers* value) noexcept {
                    auto* mutable_value = const_cast<ComponentExecutionTiers*>(value);
                    std::destroy_at(mutable_value);
                    memory->deallocate(mutable_value, sizeof(ComponentExecutionTiers), alignof(ComponentExecutionTiers));
                };
                return std::shared_ptr<const ComponentExecutionTiers>(tiers, destroy,
                    ComponentCandidateAllocator<std::byte>{memory});
            }
            return std::shared_ptr<const ComponentExecutionTiers>(
                new ComponentExecutionTiers(std::move(program), std::move(native_baseline),
                                            trace, trace_context, aot_package));
        } catch (const std::bad_alloc&) {
            error = "execution tiers cannot allocate invocation counters";
            return {};
        }
    }

    const std::shared_ptr<const CheckedComponentProgram>& program() const noexcept { return program_; }
    std::uint64_t diagnostic_owner_id() const noexcept { return diagnostic_owner_id_; }
    // Candidate generations retain the exact checked function identities but
    // own their compiled artifacts and publication state. Carry logical heat
    // so a replacement owner does not relearn hot functions from zero; traces,
    // JIT plans, pending jobs, and code pointers remain candidate-local.
    bool inherit_generation_feedback(const ComponentExecutionTiers& previous,
        const CheckedOptimizedGeneration::ClosureMap& map) const noexcept {
        if (map.original() != previous.program_.get() || map.candidate() != program_.get() ||
            invocation_count_ != previous.invocation_count_ || aot_package_ != previous.aot_package_ ||
            !trace_async_continuations_ || !previous.trace_async_continuations_ ||
            !invocations_ || !previous.invocations_ || !work_remainders_ || !previous.work_remainders_ ||
            !trace_backedges_ || !previous.trace_backedges_)
            return false;
        if (!map.current()) return false;
        for (std::size_t function = 0; function < invocation_count_; ++function) {
            const auto& previous_binding = previous.program_->functions()[function];
            const auto& candidate_binding = program_->functions()[function];
            if (!previous_binding.owner || !candidate_binding.owner ||
                *previous_binding.owner != *candidate_binding.owner ||
                !previous_binding.certificate || !candidate_binding.certificate ||
                previous_binding.signature != candidate_binding.signature ||
                previous_binding.completion != candidate_binding.completion ||
                previous_binding.certificate->asynchronous != candidate_binding.certificate->asynchronous ||
                static_cast<bool>(previous_binding.closure_code) !=
                    static_cast<bool>(candidate_binding.closure_code))
                return false;

            invocations_[function].store(
                previous.invocations_[function].load(std::memory_order_relaxed),
                std::memory_order_relaxed);
            work_remainders_[function].store(
                previous.work_remainders_[function].load(std::memory_order_relaxed),
                std::memory_order_relaxed);
            trace_backedges_[function].store(
                previous.trace_backedges_[function].load(std::memory_order_relaxed),
                std::memory_order_relaxed);

            const auto observations = previous.trace_async_continuations_[function].load(
                std::memory_order_relaxed);
            if (observations != 0)
                trace_async_continuations_[function].store(
                    std::min(observations, trace_async_continuation_threshold - 1),
                    std::memory_order_relaxed);
            if (!previous.trace_async_site_counters_ || !trace_async_site_counters_ ||
                !program_->candidate_memory_owner()) continue;
            auto* previous_counters = previous.trace_async_site_counters_[function].load(
                std::memory_order_acquire);
            if (!previous_counters) continue;
            const auto old_plan = previous.program_->current_function_plan(
                static_cast<std::uint32_t>(function));
            const auto new_plan = program_->current_function_plan(static_cast<std::uint32_t>(function));
            if (!old_plan || !new_plan || !map.authorizes_function_plan(
                    *program_,static_cast<std::uint32_t>(function),new_plan.get()) ||
                !old_plan->body_owner || !new_plan->body_owner) continue;
            const auto& old_body = *old_plan->body_owner;
            const auto& new_body = *new_plan->body_owner;
            bool same_resume_sites = true;
            std::size_t old_suspend_count = 0;
            std::size_t new_suspend_count = 0;
            for (const auto& block : old_body.blocks) {
                if (block.terminator.kind != VJ_CPP_TERMINATOR_SUSPEND) continue;
                ++old_suspend_count;
                if (block.terminator.first_block >= old_plan->block_indices.size() ||
                    block.terminator.first_block >= new_plan->block_indices.size()) {
                    same_resume_sites = false;
                    break;
                }
                const auto old_resume_index = old_plan->block_indices[block.terminator.first_block];
                const auto new_resume_index = new_plan->block_indices[block.terminator.first_block];
                if (old_resume_index >= old_body.blocks.size() || new_resume_index >= new_body.blocks.size()) {
                    same_resume_sites = false;
                    break;
                }
                const auto& old_resume = old_body.blocks[old_resume_index];
                const auto& new_resume = new_body.blocks[new_resume_index];
                const auto new_suspend = std::find_if(new_body.blocks.begin(), new_body.blocks.end(),
                    [&](const auto& candidate) {
                        return candidate.id == block.id &&
                            candidate.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND &&
                            candidate.terminator.first_block == block.terminator.first_block;
                    });
                if (new_suspend == new_body.blocks.end() || old_resume.id != new_resume.id ||
                    old_resume.first_instruction != new_resume.first_instruction) {
                    same_resume_sites = false;
                    break;
                }
            }
            for (const auto& block : new_body.blocks)
                if (block.terminator.kind == VJ_CPP_TERMINATOR_SUSPEND) ++new_suspend_count;
            if (!same_resume_sites || old_suspend_count != new_suspend_count ||
                new_body.instructions.empty()) continue;
            std::atomic<std::uint32_t>* candidate_counters = nullptr;
            if (!ensure_async_site_counters(static_cast<std::uint32_t>(function),
                    new_body.instructions.size(), candidate_counters) || !candidate_counters)
                continue;
            for (const auto& block : old_body.blocks) {
                if (block.terminator.kind != VJ_CPP_TERMINATOR_SUSPEND ||
                    block.terminator.first_block >= old_plan->block_indices.size()) continue;
                const auto resume_index = old_plan->block_indices[block.terminator.first_block];
                if (resume_index >= old_body.blocks.size()) continue;
                const auto resume_instruction = old_body.blocks[resume_index].first_instruction;
                if (resume_instruction >= old_body.instructions.size() ||
                    resume_instruction >= new_body.instructions.size()) continue;
                if (resume_instruction >= previous_counters->size()) continue;
                const auto site_observations = (*previous_counters)[resume_instruction].load(
                    std::memory_order_relaxed);
                if (site_observations != 0)
                    candidate_counters[resume_instruction].store(
                        std::min(site_observations, trace_async_continuation_threshold - 1),
                        std::memory_order_relaxed);
            }
        }
        async_feedback_lineage_ = previous.async_feedback_lineage_;
        return true;
    }
    bool forward_async_continuation_feedback_to(
        const std::shared_ptr<const ComponentExecutionTiers>& successor,
        const CheckedOptimizedGeneration::ClosureMap& map) const noexcept {
        if (!successor || map.original() != program_.get() ||
            map.candidate() != successor->program_.get() ||
            invocation_count_ != successor->invocation_count_ || !successor->trace_async_continuations_ ||
            !map.current())
            return false;
        {
            std::lock_guard lock(async_feedback_lineage_->mutex);
            async_feedback_lineage_->latest = successor;
            async_feedback_lineage_->latest_owner_id.store(
                successor->diagnostic_owner_id(), std::memory_order_release);
        }
        return true;
    }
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
        if (!program_->function_matches_owner(function, identity)) {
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
            const bool installs_optimized_catalog = !aot_package_ &&
                !native_optimized_dispatch_.load(std::memory_order_acquire);
            if (installs_optimized_catalog) {
                native_optimized_owner_.store(catalog, std::memory_order_release);
                native_optimized_dispatch_.store(catalog, std::memory_order_release);
                report("cpp.component-tier.native-optimized-published");
                report_function("cpp.component-tier.native-optimized-published", function);
            }
            jit_published_plans_[function].store(version_plan, std::memory_order_release);
            jit_published_[function].store(true, std::memory_order_release);
            function_tier_epochs_[function].fetch_add(1, std::memory_order_acq_rel);
            if (installs_optimized_catalog)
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

    void queue_pending_jit(std::uint32_t function,
            std::shared_ptr<ComponentAsyncJitTicket> ticket) const noexcept {
        if (!jit_pending_ || function >= invocation_count_) {
            if (ticket) ticket->mark_superseded();
            return;
        }
        // Ticketless visits carry no per-request state. Atomically publishing
        // the pending bit coalesces them without taking the ticket mutex; the
        // exchange also orders this visit against a concurrent pending drain.
        if (!ticket) {
            (void)jit_pending_[function].exchange(true, std::memory_order_acq_rel);
            return;
        }
        std::lock_guard lock(jit_pending_mutex_);
        auto& pending = jit_pending_tickets_[function];
        if (pending) ticket->mark_superseded();
        else pending = std::move(ticket);
        jit_pending_[function].store(true, std::memory_order_release);
    }

    // JIT promotion is feedback-driven background work. Reaching the hot
    // threshold must not turn the first hot request into a synchronous
    // compiler pause; callers continue on the interpreter or baseline until
    // this immutable catalog is published.
    bool schedule_jit(std::uint32_t function,
            std::shared_ptr<ComponentAsyncJitTicket> ticket = {},
            const CheckedComponentProgram::FunctionPlan* pinned = nullptr) const noexcept {
        if (retired_.load(std::memory_order_acquire)) {
            if (ticket) ticket->mark_retired();
            return false;
        }
        if (function >= invocation_count_ || !jit_published_) {
            if (ticket) ticket->mark_superseded();
            return false;
        }
        if (!ticket && pinned &&
            jit_published_plans_[function].load(std::memory_order_acquire) == pinned &&
            program_->matches_published_function_plan(function, *pinned)) return true;
        // Scheduler turns can revisit a hot function while its JIT task is
        // still running. Preserve one retry for a newer plan without loading
        // the shared plan pointer on every turn.
        if (!ticket && jit_scheduled_ &&
            jit_scheduled_[function].load(std::memory_order_acquire)) {
            queue_pending_jit(function, {});
            return false;
        }
        auto requested = program_->current_function_plan(function);
        if (requested && jit_published_plans_[function].load(std::memory_order_acquire) == requested.get()) {
            if (ticket) ticket->mark_superseded();
            return true;
        }
        if (jit_scheduled_ && jit_scheduled_[function].load(std::memory_order_acquire)) {
            queue_pending_jit(function, std::move(ticket));
            return false;
        }
        std::lock_guard lock(jit_tasks_mutex_);
        requested = program_->current_function_plan(function);
        if (requested && jit_published_plans_[function].load(std::memory_order_acquire) == requested.get()) {
            if (ticket) ticket->mark_superseded();
            return true;
        }
        auto& task = jit_tasks_[function];
        if (task) {
            try {
                if (task->wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                    queue_pending_jit(function, std::move(ticket));
                    return false;
                }
                if (task->get() != BackgroundResult::Retryable &&
                    jit_attempt_plans_[function].get() == requested.get()) {
                    if (ticket) ticket->mark_superseded();
                    return false;
                }
                task = {};
            } catch (...) {
                if (ticket) ticket->mark_superseded();
                return false;
            }
        }
        if (!reserve_background_job()) {
            queue_pending_jit(function, std::move(ticket));
            return false;
        }
        if (jit_scheduled_ && jit_scheduled_[function].exchange(true, std::memory_order_acq_rel)) {
            release_background_job();
            queue_pending_jit(function, std::move(ticket));
            return false;
        }
        try {
            jit_attempt_plans_[function] = requested;
            const auto queued_at = std::chrono::steady_clock::now();
            auto task_ticket = ticket;
            auto state = component_candidate_make_shared<BackgroundTaskState>(
                program_->candidate_memory_owner());
            jit_tasks_[function] = state;
            auto operation = [this, function, queued_at, requested,
                              task_ticket=std::move(task_ticket)]() mutable {
                auto outcome = BackgroundResult::Settled;
                report("cpp.component-tier.jit-task-attempt");
                if (task_ticket) task_ticket->mark_running();
                else report("cpp.component-tier.jit-ticketless-attempt");
                std::chrono::steady_clock::time_point compile_started{};
                const auto report_failed_compile_duration = [&]() noexcept {
                    if (compile_started == std::chrono::steady_clock::time_point{}) return;
                    const auto elapsed = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - compile_started).count();
                    report("cpp.component-tier.jit-compile-failed-duration", elapsed);
                    compile_started = {};
                };
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        if (task_ticket) task_ticket->mark_retired();
                        else report("cpp.component-tier.jit-ticketless-retired");
                        report("cpp.component-tier.jit-task-retired");
                        release_background_job();
                        return BackgroundResult::Settled;
                    }
                    compile_started = std::chrono::steady_clock::now();
                    const auto queue_delay = std::chrono::duration<double, std::milli>(
                        compile_started - queued_at).count();
                    report("cpp.component-tier.jit-queue-delay", queue_delay);
                    if (task_ticket && task_ticket->request_attributed)
                        report("cpp.component-tier.jit-request-ticket");
                    // Private compilation and checked retirement publication
                    // upgrade the existing catalog; no second memory owner.
                    std::lock_guard catalog_guard(jit_mutex_);
                    std::string compile_error;
                    const bool admitted = prepare_native_baseline(compile_error);
                    if (!admitted && baseline_can_retry()) outcome = BackgroundResult::Retryable;
                    const auto catalog = native_baseline();
                    const bool compiled = admitted && catalog && catalog->ensure_compiled(function,compile_error);
                    auto version = compiled ? catalog->prepare_version(function,compile_error) : nullptr;
                    if (!version && (compile_error == "allocation" ||
                        compile_error == CheckedComponentProgram::optional_body_deferred))
                        outcome = BackgroundResult::Retryable;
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
                    bool publication_retryable = false;
                    if (version && !retired_.load(std::memory_order_acquire) &&
                        catalog->publish_version(function,version,&publication_retryable)) {
                        // The JIT version is the ordinary package's
                        // optimizing version. Publish the same immutable
                        // catalog as the optimized tier so source/program
                        // lanes can select it after feedback crosses the
                        // optimization boundary; no second runtime or value
                        // owner is introduced.
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - compile_started).count();
                        report("cpp.component-tier.jit-compile-duration", elapsed);
                        const bool changes_optimized_catalog = !aot_package_ &&
                            native_optimized_dispatch_.load(std::memory_order_acquire) != catalog;
                        if (!aot_package_) {
                            native_optimized_owner_.store(catalog, std::memory_order_release);
                            native_optimized_dispatch_.store(catalog, std::memory_order_release);
                            report("cpp.component-tier.native-optimized-published", elapsed);
                            report_function("cpp.component-tier.native-optimized-published", function);
                        }
                        jit_published_plans_[function].store(version_plan, std::memory_order_release);
                        jit_published_[function].store(true, std::memory_order_release);
                        function_tier_epochs_[function].fetch_add(1, std::memory_order_acq_rel);
                        if (changes_optimized_catalog)
                            publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
                        const auto published_at = std::chrono::steady_clock::now();
                        const auto schedule_to_published = std::chrono::duration<double, std::milli>(
                            published_at - queued_at).count();
                        report("cpp.component-tier.jit-published", elapsed);
                        report_function("cpp.component-tier.jit-published", function);
                        report("cpp.component-tier.jit-scheduled-to-published", schedule_to_published);
                        report_function("cpp.component-tier.jit-scheduled-to-published", function);
                        if (task_ticket) task_ticket->mark_published();
                        else report("cpp.component-tier.jit-ticketless-published");
                    } else {
                        if (publication_retryable) {
                            outcome = BackgroundResult::Retryable;
                            compile_error = "allocation";
                        }
                        if (version && !program_->is_current_function_plan(function, version_plan))
                            outcome = BackgroundResult::Retryable;
                        report_failed_compile_duration();
                        report("cpp.component-tier.jit-failed");
                        report_jit_failure(function, compile_error, !task_ticket);
                        if (task_ticket) task_ticket->mark_failure(
                            jit_failure_category(compile_error), outcome == BackgroundResult::Retryable);
                    }
                } catch (const std::bad_alloc&) {
                    outcome = BackgroundResult::Retryable;
                    report_failed_compile_duration();
                    report("cpp.component-tier.jit-failed");
                    report_jit_failure(function, "allocation", !task_ticket);
                    if (task_ticket) task_ticket->mark_failure(ComponentJitFailureCategory::Allocation, true);
                } catch (const std::exception& compile_error) {
                    report_failed_compile_duration();
                    report("cpp.component-tier.jit-failed");
                    const auto& detail = compile_error.what();
                    report_jit_failure(function, detail, !task_ticket);
                    if (task_ticket) task_ticket->mark_failure(jit_failure_category(detail), false);
                } catch (...) {
                    report_failed_compile_duration();
                    report("cpp.component-tier.jit-failed");
                    report("cpp.component-tier.jit-failed.non-standard-exception");
                    report_jit_failure(function, "non-standard exception", !task_ticket);
                    if (task_ticket) task_ticket->mark_failure(ComponentJitFailureCategory::Unknown, false);
                }
                if (jit_scheduled_)
                    jit_scheduled_[function].store(false, std::memory_order_release);
                release_background_job();
                drain_pending_jit();
                drain_pending_trace();
                return outcome;
            };
            submit_background_task(state, std::move(operation));
            return false;
        } catch (...) {
            report("cpp.component-tier.jit-submit-failed");
            if (ticket) ticket->mark_failure(ComponentJitFailureCategory::Submission, false);
            else report("cpp.component-tier.jit-ticketless-submit-failed");
            jit_tasks_[function].reset();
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
            if (retained_traces_.size() == retained_traces_.capacity())
                retained_traces_.reserve(retained_traces_.empty() ? 1 : retained_traces_.size() * 2);
            if (!catalog->publish_version(function,std::move(version))) {
                error="trace version differs from its native catalog"; return false;
            }
            const auto* published_trace = trace.get();
            retained_traces_.push_back(std::move(trace));
            trace_dispatch_[function].store(published_trace, std::memory_order_release);
            function_tier_epochs_[function].fetch_add(1, std::memory_order_acq_rel);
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
        if (baseline_attempted_) {
            error = "native baseline was not published after an attempt";
            return false;
        }
        baseline_attempted_ = true;
        try {
            auto baseline = ComponentBaselineCode::compile(program_, error, trace_, trace_context_);
            if (!baseline) {
                report("cpp.component-tier.native-baseline-failed");
                report_native_baseline_failure(error);
                return false;
            }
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
            report("cpp.component-tier.native-baseline-failed");
            report_native_baseline_failure(error);
        } catch (const std::exception& exception) {
            error = exception.what();
            report("cpp.component-tier.native-baseline-failed");
            report_native_baseline_failure(error);
        } catch (...) {
            error = "component native baseline preparation failed";
            report("cpp.component-tier.native-baseline-failed");
            report_native_baseline_failure(error);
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
        if (baseline_task_ || baseline_attempted_) return false;
        if (!reserve_background_job()) return false;
        baseline_attempted_ = true;
        try {
            auto state = component_candidate_make_shared<BackgroundTaskState>(
                program_->candidate_memory_owner());
            baseline_task_ = state;
            auto operation = [this] {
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
                        report_native_baseline_failure(baseline ? "retired owner" : compile_error);
                    }
                } catch (const std::bad_alloc&) {
                    outcome = BackgroundResult::Retryable;
                    report("cpp.component-tier.native-baseline-failed");
                    report_native_baseline_failure("allocation");
                } catch (const std::exception& exception) {
                    report("cpp.component-tier.native-baseline-failed");
                    report_native_baseline_failure(exception.what());
                } catch (...) {
                    // Baseline publication is optional; the typed-slot tier
                    // remains the correctness fallback.
                    report("cpp.component-tier.native-baseline-failed");
                    report_native_baseline_failure("unknown");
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
            };
            submit_background_task(state, std::move(operation));
            return false;
        } catch (...) {
            baseline_task_.reset();
            baseline_attempted_ = false;
            release_background_job();
            return false;
        }
    }

    // Trace construction is optional hot-tier work. Never run it on the
    // request or scheduler thread after feedback crosses the threshold; the
    // typed-slot interpreter and any published baseline remain valid while
    // this immutable plan is built and atomically installed.
    TraceScheduleResult schedule_trace_result(std::uint32_t function,
        std::optional<ComponentTracePlan::HotAsyncResumeSite> hot_async_resume = {}) const noexcept {
        report("cpp.component-tier.trace-schedule-attempt");
        const auto finish = [this](TraceScheduleResult result) noexcept {
            switch (result) {
                case TraceScheduleResult::Rejected:
                    report("cpp.component-tier.trace-schedule-rejected");
                    break;
                case TraceScheduleResult::Busy:
                    report("cpp.component-tier.trace-schedule-busy");
                    break;
                case TraceScheduleResult::Submitted:
                    report("cpp.component-tier.trace-schedule-submitted");
                    break;
                case TraceScheduleResult::Existing:
                    report("cpp.component-tier.trace-schedule-existing");
                    break;
            }
            return result;
        };
        if (retired_.load(std::memory_order_acquire)) return finish(TraceScheduleResult::Rejected);
        if (function >= invocation_count_) return finish(TraceScheduleResult::Rejected);
        const auto minimum_region_instructions = hot_async_resume
            ? ComponentTracePlan::minimum_async_resume_region_instructions
            : ComponentTracePlan::minimum_region_instructions;
        if (trace_scheduled_) trace_scheduled_[function].store(true, std::memory_order_release);
        if (has_trace(function)) return finish(TraceScheduleResult::Existing);
        std::unique_lock lock(trace_mutex_);
        if (has_trace(function))
            return finish(TraceScheduleResult::Existing);
        auto& previous_task = trace_tasks_[function];
        if (previous_task) {
            if (previous_task->wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
                if (hot_async_resume) {
                    if (trace_pending_resume_sites_)
                        trace_pending_resume_sites_[function].store(
                            pack_trace_resume_site(*hot_async_resume), std::memory_order_release);
                    if (trace_pending_)
                        trace_pending_[function].store(true, std::memory_order_release);
                    return finish(TraceScheduleResult::Busy);
                }
                return finish(TraceScheduleResult::Rejected);
            }
            BackgroundResult previous_result = BackgroundResult::Settled;
            try {
                previous_result = previous_task->get();
            } catch (...) {
                return finish(TraceScheduleResult::Rejected);
            }
            const bool site_specific_retry = hot_async_resume &&
                previous_result == BackgroundResult::NoRegion;
            if (previous_result != BackgroundResult::Retryable && !site_specific_retry)
                return finish(TraceScheduleResult::Rejected);
            previous_task.reset();
        }
        if (!reserve_background_job()) {
            if (hot_async_resume && trace_pending_resume_sites_)
                trace_pending_resume_sites_[function].store(
                    pack_trace_resume_site(*hot_async_resume), std::memory_order_release);
            if (trace_pending_) trace_pending_[function].store(true, std::memory_order_release);
            // The worker may have completed its drain just before the pending
            // bit became visible. Re-run the drain only after releasing this
            // mutex, closing that publication/slot-release window.
            lock.unlock();
            if (background_jobs_.load(std::memory_order_acquire) == 0)
                drain_pending_trace();
            return finish(TraceScheduleResult::Busy);
        }
        if (trace_pending_) trace_pending_[function].store(false, std::memory_order_release);
        if (trace_pending_resume_sites_)
            trace_pending_resume_sites_[function].store(no_trace_resume_site, std::memory_order_release);
        BackgroundTask state;
        try {
            state = component_candidate_make_shared<BackgroundTaskState>(
                program_->candidate_memory_owner());
            trace_tasks_[function] = state;
            auto operation = [this, function, hot_async_resume, minimum_region_instructions] {
                auto outcome = BackgroundResult::Settled;
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        report("cpp.component-tier.trace-compile-cancelled");
                        release_background_job();
                        return BackgroundResult::Settled;
                    }
                    bool compile_published = false;
                    bool compile_cancelled = false;
                    const auto started = std::chrono::steady_clock::now();
                    std::string build_error;
                    ComponentTracePlan::BuildStatus status;
                    ComponentTracePlan::RegionDiagnostic region_diagnostic;
                    auto plan = ComponentTracePlan::build(
                        program_, function, build_error, &status, minimum_region_instructions,
                        hot_async_resume ? &*hot_async_resume : nullptr,
                        (hot_async_resume || trace_) ? &region_diagnostic : nullptr);
                    if (!plan && hot_async_resume &&
                        status == ComponentTracePlan::BuildStatus::NoRegion &&
                        region_diagnostic.longest_safe_run >= ComponentTracePlan::minimum_region_instructions) {
                        plan = ComponentTracePlan::build(
                            program_, function, build_error, &status,
                            ComponentTracePlan::minimum_region_instructions, nullptr,
                            trace_ ? &region_diagnostic : nullptr);
                    }
                    report("cpp.component-trace.plan-built",
                           std::chrono::duration<double, std::milli>(
                               std::chrono::steady_clock::now() - started).count());
                    if (!plan) {
                        if (build_error == CheckedComponentProgram::optional_body_deferred)
                            outcome = BackgroundResult::Retryable;
                        report_function(ComponentTracePlan::rejection_phase(status), function);
                        report_trace_build_rejection(status);
                        if (status == ComponentTracePlan::BuildStatus::NoRegion) {
                            report_threshold_value("cpp.component-tier.trace-longest-safe-run",
                                region_diagnostic.longest_safe_run);
                            if (hot_async_resume)
                                report_threshold_value("cpp.component-tier.trace-longest-resume-run",
                                    region_diagnostic.longest_resume_run);
                            outcome = BackgroundResult::NoRegion;
                        }
                    }
                    const bool admitted=plan && prepare_native_baseline(build_error);
                    if(plan && !admitted)report_function("cpp.component-tier.trace-baseline-unavailable",function);
                    if (plan && !admitted && baseline_can_retry()) outcome = BackgroundResult::Retryable;
                    const auto catalog=native_baseline();
                    auto version=admitted && catalog && catalog->ensure_compiled(function,build_error)
                        ? catalog->prepare_version(function,build_error,plan) : nullptr;
                    if (!version && build_error == "allocation") outcome = BackgroundResult::Retryable;
                    if(admitted && !version)report_function("cpp.component-tier.trace-code-unavailable",function);
                    std::lock_guard publication_lock(publication_mutex_);
                    if (version && !retired_.load(std::memory_order_acquire) &&
                        retained_traces_.size() == retained_traces_.capacity())
                        retained_traces_.reserve(retained_traces_.empty() ? 1 : retained_traces_.size() * 2);
                    bool publication_retryable = false;
                    if (version && !retired_.load(std::memory_order_acquire) &&
                        catalog->publish_version(function,std::move(version),&publication_retryable)) {
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - started).count();
                        const auto* published_trace = plan.get();
                        retained_traces_.push_back(std::move(plan));
                        trace_dispatch_[function].store(published_trace, std::memory_order_release);
                        function_tier_epochs_[function].fetch_add(1, std::memory_order_acq_rel);
                        report("cpp.component-tier.trace-published", elapsed);
                        report_function("cpp.component-tier.trace-published", function);
                        compile_published = true;
                    } else if (retired_.load(std::memory_order_acquire)) {
                        compile_cancelled = true;
                    } else if (publication_retryable) {
                        outcome = BackgroundResult::Retryable;
                    }
                    if (compile_published)
                        report("cpp.component-tier.trace-compile-published");
                    else if (compile_cancelled)
                        report("cpp.component-tier.trace-compile-cancelled");
                    else if (outcome == BackgroundResult::Retryable)
                        report("cpp.component-tier.trace-compile-retryable");
                    else if (outcome == BackgroundResult::NoRegion)
                        report("cpp.component-tier.trace-compile-no-region");
                    else
                        report("cpp.component-tier.trace-compile-rejected");
                } catch (const std::bad_alloc&) {
                    outcome = BackgroundResult::Retryable;
                    report("cpp.component-tier.trace-compile-retryable");
                } catch (...) {
                    // A failed optional trace leaves the interpreter and
                    // native tiers as the valid execution owners.
                    report("cpp.component-tier.trace-compile-rejected");
                }
                release_background_job();
                drain_pending_jit();
                drain_pending_trace(outcome == BackgroundResult::NoRegion ? function : UINT32_MAX);
                return outcome;
            };
            auto* pool = program_->compiler_pool();
            if (!pool) throw std::bad_alloc{};
            auto memory = program_->candidate_memory_owner();
            // The pending task reserves this function while the pool owns
            // queue admission. Do not hold the trace mutex across that handoff.
            lock.unlock();
            pool->submit_task([state, operation = std::move(operation), this, function,
                               hot_async_resume]() mutable {
                try {
                    const auto outcome = operation();
                    state->complete(outcome);
                    if (outcome == BackgroundResult::NoRegion && trace_pending_ &&
                        trace_pending_[function].load(std::memory_order_acquire))
                        drain_pending_trace();
                    if (outcome == BackgroundResult::Retryable) {
                        if (hot_async_resume && trace_pending_resume_sites_)
                            trace_pending_resume_sites_[function].store(
                                pack_trace_resume_site(*hot_async_resume), std::memory_order_release);
                        if (trace_pending_) trace_pending_[function].store(true, std::memory_order_release);
                        if (trace_scheduled_)
                            trace_scheduled_[function].store(false, std::memory_order_release);
                    }
                } catch (...) {
                    state->reject(std::current_exception());
                }
            }, std::move(memory));
            return finish(TraceScheduleResult::Submitted);
        } catch (...) {
            if (!lock.owns_lock()) lock.lock();
            trace_tasks_[function].reset();
            if (state) state->reject(std::current_exception());
            if (hot_async_resume && trace_pending_resume_sites_)
                trace_pending_resume_sites_[function].store(
                    pack_trace_resume_site(*hot_async_resume), std::memory_order_release);
            if (trace_pending_) trace_pending_[function].store(true, std::memory_order_release);
            if (trace_scheduled_) trace_scheduled_[function].store(false, std::memory_order_release);
            lock.unlock();
            release_background_job();
            // Keep the request durable for the next owner boundary. Do not
            // drain recursively from an allocation failure: repeated async
            // creation failures must not form an unbounded retry chain.
            return finish(TraceScheduleResult::Rejected);
        }
    }

    bool schedule_trace(std::uint32_t function,
        std::optional<ComponentTracePlan::HotAsyncResumeSite> hot_async_resume = {}) const noexcept {
        if (function < invocation_count_ && trace_scheduled_) {
            if (has_trace(function)) return true;
            if (trace_scheduled_[function].load(std::memory_order_acquire) && !hot_async_resume)
                return false;
            if (trace_scheduled_[function].exchange(true, std::memory_order_acq_rel))
                return hot_async_resume
                    ? schedule_trace_result(function, hot_async_resume) == TraceScheduleResult::Existing
                    : has_trace(function);
        }
        return schedule_trace_result(function, hot_async_resume) == TraceScheduleResult::Existing;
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
        if (jit_pending_) {
            std::lock_guard pending_lock(jit_pending_mutex_);
            for (std::size_t function = 0; function < invocation_count_; ++function) {
                jit_pending_[function].store(false, std::memory_order_release);
                auto ticket = std::move(jit_pending_tickets_[function]);
                if (ticket) ticket->mark_retired();
            }
        }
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
        if (!promotion_enabled_.exchange(true, std::memory_order_acq_rel)) {
            publication_epoch_.fetch_add(1, std::memory_order_acq_rel);
            report("cpp.component-tier.promotion-enabled");
        }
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
    std::uint32_t record_feedback(std::uint32_t function, std::uint64_t samples,
                                  PromotionEventRecorder recorder = nullptr,
                                  void* recorder_context = nullptr) const noexcept {
        auto& count = invocations_[function];
        auto previous = count.load(std::memory_order_relaxed);
        std::uint32_t next;
        while (previous < trace_promotion_threshold) {
            // Feedback is deliberately saturating. Once a function has
            // crossed the trace boundary, later work must remain hot without
            // wrapping the counter when `trace_promotion_threshold -
            // previous` would underflow.
            const auto room = static_cast<std::uint64_t>(trace_promotion_threshold - previous);
            next = previous + static_cast<std::uint32_t>(std::min(samples, room));
            if (count.compare_exchange_weak(previous, next,
                    std::memory_order_relaxed, std::memory_order_relaxed)) break;
        }
        // Saturated feedback can no longer change admission or tier selection.
        // Avoid issuing a same-value atomic CAS on every later activation.
        if (previous >= trace_promotion_threshold) return previous;
        if (previous < native_promotion_threshold && next >= native_promotion_threshold &&
            promotion_reported_ &&
            !promotion_reported_[function].exchange(true, std::memory_order_acq_rel)) {
            if (recorder) (void)recorder(recorder_context, ComponentTierPromotionEvent::NativePromotion, function);
            if (trace_) {
                report("cpp.component-tier.native-promotion");
                report_function("cpp.component-tier.native-promotion", function);
            }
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
            auto ticket = recorder ? recorder(recorder_context,
                ComponentTierPromotionEvent::JitFeedbackThreshold, function) :
                std::shared_ptr<ComponentAsyncJitTicket>{};
            report("cpp.component-tier.jit-feedback-threshold");
            report_function("cpp.component-tier.jit-feedback-threshold", function);
            (void)schedule_jit(function, std::move(ticket));
        }
        // The feedback counter is the durable promotion boundary for trace
        // specialization as well. Trigger compilation at the crossing so a
        // long-lived activation does not need another scheduler quantum to
        // discover that it is hot; execution remains on checked/native code
        // until the immutable trace publishes.
        if (previous < trace_promotion_threshold && next >= trace_promotion_threshold) {
            if (recorder) (void)recorder(recorder_context, ComponentTierPromotionEvent::TraceFeedbackThreshold, function);
            report("cpp.component-tier.trace-feedback-threshold");
            report_threshold_value("cpp.component-tier.trace-feedback-threshold",
                                   trace_promotion_threshold);
            report_function("cpp.component-tier.trace-feedback-threshold", function);
            (void)schedule_trace(function);
        }
        if (previous < optimized_promotion_threshold && next >= optimized_promotion_threshold) {
            if (recorder) (void)recorder(recorder_context, ComponentTierPromotionEvent::OptimizedFeedbackThreshold, function);
            report("cpp.component-tier.optimized-feedback-threshold");
            report_function("cpp.component-tier.optimized-feedback-threshold", function);
            if(!aot_package_)optimized_generation_hot_.store(true,std::memory_order_release);
            function_tier_epochs_[function].fetch_add(1, std::memory_order_acq_rel);
        }
        return previous;
    }

public:
    // Do not compile, record feedback, or enable JIT/trace here. The admitted
    // initializer may use only the existing baseline owner, whose ordinary
    // checked cursor, effect, root, cancellation, and handoff contracts apply.
    [[nodiscard]] bool published_initializer_baseline(std::uint32_t function,
            const CheckedFunctionTables& body) const noexcept {
        if (retired_.load(std::memory_order_acquire) ||
            promotion_enabled_.load(std::memory_order_acquire) ||
            function >= initializer_membership_.size() || !initializer_membership_[function] ||
            !native_baseline_dispatch_.load(std::memory_order_acquire)) return false;
        // Admit literal-to-global initializers only. String allocation uses
        // the existing bounded operation helper and hands off to checked
        // execution when allocation cannot complete under the native borrow.
        // Reads, host effects and control flow remain on checked execution.
        if (body.instructions.size()!=2 || body.blocks.size()!=1 ||
            body.blocks[0].first_instruction!=0 || body.blocks[0].instruction_count!=2 ||
            body.blocks[0].terminator.kind!=VJ_CPP_TERMINATOR_RETURN ||
            body.blocks[0].terminator.result_type!=VJ_CPP_SCALAR_VOID) return false;
        const auto& literal=body.instructions[0];
        const auto& store=body.instructions[1];
        const bool integer=literal.opcode==VJ_CPP_OPCODE_INT_CONSTANT &&
            literal.result_type==VJ_CPP_SCALAR_INT;
        const bool string=literal.opcode==VJ_CPP_OPCODE_STRING_CONSTANT &&
            literal.result_type==VJ_CPP_SCALAR_STRING;
        return (integer || string) && store.opcode==VJ_CPP_OPCODE_STORE_GLOBAL &&
            store.result_type==literal.result_type && store.left==literal.result;
    }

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
                                       bool allow_published_cold = false,
                                       PromotionEventRecorder recorder = nullptr,
                                       void* recorder_context = nullptr) const noexcept {
        if (!accepts_feedback(function)) return false;
        const auto previous = record_feedback(function, 1, recorder, recorder_context);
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
                           bool entry_already_sampled = false,
                           PromotionEventRecorder recorder = nullptr,
                           void* recorder_context = nullptr) const noexcept {
        if (!budget || !accepts_feedback(function) || !work_remainders_) return;
        auto& remainder = work_remainders_[function];
        auto previous = remainder.load(std::memory_order_relaxed);
        std::uint32_t total;
        do {
            total = previous + static_cast<std::uint32_t>(budget % work_feedback_quantum);
        } while (!remainder.compare_exchange_weak(previous, total % work_feedback_quantum,
                     std::memory_order_relaxed, std::memory_order_relaxed));
        const auto samples = budget / work_feedback_quantum + total / work_feedback_quantum;
        if (samples) (void)record_feedback(function, samples, recorder, recorder_context);
        else if (!entry_already_sampled) (void)record_feedback(function, 1, recorder, recorder_context);
    }

private:
    // These counters are only queried against their admission thresholds. A
    // successful crossing is the only state change that can affect tiering;
    // keeping the threshold value avoids an atomic read-modify-write on every
    // later loop edge or async resume.
    static bool increment_until_threshold(std::atomic<std::uint32_t>& counter,
                                          std::uint32_t threshold) noexcept {
        auto observed = counter.load(std::memory_order_relaxed);
        while (observed < threshold) {
            const auto next = observed + 1;
            if (counter.compare_exchange_weak(observed, next,
                    std::memory_order_relaxed, std::memory_order_relaxed))
                return next == threshold;
        }
        return false;
    }

public:
    // Backedge feedback is advisory optimization data only. The trace builder
    // still proves the immutable checked region before publication, and every
    // failed or retired candidate falls back to checked execution.
    void observe_backedge(std::uint32_t function, PromotionEventRecorder recorder = nullptr,
                          void* recorder_context = nullptr) const noexcept {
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
            (void)record_feedback(function, 1, recorder, recorder_context);
        if (increment_until_threshold(trace_backedges_[function], trace_backedge_threshold)) {
            if (recorder) (void)recorder(recorder_context, ComponentTierPromotionEvent::TraceBackedgeThreshold, function);
            report("cpp.component-tier.trace-backedge-threshold");
            report_threshold_value("cpp.component-tier.trace-backedge-threshold",
                                   trace_backedge_threshold);
            report_function("cpp.component-tier.trace-backedge-threshold", function);
            (void)schedule_trace(function);
        }
    }

    // An async await-resume is a checked continuation boundary rather than a
    // scalar CFG branch. It is still durable hot-work feedback: the trace
    // builder must prove the immutable region before publication, and all
    // execution remains on checked/native fallback until then.
    void observe_async_continuation(std::uint32_t function,
                                    PromotionEventRecorder recorder = nullptr,
                                    void* recorder_context = nullptr) const noexcept {
        // Existing scheduler slots pin this checked generation across
        // candidate publication, so their continuations may still execute
        // here. Keep local heat for those frames and also forward it so new
        // jobs can promote in the latest generation.
        if (accepts_feedback(function) && trace_async_continuations_ &&
            increment_until_threshold(trace_async_continuations_[function],
                                      trace_async_continuation_threshold)) {
            if (recorder) (void)recorder(recorder_context,
                ComponentTierPromotionEvent::TraceAsyncResumeThreshold, function);
            report("cpp.component-tier.trace-async-resume-threshold");
            report_threshold_value("cpp.component-tier.trace-async-resume-threshold",
                                   trace_async_continuation_threshold);
            report_function("cpp.component-tier.trace-async-resume-threshold", function);
            (void)schedule_trace(function);
        }
        if (async_feedback_lineage_) {
            const auto latest_owner_id = async_feedback_lineage_->latest_owner_id.load(
                std::memory_order_acquire);
            if (latest_owner_id != 0 && latest_owner_id != diagnostic_owner_id_) {
                std::shared_ptr<const ComponentExecutionTiers> latest;
                {
                    std::lock_guard lock(async_feedback_lineage_->mutex);
                    latest = async_feedback_lineage_->latest.lock();
                }
                if (latest) {
                    latest->observe_async_continuation(function, recorder, recorder_context);
                    return;
                }
            }
        }
    }

    void observe_async_continuation(std::uint32_t function, std::uint32_t resume_block,
                                    std::uint32_t await_result_instruction,
                                    std::size_t function_instruction_count,
                                    PromotionEventRecorder recorder = nullptr,
                                    void* recorder_context = nullptr) const noexcept {
        if (accepts_feedback(function) && trace_async_continuations_) {
            (void)increment_until_threshold(trace_async_continuations_[function],
                trace_async_continuation_threshold);
            std::atomic<std::uint32_t>* site_counters = nullptr;
            if (await_result_instruction < function_instruction_count &&
                await_result_instruction != UINT32_MAX &&
                ensure_async_site_counters(function, function_instruction_count, site_counters) &&
                site_counters && increment_until_threshold(site_counters[await_result_instruction],
                    trace_async_continuation_threshold)) {
                if (recorder) (void)recorder(recorder_context,
                    ComponentTierPromotionEvent::TraceAsyncResumeThreshold, function);
                report("cpp.component-tier.trace-async-resume-site-threshold");
                report_threshold_value("cpp.component-tier.trace-async-resume-threshold",
                    trace_async_continuation_threshold);
                report_function("cpp.component-tier.trace-async-resume-site-threshold", function);
                if (await_result_instruction + 1U != UINT32_MAX) {
                    const ComponentTracePlan::HotAsyncResumeSite hot_site{
                        resume_block, await_result_instruction + 1U};
                    (void)schedule_trace(function, hot_site);
                }
            }
        }
        if (async_feedback_lineage_) {
            const auto latest_owner_id = async_feedback_lineage_->latest_owner_id.load(
                std::memory_order_acquire);
            if (latest_owner_id != 0 && latest_owner_id != diagnostic_owner_id_) {
                std::shared_ptr<const ComponentExecutionTiers> latest;
                {
                    std::lock_guard lock(async_feedback_lineage_->mutex);
                    latest = async_feedback_lineage_->latest.lock();
                }
                if (latest) {
                    latest->observe_async_continuation(function, resume_block,
                        await_result_instruction, function_instruction_count, recorder, recorder_context);
                    return;
                }
            }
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
        if (!has_trace(function)) (void)schedule_trace(function);
        return has_trace(function);
    }

    bool promote_trace_for_cursor(std::uint32_t function, std::uint32_t block,
                                  std::uint32_t instruction) const noexcept {
        if (!promote_trace_for_invocation(function)) return false;
        const auto* plan = trace_for(function);
        if (!plan) return false;
        return std::any_of(plan->regions().begin(), plan->regions().end(),
            [&](const auto& region) {
                return region.block_id == block && instruction >= region.first_instruction &&
                    instruction - region.first_instruction < region.instruction_count;
            });
    }
};

} // namespace vj::engine::cpp
