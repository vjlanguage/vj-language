#ifndef VJ_CHECKED_HOST_NOMINAL_SHAPES_HPP
#define VJ_CHECKED_HOST_NOMINAL_SHAPES_HPP

#include "vj/checked_host_signature_admission.hpp"
#include <algorithm>
#include <string_view>

namespace vj::engine::cpp {

// Compiler-owned host field schemas. Shape checks cannot authenticate a nominal
// declaration or artifact producer; the source/producer boundary owns that proof.
// Require an admitted graph. Recursive fields compare nominal anchors directly,
// so recursive JSON does not cause recursive schema expansion.
template<class NominalMap>
[[nodiscard]] inline bool validate_host_nominal_shapes(const CheckedTypeGraph& graph,
    const NominalMap& anchors, std::string& error) {
    error.clear();
    using T = VJCompilerHostType;
    struct Field { std::string_view name; T type; bool array = false; bool nullable = false; };
    const auto nodes = graph.nodes();
    const auto matches = [&](std::uint32_t child, const Field& field) {
        if (field.array) {
            if (nodes[child].kind != IR_TYPE_ARRAY || nodes[child].array_fixed_length) return false;
            child = nodes[child].children[0];
        }
        if (field.nullable) {
            if (nodes[child].kind != IR_TYPE_NULLABLE || nodes[child].children.size() != 1) return false;
            child = nodes[child].children[0];
        }
        return checked_graph_matches_host_type(graph, child, field.type, anchors);
    };
    const auto record = [&](const CheckedTypeNode& node, std::initializer_list<Field> fields) {
        if (node.is_variant || node.children.size() != fields.size() ||
            node.field_names.size() != fields.size()) return false;
        for (const auto& field : fields) {
            const auto found = std::find(node.field_names.begin(), node.field_names.end(), field.name);
            if (found == node.field_names.end()) return false;
            const auto position = static_cast<std::size_t>(found - node.field_names.begin());
            if (!matches(node.children[position], field)) return false;
        }
        return true;
    };
    const auto enumeration = [&](const CheckedTypeNode& node, bool json) {
        const std::initializer_list<std::string_view> names = json
            ? std::initializer_list<std::string_view>{"Null", "Bool", "Integer", "Float", "String", "Array", "Object"}
            : std::initializer_list<std::string_view>{"Null", "Bool", "Integer", "Float", "String"};
        if (!node.is_variant || node.children.size() != names.size() ||
            node.field_names.size() != names.size() || node.variant_tags.size() != names.size()) return false;
        for (const auto name : names) {
            const auto found = std::find(node.field_names.begin(), node.field_names.end(), name);
            if (found == node.field_names.end()) return false;
            const auto child = node.children[static_cast<std::size_t>(found - node.field_names.begin())];
            if (name == "Null") { if (nodes[child].kind != IR_TYPE_VOID) return false; }
            else if (name == "Float") { if (nodes[child].kind != IR_TYPE_F64) return false; }
            else {
                const Field field{name, name == "Bool" ? T::Bool : name == "Integer" ? T::Int :
                    name == "String" ? T::String : name == "Array" ? T::JsonValue : T::JsonField,
                    name == "Array" || name == "Object"};
                if (!matches(child, field)) return false;
            }
        }
        return true;
    };
    for (const auto& [identity, index] : anchors) {
        const auto* expected = vj_compiler_host_type_node(static_cast<T>(identity));
        if (!expected || index >= nodes.size() || nodes[index].kind != IR_TYPE_STRUCT ||
            !nodes[index].nominal_arguments.empty()) {
            error = "host nominal schema has an invalid anchor"; return false;
        }
        const auto& node = nodes[index];
        bool valid = false;
        switch (static_cast<T>(identity)) {
        case T::HttpServerConfig: valid = record(node, {{"host", T::String}, {"port", T::Int},
            {"maxRequestBodyBytes", T::Int}, {"keepAliveTimeout", T::Int},
            {"keepAliveTimeoutBuffer", T::Int}}); break;
        case T::HttpServerAddress: valid = record(node, {{"address", T::String}, {"family", T::String}, {"port", T::Int}}); break;
        case T::HttpShutdownResult: {
            valid = node.is_variant && node.children.size() == 2 &&
                node.field_names.size() == 2 && node.variant_tags.size() == 2 &&
                node.field_names[0] == "Drained" && node.variant_tags[0] == 0 &&
                node.field_names[1] == "DeadlineExceeded" && node.variant_tags[1] == 1 &&
                nodes[node.children[0]].kind == IR_TYPE_VOID &&
                nodes[node.children[1]].kind == IR_TYPE_VOID;
            break;
        }
        case T::HttpRateLimitDecision: valid = record(node, {{"allowed", T::Bool}, {"remaining", T::Int}, {"retryAfterMilliseconds", T::Int}}); break;
        case T::HttpHeader: valid = record(node, {{"name", T::String}, {"value", T::String}}); break;
        case T::HttpRequest: valid = record(node, {{"method", T::String}, {"path", T::String}, {"query", T::String},
            {"headers", T::HttpHeader, true}, {"body", T::String}, {"bodyBytes", T::Bytes},
            {"multipartParts", T::HttpMultipartPart, true}, {"multipartError", T::NullableString},
            {"remoteAddress", T::String}, {"isSecure", T::Bool}, {"url", T::String},
            {"rawHeaders", T::String, true}, {"rawTrailers", T::String, true},
            {"httpVersion", T::String}, {"httpVersionMajor", T::Int}, {"httpVersionMinor", T::Int},
            {"bodyStreamToken", T::Int}, {"nodeRequest", T::NodeValue, false, true}}); break;
        case T::HttpMultipartPart: valid = record(node, {{"fieldName", T::String}, {"fileName", T::NullableString},
            {"contentType", T::NullableString}, {"text", T::NullableString}, {"bytes", T::Bytes}}); break;
        case T::HttpResponse: valid = record(node, {{"status", T::Int}, {"headers", T::HttpHeader, true}, {"body", T::String}, {"filePath", T::String}, {"removeFileAfterOpen", T::Bool}, {"bodyBytes", T::Bytes, false, true}}); break;
        case T::FsMetadata: valid = record(node, {{"isFile", T::Bool}, {"isDirectory", T::Bool}, {"length", T::Int}, {"modifiedUnixSeconds", T::NullableInt}, {"modifiedUnixMilliseconds", T::NullableInt}}); break;
        case T::HttpTransferResult: valid = record(node, {{"status", T::Int}, {"httpStatus", T::Int}, {"error", T::String}, {"headersSent", T::Bool}}); break;
        case T::HttpResponseHandle: case T::HttpRequestBodyStream: case T::HttpServerHandle: case T::DbDatabase: case T::DbTransaction: case T::CryptoSigningKey: case T::CryptoVerificationKey: case T::JsonObject:
            valid = record(node, {{"token", T::Int}}); break;
        case T::NodeValue: case T::ProcessChild:
            valid = record(node, {{"token", T::Int}}); break;
        case T::ProcessReadResult:
            valid = node.is_variant && node.children.size() == 2 &&
                node.field_names.size() == 2 && node.variant_tags.size() == 2 &&
                node.field_names[0] == "Data" && node.field_names[1] == "End" &&
                matches(node.children[0], {"Data", T::Bytes}) &&
                nodes[node.children[1]].kind == IR_TYPE_VOID;
            break;
        case T::HttpRouteIndex: valid = record(node, {{"routeCount", T::Int}}); break;
        case T::RegExp: valid = record(node, {{"token", T::Int}}); break;
        case T::RegExpMatch: valid = record(node, {{"text", T::String}, {"start", T::Int},
            {"end", T::Int}, {"captures", T::RegExpCaptureArray}, {"codeUnits", T::NullableIntArray}}); break;
        case T::RegExpCapture: valid = record(node, {{"name", T::String}, {"value", T::NullableString},
            {"start", T::NullableInt}, {"end", T::NullableInt}, {"codeUnits", T::NullableIntArray}}); break;
        case T::RegExpCompilation:
            valid = node.is_variant && node.children.size() == 2 &&
                node.field_names.size() == 2 && node.variant_tags.size() == 2 &&
                node.field_names[0] == "Compiled" && node.field_names[1] == "Invalid" &&
                matches(node.children[0], {"Compiled", T::RegExp}) &&
                matches(node.children[1], {"Invalid", T::String});
            break;
        case T::Inflation: valid = record(node, {{"status", T::Int}, {"bytes", T::Bytes}}); break;
        case T::JsonField: valid = record(node, {{"key", T::String}, {"value", T::JsonValue}}); break;
        case T::DbSqlValue: valid = enumeration(node, false); break;
        case T::JsonValue: valid = enumeration(node, true); break;
        default: break;
        }
        if (!valid) {
            error = "host nominal fields differ from compiler schema: identity=" + std::to_string(identity);
            return false;
        }
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
