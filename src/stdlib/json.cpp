/**
 * @file json.cpp
 * @brief JSON parsing and serialization implementation (wraps yyjson)
 *
 * All VjJson API functions delegate to the vendored yyjson library.
 * VjJsonValue is a thin opaque wrapper around yyjson mutable values.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/json.hpp"
#include "vj/json_stdlib_impl.hpp"

#include <cstdlib>
#include <cstdint>

#include <cmath>
#include <cstring>
#include <cstdio>
#include <cctype>
#include <limits>

#include "vendor/yyjson/src/yyjson.h"

struct VjJsonValue {
    yyjson_mut_doc* doc;
    yyjson_mut_val* node;
    bool owned;
};

static VjJsonValue* wrap_owned_doc(yyjson_mut_doc* doc) {
    if (!doc) return nullptr;
    VjJsonValue* v = static_cast<VjJsonValue*>(vj_heap_alloc(sizeof(VjJsonValue)));
    if (!v) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    v->doc = doc;
    v->node = yyjson_mut_doc_get_root(doc);
    v->owned = true;
    return v;
}

static VjJsonValue* wrap_borrowed(yyjson_mut_doc* doc, yyjson_mut_val* node) {
    if (!doc || !node) return nullptr;
    VjJsonValue* v = static_cast<VjJsonValue*>(vj_heap_alloc(sizeof(VjJsonValue)));
    if (!v) return nullptr;
    v->doc = doc;
    v->node = node;
    v->owned = false;
    return v;
}

#define vj_json_null vj_json_null_impl
#define vj_json_bool vj_json_bool_impl
#define vj_json_number vj_json_number_impl
#define vj_json_integer vj_json_integer_impl
#define vj_json_string vj_json_string_impl
#define vj_json_string_n vj_json_string_n_impl
#define vj_json_array vj_json_array_impl
#define vj_json_object vj_json_object_impl
#define vj_json_free vj_json_free_impl
#define vj_json_result_free vj_json_result_free_impl
#define vj_json_parse vj_json_parse_impl
#define vj_json_parse_n vj_json_parse_n_impl
#define vj_json_array_push vj_json_array_push_impl
#define vj_json_array_add_object vj_json_array_add_object_impl
#define vj_json_array_get vj_json_array_get_impl
#define vj_json_array_length vj_json_array_length_impl
#define vj_json_array_set vj_json_array_set_impl
#define vj_json_object_set vj_json_object_set_impl
#define vj_json_object_add_string vj_json_object_add_string_impl
#define vj_json_object_add_string_n vj_json_object_add_string_n_impl
#define vj_json_object_add_integer vj_json_object_add_integer_impl
#define vj_json_object_add_number vj_json_object_add_number_impl
#define vj_json_object_add_null vj_json_object_add_null_impl
#define vj_json_object_add_bool vj_json_object_add_bool_impl
#define vj_json_object_add_object vj_json_object_add_object_impl
#define vj_json_object_add_array vj_json_object_add_array_impl
#define vj_json_object_get vj_json_object_get_impl
#define vj_json_object_get_string vj_json_object_get_string_impl
#define vj_json_object_get_string_length vj_json_object_get_string_length_impl
#define vj_json_object_has vj_json_object_has_impl
#define vj_json_object_remove vj_json_object_remove_impl
#define vj_json_object_size vj_json_object_size_impl
#define vj_json_object_key_at vj_json_object_key_at_impl
#define vj_json_object_key_view vj_json_object_key_view_impl
#define vj_json_object_copy_scalar_entry vj_json_object_copy_scalar_entry_impl
#define vj_json_object_write_entry vj_json_object_write_entry_impl
#define vj_json_write_value vj_json_write_value_impl
#define vj_json_type vj_json_type_impl
#define vj_json_is_null vj_json_is_null_impl
#define vj_json_is_bool vj_json_is_bool_impl
#define vj_json_is_number vj_json_is_number_impl
#define vj_json_is_string vj_json_is_string_impl
#define vj_json_is_array vj_json_is_array_impl
#define vj_json_is_object vj_json_is_object_impl
#define vj_json_get_bool vj_json_get_bool_impl
#define vj_json_get_number vj_json_get_number_impl
#define vj_json_get_string vj_json_get_string_impl
#define vj_json_get_string_length vj_json_get_string_length_impl
#define vj_json_stringify vj_json_stringify_impl
#define vj_json_stringify_n vj_json_stringify_n_impl
#define vj_json_stringify_pretty vj_json_stringify_pretty_impl
#define vj_json_get_path vj_json_get_path_impl
#define vj_json_clone vj_json_clone_impl

#define vj_json_merge_values vj_json_merge_values_impl
#define vj_json_equals vj_json_equals_impl

namespace vj::stdlib {


VjJsonValue* vj_json_null(void) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* val = yyjson_mut_null(doc);
    if (!val) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, val);
    return wrap_owned_doc(doc);
}

VjJsonValue* vj_json_bool(bool value) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* val = yyjson_mut_bool(doc, value);
    if (!val) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, val);
    return wrap_owned_doc(doc);
}

VjJsonValue* vj_json_number(double value) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* val = nullptr;
    if (std::isfinite(value) &&
        value >= static_cast<double>(std::numeric_limits<int64_t>::min()) &&
        value <= static_cast<double>(std::numeric_limits<int64_t>::max()) &&
        std::trunc(value) == value) {
        val = yyjson_mut_sint(doc, static_cast<int64_t>(value));
    } else {
        val = yyjson_mut_real(doc, value);
    }
    if (!val) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, val);
    return wrap_owned_doc(doc);
}

VjJsonValue* vj_json_integer(int64_t value) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* val = yyjson_mut_sint(doc, value);
    if (!val) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, val);
    return wrap_owned_doc(doc);
}

VjJsonValue* vj_json_string(const char* value) {
    if (!value) return nullptr;
    return vj_json_string_n(value, strlen(value));
}

VjJsonValue* vj_json_string_n(const char* value, size_t len) {
    if (!value) return nullptr;
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* val = yyjson_mut_strncpy(doc, value, len);
    if (!val) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, val);
    return wrap_owned_doc(doc);
}

VjJsonValue* vj_json_array(void) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* val = yyjson_mut_arr(doc);
    if (!val) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, val);
    return wrap_owned_doc(doc);
}

VjJsonValue* vj_json_object(void) {
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* val = yyjson_mut_obj(doc);
    if (!val) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, val);
    return wrap_owned_doc(doc);
}

void vj_json_free(VjJsonValue* value) {
    if (!value) return;
    if (value->owned && value->doc) {
        yyjson_mut_doc_free(value->doc);
    }
    vj_heap_free(value);
}

void vj_json_result_free(VjJsonResult* result) {
    if (!result) return;
    vj_json_free(result->value);
    vj_heap_free(result->error);
    result->value = nullptr;
    result->error = nullptr;
}

VjJsonResult vj_json_parse(const char* json) {
    VjJsonResult result = { nullptr, nullptr, 0 };
    if (!json) {
        result.error = vj_heap_strdup("nullptr input");
        return result;
    }

    yyjson_read_err err = {};
    yyjson_doc* imut = yyjson_read_opts(const_cast<char*>(json), strlen(json), 0, nullptr, &err);
    if (!imut) {
        result.error_pos = err.pos;
        if (err.msg) {
            char msg[256];
            snprintf(msg, sizeof(msg), "JSON parse error at position %zu: %s", err.pos, err.msg);
            result.error = vj_heap_strdup(msg);
        } else {
            result.error = vj_heap_strdup("JSON parse error");
        }
        return result;
    }

    yyjson_mut_doc* mdoc = yyjson_doc_mut_copy(imut, nullptr);
    yyjson_doc_free(imut);
    if (!mdoc) {
        result.error = vj_heap_strdup("JSON parse error: failed to create mutable document");
        return result;
    }
    result.value = wrap_owned_doc(mdoc);
    return result;
}

VjJsonResult vj_json_parse_n(const char* json, size_t len) {
    VjJsonResult result = { nullptr, nullptr, 0 };
    if (!json) {
        result.error = vj_heap_strdup("nullptr input");
        return result;
    }

    yyjson_read_err err = {};
    yyjson_doc* imut = yyjson_read_opts(const_cast<char*>(json), len, 0, nullptr, &err);
    if (!imut) {
        result.error_pos = err.pos;
        if (err.msg) {
            char msg[256];
            snprintf(msg, sizeof(msg), "JSON parse error at position %zu: %s", err.pos, err.msg);
            result.error = vj_heap_strdup(msg);
        } else {
            result.error = vj_heap_strdup("JSON parse error");
        }
        return result;
    }

    yyjson_mut_doc* mdoc = yyjson_doc_mut_copy(imut, nullptr);
    yyjson_doc_free(imut);
    if (!mdoc) {
        result.error = vj_heap_strdup("JSON parse error: failed to create mutable document");
        return result;
    }
    result.value = wrap_owned_doc(mdoc);
    return result;
}

bool vj_json_array_push(VjJsonValue* array, VjJsonValue* value) {
    if (!array || !array->node || !yyjson_mut_is_arr(array->node)) return false;
    if (!value || !value->node) return false;

    yyjson_mut_val* copy = yyjson_mut_val_mut_copy(array->doc, value->node);
    vj_json_free(value); // API takes ownership regardless of append result
    if (!copy) return false;

    return yyjson_mut_arr_append(array->node, copy);
}

VjJsonValue* vj_json_array_add_object(VjJsonValue* array) {
    if (!array || !array->doc || !array->node || !yyjson_mut_is_arr(array->node)) return nullptr;
    yyjson_mut_val* child = yyjson_mut_obj(array->doc);
    if (!child || !yyjson_mut_arr_append(array->node, child)) return nullptr;
    return wrap_borrowed(array->doc, child);
}

VjJsonValue* vj_json_array_get(const VjJsonValue* array, size_t index) {
    if (!array || !array->node || !yyjson_mut_is_arr(array->node)) return nullptr;
    yyjson_mut_val* item = yyjson_mut_arr_get(array->node, index);
    if (!item) return nullptr;
    return wrap_borrowed(array->doc, item);
}

size_t vj_json_array_length(const VjJsonValue* array) {
    if (!array || !array->node || !yyjson_mut_is_arr(array->node)) return 0;
    return yyjson_mut_arr_size(array->node);
}

bool vj_json_array_set(VjJsonValue* array, size_t index, VjJsonValue* value) {
    if (!array || !array->node || !yyjson_mut_is_arr(array->node)) return false;
    if (!value || !value->node) return false;

    yyjson_mut_val* copy = yyjson_mut_val_mut_copy(array->doc, value->node);
    vj_json_free(value);
    if (!copy) return false;

    size_t len = yyjson_mut_arr_size(array->node);
    if (index < len) {
        return yyjson_mut_arr_replace(array->node, index, copy) != nullptr;
    }

    while (len < index) {
        yyjson_mut_val* gap = yyjson_mut_null(array->doc);
        if (!gap || !yyjson_mut_arr_append(array->node, gap)) return false;
        len++;
    }

    return yyjson_mut_arr_append(array->node, copy);
}

bool vj_json_object_set(VjJsonValue* object, const char* key, VjJsonValue* value) {
    return key && vj_json_object_set_key_n_impl(object, key, strlen(key), value);
}

bool vj_json_object_set_key_n_impl(VjJsonValue* object, const char* key, size_t key_length,
                                  VjJsonValue* value) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node)) return false;
    if (!key || !value || !value->node) return false;

    yyjson_mut_val* key_val = yyjson_mut_strncpy(object->doc, key, key_length);
    yyjson_mut_val* val_copy = yyjson_mut_val_mut_copy(object->doc, value->node);
    vj_json_free(value); // API takes ownership regardless of set result
    if (!key_val || !val_copy) return false;

    return yyjson_mut_obj_put(object->node, key_val, val_copy); // NOLINT(readability-suspicious-call-argument): yyjson API is key then value.
}


bool vj_json_object_add_string(VjJsonValue* object, const char* key, const char* value) {
    return value ? vj::stdlib::vj_json_object_add_string_n_impl(
                       object, key, value, strlen(value)) : false;
}

bool vj_json_object_add_string_n(VjJsonValue* object, const char* key, const char* value,
                                 size_t length) {
    if (!object || !object->doc || !object->node || !yyjson_mut_is_obj(object->node) ||
        !key || (!value && length != 0)) {
        return false;
    }
    yyjson_mut_val* key_value = yyjson_mut_strcpy(object->doc, key);
    yyjson_mut_val* string_value = yyjson_mut_strncpy(object->doc, value ? value : "", length);
    if (!key_value || !string_value) return false;
    return yyjson_mut_obj_put(object->node, key_value, string_value);
}

bool vj_json_object_add_integer(VjJsonValue* object, const char* key, int64_t value) {
    if (!object || !object->doc || !object->node || !yyjson_mut_is_obj(object->node) || !key) {
        return false;
    }
    yyjson_mut_val* key_value = yyjson_mut_strcpy(object->doc, key);
    yyjson_mut_val* integer_value = yyjson_mut_sint(object->doc, value);
    if (!key_value || !integer_value) return false;
    return yyjson_mut_obj_put(object->node, key_value, integer_value);
}

bool vj_json_object_add_number(VjJsonValue* object, const char* key, double value) {
    if (!object || !object->doc || !object->node || !yyjson_mut_is_obj(object->node) || !key) {
        return false;
    }
    yyjson_mut_val* key_value = yyjson_mut_strcpy(object->doc, key);
    yyjson_mut_val* number_value = yyjson_mut_real(object->doc, value);
    if (!key_value || !number_value) return false;
    return yyjson_mut_obj_put(object->node, key_value, number_value);
}

bool vj_json_object_add_null(VjJsonValue* object, const char* key) {
    if (!object || !object->doc || !object->node || !yyjson_mut_is_obj(object->node) || !key) {
        return false;
    }
    yyjson_mut_val* key_value = yyjson_mut_strcpy(object->doc, key);
    yyjson_mut_val* null_value = yyjson_mut_null(object->doc);
    if (!key_value || !null_value) return false;
    return yyjson_mut_obj_put(object->node, key_value, null_value);
}

bool vj_json_object_add_bool(VjJsonValue* object, const char* key, bool value) {
    if (!object || !object->doc || !object->node || !yyjson_mut_is_obj(object->node) || !key) {
        return false;
    }
    yyjson_mut_val* key_value = yyjson_mut_strcpy(object->doc, key);
    yyjson_mut_val* bool_value = yyjson_mut_bool(object->doc, value);
    if (!key_value || !bool_value) return false;
    return yyjson_mut_obj_put(object->node, key_value, bool_value);
}

VjJsonValue* vj_json_object_add_object(VjJsonValue* object, const char* key) {
    if (!object || !object->doc || !object->node || !yyjson_mut_is_obj(object->node) || !key) {
        return nullptr;
    }
    yyjson_mut_val* key_value = yyjson_mut_strcpy(object->doc, key);
    yyjson_mut_val* child = yyjson_mut_obj(object->doc);
    if (!key_value || !child || !yyjson_mut_obj_put(object->node, key_value, child)) {
        return nullptr;
    }
    return wrap_borrowed(object->doc, child);
}

VjJsonValue* vj_json_object_add_array(VjJsonValue* object, const char* key) {
    if (!object || !object->doc || !object->node || !yyjson_mut_is_obj(object->node) || !key) {
        return nullptr;
    }
    yyjson_mut_val* key_value = yyjson_mut_strcpy(object->doc, key);
    yyjson_mut_val* child = yyjson_mut_arr(object->doc);
    if (!key_value || !child || !yyjson_mut_obj_put(object->node, key_value, child)) {
        return nullptr;
    }
    return wrap_borrowed(object->doc, child);
}

VjJsonValue* vj_json_object_get(const VjJsonValue* object, const char* key) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node) || !key) return nullptr;
    yyjson_mut_val* item = yyjson_mut_obj_get(object->node, key);
    if (!item) return nullptr;
    return wrap_borrowed(object->doc, item);
}

const char* vj_json_object_get_string(const VjJsonValue* object, const char* key) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node) || !key) return nullptr;
    yyjson_mut_val* item = yyjson_mut_obj_get(object->node, key);
    if (!item || !yyjson_mut_is_str(item)) return nullptr;
    return yyjson_mut_get_str(item);
}

size_t vj_json_object_get_string_length(const VjJsonValue* object, const char* key) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node) || !key) return 0;
    yyjson_mut_val* item = yyjson_mut_obj_get(object->node, key);
    if (!item || !yyjson_mut_is_str(item)) return 0;
    return yyjson_mut_get_len(item);
}

bool vj_json_object_has(const VjJsonValue* object, const char* key) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node) || !key) return false;
    return yyjson_mut_obj_get(object->node, key) != nullptr;
}

bool vj_json_object_remove(VjJsonValue* object, const char* key) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node) || !key) return false;
    return yyjson_mut_obj_remove_str(object->node, key) != nullptr;
}

size_t vj_json_object_size(const VjJsonValue* object) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node)) return 0;
    return yyjson_mut_obj_size(object->node);
}

bool vj_json_object_visit_impl(const VjJsonValue* object, void* context,
                               VjJsonEntryCallback callback) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node) || !callback) {
        return false;
    }
    yyjson_mut_obj_iter iter = yyjson_mut_obj_iter_with(object->node);
    while (yyjson_mut_val* key = yyjson_mut_obj_iter_next(&iter)) {
        VjJsonValue child{object->doc, yyjson_mut_obj_iter_get_val(key), false};
        if (!callback(context, yyjson_mut_get_str(key), yyjson_mut_get_len(key), &child)) {
            return false;
        }
    }
    return true;
}

VjJsonValue* vj_json_object_key_at(const VjJsonValue* object, size_t index) {
    if (!object || !object->node || !yyjson_mut_is_obj(object->node)) return nullptr;

    yyjson_mut_obj_iter iter = yyjson_mut_obj_iter_with(object->node);
    while (yyjson_mut_val* iter_key = yyjson_mut_obj_iter_next(&iter)) {
        if (iter.idx - 1 == index) {
            yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
            if (!doc) return nullptr;
            yyjson_mut_val* copy = yyjson_mut_val_mut_copy(doc, iter_key);
            if (!copy) {
                yyjson_mut_doc_free(doc);
                return nullptr;
            }
            yyjson_mut_doc_set_root(doc, copy);
            return wrap_owned_doc(doc);
        }
    }

    return nullptr;
}

bool vj_json_object_key_view(const VjJsonValue* object, size_t index, const char** key,
                             size_t* key_length) {
    if (key) *key = nullptr;
    if (key_length) *key_length = 0;
    if (!object || !object->node || !yyjson_mut_is_obj(object->node) || !key || !key_length) {
        return false;
    }

    yyjson_mut_obj_iter iter = yyjson_mut_obj_iter_with(object->node);
    while (yyjson_mut_val* iter_key = yyjson_mut_obj_iter_next(&iter)) {
        if (iter.idx - 1 != index) continue;
        if (!yyjson_mut_is_str(iter_key)) return false;
        *key = yyjson_mut_get_str(iter_key);
        *key_length = yyjson_mut_get_len(iter_key);
        return *key != nullptr;
    }

    return false;
}

bool vj_json_object_copy_scalar_entry(VjJsonValue* target, const VjJsonValue* source,
                                      size_t index) {
    if (!target || !target->doc || !target->node || !yyjson_mut_is_obj(target->node) ||
        !source || !source->node || !yyjson_mut_is_obj(source->node)) {
        return false;
    }

    yyjson_mut_obj_iter iter = yyjson_mut_obj_iter_with(source->node);
    while (yyjson_mut_val* iter_key = yyjson_mut_obj_iter_next(&iter)) {
        if (iter.idx - 1 != index) continue;
        yyjson_mut_val* const source_value = yyjson_mut_obj_iter_get_val(iter_key);
        if (!yyjson_mut_is_str(iter_key) || !source_value || yyjson_mut_is_arr(source_value) ||
            yyjson_mut_is_obj(source_value)) {
            return false;
        }
        yyjson_mut_val* const target_key = yyjson_mut_strncpy(
            target->doc, yyjson_mut_get_str(iter_key), yyjson_mut_get_len(iter_key));
        yyjson_mut_val* const target_value = yyjson_mut_val_mut_copy(target->doc, source_value);
        if (!target_key || !target_value) return false;
        return yyjson_mut_obj_put(target->node, target_key, target_value);
    }

    return false;
}

static bool vj_json_write_chunk(void* context, VjJsonWriteCallback callback,
                                const char* data, size_t length) {
    return callback && callback(context, data, length);
}

static bool vj_json_write_string(void* context, VjJsonWriteCallback callback,
                                 const char* data, size_t length) {
    static constexpr char hex[] = "0123456789ABCDEF";
    if (!data && length != 0) return false;
    data = data ? data : "";
    if (!vj_json_write_chunk(context, callback, "\"", 1)) return false;

    size_t chunk_start = 0;
    for (size_t index = 0; index < length;) {
        unsigned char const value = static_cast<unsigned char>(data[index]);
        size_t sequence_length = 1;
        if (value >= 0x80) {
            uint32_t codepoint = 0;
            if (value >= 0xC2 && value <= 0xDF) {
                sequence_length = 2;
                codepoint = value & 0x1F;
            } else if (value >= 0xE0 && value <= 0xEF) {
                sequence_length = 3;
                codepoint = value & 0x0F;
            } else if (value >= 0xF0 && value <= 0xF4) {
                sequence_length = 4;
                codepoint = value & 0x07;
            } else {
                return false;
            }
            if (index + sequence_length > length) return false;
            for (size_t offset = 1; offset < sequence_length; ++offset) {
                unsigned char const continuation = static_cast<unsigned char>(data[index + offset]);
                if ((continuation & 0xC0) != 0x80) return false;
                codepoint = (codepoint << 6) | (continuation & 0x3F);
            }
            if ((sequence_length == 2 && codepoint < 0x80) ||
                (sequence_length == 3 && codepoint < 0x800) ||
                (sequence_length == 4 && codepoint < 0x10000) ||
                codepoint > 0x10FFFF ||
                (codepoint >= 0xD800 && codepoint <= 0xDFFF)) {
                return false;
            }
            index += sequence_length;
            continue;
        }

        const char* escape = nullptr;
        size_t escape_length = 0;
        switch (value) {
            case '"': escape = "\\\""; escape_length = 2; break;
            case '\\': escape = "\\\\"; escape_length = 2; break;
            case '\b': escape = "\\b"; escape_length = 2; break;
            case '\f': escape = "\\f"; escape_length = 2; break;
            case '\n': escape = "\\n"; escape_length = 2; break;
            case '\r': escape = "\\r"; escape_length = 2; break;
            case '\t': escape = "\\t"; escape_length = 2; break;
            default: break;
        }
        if (!escape && value < 0x20) {
            char encoded[6] = {'\\', 'u', '0', '0', hex[value >> 4], hex[value & 0x0F]};
            if (!vj_json_write_chunk(context, callback, data + chunk_start, index - chunk_start) ||
                !vj_json_write_chunk(context, callback, encoded, sizeof(encoded))) {
                return false;
            }
            ++index;
            chunk_start = index;
        } else if (escape) {
            if (!vj_json_write_chunk(context, callback, data + chunk_start, index - chunk_start) ||
                !vj_json_write_chunk(context, callback, escape, escape_length)) {
                return false;
            }
            ++index;
            chunk_start = index;
        } else {
            ++index;
        }
    }

    return vj_json_write_chunk(context, callback, data + chunk_start, length - chunk_start) &&
           vj_json_write_chunk(context, callback, "\"", 1);
}

static bool vj_json_write_node(yyjson_mut_val* value, void* context,
                               VjJsonWriteCallback callback) {
    if (!value || !callback) return false;
    if (yyjson_mut_is_raw(value)) {
        const char* raw = yyjson_mut_get_raw(value);
        return raw && vj_json_write_chunk(context, callback, raw, yyjson_mut_get_len(value));
    }
    if (yyjson_mut_is_null(value)) return vj_json_write_chunk(context, callback, "null", 4);
    if (yyjson_mut_is_bool(value)) {
        return yyjson_mut_get_bool(value)
            ? vj_json_write_chunk(context, callback, "true", 4)
            : vj_json_write_chunk(context, callback, "false", 5);
    }
    if (yyjson_mut_is_num(value)) {
        if (yyjson_mut_is_real(value) && !std::isfinite(yyjson_mut_get_real(value))) return false;
        char buffer[40];
        char* const end = yyjson_mut_write_number(value, buffer);
        return end && vj_json_write_chunk(context, callback, buffer,
                                           static_cast<size_t>(end - buffer));
    }
    if (yyjson_mut_is_str(value)) {
        return vj_json_write_string(context, callback, yyjson_mut_get_str(value),
                                    yyjson_mut_get_len(value));
    }
    if (yyjson_mut_is_arr(value)) {
        if (!vj_json_write_chunk(context, callback, "[", 1)) return false;
        bool first = true;
        yyjson_mut_arr_iter iter = yyjson_mut_arr_iter_with(value);
        while (yyjson_mut_val* item = yyjson_mut_arr_iter_next(&iter)) {
            if (!first && !vj_json_write_chunk(context, callback, ",", 1)) return false;
            first = false;
            if (!vj_json_write_node(item, context, callback)) return false;
        }
        return vj_json_write_chunk(context, callback, "]", 1);
    }
    if (yyjson_mut_is_obj(value)) {
        if (!vj_json_write_chunk(context, callback, "{", 1)) return false;
        bool first = true;
        yyjson_mut_obj_iter iter = yyjson_mut_obj_iter_with(value);
        while (yyjson_mut_val* key = yyjson_mut_obj_iter_next(&iter)) {
            yyjson_mut_val* const child = yyjson_mut_obj_iter_get_val(key);
            if (!child || !yyjson_mut_is_str(key)) return false;
            if (!first && !vj_json_write_chunk(context, callback, ",", 1)) return false;
            first = false;
            if (!vj_json_write_string(context, callback, yyjson_mut_get_str(key),
                                      yyjson_mut_get_len(key)) ||
                !vj_json_write_chunk(context, callback, ":", 1) ||
                !vj_json_write_node(child, context, callback)) {
                return false;
            }
        }
        return vj_json_write_chunk(context, callback, "}", 1);
    }
    return false;
}

bool vj_json_object_write_entry(const VjJsonValue* source, size_t index, void* context,
                                VjJsonWriteCallback callback) {
    if (!source || !source->node || !yyjson_mut_is_obj(source->node) || !callback) return false;

    yyjson_mut_obj_iter iter = yyjson_mut_obj_iter_with(source->node);
    while (yyjson_mut_val* key = yyjson_mut_obj_iter_next(&iter)) {
        if (iter.idx - 1 != index) continue;
        yyjson_mut_val* const value = yyjson_mut_obj_iter_get_val(key);
        return vj_json_write_node(value, context, callback);
    }

    return false;
}

bool vj_json_write_value(const VjJsonValue* value, void* context,
                         VjJsonWriteCallback callback) {
    if (!value || !value->node || !callback) return false;
    return vj_json_write_node(value->node, context, callback);
}

bool vj_json_write_string_impl(const char* value, size_t length, void* context,
                               VjJsonWriteCallback callback) {
    return vj_json_write_string(context, callback, value, length);
}

VjJsonType vj_json_type(const VjJsonValue* value) {
    if (!value || !value->node) return VJ_JSON_NULL;
    if (yyjson_mut_is_obj(value->node)) return VJ_JSON_OBJECT;
    if (yyjson_mut_is_arr(value->node)) return VJ_JSON_ARRAY;
    if (yyjson_mut_is_str(value->node)) return VJ_JSON_STRING;
    if (yyjson_mut_is_num(value->node)) return VJ_JSON_NUMBER;
    if (yyjson_mut_is_bool(value->node)) return VJ_JSON_BOOL;
    return VJ_JSON_NULL;
}

bool vj_json_is_null(const VjJsonValue* value) {
    return (value != nullptr) && (value->node != nullptr) && yyjson_mut_is_null(value->node);
}

bool vj_json_is_bool(const VjJsonValue* value) {
    return (value != nullptr) && (value->node != nullptr) && yyjson_mut_is_bool(value->node);
}

bool vj_json_is_number(const VjJsonValue* value) {
    return (value != nullptr) && (value->node != nullptr) && yyjson_mut_is_num(value->node);
}

bool vj_json_is_string(const VjJsonValue* value) {
    return (value != nullptr) && (value->node != nullptr) && yyjson_mut_is_str(value->node);
}

bool vj_json_is_array(const VjJsonValue* value) {
    return (value != nullptr) && (value->node != nullptr) && yyjson_mut_is_arr(value->node);
}

bool vj_json_is_object(const VjJsonValue* value) {
    return (value != nullptr) && (value->node != nullptr) && yyjson_mut_is_obj(value->node);
}

bool vj_json_get_bool(const VjJsonValue* value) {
    if (!value || !value->node || !yyjson_mut_is_bool(value->node)) return false;
    return yyjson_mut_get_bool(value->node);
}

double vj_json_get_number(const VjJsonValue* value) {
    if (!value || !value->node || !yyjson_mut_is_num(value->node)) return 0.0;
    return yyjson_mut_get_num(value->node);
}

const char* vj_json_get_string(const VjJsonValue* value) {
    if (!value || !value->node || !yyjson_mut_is_str(value->node)) return nullptr;
    return yyjson_mut_get_str(value->node);
}

size_t vj_json_get_string_length(const VjJsonValue* value) {
    if (!value || !value->node || !yyjson_mut_is_str(value->node)) return 0;
    return yyjson_mut_get_len(value->node);
}

char* vj_json_stringify(const VjJsonValue* value) {
    return vj_json_stringify_n(value, nullptr);
}

char* vj_json_stringify_n(const VjJsonValue* value, size_t* length) {
    if (length) *length = 4;
    if (!value || !value->node) return vj_heap_strdup("null");
    size_t len = 0;
    char* out = yyjson_mut_val_write(value->node, YYJSON_WRITE_NOFLAG, &len);
    if (!out) return vj_heap_strdup("null");
    if (length) *length = len;
    return out;
}

char* vj_json_stringify_pretty(const VjJsonValue* value, int indent) {
    if (!value || !value->node) return vj_heap_strdup("null");
    (void)indent;
    size_t len = 0;
    char* out = yyjson_mut_val_write(value->node, YYJSON_WRITE_PRETTY, &len);
    if (!out) return vj_heap_strdup("null");
    return out;
}

VjJsonValue* vj_json_get_path(const VjJsonValue* root, const char* path) {
    if (!root || !root->node || !path) return nullptr;

    yyjson_mut_val* current = root->node;
    const char* p = path;
    while (*p && current) {
        while (*p == '.') p++;
        if (!*p) break;

        if (*p == '[') {
            p++;
            if (!yyjson_mut_is_arr(current)) return nullptr;

            size_t index = 0;
            while (*p >= '0' && *p <= '9') {
                index = (index * 10U) + (size_t)(*p - '0');
                p++;
            }
            if (*p == ']') p++;
            current = yyjson_mut_arr_get(current, index);
        } else {
            if (!yyjson_mut_is_obj(current)) return nullptr;
            const char* start = p;
            while (*p && *p != '.' && *p != '[') p++;

            size_t const key_len = (size_t)(p - start);
            char* key = static_cast<char*>(vj_heap_alloc(key_len + 1));
            if (!key) return nullptr;
            memcpy(key, start, key_len);
            key[key_len] = '\0';

            current = yyjson_mut_obj_get(current, key);
            vj_heap_free(key);
        }
    }

    if (!current) return nullptr;
    return wrap_borrowed(root->doc, current);
}

VjJsonValue* vj_json_clone(const VjJsonValue* value) {
    if (!value || !value->node) return nullptr;
    yyjson_mut_doc* doc = yyjson_mut_doc_new(nullptr);
    if (!doc) return nullptr;
    yyjson_mut_val* copy = yyjson_mut_val_mut_copy(doc, value->node);
    if (!copy) {
        yyjson_mut_doc_free(doc);
        return nullptr;
    }
    yyjson_mut_doc_set_root(doc, copy);
    return wrap_owned_doc(doc);
}

VjJsonValue* vj_json_merge_values(const VjJsonValue* base, const VjJsonValue* override_value) {
    if (!base || !override_value || !base->node || !override_value->node) return nullptr;
    if (!yyjson_mut_is_obj(base->node) || !yyjson_mut_is_obj(override_value->node)) return nullptr;

    VjJsonValue* merged = vj_json_clone(base);
    if (!merged || !merged->doc || !merged->node || !yyjson_mut_is_obj(merged->node)) {
        vj_json_free(merged);
        return nullptr;
    }

    yyjson_mut_obj_iter iter = yyjson_mut_obj_iter_with(override_value->node);
    yyjson_mut_val* key = nullptr;
    while ((key = yyjson_mut_obj_iter_next(&iter))) {
        yyjson_mut_val* val = yyjson_mut_obj_iter_get_val(key);
        const char* key_text = yyjson_mut_get_str(key);
        size_t const key_len = yyjson_mut_get_len(key);
        yyjson_mut_val* key_copy = yyjson_mut_strncpy(merged->doc, key_text ? key_text : "", key_len);
        yyjson_mut_val* val_copy = val ? yyjson_mut_val_mut_copy(merged->doc, val) : nullptr;
        if (!key_copy || !val_copy || !yyjson_mut_obj_put(merged->node, key_copy, val_copy)) {
            vj_json_free(merged);
            return nullptr;
        }
    }

    return merged;
}

bool vj_json_equals(const VjJsonValue* a, const VjJsonValue* b) {
    if (a == b) return true;
    if (!a || !b) return false;
    if (!a->node && !b->node) return true;
    if (!a->node || !b->node) return false;
    return yyjson_mut_equals(a->node, b->node);
}

} // namespace vj::stdlib

#undef vj_json_null
#undef vj_json_bool
#undef vj_json_number
#undef vj_json_integer
#undef vj_json_string
#undef vj_json_string_n
#undef vj_json_array
#undef vj_json_object
#undef vj_json_free
#undef vj_json_result_free
#undef vj_json_parse
#undef vj_json_parse_n
#undef vj_json_array_push
#undef vj_json_array_add_object
#undef vj_json_array_get
#undef vj_json_array_length
#undef vj_json_array_set
#undef vj_json_object_set
#undef vj_json_object_add_string
#undef vj_json_object_add_string_n
#undef vj_json_object_add_integer
#undef vj_json_object_add_number
#undef vj_json_object_add_null
#undef vj_json_object_add_bool
#undef vj_json_object_add_object
#undef vj_json_object_add_array
#undef vj_json_object_get
#undef vj_json_object_get_string
#undef vj_json_object_get_string_length
#undef vj_json_object_has
#undef vj_json_object_remove
#undef vj_json_object_size
#undef vj_json_object_key_at
#undef vj_json_object_key_view
#undef vj_json_object_copy_scalar_entry
#undef vj_json_object_write_entry
#undef vj_json_type
#undef vj_json_is_null
#undef vj_json_is_bool
#undef vj_json_is_number
#undef vj_json_is_string
#undef vj_json_is_array
#undef vj_json_is_object
#undef vj_json_get_bool
#undef vj_json_get_number
#undef vj_json_get_string
#undef vj_json_get_string_length
#undef vj_json_stringify
#undef vj_json_stringify_n
#undef vj_json_stringify_pretty
#undef vj_json_get_path
#undef vj_json_clone
#undef vj_json_merge_values
#undef vj_json_equals
