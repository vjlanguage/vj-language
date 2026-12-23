#ifndef VJ_CPP_PLAIN_HOST_RUNTIME_HPP
#define VJ_CPP_PLAIN_HOST_RUNTIME_HPP

#include "vj/compiler_host_contract.hpp"
#include "vj/stdout_host.hpp"
#include "vj/clock_host.hpp"
#include "vj/datetime_host.hpp"
#include "vj/bytes_runtime.hpp"
#include "vj/string_runtime.hpp"
#include "vj/url_runtime.hpp"
#include "vj/crypto_host.hpp"
#include "vj/crypto_scalar_host.hpp"
#include "vj/crypto_uuid.hpp"
#include "vj/markdown_host.hpp"

namespace vj::engine::cpp {

// Synchronous hosts without a separately retained resource service. Both
// immutable product instances and incremental source sessions use this owner.
inline bool plain_host_module(std::uint32_t module) noexcept {
    return module == vj_stdout_host_module || module == vj_clock_host_module ||
        module == vj_datetime_host_module || module == vj_bytes_host_module ||
        module == vj_string_host_module || module == vj_url_host_module ||
        module == vj_crypto_host_module || module == vj_markdown_host_module;
}
inline bool plain_host_supported(VJCompilerHostIdentity identity) noexcept {
    const auto* contract = vj_compiler_host_contract(identity);
    if (!contract || !plain_host_module(contract->module) ||
        identity == VJCompilerHostIdentity::ClockSleep) return false;
    if (contract->module != vj_crypto_host_module) return true;
    // Explicit family membership keeps asynchronous and future unsupported
    // contracts out of synchronous admission before any user effects.
    using I = VJCompilerHostIdentity;
    switch (identity) {
    case I::CryptoLoadSigningKey: case I::CryptoLoadVerificationKey:
    case I::CryptoSignEd25519: case I::CryptoVerifyEd25519:
    case I::CryptoHmacSha256: case I::CryptoSha256Hex: case I::CryptoSha1Base64: case I::CryptoSha1Base64Bytes: case I::CryptoRandomToken: case I::CryptoUuid:
    case I::CryptoBase64UrlEncode: case I::CryptoBase64UrlDecode:
    case I::CryptoEd25519KeypairHex: return true;
    default: return false;
    }
}

inline VjStatus call_plain_host(ValueStore& values, std::uint32_t module,
    std::uint32_t ordinal, std::uint32_t result_type, std::span<const VjValue> arguments,
    VjValue& result, std::string& error, std::FILE* output) {
    error.clear();
    using Identity = VJCompilerHostIdentity;
    const auto* contract = vj_compiler_host_contract(static_cast<Identity>(ordinal));
    if (!contract || !plain_host_supported(static_cast<Identity>(ordinal)) ||
        contract->module != module || arguments.size() != contract->arity) {
        error = "synchronous host identity, module or arity mismatch"; return VJ_STATUS_FAILED;
    }
    if (module == vj_datetime_host_module)
        return call_datetime_host(values, static_cast<Identity>(ordinal), result_type, arguments, result, error);
    if (module == vj_clock_host_module)
        return call_clock_host(static_cast<Identity>(ordinal), result_type, arguments, result, error);
    if (module == vj_markdown_host_module)
        return call_markdown_host(values, static_cast<Identity>(ordinal), result_type, arguments, result, error);
    if (module == vj_crypto_host_module) {
        const auto operation = static_cast<Identity>(ordinal);
        switch (operation) {
        case Identity::CryptoLoadSigningKey: case Identity::CryptoLoadVerificationKey:
        case Identity::CryptoSignEd25519: case Identity::CryptoVerifyEd25519:
            // Key capabilities live in the common heap's NativeResource
            // carriers. The catalogue already authenticated their nominal
            // result layouts; no separate token registry or service is needed.
            return call_ed25519_host(values, operation, result_type, arguments, result, error);
        case Identity::CryptoUuid:
            return call_crypto_uuid(values, operation, result_type, arguments, result, error);
        case Identity::CryptoEd25519KeypairHex: {
            if (result_type != static_cast<std::uint32_t>(VJCompilerHostType::String)) {
                error = "keypair host result identity mismatch"; return VJ_STATUS_FAILED;
            }
            auto bytes = ed25519_keypair_hex(error);
            if (!bytes) return VJ_STATUS_FAILED;
            struct Wipe {
                std::string& bytes;
                ~Wipe() { if (!bytes.empty()) sodium_memzero(bytes.data(), bytes.size()); }
            } wipe{*bytes};
            auto text = values.make_string(*bytes, error);
            if (!text) return VJ_STATUS_FAILED;
            result = *text; return VJ_STATUS_OK;
        }
        default:
            return call_crypto_scalar(values, operation, result_type, arguments, result, error);
        }
    }
    if (module == vj_bytes_host_module) {
        using Operation = vj::engine::cpp::BytesOperation;
        Operation operation;
        switch (static_cast<Identity>(ordinal)) {
        case Identity::BytesFromString: operation = Operation::FromString; break;
        case Identity::BytesLength: operation = Operation::Length; break;
        case Identity::TemplateBytesLength: operation = Operation::Length; break;
        case Identity::BytesByteAt: operation = Operation::ByteAt; break;
        case Identity::BytesSlice: operation = Operation::Slice; break;
        case Identity::BytesStartsWith: operation = Operation::StartsWith; break;
        case Identity::BytesContains: operation = Operation::Contains; break;
        case Identity::BytesContainsAsciiIgnoreCase: operation = Operation::ContainsAsciiIgnoreCase; break;
        case Identity::BytesConcat: operation = Operation::Concat; break;
        default: error = "C++ Bytes host identity is invalid"; return VJ_STATUS_FAILED;
        }
        const auto* contract = vj_compiler_host_contract(static_cast<Identity>(ordinal));
        if (!contract || result_type != static_cast<std::uint32_t>(contract->result)) {
            error = "C++ Bytes host result identity mismatch";
            return VJ_STATUS_FAILED;
        }
        VjValue value{};
        const auto status = vj::engine::cpp::call_bytes_runtime(values, operation,
            arguments, value, error);
        if (status != VJ_STATUS_OK) return status;
        if (contract->result == VJCompilerHostType::NullableInt) {
            const auto optional = values.make_optional_scalar(
                vj::engine::cpp::ValueKind::Int, value, error);
            if (!optional) return VJ_STATUS_FAILED;
            value = *optional;
        }
        result = value;
        return VJ_STATUS_OK;
    }
    if (module == vj_url_host_module) {
        if (ordinal == static_cast<std::uint32_t>(Identity::UrlParseQueryPairs))
            return vj::engine::cpp::parse_url_query_pairs(values, result_type,
                arguments, result, error);
        if (ordinal == static_cast<std::uint32_t>(Identity::UrlDecodePathSegment) &&
            result_type == static_cast<std::uint32_t>(VJCompilerHostType::NullableString))
            return vj::engine::cpp::decode_url_path_segment(values,
                arguments, result, error);
        error = "C++ URL host identity or result mismatch";
        return VJ_STATUS_FAILED;
    }
    if (module == vj_string_host_module) {
        vj::engine::cpp::StringOperation operation;
        switch (static_cast<Identity>(ordinal)) {
        case Identity::StringHostByteLength: operation = vj::engine::cpp::StringOperation::ByteLength; break;
        case Identity::StringByteLength: operation = vj::engine::cpp::StringOperation::ByteLength; break;
        case Identity::StringHostScalarLength: operation = vj::engine::cpp::StringOperation::ScalarLength; break;
        case Identity::StringHostSliceScalars: operation = vj::engine::cpp::StringOperation::SliceScalars; break;
        case Identity::StringScalarAtByte: operation = vj::engine::cpp::StringOperation::ScalarAtByte; break;
        case Identity::StringHostConcat: operation = vj::engine::cpp::StringOperation::Concat; break;
        case Identity::StringHostTrim: operation = vj::engine::cpp::StringOperation::Trim; break;
        case Identity::StringHostToLower: operation = vj::engine::cpp::StringOperation::ToLower; break;
        case Identity::StringHostToUpper: operation = vj::engine::cpp::StringOperation::ToUpper; break;
        case Identity::StringHostContains: operation = vj::engine::cpp::StringOperation::Contains; break;
        case Identity::StringHostStartsWith: operation = vj::engine::cpp::StringOperation::StartsWith; break;
        case Identity::StringHostEndsWith: operation = vj::engine::cpp::StringOperation::EndsWith; break;
        case Identity::StringHostIndexOf: operation = vj::engine::cpp::StringOperation::IndexOf; break;
        case Identity::StringHostAllAsciiIn: operation = vj::engine::cpp::StringOperation::AllAsciiIn; break;
        case Identity::StringHostReplace: operation = vj::engine::cpp::StringOperation::Replace; break;
        case Identity::StringHostSplit: operation = vj::engine::cpp::StringOperation::Split; break;
        case Identity::StringHostIntegerToString: operation = vj::engine::cpp::StringOperation::IntegerToString; break;
        default: error = "C++ String host identity is invalid"; return VJ_STATUS_FAILED;
        }
        const auto* contract = vj_compiler_host_contract(static_cast<Identity>(ordinal));
        if (!contract || (contract->result != VJCompilerHostType::StringArray &&
                result_type != static_cast<std::uint32_t>(contract->result))) {
            error = "C++ String host result identity mismatch";
            return VJ_STATUS_FAILED;
        }
        return vj::engine::cpp::call_string_runtime(values, operation, result_type,
            arguments, result, error);
    }
    if (module == vj_stdout_host_module) {
        const bool diagnostic = ordinal == static_cast<std::uint32_t>(Identity::WriteStderr);
        if ((!diagnostic && ordinal != static_cast<std::uint32_t>(Identity::WriteStdout)) || result_type != static_cast<std::uint32_t>(VJCompilerHostType::Void)) {
            error = "C++ stdout host identity or result mismatch";
            return VJ_STATUS_FAILED;
        }
        return vj::engine::cpp::call_stdout_host(values,
            arguments, result, error, diagnostic ? stderr : output);
    }
    error = "synchronous host module has no registered implementation";
    return VJ_STATUS_FAILED;
}

} // namespace vj::engine::cpp
#endif
