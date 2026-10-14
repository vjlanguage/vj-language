/**
 * @file vm_view.hpp
 * @brief Phase 8 C++20 wrappers for the VJ virtual machine.
 *
 * Provides:
 *  - VmStatsView  — non-owning view over VjVMStats
 *  - VmGuard      — RAII owner of heap-allocated VjVM*
 *
 * All wrappers are thin (zero overhead) and header-only.
 * Memory ownership: only VmGuard owns; VmStatsView holds a copy of stats.
 *
 * Usage:
 *   vj::VmGuard vm{vj_vm_create()};
 *   if (vm) {
 *       vj_vm_register_stdlib(vm.raw());
 *       auto r = vj::VmResultView{vj_vm_load_file(vm.raw(), "app.vj")};
 *       if (r.is_ok()) { auto res = vm.run(); }
 *   }
 */

#pragma once
#ifndef VJ_VM_VIEW_HPP
#define VJ_VM_VIEW_HPP

#include "vj/vm.hpp"
#include "vj/vm_result.hpp"  // VmResultView from Phase 7
#include "vj/value.hpp"
#include "vj/runtime/ownership.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace vj {

// ============================================================================
// VmStatsView — non-owning snapshot of VjVMStats
// ============================================================================

/// Holds a copy of VjVMStats (small POD — cheap to copy).
class VmStatsView {
   public:
    explicit VmStatsView(const VjVMStats& s) noexcept : stats_(s) {}

    std::size_t instructions_executed() const noexcept {
        return stats_.instructions_executed;
    }
    std::size_t bytes_allocated() const noexcept {
        return stats_.bytes_allocated;
    }
    std::size_t gc_collections() const noexcept {
        return stats_.gc_collections;
    }
    std::size_t max_stack_depth() const noexcept {
        return stats_.max_stack_depth;
    }
    std::size_t max_call_depth() const noexcept {
        return stats_.max_call_depth;
    }
    std::size_t modules_loaded() const noexcept {
        return stats_.modules_loaded;
    }
    std::size_t globals_defined() const noexcept {
        return stats_.globals_defined;
    }
    std::size_t natives_registered() const noexcept {
        return stats_.natives_registered;
    }

    const VjVMStats& raw() const noexcept {
        return stats_;
    }

   private:
    VjVMStats stats_;
};

// ============================================================================
// VmGuard — RAII owner of VjVM*
// ============================================================================

/// RAII wrapper that owns a heap-allocated VjVM*.
/// Move-only. On destruction calls vj_vm_destroy().
///
/// Construction:
///   vj::VmGuard vm{vj_vm_create()};
///   vj::VmGuard vm{vj_vm_create_with_config(&cfg)};
class VmGuard {
   public:
    static_assert(runtime::ownership::VmHandleOwnership::standalone_vm ==
                  runtime::ownership::HandleTransfer::MoveOnly);

    explicit VmGuard(VjVM* vm = nullptr) noexcept : vm_(vm) {}

    ~VmGuard() noexcept {
        if (vm_) {
            vj_vm_destroy(vm_);
        }
    }

    // Move-only
    VmGuard(VmGuard&& other) noexcept : vm_(other.vm_) {
        other.vm_ = nullptr;
    }
    VmGuard& operator=(VmGuard&& other) noexcept {
        if (this != &other) {
            if (vm_) {
                vj_vm_destroy(vm_);
            }
            vm_ = other.vm_;
            other.vm_ = nullptr;
        }
        return *this;
    }
    VmGuard(const VmGuard&) = delete;
    VmGuard& operator=(const VmGuard&) = delete;

    explicit operator bool() const noexcept {
        return vm_ != nullptr;
    }

    VjVM* raw() const noexcept {
        return vm_;
    }

    // ---- Execution ----

    /// Run the currently loaded module.
    VmResultView run() noexcept {
        assert(vm_);
        return VmResultView{vj_vm_run(vm_)};
    }

    /// Execute a single instruction step.
    VmResultView step() noexcept {
        assert(vm_);
        return VmResultView{vj_vm_step(vm_)};
    }

    /// Reset VM state.
    void reset() noexcept {
        if (vm_) {
            vj_vm_reset(vm_);
        }
    }

    // ---- Module loading ----

    VmResultView load_file(const char* filename) noexcept {
        assert(vm_ && filename);
        return VmResultView{vj_vm_load_file(vm_, filename)};
    }

    VmResultView load_bytes(const std::uint8_t* data, std::size_t size) noexcept {
        assert(vm_ && data);
        return VmResultView{vj_vm_load_bytes(vm_, data, size)};
    }

    // ---- Globals ----

    bool define_global(const char* name, VjValue value) noexcept {
        return (vm_ != nullptr) && vj_vm_define_global(vm_, name, value);
    }

    std::optional<VjValue> get_global(const char* name) noexcept {
        VjValue val;
        if (vm_ && vj_vm_get_global(vm_, name, &val)) {
            return val;
        }
        return std::nullopt;
    }

    bool set_global(const char* name, VjValue value) noexcept {
        return (vm_ != nullptr) && vj_vm_set_global(vm_, name, value);
    }

    // ---- Natives ----

    bool register_native(const char* name, VjNativeFn* fn, int arity) noexcept {
        return (vm_ != nullptr) && vj_vm_register_native(vm_, name, fn, arity);
    }

    bool register_stdlib() noexcept {
        return (vm_ != nullptr) && vj_vm_register_stdlib(vm_);
    }

    // ---- Error query ----

    VmResultView last_error() const noexcept {
        assert(vm_);
        return VmResultView{vj_vm_get_error(vm_)};
    }

    std::string_view error_message() const noexcept {
        if (!vm_) {
            return {};
        }
        const char* msg = vj_vm_get_error_message(vm_);
        return msg ? std::string_view{msg} : std::string_view{};
    }

    void clear_error() noexcept {
        if (vm_) {
            vj_vm_clear_error(vm_);
        }
    }

    // ---- Stack ----

    bool push(VjValue value) noexcept {
        return (vm_ != nullptr) && vj_vm_push(vm_, value);
    }

    std::optional<VjValue> pop() noexcept {
        if (!vm_) {
            return std::nullopt;
        }
        return vj_vm_pop(vm_);
    }

    std::optional<VjValue> peek(std::size_t distance = 0) noexcept {
        if (!vm_) {
            return std::nullopt;
        }
        return vj_vm_peek(vm_, distance);
    }

    // ---- GC ----

    void collect_garbage() noexcept {
        if (vm_) {
            vj_vm_collect_garbage(vm_);
        }
    }
    void gc_enable(bool enabled) noexcept {
        if (vm_) {
            vj_vm_gc_enable(vm_, enabled);
        }
    }

    // ---- Debug ----

    void enable_tracing(bool enabled) noexcept {
        if (vm_) {
            vj_vm_enable_tracing(vm_, enabled);
        }
    }

    /// Get a snapshot of VM statistics.
    VmStatsView stats() const noexcept {
        assert(vm_);
        VjVMStats s{};
        vj_vm_get_stats(vm_, &s);
        return VmStatsView{s};
    }

    // ---- Ownership transfer ----

    /// Release ownership. Caller must call vj_vm_destroy().
    [[nodiscard]] VjVM* release() noexcept {
        VjVM* tmp = vm_;
        vm_ = nullptr;
        return tmp;
    }

   private:
    VjVM* vm_;
};

}  // namespace vj

#endif  // VJ_VM_VIEW_HPP
