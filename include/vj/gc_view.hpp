/**
 * @file gc_view.hpp
 * @brief Phase 8 C++20 wrappers for the VJ garbage collector.
 *
 * Provides:
 *  - GcTypeEnum     — strongly-typed enum for GCType
 *  - GcPhaseEnum    — strongly-typed enum for GCPhase
 *  - GcStatsView    — non-owning view over const GCStats&
 *  - GcGuard        — RAII owner of heap-allocated GC*
 *
 * All wrappers are thin (zero overhead) and header-only.
 * Memory ownership: only GcGuard owns; others borrow.
 *
 * Usage:
 *   vj::GcGuard gc{gc_create_default()};
 *   vj::GcStatsView stats = gc.stats();
 *   std::cout << stats.live_objects();
 */

#pragma once
#ifndef VJ_GC_VIEW_HPP
#define VJ_GC_VIEW_HPP

#include "vj/gc.hpp"
#include "vj/runtime/ownership.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace vj {

// ============================================================================
// GcTypeEnum — strongly-typed GC object type
// ============================================================================

enum class GcTypeEnum : int {
    String = GC_TYPE_STRING,
    Array = GC_TYPE_ARRAY,
    Object = GC_TYPE_OBJECT,
    Function = GC_TYPE_FUNCTION,
    Upvalue = GC_TYPE_UPVALUE,
    Class = GC_TYPE_CLASS,
    Instance = GC_TYPE_INSTANCE,
    Map = GC_TYPE_MAP,
    Native = GC_TYPE_NATIVE,
    Count = GC_TYPE_COUNT,
};

/// Convert GcTypeEnum to a C string name.
inline const char* gc_type_name(GcTypeEnum t) noexcept {
    switch (t) {
        case GcTypeEnum::String:
            return "string";
        case GcTypeEnum::Array:
            return "array";
        case GcTypeEnum::Object:
            return "object";
        case GcTypeEnum::Function:
            return "function";
        case GcTypeEnum::Upvalue:
            return "upvalue";
        case GcTypeEnum::Class:
            return "class";
        case GcTypeEnum::Instance:
            return "instance";
        case GcTypeEnum::Map:
            return "map";
        case GcTypeEnum::Native:
            return "native";
        default:
            return "unknown";
    }
}

// ============================================================================
// GcPhaseEnum — strongly-typed incremental GC phase
// ============================================================================

enum class GcPhaseEnum : int {
    Idle = GC_PHASE_IDLE,
    MarkRoots = GC_PHASE_MARK_ROOTS,
    Mark = GC_PHASE_MARK,
    Sweep = GC_PHASE_SWEEP,
    Finalize = GC_PHASE_FINALIZE,
};

/// Convert GcPhaseEnum to a C string name (delegates to C API).
inline std::string_view gc_phase_name_sv(GcPhaseEnum p) noexcept {
    const char* n = gc_phase_name(static_cast<GCPhase>(p));
    return n ? std::string_view{n} : std::string_view{"unknown"};
}

// ============================================================================
// GcStatsView — non-owning read-only view of GCStats
// ============================================================================

/// Non-owning, read-only view over a GCStats value.
/// Holds a copy (GCStats is a small POD — safe to copy).
class GcStatsView {
   public:
    explicit GcStatsView(const GCStats& s) noexcept : stats_(s) {}

    std::size_t total_allocated() const noexcept {
        return stats_.total_allocated;
    }
    std::size_t total_freed() const noexcept {
        return stats_.total_freed;
    }
    std::size_t current_heap_size() const noexcept {
        return stats_.current_heap_size;
    }
    std::size_t peak_heap_size() const noexcept {
        return stats_.peak_heap_size;
    }
    std::size_t gc_count() const noexcept {
        return stats_.gc_count;
    }
    std::size_t objects_allocated() const noexcept {
        return stats_.objects_allocated;
    }
    std::size_t objects_freed() const noexcept {
        return stats_.objects_freed;
    }
    std::size_t live_objects() const noexcept {
        return stats_.live_objects;
    }
    std::uint64_t total_gc_time_us() const noexcept {
        return stats_.total_gc_time_us;
    }
    std::uint64_t last_gc_time_us() const noexcept {
        return stats_.last_gc_time_us;
    }

    // Incremental stats
    std::size_t incremental_steps() const noexcept {
        return stats_.incremental_steps;
    }
    std::size_t incremental_cycles() const noexcept {
        return stats_.incremental_cycles;
    }
    std::uint64_t total_incremental_time_us() const noexcept {
        return stats_.total_incremental_time_us;
    }
    std::size_t write_barrier_hits() const noexcept {
        return stats_.write_barrier_hits;
    }

