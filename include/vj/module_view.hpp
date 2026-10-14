#pragma once
/**
 * @file module_view.hpp
 * @brief C++20 non-owning views over loader-owned module state.
 */

#include "vj/module.hpp"
#include "vj/symbol_table_view.hpp"

#include <cassert>
#include <cstddef>
#include <iterator>
#include <string_view>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

namespace vj {

enum class ModuleStatus : int {
    Unloaded = MODULE_STATUS_UNLOADED,
    Loading = MODULE_STATUS_LOADING,
    Loaded = MODULE_STATUS_LOADED,
    Error = MODULE_STATUS_ERROR,
};

enum class ModuleCompilePhase : int {
    None = MODULE_COMPILE_PHASE_NONE,
    Parsed = MODULE_COMPILE_PHASE_PARSED,
    SemanticBound = MODULE_COMPILE_PHASE_SEMANTIC_BOUND,
    Finalized = MODULE_COMPILE_PHASE_FINALIZED,
};

enum class ModuleOwnershipState : int {
    Loading = MODULE_OWNERSHIP_STATE_LOADING,
    ParseBound = MODULE_OWNERSHIP_STATE_PARSE_BOUND,
    SemanticBound = MODULE_OWNERSHIP_STATE_SEMANTIC_BOUND,
    FinalizedSemanticReady = MODULE_OWNERSHIP_STATE_FINALIZED_SEMANTIC_READY,
    FinalizedIrReady = MODULE_OWNERSHIP_STATE_FINALIZED_IR_READY,
    Error = MODULE_OWNERSHIP_STATE_ERROR,
};

class ModuleView;

/** Read-only range over loader-owned module handles. */
class ModuleViewRange final {
   public:
    class Iterator {
       public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = ModuleView;
        using difference_type = std::ptrdiff_t;

        Iterator(VJModule* const* current) noexcept : current_(current) {}

        [[nodiscard]] ModuleView operator*() const noexcept;
        Iterator& operator++() noexcept {
            ++current_;
            return *this;
        }
        Iterator operator++(int) noexcept {
            Iterator previous = *this;
            ++(*this);
            return previous;
        }
        friend bool operator==(Iterator lhs, Iterator rhs) noexcept {
            return lhs.current_ == rhs.current_;
        }
        friend bool operator!=(Iterator lhs, Iterator rhs) noexcept { return !(lhs == rhs); }

       private:
        VJModule* const* current_;
    };

    ModuleViewRange(VJModule* const* modules, size_t count) noexcept
        : modules_(modules), count_(count) {}

    [[nodiscard]] Iterator begin() const noexcept { return Iterator(modules_); }
    [[nodiscard]] Iterator end() const noexcept {
        return Iterator(modules_ ? modules_ + count_ : nullptr);
    }
    [[nodiscard]] size_t size() const noexcept { return count_; }
    [[nodiscard]] bool empty() const noexcept { return count_ == 0; }

   private:
    VJModule* const* modules_;
    size_t count_;
};

/** Non-owning read-only view over a loader-owned `VJModule`. */
class ModuleView {
   public:
    explicit ModuleView(const VJModule* module) noexcept : module_(module) {
        assert(module != nullptr && "ModuleView: null module");
    }

