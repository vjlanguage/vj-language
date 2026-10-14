/** @file vj_native_dispatch.cpp */

#include "vj/runtime/vj_native_dispatch_runtime_impl.hpp"

#include <cstdio>
#include <cstring>
#include <atomic>
#include <mutex>
#include <thread>

#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/vj_native_json_impl.hpp"
#include "vj/utils/platform_impl.hpp"

namespace vj::runtime { class VjHttpResponseSink; }

extern "C" __attribute__((weak)) bool vj_net_http_response_task_acquire(
    vj::runtime::VjHttpResponseSink* sink);
extern "C" __attribute__((weak)) void vj_net_http_response_task_release(
    vj::runtime::VjHttpResponseSink* sink);

namespace {
// Loader destructors can run after C++ mutex destruction. This allocation-free
// lock has no teardown, so table unlinking remains valid through image unload.
struct DispatchTableLock {
    std::atomic_flag held = ATOMIC_FLAG_INIT;
    void lock() {
        while (held.test_and_set(std::memory_order_acquire)) std::this_thread::yield();
    }
    void unlock() { held.clear(std::memory_order_release); }
};
constinit DispatchTableLock dispatch_table_mutex;
constinit VjNativeDispatchTable* dispatch_tables = nullptr;
constinit std::atomic<uint64_t> dispatch_table_generation{1};
}

extern "C" void vj_native_dispatch_register_table_v2(VjNativeDispatchTable* table) {
    if (!table || !table->records || table->count == 0) return;
    std::lock_guard lock(dispatch_table_mutex);
    for (auto* current = dispatch_tables; current; current = current->next) {
        if (current == table) return;
    }
    table->next = dispatch_tables;
    dispatch_tables = table;
    dispatch_table_generation.fetch_add(1, std::memory_order_release);
}

extern "C" void vj_native_dispatch_unregister_table_v2(VjNativeDispatchTable* table) {
    std::lock_guard lock(dispatch_table_mutex);
    for (auto** link = &dispatch_tables; *link; link = &(*link)->next) {
        if (*link != table) continue;
        *link = table->next;
        table->next = nullptr;
        dispatch_table_generation.fetch_add(1, std::memory_order_release);
        return;
    }
}

