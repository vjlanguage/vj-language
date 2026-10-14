#ifndef VJ_EXPRESS_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_EXPRESS_FUNCTION_EFFECT_CONTRACTS_H

#include "builtin_contract_types.hpp"

#include <string_view>

// Public Express calls remain ordinary VJ functions. Their effect is a
// standard-library capability, not a property of a function's printable name.
// The resolver supplies the configured standard-library root and the loaded
// module's resolved path, so a project-local `sendText` cannot acquire this
// capability by choosing a matching path or link-name suffix.
inline constexpr VJBuiltinContractEffect vj_express_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view request_suffix = "/express/request.vj";
    constexpr std::string_view response_suffix = "/express/response.vj";
    while (!stdlib_root.empty() && stdlib_root.back() == '/') {
        stdlib_root.remove_suffix(1);
    }
    // `std_lib_path` owns the `std/` package directory; Express is its sibling
    // in the same installed standard-library root.
    constexpr std::string_view std_directory_suffix = "/std";
    if (stdlib_root.ends_with(std_directory_suffix)) {
        stdlib_root.remove_suffix(std_directory_suffix.size());
    }
    std::size_t const separator = exported_name.rfind("::");
    if (separator != std::string_view::npos) {
        exported_name.remove_prefix(separator + 2);
    }
    bool const response_module =
        resolved_module_path.size() == stdlib_root.size() + response_suffix.size() &&
        resolved_module_path.starts_with(stdlib_root) &&
        resolved_module_path.ends_with(response_suffix);
    bool const request_module =
        resolved_module_path.size() == stdlib_root.size() + request_suffix.size() &&
        resolved_module_path.starts_with(stdlib_root) &&
        resolved_module_path.ends_with(request_suffix);
    if (response_module &&
        (exported_name == "sendText" || exported_name == "sendJson" ||
         exported_name == "sendJsonWithApiTransportHeaders" ||
         exported_name == "_sendJsonWithApiTransportHeaders" ||
         exported_name == "sendHtml" || exported_name == "sendContent" ||
         exported_name == "sendStatus" || exported_name == "sendNotModified" ||
         exported_name == "redirect" || exported_name == "sendFile" ||
         exported_name == "endResponse" || exported_name == "sendJsonp" ||
         exported_name == "downloadFile" || exported_name == "sendGzipResponse")) {
        return VJBuiltinContractEffect::HttpResponseTerminal;
    }
    if (request_module &&
        (exported_name == "getParam" || exported_name == "getQuery" ||
         exported_name == "getHeader" || exported_name == "getRequestId" ||
         exported_name == "getCookie" || exported_name == "getBody" ||
         exported_name == "getBodyValue" || exported_name == "getJsonBodyValue" ||
         exported_name == "getMultipartBodyValue" || exported_name == "getMultipartField" ||
         exported_name == "getMultipartFieldCount" ||
         exported_name == "getMultipartFieldAt" || exported_name == "isContentType" ||
         exported_name == "accepts" || exported_name == "acceptsEncoding" ||
         exported_name == "acceptsCharset" || exported_name == "acceptsLanguages")) {
        return VJBuiltinContractEffect::HttpRequestFrameRead;
    }
    return VJBuiltinContractEffect::Unknown;
}

#endif
