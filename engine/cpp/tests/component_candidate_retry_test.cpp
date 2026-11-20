#ifdef NDEBUG
#undef NDEBUG
#endif
#include "vj/component_candidate_retry.hpp"
#include "support/isolated_module_runner.hpp"
#include <cassert>
#include <chrono>
#include <cstdint>

namespace {

using vj::engine::cpp::ComponentCandidateRetry;
using namespace std::chrono_literals;
using TimePoint = ComponentCandidateRetry::TimePoint;

void source_body_quiet_window_resets() {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    retry.observe_source_body_epoch(10, now);
    assert(retry.source_body_quiet(now));
    assert(!retry.source_body_retry_deadline(now));

    retry.observe_source_body_epoch(10, now + 1s);
    assert(retry.source_body_quiet(now + 1s));
    retry.observe_source_body_epoch(11, now + 2s);
    assert(!retry.source_body_quiet(now + 2s));
    assert(!retry.source_body_quiet(now + 2s + ComponentCandidateRetry::source_body_quiet_period - 1ms));
    assert(retry.source_body_retry_deadline(now + 2s) ==
        now + 2s + ComponentCandidateRetry::source_body_quiet_period);
    assert(retry.source_body_quiet(now + 2s + ComponentCandidateRetry::source_body_quiet_period));
    assert(!retry.source_body_retry_deadline(
        now + 2s + ComponentCandidateRetry::source_body_quiet_period));
}

void deterministic_failure_retries_only_new_generation() {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    assert(retry.eligible(4, now));
    retry.submitted(4);
    assert(!retry.eligible(4, now + 5s));
    assert(retry.eligible(5, now));
}

void oom_backoff_covers_generation_churn() {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    retry.submitted(5);
    retry.out_of_memory(now);
    assert(!retry.eligible(5, now + 999ms));
    assert(!retry.eligible(6, now + 999ms));
    assert(retry.eligible(5, now + 1s));
    assert(retry.eligible(6, now + 1s));
}

void retry_deadline_saturates_without_epoch_wrap() {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    retry.submitted(6);
    retry.out_of_memory(TimePoint::max());
    assert(!retry.eligible(6, now + 5s));
    assert(retry.eligible(6, TimePoint::max()));
    retry.submitted(6);
    assert(!retry.eligible(UINT64_MAX, now));
}

constexpr vj::test::IsolatedModule modules[] = {
    {"source_body_quiet_window_resets", source_body_quiet_window_resets},
    {"deterministic_failure_retries_only_new_generation",
        deterministic_failure_retries_only_new_generation},
    {"oom_backoff_covers_generation_churn", oom_backoff_covers_generation_churn},
    {"retry_deadline_saturates_without_epoch_wrap", retry_deadline_saturates_without_epoch_wrap},
};

} // namespace

int main(int argc, char** argv) {
    return vj::test::run_isolated_modules(argc, argv, modules);
}
