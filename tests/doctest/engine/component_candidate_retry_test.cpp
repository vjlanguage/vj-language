#include "vj/component_candidate_retry.hpp"
#include "isolated_doctest.hpp"
#include "doctest/doctest.h"
#include <chrono>
#include <cstdint>

namespace {

using vj::engine::cpp::ComponentCandidateRetry;
using namespace std::chrono_literals;
using TimePoint = ComponentCandidateRetry::TimePoint;

TEST_CASE("source_body_quiet_window_resets") {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    retry.observe_source_body_epoch(10, now);
    REQUIRE_UNARY(retry.source_body_quiet(now));
    REQUIRE_UNARY(!retry.source_body_retry_deadline(now));

    retry.observe_source_body_epoch(10, now + 1s);
    REQUIRE_UNARY(retry.source_body_quiet(now + 1s));
    retry.observe_source_body_epoch(11, now + 2s);
    REQUIRE_UNARY(!retry.source_body_quiet(now + 2s));
    REQUIRE_UNARY(!retry.source_body_quiet(now + 2s + ComponentCandidateRetry::source_body_quiet_period - 1ms));
    REQUIRE_UNARY(retry.source_body_retry_deadline(now + 2s) ==
        now + 2s + ComponentCandidateRetry::source_body_quiet_period);
    REQUIRE_UNARY(retry.source_body_quiet(now + 2s + ComponentCandidateRetry::source_body_quiet_period));
    REQUIRE_UNARY(!retry.source_body_retry_deadline(
        now + 2s + ComponentCandidateRetry::source_body_quiet_period));
}

TEST_CASE("deterministic_failure_retries_only_new_generation") {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    REQUIRE_UNARY(retry.eligible(4, now));
    retry.submitted(4);
    REQUIRE_UNARY(!retry.eligible(4, now + 5s));
    REQUIRE_UNARY(retry.eligible(5, now));
}

TEST_CASE("oom_backoff_covers_generation_churn") {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    retry.submitted(5);
    retry.out_of_memory(now);
    REQUIRE_UNARY(!retry.eligible(5, now + 999ms));
    REQUIRE_UNARY(!retry.eligible(6, now + 999ms));
    REQUIRE_UNARY(retry.eligible(5, now + 1s));
    REQUIRE_UNARY(retry.eligible(6, now + 1s));
}

TEST_CASE("retry_deadline_saturates_without_epoch_wrap") {
    const TimePoint now{};
    ComponentCandidateRetry retry;
    retry.submitted(6);
    retry.out_of_memory(TimePoint::max());
    REQUIRE_UNARY(!retry.eligible(6, now + 5s));
    REQUIRE_UNARY(retry.eligible(6, TimePoint::max()));
    retry.submitted(6);
    REQUIRE_UNARY(!retry.eligible(UINT64_MAX, now));
}


} // namespace

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "GA");
}
