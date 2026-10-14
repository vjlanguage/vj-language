#pragma once
/**
 * @file symbol_table_view.hpp
 * @brief Phase 6 — C++20 type-safe wrappers for the VJ SymbolTable / Scope C API
 *
 * Provides three main components:
 *
 *  1. `SymbolKindEnum` — scoped `enum class` mirroring the C `SymbolKind` values
 *     so callers can write `SymbolKindEnum::Variable` instead of the unscoped
 *     `SYMBOL_VARIABLE`.
 *
 *  2. `ScopeHandle` — RAII guard that calls `symbol_table_enter_scope()` on
 *     construction and `symbol_table_exit_scope()` on destruction, eliminating
 *     mismatched enter/exit pairs.
 *
 *  3. `SymbolTableView` — non-owning wrapper around a `SymbolTable*` that exposes
 *     a type-safe C++ interface (optional-based lookup, span-based iteration).
 *
 * The C `SymbolTable` continues to own all memory; `SymbolTableView` does **not**
 * free it.  Use `symbol_table_destroy()` as before when the table's lifetime ends.
 *
 * Usage:
 * @code
 * using namespace vj;
 * SymbolTable* raw = symbol_table_create();
 * {
 *     SymbolTableView st(raw);
 *
 *     auto h = st.enter_scope(SCOPE_FUNCTION, "my_fn");
 *     // h goes out of scope → exit_scope called automatically
 *
 *     SourceLocation loc{"test.vj", 1, 1, 0};
 *     st.define("x", SymbolKindEnum::Variable, 0, loc);
 *
 *     if (auto* sym = st.lookup("x")) {
 *         // use sym …
 *     }
 * }
 * symbol_table_destroy(raw);
 * @endcode
 */

#include "vj/symbol_table.hpp"  // C API
#include "vj/scope.hpp"

#include "vj/symbol_table_impl.hpp"

#include <cassert>
#include <cstddef>
#include <optional>
#include <string_view>
#include <functional>
#include <type_traits>
#include <utility>
#include <variant>

namespace vj {

/**
 * C++ view of the declaration/type payloads modeled by Symbol.
 * The legacy `Symbol::data` pointer remains only as an ABI escape hatch.
 */
using SymbolTypedPayload = std::variant<std::monostate, const Type*, const VJModule*,
                                        const ASTEnumDecl*, const ASTEnumVariant*,
                                        const ASTInterfaceDecl*, const ASTDecl*,
                                        const ASTModuleDecl*>;

// =============================================================================
// SymbolKindEnum — scoped mirror of the C SymbolKind enum
// =============================================================================

/**
 * @brief Scoped C++20 enum mirroring the C `SymbolKind` values.
 *
 * Values are guaranteed identical to the underlying C enum so that implicit
 * conversion between the two is safe.
 */
enum class SymbolKindEnum : int {
    Variable = SYMBOL_VARIABLE,
    Constant = SYMBOL_CONSTANT,
    Function = SYMBOL_FUNCTION,
    Parameter = SYMBOL_PARAMETER,
    Type = SYMBOL_TYPE,
    TypeParam = SYMBOL_TYPE_PARAM,
    Struct = SYMBOL_STRUCT,
    Enum = SYMBOL_ENUM,
    EnumMember = SYMBOL_ENUM_MEMBER,
    Interface = SYMBOL_INTERFACE,
    TypeAlias = SYMBOL_TYPE_ALIAS,
    Module = SYMBOL_MODULE,
};

enum class SymbolFlagEnum : uint32_t {
    Mutable = SYMBOL_FLAG_MUTABLE,
    Exported = SYMBOL_FLAG_EXPORTED,
    Imported = SYMBOL_FLAG_IMPORTED,
    Builtin = SYMBOL_FLAG_BUILTIN,
    Initialized = SYMBOL_FLAG_INITIALIZED,
    Generic = SYMBOL_FLAG_GENERIC,
    Async = SYMBOL_FLAG_ASYNC,
};

/** Convert SymbolKindEnum → SymbolKind for C API calls. */
[[nodiscard]] constexpr SymbolKind to_c(SymbolKindEnum k) noexcept {
    return static_cast<SymbolKind>(k);
}

/** Convert SymbolKind → SymbolKindEnum for typed results. */
[[nodiscard]] constexpr SymbolKindEnum from_c(SymbolKind k) noexcept {
    return static_cast<SymbolKindEnum>(k);
}

/** Non-owning, read-only C++ view over one symbol descriptor. */
class SymbolView {
   public:
    explicit SymbolView(const Symbol* symbol) noexcept : symbol_(symbol) {
        assert(symbol != nullptr && "SymbolView: null symbol");
    }

