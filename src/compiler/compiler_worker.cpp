#include "vj/compiler_worker.hpp"

#include <cstddef>
#include <cstdint>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>
#ifdef __APPLE__
#include <pthread.h>
#elif defined(__unix__)
#include <pthread.h>
#endif

// This is the private storage behind an opaque public C ABI handle; its fields
// are intentionally visible to this implementation's C entry points.
// NOLINTBEGIN(misc-non-private-member-variables-in-classes)
struct VjCompiledModuleArtifact {
    uint64_t sequence = 0;
    uint64_t generation = 0;
    VjCompiledModuleStatus status = VjCompiledModuleStatus::VJ_COMPILED_MODULE_SUCCESS;
    std::string path;
    std::string error;
    void* payload = nullptr;
    VjCompilerPayloadDestroyFn* payload_destroy = nullptr;
    VjCompilerArtifactTiming timing{};

    ~VjCompiledModuleArtifact() {
        if (payload_destroy) {
            payload_destroy(payload);
        }
    }
};
// NOLINTEND(misc-non-private-member-variables-in-classes)

namespace {

constexpr uint32_t K_DEFAULT_QUEUE_CAPACITY = 1024;
constexpr size_t K_DEFAULT_WORKER_STACK_SIZE = size_t{8} * 1024 * 1024;

#if defined(__unix__) || defined(__APPLE__)
struct WorkerHandle {
    // NOLINTNEXTLINE(misc-include-cleaner) -- pthread_t is owned by the POSIX SDK header.
    pthread_t thread{};
};
#else
struct WorkerHandle {
    std::thread thread;
};
#endif

struct Job {
    uint64_t sequence = 0;
    uint64_t generation = 0;
    std::string path;
    std::function<bool(VjCompiledModuleArtifact*)> execute;
    void* input = nullptr;
    std::function<void()> input_destroy;
    std::chrono::steady_clock::time_point submitted_at;
};

} // namespace

struct VjCompilerWorkerPool {
    mutable std::mutex mutex;
    std::condition_variable work_available;
    std::condition_variable idle;
    std::deque<Job> jobs;
    std::map<uint64_t, VjCompiledModuleArtifact*> results;
    std::unordered_set<uint64_t> cancelled_generations;
    std::vector<WorkerHandle> workers;
    size_t active_jobs = 0;
    size_t queue_capacity = K_DEFAULT_QUEUE_CAPACITY;
    size_t worker_stack_size = K_DEFAULT_WORKER_STACK_SIZE;
    uint64_t next_sequence = 0;
    bool stopping = false;
};

static void destroy_input(Job& job) {
    if (job.input_destroy) {
        job.input_destroy();
    }
    job.input = nullptr;
    job.input_destroy = {};
}

static void mark_cancelled(VjCompiledModuleArtifact* artifact) {
    artifact->status = VjCompiledModuleStatus::VJ_COMPILED_MODULE_CANCELLED;
    if (artifact->payload_destroy) {
        artifact->payload_destroy(artifact->payload);
        artifact->payload = nullptr;
        artifact->payload_destroy = nullptr;
    }
}

static void worker_loop(VjCompilerWorkerPool* pool) {
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(pool->mutex);
            pool->work_available.wait(lock, [pool] {
                return pool->stopping || !pool->jobs.empty();
            });
            if (pool->stopping && pool->jobs.empty()) {
                return;
            }
            job = std::move(pool->jobs.front());
            pool->jobs.pop_front();
            pool->active_jobs++;
        }

        auto* artifact = new VjCompiledModuleArtifact();
        artifact->sequence = job.sequence;
        artifact->generation = job.generation;
        artifact->path = std::move(job.path);
        const auto execute_start = std::chrono::steady_clock::now();
        artifact->timing.queue_us = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                execute_start - job.submitted_at).count());

        bool cancelled = false;
        {
            std::lock_guard<std::mutex> const lock(pool->mutex);
            cancelled = pool->cancelled_generations.contains(job.generation);
        }
        if (!cancelled && job.execute) {
            const bool success = job.execute(artifact);
            if (!success && artifact->status == VjCompiledModuleStatus::VJ_COMPILED_MODULE_SUCCESS) {
                artifact->status = VjCompiledModuleStatus::VJ_COMPILED_MODULE_FAILED;
                if (artifact->error.empty()) {
                    artifact->error = "compiler worker callback failed";
                }
            }
        } else if (!job.execute) {
            artifact->status = VjCompiledModuleStatus::VJ_COMPILED_MODULE_FAILED;
            artifact->error = "compiler worker callback is null";
        }
        destroy_input(job);
        artifact->timing.worker_us = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - execute_start).count());

        {
            std::lock_guard<std::mutex> const lock(pool->mutex);
            if (pool->cancelled_generations.contains(artifact->generation)) {
                mark_cancelled(artifact);
            }
            pool->results.emplace(artifact->sequence, artifact);
            pool->active_jobs--;
            if (pool->jobs.empty() && pool->active_jobs == 0) {
                pool->idle.notify_all();
            }
        }
    }
}

