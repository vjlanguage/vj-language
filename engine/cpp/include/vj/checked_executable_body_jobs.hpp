#ifndef VJ_CHECKED_EXECUTABLE_BODY_JOBS_HPP
#define VJ_CHECKED_EXECUTABLE_BODY_JOBS_HPP

#include "vj/checked_function_tables.hpp"
#include "vj/checked_program_literals.hpp"
#include "vj/checked_linked_program.hpp"
#include <array>
#include <exception>
#include <future>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace vj::engine::cpp {

class CheckedComponentProgram;

// Resources produced by one body lowering job.  They stay attached to the
// body result so a later publication cannot accidentally expose a CFG whose
// literal or capture indices still refer to a temporary lowering pool.
struct CheckedExecutableBodyResources final {
    std::shared_ptr<const CheckedProgramLiterals> literals;
    std::shared_ptr<const std::vector<VjCppScalarCfgCapture>> captures;
    std::shared_ptr<const std::vector<std::uint32_t>> capture_types;

    [[nodiscard]] bool coherent() const noexcept {
        return (!captures && !capture_types) ||
            (captures && capture_types && captures->size() == capture_types->size());
    }
};

// A demand-driven executable body is identified by the authenticated package
// generation, the stable function identity, and the checked body fingerprint.
// No source pointer or compiler object crosses this boundary.
struct CheckedBodyRequest final {
    CheckedPackageId package;
    std::array<std::uint8_t, 32> package_generation{};
    CheckedFunctionId function;
    std::array<std::uint8_t, 32> body_fingerprint{};

    friend bool operator==(const CheckedBodyRequest&, const CheckedBodyRequest&) = default;
};

struct CheckedBodyRequestHash final {
    std::size_t operator()(const CheckedBodyRequest& request) const noexcept {
        std::size_t value = CheckedFunctionIdHash{}(request.function);
        for (const auto byte : request.package_generation)
            value = (value ^ byte) * 1099511628211ull;
        for (const auto byte : request.body_fingerprint)
            value = (value ^ byte) * 1099511628211ull;
        return value;
    }
};

class CheckedBodyPublication final {
    CheckedFunctionId function_;
    const CheckedFunctionTables* expected_ = nullptr;
    CheckedBodyPublication(CheckedFunctionId function,
                           const CheckedFunctionTables* expected) noexcept
        : function_(function), expected_(expected) {}
    friend class CheckedComponentProgram;
    friend class CheckedExecutableBodyJobRegistry;
};

class CheckedExecutableBodyJobRegistry final {
public:
    struct Result final {
        std::shared_ptr<const CheckedFunctionTables> body;
        std::string error;
        bool stale_generation = false;
        CheckedExecutableBodyResources resources;
        [[nodiscard]] bool succeeded() const noexcept { return body != nullptr && error.empty(); }
    };
    using Lowerer = std::function<Result(const CheckedBodyRequest&)>;

private:
    struct Job final {
        std::shared_ptr<std::promise<Result>> promise = std::make_shared<std::promise<Result>>();
        std::shared_future<Result> result = promise->get_future().share();
        std::uint64_t epoch = 0;
    };
    struct Generation final {
        std::array<std::uint8_t, 32> fingerprint{};
        std::uint64_t epoch = 0;
    };
    mutable std::mutex mutex_;
    std::unordered_map<CheckedPackageId, Generation, CheckedPackageIdHash> generations_;
    std::unordered_map<CheckedBodyRequest, std::shared_ptr<Job>, CheckedBodyRequestHash> jobs_;
    std::unordered_map<CheckedFunctionId, std::shared_ptr<const CheckedFunctionTables>, CheckedFunctionIdHash> published_;
    std::unordered_map<CheckedFunctionId, CheckedExecutableBodyResources, CheckedFunctionIdHash> published_resources_;
    std::unordered_map<CheckedFunctionId, Lowerer, CheckedFunctionIdHash> lowerers_;
    std::uint64_t next_epoch_ = 0;


