#ifndef VJ_CPP_CHECKED_TYPE_GRAPH_HPP
#define VJ_CPP_CHECKED_TYPE_GRAPH_HPP

#include "vj/ir.hpp"
#include "vj/type.hpp"
#include "vj/type_metadata.hpp"
#include "vj/ast.hpp"
#include "vj/checked_compilation_graph.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <memory_resource>
#include <unordered_set>

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <array>
#include <deque>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

namespace vj::engine::cpp {

inline bool checked_type_paths_relocatable_equal(std::string_view left,
                                                 std::string_view right) noexcept {
    if (left == right) return true;
    const auto suffix=[](std::string_view path,std::string_view marker) {
        const auto at=path.rfind(marker);
        return at==std::string_view::npos?std::string_view{}:path.substr(at+marker.size());
    };
    for (const auto marker : {std::string_view{"/stdlib/"},std::string_view{"/vj_packages/"}}) {
        const auto a=suffix(left,marker),b=suffix(right,marker);
        if (!a.empty()&&!b.empty()&&a==b) return true;
    }
    return false;
}



// Owned execution-facing shape metadata. No parser or semantic pointers escape
// capture(). Node identity is compilation-local, not a serialized artifact ID.
struct CheckedTypeNode {
    using String = std::pmr::string;
    template<class T> using Vector = std::pmr::vector<T>;
    IRTypeKind kind = IR_TYPE_VOID;
    String name;
    String defining_module;
    std::size_t declaration_offset = 0;
    bool has_declaration_offset = false;
    std::uint8_t metadata_kind = 0;
    std::uint8_t visibility = 0;
    // Compilation-local declaration identity; zero denotes independent IR
    // nominal ownership. Synthetic enum records share the declaration and
    // identify their alternative separately. No AST address survives capture.
    std::uint32_t nominal_declaration_id = 0;
    std::uint32_t nominal_alternative = UINT32_MAX;
    std::size_t array_length = 0;
    bool array_fixed_length = false;
    bool variadic = false;
    // Function edges: result followed by parameters. Record edges: field types.
    // Union edges: alternatives. Array/pointer/nullable: one child.
    Vector<std::uint32_t> children;
    Vector<String> field_names;
    bool is_variant = false;
    Vector<std::int64_t> variant_tags;
    Vector<std::uint32_t> nominal_arguments;

    explicit CheckedTypeNode(std::pmr::memory_resource* resource = std::pmr::get_default_resource())
        : name(resource), defining_module(resource), children(resource), field_names(resource),
          variant_tags(resource), nominal_arguments(resource) {}
};

inline bool checked_type_node_is_interface_nominal(const CheckedTypeNode& node) noexcept {
    return node.kind == IR_TYPE_PTR &&
        node.metadata_kind == static_cast<std::uint8_t>(VJ_TYPE_INTERFACE + 1);
}

// Admission-only borrowed source provenance, separate from owned graph metadata.
struct SourceNominalOrigin {
    const ASTDecl* declaration = nullptr;
    std::uint32_t alternative = UINT32_MAX; // Synthetic enum payload, otherwise absent.
    const ASTEnumDecl* enum_declaration = nullptr;
};

class CheckedTypeGraph final {
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    std::shared_ptr<ComponentCandidateMemory> memory_;
    CandidateVector<std::uint32_t> representatives_;
    CandidateVector<CheckedTypeNode> nodes_;
    CandidateVector<std::uint32_t> roots_;

    [[nodiscard]] std::pmr::memory_resource* resource() const noexcept {
        return memory_ ? static_cast<std::pmr::memory_resource*>(memory_.get()) : std::pmr::get_default_resource();
    }

public:
    using OwnedNodeVector = CandidateVector<CheckedTypeNode>;
    using OwnedRootVector = CandidateVector<std::uint32_t>;
    CheckedTypeGraph() = default;
    explicit CheckedTypeGraph(std::shared_ptr<ComponentCandidateMemory> memory)
        : memory_(std::move(memory)),
          representatives_(ComponentCandidateAllocator<std::uint32_t>{memory_}),
          nodes_(ComponentCandidateAllocator<CheckedTypeNode>{memory_}),
          roots_(ComponentCandidateAllocator<std::uint32_t>{memory_}) {}
    CheckedTypeGraph(const CheckedTypeGraph& other) : CheckedTypeGraph(other.memory_) {
        copy_contents_from(other);
    }
    CheckedTypeGraph& operator=(const CheckedTypeGraph& other) {
        if (this == &other) return *this;
        auto replacement = other.clone_into(memory_);
        *this = std::move(replacement);
        return *this;
    }
    CheckedTypeGraph(CheckedTypeGraph&&) noexcept = default;
    CheckedTypeGraph& operator=(CheckedTypeGraph&&) noexcept = default;

