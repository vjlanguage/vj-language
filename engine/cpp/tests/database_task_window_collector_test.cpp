#include "vj/database_task_timeline.hpp"
#include "vj/database_task_window_collector.hpp"
#include <cassert>
#include <cstdint>

using namespace vj::engine::cpp;
using Collector = DatabaseTaskWindowCollector<DatabaseTaskTimeline::Row>;
using Error = Collector::Error;
static_assert(!std::is_move_constructible_v<Collector>);
static_assert(!std::is_move_assignable_v<Collector>);
static_assert(!std::is_copy_constructible_v<Collector>);

static DatabaseTaskTimeline::Row job(std::uint64_t id, std::uint64_t start = 100,
                                    std::uint64_t duration = 10) {
    DatabaseTaskTimeline::Row row;
    row.id = id;
    row.operation = 42;
    row.admitted = start;
    row.submit_attempt = start + duration;
    row.worker = {start + 2 * duration, start + 3 * duration, duration};
    row.taken = start + 4 * duration;
    row.settlement_end = start + 5 * duration;
    row.queue_accepted = true;
    row.published = true;
    row.pool = {7, 3};
    row.transaction = {7, 9};
    row.lease_slot = 0;
    row.lease_generation = id;
    return row;
}

int main() {
    {
        Collector collector(1, 1'000, 4);
        const auto bytes = collector.payload_bytes();
        // Four synthetic jobs per request exceed the old full-ledger capacity.
        for (std::uint64_t id = 1; id <= 300'000; ++id)
            assert(collector.observe(job(id)) == Error::None);
        assert(collector.payload_bytes() == bytes);
        assert(collector.global_counts().jobs == 300'000);
        assert(collector.global_counts().outcomes[0] == 300'000);
        const auto& window = collector.windows()[0];
        assert(window.counts.worker_jobs == 300'000);
        assert(window.statistics[0].sum_ns == 15'000'000);
        for (std::size_t i = 1; i < 7; ++i) {
            assert(window.statistics[i].samples == 300'000);
            assert(window.statistics[i].sum_ns == 3'000'000);
            assert(window.statistics[i].maximum_job.id == 1);
            assert(window.statistics[i].maximum_job.pool == (DatabaseObservationKey{7, 3}));
            assert(window.statistics[i].maximum_job.transaction == (DatabaseObservationKey{7, 9}));
            assert(window.statistics[i].maximum_job.lease_generation == 1);
        }
    }
    {
        Collector collector(100, 100, 4);
        auto late = job(2, 100, 40); // Retires at 300: bucket 2, not admission bucket 0.
        assert(collector.observe(late) == Error::None);
        assert(collector.observe(job(1, 100, 10)) == Error::None); // Out-of-order retirement.
        auto boundary = job(3, 100, 20);
        assert(collector.observe(boundary) == Error::None); // Retires at exact bucket-1 edge.
        assert(collector.windows()[0].counts.jobs == 1);
        assert(collector.windows()[1].counts.jobs == 1);
        assert(collector.windows()[2].counts.jobs == 1);
        assert(collector.windows()[3].counts.jobs == 0);
    }
    {
        Collector collector(1, 1'000'000'000, 1);
        for (std::size_t phase = 0; phase < 5; ++phase) {
            auto row = job(phase + 1);
            std::array<std::uint64_t*, 5> endpoints{
                &row.submit_attempt, &row.worker.start, &row.worker.end,
                &row.taken, &row.settlement_end};
            for (std::size_t i = phase; i < endpoints.size(); ++i) *endpoints[i] += 30'000'000;
            assert(collector.observe(row) == Error::None);
        }
        for (std::size_t phase = 0; phase < 5; ++phase) {
            const auto& stats = collector.windows()[0].statistics[phase + 1];
            assert(stats.maximum_ns == 30'000'010);
            assert(stats.maximum_job.id == phase + 1);
            assert(stats.slow_samples == 1);
        }
        auto cpu = job(6);
        cpu.worker.cpu = 0;
        assert(collector.observe(cpu) == Error::None);
        assert(collector.windows()[0].statistics[6].minimum_ns == 0);
        assert(collector.windows()[0].statistics[6].samples == 6);
    }
    {
        Collector collector(1, 1'000, 1);
        for (unsigned outcome = 2; outcome <= 10; ++outcome) {
            auto row = job(outcome);
            row.worker = {};
            row.submit_attempt = row.taken = 0;
            row.queue_accepted = row.published = false;
            row.outcome = static_cast<DatabaseTaskTimeline::Outcome>(outcome);
            row.settlement_ok = outcome != 5;
            assert(collector.observe(row) == Error::None);
        }
        assert(collector.global_counts().jobs == 9);
        assert(collector.global_counts().settlement_failures == 1);
        assert(collector.windows()[0].statistics[0].samples == 9);
        for (std::size_t i = 1; i < 7; ++i) assert(!collector.windows()[0].statistics[i].samples);
    }
    {
        Collector collector(100, 100, 1);
        assert(collector.observe(job(1, 100, 20)) == Error::HorizonExhausted);
        assert(collector.observe(job(2, 100, 10)) == Error::None);
        assert(collector.error() == Error::HorizonExhausted);
        assert(collector.overflow_jobs() == 1);
        assert(collector.global_counts().jobs == 2);
        assert(collector.windows()[0].counts.jobs == 1);
    }
    for (auto bad : {0u, 4097u}) {
        Collector collector(1, 100, bad);
        assert(collector.error() == Error::InvalidConfiguration);
        assert(collector.windows().empty() && collector.payload_bytes() == 0);
    }
    {
        Collector origin(0, 100, 1), width(1, 0, 1), overflow(UINT64_MAX - 5, 10, 1);
        assert(origin.error() == Error::InvalidConfiguration);
        assert(width.error() == Error::InvalidConfiguration);
        assert(overflow.error() == Error::InvalidConfiguration);
    }
    {
        Collector collector(1, 1'000, 1);
        assert(collector.observe(job(8)) == Error::None);
        assert(collector.observe(job(3)) == Error::None);
        assert(collector.windows()[0].statistics[0].maximum_job.id == 3);
    }
    {
        Collector collector(1, 100, 1);
        auto row = job(1);
        row.worker.end = row.worker.start - 1;
        assert(collector.observe(row) == Error::InvalidRow);
        assert(!collector.global_counts().jobs);
        assert(collector.observe(job(2)) == Error::InvalidRow);
    }
    {
        Collector collector(1, UINT64_MAX - 1, 1);
        auto row = job(1);
        row.settlement_end = UINT64_MAX - 2;
        assert(collector.observe(row) == Error::None);
        row.id = 2;
        assert(collector.observe(row) == Error::CounterOverflow);
        // A failed addition cannot partially mutate the accepted summary.
        assert(collector.global_counts().jobs == 1);
        assert(collector.windows()[0].counts.jobs == 1);
    }
}
