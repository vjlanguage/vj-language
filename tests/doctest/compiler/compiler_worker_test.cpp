#include <doctest/doctest.h>

#include "vj/compiler_worker.hpp"
#include "vj/compiler_worker_view.hpp"

#include <atomic>
#include <chrono>
#include <string_view>
#include <thread>
#include <utility>

namespace {

struct TestInput {
    int value;
    std::atomic<int>* destroyed;
    std::atomic<int>* payload_destroyed = nullptr;
};

void destroy_input(void* raw) {
    auto* input = static_cast<TestInput*>(raw);
    if (input && input->destroyed) ++(*input->destroyed);
    delete input;
}

void destroy_payload(void* raw) { delete static_cast<int*>(raw); }

void destroy_counted_payload(void* raw) {
    auto* payload = static_cast<std::atomic<int>*>(raw);
    ++(*payload);
}

bool compile_input(VjCompiledModuleArtifact* artifact, void* raw) {
    auto* input = static_cast<TestInput*>(raw);
    vj_compiled_module_artifact_set_payload(
        artifact, new int(input->value * 2), destroy_payload);
    return true;
}

bool compile_with_counted_payload(VjCompiledModuleArtifact* artifact, void* raw) {
    auto* input = static_cast<TestInput*>(raw);
    vj_compiled_module_artifact_set_payload(artifact, input->payload_destroyed,
                                             destroy_counted_payload);
    input->payload_destroyed = nullptr;
    return true;
}

std::atomic<bool> first_job_started{false};
std::atomic<bool> release_first_job{false};

struct ReleaseBlockingWorker {
    ~ReleaseBlockingWorker() { release_first_job.store(true); }
};

bool blocking_compile(VjCompiledModuleArtifact* /*unused*/, void* /*unused*/) {
    first_job_started.store(true);
    while (!release_first_job.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

}  // namespace

TEST_CASE("worker executes and returns an artifact") {
    std::atomic<int> destroyed{0};
    VjCompilerWorkerConfig const config = {.worker_count = 2, .queue_capacity = 8,
                                           .worker_stack_size = 0};
    vj::CompilerWorkerPoolGuard pool(vj_compiler_worker_pool_create(&config));
    REQUIRE(pool);

    auto* input = new TestInput{21, &destroyed};
    REQUIRE(vj_compiler_worker_submit(pool.raw(), 7, "/tmp/module.vj", compile_input,
                                      input, destroy_input));
    REQUIRE(vj_compiler_worker_wait_idle(pool.raw(), 1000));

    vj::CompilerArtifactGuard artifact(vj_compiler_worker_poll_result(pool.raw()));
    REQUIRE(artifact);
    CHECK(vj_compiled_module_artifact_generation(artifact.raw()) == 7);
    CHECK(std::string_view(vj_compiled_module_artifact_path(artifact.raw())) == "/tmp/module.vj");
    CHECK(vj_compiled_module_artifact_status(artifact.raw()) ==
          VjCompiledModuleStatus::VJ_COMPILED_MODULE_SUCCESS);
    CHECK(*static_cast<int*>(vj_compiled_module_artifact_payload(artifact.raw())) == 42);
    CHECK(destroyed.load() == 1);
}

TEST_CASE("worker artifact payload transfer") {
    std::atomic<int> payload_destroyed{0};
    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 4,
                                           .worker_stack_size = 0};
    vj::CompilerWorkerPoolGuard pool(vj_compiler_worker_pool_create(&config));
    REQUIRE(pool);

    auto* input = new TestInput{9, nullptr, &payload_destroyed};
    REQUIRE(vj_compiler_worker_submit(pool.raw(), 8, "payload.vj",
                                      compile_with_counted_payload, input, destroy_input));
    REQUIRE(vj_compiler_worker_wait_idle(pool.raw(), 1000));

    vj::CompilerArtifactGuard artifact(vj_compiler_worker_poll_result(pool.raw()));
    REQUIRE(artifact);
    void* const payload = vj_compiled_module_artifact_take_payload(artifact.raw());
    REQUIRE(payload != nullptr);
    CHECK(vj_compiled_module_artifact_take_payload(artifact.raw()) == nullptr);
    destroy_counted_payload(payload);
    CHECK(payload_destroyed.load() == 1);
}

TEST_CASE("worker cancels queued generation") {
    std::atomic<int> destroyed{0};
    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 8,
                                           .worker_stack_size = 0};
    vj::CompilerWorkerPoolGuard pool(vj_compiler_worker_pool_create(&config));
    REQUIRE(pool);