    /// Access raw C stats.
    const GCStats& raw() const noexcept {
        return stats_;
    }

   private:
    GCStats stats_;
};

// ============================================================================
// GcGuard — RAII owner of GC*
// ============================================================================

/// RAII wrapper that owns a heap-allocated GC*.
/// Move-only (no copies). On destruction calls gc_destroy().
///
/// Construction:
///   vj::GcGuard gc{gc_create_default()};
///   vj::GcGuard gc{gc_create(&config)};
class GcGuard {
   public:
    static_assert(runtime::ownership::GcOwnership::collector_handle ==
                  runtime::ownership::HandleTransfer::MoveOnly);

    explicit GcGuard(GC* gc = nullptr) noexcept : gc_(gc) {}

    ~GcGuard() noexcept {
        if (gc_) {
            gc_destroy(gc_);
        }
    }

    // Move-only
    GcGuard(GcGuard&& other) noexcept : gc_(other.gc_) {
        other.gc_ = nullptr;
    }
    GcGuard& operator=(GcGuard&& other) noexcept {
        if (this != &other) {
            if (gc_) {
                gc_destroy(gc_);
            }
            gc_ = other.gc_;
            other.gc_ = nullptr;
        }
        return *this;
    }
    GcGuard(const GcGuard&) = delete;
    GcGuard& operator=(const GcGuard&) = delete;

    explicit operator bool() const noexcept {
        return gc_ != nullptr;
    }

    GC* raw() const noexcept {
        return gc_;
    }

    // ---- Lifecycle ----

    /// Run a full GC collection.
    void collect() noexcept {
        if (gc_) {
            gc_collect(gc_);
        }
    }

    /// Run a GC collection only if threshold is reached.
    void maybe_collect() noexcept {
        if (gc_) {
            gc_maybe_collect(gc_);
        }
    }

    // ---- Incremental collection ----

    bool is_collecting() const noexcept {
        return (gc_ != nullptr) && gc_is_collecting(gc_);
    }

    GcPhaseEnum phase() const noexcept {
        if (!gc_) {
            return GcPhaseEnum::Idle;
        }
        return static_cast<GcPhaseEnum>(gc_get_phase(gc_));
    }

    bool start_incremental() noexcept {
        return (gc_ != nullptr) && gc_start_incremental(gc_);
    }

    bool step() noexcept {
        return (gc_ != nullptr) && gc_step(gc_);
    }
    bool step_timed() noexcept {
        return (gc_ != nullptr) && gc_step_timed(gc_);
    }

    void finish_cycle() noexcept {
        if (gc_) {
            gc_finish_cycle(gc_);
        }
    }

    // ---- Object pinning ----

    void pin(GCObject* obj) noexcept {
        if (obj) {
            gc_pin(obj);
        }
    }
    void unpin(GCObject* obj) noexcept {
        if (obj) {
            gc_unpin(obj);
        }
    }

    // ---- Statistics ----

    GcStatsView stats() const noexcept {
        assert(gc_);
        return GcStatsView{gc_->stats};
    }

    // ---- Ownership transfer ----

    /// Release ownership. Caller is responsible for calling gc_destroy().
    [[nodiscard]] GC* release() noexcept {
        GC* tmp = gc_;
        gc_ = nullptr;
        return tmp;
    }

   private:
    GC* gc_;
};

// ============================================================================
// GcObjectView — lightweight non-owning view of a GCObject header
// ============================================================================

/// Non-owning view over a GCObject*.
class GcObjectView {
   public:
    explicit GcObjectView(const GCObject* obj = nullptr) noexcept : obj_(obj) {}

    explicit operator bool() const noexcept {
        return obj_ != nullptr;
    }

    GcTypeEnum type() const noexcept {
        assert(obj_);
        return static_cast<GcTypeEnum>(obj_->type);
    }
    bool is_marked() const noexcept {
        return (obj_ != nullptr) && obj_->marked;
    }
    bool is_pinned() const noexcept {
        return (obj_ != nullptr) && ((obj_->flags & GC_FLAG_PINNED) != 0);
    }
    bool has_finalizer() const noexcept {
        return (obj_ != nullptr) && ((obj_->flags & GC_FLAG_FINALIZER) != 0);
    }
    bool is_weak() const noexcept {
        return (obj_ != nullptr) && ((obj_->flags & GC_FLAG_WEAK) != 0);
    }
    std::uint32_t size() const noexcept {
        return obj_ ? obj_->size : 0;
    }

    const GCObject* raw() const noexcept {
        return obj_;
    }

   private:
    const GCObject* obj_;
};

}  // namespace vj

#endif  // VJ_GC_VIEW_HPP
