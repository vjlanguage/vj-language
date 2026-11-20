#include "vj/component_json.hpp"
#include "vj/checked_host_nominal_shapes.hpp"
#include "yyjson.h"
#include <charconv>
#include <cmath>
#include <cstdio>
#include <limits>

namespace vj::engine::cpp {
namespace {
using Document = std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)>;
Document read(std::string_view text, yyjson_read_err& failure) {
    return Document(yyjson_read_opts(const_cast<char*>(text.data()), text.size(),
        YYJSON_READ_NOFLAG, nullptr, &failure), yyjson_doc_free);
}
struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
bool count_entries(yyjson_val* input, std::size_t& entries, unsigned depth, std::string& error) {
    if (depth > 512) { error = "JsonValue nesting exceeds the construction depth limit"; return false; }
    const auto add = [&](std::size_t amount) {
        if (amount > SIZE_MAX - entries) { error = "JSON allocation demand overflows"; return false; }
        entries += amount; return true;
    };
    if (yyjson_is_str(input)) return add(1);
    if (yyjson_is_arr(input)) {
        if (!add(1)) return false;
        auto iterator = yyjson_arr_iter_with(input);
        while (auto* item = yyjson_arr_iter_next(&iterator))
            if (!count_entries(item, entries, depth + 1, error)) return false;
        return true;
    }
    if (yyjson_is_obj(input)) {
        if (!add(1)) return false;
        auto iterator = yyjson_obj_iter_with(input);
        while (auto* key = yyjson_obj_iter_next(&iterator)) {
            if (!add(1) || !count_entries(yyjson_obj_iter_get_val(key), entries, depth + 1, error)) return false;
        }
    }
    return true;
}
void quote(std::string_view value, std::string& output) {
    constexpr char hex[] = "0123456789abcdef";
    output.push_back('"');
    std::size_t span_begin = 0;
    for (std::size_t index = 0; index < value.size(); ++index) {
        const auto c = static_cast<unsigned char>(value[index]);
        std::string_view escape;
        switch (c) {
        case '"': escape = "\\\""; break;
        case '\\': escape = "\\\\"; break;
        case '\b': escape = "\\b"; break;
        case '\f': escape = "\\f"; break;
        case '\n': escape = "\\n"; break;
        case '\r': escape = "\\r"; break;
        case '\t': escape = "\\t"; break;
        default: break;
        }
        if (!escape.empty()) {
            if (span_begin < index) output.append(value.data() + span_begin, index - span_begin);
            output.append(escape);
            span_begin = index + 1;
        } else if (c < 0x20) {
            if (span_begin < index) output.append(value.data() + span_begin, index - span_begin);
            output.append("\\u00");
            output.push_back(hex[c >> 4]);
            output.push_back(hex[c & 15]);
            span_begin = index + 1;
        }
    }
    if (span_begin < value.size()) output.append(value.data() + span_begin, value.size() - span_begin);
    output.push_back('"');
}
}

bool ComponentJson::enter(std::string& error) const {
    if (thread_ != std::this_thread::get_id() || busy_) {
        error = "component JSON requires its idle execution owner"; return false;
    }
    return true;
}

