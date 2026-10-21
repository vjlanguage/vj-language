#ifndef VJ_CPP_JSON_VALUE_HOST_HPP
#define VJ_CPP_JSON_VALUE_HOST_HPP

#include "vj/checked_host_record.hpp"
#include "vj/compiler_host_contract.hpp"
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdio>

struct yyjson_val;

namespace vj::engine::cpp {

// Checked, schema-bound codec for std.jsonValue.JsonValue. The binding owns
// only graph indices and layouts; it retains no frontend pointers.
class JsonValueHost final {
public:
    static std::optional<JsonValueHost> bind(const IRModule& module,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        ValueStore& values, std::string& error) {
        error.clear();
        std::string binding_error;
        const auto* value_anchor = checked_host_nominal_anchor(module,
            VJCompilerHostType::JsonValue, binding_error);
        if (!value_anchor) { error = "JsonValue anchor: " + binding_error; return std::nullopt; }
        const auto nodes = graph.nodes();
        std::optional<std::uint32_t> variant_node, field_node;
        for (std::uint32_t i = 0; i < nodes.size(); ++i) {
            const auto& n = nodes[i];
            if (n.kind == IR_TYPE_STRUCT && n.is_variant && n.name ==
                std::string_view(value_anchor->name, value_anchor->name_length) &&
                n.defining_module == value_anchor->defining_module_path &&
                n.has_declaration_offset && n.declaration_offset == value_anchor->declaration_offset) {
                if (variant_node) { error = "JsonValue checked enum is ambiguous"; return std::nullopt; }
                variant_node = i;
            }
            if (n.kind == IR_TYPE_STRUCT && !n.is_variant && n.name == "JsonField" &&
                n.defining_module == value_anchor->defining_module_path && n.has_declaration_offset) {
                if (field_node) { error = "JsonField checked record is ambiguous"; return std::nullopt; }
                field_node = i;
            }
        }
        if (!variant_node || !field_node) {
            error = "checked JsonValue or JsonField shape is absent"; return std::nullopt;
        }
        return bind_checked(*variant_node, *field_node, graph, layouts, values, error);
    }

