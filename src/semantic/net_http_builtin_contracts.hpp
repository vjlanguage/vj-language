#ifndef VJ_NET_MW_BUILTIN_CONTRACTS_H
#define VJ_NET_MW_BUILTIN_CONTRACTS_H

#include "builtin_contract_types.hpp"

#include <string_view>

// Synchronous HTTP GET crosses the native transport and may wait for remote
// work. The remaining network rows stay conservatively unknown until their
// own owner-level scheduling contracts are audited.
inline constexpr VJFunctionEffectMask vj_net_http_function_effect(
    std::string_view name) noexcept {
    if (name == "_net_http_get" || name == "_net_http_get_checked_with_timeout" ||
        name == "_net_http_get_checked_with_cancellation" ||
        name == "_net_http_post_checked_with_timeout" ||
        name == "_net_http_request_checked_with_timeout" ||
        name == "_net_http_request_checked_with_cancellation" ||
        name == "_net_http_status_checked_with_cancellation") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

// This is deliberately the owning declaration of request-frame and terminal
// response semantics. Native lowering consumes the effect already attached to
// IR rather than maintaining a second function-name whitelist.
inline constexpr VJBuiltinContractEffect vj_net_http_builtin_contract_effect(
    std::string_view name) noexcept {
    if (name == "_net_http_frame_method" || name == "_net_http_frame_path" ||
        name == "_net_http_frame_header" || name == "_net_http_frame_body") {
        return VJBuiltinContractEffect::HttpRequestFrameRead;
    }
    if (name == "_net_http_response_text") {
        return VJBuiltinContractEffect::HttpResponseTerminal;
    }
    if (name == "_net_response_frame_reply_json") {
        return VJBuiltinContractEffect::HttpResponseTerminal;
    }
    if (name == "_net_response_frame_reply_json_with_api_headers") {
        return VJBuiltinContractEffect::HttpResponseTerminal;
    }
    return VJBuiltinContractEffect::Unknown;
}

// These public std/net exports are the only source-level wrappers permitted
// to consume the owner-local HTTP frame or terminate its response.  The
// resolved module path is checked together with the export name so a
// project-local function cannot acquire a borrowed-pointer capability by
// copying one of these names.
inline constexpr VJBuiltinContractEffect vj_net_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/net.vj";
    while (!stdlib_root.empty() && stdlib_root.back() == '/') {
        stdlib_root.remove_suffix(1);
    }
    if (resolved_module_path.size() != stdlib_root.size() + module_suffix.size() ||
        !resolved_module_path.starts_with(stdlib_root) ||
        !resolved_module_path.ends_with(module_suffix)) {
        return VJBuiltinContractEffect::Unknown;
    }
    std::size_t const separator = exported_name.rfind("::");
    if (separator != std::string_view::npos) {
        exported_name.remove_prefix(separator + 2);
    }
    if (exported_name == "httpFrameMethod" || exported_name == "httpFramePath" ||
        exported_name == "httpFrameHeader" || exported_name == "httpFrameBody") {
        return VJBuiltinContractEffect::HttpRequestFrameRead;
    }
    if (exported_name == "httpResponseText") {
        return VJBuiltinContractEffect::HttpResponseTerminal;
    }
    if (exported_name == "responseFrameReplyJson") {
        return VJBuiltinContractEffect::HttpResponseTerminal;
    }
    if (exported_name == "responseFrameReplyJsonWithApiHeaders") {
        return VJBuiltinContractEffect::HttpResponseTerminal;
    }
    return VJBuiltinContractEffect::Unknown;
}

