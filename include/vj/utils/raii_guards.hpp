#pragma once
/**
 * @file raii_guards.hpp
 * @brief RAII helpers for B2 utility handles (heap, files, containers).
 *
 * @namespace vj::utils
 * @see ownership.hpp
 * @see arena_guard.hpp
 */

#include "vj/arena.hpp"
#include "vj/buffer.hpp"
#include "vj/hashtable.hpp"
#include "vj/vector.hpp"
#include "vj/utils/ownership.hpp"

#include "utils/vj_alloc.hpp"

#include <cstdio>
#include <utility>

namespace vj::utils {

/** Closes a `FILE*` on scope exit. */
class FileHandle {
   public:
    FileHandle() = default;

    explicit FileHandle(FILE* file) : file_(file) {}

    FileHandle(const char* path, const char* mode) : file_(std::fopen(path, mode)) {}

    ~FileHandle() {
        reset();
    }

    FileHandle(FileHandle&& other) noexcept : file_(std::exchange(other.file_, nullptr)) {}

    FileHandle& operator=(FileHandle&& other) noexcept {
        if (this != &other) {
            reset();
            file_ = std::exchange(other.file_, nullptr);
        }
        return *this;
    }

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    [[nodiscard]] FILE* get() const noexcept {
        return file_;
    }

    explicit operator bool() const noexcept {
        return file_ != nullptr;
    }

    [[nodiscard]] FILE* release() noexcept {
        return std::exchange(file_, nullptr);
    }

   private:
    void reset() {
        if (file_) {
            std::fclose(file_);
            file_ = nullptr;
        }
    }

    FILE* file_ = nullptr;
};

/** Frees a `vj_heap_alloc` block on scope exit. */
template <typename T = void>
class HeapUnique {
   public:
    explicit HeapUnique(T* ptr = nullptr) : ptr_(ptr) {}

    ~HeapUnique() {
        reset();
    }

    HeapUnique(HeapUnique&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}

    HeapUnique& operator=(HeapUnique&& other) noexcept {
        if (this != &other) {
            reset();
            ptr_ = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    HeapUnique(const HeapUnique&) = delete;
    HeapUnique& operator=(const HeapUnique&) = delete;

    [[nodiscard]] T* get() const noexcept {
        return ptr_;
    }

    explicit operator bool() const noexcept {
        return ptr_ != nullptr;
    }

    [[nodiscard]] T* release() noexcept {
        return std::exchange(ptr_, nullptr);
    }

   private:
    void reset() {
        vj_heap_free(ptr_);
        ptr_ = nullptr;
    }

    T* ptr_ = nullptr;
};

/** Frees a `vj_heap_strdup`/`vj_heap_alloc` C string on scope exit. */
class HeapCStr {
   public:
    explicit HeapCStr(char* str = nullptr) : str_(str) {}

    ~HeapCStr() {
        vj_heap_free(str_);
    }

    HeapCStr(HeapCStr&& other) noexcept : str_(std::exchange(other.str_, nullptr)) {}

    HeapCStr& operator=(HeapCStr&& other) noexcept {
        if (this != &other) {
            vj_heap_free(str_);
            str_ = std::exchange(other.str_, nullptr);
        }
        return *this;
    }

    HeapCStr(const HeapCStr&) = delete;
    HeapCStr& operator=(const HeapCStr&) = delete;

    [[nodiscard]] char* get() const noexcept {
        return str_;
    }

    [[nodiscard]] char* release() noexcept {
        return std::exchange(str_, nullptr);
    }

   private:
    char* str_ = nullptr;
};

class BufferGuard {
   public:
    BufferGuard() : buffer_(buffer_create()) {}

    explicit BufferGuard(size_t capacity) : buffer_(buffer_create_with_capacity(capacity)) {}

    ~BufferGuard() {
        if (buffer_) {
            buffer_destroy(buffer_);
        }
    }

    BufferGuard(BufferGuard&& other) noexcept : buffer_(std::exchange(other.buffer_, nullptr)) {}

    BufferGuard& operator=(BufferGuard&& other) noexcept {
        if (this != &other) {
            if (buffer_) {
                buffer_destroy(buffer_);
            }
            buffer_ = std::exchange(other.buffer_, nullptr);
        }
        return *this;
    }

    BufferGuard(const BufferGuard&) = delete;
    BufferGuard& operator=(const BufferGuard&) = delete;

    [[nodiscard]] Buffer* get() noexcept {
        return buffer_;
    }

    [[nodiscard]] const Buffer* get() const noexcept {
        return buffer_;
    }

    explicit operator bool() const noexcept {
        return buffer_ != nullptr;
    }

    [[nodiscard]] Buffer* release() noexcept {
        return std::exchange(buffer_, nullptr);
    }

   private:
    Buffer* buffer_ = nullptr;
};

class VectorGuard {
   public:
    VectorGuard() : vector_(vector_create()) {}

    ~VectorGuard() {
        if (vector_) {
            vector_destroy(vector_);
        }
    }

    VectorGuard(VectorGuard&& other) noexcept : vector_(std::exchange(other.vector_, nullptr)) {}

    VectorGuard& operator=(VectorGuard&& other) noexcept {
        if (this != &other) {
            if (vector_) {
                vector_destroy(vector_);
            }
            vector_ = std::exchange(other.vector_, nullptr);
        }
        return *this;
    }

    VectorGuard(const VectorGuard&) = delete;
    VectorGuard& operator=(const VectorGuard&) = delete;

    [[nodiscard]] Vector* get() noexcept {
        return vector_;
    }

    [[nodiscard]] const Vector* get() const noexcept {
        return vector_;
    }

    explicit operator bool() const noexcept {
        return vector_ != nullptr;
    }

    [[nodiscard]] Vector* release() noexcept {
        return std::exchange(vector_, nullptr);
    }

   private:
    Vector* vector_ = nullptr;
};

class HashTableGuard {
   public:
    explicit HashTableGuard(size_t initial_capacity = 0)
        : table_(hashtable_create(initial_capacity)) {}

    ~HashTableGuard() {
        if (table_) {
            hashtable_destroy(table_);
        }
    }

    HashTableGuard(HashTableGuard&& other) noexcept : table_(std::exchange(other.table_, nullptr)) {}

    HashTableGuard& operator=(HashTableGuard&& other) noexcept {
        if (this != &other) {
            if (table_) {
                hashtable_destroy(table_);
            }
            table_ = std::exchange(other.table_, nullptr);
        }
        return *this;
    }

    HashTableGuard(const HashTableGuard&) = delete;
    HashTableGuard& operator=(const HashTableGuard&) = delete;

    [[nodiscard]] HashTable* get() noexcept {
        return table_;
    }

    [[nodiscard]] const HashTable* get() const noexcept {
        return table_;
    }

    explicit operator bool() const noexcept {
        return table_ != nullptr;
    }

    [[nodiscard]] HashTable* release() noexcept {
        return std::exchange(table_, nullptr);
    }

   private:
    HashTable* table_ = nullptr;
};

static_assert(vj::utils::ownership::BufferOwnership::handle ==
              vj::utils::ownership::ContainerHandle::CallerOwned);
static_assert(vj::utils::ownership::VectorOwnership::handle ==
              vj::utils::ownership::ContainerHandle::CallerOwned);
static_assert(vj::utils::ownership::HashTableOwnership::handle ==
              vj::utils::ownership::ContainerHandle::CallerOwned);
static_assert(vj::utils::ownership::ArenaOwnership::handle ==
              vj::utils::ownership::ContainerHandle::CallerOwned);

}  // namespace vj::utils
