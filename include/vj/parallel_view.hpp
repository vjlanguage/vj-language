#pragma once
/**
 * @file parallel_view.hpp
 * @brief C++20 read-only views for parallel configuration and pipelines.
 */

#include "vj/parallel.hpp"

#include <cstddef>
#include <functional>
#include <limits>
#include <span>
#include <type_traits>
#include <utility>

namespace vj {

enum class PipelineStageKind : int {
    Map = VJ_PIPELINE_MAP,
    Filter = VJ_PIPELINE_FILTER,
    Reduce = VJ_PIPELINE_REDUCE,
    ForEach = VJ_PIPELINE_FOREACH,
};

/** C++ callable adapter for legacy parallel callbacks with trailing userdata. */
template <typename Result, typename... Args>
class ParallelCallback {
   public:
    using Function = Result(Args..., void*);

    ParallelCallback() noexcept = default;
    ParallelCallback(std::nullptr_t) noexcept {}

    template <typename Callable>
        requires std::is_invocable_r_v<Result, Callable&, Args...>
    ParallelCallback(Callable&& callable) : function_(std::forward<Callable>(callable)) {}

    [[nodiscard]] explicit operator bool() const noexcept {
        return static_cast<bool>(function_);
    }
    [[nodiscard]] Function* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept {
        return const_cast<ParallelCallback*>(this);
    }

   private:
    static Result bridge(Args... args, void* user_data) {
        auto* callback = static_cast<ParallelCallback*>(user_data);
        if constexpr (std::is_void_v<Result>) {
            if (callback->function_) callback->function_(args...);
        } else {
            return callback->function_ ? callback->function_(args...) : Result{};
        }
    }

    std::function<Result(Args...)> function_;
};

using ParallelMapCallback = ParallelCallback<void, void*, void*>;
using ParallelFilterCallback = ParallelCallback<bool, const void*>;
using ParallelReduceCallback = ParallelCallback<void, const void*, const void*, void*>;
using ParallelForEachCallback = ParallelCallback<void, void*, size_t>;
using ParallelCompareCallback = ParallelCallback<int, const void*, const void*>;
using ParallelGenerateCallback = ParallelCallback<void, size_t, void*>;
using ParallelScanCallback = ParallelCallback<void, const void*, const void*, void*>;

static_assert(std::is_constructible_v<ParallelMapCallback, void (*)(void*, void*)>);

class ParallelConfigView {
   public:
    explicit ParallelConfigView(const VjParallelConfig* config) noexcept : config_(config) {}

    [[nodiscard]] explicit operator bool() const noexcept { return config_ != nullptr; }
    [[nodiscard]] size_t thread_count() const noexcept { return config_ ? config_->num_threads : 0; }
    [[nodiscard]] size_t min_chunk_size() const noexcept {
        return config_ ? config_->min_chunk_size : 0;
    }
    [[nodiscard]] size_t max_chunk_size() const noexcept {
        return config_ ? config_->max_chunk_size : 0;
    }
    [[nodiscard]] bool work_stealing() const noexcept {
        return config_ && config_->work_stealing;
    }
    [[nodiscard]] bool affinity() const noexcept { return config_ && config_->use_affinity; }
    [[nodiscard]] const VjParallelConfig* raw() const noexcept { return config_; }

   private:
    const VjParallelConfig* config_;
};

class PipelineView {
   public:
    explicit PipelineView(const VjPipeline* pipeline) noexcept : pipeline_(pipeline) {}

    [[nodiscard]] explicit operator bool() const noexcept { return pipeline_ != nullptr; }
    [[nodiscard]] size_t stage_count() const noexcept {
        return pipeline_ ? pipeline_->stage_count : 0;
    }
    [[nodiscard]] size_t capacity() const noexcept { return pipeline_ ? pipeline_->capacity : 0; }
    [[nodiscard]] const VjPipelineStage* stages() const noexcept {
        return pipeline_ ? pipeline_->stages : nullptr;
    }
    [[nodiscard]] const VjPipeline* raw() const noexcept { return pipeline_; }

   private:
    const VjPipeline* pipeline_;
};

class ParallelArrayView {
   public:
    explicit ParallelArrayView(const VjParallelArray* array) noexcept : array_(array) {}

