/**
 * @file runtime_view.hpp
 * @brief Phase 8 C++20 wrappers for the VJ runtime.
 *
 * Provides:
 *  - RuntimeStatsView  — non-owning snapshot of VjRuntimeStats
 *  - RuntimeGuard      — RAII owner of heap-allocated VjRuntime*
 *
 * All wrappers are thin (zero overhead) and header-only.
 * Memory ownership: only RuntimeGuard owns; RuntimeStatsView holds a copy.
 *
 * Usage:
 *   vj::RuntimeGuard rt{vj_runtime_init(nullptr)};
 *   if (rt) {
 *       VjVM* vm = rt.get_vm();
 *       auto  stats = rt.stats();
 *   }
 *   // destructor calls vj_runtime_shutdown()
 */

#pragma once
#ifndef VJ_RUNTIME_VIEW_HPP
#define VJ_RUNTIME_VIEW_HPP

#include "vj/runtime.hpp"
#include "vj/runtime/ownership.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace vj {

// ============================================================================
// RuntimeStatsView — snapshot of VjRuntimeStats
// ============================================================================

/// Holds a copy of VjRuntimeStats (small POD — cheap to copy).
class RuntimeStatsView {
   public:
    explicit RuntimeStatsView(const VjRuntimeStats& s) noexcept : stats_(s) {}

    std::uint64_t total_allocations() const noexcept {
        return stats_.total_allocations;
    }
    std::uint64_t total_deallocations() const noexcept {
        return stats_.total_deallocations;
    }
    std::size_t current_memory_usage() const noexcept {
        return stats_.current_memory_usage;
    }
    std::size_t peak_memory_usage() const noexcept {
        return stats_.peak_memory_usage;
    }
    std::uint64_t gc_collections() const noexcept {
        return stats_.gc_collections;
    }
    double total_gc_time_ms() const noexcept {
        return stats_.total_gc_time_ms;
    }

    const VjRuntimeStats& raw() const noexcept {
        return stats_;
    }

   private:
    VjRuntimeStats stats_;
};

// ============================================================================
// RuntimeGuard — RAII owner of VjRuntime*
// ============================================================================

/// RAII wrapper that owns a heap-allocated VjRuntime*.
/// Move-only. On destruction calls vj_runtime_shutdown().
///
/// Construction:
///   vj::RuntimeGuard rt{vj_runtime_init(nullptr)};            // defaults
///   vj::RuntimeGuard rt{vj_runtime_init(&my_config)};         // custom config
class RuntimeGuard {
   public:
    static_assert(runtime::ownership::RuntimeOwnership::runtime_handle ==
                  runtime::ownership::HandleTransfer::MoveOnly);

    explicit RuntimeGuard(VjRuntime* rt = nullptr) noexcept : rt_(rt) {}

    ~RuntimeGuard() noexcept {
        if (rt_) {
            vj_runtime_shutdown(rt_);
        }
    }

    // Move-only
    RuntimeGuard(RuntimeGuard&& other) noexcept : rt_(other.rt_) {
        other.rt_ = nullptr;
    }
    RuntimeGuard& operator=(RuntimeGuard&& other) noexcept {
        if (this != &other) {
            if (rt_) {
                vj_runtime_shutdown(rt_);
            }
            rt_ = other.rt_;
            other.rt_ = nullptr;
        }
        return *this;
    }
    RuntimeGuard(const RuntimeGuard&) = delete;
    RuntimeGuard& operator=(const RuntimeGuard&) = delete;

    explicit operator bool() const noexcept {
        return rt_ != nullptr;
    }

    VjRuntime* raw() const noexcept {
        return rt_;
    }

    // ---- Component accessors ----

    /// Get the VM owned by this runtime (non-owning pointer — do NOT destroy).
    VjVM* get_vm() const noexcept {
        return rt_ ? vj_runtime_get_vm(rt_) : nullptr;
    }

    /// Get the GC owned by this runtime (non-owning pointer — do NOT destroy).
    GC* get_gc() const noexcept {
        return rt_ ? vj_runtime_get_gc(rt_) : nullptr;
    }

    // ---- State ----

    bool is_initialized() const noexcept {
        return (rt_ != nullptr) && vj_runtime_is_initialized(rt_);
    }

    /// Get runtime version string.
    static std::string_view version() noexcept {
        const char* v = vj_runtime_version();
        return v ? std::string_view{v} : std::string_view{};
    }

    // ---- Statistics ----

    /// Get a snapshot of runtime statistics.
    RuntimeStatsView stats() const noexcept {
        assert(rt_);
        VjRuntimeStats s{};
        vj_runtime_get_stats(rt_, &s);
        return RuntimeStatsView{s};
    }

    // ---- Ownership transfer ----

    /// Release ownership. Caller must call vj_runtime_shutdown().
    [[nodiscard]] VjRuntime* release() noexcept {
        VjRuntime* tmp = rt_;
        rt_ = nullptr;
        return tmp;
    }

   private:
    VjRuntime* rt_;
};

}  // namespace vj

#endif  // VJ_RUNTIME_VIEW_HPP