    // The compiler authenticates nominal nodes before calling this schema binder.
    static std::optional<JsonValueHost> bind_checked(std::uint32_t variant_node,
        std::uint32_t field_node, const CheckedTypeGraph& graph,
        const CheckedAggregateLayouts& layouts, ValueStore& values, std::string& error) {
        return bind_layouts(variant_node, field_node, graph, values,
            [&](std::uint32_t node) { return layouts.layout(node, values); }, error);
    }
    // Compiler-authenticated nominal nodes; candidate metadata stays private
    // until the enclosing source transaction commits its exact layout lease.
    static std::optional<JsonValueHost> bind_prepared(std::uint32_t variant_node,
        std::uint32_t field_node, const CheckedTypeGraph& graph,
        const SessionAggregateLayouts& owner, const SessionAggregateLayouts::Prepared& layouts,
        std::string& error) {
        error.clear();
        if (!layouts.belongs_to(graph, owner)) {
            error = "JsonValue binding requires its exact prepared graph and layout owner"; return std::nullopt;
        }
        return bind_layouts(variant_node, field_node, graph, owner.values(),
            [&](std::uint32_t node) { return layouts.layout(node); }, error);
    }
private:
    template<class Layout>
    static std::optional<JsonValueHost> bind_layouts(std::uint32_t variant_node,
        std::uint32_t field_node, const CheckedTypeGraph& graph, ValueStore& values,
        Layout&& layout, std::string& error) {
        error.clear();
        JsonValueHost result;
        result.owner_ = values.arena_id();
        if (!result.owner_) { error = "JsonValue binding requires a live value owner"; return std::nullopt; }
        const auto nodes = graph.nodes();
        if (variant_node >= nodes.size() || field_node >= nodes.size()) {
            error = "checked JsonValue node is out of range"; return std::nullopt;
        }
        const auto& variant = nodes[variant_node];
        const auto& field = nodes[field_node];
        if (variant.kind != IR_TYPE_STRUCT || !variant.is_variant || variant.name != "JsonValue" ||
            field.kind != IR_TYPE_STRUCT || field.is_variant || field.name != "JsonField" ||
            variant.defining_module.empty() || variant.defining_module != field.defining_module ||
            !variant.has_declaration_offset || !field.has_declaration_offset) {
            error = "checked JsonValue nominal schema is invalid"; return std::nullopt;
        }
        result.variant_node_ = variant_node;
        result.field_node_ = field_node;
        const auto& variants = nodes[result.variant_node_];
        constexpr std::array<std::string_view, 7> names{"Null", "Bool", "Integer", "Float", "String", "Array", "Object"};
        if (variants.field_names.size() != names.size() || variants.children.size() != names.size() ||
            variants.variant_tags.size() != names.size()) { error = "checked JsonValue enum has unexpected alternatives"; return std::nullopt; }
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto found = std::find(variants.field_names.begin(), variants.field_names.end(), names[i]);
            if (found == variants.field_names.end() || std::count(variants.field_names.begin(), variants.field_names.end(), names[i]) != 1) {
                error = "checked JsonValue enum alternative is missing or duplicated"; return std::nullopt;
            }
            const auto at = static_cast<std::size_t>(found - variants.field_names.begin());
            result.tags_[i] = variants.variant_tags[at];
            result.payload_nodes_[i] = variants.children[at];
        }
        for (const auto payload : result.payload_nodes_) {
            if (payload >= nodes.size()) {
                error = "checked JsonValue payload node is out of range"; return std::nullopt;
            }
        }
        for (const auto child : nodes[result.field_node_].children) {
            if (child >= nodes.size()) {
                error = "checked JsonField child node is out of range"; return std::nullopt;
            }
        }
        const auto kind = [&](std::size_t variant) { return nodes[result.payload_nodes_[variant]].kind; };
        if (kind(0) != IR_TYPE_VOID || kind(1) != IR_TYPE_I1 || kind(2) != IR_TYPE_I64 ||
            kind(3) != IR_TYPE_F64 || kind(4) != IR_TYPE_STRING || kind(5) != IR_TYPE_ARRAY ||
            kind(6) != IR_TYPE_ARRAY || nodes[result.payload_nodes_[5]].array_fixed_length ||
            nodes[result.payload_nodes_[6]].array_fixed_length || nodes[result.payload_nodes_[5]].children.size() != 1 ||
            nodes[result.payload_nodes_[6]].children.size() != 1 ||
            !graph.equivalent(nodes[result.payload_nodes_[5]].children[0], result.variant_node_) ||
            !checked_host_record_fields(nodes[result.field_node_], std::array<std::string_view,2>{"key","value"}, result.field_indices_) ||
            nodes[result.field_node_].children.size() != 2 || nodes[nodes[result.field_node_].children[result.field_indices_[0]]].kind != IR_TYPE_STRING ||
            !graph.equivalent(nodes[result.field_node_].children[result.field_indices_[1]], result.variant_node_) ||
            !graph.equivalent(nodes[result.payload_nodes_[6]].children[0], result.field_node_)) {
            error = "checked JsonValue recursive payload schema is invalid"; return std::nullopt;
        }
        const auto vl = layout(result.variant_node_);
        const auto fl = layout(result.field_node_);
        const auto al = layout(result.payload_nodes_[5]);
        const auto ol = layout(result.payload_nodes_[6]);
        if (!vl || !fl || !al || !ol) { error = "checked JsonValue runtime layout is absent"; return std::nullopt; }
        result.variant_layout_ = *vl; result.field_layout_ = *fl;
        result.array_layout_ = *al; result.object_layout_ = *ol;
        return result;
    }

public:

    static VjStatus is_valid(ValueStore& values, VjValue input,
        VjValue& output, std::string& error);
    VjStatus parse(ValueStore& values, VjValue input,
        VjValue& output, std::string& error) const;
    std::uint32_t result_layout() const noexcept { return variant_layout_; }

    VjStatus stringify(ValueStore& values, VjValue input, VjValue& output, std::string& error) const {
        error.clear();
        if (!variant_layout_ || values.arena_id() != owner_ || input.tag != VJ_VALUE_HEAP_HANDLE || input.auxiliary != owner_) {
            error = "JsonStringifyValue received a foreign or invalid JsonValue"; return VJ_STATUS_FAILED;
        }
        std::string text;
        if (!encode(values, input, text, error, 0)) return VJ_STATUS_FAILED;
        const auto owned = values.make_string(text, error);
        if (!owned) return VJ_STATUS_FAILED;
        output = *owned; return VJ_STATUS_OK;
    }

private:
    std::optional<VjValue> decode(ValueStore& values, yyjson_val* input,
        unsigned depth, std::string& error) const;
    static constexpr std::uint32_t absent = UINT32_MAX;
    std::uint32_t owner_ = 0, variant_node_ = absent, field_node_ = absent;
    std::array<std::size_t,2> field_indices_{};
    std::array<std::uint32_t,7> payload_nodes_{};
    std::array<std::int64_t,7> tags_{};
    std::uint32_t variant_layout_ = 0, field_layout_ = 0, array_layout_ = 0, object_layout_ = 0;

