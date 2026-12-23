#ifndef VJ_COMPILER_HOST_CONTRACT_HPP
#define VJ_COMPILER_HOST_CONTRACT_HPP

#include "vj/compiler_host_identity.hpp"
#include <array>
#include <initializer_list>
#include <span>

inline constexpr std::uint32_t vj_environment_host_module = 1;
inline constexpr std::uint32_t vj_stdout_host_module = 5;
inline constexpr std::uint32_t vj_string_host_module = 6;
inline constexpr std::uint32_t vj_url_host_module = 7;
inline constexpr std::uint32_t vj_bytes_host_module = 9;
inline constexpr std::uint32_t vj_http_host_module = 10;
inline constexpr std::uint32_t vj_fs_host_module = 11;
inline constexpr std::uint32_t vj_db_host_module = 13;
inline constexpr std::uint32_t vj_crypto_host_module = 14;
inline constexpr std::uint32_t vj_clock_host_module = 15;
inline constexpr std::uint32_t vj_json_host_module = 16;
inline constexpr std::uint32_t vj_datetime_host_module = 17;
inline constexpr std::uint32_t vj_markdown_host_module = 18;
inline constexpr std::uint32_t vj_fs_async_host_module = 19;
inline constexpr std::uint32_t vj_http_router_host_module = 21;
inline constexpr std::uint32_t vj_gc_host_module = 22;
inline constexpr std::uint32_t vj_https_host_module = 24;
inline constexpr std::uint32_t vj_regexp_host_module = 26;
inline constexpr std::uint32_t vj_compression_host_module = 27;
inline constexpr std::uint32_t vj_encoding_host_module = 28;
inline constexpr std::uint32_t vj_task_host_module = 29;
inline constexpr std::uint32_t vj_process_host_module = 30;
inline constexpr std::uint32_t vj_node_types_host_module = 31;
inline constexpr std::uint32_t vj_args_host_module = 32;
inline constexpr std::uint32_t vj_core_host_module = 2;

// Compiler capabilities carry exact module ownership. Names are not authority.
inline constexpr const char* vj_compiler_host_source_owner(std::uint32_t module) {
    switch (module) {
    case vj_environment_host_module: return "std.env";
    case vj_stdout_host_module: return "std.io";
    case vj_string_host_module: return "std.string";
    case vj_url_host_module: return "std.url";
    case vj_bytes_host_module: return "std.bytes";
    case vj_http_host_module: return "std.http";
    case vj_fs_host_module: return "std.fs";
    case vj_db_host_module: return "std.db";
    case vj_crypto_host_module: return "std.crypto";
    case vj_clock_host_module: return "std.clock";
    case vj_json_host_module: return "std.json";
    case vj_datetime_host_module: return "std.datetime";
    case vj_markdown_host_module: return "std.markdown";
    case vj_fs_async_host_module: return "std.fs";
    case vj_http_router_host_module: return "std.httpRouter";
    case vj_gc_host_module: return "std.gc";
    case vj_https_host_module: return "std.https";
    case vj_regexp_host_module: return "std.regexp";
    case vj_compression_host_module: return "std.compression";
    case vj_encoding_host_module: return "std.encoding";
    case vj_task_host_module: return "std.task";
    case vj_process_host_module: return "std.process";
    case vj_node_types_host_module: return "std.nodeTypes";
    case vj_args_host_module: return "std.args";
    default: return nullptr;
    }
}

// These result identities are shared by semantic publication and host binding.
enum class VJCompilerHostType : std::uint32_t { String = 1, Bool = 2, Void = 3, NullableString = 4, Int = 5, StringArray = 6, StringPairArray = 7, Bytes = 8, NullableInt = 9, HttpServerConfig = 10, HttpRateLimitDecision = 11, HttpHeader = 12, HttpRequest = 13, HttpMultipartPart = 14, HttpResponse = 15, HttpResponseTask = 16, VoidTask = 17, HttpHandler = 18, FsMetadata = 19, DbDatabase = 20, DbTransaction = 21, DbSqlValue = 22, DbSqlValues = 23, DbRows = 24, DbNullableRows = 25, DbDatabaseTask = 26, DbTransactionTask = 27, DbRowsTask = 28, DbNullableRowsTask = 29, IntTask = 30, NullableIntTask = 31, CryptoSigningKey = 32, CryptoVerificationKey = 33, BoolTask = 34, Any = 35, JsonValue = 36, JsonField = 37, HttpRouteIndex = 38, Float = 39, HttpServerHandle = 40, HttpServerAddress = 41, NullableHttpServerAddress = 42, HttpShutdownResult = 43, TaskHttpServerHandle = 44, TaskHttpShutdownResult = 45,
    RegExp = 46, RegExpMatch = 47, NullableRegExpMatch = 48, RegExpCapture = 49,
    RegExpCaptureArray = 50, RegExpCompilation = 51, IntArray = 52, NullableIntArray = 53, Inflation = 54,
    HttpResponseHandle = 55, HttpLiveHandler = 56, HttpHeaderArray = 57,
    HttpTransferResult = 58, TaskHttpTransferResult = 59, JsonObject = 60, AnyArray = 61, Object = 62,
    ProcessUncaughtExceptionHandler = 63, HttpRequestBodyStream = 64, TaskBytes = 65,
    NodeValue = 66, NullableNodeValue = 67, TaskNullableNodeValue = 68,
    ProcessChild = 69, ProcessReadResult = 70, ProcessReadResultTask = 71 };
// IDs are stable host ABI identities; compound shapes are edges rather than
// independent rules in the semantic checker and execution binder.
enum class VJCompilerHostTypeKind { String, Bool, Void, Int, Bytes, Array, Nullable, Nominal, Task, Function, Enum, Any, Float, Object };
struct VJCompilerHostTypeList {
    std::array<VJCompilerHostType, 8> values{};
    std::uint8_t count = 0;