extern "C" void* vj_native_runtime_lookup_symbol(const char* name) {
    if (!name || !name[0]) return nullptr;
    if (std::strcmp(name, "vj_native_dispatch_register_table_v2") == 0) {
        return reinterpret_cast<void*>(&vj_native_dispatch_register_table_v2);
    }
    if (std::strcmp(name, "vj_native_dispatch_unregister_table_v2") == 0) {
        return reinterpret_cast<void*>(&vj_native_dispatch_unregister_table_v2);
    }
    if (std::strcmp(name, "vj_net_http_response_task_acquire") == 0) {
        return reinterpret_cast<void*>(&vj_net_http_response_task_acquire);
    }
    if (std::strcmp(name, "vj_net_http_response_task_release") == 0) {
        return reinterpret_cast<void*>(&vj_net_http_response_task_release);
    }
    if (void* address = vj::utils::vj_dylib_default_sym_impl(name)) {
        return address;
    }
    if (std::strcmp(name, "vj_native_throw") == 0) {
        return reinterpret_cast<void*>(&vj_native_throw);
    }
    if (std::strcmp(name, "vj_native_throw_typed") == 0) {
        return reinterpret_cast<void*>(&vj_native_throw_typed);
    }
    if (std::strcmp(name, "vj_rt_value_is_type") == 0) {
        return reinterpret_cast<void*>(&vj_rt_value_is_type);
    }
    if (std::strcmp(name, "vj_assert") == 0) {
        return reinterpret_cast<void*>(&vj_assert);
    }
    // The native provider is linked as an archive.  A JIT call does not
    // create a linker relocation, so string-operation objects would
    // otherwise be dead-stripped and invisible to the resolver even though
    // the implementation is part of the runtime provider.
    if (std::strcmp(name, "vj_string_from_bytes") == 0) {
        return reinterpret_cast<void*>(&vj_string_from_bytes);
    }
    if (std::strcmp(name, "vj_native_string_data") == 0) {
        return reinterpret_cast<void*>(&vj_native_string_data);
    }
    if (std::strcmp(name, "vj_str_len") == 0) {
        return reinterpret_cast<void*>(&vj_str_len);
    }
    if (std::strcmp(name, "vj_unbox_string_value") == 0) {
        return reinterpret_cast<void*>(&vj_unbox_string_value);
    }
    if (std::strcmp(name, "vj_box_string_value") == 0) {
        return reinterpret_cast<void*>(&vj_box_string_value);
    }
    if (std::strcmp(name, "vj_string_concat") == 0) {
        return reinterpret_cast<void*>(&vj_string_concat);
    }
    if (std::strcmp(name, "vj_string_char_at") == 0) {
        return reinterpret_cast<void*>(&vj_string_char_at);
    }
    if (std::strcmp(name, "vj_string_substring") == 0) {
        return reinterpret_cast<void*>(&vj_string_substring);
    }
    if (std::strcmp(name, "vj_string_index_of") == 0) {
        return reinterpret_cast<void*>(&vj_string_index_of);
    }
    if (std::strcmp(name, "vj_builtin_json_object_get_string") == 0) {
        return reinterpret_cast<void*>(&vj_builtin_json_object_get_string);
    }
    if (std::strcmp(name, "vj_builtin_json_object_get_value") == 0) {
        return reinterpret_cast<void*>(&vj_builtin_json_object_get_value);
    }
    if (std::strcmp(name, "vj_builtin_json_node_type") == 0) {
        return reinterpret_cast<void*>(&vj_builtin_json_node_type);
    }
    if (std::strcmp(name, "vj_builtin_json_stringify_value") == 0) {
        return reinterpret_cast<void*>(&vj_builtin_json_stringify_value);
    }
    if (std::strcmp(name, "vj_builtin_json_object_get_string_default") == 0) {
        return reinterpret_cast<void*>(&vj_builtin_json_object_get_string_default);
    }
    if (std::strcmp(name, "vj_string_replace") == 0) {
        return reinterpret_cast<void*>(&vj_string_replace);
    }
    if (std::strcmp(name, "vj_string_to_upper") == 0) {
        return reinterpret_cast<void*>(&vj_string_to_upper);
    }
    if (std::strcmp(name, "vj_string_to_lower") == 0) {
        return reinterpret_cast<void*>(&vj_string_to_lower);
    }
    if (std::strcmp(name, "vj_string_trim") == 0) {
        return reinterpret_cast<void*>(&vj_string_trim);
    }
    if (std::strcmp(name, "vj_string_normalize") == 0) {
        return reinterpret_cast<void*>(&vj_string_normalize);
    }
    if (std::strcmp(name, "vj_string_split") == 0) {
        return reinterpret_cast<void*>(&vj_string_split);
    }
    if (std::strcmp(name, "vj_string_starts_with") == 0) {
        return reinterpret_cast<void*>(&vj_string_starts_with);
    }
    if (std::strcmp(name, "vj_string_ends_with") == 0) {
        return reinterpret_cast<void*>(&vj_string_ends_with);
    }
    if (std::strcmp(name, "vj_string_contains") == 0) {
        return reinterpret_cast<void*>(&vj_string_contains);
    }
    if (std::strcmp(name, "vj_closure_pack") == 0) {
        return reinterpret_cast<void*>(&vj_closure_pack);
    }
    if (std::strcmp(name, "vj_closure_cell_new_scoped") == 0) {
        return reinterpret_cast<void*>(&vj_closure_cell_new_scoped);
    }
    if (std::strcmp(name, "vj_closure_cell_scope_mark") == 0) {
        return reinterpret_cast<void*>(&vj_closure_cell_scope_mark);
    }
    if (std::strcmp(name, "vj_closure_cell_scope_restore") == 0) {
        return reinterpret_cast<void*>(&vj_closure_cell_scope_restore);
    }
    if (std::strcmp(name, "vj_closure_pack_owned") == 0) {
        return reinterpret_cast<void*>(&vj_closure_pack_owned);
    }
    if (std::strcmp(name, "vj_closure_pack_typed") == 0) {
        return reinterpret_cast<void*>(&vj_closure_pack_typed);
    }
    if (std::strcmp(name, "vj_closure_call_values") == 0) {
        return reinterpret_cast<void*>(&vj_closure_call_values);
    }
    if (std::strcmp(name, "vj_closure_call_values_typed") == 0) {
        return reinterpret_cast<void*>(&vj_closure_call_values_typed);
    }
    return nullptr;
}

