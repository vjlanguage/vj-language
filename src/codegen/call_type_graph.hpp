#pragma once

#include "vj/bytecode.hpp"
#include "../utils/vj_alloc.hpp"
#include <cstring>
#include <unordered_map>

namespace vj::codegen {

inline bool validate_call_type_graph_references(const BCModule* module) {
    if (!module) return false;
    std::unordered_map<uint64_t, uint32_t> type_counts;
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        if (!graph.data || graph.size < 24 || graph.identity == 0) return false;
        uint32_t count = 0;
        for (size_t byte = 0; byte < 4; ++byte) count |= uint32_t(graph.data[20 + byte]) << (byte * 8);
        if (!type_counts.emplace(graph.identity, count).second) return false;
    }
    for (size_t index = 0; index < module->const_pool.count; ++index) {
        const BCConstant& constant = module->const_pool.entries[index];
        if (constant.type != BC_TYPE_NOMINAL_OBJECT) continue;
        const BCNominalObjectConstant& reference = constant.value.nominal_object;
        const auto graph = type_counts.find(reference.graph_identity);
        if (graph == type_counts.end() || reference.local_type_id == 0 ||
            reference.local_type_id > graph->second ||
            reference.schema_idx >= module->const_pool.count ||
            module->const_pool.entries[reference.schema_idx].type != BC_TYPE_STRING) {
            return false;
        }
    }
    for (size_t index = 0; index < module->func_table.count; ++index) {
        const BCFuncDef& function = module->func_table.functions[index];
        if (!function.has_call_contract) continue;
        const auto owner = type_counts.find(function.constraint_owner_identity);
        if (owner == type_counts.end() || function.constraint_count != function.param_count ||
            (function.constraint_count && !function.parameter_constraints)) return false;
        for (size_t parameter = 0; parameter < function.constraint_count; ++parameter) {
            if (function.parameter_constraints[parameter].type_id > owner->second) return false;
        }
    }
    return true;
}

// Equal content-derived identities share storage only after byte comparison.
inline bool append_call_type_graph_storage(BCModule* module, const uint8_t* data,
                                           size_t size, bool borrow_backing,
                                           bool authenticated = false) {
    if (!module || !data || size > BC_MAX_BYTECODE_FILE_SIZE ||
        !(authenticated ? bc_metadata_validate_authenticated(data, size)
                        : bc_metadata_validate(data, size)) ||
        (data[8] != BC_METADATA_PROFILE_STANDARD &&
         data[8] != BC_METADATA_PROFILE_CONTRACT)) return false;
    // Validation established the canonical header; avoid hashing a large graph
    // again merely to retrieve its already-validated identity.
    uint64_t identity = 0;
    for (size_t byte = 0; byte < 8; ++byte) identity |= uint64_t(data[12 + byte]) << (byte * 8);
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        if (graph.identity == identity) {
            return graph.size == size && std::memcmp(graph.data, data, size) == 0;
        }
    }
    if (module->call_type_graph_count >= BC_MAX_FUNCTIONS) return false;
    uint8_t* storage = nullptr;
    if (borrow_backing) {
        storage = const_cast<uint8_t*>(data);
    } else {
        storage = static_cast<uint8_t*>(vj_heap_alloc(size));
        if (!storage) return false;
        std::memcpy(storage, data, size);
    }
    auto* graphs = static_cast<BCCallTypeGraph*>(vj_heap_realloc(
        module->call_type_graphs,
        (module->call_type_graph_count + 1) * sizeof(BCCallTypeGraph)));
    if (!graphs) {
        if (!borrow_backing) vj_heap_free(storage);
        return false;
    }
    module->call_type_graphs = graphs;
    graphs[module->call_type_graph_count++] = {identity, storage, size};
    return true;
}

inline bool append_call_type_graph(BCModule* module, const uint8_t* data, size_t size) {
    return append_call_type_graph_storage(module, data, size, false);
}

// Deserialized artifacts retain their immutable file mapping for the entire
// BCModule lifetime. Keep large invocation graphs in that mapping instead of
// copying them into a second heap image. This is the bytecode equivalent of a
// snapshot backing store: runtime-owned tables point into immutable bytes,
// while ordinary compiler-created modules continue to own deep copies.
inline bool append_call_type_graph_borrowed(BCModule* module, const uint8_t* data,
                                            size_t size, bool authenticated = false) {
    return append_call_type_graph_storage(module, data, size, true, authenticated);
}

// A verified bytecode container has already authenticated its complete file
// checksum and compiler/cache identity. Keep the graph boundary checks needed
// by the VM's contract index, but do not rescan every type/function record on
// startup. The full structural validator remains the path for untrusted or
// compiler-produced buffers.
inline bool append_call_type_graph_borrowed_verified(BCModule* module,
                                                     const uint8_t* data,
                                                     size_t size) {
    if (!module || !data || size < 24 || size > BC_MAX_BYTECODE_FILE_SIZE ||
        data[0] != (BC_METADATA_MAGIC & 0xff) ||
        data[1] != ((BC_METADATA_MAGIC >> 8) & 0xff) ||
        data[2] != ((BC_METADATA_MAGIC >> 16) & 0xff) ||
        data[3] != ((BC_METADATA_MAGIC >> 24) & 0xff) ||
        data[4] != (BC_METADATA_VERSION & 0xff) ||
        data[5] != ((BC_METADATA_VERSION >> 8) & 0xff) ||
        data[6] != ((BC_METADATA_VERSION >> 16) & 0xff) ||
        data[7] != ((BC_METADATA_VERSION >> 24) & 0xff) ||
        (data[8] != BC_METADATA_PROFILE_STANDARD &&
         data[8] != BC_METADATA_PROFILE_CONTRACT)) {
        return false;
    }
    uint64_t identity = 0;
    for (size_t byte = 0; byte < 8; ++byte) {
        identity |= uint64_t(data[12 + byte]) << (byte * 8);
    }
    if (identity == 0) return false;
    uint32_t type_count = 0;
    for (size_t byte = 0; byte < 4; ++byte) {
        type_count |= uint32_t(data[20 + byte]) << (byte * 8);
    }
    if (type_count > BC_MAX_CONSTANTS) return false;
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& graph = module->call_type_graphs[index];
        if (graph.identity == identity) return graph.size == size && graph.data == data;
    }
    if (module->call_type_graph_count >= BC_MAX_FUNCTIONS) return false;
    auto* graphs = static_cast<BCCallTypeGraph*>(vj_heap_realloc(
        module->call_type_graphs,
        (module->call_type_graph_count + 1) * sizeof(BCCallTypeGraph)));
    if (!graphs) return false;
    module->call_type_graphs = graphs;
    graphs[module->call_type_graph_count++] = {identity, const_cast<uint8_t*>(data), size};
    return true;
}

} // namespace vj::codegen