    [[nodiscard]] SymbolKindEnum kind() const noexcept { return from_c(symbol_->kind); }
    [[nodiscard]] uint32_t flags() const noexcept { return symbol_->flags; }
    [[nodiscard]] VJFunctionEffectMask function_effects() const noexcept {
        return symbol_->function_effects;
    }
    [[nodiscard]] bool has_flag(SymbolFlagEnum flag) const noexcept {
        return (symbol_->flags & static_cast<uint32_t>(flag)) != 0;
    }
    [[nodiscard]] std::string_view name() const noexcept {
        return symbol_->name ? std::string_view(symbol_->name) : std::string_view{};
    }
    [[nodiscard]] const SourceLocation& location() const noexcept { return symbol_->location; }
    [[nodiscard]] const Type* type() const noexcept { return symbol_->type; }
    [[nodiscard]] SymbolTypedPayload typed_payload() const noexcept {
        if (symbol_->type) return symbol_->type;
        if (symbol_->enum_variant) return symbol_->enum_variant;
        if (symbol_->enum_decl) return symbol_->enum_decl;
        if (symbol_->interface_decl) return symbol_->interface_decl;
        if (symbol_->module_decl) return symbol_->module_decl;
        if (symbol_->declaration) return symbol_->declaration;
        if (symbol_->module) return symbol_->module;
        return std::monostate{};
    }
    [[nodiscard]] const Symbol* raw() const noexcept { return symbol_; }

   private:
    const Symbol* symbol_;
};

static_assert(std::is_trivially_copyable_v<SymbolView>);
static_assert(std::is_default_constructible_v<SymbolTypedPayload>);

// =============================================================================
// ScopeHandle — RAII scope enter/exit guard
// =============================================================================

/** Move-only owner for a SymbolTable returned by symbol_table_create(). */
class SymbolTableGuard {
   public:
    explicit SymbolTableGuard(SymbolTable* table = nullptr) noexcept : table_(table) {}
    ~SymbolTableGuard() noexcept { reset(); }

    SymbolTableGuard(const SymbolTableGuard&) = delete;
    SymbolTableGuard& operator=(const SymbolTableGuard&) = delete;

    SymbolTableGuard(SymbolTableGuard&& other) noexcept
        : table_(std::exchange(other.table_, nullptr)) {}

    SymbolTableGuard& operator=(SymbolTableGuard&& other) noexcept {
        if (this != &other) {
            reset();
            table_ = std::exchange(other.table_, nullptr);
        }
        return *this;
    }

    [[nodiscard]] SymbolTable* get() const noexcept { return table_; }
    [[nodiscard]] SymbolTable* release() noexcept { return std::exchange(table_, nullptr); }

    void reset(SymbolTable* table = nullptr) noexcept {
        if (table_) {
            symbol_table_destroy(table_);
        }
        table_ = table;
    }

   private:
    SymbolTable* table_ = nullptr;
};

/**
 * @brief RAII guard for entering and exiting a `SymbolTable` scope.
 *
 * Constructed by `SymbolTableView::enter_scope()`.  When the handle goes out
 * of scope (or `exit()` is called explicitly) `symbol_table_exit_scope()` is
 * invoked exactly once.
 *
 * Move-only (cannot be copied).
 */
class ScopeHandle {
   public:
    ScopeHandle() noexcept = default;