    [[nodiscard]] static std::optional<CheckedTypeGraph> capture(
        std::span<const IRType* const> roots, std::string& error,
        std::unordered_map<const IRType*, std::uint32_t>* captured_ids = nullptr) {
        error.clear();
        CheckedTypeGraph graph;
        std::unordered_map<const IRType*, std::uint32_t> ids;
        std::vector<const IRType*> pending;
        const auto intern = [&](const IRType* source) -> std::optional<std::uint32_t> {
            if (!source) {
                error = "checked type graph contains a missing type";
                return std::nullopt;
            }
            if (const auto found = ids.find(source); found != ids.end()) return found->second;
            if (pending.size() >= std::numeric_limits<std::uint32_t>::max()) {
                error = "checked type graph exceeds the node identity limit";
                return std::nullopt;
            }
            const auto id = static_cast<std::uint32_t>(pending.size());
            ids.emplace(source, id);
            pending.push_back(source);
            graph.nodes_.emplace_back(graph.resource());
            return id;
        };
        for (const auto* root : roots) {
            const auto id = intern(root);
            if (!id) return std::nullopt;
            graph.roots_.push_back(*id);
        }
        // Iterative publication handles cycles and deep graphs without native
        // stack recursion. Build a local node: interning can reallocate nodes_.
        for (std::size_t cursor = 0; cursor < pending.size(); ++cursor) {
            const IRType& source = *pending[cursor];
            if (source.kind < IR_TYPE_VOID || source.kind > IR_TYPE_DYNAMIC_OBJECT) {
                error = "checked type graph contains an invalid kind";
                return std::nullopt;
            }
            if ((source.is_checked_variant && (source.kind!=IR_TYPE_STRUCT || source.struct_type.field_count!=0)) ||
                (!source.is_checked_variant && (source.checked_variants || source.checked_variant_count))) {
                error="checked enum metadata has an invalid owner"; return std::nullopt;
            }
            CheckedTypeNode node{graph.resource()};
            node.kind = source.kind;
            if (source.name_length != 0 && !source.name) {
                error = "checked type name has no storage";
                return std::nullopt;
            }
            if (source.name) node.name.assign(source.name, source.name_length);
            if (source.defining_module_path) node.defining_module = source.defining_module_path;
            node.declaration_offset = source.declaration_offset;
            node.has_declaration_offset = source.has_declaration_offset;
            node.metadata_kind = source.metadata_kind;
            node.visibility = source.metadata_visibility;
            const auto edge = [&](const IRType* child, auto& out) {
                const auto id = intern(child);
                if (!id) {
                    error += " at parent kind " + std::to_string(source.kind);
                    if (source.name) error += " (" + std::string(source.name, source.name_length) + ")";
                    return false;
                }
                out.push_back(*id);
                return true;
            };
            const auto edges = [&](IRType* const* children, std::size_t count, auto& out) {
                if ((count != 0 && !children) ||
                    count > std::numeric_limits<std::uint32_t>::max()) {
                    error = "checked type graph contains an invalid child table";
                    return false;
                }
                for (std::size_t index = 0; index < count; ++index)
                    if (!edge(children[index], out)) return false;
                return true;
            };
            if (!edges(source.nominal_type_args, source.nominal_type_arg_count,
                       node.nominal_arguments)) return std::nullopt;
            switch (source.kind) {
                case IR_TYPE_VOID: case IR_TYPE_I1: case IR_TYPE_I8:
                case IR_TYPE_I16: case IR_TYPE_I32: case IR_TYPE_I64:
                case IR_TYPE_F32: case IR_TYPE_F64: case IR_TYPE_STRING:
                case IR_TYPE_NULL: case IR_TYPE_BYTES: case IR_TYPE_DYNAMIC_OBJECT:
                    break;
                case IR_TYPE_TASK:
                    if (!edge(source.task_result, node.children)) return std::nullopt;
                    break;
                case IR_TYPE_NULLABLE:
                    if (!edge(source.nullable_inner, node.children)) return std::nullopt;
                    break;
                case IR_TYPE_PTR:
                    if (!edge(source.pointer.pointee_type, node.children)) return std::nullopt;
                    break;
                case IR_TYPE_ARRAY:
                    node.array_length = source.array.length;
                    node.array_fixed_length = source.array.fixed_length;
                    if (!edge(source.array.element_type, node.children)) return std::nullopt;
                    break;
                case IR_TYPE_UNION:
                    if (source.union_type.variant_count == 0) {
                        error = "checked union has no alternatives";
                        return std::nullopt;
                    }
                    if (!edges(source.union_type.variants, source.union_type.variant_count,
                               node.children)) return std::nullopt;
                    break;
                case IR_TYPE_STRUCT:
                    if (source.is_checked_variant) {
                        node.is_variant = true;
                        if (source.checked_variant_count && !source.checked_variants) {
                            error = "checked enum has no alternative storage"; return std::nullopt;
                        }
                        for (size_t i=0; i<source.checked_variant_count; ++i) {
                            const auto& alternative = source.checked_variants[i];
                            if (!alternative.name || !edge(alternative.payload,node.children)) {
                                error = "checked enum alternative has missing name or payload type"; return std::nullopt;
                            }
                            node.variant_tags.push_back(alternative.tag);
                            node.field_names.emplace_back(alternative.name);
                        }
                        break;
                    }
                    if (!edges(source.struct_type.field_types, source.struct_type.field_count,
                               node.children)) return std::nullopt;
                    for (std::size_t index = 0; index < source.struct_type.field_count; ++index) {
                        if (!source.struct_type.field_names || !source.struct_type.field_names[index]) {
                            error = "checked record field has no name";
                            return std::nullopt;
                        }
                        node.field_names.emplace_back(source.struct_type.field_names[index]);
                    }
                    break;
                case IR_TYPE_FUNCTION:
                    node.variadic = source.function.is_variadic;
                    if (!edge(source.function.return_type, node.children) ||
                        !edges(source.function.param_types, source.function.param_count,
                               node.children)) return std::nullopt;
                    break;
                case IR_TYPE_ANY:
                    break;
            }
            graph.nodes_[cursor] = std::move(node);
        }
        if (!graph.finish_admission(error)) return std::nullopt;
        if (captured_ids) *captured_ids = std::move(ids);
        return graph;
    }

