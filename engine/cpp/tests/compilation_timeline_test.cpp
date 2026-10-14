#include "vj/compilation_timeline.hpp"

#include <cassert>
#include <cstdlib>
#include <string>
#include <thread>

using vj::engine::cpp::CompilationTimeline;

int main(int argc, char** argv) {
    assert(argc == 3);
    const std::string mode = argv[1];
    assert(mode == "enabled" || mode == "disabled");
    if (mode == "enabled") {
        ::unlink(argv[2]);
        assert(::setenv("VJ_CPP_COMPILATION_TIMELINE_FILE", argv[2], 1) == 0);
    }
    else assert(::unsetenv("VJ_CPP_COMPILATION_TIMELINE_FILE") == 0);
    CompilationTimeline timeline;
    assert(timeline.enabled() == (mode == "enabled"));
    auto row = timeline.admit(42);
    assert((row.id != 0) == timeline.enabled());
    timeline.prepared(row, 3);
    if (row.id) {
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
    }
    timeline.retire(row, CompilationTimeline::Outcome::Published);
    auto rejected = timeline.admit(43, true);
    timeline.prepared(rejected, 0);
    timeline.retire(rejected, CompilationTimeline::Outcome::SubsetFailed);
    auto canceled = timeline.admit(44);
    timeline.prepared(canceled, 2);
    if (canceled.id) canceled.queued = CompilationTimeline::monotonic();
    timeline.retire(canceled, CompilationTimeline::Outcome::Shutdown);
}