    ScopeHandle(SymbolTable* table, ScopeType type, const char* name) noexcept : table_(table) {
        if (table_) {
            scope_ = symbol_table_enter_scope(table_, type, name);
        }
    }

    ~ScopeHandle() {
        exit();
    }

    // Move-only
    ScopeHandle(ScopeHandle&& other) noexcept : table_(other.table_), scope_(other.scope_) {
        other.table_ = nullptr;
        other.scope_ = nullptr;
    }

    ScopeHandle& operator=(ScopeHandle&& other) noexcept {
        if (this != &other) {
            exit();
            table_ = other.table_;
            scope_ = other.scope_;
            other.table_ = nullptr;
            other.scope_ = nullptr;
        }
        return *this;
    }

    ScopeHandle(const ScopeHandle&) = delete;
    ScopeHandle& operator=(const ScopeHandle&) = delete;

    /** Explicitly exit the scope before handle destruction. */
    void exit() noexcept {
        if (table_) {
            symbol_table_exit_scope(table_);
            table_ = nullptr;
            scope_ = nullptr;
        }
    }

    /** @return The C `Scope*` that was entered, or nullptr if not active. */
    [[nodiscard]] Scope* scope() noexcept {
        return scope_;
    }
    [[nodiscard]] const Scope* scope() const noexcept {
        return scope_;
    }

    /** @return true if the handle still holds an active scope. */
    explicit operator bool() const noexcept {
        return table_ != nullptr;
    }

   private:
    SymbolTable* table_{nullptr};
    Scope* scope_{nullptr};
};

// =============================================================================
// SymbolTableView — type-safe non-owning wrapper
// =============================================================================

/**
 * @brief Non-owning C++20 view over a `SymbolTable*`.
 *
 * All methods are thin, zero-overhead wrappers around the C API.
 * Ownership of the `SymbolTable` remains with the caller.
 */
class SymbolTableView {
   public:
    /** Wrap an existing (non-null) SymbolTable. */
    explicit SymbolTableView(SymbolTable* table) noexcept : table_(table) {
        assert(table != nullptr && "SymbolTableView: null table");
    }

    // Non-copyable, non-movable (it's a view — just copy the pointer if needed)
    SymbolTableView(const SymbolTableView&) = default;
    SymbolTableView& operator=(const SymbolTableView&) = default;

    // -----------------------------------------------------------------------
    // Scope management
    // -----------------------------------------------------------------------

    /**
     * @brief Enter a new scope and return an RAII handle.
     *
     * The scope is automatically exited when the returned `ScopeHandle` is
     * destroyed.
     */
    [[nodiscard]] ScopeHandle enter_scope(ScopeType type, const char* name = nullptr) noexcept {
        return ScopeHandle(table_, type, name);
    }

    /** @return The current active scope. */
    [[nodiscard]] Scope* current_scope() const noexcept {
        return symbol_table_current_scope(table_);
    }

    /** @return The global root scope. */
    [[nodiscard]] Scope* global_scope() const noexcept {
        return symbol_table_global_scope(table_);
    }

    /** @return Current nesting depth (0 = global). */
    [[nodiscard]] uint32_t depth() const noexcept {
        return symbol_table_depth(table_);
    }

    /**
     * @brief Find the nearest enclosing scope of the given type.
     * @return Scope* or nullptr if not found.
     */
    [[nodiscard]] Scope* find_enclosing(ScopeType type) const noexcept {
        return symbol_table_find_enclosing_scope(table_, type);
    }

    // -----------------------------------------------------------------------
    // Symbol definition
    // -----------------------------------------------------------------------

    /**
     * @brief Define a symbol in the current scope using the typed enum.
     * @return Pointer to the new Symbol, or nullptr if name already exists.
     */
    [[nodiscard]] Symbol* define(std::string_view name, SymbolKindEnum kind, uint32_t flags,
                                 SourceLocation location) noexcept {
        return symbol_table_define(table_, name.data(), to_c(kind), flags, location);
    }