    [[nodiscard]] explicit operator bool() const noexcept { return array_ != nullptr; }
    [[nodiscard]] size_t count() const noexcept { return array_ ? array_->count : 0; }
    [[nodiscard]] size_t element_size() const noexcept {
        return array_ ? array_->element_size : 0;
    }
    [[nodiscard]] size_t byte_size() const noexcept {
        if (!array_ || array_->element_size == 0 ||
            array_->count > std::numeric_limits<size_t>::max() / array_->element_size) {
            return 0;
        }
        return array_->count * array_->element_size;
    }
    [[nodiscard]] bool owns_data() const noexcept { return array_ && array_->owned; }
    [[nodiscard]] const void* raw_data() const noexcept {
        return array_ ? array_->data : nullptr;
    }
    [[nodiscard]] std::span<const std::byte> bytes() const noexcept {
        return std::span<const std::byte>(static_cast<const std::byte*>(raw_data()), byte_size());
    }

    template <typename T>
    [[nodiscard]] std::span<const T> values() const noexcept {
        if (!array_ || array_->element_size != sizeof(T) || array_->data == nullptr) return {};
        return std::span<const T>(static_cast<const T*>(array_->data), array_->count);
    }

    [[nodiscard]] const VjParallelArray* raw() const noexcept { return array_; }

   private:
    const VjParallelArray* array_;
};

class ParallelArrayGuard {
   public:
    explicit ParallelArrayGuard(VjParallelArray* array = nullptr) noexcept : array_(array) {}
    ~ParallelArrayGuard() noexcept { reset(); }

    ParallelArrayGuard(const ParallelArrayGuard&) = delete;
    ParallelArrayGuard& operator=(const ParallelArrayGuard&) = delete;
    ParallelArrayGuard(ParallelArrayGuard&& other) noexcept : array_(other.release()) {}
    ParallelArrayGuard& operator=(ParallelArrayGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return array_ != nullptr; }
    [[nodiscard]] ParallelArrayView view() const noexcept { return ParallelArrayView(array_); }
    [[nodiscard]] VjParallelArray* raw() const noexcept { return array_; }
    [[nodiscard]] VjParallelArray* release() noexcept {
        VjParallelArray* result = array_;
        array_ = nullptr;
        return result;
    }
    void reset(VjParallelArray* array = nullptr) noexcept {
        if (array_) vj_parray_destroy(array_);
        array_ = array;
    }

   private:
    VjParallelArray* array_;
};

class ParallelContextGuard {
   public:
    explicit ParallelContextGuard(VjParallelContext* context = nullptr) noexcept
        : context_(context) {}
    ~ParallelContextGuard() noexcept { reset(); }

    ParallelContextGuard(const ParallelContextGuard&) = delete;
    ParallelContextGuard& operator=(const ParallelContextGuard&) = delete;
    ParallelContextGuard(ParallelContextGuard&& other) noexcept : context_(other.release()) {}
    ParallelContextGuard& operator=(ParallelContextGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] VjParallelContext* raw() const noexcept { return context_; }
    [[nodiscard]] ParallelConfigView config() const noexcept {
        return context_ ? ParallelConfigView(&context_->config) : ParallelConfigView(nullptr);
    }
    [[nodiscard]] VjParallelContext* release() noexcept {
        VjParallelContext* result = context_;
        context_ = nullptr;
        return result;
    }
    void reset(VjParallelContext* context = nullptr) noexcept {
        if (context_) vj_parallel_destroy(context_);
        context_ = context;
    }

   private:
    VjParallelContext* context_;
};

/** Synchronous typed overloads for the most common parallel operations. */
[[nodiscard]] inline bool parallel_map(VjParallelContext* context,
                                       const VjParallelArray* input,
                                       VjParallelArray* output,
                                       const ParallelMapCallback& callback) {
    return callback ? vj_parallel_map(context, input, output, callback.c_function(),
                                       callback.user_data())
                    : false;
}

[[nodiscard]] inline VjParallelArray* parallel_filter(VjParallelContext* context,
                                                      const VjParallelArray* input,
                                                      const ParallelFilterCallback& callback) {
    return callback ? vj_parallel_filter(context, input, callback.c_function(), callback.user_data())
                    : nullptr;
}

static_assert(!std::is_copy_constructible_v<ParallelContextGuard>);
static_assert(std::is_move_constructible_v<ParallelContextGuard>);
static_assert(std::is_trivially_copyable_v<ParallelArrayView>);
static_assert(!std::is_copy_constructible_v<ParallelArrayGuard>);
static_assert(std::is_move_constructible_v<ParallelArrayGuard>);

}  // namespace vj