    // Capture the checker-owned graph directly; no IRType objects are produced.
    // Alias/resolved-variable chains are transparent, while nullable qualifiers
    // remain explicit graph nodes. Iterative discovery preserves recursive edges.
    [[nodiscard]] static std::optional<CheckedTypeGraph> capture_source(
        std::span<const Type* const> roots, std::string& error,
        std::unordered_map<const Type*, uint32_t>* captured_ids = nullptr,
        std::vector<SourceNominalOrigin>* captured_origins = nullptr,
        const vj::semantic::CheckedCompilationGraph* sources = nullptr) {
        error.clear();
        CheckedTypeGraph graph;
        std::vector<SourceNominalOrigin> origins;
        using Key = std::pair<const Type*, bool>;
        Type unit_payload{};
        unit_payload.kind = TypeKind::TYPE_VOID;
        struct KeyHash {
            std::size_t operator()(const Key& key) const noexcept {
                const auto pointer = std::hash<const Type*>{}(key.first);
                const auto nullable = std::hash<bool>{}(key.second);
                return pointer ^ (nullable + static_cast<std::size_t>(0x9e3779b9) +
                    (pointer << 6) + (pointer >> 2));
            }
        };
        struct KeyEqual {
            bool operator()(const Key& left, const Key& right) const noexcept {
                return left.first == right.first && left.second == right.second;
            }
        };
        std::unordered_map<Key, uint32_t, KeyHash, KeyEqual> ids;
        std::unordered_map<const Type*, uint32_t> source_ids;
        std::vector<Key> pending;
        // Source lowering supplies the complete checked root set up front.
        // Reserve the identity/index tables once so recursive graph discovery
        // does not repeatedly rehash or grow while constructing the immutable
        // generation-owned type graph. The reserve is an allocation policy
        // only; graph identity, validation and recursive discovery are
        // unchanged.
        const auto root_capacity = roots.size() > SIZE_MAX - 16 ? roots.size() : roots.size() + 16;
        ids.reserve(root_capacity);
        source_ids.reserve(root_capacity);
        pending.reserve(root_capacity);
        origins.reserve(root_capacity);
        const auto intern_key = [&](Key key) -> std::optional<uint32_t> {
            const auto found = ids.find(key);
            if (found != ids.end()) return found->second;
            if (pending.size() == UINT32_MAX) { error = "source type graph exceeds ABI limits"; return std::nullopt; }
            const auto id = static_cast<uint32_t>(pending.size());
            ids.emplace(key, id);
            pending.push_back(key);
            graph.nodes_.emplace_back(graph.resource());
            origins.emplace_back();
            return id;
        };
        const auto intern = [&](const Type* source) -> std::optional<uint32_t> {
            // Semantic type pointers are borrowed admission inputs.  A null,
            // misaligned, or low sentinel value is never a valid Type object;
            // reject it before any field access so malformed publication
            // cannot become an optimizer-dependent crash in deferred CFG
            // lowering.
            const auto address = reinterpret_cast<std::uintptr_t>(source);
            if (!source || address < alignof(Type) || address % alignof(Type) != 0) {
                error = "source type graph contains an invalid semantic type pointer";
                return std::nullopt;
            }
            // Checked source objects are immutable for this capture. The owned
            // identity table admits each original pointer once, including its
            // alias-chain nullability; graph equivalence remains structural.
            if (const auto found = source_ids.find(source); found != source_ids.end())
                return found->second;
            const auto* original = source;
            bool nullable = false;
            std::unordered_set<const Type*> chain;
            while (source) {
                const auto address = reinterpret_cast<std::uintptr_t>(source);
                if (address < alignof(Type) || address % alignof(Type) != 0) {
                    error = "source type graph contains an invalid alias or variable edge";
                    return std::nullopt;
                }
                nullable |= (source->flags & static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE)) != 0;
                if (source->kind != TypeKind::TYPE_ALIAS && source->kind != TypeKind::TYPE_VAR) break;
                if (!chain.insert(source).second) { error = "source type contains an unguarded alias cycle"; return std::nullopt; }
                if (source->kind == TypeKind::TYPE_ALIAS) {
                    if (!source->as.alias.is_resolved || source->as.alias.type_param_count) {
                        error = "source type alias is not completely checked"; return std::nullopt;
                    }
                    source = source->as.alias.aliased_type;
                } else source = source->as.var.resolved;
            }
            if (!source) { error = "source type graph has a missing or unresolved type"; return std::nullopt; }
            if (sources && source->kind == TypeKind::TYPE_STRUCT) {
                const auto& nominal = source->as.structure;
                if (!nominal.enum_declaration &&
                    !nominal.field_count && !nominal.method_count &&
                    !nominal.type_param_count && !nominal.applied_arg_count && nominal.name &&
                    nominal.defining_module_path && nominal.has_declaration_offset) {
                    if (const Type* complete = sources->external_complete_nominal_type(
                            nominal.defining_module_path,
                            std::string_view(nominal.name, nominal.name_length),
                            nominal.declaration_offset)) {
                        const auto& owner = complete->as.structure;
                        if (!nominal.checked_enum_constructor_count ||
                            (owner.enum_declaration && nominal.checked_enum_constructors &&
                             nominal.checked_enum_constructor_count ==
                                 owner.checked_enum_constructor_count)) source = complete;
                    }
                }
            }
            const auto id = intern_key({source, nullable});
            if (id) source_ids[original] = *id;
            return id;
        };
        for (const auto* root : roots) {
            const auto id = intern(root);
            if (!id) return std::nullopt;
            graph.roots_.push_back(*id);
        }
        for (size_t cursor = 0; cursor < pending.size(); ++cursor) {
            const auto [source, nullable] = pending[cursor];
            // Synthetic payload records are already complete and have no source pointer.
            if (!source) continue;
            CheckedTypeNode node{graph.resource()};
            if (nullable) {
                node.kind = IR_TYPE_NULLABLE;
                const auto inner = intern_key({source, false});
                if (!inner) return std::nullopt;
                node.children.push_back(*inner);
                graph.nodes_[cursor] = std::move(node);
                continue;
            }
            const auto edge = [&](const Type* type, auto& output) {
                const auto id = intern(type);
                if (!id) return false;
                output.push_back(*id);
                return true;
            };
            const auto edges = [&](Type* const* types, size_t count) {
                if (count > UINT32_MAX || (count && !types)) {
                    error = "source type graph has an invalid child table (kind=" +
                        std::to_string(static_cast<unsigned>(source->kind)) + ", children=" +
                        std::to_string(count) + ", table=" + (types ? "present" : "missing");
                    if (source->kind == TypeKind::TYPE_FUNCTION) {
                        error += ", parameters=";
                        error += std::to_string(source->as.function.param_count);
                        error += ", variadic=";
                        error += source->as.function.is_variadic ? "true" : "false";
                    }
                    error += ")";
                    return false;
                }
                for (size_t index = 0; index < count; ++index)
                    if (!edge(types[index], node.children)) return false;
                return true;
            };
            using enum TypeKind;
            switch (source->kind) {
                case TYPE_VOID: node.kind = IR_TYPE_VOID; break;
                case TYPE_BOOL: node.kind = IR_TYPE_I1; break;
                case TYPE_INT: node.kind = IR_TYPE_I64; break;
                case TYPE_FLOAT: node.kind = IR_TYPE_F64; break;
                case TYPE_STRING: node.kind = IR_TYPE_STRING; break;
                case TYPE_BYTES: node.kind = IR_TYPE_BYTES; break;
                case TYPE_ANY: node.kind = IR_TYPE_ANY; break;
                case TYPE_OBJECT: node.kind = IR_TYPE_ANY; break;
                case TYPE_NULL: node.kind = IR_TYPE_NULL; break;
                case TYPE_ARRAY:
                    node.kind = IR_TYPE_ARRAY;
                    if (source->as.array.size < -1 || (source->as.array.size >= 0 &&
                        static_cast<uint64_t>(source->as.array.size) > SIZE_MAX)) { error = "source array extent is invalid"; return std::nullopt; }
                    node.array_fixed_length = source->as.array.size >= 0;
                    node.array_length = node.array_fixed_length ? static_cast<size_t>(source->as.array.size) : 0;
                    if (!edge(source->as.array.element_type, node.children)) return std::nullopt;
                    break;
                case TYPE_TASK:
                    node.kind = IR_TYPE_TASK;
                    if (!edge(source->as.task.result_type, node.children)) return std::nullopt;
                    break;
                case TYPE_INTERFACE: {
                    const auto& interface_type = source->as.interface_type;
                    if (!interface_type.name || !interface_type.name_length ||
                        !interface_type.defining_module_path ||
                        !interface_type.has_declaration_offset ||
                        interface_type.applied_arg_count != interface_type.type_param_count ||
                        (interface_type.applied_arg_count && !interface_type.applied_args)) {
                        error = "source interface lacks a complete nominal declaration: ";
                        if (interface_type.name)
                            error.append(interface_type.name, interface_type.name_length);
                        return std::nullopt;
                    }
                    node.kind = IR_TYPE_PTR;
                    node.metadata_kind = static_cast<std::uint8_t>(VJ_TYPE_INTERFACE + 1);
                    node.name.assign(interface_type.name, interface_type.name_length);
                    node.defining_module = interface_type.defining_module_path;
                    node.declaration_offset = interface_type.declaration_offset;
                    node.has_declaration_offset = true;
                    if (!edge(&unit_payload, node.children)) return std::nullopt;
                    for (size_t index = 0; index < interface_type.applied_arg_count; ++index)
                        if (!edge(interface_type.applied_args[index], node.nominal_arguments))
                            return std::nullopt;
                    break;
                }
                case TYPE_FUNCTION:
                    node.kind = IR_TYPE_FUNCTION;
                    if (source->as.function.type_param_count) {
                        char signature[512]{};
                        type_to_string(const_cast<Type*>(source), signature, sizeof(signature));
                        error = "source function type is not instantiated: ";
                        error += signature;
                        const Type* return_type = source->as.function.return_type;
                        if (return_type && return_type->kind == TYPE_STRUCT &&
                            return_type->as.structure.enum_declaration) {
                            const auto& owner = return_type->as.structure;
                            error += " (enum owner arguments=";
                            error += std::to_string(owner.applied_arg_count);
                            error += "/";
                            error += std::to_string(owner.type_param_count);
                            error += ", constructor metadata=";
                            error += std::to_string(owner.checked_enum_constructor_count);
                            error += ")";
                        }
                        return std::nullopt;
                    }
                    node.variadic = source->as.function.is_variadic;
                    if (!edge(source->as.function.return_type, node.children) ||
                        !edges(source->as.function.param_types, source->as.function.param_count)) return std::nullopt;
                    break;
                case TYPE_UNION:
                    node.kind = IR_TYPE_UNION;
                    if (!source->as.union_type.variant_count ||
                        !edges(source->as.union_type.variants, source->as.union_type.variant_count)) {
                        if (error.empty()) error = "source union has no alternatives";
                        return std::nullopt;
                    }
                    break;
                case TYPE_STRUCT: {
                    node.kind = IR_TYPE_STRUCT;
                    const auto& record = source->as.structure;
                    origins[cursor] =
                        {record.definition_declaration, UINT32_MAX, record.enum_declaration};
                    if (!record.name || !record.defining_module_path || !record.has_declaration_offset ||
                        (record.type_param_count && record.applied_arg_count != record.type_param_count) ||
                        record.field_count > UINT32_MAX || (record.field_count && !record.fields) ||
                        record.applied_arg_count > UINT32_MAX || (record.applied_arg_count && !record.applied_args)) {
                        error = "source record lacks a complete nominal declaration: ";
                        if (record.name) error.append(record.name, record.name_length);
                        error += " type_params=";
                        error += std::to_string(record.type_param_count);
                        error += " applied_args=";
                        error += std::to_string(record.applied_arg_count);
                        error += " module=";
                        error += record.defining_module_path ? "present" : "missing";
                        error += " declaration_offset=";
                        error += record.has_declaration_offset ? "present" : "missing";
                        error += " fields=";
                        error += std::to_string(record.field_count);
                        return std::nullopt;
                    }
                    node.name.assign(record.name, record.name_length);
                    node.defining_module = record.defining_module_path;
                    node.declaration_offset = record.declaration_offset;
                    node.has_declaration_offset = true;
                    if (record.enum_declaration) {
                        const auto& enumeration = *record.enum_declaration;
                        const bool generic_owner = enumeration.type_param_count != 0;
                        bool applied_arguments_complete =
                            generic_owner && enumeration.type_param_count == record.type_param_count &&
                            record.type_param_count == record.applied_arg_count && record.applied_args;
                        for (size_t argument = 0;
                             applied_arguments_complete && argument < record.applied_arg_count;
                             ++argument) {
                            applied_arguments_complete = record.applied_args[argument] &&
                                !type_has_unresolved_vars(record.applied_args[argument]);
                        }
                        if (!enumeration.variant_count || enumeration.variant_count > UINT32_MAX ||
                            !enumeration.variants ||
                            (generic_owner ? !applied_arguments_complete
                                           : (record.applied_arg_count || record.type_param_count))) {
                            error = "source enum has incomplete alternative metadata";
                            error += ": ";
                            error.append(record.name, record.name_length);
                            error += " declaration_params=";
                            error += std::to_string(enumeration.type_param_count);
                            error += " record_params=";
                            error += std::to_string(record.type_param_count);
                            error += " applied_args=";
                            error += std::to_string(record.applied_arg_count);
                            error += " variants=";
                            error += std::to_string(enumeration.variant_count);
                            error += " variants_present=";
                            error += enumeration.variants ? "true" : "false";
                            if (generic_owner && record.applied_args) {
                                for (size_t argument = 0;
                                     argument < record.applied_arg_count; ++argument) {
                                    if (!record.applied_args[argument] ||
                                        type_has_unresolved_vars(record.applied_args[argument])) {
                                        error += " unresolved_argument=";
                                        error += std::to_string(argument);
                                        break;
                                    }
                                }
                            }
                            return std::nullopt;
                        }
                        node.is_variant = true;
                        // Semantic modifiers copy the nominal view. Its constructors still
                        // return the present enum declaration with the same applied arguments.
                        Type present = *source;
                        present.flags &= ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
                        for (size_t index = 0; index < record.applied_arg_count; ++index)
                            if (!edge(record.applied_args[index], node.nominal_arguments)) return std::nullopt;
                        for (size_t index = 0; index < enumeration.variant_count; ++index) {
                            const auto& alternative = enumeration.variants[index];
                            if (!alternative.name || !alternative.name_length) {
                                error = "source enum alternative has no name"; return std::nullopt;
                            }
                            const Type* payload = &unit_payload;
                            std::vector<const Type*> checked_payload_fields;
                            if (alternative.has_data || alternative.tuple_type_count || alternative.field_count) {
                                if (!record.checked_enum_constructors ||
                                    record.checked_enum_constructor_count != enumeration.variant_count) {
                                    error = "source enum payload requires checked semantic type metadata";
                                    if (record.name) {
                                        error += ": ";
                                        error.append(record.name, record.name_length);
                                    }
                                    if (record.defining_module_path) {
                                        error += " (";
                                        error += record.defining_module_path;
                                        error += ")";
                                    }
                                    return std::nullopt;
                                }
                                const auto* signature = record.checked_enum_constructors[index];
                                const size_t count = alternative.is_struct_variant
                                    ? alternative.field_count : alternative.tuple_type_count;
                                if (!signature || signature->kind != TYPE_FUNCTION ||
                                    signature->as.function.param_count != count || !count || count > UINT32_MAX ||
                                    !signature->as.function.param_types || !alternative.has_data ||
                                    (alternative.is_struct_variant ? alternative.tuple_type_count != 0 : alternative.field_count != 0) ||
                                    (alternative.is_struct_variant && !alternative.fields) ||
                                    signature->as.function.is_variadic ||
                                    signature->as.function.type_param_count ||
                                    !type_equal(signature->as.function.return_type, &present)) {
                                    error = "source enum payload signature disagrees with checked declaration";
                                    return std::nullopt;
                                }
                                checked_payload_fields.assign(signature->as.function.param_types,
                                    signature->as.function.param_types + count);
                                if (count == 1 && !alternative.is_struct_variant) {
                                    payload = signature->as.function.param_types[0];
                                } else {
                                    CheckedTypeNode aggregate;
                                    aggregate.kind = IR_TYPE_STRUCT;
                                    aggregate.nominal_arguments = node.nominal_arguments;
                                    aggregate.name.assign(node.name);
                                    aggregate.name.append("::");
                                    aggregate.name.append(alternative.name, alternative.name_length);
                                    aggregate.defining_module = node.defining_module;
                                    aggregate.declaration_offset = alternative.location.offset;
                                    aggregate.has_declaration_offset = true;
                                    for (size_t field = 0; field < count; ++field) {
                                        if (!edge(signature->as.function.param_types[field], aggregate.children)) return std::nullopt;
                                        if (alternative.is_struct_variant) {
                                            const auto& declaration = alternative.fields[field];
                                            if (!declaration.name || !declaration.name_length) {
                                                error = "source enum payload field has no name"; return std::nullopt;
                                            }
                                            aggregate.field_names.emplace_back(declaration.name, declaration.name_length);
                                        } else {
                                            const auto field_name = std::to_string(field);
                                            aggregate.field_names.emplace_back(field_name.data(), field_name.size());
                                        }
                                    }
                                    if (pending.size() == UINT32_MAX) {
                                        error = "source type graph exceeds ABI limits"; return std::nullopt;
                                    }
                                    node.children.push_back(static_cast<uint32_t>(pending.size()));
                                    pending.push_back({nullptr, false});
                                    graph.nodes_.push_back(std::move(aggregate));
                                    origins.push_back({record.definition_declaration,
                                        static_cast<uint32_t>(index), record.enum_declaration});
                                    node.variant_tags.push_back(static_cast<int64_t>(index));
                                    node.field_names.emplace_back(alternative.name, alternative.name_length);
                                    continue;
                                }
                            }
                            // A single payload remains the enum child, while a
                            // multi-field payload is represented by a synthetic
                            // record. Publish each field as a source root as
                            // well, so nested generic enum instances receive
                            // their own variant metadata and layouts.
                            for (const auto* field_type : checked_payload_fields)
                                if (!intern(field_type)) return std::nullopt;
                            if (!edge(payload, node.children)) return std::nullopt;
                            node.variant_tags.push_back(static_cast<int64_t>(index));
                            node.field_names.emplace_back(alternative.name, alternative.name_length);
                        }
                        break;
                    }
                    for (size_t index = 0; index < record.applied_arg_count; ++index)
                        if (!edge(record.applied_args[index], node.nominal_arguments)) return std::nullopt;
                    for (size_t index = 0; index < record.field_count; ++index) {
                        const auto& field = record.fields[index];
                        if (!field.name || !edge(field.type, node.children)) {
                            if (error.empty()) error = "source record field has missing metadata";
                            return std::nullopt;
                        }
                        node.field_names.emplace_back(field.name, field.name_length);
                    }
                    break;
                }
                default: error = "source type graph kind is not implemented: " + std::to_string(static_cast<unsigned>(source->kind)); return std::nullopt;
            }
            graph.nodes_[cursor] = std::move(node);
        }
        // Nominal identity is a source-level identity, not an arena pointer.
        // Packed interfaces and promoted source owners intentionally allocate
        // distinct AST declarations; they must still converge when their
        // authenticated module path, declaration offset, and name match.
        std::map<std::tuple<std::string,std::size_t,std::string>, std::uint32_t> declarations;
        for (std::size_t index = 0; index < graph.nodes_.size(); ++index) {
            auto& node = graph.nodes_[index];
            if (node.kind != IR_TYPE_STRUCT) continue;
            const auto* declaration = origins[index].declaration;
            if (!declaration) {
                // Hydrated signature/field types need not carry an AST
                // anchor. Only the admitted external owner can authorize
                // their persisted nominal identity before canonicalization.
                if (!sources || !node.has_declaration_offset ||
                    !sources->has_external_nominal_declaration(
                        node.defining_module,node.name,node.declaration_offset)) continue;
                const auto [owner,inserted]=declarations.emplace(
                    std::tuple{node.defining_module,node.declaration_offset,node.name},
                    static_cast<std::uint32_t>(declarations.size())+1);
                (void)inserted;node.nominal_declaration_id=owner->second;
                continue;
            }
            const char* declaration_name = declaration->type == ASTDeclType::DECL_STRUCT
                ? declaration->as.struct_decl.name
                : declaration->type == ASTDeclType::DECL_ENUM
                    ? declaration->as.enum_decl.name : nullptr;
            const std::size_t declaration_length = declaration->type == ASTDeclType::DECL_STRUCT
                ? declaration->as.struct_decl.name_length
                : declaration->type == ASTDeclType::DECL_ENUM
                    ? declaration->as.enum_decl.name_length : 0;
            if (!declaration_name || !declaration_length || node.defining_module.empty()) {
                error = "source nominal declaration lacks stable identity";
                return std::nullopt;
            }
            const auto stable_key=std::tuple{node.defining_module,declaration->location.offset,
                std::string(declaration_name,declaration_length)};
            const auto [owner, inserted] = declarations.emplace(std::move(stable_key),
                static_cast<std::uint32_t>(declarations.size()) + 1);
            (void)inserted;
            node.nominal_declaration_id = owner->second;
            node.nominal_alternative = origins[index].alternative;
        }
        if (!graph.finish_admission(error)) return std::nullopt;
        source_ids.erase(&unit_payload);
        if (captured_ids) *captured_ids = std::move(source_ids);
        if (captured_origins) *captured_origins = std::move(origins);
        return graph;
    }