std::unique_ptr<ComponentJson> ComponentJson::bind(std::shared_ptr<ComponentHeap> heap,
    std::shared_ptr<const ComponentReferenceOwner> references,
    std::uint32_t value_word, std::uint32_t field_word, std::string& error) {
    error.clear();
    if (!heap || !references || !references->context || !references->validate ||
        references->value_arena != heap->arena_id() || !references->task_arena || !value_word || !field_word) {
        error = "component JSON requires retained heap/reference owners and shapes"; return {};
    }
    const auto& graph = heap->shapes()->graph();
    if (graph.identity(value_word - 1) != std::optional<std::uint32_t>(value_word) ||
        graph.identity(field_word - 1) != std::optional<std::uint32_t>(field_word)) {
        error = "component JSON shapes are not canonical"; return {};
    }
    const auto value = value_word - 1, field = field_word - 1;
    const auto nodes = graph.nodes();
    if (nodes[value].name != "JsonValue" || nodes[field].name != "JsonField" ||
        nodes[value].defining_module.empty() || nodes[value].defining_module != nodes[field].defining_module ||
        !nodes[value].has_declaration_offset || !nodes[field].has_declaration_offset ||
        heap->shapes()->layouts()[value].kind != ValueLayoutKind::Variant ||
        heap->shapes()->layouts()[field].kind != ValueLayoutKind::Record) {
        error = "component JSON requires checked nominal data layouts"; return {};
    }
    std::unordered_map<std::uint32_t, std::uint32_t> anchors{
        {static_cast<std::uint32_t>(VJCompilerHostType::JsonValue), value},
        {static_cast<std::uint32_t>(VJCompilerHostType::JsonField), field}};
    if (!validate_host_nominal_shapes(graph, anchors, error)) return {};
    auto result = std::unique_ptr<ComponentJson>(new ComponentJson(std::move(heap), std::move(references)));
    result->value_ = value; result->field_ = field;
    constexpr std::array<std::string_view, 7> names{"Null", "Bool", "Integer", "Float", "String", "Array", "Object"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        const auto at = static_cast<std::size_t>(std::find(nodes[value].field_names.begin(), nodes[value].field_names.end(), names[i]) - nodes[value].field_names.begin());
        result->tags_[i] = nodes[value].variant_tags[at]; result->payloads_[i] = nodes[value].children[at];
    }
    const auto key = static_cast<std::size_t>(std::find(nodes[field].field_names.begin(), nodes[field].field_names.end(), "key") - nodes[field].field_names.begin());
    const auto child = static_cast<std::size_t>(std::find(nodes[field].field_names.begin(), nodes[field].field_names.end(), "value") - nodes[field].field_names.begin());
    result->key_offset_ = result->heap_->shapes()->layouts()[field].child_offsets[key];
    result->value_offset_ = result->heap_->shapes()->layouts()[field].child_offsets[child];
    if (!result->heap_->array_component_count(*graph.identity(result->payloads_[5]), 0, error)) return {};
    return result;
}

bool ComponentJson::is_valid(std::string_view text, bool& output, std::string& error) {
    error.clear(); yyjson_read_err failure{};
    const auto document = read(text, failure);
    if (!document && failure.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
        error = "JSON validation allocation failed"; return false;
    }
    output = document != nullptr; return true;
}

bool ComponentJson::parse(std::string_view text, ValueConstruction& output, std::string& error) {
    error.clear(); if (!enter(error)) return false; Busy guard(busy_);
    auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::Json);
    if (!output.belongs_to(*heap_->shapes(), *references_, *heap_->shapes()->graph().identity(value_))) {
        error = "JSON destination differs from its exact shape/reference owners"; return false;
    }
    try {
        yyjson_read_err failure{};
        const auto document = read(text, failure);
        if (!document && failure.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
            error = "JSON parsing allocation failed"; return false;
        }
        std::vector<std::uint64_t> pending(heap_->shapes()->layouts()[value_].words);
        if (document) { if (!decode(yyjson_doc_get_root(document.get()), pending, 0, error)) return false; }
        else pending[0] = std::bit_cast<std::uint64_t>(tags_[0]);
        return output.write_unchecked(pending, error);
    } catch (const std::bad_alloc&) { error = "JSON value construction allocation failed"; return false; }
    catch (const std::length_error&) { error = "JSON value construction exceeds the container size limit"; return false; }
}