namespace vj::runtime {

NativeCallContractLookup native_dispatch_lookup_target_contract_impl(
    void* callable, const VjNativeCallContract** contract) {
    if (!contract) return NativeCallContractLookup::Missing;
    *contract = nullptr;
    if (!callable) return NativeCallContractLookup::Missing;
    std::lock_guard lock(dispatch_table_mutex);
    const VjNativeCallContract* selected = nullptr;
    bool found = false;
    uint64_t signature = 0;
    for (auto* table = dispatch_tables; table; table = table->next) {
        for (uint64_t index = 0; index < table->count; ++index) {
            const auto& record = table->records[index];
            if (record.callable != callable) continue;
            const auto* candidate = record.contract;
            if (candidate && (!candidate->owner_identity || !candidate->graph ||
                !candidate->graph_size || (candidate->parameter_count && !candidate->parameters))) {
                return NativeCallContractLookup::Conflict;
            }
            if (found) {
                if (signature != record.signature || (selected == nullptr) != (candidate == nullptr))
                    return NativeCallContractLookup::Conflict;
                if (selected && (selected->owner_identity != candidate->owner_identity ||
                    selected->graph_size != candidate->graph_size ||
                    selected->parameter_count != candidate->parameter_count ||
                    std::memcmp(selected->graph, candidate->graph, selected->graph_size) != 0))
                    return NativeCallContractLookup::Conflict;
                if (selected) {
                    for (uint64_t parameter = 0; parameter < selected->parameter_count; ++parameter) {
                        if (selected->parameters[parameter].type_id != candidate->parameters[parameter].type_id ||
                            selected->parameters[parameter].kind != candidate->parameters[parameter].kind)
                            return NativeCallContractLookup::Conflict;
                    }
                }
            }
            found = true;
            signature = record.signature;
            selected = candidate;
        }
    }
    *contract = selected;
    return selected ? NativeCallContractLookup::Available : NativeCallContractLookup::Missing;
}

uint64_t native_dispatch_table_generation_impl() {
    return dispatch_table_generation.load(std::memory_order_acquire);
}

bool native_dispatch_lookup_target_signature_impl(void* callable, uint64_t* signature) {
    if (!callable || !signature) return false;
    std::lock_guard lock(dispatch_table_mutex);
    bool found = false;
    uint64_t value = 0;
    for (auto* table = dispatch_tables; table; table = table->next) {
        for (uint64_t index = 0; index < table->count; ++index) {
            const auto& record = table->records[index];
            if (record.callable != callable) continue;
            // Conflicting metadata fails closed, never falls back to a name.
            if (found && value != record.signature) {
                *signature = 0;
                return true;
            }
            found = true;
            value = record.signature;
        }
    }
    if (found) *signature = value;
    return found;
}

void* native_dispatch_lookup_symbol_impl(const char* name) {
    if (!name || !name[0]) return nullptr;
    return vj::utils::vj_dylib_default_sym_impl(name);
}

bool native_dispatch_lookup_signature_impl(const char* name, int64_t* param_count,
                                           bool* is_variadic, uint64_t* encoded_signature) {
    if (!name || !name[0] || !param_count || !is_variadic) return false;

    char symbol[512];
    size_t length = std::strlen("__vj_dispatch_meta_");
    std::memcpy(symbol, "__vj_dispatch_meta_", length);
    for (const char* cursor = name; *cursor && length + 1 < sizeof(symbol); ++cursor) {
        char const value = *cursor;
        symbol[length++] =
            ((value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
             (value >= '0' && value <= '9') || value == '_')
                ? value
                : '_';
    }
    symbol[length] = '\0';

    const uint64_t* metadata = nullptr;
    if (name[0] == '_' && length + 2 < sizeof(symbol)) {
        char internal_name[sizeof(symbol)];
        int const written =
            std::snprintf(internal_name, sizeof(internal_name), "__vj_dispatch_meta__%s", name);
        if (written > 0 && static_cast<size_t>(written) < sizeof(internal_name)) {
            metadata = static_cast<const uint64_t*>(
                vj::utils::vj_dylib_default_sym_impl(internal_name));
        }
    }
    if (!metadata) {
        metadata = static_cast<const uint64_t*>(
            vj::utils::vj_dylib_default_sym_impl(symbol));
    }
    if (!metadata && length + 1 < sizeof(symbol)) {
        char alternate[sizeof(symbol)];
        alternate[0] = '_';
        std::memcpy(alternate + 1, symbol, length + 1);
        metadata = static_cast<const uint64_t*>(
            vj::utils::vj_dylib_default_sym_impl(alternate));
    }
    if (!metadata && name[0] == '_' && length + 2 < sizeof(symbol)) {
        char internal_name[sizeof(symbol)];
        int const written =
            std::snprintf(internal_name, sizeof(internal_name), "__vj_dispatch_meta__%s", name);
        if (written > 0 && static_cast<size_t>(written) < sizeof(internal_name)) {
            metadata = static_cast<const uint64_t*>(
                vj::utils::vj_dylib_default_sym_impl(internal_name));
        }
    }
    if (!metadata) return false;

    if (encoded_signature) *encoded_signature = *metadata;
    *is_variadic = ((*metadata >> 63) & 1U) != 0;
    *param_count = static_cast<int64_t>(*metadata & 0xffU);
    return true;
}

}  // namespace vj::runtime