    [[nodiscard]] bool current_locked(const CheckedBodyRequest& request,
                                      std::uint64_t* epoch = nullptr) const noexcept {
        const auto found = generations_.find(request.package);
        if (found == generations_.end() || found->second.fingerprint != request.package_generation ||
            request.function.package != request.package) return false;
        if (epoch) *epoch = found->second.epoch;
        return true;
    }

public:
    CheckedExecutableBodyJobRegistry() = default;
    CheckedExecutableBodyJobRegistry(const CheckedExecutableBodyJobRegistry&) = delete;
    CheckedExecutableBodyJobRegistry& operator=(const CheckedExecutableBodyJobRegistry&) = delete;


    // Registering a generation is the invalidation boundary. A new generation
    // does not mutate completed results; old requests simply become stale.
    bool register_generation(const CheckedPackageId& package,
                             const std::array<std::uint8_t, 32>& fingerprint,
                             std::string& error) {
        std::lock_guard lock(mutex_);
        error.clear();
        const auto found = generations_.find(package);
        if (found != generations_.end() && found->second.fingerprint == fingerprint) return true;
        // Completed bodies are retained only for the current generation. A
        // running old-generation job is safe to erase from the index: callers
        // already holding its shared Job still receive its result, while new
        // requests are rejected as stale by current_locked().
        for (auto it = jobs_.begin(); it != jobs_.end();) {
            if (it->first.package == package) it = jobs_.erase(it);
            else ++it;
        }
        for (auto it = published_.begin(); it != published_.end();) {
            if (it->first.package == package) it = published_.erase(it);
            else ++it;
        }
        for (auto it = published_resources_.begin(); it != published_resources_.end();) {
            if (it->first.package == package) it = published_resources_.erase(it);
            else ++it;
        }
        for (auto it = lowerers_.begin(); it != lowerers_.end();) {
            if (it->first.package == package) it = lowerers_.erase(it);
            else ++it;
        }
        generations_[package] = Generation{fingerprint, ++next_epoch_};
        return true;
    }

    // Publish an already-lowered body without copying its tables. The caller
    // supplies an aliasing shared_ptr whose owner is the immutable package.
    bool publish_existing(const CheckedBodyPublication& publication,
                          const std::array<std::uint8_t, 32>& generation,
                          std::shared_ptr<const CheckedFunctionTables> body,
                          std::string& error,
                          CheckedExecutableBodyResources resources = {}) {
        std::lock_guard lock(mutex_);
        error.clear();
        CheckedBodyRequest request{};
        request.package = publication.function_.package;
        request.package_generation = generation;
        request.function = publication.function_;
        if (!current_locked(request)) {
            error = "published executable body belongs to a stale package generation";
            return false;
        }
        if (!body || body.get() != publication.expected_) {
            error = "published executable body does not match its authenticated owner";
            return false;
        }
        if (!resources.coherent()) {
            error = "published executable body has incoherent capture resources";
            return false;
        }
        const auto found = published_.find(publication.function_);
        if (found != published_.end()) {
            if (found->second.get() != body.get()) {
                error = "published executable body identity is duplicated";
                return false;
            }
            return true;
        }
        published_.emplace(publication.function_, std::move(body));
        published_resources_[publication.function_] = std::move(resources);
        return true;
    }

    [[nodiscard]] std::shared_ptr<const CheckedFunctionTables> published_body(
        const CheckedFunctionId& function) const {
        std::lock_guard lock(mutex_);
        const auto found = published_.find(function);
        return found == published_.end() ? std::shared_ptr<const CheckedFunctionTables>{} : found->second;
    }

    [[nodiscard]] CheckedExecutableBodyResources published_resources(
        const CheckedFunctionId& function) const {
        std::lock_guard lock(mutex_);
        const auto found = published_resources_.find(function);
        return found == published_resources_.end() ? CheckedExecutableBodyResources{} : found->second;
    }

