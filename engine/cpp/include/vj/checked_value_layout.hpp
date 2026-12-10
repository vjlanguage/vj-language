#pragma once

#include "vj/checked_type_graph.hpp"
#include "vj/checked_type_graph_codec.hpp"
#include "vj/component_candidate_allocator.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/startup_trace_event.h"
#include <algorithm>
#include <array>
#include <chrono>

namespace vj::engine::cpp {

inline constexpr std::array<std::uint64_t, 1> component_null_words{0};
inline constexpr std::array<std::uint64_t, 1> component_undefined_words{1};

// Component storage is word-aligned, including narrow source scalars. This is
// an execution layout, not a native C struct ABI or a serialized byte layout.
enum class ValueLayoutKind : std::uint8_t { Scalar, Reference, Record, Variant };

struct ValueLayout {
    using OffsetVector = std::vector<std::uint32_t, ComponentCandidateAllocator<std::uint32_t>>;
    ValueLayoutKind kind = ValueLayoutKind::Scalar;
    std::uint32_t words = 0;
    bool contains_references = false;
    std::uint32_t traversal_depth = 1;
    // Required native kind, not authority to construct or use a capability.
    std::uint32_t resource_kind = 0;
    // Record fields occupy disjoint ranges. Variant alternatives all start
    // after the discriminator; scanning must select the active alternative.
    OffsetVector child_offsets;

    ValueLayout() = default;
    explicit ValueLayout(std::shared_ptr<ComponentCandidateMemory> memory)
        : child_offsets(ComponentCandidateAllocator<std::uint32_t>{std::move(memory)}) {}
};

// Graph-local representation requirements from an admitted host contract.
// These metadata bindings cannot attach a NativeResource or authenticate a value.
struct ValueResourceShape {
    std::uint32_t shape;
    VJCompilerHostType identity;
};

struct ValueRange {
    std::uint32_t shape = 0;
    std::uint32_t offset = 0;
};

// A native-tier operand descriptor. It is frozen with the checked frame so
// execution can address a slot directly without looking up its value id,
// shape width, or shared binding on every instruction.
struct NativeValueSlot {
    std::uint32_t value = UINT32_MAX;
    std::uint32_t shape = UINT32_MAX;
    std::uint32_t offset = 0;
    std::uint32_t words = 0;
    std::uint32_t binding = UINT32_MAX;
    bool scalar = false;
    bool boolean = false;
};

struct ValueFrameLayout {
    std::vector<ValueRange, ComponentCandidateAllocator<ValueRange>> values;
    std::uint32_t words = 0;
};

// Immutable layout owner retaining exact checked nominal and child metadata.
// IDs are indices in this owner's graph. Consumers must also retain the owner;
// an equal-sized shape in another owner is not an interchangeable value type.
class CheckedValueLayouts final {
public:
    // Exact identity is required when two checked components retain one
    // value owner. Width equality alone does not authenticate roots or types.
    [[nodiscard]] static bool identical(const CheckedValueLayouts& left,
        const CheckedValueLayouts& right, std::string& error) {
        error.clear();
        const auto left_graph = CheckedTypeGraphCodec::encode(left.graph(), {}, error);
        if (!left_graph) return false;
        const auto right_graph = CheckedTypeGraphCodec::encode(right.graph(), {}, error);
        if (!right_graph) return false;
        if (*left_graph != *right_graph || left.layouts().size() != right.layouts().size()) {
            error = "optimized generation has a different checked type graph";
            return false;
        }
        for (std::size_t i = 0; i < left.layouts().size(); ++i) {
            const auto& a = left.layouts()[i];
            const auto& b = right.layouts()[i];
            if (a.kind != b.kind || a.words != b.words ||
                a.contains_references != b.contains_references ||
                a.traversal_depth != b.traversal_depth || a.resource_kind != b.resource_kind ||
                a.child_offsets.size() != b.child_offsets.size() ||
                !std::equal(a.child_offsets.begin(), a.child_offsets.end(), b.child_offsets.begin())) {
                error = "optimized generation has different value storage or root layout";
                return false;
            }
        }
        return true;
    }

