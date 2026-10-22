#pragma once

#include <array>
#include <algorithm>
#include <span>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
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
    enum class Phase : unsigned { Dispatch, NativePrepare, Native, Scalar, Call, Return, RecordRead, RecordBuild, RecordUpdate,
        ArrayRead, ArrayBuild, ArrayUpdate, ArrayLength, Tagged, Aggregate, Literal,
        JsonParse, JsonStringify, StringHost, OtherHost, Capture, Global, Await, Collection,
        HttpInput, HttpOutput, Boundary, Database, Filesystem, Crypto, Count };
    enum class RootedNativeTier : unsigned { Baseline, Jit, Optimized };
    using Clock=std::uint64_t(*)();
    struct Counter{std::uint64_t calls=0,cpu_ns=0,sampled_calls=0,sampled_inclusive_cpu_ns=0;};
    class Scope;
    class FunctionTurn;
private:
    std::array<Counter,static_cast<unsigned>(Phase::Count)> counters_{};
    std::array<std::uint64_t,256> host_calls_{};
    std::array<std::uint64_t,4> boundary_actions_{};
    std::array<std::uint64_t,4> boundary_steps_{};
    std::array<std::uint64_t,4> boundary_max_steps_{};
    std::uint64_t native_runs_=0;
    std::array<std::uint64_t,3> rooted_native_entry_attempts_{};
    std::uint64_t native_trace_attempts_=0;
    std::uint64_t native_trace_completed_instructions_=0;
    std::uint64_t native_instructions_=0;
    // Per-function native attribution keeps the diagnostic aligned with the
    // tier owner. A global native-entry count cannot distinguish a hot
    // request handler from a fine-grained helper chain.
    std::array<std::uint64_t,16384> native_runs_by_function_{};
    std::array<std::uint64_t,16384> native_instructions_by_function_{};
    std::uint64_t native_handoffs_=0;
    std::uint64_t checked_instructions_=0;
    std::array<std::uint64_t,16384> checked_instructions_by_function_{};
    std::uint64_t native_host_calls_=0;
    std::uint64_t native_host_handoffs_=0;
    std::uint64_t native_host_completions_=0;
    std::uint64_t native_direct_calls_=0;
    std::uint64_t native_direct_completions_=0;
    std::uint64_t native_direct_fallbacks_=0;
    std::array<std::uint64_t,16384> native_direct_completion_targets_{};
    // Direct-call route counts are diagnostic only.  They distinguish the
    // immutable publication class from the later runtime capability result.
    std::array<std::uint64_t,3> direct_dispatch_classes_{};
    std::uint64_t async_fused_entries_=0;
    std::uint64_t async_fused_completions_=0;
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
    // CPU attribution for the authenticated native call boundary. These are
    // diagnostic-only counters and are intentionally kept outside phase
    // scoring so nested calls cannot hide the transfer cost.
    std::uint64_t native_parameter_transfer_cpu_ns_=0;
    std::uint64_t native_linear_execution_cpu_ns_=0;
    std::uint64_t native_managed_frame_activations_=0;
    std::array<std::uint64_t,16384> native_managed_frame_targets_{};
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
    std::array<std::uint64_t,16> native_handoff_reasons_{};
    std::array<std::uint64_t,65536> native_host_handoff_identities_{};
    std::array<std::uint64_t,65536> native_direct_handoff_targets_{};
    // Diagnostic-only checked execution attribution by immutable opcode.
    std::array<std::uint64_t,256> checked_instruction_opcodes_{};
    std::FILE* file_=nullptr;
    Clock clock_=nullptr;
    Scope* current_=nullptr;
    FunctionTurn* turn_=nullptr;
    std::span<const std::string> names_;
    std::uint32_t entry_function_=UINT32_MAX;
    struct TierCounters {
        std::array<std::uint64_t,3> attempts{}, instructions{}, borrowed_attempts{}, borrowed_instructions{};
        std::uint64_t trace_attempts=0, trace_instructions=0, trace_exits=0;
    };
    std::vector<TierCounters> function_tiers_;
    std::vector<Counter> functions_;
    std::vector<std::uint64_t> segments_;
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
            phase==Phase::Database || phase==Phase::Filesystem || phase==Phase::Crypto;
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
    void record_native_run(std::uint32_t function=UINT32_MAX) noexcept {
        add(native_runs_, 1);
        if(function<native_runs_by_function_.size()) add(native_runs_by_function_[function],1);
    }
    void record_rooted_native_entry(RootedNativeTier catalog,std::uint32_t function=UINT32_MAX) noexcept {
        add(rooted_native_entry_attempts_[static_cast<unsigned>(catalog)], 1);
        if(function<function_tiers_.size()) add(function_tiers_[function].attempts[static_cast<unsigned>(catalog)],1);
    }
    void record_rooted_native_instructions(RootedNativeTier catalog,std::uint64_t count,std::uint32_t function) noexcept {
        if(function<function_tiers_.size()) add(function_tiers_[function].instructions[static_cast<unsigned>(catalog)],count);
    }
    // Inline machine segments on owned child frames share the rooted caller's
    // charged budget. These diagnostic views overlap; never add them to totals.
    void record_borrowed_native_entry(RootedNativeTier catalog,std::uint32_t function) noexcept {
        if(function<function_tiers_.size()) add(function_tiers_[function].borrowed_attempts[static_cast<unsigned>(catalog)],1);
    }
    void record_borrowed_native_instructions(RootedNativeTier catalog,std::uint64_t count,std::uint32_t function) noexcept {
        if(function<function_tiers_.size()) add(function_tiers_[function].borrowed_instructions[static_cast<unsigned>(catalog)],count);
    }
    void record_native_trace_attempt(std::uint32_t function) noexcept {
        add(native_trace_attempts_,1);
        if(function<function_tiers_.size()) add(function_tiers_[function].trace_attempts,1);
    }
    void record_native_trace_exit(std::uint32_t function) noexcept {
        if(function<function_tiers_.size()) add(function_tiers_[function].trace_exits,1);
    }
    void record_native_trace_completion(std::uint64_t count,std::uint32_t function=UINT32_MAX) noexcept {
        add(native_trace_completed_instructions_,count);
        if(function<function_tiers_.size()) {
            add(function_tiers_[function].trace_instructions,count);
        }
    }
    void record_native_instructions(std::uint64_t count,std::uint32_t function=UINT32_MAX) noexcept {
        add(native_instructions_, count);
        if(function<native_instructions_by_function_.size()) add(native_instructions_by_function_[function],count);
    }
    void record_native_handoff() noexcept { add(native_handoffs_, 1); }
    void record_checked_instruction(std::uint32_t function=UINT32_MAX) noexcept {
        add(checked_instructions_, 1);
        if(function<checked_instructions_by_function_.size())
            add(checked_instructions_by_function_[function], 1);
    }
    void record_checked_opcode(std::uint32_t opcode) noexcept {
        if(opcode<checked_instruction_opcodes_.size())
            add(checked_instruction_opcodes_[opcode],1);
    }
    void record_native_host_call() noexcept { add(native_host_calls_, 1); }
    void record_native_host_handoff() noexcept { add(native_host_handoffs_, 1); }
    void record_native_host_completion() noexcept { add(native_host_completions_, 1); }
    void record_native_direct_call() noexcept { add(native_direct_calls_, 1); }
    void record_native_direct_completion(std::uint32_t target=UINT32_MAX) noexcept {
        add(native_direct_completions_, 1);
        if(target<native_direct_completion_targets_.size())
            add(native_direct_completion_targets_[target],1);
    }
    void record_native_direct_fallback() noexcept { add(native_direct_fallbacks_, 1); }
    void record_direct_dispatch_class(std::uint8_t value) noexcept {
        if(value<direct_dispatch_classes_.size()) add(direct_dispatch_classes_[value],1);
    }
    void record_async_fused_entry() noexcept { add(async_fused_entries_, 1); }
    void record_async_fused_completion() noexcept { add(async_fused_completions_, 1); }
    void record_async_scheduler_child() noexcept { add(async_scheduler_children_, 1); }
    void record_native_indirect_activation() noexcept { add(native_indirect_activations_, 1); }
    void record_native_indirect_frame_activation() noexcept { add(native_indirect_frame_activations_, 1); }
    void record_native_indirect_fallback() noexcept { add(native_indirect_fallbacks_, 1); }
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
    void record_native_linear_frame_completion() noexcept { add(native_linear_frame_completions_, 1); }
    void record_native_linear_body_completion() noexcept { add(native_linear_body_completions_, 1); record_native_linear_frame_completion(); }
    void record_native_linear_managed_frame_completion() noexcept { add(native_linear_managed_frame_completions_, 1); record_native_linear_frame_completion(); }
    void record_native_parameter_direct_copy() noexcept { add(native_parameter_direct_copies_, 1); }
    void record_native_parameter_validated_copy() noexcept { add(native_parameter_validated_copies_, 1); }
    void record_native_parameter_owner_copy() noexcept { add(native_parameter_owner_copies_, 1); }
    std::uint64_t diagnostic_clock() { return enabled() ? read() : 0; }
    void record_native_parameter_transfer_cpu(std::uint64_t value) noexcept { add(native_parameter_transfer_cpu_ns_, value); }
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
    void bind(std::span<const std::string> names,std::uint32_t entry_function=UINT32_MAX){
        if(!enabled())return;
        if(current_ || turn_ || live_scopes_ || reads_ || bound_ || thread_!=std::this_thread::get_id())throw std::logic_error("component CPU function binding requires its unused owner");
        std::vector<Counter> functions(names.size());
        std::vector<std::uint64_t> segments(names.size());
        std::vector<TierCounters> tiers(names.size());
        std::vector<std::array<std::uint64_t,4>> boundaries(names.size());
        functions_=std::move(functions);segments_=std::move(segments);boundary_functions_=std::move(boundaries);names_=names;
        function_tiers_=std::move(tiers);entry_function_=entry_function;bound_=true;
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
        bool timed_=false;
        std::uint64_t start_=0,children_=0;
    public:
        Scope(ComponentCostProfile* owner,Phase phase,unsigned function=UINT32_MAX):phase_(phase),function_(function){
            if(!owner || !owner->enabled())return;
            if(static_cast<unsigned>(phase)>=static_cast<unsigned>(Phase::Count))std::terminate();
            if(function!=UINT32_MAX && function>=owner->functions_.size())std::terminate();
            if(owner->thread_!=std::this_thread::get_id())std::terminate();
            owner_=owner;timed_=owner_->counter_only_ ? false : (owner_->sample_period_ ? owner_->select_sample(phase) : timed(phase));
            if(timed_){start_=owner_->read();parent_=owner_->current_;owner_->current_=this;}
            add(owner_->live_scopes_,1);
        }
        Scope(const Scope&)=delete;
        Scope& operator=(const Scope&)=delete;
        ~Scope(){
            if(!owner_)return;
            if(owner_->thread_!=std::this_thread::get_id() || !owner_->live_scopes_ || owner_->closed_)std::terminate();
            --owner_->live_scopes_;
            auto& result=owner_->counters_[static_cast<unsigned>(phase_)];add(result.calls,1);
            if(function_!=UINT32_MAX)add(owner_->functions_[function_].calls,1);
            if(!timed_)return;
            if(owner_->current_!=this)std::terminate();
            const auto end=owner_->read();if(end<start_ || end-start_<children_)std::terminate();
            const auto elapsed=end-start_;
            if(owner_->sample_period_){add(result.sampled_calls,1);add(result.sampled_inclusive_cpu_ns,elapsed);}
            else add(result.cpu_ns,elapsed-children_);
            if(parent_)add(parent_->children_,elapsed);owner_->current_=parent_;
        }
    };
    void close() noexcept{
        if(closed_)return;
        if(current_ || turn_ || live_scopes_ || (file_ && thread_!=std::this_thread::get_id()))std::terminate();closed_=true;
        if(!file_)return;
        constexpr std::array names{"dispatch","nativePrepare","native","scalar","call","return","recordRead","recordBuild","recordUpdate",
            "arrayRead","arrayBuild","arrayUpdate","arrayLength","tagged","aggregate","literal",
            "jsonParse","jsonStringify","stringHost","otherHost","capture","global","await","collection","httpInput","httpOutput","boundary","database","filesystem","crypto"};
        static_assert(names.size()==static_cast<unsigned>(Phase::Count));
        const char* score_exclusion=counter_only_ ? "false" : "true";
        const char* measurement_mode=counter_only_ ? "counter-only-admission" : (sample_period_ ? "sampled-inclusive-phases" : "inclusive-phases");
        if(sample_period_){
            if(std::fprintf(file_,"{\"schema\":\"vj-component-cost/v5\",\"processId\":%llu,\"performanceScoresExcluded\":%s,\"borrowedCountersOverlapRootedBudget\":true,\"measurementMode\":\"%s\",\"phaseTimesOverlap\":true,\"functionTimingEnabled\":false,\"samplingPeriod\":%llu,\"samplingSeed\":%llu,\"clockReads\":%llu,\"phases\":{",static_cast<unsigned long long>(process_id()),score_exclusion,measurement_mode,static_cast<unsigned long long>(sample_period_),static_cast<unsigned long long>(sample_seed_),static_cast<unsigned long long>(reads_))<0)std::terminate();
        }else if(std::fprintf(file_,"{\"schema\":\"vj-component-cost/v5\",\"processId\":%llu,\"performanceScoresExcluded\":%s,\"borrowedCountersOverlapRootedBudget\":true,\"functionAndPhaseTimesOverlap\":true,\"measurementMode\":\"%s\",\"clockReads\":%llu,\"phases\":{",static_cast<unsigned long long>(process_id()),score_exclusion,measurement_mode,static_cast<unsigned long long>(reads_))<0)std::terminate();
        for(unsigned i=0;i<names.size();++i){const auto& item=counters_[i];
            if(std::fprintf(file_,"%s\"%s\":{\"calls\":%llu,\"cpuNs\":",i?",":"",names[i],static_cast<unsigned long long>(item.calls))<0)std::terminate();
            if(sample_period_){
                if(std::fprintf(file_,"null,\"sampledCalls\":%llu,\"sampledInclusiveCpuNs\":%llu}",static_cast<unsigned long long>(item.sampled_calls),static_cast<unsigned long long>(item.sampled_inclusive_cpu_ns))<0)std::terminate();
            }else if(timed(static_cast<Phase>(i))){if(std::fprintf(file_,"%llu}",static_cast<unsigned long long>(item.cpu_ns))<0)std::terminate();}
            else if(std::fprintf(file_,"null}")<0)std::terminate();}
        if(std::fprintf(file_,"},\"hostCalls\":{")<0)std::terminate();
        bool first_host=true;
        for(unsigned i=0;i<host_calls_.size();++i)if(host_calls_[i]){
            if(std::fprintf(file_,"%s\"%u\":%llu",first_host?"":",",i,static_cast<unsigned long long>(host_calls_[i]))<0)std::terminate();
            first_host=false;
        }
        if(std::fprintf(file_,"},\"boundaryActions\":{\"yield\":%llu,\"await\":%llu,\"return\":%llu,\"effect\":%llu},\"boundarySteps\":{\"yield\":%llu,\"await\":%llu,\"return\":%llu,\"effect\":%llu},\"boundaryMaxSteps\":{\"yield\":%llu,\"await\":%llu,\"return\":%llu,\"effect\":%llu},\"clockReadCalibrationMedianNs\":%llu,\"boundaryFunctionActions\":[",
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
        if(std::fprintf(file_,"],\"execution\":{\"nativeRuns\":%llu,\"nativeHandoffs\":%llu,\"checkedInstructions\":%llu",
            static_cast<unsigned long long>(native_runs_),static_cast<unsigned long long>(native_handoffs_),
            static_cast<unsigned long long>(checked_instructions_))<0)std::terminate();
        if(std::fprintf(file_, ",\"rootedNativeEntryAttempts\":{\"baseline\":%llu,\"jit\":%llu,\"optimized\":%llu},\"nativeTraceAttempts\":%llu,\"nativeTraceCompletedInstructions\":%llu,\"checkedInstructionsByFunction\":{",
            static_cast<unsigned long long>(rooted_native_entry_attempts_[0]),
            static_cast<unsigned long long>(rooted_native_entry_attempts_[1]),
            static_cast<unsigned long long>(rooted_native_entry_attempts_[2]),
            static_cast<unsigned long long>(native_trace_attempts_),
            static_cast<unsigned long long>(native_trace_completed_instructions_))<0)std::terminate();
        bool first_checked_function=true;
        for(unsigned function=0;function<checked_instructions_by_function_.size();++function){
            const auto count=checked_instructions_by_function_[function];
            if(!count)continue;
            if(!first_checked_function)std::fputc(',',file_); first_checked_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(count))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"checkedInstructionOpcodes\":{")<0)std::terminate();
        bool first_checked_opcode=true;
        for(unsigned i=0;i<checked_instruction_opcodes_.size();++i)if(checked_instruction_opcodes_[i]){
            if(!first_checked_opcode)std::fputc(',',file_); first_checked_opcode=false;
            if(std::fprintf(file_,"\"%u\":%llu",i,static_cast<unsigned long long>(checked_instruction_opcodes_[i]))<0)std::terminate();
        }
        if(std::fprintf(file_,"},\"nativeHostCalls\":%llu,\"nativeHostHandoffs\":%llu,\"nativeHostCompletions\":%llu,\"nativeHandoffOpcodes\":{",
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
        if(std::fprintf(file_,"},\"nativeInstructions\":%llu,\"nativeDirectCalls\":%llu,\"nativeDirectCompletions\":%llu,\"nativeDirectFallbacks\":%llu,\"nativeScalarLeafCompletions\":%llu,\"nativeMachineCallCompletions\":%llu,\"nativeLinearFrameCompletions\":%llu,\"nativeLinearBodyCompletions\":%llu,\"nativeLinearManagedFrameCompletions\":%llu,\"nativeParameterDirectCopies\":%llu,\"nativeParameterOwnerCopies\":%llu,\"nativeParameterValidatedCopies\":%llu,\"nativeParameterTransferCpuNs\":%llu,\"nativeLinearExecutionCpuNs\":%llu,\"nativeManagedFrameActivations\":%llu",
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
            static_cast<unsigned long long>(native_parameter_transfer_cpu_ns_),
            static_cast<unsigned long long>(native_linear_execution_cpu_ns_),
            static_cast<unsigned long long>(native_managed_frame_activations_))<0)std::terminate();
        if(std::fprintf(file_,",\"nativeRunsByFunction\":{")<0)std::terminate();
        bool first_native_run_function=true;
        for(unsigned function=0;function<native_runs_by_function_.size();++function){
            const auto runs=native_runs_by_function_[function];
            if(!runs)continue;
            if(!first_native_run_function)std::fputc(',',file_); first_native_run_function=false;
            if(std::fprintf(file_,"\"%u\":%llu",function,static_cast<unsigned long long>(runs))<0)std::terminate();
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
        if(std::fprintf(file_,"},\"nativeIndirectActivations\":%llu,\"nativeIndirectFrameActivations\":%llu,\"nativeIndirectFallbacks\":%llu,\"nativeIndirectFallbackReasons\":{",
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
        if(std::fprintf(file_,"\",\"asyncFusedEntries\":%llu,\"asyncFusedCompletions\":%llu,\"asyncSchedulerChildren\":%llu,\"asyncFusedTargets\":{",
            static_cast<unsigned long long>(async_fused_entries_),
            static_cast<unsigned long long>(async_fused_completions_),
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
            if(std::fprintf(file_,"\",\"rootedTierAttempts\":[%llu,%llu,%llu],\"rootedTierInstructions\":[%llu,%llu,%llu],\"nativeTraceAttempts\":%llu,\"nativeTraceInstructions\":%llu,\"nativeTraceExits\":%llu",
                static_cast<unsigned long long>(tiers.attempts[0]),static_cast<unsigned long long>(tiers.attempts[1]),
                static_cast<unsigned long long>(tiers.attempts[2]),static_cast<unsigned long long>(tiers.instructions[0]),
                static_cast<unsigned long long>(tiers.instructions[1]),static_cast<unsigned long long>(tiers.instructions[2]),
                static_cast<unsigned long long>(tiers.trace_attempts),
                static_cast<unsigned long long>(tiers.trace_instructions),
                static_cast<unsigned long long>(tiers.trace_exits))<0)std::terminate();
            if(std::fprintf(file_,",\"borrowedTierAttempts\":[%llu,%llu,%llu],\"borrowedTierInstructions\":[%llu,%llu,%llu]",
                static_cast<unsigned long long>(tiers.borrowed_attempts[0]),static_cast<unsigned long long>(tiers.borrowed_attempts[1]),
                static_cast<unsigned long long>(tiers.borrowed_attempts[2]),static_cast<unsigned long long>(tiers.borrowed_instructions[0]),
                static_cast<unsigned long long>(tiers.borrowed_instructions[1]),static_cast<unsigned long long>(tiers.borrowed_instructions[2]))<0)std::terminate();
            if(sample_period_){
                if(std::fprintf(file_,",\"scopes\":%llu,\"cpuNs\":null,\"segments\":null}",static_cast<unsigned long long>(counter.calls))<0)std::terminate();
            }else if(std::fprintf(file_,",\"scopes\":%llu,\"cpuNs\":%llu,\"segments\":%llu}",static_cast<unsigned long long>(counter.calls),static_cast<unsigned long long>(counter.cpu_ns),static_cast<unsigned long long>(segments_[i]))<0)std::terminate();
        }
        if(std::fprintf(file_,"]}\n")<0 || std::fflush(file_) || std::ferror(file_))std::terminate();
        if(owns_ && std::fclose(file_))std::terminate();file_=nullptr;
    }
};
} // namespace vj::engine::cpp