    // Decoders supply owned tables, never cached equivalence representatives.
    // Byte/allocation limits belong to the decoder before table construction.
    [[nodiscard]] static std::optional<CheckedTypeGraph> admit_owned(
        std::vector<CheckedTypeNode> nodes, std::vector<std::uint32_t> roots,
        std::string& error) {
        error.clear();
        CheckedTypeGraph graph;
        graph.nodes_.reserve(nodes.size());
        for (auto& node : nodes) graph.nodes_.push_back(std::move(node));
        graph.roots_.assign(roots.begin(), roots.end());
        if (!graph.finish_admission(error)) return std::nullopt;
        return graph;
    }

    // Candidate program linking transfers already-accounted owned rows into
    // the graph. Keep the allocator owner attached to every nested PMR field.
    [[nodiscard]] static std::optional<CheckedTypeGraph> admit_owned(
        OwnedNodeVector nodes, OwnedRootVector roots,
        const std::shared_ptr<ComponentCandidateMemory>& memory,
        std::string& error) {
        error.clear();
        CheckedTypeGraph graph{memory};
        if (nodes.get_allocator().memory().get() != memory.get() ||
            roots.get_allocator().memory().get() != memory.get()) {
            error = "candidate type graph rows use a different allocation owner";
            return std::nullopt;
        }
        graph.nodes_ = std::move(nodes);
        graph.roots_ = std::move(roots);
        if (!graph.finish_admission(error)) return std::nullopt;
        return graph;
    }

