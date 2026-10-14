#ifndef VJ_FS_ERROR_CONTRACT_HPP
#define VJ_FS_ERROR_CONTRACT_HPP

#include <cerrno>
#include <cstring>
#include <string>

// This is an operation-local record. It is deliberately not stored in a
// process-global slot: a checked call owns the record until it is transported
// as an exception, while a compatibility call may simply discard it.
struct VjFsErrorRecord {
    std::string domain = "fs";
    std::string code;
    std::string operation;
    std::string path;
    std::string other_path;
    std::string message;
    int native_code = 0;
};

static inline const char* vj_fs_error_code_from_native(int native_code) {
    switch (native_code) {
        case ENOENT: return "notFound";
        case EEXIST: return "alreadyExists";
        case EACCES:
        case EPERM: return "permissionDenied";
        case ENOTDIR: return "notDirectory";
        case EISDIR: return "isDirectory";
        case ENOTEMPTY: return "notEmpty";
        case EXDEV: return "crossDevice";
        case ENOSPC: return "outOfSpace";
        case EINVAL: return "invalidPath";
        case ENAMETOOLONG: return "tooLarge";
        case EBUSY: return "busy";
        default: return "io";
    }
}

static inline VjFsErrorRecord vj_fs_error_from_errno(const char* operation,
                                                     const char* path,
                                                     const char* other_path = "",
                                                     int native_code = errno) {
    VjFsErrorRecord record;
    record.code = vj_fs_error_code_from_native(native_code);
    record.operation = operation ? operation : "filesystem operation";
    record.path = path ? path : "";
    record.other_path = other_path ? other_path : "";
    record.native_code = native_code;
    record.message = record.operation + " failed";
    if (native_code != 0) {
        record.message += ": ";
        record.message += std::strerror(native_code);
    }
    return record;
}

static inline VjFsErrorRecord vj_fs_invalid_path_error(const char* operation,
                                                       const char* path,
                                                       const char* other_path = "") {
    VjFsErrorRecord record;
    record.code = "invalidPath";
    record.operation = operation ? operation : "filesystem operation";
    record.path = path ? path : "";
    record.other_path = other_path ? other_path : "";
    record.message = record.operation + " received an invalid path";
    record.native_code = EINVAL;
    return record;
}

static inline VjFsErrorRecord vj_fs_invalid_mode_error(const char* path,
                                                       const char* mode) {
    VjFsErrorRecord record;
    record.code = "invalidMode";
    record.operation = "open";
    record.path = path ? path : "";
    record.other_path = mode ? mode : "";
    record.message = "open received an invalid mode";
    record.native_code = EINVAL;
    return record;
}

static inline VjFsErrorRecord vj_fs_invalid_handle_error(const char* operation) {
    VjFsErrorRecord record;
    record.code = "invalidHandle";
    record.operation = operation ? operation : "filesystem handle operation";
    record.message = record.operation + " received an invalid handle";
    record.native_code = EINVAL;
    return record;
}

static inline VjFsErrorRecord vj_fs_invalid_argument_error(const char* operation) {
    VjFsErrorRecord record;
    record.code = "invalidArgument";
    record.operation = operation ? operation : "filesystem operation";
    record.message = record.operation + " received an invalid argument";
    record.native_code = EINVAL;
    return record;
}

#endif
