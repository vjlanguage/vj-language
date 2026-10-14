#include "../test.h"
#include "vj/compiler_worker.hpp"
#include "vj/compiler_worker_view.hpp"

#include <atomic>
#include <chrono>
#include <cstdlib>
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

void destroy_payload(void* raw) {
    delete static_cast<int*>(raw);
}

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

TEST(test_worker_executes_and_returns_artifact) {
    VjCompilerWorkerConfig const config = {.worker_count = 2, .queue_capacity = 8,
                                           .worker_stack_size = 0};
    VjCompilerWorkerPool* pool = vj_compiler_worker_pool_create(&config);
    ASSERT(pool != nullptr, "worker pool should be created");

    std::atomic<int> destroyed{0};
    auto* input = new TestInput{21, &destroyed};
    ASSERT(vj_compiler_worker_submit(pool, 7, "/tmp/module.vj", compile_input,
                                     input, destroy_input), "job should submit");
    ASSERT(vj_compiler_worker_wait_idle(pool, 1000), "worker should become idle");

    VjCompiledModuleArtifact* artifact = vj_compiler_worker_poll_result(pool);
    ASSERT(artifact != nullptr, "completed artifact should be available");
    ASSERT_EQ(vj_compiled_module_artifact_generation(artifact), 7,
              "generation should be preserved");
    ASSERT_STR_EQ(vj_compiled_module_artifact_path(artifact), "/tmp/module.vj",
                  "canonical path should be preserved");
    ASSERT_EQ(vj_compiled_module_artifact_status(artifact),
              VjCompiledModuleStatus::VJ_COMPILED_MODULE_SUCCESS,
              "job should succeed");
    ASSERT_EQ(*static_cast<int*>(vj_compiled_module_artifact_payload(artifact)), 42,
              "payload should be transferred to the artifact");
    vj_compiled_module_artifact_destroy(artifact);
    ASSERT_EQ(destroyed.load(), 1, "input must be destroyed exactly once");
    vj_compiler_worker_pool_destroy(pool);
}

TEST(test_worker_artifact_payload_transfer) {
    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 4,
                                           .worker_stack_size = 0};
    vj::CompilerWorkerPoolGuard pool(vj_compiler_worker_pool_create(&config));
    ASSERT(pool, "worker pool should be created");

    std::atomic<int> payload_destroyed{0};
    auto* input = new TestInput{9, nullptr, &payload_destroyed};
    ASSERT(vj_compiler_worker_submit(pool.raw(), 8, "payload.vj",
                                     compile_with_counted_payload, input,
                                     destroy_input),
           "payload job should submit");
    ASSERT(vj_compiler_worker_wait_idle(pool.raw(), 1000),
           "payload worker should become idle");

    vj::CompilerArtifactGuard artifact(vj_compiler_worker_poll_result(pool.raw()));
    ASSERT(artifact, "completed artifact should transfer to caller");
    void* const payload = vj_compiled_module_artifact_take_payload(artifact.raw());
    ASSERT(payload != nullptr, "payload should transfer out of artifact");
    ASSERT(vj_compiled_module_artifact_take_payload(artifact.raw()) == nullptr,
           "a moved payload cannot be taken twice");
    destroy_counted_payload(payload);
    ASSERT_EQ(payload_destroyed.load(), 1,
              "caller should release the transferred payload exactly once");
}

std::atomic<bool> first_job_started{false};
std::atomic<bool> release_first_job{false};