    [[nodiscard]] CheckedTypeGraph clone_into(
        const std::shared_ptr<ComponentCandidateMemory>& memory) const {
        CheckedTypeGraph result{memory};
        result.copy_contents_from(*this);
        return result;
    }

private:
    void copy_contents_from(const CheckedTypeGraph& source) {
        nodes_.reserve(source.nodes_.size());
        for (const auto& source_node : source.nodes_) {
            CheckedTypeNode node{resource()};
            node = source_node;
            nodes_.push_back(std::move(node));
        }
        roots_.assign(source.roots_.begin(), source.roots_.end());
        representatives_.assign(source.representatives_.begin(), source.representatives_.end());
    }

public:
    [[nodiscard]] std::span<const CheckedTypeNode> nodes() const noexcept { return nodes_; }
    [[nodiscard]] std::span<const std::uint32_t> roots() const noexcept { return roots_; }
    [[nodiscard]] std::optional<std::uint32_t> ensure_dynamic_object(std::string& error) {
        error.clear();
        for (std::uint32_t index = 0; index < nodes_.size(); ++index)
            if (nodes_[index].kind == IR_TYPE_DYNAMIC_OBJECT) return index;
        if (nodes_.size() >= UINT32_MAX) {
            error = "checked type graph cannot add a dynamic object"; return std::nullopt;
        }
        const auto index = static_cast<std::uint32_t>(nodes_.size());
        CheckedTypeNode object{resource()};
        object.kind = IR_TYPE_DYNAMIC_OBJECT;
        nodes_.push_back(std::move(object));
        roots_.push_back(index);
        if (!finish_admission(error)) return std::nullopt;
        return index;
    }

    // Canonical identities preserve exact child edges and nominal records.
    // Zero remains available as absent metadata at the runtime ABI boundary.
    [[nodiscard]] std::optional<std::uint32_t> identity(std::uint32_t node) const noexcept {
        if (node >= representatives_.size()) return std::nullopt;
        return representatives_[node] + 1;
    }

    // Identities name canonical representatives, not arbitrary raw node indexes.
    // Admission and host merges retain representative fixed points; checking the
    // existing owner avoids a second reverse index and stale merge-time entries.
    [[nodiscard]] std::optional<std::uint32_t> canonical_node(
        std::uint32_t word) const noexcept {
        if (!word) return std::nullopt;
        const auto node = word - 1;
        if (node >= representatives_.size() || representatives_[node] != node)
            return std::nullopt;
        return node;
    }

