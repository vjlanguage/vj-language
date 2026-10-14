#pragma once

/**
 * @file hashtable_view.hpp
 * @brief C++20 ownership and typed-access views for the legacy hash table.
 */

#include "vj/hashtable.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

/** Move-only owner for a HashTable returned by hashtable_create(). */
class HashTableGuard {
public:
    explicit HashTableGuard(HashTable* table = nullptr) noexcept : table_(table) {}
    ~HashTableGuard() noexcept { reset(); }

    HashTableGuard(const HashTableGuard&) = delete;
    HashTableGuard& operator=(const HashTableGuard&) = delete;

    HashTableGuard(HashTableGuard&& other) noexcept : table_(other.release()) {}

    HashTableGuard& operator=(HashTableGuard&& other) noexcept {
        if (this != &other) {
            reset();
            table_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] HashTable* get() const noexcept { return table_; }
    [[nodiscard]] HashTable* release() noexcept { return std::exchange(table_, nullptr); }

    void reset(HashTable* table = nullptr) noexcept {
        if (table_) {
            hashtable_destroy(table_);
        }
        table_ = table;
    }

private:
    HashTable* table_ = nullptr;
};

/**
 * Non-owning C++20 view over a hash table.
 * Values remain borrowed and are never freed by the view.
 */
class HashTableView {
public:
    explicit HashTableView(HashTable* table) noexcept : table_(table) {}
    explicit HashTableView(const HashTable* table) noexcept : table_(table) {}

    [[nodiscard]] const HashTable* raw() const noexcept { return table_; }
    [[nodiscard]] bool valid() const noexcept { return table_ != nullptr; }
    [[nodiscard]] size_t size() const noexcept { return hashtable_size(table_); }

    template <typename T>
    [[nodiscard]] T* get(std::string_view key) const {
        static_assert(!std::is_const_v<T>);
        const std::string owned_key(key);
        return static_cast<T*>(hashtable_get(table_, owned_key.c_str()));
    }

    template <typename T>
    bool set(std::string_view key, T* value) const {
        static_assert(!std::is_const_v<T>);
        const std::string owned_key(key);
        return hashtable_set(const_cast<HashTable*>(table_), owned_key.c_str(), value);
    }

    template <typename T>
    void for_each(const std::function<void(std::string_view, T*)>& visitor) const {
        Context<T> context{&visitor};
        hashtable_foreach(table_, &for_each_thunk<T>, &context);
    }

private:
    template <typename T>
    struct Context {
        const std::function<void(std::string_view, T*)>* visitor;
    };

    template <typename T>
    static void for_each_thunk(const char* key, void* value, void* userdata) {
        auto* context = static_cast<Context<T>*>(userdata);
        (*context->visitor)(std::string_view(key ? key : ""), static_cast<T*>(value));
    }

    const HashTable* table_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<HashTableGuard>);
static_assert(std::is_move_constructible_v<HashTableGuard>);

}  // namespace vj
