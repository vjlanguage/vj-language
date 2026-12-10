#pragma once

#include "vj/checked_value_layout.hpp"
#include <bit>

namespace vj::engine::cpp {

// UINT32_MAX denotes an optional's absent alternative, not an error.
inline std::optional<std::uint32_t> component_alternative(const CheckedTypeNode& node,
    std::uint64_t tag, std::string& error) {
    if (node.kind == IR_TYPE_NULLABLE) {
        if (tag <= 1) return tag ? 0 : UINT32_MAX;
        error = "component optional discriminator is invalid";
    } else if (node.is_variant) {
        const auto found = std::find(node.variant_tags.begin(), node.variant_tags.end(),
            std::bit_cast<std::int64_t>(tag));
        if (found != node.variant_tags.end())
            return static_cast<std::uint32_t>(found - node.variant_tags.begin());
        error = "component enum discriminator is invalid";
    } else {
        if (tag < node.children.size()) return static_cast<std::uint32_t>(tag);
        error = "component union discriminator is invalid";
    }
    return std::nullopt;
}

// The discriminator follows the admitted declaration order for unions.
struct ComponentOptionalLayout {
    std::uint32_t absent = 0, present = 1, child = 0, payload_offset = 0;
};
inline std::optional<ComponentOptionalLayout> component_optional_layout(
    const CheckedValueLayouts& shapes, std::uint32_t shape, std::string& error) {
    if (shape >= shapes.layouts().size()) {
        error = "component optional shape is outside the admitted graph"; return {};
    }
    const auto& type = shapes.graph().nodes()[shape];
    ComponentOptionalLayout result;
    if (type.kind == IR_TYPE_NULLABLE && type.children.size() == 1) {
        result.child = 0;
    } else if (type.kind == IR_TYPE_UNION && type.children.size() == 2 &&
        ((shapes.graph().nodes()[type.children[0]].kind == IR_TYPE_NULL) !=
         (shapes.graph().nodes()[type.children[1]].kind == IR_TYPE_NULL))) {
        result.absent = shapes.graph().nodes()[type.children[0]].kind == IR_TYPE_NULL ? 0 : 1;
        result.present = 1 - result.absent;
        result.child = result.present;
    } else {
        error = "component optional requires its checked nullable shape"; return {};
    }
    result.payload_offset = shapes.layouts()[shape].child_offsets[result.child];
    return result;
}

// Scratch and input are separate retained ranges. A nonempty bitmap marks
// individual initialized words. Inactive padding is never inspected. Complete
// traversal requires each active scalar/reference/discriminator, not padding.
template <typename Reference>
bool walk_component_value(const CheckedValueLayouts& owner, std::uint32_t shape,
    std::span<const std::uint64_t> words, std::span<const std::uint8_t> initialized,
    bool require_complete, std::span<std::uint64_t> scratch,
    Reference&& visit_reference, std::string& error) {
    if (shape >= owner.layouts().size() || words.size() != owner.layouts()[shape].words ||
        (!initialized.empty() && initialized.size() != words.size()) ||
        scratch.size() < 2 * std::size_t(owner.layouts()[shape].traversal_depth)) {
        error = "component traversal ranges do not match the admitted shape"; return false;
    }
    const auto written = [&](std::uint32_t at) { return initialized.empty() || initialized[at] != 0; };
    const auto missing = [&] { error = "component construction has an unwritten active word"; return false; };
    const auto push = [&](std::size_t at, std::uint32_t child, std::uint32_t offset) {
        scratch[2 * at] = std::uint64_t(child) | (std::uint64_t(offset) << 32);
        scratch[2 * at + 1] = 0;
    };
    std::size_t depth = 1;
    push(0, shape, 0);
    while (depth) {
        const auto visit = scratch.subspan(2 * (depth - 1), 2);
        const auto id = static_cast<std::uint32_t>(visit[0]);
        const auto base = static_cast<std::uint32_t>(visit[0] >> 32);
        const auto& layout = owner.layouts()[id];
        const auto& node = owner.graph().nodes()[id];
        if (layout.kind == ValueLayoutKind::Scalar || layout.kind == ValueLayoutKind::Reference) {
            if (layout.words && !written(base)) {
                if (require_complete) return missing();
                --depth; continue;
            }
            if (layout.kind == ValueLayoutKind::Reference) {
                if (!visit_reference(id, node.kind, words[base])) return false;
            } else if (node.kind == IR_TYPE_I1 && words[base] > 1) {
                error = "component Bool payload is invalid"; return false;
            } else if (node.kind == IR_TYPE_NULL && words[base] > component_undefined_words[0]) {
                error = "component nullish payload is invalid"; return false;
            }
            --depth;
        } else if (layout.kind == ValueLayoutKind::Record) {
            if (visit[1] == node.children.size()) { --depth; continue; }
            const auto field = visit[1]++;
            push(depth++, node.children[field], base + layout.child_offsets[field]);
        } else {
            if (visit[1]) { --depth; continue; }
            visit[1] = 1;
            if (!written(base)) {
                if (require_complete) return missing();
                --depth; continue;
            }
            const auto alternative = component_alternative(node, words[base], error);
            if (!alternative) return false;
            if (*alternative == UINT32_MAX) { --depth; continue; }
            push(depth++, node.children[*alternative], base + layout.child_offsets[*alternative]);
        }
    }
    return true;
}

} // namespace vj::engine::cpp
