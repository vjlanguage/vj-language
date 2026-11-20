#ifndef VJ_CPP_COMPONENT_CANDIDATE_MEMORY_HPP
#define VJ_CPP_COMPONENT_CANDIDATE_MEMORY_HPP

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <memory_resource>
#include <new>
#include <type_traits>
#include <utility>

namespace vj::engine::cpp {

// Accounts requested bytes for allocations routed through this resource and
// external resource reservations explicitly held by the generation. Allocator
// overhead and unregistered platform allocations are not included.
class ComponentCandidateMemory final : public std::pmr::memory_resource {
    struct Budget final {
        explicit Budget(std::size_t limit_bytes) noexcept : limit(limit_bytes) {}
        const std::size_t limit;
        std::atomic<std::size_t> reserved{0};
        std::atomic<std::size_t> peak{0};
    };

public:
    class ChildOwnerToken final {
        friend class ComponentCandidateMemory;
        ChildOwnerToken() noexcept = default;
    public:
        ChildOwnerToken(const ChildOwnerToken&) noexcept = default;
        ChildOwnerToken(ChildOwnerToken&&) noexcept = default;
    };

    class ExternalReservation final {
        friend class ComponentCandidateMemory;
        ComponentCandidateMemory* owner_ = nullptr;
        std::size_t bytes_ = 0;
        ExternalReservation(ComponentCandidateMemory* owner, std::size_t bytes) noexcept
            : owner_(owner), bytes_(bytes) {}
    public:
        ExternalReservation() noexcept = default;
        ExternalReservation(const ExternalReservation&) = delete;
        ExternalReservation& operator=(const ExternalReservation&) = delete;
        ExternalReservation(ExternalReservation&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)),
              bytes_(std::exchange(other.bytes_, 0)) {}
        ExternalReservation& operator=(ExternalReservation&& other) noexcept {
            if (this == &other) return *this;
            reset();
            owner_ = std::exchange(other.owner_, nullptr);
            bytes_ = std::exchange(other.bytes_, 0);
            return *this;
        }
        ~ExternalReservation() { reset(); }
        void reset() noexcept {
            if (!owner_) return;
            owner_->release_external(bytes_);
            owner_ = nullptr;
            bytes_ = 0;
        }
        [[nodiscard]] std::size_t bytes() const noexcept { return bytes_; }
        void resize(std::size_t bytes) {
            if (!owner_) return;
            owner_->resize_external(bytes_, bytes);
            bytes_ = bytes;
        }
    };

    class LimitExceeded final : public std::bad_alloc {
        std::size_t requested_bytes_;
        std::size_t reserved_bytes_;
        std::size_t limit_bytes_;
        std::uint32_t function_index_ = UINT32_MAX;
    public:
        LimitExceeded(std::size_t requested_bytes,std::size_t reserved_bytes,std::size_t limit_bytes) noexcept
            :requested_bytes_(requested_bytes),reserved_bytes_(reserved_bytes),limit_bytes_(limit_bytes){}
        [[nodiscard]] const char* what() const noexcept override {
            return "candidate allocation budget exceeded";
        }
        [[nodiscard]] std::size_t requested_bytes() const noexcept { return requested_bytes_; }
        [[nodiscard]] std::size_t reserved_bytes() const noexcept { return reserved_bytes_; }
        [[nodiscard]] std::size_t limit_bytes() const noexcept { return limit_bytes_; }
        [[nodiscard]] std::uint32_t function_index() const noexcept { return function_index_; }
        void set_function_index(std::uint32_t function_index) noexcept { function_index_ = function_index; }
    };

    explicit ComponentCandidateMemory(std::size_t limit,
        std::pmr::memory_resource* upstream = std::pmr::new_delete_resource())
        : budget_(std::make_shared<Budget>(limit)), limit_(limit),
          upstream_(upstream ? upstream : std::pmr::new_delete_resource()) {}

    [[nodiscard]] static std::shared_ptr<ComponentCandidateMemory> create_child_owner(
        const std::shared_ptr<ComponentCandidateMemory>& parent);

