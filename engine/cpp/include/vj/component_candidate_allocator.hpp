#pragma once

#include "vj/component_candidate_memory.hpp"
#include <limits>
#include <functional>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <atomic>
#include <cstdio>
#ifdef __APPLE__
#include <cstdlib>
#include <execinfo.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

namespace vj::engine::cpp {
struct ValueRange;
inline std::atomic<void*> diagnostic_value_ranges[128]{};

// A container retains its accounting resource even if it outlives the task
// that created it. Cross-generation copies must specify their destination.
template<class T>
class ComponentCandidateAllocator {
    template<class> friend class ComponentCandidateAllocator;
    std::shared_ptr<ComponentCandidateMemory> memory_;
public:
    using value_type = T;
    using propagate_on_container_move_assignment = std::true_type;
    using propagate_on_container_swap = std::true_type;
    using propagate_on_container_copy_assignment = std::false_type;
    using is_always_equal = std::false_type;

    ComponentCandidateAllocator() noexcept = default;
    explicit ComponentCandidateAllocator(std::shared_ptr<ComponentCandidateMemory> memory) noexcept
        : memory_(std::move(memory)) {}
    template<class U>
    ComponentCandidateAllocator(const ComponentCandidateAllocator<U>& other) noexcept : memory_(other.memory_) {}

    [[nodiscard]] T* allocate(std::size_t count) {
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) throw std::bad_array_new_length{};
#ifdef __APPLE__
        if constexpr (std::is_same_v<T, ValueRange>) {
            if (std::getenv("VJ_FRAME_PAGE_TRACE")) {
                const auto page = static_cast<std::size_t>(::getpagesize());
                const auto bytes = (count * sizeof(T) + page - 1) / page * page;
                auto* mapping = ::mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
                if (mapping == MAP_FAILED) throw std::bad_alloc{};
                return static_cast<T*>(mapping);
            }
        }
#endif
        if (memory_) return static_cast<T*>(memory_->allocate(count * sizeof(T), alignof(T)));
        return std::allocator<T>{}.allocate(count);
    }
    void deallocate(T* pointer, std::size_t count) noexcept {
#ifdef __APPLE__
        if constexpr (std::is_same_v<T, ValueRange>) {
            for (auto& range : diagnostic_value_ranges) {
                if (range.load(std::memory_order_acquire) == pointer) {
                    std::fprintf(stderr, "literal-range-deallocated pointer=%p count=%zu owner=%p\n",
                        static_cast<void*>(pointer), count, static_cast<void*>(memory_.get()));
                    void* stack[32];
                    const int depth = ::backtrace(stack, 32);
                    ::backtrace_symbols_fd(stack, depth, STDERR_FILENO);
                    range.store(nullptr, std::memory_order_release);
                }
            }
            if (std::getenv("VJ_FRAME_PAGE_TRACE")) {
                const auto page = static_cast<std::size_t>(::getpagesize());
                const auto bytes = (count * sizeof(T) + page - 1) / page * page;
                ::munmap(pointer, bytes);
                return;
            }
        }
#endif
        if (memory_) memory_->deallocate(pointer, count * sizeof(T), alignof(T));
        else std::allocator<T>{}.deallocate(pointer, count);
    }
    [[nodiscard]] ComponentCandidateAllocator select_on_container_copy_construction() const noexcept { return *this; }
    [[nodiscard]] const std::shared_ptr<ComponentCandidateMemory>& memory() const noexcept { return memory_; }

    template<class U>
    [[nodiscard]] bool operator==(const ComponentCandidateAllocator<U>& other) const noexcept {
        return memory_.get() == other.memory_.get();
    }
};

using ComponentCandidateString = std::basic_string<char, std::char_traits<char>,
    ComponentCandidateAllocator<char>>;

template<class T, class... Args>
[[nodiscard]] std::shared_ptr<T> component_candidate_make_shared(
    const std::shared_ptr<ComponentCandidateMemory>& memory, Args&&... args) {
    return std::allocate_shared<T>(ComponentCandidateAllocator<T>{memory},
        std::forward<Args>(args)...);
}

// Allocator-aware type erasure for generation-retained callables. C++20
// std::function does not expose an allocator for its potentially heap-backed
// target; storing the erased target as an explicit shared owner keeps both its
// payload and control block inside the candidate's memory budget.
template<class Signature>
class ComponentCandidateFunction;

template<class Result, class... Args>
class ComponentCandidateFunction<Result(Args...)> final {
    struct Interface {
        virtual ~Interface() = default;
        virtual Result invoke(Args... args) const = 0;
    };
    template<class Callable>
    struct Model final : Interface {
        mutable Callable callable;
        template<class Value>
        explicit Model(Value&& value) : callable(std::forward<Value>(value)) {}
        Result invoke(Args... args) const override {
            if constexpr (std::is_void_v<Result>)
                std::invoke(callable, std::forward<Args>(args)...);
            else
                return std::invoke(callable, std::forward<Args>(args)...);
        }
    };
    std::shared_ptr<const Interface> target_;
public:
    ComponentCandidateFunction() = default;
    template<class Callable>
        requires (!std::is_same_v<std::remove_cvref_t<Callable>, ComponentCandidateFunction>)
    ComponentCandidateFunction(Callable&& callable)
        : ComponentCandidateFunction(std::shared_ptr<ComponentCandidateMemory>{},
            std::forward<Callable>(callable)) {}
    template<class Callable>
    ComponentCandidateFunction(std::shared_ptr<ComponentCandidateMemory> memory,
        Callable&& callable) {
        using Stored = std::decay_t<Callable>;
        std::shared_ptr<Model<Stored>> model;
        if (memory)
            model = component_candidate_make_shared<Model<Stored>>(memory,
                std::forward<Callable>(callable));
        else
            model = std::make_shared<Model<Stored>>(std::forward<Callable>(callable));
        target_ = std::move(model);
    }
    [[nodiscard]] explicit operator bool() const noexcept { return static_cast<bool>(target_); }
    Result operator()(Args... args) const {
        if (!target_) throw std::bad_function_call{};
        if constexpr (std::is_void_v<Result>)
            target_->invoke(std::forward<Args>(args)...);
        else
            return target_->invoke(std::forward<Args>(args)...);
    }
};

} // namespace vj::engine::cpp
