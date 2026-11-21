#include "vj/component_cost_profile.hpp"
#include "vj/component_borrowed_value_workspace.hpp"
#include "vj/component_candidate_memory.hpp"
#include "support/require.hpp"
#include "support/isolated_module_runner.hpp"
#include <memory>
#include <string>
#include <cstdlib>
#include <cerrno>
#include <cstdio>
#include <string_view>
#include <utility>
#include <new>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/wait.h>
#include <unistd.h>
#endif

static thread_local int fail_after=-1;
static std::size_t allocation_count=0;
void* operator new(std::size_t size){++allocation_count;if(fail_after>=0 && fail_after--==0){fail_after=-1;throw std::bad_alloc{};}if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc{};}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}

using P=vj::engine::cpp::ComponentCostProfile;
static std::uint64_t time_value=0;
static std::uint64_t clock_value(){return time_value;}
static std::string read_output(std::FILE* file) {
    VJ_TEST_REQUIRE(std::fseek(file,0,SEEK_SET)==0);
    std::string output;char buffer[4096];
    while(const auto count=std::fread(buffer,1,sizeof(buffer),file)) output.append(buffer,count);
    VJ_TEST_REQUIRE(!std::ferror(file));return output;
}
static vj::test::IsolatedModuleRunner g_test_modules;

template<class Test>
static void run_test_module(std::string_view name, Test&& test) {
    g_test_modules.run(name, std::forward<Test>(test));
}

