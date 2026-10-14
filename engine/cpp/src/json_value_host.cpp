#include "vj/json_value_host.hpp"
#include "yyjson.h"
#include <limits>
#include <memory>

namespace vj::engine::cpp {
namespace {
using Document = std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)>;
Document read_document(std::string_view text, yyjson_read_err& failure) {
    // NOFLAG neither mutates input nor accepts nonstandard JSON or invalid UTF-8.
    return Document(yyjson_read_opts(const_cast<char*>(text.data()), text.size(),
        YYJSON_READ_NOFLAG, nullptr, &failure), yyjson_doc_free);
}
}

VjStatus JsonValueHost::is_valid(ValueStore& values, VjValue input,
    VjValue& output, std::string& error) {
    error.clear();
    auto text = values.string_view(input, error);
    if (!text) return VJ_STATUS_FAILED;
    yyjson_read_err failure{};
    const auto document = read_document(*text, failure);
    if (!document && failure.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
        error = "JSON validation allocation failed"; return VJ_STATUS_FAILED;
    }
    output = {VJ_VALUE_BOOL, 0, document ? 1u : 0u};
    return VJ_STATUS_OK;
}

VjStatus JsonValueHost::parse(ValueStore& values, VjValue input,
    VjValue& output, std::string& error) const {
    error.clear();
    if (!variant_layout_ || values.arena_id() != owner_) {
        error = "JsonParseValue received a foreign value owner"; return VJ_STATUS_FAILED;
    }
    try {
        auto text = values.string_view(input, error);
        if (!text) return VJ_STATUS_FAILED;
        yyjson_read_err failure{};
        const auto document = read_document(*text, failure);
        if (!document && failure.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
            error = "JSON parsing allocation failed"; return VJ_STATUS_FAILED;
        }
        const auto result = document
            ? decode(values, yyjson_doc_get_root(document.get()), 0, error)
            : values.make_variant(variant_layout_, tags_[0], std::nullopt, error);
        if (!result) return VJ_STATUS_FAILED;
        output = *result;
        return VJ_STATUS_OK;
    } catch (const std::bad_alloc&) {
        error = "JSON value construction allocation failed"; return VJ_STATUS_FAILED;
    } catch (const std::length_error&) {
        error = "JSON value construction exceeds the container size limit"; return VJ_STATUS_FAILED;
    }
}

std::optional<VjValue> JsonValueHost::decode(ValueStore& values, yyjson_val* input,
    unsigned depth, std::string& error) const {
    if (depth > 512) {
        error = "JsonValue nesting exceeds the construction depth limit"; return std::nullopt;
    }
    if (yyjson_is_null(input))
        return values.make_variant(variant_layout_, tags_[0], std::nullopt, error);
    std::optional<VjValue> payload;
    std::size_t kind = 0;
    if (yyjson_is_bool(input)) {
        kind = 1; payload = VjValue{VJ_VALUE_BOOL, 0, yyjson_get_bool(input) ? 1u : 0u};
    } else if (yyjson_is_sint(input) || (yyjson_is_uint(input) &&
            yyjson_get_uint(input) <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))) {
        kind = 2;
        const auto integer = yyjson_is_sint(input) ? yyjson_get_sint(input)
            : static_cast<std::int64_t>(yyjson_get_uint(input));
        payload = VjValue{VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(integer)};
    } else if (yyjson_is_num(input)) {
        kind = 3;
        const double number = yyjson_get_num(input);
        if (!std::isfinite(number)) {
            error = "JSON number is not finite"; return std::nullopt;
        }
        payload = VjValue{VJ_VALUE_FLOAT64, 0, std::bit_cast<std::uint64_t>(number)};
    } else if (yyjson_is_str(input)) {
        kind = 4;
        payload = values.make_string({yyjson_get_str(input), yyjson_get_len(input)}, error);
    } else if (yyjson_is_arr(input)) {
        kind = 5;
        std::vector<VjValue> items;
        items.reserve(yyjson_arr_size(input));
        yyjson_arr_iter iterator = yyjson_arr_iter_with(input);
        while (auto* item = yyjson_arr_iter_next(&iterator)) {
            auto value = decode(values, item, depth + 1, error);
            if (!value) return std::nullopt;
            items.push_back(*value);
        }
        payload = values.make_typed_array(array_layout_, items, error);
    } else if (yyjson_is_obj(input)) {
        kind = 6;
        std::vector<VjValue> fields;
        fields.reserve(yyjson_obj_size(input));
        yyjson_obj_iter iterator = yyjson_obj_iter_with(input);
        while (auto* key = yyjson_obj_iter_next(&iterator)) {
            auto name = values.make_string({yyjson_get_str(key), yyjson_get_len(key)}, error);
            if (!name) return std::nullopt;
            auto value = decode(values, yyjson_obj_iter_get_val(key), depth + 1, error);
            if (!value) return std::nullopt;
            std::array<VjValue, 2> members{};
            members[field_indices_[0]] = *name;
            members[field_indices_[1]] = *value;
            auto field = values.make_record(field_layout_, members, error);
            if (!field) return std::nullopt;
            fields.push_back(*field);
        }
        payload = values.make_typed_array(object_layout_, fields, error);
    } else {
        error = "JSON parser produced an unsupported node"; return std::nullopt;
    }
    if (!payload) return std::nullopt;
    return values.make_variant(variant_layout_, tags_[kind], payload, error);
}
}