#define VJ_NET_MW_BUILTIN_CONTRACTS(X)                                                                       \
    X("_net_http_get", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_get_checked", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_get_checked_with_timeout", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT,                                                                                    \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_get_checked_with_cancellation", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING,       \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_net_http_post", VJ_BUILTIN_RET_STRING, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,        \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_post_checked", VJ_BUILTIN_RET_STRING, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_post_checked_with_timeout", VJ_BUILTIN_RET_STRING, 4, VJ_BUILTIN_PARAM_STRING,           \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                             \
    X("_net_http_post_checked_with_cancellation", VJ_BUILTIN_RET_STRING, 4, VJ_BUILTIN_PARAM_STRING,      \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                     \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_net_http_request_checked", VJ_BUILTIN_RET_STRING, 4, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_request_checked_with_timeout", VJ_BUILTIN_RET_STRING, 5, VJ_BUILTIN_PARAM_STRING,          \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                     \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_net_http_request_checked_with_cancellation", VJ_BUILTIN_RET_STRING, 5, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                     \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_net_http_request", VJ_BUILTIN_RET_STRING, 4, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,     \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_status", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_status_checked", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_status_checked_with_timeout", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_STRING,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                            \
    X("_net_http_status_checked_with_cancellation", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_STRING,         \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                             \
    X("_net_listen", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,                 \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_poll", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_poll_value", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_poll_request", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_promote_http_request", VJ_BUILTIN_RET_ANY, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_promote_http_response", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_frame_for_request", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_net_response_frame_for_request_with_headers", VJ_BUILTIN_RET_ANY, 4, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                           \
    X("_net_request_frame_with_middleware_context", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_ANY,         \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                           \
    X("_net_request_frame_with_route_context", VJ_BUILTIN_RET_ANY, 5, VJ_BUILTIN_PARAM_ANY,              \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_BOOL,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                           \
    X("_net_response_frame_clone_with_status", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                           \
    X("_net_response_frame_clone_with_header", VJ_BUILTIN_RET_ANY, 3, VJ_BUILTIN_PARAM_ANY,              \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                     \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                           \
    X("_net_response_frame_clone_with_api_headers", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY,         \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT,                                                                               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_net_response_frame_with_request_context", VJ_BUILTIN_RET_ANY, 2, VJ_BUILTIN_PARAM_ANY,            \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT,                                                                               \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_net_response_frame_reply_json", VJ_BUILTIN_RET_INT, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_ANY, \
      VJ_BUILTIN_PARAM_BOOL, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_net_response_frame_reply_json_with_api_headers", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_ANY,     \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                    \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                           \
    X("_net_server_run_native_workers", VJ_BUILTIN_RET_BOOL, 4, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_ANY, \
      VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_frame_method", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_frame_path", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,      \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_frame_header", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_frame_body", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,    \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_request_param", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_STRING, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_http_response_text", VJ_BUILTIN_RET_BOOL, 4, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR,                       \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_take_poll_body", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,         \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_reply", VJ_BUILTIN_RET_BOOL, 5, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR,                      \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_reply_head", VJ_BUILTIN_RET_BOOL, 5, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR,                      \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_reply_json", VJ_BUILTIN_RET_BOOL, 5, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_net_server_reply_json_head", VJ_BUILTIN_RET_BOOL, 5, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                               \
    X("_net_get_header", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_stop", VJ_BUILTIN_RET_BOOL, 1, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_shutdown_requested", VJ_BUILTIN_RET_BOOL, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,     \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_last_error", VJ_BUILTIN_RET_STRING, 0, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,             \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_ws_send", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,                  \
      VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_encode_url", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_decode_url", VJ_BUILTIN_RET_STRING, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_rate_limit_check", VJ_BUILTIN_RET_INT, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_rate_limit_exceeded", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_rate_limit_reset", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_rate_limit_check_request", VJ_BUILTIN_RET_INT, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_rate_limit_exceeded_request", VJ_BUILTIN_RET_BOOL, 3, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_rate_limit_reset_request", VJ_BUILTIN_RET_INT, 1, VJ_BUILTIN_PARAM_ANY, VJ_BUILTIN_PARAM_INT, \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_reply_gzip", VJ_BUILTIN_RET_BOOL, 6, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR,                      \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_server_reply_gzip_head", VJ_BUILTIN_RET_BOOL, 6, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,   \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_STRING, VJ_BUILTIN_PARAM_INT,        \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_PTR,                      \
      VJ_BUILTIN_ABI_PTR, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_sent", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,            \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_reset", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_mark_sent", VJ_BUILTIN_RET_BOOL, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_state", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_headers", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,       \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_body", VJ_BUILTIN_RET_STRING, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,          \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \
    X("_net_response_status", VJ_BUILTIN_RET_INT, 2, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,           \
      VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT, VJ_BUILTIN_PARAM_INT,              \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64,                      \
      VJ_BUILTIN_ABI_I64, VJ_BUILTIN_ABI_I64)                                                                \


#define VJ_NET_MW_BUILTIN_SPEC_ENTRY(name, return_kind, param_count, s0, s1, s2, s3, s4, s5, p0, p1, p2, p3, p4, p5) \
    { name, return_kind, param_count, false, { s0, s1, s2, s3, s4, s5 }, { p0, p1, p2, p3, p4, p5 }, \
      vj_net_http_builtin_contract_effect(name), vj_net_http_function_effect(name) },

static const VJBuiltinContractSpec vj_net_http_builtin_contracts[] = {
    VJ_NET_MW_BUILTIN_CONTRACTS(VJ_NET_MW_BUILTIN_SPEC_ENTRY)
};

#undef VJ_NET_MW_BUILTIN_SPEC_ENTRY

static const size_t vj_net_http_builtin_contract_count =
    sizeof(vj_net_http_builtin_contracts) / sizeof(vj_net_http_builtin_contracts[0]);

#endif
