#pragma once

#include "vj/component_native_operations.hpp"
#include "vj/compiler_host_contract.hpp"
#include <bcrypt.h>
#include <sodium.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <cstdio>

namespace vj::engine::cpp {

class ComponentBcryptService final {
    struct Lease {};
    struct Request { std::string password; std::string hash; };
    struct Job {
        std::optional<Request> request;
        std::optional<typename ComponentNativeOperations<bool, Lease>::Ticket> ticket;
        ~Job() { request.reset(); ticket.reset(); }
    };
    struct Pool {
        std::mutex mutex;
        std::condition_variable changed;
        std::deque<std::unique_ptr<Job>> jobs;
        bool stopping = false;
    };
    using Operations = ComponentNativeOperations<bool, Lease>;
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::unique_ptr<Operations> operations_;
    std::shared_ptr<Pool> pool_ = std::make_shared<Pool>();
    std::uint32_t task_word_;
    std::vector<std::thread> workers_;
    bool stopping_ = false;
    const std::thread::id thread_ = std::this_thread::get_id();
    ComponentBcryptService() = default;

    static bool verify(const Request& request) noexcept {
        const auto& password = request.password;
        const auto& hash = request.hash;
        if (password.find('\0') != std::string_view::npos || hash.size() != 60 ||
            hash[0] != '$' || hash[1] != '2' || (hash[2] != 'a' && hash[2] != 'b' && hash[2] != 'y') ||
            hash[3] != '$' || hash[4] < '0' || hash[4] > '9' || hash[5] < '0' || hash[5] > '9' || hash[6] != '$') return false;
        const unsigned cost = unsigned(hash[4] - '0') * 10u + unsigned(hash[5] - '0');
        if (cost < 4 || cost > 16) return false;
        for (std::size_t i = 7; i < hash.size(); ++i) {
            const auto c = hash[i];
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '/')) return false;
        }
        std::array<char, BCRYPT_HASHSIZE> actual{};
        const auto status = bcrypt_hashpw(password.c_str(), hash.c_str(), actual.data());
        return status == 0 && sodium_memcmp(actual.data(), hash.data(), 60) == 0;
    }
    static void work(const std::shared_ptr<Pool>& pool) noexcept {
        for (;;) {
            std::unique_ptr<Job> job;
            { std::unique_lock lock(pool->mutex); pool->changed.wait(lock, [&] { return pool->stopping || !pool->jobs.empty(); });
              if (pool->jobs.empty()) return; job = std::move(pool->jobs.front()); pool->jobs.pop_front(); }
            auto& ticket = *job->ticket;
            if (ticket.cancellation_requested() == true) {
                job->request.reset(); (void)ticket.acknowledge_cancel(); continue;
            }
            bool value = verify(*job->request);
            // Native input borrows end before any terminal publication.
            job->request.reset();
            if (ticket.cancellation_requested() == true) (void)ticket.acknowledge_cancel();
            else (void)ticket.post(std::move(value));
        }
    }
    auto builder() { return [this](const bool& result, Lease*, ComponentOwnedValue*, std::uint32_t word, std::string& error) {
        auto value = ValueConstruction::create(shapes_, roots_, word, error); const std::uint64_t bits[]{result ? 1u : 0u};
        if (!value || !value->write({}, bits, error)) return std::unique_ptr<ValueConstruction>{}; return value;
    }; }
public:
    ComponentBcryptService(const ComponentBcryptService&) = delete;
    ComponentBcryptService& operator=(const ComponentBcryptService&) = delete;
    ~ComponentBcryptService() { std::string error; if (!close(error)) std::terminate(); }
    static std::unique_ptr<ComponentBcryptService> create(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<const ComponentReferenceOwner> references, std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentTaskStore> tasks, std::uint32_t task_word, std::string& error,
        std::size_t workers = 2, std::uint32_t capacity = 256) {
        error.clear();
        if (!shapes || !references || !roots || !tasks || !task_word || !workers || workers > 64 || !capacity ||
            shapes->graph().nodes()[task_word - 1].kind != IR_TYPE_TASK ||
            shapes->graph().nodes()[shapes->graph().nodes()[task_word - 1].children[0]].kind != IR_TYPE_I1) {
            error = "bcrypt service requires canonical Task<bool> and positive native limits"; return {};
        }
        auto operations = Operations::create(shapes, references, roots, tasks, capacity, error); if (!operations) return {};
        auto service = std::unique_ptr<ComponentBcryptService>(new ComponentBcryptService);
        service->shapes_ = std::move(shapes); service->roots_ = std::move(roots); service->operations_ = std::move(operations); service->task_word_ = task_word;
        try { for (std::size_t i = 0; i < workers; ++i) service->workers_.emplace_back([pool = service->pool_]() { ComponentBcryptService::work(pool); }); }
        catch (...) { std::string ignored; (void)service->close(ignored); throw; }
        return service;
    }
    std::optional<VjValue> submit(std::string_view password, std::string_view hash, std::string& error) {
        error.clear();
        if (thread_ != std::this_thread::get_id() || stopping_ || password.size() > 72 ||
            password.find('\0') != std::string_view::npos) {
            error = "bcrypt submission requires valid native inputs"; return {};
        }
        std::unique_ptr<Job> job;
        if (hash.size() == 60) {
            job = std::make_unique<Job>();
            job->request.emplace(Request{std::string(password), std::string(hash)});
        }
        auto publication = operations_->issue(task_word_, {}, 0, std::make_shared<Lease>(), error); if (!publication) return {};
        if (!job) {
            if (!publication->ticket.post(false)) {
                error = "bcrypt verification could not publish its result"; return {};
            }
            return publication->task;
        }
        job->ticket.emplace(std::move(publication->ticket));
        { std::lock_guard lock(pool_->mutex); pool_->jobs.push_back(std::move(job)); } pool_->changed.notify_one(); return publication->task;
    }
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake, std::string& error) { return operations_->set_wakeup(std::move(wake), error); }
    std::optional<bool> admission_available(std::string& error) const {
        return operations_->admission_available(error);
    }
    bool drain(std::string& error) { return operations_->drain(builder(), error).has_value(); }
    std::optional<bool> pending(std::string& error) const { const auto quiet = operations_->quiescent(error); if (!quiet) return {}; return !*quiet; }
    bool close(std::string& error) {
        if (thread_ != std::this_thread::get_id()) { error = "bcrypt service requires its execution owner"; return false; }
        if (stopping_) return true; if (!operations_->request_close(error)) return false; stopping_ = true;
        { std::lock_guard lock(pool_->mutex); pool_->stopping = true; } pool_->changed.notify_all();
        for (auto& worker : workers_) if (worker.joinable()) worker.join(); workers_.clear();
        return operations_->drain(builder(), error).has_value() && operations_->quiescent(error) == std::optional(true);
    }
};
}
