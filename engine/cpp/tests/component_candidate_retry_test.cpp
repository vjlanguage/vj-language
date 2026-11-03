#include "vj/component_candidate_retry.hpp"
#include <cassert>
#include <chrono>
#include <cstdint>

int main() {
    using vj::engine::cpp::ComponentCandidateRetry;
    using namespace std::chrono_literals;
    const ComponentCandidateRetry::TimePoint now{};
    ComponentCandidateRetry retry;
    assert(retry.eligible(4, now));
    retry.submitted(4);
    assert(!retry.eligible(4, now + 5s)); // deterministic failure
    assert(retry.eligible(5, now));       // changed checked generation
    retry.submitted(5);
    retry.out_of_memory(now);
    assert(!retry.eligible(5, now + 999ms));
    assert(!retry.eligible(6, now + 999ms)); // churn must not bypass backoff
    assert(retry.eligible(5, now + 1s));
    assert(retry.eligible(6, now + 1s));
    retry.submitted(5);
    retry.out_of_memory(now + 1s);
    assert(!retry.eligible(5, now + 5s)); // bounded even if pressure persists
    assert(retry.eligible(6, now + 2s));
    retry.submitted(6);
    retry.out_of_memory(ComponentCandidateRetry::TimePoint::max());
    assert(!retry.eligible(6, now + 5s));
    assert(retry.eligible(6, ComponentCandidateRetry::TimePoint::max()));
    retry.submitted(6);
    assert(!retry.eligible(UINT64_MAX, now)); // do not wrap saturated epochs
}