    [[nodiscard]] std::size_t limit_bytes() const noexcept { return limit_; }
    [[nodiscard]] std::size_t reserved_bytes() const noexcept {
        return owner_reserved_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t peak_reserved_bytes() const noexcept {
        return owner_peak_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t budget_reserved_bytes() const noexcept {
        return budget_->reserved.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t budget_peak_reserved_bytes() const noexcept {
        return budget_->peak.load(std::memory_order_acquire);
    }

    // Charge an OS/platform resource that the memory_resource cannot allocate
    // itself (for example a pthread stack) against the same candidate quota.
    // The caller must keep the returned lease alive for the external resource.
    [[nodiscard]] ExternalReservation reserve_external(std::size_t bytes) {
        reserve(bytes);
        return ExternalReservation{this, bytes};
    }

    ComponentCandidateMemory(ChildOwnerToken, std::shared_ptr<Budget> budget,
        std::size_t limit, std::pmr::memory_resource* upstream,
        std::shared_ptr<ComponentCandidateMemory> parent) noexcept
        : budget_(std::move(budget)), limit_(limit),
          upstream_(upstream ? upstream : std::pmr::new_delete_resource()),
          parent_(std::move(parent)) {}

private:
    void reserve(std::size_t bytes) {
        auto current = budget_->reserved.load(std::memory_order_relaxed);
        for (;;) {
            if (bytes > limit_ || current > limit_ - bytes)
                throw LimitExceeded(bytes,current,limit_);
            if (budget_->reserved.compare_exchange_weak(current, current + bytes,
                    std::memory_order_acq_rel, std::memory_order_relaxed)) break;
        }
        const auto total = current + bytes;
        const auto owner_total = owner_reserved_.fetch_add(bytes, std::memory_order_acq_rel) + bytes;
        auto owner_peak = owner_peak_.load(std::memory_order_relaxed);
        while (owner_peak < owner_total && !owner_peak_.compare_exchange_weak(owner_peak, owner_total,
                std::memory_order_relaxed, std::memory_order_relaxed)) {}
        auto peak = budget_->peak.load(std::memory_order_relaxed);
        while (peak < total && !budget_->peak.compare_exchange_weak(peak, total,
                std::memory_order_relaxed, std::memory_order_relaxed)) {}
    }

    void release_external(std::size_t bytes) noexcept {
        owner_reserved_.fetch_sub(bytes, std::memory_order_release);
        budget_->reserved.fetch_sub(bytes, std::memory_order_release);
    }

    void resize_external(std::size_t current_bytes, std::size_t new_bytes) {
        if (new_bytes > current_bytes) reserve(new_bytes - current_bytes);
        else if (new_bytes < current_bytes) release_external(current_bytes - new_bytes);
    }

    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        reserve(bytes);
        try { return upstream_->allocate(bytes, alignment); }
        catch (...) { release_external(bytes); throw; }
    }

    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        upstream_->deallocate(pointer, bytes, alignment);
        release_external(bytes);
    }

    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this == &other;
    }

    std::shared_ptr<Budget> budget_;
    const std::size_t limit_;
    std::pmr::memory_resource* const upstream_;
    std::shared_ptr<ComponentCandidateMemory> parent_;
    std::atomic<std::size_t> owner_reserved_{0};
    std::atomic<std::size_t> owner_peak_{0};
};

template<class T>
class ComponentCandidateOwnerAllocator final {
    template<class> friend class ComponentCandidateOwnerAllocator;
    std::shared_ptr<ComponentCandidateMemory> owner_;
public:
    using value_type = T;
    using is_always_equal = std::false_type;

    explicit ComponentCandidateOwnerAllocator(
        std::shared_ptr<ComponentCandidateMemory> owner) noexcept
        : owner_(std::move(owner)) {}
    template<class U>
    ComponentCandidateOwnerAllocator(const ComponentCandidateOwnerAllocator<U>& other) noexcept
        : owner_(other.owner_) {}

    [[nodiscard]] T* allocate(std::size_t count) {
        if (!owner_) throw std::bad_alloc{};
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T))
            throw std::bad_array_new_length{};
        return static_cast<T*>(owner_->allocate(count * sizeof(T), alignof(T)));
    }
    void deallocate(T* pointer, std::size_t count) noexcept {
        owner_->deallocate(pointer, count * sizeof(T), alignof(T));
    }
    template<class U>
    [[nodiscard]] bool operator==(const ComponentCandidateOwnerAllocator<U>& other) const noexcept {
        return owner_.get() == other.owner_.get();
    }
};

inline std::shared_ptr<ComponentCandidateMemory> ComponentCandidateMemory::create_child_owner(
    const std::shared_ptr<ComponentCandidateMemory>& parent) {
    if (!parent) return {};
    return std::allocate_shared<ComponentCandidateMemory>(
        ComponentCandidateOwnerAllocator<ComponentCandidateMemory>{parent},
        ChildOwnerToken{}, parent->budget_, parent->limit_, parent->upstream_, parent);
}

} // namespace vj::engine::cpp
#endif
