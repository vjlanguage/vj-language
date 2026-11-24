#include "doctest/doctest.h"

#include "vj/compilation_timeline.hpp"

#include <cstdlib>
#include <filesystem>
#include <thread>
#include <unistd.h>

using vj::engine::cpp::CompilationTimeline;

namespace {

struct TemporaryPath final {
    char value[sizeof("/tmp/vj-compilation-timeline-XXXXXX")] = "/tmp/vj-compilation-timeline-XXXXXX";
    int descriptor = ::mkstemp(value);
    ~TemporaryPath() {
        if (descriptor >= 0) ::close(descriptor);
        ::unlink(value);
    }
};

} // namespace

TEST_CASE("compilation timeline records enabled and disabled lifecycles") {
    CHECK(::unsetenv("VJ_CPP_COMPILATION_TIMELINE_FILE") == 0);
    {
        CompilationTimeline timeline;
        CHECK_FALSE(timeline.enabled());
        auto row = timeline.admit(42);
        CHECK(row.id == 0);
        timeline.prepared(row, 3);
        timeline.retire(row, CompilationTimeline::Outcome::Published);
        auto rejected = timeline.admit(43, true);
        timeline.prepared(rejected, 0);
        timeline.retire(rejected, CompilationTimeline::Outcome::SubsetFailed);
        auto canceled = timeline.admit(44);
        timeline.prepared(canceled, 2);
        timeline.retire(canceled, CompilationTimeline::Outcome::Shutdown);
    }

    TemporaryPath output;
    REQUIRE(output.descriptor >= 0);
    REQUIRE(::close(output.descriptor) == 0);
    output.descriptor = -1;
    REQUIRE(::unlink(output.value) == 0);
    REQUIRE(::setenv("VJ_CPP_COMPILATION_TIMELINE_FILE", output.value, 1) == 0);
    {
        CompilationTimeline timeline;
        REQUIRE(timeline.enabled());
        auto row = timeline.admit(42);
        REQUIRE(row.id != 0);
        timeline.prepared(row, 3);
        row.queued = CompilationTimeline::monotonic();
        std::thread worker([&] {
            const auto cpu = CompilationTimeline::thread_cpu();
            row.worker_start = CompilationTimeline::monotonic();
            row.worker_end = CompilationTimeline::monotonic();
            row.worker_cpu = CompilationTimeline::thread_cpu() - cpu;
        });
        worker.join();
        row.publication_start = CompilationTimeline::monotonic();
        row.publication_end = CompilationTimeline::monotonic();
        row.publication_attempts = 1;
        timeline.retire(row, CompilationTimeline::Outcome::Published);

        auto rejected = timeline.admit(43, true);
        timeline.prepared(rejected, 0);
        timeline.retire(rejected, CompilationTimeline::Outcome::SubsetFailed);
        auto canceled = timeline.admit(44);
        timeline.prepared(canceled, 2);
        canceled.queued = CompilationTimeline::monotonic();
        timeline.retire(canceled, CompilationTimeline::Outcome::Shutdown);
    }
    CHECK(::unsetenv("VJ_CPP_COMPILATION_TIMELINE_FILE") == 0);
    CHECK(std::filesystem::file_size(output.value) > 0);
}