    [[nodiscard]] bool equivalent(std::uint32_t left, std::uint32_t right) const noexcept {
        return left < representatives_.size() && right < representatives_.size() &&
            representatives_[left] == representatives_[right];
    }

private:
    class ComparedTypePairs {
    public:
        explicit ComparedTypePairs(std::pmr::memory_resource* memory) : overflow_(memory) {}

        bool insert(std::uint64_t pair) {
            const auto end = local_.begin() + size_;
            if (std::find(local_.begin(), end, pair) != end) return false;
            if (size_ == local_.size()) return overflow_.insert(pair).second;
            local_[size_++] = pair;
            return true;
        }

    private:
        std::array<std::uint64_t, 8> local_;
        std::size_t size_ = 0;
        std::pmr::unordered_set<std::uint64_t> overflow_;
    };

public:
    [[nodiscard]] bool structurally_equivalent(std::uint32_t left,
                                                std::uint32_t right) const {
        if (equivalent(left, right)) return true;
        ComparedTypePairs seen{resource()};
        const auto compare = [&](auto&& self, std::uint32_t a, std::uint32_t b) -> bool {
            if (a >= nodes_.size() || b >= nodes_.size()) return false;
            a = representatives_[a]; b = representatives_[b];
            if (a == b) return true;
            const auto key = (static_cast<std::uint64_t>(a) << 32) | b;
            if (!seen.insert(key)) return true;
            const auto& left_node = nodes_[a];
            const auto& right_node = nodes_[b];
            if (left_node.kind != right_node.kind ||
                left_node.metadata_kind != right_node.metadata_kind ||
                left_node.visibility != right_node.visibility ||
                left_node.is_variant != right_node.is_variant ||
                left_node.variadic != right_node.variadic ||
                left_node.array_fixed_length != right_node.array_fixed_length ||
                left_node.array_length != right_node.array_length ||
                left_node.field_names != right_node.field_names ||
                left_node.variant_tags != right_node.variant_tags ||
                left_node.children.size() != right_node.children.size() ||
                left_node.nominal_arguments.size() != right_node.nominal_arguments.size()) return false;
            if (checked_type_node_is_interface_nominal(left_node) &&
                checked_type_node_is_interface_nominal(right_node) &&
                (left_node.name != right_node.name ||
                 !checked_type_paths_relocatable_equal(left_node.defining_module,
                                                       right_node.defining_module) ||
                 left_node.declaration_offset != right_node.declaration_offset)) return false;
            if (left_node.kind == IR_TYPE_STRUCT && left_node.nominal_declaration_id &&
                right_node.nominal_declaration_id &&
                (left_node.name != right_node.name || !checked_type_paths_relocatable_equal(left_node.defining_module, right_node.defining_module) ||
                 left_node.declaration_offset != right_node.declaration_offset)) return false;
            for (std::size_t i = 0; i < left_node.children.size(); ++i)
                if (!self(self, left_node.children[i], right_node.children[i])) return false;
            for (std::size_t i = 0; i < left_node.nominal_arguments.size(); ++i)
                if (!self(self, left_node.nominal_arguments[i], right_node.nominal_arguments[i])) return false;
            return true;
        };
        return compare(compare, left, right);
    }

    // Relocation-only nominal comparison. Ordinary equivalence remains tied
    // to the admitted physical owner; this boundary is used after provider
    // generation authentication when a package root has moved.
    [[nodiscard]] bool relocatable_equivalent(std::uint32_t left,
                                              std::uint32_t right) const {
        if (equivalent(left, right)) return true;
        ComparedTypePairs seen{resource()};
        const auto path_equal=[](std::string_view a,std::string_view b) {
            if (a==b) return true;
            const auto suffix=[](std::string_view path,std::string_view marker) {
                const auto at=path.rfind(marker);
                return at==std::string_view::npos?std::string_view{}:path.substr(at+marker.size());
            };
            for (const auto marker : {std::string_view{"/stdlib/"},std::string_view{"/vj_packages/"}}) {
                const auto x=suffix(a,marker),y=suffix(b,marker);
                if (!x.empty()&&!y.empty()&&x==y) return true;
            }
            return false;
        };
        const auto compare=[&](auto&& self,std::uint32_t a,std::uint32_t b)->bool {
            if (a>=nodes_.size()||b>=nodes_.size()) return false;
            a=representatives_[a];b=representatives_[b];
            if (a==b) return true;
            if (!seen.insert((static_cast<std::uint64_t>(a)<<32)|b)) return true;
            const auto& x=nodes_[a];const auto& y=nodes_[b];
            if (x.kind!=y.kind||x.name!=y.name||!path_equal(x.defining_module,y.defining_module)||
                x.declaration_offset!=y.declaration_offset||x.has_declaration_offset!=y.has_declaration_offset||
                x.metadata_kind!=y.metadata_kind||x.visibility!=y.visibility||x.is_variant!=y.is_variant||
                x.array_length!=y.array_length||x.array_fixed_length!=y.array_fixed_length||x.variadic!=y.variadic||
                x.field_names!=y.field_names||x.variant_tags!=y.variant_tags||
                x.children.size()!=y.children.size()||x.nominal_arguments.size()!=y.nominal_arguments.size()) return false;
            for (std::size_t i=0;i<x.children.size();++i) if (!self(self,x.children[i],y.children[i])) return false;
            for (std::size_t i=0;i<x.nominal_arguments.size();++i) if (!self(self,x.nominal_arguments[i],y.nominal_arguments[i])) return false;
            return true;
        };
        return compare(compare,left,right);
    }

