#pragma once

#include "vj/component_candidate_memory.hpp"

#include <asmjit/core.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <utility>

namespace vj::engine::cpp {

class CandidateCodeHolder final {
public:
    enum class AllocationFailure : std::uint8_t {
        None,
        CandidateQuota,
        SystemAllocator,
        RequestOverflow,
        Reservation
    };

private:
    struct alignas(std::max_align_t) AllocationLease {
        ComponentCandidateMemory::ExternalReservation reservation;
    };

    struct AllocatorContext {
        std::shared_ptr<ComponentCandidateMemory> memory;
        std::atomic<AllocationFailure> failure{AllocationFailure::None};
        std::atomic<std::size_t> failed_bytes{0};

        void record_failure(AllocationFailure value, std::size_t bytes) noexcept {
            auto expected = AllocationFailure::None;
            if (failure.compare_exchange_strong(expected, value,
                    std::memory_order_acq_rel, std::memory_order_relaxed))
                failed_bytes.store(bytes, std::memory_order_release);
        }
    };

    static void* allocate(void* opaque, std::size_t bytes) noexcept {
        auto& context = *static_cast<AllocatorContext*>(opaque);
        if (!context.memory) {
            void* storage = std::malloc(bytes);
            if (!storage) context.record_failure(AllocationFailure::SystemAllocator, bytes);
            return storage;
        }
        if (bytes > std::numeric_limits<std::size_t>::max() - sizeof(AllocationLease)) {
            context.record_failure(AllocationFailure::RequestOverflow, bytes);
            return nullptr;
        }
        const auto total = sizeof(AllocationLease) + bytes;
        try {
            auto reservation = context.memory->reserve_optional_external(total);
            void* storage = std::malloc(total);
            if (!storage) {
                context.record_failure(AllocationFailure::SystemAllocator, total);
                return nullptr;
            }
            auto* lease = new (storage) AllocationLease{std::move(reservation)};
            return lease + 1;
        } catch (const ComponentCandidateMemory::LimitExceeded&) {
            context.record_failure(AllocationFailure::CandidateQuota, total);
            return nullptr;
        } catch (...) {
            context.record_failure(AllocationFailure::Reservation, total);
            return nullptr;
        }
    }

    static void release(void* opaque, void* pointer) noexcept {
        auto& context = *static_cast<AllocatorContext*>(opaque);
        if (!context.memory) {
            std::free(pointer);
            return;
        }
        auto* lease = static_cast<AllocationLease*>(pointer) - 1;
        lease->~AllocationLease();
        std::free(lease);
    }

    static void* reallocate(void* opaque, void* pointer, std::size_t old_bytes,
                            std::size_t new_bytes) noexcept {
        auto& context = *static_cast<AllocatorContext*>(opaque);
        if (!context.memory) return std::realloc(pointer, new_bytes);
        if (!pointer) return allocate(opaque, new_bytes);
        void* replacement = allocate(opaque, new_bytes);
        if (!replacement) return nullptr;
        std::memcpy(replacement, pointer, old_bytes < new_bytes ? old_bytes : new_bytes);
        release(opaque, pointer);
        return replacement;
    }

    AllocatorContext allocator_;
    asmjit::CodeHolder code_;

public:
    explicit CandidateCodeHolder(std::shared_ptr<ComponentCandidateMemory> memory)
        : allocator_{std::move(memory)} {
        static_assert(sizeof(AllocationLease) % alignof(std::max_align_t) == 0);
        code_.arena().set_allocator(&allocator_, allocate, reallocate, release);
    }

    [[nodiscard]] asmjit::CodeHolder& get() noexcept { return code_; }
    [[nodiscard]] const asmjit::CodeHolder& get() const noexcept { return code_; }
    [[nodiscard]] AllocationFailure allocation_failure() const noexcept {
        return allocator_.failure.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::size_t failed_allocation_bytes() const noexcept {
        return allocator_.failed_bytes.load(std::memory_order_acquire);
    }
};

} // namespace vj::engine::cpp
