#pragma once

#include "vj/compiler_host_contract.hpp"
#include "vj/component_heap.hpp"
#include "vj/ecmascript_regexp.hpp"
#include "vj/value_construction.hpp"

#include <algorithm>

namespace vj::engine::cpp {

class ComponentRegExpResource final : public NativeResource {
public:
    explicit ComponentRegExpResource(std::unique_ptr<EcmascriptRegExp> expression)
        : expression_(std::move(expression)) {}

    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::RegExp);
    }

    EcmascriptRegExp& expression() const noexcept { return *expression_; }

private:
    std::unique_ptr<EcmascriptRegExp> expression_;
};

inline std::unique_ptr<ValueConstruction> prepare_regexp_match(ComponentHeap& heap,
    const std::shared_ptr<ConstructionRoots>& roots, std::uint32_t result_word, const EcmascriptRegExp& expression,
    const std::optional<RegExpMatch>& match, std::string& error) {
    auto output = ValueConstruction::create(heap.shapes(), roots, result_word, error);
    if (!output) return {};
    const auto& shapes = *heap.shapes();
    const auto& graph = shapes.graph();
    const auto nodes = graph.nodes();
    const auto layouts = shapes.layouts();
    const auto optional_shape = result_word - 1;
    const auto match_optional = component_optional_layout(shapes, optional_shape, error);
    if (!match_optional) return {};
    std::vector<std::uint64_t> words(layouts[optional_shape].words);
    if (!match) {
        if (!output->write({}, words, error)) return {};
        return output;
    }

    const auto field = [&](std::uint32_t shape, std::string_view name) {
        const auto& names = nodes[shape].field_names;
        return static_cast<std::size_t>(std::find(names.begin(), names.end(), name) - names.begin());
    };
    const auto match_shape = nodes[optional_shape].children[match_optional->child];
    const auto text_field = field(match_shape, "text");
    const auto array_field = field(match_shape, "captures");
    const auto match_units = field(match_shape, "codeUnits");
    const auto array_shape = nodes[match_shape].children[array_field];
    const auto capture_shape = nodes[array_shape].children[0];

    const auto string_word = *graph.identity(nodes[match_shape].children[text_field]);
    const auto array_word = *graph.identity(array_shape);
    const auto name = field(capture_shape, "name");
    const auto value = field(capture_shape, "value");
    const auto start = field(capture_shape, "start");
    const auto end = field(capture_shape, "end");
    const auto capture_units = field(capture_shape, "codeUnits");
    const auto value_optional = component_optional_layout(shapes, nodes[capture_shape].children[value], error);
    if (!value_optional) return {};
    const auto start_optional = component_optional_layout(shapes, nodes[capture_shape].children[start], error);
    if (!start_optional) return {};
    const auto end_optional = component_optional_layout(shapes, nodes[capture_shape].children[end], error);
    if (!end_optional) return {};

    const auto put_code_units = [&](std::span<std::uint64_t> destination, std::uint32_t shape,
        std::vector<std::uint64_t> units) {
        if (units.empty()) return true;
        const auto optional = component_optional_layout(shapes, shape, error);
        if (!optional) return false;
        const auto array = *graph.identity(nodes[shape].children[optional->child]);
        const auto count = units.size();
        const auto raw = heap.make_array_owned(array, count, std::move(units), error);
        if (!raw) return false;
        destination[0] = optional->present;
        destination[optional->payload_offset] = raw->payload;
        return true;
    };

    const auto count = expression.names().size();
    const auto components = heap.array_component_count(array_word, count, error);
    if (!components) return {};
    std::vector<std::uint64_t> captures(*components);
    const auto& capture_layout = layouts[capture_shape];
    std::optional<VjValue> empty_name;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& group_name = expression.names()[i];
        auto name_handle = group_name.empty() && empty_name
            ? empty_name : heap.make_string(string_word, group_name, error);
        if (!name_handle) return {};
        if (group_name.empty()) empty_name = name_handle;
        auto capture = std::span(captures).subspan(i * capture_layout.words, capture_layout.words);
        const auto offsets = capture_layout.child_offsets;
        capture[offsets[name]] = name_handle->payload;
        if (const auto span = match->spans[i + 1]) {
            auto captured = match->text(*span);
            const auto text_handle = heap.make_string_owned(string_word, std::move(captured.display), error);
            if (!text_handle) return {};
            if (!put_code_units(capture.subspan(offsets[capture_units]), nodes[capture_shape].children[capture_units],
                    std::move(captured.code_units))) return {};
            capture[offsets[value]] = value_optional->present;
            capture[offsets[value] + value_optional->payload_offset] = text_handle->payload;
            capture[offsets[start]] = start_optional->present;
            capture[offsets[start] + start_optional->payload_offset] = span->start;
            capture[offsets[end]] = end_optional->present;
            capture[offsets[end] + end_optional->payload_offset] = span->end;
        }
    }
    const auto all_captures = heap.make_array_owned(array_word, count, std::move(captures), error);
    if (!all_captures) return {};
    const auto span = *match->spans.front();
    auto matched = match->text(span);
    const auto text_handle = heap.make_string_owned(string_word, std::move(matched.display), error);
    if (!text_handle) return {};
    words[0] = match_optional->present;
    const auto payload = match_optional->payload_offset;
    const auto offsets = layouts[match_shape].child_offsets;
    words[payload + offsets[text_field]] = text_handle->payload;
    words[payload + offsets[field(match_shape, "start")]] = span.start;
    words[payload + offsets[field(match_shape, "end")]] = span.end;
    words[payload + offsets[array_field]] = all_captures->payload;
    if (!put_code_units(std::span(words).subspan(payload + offsets[match_units]),
            nodes[match_shape].children[match_units], std::move(matched.code_units))) return {};
    if (!output->write({}, words, error)) return {};
    return output;
}
} // namespace vj::engine::cpp
