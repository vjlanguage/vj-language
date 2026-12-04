#ifndef VJ_CPP_COMPONENT_CANDIDATE_MEMORY_HPP
#define VJ_CPP_COMPONENT_CANDIDATE_MEMORY_HPP

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <condition_variable>
#include <limits>
#include <memory>
#include <memory_resource>
#include <mutex>
#include <new>
#include <shared_mutex>
#include <thread>
#include <type_traits>
#include <unordered_map>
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
        std::mutex admission_mutex;
        std::condition_variable optional_released;
        std::size_t optional_reserved = 0;
        std::size_t core_waiters = 0;
        std::unordered_map<std::thread::id, std::size_t> optional_by_thread;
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
        bool optional_ = false;
        std::thread::id optional_thread_{};
        ExternalReservation(ComponentCandidateMemory* owner, std::size_t bytes,
            bool optional = false, std::thread::id optional_thread = {}) noexcept
            : owner_(owner), bytes_(bytes), optional_(optional),
              optional_thread_(optional_thread) {}
    public:
        ExternalReservation() noexcept = default;
        ExternalReservation(const ExternalReservation&) = delete;
        ExternalReservation& operator=(const ExternalReservation&) = delete;
        ExternalReservation(ExternalReservation&& other) noexcept
            : owner_(std::exchange(other.owner_, nullptr)),
              bytes_(std::exchange(other.bytes_, 0)),
              optional_(std::exchange(other.optional_, false)),
              optional_thread_(std::exchange(other.optional_thread_, std::thread::id{})) {}
        ExternalReservation& operator=(ExternalReservation&& other) noexcept {
            if (this == &other) return *this;
            reset();
            owner_ = std::exchange(other.owner_, nullptr);
            bytes_ = std::exchange(other.bytes_, 0);
            optional_ = std::exchange(other.optional_, false);
            optional_thread_ = std::exchange(other.optional_thread_, std::thread::id{});
            return *this;
        }
        ~ExternalReservation() { reset(); }
        void reset() noexcept {
            if (!owner_) return;
            if (bytes_ != 0) owner_->release_external(bytes_, optional_, optional_thread_);
            owner_ = nullptr;
            bytes_ = 0;
            optional_ = false;
            optional_thread_ = {};
        }
        [[nodiscard]] std::size_t bytes() const noexcept { return bytes_; }
        void resize(std::size_t bytes) {
            if (!owner_) return;
            owner_->resize_external(bytes_, bytes, optional_, optional_thread_);
            bytes_ = bytes;
        }
    };

    class LimitExceeded final : public std::bad_alloc {
        std::size_t requested_bytes_;
        std::size_t reserved_bytes_;
        std::size_t owner_reserved_bytes_;
        std::size_t limit_bytes_;
        std::uint32_t function_index_ = UINT32_MAX;
    public:
        LimitExceeded(std::size_t requested_bytes,std::size_t reserved_bytes,
            std::size_t owner_reserved_bytes,std::size_t limit_bytes) noexcept
            :requested_bytes_(requested_bytes),reserved_bytes_(reserved_bytes),
             owner_reserved_bytes_(owner_reserved_bytes),limit_bytes_(limit_bytes){}
        [[nodiscard]] const char* what() const noexcept override {
            return "candidate allocation budget exceeded";
        }
        [[nodiscard]] std::size_t requested_bytes() const noexcept { return requested_bytes_; }
        [[nodiscard]] std::size_t reserved_bytes() const noexcept { return reserved_bytes_; }
        [[nodiscard]] std::size_t owner_reserved_bytes() const noexcept { return owner_reserved_bytes_; }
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
    [[nodiscard]] static std::shared_ptr<ComponentCandidateMemory> create_transferable_child_owner(
        const std::shared_ptr<ComponentCandidateMemory>& parent);

    [[nodiscard]] bool transfer_budget_to(const std::shared_ptr<ComponentCandidateMemory>& target) {
        if (!transferable_ || !target || target.get()==this || target->transferable_ ||
            owner_optional_reserved_.load(std::memory_order_acquire)!=0) return false;
        std::unique_lock guard(owner_budget_mutex_);
        if (owner_optional_reserved_.load(std::memory_order_acquire)!=0) return false;
        if (budget_transferred_) return transferred_target_==target;
        if (budget_==target->budget_) return false;
        auto old_budget=budget_;
        std::unique_lock admission(old_budget->admission_mutex);
        const auto amount=owner_reserved_.load(std::memory_order_acquire);
        auto current=target->budget_->reserved.load(std::memory_order_relaxed);
        for (;;) {
            if (amount>target->limit_ || current>target->limit_-amount) return false;
            if (target->budget_->reserved.compare_exchange_weak(current,current+amount,
                    std::memory_order_acq_rel,std::memory_order_relaxed)) break;
        }
        const auto total=current+amount;
        auto peak=target->budget_->peak.load(std::memory_order_relaxed);
        while(peak<total && !target->budget_->peak.compare_exchange_weak(peak,total,
                std::memory_order_relaxed,std::memory_order_relaxed)) {}
        old_budget->reserved.fetch_sub(amount,std::memory_order_release);
        budget_=target->budget_;
        limit_=target->limit_;
        transferred_target_=target;
        budget_transferred_=true;
        owner_budget_epoch_.fetch_add(1,std::memory_order_release);
        admission.unlock();
        old_budget->optional_released.notify_all();
        return true;
    }

    [[nodiscard]] std::shared_ptr<ComponentCandidateMemory> transferred_budget_owner() const {
        if (!transferable_) return {};
        std::shared_lock guard(owner_budget_mutex_);
        return transferred_target_;
    }

    [[nodiscard]] std::size_t limit_bytes() const noexcept {
        std::shared_lock guard(owner_budget_mutex_,std::defer_lock);
        if(transferable_)guard.lock();
        return limit_;
    }
    [[nodiscard]] std::size_t reserved_bytes() const noexcept {
        return owner_reserved_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t peak_reserved_bytes() const noexcept {
        return owner_peak_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t budget_reserved_bytes() const noexcept {
        std::shared_lock guard(owner_budget_mutex_,std::defer_lock);
        if(transferable_)guard.lock();
        return budget_->reserved.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t budget_peak_reserved_bytes() const noexcept {
        std::shared_lock guard(owner_budget_mutex_,std::defer_lock);
        if(transferable_)guard.lock();
        return budget_->peak.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t optional_reserved_bytes() const {
        std::shared_lock owner_guard(owner_budget_mutex_,std::defer_lock);
        if(transferable_)owner_guard.lock();
        std::lock_guard lock(budget_->admission_mutex);
        return budget_->optional_reserved;
    }
    [[nodiscard]] std::size_t core_admission_waiters() const {
        std::shared_lock owner_guard(owner_budget_mutex_,std::defer_lock);
        if(transferable_)owner_guard.lock();
        std::lock_guard lock(budget_->admission_mutex);
        return budget_->core_waiters;
    }

    // Charge an OS/platform resource that the memory_resource cannot allocate
    // itself (for example a pthread stack) against the same candidate quota.
    // The caller must keep the returned lease alive for the external resource.
    [[nodiscard]] ExternalReservation reserve_external(std::size_t bytes) {
        reserve(bytes);
        return ExternalReservation{this, bytes};
    }

    // Temporary native-code emission may be abandoned when checked runtime
    // admission needs the same bounded budget. Core allocations wait only for
    // these scoped scratch leases, then retry once against the unchanged cap.
    [[nodiscard]] ExternalReservation reserve_optional_external(std::size_t bytes) {
        const auto thread = std::this_thread::get_id();
        reserve_optional(bytes, thread);
        return ExternalReservation{this, bytes, true, thread};
    }

    ComponentCandidateMemory(ChildOwnerToken, std::shared_ptr<Budget> budget,
        std::size_t limit, std::pmr::memory_resource* upstream,
        std::shared_ptr<ComponentCandidateMemory> parent, bool transferable = false) noexcept
        : budget_(std::move(budget)), limit_(limit),
          upstream_(upstream ? upstream : std::pmr::new_delete_resource()),
          parent_(std::move(parent)), transferable_(transferable) {}

private:
    bool try_reserve(std::size_t bytes) {
        auto current = budget_->reserved.load(std::memory_order_relaxed);
        for (;;) {
            if (bytes > limit_ || current > limit_ - bytes)
                return false;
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
        return true;
    }

    [[noreturn]] void throw_limit(std::size_t bytes) const {
        throw LimitExceeded(bytes,budget_->reserved.load(std::memory_order_acquire),
            owner_reserved_.load(std::memory_order_acquire),limit_);
    }

    void reserve(std::size_t bytes) {
        if (!transferable_) {
            if (try_reserve(bytes)) return;
            std::unique_lock lock(budget_->admission_mutex);
            const auto current_thread=budget_->optional_by_thread.find(std::this_thread::get_id());
            if (current_thread!=budget_->optional_by_thread.end() && current_thread->second!=0)
                throw_limit(bytes);
            if (budget_->optional_reserved==0) {
                if (try_reserve(bytes)) return;
                throw_limit(bytes);
            }
            ++budget_->core_waiters;
            budget_->optional_released.wait(lock,[&] { return budget_->optional_reserved==0; });
            const bool reserved=try_reserve(bytes);
            --budget_->core_waiters;
            lock.unlock();
            budget_->optional_released.notify_all();
            if (!reserved) throw_limit(bytes);
            return;
        }
        std::shared_lock owner_guard(owner_budget_mutex_);
        for (;;) {
            if (try_reserve(bytes)) return;
            auto observed=budget_;
            const auto epoch=owner_budget_epoch_.load(std::memory_order_acquire);
            std::unique_lock lock(observed->admission_mutex);
            const auto current_thread = observed->optional_by_thread.find(std::this_thread::get_id());
            if (current_thread != observed->optional_by_thread.end() && current_thread->second != 0)
                throw_limit(bytes);
            if (observed->optional_reserved == 0) {
                if (try_reserve(bytes)) return;
                throw_limit(bytes);
            }
            ++observed->core_waiters;
            owner_guard.unlock();
            try {
                observed->optional_released.wait(lock,[&] {
                    return observed->optional_reserved==0 ||
                        owner_budget_epoch_.load(std::memory_order_acquire)!=epoch;
                });
            } catch (...) {
                --observed->core_waiters;
                lock.unlock();
                observed->optional_released.notify_all();
                throw;
            }
            lock.unlock();
            owner_guard.lock();
            lock.lock();
            --observed->core_waiters;
            const bool same_budget=budget_==observed;
            const bool ready=observed->optional_reserved==0;
            const bool reserved=same_budget && ready && try_reserve(bytes);
            lock.unlock();
            observed->optional_released.notify_all();
            if (reserved) return;
            if (same_budget && ready) throw_limit(bytes);
        }
    }

    void reserve_optional(std::size_t bytes, std::thread::id thread) {
        std::shared_lock owner_guard(owner_budget_mutex_,std::defer_lock);
        if(transferable_)owner_guard.lock();
        std::lock_guard lock(budget_->admission_mutex);
        if (budget_->core_waiters != 0) throw_limit(bytes);
        auto [thread_reservation, inserted] = budget_->optional_by_thread.try_emplace(thread, 0);
        if (!try_reserve(bytes)) {
            if (inserted) budget_->optional_by_thread.erase(thread_reservation);
            throw_limit(bytes);
        }
        thread_reservation->second += bytes;
        budget_->optional_reserved += bytes;
        owner_optional_reserved_.fetch_add(bytes,std::memory_order_release);
    }

    void release_external(std::size_t bytes, bool optional = false,
        std::thread::id optional_thread = {}) noexcept {
        std::shared_lock owner_guard(owner_budget_mutex_,std::defer_lock);
        if(transferable_)owner_guard.lock();
        if (optional) {
            std::lock_guard lock(budget_->admission_mutex);
            if (budget_->optional_reserved < bytes) std::terminate();
            const auto thread_reservation = budget_->optional_by_thread.find(optional_thread);
            if (thread_reservation == budget_->optional_by_thread.end() ||
                thread_reservation->second < bytes) std::terminate();
            thread_reservation->second -= bytes;
            if (thread_reservation->second == 0) budget_->optional_by_thread.erase(thread_reservation);
            budget_->optional_reserved -= bytes;
            owner_optional_reserved_.fetch_sub(bytes,std::memory_order_release);
            owner_reserved_.fetch_sub(bytes, std::memory_order_release);
            budget_->reserved.fetch_sub(bytes, std::memory_order_release);
            if (budget_->optional_reserved == 0) budget_->optional_released.notify_all();
            return;
        }
        owner_reserved_.fetch_sub(bytes, std::memory_order_release);
        budget_->reserved.fetch_sub(bytes, std::memory_order_release);
    }

    void resize_external(std::size_t current_bytes, std::size_t new_bytes, bool optional = false,
        std::thread::id optional_thread = {}) {
        if (new_bytes > current_bytes) {
            if (optional) reserve_optional(new_bytes - current_bytes, optional_thread);
            else reserve(new_bytes - current_bytes);
        } else if (new_bytes < current_bytes) {
            release_external(current_bytes - new_bytes, optional);
        }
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
    std::size_t limit_;
    std::pmr::memory_resource* const upstream_;
    std::shared_ptr<ComponentCandidateMemory> parent_;
    const bool transferable_ = false;
    mutable std::shared_mutex owner_budget_mutex_;
    bool budget_transferred_ = false;
    std::shared_ptr<ComponentCandidateMemory> transferred_target_;
    std::atomic<std::uint64_t> owner_budget_epoch_{0};
    std::atomic<std::size_t> owner_optional_reserved_{0};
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
    if (!parent || parent->transferable_) return {};
    return std::allocate_shared<ComponentCandidateMemory>(
        ComponentCandidateOwnerAllocator<ComponentCandidateMemory>{parent},
        ChildOwnerToken{}, parent->budget_, parent->limit_, parent->upstream_, parent);
}

inline std::shared_ptr<ComponentCandidateMemory> ComponentCandidateMemory::create_transferable_child_owner(
    const std::shared_ptr<ComponentCandidateMemory>& parent) {
    if (!parent || parent->transferable_) return {};
    return std::allocate_shared<ComponentCandidateMemory>(
        ComponentCandidateOwnerAllocator<ComponentCandidateMemory>{parent},
        ChildOwnerToken{}, parent->budget_, parent->limit_, parent->upstream_, parent, true);
}

} // namespace vj::engine::cpp
#endif