    first_job_started.store(false);
    release_first_job.store(false);
    ReleaseBlockingWorker release_on_exit;
    auto* first = new TestInput{1, &destroyed};
    REQUIRE(vj_compiler_worker_submit(pool.raw(), 11, "first.vj", blocking_compile,
                                      first, destroy_input));
    while (!first_job_started.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    auto* second = new TestInput{2, &destroyed};
    REQUIRE(vj_compiler_worker_submit(pool.raw(), 11, "second.vj", compile_input,
                                      second, destroy_input));
    vj_compiler_worker_cancel_generation(pool.raw(), 11);
    release_first_job.store(true);
    REQUIRE(vj_compiler_worker_wait_idle(pool.raw(), 1000));

    int cancelled = 0;
    VjCompiledModuleArtifact* artifact = nullptr;
    while ((artifact = vj_compiler_worker_poll_result(pool.raw())) != nullptr) {
        if (vj_compiled_module_artifact_status(artifact) ==
            VjCompiledModuleStatus::VJ_COMPILED_MODULE_CANCELLED) {
            ++cancelled;
        }
        vj_compiled_module_artifact_destroy(artifact);
    }
    CHECK(cancelled == 2);
    CHECK(destroyed.load() == 2);
}

TEST_CASE("worker state contract") {
    CHECK(vj_compiler_worker_state(nullptr) ==
          VjCompilerWorkerState::VJ_COMPILER_WORKER_INVALID);

    std::atomic<int> destroyed{0};
    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 4,
                                           .worker_stack_size = 0};
    vj::CompilerWorkerPoolGuard pool(vj_compiler_worker_pool_create(&config));
    REQUIRE(pool);
    CHECK(vj_compiler_worker_state(pool.raw()) ==
          VjCompilerWorkerState::VJ_COMPILER_WORKER_IDLE);

    first_job_started.store(false);
    release_first_job.store(false);
    ReleaseBlockingWorker release_on_exit;
    auto* input = new TestInput{3, &destroyed};
    REQUIRE(vj_compiler_worker_submit(pool.raw(), 31, "state.vj", blocking_compile,
                                      input, destroy_input));
    while (!first_job_started.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(vj_compiler_worker_state(pool.raw()) ==
          VjCompilerWorkerState::VJ_COMPILER_WORKER_RUNNING);

    release_first_job.store(true);
    REQUIRE(vj_compiler_worker_wait_idle(pool.raw(), 1000));
    CHECK(vj_compiler_worker_state(pool.raw()) ==
          VjCompilerWorkerState::VJ_COMPILER_WORKER_IDLE);
    vj::CompilerArtifactGuard artifact(vj_compiler_worker_poll_result(pool.raw()));
    REQUIRE(artifact);
    CHECK(destroyed.load() == 1);
}

TEST_CASE("worker pool guard cleans scope-owned results") {
    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 8,
                                           .worker_stack_size = 0};
    std::atomic<int> input_destroyed{0};
    std::atomic<int> payload_destroyed{0};
    {
        vj::CompilerWorkerPoolGuard pool(vj_compiler_worker_pool_create(&config));
        REQUIRE(pool);

        first_job_started.store(false);
        release_first_job.store(false);
        ReleaseBlockingWorker release_on_exit;
        auto* first = new TestInput{1, &input_destroyed};
        REQUIRE(vj_compiler_worker_submit(pool.raw(), 21, "guard-first.vj", blocking_compile,
                                          first, destroy_input));
        while (!first_job_started.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        auto* second = new TestInput{2, &input_destroyed, &payload_destroyed};
        REQUIRE(vj_compiler_worker_submit(pool.raw(), 21, "guard-second.vj",
                                          compile_with_counted_payload, second, destroy_input));
        release_first_job.store(true);
        REQUIRE(vj_compiler_worker_wait_idle(pool.raw(), 1000));

        vj::CompilerWorkerPoolGuard moved_pool(std::move(pool));
        CHECK_FALSE(pool);
        CHECK(moved_pool);
    }
    CHECK(input_destroyed.load() == 2);
    CHECK(payload_destroyed.load() == 1);
    release_first_job.store(true);
}
