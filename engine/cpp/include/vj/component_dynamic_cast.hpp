#pragma once

#include "vj/component_heap.hpp"
#include "vj/component_value_walk.hpp"

namespace vj::engine::cpp {

inline bool cast_dynamic_value(ComponentHeap& heap, std::uint32_t source,
    std::span<const std::uint64_t> words, std::uint32_t target,
    std::vector<std::uint64_t>& output, std::string& error, unsigned depth = 0) {
    const auto& shapes = *heap.shapes();
    const auto& graph = shapes.graph();
    if (depth > 512 || source >= graph.nodes().size() || target >= graph.nodes().size() ||
        words.size() != shapes.layouts()[source].words) {
        error = "dynamic cast has an invalid shape or nesting depth"; return false;
    }
    if (graph.equivalent(source, target)) {
        output.assign(words.begin(), words.end()); return true;
    }
    const auto& from = graph.nodes()[source];
    const auto& to = graph.nodes()[target];
    if (from.kind == IR_TYPE_ANY) {
        const auto inner = heap.any_view(source, {VJ_VALUE_HEAP_HANDLE, heap.arena_id(), words[0]}, error);
        if (!inner) return false;
        return cast_dynamic_value(heap, inner->dynamic_type_word - 1, inner->words, target, output, error, depth + 1);
    }
    if (to.kind == IR_TYPE_ANY) {
        const auto boxed = heap.make_any(*graph.identity(target), *graph.identity(source), words, error);
        if (!boxed) return false;
        output.assign(1, boxed->payload); return true;
    }
    if (to.kind == IR_TYPE_NULLABLE || to.kind == IR_TYPE_UNION) {
        const auto optional = component_optional_layout(shapes, target, error);
        if (!optional) return false;
        output.assign(shapes.layouts()[target].words, 0);
        if (from.kind == IR_TYPE_NULL) { output[0] = optional->absent; return true; }
        const auto child = to.children[optional->child];
        std::vector<std::uint64_t> converted;
        if (!cast_dynamic_value(heap, source, words, child, converted, error, depth + 1)) return false;
        output[0] = optional->present;
        std::copy(converted.begin(), converted.end(), output.begin() + optional->payload_offset);
        return true;
    }
    if (from.kind == IR_TYPE_ARRAY && to.kind == IR_TYPE_ARRAY) {
        const auto array = heap.array_view(source, {VJ_VALUE_HEAP_HANDLE, heap.arena_id(), words[0]}, error);
        if (!array) return false;
        if (to.array_fixed_length && to.array_length != array->size()) {
            error = "dynamic array cast has an incompatible length"; return false;
        }
        std::vector<std::uint64_t> elements;
        for (std::size_t index = 0; index < array->size(); ++index) {
            const auto value = array->get(index);
            if (!value) { error = "dynamic array cast element is missing"; return false; }
            std::vector<std::uint64_t> converted;
            if (!cast_dynamic_value(heap, from.children[0], *value, to.children[0], converted, error, depth + 1)) return false;
            elements.insert(elements.end(), converted.begin(), converted.end());
        }
        const auto copy = heap.make_array_owned(*graph.identity(target), array->size(), std::move(elements), error);
        if (!copy) return false;
        output.assign(1, copy->payload); return true;
    }
    error = "Any cast target differs from its dynamic type"; return false;
}

}
