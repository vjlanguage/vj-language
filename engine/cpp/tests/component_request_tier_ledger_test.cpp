#include "vj/component_request_tier_ledger.hpp"
#include "vj/component_cost_profile.hpp"
#include "support/isolated_module_runner.hpp"

#include <cstdlib>
#include <limits>
#include <cstdio>
#include <cerrno>
#include <iostream>
#include <string_view>
#include <sys/wait.h>
#include <unistd.h>
#include <source_location>
#include <string>
#include <thread>
#include <vector>
#include <utility>

using Ledger = vj::engine::cpp::ComponentRequestTierLedger<2>;

static void require(bool condition, const std::source_location& location = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "%s:%u: requirement failed\n", location.file_name(), location.line());
        std::abort();
    }
}

static std::uint64_t clock_value() { return 1; }

static vj::test::IsolatedModuleRunner g_test_modules;

template<class Test>
static void run_test_module(std::string_view name, Test&& test) {
    g_test_modules.run(name, std::forward<Test>(test));
}

int main(int argc, char** argv) {
    const int configured = g_test_modules.configure(argc, argv, "request-tier ledger");
    if (configured != 0) return configured;
    run_test_module("jit_failure_categories", [] {
        require(vj::engine::cpp::component_jit_failure_category(
                    "native code x86 baseline encoding: rejected") ==
                vj::engine::cpp::ComponentJitFailureCategory::EncoderRejected);
        require(vj::engine::cpp::component_jit_failure_category(
                    "native baseline owner retired") ==
                vj::engine::cpp::ComponentJitFailureCategory::RetiredOwner);
        require(vj::engine::cpp::component_jit_failure_category(
                    "native baseline was not published after an attempt") ==
                vj::engine::cpp::ComponentJitFailureCategory::BaselineUnavailable);
        require(vj::engine::cpp::component_jit_failure_category("allocation failed") ==
                vj::engine::cpp::ComponentJitFailureCategory::Allocation);
    });
    run_test_module("request_scope_attribution", [] {
        const Ledger::Identity first{1, 7, 4, 1};
        const Ledger::Identity reused{2, 7, 4, 2};
        Ledger ledger;
        {
            Ledger::Scope outer(ledger, first);
            ledger.record(3, 1, 4);
            ledger.record(3, 1, 9, true);
            ledger.capture_abort(first);
            {
                Ledger::Suspend unrelated(ledger);
                require(!ledger.active());
            }
            require(ledger.active());
            {
                Ledger::Scope inner(ledger, reused);
                ledger.record(3, 1, 8);
            }
            ledger.record(3, 1, 2);
        }
        require(!ledger.incomplete());
        require(ledger.size() == 2);
        require(ledger.entry(0).identity == first && ledger.entry(0).instructions[1] == 6);
        require(ledger.entry(0).borrowed_instructions[1] == 9);
        require(ledger.entry(0).abort_captured && ledger.entry(0).abort_instructions[1] == 4);
        require(ledger.entry(0).abort_borrowed_instructions[1] == 9);
        require(!ledger.entry(1).abort_captured);
        require(ledger.entry(1).identity == reused && ledger.entry(1).instructions[1] == 8);
        {
            Ledger::Scope outer(ledger, first);
            ledger.record(4, 0, 1);
        }
        require(ledger.incomplete() && ledger.size() == 2);

        Ledger overflow;
        {
            Ledger::Scope scope(overflow, first);
            overflow.record(3, 1, std::numeric_limits<std::uint64_t>::max());
            overflow.record(3, 1, 1);
        }
        require(overflow.incomplete());
        require(overflow.entry(0).instructions[1] == std::numeric_limits<std::uint64_t>::max());

        Ledger unknown;
        unknown.record(3, 1, 1);
        require(unknown.incomplete() && unknown.size() == 0);
        Ledger uncorrelated_event;
        require(uncorrelated_event.record_deoptimization());
        require(uncorrelated_event.unattributed_tier_events().deoptimizations == 1 &&
                !uncorrelated_event.tier_event_incomplete() &&
                !uncorrelated_event.transfer_incomplete());
        Ledger invalid;
        {
            Ledger::Scope scope(invalid, {1, 7, 4, 0});
            invalid.record(3, 1, 1);
        }
        require(invalid.incomplete() && invalid.size() == 0);
        Ledger repeated_abort;
        {
            Ledger::Scope scope(repeated_abort, first);
            repeated_abort.record(3, 1, 1);
        }
        repeated_abort.capture_abort(first);
        repeated_abort.capture_abort(first);
        require(repeated_abort.incomplete());
    });
    run_test_module("request_retirement", [] {
        const Ledger::Identity first{1, 7, 4, 1};
        const Ledger::Identity reused{2, 7, 4, 2};
        Ledger retained;
        {
            Ledger::Scope scope(retained, first);
            retained.record(3, 1, 12);
            retained.record(4, 1, 13);
        }
        require(retained.size() == 2);
        retained.retire(first);
        require(retained.size() == 0 && !retained.incomplete());
        {
            Ledger::Scope scope(retained, reused);
            retained.record(3, 2, 14);
            retained.record(4, 2, 15);
        }
        retained.retire(reused);
        require(retained.size() == 0 && !retained.incomplete());
        require(retained.retired_requests() == 2);
    });
    run_test_module("transfer_attribution", [] {
        const Ledger::Identity first{1, 7, 4, 1};
        const Ledger::Identity reused{2, 7, 4, 2};
        Ledger transfer_attribution;
        require(transfer_attribution.register_transfer_request(first));
        {
            Ledger::Scope scope(transfer_attribution, first);
            transfer_attribution.record_transfer(400);
            transfer_attribution.record_transfer(600);
        }
        transfer_attribution.capture_abort(first);
        {
            Ledger::Scope scope(transfer_attribution, first);
            transfer_attribution.record_transfer(200);
        }
        require(transfer_attribution.record_database_profile(first.request, 101, 202, 303, 350, 360, 15, 375, 404,
            vj::engine::cpp::DatabaseDrainOrigin::WakeHandler, false, 5, 7, false, 11, 13));
        transfer_attribution.retire(first);
        require(!transfer_attribution.transfer_incomplete());
        require(transfer_attribution.transfer_size() == 1);
        const auto& transfer_entry = transfer_attribution.transfer_entry(0);
        require(transfer_entry.identity == first && transfer_entry.completed && transfer_entry.abort_captured);
        require(transfer_entry.cpu_ns == 1200 && transfer_entry.calls == 3);
        require(transfer_entry.abort_cpu_ns == 1000 && transfer_entry.abort_calls == 2);
        require(transfer_attribution.transfer_entry(0).database_calls == 1);
        require(transfer_attribution.transfer_entry(0).database_queue_ns == 101);
        require(transfer_attribution.transfer_entry(0).database_acquire_ns == 202);
        require(transfer_attribution.transfer_entry(0).database_worker_ns == 303);
        require(transfer_attribution.transfer_entry(0).database_queue_publish_ns == 350);
        require(transfer_attribution.transfer_entry(0).database_publish_to_coordinator_drain_ns == 360);
        require(transfer_attribution.transfer_entry(0).database_coordinator_to_owner_drain_ns == 15);
        require(transfer_attribution.transfer_entry(0).database_publish_to_drain_ns == 375);
        require(transfer_attribution.transfer_entry(0).database_owner_accept_ns == 404);
        const auto& wake_drain=transfer_attribution.transfer_entry(0).database_drain_attribution[
            static_cast<std::size_t>(vj::engine::cpp::DatabaseDrainOrigin::WakeHandler)];
        require(wake_drain.calls==1 && wake_drain.split_samples==1 && wake_drain.late_publications==0);
        require(wake_drain.publish_to_boundary_ns==5 && wake_drain.boundary_to_coordinator_ns==7);
        require(wake_drain.wake_callback_samples==1 && wake_drain.late_wake_publications==0);
        require(wake_drain.publish_to_wake_callback_ns==11 && wake_drain.wake_callback_to_handler_ns==13);
        require(transfer_attribution.transfer_entry(0).abort_database_drain_attribution[
            static_cast<std::size_t>(vj::engine::cpp::DatabaseDrainOrigin::WakeHandler)].calls==0);

        Ledger late_handler_publication;
        require(late_handler_publication.register_transfer_request(first));
        require(late_handler_publication.record_database_profile(first.request, 1, 2, 3, 4, 5, 6, 11, 12,
            vj::engine::cpp::DatabaseDrainOrigin::PostHandler, false, 5, 3, false, 0, 0));
        require(late_handler_publication.record_database_profile(first.request, 1, 2, 3, 4, 5, 6, 11, 12,
            vj::engine::cpp::DatabaseDrainOrigin::PostHandler, true, 0, 0, false, 0, 0));
        const auto& late=late_handler_publication.transfer_entry(0).database_drain_attribution[
            static_cast<std::size_t>(vj::engine::cpp::DatabaseDrainOrigin::PostHandler)];
        require(late.calls==2 && late.late_publications==1 && late.split_samples==1);
        require(late.publish_to_boundary_ns==5 && late.boundary_to_coordinator_ns==3);

        Ledger transfer_overflow;
        require(transfer_overflow.register_transfer_request(first));
        require(transfer_overflow.register_transfer_request(reused));
        require(!transfer_overflow.register_transfer_request({3, 7, 4, 3}));
        require(transfer_overflow.transfer_incomplete() && transfer_overflow.dropped_transfer_entries() == 0);
    });
    run_test_module("wake_callback_phase_attribution", [] {
        const Ledger::Identity request{9, 7, 4, 9};
        Ledger ledger;
        require(ledger.register_transfer_request(request));
        require(ledger.record_database_profile(request.request, 1, 2, 3, 4, 5, 6, 11, 12,
            vj::engine::cpp::DatabaseDrainOrigin::WakeHandler, false, 9, 2, true, 0, 0, 3));
        const auto& wake = ledger.transfer_entry(0).database_drain_attribution[
            static_cast<std::size_t>(vj::engine::cpp::DatabaseDrainOrigin::WakeHandler)];
        require(wake.calls == 1 && wake.late_wake_publications == 1 && wake.wake_callback_samples == 0);
        require(wake.publish_to_wake_callback_ns == 0 && wake.wake_callback_to_handler_ns == 0);
        require(wake.native_wake_blocker_types == std::array<std::uint64_t, 5>{0, 0, 0, 0, 1});

        Ledger blockers;
        require(blockers.register_transfer_request(request));
        for (int blocker = -1; blocker <= 3; ++blocker) {
            require(blockers.record_database_profile(request.request, 1, 2, 3, 4, 5, 6, 11, 12,
                vj::engine::cpp::DatabaseDrainOrigin::WakeHandler, false, 9, 2, false, 0, 0, blocker));
        }
        const auto& blocker_counts = blockers.transfer_entry(0).database_drain_attribution[
            static_cast<std::size_t>(vj::engine::cpp::DatabaseDrainOrigin::WakeHandler)];
        require(blocker_counts.native_wake_blocker_types == std::array<std::uint64_t, 5>{1, 1, 1, 1, 1});
        require(!blockers.record_database_profile(request.request, 1, 2, 3, 4, 5, 6, 11, 12,
            vj::engine::cpp::DatabaseDrainOrigin::WakeHandler, false, 9, 2, false, 0, 0, 4));
        require(blockers.transfer_incomplete());

        Ledger overflow;
        require(overflow.register_transfer_request(request));
        require(overflow.record_database_profile(request.request, 1, 2, 3, 4, 5, 6, 11, 12,
            vj::engine::cpp::DatabaseDrainOrigin::WakeHandler, false, 9, 2, false,
            std::numeric_limits<std::uint64_t>::max(), 0));
        require(!overflow.record_database_profile(request.request, 1, 2, 3, 4, 5, 6, 11, 12,
            vj::engine::cpp::DatabaseDrainOrigin::WakeHandler, false, 9, 2, false, 1, 0));
        require(overflow.transfer_incomplete());
    });
    run_test_module("wake_callback_json_serialization", [] {
        auto* file = std::tmpfile();
        require(file != nullptr);
        {
            using Profile = vj::engine::cpp::ComponentCostProfile;
            Profile profile(file, clock_value);
            profile.bind(std::vector<std::string>{"target"});
            const Profile::RequestTierLedger::Identity request{9, 7, 4, 9};
            require(profile.request_tier_ledger().register_transfer_request(request));
            require(profile.request_tier_ledger().record_database_profile(request.request,
                1, 2, 3, 4, 5, 6, 11, 12,
                vj::engine::cpp::DatabaseDrainOrigin::WakeHandler, false, 9, 2,
                false, 11, 3, 3));
            profile.request_tier_ledger().retire(request);
            profile.close();
        }
        require(std::fseek(file, 0, SEEK_SET) == 0);
        std::string output;
        char buffer[1024];
        while (auto count = std::fread(buffer, 1, sizeof(buffer), file)) output.append(buffer, count);
        require(output.find("\"schema\":\"vj-component-cost/v50\"") != std::string::npos);
        require(output.find("\"wakeHandler\":{\"calls\":1,\"latePublications\":0,\"splitSamples\":1,\"publishToBoundaryNs\":9,\"boundaryToCoordinatorNs\":2,\"wakeCallbackSamples\":1,\"lateWakePublications\":0,\"publishToWakeCallbackNs\":11,\"wakeCallbackToHandlerNs\":3,\"nativeWakeBlockerTypes\":{\"none\":0,\"socket\":0,\"shutdown\":0,\"semiSocket\":0,\"callback\":1}}") != std::string::npos);
        require(std::fclose(file) == 0);
    });
    run_test_module("deferred_request_retirement_keeps_cleanup_attribution", [] {
        using SingleRequestLedger = vj::engine::cpp::ComponentRequestTierLedger<1>;
        SingleRequestLedger ledger;
        const Ledger::Identity cancelled{1, 7, 4, 1};
        const Ledger::Identity next{2, 7, 4, 2};
        require(ledger.register_transfer_request(cancelled));
        ledger.defer_retirement(cancelled);
        require(ledger.retirement_pending(cancelled));
        {
            SingleRequestLedger::Scope cleanup(ledger, cancelled);
            require(ledger.record_opcode_event(2, 12, false));
            require(ledger.record_opcode_event(2, 12, true));
            require(ledger.record_promotion_event(
                vj::engine::cpp::ComponentTierPromotionEvent::NativePromotion));
        }
        require(!ledger.transfer_entry(0).completed);
        require(ledger.transfer_entry(0).opcode_completions[2] == 12);
        require(!ledger.tier_event_incomplete());
        ledger.retire(cancelled);
        require(!ledger.retirement_pending(cancelled));
        require(ledger.register_transfer_request(next));
        const auto& evicted = ledger.evicted_tier_events();
        require(evicted.opcode_attempts[2] == 12 && evicted.opcode_completions[2] == 12);
        require(evicted.promotion_events[0] == 1);
    });
    run_test_module("transfer_eviction_and_capacity", [] {
        const Ledger::Identity first{1, 7, 4, 1};
        const Ledger::Identity reused{2, 7, 4, 2};
        Ledger transfer_eviction;
        require(transfer_eviction.register_transfer_request(first));
        {
            Ledger::Scope scope(transfer_eviction, first);
            transfer_eviction.record_transfer(51);
            require(transfer_eviction.record_opcode_event(0, 7, false));
            require(transfer_eviction.record_opcode_event(0, 6, true));
            require(transfer_eviction.record_trace_attempt());
            require(transfer_eviction.record_trace_completion(5));
            require(transfer_eviction.record_trace_exit(2));
            require(transfer_eviction.record_native_handoff());
            require(transfer_eviction.record_promotion_event(
                vj::engine::cpp::ComponentTierPromotionEvent::NativePromotion));
        }
        transfer_eviction.retire(first);
        require(transfer_eviction.register_transfer_request(reused));
        {
            Ledger::Scope scope(transfer_eviction, reused);
            require(transfer_eviction.record_promotion_event(
                vj::engine::cpp::ComponentTierPromotionEvent::NativePromotion));
        }
        require(transfer_eviction.register_transfer_request({3, 7, 4, 3}));
        require(transfer_eviction.dropped_transfer_entries() == 1);
        require(!transfer_eviction.transfer_incomplete());
        require(!transfer_eviction.tier_event_incomplete());
        require(!transfer_eviction.evicted_tier_aggregate_incomplete());
        const auto& evicted = transfer_eviction.evicted_tier_events();
        require(evicted.opcode_attempts[0] == 7 && evicted.opcode_completions[0] == 6);
        require(evicted.trace_attempts == 1 && evicted.trace_completed_instructions == 5 &&
            evicted.trace_exits == 1 && evicted.trace_exit_reasons[2] == 1 && evicted.native_handoffs == 1);
        require(evicted.promotion_events[static_cast<std::size_t>(
            vj::engine::cpp::ComponentTierPromotionEvent::NativePromotion)] == 1);
        require(transfer_eviction.process_promotion_events()[static_cast<std::size_t>(
            vj::engine::cpp::ComponentTierPromotionEvent::NativePromotion)] == 2);

        {
            using SmallLedger = vj::engine::cpp::ComponentRequestTierLedger<1>;
            SmallLedger saturated;
            const SmallLedger::Identity one{1, 7, 4, 1}, two{2, 7, 4, 2}, three{3, 7, 4, 3};
            require(saturated.register_transfer_request(one));
            { SmallLedger::Scope scope(saturated, one);
              require(saturated.record_opcode_event(0, std::numeric_limits<std::uint64_t>::max(), false)); }
            saturated.retire(one);
            require(saturated.register_transfer_request(two));
            { SmallLedger::Scope scope(saturated, two); require(saturated.record_opcode_event(0, 1, false)); }
            saturated.retire(two);
            require(saturated.register_transfer_request(three));
            require(saturated.evicted_tier_aggregate_incomplete());
            require(saturated.evicted_tier_events().opcode_attempts[0] == std::numeric_limits<std::uint64_t>::max());
        }
    });
    run_test_module("aborted_request_retention", [] {
        const Ledger::Identity first{1, 7, 4, 1};
        Ledger preserved_abort;
        {
            Ledger::Scope scope(preserved_abort, first);
            preserved_abort.record(3, 1, 19, true);
        }
        preserved_abort.capture_abort(first);
        preserved_abort.retire(first);
        require(preserved_abort.size() == 1 && !preserved_abort.incomplete());
        require(preserved_abort.preserved_aborted_requests() == 1);
        require(preserved_abort.entry(0).abort_captured &&
                preserved_abort.entry(0).abort_borrowed_instructions[1] == 19);

        Ledger abandoned;
        {
            Ledger::Scope scope(abandoned, first);
            abandoned.record(3, 0, 1);
        }
        abandoned.abandon(first);
        require(abandoned.incomplete() && abandoned.size() == 0);
    });
    run_test_module("request_await_suspension_attribution", [] {
        auto* file = std::tmpfile();
        require(file != nullptr);
        using Profile = vj::engine::cpp::ComponentCostProfile;
        const Profile::RequestTierLedger::Identity first{41, 7, 4, 2};
        const Profile::RequestTierLedger::Identity second{42, 7, 5, 1};
        {
            Profile profile(file, clock_value);
            profile.bind(std::vector<std::string>{"target"});
            auto& ledger = profile.request_tier_ledger();
            require(ledger.register_transfer_request(first));
            require(ledger.register_transfer_request(second));
            ledger.record_scheduler_await_suspension(first, 900);
            ledger.record_scheduler_await_suspension(first, 1100);
            ledger.record_scheduler_await_suspension(second, 250);
            ledger.capture_abort(first);
            ledger.retire(first);
            ledger.retire(second);
            require(!ledger.transfer_incomplete());
            profile.close();
        }
        require(std::fseek(file, 0, SEEK_SET) == 0);
        std::string output;
        char buffer[1024];
        while (auto count = std::fread(buffer, 1, sizeof(buffer), file)) output.append(buffer, count);
        require(output.find("\"request\":41,\"owner\":7,\"slot\":4,\"generation\":2") != std::string::npos);
        require(output.find("\"schedulerAwaitSuspendedNs\":2000,\"schedulerAwaitSuspensionCount\":2,\"abortSchedulerAwaitSuspendedNs\":2000,\"abortSchedulerAwaitSuspensionCount\":2") != std::string::npos);
        require(output.find("\"request\":42,\"owner\":7,\"slot\":5,\"generation\":1") != std::string::npos);
        require(output.find("\"schedulerAwaitSuspendedNs\":250,\"schedulerAwaitSuspensionCount\":1,\"abortSchedulerAwaitSuspendedNs\":0,\"abortSchedulerAwaitSuspensionCount\":0") != std::string::npos);
        require(std::fclose(file) == 0);
    });
    run_test_module("profile_json_attribution", [] {
        auto* file = std::tmpfile();
        require(file != nullptr);
        {
            using Profile = vj::engine::cpp::ComponentCostProfile;
            Profile profile(file, clock_value);
            const std::vector<std::string> names{"target"};
            profile.bind(names);
            profile.record_checked_native_call_fallback(vj::engine::cpp::CheckedNativeCallFallbackReason::QuantumTooSmall);
            const Profile::RequestTierLedger::Identity identity{17, 7, 4, 2};
            require(profile.request_tier_ledger().register_transfer_request(identity));
            {
                Profile::RequestTierLedger::Scope scope(profile.request_tier_ledger(), identity);
                profile.record_rooted_native_entry(Profile::RootedNativeTier::Jit, 0);
                profile.record_rooted_native_instructions(Profile::RootedNativeTier::Jit, 6, 0);
                profile.record_borrowed_native_instructions(Profile::RootedNativeTier::Jit, 9, 0);
                profile.record_native_opcode_attempts(8, 0, Profile::RootedNativeTier::Jit);
                profile.record_native_opcode_completions(6, 0, Profile::RootedNativeTier::Jit, false, false);
                profile.record_native_trace_attempt(0);
                profile.record_native_trace_completion(4, 0);
                profile.record_native_trace_exit(0);
                profile.record_native_handoff();
                profile.record_deoptimization();
                profile.record_native_direct_fallback();
                profile.record_native_indirect_fallback();
                profile.record_checked_native_call_fallback(vj::engine::cpp::CheckedNativeCallFallbackReason::AdmissionResourceFailure);
                profile.record_tier_promotion_event(vj::engine::cpp::ComponentTierPromotionEvent::JitFeedbackThreshold);
                auto jit_ticket = profile.request_tier_ledger().register_async_jit_ticket(9);
                require(jit_ticket && jit_ticket->request_attributed && jit_ticket->identity == identity);
                profile.record_native_parameter_transfer_cpu(800);
                profile.request_tier_ledger().record_scheduler_advance_cpu(1200);
                profile.request_tier_ledger().record_scheduler_advance_cpu(1300);
                std::thread compiler([ticket=std::move(jit_ticket)] {
                    ticket->mark_running();
                    ticket->mark_failure(vj::engine::cpp::ComponentJitFailureCategory::Allocation, true);
                });
                compiler.join();
            require(profile.request_tier_ledger().record_database_profile(identity.request, 100, 200, 300, 350, 360, 15, 375, 400,
                vj::engine::cpp::DatabaseDrainOrigin::NonWake, false, 375, 0, false, 0, 0));
            }
            require(!profile.request_tier_ledger().tier_event_incomplete());
            require(!profile.request_tier_ledger().transfer_incomplete());
            profile.record_tier_promotion_event(vj::engine::cpp::ComponentTierPromotionEvent::TraceBackedgeThreshold);
            profile.record_candidate_event(Profile::CandidateEvent::Submitted);
            profile.record_candidate_event(Profile::CandidateEvent::Published);
            profile.request_tier_ledger().capture_abort(identity);
            profile.request_tier_ledger().retire(identity);
            profile.close();
        }
        require(std::fseek(file, 0, SEEK_SET) == 0);
        std::string output;
        char buffer[1024];
        while (auto count = std::fread(buffer, 1, sizeof(buffer), file)) output.append(buffer, count);
        require(output.find("\"schema\":\"vj-component-cost/v50\"") != std::string::npos);
        require(output.find("\"candidateGeneration\":{\"submitted\":1,\"published\":1,\"failed\":0,\"lastFailure\":\"\",\"phaseDurations\":{") != std::string::npos);
        require(output.find("\"memory\":{\"completedAttempts\":0,\"peakReservedBytes\":0,\"ownerPeakReservedBytes\":0,\"maxOwnerReservedBytesAfterAttempt\":0,\"ownerReservedAfterAttemptByDisposition\":{\"published\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"cancelled\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"failed\":{\"attempts\":0,\"maxOwnerReservedBytes\":0},\"shutdownDiscarded\":{\"attempts\":0,\"maxOwnerReservedBytes\":0}},\"quotaBytes\":0}}") != std::string::npos);
        require(output.find("\"retention\":\"active-and-aborted\",\"retiredAttributedRequests\":1,\"preservedAbortedRequests\":1") != std::string::npos);
        require(output.find("\"request\":17,\"owner\":7,\"slot\":4,\"generation\":2,\"function\":0,\"instructions\":[0,6,0],\"borrowedInstructions\":[0,9,0]") != std::string::npos);
        require(output.find("\"requestTierEventAttribution\":{\"schema\":\"vj.request-tier-events/v1\",\"incomplete\":false,\"capacity\":256,\"droppedEntries\":0,\"entries\":[{\"request\":17,\"owner\":7,\"slot\":4,\"generation\":2,\"completed\":true") != std::string::npos);
        require(output.find("\"tierEntries\":[0,1,0],\"tierInstructions\":[0,6,0]") != std::string::npos);
        require(output.find("\"opcodeAttempts\":[0,8,0,0],\"opcodeCompletions\":[0,6,0,4],\"traceAttempts\":1,\"traceCompletedInstructions\":4,\"traceExits\":1,\"traceExitReasons\":{\"5\":1},\"nativeHandoffs\":1,\"deoptimizations\":1,\"directFallbacks\":1,\"indirectFallbacks\":1,\"checkedNativeCallFallbacks\":1,\"checkedNativeCallFallbackReasons\":{\"2\":1}") != std::string::npos);
        const auto events=output.find("\"requestTierEventAttribution\":");
        require(events!=std::string::npos && output.find("\"checkedNativeCallFallbacks\":2")<events);
        const auto unattributed=output.find("\"unattributed\":",events);
        require(unattributed!=std::string::npos && output.find("\"checkedNativeCallFallbacks\":1,\"checkedNativeCallFallbackReasons\":{\"4\":1}",unattributed)!=std::string::npos);
        require(output.find("\"checkedNativeCallFallbackReasons\":{\"2\":1},\"promotionEvents\":{\"nativePromotion\":0,\"jitFeedbackThreshold\":1,\"optimizedFeedbackThreshold\":0,\"traceFeedbackThreshold\":0,\"traceBackedgeThreshold\":0,\"traceAsyncResumeThreshold\":0}}],\"unattributed\":")!=std::string::npos);
        require(output.find("\"evictedAggregateIncomplete\":false,\"processPromotionEvents\":{\"nativePromotion\":0,\"jitFeedbackThreshold\":1,\"optimizedFeedbackThreshold\":0,\"traceFeedbackThreshold\":0,\"traceBackedgeThreshold\":1,\"traceAsyncResumeThreshold\":0}},\"asyncJitCompilationAttribution\":{\"schema\":\"vj.async-jit-request-events/v2\",\"incomplete\":false,\"capacity\":256,\"droppedEntries\":0,\"pendingEntries\":0,\"entries\":[{\"request\":17,\"owner\":7,\"slot\":4,\"generation\":2,\"function\":9,\"attempts\":1,\"failures\":1,\"state\":\"retryable-failure\",\"overflow\":false,\"failureCategories\":{\"allocation\":1}}]},\"schedulerReadyQueueAttribution\":{\"schema\":\"vj.scheduler-ready-queue/v1\",\"incomplete\":false,\"capacity\":2048,\"droppedEvents\":0,\"entries\":[]},\"requestParameterTransfer\":")!=std::string::npos);
        require(output.find("\"databaseCalls\":1,\"databaseQueueNs\":100,\"databaseAcquireNs\":200,\"databaseWorkerNs\":300,\"databaseQueuePublishNs\":350,\"databasePublishToCoordinatorDrainNs\":360,\"databaseCoordinatorToOwnerDrainNs\":15,\"databasePublishToDrainNs\":375,\"databaseOwnerAcceptNs\":400,\"abortDatabaseCalls\":1,\"abortDatabaseQueueNs\":100,\"abortDatabaseAcquireNs\":200,\"abortDatabaseWorkerNs\":300,\"abortDatabaseQueuePublishNs\":350,\"abortDatabasePublishToCoordinatorDrainNs\":360,\"abortDatabaseCoordinatorToOwnerDrainNs\":15,\"abortDatabasePublishToDrainNs\":375,\"abortDatabaseOwnerAcceptNs\":400") != std::string::npos);
        require(output.find("\"databaseDrainAttribution\":{\"nonWakeDrain\":{\"calls\":1,\"latePublications\":0,\"splitSamples\":0,\"publishToBoundaryNs\":375") != std::string::npos);
        require(output.find("\"wakeCallbackSamples\":0,\"lateWakePublications\":0,\"publishToWakeCallbackNs\":0,\"wakeCallbackToHandlerNs\":0") != std::string::npos);
        require(std::fclose(file) == 0);
    });
    run_test_module("profile_json_eviction", [] {
        char buffer[1024];
        auto* eviction_file = std::tmpfile();
        require(eviction_file != nullptr);
        {
            using Profile = vj::engine::cpp::ComponentCostProfile;
            Profile profile(eviction_file, clock_value);
            profile.bind(std::vector<std::string>{"target"});
            auto& events = profile.request_tier_ledger();
            for (std::uint64_t request = 1; request <= 257; ++request) {
                const Profile::RequestTierLedger::Identity identity{request, 7, 4, request};
                require(events.register_transfer_request(identity));
                {
                    Profile::RequestTierLedger::Scope scope(events, identity);
                    require(events.record_opcode_event(0, request == 1 ? 7 : 1, false));
                    require(events.record_promotion_event(vj::engine::cpp::ComponentTierPromotionEvent::NativePromotion));
                    if (request == 1) {
                        auto ticket = events.register_async_jit_ticket(0);
                        require(bool(ticket));
                        ticket->mark_running();
                        ticket->mark_published();
                    }
                }
                events.retire(identity);
            }
            profile.close();
        }
        require(std::fseek(eviction_file, 0, SEEK_SET) == 0);
        std::string eviction_output;
        while (auto count = std::fread(buffer, 1, sizeof(buffer), eviction_file)) eviction_output.append(buffer, count);
        require(eviction_output.find("\"schema\":\"vj.request-tier-events/v1\",\"incomplete\":false,\"capacity\":256,\"droppedEntries\":1") != std::string::npos);
        const auto evicted_at = eviction_output.find("\"evicted\":{");
        require(evicted_at != std::string::npos && eviction_output.find("\"opcodeAttempts\":[7,0,0,0]", evicted_at) != std::string::npos);
        require(eviction_output.find("\"evictedAggregateIncomplete\":false") != std::string::npos);
        require(eviction_output.find("\"schema\":\"vj.async-jit-request-events/v2\",\"incomplete\":false,\"capacity\":256,\"droppedEntries\":0,\"pendingEntries\":0,\"entries\":[{\"request\":1,\"owner\":7,\"slot\":4,\"generation\":1") != std::string::npos);
        require(std::fclose(eviction_file) == 0);
    });
    run_test_module("scheduler_ready_queue_slot_attribution", [] {
        using Profile = vj::engine::cpp::ComponentCostProfile;
        auto* file = std::tmpfile();
        require(file != nullptr);
        const Profile::RequestTierLedger::Identity request{71, 9, 3, 4};
        {
            Profile profile(file, clock_value);
            profile.bind(std::vector<std::string>{"target"});
            auto& ledger = profile.request_tier_ledger();
            require(ledger.register_transfer_request(request));
            require(ledger.record_scheduler_ready_queue_interval(request, 5, 1, 100, 107, 2, 3, true));
            require(ledger.record_scheduler_ready_queue_interval(request, 5, 1, 200, 211, 4, 2, false));
            require(ledger.record_scheduler_ready_queue_interval(request, 6, 1, 300, 313, 3, 2, true));
            require(ledger.scheduler_ready_queue_size() == 3);
            const auto& first = ledger.scheduler_ready_queue_entry(0);
            require(first.request_identity == request && first.scheduler_slot == 5 &&
                    first.scheduler_generation == 1 && first.enqueued_at_ns == 100 &&
                    first.unlinked_at_ns == 107 && first.enqueue_depth == 2 &&
                    first.unlink_depth == 3 && first.dequeued);
            const auto& second = ledger.scheduler_ready_queue_entry(1);
            require(second.scheduler_slot == 5 && second.scheduler_generation == 1 &&
                    second.enqueued_at_ns == 200 && second.unlinked_at_ns == 211 &&
                    second.enqueue_depth == 4 && second.unlink_depth == 2 && !second.dequeued);
            const auto& third = ledger.scheduler_ready_queue_entry(2);
            require(third.scheduler_slot == 6 && third.scheduler_generation == 1 &&
                    third.enqueued_at_ns == 300 && third.unlinked_at_ns == 313 && third.dequeued);
            require(!ledger.scheduler_ready_queue_incomplete() &&
                    ledger.dropped_scheduler_ready_queue_events() == 0);
            ledger.retire(request);
            profile.close();
        }
        require(std::fseek(file, 0, SEEK_SET) == 0);
        std::string output;
        char buffer[1024];
        while (auto count = std::fread(buffer, 1, sizeof(buffer), file)) output.append(buffer, count);
        require(output.find("\"schema\":\"vj.scheduler-ready-queue/v1\",\"incomplete\":false,\"capacity\":2048,\"droppedEvents\":0") != std::string::npos);
        require(output.find("\"request\":71,\"requestOwner\":9,\"requestSlot\":3,\"requestGeneration\":4,\"schedulerSlot\":5,\"schedulerGeneration\":1,\"enqueuedAtNs\":100,\"unlinkedAtNs\":107,\"waitNs\":7,\"enqueueDepth\":2,\"unlinkDepth\":3,\"dequeued\":true") != std::string::npos);
        require(std::fclose(file) == 0);

        using SmallLedger = vj::engine::cpp::ComponentRequestTierLedger<1>;
        SmallLedger saturated;
        for (std::uint64_t slot = 0; slot < SmallLedger::scheduler_ready_queue_capacity(); ++slot)
            require(saturated.record_scheduler_ready_queue_interval({slot + 1, 1, 1, 1},
                    static_cast<std::size_t>(slot), 1, slot + 1, slot + 2, 1, 1, true));
        require(!saturated.record_scheduler_ready_queue_interval({99, 1, 1, 1}, 99, 1, 1, 2, 1, 1, true));
        require(saturated.scheduler_ready_queue_incomplete() &&
                saturated.dropped_scheduler_ready_queue_events() == 1 &&
                saturated.scheduler_ready_queue_size() == SmallLedger::scheduler_ready_queue_capacity());
    });
    return g_test_modules.finish();
}
