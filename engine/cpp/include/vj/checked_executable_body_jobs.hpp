#ifndef VJ_CHECKED_EXECUTABLE_BODY_JOBS_HPP
#define VJ_CHECKED_EXECUTABLE_BODY_JOBS_HPP

#include "vj/checked_function_tables.hpp"
#include "vj/checked_program_literals.hpp"
#include "vj/checked_linked_program.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <array>
#include <exception>
#include <future>
#include <functional>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <type_traits>
#include <utility>

namespace vj::engine::cpp {

class CheckedComponentProgram;

// Resources produced by one body lowering job.  They stay attached to the
// body result so a later publication cannot accidentally expose a CFG whose
// literal or capture indices still refer to a temporary lowering pool.
struct CheckedExecutableBodyResources final {
    std::shared_ptr<const CheckedProgramLiterals> literals;
    using CandidateCaptures = std::vector<VjCppScalarCfgCapture,
        ComponentCandidateAllocator<VjCppScalarCfgCapture>>;
    std::shared_ptr<const CandidateCaptures> captures;
    std::shared_ptr<const std::vector<std::uint32_t>> capture_types;
    using CandidateCaptureTypeRoots = std::vector<std::uint32_t,
        ComponentCandidateAllocator<std::uint32_t>>;
    std::shared_ptr<const CandidateCaptureTypeRoots> candidate_capture_types;

    [[nodiscard]] std::span<const std::uint32_t> capture_type_roots() const noexcept {
        if (candidate_capture_types) return *candidate_capture_types;
        if (capture_types) return *capture_types;
        return {};
    }

    [[nodiscard]] bool coherent() const noexcept {
        if (capture_types && candidate_capture_types) return false;
        const auto roots = capture_type_roots();
        return (!captures && roots.empty() && !capture_types && !candidate_capture_types) ||
            (captures && (capture_types || candidate_capture_types) && captures->size() == roots.size());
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
    using Lowerer = ComponentCandidateFunction<Result(const CheckedBodyRequest&)>;

    // Shared settlement contract for authenticated packages and direct sources.
    struct LoweringJob final {
        std::promise<Result> promise;
        std::shared_future<Result> result;
        std::uint64_t epoch = 0;

        LoweringJob()
            : LoweringJob(std::shared_ptr<ComponentCandidateMemory>{}) {}
        explicit LoweringJob(std::shared_ptr<ComponentCandidateMemory> memory)
            : promise(std::allocator_arg, ComponentCandidateAllocator<std::byte>{std::move(memory)}),
              result(promise.get_future().share()) {}

        template<class Lower>
        static Result lower(Lower&& invoke) {
            try { return std::forward<Lower>(invoke)(); }
            catch (const std::bad_alloc&) { throw; }
            catch (const std::exception& exception) {
                return {nullptr, exception.what(), false, {}};
            }
            catch (...) {
                return {nullptr, "executable body lowering failed with an unknown exception", false, {}};
            }
        }
        template<class Prepare, class Retry>
        void complete(Prepare&& prepare, Retry&& retry) {
            static_assert(std::is_nothrow_move_constructible_v<Result>);
            try { promise.set_value(std::forward<Prepare>(prepare)()); }
            catch (const std::bad_alloc&) { std::forward<Retry>(retry)(std::current_exception()); }
            catch (...) { promise.set_exception(std::current_exception()); }
        }
    };
private:
    struct PublishedBody final {
        std::shared_ptr<const CheckedFunctionTables> body;
        CheckedExecutableBodyResources resources;
    };
    struct Generation final {
        std::array<std::uint8_t, 32> fingerprint{};
        std::uint64_t epoch = 0;
    };
    std::shared_ptr<ComponentCandidateMemory> memory_owner_;
    std::pmr::memory_resource* resource_ = std::pmr::get_default_resource();
    mutable std::mutex mutex_;
    std::pmr::unordered_map<CheckedPackageId, Generation, CheckedPackageIdHash> generations_;
    std::pmr::unordered_map<CheckedBodyRequest, std::shared_ptr<LoweringJob>, CheckedBodyRequestHash> jobs_;
    std::pmr::unordered_map<CheckedFunctionId, PublishedBody, CheckedFunctionIdHash> published_;
    std::pmr::unordered_map<CheckedFunctionId, Lowerer, CheckedFunctionIdHash> lowerers_;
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
    CheckedExecutableBodyJobRegistry()
        : CheckedExecutableBodyJobRegistry(std::shared_ptr<ComponentCandidateMemory>{}) {}
    explicit CheckedExecutableBodyJobRegistry(std::shared_ptr<ComponentCandidateMemory> memory)
        : memory_owner_(std::move(memory)),
          resource_(memory_owner_ ? static_cast<std::pmr::memory_resource*>(memory_owner_.get())
                                  : std::pmr::get_default_resource()),
          generations_(resource_), jobs_(resource_), published_(resource_), lowerers_(resource_) {}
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
        // Prepare generation storage before invalidating any previous indices.
        generations_.insert_or_assign(package, Generation{fingerprint, next_epoch_ + 1});
        ++next_epoch_;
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
        for (auto it = lowerers_.begin(); it != lowerers_.end();) {
            if (it->first.package == package) it = lowerers_.erase(it);
            else ++it;
        }
        return true;
    }