    // -----------------------------------------------------------------------
    // Symbol lookup
    // -----------------------------------------------------------------------

    /**
     * @brief Look up a symbol through the entire scope chain.
     * @return Symbol* or nullptr if not found.
     */
    [[nodiscard]] Symbol* lookup(std::string_view name) const noexcept {
        return symbol_table_lookup(table_, name.data());
    }

    /**
     * @brief Look up a symbol in the current scope only.
     * @return Symbol* or nullptr if not found.
     */
    [[nodiscard]] Symbol* lookup_local(std::string_view name) const noexcept {
        return symbol_table_lookup_local(table_, name.data());
    }

    /**
     * @brief Type-safe lookup returning std::optional.
     *
     * Prefer this over null-pointer checks at call sites.
     */
    [[nodiscard]] std::optional<Symbol*> find(std::string_view name) const noexcept {
        Symbol* sym = symbol_table_lookup(table_, name.data());
        if (!sym) {
            return std::nullopt;
        }
        return sym;
    }

    [[nodiscard]] std::optional<SymbolView> find_view(std::string_view name) const noexcept {
        Symbol* sym = symbol_table_lookup(table_, name.data());
        if (!sym) {
            return std::nullopt;
        }
        return SymbolView(sym);
    }

    /**
     * @brief Check whether a symbol exists anywhere in the scope chain.
     */
    [[nodiscard]] bool contains(std::string_view name) const noexcept {
        return symbol_table_has(table_, name.data());
    }

    /**
     * @brief Check whether a symbol exists in the current scope only.
     */
    [[nodiscard]] bool contains_local(std::string_view name) const noexcept {
        return symbol_table_has_local(table_, name.data());
    }

    // -----------------------------------------------------------------------
    // Iteration
    // -----------------------------------------------------------------------

    /**
     * @brief Iterate over all symbols in the current scope.
     *
     * @param fn  Callable `void(Symbol*)` invoked for each symbol.
     */
    template <typename Fn>
    void for_each_local(Fn&& fn) const {
        vj::semantic::scope_foreach(symbol_table_current_scope(table_),
                                    [&fn](Symbol* symbol) { fn(symbol); });
    }

    /**
     * @brief Iterate over all symbols in the entire scope chain.
     *
     * @param fn  Callable `void(Symbol*)`.
     */
    template <typename Fn>
    void for_each(Fn&& fn) const {
        vj::semantic::symbol_table_foreach(table_,
                                           [&fn](Symbol* symbol) { fn(symbol); });
    }

    /** Iterate over the current scope using read-only C++ symbol views. */
    template <typename Fn>
    void for_each_local_view(Fn&& fn) const {
        vj::semantic::scope_foreach(symbol_table_current_scope(table_),
                                    [&fn](Symbol* symbol) { fn(SymbolView(symbol)); });
    }

    /** Iterate over the scope chain using read-only C++ symbol views. */
    template <typename Fn>
    void for_each_view(Fn&& fn) const {
        vj::semantic::symbol_table_foreach(table_,
                                           [&fn](Symbol* symbol) { fn(SymbolView(symbol)); });
    }

    // -----------------------------------------------------------------------
    // Statistics
    // -----------------------------------------------------------------------

    [[nodiscard]] uint32_t scope_count() const noexcept {
        return table_->scope_count;
    }
    [[nodiscard]] uint32_t symbol_count() const noexcept {
        return table_->symbol_count;
    }

    // -----------------------------------------------------------------------
    // Escape hatch
    // -----------------------------------------------------------------------

    /** @return The underlying C SymbolTable pointer. */
    [[nodiscard]] SymbolTable* get() noexcept {
        return table_;
    }
    [[nodiscard]] const SymbolTable* get() const noexcept {
        return table_;
    }

   private:
    SymbolTable* table_;
};

}  // namespace vj

static_assert(!std::is_copy_constructible_v<vj::SymbolTableGuard>);
static_assert(std::is_move_constructible_v<vj::SymbolTableGuard>);