    // A shared-runtime candidate can reuse an existing layout owner when its
    // checked type graph is byte-identical and its host-nominal map is
    // unchanged. Layout construction is deterministic for those inputs;
    // only enforce the candidate's possibly tighter frame bound here.
    [[nodiscard]] static bool reusable_for_graph(const CheckedValueLayouts& owner,
        const CheckedTypeGraph& graph, std::uint32_t max_words, std::string& error) {
        error.clear();
        const auto owner_graph = CheckedTypeGraphCodec::encode(owner.graph(), {}, error);
        if (!owner_graph) return false;
        const auto candidate_graph = CheckedTypeGraphCodec::encode(graph, {}, error);
        if (!candidate_graph) return false;
        if (*owner_graph != *candidate_graph || owner.layouts().size() != graph.nodes().size()) {
            error = "optimized generation has a different checked type graph";
            return false;
        }
        for (const auto& layout : owner.layouts()) {
            if (layout.words > max_words || layout.traversal_depth == 0 ||
                layout.traversal_depth == UINT32_MAX) {
                error = "optimized generation value storage exceeds its checked limits";
                return false;
            }
        }
        return true;
    }

    // Artifact hydration already retains the authenticated source program.
    // Alias its immutable type graph instead of copying every node, name, and
    // edge into a second owner. The source program remains alive through the
    // component owner, so this is a real lifetime relationship rather than a
    // non-owning cache.
    [[nodiscard]] static std::optional<CheckedValueLayouts> from_serialized_shared(
        std::shared_ptr<const CheckedTypeGraph> graph,
        std::shared_ptr<const std::vector<ValueLayout>> layouts,
        std::uint32_t max_words, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr) {
        error.clear();
        if (!graph || !layouts) {
            error = "serialized value layouts require an authenticated type graph";
            return std::nullopt;
        }
        CheckedValueLayouts owner(std::move(graph));
        const auto nodes = owner.graph_ref().nodes();
        if (layouts->size() != nodes.size()) {
            error = "serialized value layouts do not match the checked type graph";
            return std::nullopt;
        }
        const auto started = std::chrono::steady_clock::now();
        for (std::size_t id = 0; id < nodes.size(); ++id) {
            const auto& layout = (*layouts)[id];
            if (layout.words > max_words || layout.traversal_depth == 0 ||
                layout.traversal_depth == UINT32_MAX ||
                !owner.graph_ref().identity(static_cast<std::uint32_t>(id))) {
                error = "serialized value layout exceeds its checked limits";
                return std::nullopt;
            }
            if (layout.resource_kind) {
                const auto* contract = vj_compiler_host_type_node(
                    static_cast<VJCompilerHostType>(layout.resource_kind));
                if (!contract || !contract->native_resource || layout.words != 1 ||
                    layout.kind != ValueLayoutKind::Reference || !layout.contains_references) {
                    error = "serialized value layout has an invalid resource contract";
                    return std::nullopt;
                }
            }
            for (const auto offset : layout.child_offsets)
                if (offset > layout.words) {
                    error = "serialized value layout child offset is outside its storage";
                    return std::nullopt;
                }
        }
        if (trace) {
            const auto elapsed = std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started).count();
            trace(trace_context, "cpp.restore.value-layouts.validate", elapsed);
        }
        owner.layouts_owner_ = std::move(layouts);
        return owner;
    }

private:
    [[nodiscard]] static std::optional<CheckedValueLayouts> build_impl(
        CheckedValueLayouts owner, std::uint32_t max_words, std::string& error,
        std::span<const ValueResourceShape> resources,
        std::shared_ptr<ComponentCandidateMemory> memory) {
        error.clear();
        const auto nodes = owner.graph_ref().nodes();
        owner.layouts_.reserve(nodes.size());
        for (std::size_t index = 0; index < nodes.size(); ++index)
            owner.layouts_.emplace_back(memory);
        using UIntVector = std::vector<std::uint32_t, ComponentCandidateAllocator<std::uint32_t>>;
        using ByteVector = std::vector<std::uint8_t, ComponentCandidateAllocator<std::uint8_t>>;
        UIntVector resource_kinds(ComponentCandidateAllocator<std::uint32_t>{memory});
        resource_kinds.resize(nodes.size());
        for (const auto binding : resources) {
            const auto* contract = vj_compiler_host_type_node(binding.identity);
            const auto canonical = owner.graph_ref().identity(binding.shape);
            if (!contract || !contract->native_resource || !canonical ||
                nodes[binding.shape].kind != IR_TYPE_STRUCT || nodes[binding.shape].is_variant ||
                !nodes[binding.shape].nominal_arguments.empty() || nodes[binding.shape].name.empty() ||
                nodes[binding.shape].defining_module.empty() || !nodes[binding.shape].has_declaration_offset) {
                error = "component resource binding lacks a nominal resource contract";
                return std::nullopt;
            }
            auto& kind = resource_kinds[*canonical - 1];
            const auto required = static_cast<std::uint32_t>(binding.identity);
            if (kind && kind != required) {
                error = "component resource shape has conflicting required native kinds";
                return std::nullopt;
            }
            kind = required;
        }
        // Promoted semantic interfaces can retain a distinct source Type
        // pointer, so the resource admission list may not contain an anchor
        // even though the checked graph has the authenticated nominal. Recover
        // the native policy from the host contract's stable nominal name.
        for (std::size_t id = 0; id < nodes.size(); ++id) {
            const auto& node = nodes[id];
            if (node.kind != IR_TYPE_STRUCT || node.is_variant || node.name.empty()) continue;
            for (std::size_t identity = 1; identity <= std::size(vj_compiler_host_type_nodes); ++identity) {
                const auto* contract = vj_compiler_host_type_node(static_cast<VJCompilerHostType>(identity));
                if (!contract || !contract->native_resource || contract->kind != VJCompilerHostTypeKind::Nominal ||
                    !contract->owner_module || !contract->nominal_name || node.name != contract->nominal_name)
                    continue;
                const std::string_view owner_module{contract->owner_module};
                std::string owner_path{owner_module};
                std::replace(owner_path.begin(), owner_path.end(), '.', '/');
                owner_path.insert(owner_path.begin(), '/');
                owner_path += ".vj";
                const bool owner_matches = node.defining_module == owner_module ||
                    (node.defining_module.size() >= owner_path.size() &&
                     node.defining_module.compare(node.defining_module.size() - owner_path.size(),
                         owner_path.size(), owner_path) == 0);
                if (!owner_matches) continue;
                auto& kind = resource_kinds[*owner.graph_ref().identity(id) - 1];
                if (kind && kind != identity) { error = "component resource shape has conflicting required native kinds"; return std::nullopt; }
                kind = static_cast<std::uint32_t>(identity);
            }
        }
        // Equivalent graph nodes share canonical policy. Similar independent
        // nominal records retain their own data representation.
        for (std::size_t id = 0; id < nodes.size(); ++id)
            owner.layouts_[id].resource_kind = resource_kinds[*owner.graph_ref().identity(id) - 1];
        ByteVector state(nodes.size(), 0, ComponentCandidateAllocator<std::uint8_t>{memory});
        // References break size recursion; signature/element edges still remain
        // in the graph and receive their own layouts in the outer traversal.
        const auto inline_children = [](const CheckedTypeNode& node) {
            return node.kind == IR_TYPE_STRUCT || node.kind == IR_TYPE_UNION ||
                node.kind == IR_TYPE_NULLABLE;
        };
        struct Pending { std::uint32_t id; std::size_t next; };
        using WorkVector = std::vector<Pending, ComponentCandidateAllocator<Pending>>;
        WorkVector pending(ComponentCandidateAllocator<Pending>{memory});
        for (std::size_t root = 0; root < nodes.size(); ++root) {
            if (state[root] == 2) continue;
            pending.push_back({static_cast<std::uint32_t>(root), 0});
            state[root] = 1;
            while (!pending.empty()) {
                auto& visit = pending.back();
                const auto& node = nodes[visit.id];
                if (!owner.layouts_[visit.id].resource_kind &&
                    inline_children(node) && visit.next < node.children.size()) {
                    const auto child = node.children[visit.next++];
                    if (state[child] == 1) {
                        error = "checked value layout has an infinite by-value cycle";
                        return std::nullopt;
                    }
                    if (state[child] == 0) {
                        state[child] = 1;
                        pending.push_back({child, 0});
                    }
                    continue;
                }
                auto& layout = owner.layouts_[visit.id];
                if (layout.resource_kind) {
                    layout.kind = ValueLayoutKind::Reference;
                    layout.words = 1;
                    layout.contains_references = true;
                } else switch (node.kind) {
                    case IR_TYPE_VOID:
                        break;
                    case IR_TYPE_NULL:
                    case IR_TYPE_I1: case IR_TYPE_I8: case IR_TYPE_I16:
                    case IR_TYPE_I32: case IR_TYPE_I64:
                    case IR_TYPE_F32: case IR_TYPE_F64:
                        layout.words = 1;
                        break;
                    case IR_TYPE_STRING: case IR_TYPE_BYTES: case IR_TYPE_ARRAY: case IR_TYPE_ANY:
                    case IR_TYPE_DYNAMIC_OBJECT:
                    case IR_TYPE_FUNCTION: case IR_TYPE_TASK:
                        layout.kind = ValueLayoutKind::Reference;
                        layout.words = 1;
                        layout.contains_references = true;
                        break;
                    case IR_TYPE_PTR:
                        if (!checked_type_node_is_interface_nominal(node)) {
                            error = "checked value layout lacks a representation contract for type kind " +
                                std::to_string(node.kind);
                            return std::nullopt;
                        }
                        layout.kind = ValueLayoutKind::Reference;
                        layout.words = 1;
                        layout.contains_references = true;
                        break;
                    case IR_TYPE_STRUCT: case IR_TYPE_UNION: case IR_TYPE_NULLABLE: {
                        const bool variant = node.kind != IR_TYPE_STRUCT || node.is_variant;
                        layout.kind = variant ? ValueLayoutKind::Variant : ValueLayoutKind::Record;
                        std::uint64_t words = variant ? 1 : 0;
                        for (const auto child : node.children) {
                            const auto& child_layout = owner.layouts_[child];
                            if (child_layout.traversal_depth == UINT32_MAX) {
                                error = "checked value layout traversal depth overflows";
                                return std::nullopt;
                            }
                            layout.traversal_depth = std::max(layout.traversal_depth,
                                child_layout.traversal_depth + 1);
                            layout.child_offsets.push_back(variant ? 1 : static_cast<std::uint32_t>(words));
                            layout.contains_references |= child_layout.contains_references;
                            words = variant ? std::max(words, std::uint64_t{1} + child_layout.words)
                                            : words + child_layout.words;
                            if (words > max_words) {
                                error = "checked value layout exceeds component limit";
                                return std::nullopt;
                            }
                        }
                        layout.words = static_cast<std::uint32_t>(words);
                        break;
                    }
                    // Untagged source pointers do not prove whether their
                    // payload is a GC reference, foreign resource or capability.
                    default:
                        error = "checked value layout lacks a representation contract for type kind " +
                            std::to_string(node.kind);
                        return std::nullopt;
                }
                if (layout.words > max_words) {
                    error = "checked value layout exceeds component limit";
                    return std::nullopt;
                }
                state[visit.id] = 2;
                pending.pop_back();
            }
        }
        return owner;
    }

public:
    [[nodiscard]] static std::optional<CheckedValueLayouts> build(
        CheckedTypeGraph graph, std::uint32_t max_words, std::string& error,
        std::span<const ValueResourceShape> resources = {},
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        auto owner = CheckedValueLayouts(std::move(graph), memory);
        return build_impl(std::move(owner), max_words, error, resources, std::move(memory));
    }

