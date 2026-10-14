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
    static constexpr std::uint32_t jit_promotion_threshold = 64;
    static constexpr std::uint32_t trace_promotion_threshold = 256;

    enum class Kind : std::uint8_t {
        TypedSlotInterpreter,
        NativeBaseline,
        TieredJit,
        TraceSpecialized,
        NativeOptimized,
        AotPackage,
    };

    // Selects which optional tier may be published. Every policy retains the
    // same typed-slot interpreter and checked-program contract; this is a
    // deployment/measurement control, not an alternate execution backend.
    enum class PromotionPolicy : std::uint8_t {
        Full,
        TypedSlot,
        NativeBaseline,
        TieredJit,
        TraceSpecialized,
    };

private:
    std::shared_ptr<const CheckedComponentProgram> program_;
    mutable std::shared_ptr<const ComponentBaselineCode> native_baseline_;
    mutable std::shared_ptr<const ComponentBaselineCode> native_optimized_;
    // JIT feedback is tracked per function, but the compiled-code owner is
    // per checked program.  Creating one ComponentBaselineCode owner per hot
    // function duplicated the program catalog, executable-memory manager, and
    // compilation lifetime even though all owners shared the same immutable
    // checked program.  Mature runtimes keep one code cache per compilation
    // unit and publish function entries into it lazily.
    mutable std::shared_ptr<const ComponentBaselineCode> jit_catalog_;
    mutable std::vector<std::future<void>> jit_tasks_;
    mutable std::future<void> baseline_task_;
    mutable std::vector<std::shared_ptr<const ComponentTracePlan>> traces_;
    mutable std::vector<std::future<void>> trace_tasks_;
    VjCppStartupTraceEventFn trace_ = nullptr;
    void* trace_context_ = nullptr;
    mutable std::mutex baseline_mutex_;
    mutable std::mutex optimized_mutex_;
    mutable std::mutex trace_mutex_;
    mutable std::mutex jit_mutex_;
    // Serializes the final check-and-publish step with retirement. Compilation
    // itself remains outside this lock; only publication is serialized.
    mutable std::mutex publication_mutex_;
    mutable bool baseline_attempted_ = false;
    mutable bool optimized_attempted_ = false;
    std::unique_ptr<std::atomic<std::uint32_t>[]> invocations_;
    std::unique_ptr<std::atomic<bool>[]> promotion_reported_;
    std::unique_ptr<std::atomic<bool>[]> jit_published_;
    std::size_t invocation_count_ = 0;
    mutable std::atomic<bool> promotion_enabled_{false};
    // A tier owner is immutable for its checked generation. When a product
    // publishes a replacement generation, the old owner may remain alive for
    // frames that still hold it, but it must no longer be eligible for
    // promotion or publication. Lifetime and eligibility are separate
    // concerns, as in mature JIT epoch invalidation.
    mutable std::atomic<bool> retired_{false};
    mutable std::atomic<bool> traces_prepared_{false};
    static constexpr std::uint32_t max_background_jobs = 2;
    mutable std::atomic<std::uint32_t> background_jobs_{0};
    const bool aot_package_ = false;
    const PromotionPolicy promotion_policy_ = PromotionPolicy::Full;

    ComponentExecutionTiers(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentBaselineCode> native_baseline,
        VjCppStartupTraceEventFn trace, void* trace_context, bool aot_package,
        PromotionPolicy promotion_policy)
        : program_(std::move(program)), native_baseline_(std::move(native_baseline)),
          trace_(trace), trace_context_(trace_context),
          invocation_count_(program_->functions().size()), aot_package_(aot_package),
          promotion_policy_(promotion_policy) {
        // An AOT package already owns a complete immutable native catalog.
        // Publish that exact owner as the highest optimized tier instead of
        // compiling the checked program a second time. The baseline name is
        // retained as the safe fallback, while both tiers share one code
        // lifetime and one checked-program identity.
        if (aot_package_ && native_baseline_) {
            native_optimized_ = native_baseline_;
            report("cpp.component-tier.native-optimized-published");
        }
        traces_.resize(invocation_count_);
        trace_tasks_.resize(invocation_count_);
        jit_tasks_.resize(invocation_count_);
        if (invocation_count_) {
            invocations_ = std::make_unique<std::atomic<std::uint32_t>[]>(invocation_count_);
            promotion_reported_ = std::make_unique<std::atomic<bool>[]>(invocation_count_);
            jit_published_ = std::make_unique<std::atomic<bool>[]>(invocation_count_);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                invocations_[index].store(0, std::memory_order_relaxed);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                promotion_reported_[index].store(false, std::memory_order_relaxed);
            for (std::size_t index = 0; index < invocation_count_; ++index)
                jit_published_[index].store(false, std::memory_order_relaxed);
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
    bool reserve_background_job() const noexcept {
        auto count = background_jobs_.load(std::memory_order_relaxed);
        while (count < max_background_jobs &&
               !background_jobs_.compare_exchange_weak(
                   count, count + 1, std::memory_order_acq_rel, std::memory_order_relaxed)) {}
        return count < max_background_jobs;
    }
    void release_background_job() const noexcept {
        background_jobs_.fetch_sub(1, std::memory_order_acq_rel);
    }

public:
    ComponentExecutionTiers(const ComponentExecutionTiers&) = delete;
    ComponentExecutionTiers& operator=(const ComponentExecutionTiers&) = delete;

    static std::shared_ptr<const ComponentExecutionTiers> create(
        std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentBaselineCode> native_baseline,
        std::string& error, VjCppStartupTraceEventFn trace = nullptr,
        void* trace_context = nullptr, bool aot_package = false,
        PromotionPolicy promotion_policy = PromotionPolicy::Full) {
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
                                            trace, trace_context, aot_package,
                                            promotion_policy));
        } catch (const std::bad_alloc&) {
            error = "execution tiers cannot allocate invocation counters";
            return {};
        }
    }

    const std::shared_ptr<const CheckedComponentProgram>& program() const noexcept { return program_; }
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
            (kind == Kind::NativeBaseline && static_cast<bool>(std::atomic_load_explicit(&native_baseline_, std::memory_order_acquire))) ||
            (kind == Kind::TieredJit && [&] {
                if (!jit_published_) return false;
                for (std::size_t function = 0; function < invocation_count_; ++function)
                    if (jit_published_[function].load(std::memory_order_acquire)) return true;
                return false;
            }()) ||
            (kind == Kind::NativeOptimized && static_cast<bool>(std::atomic_load_explicit(&native_optimized_, std::memory_order_acquire))) ||
            (kind == Kind::AotPackage && aot_package_) ||
            (kind == Kind::TraceSpecialized && [&] {
                for (const auto& trace : traces_)
                    if (std::atomic_load_explicit(&trace, std::memory_order_acquire)) return true;
                return false;
            }());
    }
    const std::shared_ptr<const ComponentBaselineCode>& native_baseline() const noexcept {
        return native_baseline_;
    }
    const std::shared_ptr<const ComponentBaselineCode>& native_optimized() const noexcept {
        return native_optimized_;
    }
    bool aot_package() const noexcept { return aot_package_; }
    PromotionPolicy promotion_policy() const noexcept { return promotion_policy_; }
    bool allows_native() const noexcept {
        return promotion_policy_ != PromotionPolicy::TypedSlot;
    }
    bool allows_jit() const noexcept {
        return promotion_policy_ == PromotionPolicy::Full ||
            promotion_policy_ == PromotionPolicy::TieredJit ||
            promotion_policy_ == PromotionPolicy::TraceSpecialized;
    }
    bool allows_trace() const noexcept {
        return promotion_policy_ == PromotionPolicy::Full ||
            promotion_policy_ == PromotionPolicy::TraceSpecialized;
    }
    std::shared_ptr<const ComponentBaselineCode> jit_for(std::uint32_t function) const noexcept {
        if (function >= invocation_count_ || !jit_published_ ||
            !jit_published_[function].load(std::memory_order_acquire)) return {};
        return std::atomic_load_explicit(&jit_catalog_, std::memory_order_acquire);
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
        auto catalog = std::atomic_load_explicit(&jit_catalog_, std::memory_order_relaxed);
        if (jit_published_[function].load(std::memory_order_relaxed)) return true;
        try {
            if (!catalog) {
                catalog = ComponentBaselineCode::compile_jit(
                    program_, function, error, trace_, trace_context_);
                if (!catalog) return false;
                std::lock_guard publication_lock(publication_mutex_);
                if (retired_.load(std::memory_order_acquire)) {
                    error = "jit owner was retired during compilation";
                    return false;
                }
                std::atomic_store_explicit(&jit_catalog_, catalog, std::memory_order_release);
            } else if (!catalog->ensure_compiled(function, error)) return false;
            std::lock_guard publication_lock(publication_mutex_);
            if (retired_.load(std::memory_order_acquire)) {
                error = "jit owner was retired during compilation";
                return false;
            }
            jit_published_[function].store(true, std::memory_order_release);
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
        if (jit_published_[function].load(std::memory_order_acquire)) return true;
        std::lock_guard lock(jit_mutex_);
        if (jit_published_[function].load(std::memory_order_relaxed)) return true;
        if (jit_tasks_[function].valid()) return false;
        if (!reserve_background_job()) return false;
        try {
            jit_tasks_[function] = std::async(std::launch::async, [this, function] {
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        release_background_job();
                        return;
                    }
                    // The catalog is one immutable owner shared by every
                    // function. Serialize its create/select/ensure/publish
                    // transaction; otherwise concurrent promotions can each
                    // build a one-function catalog and the last store can
                    // discard code that an earlier task already published.
                    std::lock_guard catalog_guard(jit_mutex_);
                    std::string compile_error;
                    auto catalog = std::atomic_load_explicit(&jit_catalog_, std::memory_order_acquire);
                    if (!catalog) {
                        catalog = ComponentBaselineCode::compile_jit(
                            program_, function, compile_error, trace_, trace_context_);
                    }
                    bool compiled = false;
                    if (catalog) {
                        compiled = catalog->program().get() == program_.get() &&
                            catalog->ensure_compiled(function, compile_error);
                    }
                    std::lock_guard publication_lock(publication_mutex_);
                    if (compiled && !retired_.load(std::memory_order_acquire)) {
                        if (!std::atomic_load_explicit(&jit_catalog_, std::memory_order_relaxed))
                            std::atomic_store_explicit(&jit_catalog_, catalog, std::memory_order_release);
                        jit_published_[function].store(true, std::memory_order_release);
                        report("cpp.component-tier.jit-published");
                        report_function("cpp.component-tier.jit-published", function);
                    } else {
                        report("cpp.component-tier.jit-failed");
                    }
                } catch (...) {
                    report("cpp.component-tier.jit-failed");
                }
                release_background_job();
            });
            return false;
        } catch (...) {
            release_background_job();
            return false;
        }
    }
    std::shared_ptr<const ComponentTracePlan> trace_for(std::uint32_t function) const noexcept {
        if (function >= traces_.size()) return {};
        return std::atomic_load_explicit(&traces_[function], std::memory_order_acquire);
    }

    bool prepare_trace(std::uint32_t function, std::string& error) const noexcept {
        error.clear();
        if (retired_.load(std::memory_order_acquire)) {
            error = "trace owner belongs to a retired checked generation";
            return false;
        }
        if (function >= traces_.size()) { error = "trace function is outside the tier owner"; return false; }
        if (std::atomic_load_explicit(&traces_[function], std::memory_order_acquire)) return true;
        std::lock_guard lock(trace_mutex_);
        if (std::atomic_load_explicit(&traces_[function], std::memory_order_relaxed)) return true;
        if (trace_tasks_[function].valid()) return false;
        try {
            auto trace = ComponentTracePlan::build(*program_, function, error);
            if (!trace) return false;
            std::lock_guard publication_lock(publication_mutex_);
            if (retired_.load(std::memory_order_acquire)) {
                error = "trace owner was retired during compilation";
                return false;
            }
            std::atomic_store_explicit(&traces_[function], std::move(trace), std::memory_order_release);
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
        if (std::atomic_load_explicit(&native_baseline_, std::memory_order_acquire)) return true;
        std::lock_guard lock(baseline_mutex_);
        if (std::atomic_load_explicit(&native_baseline_, std::memory_order_relaxed)) return true;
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
            std::atomic_store_explicit(&native_baseline_, std::move(baseline),
                                       std::memory_order_release);
            report("cpp.component-tier.native-baseline-published");
            return true;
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
        if (std::atomic_load_explicit(&native_baseline_, std::memory_order_acquire)) return true;
        std::lock_guard lock(baseline_mutex_);
        if (std::atomic_load_explicit(&native_baseline_, std::memory_order_relaxed)) return true;
        if (baseline_task_.valid() || baseline_attempted_) return false;
        baseline_attempted_ = true;
        if (!reserve_background_job()) return false;
        try {
            baseline_task_ = std::async(std::launch::async, [this] {
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        release_background_job();
                        return;
                    }
                    const auto started = std::chrono::steady_clock::now();
                    std::string compile_error;
                    auto baseline = ComponentBaselineCode::compile(
                        program_, compile_error, trace_, trace_context_);
                    std::lock_guard publication_lock(publication_mutex_);
                    if (baseline && !retired_.load(std::memory_order_acquire)) {
                        std::atomic_store_explicit(&native_baseline_, std::move(baseline),
                                                   std::memory_order_release);
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - started).count();
                        report("cpp.component-tier.native-baseline-published", elapsed);
                    } else {
                        const auto elapsed = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - started).count();
                        report("cpp.component-tier.native-baseline-failed", elapsed);
                    }
                } catch (...) {
                    // Baseline publication is optional; the typed-slot tier
                    // remains the correctness fallback.
                }
                release_background_job();
            });
            return false;
        } catch (...) {
            release_background_job();
            return false;
        }
    }

    // Trace construction is optional hot-tier work. Never run it on the
    // request or scheduler thread after feedback crosses the threshold; the
    // typed-slot interpreter and any published baseline remain valid while
    // this immutable plan is built and atomically installed.
    bool schedule_trace(std::uint32_t function) const noexcept {
        if (retired_.load(std::memory_order_acquire)) return false;
        if (function >= traces_.size()) return false;
        if (std::atomic_load_explicit(&traces_[function], std::memory_order_acquire)) return true;
        std::lock_guard lock(trace_mutex_);
        if (std::atomic_load_explicit(&traces_[function], std::memory_order_relaxed) ||
            trace_tasks_[function].valid()) return false;
        if (!reserve_background_job()) return false;
        try {
            trace_tasks_[function] = std::async(std::launch::async, [this, function] {
                try {
                    if (retired_.load(std::memory_order_acquire)) {
                        release_background_job();
                        return;
                    }
                    std::string build_error;
                    auto plan = ComponentTracePlan::build(*program_, function, build_error);
                    std::lock_guard publication_lock(publication_mutex_);
                    if (plan && !retired_.load(std::memory_order_acquire)) {
                        std::atomic_store_explicit(&traces_[function], std::move(plan),
                                                   std::memory_order_release);
                        report("cpp.component-tier.trace-published");
                        report_function("cpp.component-tier.trace-published", function);
                    }
                } catch (...) {
                    // A failed optional trace leaves the interpreter and
                    // native tiers as the valid execution owners.
                }
                release_background_job();
            });
            return false;
        } catch (...) {
            release_background_job();
            return false;
        }
    }

    bool prepare_native_optimized(std::string& error) const noexcept {
        error.clear();
        if (retired_.load(std::memory_order_acquire)) {
            error = "optimized owner belongs to a retired checked generation";
            return false;
        }
        // An optimized tier must be backed by a distinct checked generation.
        // Compiling the baseline program again and publishing it under an
        // optimized name only duplicates code ownership and creates false
        // performance evidence.  Ordinary source/artifact promotion remains
        // on the baseline tier until a compatible optimized generation is
        // available; explicit AOT packages install that generation at load.
        if (!aot_package_) {
            error = "optimized native tier requires an authenticated optimized package";
            return false;
        }
        if (std::atomic_load_explicit(&native_optimized_, std::memory_order_acquire)) return true;
        std::lock_guard lock(optimized_mutex_);
        if (std::atomic_load_explicit(&native_optimized_, std::memory_order_relaxed)) return true;
        if (optimized_attempted_) return false;
        optimized_attempted_ = true;
        try {
            // A declared AOT package materializes the complete native catalog
            // at admission.  The branch is retained for recovery when an
            // image was not carried by the artifact, but it still compiles
            // only the authenticated AOT generation.
            auto optimized = ComponentBaselineCode::compile(
                program_, error, trace_, trace_context_, aot_package_);
            if (!optimized) return false;
            std::atomic_store_explicit(&native_optimized_, std::move(optimized), std::memory_order_release);
            report("cpp.component-tier.native-optimized-published");
            return true;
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
        promotion_enabled_.store(false, std::memory_order_release);
        std::atomic_store_explicit(&native_baseline_,
                                   std::shared_ptr<const ComponentBaselineCode>{},
                                   std::memory_order_release);
        std::atomic_store_explicit(&native_optimized_,
                                   std::shared_ptr<const ComponentBaselineCode>{},
                                   std::memory_order_release);
        std::atomic_store_explicit(&jit_catalog_,
                                   std::shared_ptr<const ComponentBaselineCode>{},
                                   std::memory_order_release);
        for (std::size_t function = 0; function < invocation_count_; ++function) {
            if (jit_published_) jit_published_[function].store(false, std::memory_order_release);
            if (promotion_reported_) promotion_reported_[function].store(false, std::memory_order_release);
            std::atomic_store_explicit(&traces_[function],
                                       std::shared_ptr<const ComponentTracePlan>{},
                                       std::memory_order_release);
        }
    }

    bool retired() const noexcept {
        return retired_.load(std::memory_order_acquire);
    }

    // Bootstrap execution stays on the typed-slot interpreter until the
    // product listener has been admitted.  This prevents startup initializers
    // and route registration from compiling native functions on the first
    // request path; the product session enables promotion at the steady-state
    // boundary.
    void enable_native_promotion() const noexcept {
        if (!allows_native()) return;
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

    // The first invocation remains on the typed-slot interpreter.  Native
    // baseline code is a promotion tier, so compiling it cannot extend the
    // cold start or first-request critical path.  A frame asks once, at its
    // initial cursor, whether this function has crossed the promotion
    // threshold; later advances keep that decision in the frame.
    bool promote_native_for_invocation(std::uint32_t function) const noexcept {
        if (!promotion_enabled_.load(std::memory_order_acquire) ||
            !allows_native() ||
            function >= invocation_count_ || !invocations_)
            return false;
        auto& count = invocations_[function];
        // Keep collecting feedback after baseline promotion.  Saturating at
        // the highest tier threshold is important: stopping at the native
        // threshold makes JIT and trace promotion unreachable in the real
        // invocation path, even though their thresholds and publication
        // logic are otherwise valid.
        auto observed = count.load(std::memory_order_relaxed);
        std::uint32_t previous = observed;
        for (;;) {
            if (observed >= trace_promotion_threshold) {
                previous = observed;
                break;
            }
            if (count.compare_exchange_weak(observed, observed + 1,
                    std::memory_order_relaxed, std::memory_order_relaxed)) {
                previous = observed;
                break;
            }
        }
        const bool crossed_native = previous < native_promotion_threshold &&
            previous + 1 >= native_promotion_threshold;
        if (crossed_native && trace_ && promotion_reported_ &&
            !promotion_reported_[function].exchange(true, std::memory_order_acq_rel)) {
            report("cpp.component-tier.native-promotion");
            report_function("cpp.component-tier.native-promotion", function);
        }
        // Preserve the existing promotion boundary: the invocation that
        // reaches the threshold records feedback and schedules compilation;
        // the following invocation is the first one eligible to switch.
        if (previous + 1 <= native_promotion_threshold) return false;
        // Native baseline is feedback-driven. Schedule it only when a real
        // function reaches the hot threshold, never during startup or the
        // first request path.
        if (!std::atomic_load_explicit(&native_baseline_, std::memory_order_acquire)) {
            (void)schedule_native_baseline();
        }
        return static_cast<bool>(std::atomic_load_explicit(&native_baseline_, std::memory_order_acquire));
    }

    bool promote_optimized_for_invocation(std::uint32_t function) const noexcept {
        if (retired_.load(std::memory_order_acquire) ||
            !allows_jit() ||
            !std::atomic_load_explicit(&native_optimized_, std::memory_order_acquire) ||
            !promotion_enabled_.load(std::memory_order_acquire) ||
            function >= invocation_count_ || !invocations_) return false;
        return invocations_[function].load(std::memory_order_relaxed) >= jit_promotion_threshold;
    }

    bool jit_candidate(std::uint32_t function) const noexcept {
        return !retired_.load(std::memory_order_acquire) &&
            allows_jit() &&
            promotion_enabled_.load(std::memory_order_acquire) && function < invocation_count_ &&
            invocations_ && invocations_[function].load(std::memory_order_relaxed) >= jit_promotion_threshold;
    }

    bool promote_jit_for_invocation(std::uint32_t function) const noexcept {
        return jit_candidate(function) && static_cast<bool>(jit_for(function));
    }

    bool promote_trace_for_invocation(std::uint32_t function) const noexcept {
        if (retired_.load(std::memory_order_acquire) ||
            !allows_trace() ||
            !promotion_enabled_.load(std::memory_order_acquire) ||
            function >= invocation_count_ || !invocations_ ||
            invocations_[function].load(std::memory_order_relaxed) < trace_promotion_threshold)
            return false;
        if (!trace_for(function)) {
            (void)schedule_trace(function);
        }
        return static_cast<bool>(trace_for(function));
    }
};

} // namespace vj::engine::cpp