    // Install the compiler-owned provider for one authenticated body. The
    // provider is immutable after registration; replacing it would make a
    // request identity observe two different lowering owners.
    bool register_lowerer(const CheckedFunctionId& function,
                          const std::array<std::uint8_t, 32>& generation,
                          Lowerer lower, std::string& error) {
        std::lock_guard lock(mutex_);
        error.clear();
        CheckedBodyRequest request{};
        request.package = function.package;
        request.package_generation = generation;
        request.function = function;
        if (!current_locked(request)) {
            error = "executable body provider belongs to a stale package generation";
            return false;
        }
        if (!lower) {
            error = "executable body provider is empty";
            return false;
        }
        const auto found = lowerers_.find(function);
        if (found != lowerers_.end()) {
            if (!found->second) found->second = std::move(lower);
            return true;
        }
        lowerers_.emplace(function, std::move(lower));
        return true;
    }

    [[nodiscard]] Result request(const CheckedBodyRequest& request) {
        Lowerer lower;
        {
            std::lock_guard lock(mutex_);
            if (!current_locked(request))
                return Result{nullptr, "executable body request belongs to a stale package generation", true, {}};
            const auto found = lowerers_.find(request.function);
            if (found == lowerers_.end())
                return Result{nullptr, "executable body has no registered lowering provider", false, {}};
            lower = found->second;
        }
        return get_or_lower(request, lower);
    }

    // Exactly one caller performs lowering for a request. All other callers
    // wait on the same shared future and receive the same immutable result.
    [[nodiscard]] Result get_or_lower(const CheckedBodyRequest& request, const Lowerer& lower) {
        std::shared_ptr<Job> job;
        bool owner = false;
        {
            std::lock_guard lock(mutex_);
            std::uint64_t epoch = 0;
            if (!current_locked(request, &epoch))
                return Result{nullptr, "executable body request belongs to a stale package generation", true, {}};
            // A body published by an earlier caller is already the canonical
            // immutable result for this generation.  Do not create a second
            // lowering job merely because the caller reached the request
            // through a different execution tier.
            if (const auto found = published_.find(request.function);
                found != published_.end())
                return Result{found->second, {}, false, published_resources_[request.function]};
            const auto [found, inserted] = jobs_.emplace(request, std::make_shared<Job>());
            job = found->second;
            owner = inserted;
            if (owner) job->epoch = epoch;
        }
        if (owner) {
            Result result;
            try {
                result = lower(request);
            } catch (const std::exception& exception) {
                result.error = exception.what();
            } catch (...) {
                result.error = "executable body lowering failed with an unknown exception";
            }
            {
                std::lock_guard lock(mutex_);
                std::uint64_t current_epoch = 0;
                if (!current_locked(request, &current_epoch) || current_epoch != job->epoch) {
                    result.body.reset();
                    result.error = "executable body lowering completed after package invalidation";
                    result.stale_generation = true;
                } else if (result.succeeded() && !result.resources.coherent()) {
                    result.body.reset();
                    result.error = "executable body publication has incoherent capture resources";
                } else if (result.succeeded()) {
                    const auto found = published_.find(request.function);
                    if (found != published_.end() && found->second.get() != result.body.get()) {
                        result.body.reset();
                        result.error = "executable body identity was published with a different owner";
                    } else {
                        // A successful deferred job becomes visible through
                        // the same immutable lookup used by already-published
                        // bodies. This publication is part of the generation
                        // check above; callers cannot observe a successful
                        // future whose body is absent from the owner index.
                        published_[request.function] = result.body;
                        published_resources_[request.function] = result.resources;
                    }
                }
            }
            job->promise->set_value(std::move(result));
        }
        return job->result.get();
    }

    [[nodiscard]] bool generation_current(const CheckedBodyRequest& request) const {
        std::lock_guard lock(mutex_);
        return current_locked(request);
    }
};

} // namespace vj::engine::cpp

#endif
