#pragma once

#include <cstddef>
#include <cstdint>

#include "vj/cache_opt.hpp"

struct VjAsyncContext;
struct GC;
struct GCObject;

namespace vj::runtime {

using VoidCallback = void (*)(void*);
using UserDataCallback = void (*)(void* user_data);
using ChunkCallback = void (*)(size_t start, size_t end, void* ctx);
using IndexCallback = void (*)(size_t index, void* user_data);
using VoidJobEnqueueFn = bool (*)(VoidCallback job, void* arg);

using AsyncCallback = void(void* result, void* error, void* user_data);
using AsyncTaskFn = void(VjAsyncContext* ctx, void* arg);
using PollFn = bool(void* user_data);

using MapFn = void (*)(void* input, void* output, void* user_data);
using FilterFn = bool (*)(const void* element, void* user_data);
using ReduceFn = void (*)(const void* left, const void* right, void* output, void* user_data);
using ForEachFn = void (*)(void* element, size_t index, void* user_data);
using CompareFn = int (*)(const void* a, const void* b, void* user_data);
using GenerateFn = void (*)(size_t index, void* output, void* user_data);
using ScanFn = void (*)(const void* left, const void* right, void* output, void* user_data);

using JsPromiseRootCallback = void(uint64_t bits, void* ctx);
using CacheHashFn = VjCacheHashFn;
using CacheEqualityFn = VjCacheEqualityFn;
using GcMarkCallback = void(GC* gc, GCObject* object);
using GcFinalizer = void(GC* gc, GCObject* object);

}  // namespace vj::runtime