#if defined(__unix__) || defined(__APPLE__)
static void* worker_thread_entry(void* raw_pool) {
    worker_loop(static_cast<VjCompilerWorkerPool*>(raw_pool));
    return nullptr;
}
#endif

void vj_compiler_worker_default_config(VjCompilerWorkerConfig* config) {
    if (!config) return;
    config->worker_count = 0;
    config->queue_capacity = K_DEFAULT_QUEUE_CAPACITY;
    config->worker_stack_size = K_DEFAULT_WORKER_STACK_SIZE;
}

VjCompilerWorkerPool* vj_compiler_worker_pool_create(const VjCompilerWorkerConfig* config) {
    VjCompilerWorkerConfig selected;
    vj_compiler_worker_default_config(&selected);
    if (config) selected = *config;

    auto* pool = new VjCompilerWorkerPool();
    pool->queue_capacity = selected.queue_capacity == 0
        ? K_DEFAULT_QUEUE_CAPACITY
        : selected.queue_capacity;
    pool->worker_stack_size = selected.worker_stack_size == 0
        ? K_DEFAULT_WORKER_STACK_SIZE
        : selected.worker_stack_size;
    uint32_t worker_count = selected.worker_count;
    if (worker_count == 0) {
        worker_count = std::thread::hardware_concurrency();
        if (worker_count == 0) worker_count = 1;
    }
    try {
        pool->workers.reserve(worker_count);
        for (uint32_t i = 0; i < worker_count; ++i) {
#if defined(__unix__) || defined(__APPLE__)
            // NOLINTNEXTLINE(misc-include-cleaner) -- pthread_attr_t is owned by the POSIX SDK header.
            pthread_attr_t attributes;
            if (pthread_attr_init(&attributes) != 0) {
                throw std::bad_alloc();
            }
            const int stack_result = pthread_attr_setstacksize(&attributes,
                                                                pool->worker_stack_size);
            pthread_t thread{};
            const int create_result = stack_result == 0
                ? pthread_create(&thread, &attributes, worker_thread_entry, pool)
                : stack_result;
            pthread_attr_destroy(&attributes);
            if (create_result != 0) {
                throw std::bad_alloc();
            }
            pool->workers.push_back(WorkerHandle{thread});
#else
            pool->workers.push_back(WorkerHandle{std::thread(worker_loop, pool)});
#endif
        }
    } catch (...) {
        {
            std::lock_guard<std::mutex> const lock(pool->mutex);
            pool->stopping = true;
        }
        pool->work_available.notify_all();
        for (auto& worker : pool->workers) {
#if defined(__unix__) || defined(__APPLE__)
            pthread_join(worker.thread, nullptr);
#else
            if (worker.thread.joinable()) worker.thread.join();
#endif
        }
        delete pool;
        return nullptr;
    }
    return pool;
}

void vj_compiler_worker_pool_destroy(VjCompilerWorkerPool* pool) {
    if (!pool) return;
    {
        std::lock_guard<std::mutex> const lock(pool->mutex);
        pool->stopping = true;
    }
    pool->work_available.notify_all();
    for (auto& worker : pool->workers) {
#if defined(__unix__) || defined(__APPLE__)
        pthread_join(worker.thread, nullptr);
#else
        if (worker.thread.joinable()) worker.thread.join();
#endif
    }
    for (auto& job : pool->jobs) destroy_input(job);
    for (const auto& result : pool->results) delete result.second;
    delete pool;
}

bool vj_compiler_worker_submit(VjCompilerWorkerPool* pool,
                               uint64_t generation,
                               const char* canonical_path,
                               VjCompilerWorkerExecuteFn* execute,
                               void* input,
                               VjCompilerWorkerInputDestroyFn* input_destroy) {
    if (!pool || !execute) {
        if (input_destroy) input_destroy(input);
        return false;
    }
    std::lock_guard<std::mutex> const lock(pool->mutex);
    if (pool->stopping || pool->jobs.size() >= pool->queue_capacity) {
        if (input_destroy) input_destroy(input);
        return false;
    }
    Job job;
    job.sequence = pool->next_sequence++;
    job.generation = generation;
    job.path = canonical_path ? canonical_path : "";
    job.input = input;
    job.execute = [execute, input](VjCompiledModuleArtifact* artifact) {
        return execute(artifact, input);
    };
    job.input_destroy = [input, input_destroy] {
        if (input_destroy) {
            input_destroy(input);
        }
    };
    job.submitted_at = std::chrono::steady_clock::now();
    pool->jobs.push_back(std::move(job));
    pool->work_available.notify_one();
    return true;
}