int main(int argc, char** argv) {
    const int configured = g_test_modules.configure(argc, argv, "cost-profile");
    if (configured != 0) return configured;
    run_test_module("candidate_owner_peak_and_shared_budget_are_distinct", [] {
        using Memory=vj::engine::cpp::ComponentCandidateMemory;
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        File file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(file);
        P profile(file.get(),clock_value);
        auto parent=std::make_shared<Memory>(1024);
        auto* parent_allocation=parent->allocate(40,alignof(std::max_align_t));
        auto child=Memory::create_child_owner(parent);VJ_TEST_REQUIRE(child);
        auto* child_allocation=child->allocate(60,alignof(std::max_align_t));
        const auto shared_peak=child->budget_peak_reserved_bytes();
        const auto child_peak=child->peak_reserved_bytes();
        child->deallocate(child_allocation,60,alignof(std::max_align_t));
        const auto child_reserved_after=child->reserved_bytes();
        VJ_TEST_REQUIRE(shared_peak>child_peak && child_peak==60 && child_reserved_after==0);
        profile.record_candidate_memory(shared_peak,child_peak,parent->limit_bytes());
        profile.record_candidate_memory_owner_reserved_after_attempt(child_reserved_after);
        profile.close();
        const auto output=read_output(file.get());
        VJ_TEST_REQUIRE(output.find("\"schema\":\"vj-component-cost/v50\"")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"memory\":{\"completedAttempts\":1,\"peakReservedBytes\":"+
            std::to_string(shared_peak)+",\"ownerPeakReservedBytes\":60,\"maxOwnerReservedBytesAfterAttempt\":0,\"ownerReservedAfterAttemptByDisposition\":{\"published\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"cancelled\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"failed\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"shutdownDiscarded\":{\"attempts\":0,\"maxOwnerReservedBytes\":0}},\"quotaBytes\":1024}")!=std::string::npos);
        child.reset();
        parent->deallocate(parent_allocation,40,alignof(std::max_align_t));
    });
    run_test_module("candidate_memory_retention_is_separated_by_disposition", [] {
        using Memory=vj::engine::cpp::ComponentCandidateMemory;
        using Disposition=P::CandidateMemoryDisposition;
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        File file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(file);
        P profile(file.get(),clock_value);

        auto published=std::make_shared<Memory>(1024);
        auto* published_allocation=published->allocate(73,alignof(std::max_align_t));
        const auto published_peak=published->peak_reserved_bytes();
        profile.record_candidate_memory(published->budget_peak_reserved_bytes(),published_peak,
            published->limit_bytes());
        profile.record_candidate_memory_owner_reserved_after_attempt(published->reserved_bytes(),
            Disposition::Published);

        auto cancelled=std::make_shared<Memory>(1024);
        auto* cancelled_allocation=cancelled->allocate(91,alignof(std::max_align_t));
        const auto cancelled_peak=cancelled->peak_reserved_bytes();
        cancelled->deallocate(cancelled_allocation,91,alignof(std::max_align_t));
        VJ_TEST_REQUIRE(cancelled->reserved_bytes()==0);
        profile.record_candidate_memory(cancelled->budget_peak_reserved_bytes(),cancelled_peak,
            cancelled->limit_bytes());
        profile.record_candidate_memory_owner_reserved_after_attempt(cancelled->reserved_bytes(),
            Disposition::Cancelled);
        profile.close();

        const auto output=read_output(file.get());
        VJ_TEST_REQUIRE(output.find("\"completedAttempts\":2")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"published\":{\"attempts\":1,\"maxOwnerReservedBytes\":73}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"cancelled\":{\"attempts\":1,\"maxOwnerReservedBytes\":0}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"failed\":{\"attempts\":0,\"maxOwnerReservedBytes\":0}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"shutdownDiscarded\":{\"attempts\":0,\"maxOwnerReservedBytes\":0}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"maxOwnerReservedBytesAfterAttempt\":73")!=std::string::npos);

        published->deallocate(published_allocation,73,alignof(std::max_align_t));
        VJ_TEST_REQUIRE(published->reserved_bytes()==0);
    });
    run_test_module("borrowed_workspace_reuse", [] {
        {
            using Workspace=vj::engine::cpp::ComponentBorrowedValueWorkspace;
            Workspace workspace;
            std::uint64_t caller_words[]{17,29};
            auto first=workspace.prepare(0,4);
            auto* first_storage=first.data();
            first[1]=caller_words;first[3]=caller_words+1;
            const auto warmed_allocation_count=allocation_count;
            workspace.release(0);
            for(const auto* alias:first)VJ_TEST_REQUIRE(alias==nullptr);
            auto reused=workspace.prepare(0,4);
            VJ_TEST_REQUIRE(allocation_count==warmed_allocation_count);
            VJ_TEST_REQUIRE(reused.data()==first_storage);
            for(const auto* alias:reused)VJ_TEST_REQUIRE(alias==nullptr);
            reused[0]=caller_words;
            auto nested=workspace.prepare(1,2);
            VJ_TEST_REQUIRE(nested.data()!=reused.data());
            auto deeper=workspace.prepare(8,16);
            VJ_TEST_REQUIRE(deeper.size()==16 && reused[0]==caller_words);
            workspace.release(0);workspace.release(1);workspace.release(8);
            for(const auto* alias:reused)VJ_TEST_REQUIRE(alias==nullptr);
            for(const auto* alias:nested)VJ_TEST_REQUIRE(alias==nullptr);
            for(const auto* alias:deeper)VJ_TEST_REQUIRE(alias==nullptr);
        }
    });
    run_test_module("candidate_derivation_subphase_serialization", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        constexpr P::CandidateDuration phases[]={
            P::CandidateDuration::DerivationSourceValidation,
            P::CandidateDuration::DerivationCapture,
            P::CandidateDuration::DerivationCanonicalLink,
            P::CandidateDuration::DerivationOptimizedRepublish,
            P::CandidateDuration::OptimizedPublishPass,
            P::CandidateDuration::OptimizedMetadataRebuild,
            P::CandidateDuration::OptimizedInitialAdmission,
            P::CandidateDuration::OptimizedRewritePass,
            P::CandidateDuration::OptimizedRecheck,
            P::CandidateDuration::OptimizedRecheckMetadataHost,
            P::CandidateDuration::OptimizedRecheckFunctions,
            P::CandidateDuration::OptimizedRecheckCaptureLayout,
            P::CandidateDuration::OptimizedRecheckBodies,
            P::CandidateDuration::OptimizedRecheckAnchors,
            P::CandidateDuration::OptimizedRecheckAggregateHost,
            P::CandidateDuration::OptimizedRecheckTypeTransfer,
            P::CandidateDuration::OptimizedBaselineRepublish,
            P::CandidateDuration::DerivationFreeze,
            P::CandidateDuration::DerivationBindingValidation,
            P::CandidateDuration::DerivationFinalSourceValidation,
            P::CandidateDuration::CaptureTableSnapshot,
            P::CandidateDuration::CaptureDeferredBodyRelocation,
            P::CandidateDuration::CaptureUnitCreation,
            P::CandidateDuration::CaptureRetainedCatalogValidation,
            P::CandidateDuration::CaptureUnitWireEncode,
            P::CandidateDuration::CaptureUnitOwnerValidation};
        constexpr const char* names[]={
            "derivationSourceValidation","derivationCapture","derivationCanonicalLink",
            "derivationOptimizedRepublish","optimizedPublishPass","optimizedMetadataRebuild",
            "optimizedInitialAdmission","optimizedRewritePass","optimizedRecheck",
            "optimizedRecheckMetadataHost","optimizedRecheckFunctions","optimizedRecheckCaptureLayout",
            "optimizedRecheckBodies","optimizedRecheckAnchors","optimizedRecheckAggregateHost",
            "optimizedRecheckTypeTransfer",
            "optimizedBaselineRepublish","derivationFreeze","derivationBindingValidation",
            "derivationFinalSourceValidation","captureTableSnapshot","captureDeferredBodyRelocation",
            "captureUnitCreation","captureRetainedCatalogValidation","captureUnitWireEncode",
            "captureUnitOwnerValidation"};
        File file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(file);
        P profile(file.get(),clock_value);
        for(std::size_t i=0;i<std::size(phases);++i)
            profile.record_candidate_duration(phases[i],static_cast<double>(i+1));
        profile.close();
        const auto output=read_output(file.get());
        for(std::size_t i=0;i<std::size(phases);++i){
            const auto value=std::to_string(i+1)+".000000";
            const std::string expected=std::string("\"")+names[i]+"\":{\"samples\":1,\"totalMs\":"+
                value+",\"minimumMs\":"+value+",\"maximumMs\":"+value+"}";
            VJ_TEST_REQUIRE(output.find(expected)!=std::string::npos);
        }
        VJ_TEST_REQUIRE(output.find("\"derivation\":{\"samples\":0")!=std::string::npos);
    });
    run_test_module("request_database_phase_serialization", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        File file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(file);
        P profile(file.get(),clock_value);
        profile.bind({});
        const P::RequestTierLedger::Identity identity{17,7,4,2};
        auto& ledger=profile.request_tier_ledger();
        VJ_TEST_REQUIRE(ledger.register_transfer_request(identity));
        VJ_TEST_REQUIRE(ledger.record_database_profile(identity.request,101,202,303,350,360,15,375,404,
            vj::engine::cpp::DatabaseDrainOrigin::WakeHandler,false,20,30,false,11,9));
        ledger.capture_abort(identity);
        ledger.retire(identity);
        profile.close();

        const auto output=read_output(file.get());
        VJ_TEST_REQUIRE(output.find("\"request\":17,\"owner\":7,\"slot\":4,\"generation\":2")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"databaseCalls\":1,\"databaseQueueNs\":101,\"databaseAcquireNs\":202,\"databaseWorkerNs\":303,\"databaseQueuePublishNs\":350,\"databasePublishToCoordinatorDrainNs\":360,\"databaseCoordinatorToOwnerDrainNs\":15,\"databasePublishToDrainNs\":375,\"databaseOwnerAcceptNs\":404")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"wakeHandler\":{\"calls\":1,\"latePublications\":0,\"splitSamples\":1,\"publishToBoundaryNs\":20,\"boundaryToCoordinatorNs\":30,\"wakeCallbackSamples\":1,\"lateWakePublications\":0,\"publishToWakeCallbackNs\":11,\"wakeCallbackToHandlerNs\":9,\"nativeWakeBlockerTypes\":{\"none\":1,\"socket\":0,\"shutdown\":0,\"semiSocket\":0,\"callback\":0}}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"abortDatabasePublishToCoordinatorDrainNs\":360,\"abortDatabaseCoordinatorToOwnerDrainNs\":15,\"abortDatabasePublishToDrainNs\":375,\"abortDatabaseOwnerAcceptNs\":404")!=std::string::npos);
    });
    run_test_module("profile_timing_and_serialization", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        File first(std::tmpfile(),std::fclose),second(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(first && second);
        auto a_owner=std::make_unique<P>(first.get(),clock_value),b_owner=std::make_unique<P>(second.get(),clock_value);
        auto& a=*a_owner;auto& b=*b_owner;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        const std::uint64_t source_offsets[]{12,UINT64_MAX};
        const std::string source_paths[]{"app/main.vj","std/child.vj"};
        a.bind(names,0,source_offsets,source_paths);b.bind({});
        for(int budget=0;budget<4;++budget){
            File file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(file);auto failed_owner=std::make_unique<P>(file.get(),clock_value);auto& failed=*failed_owner;
            fail_after=budget;bool rejected=false;try{failed.bind(names);}catch(const std::bad_alloc&){rejected=true;}fail_after=-1;VJ_TEST_REQUIRE(rejected);
            failed.bind(names);failed.close(); // Failed vector admission leaves a reusable unpublished owner.
        }
    #if defined(__unix__) || defined(__APPLE__)
        const auto child=::fork();VJ_TEST_REQUIRE(child>=0);
        if(!child){std::set_terminate([]{std::_Exit(86);});P::Scope count(&a,P::Phase::Scalar,0);a.close();std::_Exit(0);}
        int status;VJ_TEST_REQUIRE(::waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==86);
    #endif
        {
            P::Scope outer(&a,P::Phase::Dispatch);
            {
                P::FunctionTurn turn(&a);turn.select(0);time_value=10;
                const auto before=a.clock_reads();
                for(unsigned i=0;i<1024;++i){turn.select(0);P::Scope scalar(&a,P::Phase::Scalar,0);}
                VJ_TEST_REQUIRE(a.clock_reads()==before);
                {P::Scope call(&a,P::Phase::Call,0);time_value=30;}
                turn.select(1);time_value=40;
                {P::Scope gc(&a,P::Phase::Collection);time_value=50;}
                time_value=60;turn.select(0);
                // Independent profilers have distinct phase nesting and turn owners.
                {P::FunctionTurn empty(&b);P::Scope other(&b,P::Phase::OtherHost);time_value=70;}
            }
            time_value=80;
        }
        // Dispatch excludes its own timed Call (20) and Collection (10).
        // The independent profiler does not become its child. Function turns
        // cover [0,30]+[60,70] for function0 and [30,60] for function1.
        VJ_TEST_REQUIRE(a.counter(P::Phase::Dispatch).cpu_ns==50 && a.counter(P::Phase::Call).cpu_ns==20);
        VJ_TEST_REQUIRE(a.counter(P::Phase::Collection).cpu_ns==10 && b.counter(P::Phase::OtherHost).cpu_ns==10);
        VJ_TEST_REQUIRE(a.counter(P::Phase::Call).calls==1 && a.clock_reads()==10 && b.clock_reads()==2);
        a.record_candidate_memory(12,10,64);
        a.record_candidate_memory_peak(24,20,64);
        a.record_candidate_memory_owner_reserved_after_attempt(17);
        a.record_candidate_memory_peak(18,18,64);
        a.record_checked_dispatch_step(0);
        a.record_checked_dispatch_opcode(0,13);
        a.record_checked_native_call_fallback(vj::engine::cpp::CheckedNativeCallFallbackReason::QuantumTooSmall,0);
        a.record_checked_loop_step(0);
        a.record_checked_loop_step(1);
        a.record_rooted_native_entry(P::RootedNativeTier::Jit,0);
        a.record_rooted_native_entry(P::RootedNativeTier::Baseline,0);
        a.record_rooted_native_entry(P::RootedNativeTier::Optimized,0);
        a.record_rooted_native_instructions(P::RootedNativeTier::Jit,17,0);
        a.record_rooted_native_instructions(P::RootedNativeTier::Optimized,1,0);
        a.record_native_opcode_attempts(1,0,P::RootedNativeTier::Baseline);
        a.record_native_opcode_attempts(1,0,P::RootedNativeTier::Jit);
        a.record_native_opcode_attempts(1,0,P::RootedNativeTier::Optimized);
        a.record_native_opcode_attempts(11,1,P::RootedNativeTier::Baseline,true);
        a.record_native_opcode_attempts(1,1,P::RootedNativeTier::Jit,false,true);
        a.record_rooted_native_instructions(P::RootedNativeTier::Baseline,1,0);
        a.record_native_opcode_completions(1,0,P::RootedNativeTier::Baseline,false,false);
        a.record_native_opcode_completions(1,0,P::RootedNativeTier::Jit,false,false);
        a.record_native_opcode_completions(1,0,P::RootedNativeTier::Optimized,false,false);
        a.record_native_opcode_completions(1,1,P::RootedNativeTier::Jit,false,true);
        a.record_native_trace_attempt(1);
        a.record_native_trace_completion(11,1);
        a.record_trace_async_resume_observation(1,17);
        P::record_tier_promotion_event_callback(&a,
            vj::engine::cpp::ComponentTierPromotionEvent::TraceAsyncResumeThreshold,1);
        a.record_trace_over_optimized_dispatch_selection(1);
        a.record_borrowed_native_entry(P::RootedNativeTier::Jit,1);
        a.record_borrowed_native_instructions(P::RootedNativeTier::Jit,23,1);
        a.record_native_call_storage_push(false,false,false,false);
        a.record_native_call_storage_push(false,false,true,false);
        a.record_native_call_storage_push(true,false,true,true);
        a.record_native_call_storage_push(false,true,false,false);
        a.close();a.close();b.close();
        {P::FunctionTurn closed(&a),absent(nullptr);closed.select(0);P::Scope disabled(&a,P::Phase::Call);time_value=90;}
        VJ_TEST_REQUIRE(a.clock_reads()==10 && a.counter(P::Phase::Call).calls==1);
        const auto output=read_output(first.get());
        VJ_TEST_REQUIRE(output.find("\"completedAttempts\":1,\"peakReservedBytes\":24,\"ownerPeakReservedBytes\":20,\"maxOwnerReservedBytesAfterAttempt\":17,\"ownerReservedAfterAttemptByDisposition\":{\"published\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"cancelled\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"failed\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"shutdownDiscarded\":{\"attempts\":0,\"maxOwnerReservedBytes\":0}},\"quotaBytes\":64")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"clockReads\":10")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nativeCallStoragePushAttempts\":4,\"nativeCallStoragePushReuses\":1,\"nativeCallStoragePushSegmentGrowths\":2,\"nativeCallStoragePushRecordGrowths\":1,\"nativeCallStoragePushOverflows\":1,\"nativeCallStoragePushRejections\":1")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"collection\":{\"calls\":1,\"cpuNs\":10}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"call\":{\"calls\":1,\"cpuNs\":20}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"functionAndPhaseTimesOverlap\":true")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"performanceScoresExcluded\":true")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"schema\":\"vj-component-cost/v50\"")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"memory\":{\"completedAttempts\":1,\"peakReservedBytes\":24,\"ownerPeakReservedBytes\":20,\"maxOwnerReservedBytesAfterAttempt\":17,\"ownerReservedAfterAttemptByDisposition\":{\"published\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"cancelled\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"failed\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"shutdownDiscarded\":{\"attempts\":0,\"maxOwnerReservedBytes\":0}},\"quotaBytes\":64}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"checkedDispatchSteps\":1,\"checkedDispatchUnit\":\"validated-opcode-dispatch\"")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"checkedLoopSteps\":2,\"checkedLoopUnit\":\"checked-loop-budget-quantum-including-terminators\"")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"checkedDispatchStepsByFunction\":{\"0\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"checkedLoopStepsByFunction\":{\"0\":1,\"1\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"checkedDispatchOpcodeCounts\":{\"13\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"checkedDispatchOpcodesByFunction\":[{\"function\":0,\"opcode\":13,\"count\":1}]")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"checkedNativeCallFallbacksByFunction\":[{\"function\":0,\"reason\":4,\"count\":1}]")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"entryFunction\":0")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nativeOpcodeAttempts\":15")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"traceAsyncResumeObservations\":1")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"traceAsyncResumeObservationsByTierOwner\":[{\"ownerId\":17,\"function\":1,\"observations\":1}],\"traceAsyncResumeOwnerAttributionDrops\":0")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"traceOverOptimizedDispatchSelections\":1")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"promotionEvents\":{\"nativePromotion\":0,\"jitFeedbackThreshold\":0,\"optimizedFeedbackThreshold\":0,\"traceFeedbackThreshold\":0,\"traceBackedgeThreshold\":0,\"traceAsyncResumeThreshold\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nativeOpcodeAttemptsByFunction\":{\"0\":3,\"1\":12}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nativeOpcodeAttemptsByTier\":{\"baseline\":1,\"jit\":2,\"optimized\":1,\"trace\":11}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nativeOpcodeCompletions\":15")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nativeOpcodeCompletionsByTier\":{\"baseline\":1,\"jit\":2,\"optimized\":1,\"trace\":11}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nativeOpcodeCompletionsByFunction\":{\"0\":3,\"1\":12}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nameHex\":\"73616d706c6522006e616d65\",\"rootedTierAttempts\":[1,1,1],\"rootedTierInstructions\":[1,17,1],\"rootedTierCompletedInstructions\":[1,1,1],\"nativeTraceAttempts\":0,\"nativeTraceInstructions\":0,\"nativeTraceExits\":0,\"traceAsyncResumeObservations\":0,\"traceOverOptimizedDispatchSelections\":0,\"promotionEvents\":{\"nativePromotion\":0,\"jitFeedbackThreshold\":0,\"optimizedFeedbackThreshold\":0,\"traceFeedbackThreshold\":0,\"traceBackedgeThreshold\":0,\"traceAsyncResumeThreshold\":0},\"rootedTierOpcodeAttempts\":[1,1,1],\"borrowedTierAttempts\":[0,0,0],\"borrowedTierInstructions\":[0,0,0],\"borrowedTierOpcodeAttempts\":[0,0,0],\"borrowedTierCompletedInstructions\":[0,0,0],\"scopes\":1025,\"cpuNs\":40,\"segments\":2")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"nameHex\":\"6368696c64\",\"rootedTierAttempts\":[0,0,0],\"rootedTierInstructions\":[0,0,0],\"rootedTierCompletedInstructions\":[0,0,0],\"nativeTraceAttempts\":1,\"nativeTraceInstructions\":11,\"nativeTraceExits\":0,\"traceAsyncResumeObservations\":1,\"traceOverOptimizedDispatchSelections\":1,\"promotionEvents\":{\"nativePromotion\":0,\"jitFeedbackThreshold\":0,\"optimizedFeedbackThreshold\":0,\"traceFeedbackThreshold\":0,\"traceBackedgeThreshold\":0,\"traceAsyncResumeThreshold\":1},\"rootedTierOpcodeAttempts\":[0,0,0],\"borrowedTierAttempts\":[0,1,0],\"borrowedTierInstructions\":[0,23,0],\"borrowedTierOpcodeAttempts\":[0,1,0],\"borrowedTierCompletedInstructions\":[0,1,0],\"scopes\":0,\"cpuNs\":30,\"segments\":1")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"segments\":2,\"attributedExclusiveCpuNs\":20,\"sourceOffset\":12,\"sourcePathHex\":\"6170702f6d61696e2e766a\"}")!=std::string::npos);
        VJ_TEST_REQUIRE(output.find("\"segments\":1,\"attributedExclusiveCpuNs\":0,\"sourceOffset\":null,\"sourcePathHex\":\"7374642f6368696c642e766a\"}")!=std::string::npos);
        VJ_TEST_REQUIRE(std::fputc('x',first.get())!=EOF);
    });
    run_test_module("function_exclusive_timing", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        File exclusive_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(exclusive_file);
        auto exclusive_owner=std::make_unique<P>(exclusive_file.get(),clock_value);auto& exclusive=*exclusive_owner;
        exclusive.bind(names);time_value=0;
        {
            P::Scope caller(&exclusive,P::Phase::Boundary,0);time_value=5;
            {P::Scope callee(&exclusive,P::Phase::FrameExecution,1);time_value=12;}
            time_value=20;
        }
        exclusive.close();
        const auto exclusive_output=read_output(exclusive_file.get());
        VJ_TEST_REQUIRE(exclusive_output.find("\"functionExclusiveTimingMode\":\"phase-scope-flat\"")!=std::string::npos);
        VJ_TEST_REQUIRE(exclusive_output.find("\"id\":0,\"nameHex\":\"73616d706c6522006e616d65\"")!=std::string::npos);
        VJ_TEST_REQUIRE(exclusive_output.find("\"segments\":0,\"attributedExclusiveCpuNs\":13")!=std::string::npos);
        VJ_TEST_REQUIRE(exclusive_output.find("\"id\":1,\"nameHex\":\"6368696c64\"")!=std::string::npos);
        VJ_TEST_REQUIRE(exclusive_output.find("\"segments\":0,\"attributedExclusiveCpuNs\":7")!=std::string::npos);
    });
    run_test_module("native_call_child_attribution", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        File native_call_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(native_call_file);
        auto native_call_owner=std::make_unique<P>(native_call_file.get(),clock_value);auto& native_call_profile=*native_call_owner;
        native_call_profile.bind(names);time_value=0;
        {P::Scope native_call(&native_call_profile,P::Phase::NativeCall,0);time_value=7;}
        native_call_profile.record_native_call_child(1,3);
        native_call_profile.close();
        const auto native_call_output=read_output(native_call_file.get());
        VJ_TEST_REQUIRE(native_call_output.find("\"nativeCallByFunction\":{\"0\":{\"nameHex\":\"73616d706c6522006e616d65\",\"calls\":1,\"cpuNs\":7}}")!=std::string::npos);
        VJ_TEST_REQUIRE(native_call_output.find("\"nativeCallChildByFunction\":{\"1\":{\"nameHex\":\"6368696c64\",\"calls\":1,\"cpuNs\":3}}")!=std::string::npos);
    });
    run_test_module("inline_host_effects", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        File inline_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(inline_file);
        auto inline_owner=std::make_unique<P>(inline_file.get(),clock_value);auto& inline_profile=*inline_owner;
        time_value=0;
        {
            P::InlineHostEffect effect(&inline_profile,P::Phase::Filesystem,41);
            time_value=21;effect.commit();time_value=25;
        }
        {
            P::InlineHostEffect unsupported(&inline_profile,P::Phase::Database,47);
            time_value=100; // Unsupported attempts are discarded, not charged as effects.
        }
        {
            P::InlineHostEffect indirect(&inline_profile,P::Phase::OtherHost);
            time_value=115;indirect.commit();
        }
        inline_profile.close();
        const auto inline_output=read_output(inline_file.get());
        VJ_TEST_REQUIRE(inline_output.find("\"schema\":\"vj-component-cost/v50\"")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("\"evictedAggregateIncomplete\":false")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("\"processPromotionEvents\":{")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("}},\"asyncJitCompilationAttribution\":{\"schema\":\"vj.async-jit-request-events/v2\"")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("}}},\"requestParameterTransfer\":{")==std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("\"candidateGeneration\":{\"submitted\":")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.ends_with("\"quotaBytes\":0}}}\n"));
        VJ_TEST_REQUIRE(inline_output.find("\"nativeParameterBorrowedLeafMapValues\":0")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("\"inlineHostEffects\":{\"byIdentity\":{\"41\":{\"calls\":1,\"cpuNs\":25")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("\"unattributed\":{\"calls\":1,\"cpuNs\":15")!=std::string::npos);
        VJ_TEST_REQUIRE(inline_output.find("\"47\":") == std::string::npos);
    });
    run_test_module("trace_completion_and_exit_invariants", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        File trace_invariant_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(trace_invariant_file);
        auto trace_invariant_owner=std::make_unique<P>(trace_invariant_file.get(),clock_value);
        auto& trace_invariant=*trace_invariant_owner;trace_invariant.bind(names);
        // A completion callback without an entry is malformed; it must remain
        // visible as an orphan rather than synthesizing an attempt.
        trace_invariant.record_native_trace_completion(7,0);trace_invariant.close();
        const auto trace_invariant_output=read_output(trace_invariant_file.get());
        VJ_TEST_REQUIRE(trace_invariant_output.find("\"nativeTraceAttempts\":0,\"nativeTraceCompletedInstructions\":7")!=std::string::npos);
        VJ_TEST_REQUIRE(trace_invariant_output.find("\"nativeTraceOrphanCompletions\":1")!=std::string::npos);
        File trace_exit_invariant_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(trace_exit_invariant_file);
        auto trace_exit_invariant_owner=std::make_unique<P>(trace_exit_invariant_file.get(),clock_value);
        auto& trace_exit_invariant=*trace_exit_invariant_owner;trace_exit_invariant.bind(names);
        // Exits without matching entries are malformed and must not be repaired.
        trace_exit_invariant.record_native_trace_exit(0);
        trace_exit_invariant.record_native_trace_exit(0);
        trace_exit_invariant.close();
        const auto trace_exit_invariant_output=read_output(trace_exit_invariant_file.get());
        VJ_TEST_REQUIRE(trace_exit_invariant_output.find("\"nativeTraceAttempts\":0,\"nativeTraceCompletedInstructions\":0,\"nativeTraceExits\":2")!=std::string::npos);
        VJ_TEST_REQUIRE(trace_exit_invariant_output.find("\"nativeTraceOrphanExits\":2")!=std::string::npos);
    });
    run_test_module("unattributed_trace_and_dispatch_attribution", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        File unattributed_trace_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(unattributed_trace_file);
        auto unattributed_trace_owner=std::make_unique<P>(unattributed_trace_file.get(),clock_value);
        auto& unattributed_trace=*unattributed_trace_owner;unattributed_trace.bind(names);
        unattributed_trace.record_host(24);
        unattributed_trace.record_checked_host(24,13);
        unattributed_trace.record_checked_dispatch_step();
        unattributed_trace.record_checked_dispatch_opcode(UINT32_MAX,13);
        // Aggregate trace counters must retain callbacks that arrive before a
        // function identity is available; per-function rows cannot be the
        // aggregate source for those legitimate deoptimization-boundary events.
        unattributed_trace.record_native_trace_attempt(UINT32_MAX);
        unattributed_trace.record_native_trace_completion(3,UINT32_MAX);
        unattributed_trace.record_native_trace_exit(UINT32_MAX);
        unattributed_trace.close();
        const auto unattributed_trace_output=read_output(unattributed_trace_file.get());
        VJ_TEST_REQUIRE(unattributed_trace_output.find("\"hostCalls\":{\"24\":1},\"checkedHostCalls\":{\"24:13\":1},\"checkedHostCallDrops\":0")!=std::string::npos);
        VJ_TEST_REQUIRE(unattributed_trace_output.find("\"checkedDispatchOpcodeCounts\":{\"13\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(unattributed_trace_output.find("\"checkedDispatchOpcodesByFunction\":[{\"function\":4294967295,\"opcode\":13,\"count\":1}]")!=std::string::npos);
        VJ_TEST_REQUIRE(unattributed_trace_output.find("\"nativeTraceAttempts\":1,\"nativeTraceCompletedInstructions\":3,\"nativeTraceExits\":1")!=std::string::npos);
        VJ_TEST_REQUIRE(unattributed_trace_output.find("\"nativeTraceOrphanCompletions\":0")!=std::string::npos);
        VJ_TEST_REQUIRE(unattributed_trace_output.find("\"nativeTraceOrphanExits\":0")!=std::string::npos);
    });
    run_test_module("sampled_machine_counters", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        File sampled_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(sampled_file);
        auto sampled_owner=std::make_unique<P>(sampled_file.get(),clock_value,1,17);auto& sampled=*sampled_owner;sampled.bind(names);time_value=0;
        {
            P::Scope dispatch(&sampled,P::Phase::Dispatch);P::FunctionTurn turn(&sampled);turn.select(0);
            {P::Scope call(&sampled,P::Phase::Call);time_value=5;
                {P::Scope string(&sampled,P::Phase::StringHost);time_value=15;}
                time_value=20;}
        }
        sampled.record_native_machine_exit(1,
            static_cast<std::uint32_t>(vj::engine::cpp::ComponentNativeExit::Handoff),
            static_cast<std::uint32_t>(vj::engine::cpp::ComponentNativeHandoffReason::Operation), 13);
        sampled.record_native_machine_exit(1,
            static_cast<std::uint32_t>(vj::engine::cpp::ComponentNativeExit::Continue), 0, 55);
        sampled.record_native_machine_exit(1,
            static_cast<std::uint32_t>(vj::engine::cpp::ComponentNativeExit::Handoff),
            static_cast<std::uint32_t>(vj::engine::cpp::ComponentNativeHandoffReason::OperationHelperMissing), 13);
        sampled.record_native_machine_exit(1,
            static_cast<std::uint32_t>(vj::engine::cpp::ComponentNativeExit::Handoff),
            static_cast<std::uint32_t>(vj::engine::cpp::ComponentNativeHandoffReason::UnsupportedInstruction), 13);
        sampled.record_native_machine_handoff_kind(1, 12);
        sampled.record_native_machine_handoff_path(1, 2);
        sampled.record_native_machine_helper_entry(1, false);
        sampled.record_native_machine_helper_entry(1, true);
        sampled.record_native_call_child(1,9);
        VJ_TEST_REQUIRE(sampled.clock_reads()==6);
        VJ_TEST_REQUIRE(sampled.counter(P::Phase::Call).sampled_calls==1 && sampled.counter(P::Phase::Call).sampled_inclusive_cpu_ns==20);
        VJ_TEST_REQUIRE(sampled.counter(P::Phase::StringHost).sampled_calls==1 && sampled.counter(P::Phase::StringHost).sampled_inclusive_cpu_ns==10);
        VJ_TEST_REQUIRE(sampled.counter(P::Phase::Dispatch).sampled_calls==1 && sampled.counter(P::Phase::Dispatch).sampled_inclusive_cpu_ns==20);
        sampled.close();
        const auto sampled_output=read_output(sampled_file.get());
        VJ_TEST_REQUIRE(sampled_output.find("\"schema\":\"vj-component-cost/v50\"")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeParameterBorrowedLeafMapValues\":0")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeParameterInitializedCheckCpuNs\":0")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"functionExclusiveTimingMode\":\"disabled-by-sampling\"")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"functionTimingEnabled\":false")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"sampledCalls\":1,\"sampledInclusiveCpuNs\":20")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeMachineExitTargets\":{\"1:0\":3,\"1:7\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeMachineHandoffReasons\":{\"1\":1,\"6\":1,\"8\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeMachineExitOpcodes\":{\"13\":3,\"55\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeMachineHandoffKindsByFunction\":{\"1:12\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeMachineHandoffPathsByFunction\":{\"1:2\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeMachineHelperEntriesByFunction\":{\"1:0\":1,\"1:1\":1}")!=std::string::npos);
        VJ_TEST_REQUIRE(sampled_output.find("\"nativeCallChildByFunction\":{\"1\":{\"nameHex\":\"6368696c64\",\"calls\":1,\"cpuNs\":null}}")!=std::string::npos);
    });
    run_test_module("sparse_sampling_and_configuration", [] {
        using File=std::unique_ptr<std::FILE,decltype(&std::fclose)>;
        const std::string names[]{std::string("sample\"\0name",12),"child"};
        File sparse_file(std::tmpfile(),std::fclose);VJ_TEST_REQUIRE(sparse_file);auto sparse_owner=std::make_unique<P>(sparse_file.get(),clock_value,64,17);auto& sparse=*sparse_owner;sparse.bind(names);
        std::uint64_t state=17,expected=0;
        for(unsigned i=0;i<4096;++i){
            state^=state>>12;state^=state<<25;state^=state>>27;
            if(((state*UINT64_C(2685821657736338717))&63)==0)++expected;
            P::Scope scope(&sparse,P::Phase::Scalar,0);time_value+=5;
        }
        VJ_TEST_REQUIRE(expected>32 && expected<96);
        VJ_TEST_REQUIRE(sparse.counter(P::Phase::Scalar).calls==4096 && sparse.counter(P::Phase::Scalar).sampled_calls==expected);
        VJ_TEST_REQUIRE(sparse.counter(P::Phase::Scalar).sampled_inclusive_cpu_ns==5*expected && sparse.clock_reads()==2*expected);
        sparse.close();
        for(const auto period:{UINT64_C(3),UINT64_C(2097152)}){
            bool rejected=false;try{auto invalid=std::make_unique<P>(sparse_file.get(),clock_value,period,17);}catch(const std::invalid_argument&){rejected=true;}VJ_TEST_REQUIRE(rejected);
        }
    #if defined(__unix__) || defined(__APPLE__)
        const auto* old_path=std::getenv("VJ_COMPONENT_COST_PROFILE_FILE");
        const auto* old_period=std::getenv("VJ_COMPONENT_COST_SAMPLE_PERIOD");
        const bool had_path=old_path!=nullptr,had_period=old_period!=nullptr;
        const std::string saved_path=old_path?old_path:"",saved_period=old_period?old_period:"";
        auto path=vj::test::module_temp_pattern("vj-component-profile-XXXXXX");
        const auto fd=::mkstemp(path.data());VJ_TEST_REQUIRE(fd>=0 && ::close(fd)==0);
        VJ_TEST_REQUIRE(::setenv("VJ_COMPONENT_COST_PROFILE_FILE",path.c_str(),1)==0);
        for(const char* invalid:{"","0","3","2097152","18446744073709551616","64x","-1"}){
            VJ_TEST_REQUIRE(::setenv("VJ_COMPONENT_COST_SAMPLE_PERIOD",invalid,1)==0);
            bool rejected=false;try{auto native=std::make_unique<P>();}catch(const std::invalid_argument&){rejected=true;}VJ_TEST_REQUIRE(rejected);
        }
        VJ_TEST_REQUIRE(::setenv("VJ_COMPONENT_COST_SAMPLE_PERIOD","64",1)==0);
        {auto native=std::make_unique<P>();native->bind(names);P::Scope scope(native.get(),P::Phase::Scalar,0);}
        if(had_path)VJ_TEST_REQUIRE(::setenv("VJ_COMPONENT_COST_PROFILE_FILE",saved_path.c_str(),1)==0);else VJ_TEST_REQUIRE(::unsetenv("VJ_COMPONENT_COST_PROFILE_FILE")==0);
        if(had_period)VJ_TEST_REQUIRE(::setenv("VJ_COMPONENT_COST_SAMPLE_PERIOD",saved_period.c_str(),1)==0);else VJ_TEST_REQUIRE(::unsetenv("VJ_COMPONENT_COST_SAMPLE_PERIOD")==0);
        VJ_TEST_REQUIRE(::unlink(path.c_str())==0);
    #endif
        bool rejected_seed=false;try{auto invalid=std::make_unique<P>(sparse_file.get(),clock_value,1,0);}catch(const std::invalid_argument&){rejected_seed=true;}VJ_TEST_REQUIRE(rejected_seed);
    });
    return g_test_modules.finish();
}
