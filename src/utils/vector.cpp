/**
 * @file vector.cpp
 * @brief C++20 vector implementation (no direct C ABI exports)
 */

#include "vj/utils/vector.hpp"

#include "vj_alloc.hpp"

#include <cassert>
#include <cstdlib>

#ifdef VJ_USE_ABSEIL
#include "absl/container/inlined_vector.h"
#else
#include <vector>
#endif

namespace vj::utils {

#ifdef VJ_USE_ABSEIL
using PointerStorage = absl::InlinedVector<void*, 8>;
#else
using PointerStorage = std::vector<void*>;
#endif

class PointerVector {
   public:
    void push(void* item) {
        storage_.push_back(item);
    }

    void* pop() {
        void* item = storage_.back();
        storage_.pop_back();
        return item;
    }

    void* get(size_t index) const {
        return storage_[index];
    }

    void set(size_t index, void* item) {
        storage_[index] = item;
    }

    [[nodiscard]] size_t size() const {
        return storage_.size();
    }

    [[nodiscard]] bool empty() const {
        return storage_.empty();
    }

    void clear() {
        storage_.clear();
    }

    void reserve(size_t capacity) {
        storage_.reserve(capacity);
    }

    void* last() const {
        return storage_.back();
    }

    void* first() const {
        return storage_.front();
    }

    void sync_legacy_header(Vector* header) const {
        header->data =
            storage_.empty() ? nullptr : const_cast<void**>(storage_.data());
        header->size = storage_.size();
        header->capacity = storage_.capacity();
    }

   private:
    PointerStorage storage_;
};

namespace {

PointerVector* storage(Vector* v) {
    return reinterpret_cast<PointerVector*>(v + 1);
}

const PointerVector* storage(const Vector* v) {
    return reinterpret_cast<const PointerVector*>(v + 1);
}

}  // namespace

PointerVector* vector_storage(Vector* vec) {
    return storage(vec);
}

const PointerVector* vector_storage(const Vector* vec) {
    return storage(vec);
}

Vector* vector_create_impl(void) {
    void* raw = vj_heap_alloc(sizeof(Vector) + sizeof(PointerVector));
    if (!raw) {
        return nullptr;
    }

    Vector* v = static_cast<Vector*>(raw);
    new (storage(v)) PointerVector{};
    v->data = nullptr;
    v->size = 0;
    v->capacity = 0;
    return v;
}

void vector_destroy_impl(Vector* vec) {
    if (!vec) {
        return;
    }
    storage(vec)->~PointerVector();
    vj_heap_free(vec);
}

void vector_push_impl(Vector* vec, void* item) {
    assert(vec != nullptr);
    PointerVector* backing = storage(vec);
    backing->push(item);
    backing->sync_legacy_header(vec);
}

void* vector_pop_impl(Vector* vec) {
    assert(vec != nullptr);
    PointerVector* backing = storage(vec);
    assert(!backing->empty());
    void* item = backing->pop();
    backing->sync_legacy_header(vec);
    return item;
}

void* vector_get_impl(const Vector* vec, size_t index) {
    assert(vec != nullptr);
    const PointerVector* backing = storage(vec);
    assert(index < backing->size());
    return backing->get(index);
}

void vector_set_impl(Vector* vec, size_t index, void* item) {
    assert(vec != nullptr);
    PointerVector* backing = storage(vec);
    assert(index < backing->size());
    backing->set(index, item);
}

size_t vector_size_impl(const Vector* vec) {
    return vec ? storage(vec)->size() : 0;
}

bool vector_is_empty_impl(const Vector* vec) {
    return vec ? storage(vec)->empty() : true;
}

void vector_clear_impl(Vector* vec) {
    if (!vec) {
        return;
    }
    PointerVector* backing = storage(vec);
    backing->clear();
    backing->sync_legacy_header(vec);
}

void vector_reserve_impl(Vector* vec, size_t capacity) {
    assert(vec != nullptr);
    PointerVector* backing = storage(vec);
    backing->reserve(capacity);
    backing->sync_legacy_header(vec);
}

void* vector_last_impl(const Vector* vec) {
    assert(vec != nullptr);
    const PointerVector* backing = storage(vec);
    assert(!backing->empty());
    return backing->last();
}

void* vector_first_impl(const Vector* vec) {
    assert(vec != nullptr);
    const PointerVector* backing = storage(vec);
    assert(!backing->empty());
    return backing->first();
}

}  // namespace vj::utils