ComponentJson::BoundedParseResult ComponentJson::parse_bounded(
    std::string_view text, ValueConstruction& output, std::string& error) {
    error.clear(); if (!enter(error)) return BoundedParseResult::Failed; Busy guard(busy_);
    auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::Json);
    if (!output.belongs_to(*heap_->shapes(), *references_, *heap_->shapes()->graph().identity(value_))) {
        error = "JSON destination differs from its exact shape/reference owners";
        return BoundedParseResult::Failed;
    }
    try {
        yyjson_read_err failure{};
        const auto document = read(text, failure);
        if (!document && failure.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
            error = "JSON parsing allocation failed";
            return BoundedParseResult::Failed;
        }
        std::size_t demand = 0;
        if (document && !count_entries(yyjson_doc_get_root(document.get()), demand, 0, error))
            return BoundedParseResult::Failed;
        const auto available = heap_->available_entries(error);
        if (!available) return BoundedParseResult::Failed;
        if (demand > *available) {
            error.clear();
            return BoundedParseResult::InsufficientCapacity;
        }
        std::vector<std::uint64_t> pending(heap_->shapes()->layouts()[value_].words);
        if (document) {
            if (!decode(yyjson_doc_get_root(document.get()), pending, 0, error))
                return BoundedParseResult::Failed;
        } else {
            pending[0] = std::bit_cast<std::uint64_t>(tags_[0]);
        }
        return output.write_unchecked(pending, error)
            ? BoundedParseResult::Completed : BoundedParseResult::Failed;
    } catch (const std::bad_alloc&) {
        error = "JSON value construction allocation failed";
    } catch (const std::length_error&) {
        error = "JSON value construction exceeds the container size limit";
    }
    return BoundedParseResult::Failed;
}

bool ComponentJson::decode(yyjson_val* input, std::span<std::uint64_t> output, unsigned depth, std::string& error) {
    if (depth > 512) { error = "JsonValue nesting exceeds the construction depth limit"; return false; }
    std::fill(output.begin(), output.end(), 0);
    std::size_t kind = 0;
    const auto& graph = heap_->shapes()->graph();
    if (yyjson_is_null(input)) {}
    else if (yyjson_is_bool(input)) { kind = 1; output[1] = yyjson_get_bool(input) ? 1 : 0; }
    else if (yyjson_is_sint(input) || (yyjson_is_uint(input) && yyjson_get_uint(input) <= static_cast<std::uint64_t>(INT64_MAX))) {
        kind = 2; output[1] = std::bit_cast<std::uint64_t>(yyjson_is_sint(input) ? yyjson_get_sint(input) : static_cast<std::int64_t>(yyjson_get_uint(input)));
    } else if (yyjson_is_num(input)) {
        kind = 3; const auto number = yyjson_get_num(input);
        if (!std::isfinite(number)) { error = "JSON number is not finite"; return false; }
        output[1] = std::bit_cast<std::uint64_t>(number);
    } else if (yyjson_is_str(input)) {
        kind = 4;
        const auto value = heap_->make_string(*graph.identity(payloads_[4]), {yyjson_get_str(input), yyjson_get_len(input)}, error);
        if (!value) return false;
        output[1] = value->payload;
    } else if (yyjson_is_arr(input) || yyjson_is_obj(input)) {
        kind = yyjson_is_arr(input) ? 5 : 6;
        const auto count = kind == 5 ? yyjson_arr_size(input) : yyjson_obj_size(input);
        const auto array_word = *graph.identity(payloads_[kind]);
        const auto components = heap_->array_component_count(array_word, count, error); if (!components) return false;
        std::vector<std::uint64_t> elements(*components);
        const auto stride = heap_->shapes()->layouts()[kind == 5 ? value_ : field_].words;
        std::size_t cursor = 0;
        if (kind == 5) {
            auto iterator = yyjson_arr_iter_with(input);
            while (auto* item = yyjson_arr_iter_next(&iterator)) {
                if (!decode(item, std::span(elements).subspan(cursor, stride), depth + 1, error)) return false;
                cursor += stride;
            }
        } else {
            auto iterator = yyjson_obj_iter_with(input);
            while (auto* key = yyjson_obj_iter_next(&iterator)) {
                const auto name = heap_->make_string(*graph.identity(payloads_[4]), {yyjson_get_str(key), yyjson_get_len(key)}, error);
                if (!name) return false;
                elements[cursor + key_offset_] = name->payload;
                if (!decode(yyjson_obj_iter_get_val(key), std::span(elements).subspan(cursor + value_offset_, heap_->shapes()->layouts()[value_].words), depth + 1, error)) return false;
                cursor += stride;
            }
        }
        const auto value = heap_->make_array_owned_admitted(array_word, count, std::move(elements), error); if (!value) return false;
        output[1] = value->payload;
    } else { error = "JSON parser produced an unsupported node"; return false; }
    output[0] = std::bit_cast<std::uint64_t>(tags_[kind]); return true;
}