    constexpr VJCompilerHostTypeList() = default;
    constexpr VJCompilerHostTypeList(std::initializer_list<VJCompilerHostType> input)
        : count(static_cast<std::uint8_t>(input.size())) {
        if (input.size() > values.size()) __builtin_trap();
        std::size_t index = 0;
        for (const auto value : input) values[index++] = value;
    }
    [[nodiscard]] constexpr std::size_t size() const { return count; }
    [[nodiscard]] constexpr const VJCompilerHostType* begin() const { return values.data(); }
    [[nodiscard]] constexpr const VJCompilerHostType* end() const { return values.data() + count; }
};
struct VJCompilerHostTypeNode {
    VJCompilerHostTypeKind kind;
    VJCompilerHostType child{}; // Constructor inner type or Function result.
    VJCompilerHostTypeList parameters{};
    const char* owner_module = nullptr;
    const char* nominal_name = nullptr;
    // Storage policy only. A native capability still requires trusted construction.
    bool native_resource = false;
};
inline constexpr VJCompilerHostTypeNode vj_compiler_host_type_nodes[]{
    {VJCompilerHostTypeKind::String},
    {VJCompilerHostTypeKind::Bool},
    {VJCompilerHostTypeKind::Void},
    {VJCompilerHostTypeKind::Nullable, VJCompilerHostType::String},
    {VJCompilerHostTypeKind::Int},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::String},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::StringArray},
    {VJCompilerHostTypeKind::Bytes},
    {VJCompilerHostTypeKind::Nullable, VJCompilerHostType::Int},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "ServerConfig"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "RateLimitDecision"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "Header"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "Request"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "MultipartPart"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "Response"},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::HttpResponse},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::Void},
    {VJCompilerHostTypeKind::Function, VJCompilerHostType::HttpResponseTask,
        {VJCompilerHostType::HttpRequest}},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.fsTypes", "FileMetadata"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.dbTypes", "Database", true},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.dbTypes", "Transaction", true},
    {VJCompilerHostTypeKind::Enum, {}, {}, "std.dbTypes", "SqlValue"},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::DbSqlValue},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::DbSqlValues},
    {VJCompilerHostTypeKind::Nullable, VJCompilerHostType::DbRows},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::DbDatabase},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::DbTransaction},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::DbRows},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::DbNullableRows},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::Int},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::NullableInt},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.cryptoTypes", "SigningKey", true},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.cryptoTypes", "VerificationKey", true},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::Bool},
    {VJCompilerHostTypeKind::Any},
    {VJCompilerHostTypeKind::Enum, {}, {}, "std.jsonValue", "JsonValue"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.jsonValue", "JsonField"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpRouterTypes", "RouteIndex", true},
    {VJCompilerHostTypeKind::Float},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "ServerHandle", true},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "ServerAddress"},
    {VJCompilerHostTypeKind::Nullable, VJCompilerHostType::HttpServerAddress},
    {VJCompilerHostTypeKind::Enum, {}, {}, "std.httpTypes", "ShutdownResult"},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::HttpServerHandle},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::HttpShutdownResult},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.regexpTypes", "RegExp", true},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.regexpTypes", "RegExpMatch"},
    {VJCompilerHostTypeKind::Nullable, VJCompilerHostType::RegExpMatch},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.regexpTypes", "RegExpCapture"},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::RegExpCapture},
    {VJCompilerHostTypeKind::Enum, {}, {}, "std.regexpTypes", "RegExpCompilation"},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::Int},
    {VJCompilerHostTypeKind::Nullable, VJCompilerHostType::IntArray},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.compressionTypes", "Inflation"},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "ResponseHandle"},
    {VJCompilerHostTypeKind::Function, VJCompilerHostType::VoidTask,
        {VJCompilerHostType::HttpRequest, VJCompilerHostType::HttpResponseHandle}},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::HttpHeader},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "TransferResult"},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::HttpTransferResult},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.jsonValue", "JsonObject", true},
    {VJCompilerHostTypeKind::Array, VJCompilerHostType::Any},
    {VJCompilerHostTypeKind::Object},
    {VJCompilerHostTypeKind::Function, VJCompilerHostType::Void,
        {VJCompilerHostType::Any, VJCompilerHostType::String}},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.httpTypes", "RequestBodyStream"},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::Bytes},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.nodeTypesTypes", "Value", true},
    {VJCompilerHostTypeKind::Nullable, VJCompilerHostType::NodeValue},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::NullableNodeValue},
    {VJCompilerHostTypeKind::Nominal, {}, {}, "std.processTypes", "ChildProcess"},
    {VJCompilerHostTypeKind::Enum, {}, {}, "std.processTypes", "ReadResult"},
    {VJCompilerHostTypeKind::Task, VJCompilerHostType::ProcessReadResult},
};
inline constexpr const VJCompilerHostTypeNode* vj_compiler_host_type_node(
    VJCompilerHostType identity) {
    const auto index = static_cast<std::uint32_t>(identity);
    return index > 0 && index <= std::size(vj_compiler_host_type_nodes)
        ? &vj_compiler_host_type_nodes[index - 1] : nullptr;
}
// Validate the compiler-owned DAG at compile time. Invalid or cyclic edges
// must never reach recursive semantic publication or execution matching.
inline constexpr bool vj_compiler_host_type_graph_valid(
    std::span<const VJCompilerHostTypeNode> nodes = vj_compiler_host_type_nodes) {
    std::array<unsigned char, std::size(vj_compiler_host_type_nodes)> state{};
    if (nodes.empty() || nodes.size() > state.size()) return false;
    const auto visit = [&](const auto& self, VJCompilerHostType identity) -> bool {
        const auto id = static_cast<std::uint32_t>(identity);
        if (!id || id > nodes.size()) return false;
        const auto index = id - 1;
        const auto* node = &nodes[index];
        if (node->kind < VJCompilerHostTypeKind::String ||
            node->kind > VJCompilerHostTypeKind::Object) return false;
        if (node->native_resource && node->kind != VJCompilerHostTypeKind::Nominal) return false;
        if (state[index] == 1) return false;
        if (state[index] == 2) return true;
        state[index] = 1;
        const bool constructor = node->kind == VJCompilerHostTypeKind::Array ||
            node->kind == VJCompilerHostTypeKind::Nullable ||
            node->kind == VJCompilerHostTypeKind::Task ||
            node->kind == VJCompilerHostTypeKind::Function;
        const bool nominal = node->kind == VJCompilerHostTypeKind::Nominal || node->kind == VJCompilerHostTypeKind::Enum;
        if (constructor ? !self(self, node->child)
                        : static_cast<std::uint32_t>(node->child) != 0) return false;
        if (nominal) {
            if (!node->owner_module || !*node->owner_module ||
                !node->nominal_name || !*node->nominal_name) return false;
        } else if (node->owner_module || node->nominal_name) return false;
        if (node->kind != VJCompilerHostTypeKind::Function && node->parameters.size()) return false;
        for (const auto parameter : node->parameters)
            if (!self(self, parameter)) return false;
        state[index] = 2;
        return true;
    };
    for (std::uint32_t index = 1; index <= nodes.size(); ++index)
        if (!visit(visit, static_cast<VJCompilerHostType>(index))) return false;
    return true;
}
static_assert(vj_compiler_host_type_graph_valid());
// The checked DAG is finite. Availability never loads defining source modules.
template<class Ready>
bool vj_compiler_host_type_available(VJCompilerHostType identity, const Ready& ready) {
    const auto* node = vj_compiler_host_type_node(identity);
    if (!node) return false;
    if (node->kind == VJCompilerHostTypeKind::Nominal || node->kind == VJCompilerHostTypeKind::Enum) return ready(node->owner_module);
    if (static_cast<std::uint32_t>(node->child) &&
        !vj_compiler_host_type_available(node->child, ready)) return false;
    for (const auto parameter : node->parameters)
        if (!vj_compiler_host_type_available(parameter, ready)) return false;
    return true;
}
struct SemanticAnalyzer;
struct Type;
struct VJModuleLoader;
// Requires finalized defining modules in the analyzer's compilation session.
// It never loads source or constructs replacement nominal declarations.
namespace vj::semantic {
Type* resolve_compiler_host_nominal_type(VJModuleLoader*, VJCompilerHostType);
}

