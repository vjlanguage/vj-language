#pragma once

#include "vj/bytecode.hpp"
#include "vj/bytecode_serial_impl.hpp"
#include "vj/types.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vj::codegen {

namespace detail {

struct NominalGraphView {
    uint64_t identity = 0;
    std::string_view module_path;
    std::vector<BCMetadataTypeOriginView> types;
};

inline void append_key_u32(std::string* key, uint32_t value) {
    for (unsigned byte = 0; byte < 4; ++byte) {
        key->push_back(static_cast<char>(value >> (byte * 8U)));
    }
}

inline void append_key_u64(std::string* key, uint64_t value) {
    for (unsigned byte = 0; byte < 8; ++byte) {
        key->push_back(static_cast<char>(value >> (byte * 8U)));
    }
}

inline void append_key_text(std::string* key, std::string_view value) {
    append_key_u32(key, static_cast<uint32_t>(value.size()));
    key->append(value.data(), value.size());
}

inline uint32_t argument_id(const BCMetadataTypeOriginView& type, uint32_t index) {
    const uint8_t* bytes = type.applied_argument_ids_le + 4U * index;
    return uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8U) |
           (uint32_t(bytes[2]) << 16U) | (uint32_t(bytes[3]) << 24U);
}

inline bool append_type_key(const NominalGraphView& graph, uint32_t id,
                            std::vector<uint8_t>* visiting, std::string* key) {
    if (id == 0 || id > graph.types.size() || (*visiting)[id - 1]) return false;
    (*visiting)[id - 1] = 1;
    const BCMetadataTypeOriginView& type = graph.types[id - 1];
    bool valid = true;
    if (type.has_declaration_offset) {
        key->push_back('N');
        key->push_back(static_cast<char>(type.kind));
        append_key_text(key, type.defining_module_path);
        append_key_u64(key, type.declaration_offset);
        append_key_text(key, type.type_name);
        append_key_u32(key, type.applied_argument_count);
        for (uint32_t index = 0; index < type.applied_argument_count && valid; ++index) {
            valid = append_type_key(graph, argument_id(type, index), visiting, key);
        }
    } else if (type.kind == VJ_TYPE_ARRAY && type.element_type_id != 0) {
        key->push_back('A');
        valid = append_type_key(graph, type.element_type_id, visiting, key);
    } else if (type.kind == VJ_TYPE_MAP && type.key_type_id != 0 &&
               type.value_type_id != 0) {
        key->push_back('M');
        valid = append_type_key(graph, type.key_type_id, visiting, key) &&
                append_type_key(graph, type.value_type_id, visiting, key);
    } else if (type.kind == VJ_TYPE_VOID || type.kind == VJ_TYPE_NULL ||
               type.kind == VJ_TYPE_BOOL || type.kind == VJ_TYPE_INT ||
               type.kind == VJ_TYPE_FLOAT || type.kind == VJ_TYPE_STRING ||
               type.kind == VJ_TYPE_ANY) {
        key->push_back('P');
        key->push_back(static_cast<char>(type.kind));
        append_key_text(key, type.type_name);
    } else {
        valid = false;
    }
    (*visiting)[id - 1] = 0;
    return valid;
}

inline bool type_key(const NominalGraphView& graph, uint32_t id, std::string* key) {
    key->clear();
    std::vector<uint8_t> visiting(graph.types.size(), 0);
    return append_type_key(graph, id, &visiting, key);
}

}  // namespace detail

inline bool relocate_nominal_object_constants(BCModule* module) {
    if (!module) return false;
    bool has_references = false;
    for (size_t index = 0; index < module->const_pool.count; ++index) {
        has_references |= module->const_pool.entries[index].type == BC_TYPE_NOMINAL_OBJECT;
    }
    if (!has_references) return true;

    std::vector<detail::NominalGraphView> graphs;
    graphs.reserve(module->call_type_graph_count);
    std::unordered_map<uint64_t, size_t> graph_indices;
    for (size_t index = 0; index < module->call_type_graph_count; ++index) {
        const BCCallTypeGraph& source = module->call_type_graphs[index];
        detail::NominalGraphView graph;
        graph.identity = source.identity;
        if (!bc_metadata_visit_type_origins_impl(
                source.data, source.size,
                [](const BCMetadataTypeOriginView& type, void* context) {
                    auto* graph = static_cast<detail::NominalGraphView*>(context);
                    if (graph->types.empty()) graph->module_path = type.module_path;
                    graph->types.push_back(type);
                    return true;
                }, &graph) ||
            !graph_indices.emplace(source.identity, graphs.size()).second) return false;
        graphs.push_back(std::move(graph));
    }

    struct Owner { uint64_t graph_identity; uint32_t local_type_id; };
    std::unordered_map<std::string, Owner> owners;
    for (const detail::NominalGraphView& graph : graphs) {
        for (const BCMetadataTypeOriginView& type : graph.types) {
            if (!type.has_declaration_offset ||
                type.defining_module_path != graph.module_path) continue;
            std::string key;
            if (!detail::type_key(graph, type.local_type_id, &key)) continue;
            if (!owners.emplace(std::move(key), Owner{graph.identity,
                                                       type.local_type_id}).second) return false;
        }
    }

    for (size_t index = 0; index < module->const_pool.count; ++index) {
        BCConstant& constant = module->const_pool.entries[index];
        if (constant.type != BC_TYPE_NOMINAL_OBJECT) continue;
        BCNominalObjectConstant& reference = constant.value.nominal_object;
        const auto graph_index = graph_indices.find(reference.graph_identity);
        if (graph_index == graph_indices.end()) return false;
        const detail::NominalGraphView& graph = graphs[graph_index->second];
        if (reference.local_type_id == 0 || reference.local_type_id > graph.types.size() ||
            !graph.types[reference.local_type_id - 1].has_declaration_offset ||
            graph.types[reference.local_type_id - 1].kind != VJ_TYPE_STRUCT) return false;
        std::string key;
        if (!detail::type_key(graph, reference.local_type_id, &key)) return false;
        const auto owner = owners.find(key);
        if (owner == owners.end()) return false;
        reference.graph_identity = owner->second.graph_identity;
        reference.local_type_id = owner->second.local_type_id;
    }
    return true;
}

}  // namespace vj::codegen