    // Package linking may discover that two independently captured host
    // declarations are the same authenticated type. Keep the graph nodes
    // intact for provenance, but allow their canonical runtime identities to
    // converge after the linker has validated the host key and shape.
    [[nodiscard]] bool merge_representatives(std::uint32_t left,
                                              std::uint32_t right) noexcept {
        if (left >= representatives_.size() || right >= representatives_.size()) return false;
        left = representatives_[left]; right = representatives_[right];
        if (left == right) return true;
        const auto representative = std::min(left, right);
        const auto other = representative == left ? right : left;
        for (auto& value : representatives_)
            if (value == other) value = representative;
        return true;
    }

private:
    bool finish_admission(std::string& error) {
        const auto reject = [&](const char* message) { error = message; return false; };
        if (nodes_.size() > UINT32_MAX || roots_.size() > UINT32_MAX)
            return reject("owned type graph exceeds ABI counts");
        for (const auto root : roots_)
            if (root >= nodes_.size()) return reject("owned type root is out of range");
        using NominalKey = std::pair<std::uint32_t, std::uint32_t>;
        std::pmr::map<NominalKey, std::uint32_t> declarations{resource()};
        for (std::size_t index = 0; index < nodes_.size(); ++index) {
            const auto& node = nodes_[index];
            if (node.kind < IR_TYPE_VOID || node.kind > IR_TYPE_DYNAMIC_OBJECT)
                return reject("owned type kind is invalid or erased");
            if (node.metadata_kind > VJ_TYPE_COUNT || node.visibility > VJ_METADATA_INTERNAL)
                return reject("owned type reflection metadata is invalid");
            if (node.children.size() > UINT32_MAX || node.nominal_arguments.size() > UINT32_MAX)
                return reject("owned type edge count exceeds ABI limits");
            for (const auto child : node.children)
                if (child >= nodes_.size()) return reject("owned type child is out of range");
            for (const auto child : node.nominal_arguments)
                if (child >= nodes_.size()) return reject("owned nominal argument is out of range");
            if ((node.kind != IR_TYPE_ARRAY && (node.array_fixed_length || node.array_length)) ||
                (node.kind != IR_TYPE_FUNCTION && node.variadic))
                return reject("owned type metadata has the wrong kind");
            const bool record = node.kind == IR_TYPE_STRUCT;
            const bool interface_nominal = checked_type_node_is_interface_nominal(node);
            const bool nominal = record || interface_nominal;
            if (interface_nominal &&
                (node.name.empty() || node.defining_module.empty() || !node.has_declaration_offset ||
                 node.nominal_declaration_id || node.nominal_alternative != UINT32_MAX ||
                 node.is_variant || !node.field_names.empty() || !node.variant_tags.empty()))
                return reject("owned interface identity lacks bounded provenance");
            if (!nominal && (node.is_variant || !node.field_names.empty() || !node.variant_tags.empty() ||
                    !node.nominal_arguments.empty() || node.nominal_declaration_id ||
                    node.nominal_alternative != UINT32_MAX))
                return reject("owned nominal metadata has the wrong kind");
            switch (node.kind) {
                case IR_TYPE_TASK: case IR_TYPE_NULLABLE: case IR_TYPE_PTR: case IR_TYPE_ARRAY:
                    if (node.children.size() != 1) return reject("owned unary type requires one child");
                    break;
                case IR_TYPE_FUNCTION: case IR_TYPE_UNION:
                    if (node.children.empty()) return reject("owned composite type has no children");
                    break;
                case IR_TYPE_STRUCT:
                    if (node.field_names.size() != node.children.size() ||
                        (node.is_variant ? node.children.empty() || node.variant_tags.size() != node.children.size()
                                         : !node.variant_tags.empty()))
                        return reject("owned record or enum schema is incomplete");
                    {
                        std::pmr::unordered_set<std::pmr::string> names{resource()};
                        std::pmr::unordered_set<std::int64_t> tags{resource()};
                        for (const auto& name : node.field_names)
                            if (name.empty() || !names.emplace(name).second)
                                return reject("owned field or alternative name is empty or duplicated");
                        for (const auto tag : node.variant_tags)
                            if (!tags.insert(tag).second) return reject("owned enum tag is duplicated");
                    }
                    break;
                default:
                    if (!node.children.empty()) return reject("owned terminal type has children");
                    break;
            }
            if (!record) continue;
            if (!node.nominal_declaration_id) {
                if (node.nominal_alternative != UINT32_MAX)
                    return reject("owned enum payload has no declaration identity");
                continue;
            }
            if (node.nominal_declaration_id > nodes_.size() || node.name.empty() ||
                node.defining_module.empty() || !node.has_declaration_offset)
                return reject("owned declaration identity lacks bounded provenance");
            if (node.nominal_alternative != UINT32_MAX && node.is_variant)
                return reject("owned enum payload cannot be an enum");
            const NominalKey key{node.nominal_declaration_id, node.nominal_alternative};
            const auto [found, inserted] = declarations.emplace(key, static_cast<std::uint32_t>(index));
            if (!inserted) {
                const auto& previous = nodes_[found->second];
                std::string differences;
                if (node.name != previous.name) differences += " name";
                if (node.defining_module != previous.defining_module) differences += " module";
                if (node.declaration_offset != previous.declaration_offset) differences += " offset";
                if (node.metadata_kind != previous.metadata_kind) differences += " metadata-kind";
                if (node.visibility != previous.visibility) differences += " visibility";
                if (node.is_variant != previous.is_variant) {
                    differences += " enum-kind=";
                    differences += previous.is_variant ? "1/0" : "0/1";
                }
                if (node.field_names != previous.field_names) {
                    differences += " fields=";
                    differences += std::to_string(previous.field_names.size());
                    differences += "/";
                    differences += std::to_string(node.field_names.size());
                }
                if (node.variant_tags != previous.variant_tags) {
                    differences += " tags=";
                    differences += std::to_string(previous.variant_tags.size());
                    differences += "/";
                    differences += std::to_string(node.variant_tags.size());
                }
                if (node.nominal_arguments.size() != previous.nominal_arguments.size()) {
                    differences += " nominal-arguments=";
                    differences += std::to_string(previous.nominal_arguments.size());
                    differences += "/";
                    differences += std::to_string(node.nominal_arguments.size());
                }
                if (!differences.empty()) {
                    error = "owned declaration identity has conflicting schemas:" + differences;
                    error += " nodes=";
                    error += std::to_string(found->second);
                    error += "/";
                    error += std::to_string(index);
                    error += " args=";
                    error += std::to_string(previous.nominal_arguments.size());
                    error += "/";
                    error += std::to_string(node.nominal_arguments.size());
                    error += " identity=";
                    error += std::to_string(node.nominal_declaration_id);
                    error += " alternatives=";
                    error += std::to_string(previous.nominal_alternative);
                    error += "/";
                    error += std::to_string(node.nominal_alternative);
                    error += " names=";
                    error += previous.name;
                    error += "/";
                    error += node.name;
                    error += " owner=";
                    error += previous.defining_module;
                    error += ":";
                    error += std::to_string(previous.declaration_offset);
                    return false;
                }
            }
        }
        for (std::size_t index = 0; index < nodes_.size(); ++index) {
            const auto& node = nodes_[index];
            if (!node.nominal_declaration_id || node.nominal_alternative == UINT32_MAX) continue;
            const auto parent = declarations.find({node.nominal_declaration_id, UINT32_MAX});
            if (parent == declarations.end()) return reject("owned enum payload lacks its parent");
            const auto& enumeration = nodes_[parent->second];
            if (!enumeration.is_variant || node.nominal_alternative >= enumeration.children.size() ||
                enumeration.defining_module != node.defining_module)
                return reject("owned enum payload has an invalid alternative");
            // Duplicate captures may have distinct node indices for the same
            // payload. Their equivalence is checked after partition refinement.
        }
        // Nullable/union wrappers do not provide an indirection boundary.
        // Reject unguarded cycles before layout consumers inspect these edges.
        std::pmr::vector<std::uint8_t> colors(nodes_.size(), std::uint8_t{}, resource());
        const auto transparent = [&](std::uint32_t index) {
            return nodes_[index].kind == IR_TYPE_NULLABLE || nodes_[index].kind == IR_TYPE_UNION;
        };
        std::pmr::vector<std::pair<std::uint32_t, std::size_t>> pending{resource()};
        for (std::size_t index = 0; index < nodes_.size(); ++index) {
            if (colors[index] || !transparent(static_cast<std::uint32_t>(index))) continue;
            pending.clear();
            pending.emplace_back(static_cast<std::uint32_t>(index), 0);
            colors[index] = 1;
            while (!pending.empty()) {
                auto& frame = pending.back();
                const auto& children = nodes_[frame.first].children;
                if (frame.second == children.size()) {
                    colors[frame.first] = 2;
                    pending.pop_back();
                    continue;
                }
                const auto child = children[frame.second++];
                if (!transparent(child) || colors[child] == 2) continue;
                if (colors[child] == 1) return reject("owned type graph has an unguarded wrapper cycle");
                colors[child] = 1;
                pending.emplace_back(child, 0);
            }
        }
        canonicalize();
        using AppliedArguments = std::pmr::vector<std::uint32_t>;
        using AppliedKey = std::tuple<std::uint32_t, std::uint32_t, AppliedArguments>;
        std::pmr::map<AppliedKey, std::uint32_t> applications{resource()};
        for (std::size_t index = 0; index < nodes_.size(); ++index) {
            const auto& node = nodes_[index];
            if (!node.nominal_declaration_id) continue;
            AppliedArguments arguments{resource()};
            for (const auto argument : node.nominal_arguments) arguments.push_back(representatives_[argument]);
            const auto [found, inserted] = applications.emplace(
                AppliedKey{node.nominal_declaration_id, node.nominal_alternative, std::move(arguments)},
                static_cast<std::uint32_t>(index));
            if (!inserted && !equivalent(found->second, static_cast<std::uint32_t>(index)))
                return reject("owned nominal application has inconsistent field types");
        }
        // Resolve every application before validating payload edges: decoded
        // tables may place a payload before its matching generic enum owner.
        for (std::size_t index = 0; index < nodes_.size(); ++index) {
            const auto& node = nodes_[index];
            if (!node.nominal_declaration_id || node.nominal_alternative == UINT32_MAX) continue;
            AppliedArguments arguments{resource()};
            for (const auto argument : node.nominal_arguments) arguments.push_back(representatives_[argument]);
            const auto found = applications.find(
                AppliedKey{node.nominal_declaration_id, UINT32_MAX, std::move(arguments)});
            if (found == applications.end()) return reject("owned enum payload lacks its applied parent");
            const auto& parent = nodes_[found->second];
            if (!equivalent(parent.children[node.nominal_alternative], static_cast<std::uint32_t>(index)))
                return reject("owned enum alternative does not reference its payload");
        }
        return true;
    }