    // Publish an already-lowered immutable payload. Its ownership must not
    // strongly retain the source that owns this registry; source aliases
    // would form a cycle. Repeated publication must use the same payload.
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
            if (found->second.body.get() != body.get()) {
                error = "published executable body identity is duplicated";
                return false;
            }
            return true;
        }
        published_.emplace(publication.function_, PublishedBody{std::move(body), std::move(resources)});
        return true;
    }

    [[nodiscard]] std::shared_ptr<const CheckedFunctionTables> published_body(
        const CheckedFunctionId& function) const {
        std::lock_guard lock(mutex_);
        const auto found = published_.find(function);
        return found == published_.end() ? std::shared_ptr<const CheckedFunctionTables>{} : found->second.body;
    }

    // Authenticate generation and retain the compiler result in one registry
    // critical section. Absence is distinct from a stale source generation.
    [[nodiscard]] Result published_result(const CheckedBodyRequest& request) const {
        std::lock_guard lock(mutex_);
        if (!current_locked(request))
            return {nullptr, "published executable body belongs to a stale package generation", true, {}};
        const auto found = published_.find(request.function);
        return found == published_.end() ? Result{} : Result{found->second.body, {}, false, found->second.resources};
    }

    [[nodiscard]] CheckedExecutableBodyResources published_resources(
        const CheckedFunctionId& function) const {
        std::lock_guard lock(mutex_);
        const auto found = published_.find(function);
        return found == published_.end() ? CheckedExecutableBodyResources{} : found->second.resources;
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

    template<class Callable>
        requires (!std::is_same_v<std::remove_cvref_t<Callable>, Lowerer>)
    bool register_lowerer(const CheckedFunctionId& function,
                          const std::array<std::uint8_t, 32>& generation,
                          Callable&& lower, std::string& error) {
        return register_lowerer(function, generation,
            Lowerer{memory_owner_, std::forward<Callable>(lower)}, error);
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
        std::shared_ptr<LoweringJob> job;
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
                return Result{found->second.body, {}, false, found->second.resources};
            if (const auto found = jobs_.find(request); found != jobs_.end()) job = found->second;
            else {
                job = component_candidate_make_shared<LoweringJob>(memory_owner_, memory_owner_);
                job->epoch = epoch;
                jobs_.emplace(request, job);
                owner = true;
            }
        }
        if (owner) {
            job->complete([&] {
                Result result = LoweringJob::lower([&] { return lower(request); });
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
                        if (found != published_.end() && found->second.body.get() != result.body.get()) {
                            result.body.reset();
                            result.error = "executable body identity was published with a different owner";
                        } else {
                            // A successful deferred job becomes visible through
                            // the same immutable lookup used by already-published
                            // bodies. This publication is part of the generation
                            // check above; callers cannot observe a successful
                            // future whose body is absent from the owner index.
                            if (found == published_.end())
                                published_.emplace(request.function, PublishedBody{result.body, result.resources});
                            else result.resources = found->second.resources;
                        }
                    }
                }
                return result;
            }, [&](std::exception_ptr failure) {
                std::lock_guard lock(mutex_);
                job->promise.set_exception(std::move(failure));
                const auto found = jobs_.find(request);
                if (found != jobs_.end() && found->second == job) jobs_.erase(found);
            });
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