    [[nodiscard]] static std::optional<CheckedValueLayouts> build_shared(
        std::shared_ptr<const CheckedTypeGraph> graph, std::uint32_t max_words,
        std::string& error, std::span<const ValueResourceShape> resources = {},
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        if (!graph) { error = "shared checked value layouts require a graph owner"; return std::nullopt; }
        auto owner = CheckedValueLayouts(std::move(graph), memory);
        return build_impl(std::move(owner), max_words, error, resources, std::move(memory));
    }

    [[nodiscard]] const CheckedTypeGraph& graph() const noexcept { return graph_ref(); }
    [[nodiscard]] std::span<const ValueLayout> layouts() const noexcept { return layouts_ref(); }
    [[nodiscard]] const std::shared_ptr<ComponentCandidateMemory>& candidate_memory() const noexcept {
        return candidate_memory_;
    }

    // Existing transfer admission publishes canonical one-based type words.
    // Zero denotes an unused state hole, not a default scalar type. Preserve
    // its slot index but allocate no components and prohibit publication.
    [[nodiscard]] std::optional<ValueFrameLayout> frame_from_type_words(
        std::span<const std::uint32_t> words, std::uint32_t max_words,
        std::string& error, std::shared_ptr<ComponentCandidateMemory> memory = {}) const {
        error.clear();
        ValueFrameLayout result;
        result.values = decltype(result.values){ComponentCandidateAllocator<ValueRange>{std::move(memory)}};
        result.values.reserve(words.size());
        for (const auto word : words) {
            if (!word) { result.values.push_back({UINT32_MAX, result.words}); continue; }
            const auto identity = graph_ref().identity(word - 1);
            if (!identity || *identity != word) {
                error = "frame type word lacks canonical checked identity";
                return std::nullopt;
            }
            const auto count = layouts_ref()[word - 1].words;
            if (count > max_words || result.words > max_words - count) {
                error = "frame component storage exceeds limit";
                return std::nullopt;
            }
            result.values.push_back({word - 1, result.words});
            result.words += count;
        }
        return result;
    }