    static bool valid_utf8(std::string_view s) noexcept {
        const auto* bytes = reinterpret_cast<const unsigned char*>(s.data());
        std::size_t i = 0;
        while (i < s.size()) {
            const unsigned char lead = bytes[i++];
            if (lead <= 0x7f) continue;
            unsigned count = 0;
            std::uint32_t code = 0;
            if (lead >= 0xc2 && lead <= 0xdf) { count = 1; code = lead & 0x1f; }
            else if (lead >= 0xe0 && lead <= 0xef) { count = 2; code = lead & 0x0f; }
            else if (lead >= 0xf0 && lead <= 0xf4) { count = 3; code = lead & 0x07; }
            else return false;
            if (count > s.size() - i) return false;
            for (unsigned j = 0; j < count; ++j) {
                const unsigned char next = bytes[i++];
                if ((next & 0xc0) != 0x80) return false;
                code = (code << 6) | (next & 0x3f);
            }
            if ((count == 2 && code < 0x800) || (count == 3 && code < 0x10000) ||
                (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff) return false;
        }
        return true;
    }
    static bool quote(std::string_view s, std::string& out) {
        if (!valid_utf8(s)) return false;
        constexpr char hex[] = "0123456789abcdef";
        out.push_back('"');
        for (unsigned char c : s) {
            switch (c) {
            case '"': out += "\\\""; break; case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break; case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break; case '\r': out += "\\r"; break; case '\t': out += "\\t"; break;
            default: if (c < 0x20) { out += "\\u00"; out.push_back(hex[c >> 4]); out.push_back(hex[c & 15]); } else out.push_back(static_cast<char>(c));
            }
        }
        out.push_back('"');
        return true;
    }

    bool encode(ValueStore& values, VjValue value, std::string& out, std::string& error, unsigned depth) const {
        if (depth > 512) { error = "JsonValue nesting exceeds the serialization depth limit"; return false; }
        const auto tag = values.variant_tag(value, variant_layout_, error); if (!tag) return false;
        const auto it = std::find(tags_.begin(), tags_.end(), *tag);
        if (it == tags_.end()) { error = "JsonValue has an unknown checked variant tag"; return false; }
        const auto kind = static_cast<std::size_t>(it - tags_.begin());
        if (kind == 0) { out += "null"; return true; }
        auto payload = values.variant_payload(value, variant_layout_, *tag, error); if (!payload) return false;
        if (kind == 1) { if (payload->tag != VJ_VALUE_BOOL || payload->auxiliary || payload->payload > 1) { error="JsonValue Bool payload is invalid"; return false; } out += payload->payload ? "true" : "false"; return true; }
        if (kind == 2) { if (payload->tag != VJ_VALUE_INT || payload->auxiliary) { error="JsonValue Integer payload is invalid"; return false; } char buffer[32]; auto r=std::to_chars(buffer,buffer+sizeof(buffer),std::bit_cast<std::int64_t>(payload->payload)); if(r.ec!=std::errc{}) { error="JsonValue Integer formatting failed"; return false; } out.append(buffer,r.ptr); return true; }
        if (kind == 3) { if (payload->tag != VJ_VALUE_FLOAT64 || payload->auxiliary) { error="JsonValue Float payload is invalid"; return false; } const double d=std::bit_cast<double>(payload->payload); if (!std::isfinite(d)) { error="JSON cannot encode a non-finite number"; return false; } char buffer[64]; const int length=std::snprintf(buffer,sizeof(buffer),"%.17g",d); if(length < 0 || static_cast<std::size_t>(length) >= sizeof(buffer)) { error="JsonValue Float formatting failed"; return false; } out.append(buffer,static_cast<std::size_t>(length)); return true; }
        if (kind == 4) { auto s=values.string_view(*payload,error); if(!s) return false; if(!quote(*s,out)) { error="JSON string contains invalid UTF-8"; return false; } return true; }
        const std::uint32_t expected = kind == 5 ? array_layout_ : object_layout_;
        auto actual=values.array_layout(*payload,error); if(!actual || *actual != expected) { if(error.empty()) error="JsonValue array layout mismatch"; return false; }
        auto length=values.array_length(*payload,error); if(!length) return false;
        out.push_back(kind == 5 ? '[' : '{');
        for(std::size_t i=0;i<*length;++i) {
            if(i) out.push_back(',');
            auto item=values.inspect_array_element(*payload,i,error); if(!item) return false;
            if(kind==5) { if(!encode(values,*item,out,error,depth+1)) return false; }
            else { auto key=values.inspect_record_field(*item,field_layout_,field_indices_[0],error); if(!key) return false; auto s=values.string_view(*key,error); if(!s) return false; if(!quote(*s,out)) { error="JSON object key contains invalid UTF-8"; return false; } out.push_back(':'); auto child=values.inspect_record_field(*item,field_layout_,field_indices_[1],error); if(!child || !encode(values,*child,out,error,depth+1)) return false; }
        }
        out.push_back(kind == 5 ? ']' : '}'); return true;
    }
};
}
#endif
