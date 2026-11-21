#pragma once

#include "vj/component_native_operations.hpp"
#include "vj/native_filesystem.hpp"
#include "vj/native_https.hpp"
#include "vj/compiler_host_contract.hpp"
#include <atomic>
#include <deque>
#include <map>
#include <algorithm>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/file.h>
#endif

namespace vj::engine::cpp {

class ComponentFilesystemService final {
    struct Budget {
        std::size_t held = 0;
        const std::thread::id thread = std::this_thread::get_id();
    };
    struct Lease {
        std::shared_ptr<Budget> budget;
        std::size_t weight;
        Lease(std::shared_ptr<Budget> value, std::size_t bytes) : budget(std::move(value)), weight(bytes) { budget->held += weight; }
        ~Lease() { if (budget->thread != std::this_thread::get_id()) std::terminate(); budget->held -= weight; }
    };
    using Operations = ComponentNativeOperations<bool, Lease>;
    struct Request { NativeFilesystemOperation operation; std::string path; std::vector<std::uint8_t> bytes; };
    struct FileLock {
        int descriptor = -1;
        FileLock() = default;
        FileLock(const FileLock&) = delete;
        ~FileLock() {
#if defined(__unix__) || defined(__APPLE__)
            if (descriptor >= 0) ::close(descriptor);
#endif
        }
    };
    struct Job {
        std::unique_ptr<Request> request;
        std::optional<Operations::Ticket> ticket;
        ComponentTaskStore::Scope scope;
        std::vector<std::weak_ptr<FileLock>> required_locks;
        ~Job() { request.reset(); ticket.reset(); }
    };
    struct NativePool {
        std::filesystem::path cwd;
        std::mutex mutex;
        std::condition_variable changed;
        std::deque<std::unique_ptr<Job>> jobs;
        std::map<ComponentTaskStore::Scope, std::vector<std::string>,
            std::owner_less<ComponentTaskStore::Scope>> owned_files;
        std::map<ComponentTaskStore::Scope, std::map<std::string, std::shared_ptr<FileLock>>,
            std::owner_less<ComponentTaskStore::Scope>> owned_locks;
        std::vector<std::weak_ptr<ComponentTaskStore::CancellationScope>> cancelled_scopes;
        bool stopping = false;
        std::atomic<std::int32_t> failure{0};
        explicit NativePool(std::filesystem::path value) : cwd(std::move(value)) {}
    };
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::unique_ptr<Operations> operations_;
    std::shared_ptr<Budget> budget_ = std::make_shared<Budget>();
    std::shared_ptr<NativePool> pool_;
    std::uint32_t task_word_;
    std::size_t byte_limit_;
    std::vector<std::thread> workers_;
    bool stopping_ = false;
    const std::thread::id thread_ = std::this_thread::get_id();
    ComponentFilesystemService(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<ConstructionRoots> roots, std::unique_ptr<Operations> operations,
        std::filesystem::path cwd, std::uint32_t task_word, std::size_t byte_limit)
        : shapes_(std::move(shapes)), roots_(std::move(roots)), operations_(std::move(operations)),
          pool_(std::make_shared<NativePool>(std::move(cwd))), task_word_(task_word), byte_limit_(byte_limit) {}
    bool enter(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id()) { error = "filesystem service requires its execution owner"; return false; }
        return true;
    }
    static bool update_lock(NativePool& pool, const Job& job) {
        const auto& request = *job.request;
        const auto path = (pool.cwd / request.path).lexically_normal().string();
        if (request.operation == NativeFilesystemOperation::Unlock) {
            std::lock_guard guard(pool.mutex);
            const auto owner = pool.owned_locks.find(job.scope);
            if (owner == pool.owned_locks.end()) return false;
            const bool erased = owner->second.erase(path) != 0;
            if (owner->second.empty()) pool.owned_locks.erase(owner);
            return erased;
        }
#if defined(__unix__) || defined(__APPLE__)
        auto lock = std::make_shared<FileLock>();
        lock->descriptor = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
        if (lock->descriptor < 0) return false;
        struct stat attributes{};
        if (::fstat(lock->descriptor, &attributes) != 0 || !S_ISREG(attributes.st_mode) ||
            ::flock(lock->descriptor, LOCK_EX | LOCK_NB) != 0) return false;
        std::lock_guard guard(pool.mutex);
        const auto cancelled = std::any_of(pool.cancelled_scopes.begin(), pool.cancelled_scopes.end(),
            [&](const auto& candidate) { return job.scope && candidate.lock() == job.scope; });
        if (cancelled || job.ticket->cancellation_requested() == true) return false;
        return pool.owned_locks[job.scope].emplace(path, std::move(lock)).second;
#else
        return false;
#endif
    }
    static void work(const std::shared_ptr<NativePool>& pool) noexcept {
        for (;;) {
            std::unique_ptr<Job> job;
            {
                std::unique_lock lock(pool->mutex);
                pool->changed.wait(lock, [&] { return pool->stopping || !pool->jobs.empty(); });
                if (pool->jobs.empty()) return;
                job = std::move(pool->jobs.front()); pool->jobs.pop_front();
            }
            auto& ticket = *job->ticket;
            if (ticket.cancellation_requested() == true) {
                job->request.reset(); (void)ticket.acknowledge_cancel(); continue;
            }
            bool value = false; std::int32_t failure = 0;
            try {
                const auto& request = *job->request;
                if (request.operation == NativeFilesystemOperation::HttpsTransfer) {
                    std::vector<std::shared_ptr<FileLock>> active_locks;
                    active_locks.reserve(job->required_locks.size());
                    for (const auto& required : job->required_locks) {
                        auto lock = required.lock();
                        if (!lock) break;
                        active_locks.push_back(std::move(lock));
                    }
                    if (active_locks.size() == job->required_locks.size())
                        value = native_https_transfer(request.path, request.bytes,
                            [&] { return ticket.cancellation_requested() == true; });
                } else if (request.operation == NativeFilesystemOperation::TryLock ||
                           request.operation == NativeFilesystemOperation::Unlock) {
                    value = update_lock(*pool, *job);
                } else if (request.operation == NativeFilesystemOperation::CommitFile) {
                    std::lock_guard lock(pool->mutex);
                    const auto found = pool->owned_files.find(job->scope);
                    if (found != pool->owned_files.end()) {
                        auto& paths = found->second;
                        const auto path = std::find(paths.begin(), paths.end(), request.path);
                        if (path != paths.end()) { paths.erase(path); value = true; }
                        if (paths.empty()) pool->owned_files.erase(found);
                    }
                } else {
                    auto result = native_filesystem_call(request.operation, pool->cwd, request.path, request.bytes);
                    if (const auto* boolean = std::get_if<bool>(&result)) value = *boolean;
                    else if (const auto* error = std::get_if<std::error_code>(&result)) failure = error->value();
                    else failure = static_cast<int>(std::errc::invalid_argument);
                }
            } catch (const std::bad_alloc&) { failure = static_cast<int>(std::errc::not_enough_memory); }
            catch (const std::filesystem::filesystem_error& error) { failure = error.code().value(); }
            catch (...) { failure = static_cast<int>(std::errc::io_error); }
            // Native inputs and descriptor borrows end before acknowledging.
            bool remove_after_cancel = false;
            if (!failure && value && job->scope &&
                job->request->operation == NativeFilesystemOperation::WriteBytesNew) {
                std::lock_guard lock(pool->mutex);
                pool->cancelled_scopes.erase(std::remove_if(pool->cancelled_scopes.begin(), pool->cancelled_scopes.end(),
                    [](const auto& cancelled) { return cancelled.expired(); }), pool->cancelled_scopes.end());
                const auto cancelled = std::any_of(pool->cancelled_scopes.begin(), pool->cancelled_scopes.end(),
                    [&](const auto& candidate) { return candidate.lock() == job->scope; });
                if (cancelled) remove_after_cancel = true;
                else pool->owned_files[job->scope].push_back(job->request->path);
            }
            if (remove_after_cancel) {
                std::error_code ignored;
                std::filesystem::remove(pool->cwd / job->request->path, ignored);
            }
            if (!failure && value && job->scope &&
                job->request->operation == NativeFilesystemOperation::RemoveFile) {
                std::lock_guard lock(pool->mutex);
                const auto found = pool->owned_files.find(job->scope);
                if (found != pool->owned_files.end()) {
                    auto& paths = found->second;
                    paths.erase(std::remove(paths.begin(), paths.end(), job->request->path), paths.end());
                    if (paths.empty()) pool->owned_files.erase(found);
                }
            }
            job->request.reset();
            if (ticket.cancellation_requested() == true) (void)ticket.acknowledge_cancel();
            else if (failure) {
                std::int32_t unset = 0; (void)pool->failure.compare_exchange_strong(unset, failure);
                (void)ticket.fail(failure);
            } else (void)ticket.post(std::move(value));
        }
    }
    auto builder() {
        return [this](const bool& result, Lease*, ComponentOwnedValue*, std::uint32_t word, std::string& error) {
            auto value = ValueConstruction::create(shapes_, roots_, word, error);
            const std::uint64_t bits[]{result ? 1u : 0u};
            if (!value || !value->write({}, bits, error)) return std::unique_ptr<ValueConstruction>{};
            return value;
        };
    }
public:
    ComponentFilesystemService(const ComponentFilesystemService&) = delete;
    ComponentFilesystemService& operator=(const ComponentFilesystemService&) = delete;
    ~ComponentFilesystemService() { std::string error; if (!close(error)) std::terminate(); }
    static std::optional<NativeFilesystemOperation> operation(VJCompilerHostIdentity identity) noexcept {
        using I = VJCompilerHostIdentity; using O = NativeFilesystemOperation;
        switch (identity) {
        case I::FsExistsAsync: return O::Exists;
        case I::FsIsFileAsync: return O::IsFile;
        case I::FsIsDirectoryAsync: return O::IsDirectory;
        case I::FsCreateDirectoryAsync: return O::CreateDirectory;
        case I::FsWriteBytesAsync: return O::WriteBytes;
        case I::FsWritePrivateBytesAsync: return O::WritePrivateBytes;
        case I::FsWriteBytesNewAsync: return O::WriteBytesNew;
        case I::FsRemoveFileAsync: return O::RemoveFile;
        case I::FsTryLockAsync: return O::TryLock;
        case I::FsUnlockAsync: return O::Unlock;
        case I::FsCommitFileAsync: return O::CommitFile;
        case I::HttpsTransfer: return O::HttpsTransfer;
        default: return {};
        }
    }
    static std::unique_ptr<ComponentFilesystemService> create(
        std::shared_ptr<const CheckedValueLayouts> shapes, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots, std::shared_ptr<ComponentTaskStore> tasks,
        std::uint32_t task_word, std::string& error, std::size_t workers = 2,
        std::uint32_t capacity = 256, std::size_t byte_limit = 128 * 1024 * 1024) {
        error.clear();
        if (!shapes || !task_word || shapes->graph().identity(task_word - 1) != std::optional(task_word) ||
            shapes->graph().nodes()[task_word - 1].kind != IR_TYPE_TASK ||
            shapes->graph().nodes()[shapes->graph().nodes()[task_word - 1].children[0]].kind != IR_TYPE_I1 ||
            !workers || workers > 64 || !capacity || !byte_limit) {
            error = "filesystem service requires canonical Task<bool> and positive native limits"; return {};
        }
        auto operations = Operations::create(shapes, references, roots, tasks, capacity, error); if (!operations) return {};
        auto service = std::unique_ptr<ComponentFilesystemService>(new ComponentFilesystemService(
            std::move(shapes), std::move(roots), std::move(operations), std::filesystem::current_path(), task_word, byte_limit));
        service->workers_.reserve(workers);
        try { for (std::size_t i = 0; i < workers; ++i) service->workers_.emplace_back([pool = service->pool_] { work(pool); }); }
        catch (...) { std::string ignored; (void)service->close(ignored); throw; }
        return service;
    }
    std::optional<bool> admission_available(std::string& error) const {
        return operations_->admission_available(error);
    }
    std::optional<VjValue> submit(VJCompilerHostIdentity identity, std::string_view path,
        std::span<const std::uint8_t> bytes, std::string& error,
        const ComponentFilesystemService* lock_owner = nullptr) {
        if (!enter(error)) return {};
        const auto selected = operation(identity);
        if (!selected || stopping_ || path.empty() || path.find('\0') != std::string_view::npos ||
            (!bytes.empty() && *selected != NativeFilesystemOperation::WriteBytes &&
             *selected != NativeFilesystemOperation::WriteBytesNew &&
             *selected != NativeFilesystemOperation::WritePrivateBytes &&
             *selected != NativeFilesystemOperation::HttpsTransfer)) {
            error = "filesystem submission requires its open admitted operation and native path"; return {};
        }
        const auto cwd_bytes = pool_->cwd.native().size();
        auto remaining = byte_limit_ - budget_->held;
        if (path.size() > remaining || bytes.size() > remaining - path.size() ||
            cwd_bytes > remaining - path.size() - bytes.size()) {
            error = "filesystem native input byte limit reached"; return {};
        }
        auto job = std::make_unique<Job>();
        job->request = std::make_unique<Request>(Request{*selected, std::string(path), {bytes.begin(), bytes.end()}});
        job->scope = operations_->current_scope(error);
        if (!error.empty()) return {};
        if (lock_owner) {
            // Pin these locks only while a transfer is active. Cancellation
            // can release the lock immediately while the job is still queued.
            std::lock_guard guard(lock_owner->pool_->mutex);
            const auto owner = lock_owner->pool_->owned_locks.find(job->scope);
            if (owner != lock_owner->pool_->owned_locks.end()) {
                for (const auto& [_, lock] : owner->second) job->required_locks.push_back(lock);
            }
        }
        auto lease = std::make_shared<Lease>(budget_, path.size() + bytes.size() + cwd_bytes);
        auto publication = operations_->issue(task_word_, {}, 0, lease, error);
        if (!publication) return {};
        job->ticket.emplace(std::move(publication->ticket));
        { std::lock_guard lock(pool_->mutex); pool_->jobs.push_back(std::move(job)); }
        pool_->changed.notify_one(); return publication->task;
    }
    bool cancel_scope(const ComponentTaskStore::Scope& scope, std::string& error) {
        if (!enter(error) || !scope) return error.empty();
        std::vector<std::string> paths;
        {
            std::lock_guard lock(pool_->mutex);
            pool_->cancelled_scopes.erase(std::remove_if(pool_->cancelled_scopes.begin(), pool_->cancelled_scopes.end(),
                [](const auto& cancelled) { return cancelled.expired(); }), pool_->cancelled_scopes.end());
            const auto already_cancelled = std::any_of(pool_->cancelled_scopes.begin(), pool_->cancelled_scopes.end(),
                [&](const auto& cancelled) { return cancelled.lock() == scope; });
            if (!already_cancelled) pool_->cancelled_scopes.push_back(scope);
            pool_->owned_locks.erase(scope);
            const auto found = pool_->owned_files.find(scope);
            if (found == pool_->owned_files.end()) return true;
            paths = std::move(found->second);
            pool_->owned_files.erase(found);
        }
        for (const auto& path : paths) {
            std::error_code ec;
            std::filesystem::remove(pool_->cwd / path, ec);
            if (ec) { error = "filesystem scope cleanup failed: " + ec.message(); return false; }
        }
        return true;
    }
    void retire_scope(const ComponentTaskStore::Scope& scope) noexcept {
        if (!scope || thread_ != std::this_thread::get_id()) return;
        std::lock_guard lock(pool_->mutex);
        pool_->owned_files.erase(scope);
        pool_->owned_locks.erase(scope);
    }
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake, std::string& error) {
        return enter(error) && operations_->set_wakeup(std::move(wake), error);
    }
    bool drain(std::string& error) {
        if (!enter(error) || !operations_->drain(builder(), error)) return false;
        const auto failure = pool_->failure.load();
        if (failure) { error = "filesystem native operation failed: " + std::to_string(failure); return false; }
        return true;
    }
    std::optional<bool> pending(std::string& error) const {
        if (!enter(error)) return {};
        const auto empty = operations_->quiescent(error); return empty ? std::optional(!*empty) : std::nullopt;
    }
    bool wait(std::string& error,std::chrono::milliseconds delay=std::chrono::milliseconds(50)) { if (!enter(error)) return false; (void)operations_->wait_for(delay, error); return error.empty(); }
    bool close(std::string& error) {
        if (!enter(error)) return false;
        if (!operations_->request_close(error)) return false;
        stopping_ = true;
        { std::lock_guard lock(pool_->mutex); pool_->stopping = true; }
        pool_->changed.notify_all();
        for (auto& worker : workers_) if (worker.joinable()) worker.join();
        workers_.clear();
        if (!operations_->drain(builder(), error)) return false;
        return operations_->quiescent(error) == std::optional(true);
    }
};

} // namespace vj::engine::cpp