bool ComponentJson::stringify(std::span<const std::uint64_t> value, std::string& output, std::string& error) {
    error.clear(); if (!enter(error)) return false; Busy guard(busy_);
    try {
        std::string pending;
        if (!encode(value, pending, 0, error)) return false;
        output.swap(pending); return true;
    } catch (const std::bad_alloc&) { error = "JSON serialization allocation failed"; return false; }
    catch (const std::length_error&) { error = "JSON serialization exceeds the container size limit"; return false; }
}

bool ComponentJson::encode(std::span<const std::uint64_t> value, std::string& output, unsigned depth, std::string& error) const {
    if (depth > 512) { error = "JsonValue nesting exceeds the serialization depth limit"; return false; }
    if (value.size() != heap_->shapes()->layouts()[value_].words) { error = "JSON value component count differs"; return false; }
    const auto tag = std::bit_cast<std::int64_t>(value[0]);
    const auto found = std::find(tags_.begin(), tags_.end(), tag);
    if (found == tags_.end()) { error = "JsonValue has an unknown checked variant tag"; return false; }
    const auto kind = static_cast<std::size_t>(found - tags_.begin());
    if (!kind) { output += "null"; return true; }
    if (kind == 1) {
        if (value[1] > 1) { error = "JsonValue Bool payload is invalid"; return false; }
        output += value[1] ? "true" : "false"; return true;
    }
    if (kind == 2 || kind == 3) {
        char buffer[64]; std::to_chars_result formatted;
        if (kind == 2) formatted = std::to_chars(buffer, buffer + sizeof(buffer), std::bit_cast<std::int64_t>(value[1]));
        else {
            const auto number = std::bit_cast<double>(value[1]);
            if (!std::isfinite(number)) { error = "JSON cannot encode a non-finite number"; return false; }
            const int length = std::snprintf(buffer, sizeof(buffer), "%.17g", number);
            if (length < 0 || static_cast<std::size_t>(length) >= sizeof(buffer)) { error = "JsonValue number formatting failed"; return false; }
            output.append(buffer, static_cast<std::size_t>(length)); return true;
        }
        if (formatted.ec != std::errc{}) { error = "JsonValue number formatting failed"; return false; }
        output.append(buffer, formatted.ptr); return true;
    }
    const VjValue reference{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), value[1]};
    if (!heap_->validate(payloads_[kind], reference, error)) return false;
    if (kind == 4) {
        const auto text = heap_->string(reference, error); if (!text) return false;
        quote(*text, output); return true;
    }
    const auto count = heap_->array_count(reference, error); if (!count) return false;
    output.push_back(kind == 5 ? '[' : '{');
    for (std::size_t i = 0; i < *count; ++i) {
        if (i) output.push_back(',');
        const auto element = heap_->array_element(reference, i, error); if (!element) return false;
        if (kind == 5) { if (!encode(*element, output, depth + 1, error)) return false; }
        else {
            const auto key = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), (*element)[key_offset_]}, error); if (!key) return false;
            quote(*key, output); output.push_back(':');
            if (!encode(element->subspan(value_offset_, heap_->shapes()->layouts()[value_].words), output, depth + 1, error)) return false;
        }
    }
    output.push_back(kind == 5 ? ']' : '}'); return true;
}

} // namespace vj::engine::cpp
