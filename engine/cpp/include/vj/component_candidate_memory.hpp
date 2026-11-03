#ifndef VJ_CPP_COMPONENT_CANDIDATE_MEMORY_HPP
#define VJ_CPP_COMPONENT_CANDIDATE_MEMORY_HPP

#include <atomic>
#include <cstddef>
#include <memory_resource>
#include <new>
#include <utility>

namespace vj::engine::cpp {

// Accounts requested bytes for allocations routed through this resource and
// external resource reservations explicitly held by the generation. Allocator
// overhead and unregistered platform allocations are not included.
class ComponentCandidateMemory final : public std::pmr::memory_resource {
public:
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
    };

    class LimitExceeded final : public std::bad_alloc {
    public:
        [[nodiscard]] const char* what() const noexcept override {
            return "candidate allocation budget exceeded";
        }
    };

    explicit ComponentCandidateMemory(std::size_t limit,
        std::pmr::memory_resource* upstream = std::pmr::new_delete_resource()) noexcept
        : limit_(limit), upstream_(upstream ? upstream : std::pmr::new_delete_resource()) {}
    [[nodiscard]] std::size_t reserved_bytes() const noexcept { return reserved_.load(std::memory_order_acquire); }
    [[nodiscard]] std::size_t peak_reserved_bytes() const noexcept { return peak_.load(std::memory_order_acquire); }
    // Charge an OS/platform resource that the memory_resource cannot allocate
    // itself (for example a pthread stack) against the same candidate quota.
    // The caller must keep the returned lease alive for the external resource.
    [[nodiscard]] ExternalReservation reserve_external(std::size_t bytes) {
        reserve(bytes);
        return ExternalReservation{this, bytes};
    }

private:
    void reserve(std::size_t bytes) {
        auto current=reserved_.load(std::memory_order_relaxed);
        for (;;) {
            if(bytes>limit_ || current>limit_-bytes)throw LimitExceeded{};
            if(reserved_.compare_exchange_weak(current,current+bytes,
                    std::memory_order_acq_rel,std::memory_order_relaxed))break;
        }
        const auto total=current+bytes;
        auto peak=peak_.load(std::memory_order_relaxed);
        while(peak<total && !peak_.compare_exchange_weak(peak,total,
                std::memory_order_relaxed,std::memory_order_relaxed)) {}
    }
    void release_external(std::size_t bytes) noexcept {
        reserved_.fetch_sub(bytes,std::memory_order_release);
    }
    void* do_allocate(std::size_t bytes, std::size_t alignment) override {
        reserve(bytes);
        try { return upstream_->allocate(bytes,alignment); }
        catch (...) { reserved_.fetch_sub(bytes,std::memory_order_release); throw; }
    }
    void do_deallocate(void* pointer, std::size_t bytes, std::size_t alignment) override {
        upstream_->deallocate(pointer,bytes,alignment);
        reserved_.fetch_sub(bytes,std::memory_order_release);
    }
    [[nodiscard]] bool do_is_equal(const std::pmr::memory_resource& other) const noexcept override {
        return this==&other;
    }
    const std::size_t limit_;
    std::pmr::memory_resource* const upstream_;
    std::atomic<std::size_t> reserved_{0};
    std::atomic<std::size_t> peak_{0};
};

} // namespace vj::engine::cpp
#endif
