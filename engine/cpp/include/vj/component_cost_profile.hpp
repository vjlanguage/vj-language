#pragma once

#include "vj/component_native_invocation.hpp"
#include "vj/component_request_tier_ledger.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <array>
#include <algorithm>
#include <span>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <charconv>
#include <cstring>
#if defined(__unix__) || defined(__APPLE__)
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#elif defined(_WIN32)
#include <process.h>
#endif

namespace vj::engine::cpp {

// Optional diagnostic accounting; enabling it excludes performance scores.
class ComponentCostProfile final {
public:
    using RequestTierLedger = ComponentRequestTierLedger<256>;
    enum class Phase : unsigned { Dispatch, NativePrepare, Native, Scalar, Call, Return, RecordRead, RecordBuild, RecordUpdate,
        ArrayRead, ArrayBuild, ArrayUpdate, ArrayLength, Tagged, Aggregate, Literal,
        JsonParse, JsonStringify, StringHost, OtherHost, Capture, Global, Await, Collection,
        HttpInput, HttpOutput, Boundary, Database, Filesystem, Crypto, Scheduler, FrameExecution, BoundaryAdmission, FrameStorageExecution, NativeFrameExecution, CheckedLoopExecution,
        NativeKernel, NativeHost, NativeCall, Count };
    enum class RootedNativeTier : unsigned { Baseline, Jit, Optimized };
    enum class CandidateEvent : unsigned { Submitted, Published, Failed };
    enum class CandidateMemoryDisposition : unsigned { Published, Cancelled, Failed, ShutdownDiscarded, Count };
    enum class CandidateDuration : unsigned {
        OwnerSubmission, QueueWait, Derivation, ClosureMap, HostBindings, ModuleProof,
        WorkerTotal, OwnerObservation, Publication, EndToEnd,
        DerivationSourceValidation, DerivationCapture, DerivationCanonicalLink,
        DerivationCanonicalLinkOwnerSelection, DerivationCanonicalLinkMetadata,
        DerivationCanonicalLinkInitialization, DerivationCanonicalLinkRelocations,
        DerivationCanonicalLinkPublication, DerivationCanonicalLinkClosure,
        DerivationCanonicalLinkInitialAdmission, DerivationCanonicalLinkFunctionAdmission,
        DerivationCanonicalLinkLinkedPublication, DerivationCanonicalLinkMetadataHost,
        DerivationCanonicalLinkCaptureLayout, DerivationCanonicalLinkBodyAdmission,
        DerivationCanonicalLinkAnchorAdmission, DerivationCanonicalLinkAggregateHost,
        DerivationCanonicalLinkTypeTransfer, DerivationCanonicalLinkTypeTransferState,
        DerivationCanonicalLinkTypeTransferSetup, DerivationCanonicalLinkTypeTransferConstraints,
        DerivationCanonicalLinkTypeTransferResolution, DerivationCanonicalLinkTypeTransferMaterialize,
        DerivationOptimizedRepublish, OptimizedPublishPass, OptimizedMetadataRebuild,
        OptimizedInitialAdmission, OptimizedRewritePass, OptimizedRecheck,
        OptimizedRecheckMetadataHost, OptimizedRecheckFunctions,
        OptimizedRecheckClonedRows, OptimizedRecheckRebuiltRows, OptimizedRecheckCaptureLayout,
        OptimizedRecheckBodies, OptimizedRecheckAnchors, OptimizedRecheckAggregateHost,
        OptimizedRecheckTypeTransfer,
        OptimizedBaselineRepublish, DerivationFreeze, DerivationBindingValidation,
        DerivationFinalSourceValidation, CaptureTableSnapshot, CaptureDeferredBodyRelocation,
        CaptureUnitCreation, CaptureRetainedCatalogValidation, CaptureUnitWireEncode,
        CaptureUnitOwnerValidation, ClosureMapPlanValidation, ClosureMapBindingValidation,
        ClosureMapAllFunctionPlans, ClosureMapCandidateSiteAdmission,
        ClosureMapCandidateCallerIndex, ClosureMapOriginalSiteMaterialization, ClosureMapSourceTargetIndex,
        ClosureMapOwnerPinning, ClosureMapSiteMatching, Count
    };
    using Clock=std::uint64_t(*)();
    struct Counter{std::uint64_t calls=0,cpu_ns=0,sampled_calls=0,sampled_inclusive_cpu_ns=0;};
    class Scope;
    class FunctionTurn;
private:
    RequestTierLedger request_tiers_;
    std::array<std::uint64_t,3> candidate_events_{};
    struct DurationSummary { std::uint64_t samples=0; double total_ms=0,minimum_ms=0,maximum_ms=0; };
    std::array<DurationSummary,static_cast<unsigned>(CandidateDuration::Count)> candidate_durations_{};
    std::array<char,256> candidate_last_failure_{};
    std::uint32_t candidate_last_source_body_change_ = UINT32_MAX;
    std::array<char,256> candidate_last_source_body_name_{};
    std::uint64_t candidate_memory_attempts_=0;
    std::uint64_t candidate_memory_peak_reserved_bytes_=0;
    std::uint64_t candidate_memory_owner_peak_reserved_bytes_=0;
    std::uint64_t candidate_memory_owner_reserved_after_attempt_bytes_=0;
    struct CandidateMemoryAfterAttemptSummary { std::uint64_t attempts=0, maximum_bytes=0; };
    std::array<CandidateMemoryAfterAttemptSummary,
        static_cast<unsigned>(CandidateMemoryDisposition::Count)> candidate_memory_after_attempt_by_disposition_{};
    std::uint64_t candidate_memory_quota_bytes_=0;
    std::array<Counter,static_cast<unsigned>(Phase::Count)> counters_{};
    // Diagnostic-only owner attribution for the native call boundary.  The
    // aggregate NativeCall phase is inclusive and cannot identify which
    // checked function is responsible for a p95 tail.  Keep this separate
    // from performance scoring and from the execution contract.
    std::vector<Counter> native_call_by_function_;
    // CPU charged to the machine body entered by a native direct call.  This
    // is intentionally separate from native_call_by_function_: the latter is
    // owned by the caller and includes admission/frame transfer work.
    std::vector<Counter> native_call_child_by_function_;
    std::array<std::uint64_t,256> host_calls_{};
    struct CheckedHostCallCounter { std::uint64_t identity=UINT64_MAX,calls=0; };
    std::array<CheckedHostCallCounter,256> checked_host_calls_{};
    std::uint64_t checked_host_call_drops_=0;
    // Direct inline host effects need their own timing owner: unlike a
    // scheduler boundary, they complete inside the authenticated frame turn.
    // The final slot records a completed indirect host effect whose resolved
    // identity is intentionally not available at this caller boundary.
    std::array<Counter,257> inline_host_effects_{};
    std::array<std::uint64_t,4> boundary_actions_{};
    std::array<std::uint64_t,4> boundary_steps_{};
    std::array<std::uint64_t,4> boundary_max_steps_{};
    std::uint64_t native_runs_=0;
    std::array<std::uint64_t,3> rooted_native_entry_attempts_{};
    std::uint64_t native_trace_attempts_=0;
    std::uint64_t trace_async_resume_observations_=0;
    struct TraceAsyncResumeOwnerObservation {
        std::uint64_t owner=0;
        std::uint32_t function=UINT32_MAX;
        std::uint64_t observations=0;
    };
    std::vector<TraceAsyncResumeOwnerObservation> trace_async_resume_owner_observations_;
    std::uint64_t trace_async_resume_owner_attribution_drops_=0;
    std::uint64_t trace_over_optimized_dispatch_selections_=0;
    std::uint64_t native_trace_completed_instructions_=0;
    std::uint64_t native_trace_exits_=0;
    // Trace exits retain the machine-level exit reason so a published trace
    // can be distinguished from a budget yield, host handoff, or checked
    // recovery without inferring it from aggregate counters.
    std::array<std::uint64_t,8> native_trace_exit_reasons_{};
    // These are malformed producer signals, never repaired into synthetic
    // attempts. A valid tier stream must keep both counters at zero.
    std::uint64_t native_trace_orphan_exits_=0;
    std::uint64_t native_trace_orphan_completions_=0;
    std::uint64_t unattributed_trace_async_resume_observations_=0;
    std::uint64_t native_instructions_=0;
    std::uint64_t native_opcode_attempts_=0;
    std::array<std::uint64_t,4> native_opcode_attempts_by_tier_{};
    std::uint64_t native_opcode_completions_=0;
    std::array<std::uint64_t,4> native_opcode_completions_by_tier_{};
    // Per-function native attribution keeps the diagnostic aligned with the
    // tier owner. A global native-entry count cannot distinguish a hot
    // request handler from a fine-grained helper chain.
    std::array<std::uint64_t,16384> native_runs_by_function_{};
    std::array<std::uint64_t,16384> native_instructions_by_function_{};
    std::array<std::uint64_t,16384> native_opcode_attempts_by_function_{};
    std::array<std::uint64_t,16384> native_opcode_completions_by_function_{};
    std::uint64_t native_handoffs_=0;
    // A deoptimization is counted only when a published native activation
    // crosses back to the authenticated checked cursor.  Ordinary native
    // handoffs and eligibility misses remain separate counters.
    std::uint64_t deoptimizations_=0;
    std::uint64_t checked_dispatch_steps_=0;
    std::uint64_t checked_loop_steps_=0;
    // A checked attempt is one scheduler quantum that actually executes at
    // least one checked instruction. Keep it separate from instruction work:
    // a quantum can yield, call a host, or deopt without making those events
    // look like additional instructions.
    std::uint64_t checked_attempts_=0;
    std::array<std::uint64_t,16384> checked_dispatch_steps_by_function_{};
    std::array<std::uint64_t,16384> checked_loop_steps_by_function_{};
    std::array<std::uint64_t,16384> checked_attempts_by_function_{};
    std::uint64_t native_host_calls_=0;
    std::uint64_t native_host_handoffs_=0;
    std::uint64_t native_host_completions_=0;
    std::uint64_t native_direct_calls_=0;
    std::uint64_t native_direct_completions_=0;
    std::uint64_t native_direct_fallbacks_=0;
    std::uint64_t checked_native_call_fallbacks_=0;
    std::array<std::uint64_t,
        static_cast<std::size_t>(CheckedNativeCallFallbackReason::Count)>
        checked_native_call_fallback_reasons_{};
    std::array<std::uint64_t,16384> native_direct_completion_targets_{};
    // Direct-call route counts are diagnostic only.  They distinguish the
    // immutable publication class from the later runtime capability result.
    std::array<std::uint64_t,3> direct_dispatch_classes_{};
    std::uint64_t async_fused_entries_=0;
    std::uint64_t async_fused_completions_=0;
    std::uint64_t async_direct_result_completions_=0;
    std::uint64_t async_scheduler_children_=0;
    std::uint64_t native_indirect_activations_=0;
    std::uint64_t native_indirect_frame_activations_=0;
    std::uint64_t native_indirect_fallbacks_=0;
    std::array<std::uint64_t,8> native_indirect_fallback_reasons_{};
    std::array<char,256> native_indirect_last_failure_{};
    std::array<std::uint64_t,1024> async_fused_targets_{};
    std::array<std::uint64_t,1024> async_scheduler_targets_{};
    std::uint64_t native_scalar_leaf_completions_=0;
    std::uint64_t native_machine_call_completions_=0;
    std::uint64_t native_linear_frame_completions_=0;
    std::uint64_t native_linear_body_completions_=0;
    std::uint64_t native_linear_managed_frame_completions_=0;
    std::uint64_t native_parameter_direct_copies_=0;
    std::uint64_t native_parameter_validated_copies_=0;
    std::uint64_t native_parameter_owner_copies_=0;
    std::uint64_t native_parameter_borrowed_slots_=0;
    // Counts borrowed parameter values that enter the precomputed leaf-map
    // validator, including attempts later rejected and sent to copy fallback.
    std::uint64_t native_parameter_borrowed_leaf_map_values_=0;
    std::uint64_t native_parameter_reference_validations_=0;
    std::uint64_t native_parameter_reference_leaves_=0;
    std::uint64_t native_parameter_copied_words_=0;
    // One primary reason for each authenticated transfer that could not use
    // the direct scalar path. This is diagnostic-only; it never changes
    // admission or fallback behavior. A reason-16 reference shape is not a
    // checked fallback by itself: the authenticated owner-copy path may
    // complete the same transfer immediately afterward.
    // Reasons 0-17 are part of the authenticated transfer diagnostic schema.
    // Keep one slot per published reason so newly classified rejects are not
    // silently discarded before they reach evidence.
    std::array<std::uint64_t,18> native_parameter_transfer_rejects_{};
    // CPU attribution for the authenticated native call boundary. These are
    // diagnostic-only counters and are intentionally kept outside phase
    // scoring so nested calls cannot hide the transfer cost.
    std::uint64_t native_parameter_transfer_cpu_ns_=0;
    std::uint64_t native_parameter_preflight_cpu_ns_=0;
    std::uint64_t native_parameter_admission_cpu_ns_=0;
    std::uint64_t native_parameter_storage_boundary_cpu_ns_=0;
    std::uint64_t native_parameter_checked_fallback_cpu_ns_=0;
    std::uint64_t native_parameter_owner_setup_cpu_ns_=0;
    std::uint64_t native_parameter_initialized_check_cpu_ns_=0;
    std::uint64_t native_parameter_validation_cpu_ns_=0;
    std::uint64_t native_parameter_staging_cpu_ns_=0;
    std::uint64_t native_parameter_publication_cpu_ns_=0;
    // Diagnostic-only split of the managed direct-call boundary. These
    // counters identify whether residual transfer cost belongs to child-frame
    // setup or parent/Incoming publication; they never affect admission.
    std::uint64_t native_call_frame_setup_cpu_ns_=0;
    std::uint64_t native_call_frame_traversal_cpu_ns_=0;
    std::uint64_t native_call_frame_storage_push_cpu_ns_=0;
    std::uint64_t native_call_frame_record_cpu_ns_=0;
    std::uint64_t native_call_storage_push_attempts_=0;
    std::uint64_t native_call_storage_push_reuses_=0;
    std::uint64_t native_call_storage_push_segment_growths_=0;
    std::uint64_t native_call_storage_push_record_growths_=0;
    std::uint64_t native_call_storage_push_overflows_=0;
    std::uint64_t native_call_storage_push_rejections_=0;
    std::uint64_t native_call_publication_cpu_ns_=0;
    std::uint64_t native_call_capture_publication_cpu_ns_=0;
    std::uint64_t native_call_identity_publication_cpu_ns_=0;
    std::uint64_t native_call_parent_publication_cpu_ns_=0;
    // Profile-only logarithmic distribution for authenticated argument
    // transfer latency.  Aggregate CPU alone cannot identify p95 tails;
    // buckets keep bounded memory and never participate in runtime admission.
    std::array<std::uint64_t,64> native_parameter_transfer_latency_buckets_{};
    std::uint64_t native_linear_execution_cpu_ns_=0;
    std::uint64_t native_managed_frame_activations_=0;
    std::array<std::uint64_t,16384> native_managed_frame_targets_{};
    // Keep borrowed machine exits distinct from rooted native entries: a
    // deeper managed activation is not the same as a yield or checked handoff.
    std::array<std::uint64_t,8192> native_machine_exit_targets_{};
    std::array<std::uint64_t,16> native_machine_handoff_reasons_{};
    std::array<std::uint64_t,256> native_machine_exit_opcodes_{};
    std::array<std::uint64_t,32768> native_machine_handoff_kinds_{};
    std::array<std::uint64_t,4096> native_machine_handoff_paths_{};
    std::array<std::uint64_t,2048> native_machine_helper_entries_{};
    // Why a synchronous direct call reached the managed child-frame boundary:
    // 1 missing native eligibility cache, 2 rejected eligibility, 3 scalar
    // leaf unavailable, 4 linear executor unavailable.
    std::array<std::uint64_t,8> native_managed_frame_reasons_{};
    std::array<std::uint64_t,16> native_linear_rejects_{};
    std::array<std::uint64_t,16> native_linear_body_reasons_{};
    // Reasons the one-frame native fast path was unavailable before it could
    // execute. This distinguishes structural misses from managed execution
    // and avoids attributing every fallback to allocation or scheduling.
    std::array<std::uint64_t,16> native_linear_frame_misses_{};
    std::array<std::uint64_t,16> native_direct_eligibility_rejects_{};
    std::uint64_t native_direct_eligibility_transient_rejects_=0;
    std::array<std::uint64_t,256> native_direct_eligibility_opcodes_{};
    // Diagnostic cross-tab: reason * 1024 + function id. Product programs
    // currently stay below this bound; out-of-range ids remain in the reason
    // total but are omitted from the cross-tab.
    std::array<std::uint64_t,16384> native_direct_eligibility_targets_{};
    std::array<std::uint64_t,16384> native_direct_eligibility_roots_{};
    std::array<std::uint64_t,16> native_direct_rejects_{};
    std::array<std::uint64_t,16> native_machine_rejects_{};
    std::array<std::uint64_t,256> native_machine_reject_opcodes_{};
    std::array<char,256> native_machine_last_failure_{};
    std::array<std::uint64_t,65536> native_linear_reject_opcodes_{};
    std::array<char,256> native_linear_last_failure_{};
    std::array<std::uint64_t,256> native_handoff_opcodes_{};
    std::array<std::uint64_t,17> native_handoff_reasons_{};
    std::array<std::uint64_t,65536> native_host_handoff_identities_{};
    std::array<std::uint64_t,65536> native_direct_handoff_targets_{};
    // Diagnostic-only checked execution attribution by immutable opcode.
    std::array<std::uint64_t,256> checked_dispatch_opcode_counts_{};
    struct CheckedDispatchOpcodeOwner {
        std::uint64_t key=UINT64_MAX;
        std::uint64_t count=0;
    };
    // Sparse, fixed-size cross-tab avoids a large function-by-opcode matrix
    // while keeping the dispatch hot path allocation-free.
    std::array<CheckedDispatchOpcodeOwner,4096> checked_dispatch_opcode_owners_{};
    std::uint64_t checked_dispatch_opcode_owner_drops_=0;
    struct CheckedNativeFallbackOwner {
        std::uint64_t key=UINT64_MAX;
        std::uint64_t count=0;
    };
    std::array<CheckedNativeFallbackOwner,4096> checked_native_fallback_owners_{};
    std::uint64_t checked_native_fallback_owner_drops_=0;
    std::FILE* file_=nullptr;
    Clock clock_=nullptr;
    Scope* current_=nullptr;
    FunctionTurn* turn_=nullptr;
    std::span<const std::string> names_;
    std::vector<std::string> owned_names_;
    // Immutable checked-source offsets copied at bind time. These are
    // diagnostic provenance only; executable identity and dispatch remain
    // keyed by the existing checked function index.
    std::vector<std::uint64_t> source_offsets_;
    std::vector<std::string> source_paths_;
    std::uint32_t entry_function_=UINT32_MAX;
    struct TierCounters {
        std::array<std::uint64_t,3> attempts{}, instructions{}, completed_instructions{};
        std::array<std::uint64_t,3> rooted_opcode_attempts{}, borrowed_attempts{}, borrowed_instructions{}, borrowed_opcode_attempts{}, borrowed_completed_instructions{};
        std::uint64_t trace_attempts=0, trace_instructions=0, trace_exits=0;
        std::uint64_t trace_async_resume_observations=0;
        std::uint64_t trace_over_optimized_dispatch_selections=0;
        std::array<std::uint64_t,static_cast<unsigned>(ComponentTierPromotionEvent::Count)> promotion_events{};
    };
    std::vector<TierCounters> function_tiers_;
    std::array<std::uint64_t,static_cast<unsigned>(ComponentTierPromotionEvent::Count)> unattributed_promotion_events_{};
    std::vector<Counter> functions_;
    std::vector<std::uint64_t> segments_;
    // Flat/self CPU attributed by the timed phase-scope tree. Unlike the
    // scheduler-turn counter above, this charges each elapsed interval to the
    // innermost authenticated function owner and subtracts nested scopes.
    // It is diagnostic only and never participates in execution decisions.
    std::vector<std::uint64_t> function_exclusive_cpu_ns_;
    std::vector<std::array<std::uint64_t,4>> boundary_functions_;
    std::uint64_t clock_calibration_ns_=0;
    bool bound_=false;
    std::uint64_t reads_=0;
    std::uint64_t live_scopes_=0;
    bool owns_=false,closed_=false;
    std::uint64_t sample_period_=0,sample_seed_=0,sample_state_=0;
    bool counter_only_=false;
    void configure_sampling(std::uint64_t period,std::uint64_t seed){
        if(period && (period>1048576 || (period&(period-1)) || !seed))
            throw std::invalid_argument("phase sampling requires a bounded power-of-two period and nonzero seed");
        sample_period_=period;sample_seed_=seed;sample_state_=seed;
    }
    bool select_sample(Phase phase) noexcept {
        (void)phase;
        sample_state_^=sample_state_>>12;sample_state_^=sample_state_<<25;sample_state_^=sample_state_>>27;
        return ((sample_state_*UINT64_C(2685821657736338717))&(sample_period_-1))==0;
    }
    const std::thread::id thread_=std::this_thread::get_id();
    static std::uint64_t native_clock(){
#if defined(__unix__) || defined(__APPLE__)
        timespec value{};if(::clock_gettime(CLOCK_THREAD_CPUTIME_ID,&value)!=0 || value.tv_sec<0 || value.tv_nsec<0 || value.tv_nsec>=1000000000)std::terminate();
        if(static_cast<std::uint64_t>(value.tv_sec)>UINT64_MAX/1000000000)std::terminate();
        auto result=static_cast<std::uint64_t>(value.tv_sec)*1000000000;add(result,static_cast<std::uint64_t>(value.tv_nsec));return result;
#else
        std::terminate();
#endif
    }
    static void add(std::uint64_t& destination,std::uint64_t value) noexcept{
        if(value>UINT64_MAX-destination)std::terminate();destination+=value;
    }
    static std::uint64_t process_id() noexcept {
#if defined(__unix__) || defined(__APPLE__)
        return static_cast<std::uint64_t>(::getpid());
#elif defined(_WIN32)
        return static_cast<std::uint64_t>(::_getpid());
#else
        return 0;
#endif
    }
    static constexpr bool timed(Phase phase) noexcept {
            return phase==Phase::Dispatch || phase==Phase::NativePrepare || phase==Phase::Native || phase==Phase::Call || phase==Phase::JsonParse || phase==Phase::JsonStringify ||
            phase==Phase::OtherHost || phase==Phase::Await || phase==Phase::Boundary || phase==Phase::Collection || phase==Phase::HttpInput || phase==Phase::HttpOutput ||
            phase==Phase::Database || phase==Phase::Filesystem || phase==Phase::Crypto || phase==Phase::Scheduler || phase==Phase::FrameExecution || phase==Phase::BoundaryAdmission || phase==Phase::FrameStorageExecution || phase==Phase::NativeFrameExecution || phase==Phase::CheckedLoopExecution || phase==Phase::NativeKernel || phase==Phase::NativeHost || phase==Phase::NativeCall;
    }
    std::uint64_t read(){
        if(counter_only_)return 0;
        if(thread_!=std::this_thread::get_id() || closed_)std::terminate();
        add(reads_,1);return clock_();
    }
public:
    ComponentCostProfile(){
        const bool requested_counter_only=std::getenv("VJ_COMPONENT_TIER_COUNTER_ONLY") &&
            std::strcmp(std::getenv("VJ_COMPONENT_TIER_COUNTER_ONLY"),"1")==0;
        const char* path=std::getenv("VJ_COMPONENT_COST_PROFILE_FILE");
        if(requested_counter_only && (!path || !*path))path=std::getenv("VJ_COMPONENT_TIER_COUNTER_FILE");
        if(requested_counter_only && path && *path)counter_only_=true;
        if(!path || !*path){
            path=std::getenv("VJ_COMPONENT_TIER_COUNTER_FILE");
            if(!path || !*path)return;
            counter_only_=true;
        }
        if(counter_only_){
#if defined(__unix__) || defined(__APPLE__)
            const int fd=::open(path,O_WRONLY|O_CREAT|O_APPEND|O_CLOEXEC|O_NONBLOCK,0600);
            if(fd<0)throw std::runtime_error("component tier counter file cannot be opened");
            struct stat status{};
            if(::fstat(fd,&status)!=0 || !S_ISREG(status.st_mode)){::close(fd);throw std::runtime_error("component tier counter requires a regular file");}
            file_=::fdopen(fd,"ab");if(!file_){::close(fd);throw std::runtime_error("component tier counter stream cannot be admitted");}
            owns_=true;
            return;
#else
            throw std::runtime_error("component tier counters are unavailable on this platform");
#endif
        }
        if(const char* period=std::getenv("VJ_COMPONENT_COST_SAMPLE_PERIOD")){
            std::uint64_t value=0;const auto end=period+std::strlen(period);
            const auto parsed=std::from_chars(period,end,value);
            if(parsed.ec!=std::errc{} || parsed.ptr!=end || !value)
                throw std::invalid_argument("phase sampling period is not a positive integer");
            configure_sampling(value,UINT64_C(11400714819323198485));
        }
#if defined(__unix__) || defined(__APPLE__)
        const int fd=::open(path,O_WRONLY|O_CREAT|O_APPEND|O_CLOEXEC|O_NONBLOCK,0600);
        if(fd<0)throw std::runtime_error("component CPU profile file cannot be opened");
        struct stat status{};
        if(::fstat(fd,&status)!=0 || !S_ISREG(status.st_mode)){::close(fd);throw std::runtime_error("component CPU profile requires a regular file");}
        file_=::fdopen(fd,"ab");if(!file_){::close(fd);throw std::runtime_error("component CPU profile stream cannot be admitted");}
        clock_=native_clock;owns_=true;
        std::array<std::uint64_t,1001> calibration;
        for(auto& delta:calibration){const auto begin=native_clock(),end=native_clock();if(end<begin)std::terminate();delta=end-begin;}
        std::sort(calibration.begin(),calibration.end());clock_calibration_ns_=calibration[calibration.size()/2];
        if(sample_period_){sample_seed_=native_clock()^UINT64_C(11400714819323198485);if(!sample_seed_)sample_seed_=1;sample_state_=sample_seed_;}
#else
        throw std::runtime_error("component thread CPU profiling is unavailable on this platform");
#endif
    }
    // The test clock and stream obey the same lifetime contract as native owners.
    ComponentCostProfile(std::FILE* output,Clock clock,std::uint64_t sample_period=0,
        std::uint64_t seed=UINT64_C(11400714819323198485)):file_(output),clock_(clock){
        if(!file_ || !clock_)throw std::invalid_argument("component CPU profile requires a stream and clock");
        configure_sampling(sample_period,seed);
    }
    ComponentCostProfile(const ComponentCostProfile&)=delete;
    ComponentCostProfile& operator=(const ComponentCostProfile&)=delete;
    ~ComponentCostProfile(){close();}
    bool enabled() const noexcept{return file_ && !closed_;}
    const Counter& counter(Phase phase) const{return counters_.at(static_cast<unsigned>(phase));}
    void record_host(std::uint32_t identity) noexcept {
        if (identity < host_calls_.size()) add(host_calls_[identity], 1);
    }
    void record_checked_host(std::uint32_t module,std::uint32_t ordinal) noexcept {
        const std::uint64_t identity=(static_cast<std::uint64_t>(module)<<32)|ordinal;
        auto index=static_cast<std::size_t>((identity^(identity>>33)^(identity<<11))&255u);
        for(std::size_t probes=0;probes<checked_host_calls_.size();++probes,index=(index+1)&255u){
            auto& entry=checked_host_calls_[index];
            if(entry.identity==identity){add(entry.calls,1);return;}
            if(entry.identity==UINT64_MAX){entry.identity=identity;entry.calls=1;return;}
        }
        add(checked_host_call_drops_,1);
    }
    void record_native_run(std::uint32_t function=UINT32_MAX) noexcept {
        add(native_runs_, 1);
        if(function<native_runs_by_function_.size()) add(native_runs_by_function_[function],1);
    }
    void record_rooted_native_entry(RootedNativeTier catalog,std::uint32_t function=UINT32_MAX) noexcept {
        // An outermost native budget segment owns its complete delta. This
        // includes an independent machine callee entered by a checked caller.
        add(rooted_native_entry_attempts_[static_cast<unsigned>(catalog)], 1);
        if(function<function_tiers_.size()) add(function_tiers_[function].attempts[static_cast<unsigned>(catalog)],1);
        request_tiers_.record_tier_event(static_cast<unsigned>(catalog),false,true,0);
    }
    void record_trace_over_optimized_dispatch_selection(std::uint32_t function) noexcept {
        // A checked cursor can have both promotions available. The dispatch
        // owner deliberately selects the trace version in that case; retain
        // this overlap as an attempt count so source/program profiles can
        // quantify it without inferring from completed-opcode totals.
        add(trace_over_optimized_dispatch_selections_,1);
        if(function<function_tiers_.size())
            add(function_tiers_[function].trace_over_optimized_dispatch_selections,1);
    }
    void record_rooted_native_instructions(RootedNativeTier catalog,std::uint64_t count,std::uint32_t function) noexcept {
        if(function<function_tiers_.size()) add(function_tiers_[function].instructions[static_cast<unsigned>(catalog)],count);
        if(request_tiers_.active())request_tiers_.record(function,static_cast<unsigned>(catalog),count);
        request_tiers_.record_tier_event(static_cast<unsigned>(catalog),false,false,count);
    }
    // Inline machine segments on owned child frames share the rooted caller's
    // charged budget. These diagnostic views overlap; never add them to totals.
    void record_borrowed_native_entry(RootedNativeTier catalog,std::uint32_t function) noexcept {
        if(function<function_tiers_.size()) add(function_tiers_[function].borrowed_attempts[static_cast<unsigned>(catalog)],1);
        request_tiers_.record_tier_event(static_cast<unsigned>(catalog),true,true,0,function);
    }
    void record_borrowed_native_instructions(RootedNativeTier catalog,std::uint64_t count,std::uint32_t function) noexcept {
        if(function<function_tiers_.size()) add(function_tiers_[function].borrowed_instructions[static_cast<unsigned>(catalog)],count);
        if(request_tiers_.active())request_tiers_.record(function,static_cast<unsigned>(catalog),count,true);
        request_tiers_.record_tier_event(static_cast<unsigned>(catalog),true,false,count);
    }
    RequestTierLedger& request_tier_ledger() noexcept { return request_tiers_; }
    void record_trace_async_resume_observation(std::uint32_t function,
                                                std::uint64_t tier_owner=0) noexcept {
        add(trace_async_resume_observations_,1);
        if(function<function_tiers_.size())
            add(function_tiers_[function].trace_async_resume_observations,1);
        else add(unattributed_trace_async_resume_observations_,1);
        for(auto& row:trace_async_resume_owner_observations_){
            if(row.owner==tier_owner && row.function==function){add(row.observations,1);return;}
        }
        try { trace_async_resume_owner_observations_.push_back({tier_owner,function,1}); }
        catch (...) { add(trace_async_resume_owner_attribution_drops_,1); }
    }
    void record_tier_promotion_event(ComponentTierPromotionEvent event,
                                     std::uint32_t function=UINT32_MAX) noexcept {
        request_tiers_.record_promotion_event(event);
        const auto index=static_cast<unsigned>(event);
        if(index>=static_cast<unsigned>(ComponentTierPromotionEvent::Count))return;
        if(function<function_tiers_.size())add(function_tiers_[function].promotion_events[index],1);
        else add(unattributed_promotion_events_[index],1);
    }
    void record_candidate_event(CandidateEvent event) noexcept {
        add(candidate_events_[static_cast<unsigned>(event)],1);
    }
    void record_candidate_duration(CandidateDuration phase,double duration_ms) noexcept {
        const auto index=static_cast<unsigned>(phase);
        if(index>=candidate_durations_.size() || duration_ms<0)return;
        auto& summary=candidate_durations_[index];
        if(summary.samples==0)summary.minimum_ms=summary.maximum_ms=duration_ms;
        else {
            summary.minimum_ms=std::min(summary.minimum_ms,duration_ms);
            summary.maximum_ms=std::max(summary.maximum_ms,duration_ms);
        }
        summary.total_ms+=duration_ms;
        if(summary.samples!=UINT64_MAX)++summary.samples;
    }
    void record_candidate_memory(std::size_t peak_reserved_bytes,std::size_t owner_peak_reserved_bytes,
        std::size_t quota_bytes) noexcept {
        add(candidate_memory_attempts_,1);
        record_candidate_memory_peak(peak_reserved_bytes,owner_peak_reserved_bytes,quota_bytes);
    }
    void record_candidate_memory_peak(std::size_t peak_reserved_bytes,std::size_t owner_peak_reserved_bytes,
        std::size_t quota_bytes) noexcept {
        candidate_memory_peak_reserved_bytes_=std::max(candidate_memory_peak_reserved_bytes_,
            static_cast<std::uint64_t>(peak_reserved_bytes));
        candidate_memory_owner_peak_reserved_bytes_=std::max(candidate_memory_owner_peak_reserved_bytes_,
            static_cast<std::uint64_t>(owner_peak_reserved_bytes));
        candidate_memory_quota_bytes_=std::max(candidate_memory_quota_bytes_,
            static_cast<std::uint64_t>(quota_bytes));
    }
    void record_candidate_memory_owner_reserved_after_attempt(std::size_t reserved_bytes) noexcept {
        candidate_memory_owner_reserved_after_attempt_bytes_=std::max(
            candidate_memory_owner_reserved_after_attempt_bytes_,static_cast<std::uint64_t>(reserved_bytes));
    }
    void record_candidate_memory_owner_reserved_after_attempt(std::size_t reserved_bytes,
        CandidateMemoryDisposition disposition) noexcept {
        record_candidate_memory_owner_reserved_after_attempt(reserved_bytes);
        const auto index=static_cast<unsigned>(disposition);
        if(index>=candidate_memory_after_attempt_by_disposition_.size())return;
        auto& summary=candidate_memory_after_attempt_by_disposition_[index];
        add(summary.attempts,1);
        summary.maximum_bytes=std::max(summary.maximum_bytes,static_cast<std::uint64_t>(reserved_bytes));
    }
    void record_candidate_failure(std::string_view message) noexcept {
        const auto count=std::min(message.size(),candidate_last_failure_.size()-1);
        std::copy_n(message.data(),count,candidate_last_failure_.data());
        candidate_last_failure_[count]='\0';
    }
    void record_candidate_source_body_change(std::uint32_t function, std::string_view name) noexcept {
        candidate_last_source_body_change_ = function;
        auto count = std::min(name.size(), candidate_last_source_body_name_.size() - 1);
        while (count < name.size() && count != 0 &&
            (static_cast<unsigned char>(name[count]) & 0xc0) == 0x80) --count;
        std::copy_n(name.data(), count, candidate_last_source_body_name_.data());
        candidate_last_source_body_name_[count] = '\0';
    }
    static std::shared_ptr<ComponentAsyncJitTicket> record_tier_promotion_event_callback(
            void* context, ComponentTierPromotionEvent event, std::uint32_t function) noexcept {
        if (!context) return {};
        auto& profile = *static_cast<ComponentCostProfile*>(context);
        profile.record_tier_promotion_event(event,function);
        if (event == ComponentTierPromotionEvent::JitFeedbackThreshold)
            return profile.request_tiers_.register_async_jit_ticket(function);
        return {};
    }
    void record_native_trace_attempt(std::uint32_t function) noexcept {
        add(native_trace_attempts_,1);
        if(function<function_tiers_.size()) add(function_tiers_[function].trace_attempts,1);
        request_tiers_.record_trace_attempt();
    }
    void record_native_trace_exit(std::uint32_t function,
                                  ComponentNativeExit exit = ComponentNativeExit::InvalidCursor) noexcept {
        // A trace exit never creates an attempt. Attempts are entry events;
        // repairing a missing entry here would make malformed diagnostics
        // look valid and hide producer ordering bugs.
        if (function<function_tiers_.size()) {
            auto& tiers = function_tiers_[function];
            if (tiers.trace_attempts <= tiers.trace_exits) add(native_trace_orphan_exits_,1);
        } else if (native_trace_attempts_ <= native_trace_exits_) {
            add(native_trace_orphan_exits_,1);
        }
        add(native_trace_exits_,1);
        const auto reason = static_cast<unsigned>(exit);
        request_tiers_.record_trace_exit(reason);
        if (reason < native_trace_exit_reasons_.size()) add(native_trace_exit_reasons_[reason], 1);
        if(function<function_tiers_.size()) add(function_tiers_[function].trace_exits,1);
    }
    void record_native_trace_completion(std::uint64_t count,std::uint32_t function=UINT32_MAX) noexcept {
        // Completion is not an entry event. Keep it observable, but mark a
        // completion without a matching attempt as malformed instead of
        // estimating an attempt from the work count.
        if (count!=0 && ((function<function_tiers_.size() &&
                          function_tiers_[function].trace_attempts==0) ||
                         (function>=function_tiers_.size() && native_trace_attempts_==0)))
            add(native_trace_orphan_completions_,1);
        add(native_trace_completed_instructions_,count);
        // A published trace suffix consists of native opcode commits; reuse
        // this checked completion boundary for the trace tier total.
        add(native_opcode_completions_,count);
        add(native_opcode_completions_by_tier_[3],count);
        request_tiers_.record_trace_completion(count);
        if(function<native_opcode_completions_by_function_.size())
            add(native_opcode_completions_by_function_[function],count);
        if(function<function_tiers_.size()) {
            add(function_tiers_[function].trace_instructions,count);
        }
    }
    void record_native_instructions(std::uint64_t count,std::uint32_t function=UINT32_MAX) noexcept {
        add(native_instructions_, count);
        if(function<native_instructions_by_function_.size()) add(native_instructions_by_function_[function],count);
    }
    void record_native_opcode_attempts(std::uint64_t count,std::uint32_t function=UINT32_MAX,
            RootedNativeTier tier=RootedNativeTier::Baseline,bool trace=false,bool borrowed=false) noexcept {
        add(native_opcode_attempts_,count);
        add(native_opcode_attempts_by_tier_[trace?3u:static_cast<unsigned>(tier)],count);
        if(function<native_opcode_attempts_by_function_.size()) add(native_opcode_attempts_by_function_[function],count);
        if(function<function_tiers_.size() && !trace) {
            auto& tiers=function_tiers_[function];
            if(borrowed) add(tiers.borrowed_opcode_attempts[static_cast<unsigned>(tier)],count);
            else add(tiers.rooted_opcode_attempts[static_cast<unsigned>(tier)],count);
        }
        request_tiers_.record_opcode_event(trace?3u:static_cast<unsigned>(tier),count,false);
    }
    void record_native_opcode_completions(std::uint64_t count,std::uint32_t function,
            RootedNativeTier tier,bool trace,bool borrowed) noexcept {
        add(native_opcode_completions_,count);
        const auto index=trace ? 3u : static_cast<unsigned>(tier);
        add(native_opcode_completions_by_tier_[index],count);
        if(function<native_opcode_completions_by_function_.size())
            add(native_opcode_completions_by_function_[function],count);
        if(function<function_tiers_.size() && !trace) {
            auto& tiers=function_tiers_[function];
            if(borrowed) add(tiers.borrowed_completed_instructions[static_cast<unsigned>(tier)],count);
            else add(tiers.completed_instructions[static_cast<unsigned>(tier)],count);
        }
        if(count)
            request_tiers_.record_opcode_event(trace?3u:static_cast<unsigned>(tier),count,true);
    }
    void record_native_handoff() noexcept {
        add(native_handoffs_, 1);
        request_tiers_.record_native_handoff();
    }
    void record_deoptimization() noexcept {
        add(deoptimizations_, 1);
        request_tiers_.record_deoptimization();
    }
    void record_checked_dispatch_step(std::uint32_t function=UINT32_MAX) noexcept {
        add(checked_dispatch_steps_, 1);
        if(function<checked_dispatch_steps_by_function_.size())
            add(checked_dispatch_steps_by_function_[function], 1);
    }
    void record_checked_loop_step(std::uint32_t function=UINT32_MAX) noexcept {
        add(checked_loop_steps_, 1);
        if(function<checked_loop_steps_by_function_.size())
            add(checked_loop_steps_by_function_[function], 1);
    }
    void record_checked_attempt(std::uint32_t function=UINT32_MAX) noexcept {
        add(checked_attempts_, 1);
        if(function<checked_attempts_by_function_.size())
            add(checked_attempts_by_function_[function], 1);
    }
    void record_checked_dispatch_opcode(std::uint32_t function,std::uint32_t opcode) noexcept {
        if(opcode<checked_dispatch_opcode_counts_.size())
            add(checked_dispatch_opcode_counts_[opcode],1);
        if(opcode>=256){add(checked_dispatch_opcode_owner_drops_,1);return;}
        const auto key=(static_cast<std::uint64_t>(function)<<8)|opcode;
        auto slot=static_cast<std::size_t>((key*0x9e3779b97f4a7c15ULL)>>(64-12));
        for(std::size_t probe=0;probe<checked_dispatch_opcode_owners_.size();++probe){
            auto& entry=checked_dispatch_opcode_owners_[(slot+probe)&(checked_dispatch_opcode_owners_.size()-1)];
            if(entry.key==key){add(entry.count,1);return;}
            if(entry.key==UINT64_MAX){entry.key=key;entry.count=1;return;}
        }
        add(checked_dispatch_opcode_owner_drops_,1);
    }
    void record_native_host_call() noexcept { add(native_host_calls_, 1); }
    void record_native_host_handoff() noexcept { add(native_host_handoffs_, 1); }
    void record_native_host_completion() noexcept { add(native_host_completions_, 1); }
    void record_native_direct_call() noexcept { add(native_direct_calls_, 1); }
    void record_native_call_child(std::uint32_t function,std::uint64_t cpu_ns) noexcept {
        if(function>=native_call_child_by_function_.size())return;
        auto& counter=native_call_child_by_function_[function];
        add(counter.calls,1);
        // A sampled profile must not mix an exact child interval with sampled
        // phase/function fields. Retain the exact invocation count, but leave
        // CPU unpublished just like other non-sampled timing owners.
        if(!sample_period_)add(counter.cpu_ns,cpu_ns);
    }
    void record_native_direct_completion(std::uint32_t target=UINT32_MAX) noexcept {
        add(native_direct_completions_, 1);
        if(target<native_direct_completion_targets_.size())
            add(native_direct_completion_targets_[target],1);
    }
    void record_native_direct_fallback() noexcept {
        add(native_direct_fallbacks_, 1);
        request_tiers_.record_direct_fallback();
    }
    void record_checked_native_call_fallback(CheckedNativeCallFallbackReason reason,
                                             std::uint32_t function=UINT32_MAX) noexcept {
        add(checked_native_call_fallbacks_, 1);
        const auto index = static_cast<std::size_t>(reason);
        if (index >= checked_native_call_fallback_reasons_.size()) std::terminate();
        add(checked_native_call_fallback_reasons_[index], 1);
        const auto key=(static_cast<std::uint64_t>(function)<<8)|index;
        auto slot=static_cast<std::size_t>((key*0x9e3779b97f4a7c15ULL)>>(64-12));
        for(std::size_t probe=0;probe<checked_native_fallback_owners_.size();++probe){
            auto& entry=checked_native_fallback_owners_[(slot+probe)&(checked_native_fallback_owners_.size()-1)];
            if(entry.key==key){add(entry.count,1);break;}
            if(entry.key==UINT64_MAX){entry.key=key;entry.count=1;break;}
            if(probe+1==checked_native_fallback_owners_.size())add(checked_native_fallback_owner_drops_,1);
        }
        request_tiers_.record_checked_native_call_fallback(reason);
    }
    void record_direct_dispatch_class(std::uint8_t value) noexcept {
        if(value<direct_dispatch_classes_.size()) add(direct_dispatch_classes_[value],1);
    }
    void record_async_fused_entry() noexcept { add(async_fused_entries_, 1); }
    void record_async_fused_completion() noexcept { add(async_fused_completions_, 1); }
    void record_async_direct_result_completion() noexcept {
        record_async_fused_completion();
        add(async_direct_result_completions_, 1);
    }
    void record_async_scheduler_child() noexcept { add(async_scheduler_children_, 1); }
    void record_native_indirect_activation() noexcept { add(native_indirect_activations_, 1); }
    void record_native_indirect_frame_activation() noexcept { add(native_indirect_frame_activations_, 1); }
    void record_native_indirect_fallback() noexcept {
        add(native_indirect_fallbacks_, 1);
        request_tiers_.record_indirect_fallback();
    }
    void record_native_indirect_fallback_reason(std::uint32_t reason) noexcept {
        if(reason<native_indirect_fallback_reasons_.size())add(native_indirect_fallback_reasons_[reason],1);
    }
    void record_native_indirect_failure(std::string_view message) noexcept {
        const auto count=std::min(message.size(),native_indirect_last_failure_.size()-1);
        std::copy_n(message.data(),count,native_indirect_last_failure_.data());
        native_indirect_last_failure_[count]='\0';
    }
    void record_async_fused_target(std::uint32_t function) noexcept { if(function<async_fused_targets_.size())add(async_fused_targets_[function],1); }
    void record_async_scheduler_target(std::uint32_t function) noexcept { if(function<async_scheduler_targets_.size())add(async_scheduler_targets_[function],1); }
    void record_native_scalar_leaf_completion() noexcept { add(native_scalar_leaf_completions_, 1); }
    void record_native_machine_call_completion() noexcept { add(native_machine_call_completions_, 1); }
    void record_native_machine_exit(std::uint32_t function, std::uint32_t exit,
        std::uint32_t reason, std::uint32_t opcode) noexcept {
        if (function < 1024 && exit < 8) add(native_machine_exit_targets_[function * 8 + exit], 1);
        if (exit == 0 && reason < native_machine_handoff_reasons_.size())
            add(native_machine_handoff_reasons_[reason], 1);
        if (opcode < native_machine_exit_opcodes_.size()) add(native_machine_exit_opcodes_[opcode], 1);
    }
    void record_native_machine_handoff_kind(std::uint32_t function, std::uint32_t kind) noexcept {
        if (function < 1024 && kind < 32) add(native_machine_handoff_kinds_[function * 32 + kind], 1);
    }
    void record_native_machine_handoff_path(std::uint32_t function, std::uint32_t reason) noexcept {
        if (function < 1024 && reason < 4) add(native_machine_handoff_paths_[function * 4 + reason], 1);
    }
    void record_native_machine_helper_entry(std::uint32_t function, bool host) noexcept {
        if (function < 1024) add(native_machine_helper_entries_[function * 2 + static_cast<unsigned>(host)], 1);
    }
    void record_native_linear_frame_completion() noexcept { add(native_linear_frame_completions_, 1); }
    void record_native_linear_body_completion() noexcept { add(native_linear_body_completions_, 1); record_native_linear_frame_completion(); }
    void record_native_linear_managed_frame_completion() noexcept { add(native_linear_managed_frame_completions_, 1); record_native_linear_frame_completion(); }
    void record_native_parameter_direct_copy() noexcept { add(native_parameter_direct_copies_, 1); }
    void record_native_parameter_validated_copy() noexcept { add(native_parameter_validated_copies_, 1); }
    void record_native_parameter_owner_copy() noexcept { add(native_parameter_owner_copies_, 1); }
    void record_native_parameter_borrowed_slots(std::size_t slots) noexcept {
        add(native_parameter_borrowed_slots_, slots);
    }
    void record_native_parameter_borrowed_leaf_map_value() noexcept {
        add(native_parameter_borrowed_leaf_map_values_, 1);
    }
    void record_native_parameter_reference_validation() noexcept { add(native_parameter_reference_validations_, 1); }
    void record_native_parameter_reference_leaf() noexcept { add(native_parameter_reference_leaves_, 1); }
    void record_native_parameter_copied_words(std::size_t words) noexcept { add(native_parameter_copied_words_, words); }
    void record_native_parameter_transfer_reject(std::uint32_t reason) noexcept {
        if (reason < native_parameter_transfer_rejects_.size())
            add(native_parameter_transfer_rejects_[reason], 1);
    }
    // Detailed timings belong to the full profile. Sampled profiles time only
    // their selected phase scopes and still record the detailed work counters.
    std::uint64_t diagnostic_clock() { return enabled() && !sample_period_ ? read() : 0; }
    bool sampling_phase_times() const noexcept { return enabled() && sample_period_ != 0; }
    void record_native_parameter_transfer_cpu(std::uint64_t value) noexcept {
        add(native_parameter_transfer_cpu_ns_, value);
        request_tiers_.record_transfer(value);
        unsigned bucket=0;
        auto scaled=value;
        while (scaled>1 && bucket+1<native_parameter_transfer_latency_buckets_.size()) {
            scaled >>= 1;
            ++bucket;
        }
        add(native_parameter_transfer_latency_buckets_[bucket],1);
    }
    void record_native_parameter_preflight_cpu(std::uint64_t value) noexcept { add(native_parameter_preflight_cpu_ns_, value); }
    void record_native_parameter_admission_cpu(std::uint64_t value) noexcept { add(native_parameter_admission_cpu_ns_, value); }
    void record_native_parameter_storage_boundary_cpu(std::uint64_t value) noexcept { add(native_parameter_storage_boundary_cpu_ns_, value); }
    void record_native_parameter_checked_fallback_cpu(std::uint64_t value) noexcept { add(native_parameter_checked_fallback_cpu_ns_, value); }
    void record_native_parameter_owner_setup_cpu(std::uint64_t value) noexcept { add(native_parameter_owner_setup_cpu_ns_, value); }
    void record_native_parameter_initialized_check_cpu(std::uint64_t value) noexcept { add(native_parameter_initialized_check_cpu_ns_, value); }
    void record_native_parameter_validation_cpu(std::uint64_t value) noexcept { add(native_parameter_validation_cpu_ns_, value); }
    void record_native_parameter_staging_cpu(std::uint64_t value) noexcept { add(native_parameter_staging_cpu_ns_, value); }
    void record_native_parameter_publication_cpu(std::uint64_t value) noexcept { add(native_parameter_publication_cpu_ns_, value); }
    void record_native_call_frame_setup_cpu(std::uint64_t value) noexcept { add(native_call_frame_setup_cpu_ns_, value); }
    void record_native_call_frame_traversal_cpu(std::uint64_t value) noexcept { add(native_call_frame_traversal_cpu_ns_, value); }
    void record_native_call_frame_storage_push_cpu(std::uint64_t value) noexcept { add(native_call_frame_storage_push_cpu_ns_, value); }
    void record_native_call_frame_record_cpu(std::uint64_t value) noexcept { add(native_call_frame_record_cpu_ns_, value); }
    void record_native_call_storage_push(bool overflow,bool rejected,bool segment_growth,bool record_growth) noexcept {
        add(native_call_storage_push_attempts_,1);
        if(overflow)add(native_call_storage_push_overflows_,1);
        if(rejected)add(native_call_storage_push_rejections_,1);
        if(segment_growth)add(native_call_storage_push_segment_growths_,1);
        if(record_growth)add(native_call_storage_push_record_growths_,1);
        if(!overflow && !rejected && !segment_growth && !record_growth)
            add(native_call_storage_push_reuses_,1);
    }
    void record_native_call_publication_cpu(std::uint64_t value) noexcept { add(native_call_publication_cpu_ns_, value); }
    void record_native_call_capture_publication_cpu(std::uint64_t value) noexcept { add(native_call_capture_publication_cpu_ns_, value); }
    void record_native_call_identity_publication_cpu(std::uint64_t value) noexcept { add(native_call_identity_publication_cpu_ns_, value); }
    void record_native_call_parent_publication_cpu(std::uint64_t value) noexcept { add(native_call_parent_publication_cpu_ns_, value); }
    void record_native_linear_execution_cpu(std::uint64_t value) noexcept { add(native_linear_execution_cpu_ns_, value); }
    void record_native_managed_frame_activation(std::uint32_t function) noexcept {
        add(native_managed_frame_activations_, 1);
        if(function<native_managed_frame_targets_.size()) add(native_managed_frame_targets_[function], 1);
    }
    void record_native_managed_frame_reason(std::uint32_t reason) noexcept {
        if(reason<native_managed_frame_reasons_.size())add(native_managed_frame_reasons_[reason],1);
    }
    void record_native_linear_reject(std::uint32_t reason) noexcept {
        if(reason<native_linear_rejects_.size())add(native_linear_rejects_[reason],1);
    }
    void record_native_linear_body_reason(std::uint32_t reason) noexcept {
        if(reason<native_linear_body_reasons_.size())add(native_linear_body_reasons_[reason],1);
    }
    void record_native_linear_frame_miss(std::uint32_t reason) noexcept {
        if(reason<native_linear_frame_misses_.size())add(native_linear_frame_misses_[reason],1);
    }
    void record_native_direct_eligibility_reject(std::uint32_t reason) noexcept {
        if(reason<native_direct_eligibility_rejects_.size())add(native_direct_eligibility_rejects_[reason],1);
    }
    void record_native_direct_eligibility_transient_reject() noexcept {
        add(native_direct_eligibility_transient_rejects_, 1);
    }
    void record_native_direct_eligibility_target(std::uint32_t reason,std::uint32_t function) noexcept {
        if(reason<16 && function<1024)add(native_direct_eligibility_targets_[reason*1024+function],1);
    }
    void record_native_direct_eligibility_root(std::uint32_t reason,std::uint32_t function) noexcept {
        if(reason<16 && function<1024)add(native_direct_eligibility_roots_[reason*1024+function],1);
    }
    void record_native_direct_eligibility_opcode(std::uint32_t opcode) noexcept {
        if(opcode<native_direct_eligibility_opcodes_.size())add(native_direct_eligibility_opcodes_[opcode],1);
    }
    void record_native_direct_reject(std::uint32_t reason) noexcept {
        if(reason<native_direct_rejects_.size())add(native_direct_rejects_[reason],1);
    }
    void record_native_machine_reject(std::uint32_t reason) noexcept {
        if(reason<native_machine_rejects_.size())add(native_machine_rejects_[reason],1);
    }
    void record_native_machine_reject_opcode(std::uint32_t opcode) noexcept {
        if(opcode<native_machine_reject_opcodes_.size())add(native_machine_reject_opcodes_[opcode],1);
    }
    void record_native_machine_failure(std::string_view message) noexcept {
        const auto count=std::min(message.size(),native_machine_last_failure_.size()-1);
        std::copy_n(message.data(),count,native_machine_last_failure_.data());
        native_machine_last_failure_[count]='\0';
    }
    void record_native_linear_reject_opcode(std::uint32_t opcode) noexcept {
        if(opcode<native_linear_reject_opcodes_.size())add(native_linear_reject_opcodes_[opcode],1);
    }
    void record_native_linear_failure(std::string_view message) noexcept {
        const auto count=std::min(message.size(),native_linear_last_failure_.size()-1);
        std::copy_n(message.data(),count,native_linear_last_failure_.data());
        native_linear_last_failure_[count]='\0';
    }
    void record_native_host_handoff_identity(std::uint32_t module,std::uint32_t ordinal) noexcept {
        if(module<256 && ordinal<256) add(native_host_handoff_identities_[module*256+ordinal],1);
    }
    void record_native_direct_handoff_target(std::uint32_t target) noexcept {
        if(target<native_direct_handoff_targets_.size()) add(native_direct_handoff_targets_[target],1);
    }
    void record_native_handoff_opcode(std::uint32_t opcode) noexcept {
        if(opcode < native_handoff_opcodes_.size()) add(native_handoff_opcodes_[opcode], 1);
    }
    void record_native_handoff_reason(std::uint32_t reason) noexcept {
        if(reason < native_handoff_reasons_.size()) add(native_handoff_reasons_[reason], 1);
    }
    void record_boundary_action(unsigned action, std::uint64_t steps=0, unsigned function=UINT32_MAX) noexcept {
        if (action < boundary_actions_.size()) {
            add(boundary_actions_[action], 1);
            add(boundary_steps_[action], steps);
            boundary_max_steps_[action]=std::max(boundary_max_steps_[action], steps);
            if (function < boundary_functions_.size()) add(boundary_functions_[function][action], 1);
        }
    }
    std::uint64_t clock_reads() const noexcept{return reads_;}
    template<class String>
    void bind_impl(std::span<const String> names,std::uint32_t entry_function,
              std::span<const std::uint64_t> source_offsets,
              std::span<const String> source_paths){
        if(!enabled())return;
        if(current_ || turn_ || live_scopes_ || reads_ || bound_ || thread_!=std::this_thread::get_id())throw std::logic_error("component CPU function binding requires its unused owner");
        std::vector<Counter> functions(names.size());
        std::vector<std::uint64_t> segments(names.size());
        std::vector<std::uint64_t> exclusive_cpu(names.size());
        std::vector<TierCounters> tiers(names.size());
        std::vector<std::array<std::uint64_t,4>> boundaries(names.size());
        std::vector<std::string> owned_names;
        owned_names.reserve(names.size());
        for(const auto& name:names) owned_names.emplace_back(name.data(),name.size());
        functions_=std::move(functions);segments_=std::move(segments);
        function_exclusive_cpu_ns_=std::move(exclusive_cpu);
        boundary_functions_=std::move(boundaries);owned_names_=std::move(owned_names);names_=owned_names_;
        source_offsets_.assign(source_offsets.begin(),source_offsets.end());
        source_paths_.clear();source_paths_.reserve(source_paths.size());
        for(const auto& path:source_paths) source_paths_.emplace_back(path.data(),path.size());
        if(!source_offsets_.empty() && source_offsets_.size()!=names.size())
            throw std::invalid_argument("component CPU profile source provenance size mismatch");
        if(!source_paths_.empty() && source_paths_.size()!=names.size())
            throw std::invalid_argument("component CPU profile source module provenance size mismatch");
        function_tiers_=std::move(tiers);
        native_call_by_function_.assign(names.size(),Counter{});
        native_call_child_by_function_.assign(names.size(),Counter{});
        entry_function_=entry_function;bound_=true;
    }
    void bind(std::span<const std::string> names,std::uint32_t entry_function=UINT32_MAX,
              std::span<const std::uint64_t> source_offsets={},
              std::span<const std::string> source_paths={}){
        bind_impl(names,entry_function,source_offsets,source_paths);
    }
    void bind(std::span<const ComponentCandidateString> names,std::uint32_t entry_function=UINT32_MAX,
              std::span<const std::uint64_t> source_offsets={},
              std::span<const ComponentCandidateString> source_paths={}){
        bind_impl(names,entry_function,source_offsets,source_paths);
    }
    void bind(std::initializer_list<std::string> names){
        bind(std::span<const std::string>{names.begin(),names.size()});
    }
    // One capability per runnable job turn; no interval crosses a wait or job switch.
    class FunctionTurn final {
        ComponentCostProfile* owner_=nullptr;
        unsigned function_=UINT32_MAX;
        std::uint64_t start_=0;
        void charge(std::uint64_t end) noexcept {
            if(end<start_)std::terminate();
            add(owner_->functions_[function_].cpu_ns,end-start_);
        }
    public:
        explicit FunctionTurn(ComponentCostProfile* owner) {
            if(!owner || !owner->enabled())return;
            if(owner->turn_ || owner->thread_!=std::this_thread::get_id() || !owner->bound_)std::terminate();
            owner_=owner;owner_->turn_=this;
        }
        FunctionTurn(const FunctionTurn&)=delete;
        FunctionTurn& operator=(const FunctionTurn&)=delete;
        void select(unsigned function) {
            if(!owner_)return;
            if(owner_->turn_!=this || owner_->thread_!=std::this_thread::get_id() || function>=owner_->functions_.size())std::terminate();
            if(owner_->sample_period_)return;
            if(function==function_)return;
            if(owner_->counter_only_){
                function_=function;add(owner_->segments_[function],1);return;
            }
            const auto now=owner_->read();
            if(function_!=UINT32_MAX)charge(now);
            function_=function;start_=now;add(owner_->segments_[function],1);
        }
        ~FunctionTurn() {
            if(!owner_)return;
            if(owner_->turn_!=this || owner_->thread_!=std::this_thread::get_id())std::terminate();
            if(function_!=UINT32_MAX && !owner_->counter_only_)charge(owner_->read());
            owner_->turn_=nullptr;
        }
    };
    class Scope final {
        ComponentCostProfile* owner_=nullptr;
        Scope* parent_=nullptr;
        Phase phase_;
        unsigned function_;
        unsigned attributed_function_=UINT32_MAX;
        bool timed_=false;
        std::uint64_t start_=0,children_=0;
    public:
        Scope(ComponentCostProfile* owner,Phase phase,unsigned function=UINT32_MAX):phase_(phase),function_(function){
            if(!owner || !owner->enabled())return;
            if(static_cast<unsigned>(phase)>=static_cast<unsigned>(Phase::Count))std::terminate();
            if(function!=UINT32_MAX && function>=owner->functions_.size())std::terminate();
            if(owner->thread_!=std::this_thread::get_id())std::terminate();
            owner_=owner;timed_=owner_->counter_only_ ? false : (owner_->sample_period_ ? owner_->select_sample(phase) : timed(phase));
            if(timed_){
                start_=owner_->read();parent_=owner_->current_;
                attributed_function_=function_!=UINT32_MAX ? function_ :
                    (parent_ ? parent_->attributed_function_ : UINT32_MAX);
                owner_->current_=this;
            }
            add(owner_->live_scopes_,1);
        }
        Scope(const Scope&)=delete;
        Scope& operator=(const Scope&)=delete;
        ~Scope(){
            if(!owner_)return;
            if(owner_->thread_!=std::this_thread::get_id() || !owner_->live_scopes_ || owner_->closed_)std::terminate();
            --owner_->live_scopes_;
            auto& result=owner_->counters_[static_cast<unsigned>(phase_)];add(result.calls,1);
            Counter* function_native_call=nullptr;
            if(function_!=UINT32_MAX){
                add(owner_->functions_[function_].calls,1);
                if(phase_==Phase::NativeCall && function_<owner_->native_call_by_function_.size()){
                    function_native_call=&owner_->native_call_by_function_[function_];
                    add(function_native_call->calls,1);
                }
            }
            if(!timed_)return;
            if(owner_->current_!=this)std::terminate();
            const auto end=owner_->read();if(end<start_ || end-start_<children_)std::terminate();
            const auto elapsed=end-start_;
            if(owner_->sample_period_){
                add(result.sampled_calls,1);add(result.sampled_inclusive_cpu_ns,elapsed);
                if(function_native_call){
                    add(function_native_call->sampled_calls,1);
                    add(function_native_call->sampled_inclusive_cpu_ns,elapsed);
                }
            } else {
                const auto exclusive=elapsed-children_;
                add(result.cpu_ns,exclusive);
                if(function_native_call)add(function_native_call->cpu_ns,exclusive);
                if(attributed_function_!=UINT32_MAX)
                    add(owner_->function_exclusive_cpu_ns_[attributed_function_],exclusive);
            }
            if(parent_)add(parent_->children_,elapsed);owner_->current_=parent_;
        }
    };
    class InlineHostEffect final {
        ComponentCostProfile* owner_=nullptr;
        unsigned identity_=256;
        Phase phase_;
        bool timed_=false;
        bool committed_=false;
        std::uint64_t start_=0;
    public:
        InlineHostEffect(ComponentCostProfile* owner, Phase phase,
            std::uint32_t identity=UINT32_MAX) noexcept : phase_(phase) {
            if(!owner || !owner->enabled())return;
            if(static_cast<unsigned>(phase)>=static_cast<unsigned>(Phase::Count) ||
               owner->thread_!=std::this_thread::get_id())std::terminate();
            owner_=owner;
            identity_=identity<256 ? identity : 256;
            add(owner_->live_scopes_,1);
            timed_=!owner_->counter_only_ &&
                (!owner_->sample_period_ || owner_->select_sample(phase_));
            if(timed_)start_=owner_->read();
        }
        InlineHostEffect(const InlineHostEffect&)=delete;
        InlineHostEffect& operator=(const InlineHostEffect&)=delete;
        void commit() noexcept { committed_=true; }
        void discard() noexcept {
            if(!owner_)return;
            if(owner_->thread_!=std::this_thread::get_id() || !owner_->live_scopes_ || owner_->closed_)
                std::terminate();
            --owner_->live_scopes_;
            owner_=nullptr;
        }
        ~InlineHostEffect(){
            if(!owner_)return;
            if(owner_->thread_!=std::this_thread::get_id() || !owner_->live_scopes_ || owner_->closed_)
                std::terminate();
            --owner_->live_scopes_;
            if(!committed_)return;
            auto& result=owner_->inline_host_effects_[identity_];
            add(result.calls,1);
            if(!timed_)return;
            const auto end=owner_->read();
            if(end<start_)std::terminate();
            const auto elapsed=end-start_;
            if(owner_->sample_period_){
                add(result.sampled_calls,1);
                add(result.sampled_inclusive_cpu_ns,elapsed);
            }else add(result.cpu_ns,elapsed);
        }
    };
    void close() noexcept{
        if(closed_)return;
        if(current_ || turn_ || live_scopes_ || (file_ && thread_!=std::this_thread::get_id()))std::terminate();closed_=true;
        if(!file_)return;
        // Worker profiles can open separate streams on the same report.
        // Serialize the entire JSON record, including the final flush.
        static std::mutex report_mutex;
        const std::lock_guard report_lock(report_mutex);
        constexpr std::array names{"dispatch","nativePrepare","native","scalar","call","return","recordRead","recordBuild","recordUpdate",
            "arrayRead","arrayBuild","arrayUpdate","arrayLength","tagged","aggregate","literal",
            "jsonParse","jsonStringify","stringHost","otherHost","capture","global","await","collection","httpInput","httpOutput","boundary","database","filesystem","crypto","scheduler","frameExecution","boundaryAdmission","frameStorageExecution","nativeFrameExecution","checkedLoopExecution","nativeKernel","nativeHost","nativeCall"};
        static_assert(names.size()==static_cast<unsigned>(Phase::Count));
        const char* score_exclusion=counter_only_ ? "false" : "true";
        const char* measurement_mode=counter_only_ ? "counter-only-admission" : (sample_period_ ? "sampled-inclusive-phases" : "inclusive-phases");
        if(sample_period_){
        if(std::fprintf(file_,"{\"schema\":\"vj-component-cost/v50\",\"processId\":%llu,\"performanceScoresExcluded\":%s,\"borrowedCountersOverlapRootedBudget\":true,\"measurementMode\":\"%s\",\"phaseTimesOverlap\":true,\"functionTimingEnabled\":false,\"functionExclusiveTimingMode\":\"disabled-by-sampling\",\"samplingPeriod\":%llu,\"samplingSeed\":%llu,\"clockReads\":%llu,\"phases\":{",static_cast<unsigned long long>(process_id()),score_exclusion,measurement_mode,static_cast<unsigned long long>(sample_period_),static_cast<unsigned long long>(sample_seed_),static_cast<unsigned long long>(reads_))<0)std::terminate();
}else if(std::fprintf(file_,"{\"schema\":\"vj-component-cost/v50\",\"processId\":%llu,\"performanceScoresExcluded\":%s,\"borrowedCountersOverlapRootedBudget\":true,\"functionAndPhaseTimesOverlap\":true,\"functionExclusiveTimingMode\":\"phase-scope-flat\",\"measurementMode\":\"%s\",\"clockReads\":%llu,\"phases\":{",static_cast<unsigned long long>(process_id()),score_exclusion,measurement_mode,static_cast<unsigned long long>(reads_))<0)std::terminate();
        for(unsigned i=0;i<names.size();++i){const auto& item=counters_[i];
            if(std::fprintf(file_,"%s\"%s\":{\"calls\":%llu,\"cpuNs\":",i?",":"",names[i],static_cast<unsigned long long>(item.calls))<0)std::terminate();
            if(sample_period_){
                if(std::fprintf(file_,"null,\"sampledCalls\":%llu,\"sampledInclusiveCpuNs\":%llu}",static_cast<unsigned long long>(item.sampled_calls),static_cast<unsigned long long>(item.sampled_inclusive_cpu_ns))<0)std::terminate();
            }else if(timed(static_cast<Phase>(i))){if(std::fprintf(file_,"%llu}",static_cast<unsigned long long>(item.cpu_ns))<0)std::terminate();}
            else if(std::fprintf(file_,"null}")<0)std::terminate();}
        if(std::fprintf(file_,"},\"detailedTimingEnabled\":%s,\"nativeCallByFunction\":{",
            sample_period_ || counter_only_ ? "false" : "true")<0)std::terminate();
        bool first_native_call_function=true;
        for(unsigned i=0;i<native_call_by_function_.size() && i<names_.size();++i){
            const auto& item=native_call_by_function_[i];
            if(!item.calls && !item.sampled_calls)continue;
            if(std::fprintf(file_,"%s\"%u\":{\"nameHex\":\"",first_native_call_function?"":",",i)<0)std::terminate();
            for(unsigned char c:names_[i])if(std::fprintf(file_,"%02x",c)<0)std::terminate();
            if(std::fputc('"',file_)==EOF)std::terminate();
            if(!source_offsets_.empty()){
                const auto offset=source_offsets_[i];
                if(offset==UINT64_MAX){
                    if(std::fprintf(file_,",\"sourceOffset\":null")<0)std::terminate();
                }else if(std::fprintf(file_,",\"sourceOffset\":%llu",static_cast<unsigned long long>(offset))<0)std::terminate();
            }
            if(!source_paths_.empty()){
                if(std::fprintf(file_,",\"sourcePathHex\":\"")<0)std::terminate();
                for(unsigned char c:source_paths_[i])if(std::fprintf(file_,"%02x",c)<0)std::terminate();
                if(std::fputc('"',file_)==EOF)std::terminate();
            }
            if(std::fprintf(file_,",\"calls\":%llu,\"cpuNs\":",
                static_cast<unsigned long long>(item.calls))<0)std::terminate();
            if(sample_period_){
                if(std::fprintf(file_,"null,\"sampledCalls\":%llu,\"sampledInclusiveCpuNs\":%llu}",
                    static_cast<unsigned long long>(item.sampled_calls),
                    static_cast<unsigned long long>(item.sampled_inclusive_cpu_ns))<0)std::terminate();
            }else if(std::fprintf(file_,"%llu}",static_cast<unsigned long long>(item.cpu_ns))<0)std::terminate();
            first_native_call_function=false;
        }
        if(std::fprintf(file_,"},\"nativeCallChildByFunction\":{")<0)std::terminate();
        bool first_native_call_child=true;
        for(unsigned i=0;i<native_call_child_by_function_.size() && i<names_.size();++i){
            const auto& item=native_call_child_by_function_[i];
            if(!item.calls && !item.sampled_calls)continue;
            if(std::fprintf(file_,"%s\"%u\":{\"nameHex\":\"",first_native_call_child?"":",",i)<0)std::terminate();
            for(unsigned char c:names_[i])if(std::fprintf(file_,"%02x",c)<0)std::terminate();
            if(std::fprintf(file_,"\",\"calls\":%llu,\"cpuNs\":",
                static_cast<unsigned long long>(item.calls))<0)std::terminate();
            if(sample_period_){
                if(std::fprintf(file_,"null}")<0)std::terminate();
            }else if(std::fprintf(file_,"%llu}",
                static_cast<unsigned long long>(item.cpu_ns))<0)std::terminate();
            first_native_call_child=false;
        }
        if(std::fprintf(file_,"},\"hostCalls\":{")<0)std::terminate();
        bool first_host=true;
        for(unsigned i=0;i<host_calls_.size();++i)if(host_calls_[i]){
            if(std::fprintf(file_,"%s\"%u\":%llu",first_host?"":",",i,static_cast<unsigned long long>(host_calls_[i]))<0)std::terminate();
            first_host=false;
        }
        if(std::fprintf(file_,"},\"checkedHostCalls\":{")<0)std::terminate();
        bool first_checked_host=true;
        for(const auto& item:checked_host_calls_)if(item.identity!=UINT64_MAX){
            const auto module=static_cast<std::uint32_t>(item.identity>>32);
            const auto ordinal=static_cast<std::uint32_t>(item.identity);
            if(std::fprintf(file_,"%s\"%u:%u\":%llu",first_checked_host?"":",",module,ordinal,
                static_cast<unsigned long long>(item.calls))<0)std::terminate();
            first_checked_host=false;
        }
        if(std::fprintf(file_,"},\"checkedHostCallDrops\":%llu",
            static_cast<unsigned long long>(checked_host_call_drops_))<0)std::terminate();
        if(std::fprintf(file_,",\"inlineHostEffects\":{\"byIdentity\":{")<0)std::terminate();
        bool first_inline_host=true;
        for(unsigned i=0;i<inline_host_effects_.size();++i){
            const auto& item=inline_host_effects_[i];
            if(!item.calls && !item.sampled_calls)continue;
            char identity[16];
            if(i==256)std::snprintf(identity,sizeof(identity),"unattributed");
            else std::snprintf(identity,sizeof(identity),"%u",i);
            if(std::fprintf(file_,"%s\"%s\":{\"calls\":%llu,\"cpuNs\":",first_inline_host?"":",",identity,
                static_cast<unsigned long long>(item.calls))<0)std::terminate();
            first_inline_host=false;
            if(sample_period_){
                if(std::fprintf(file_,"null,\"sampledCalls\":%llu,\"sampledInclusiveCpuNs\":%llu}",
                    static_cast<unsigned long long>(item.sampled_calls),
                    static_cast<unsigned long long>(item.sampled_inclusive_cpu_ns))<0)std::terminate();
            }else if(counter_only_){
                if(std::fprintf(file_,"null,\"sampledCalls\":0,\"sampledInclusiveCpuNs\":0}")<0)std::terminate();
            }else if(std::fprintf(file_,"%llu,\"sampledCalls\":0,\"sampledInclusiveCpuNs\":0}",
                static_cast<unsigned long long>(item.cpu_ns))<0)std::terminate();
        }
        if(std::fprintf(file_,"}},\"inlineHostTiming\":\"caller-thread CPU around completed inline effects; async worker time is excluded\",\"boundaryActions\":{\"yield\":%llu,\"await\":%llu,\"return\":%llu,\"effect\":%llu},\"boundarySteps\":{\"yield\":%llu,\"await\":%llu,\"return\":%llu,\"effect\":%llu},\"boundaryMaxSteps\":{\"yield\":%llu,\"await\":%llu,\"return\":%llu,\"effect\":%llu},\"clockReadCalibrationMedianNs\":%llu,\"boundaryFunctionActions\":[",
            static_cast<unsigned long long>(boundary_actions_[0]),static_cast<unsigned long long>(boundary_actions_[1]),
            static_cast<unsigned long long>(boundary_actions_[2]),static_cast<unsigned long long>(boundary_actions_[3]),
            static_cast<unsigned long long>(boundary_steps_[0]),static_cast<unsigned long long>(boundary_steps_[1]),
            static_cast<unsigned long long>(boundary_steps_[2]),static_cast<unsigned long long>(boundary_steps_[3]),
            static_cast<unsigned long long>(boundary_max_steps_[0]),static_cast<unsigned long long>(boundary_max_steps_[1]),
            static_cast<unsigned long long>(boundary_max_steps_[2]),static_cast<unsigned long long>(boundary_max_steps_[3]),
            static_cast<unsigned long long>(clock_calibration_ns_))<0)std::terminate();
        for(unsigned i=0;i<boundary_functions_.size();++i){
            const auto& actions=boundary_functions_[i];
            if(std::fprintf(file_,"%s[%llu,%llu,%llu,%llu]",i?",":"",
                static_cast<unsigned long long>(actions[0]),static_cast<unsigned long long>(actions[1]),
                static_cast<unsigned long long>(actions[2]),static_cast<unsigned long long>(actions[3]))<0)std::terminate();
        }
        if(std::fprintf(file_,"],\"execution\":{\"nativeRuns\":%llu,\"nativeHandoffs\":%llu,\"checkedAttempts\":%llu,\"checkedDispatchSteps\":%llu,\"checkedDispatchUnit\":\"validated-opcode-dispatch\",\"checkedLoopSteps\":%llu,\"checkedLoopUnit\":\"checked-loop-budget-quantum-including-terminators\"",
            static_cast<unsigned long long>(native_runs_),static_cast<unsigned long long>(native_handoffs_),
            static_cast<unsigned long long>(checked_attempts_),
            static_cast<unsigned long long>(checked_dispatch_steps_),
            static_cast<unsigned long long>(checked_loop_steps_))<0)std::terminate();
        // Trace counters have two views: process totals and per-function
        // attribution.  The process counters are the authoritative aggregate
        // because callbacks may legitimately carry an unattributed function
        // id (for example while a frame is deoptimizing).  Summing only the
        // function rows drops those events and can recreate the historical
        // impossible-looking state traceInstructions > 0 with
        // traceAttempts == 0.  The rows remain diagnostic attribution only.
        const auto serialized_trace_attempts = native_trace_attempts_;
        const auto serialized_trace_instructions = native_trace_completed_instructions_;
        const auto serialized_trace_exits = native_trace_exits_;
        if(std::fprintf(file_, ",\"rootedNativeEntryAttempts\":{\"baseline\":%llu,\"jit\":%llu,\"optimized\":%llu},\"nativeTraceAttempts\":%llu,\"nativeTraceCompletedInstructions\":%llu,\"nativeTraceExits\":%llu,\"traceAsyncResumeObservations\":%llu,\"unattributedTraceAsyncResumeObservations\":%llu,\"traceOverOptimizedDispatchSelections\":%llu,\"traceAsyncResumeObservationsByTierOwner\":[",
            static_cast<unsigned long long>(rooted_native_entry_attempts_[0]),
            static_cast<unsigned long long>(rooted_native_entry_attempts_[1]),
            static_cast<unsigned long long>(rooted_native_entry_attempts_[2]),
            static_cast<unsigned long long>(serialized_trace_attempts),
            static_cast<unsigned long long>(serialized_trace_instructions),
            static_cast<unsigned long long>(serialized_trace_exits),
            static_cast<unsigned long long>(trace_async_resume_observations_),
            static_cast<unsigned long long>(unattributed_trace_async_resume_observations_),
            static_cast<unsigned long long>(trace_over_optimized_dispatch_selections_))<0)std::terminate();
        for(std::size_t index=0;index<trace_async_resume_owner_observations_.size();++index){
            const auto& row=trace_async_resume_owner_observations_[index];
            if(std::fprintf(file_,"%s{\"ownerId\":%llu,\"function\":%u,\"observations\":%llu}",index?",":"",
                static_cast<unsigned long long>(row.owner),row.function,
                static_cast<unsigned long long>(row.observations))<0)std::terminate();
        }
        if(std::fprintf(file_,"],\"traceAsyncResumeOwnerAttributionDrops\":%llu,\"nativeTraceExitReasons\":{",
            static_cast<unsigned long long>(trace_async_resume_owner_attribution_drops_))<0)std::terminate();
        bool first_trace_reason = true;
        for (unsigned reason = 0; reason < native_trace_exit_reasons_.size(); ++reason) {
            const auto count = native_trace_exit_reasons_[reason];
            if (!count) continue;
            if (std::fprintf(file_, "%s\"%u\":%llu", first_trace_reason ? "" : ",", reason,
                             static_cast<unsigned long long>(count)) < 0) std::terminate();
            first_trace_reason = false;
        }
        if(std::fprintf(file_, "},\"nativeTraceOrphanExits\":%llu,\"nativeTraceOrphanCompletions\":%llu,\"deoptimization\":%llu,\"checkedAttemptsByFunction\":{",
            static_cast<unsigned long long>(native_trace_orphan_exits_),
            static_cast<unsigned long long>(native_trace_orphan_completions_),
            static_cast<unsigned long long>(deoptimizations_))<0)std::terminate();
        bool first_checked_attempt_function=true;
        for(unsigned function=0;function<checked_attempts_by_function_.size();++function){
            const auto count=checked_attempts_by_function_[function];
            if(!count)continue;
            if(!first_checked_attempt_function)std::fputc(',',file_); first_checked_attempt_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"checkedDispatchStepsByFunction\":{")<0)std::terminate();
        bool first_checked_function=true;
        for(unsigned function=0;function<checked_dispatch_steps_by_function_.size();++function){
            const auto count=checked_dispatch_steps_by_function_[function];
            if(!count)continue;
            if(!first_checked_function)std::fputc(',',file_); first_checked_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"checkedLoopStepsByFunction\":{")<0)std::terminate();
        bool first_checked_loop_function=true;
        for(unsigned function=0;function<checked_loop_steps_by_function_.size();++function){
            const auto count=checked_loop_steps_by_function_[function];
            if(!count)continue;
            if(!first_checked_loop_function)std::fputc(',',file_); first_checked_loop_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"checkedDispatchOpcodeCounts\":{")<0)std::terminate();
        bool first_checked_opcode=true;
        for(unsigned i=0;i<checked_dispatch_opcode_counts_.size();++i)if(checked_dispatch_opcode_counts_[i]){
            if(!first_checked_opcode)std::fputc(',',file_); first_checked_opcode=false;
            if(std::fprintf(file_,"\"%u\":%llu",i,static_cast<unsigned long long>(checked_dispatch_opcode_counts_[i]))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"checkedDispatchOpcodeOwnerDrops\":%llu,\"checkedDispatchOpcodesByFunction\":[",
            static_cast<unsigned long long>(checked_dispatch_opcode_owner_drops_))<0)std::terminate();
        bool first_checked_opcode_owner=true;
        for(const auto& entry:checked_dispatch_opcode_owners_)if(entry.key!=UINT64_MAX){
            if(!first_checked_opcode_owner)std::fputc(',',file_);first_checked_opcode_owner=false;
            if(std::fprintf(file_,"{\"function\":%u,\"opcode\":%u,\"count\":%llu}",
                static_cast<unsigned>(entry.key>>8),static_cast<unsigned>(entry.key&0xff),
                static_cast<unsigned long long>(entry.count))<0)std::terminate();
        }
        if(std::fputc(']',file_)==EOF)std::terminate();
        if(std::fprintf(file_,",\"nativeHostCalls\":%llu,\"nativeHostHandoffs\":%llu,\"nativeHostCompletions\":%llu,\"nativeHandoffOpcodes\":{",
            static_cast<unsigned long long>(native_host_calls_),
            static_cast<unsigned long long>(native_host_handoffs_),
            static_cast<unsigned long long>(native_host_completions_))<0)std::terminate();
        bool first_handoff_opcode=true;
        for(unsigned i=0;i<native_handoff_opcodes_.size();++i)if(native_handoff_opcodes_[i]){
            if(std::fprintf(file_,"%s\"%u\":%llu",first_handoff_opcode?"":",",i,static_cast<unsigned long long>(native_handoff_opcodes_[i]))<0)std::terminate();
            first_handoff_opcode=false;
        }
        if(std::fprintf(file_,"},\"nativeHandoffReasons\":{")<0)std::terminate();
        bool first_handoff_reason=true;
        for(unsigned reason=0;reason<native_handoff_reasons_.size();++reason)if(native_handoff_reasons_[reason]){
            if(std::fprintf(file_,"%s\"%u\":%llu",first_handoff_reason?"":",",reason,static_cast<unsigned long long>(native_handoff_reasons_[reason]))<0)std::terminate();
            first_handoff_reason=false;
        }
        if(std::fprintf(file_,"},\"nativeOpcodeAttempts\":%llu,\"nativeOpcodeAttemptsByTier\":{\"baseline\":%llu,\"jit\":%llu,\"optimized\":%llu,\"trace\":%llu},\"nativeOpcodeCompletions\":%llu,\"nativeOpcodeCompletionsByTier\":{\"baseline\":%llu,\"jit\":%llu,\"optimized\":%llu,\"trace\":%llu},\"nativeInstructions\":%llu,\"nativeDirectCalls\":%llu,\"nativeDirectCompletions\":%llu,\"nativeDirectFallbacks\":%llu,\"nativeScalarLeafCompletions\":%llu,\"nativeMachineCallCompletions\":%llu,\"nativeLinearFrameCompletions\":%llu,\"nativeLinearBodyCompletions\":%llu,\"nativeLinearManagedFrameCompletions\":%llu,\"nativeParameterDirectCopies\":%llu,\"nativeParameterOwnerCopies\":%llu,\"nativeParameterValidatedCopies\":%llu,\"nativeParameterBorrowedSlots\":%llu,\"nativeParameterBorrowedLeafMapValues\":%llu,\"nativeParameterReferenceValidations\":%llu,\"nativeParameterReferenceLeaves\":%llu,\"nativeParameterCopiedWords\":%llu,\"nativeParameterTransferCpuNs\":%llu,\"nativeParameterPreflightCpuNs\":%llu,\"nativeParameterAdmissionCpuNs\":%llu,\"nativeParameterStorageBoundaryCpuNs\":%llu,\"nativeParameterCheckedFallbackCpuNs\":%llu,\"nativeParameterOwnerSetupCpuNs\":%llu,\"nativeParameterInitializedCheckCpuNs\":%llu,\"nativeCallFrameSetupCpuNs\":%llu,\"nativeCallFrameTraversalCpuNs\":%llu,\"nativeCallFrameStoragePushCpuNs\":%llu,\"nativeCallFrameRecordCpuNs\":%llu,\"nativeCallStoragePushAttempts\":%llu,\"nativeCallStoragePushReuses\":%llu,\"nativeCallStoragePushSegmentGrowths\":%llu,\"nativeCallStoragePushRecordGrowths\":%llu,\"nativeCallStoragePushOverflows\":%llu,\"nativeCallStoragePushRejections\":%llu,\"nativeCallPublicationCpuNs\":%llu,\"nativeCallCapturePublicationCpuNs\":%llu,\"nativeCallIdentityPublicationCpuNs\":%llu,\"nativeCallParentPublicationCpuNs\":%llu,\"nativeLinearExecutionCpuNs\":%llu,\"nativeManagedFrameActivations\":%llu",
            static_cast<unsigned long long>(native_opcode_attempts_),
            static_cast<unsigned long long>(native_opcode_attempts_by_tier_[0]),
            static_cast<unsigned long long>(native_opcode_attempts_by_tier_[1]),
            static_cast<unsigned long long>(native_opcode_attempts_by_tier_[2]),
            static_cast<unsigned long long>(native_opcode_attempts_by_tier_[3]),
            static_cast<unsigned long long>(native_opcode_completions_),
            static_cast<unsigned long long>(native_opcode_completions_by_tier_[0]),
            static_cast<unsigned long long>(native_opcode_completions_by_tier_[1]),
            static_cast<unsigned long long>(native_opcode_completions_by_tier_[2]),
            static_cast<unsigned long long>(native_opcode_completions_by_tier_[3]),
            static_cast<unsigned long long>(native_instructions_),
            static_cast<unsigned long long>(native_direct_calls_),
            static_cast<unsigned long long>(native_direct_completions_),
            static_cast<unsigned long long>(native_direct_fallbacks_),
            static_cast<unsigned long long>(native_scalar_leaf_completions_),
            static_cast<unsigned long long>(native_machine_call_completions_),
            static_cast<unsigned long long>(native_linear_frame_completions_),
            static_cast<unsigned long long>(native_linear_body_completions_),
            static_cast<unsigned long long>(native_linear_managed_frame_completions_),
            static_cast<unsigned long long>(native_parameter_direct_copies_),
            static_cast<unsigned long long>(native_parameter_owner_copies_),
            static_cast<unsigned long long>(native_parameter_validated_copies_),
            static_cast<unsigned long long>(native_parameter_borrowed_slots_),
            static_cast<unsigned long long>(native_parameter_borrowed_leaf_map_values_),
            static_cast<unsigned long long>(native_parameter_reference_validations_),
            static_cast<unsigned long long>(native_parameter_reference_leaves_),
            static_cast<unsigned long long>(native_parameter_copied_words_),
            static_cast<unsigned long long>(native_parameter_transfer_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_preflight_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_admission_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_storage_boundary_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_checked_fallback_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_owner_setup_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_initialized_check_cpu_ns_),
            static_cast<unsigned long long>(native_call_frame_setup_cpu_ns_),
            static_cast<unsigned long long>(native_call_frame_traversal_cpu_ns_),
            static_cast<unsigned long long>(native_call_frame_storage_push_cpu_ns_),
            static_cast<unsigned long long>(native_call_frame_record_cpu_ns_),
            static_cast<unsigned long long>(native_call_storage_push_attempts_),
            static_cast<unsigned long long>(native_call_storage_push_reuses_),
            static_cast<unsigned long long>(native_call_storage_push_segment_growths_),
            static_cast<unsigned long long>(native_call_storage_push_record_growths_),
            static_cast<unsigned long long>(native_call_storage_push_overflows_),
            static_cast<unsigned long long>(native_call_storage_push_rejections_),
            static_cast<unsigned long long>(native_call_publication_cpu_ns_),
            static_cast<unsigned long long>(native_call_capture_publication_cpu_ns_),
            static_cast<unsigned long long>(native_call_identity_publication_cpu_ns_),
            static_cast<unsigned long long>(native_call_parent_publication_cpu_ns_),
            static_cast<unsigned long long>(native_linear_execution_cpu_ns_),
            static_cast<unsigned long long>(native_managed_frame_activations_))<0)std::terminate();
        if(std::fprintf(file_,",\"nativeParameterTransferRejects\":{")<0)std::terminate();
        bool first_parameter_reject=true;
        for(unsigned reason=0;reason<native_parameter_transfer_rejects_.size();++reason)
            if(native_parameter_transfer_rejects_[reason]){
                if(!first_parameter_reject)std::fputc(',',file_);
                first_parameter_reject=false;
                if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(native_parameter_transfer_rejects_[reason]))<0)std::terminate();
            }
        if(std::fputc('}',file_)==EOF)std::terminate();
        if(std::fprintf(file_,",\"nativeParameterValidationCpuNs\":%llu,\"nativeParameterStagingCpuNs\":%llu,\"nativeParameterPublicationCpuNs\":%llu",
            static_cast<unsigned long long>(native_parameter_validation_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_staging_cpu_ns_),
            static_cast<unsigned long long>(native_parameter_publication_cpu_ns_))<0)std::terminate();
        if(std::fprintf(file_,",\"nativeParameterTransferLatencyUnit\":\"ns\",\"nativeParameterTransferLatencyBucketIndex\":\"floor(log2(value_ns))\",\"nativeParameterTransferLatencyOverflow\":\"bucket-63-saturating\",\"nativeParameterTransferLatencyBuckets\":[")<0)std::terminate();
        for(std::size_t bucket=0;bucket<native_parameter_transfer_latency_buckets_.size();++bucket){
            if(bucket && std::fputc(',',file_)==EOF)std::terminate();
            if(std::fprintf(file_,"%llu",static_cast<unsigned long long>(native_parameter_transfer_latency_buckets_[bucket]))<0)std::terminate();
        }
        if(std::fputc(']',file_)==EOF)std::terminate();
        if(std::fprintf(file_,",\"nativeRunsByFunction\":{")<0)std::terminate();
        bool first_native_run_function=true;
        for(unsigned function=0;function<native_runs_by_function_.size();++function){
            const auto runs=native_runs_by_function_[function];
            if(!runs)continue;
            if(!first_native_run_function)std::fputc(',',file_); first_native_run_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(runs))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeOpcodeAttemptsByFunction\":{")<0)std::terminate();
        bool first_native_opcode_attempt_function=true;
        for(unsigned function=0;function<native_opcode_attempts_by_function_.size();++function){
            const auto attempts=native_opcode_attempts_by_function_[function];
            if(!attempts)continue;
            if(!first_native_opcode_attempt_function)std::fputc(',',file_); first_native_opcode_attempt_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(attempts))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeOpcodeCompletionsByFunction\":{")<0)std::terminate();
        bool first_native_opcode_completion_function=true;
        for(unsigned function=0;function<native_opcode_completions_by_function_.size();++function){
            const auto completions=native_opcode_completions_by_function_[function];
            if(!completions)continue;
            if(!first_native_opcode_completion_function)std::fputc(',',file_); first_native_opcode_completion_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(completions))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeInstructionsByFunction\":{")<0)std::terminate();
        bool first_native_instruction_function=true;
        for(unsigned function=0;function<native_instructions_by_function_.size();++function){
            const auto instructions=native_instructions_by_function_[function];
            if(!instructions)continue;
            if(!first_native_instruction_function)std::fputc(',',file_); first_native_instruction_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(instructions))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeManagedFrameTargets\":{")<0)std::terminate();
        bool first_managed_target=true;
        for(unsigned function=0;function<native_managed_frame_targets_.size();++function){
            const auto count=native_managed_frame_targets_[function];
            if(!count)continue;
            if(!first_managed_target)std::fputc(',',file_); first_managed_target=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeManagedFrameReasons\":{")<0)std::terminate();
        bool first_managed_reason=true;
        for(unsigned reason=0;reason<native_managed_frame_reasons_.size();++reason){
            const auto count=native_managed_frame_reasons_[reason];
            if(!count)continue;
            if(!first_managed_reason)std::fputc(',',file_); first_managed_reason=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineExitTargets\":{")<0)std::terminate();
        bool first_machine_exit_target=true;
        for(unsigned function=0;function<1024;++function)for(unsigned exit=0;exit<8;++exit){
            const auto count=native_machine_exit_targets_[function*8+exit];
            if(!count)continue;
            if(!first_machine_exit_target)std::fputc(',',file_); first_machine_exit_target=false;
            if(std::fprintf(file_,"\"%u:%u\":%llu",function,exit,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineHandoffReasons\":{")<0)std::terminate();
        bool first_machine_handoff_reason=true;
        for(unsigned reason=0;reason<native_machine_handoff_reasons_.size();++reason){
            const auto count=native_machine_handoff_reasons_[reason];
            if(!count)continue;
            if(!first_machine_handoff_reason)std::fputc(',',file_); first_machine_handoff_reason=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineExitOpcodes\":{")<0)std::terminate();
        bool first_machine_exit_opcode=true;
        for(unsigned opcode=0;opcode<native_machine_exit_opcodes_.size();++opcode){
            const auto count=native_machine_exit_opcodes_[opcode];
            if(!count)continue;
            if(!first_machine_exit_opcode)std::fputc(',',file_); first_machine_exit_opcode=false;
            if(std::fprintf(file_,"\"%u\":%llu",opcode,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineHandoffKindsByFunction\":{")<0)std::terminate();
        bool first_machine_handoff_kind=true;
        for(unsigned function=0;function<1024;++function)for(unsigned kind=0;kind<32;++kind){
            const auto count=native_machine_handoff_kinds_[function*32+kind];
            if(!count)continue;
            if(!first_machine_handoff_kind)std::fputc(',',file_); first_machine_handoff_kind=false;
            if(std::fprintf(file_,"\"%u:%u\":%llu",function,kind,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineHandoffPathsByFunction\":{")<0)std::terminate();
        bool first_machine_handoff_path=true;
        for(unsigned function=0;function<1024;++function)for(unsigned reason=1;reason<4;++reason){
            const auto count=native_machine_handoff_paths_[function*4+reason];
            if(!count)continue;
            if(!first_machine_handoff_path)std::fputc(',',file_); first_machine_handoff_path=false;
            if(std::fprintf(file_,"\"%u:%u\":%llu",function,reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineHelperEntriesByFunction\":{")<0)std::terminate();
        bool first_machine_helper_entry=true;
        for(unsigned function=0;function<1024;++function)for(unsigned host=0;host<2;++host){
            const auto count=native_machine_helper_entries_[function*2+host];
            if(!count)continue;
            if(!first_machine_helper_entry)std::fputc(',',file_); first_machine_helper_entry=false;
            if(std::fprintf(file_,"\"%u:%u\":%llu",function,host,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeLinearRejects\":{")<0)std::terminate();
        bool first_linear_reject=true;
        for(unsigned reason=0;reason<native_linear_rejects_.size();++reason){
            const auto count=native_linear_rejects_[reason];
            if(!count)continue;
            if(!first_linear_reject)std::fputc(',',file_); first_linear_reject=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeLinearBodyReasons\":{")<0)std::terminate();
        bool first_linear_body_reason=true;
        for(unsigned reason=0;reason<native_linear_body_reasons_.size();++reason){
            const auto count=native_linear_body_reasons_[reason];
            if(!count)continue;
            if(!first_linear_body_reason)std::fputc(',',file_); first_linear_body_reason=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeLinearFrameMisses\":{")<0)std::terminate();
        bool first_linear_frame_miss=true;
        for(unsigned reason=0;reason<native_linear_frame_misses_.size();++reason){
            const auto count=native_linear_frame_misses_[reason];
            if(!count)continue;
            if(!first_linear_frame_miss)std::fputc(',',file_); first_linear_frame_miss=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"checkedNativeCallFallbacks\":%llu,\"checkedNativeCallFallbackReasons\":{",
            static_cast<unsigned long long>(checked_native_call_fallbacks_))<0)std::terminate();
        bool first_checked_native_fallback_reason=true;
        for(std::size_t reason=0;reason<checked_native_call_fallback_reasons_.size();++reason){
            const auto count=checked_native_call_fallback_reasons_[reason];
            if(!count)continue;
            if(std::fprintf(file_,"%s\"%zu\":%llu",first_checked_native_fallback_reason?"":",",reason,
                static_cast<unsigned long long>(count))<0)std::terminate();
            first_checked_native_fallback_reason=false;
        }
        if(std::fprintf(file_,"},\"checkedNativeCallFallbackOwnerDrops\":%llu,\"checkedNativeCallFallbacksByFunction\":[",
            static_cast<unsigned long long>(checked_native_fallback_owner_drops_))<0)std::terminate();
        bool first_checked_fallback_owner=true;
        for(const auto& entry:checked_native_fallback_owners_)if(entry.key!=UINT64_MAX){
            if(!first_checked_fallback_owner)std::fputc(',',file_);first_checked_fallback_owner=false;
            if(std::fprintf(file_,"{\"function\":%u,\"reason\":%u,\"count\":%llu}",
                static_cast<unsigned>(entry.key>>8),static_cast<unsigned>(entry.key&0xff),
                static_cast<unsigned long long>(entry.count))<0)std::terminate();
        }
        if(std::fputc(']',file_)==EOF)std::terminate();
        if(std::fprintf(file_,",\"nativeIndirectActivations\":%llu,\"nativeIndirectFrameActivations\":%llu,\"nativeIndirectFallbacks\":%llu,\"nativeIndirectFallbackReasons\":{",
            static_cast<unsigned long long>(native_indirect_activations_),
            static_cast<unsigned long long>(native_indirect_frame_activations_),
            static_cast<unsigned long long>(native_indirect_fallbacks_))<0)std::terminate();
        bool first_indirect_reason=true;
        for(unsigned reason=0;reason<native_indirect_fallback_reasons_.size();++reason)if(native_indirect_fallback_reasons_[reason]){
            if(std::fprintf(file_,"%s\"%u\":%llu",first_indirect_reason?"":",",reason,static_cast<unsigned long long>(native_indirect_fallback_reasons_[reason]))<0)std::terminate();
            first_indirect_reason=false;
        }
        if(std::fprintf(file_,"},\"nativeIndirectLastFailure\":\"")<0)std::terminate();
        for(const char* at=native_indirect_last_failure_.data();*at;++at){
            if(*at=='\\' || *at=='\"')std::fputc('\\',file_);
            std::fputc(*at,file_);
        }
        if(std::fprintf(file_,"\",\"asyncFusedEntries\":%llu,\"asyncFusedCompletions\":%llu,\"asyncDirectResultCompletions\":%llu,\"asyncSchedulerChildren\":%llu,\"asyncFusedTargets\":{",
            static_cast<unsigned long long>(async_fused_entries_),
            static_cast<unsigned long long>(async_fused_completions_),
            static_cast<unsigned long long>(async_direct_result_completions_),
            static_cast<unsigned long long>(async_scheduler_children_))<0)std::terminate();
        bool first_async_fused_target=true;
        for(unsigned function=0;function<async_fused_targets_.size();++function)if(async_fused_targets_[function]){
            if(!first_async_fused_target)std::fputc(',',file_);first_async_fused_target=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(async_fused_targets_[function]))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"asyncSchedulerTargets\":{")<0)std::terminate();
        bool first_async_scheduler_target=true;
        for(unsigned function=0;function<async_scheduler_targets_.size();++function)if(async_scheduler_targets_[function]){
            if(!first_async_scheduler_target)std::fputc(',',file_);first_async_scheduler_target=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(async_scheduler_targets_[function]))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeDirectRejects\":{")<0)std::terminate();
        bool first_direct_reject=true;
        for(unsigned reason=0;reason<native_direct_rejects_.size();++reason){
            const auto count=native_direct_rejects_[reason];
            if(!count)continue;
            if(!first_direct_reject)std::fputc(',',file_); first_direct_reject=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"directDispatchClasses\":{\"managed\":%llu,\"nativeSynchronous\":%llu,\"asynchronous\":%llu},\"nativeDirectEligibilityRejects\":{",
            static_cast<unsigned long long>(direct_dispatch_classes_[0]),
            static_cast<unsigned long long>(direct_dispatch_classes_[1]),
            static_cast<unsigned long long>(direct_dispatch_classes_[2]))<0)std::terminate();
        bool first_eligibility_reject=true;
        for(unsigned reason=0;reason<native_direct_eligibility_rejects_.size();++reason){
            const auto count=native_direct_eligibility_rejects_[reason];
            if(!count)continue;
            if(!first_eligibility_reject)std::fputc(',',file_); first_eligibility_reject=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineRejects\":{")<0)std::terminate();
        bool first_machine_reject=true;
        for(unsigned reason=0;reason<native_machine_rejects_.size();++reason){
            const auto count=native_machine_rejects_[reason];
            if(!count)continue;
            if(!first_machine_reject)std::fputc(',',file_); first_machine_reject=false;
            if(std::fprintf(file_,"\"%u\":%llu",reason,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineRejectOpcodes\":{")<0)std::terminate();
        bool first_machine_opcode=true;
        for(unsigned opcode=0;opcode<native_machine_reject_opcodes_.size();++opcode){
            const auto count=native_machine_reject_opcodes_[opcode];
            if(!count)continue;
            if(!first_machine_opcode)std::fputc(',',file_); first_machine_opcode=false;
            if(std::fprintf(file_,"\"%u\":%llu",opcode,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeMachineLastFailure\":\"")<0)std::terminate();
        for(const char* at=native_machine_last_failure_.data();*at;++at){
            if(*at=='\\' || *at=='\"')std::fputc('\\',file_);
            std::fputc(*at,file_);
        }
        if(std::fprintf(file_,"\",\"nativeDirectEligibilityTransientRejects\":%llu,\"nativeDirectEligibilityTargets\":{",
            static_cast<unsigned long long>(native_direct_eligibility_transient_rejects_))<0)std::terminate();
        bool first_eligibility_target=true;
        for(unsigned reason=0;reason<16;++reason)for(unsigned function=0;function<1024;++function){
            const auto count=native_direct_eligibility_targets_[reason*1024+function];
            if(!count)continue;
            if(!first_eligibility_target)std::fputc(',',file_); first_eligibility_target=false;
            if(std::fprintf(file_,"\"%u:%u\":%llu",reason,function,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeDirectEligibilityRoots\":{")<0)std::terminate();
        bool first_eligibility_root=true;
        for(unsigned reason=0;reason<16;++reason)for(unsigned function=0;function<1024;++function){
            const auto count=native_direct_eligibility_roots_[reason*1024+function];
            if(!count)continue;
            if(!first_eligibility_root)std::fputc(',',file_); first_eligibility_root=false;
            if(std::fprintf(file_,"\"%u:%u\":%llu",reason,function,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeDirectEligibilityOpcodes\":{")<0)std::terminate();
        bool first_eligibility_opcode=true;
        for(unsigned opcode=0;opcode<native_direct_eligibility_opcodes_.size();++opcode){
            const auto count=native_direct_eligibility_opcodes_[opcode];
            if(!count)continue;
            if(!first_eligibility_opcode)std::fputc(',',file_); first_eligibility_opcode=false;
            if(std::fprintf(file_,"\"%u\":%llu",opcode,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeLinearRejectOpcodes\":{")<0)std::terminate();
        bool first_linear_opcode=true;
        for(unsigned opcode=0;opcode<native_linear_reject_opcodes_.size();++opcode){
            const auto count=native_linear_reject_opcodes_[opcode];
            if(!count)continue;
            if(!first_linear_opcode)std::fputc(',',file_); first_linear_opcode=false;
            if(std::fprintf(file_,"\"%u\":%llu",opcode,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeLinearLastFailure\":\"")<0)std::terminate();
        for(const char* at=native_linear_last_failure_.data();*at;++at){
            if(*at=='\\' || *at=='\"')std::fputc('\\',file_);
            std::fputc(*at,file_);
        }
        if(std::fprintf(file_,"\",\"nativeHostHandoffIdentities\":{")<0)std::terminate();
        bool first_handoff_identity=true;
        for(unsigned module=0;module<256;++module)for(unsigned ordinal=0;ordinal<256;++ordinal){
            const auto count=native_host_handoff_identities_[module*256+ordinal];
            if(!count)continue;
            if(std::fprintf(file_,"%s\"%u:%u\":%llu",first_handoff_identity?"":",",module,ordinal,static_cast<unsigned long long>(count))<0)std::terminate();
            first_handoff_identity=false;
        }
        if(std::fprintf(file_,"},\"nativeDirectHandoffTargets\":{")<0)std::terminate();
        bool first_direct_target=true;
        for(unsigned target=0;target<native_direct_handoff_targets_.size();++target){
            const auto count=native_direct_handoff_targets_[target];
            if(!count)continue;
            if(std::fprintf(file_,"%s\"%u\":%llu",first_direct_target?"":",",target,static_cast<unsigned long long>(count))<0)std::terminate();
            first_direct_target=false;
        }
        if(std::fprintf(file_,"},\"nativeDirectCompletionTargets\":{")<0)std::terminate();
        bool first_direct_completion_target=true;
        for(unsigned target=0;target<native_direct_completion_targets_.size();++target){
            const auto count=native_direct_completion_targets_[target];
            if(!count)continue;
            if(std::fprintf(file_,"%s\"%u\":%llu",first_direct_completion_target?"":",",target,static_cast<unsigned long long>(count))<0)std::terminate();
            first_direct_completion_target=false;
        }
        if(std::fprintf(file_,"}},\"entryFunction\":%u,\"functions\":[",entry_function_)<0)std::terminate();
        for(unsigned i=0;i<functions_.size();++i){
            const auto& counter=functions_[i];
            if(std::fprintf(file_,"%s{\"id\":%u,\"nameHex\":\"",i?",":"",i)<0)std::terminate();
            for(unsigned char c:names_[i])if(std::fprintf(file_,"%02x",c)<0)std::terminate();
            const auto& tiers=function_tiers_[i];
            if(std::fprintf(file_,"\",\"rootedTierAttempts\":[%llu,%llu,%llu],\"rootedTierInstructions\":[%llu,%llu,%llu],\"rootedTierCompletedInstructions\":[%llu,%llu,%llu],\"nativeTraceAttempts\":%llu,\"nativeTraceInstructions\":%llu,\"nativeTraceExits\":%llu,\"traceAsyncResumeObservations\":%llu,\"traceOverOptimizedDispatchSelections\":%llu",
                static_cast<unsigned long long>(tiers.attempts[0]),static_cast<unsigned long long>(tiers.attempts[1]),
                static_cast<unsigned long long>(tiers.attempts[2]),static_cast<unsigned long long>(tiers.instructions[0]),
                static_cast<unsigned long long>(tiers.instructions[1]),static_cast<unsigned long long>(tiers.instructions[2]),
                static_cast<unsigned long long>(tiers.completed_instructions[0]),
                static_cast<unsigned long long>(tiers.completed_instructions[1]),
                static_cast<unsigned long long>(tiers.completed_instructions[2]),
                static_cast<unsigned long long>(tiers.trace_attempts),
                static_cast<unsigned long long>(tiers.trace_instructions),
                static_cast<unsigned long long>(tiers.trace_exits),
                static_cast<unsigned long long>(tiers.trace_async_resume_observations),
                static_cast<unsigned long long>(tiers.trace_over_optimized_dispatch_selections))<0)std::terminate();
            if(std::fputs(",\"promotionEvents\":{",file_)==EOF)std::terminate();
            for(unsigned event=0;event<tiers.promotion_events.size();++event)
                if(std::fprintf(file_,"%s\"%s\":%llu",event?",":"",
                    component_tier_promotion_event_name(static_cast<ComponentTierPromotionEvent>(event)),
                    static_cast<unsigned long long>(tiers.promotion_events[event]))<0)std::terminate();
            if(std::fputc('}',file_)==EOF)std::terminate();
            if(std::fprintf(file_,",\"rootedTierOpcodeAttempts\":[%llu,%llu,%llu],\"borrowedTierAttempts\":[%llu,%llu,%llu],\"borrowedTierInstructions\":[%llu,%llu,%llu],\"borrowedTierOpcodeAttempts\":[%llu,%llu,%llu],\"borrowedTierCompletedInstructions\":[%llu,%llu,%llu]",
                static_cast<unsigned long long>(tiers.rooted_opcode_attempts[0]),
                static_cast<unsigned long long>(tiers.rooted_opcode_attempts[1]),
                static_cast<unsigned long long>(tiers.rooted_opcode_attempts[2]),
                static_cast<unsigned long long>(tiers.borrowed_attempts[0]),static_cast<unsigned long long>(tiers.borrowed_attempts[1]),
                static_cast<unsigned long long>(tiers.borrowed_attempts[2]),static_cast<unsigned long long>(tiers.borrowed_instructions[0]),
                static_cast<unsigned long long>(tiers.borrowed_instructions[1]),static_cast<unsigned long long>(tiers.borrowed_instructions[2]),
                static_cast<unsigned long long>(tiers.borrowed_opcode_attempts[0]),
                static_cast<unsigned long long>(tiers.borrowed_opcode_attempts[1]),
                static_cast<unsigned long long>(tiers.borrowed_opcode_attempts[2]),
                static_cast<unsigned long long>(tiers.borrowed_completed_instructions[0]),
                static_cast<unsigned long long>(tiers.borrowed_completed_instructions[1]),
                static_cast<unsigned long long>(tiers.borrowed_completed_instructions[2]))<0)std::terminate();
            if(sample_period_){
                if(std::fprintf(file_,",\"scopes\":%llu,\"cpuNs\":null,\"segments\":null,\"attributedExclusiveCpuNs\":null",static_cast<unsigned long long>(counter.calls))<0)std::terminate();
            }else if(std::fprintf(file_,",\"scopes\":%llu,\"cpuNs\":%llu,\"segments\":%llu,\"attributedExclusiveCpuNs\":%llu",static_cast<unsigned long long>(counter.calls),static_cast<unsigned long long>(counter.cpu_ns),static_cast<unsigned long long>(segments_[i]),static_cast<unsigned long long>(function_exclusive_cpu_ns_[i]))<0)std::terminate();
            if(!source_offsets_.empty()){
                const auto offset=source_offsets_[i];
                if(offset==UINT64_MAX){
                    if(std::fprintf(file_,",\"sourceOffset\":null")<0)std::terminate();
                }else if(std::fprintf(file_,",\"sourceOffset\":%llu",static_cast<unsigned long long>(offset))<0)std::terminate();
            }
            if(!source_paths_.empty()){
                if(std::fprintf(file_,",\"sourcePathHex\":\"")<0)std::terminate();
                for(unsigned char c:source_paths_[i])if(std::fprintf(file_,"%02x",c)<0)std::terminate();
                if(std::fputc('"',file_)==EOF)std::terminate();
            }
            if(std::fputc('}',file_)==EOF)std::terminate();
        }
        if(std::fputs("],\"unattributedPromotionEvents\":{",file_)==EOF)std::terminate();
        for(unsigned event=0;event<unattributed_promotion_events_.size();++event)
            if(std::fprintf(file_,"%s\"%s\":%llu",event?",":"",
                component_tier_promotion_event_name(static_cast<ComponentTierPromotionEvent>(event)),
                static_cast<unsigned long long>(unattributed_promotion_events_[event]))<0)std::terminate();
        if(std::fprintf(file_,"},\"requestTierAttribution\":{\"incomplete\":%s,\"retention\":\"active-and-aborted\",\"retiredAttributedRequests\":%llu,\"preservedAbortedRequests\":%llu,\"entries\":[",
            request_tiers_.incomplete()?"true":"false",
            static_cast<unsigned long long>(request_tiers_.retired_requests()),
            static_cast<unsigned long long>(request_tiers_.preserved_aborted_requests()))<0)std::terminate();
        for(std::size_t i=0;i<request_tiers_.size();++i){
            const auto& entry=request_tiers_.entry(i);
            if(std::fprintf(file_,"%s{\"request\":%llu,\"owner\":%u,\"slot\":%zu,\"generation\":%llu,\"function\":%u,\"instructions\":[%llu,%llu,%llu],\"borrowedInstructions\":[%llu,%llu,%llu],\"abortCaptured\":%s,\"abortInstructions\":[%llu,%llu,%llu],\"abortBorrowedInstructions\":[%llu,%llu,%llu]}",
                i?",":"",static_cast<unsigned long long>(entry.identity.request),entry.identity.owner,entry.identity.slot,
                static_cast<unsigned long long>(entry.identity.generation),entry.function,
                static_cast<unsigned long long>(entry.instructions[0]),static_cast<unsigned long long>(entry.instructions[1]),
                static_cast<unsigned long long>(entry.instructions[2]),static_cast<unsigned long long>(entry.borrowed_instructions[0]),
                static_cast<unsigned long long>(entry.borrowed_instructions[1]),static_cast<unsigned long long>(entry.borrowed_instructions[2]),
                entry.abort_captured?"true":"false",static_cast<unsigned long long>(entry.abort_instructions[0]),
                static_cast<unsigned long long>(entry.abort_instructions[1]),static_cast<unsigned long long>(entry.abort_instructions[2]),
                static_cast<unsigned long long>(entry.abort_borrowed_instructions[0]),static_cast<unsigned long long>(entry.abort_borrowed_instructions[1]),
                static_cast<unsigned long long>(entry.abort_borrowed_instructions[2]))<0)std::terminate();
        }
        if(std::fprintf(file_,"]},\"requestTierEventAttribution\":{\"schema\":\"vj.request-tier-events/v1\",\"incomplete\":%s,\"capacity\":%zu,\"droppedEntries\":%llu,\"entries\":[",
            request_tiers_.tier_event_incomplete()?"true":"false",request_tiers_.transfer_capacity(),
            static_cast<unsigned long long>(request_tiers_.dropped_transfer_entries()))<0)std::terminate();
        bool first_tier_event=true;
        for(std::size_t i=0;i<request_tiers_.transfer_size();++i){
            const auto& entry=request_tiers_.transfer_entry(i);
            if(!entry.sequence)continue;
            if(std::fprintf(file_,"%s{\"request\":%llu,\"owner\":%u,\"slot\":%zu,\"generation\":%llu,\"completed\":%s,\"abandoned\":%s,\"tierEntries\":[%llu,%llu,%llu],\"tierInstructions\":[%llu,%llu,%llu],\"borrowedTierEntries\":[%llu,%llu,%llu],\"borrowedTierInstructions\":[%llu,%llu,%llu],\"opcodeAttempts\":[%llu,%llu,%llu,%llu],\"opcodeCompletions\":[%llu,%llu,%llu,%llu],\"traceAttempts\":%llu,\"traceCompletedInstructions\":%llu,\"traceExits\":%llu,\"traceExitReasons\":{",
                first_tier_event?"":",",static_cast<unsigned long long>(entry.identity.request),entry.identity.owner,
                entry.identity.slot,static_cast<unsigned long long>(entry.identity.generation),
                entry.completed?"true":"false",entry.abandoned?"true":"false",
                static_cast<unsigned long long>(entry.tier_entries[0]),static_cast<unsigned long long>(entry.tier_entries[1]),
                static_cast<unsigned long long>(entry.tier_entries[2]),static_cast<unsigned long long>(entry.tier_instructions[0]),
                static_cast<unsigned long long>(entry.tier_instructions[1]),static_cast<unsigned long long>(entry.tier_instructions[2]),
                static_cast<unsigned long long>(entry.borrowed_tier_entries[0]),static_cast<unsigned long long>(entry.borrowed_tier_entries[1]),
                static_cast<unsigned long long>(entry.borrowed_tier_entries[2]),static_cast<unsigned long long>(entry.borrowed_tier_instructions[0]),
                static_cast<unsigned long long>(entry.borrowed_tier_instructions[1]),static_cast<unsigned long long>(entry.borrowed_tier_instructions[2]),
                static_cast<unsigned long long>(entry.opcode_attempts[0]),static_cast<unsigned long long>(entry.opcode_attempts[1]),
                static_cast<unsigned long long>(entry.opcode_attempts[2]),static_cast<unsigned long long>(entry.opcode_attempts[3]),
                static_cast<unsigned long long>(entry.opcode_completions[0]),static_cast<unsigned long long>(entry.opcode_completions[1]),
                static_cast<unsigned long long>(entry.opcode_completions[2]),static_cast<unsigned long long>(entry.opcode_completions[3]),
                static_cast<unsigned long long>(entry.trace_attempts),static_cast<unsigned long long>(entry.trace_completed_instructions),
                static_cast<unsigned long long>(entry.trace_exits))<0)std::terminate();
            bool first_request_reason=true;
            for(unsigned reason=0;reason<entry.trace_exit_reasons.size();++reason){
                const auto count=entry.trace_exit_reasons[reason];
                if(!count)continue;
                if(std::fprintf(file_,"%s\"%u\":%llu",first_request_reason?"":",",reason,
                    static_cast<unsigned long long>(count))<0)std::terminate();
                first_request_reason=false;
            }
            if(std::fprintf(file_,"},\"nativeHandoffs\":%llu,\"deoptimizations\":%llu,\"directFallbacks\":%llu,\"indirectFallbacks\":%llu,\"checkedNativeCallFallbacks\":%llu,\"checkedNativeCallFallbackReasons\":{",
                static_cast<unsigned long long>(entry.native_handoffs),static_cast<unsigned long long>(entry.deoptimizations),
                static_cast<unsigned long long>(entry.direct_fallbacks),static_cast<unsigned long long>(entry.indirect_fallbacks),
                static_cast<unsigned long long>(entry.checked_native_call_fallbacks))<0)std::terminate();
            bool first_checked_request_reason=true;
            for(std::size_t reason=0;reason<entry.checked_native_call_fallback_reasons.size();++reason){
                const auto count=entry.checked_native_call_fallback_reasons[reason];
                if(!count)continue;
                if(std::fprintf(file_,"%s\"%zu\":%llu",first_checked_request_reason?"":",",reason,
                    static_cast<unsigned long long>(count))<0)std::terminate();
                first_checked_request_reason=false;
            }
            if(std::fputc('}',file_)==EOF)std::terminate();
            if(std::fputs(",\"promotionEvents\":{",file_)==EOF)std::terminate();
            for(std::size_t event=0;event<entry.promotion_events.size();++event){
                if(std::fprintf(file_,"%s\"%s\":%llu",event?",":"",
                    component_tier_promotion_event_name(static_cast<ComponentTierPromotionEvent>(event)),
                    static_cast<unsigned long long>(entry.promotion_events[event]))<0)std::terminate();
            }
            if(std::fputc('}',file_)==EOF)std::terminate();
            if(std::fputs(",\"borrowedEntryFunctions\":[",file_)==EOF)std::terminate();
            for (std::size_t i = 0; i < entry.borrowed_entry_function_count; ++i) {
                if (std::fprintf(file_,"%s%u",i?",":"",entry.borrowed_entry_functions[i])<0)
                    std::terminate();
            }
            if (std::fprintf(file_,"],\"optimizedCandidate\":%s}",
                    entry.optimized_candidate?"true":"false")<0)std::terminate();
            first_tier_event=false;
        }
        const auto write_summary=[&](const char* label,const auto& value) {
            if(std::fprintf(file_,"\"%s\":{",label)<0)std::terminate();
            const auto array=[&](const char* name,const auto& values) {
                if(std::fprintf(file_,"\"%s\":[",name)<0)std::terminate();
                for(std::size_t i=0;i<values.size();++i)
                    if(std::fprintf(file_,"%s%llu",i?",":"",static_cast<unsigned long long>(values[i]))<0)std::terminate();
                if(std::fputs("],",file_)==EOF)std::terminate();
            };
            array("tierEntries",value.tier_entries);array("tierInstructions",value.tier_instructions);
            array("borrowedTierEntries",value.borrowed_tier_entries);array("borrowedTierInstructions",value.borrowed_tier_instructions);
            array("opcodeAttempts",value.opcode_attempts);array("opcodeCompletions",value.opcode_completions);
            if(std::fprintf(file_,"\"traceAttempts\":%llu,\"traceCompletedInstructions\":%llu,\"traceExits\":%llu,\"traceExitReasons\":{",
                static_cast<unsigned long long>(value.trace_attempts),static_cast<unsigned long long>(value.trace_completed_instructions),
                static_cast<unsigned long long>(value.trace_exits))<0)std::terminate();
            bool first=true;
            for(std::size_t i=0;i<value.trace_exit_reasons.size();++i)if(value.trace_exit_reasons[i]){
                if(std::fprintf(file_,"%s\"%zu\":%llu",first?"":",",i,static_cast<unsigned long long>(value.trace_exit_reasons[i]))<0)std::terminate();first=false;
            }
            if(std::fprintf(file_,"},\"nativeHandoffs\":%llu,\"deoptimizations\":%llu,\"directFallbacks\":%llu,\"indirectFallbacks\":%llu,\"checkedNativeCallFallbacks\":%llu,\"checkedNativeCallFallbackReasons\":{",
                static_cast<unsigned long long>(value.native_handoffs),static_cast<unsigned long long>(value.deoptimizations),
                static_cast<unsigned long long>(value.direct_fallbacks),static_cast<unsigned long long>(value.indirect_fallbacks),
                static_cast<unsigned long long>(value.checked_native_call_fallbacks))<0)std::terminate();
            first=true;
            for(std::size_t i=0;i<value.checked_native_call_fallback_reasons.size();++i)if(value.checked_native_call_fallback_reasons[i]){
                if(std::fprintf(file_,"%s\"%zu\":%llu",first?"":",",i,static_cast<unsigned long long>(value.checked_native_call_fallback_reasons[i]))<0)std::terminate();first=false;
            }
            if(std::fputs("},\"promotionEvents\":{",file_)==EOF)std::terminate();
            for(std::size_t i=0;i<value.promotion_events.size();++i)
                if(std::fprintf(file_,"%s\"%s\":%llu",i?",":"",component_tier_promotion_event_name(static_cast<ComponentTierPromotionEvent>(i)),
                    static_cast<unsigned long long>(value.promotion_events[i]))<0)std::terminate();
            if(std::fputs("}}",file_)==EOF)std::terminate();
        };
        if(std::fputs("],",file_)==EOF)std::terminate();
        write_summary("unattributed",request_tiers_.unattributed_tier_events());
        if(std::fputs(",",file_)==EOF)std::terminate();
        write_summary("evicted",request_tiers_.evicted_tier_events());
        if(std::fprintf(file_,",\"evictedAggregateIncomplete\":%s,\"processPromotionEvents\":{",
            request_tiers_.evicted_tier_aggregate_incomplete()?"true":"false")<0)std::terminate();
        const auto& process_promotion_events=request_tiers_.process_promotion_events();
        for(std::size_t event=0;event<process_promotion_events.size();++event){
            if(std::fprintf(file_,"%s\"%s\":%llu",event?",":"",
                component_tier_promotion_event_name(static_cast<ComponentTierPromotionEvent>(event)),
                static_cast<unsigned long long>(process_promotion_events[event]))<0)std::terminate();
        }
        bool async_jit_incomplete=request_tiers_.async_jit_ticket_incomplete();
        std::size_t async_jit_pending=0;
        for(std::size_t i=0;i<request_tiers_.async_jit_ticket_size();++i){
            const auto& ticket=*request_tiers_.async_jit_ticket(i);
            const auto state=ticket.state.load(std::memory_order_acquire);
            if(state==ComponentAsyncJitState::Pending || state==ComponentAsyncJitState::Running)
                ++async_jit_pending;
            if(ticket.overflow.load(std::memory_order_acquire))async_jit_incomplete=true;
        }
        if(std::fprintf(file_,"}},\"asyncJitCompilationAttribution\":{\"schema\":\"vj.async-jit-request-events/v2\",\"incomplete\":%s,\"capacity\":%zu,\"droppedEntries\":%llu,\"pendingEntries\":%zu,\"entries\":[",
             async_jit_incomplete?"true":"false",request_tiers_.transfer_capacity(),
             static_cast<unsigned long long>(request_tiers_.dropped_async_jit_tickets()),async_jit_pending)<0)std::terminate();
        for(std::size_t i=0;i<request_tiers_.async_jit_ticket_size();++i){
            const auto& ticket=*request_tiers_.async_jit_ticket(i);
            if(std::fprintf(file_,"%s{\"request\":%s,\"owner\":%u,\"slot\":%zu,\"generation\":%llu,\"function\":%u,\"attempts\":%llu,\"failures\":%llu,\"state\":\"%s\",\"overflow\":%s,\"failureCategories\":{",
                i?",":"",ticket.request_attributed?std::to_string(ticket.identity.request).c_str():"null",
                ticket.request_attributed?ticket.identity.owner:0,
                ticket.request_attributed?ticket.identity.slot:0,
                static_cast<unsigned long long>(ticket.request_attributed?ticket.identity.generation:0),ticket.function,
                static_cast<unsigned long long>(ticket.attempts.load(std::memory_order_acquire)),
                static_cast<unsigned long long>(ticket.failures.load(std::memory_order_acquire)),
                component_async_jit_state_name(ticket.state.load(std::memory_order_acquire)),
                ticket.overflow.load(std::memory_order_acquire)?"true":"false")<0)std::terminate();
            bool first_failure_category=true;
            for(std::size_t category=0;category<ticket.failure_categories.size();++category){
                const auto count=ticket.failure_categories[category].load(std::memory_order_acquire);
                if(!count)continue;
                if(std::fprintf(file_,"%s\"%s\":%llu",first_failure_category?"":",",
                    component_jit_failure_category_name(static_cast<ComponentJitFailureCategory>(category)),
                    static_cast<unsigned long long>(count))<0)std::terminate();
                first_failure_category=false;
            }
            if(std::fputs("}}",file_)==EOF)std::terminate();
        }
        if(std::fprintf(file_,"]},\"schedulerReadyQueueAttribution\":{\"schema\":\"vj.scheduler-ready-queue/v1\",\"incomplete\":%s,\"capacity\":%zu,\"droppedEvents\":%llu,\"entries\":[",
            request_tiers_.scheduler_ready_queue_incomplete()?"true":"false",
            request_tiers_.scheduler_ready_queue_capacity(),
            static_cast<unsigned long long>(request_tiers_.dropped_scheduler_ready_queue_events()))<0)std::terminate();
        for(std::size_t i=0;i<request_tiers_.scheduler_ready_queue_size();++i){
            const auto& entry=request_tiers_.scheduler_ready_queue_entry(i);
            if(std::fprintf(file_,"%s{\"request\":%llu,\"requestOwner\":%u,\"requestSlot\":%zu,\"requestGeneration\":%llu,\"schedulerSlot\":%zu,\"schedulerGeneration\":%llu,\"enqueuedAtNs\":%llu,\"unlinkedAtNs\":%llu,\"waitNs\":%llu,\"enqueueDepth\":%zu,\"unlinkDepth\":%zu,\"dequeued\":%s}",
                i?",":"",static_cast<unsigned long long>(entry.request_identity.request),
                entry.request_identity.owner,entry.request_identity.slot,
                static_cast<unsigned long long>(entry.request_identity.generation),entry.scheduler_slot,
                static_cast<unsigned long long>(entry.scheduler_generation),
                static_cast<unsigned long long>(entry.enqueued_at_ns),
                static_cast<unsigned long long>(entry.unlinked_at_ns),
                static_cast<unsigned long long>(entry.unlinked_at_ns-entry.enqueued_at_ns),
                entry.enqueue_depth,entry.unlink_depth,entry.dequeued?"true":"false")<0)std::terminate();
        }
        if(std::fprintf(file_,"]},\"requestParameterTransfer\":{\"incomplete\":%s,\"capacity\":%zu,\"droppedEntries\":%llu,\"entries\":[",
            request_tiers_.transfer_incomplete()?"true":"false",request_tiers_.transfer_capacity(),
            static_cast<unsigned long long>(request_tiers_.dropped_transfer_entries()))<0)std::terminate();
        bool first_transfer=true;
        for(std::size_t i=0;i<request_tiers_.transfer_size();++i){
            const auto& entry=request_tiers_.transfer_entry(i);
            if(!entry.sequence)continue;
            if(std::fprintf(file_,"%s{\"request\":%llu,\"owner\":%u,\"slot\":%zu,\"generation\":%llu,\"transferCpuNs\":%llu,\"transferCalls\":%llu,\"completed\":%s,\"abortCaptured\":%s,\"abortTransferCpuNs\":%llu,\"abortTransferCalls\":%llu,\"abandoned\":%s,\"schedulerAdvanceCpuNs\":%llu,\"schedulerAdvanceCount\":%llu,\"abortSchedulerAdvanceCpuNs\":%llu,\"abortSchedulerAdvanceCount\":%llu,\"schedulerReadyQueueWaitNs\":%llu,\"schedulerReadyQueueWaitCount\":%llu,\"abortSchedulerReadyQueueWaitNs\":%llu,\"abortSchedulerReadyQueueWaitCount\":%llu,\"schedulerAwaitSuspendedNs\":%llu,\"schedulerAwaitSuspensionCount\":%llu,\"abortSchedulerAwaitSuspendedNs\":%llu,\"abortSchedulerAwaitSuspensionCount\":%llu,\"databaseCalls\":%llu,\"databaseQueueNs\":%llu,\"databaseAcquireNs\":%llu,\"databaseWorkerNs\":%llu,\"databaseQueuePublishNs\":%llu,\"databasePublishToCoordinatorDrainNs\":%llu,\"databaseCoordinatorToOwnerDrainNs\":%llu,\"databasePublishToDrainNs\":%llu,\"databaseOwnerAcceptNs\":%llu,\"abortDatabaseCalls\":%llu,\"abortDatabaseQueueNs\":%llu,\"abortDatabaseAcquireNs\":%llu,\"abortDatabaseWorkerNs\":%llu,\"abortDatabaseQueuePublishNs\":%llu,\"abortDatabasePublishToCoordinatorDrainNs\":%llu,\"abortDatabaseCoordinatorToOwnerDrainNs\":%llu,\"abortDatabasePublishToDrainNs\":%llu,\"abortDatabaseOwnerAcceptNs\":%llu,\"databaseDrainAttribution\":{",
                first_transfer?"":",",static_cast<unsigned long long>(entry.identity.request),entry.identity.owner,
                entry.identity.slot,static_cast<unsigned long long>(entry.identity.generation),
                static_cast<unsigned long long>(entry.cpu_ns),static_cast<unsigned long long>(entry.calls),
                entry.completed?"true":"false",entry.abort_captured?"true":"false",
                static_cast<unsigned long long>(entry.abort_cpu_ns),static_cast<unsigned long long>(entry.abort_calls),
                entry.abandoned?"true":"false",
                static_cast<unsigned long long>(entry.scheduler_advance_cpu_ns),
                static_cast<unsigned long long>(entry.scheduler_advances),
                static_cast<unsigned long long>(entry.abort_scheduler_advance_cpu_ns),
                static_cast<unsigned long long>(entry.abort_scheduler_advances),
                static_cast<unsigned long long>(entry.scheduler_ready_queue_wait_ns),
                static_cast<unsigned long long>(entry.scheduler_ready_queue_waits),
                static_cast<unsigned long long>(entry.abort_scheduler_ready_queue_wait_ns),
                static_cast<unsigned long long>(entry.abort_scheduler_ready_queue_waits),
                static_cast<unsigned long long>(entry.scheduler_await_suspended_ns),
                static_cast<unsigned long long>(entry.scheduler_await_suspensions),
                static_cast<unsigned long long>(entry.abort_scheduler_await_suspended_ns),
                static_cast<unsigned long long>(entry.abort_scheduler_await_suspensions),
                static_cast<unsigned long long>(entry.database_calls),
                static_cast<unsigned long long>(entry.database_queue_ns),
                static_cast<unsigned long long>(entry.database_acquire_ns),
                static_cast<unsigned long long>(entry.database_worker_ns),
                static_cast<unsigned long long>(entry.database_queue_publish_ns),
                static_cast<unsigned long long>(entry.database_publish_to_coordinator_drain_ns),
                static_cast<unsigned long long>(entry.database_coordinator_to_owner_drain_ns),
                static_cast<unsigned long long>(entry.database_publish_to_drain_ns),
                static_cast<unsigned long long>(entry.database_owner_accept_ns),
                static_cast<unsigned long long>(entry.abort_database_calls),
                static_cast<unsigned long long>(entry.abort_database_queue_ns),
                static_cast<unsigned long long>(entry.abort_database_acquire_ns),
                static_cast<unsigned long long>(entry.abort_database_worker_ns),
                static_cast<unsigned long long>(entry.abort_database_queue_publish_ns),
                static_cast<unsigned long long>(entry.abort_database_publish_to_coordinator_drain_ns),
                static_cast<unsigned long long>(entry.abort_database_coordinator_to_owner_drain_ns),
                static_cast<unsigned long long>(entry.abort_database_publish_to_drain_ns),
                static_cast<unsigned long long>(entry.abort_database_owner_accept_ns))<0)std::terminate();
            static constexpr const char* drain_origin_names[]={"nonWakeDrain","wakeHandler","postHandler"};
            auto write_drain_attribution=[&](const auto& records){
                for(std::size_t index=0;index<records.size();++index){
                    const auto& record=records[index];
                    if(std::fprintf(file_,"%s\"%s\":{\"calls\":%llu,\"latePublications\":%llu,\"splitSamples\":%llu,\"publishToBoundaryNs\":%llu,\"boundaryToCoordinatorNs\":%llu,\"wakeCallbackSamples\":%llu,\"lateWakePublications\":%llu,\"publishToWakeCallbackNs\":%llu,\"wakeCallbackToHandlerNs\":%llu,\"nativeWakeBlockerTypes\":{\"none\":%llu,\"socket\":%llu,\"shutdown\":%llu,\"semiSocket\":%llu,\"callback\":%llu}}",
                        index?",":"",drain_origin_names[index],static_cast<unsigned long long>(record.calls),
                        static_cast<unsigned long long>(record.late_publications),static_cast<unsigned long long>(record.split_samples),
                        static_cast<unsigned long long>(record.publish_to_boundary_ns),
                        static_cast<unsigned long long>(record.boundary_to_coordinator_ns),
                        static_cast<unsigned long long>(record.wake_callback_samples),
                        static_cast<unsigned long long>(record.late_wake_publications),
                        static_cast<unsigned long long>(record.publish_to_wake_callback_ns),
                        static_cast<unsigned long long>(record.wake_callback_to_handler_ns),
                        static_cast<unsigned long long>(record.native_wake_blocker_types[0]),
                        static_cast<unsigned long long>(record.native_wake_blocker_types[1]),
                        static_cast<unsigned long long>(record.native_wake_blocker_types[2]),
                        static_cast<unsigned long long>(record.native_wake_blocker_types[3]),
                        static_cast<unsigned long long>(record.native_wake_blocker_types[4]))<0)std::terminate();
                }
            };
            write_drain_attribution(entry.database_drain_attribution);
            if(std::fputs("},\"abortDatabaseDrainAttribution\":{",file_)==EOF)std::terminate();
            write_drain_attribution(entry.abort_database_drain_attribution);
            if(std::fputs("}}",file_)==EOF)std::terminate();
            first_transfer=false;
        }
        if(std::fprintf(file_,"]},\"candidateGeneration\":{\"submitted\":%llu,\"published\":%llu,\"failed\":%llu,\"lastFailure\":\"",
            static_cast<unsigned long long>(candidate_events_[0]),
            static_cast<unsigned long long>(candidate_events_[1]),
            static_cast<unsigned long long>(candidate_events_[2]))<0)std::terminate();
        for(const char* at=candidate_last_failure_.data();*at;++at){
            if(*at=='\\' || *at=='\"')std::fputc('\\',file_);
            if(static_cast<unsigned char>(*at)>=0x20)std::fputc(*at,file_);
        }
        if (std::fputc('"', file_) == EOF) std::terminate();
        // This retains the latest unambiguous source-body attribution.
        // lastFailure can describe a later failure without such an attribution.
        if (candidate_last_source_body_change_ != UINT32_MAX) {
            if (std::fprintf(file_, ",\"lastSourceBodyChange\":{\"function\":%u,\"name\":\"",
                    static_cast<unsigned>(candidate_last_source_body_change_)) < 0) std::terminate();
            for (const char* at = candidate_last_source_body_name_.data(); *at; ++at) {
                if (*at == '\\' || *at == '"') std::fputc('\\', file_);
                if (static_cast<unsigned char>(*at) >= 0x20) std::fputc(*at, file_);
            }
            if (std::fputs("\"}", file_) == EOF) std::terminate();
        }
        if(std::fprintf(file_,",\"phaseDurations\":{")<0)std::terminate();
        static constexpr const char* candidate_duration_names[]={
            "ownerSubmission","queueWait","derivation","closureMap","hostBindings",
            "moduleProof","workerTotal","ownerObservation","publication","endToEnd",
            "derivationSourceValidation","derivationCapture","derivationCanonicalLink",
            "derivationCanonicalLinkOwnerSelection","derivationCanonicalLinkMetadata",
            "derivationCanonicalLinkInitialization","derivationCanonicalLinkRelocations",
            "derivationCanonicalLinkPublication","derivationCanonicalLinkClosure",
            "derivationCanonicalLinkInitialAdmission","derivationCanonicalLinkFunctionAdmission",
            "derivationCanonicalLinkLinkedPublication","derivationCanonicalLinkMetadataHost",
            "derivationCanonicalLinkCaptureLayout","derivationCanonicalLinkBodyAdmission",
            "derivationCanonicalLinkAnchorAdmission","derivationCanonicalLinkAggregateHost",
            "derivationCanonicalLinkTypeTransfer","derivationCanonicalLinkTypeTransferState",
            "derivationCanonicalLinkTypeTransferSetup","derivationCanonicalLinkTypeTransferConstraints",
            "derivationCanonicalLinkTypeTransferResolution","derivationCanonicalLinkTypeTransferMaterialize",
            "derivationOptimizedRepublish","optimizedPublishPass","optimizedMetadataRebuild",
            "optimizedInitialAdmission","optimizedRewritePass","optimizedRecheck",
            "optimizedRecheckMetadataHost","optimizedRecheckFunctions",
            "optimizedRecheckClonedRows","optimizedRecheckRebuiltRows","optimizedRecheckCaptureLayout",
            "optimizedRecheckBodies","optimizedRecheckAnchors","optimizedRecheckAggregateHost",
            "optimizedRecheckTypeTransfer",
            "optimizedBaselineRepublish","derivationFreeze","derivationBindingValidation",
            "derivationFinalSourceValidation","captureTableSnapshot","captureDeferredBodyRelocation",
            "captureUnitCreation","captureRetainedCatalogValidation","captureUnitWireEncode",
            "captureUnitOwnerValidation","closureMapPlanValidation","closureMapBindingValidation",
            "closureMapCandidateClosurePlans","closureMapCandidateSiteAdmission",
            "closureMapCandidateCallerIndex","closureMapOriginalSiteMaterialization",
            "closureMapSourceTargetIndex","closureMapOwnerPinning","closureMapSiteMatching"};
        for(std::size_t i=0;i<candidate_durations_.size();++i){
            const auto& summary=candidate_durations_[i];
            if(std::fprintf(file_,"%s\"%s\":{\"samples\":%llu,\"totalMs\":%.6f,\"minimumMs\":%.6f,\"maximumMs\":%.6f}",
                i?",":"",candidate_duration_names[i],
                static_cast<unsigned long long>(summary.samples),summary.total_ms,
                summary.minimum_ms,summary.maximum_ms)<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"memory\":{\"completedAttempts\":%llu,\"peakReservedBytes\":%llu,\"ownerPeakReservedBytes\":%llu,\"maxOwnerReservedBytesAfterAttempt\":%llu,\"ownerReservedAfterAttemptByDisposition\":{",
            static_cast<unsigned long long>(candidate_memory_attempts_),
            static_cast<unsigned long long>(candidate_memory_peak_reserved_bytes_),
            static_cast<unsigned long long>(candidate_memory_owner_peak_reserved_bytes_),
            static_cast<unsigned long long>(candidate_memory_owner_reserved_after_attempt_bytes_))<0)std::terminate();
        static constexpr const char* candidate_memory_disposition_names[]={"published","cancelled","failed","shutdownDiscarded"};
        for(std::size_t i=0;i<candidate_memory_after_attempt_by_disposition_.size();++i){
            const auto& summary=candidate_memory_after_attempt_by_disposition_[i];
            if(std::fprintf(file_,"%s\"%s\":{\"attempts\":%llu,\"maxOwnerReservedBytes\":%llu}",
                i?",":"",candidate_memory_disposition_names[i],
                static_cast<unsigned long long>(summary.attempts),
                static_cast<unsigned long long>(summary.maximum_bytes))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"quotaBytes\":%llu}}}\n",
            static_cast<unsigned long long>(candidate_memory_quota_bytes_))<0 || std::fflush(file_) || std::ferror(file_))std::terminate();
        if(owns_ && std::fclose(file_))std::terminate();file_=nullptr;
    }
};
} // namespace vj::engine::cpp
