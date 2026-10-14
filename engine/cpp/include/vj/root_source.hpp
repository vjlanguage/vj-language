#pragma once

#include "vj/component_scalar_cfg_abi.h"

#include <new>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace vj::engine::cpp {

// All descriptors and borrowed storage remain stable for one synchronous
// enumeration on the execution owner. Enumeration must not execute user code,
// suspend, mutate frames, or initiate another collection.
// Sinks consume each span before returning and must not retain its storage.
// Callbacks report ordinary failures through bool/error; allocation exceptions
// are handled by materialization. Other exceptions are programming failures.
using RootSink = bool (*)(void*, std::span<const VjValue>, std::string&);
using RootEnumerator = bool (*)(const void*, RootSink, void*, std::string&);

struct RootSource {
    const RootSource* parent = nullptr;
    const void* context = nullptr;
    RootEnumerator enumerate = nullptr;
};

inline bool enumerate_root_sources(const RootSource* source, RootSink sink,
    void* sink_context, std::string& error) {
    if (!sink) {
        error = "root enumeration requires a sink";
        return false;
    }
    // Validate the entire chain before invoking any callbacks. Descriptors
    // are borrowed; pointer validity itself is the owner's lifetime contract.
    const RootSource* slow = source;
    const RootSource* fast = source;
    while (fast && fast->parent) {
        slow = slow->parent;
        fast = fast->parent->parent;
        if (slow == fast) {
            error = "root source chain contains a cycle";
            return false;
        }
    }
    for (auto* node = source; node; node = node->parent) {
        if (!node->enumerate) {
            error = "root source has no enumerator";
            return false;
        }
    }
    for (auto* node = source; node; node = node->parent) {
        if (!node->enumerate(node->context, sink, sink_context, error)) return false;
    }
    return true;
}

inline bool enumerate_root_span(const void* context, RootSink sink,
    void* sink_context, std::string& error) {
    if (!context) {
        error = "root span descriptor has no storage";
        return false;
    }
    return sink(sink_context, *static_cast<const std::span<const VjValue>*>(context), error);
}

// The existing heap tracer needs a flat vector. Materialize it once at the
// collection boundary, preserving the caller's previous output on failure.
inline bool materialize_root_sources(const RootSource* source,
    std::vector<VjValue>& output, std::string& error) {
    error.clear();
    try {
        std::vector<VjValue> pending;
        const auto append = [](void* context, std::span<const VjValue> roots,
                               std::string&) -> bool {
            auto& values = *static_cast<std::vector<VjValue>*>(context);
            values.insert(values.end(), roots.begin(), roots.end());
            return true;
        };
        if (!enumerate_root_sources(source, append, &pending, error)) return false;
        output.swap(pending);
        return true;
    } catch (const std::bad_alloc&) {
        error = "out of memory while enumerating root sources";
        return false;
    } catch (const std::length_error&) {
        error = "root source output exceeds vector capacity";
        return false;
    }
}

} // namespace vj::engine::cpp