    [[nodiscard]] std::optional<ValueFrameLayout> frame(
        std::span<const std::uint32_t> shapes, std::uint32_t max_words,
        std::string& error, std::shared_ptr<ComponentCandidateMemory> memory = {}) const {
        error.clear();
        ValueFrameLayout result;
        result.values = decltype(result.values){ComponentCandidateAllocator<ValueRange>{std::move(memory)}};
        result.values.reserve(shapes.size());
        for (const auto shape : shapes) {
            if (shape >= layouts_ref().size()) {
                error = "frame shape is outside its retained layout owner";
                return std::nullopt;
            }
            const auto words = layouts_ref()[shape].words;
            if (words > max_words || result.words > max_words - words) {
                error = "frame component storage exceeds limit";
                return std::nullopt;
            }
            result.values.push_back({shape, result.words});
            result.words += words;
        }
        return result;
    }

private:
    explicit CheckedValueLayouts(CheckedTypeGraph graph,
        std::shared_ptr<ComponentCandidateMemory> memory = {})
        : candidate_memory_(std::move(memory)), graph_storage_(std::move(graph)),
          layouts_(ComponentCandidateAllocator<ValueLayout>{candidate_memory_}) {}
    explicit CheckedValueLayouts(std::shared_ptr<const CheckedTypeGraph> graph,
        std::shared_ptr<ComponentCandidateMemory> memory = {})
        : candidate_memory_(std::move(memory)), graph_owner_(std::move(graph)),
          layouts_(ComponentCandidateAllocator<ValueLayout>{candidate_memory_}) {}
    [[nodiscard]] const CheckedTypeGraph& graph_ref() const noexcept {
        return graph_owner_ ? *graph_owner_ : *graph_storage_;
    }
    [[nodiscard]] std::span<const ValueLayout> layouts_ref() const noexcept {
        return layouts_owner_ ? std::span<const ValueLayout>(*layouts_owner_) :
            std::span<const ValueLayout>(layouts_);
    }
    std::shared_ptr<ComponentCandidateMemory> candidate_memory_;
    std::shared_ptr<const CheckedTypeGraph> graph_owner_;
    std::optional<CheckedTypeGraph> graph_storage_;
    std::vector<ValueLayout, ComponentCandidateAllocator<ValueLayout>> layouts_;
    std::shared_ptr<const std::vector<ValueLayout>> layouts_owner_;
};

} // namespace vj::engine::cpp
