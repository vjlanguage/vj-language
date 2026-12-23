#ifndef VJ_FS_FUNCTION_EFFECT_CONTRACTS_H
#define VJ_FS_FUNCTION_EFFECT_CONTRACTS_H

#include "vj/function_effect.hpp"

#include <string_view>

// The public existence wrappers synchronously consult the host filesystem.
// Bind the effect to the canonical module/exports so local lookalikes remain
// unknown.
inline constexpr VJFunctionEffectMask vj_std_fs_function_effect_for_trusted_export(
    std::string_view stdlib_root, std::string_view resolved_module_path,
    std::string_view exported_name) noexcept {
    constexpr std::string_view module_suffix = "/std/fs.vj";
    while (!stdlib_root.empty() && stdlib_root.back() == '/') {
        stdlib_root.remove_suffix(1);
    }
    if (stdlib_root.ends_with("/std")) {
        stdlib_root.remove_suffix(4);
    }
    if (resolved_module_path.size() != stdlib_root.size() + module_suffix.size() ||
        !resolved_module_path.starts_with(stdlib_root) ||
        !resolved_module_path.ends_with(module_suffix)) {
        return VJ_FUNCTION_EFFECT_UNKNOWN;
    }

    std::size_t const separator = exported_name.rfind("::");
    if (separator != std::string_view::npos) {
        exported_name.remove_prefix(separator + 2);
    }
    if (exported_name == "existsAsync" || exported_name == "isFileAsync" ||
        exported_name == "isDirectoryAsync" || exported_name == "createDirectoryAsync" ||
        exported_name == "writeBytesAsync" || exported_name == "writeBytesNewAsync" ||
        exported_name == "writePrivateBytesAsync" || exported_name == "removeFileAsync" ||
        exported_name == "tryLockAsync" || exported_name == "unlockAsync") {
        const bool mutating = exported_name == "createDirectoryAsync" ||
            exported_name == "writeBytesAsync" || exported_name == "writeBytesNewAsync" ||
            exported_name == "writePrivateBytesAsync" || exported_name == "removeFileAsync" ||
            exported_name == "tryLockAsync" || exported_name == "unlockAsync";
        return VJ_FUNCTION_EFFECT_ASYNC | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE |
            (mutating ? VJ_FUNCTION_EFFECT_MUTATING : 0);
    }
    if (exported_name == "exists" || exported_name == "existsResult" ||
        exported_name == "read" || exported_name == "readText" || exported_name == "readBytes" || exported_name == "readChecked" ||
        exported_name == "readResult" ||
        exported_name == "readAsync" || exported_name == "writeAsync" ||
        exported_name == "listDirAsync" ||
        exported_name == "readChunk" ||
        exported_name == "readChunkResult") {
        if (exported_name == "readAsync" || exported_name == "writeAsync" ||
            exported_name == "listDirAsync") {
            return VJ_FUNCTION_EFFECT_ASYNC | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
        }
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "write" || exported_name == "writeChecked" ||
        exported_name == "writeResult" || exported_name == "append" ||
        exported_name == "writeChunk" || exported_name == "writeChunkResult" ||
        exported_name == "flush" || exported_name == "flushResult" ||
        exported_name == "appendResult" || exported_name == "seek" ||
        exported_name == "seekResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "open" || exported_name == "openResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (exported_name == "openDir" || exported_name == "openDirResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE |
               VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (exported_name == "tell" || exported_name == "tellResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "eof" || exported_name == "eofResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "isOpenResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "isFileHandleResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "isDirHandleResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "isOpen") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "isFileHandle") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "isDirHandle") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "readDirNext") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "delete" || exported_name == "deleteChecked" ||
        exported_name == "deleteResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "listDir" || exported_name == "listDirChecked" ||
        exported_name == "listDirResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "mkdir") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "mkdirAll" || exported_name == "mkdirAllChecked" ||
        exported_name == "mkdirAllResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "permissions" || exported_name == "permissionsChecked" ||
        exported_name == "permissionsResult") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "setPermissions" || exported_name == "setPermissionsChecked" ||
        exported_name == "setPermissionsResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "tempFile" || exported_name == "tempFileChecked" ||
        exported_name == "tempFileResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (exported_name == "tempDir" || exported_name == "tempDirChecked" ||
        exported_name == "tempDirResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    if (exported_name == "tempPath") {
        return VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    }
    if (exported_name == "close" || exported_name == "closeResult") {
        return VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
               VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    }
    return VJ_FUNCTION_EFFECT_UNKNOWN;
}

#endif
