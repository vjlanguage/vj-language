#pragma once

#include "vj/component_native_operations.hpp"
#include "vj/native_filesystem.hpp"
#include "vj/native_https.hpp"
#include "vj/compiler_host_contract.hpp"
#include <atomic>
#include <array>
#include <deque>
#include <map>
#include <algorithm>
#include <functional>
#if defined(__unix__) || defined(__APPLE__)
#include <sys/file.h>
#endif

namespace vj::engine::cpp {

class ComponentFilesystemService;

class ComponentFilesystemOwnership final {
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
    struct State {
        std::mutex mutex;
        std::array<std::mutex, 64> path_locks;
        std::map<ComponentTaskStore::Scope, std::vector<std::string>,
            std::owner_less<ComponentTaskStore::Scope>> owned_files;
        std::map<ComponentTaskStore::Scope, std::map<std::string, std::shared_ptr<FileLock>>,
            std::owner_less<ComponentTaskStore::Scope>> owned_locks;
        std::vector<std::weak_ptr<ComponentTaskStore::CancellationScope>> cancelled_scopes;
    };
    std::shared_ptr<State> state_ = std::make_shared<State>();
    friend class ComponentFilesystemService;
public:
    ComponentFilesystemOwnership() = default;
};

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
    struct Job {
        std::unique_ptr<Request> request;
        std::optional<Operations::Ticket> ticket;
        ComponentTaskStore::Scope scope;
        std::vector<std::weak_ptr<ComponentFilesystemOwnership::FileLock>> required_locks;
        ~Job() { request.reset(); ticket.reset(); }
    };
    struct NativePool {
        std::filesystem::path cwd;
        std::shared_ptr<ComponentFilesystemOwnership> ownership;
        std::mutex mutex;
        std::condition_variable changed;
        std::deque<std::unique_ptr<Job>> jobs;
        bool stopping = false;
        std::atomic<std::int32_t> failure{0};
        NativePool(std::filesystem::path value, std::shared_ptr<ComponentFilesystemOwnership> owner)
            : cwd(std::move(value)), ownership(std::move(owner)) {}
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
        std::filesystem::path cwd, std::uint32_t task_word, std::size_t byte_limit,
        std::shared_ptr<ComponentFilesystemOwnership> ownership)
        : shapes_(std::move(shapes)), roots_(std::move(roots)), operations_(std::move(operations)),
          pool_(std::make_shared<NativePool>(std::move(cwd), std::move(ownership))),
          task_word_(task_word), byte_limit_(byte_limit) {}
    bool enter(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id()) { error = "filesystem service requires its execution owner"; return false; }
        return true;
    }
    static bool update_lock(NativePool& pool, const Job& job) {
        const auto& request = *job.request;
        const auto path = (pool.cwd / request.path).lexically_normal().string();
        if (request.operation == NativeFilesystemOperation::Unlock) {
            std::lock_guard ownership_guard(pool.ownership->state_->mutex);
            const auto owner = pool.ownership->state_->owned_locks.find(job.scope);
            if (owner == pool.ownership->state_->owned_locks.end()) return false;
            const bool erased = owner->second.erase(path) != 0;
            if (owner->second.empty()) pool.ownership->state_->owned_locks.erase(owner);
            return erased;
        }
#if defined(__unix__) || defined(__APPLE__)
        auto lock = std::make_shared<ComponentFilesystemOwnership::FileLock>();
        lock->descriptor = ::open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
        if (lock->descriptor < 0) return false;
        struct stat attributes{};
        if (::fstat(lock->descriptor, &attributes) != 0 || !S_ISREG(attributes.st_mode) ||
            ::flock(lock->descriptor, LOCK_EX | LOCK_NB) != 0) return false;
        std::lock_guard guard(pool.ownership->state_->mutex);
        const auto cancelled = std::any_of(pool.ownership->state_->cancelled_scopes.begin(), pool.ownership->state_->cancelled_scopes.end(),
            [&](const auto& candidate) { return job.scope && candidate.lock() == job.scope; });
        if (cancelled || job.ticket->cancellation_requested() == true) return false;
        return pool.ownership->state_->owned_locks[job.scope].emplace(path, std::move(lock)).second;
#else
        return false;
#endif
    }
    static std::string ownership_path(const std::filesystem::path& cwd, std::string_view raw_path) {
        std::filesystem::path path{raw_path};
        if (path.is_relative()) path = cwd / path;
        const auto file_name = path.filename();
        if (!file_name.empty()) {
            std::error_code failure;
            const auto parent = std::filesystem::canonical(path.parent_path(), failure);
            if (!failure) return (parent / file_name).string();
        }
        return path.lexically_normal().string();
    }
    static std::mutex& ownership_lock(NativePool& pool, const std::string& path) {
        auto& locks = pool.ownership->state_->path_locks;
        return locks[std::hash<std::string>{}(path) % locks.size()];
    }
    static void forget_owned_path(ComponentFilesystemOwnership::State& state, const std::string& path) {
        auto& owned_files = state.owned_files;
        for (auto found = owned_files.begin(); found != owned_files.end();) {
            auto& paths = found->second;
            paths.erase(std::remove(paths.begin(), paths.end(), path), paths.end());
            if (paths.empty()) found = owned_files.erase(found);
            else ++found;
        }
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
            std::string owned_path;
            std::unique_lock<std::mutex> owned_path_guard;
            bool value = false; std::int32_t failure = 0;
            try {
                if (job->request->operation == NativeFilesystemOperation::WriteBytes ||
                    job->request->operation == NativeFilesystemOperation::WriteBytesNew ||
                    job->request->operation == NativeFilesystemOperation::WritePrivateBytes ||
                    job->request->operation == NativeFilesystemOperation::RemoveFile ||
                    job->request->operation == NativeFilesystemOperation::CommitFile) {
                    owned_path = ownership_path(pool->cwd, job->request->path);
                    owned_path_guard = std::unique_lock<std::mutex>(ownership_lock(*pool, owned_path));
                    if (ticket.cancellation_requested() == true) {
                        job->request.reset(); (void)ticket.acknowledge_cancel(); continue;
                    }
                }
                const auto& request = *job->request;
                if (request.operation == NativeFilesystemOperation::HttpsTransfer) {
                    std::vector<std::shared_ptr<ComponentFilesystemOwnership::FileLock>> active_locks;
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
                    std::lock_guard lock(pool->ownership->state_->mutex);
                    auto& owned_files = pool->ownership->state_->owned_files;
                    const auto found = owned_files.find(job->scope);
                    if (found != owned_files.end()) {
                        auto& paths = found->second;
                        const auto path = std::find(paths.begin(), paths.end(), owned_path);
                        if (path != paths.end()) { paths.erase(path); value = true; }
                        if (paths.empty()) owned_files.erase(found);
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
            if (!failure && value &&
                job->request->operation == NativeFilesystemOperation::WriteBytesNew) {
                try {
                    std::lock_guard lock(pool->ownership->state_->mutex);
                    auto& state = *pool->ownership->state_;
                    state.cancelled_scopes.erase(std::remove_if(state.cancelled_scopes.begin(), state.cancelled_scopes.end(),
                        [](const auto& cancelled) { return cancelled.expired(); }), state.cancelled_scopes.end());
                    // Exclusive creation proves this path was absent. Any older
                    // scope record can only describe a removed file generation.
                    forget_owned_path(*pool->ownership->state_, owned_path);
                    if (job->scope) {
                        const auto cancelled = std::any_of(state.cancelled_scopes.begin(), state.cancelled_scopes.end(),
                            [&](const auto& candidate) { return candidate.lock() == job->scope; });
                        if (cancelled) remove_after_cancel = true;
                        else state.owned_files[job->scope].push_back(owned_path);
                    }
                } catch (const std::bad_alloc&) {
                    std::error_code ignored;
                    std::filesystem::remove(owned_path, ignored);
                    failure = static_cast<int>(std::errc::not_enough_memory);
                } catch (...) {
                    std::error_code ignored;
                    std::filesystem::remove(owned_path, ignored);
                    failure = static_cast<int>(std::errc::io_error);
                }
            }
            if (remove_after_cancel) {
                std::error_code ignored;
                std::filesystem::remove(owned_path, ignored);
            }
            if (!failure && job->request->operation == NativeFilesystemOperation::RemoveFile) {
                std::lock_guard lock(pool->ownership->state_->mutex);
                forget_owned_path(*pool->ownership->state_, owned_path);
            }
            if (!failure && value &&
                job->request->operation == NativeFilesystemOperation::WriteBytes) {
                std::lock_guard lock(pool->ownership->state_->mutex);
                forget_owned_path(*pool->ownership->state_, owned_path);
            }
            if (!failure && value && job->request->operation == NativeFilesystemOperation::WritePrivateBytes) {
                std::lock_guard lock(pool->ownership->state_->mutex);
                forget_owned_path(*pool->ownership->state_, owned_path);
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
        std::uint32_t capacity = 256, std::size_t byte_limit = 128 * 1024 * 1024,
        std::shared_ptr<ComponentFilesystemOwnership> ownership = {}) {
        error.clear();
        if (!shapes || !task_word || shapes->graph().identity(task_word - 1) != std::optional(task_word) ||
            shapes->graph().nodes()[task_word - 1].kind != IR_TYPE_TASK ||
            shapes->graph().nodes()[shapes->graph().nodes()[task_word - 1].children[0]].kind != IR_TYPE_I1 ||
            !workers || workers > 64 || !capacity || !byte_limit) {
            error = "filesystem service requires canonical Task<bool> and positive native limits"; return {};
        }
        if (!ownership) ownership = std::make_shared<ComponentFilesystemOwnership>();
        auto operations = Operations::create(shapes, references, roots, tasks, capacity, error); if (!operations) return {};
        auto service = std::unique_ptr<ComponentFilesystemService>(new ComponentFilesystemService(
            std::move(shapes), std::move(roots), std::move(operations), std::filesystem::current_path(),
            task_word, byte_limit, std::move(ownership)));
        service->workers_.reserve(workers);
        try { for (std::size_t i = 0; i < workers; ++i) service->workers_.emplace_back([pool = service->pool_] { work(pool); }); }
        catch (...) { std::string ignored; (void)service->close(ignored); throw; }
        return service;
    }
    static NativeFilesystemResult run_sync(
        const std::shared_ptr<ComponentFilesystemOwnership>& ownership,
        const std::filesystem::path& cwd, NativeFilesystemOperation operation,
        std::string_view path, std::span<const std::uint8_t> bytes = {}) {
        if (!ownership || (operation != NativeFilesystemOperation::WriteBytes &&
            operation != NativeFilesystemOperation::WriteBytesNew &&
            operation != NativeFilesystemOperation::WritePrivateBytes &&
            operation != NativeFilesystemOperation::RemoveFile))
            return std::make_error_code(std::errc::invalid_argument);
        std::string resolved;
        try {
            resolved = ownership_path(cwd, path);
            auto& state = *ownership->state_;
            std::lock_guard path_guard(state.path_locks[
                std::hash<std::string>{}(resolved) % state.path_locks.size()]);
            auto result = native_filesystem_call(operation, cwd, path, bytes);
            if (const auto* failure = std::get_if<std::error_code>(&result)) return *failure;
            const auto* value = std::get_if<bool>(&result);
            if (!value) return std::make_error_code(std::errc::io_error);
            if ((operation == NativeFilesystemOperation::WriteBytes && *value) ||
                (operation == NativeFilesystemOperation::WriteBytesNew && *value) ||
                operation == NativeFilesystemOperation::RemoveFile ||
                (operation == NativeFilesystemOperation::WritePrivateBytes && *value)) {
                try {
                    std::lock_guard lock(state.mutex);
                    forget_owned_path(state, resolved);
                } catch (const std::bad_alloc&) {
                    if (operation == NativeFilesystemOperation::WriteBytesNew) {
                        std::error_code ignored;
                        std::filesystem::remove(resolved, ignored);
                    }
                    return std::make_error_code(std::errc::not_enough_memory);
                } catch (...) {
                    if (operation == NativeFilesystemOperation::WriteBytesNew) {
                        std::error_code ignored;
                        std::filesystem::remove(resolved, ignored);
                    }
                    return std::make_error_code(std::errc::io_error);
                }
            }
            return result;
        } catch (const std::bad_alloc&) {
            return std::make_error_code(std::errc::not_enough_memory);
        } catch (const std::filesystem::filesystem_error& error) {
            return error.code();
        } catch (...) {
            return std::make_error_code(std::errc::io_error);
        }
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
            std::lock_guard guard(lock_owner->pool_->ownership->state_->mutex);
            const auto& owned_locks = lock_owner->pool_->ownership->state_->owned_locks;
            const auto owner = owned_locks.find(job->scope);
            if (owner != owned_locks.end()) {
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
            auto& state = *pool_->ownership->state_;
            std::lock_guard lock(state.mutex);
            state.cancelled_scopes.erase(std::remove_if(state.cancelled_scopes.begin(), state.cancelled_scopes.end(),
                [](const auto& cancelled) { return cancelled.expired(); }), state.cancelled_scopes.end());
            const auto already_cancelled = std::any_of(state.cancelled_scopes.begin(), state.cancelled_scopes.end(),
                [&](const auto& cancelled) { return cancelled.lock() == scope; });
            if (!already_cancelled) state.cancelled_scopes.push_back(scope);
            state.owned_locks.erase(scope);
            const auto found = state.owned_files.find(scope);
            if (found == state.owned_files.end()) return true;
            paths = found->second;
        }
        for (const auto& path : paths) {
            std::lock_guard path_guard(ownership_lock(*pool_, path));
            {
                auto& state = *pool_->ownership->state_;
                std::lock_guard lock(state.mutex);
                const auto found = state.owned_files.find(scope);
                if (found == state.owned_files.end() ||
                    std::find(found->second.begin(), found->second.end(), path) == found->second.end())
                    continue;
            }
            std::error_code ec;
            std::filesystem::remove(path, ec);
            if (ec) { error = "filesystem scope cleanup failed: " + ec.message(); return false; }
            auto& state = *pool_->ownership->state_;
            std::lock_guard lock(state.mutex);
            const auto found = state.owned_files.find(scope);
            if (found != state.owned_files.end()) {
                auto& owned = found->second;
                owned.erase(std::remove(owned.begin(), owned.end(), path), owned.end());
                if (owned.empty()) state.owned_files.erase(found);
            }
        }
        return true;
    }
    void retire_scope(const ComponentTaskStore::Scope& scope) noexcept {
        if (!scope || thread_ != std::this_thread::get_id()) return;
        auto& state = *pool_->ownership->state_;
        std::lock_guard lock(state.mutex);
        state.owned_files.erase(scope);
        state.owned_locks.erase(scope);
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