inline constexpr bool vj_http_live_response_operation(std::uint32_t identity) noexcept {
    using I = VJCompilerHostIdentity;
    return (identity >= static_cast<std::uint32_t>(I::HttpLiveWriteHead) &&
        identity <= static_cast<std::uint32_t>(I::HttpLiveSend)) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveWriteInformation) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveAddTrailers) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveNext) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveNextWithHeaders) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveNextWithError) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveEndWithCallback) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveEndWithHeadAndCallback) ||
        identity == static_cast<std::uint32_t>(I::HttpLiveWaitDrain);
}

inline constexpr bool vj_http_coordinator_operation(std::uint32_t identity) noexcept {
    using I = VJCompilerHostIdentity;
    switch (static_cast<I>(identity)) {
    case I::HttpServe:
    case I::HttpListen:
    case I::HttpListenNodeTargets:
    case I::HttpListenLiveNodeTargets:
    case I::HttpRequestBodyRead:
    case I::HttpRequestBodyCollect:
    case I::HttpServerClose:
    case I::HttpServerTimeout:
    case I::HttpSocketRead:
    case I::HttpSocketWrite:
    case I::HttpSocketControl:
    case I::HttpServerDisconnect:
    case I::HttpServerEvent:
    case I::HttpServerClosed:
        return true;
    default:
        return vj_http_live_response_operation(identity);
    }
}

enum class VJCompilerHostPublication { CompilerPrivate, SourceIntrinsic, CorePrelude };