void vj_compiler_worker_cancel_generation(VjCompilerWorkerPool* pool, uint64_t generation) {
    if (!pool) return;
    std::lock_guard<std::mutex> const lock(pool->mutex);
    pool->cancelled_generations.insert(generation);
}

bool vj_compiler_worker_wait_idle(VjCompilerWorkerPool* pool, uint32_t timeout_ms) {
    if (!pool) return false;
    std::unique_lock<std::mutex> lock(pool->mutex);
    auto done = [pool] { return pool->jobs.empty() && pool->active_jobs == 0; };
    if (timeout_ms == 0) {
        pool->idle.wait(lock, done);
        return true;
    }
    return pool->idle.wait_for(lock, std::chrono::milliseconds(timeout_ms), done);
}

void vj_compiler_worker_get_stats(const VjCompilerWorkerPool* pool,
                                  VjCompilerWorkerStats* stats) {
    if (!stats) return;
    stats->queued_jobs = 0;
    stats->active_jobs = 0;
    stats->queued_results = 0;
    if (!pool) return;
    std::lock_guard<std::mutex> const lock(pool->mutex);
    stats->queued_jobs = pool->jobs.size();
    stats->active_jobs = pool->active_jobs;
    stats->queued_results = pool->results.size();
}

VjCompilerWorkerState vj_compiler_worker_state(const VjCompilerWorkerPool* pool) {
    if (!pool) return VjCompilerWorkerState::VJ_COMPILER_WORKER_INVALID;
    std::lock_guard<std::mutex> const lock(pool->mutex);
    return pool->jobs.empty() && pool->active_jobs == 0
        ? VjCompilerWorkerState::VJ_COMPILER_WORKER_IDLE
        : VjCompilerWorkerState::VJ_COMPILER_WORKER_RUNNING;
}

VjCompiledModuleArtifact* vj_compiler_worker_poll_result(VjCompilerWorkerPool* pool) {
    if (!pool) return nullptr;
    std::lock_guard<std::mutex> const lock(pool->mutex);
    if (pool->results.empty()) return nullptr;
    auto result = pool->results.begin();
    auto* artifact = result->second;
    pool->results.erase(result);
    return artifact;
}

void vj_compiled_module_artifact_destroy(VjCompiledModuleArtifact* artifact) {
    delete artifact;
}

uint64_t vj_compiled_module_artifact_generation(const VjCompiledModuleArtifact* artifact) {
    return artifact ? artifact->generation : 0;
}

VjCompiledModuleStatus vj_compiled_module_artifact_status(
    const VjCompiledModuleArtifact* artifact) {
    return artifact ? artifact->status : VjCompiledModuleStatus::VJ_COMPILED_MODULE_FAILED;
}

const char* vj_compiled_module_artifact_path(const VjCompiledModuleArtifact* artifact) {
    return artifact ? artifact->path.c_str() : "";
}

const char* vj_compiled_module_artifact_error(const VjCompiledModuleArtifact* artifact) {
    return artifact ? artifact->error.c_str() : "";
}

void* vj_compiled_module_artifact_payload(const VjCompiledModuleArtifact* artifact) {
    return artifact ? artifact->payload : nullptr;
}

void* vj_compiled_module_artifact_take_payload(VjCompiledModuleArtifact* artifact) {
    if (!artifact) {
        return nullptr;
    }
    void* payload = artifact->payload;
    artifact->payload = nullptr;
    artifact->payload_destroy = nullptr;
    return payload;
}

void vj_compiled_module_artifact_set_timing(VjCompiledModuleArtifact* artifact,
                                            const VjCompilerArtifactTiming* timing) {
    if (!artifact || !timing) {
        return;
    }
    artifact->timing = *timing;
}

bool vj_compiled_module_artifact_get_timing(const VjCompiledModuleArtifact* artifact,
                                            VjCompilerArtifactTiming* timing) {
    if (!artifact || !timing) {
        return false;
    }
    *timing = artifact->timing;
    return true;
}

void vj_compiled_module_artifact_set_error(VjCompiledModuleArtifact* artifact,
                                           const char* message) {
    if (!artifact) return;
    artifact->status = VjCompiledModuleStatus::VJ_COMPILED_MODULE_FAILED;
    artifact->error = message ? message : "compiler worker failed";
}

void vj_compiled_module_artifact_set_payload(VjCompiledModuleArtifact* artifact,
                                             void* payload,
                                             VjCompilerPayloadDestroyFn* destroy) {
    if (!artifact) {
        if (destroy) destroy(payload);
        return;
    }
    if (artifact->payload_destroy) {
        artifact->payload_destroy(artifact->payload);
    }
    artifact->payload = payload;
    artifact->payload_destroy = destroy;
}