    // Deterministic labeled graph partition refinement. Reverse edges and
    // smaller splitters bound repeated work; ordered edge labels distinguish
    // result/parameters, union alternatives and nominal arguments. Records
    // use canonical declaration and schema edges for source captures; unowned
    // records and low-level IR captures remain distinct nominal terminals.
    void canonicalize() {
        using Label = std::tuple<IRTypeKind, std::uint8_t, std::uint8_t, std::size_t, bool, bool,
            std::size_t, std::size_t, bool, std::uint32_t, std::uint32_t,
            CheckedTypeNode::String, CheckedTypeNode::String, std::size_t, bool,
            CheckedTypeNode::Vector<CheckedTypeNode::String>, CheckedTypeNode::Vector<std::int64_t>>;
        std::pmr::map<Label, std::uint32_t> initial{resource()};
        std::pmr::vector<std::pmr::vector<std::uint32_t>> groups{resource()};
        std::pmr::vector<std::pmr::vector<std::pair<std::size_t, std::uint32_t>>> predecessors{resource()};
        predecessors.resize(nodes_.size());
        std::pmr::vector<std::uint32_t> group_of(nodes_.size(), std::uint32_t{}, resource());
        std::pmr::vector<std::uint32_t> position(nodes_.size(), std::uint32_t{}, resource());
        for (std::size_t offset = 0; offset < nodes_.size(); ++offset) {
            const auto index = static_cast<std::uint32_t>(offset);
            const auto& node = nodes_[index];
            const bool record = node.kind == IR_TYPE_STRUCT;
            const bool interface_nominal = checked_type_node_is_interface_nominal(node);
            const bool nominal = record || interface_nominal;
            const bool source_nominal = interface_nominal ||
                (record && node.nominal_declaration_id != 0);
            const std::uint32_t declaration = interface_nominal ? 0 :
                (source_nominal ? node.nominal_declaration_id : (nominal ? index + 1 : 0));
            const Label label{node.kind, node.metadata_kind, node.visibility, node.array_fixed_length ? node.array_length : 0,
                node.array_fixed_length, node.variadic,
                nominal && !source_nominal ? 0 : node.children.size(),
                nominal && !source_nominal ? 0 : node.nominal_arguments.size(),
                source_nominal, declaration, source_nominal ? node.nominal_alternative : UINT32_MAX,
                nominal ? CheckedTypeNode::String{node.name, resource()} : CheckedTypeNode::String{resource()},
                nominal ? CheckedTypeNode::String{node.defining_module, resource()} : CheckedTypeNode::String{resource()},
                nominal ? node.declaration_offset : 0, node.is_variant,
                nominal ? CheckedTypeNode::Vector<CheckedTypeNode::String>{node.field_names.begin(), node.field_names.end(), resource()}
                        : CheckedTypeNode::Vector<CheckedTypeNode::String>{resource()},
                nominal ? CheckedTypeNode::Vector<std::int64_t>{node.variant_tags.begin(), node.variant_tags.end(), resource()}
                        : CheckedTypeNode::Vector<std::int64_t>{resource()}};
            const auto [entry, inserted] = initial.emplace(label, static_cast<std::uint32_t>(groups.size()));
            if (inserted) groups.emplace_back();
            const auto group = entry->second;
            group_of[index] = group;
            position[index] = static_cast<std::uint32_t>(groups[group].size());
            groups[group].push_back(index);
            if (nominal && !source_nominal) continue;
            for (std::size_t edge = 0; edge < node.children.size(); ++edge)
                predecessors[node.children[edge]].emplace_back(edge, index);
            for (std::size_t edge = 0; edge < node.nominal_arguments.size(); ++edge)
                predecessors[node.nominal_arguments[edge]].emplace_back(node.children.size() + edge, index);
        }
        std::pmr::deque<std::uint32_t> work{resource()};
        std::pmr::vector<std::uint8_t> queued(groups.size(), std::uint8_t{1}, resource());
        for (std::size_t group = 0; group < groups.size(); ++group)
            work.push_back(static_cast<std::uint32_t>(group));
        const auto enqueue = [&](std::uint32_t group) {
            if (!queued[group]) { queued[group] = true; work.push_back(group); }
        };
        while (!work.empty()) {
            const auto splitter = work.front();
            work.pop_front();
            queued[splitter] = false;
            // Snapshot reverse transitions before splits mutate any group.
            std::pmr::map<std::size_t, std::pmr::vector<std::uint32_t>> sources_by_edge{resource()};
            for (const auto state : groups[splitter])
                for (const auto& [edge, source] : predecessors[state])
                    sources_by_edge[edge].push_back(source);
            for (const auto& [edge, sources] : sources_by_edge) {
                (void)edge;
                std::pmr::unordered_map<std::uint32_t, std::pmr::vector<std::uint32_t>> affected{resource()};
                for (const auto source : sources) affected[group_of[source]].push_back(source);
                for (const auto& [old, members] : affected) {
                    if (members.size() == groups[old].size()) continue;
                    const auto fresh = static_cast<std::uint32_t>(groups.size());
                    groups.emplace_back();
                    queued.push_back(false);
                    groups[fresh].reserve(members.size());
                    for (const auto state : members) {
                        const auto last = groups[old].back();
                        groups[old][position[state]] = last;
                        position[last] = position[state];
                        groups[old].pop_back();
                        group_of[state] = fresh;
                        position[state] = static_cast<std::uint32_t>(groups[fresh].size());
                        groups[fresh].push_back(state);
                    }
                    if (queued[old]) enqueue(fresh);
                    else enqueue(groups[fresh].size() <= groups[old].size() ? fresh : old);
                }
            }
        }
        representatives_.resize(nodes_.size());
        for (const auto& group : groups) {
            const auto representative = *std::min_element(group.begin(), group.end());
            for (const auto node : group) representatives_[node] = representative;
        }
    }

};

} // namespace vj::engine::cpp

#endif