struct VJCompilerHostContract {
    VJCompilerHostIdentity identity;
    const char* name;
    std::uint32_t module;
    VJCompilerHostType result;
    VJCompilerHostTypeList parameters;
    VJCompilerHostPublication publication;
    std::uint32_t arity = static_cast<std::uint32_t>(parameters.size());
    VJCompilerHostTypeList required_nominals{};
    const char* source_alias = nullptr;
};
inline std::span<const VJCompilerHostContract> vj_compiler_host_contracts() {
    using I = VJCompilerHostIdentity;
    using T = VJCompilerHostType;
    using P = VJCompilerHostPublication;
    static constexpr VJCompilerHostContract contracts[]{
        {I::ArgsSnapshot, "_args_snapshot", vj_args_host_module, T::StringArray, {}, P::SourceIntrinsic},
        {I::EnvironmentGet, "_vjEnvironmentGet", 1, T::String, {T::String}, P::SourceIntrinsic},
        {I::EnvironmentLookup, "_vjEnvironmentLookup", 1, T::NullableString, {T::String}, P::SourceIntrinsic},
        {I::EnvironmentSet, "_vjEnvironmentSet", 1, T::Void, {T::String, T::String}, P::SourceIntrinsic},
        {I::EnvironmentRemove, "_vjEnvironmentRemove", 1, T::Bool, {T::String}, P::SourceIntrinsic},
        {I::EnvironmentGeneration, "_vjEnvironmentGeneration", 1, T::Int, {}, P::SourceIntrinsic},
        {I::GcMetric, "_gc_metric", vj_gc_host_module, T::Int, {T::Int}, P::SourceIntrinsic},
        {I::GcExportReport, "_gc_export_report", vj_gc_host_module, T::String, {}, P::SourceIntrinsic},
        {I::StringEqual, "@vj.runtime.string.equal", 2, T::Bool, {T::String, T::String}, P::CompilerPrivate},
        {I::StringNotEqual, "@vj.runtime.string.notEqual", 2, T::Bool, {T::String, T::String}, P::CompilerPrivate},
        {I::StringCompare, "@vj.runtime.string.compare", 2, T::Int, {T::String, T::String}, P::CompilerPrivate},
        {I::StringConcat, "@vj.runtime.string.concat", 2, T::String, {T::String, T::String}, P::CompilerPrivate},
        {I::StringIntegerToString, "@vj.runtime.string.integerToString", 2, T::String, {T::Int}, P::CompilerPrivate},
        {I::TaskClose, "vj_native_task_close", vj_task_host_module, T::Bool, {T::Any}, P::SourceIntrinsic},
        {I::ProcessOnUncaughtException, "_vjProcessOnUncaughtException", vj_process_host_module,
            T::Bool, {T::ProcessUncaughtExceptionHandler}, P::SourceIntrinsic},
        {I::ProcessSpawn, "_vjProcessSpawn", vj_process_host_module,
            T::ProcessChild, {T::String, T::StringArray, T::String}, P::SourceIntrinsic},
        {I::ProcessReadStdout, "_vjProcessReadStdout", vj_process_host_module,
            T::ProcessReadResultTask, {T::ProcessChild, T::Int}, P::SourceIntrinsic},
        {I::ProcessReadStderr, "_vjProcessReadStderr", vj_process_host_module,
            T::ProcessReadResultTask, {T::ProcessChild, T::Int}, P::SourceIntrinsic},
        {I::ProcessWriteStdin, "_vjProcessWriteStdin", vj_process_host_module,
            T::VoidTask, {T::ProcessChild, T::Bytes}, P::SourceIntrinsic},
        {I::ProcessCloseStdin, "_vjProcessCloseStdin", vj_process_host_module,
            T::VoidTask, {T::ProcessChild}, P::SourceIntrinsic},
        {I::ProcessWait, "_vjProcessWait", vj_process_host_module,
            T::IntTask, {T::ProcessChild}, P::SourceIntrinsic},
        {I::ProcessClose, "_vjProcessClose", vj_process_host_module,
            T::Bool, {T::ProcessChild}, P::SourceIntrinsic},
        {I::NodeValueGetProperty, "_vjNodeValueGetProperty", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue, T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueCallMethod, "_vjNodeValueCallMethod", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue, T::NodeValue, T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueCallFunction, "_vjNodeValueCallFunction", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue, T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueToString, "_vjNodeValueToString", vj_node_types_host_module,
            T::String, {T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueFromJson, "_vjNodeValueFromJson", vj_node_types_host_module,
            T::NodeValue, {T::String}, P::SourceIntrinsic},
        {I::NodeValueSetProperty, "_vjNodeValueSetProperty", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue, T::NodeValue, T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueCreateDictionary, "_vjNodeValueCreateDictionary", vj_node_types_host_module,
            T::NodeValue, {}, P::SourceIntrinsic},
        {I::NodeValueIsObject, "_vjNodeValueIsObject", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueCopyProperties, "_vjNodeValueCopyProperties", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue, T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueLoadViewEngine, "_vjNodeValueLoadViewEngine", vj_node_types_host_module,
            T::NodeValue, {T::String}, P::SourceIntrinsic},
        {I::NodeValueCallFunctionWithCallback, "_vjNodeValueCallFunctionWithCallback", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue, T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueJSONStringify, "_vjNodeValueJSONStringify", vj_node_types_host_module,
            T::String, {T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueTypeOf, "_vjNodeValueTypeOf", vj_node_types_host_module,
            T::String, {T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueLogError, "_vjNodeValueLogError", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue}, P::SourceIntrinsic},
        {I::NodeValueTruncateNumber, "_vjNodeValueTruncateNumber", vj_node_types_host_module,
            T::NodeValue, {T::NodeValue}, P::SourceIntrinsic},
        {I::StringFloatToString, "@vj.runtime.string.floatToString", 2, T::String, {T::Float}, P::CompilerPrivate},
        {I::WriteStdout, "_vjWriteStdout", vj_stdout_host_module, T::Void, {T::String}, P::SourceIntrinsic},
        {I::WriteStderr, "_vjWriteStderr", vj_stdout_host_module, T::Void, {T::String}, P::SourceIntrinsic},
        {I::StringHostByteLength, "_vjStringByteLength", vj_string_host_module, T::Int, {T::String}, P::SourceIntrinsic},
        {I::StringHostScalarLength, "_vjStringScalarLength", vj_string_host_module, T::Int, {T::String}, P::SourceIntrinsic},
        {I::StringScalarAtByte, "@vj.runtime.string.scalarAtByte", vj_string_host_module, T::String, {T::String, T::Int}, P::CompilerPrivate},
        {I::StringByteLength, "@vj.runtime.string.byteLength", vj_string_host_module, T::Int, {T::String}, P::CompilerPrivate},
        {I::StringHostSliceScalars, "_vjStringSliceScalars", vj_string_host_module, T::String, {T::String, T::Int, T::Int}, P::SourceIntrinsic},
        {I::StringHostConcat, "_vjStringConcat", vj_string_host_module, T::String, {T::String, T::String}, P::SourceIntrinsic},
        {I::StringHostTrim, "_vjStringTrim", vj_string_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::StringHostToLower, "_vjStringToLower", vj_string_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::StringHostToUpper, "_vjStringToUpper", vj_string_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::StringHostContains, "_vjStringContains", vj_string_host_module, T::Bool, {T::String, T::String}, P::SourceIntrinsic},
        {I::StringHostStartsWith, "_vjStringStartsWith", vj_string_host_module, T::Bool, {T::String, T::String}, P::SourceIntrinsic},
        {I::StringHostEndsWith, "_vjStringEndsWith", vj_string_host_module, T::Bool, {T::String, T::String}, P::SourceIntrinsic},
        {I::StringHostIndexOf, "_vjStringIndexOf", vj_string_host_module, T::Int, {T::String, T::String}, P::SourceIntrinsic},
        {I::StringHostReplace, "_vjStringReplace", vj_string_host_module, T::String, {T::String, T::String, T::String}, P::SourceIntrinsic},
        {I::StringHostSplit, "_vjStringSplit", vj_string_host_module, T::StringArray, {T::String, T::String}, P::SourceIntrinsic},
        {I::StringHostIntegerToString, "_vjStringIntegerToString", vj_string_host_module, T::String, {T::Int}, P::SourceIntrinsic},
        {I::StringHostConcatParts, "_vjStringConcatParts", vj_string_host_module, T::String, {T::StringArray}, P::SourceIntrinsic},
        {I::StringHostIndexOfFrom, "_vjStringIndexOfFrom", vj_string_host_module, T::Int, {T::String, T::String, T::Int}, P::SourceIntrinsic},
        {I::StringHostAllAsciiIn, "_vjStringAllAsciiIn", vj_string_host_module, T::Bool, {T::String, T::String}, P::SourceIntrinsic},
        {I::StringCallableName, "_vjStringCallableName", vj_string_host_module, T::String, {T::Any}, P::SourceIntrinsic},
        {I::StringHostNormalize, "_vjStringNormalize", vj_string_host_module, T::String, {T::String, T::String}, P::SourceIntrinsic},
        {I::UrlParseQueryPairs, "_vjUrlParseQueryPairs", vj_url_host_module, T::StringPairArray, {T::String}, P::SourceIntrinsic},
        {I::UrlDecodePathSegment, "_vjUrlDecodePathSegment", vj_url_host_module, T::NullableString, {T::String}, P::SourceIntrinsic},
        {I::BytesFromString, "_vjBytesFromString", vj_bytes_host_module, T::Bytes, {T::String}, P::SourceIntrinsic},
        {I::BytesLength, "_vjBytesLength", vj_bytes_host_module, T::Int, {T::Bytes}, P::SourceIntrinsic},
        {I::TemplateBytesLength, "@vj.runtime.bytes.templateLength", vj_bytes_host_module, T::Int, {T::Bytes}, P::CompilerPrivate},
        {I::BytesByteAt, "_vjBytesByteAt", vj_bytes_host_module, T::NullableInt, {T::Bytes, T::Int}, P::SourceIntrinsic},
        {I::BytesSlice, "_vjBytesSlice", vj_bytes_host_module, T::Bytes, {T::Bytes, T::Int, T::Int}, P::SourceIntrinsic},
        {I::BytesStartsWith, "_vjBytesStartsWith", vj_bytes_host_module, T::Bool, {T::Bytes, T::Bytes}, P::SourceIntrinsic},
        {I::BytesContains, "_vjBytesContains", vj_bytes_host_module, T::Bool, {T::Bytes, T::Bytes}, P::SourceIntrinsic},
        {I::BytesContainsAsciiIgnoreCase, "_vjBytesContainsAsciiIgnoreCase", vj_bytes_host_module, T::Bool, {T::Bytes, T::String}, P::SourceIntrinsic},
        {I::BytesConcat, "_vjBytesConcat", vj_bytes_host_module, T::Bytes, {T::Bytes, T::Bytes}, P::SourceIntrinsic},
        {I::HttpRateLimitConsume, "_vjHttpRateLimitConsume", vj_http_host_module, T::HttpRateLimitDecision, {T::String, T::String, T::Int, T::Int}, P::SourceIntrinsic},
        {I::HttpServe, "_vjHttpServe", vj_http_host_module, T::VoidTask,
            {T::HttpServerConfig, T::HttpHandler}, P::SourceIntrinsic, 2, {T::HttpHeader, T::HttpMultipartPart}},
        {I::HttpListen, "_vjHttpListen", vj_http_host_module, T::TaskHttpServerHandle,
            {T::HttpServerConfig, T::HttpHandler}, P::SourceIntrinsic, 2, {T::HttpHeader, T::HttpMultipartPart}},
        {I::HttpListenNodeTargets, "_vjHttpListenNodeTargets", vj_http_host_module, T::TaskHttpServerHandle,
            {T::HttpServerConfig, T::HttpHandler}, P::SourceIntrinsic, 2, {T::HttpHeader, T::HttpMultipartPart}},
        {I::HttpListenLiveNodeTargets, "_vjHttpListenLiveNodeTargets", vj_http_host_module, T::TaskHttpServerHandle,
            {T::HttpServerConfig, T::HttpLiveHandler}, P::SourceIntrinsic, 2, {T::HttpHeader, T::HttpMultipartPart, T::HttpResponse}},
        {I::HttpLiveWriteHead, "_vjHttpLiveWriteHead", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle, T::Int, T::HttpHeaderArray}, P::SourceIntrinsic},
        {I::HttpLiveWrite, "_vjHttpLiveWrite", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle, T::Bytes}, P::SourceIntrinsic},
        {I::HttpLiveEnd, "_vjHttpLiveEnd", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle, T::Bytes}, P::SourceIntrinsic},
        {I::HttpLiveEndWithCallback, "_vjHttpLiveEndWithCallback", vj_http_host_module, T::TaskNullableNodeValue,
            {T::HttpResponseHandle, T::Bytes}, P::SourceIntrinsic},
        {I::HttpLiveEndWithHeadAndCallback, "_vjHttpLiveEndWithHeadAndCallback", vj_http_host_module,
            T::TaskNullableNodeValue, {T::HttpResponseHandle, T::Int, T::HttpHeaderArray, T::Bytes}, P::SourceIntrinsic},
        {I::HttpLiveHeadersSent, "_vjHttpLiveHeadersSent", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle}, P::SourceIntrinsic},
        {I::HttpLiveDestroy, "_vjHttpLiveDestroy", vj_http_host_module, T::Void,
            {T::HttpResponseHandle}, P::SourceIntrinsic},
        {I::HttpLiveSendFile, "_vjHttpLiveSendFile", vj_http_host_module, T::TaskHttpTransferResult,
            {T::HttpResponseHandle, T::HttpResponse}, P::SourceIntrinsic},
        {I::HttpLiveSend, "_vjHttpLiveSend", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle, T::Int, T::HttpHeaderArray, T::Bytes}, P::SourceIntrinsic},
        {I::HttpLiveWriteInformation, "_vjHttpLiveWriteInformation", vj_http_host_module, T::VoidTask,
            {T::HttpResponseHandle, T::Int, T::HttpHeaderArray}, P::SourceIntrinsic},
        {I::HttpLiveAddTrailers, "_vjHttpLiveAddTrailers", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle, T::HttpHeaderArray}, P::SourceIntrinsic},
        {I::HttpLiveNext, "_vjHttpLiveNext", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle}, P::SourceIntrinsic},
        {I::HttpLiveNextWithHeaders, "_vjHttpLiveNextWithHeaders", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle, T::Int, T::HttpHeaderArray}, P::SourceIntrinsic},
        {I::HttpLiveNextWithError, "_vjHttpLiveNextWithError", vj_http_host_module, T::Bool,
            {T::HttpResponseHandle, T::Int, T::HttpHeaderArray, T::Int, T::String}, P::SourceIntrinsic},
        {I::HttpLiveWaitDrain, "_vjHttpLiveWaitDrain", vj_http_host_module, T::VoidTask,
            {T::HttpResponseHandle}, P::SourceIntrinsic},
        {I::HttpRequestBodyRead, "_vjHttpRequestBodyRead", vj_http_host_module, T::TaskBytes,
            {T::HttpRequestBodyStream}, P::SourceIntrinsic},
        {I::HttpRequestBodyCollect, "_vjHttpRequestBodyCollect", vj_http_host_module, T::TaskBytes,
            {T::HttpRequestBodyStream}, P::SourceIntrinsic},
        {I::HttpRequestBodyTrailers, "_vjHttpRequestBodyTrailers", vj_http_host_module, T::StringArray,
            {T::HttpRequestBodyStream}, P::SourceIntrinsic},
        {I::HttpServerAddress, "_vjHttpServerAddress", vj_http_host_module, T::NullableHttpServerAddress,
            {T::HttpServerHandle}, P::SourceIntrinsic},
        {I::HttpServerClose, "_vjHttpServerClose", vj_http_host_module, T::TaskHttpShutdownResult,
            {T::HttpServerHandle, T::Int}, P::SourceIntrinsic},
        {I::HttpSocketRead, "_vjHttpSocketRead", vj_http_host_module, T::Bytes,
            {T::HttpServerHandle, T::Int}, P::SourceIntrinsic},
        {I::HttpSocketWrite, "_vjHttpSocketWrite", vj_http_host_module, T::Bool,
            {T::HttpServerHandle, T::Int, T::Bytes, T::Bool}, P::SourceIntrinsic},
        {I::HttpSocketControl, "_vjHttpSocketControl", vj_http_host_module, T::Int,
            {T::HttpServerHandle, T::Int, T::Int, T::Int}, P::SourceIntrinsic},
        {I::HttpServerDisconnect, "_vjHttpServerDisconnect", vj_http_host_module, T::Bool,
            {T::HttpServerHandle, T::Int}, P::SourceIntrinsic},
        {I::HttpServerTimeout, "_vjHttpServerTimeout", vj_http_host_module, T::Bool,
            {T::HttpServerHandle, T::Int, T::Int}, P::SourceIntrinsic},
        {I::HttpServerEvent, "_vjHttpServerEvent", vj_http_host_module, T::IntTask,
            {T::HttpServerHandle}, P::SourceIntrinsic},
        {I::HttpServerClosed, "_vjHttpServerClosed", vj_http_host_module, T::TaskHttpShutdownResult,
            {T::HttpServerHandle}, P::SourceIntrinsic},
        {I::HttpRouteCompile, "_vjHttpRouteCompile", vj_http_router_host_module,
            T::HttpRouteIndex, {T::StringArray, T::StringArray}, P::SourceIntrinsic},
        {I::HttpRouteMatch, "_vjHttpRouteMatch", vj_http_router_host_module,
            T::Int, {T::HttpRouteIndex, T::String, T::String}, P::SourceIntrinsic},
        {I::HttpRouteResolve, "_vjHttpRouteResolve", vj_http_router_host_module,
            T::Int, {T::HttpRouteIndex, T::String, T::String}, P::SourceIntrinsic},
        {I::RegExpCompile, "_vjRegExpCompile", vj_regexp_host_module, T::RegExpCompilation,
            {T::String, T::String}, P::SourceIntrinsic, 2, {T::RegExp}},
        {I::RegExpExec, "_vjRegExpExec", vj_regexp_host_module, T::NullableRegExpMatch,
            {T::RegExp, T::String}, P::SourceIntrinsic, 2, {T::RegExpCapture}},
        {I::RegExpLastIndex, "_vjRegExpLastIndex", vj_regexp_host_module, T::Int,
            {T::RegExp}, P::SourceIntrinsic},
        {I::RegExpSetLastIndex, "_vjRegExpSetLastIndex", vj_regexp_host_module, T::Void,
            {T::RegExp, T::Int}, P::SourceIntrinsic},
        {I::RegExpSource, "_vjRegExpSource", vj_regexp_host_module, T::String,
            {T::RegExp}, P::SourceIntrinsic},
        {I::RegExpFlags, "_vjRegExpFlags", vj_regexp_host_module, T::String,
            {T::RegExp}, P::SourceIntrinsic},
        {I::FsEntryDirectory, "_vjFsEntryDirectory", vj_fs_host_module, T::String, {}, P::SourceIntrinsic},
        {I::FsCurrentDirectory, "_vjFsCurrentDirectory", vj_fs_host_module, T::String, {}, P::SourceIntrinsic},
        {I::FsAbsolutePath, "_vjFsAbsolutePath", vj_fs_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::FsCanonicalize, "_vjFsCanonicalize", vj_fs_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::FsExists, "_vjFsExists", vj_fs_host_module, T::Bool, {T::String}, P::SourceIntrinsic},
        {I::FsMetadata, "_vjFsMetadata", vj_fs_host_module, T::FsMetadata, {T::String}, P::SourceIntrinsic},
        {I::FsIsFile, "_vjFsIsFile", vj_fs_host_module, T::Bool, {T::String}, P::SourceIntrinsic},
        {I::FsIsDirectory, "_vjFsIsDirectory", vj_fs_host_module, T::Bool, {T::String}, P::SourceIntrinsic},
        {I::FsCreateDirectory, "_vjFsCreateDirectory", vj_fs_host_module, T::Bool, {T::String}, P::SourceIntrinsic},
        {I::FsWriteBytes, "_vjFsWriteBytes", vj_fs_host_module, T::Bool, {T::String, T::Bytes}, P::SourceIntrinsic},
        {I::FsWriteBytesNew, "_vjFsWriteBytesNew", vj_fs_host_module, T::Bool, {T::String, T::Bytes}, P::SourceIntrinsic},
        {I::FsRemoveFile, "_vjFsRemoveFile", vj_fs_host_module, T::Bool, {T::String}, P::SourceIntrinsic},
        {I::FsReadText, "_vjFsReadText", vj_fs_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::FsReadBytes, "_vjFsReadBytes", vj_fs_host_module, T::Bytes, {T::String, T::Int}, P::SourceIntrinsic},
        {I::FsExistsAsync, "_vjFsExistsAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::FsIsFileAsync, "_vjFsIsFileAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::FsIsDirectoryAsync, "_vjFsIsDirectoryAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::FsCreateDirectoryAsync, "_vjFsCreateDirectoryAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::FsWriteBytesAsync, "_vjFsWriteBytesAsync", vj_fs_async_host_module, T::BoolTask, {T::String, T::Bytes}, P::SourceIntrinsic},
        {I::FsWritePrivateBytesAsync, "_vjFsWritePrivateBytesAsync", vj_fs_async_host_module, T::BoolTask, {T::String, T::Bytes}, P::SourceIntrinsic},
        {I::FsWriteBytesNewAsync, "_vjFsWriteBytesNewAsync", vj_fs_async_host_module, T::BoolTask, {T::String, T::Bytes}, P::SourceIntrinsic},
        {I::FsRemoveFileAsync, "_vjFsRemoveFileAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::FsTryLockAsync, "_vjFsTryLockAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::FsUnlockAsync, "_vjFsUnlockAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::FsCommitFileAsync, "_vjFsCommitFileAsync", vj_fs_async_host_module, T::BoolTask, {T::String}, P::SourceIntrinsic},
        {I::HttpsTransfer, "_vjHttpsTransfer", vj_https_host_module, T::BoolTask, {T::String, T::Bytes}, P::SourceIntrinsic},
        {I::DbOpen, "_vjDbOpen", vj_db_host_module, T::DbDatabaseTask, {T::String}, P::SourceIntrinsic},
        {I::DbQuery, "_vjDbQuery", vj_db_host_module, T::DbRowsTask, {T::DbDatabase, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbQueryOrNull, "_vjDbQueryOrNull", vj_db_host_module, T::DbNullableRowsTask, {T::DbDatabase, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbExecuteBatchOrNull, "_vjDbExecuteBatchOrNull", vj_db_host_module, T::NullableIntTask, {T::DbDatabase, T::StringArray, T::DbRows}, P::SourceIntrinsic},
        {I::DbExecuteOrNull, "_vjDbExecuteOrNull", vj_db_host_module, T::NullableIntTask, {T::DbDatabase, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbExecuteTransactionOrNull, "_vjDbExecuteTransactionOrNull", vj_db_host_module, T::NullableIntTask, {T::DbTransaction, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbExecute, "_vjDbExecute", vj_db_host_module, T::IntTask, {T::DbDatabase, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbClose, "_vjDbClose", vj_db_host_module, T::VoidTask, {T::DbDatabase}, P::SourceIntrinsic},
        {I::DbBegin, "_vjDbBegin", vj_db_host_module, T::DbTransactionTask, {T::DbDatabase}, P::SourceIntrinsic},
        {I::DbQueryTransactionOrNull, "_vjDbQueryTransactionOrNull", vj_db_host_module, T::DbNullableRowsTask, {T::DbTransaction, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbQueryTransaction, "_vjDbQueryTransaction", vj_db_host_module, T::DbRowsTask, {T::DbTransaction, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbExecuteTransaction, "_vjDbExecuteTransaction", vj_db_host_module, T::IntTask, {T::DbTransaction, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::DbCommit, "_vjDbCommit", vj_db_host_module, T::VoidTask, {T::DbTransaction}, P::SourceIntrinsic},
        {I::DbRollback, "_vjDbRollback", vj_db_host_module, T::VoidTask, {T::DbTransaction}, P::SourceIntrinsic},
        {I::DbObserveRevision, "_vjDbObserveRevision", vj_db_host_module, T::NullableInt, {T::DbDatabase}, P::SourceIntrinsic},
        {I::DbQuerySync, "_vjDbQuerySync", vj_db_host_module, T::DbRows, {T::DbDatabase, T::String, T::DbSqlValues}, P::SourceIntrinsic},
        {I::Assert, "assert", vj_core_host_module, T::Void, {T::Bool, T::String}, P::CorePrelude},
        {I::CryptoLoadSigningKey, "_vjCryptoLoadSigningKey", vj_crypto_host_module, T::CryptoSigningKey, {T::String, T::String}, P::SourceIntrinsic},
        {I::CryptoLoadVerificationKey, "_vjCryptoLoadVerificationKey", vj_crypto_host_module, T::CryptoVerificationKey, {T::String}, P::SourceIntrinsic},
        {I::CryptoSignEd25519, "_vjCryptoSignEd25519", vj_crypto_host_module, T::String, {T::CryptoSigningKey, T::String}, P::SourceIntrinsic},
        {I::CryptoVerifyEd25519, "_vjCryptoVerifyEd25519", vj_crypto_host_module, T::Bool, {T::CryptoVerificationKey, T::String, T::String}, P::SourceIntrinsic},
        {I::CryptoHmacSha256, "_vjCryptoHmacSha256", vj_crypto_host_module, T::Bytes, {T::Bytes, T::Bytes}, P::SourceIntrinsic},
        {I::CryptoSha1Base64, "_vjCryptoSha1Base64", vj_crypto_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::CryptoSha1Base64Bytes, "_vjCryptoSha1Base64Bytes", vj_crypto_host_module, T::String, {T::Bytes}, P::SourceIntrinsic},
        {I::CompressionInflate, "_vjCompressionInflate", vj_compression_host_module, T::Inflation,
            {T::Bytes, T::String, T::Int}, P::SourceIntrinsic},
        {I::EncodingDecode, "_vjEncodingDecode", vj_encoding_host_module, T::NullableString,
            {T::Bytes, T::String}, P::SourceIntrinsic},
        {I::CryptoSha256Hex, "_vjCryptoSha256Hex", vj_crypto_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::CryptoRandomToken, "_vjCryptoRandomToken", vj_crypto_host_module, T::String, {T::Int}, P::SourceIntrinsic},
        {I::CryptoUuid, "_vjCryptoUuid", vj_crypto_host_module, T::String, {}, P::SourceIntrinsic},
        {I::CryptoBase64UrlEncode, "_vjCryptoBase64UrlEncode", vj_crypto_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::CryptoBase64UrlDecode, "_vjCryptoBase64UrlDecode", vj_crypto_host_module, T::NullableString, {T::String}, P::SourceIntrinsic},
        {I::CryptoBcryptVerify, "_vjCryptoBcryptVerify", vj_crypto_host_module, T::BoolTask, {T::String, T::String}, P::SourceIntrinsic},
        {I::CryptoEd25519KeypairHex, "_vjCryptoEd25519KeypairHex", vj_crypto_host_module, T::String, {}, P::SourceIntrinsic},
        {I::ClockUnixSeconds, "_vjClockUnixSeconds", vj_clock_host_module, T::Int, {}, P::SourceIntrinsic},
        {I::ClockUnixMilliseconds, "_vjClockUnixMilliseconds", vj_clock_host_module, T::Int, {}, P::SourceIntrinsic},
        {I::ClockMonotonicMilliseconds, "_vjClockMonotonicMilliseconds", vj_clock_host_module, T::Int, {}, P::SourceIntrinsic},
        {I::ClockSleep, "_vjClockSleep", vj_clock_host_module, T::VoidTask, {T::Int}, P::SourceIntrinsic},
        {I::JsonIsValid, "_vjJsonIsValid", vj_json_host_module, T::Bool, {T::String},
            P::SourceIntrinsic, 1, {}, "_json_is_valid"},
        {I::JsonParse, "_vjJsonParse", vj_json_host_module, T::Any, {T::String}, P::SourceIntrinsic},
        {I::JsonStringify, "_vjJsonStringify", vj_json_host_module, T::String, {T::Any}, P::SourceIntrinsic},
        {I::JsonParseValue, "_vjJsonParseValue", vj_json_host_module, T::JsonValue, {T::String}, P::SourceIntrinsic, 1, {T::JsonField}},
        {I::JsonStringifyValue, "_vjJsonStringifyValue", vj_json_host_module, T::String, {T::JsonValue}, P::SourceIntrinsic, 1, {T::JsonField}},
        {I::JsonObjectCreate, "_vjJsonObjectCreate", vj_json_host_module, T::JsonObject, {}, P::SourceIntrinsic},
        {I::JsonObjectSet, "_vjJsonObjectSet", vj_json_host_module, T::Bool, {T::Any, T::String, T::Any}, P::SourceIntrinsic},
        {I::JsonObjectRemove, "_json_object_remove_value", vj_json_host_module, T::Bool, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonObjectHas, "_json_object_has_value", vj_json_host_module, T::Bool, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonArrayGetInt, "_json_array_get_int", vj_json_host_module, T::Int, {T::Any, T::Int}, P::SourceIntrinsic},
        {I::JsonArrayGetString, "_json_array_get_string", vj_json_host_module, T::String, {T::Any, T::Int}, P::SourceIntrinsic},
        {I::JsonArrayGetBool, "_json_array_get_bool", vj_json_host_module, T::Bool, {T::Any, T::Int}, P::SourceIntrinsic},
        {I::JsonTextValue, "_json_text_value", vj_json_host_module, T::String, {T::Any}, P::SourceIntrinsic},
        {I::JsonValueType, "_json_value_type", vj_json_host_module, T::String, {T::Any}, P::SourceIntrinsic},
        {I::JsonLegacyParseValue, "_json_parse_value", vj_json_host_module, T::Any, {T::String}, P::SourceIntrinsic},
        {I::JsonLegacyMergeValue, "_json_merge_value", vj_json_host_module, T::Any, {T::Any, T::Any}, P::SourceIntrinsic},
        {I::JsonObjectKeys, "_json_object_keys_value", vj_json_host_module, T::StringArray, {T::Any}, P::SourceIntrinsic},
        {I::JsonObjectKeyCount, "_json_object_key_count", vj_json_host_module, T::Int, {T::Any}, P::SourceIntrinsic},
        {I::JsonLegacyGet, "_json_get", vj_json_host_module, T::String, {T::String, T::String}, P::SourceIntrinsic},
        {I::JsonLegacyHas, "_json_has", vj_json_host_module, T::Bool, {T::String, T::String}, P::SourceIntrinsic},
        {I::JsonPretty, "_json_pretty", vj_json_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::JsonArrayGetValue, "_json_array_get_value", vj_json_host_module, T::Any, {T::Any, T::Int}, P::SourceIntrinsic},
        {I::JsonArraySetValue, "_json_array_set_value", vj_json_host_module, T::Bool, {T::Any, T::Int, T::Any}, P::SourceIntrinsic},
        {I::JsonArrayPushValue, "_json_array_push_value", vj_json_host_module, T::Bool, {T::Any, T::Any}, P::SourceIntrinsic},
        {I::JsonArrayCreate, "_json_array_new_value", vj_json_host_module, T::Object, {}, P::SourceIntrinsic},
        {I::JsonObjectGetBool, "_json_object_get_bool", vj_json_host_module, T::Bool, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonObjectGetInt, "_json_object_get_int", vj_json_host_module, T::Int, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonGetArrayPath, "_json_get_array_path", vj_json_host_module, T::AnyArray, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonObjectGetTextInsensitive, "_json_object_get_text_insensitive", vj_json_host_module, T::String, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonObjectGetArray, "_json_object_get_array", vj_json_host_module, T::AnyArray, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonGetBoolPath, "_json_get_bool_path", vj_json_host_module, T::Bool, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonGetIntPath, "_json_get_int_path", vj_json_host_module, T::Int, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonGetStringPath, "_json_get_string_path", vj_json_host_module, T::String, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonGetValuePath, "_json_get_value_path", vj_json_host_module, T::Any, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonLegacyGetInt, "_json_get_int", vj_json_host_module, T::Int, {T::String, T::String}, P::SourceIntrinsic},
        {I::JsonNodeType, "_json_node_type", vj_json_host_module, T::String, {T::Any}, P::SourceIntrinsic},
        {I::JsonLegacyValues, "_json_values", vj_json_host_module, T::String, {T::String}, P::SourceIntrinsic},
        {I::JsonObjectGetStringDefault, "_json_object_get_string_default", vj_json_host_module, T::String, {T::Any, T::String, T::String}, P::SourceIntrinsic},
        {I::JsonLegacyArraySet, "_json_array_set", vj_json_host_module, T::String, {T::String, T::Int, T::String}, P::SourceIntrinsic},
        {I::JsonAsObject, "_json_as_object", vj_json_host_module, T::Object, {T::Any}, P::SourceIntrinsic},
        {I::JsonObjectGetIntPairDefault, "_json_object_get_int_pair_default", vj_json_host_module,
            T::Int, {T::Any, T::String, T::String, T::Int}, P::SourceIntrinsic},
        {I::JsonDynamicLength, "_vjJsonDynamicLength", vj_json_host_module,
            T::Int, {T::Any}, P::SourceIntrinsic},
        {I::JsonCloneValue, "_vjJsonCloneValue", vj_json_host_module,
            T::Any, {T::Any}, P::SourceIntrinsic},
        {I::JsonObjectGetValue, "_json_object_get_value", vj_json_host_module,
            T::Any, {T::Any, T::String}, P::SourceIntrinsic},
        {I::JsonLegacyArrayGet, "_json_array_get", vj_json_host_module,
            T::String, {T::String, T::Int}, P::SourceIntrinsic},
        {I::DatetimeFormatUtc, "_vjDatetimeFormatUtc", vj_datetime_host_module, T::String, {T::Int, T::String}, P::SourceIntrinsic},
        {I::DatetimeParseUtc, "_vjDatetimeParseUtc", vj_datetime_host_module, T::NullableInt, {T::String, T::String}, P::SourceIntrinsic},
        {I::MarkdownRenderHtml, "_vjMarkdownRenderHtml", vj_markdown_host_module, T::String, {T::String}, P::SourceIntrinsic},

    };
    static_assert([] {
        for (const auto& contract : contracts)
            if (contract.arity > contract.parameters.size()) return false;
        return true;
    }(), "host minimum arity exceeds its declared parameter list");
    return contracts;
}
inline const VJCompilerHostContract* vj_compiler_host_contract(VJCompilerHostIdentity identity) {
    for (const auto& contract : vj_compiler_host_contracts())
        if (contract.identity == identity) return &contract;
    return nullptr;
}
#endif
