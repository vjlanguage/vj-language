/**
 * @file lazy_init.cpp
 * @brief Lazy Initialization Implementation
 */

#include "vj/runtime/lazy_init_impl.hpp"

#include "../utils/vj_alloc.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <cstdio>

namespace vj::runtime {

namespace {

VjLazySingleton* singleton_head = nullptr; // NOLINT(misc-use-anonymous-namespace)

}  // namespace

void* once_get_impl(VjOnceCell* cell, VjInitFn* init_fn, void* ctx) {
    if (!cell || !init_fn) return nullptr;

    int state = atomic_load(&cell->state);
    if (state == VJ_LAZY_READY) {
        return cell->value;
    }

    int expected = VJ_LAZY_UNINIT;
    if (atomic_compare_exchange_strong(&cell->state, &expected, VJ_LAZY_INITIALIZING)) {
        void* value = init_fn(ctx);

        if (value) {
            cell->value = value;
            atomic_store(&cell->state, VJ_LAZY_READY);
        } else {
            cell->error = "Initialization returned nullptr";
            atomic_store(&cell->state, VJ_LAZY_ERROR);
        }

        return value;
    }

    while ((state = atomic_load(&cell->state)) == VJ_LAZY_INITIALIZING) {
#if defined(__x86_64__) || defined(__i386__)
        __asm__ volatile("pause");
#elif defined(__aarch64__)
        __asm__ volatile("yield");
#endif
    }

    return (state == VJ_LAZY_READY) ? cell->value : nullptr;
}

void* once_get_if_ready_impl(const VjOnceCell* cell) {
    if (!cell) return nullptr;

    if (atomic_load(&cell->state) == VJ_LAZY_READY) {
        return cell->value;
    }

    return nullptr;
}

bool once_is_ready_impl(const VjOnceCell* cell) {
    return (cell != nullptr) && atomic_load(&cell->state) == VJ_LAZY_READY;
}

void once_reset_impl(VjOnceCell* cell) {
    if (!cell) return;

    cell->value = nullptr;
    cell->error = nullptr;
    atomic_store(&cell->state, VJ_LAZY_UNINIT);
}

void* lazy_ptr_get_impl(VjLazyPtr* lazy) {
    if (!lazy || lazy->size == 0) return nullptr;

    int state = atomic_load(&lazy->state);
    if (state == VJ_LAZY_READY) {
        return lazy->ptr;
    }

    int expected = VJ_LAZY_UNINIT;
    if (atomic_compare_exchange_strong(&lazy->state, &expected, VJ_LAZY_INITIALIZING)) {
        void* ptr = vj_heap_calloc(1, lazy->size);

        if (ptr) {
            lazy->ptr = ptr;
            atomic_store(&lazy->state, VJ_LAZY_READY);
        } else {
            atomic_store(&lazy->state, VJ_LAZY_ERROR);
        }

        return ptr;
    }

    while ((state = atomic_load(&lazy->state)) == VJ_LAZY_INITIALIZING) {
#if defined(__x86_64__) || defined(__i386__)
        __asm__ volatile("pause");
#elif defined(__aarch64__)
        __asm__ volatile("yield");
#endif
    }

    return (state == VJ_LAZY_READY) ? lazy->ptr : nullptr;
}

void* lazy_ptr_get_if_ready_impl(const VjLazyPtr* lazy) {
    if (!lazy) return nullptr;

    if (atomic_load(&lazy->state) == VJ_LAZY_READY) {
        return lazy->ptr;
    }

    return nullptr;
}

void lazy_ptr_free_impl(VjLazyPtr* lazy) {
    if (!lazy) return;

    if (atomic_load(&lazy->state) == VJ_LAZY_READY) {
        vj_heap_free(lazy->ptr);
        lazy->ptr = nullptr;
        atomic_store(&lazy->state, VJ_LAZY_UNINIT);
    }
}

bool lazy_ptr_is_allocated_impl(const VjLazyPtr* lazy) {
    return (lazy != nullptr) && atomic_load(&lazy->state) == VJ_LAZY_READY;
}

void lazy_value_init_impl(VjLazyValue* lazy, VjInitFn* compute_fn, void* context,
                          VjDestroyFn* destroy_fn) {
    if (lazy == nullptr) {
        return;
    }
    lazy->state.store(VJ_LAZY_UNINIT);
    lazy->value = nullptr;
    lazy->compute_fn = compute_fn;
    lazy->context = context;
    lazy->destroy_fn = destroy_fn;
}

void* lazy_get_impl(VjLazyValue* lazy) {
    if (!lazy || !lazy->compute_fn) return nullptr;

    int state = atomic_load(&lazy->state);
    if (state == VJ_LAZY_READY) {
        return lazy->value;
    }

    int expected = VJ_LAZY_UNINIT;
    if (atomic_compare_exchange_strong(&lazy->state, &expected, VJ_LAZY_INITIALIZING)) {
        void* value = lazy->compute_fn(lazy->context);

        if (value) {
            lazy->value = value;
            atomic_store(&lazy->state, VJ_LAZY_READY);
        } else {
            atomic_store(&lazy->state, VJ_LAZY_ERROR);
        }

        return value;
    }

    while ((state = atomic_load(&lazy->state)) == VJ_LAZY_INITIALIZING) {
#if defined(__x86_64__) || defined(__i386__)
        __asm__ volatile("pause");
#elif defined(__aarch64__)
        __asm__ volatile("yield");
#endif
    }

    return (state == VJ_LAZY_READY) ? lazy->value : nullptr;
}

void* lazy_get_if_ready_impl(const VjLazyValue* lazy) {
    if (!lazy) return nullptr;

    if (atomic_load(&lazy->state) == VJ_LAZY_READY) {
        return lazy->value;
    }

    return nullptr;
}

void* lazy_force_impl(VjLazyValue* lazy) {
    if (!lazy) return nullptr;

    if (lazy->value && lazy->destroy_fn) {
        lazy->destroy_fn(lazy->value);
    }

    lazy->value = nullptr;
    atomic_store(&lazy->state, VJ_LAZY_UNINIT);

    return lazy_get_impl(lazy);
}

void lazy_destroy_impl(VjLazyValue* lazy) {
    if (!lazy) return;

    if (lazy->value && lazy->destroy_fn) {
        lazy->destroy_fn(lazy->value);
    }

    lazy->value = nullptr;
    atomic_store(&lazy->state, VJ_LAZY_UNINIT);
}

VjLazyArray* lazy_array_create_impl(size_t capacity, size_t elem_size,
                                    VjElemInitFn* init_fn, void* init_ctx,
                                    VjDestroyFn* destroy_fn) {
    if (capacity == 0 || !init_fn) return nullptr;

    VjLazyArray* array = static_cast<VjLazyArray*>(vj_heap_calloc(1, sizeof(VjLazyArray)));
    if (!array) return nullptr;

    array->elements = static_cast<decltype(array->elements)>(vj_heap_calloc(capacity, sizeof(void*)));
    array->states = static_cast<decltype(array->states)>(vj_heap_calloc(capacity, sizeof(atomic_int))); // NOLINT(misc-include-cleaner): atomic_int is the C/C++ ABI alias declared by vj/lazy_init.hpp.

    if (!array->elements || !array->states) {
        vj_heap_free(reinterpret_cast<void*>(array->elements));
        vj_heap_free(array->states);
        vj_heap_free(array);
        return nullptr;
    }

    array->capacity = capacity;
    array->elem_size = elem_size;
    array->init_fn = init_fn;
    array->init_ctx = init_ctx;
    array->destroy_fn = destroy_fn;

    for (size_t i = 0; i < capacity; i++) {
        array->states[i].store(VJ_LAZY_UNINIT);
    }

    return array;
}

void lazy_array_destroy_impl(VjLazyArray* array) {
    if (!array) return;

    if (array->destroy_fn) {
        for (size_t i = 0; i < array->capacity; i++) {
            if (atomic_load(&array->states[i]) == VJ_LAZY_READY && array->elements[i]) {
                array->destroy_fn(array->elements[i]);
            }
        }
    } else {
        for (size_t i = 0; i < array->capacity; i++) {
            if (atomic_load(&array->states[i]) == VJ_LAZY_READY) {
                vj_heap_free(array->elements[i]);
            }
        }
    }

    vj_heap_free(reinterpret_cast<void*>(array->elements));
    vj_heap_free(array->states);
    vj_heap_free(array);
}

void* lazy_array_get_impl(VjLazyArray* array, size_t index) {
    if (!array || index >= array->capacity) return nullptr;

    int state = atomic_load(&array->states[index]);
    if (state == VJ_LAZY_READY) {
        return array->elements[index];
    }

    int expected = VJ_LAZY_UNINIT;
    if (atomic_compare_exchange_strong(&array->states[index], &expected, VJ_LAZY_INITIALIZING)) {
        void* elem = array->init_fn(index, array->init_ctx);

        if (elem) {
            array->elements[index] = elem;
            atomic_store(&array->states[index], VJ_LAZY_READY);
        } else {
            atomic_store(&array->states[index], VJ_LAZY_ERROR);
        }

        return elem;
    }

    while ((state = atomic_load(&array->states[index])) == VJ_LAZY_INITIALIZING) {
#if defined(__x86_64__) || defined(__i386__)
        __asm__ volatile("pause");
#elif defined(__aarch64__)
        __asm__ volatile("yield");
#endif
    }

    return (state == VJ_LAZY_READY) ? array->elements[index] : nullptr;
}

void* lazy_array_get_if_ready_impl(const VjLazyArray* array, size_t index) {
    if (!array || index >= array->capacity) return nullptr;

    if (atomic_load(&array->states[index]) == VJ_LAZY_READY) {
        return array->elements[index];
    }

    return nullptr;
}

bool lazy_array_is_ready_impl(const VjLazyArray* array, size_t index) {
    if (!array || index >= array->capacity) return false;
    return atomic_load(&array->states[index]) == VJ_LAZY_READY;
}

size_t lazy_array_count_ready_impl(const VjLazyArray* array) {
    if (!array) return 0;

    size_t count = 0;
    for (size_t i = 0; i < array->capacity; i++) {
        if (atomic_load(&array->states[i]) == VJ_LAZY_READY) {
            count++;
        }
    }

    return count;
}

void lazy_array_prefetch_impl(VjLazyArray* array, size_t start, size_t count) {
    if (!array) return;

    size_t end = start + count;
    end = std::min(end, array->capacity);

    for (size_t i = start; i < end; i++) {
        lazy_array_get_impl(array, i);
    }
}

void* singleton_get_impl(VjLazySingleton* singleton, VjInitFn* init_fn, void* ctx,
                         VjDestroyFn* destroy_fn) {
    if (!singleton || !init_fn) return nullptr;

    void* instance = once_get_impl(&singleton->cell, init_fn, ctx);

    if (instance && singleton->destroy_fn == nullptr && destroy_fn) {
        singleton->destroy_fn = destroy_fn;
        singleton->next = singleton_head;
        singleton_head = singleton;
    }

    return instance;
}

void singleton_destroy_impl(VjLazySingleton* singleton) {
    if (!singleton) return;

    if (singleton->cell.value && singleton->destroy_fn) {
        singleton->destroy_fn(singleton->cell.value);
    }

    once_reset_impl(&singleton->cell);
    singleton->destroy_fn = nullptr;
}

void singleton_destroy_all_impl(void) {
    VjLazySingleton* current = singleton_head;

    while (current) {
        VjLazySingleton* next = current->next;

        if (current->cell.value && current->destroy_fn) {
            current->destroy_fn(current->cell.value);
        }

        once_reset_impl(&current->cell);
        current->destroy_fn = nullptr;
        current->next = nullptr;

        current = next;
    }

    singleton_head = nullptr;
}

VjDeferredQueue* deferred_create_impl(void) {
    return static_cast<VjDeferredQueue*>(vj_heap_calloc(1, sizeof(VjDeferredQueue)));
}

void deferred_destroy_impl(VjDeferredQueue* queue) {
    if (!queue) return;

    VjDeferredTask* task = queue->head;
    while (task) {
        VjDeferredTask* next = task->next;
        vj_heap_free(task);
        task = next;
    }

    vj_heap_free(queue);
}

bool deferred_add_impl(VjDeferredQueue* queue, VjInitFn* fn, void* ctx) {
    if (!queue || !fn || queue->processed) return false;

    VjDeferredTask* task = static_cast<VjDeferredTask*>(vj_heap_alloc(sizeof(VjDeferredTask)));
    if (!task) return false;

    task->fn = fn;
    task->ctx = ctx;
    task->next = nullptr;

    if (queue->tail) {
        queue->tail->next = task;
    } else {
        queue->head = task;
    }
    queue->tail = task;
    queue->count++;

    return true;
}

void deferred_process_impl(VjDeferredQueue* queue) {
    if (!queue || queue->processed) return;

    VjDeferredTask const* task = queue->head;
    while (task) {
        task->fn(task->ctx);
        task = task->next;
    }

    queue->processed = true;
}

size_t deferred_count_impl(const VjDeferredQueue* queue) {
    return queue ? queue->count : 0;
}

}  // namespace vj::runtime
