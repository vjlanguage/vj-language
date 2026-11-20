#ifndef VJ_CHECKED_TYPE_GRAPH_CODEC_HPP
#define VJ_CHECKED_TYPE_GRAPH_CODEC_HPP

#include "vj/checked_type_graph.hpp"
#include <bit>
#include <memory_resource>
#include <type_traits>

namespace vj::engine::cpp {

// A type section, not a complete program artifact or proof of source checking.
// Explicit little-endian fields; no native object layouts or cached identities.
class CheckedTypeGraphCodec final {
    friend class CheckedProgramTablesCodec;
public:
    struct Limits {
        std::size_t bytes = 64 * 1024 * 1024;
        std::uint32_t nodes = 1024 * 1024;
        std::uint32_t roots = 1024 * 1024;
        std::uint32_t edges = 4 * 1024 * 1024;
        std::uint32_t names = 4 * 1024 * 1024;
        std::size_t string_bytes = 32 * 1024 * 1024;
    };
private:
    struct Reader {
        std::span<const std::uint8_t> bytes;
        std::size_t offset = 0;
        bool number(unsigned width, std::uint64_t& value) {
            if (width > bytes.size() - offset) return false;
            value = 0;
            for (unsigned i = 0; i < width; ++i) value |= std::uint64_t(bytes[offset++]) << (i * 8);
            return true;
        }
    };
    static bool decode_tables(std::span<const std::uint8_t> bytes, const Limits& limits,
        CheckedTypeGraph::OwnedNodeVector* nodes, CheckedTypeGraph::OwnedRootVector* roots,
        std::string& error, const std::shared_ptr<ComponentCandidateMemory>& memory = {}) {
        const auto reject = [&]() { error = "invalid or oversized checked type section"; return false; };
        if (bytes.size() > limits.bytes) return reject();
        Reader reader{bytes};
        std::uint64_t magic, version, node_count, root_count;
        if (!reader.number(4, magic) || magic != 0x31475456 ||
            !reader.number(4, version) || version != 1 ||
            !reader.number(4, node_count) || node_count > limits.nodes ||
            !reader.number(4, root_count) || root_count > limits.roots ||
            node_count > (bytes.size() - reader.offset) / 56) return reject();
        // The first pass never allocates tables. Only a fully bounded structural
        // parse permits the second pass to materialize counts and byte strings.
        if (nodes) nodes->reserve(static_cast<std::size_t>(node_count));
        std::uint64_t edge_count = 0, name_count = 0, string_bytes = 0;
        const auto string = [&](std::string_view* out) {
            std::uint64_t size;
            if (!reader.number(4, size) || size > reader.bytes.size() - reader.offset ||
                size > limits.string_bytes - string_bytes) return false;
            string_bytes += size;
            if (out) *out = std::string_view{
                reinterpret_cast<const char*>(reader.bytes.data() + reader.offset),
                static_cast<std::size_t>(size)};
            reader.offset += static_cast<std::size_t>(size);
            return true;
        };
        const auto references = [&](auto* out) {
            std::uint64_t count;
            if (!reader.number(4, count) || count > limits.edges - edge_count ||
                count > (reader.bytes.size() - reader.offset) / 4) return false;
            edge_count += count;
            if (out) out->reserve(static_cast<std::size_t>(count));
            for (std::uint64_t i = 0; i < count; ++i) {
                std::uint64_t ref;
                if (!reader.number(4, ref) || ref >= node_count) return false;
                if (out) out->push_back(static_cast<std::uint32_t>(ref));
            }
            return true;
        };
        for (std::uint64_t index = 0; index < node_count; ++index) {
            CheckedTypeNode node(memory ? memory.get() : std::pmr::get_default_resource());
            std::uint64_t kind, metadata, visibility, flags, reserved, offset, length, declaration, alternative;
            if (!reader.number(4, kind) || kind > IR_TYPE_BYTES || kind == IR_TYPE_ANY ||
                !reader.number(1, metadata) || metadata > VJ_TYPE_COUNT ||
                !reader.number(1, visibility) || visibility > VJ_METADATA_INTERNAL ||
                !reader.number(1, flags) || flags > 15 || !reader.number(1, reserved) || reserved ||
                !reader.number(8, offset) || offset > SIZE_MAX ||
                !reader.number(8, length) || length > SIZE_MAX ||
                !reader.number(4, declaration) || !reader.number(4, alternative)) return reject();
            node.kind = static_cast<IRTypeKind>(kind);
            node.metadata_kind = static_cast<std::uint8_t>(metadata);
            node.visibility = static_cast<std::uint8_t>(visibility);
            node.has_declaration_offset = flags & 1;
            node.array_fixed_length = flags & 2;
            node.variadic = flags & 4;
            node.is_variant = flags & 8;
            node.declaration_offset = static_cast<std::size_t>(offset);
            node.array_length = static_cast<std::size_t>(length);
            node.nominal_declaration_id = static_cast<std::uint32_t>(declaration);
            node.nominal_alternative = static_cast<std::uint32_t>(alternative);
            std::string_view name, defining_module;
            if (!string(nodes ? &name : nullptr) || !string(nodes ? &defining_module : nullptr) ||
                !references(nodes ? &node.children : nullptr) ||
                !references(nodes ? &node.nominal_arguments : nullptr)) return reject();
            if (nodes) {
                node.name.assign(name.data(), name.size());
                node.defining_module.assign(defining_module.data(), defining_module.size());
            }
            std::uint64_t count;
            if (!reader.number(4, count) || count > limits.names - name_count ||
                count > (reader.bytes.size() - reader.offset) / 4) return reject();
            name_count += count;
            if (nodes) node.field_names.reserve(static_cast<std::size_t>(count));
            for (std::uint64_t i = 0; i < count; ++i) {
                std::string_view name;
                if (!string(nodes ? &name : nullptr)) return reject();
                if (nodes) node.field_names.emplace_back(name.data(), name.size());
            }
            if (!reader.number(4, count) || count > limits.edges - edge_count ||
                count > (reader.bytes.size() - reader.offset) / 8) return reject();
            edge_count += count;
            if (nodes) node.variant_tags.reserve(static_cast<std::size_t>(count));
            for (std::uint64_t i = 0; i < count; ++i) {
                std::uint64_t tag;
                if (!reader.number(8, tag)) return reject();
                if (nodes) node.variant_tags.push_back(std::bit_cast<std::int64_t>(tag));
            }
            if (nodes) nodes->push_back(std::move(node));
        }
        if (root_count > (bytes.size() - reader.offset) / 4) return reject();
        if (roots) roots->reserve(static_cast<std::size_t>(root_count));
        for (std::uint64_t i = 0; i < root_count; ++i) {
            std::uint64_t root;
            if (!reader.number(4, root) || root >= node_count) return reject();
            if (roots) roots->push_back(static_cast<std::uint32_t>(root));
        }
        return reader.offset == bytes.size() || reject();
    }
public:
    static std::optional<CheckedTypeGraph> decode(std::span<const std::uint8_t> bytes,
        const Limits& limits, std::string& error,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) {
        error.clear();
        // Artifact input is untrusted. Keep a nonallocating structural pass so
        // malformed counts cannot reserve large nested vectors first.
        if (!decode_tables(bytes, limits, nullptr, nullptr, error)) return std::nullopt;
        CheckedTypeGraph::OwnedNodeVector nodes{ComponentCandidateAllocator<CheckedTypeNode>{memory}};
        CheckedTypeGraph::OwnedRootVector roots{ComponentCandidateAllocator<std::uint32_t>{memory}};
        if (!decode_tables(bytes, limits, &nodes, &roots, error, memory)) return std::nullopt;
        return CheckedTypeGraph::admit_owned(std::move(nodes), std::move(roots), memory, error);
    }
    static std::optional<std::vector<std::uint8_t>> encode(const CheckedTypeGraph& graph,
        const Limits& limits, std::string& error) {
        return encode_impl(graph, limits, error);
    }
private:
    static std::optional<std::pmr::vector<std::uint8_t>> encode_scratch(const CheckedTypeGraph& graph,
        const Limits& limits, std::string& error, std::pmr::memory_resource* scratch,
        bool verify_wire = true) {
        return encode_impl<std::pmr::vector<std::uint8_t>>(graph, limits, error, scratch, verify_wire);
    }
    template<class ByteVector = std::vector<std::uint8_t>>
    static std::optional<ByteVector> encode_impl(const CheckedTypeGraph& graph,
        const Limits& limits, std::string& error,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(), bool verify_wire = true) {
        error.clear();
        ByteVector bytes = [&] {
            if constexpr (std::is_same_v<ByteVector, std::pmr::vector<std::uint8_t>>) return ByteVector{scratch};
            else return ByteVector{};
        }();
        bool valid = true;
        const auto number = [&](std::uint64_t value, unsigned width) {
            if (!valid || width > limits.bytes - bytes.size()) { valid = false; return; }
            const auto offset = bytes.size();
            bytes.resize(offset + width);
            for (unsigned i = 0; i < width; ++i)
                bytes[offset + i] = static_cast<std::uint8_t>(value >> (8 * i));
        };
        const auto string = [&](const auto& value) {
            if (value.size() > UINT32_MAX) { valid = false; return; }
            number(value.size(), 4);
            if (!valid || value.size() > limits.bytes - bytes.size()) { valid = false; return; }
            bytes.insert(bytes.end(), value.begin(), value.end());
        };
        const auto references = [&](const auto& values) {
            if (values.size() > UINT32_MAX) { valid = false; return; }
            number(values.size(), 4);
            for (const auto value : values) number(value, 4);
        };
        if (graph.nodes().size() > limits.nodes || graph.roots().size() > limits.roots) valid = false;
        number(0x31475456, 4); number(1, 4);
        number(graph.nodes().size(), 4); number(graph.roots().size(), 4);
        for (const auto& node : graph.nodes()) {
            number(node.kind, 4); number(node.metadata_kind, 1); number(node.visibility, 1);
            number(node.has_declaration_offset | (node.array_fixed_length << 1) |
                (node.variadic << 2) | (node.is_variant << 3), 1);
            number(0, 1); number(node.declaration_offset, 8); number(node.array_length, 8);
            number(node.nominal_declaration_id, 4); number(node.nominal_alternative, 4);
            string(node.name); string(node.defining_module);
            references(node.children); references(node.nominal_arguments);
            number(node.field_names.size(), 4);
            for (const auto& name : node.field_names) string(name);
            number(node.variant_tags.size(), 4);
            for (const auto tag : node.variant_tags) number(std::bit_cast<std::uint64_t>(tag), 8);
        }
        for (const auto root : graph.roots()) number(root, 4);
        if (!valid || (verify_wire && !decode_tables(bytes, limits, nullptr, nullptr, error))) {
            if (error.empty()) error = "checked type section exceeds encoding limits";
            return std::nullopt;
        }
        return bytes;
    }
};
} // namespace vj::engine::cpp
#endif