    [[nodiscard]] ModuleStatus status() const noexcept {
        return static_cast<ModuleStatus>(module_->status);
    }
    [[nodiscard]] ModuleCompilePhase compile_phase() const noexcept {
        return static_cast<ModuleCompilePhase>(module_->compile_phase);
    }
    [[nodiscard]] ModuleOwnershipState ownership_state() const noexcept {
        return static_cast<ModuleOwnershipState>(module_get_ownership_state(module_));
    }
    [[nodiscard]] bool ready_for_semantic_reuse() const noexcept {
        return module_is_ready_for_semantic_reuse(module_);
    }
    [[nodiscard]] bool ready_for_ir_reuse() const noexcept {
        return module_is_ready_for_ir_reuse(module_);
    }
    [[nodiscard]] std::string_view name() const noexcept {
        return module_->name ? std::string_view(module_->name) : std::string_view{};
    }
    [[nodiscard]] std::string_view resolved_path() const noexcept {
        return module_->resolved_path ? std::string_view(module_->resolved_path)
                                      : std::string_view{};
    }
    [[nodiscard]] size_t exported_symbol_count() const noexcept {
        return module_->symbol_count;
    }
    [[nodiscard]] std::span<const VJModuleSymbol> exported_symbols() const noexcept {
        return {module_->symbols, module_->symbol_count};
    }
    [[nodiscard]] ModuleViewRange dependencies() const noexcept {
        return ModuleViewRange(module_->dependencies, module_->dependency_count);
    }
    [[nodiscard]] SymbolTable* semantic_symbols() const noexcept {
        return module_get_semantic_symbols_for_reuse_typed(module_);
    }
    [[nodiscard]] std::optional<SymbolTableView> semantic_symbols_view() const noexcept {
        SymbolTable* symbols = semantic_symbols();
        if (!symbols) return std::nullopt;
        return SymbolTableView(symbols);
    }
    [[nodiscard]] const VJModule* raw() const noexcept { return module_; }

   private:
    const VJModule* module_;
};

inline ModuleView ModuleViewRange::Iterator::operator*() const noexcept {
    return ModuleView(*current_);
}

/** Non-owning view over a module loader and its loader-owned diagnostics. */
class ModuleLoaderView {
   public:
    explicit ModuleLoaderView(const VJModuleLoader* loader) noexcept : loader_(loader) {}

    [[nodiscard]] explicit operator bool() const noexcept { return loader_ != nullptr; }
    [[nodiscard]] const VJModuleLoader* raw() const noexcept { return loader_; }
    [[nodiscard]] ModuleViewRange cached_modules() const noexcept {
        if (!loader_ || !loader_->cache) {
            return ModuleViewRange(nullptr, 0);
        }
        return ModuleViewRange(loader_->cache->module_list, loader_->cache->module_count);
    }
    [[nodiscard]] std::string_view error() const noexcept {
        if (!loader_) {
            return {};
        }
        const char* message = module_loader_get_error(const_cast<VJModuleLoader*>(loader_));
        return message ? std::string_view(message) : std::string_view{};
    }

   private:
    const VJModuleLoader* loader_;
};

/**
 * Move-only owner for a heap-backed read-only loader view.
 *
 * A normal loader is arena-owned and must not be destroyed by this type. This
 * guard is intentionally limited to `module_loader_create_read_only_view()`
 * handles, whose dedicated destroy function owns the heap allocation.
 */
class ModuleLoaderReadOnlyGuard {
   public:
    explicit ModuleLoaderReadOnlyGuard(VJModuleLoader* loader = nullptr) noexcept
        : loader_(loader) {}
    ~ModuleLoaderReadOnlyGuard() noexcept { reset(); }

    ModuleLoaderReadOnlyGuard(const ModuleLoaderReadOnlyGuard&) = delete;
    ModuleLoaderReadOnlyGuard& operator=(const ModuleLoaderReadOnlyGuard&) = delete;

    ModuleLoaderReadOnlyGuard(ModuleLoaderReadOnlyGuard&& other) noexcept
        : loader_(other.release()) {}

    ModuleLoaderReadOnlyGuard& operator=(ModuleLoaderReadOnlyGuard&& other) noexcept {
        if (this != &other) {
            reset();
            loader_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return loader_ != nullptr; }
    [[nodiscard]] VJModuleLoader* get() const noexcept { return loader_; }
    [[nodiscard]] ModuleLoaderView view() const noexcept {
        return ModuleLoaderView(loader_);
    }
    [[nodiscard]] VJModuleLoader* release() noexcept {
        return std::exchange(loader_, nullptr);
    }

    void reset(VJModuleLoader* loader = nullptr) noexcept {
        if (loader_ != nullptr) {
            module_loader_destroy_read_only_view(loader_);
        }
        loader_ = loader;
    }

   private:
    VJModuleLoader* loader_;
};

static_assert(!std::is_copy_constructible_v<ModuleLoaderReadOnlyGuard>);
static_assert(std::is_move_constructible_v<ModuleLoaderReadOnlyGuard>);
static_assert(std::is_trivially_copyable_v<ModuleLoaderView>);

}  // namespace vj