bool blocking_compile(VjCompiledModuleArtifact* /*unused*/, void* /*unused*/) {
    first_job_started.store(true);
    while (!release_first_job.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

TEST(test_worker_cancels_queued_generation) {
    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 8,
                                           .worker_stack_size = 0};
    VjCompilerWorkerPool* pool = vj_compiler_worker_pool_create(&config);
    ASSERT(pool != nullptr, "worker pool should be created");

    first_job_started.store(false);
    release_first_job.store(false);
    std::atomic<int> destroyed{0};
    auto* first = new TestInput{1, &destroyed};
    ASSERT(vj_compiler_worker_submit(pool, 11, "first.vj", blocking_compile,
                                     first, destroy_input), "first job should submit");
    while (!first_job_started.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    auto* second = new TestInput{2, &destroyed};
    ASSERT(vj_compiler_worker_submit(pool, 11, "second.vj", compile_input,
                                     second, destroy_input), "second job should submit");
    vj_compiler_worker_cancel_generation(pool, 11);
    release_first_job.store(true);
    ASSERT(vj_compiler_worker_wait_idle(pool, 1000), "cancelled generation should drain");

    int cancelled = 0;
    VjCompiledModuleArtifact* artifact = nullptr;
    while ((artifact = vj_compiler_worker_poll_result(pool)) != nullptr) {
        if (vj_compiled_module_artifact_status(artifact) ==
            VjCompiledModuleStatus::VJ_COMPILED_MODULE_CANCELLED) {
            ++cancelled;
        }
        vj_compiled_module_artifact_destroy(artifact);
    }
    ASSERT_EQ(cancelled, 2, "all results from a cancelled generation are stale");
    ASSERT_EQ(destroyed.load(), 2, "all queued inputs must be destroyed");
    vj_compiler_worker_pool_destroy(pool);
}

TEST(test_worker_state_contract) {
    ASSERT_EQ(vj_compiler_worker_state(nullptr),
              VjCompilerWorkerState::VJ_COMPILER_WORKER_INVALID,
              "null worker pool must expose invalid state");

    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 4,
                                           .worker_stack_size = 0};
    VjCompilerWorkerPool* pool = vj_compiler_worker_pool_create(&config);
    ASSERT(pool != nullptr, "worker pool should be created");
    ASSERT_EQ(vj_compiler_worker_state(pool),
              VjCompilerWorkerState::VJ_COMPILER_WORKER_IDLE,
              "new worker pool must be idle");

    first_job_started.store(false);
    release_first_job.store(false);
    std::atomic<int> destroyed{0};
    auto* input = new TestInput{3, &destroyed};
    ASSERT(vj_compiler_worker_submit(pool, 31, "state.vj", blocking_compile,
                                     input, destroy_input),
           "state test job should submit");
    while (!first_job_started.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    ASSERT_EQ(vj_compiler_worker_state(pool),
              VjCompilerWorkerState::VJ_COMPILER_WORKER_RUNNING,
              "active compiler work must expose running state");

    release_first_job.store(true);
    ASSERT(vj_compiler_worker_wait_idle(pool, 1000),
           "state test worker should become idle");
    ASSERT_EQ(vj_compiler_worker_state(pool),
              VjCompilerWorkerState::VJ_COMPILER_WORKER_IDLE,
              "settled compiler work must expose idle state");
    VjCompiledModuleArtifact* artifact = vj_compiler_worker_poll_result(pool);
    ASSERT(artifact != nullptr, "state test result should be available");
    vj_compiled_module_artifact_destroy(artifact);
    ASSERT_EQ(destroyed.load(), 1, "state test input must be destroyed once");
    vj_compiler_worker_pool_destroy(pool);
}

TEST(test_worker_pool_guard_cleans_scope_owned_results) {
    VjCompilerWorkerConfig const config = {.worker_count = 1, .queue_capacity = 8,
                                           .worker_stack_size = 0};
    std::atomic<int> input_destroyed{0};
    std::atomic<int> payload_destroyed{0};
    {
        vj::CompilerWorkerPoolGuard pool(vj_compiler_worker_pool_create(&config));
        ASSERT(pool, "worker pool guard should own the created pool");

        first_job_started.store(false);
        release_first_job.store(false);
        auto* first = new TestInput{1, &input_destroyed};
        ASSERT(vj_compiler_worker_submit(pool.raw(), 21, "guard-first.vj", blocking_compile,
                                         first, destroy_input),
               "guard test first job should submit");
        while (!first_job_started.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        auto* second = new TestInput{2, &input_destroyed, &payload_destroyed};
        ASSERT(vj_compiler_worker_submit(pool.raw(), 21, "guard-second.vj",
                                         compile_with_counted_payload, second, destroy_input),
               "guard test second job should submit");
        release_first_job.store(true);
        ASSERT(vj_compiler_worker_wait_idle(pool.raw(), 1000),
               "guard test jobs should drain before scope exit");

        vj::CompilerWorkerPoolGuard moved_pool(std::move(pool));
        ASSERT(!pool && moved_pool, "worker pool ownership should move exactly once");
    }
    ASSERT_EQ(input_destroyed.load(), 2, "scope cleanup should destroy both owned inputs");
    ASSERT_EQ(payload_destroyed.load(), 1,
              "scope cleanup should destroy an unpolled result payload");
    release_first_job.store(true);
}

} // namespace

int main() {
    TEST_SUITE_BEGIN("Compiler Worker Pool");
    RUN_TEST(test_worker_executes_and_returns_artifact);
    RUN_TEST(test_worker_artifact_payload_transfer);
    RUN_TEST(test_worker_cancels_queued_generation);
    RUN_TEST(test_worker_state_contract);
    RUN_TEST(test_worker_pool_guard_cleans_scope_owned_results);
    TEST_SUITE_END();
}
