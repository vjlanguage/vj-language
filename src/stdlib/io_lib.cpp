/**
 * @file io_lib.cpp
 * @brief I/O functions implementation for VJ standard library
 * 
 * This file provides the VJ standard library I/O functions that
 * wrap the low-level vj/io.hpp functions for use from VJ programs.
 */

#include "../utils/vj_alloc.hpp"
#include "vj/io_lib.hpp"
#include "vj/io.hpp"
#include "vj/value.hpp"
#include "vj/io_lib_impl.hpp"
#include "runtime/fs_create_directory.hpp"

#include <cstdio>
#include <cstdint>
#include <cstdlib>

#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>


#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define getcwd _getcwd
#define chdir _chdir
#else
#include <unistd.h>
#endif
#define vj_io_print vj_io_print_impl
#define vj_io_println vj_io_println_impl
#define vj_io_input vj_io_input_impl
#define vj_io_eprint vj_io_eprint_impl
#define vj_io_eprintln vj_io_eprintln_impl
#define vj_io_open vj_io_open_impl
#define vj_io_close vj_io_close_impl
#define vj_io_read vj_io_read_impl
#define vj_io_readLine vj_io_readLine_impl
#define vj_io_readAll vj_io_readAll_impl
#define vj_io_write vj_io_write_impl
#define vj_io_writeLine vj_io_writeLine_impl
#define vj_io_flush vj_io_flush_impl
#define vj_io_seek vj_io_seek_impl
#define vj_io_tell vj_io_tell_impl
#define vj_io_eof vj_io_eof_impl
#define vj_io_exists vj_io_exists_impl
#define vj_io_isDir vj_io_isDir_impl
#define vj_io_mkdir vj_io_mkdir_impl
#define vj_io_remove vj_io_remove_impl
#define vj_io_rename vj_io_rename_impl
#define vj_io_listDir vj_io_listDir_impl
#define vj_io_cwd vj_io_cwd_impl
#define vj_io_chdir vj_io_chdir_impl

namespace vj::stdlib {


// ============================================================================
// Helper Functions
// ============================================================================

static void write_stdout_string(VjString* str) {
    if (!str) return;
    fwrite(str->chars, 1, str->length, stdout);
}

static void write_stderr_string(VjString* str) {
    if (!str) return;
    fwrite(str->chars, 1, str->length, stderr);
}

static int64_t write_value_to_file(VjFile* file, VjValue value) {
    if (!file || !file->is_open) return -1;

    if (vj_is_string(value)) {
        VjString* str = vj_as_string(value);
        return vj_file_write(file, str->chars, str->length);
    }

    const char* data = nullptr;
    char num_buffer[64];

    if (vj_is_int(value)) {
        snprintf(num_buffer, sizeof(num_buffer), "%lld", (long long)vj_as_int(value));
        data = num_buffer;
    } else if (vj_is_number(value)) {
        snprintf(num_buffer, sizeof(num_buffer), "%g", vj_as_number(value));
        data = num_buffer;
    } else if (vj_is_bool(value)) {
        data = vj_as_bool(value) ? "true" : "false";
    } else if (vj_is_null(value)) {
        data = "null";
    } else {
        data = "<object>";
    }

    return vj_file_write_string(file, data);
}

/**
 * Convert mode string to VjFileMode flags.
 */
static VjFileMode parse_mode_string(const char* mode) {
    VjFileMode flags = static_cast<VjFileMode>(0);
    
    if (!mode) return VJ_FILE_READ;
    
    // Parse mode string like "r", "w", "a", "rb", "w+", etc.
    for (const char* p = mode; *p; p++) {
        switch (*p) {
            case 'r':
                flags = static_cast<VjFileMode>(static_cast<int>(flags) | VJ_FILE_READ);
                break;
            case 'w': flags = static_cast<VjFileMode>(static_cast<int>(flags) | (VJ_FILE_WRITE | VJ_FILE_CREATE | VJ_FILE_TRUNCATE)); break;
            case 'a': flags = static_cast<VjFileMode>(static_cast<int>(flags) | (VJ_FILE_APPEND | VJ_FILE_CREATE)); break;
            case '+': flags = static_cast<VjFileMode>(static_cast<int>(flags) | (VJ_FILE_READ | VJ_FILE_WRITE)); break;
            case 'b':
                flags = static_cast<VjFileMode>(static_cast<int>(flags) | VJ_FILE_BINARY);
                break;
            default: break;
        }
    }
    
    return flags ? flags : VJ_FILE_READ;
}

/**
 * Wrap a VjFile pointer in a first-class runtime object.
 */
static VjValue wrap_file(VjFile* file) {
    if (!file) return vj_null_value();
    VjFileObject* wrapped = vj_file_wrap_handle(file);
    if (!wrapped) return vj_null_value();
    return vj_value_obj((VjObj*)wrapped);
}

/**
 * Unwrap a VjFileObject from a VjValue.
 * Returns nullptr if the value is not a valid file handle.
 */
static VjFileObject* unwrap_file_object(VjValue value) {
    if (vj_is_null(value)) return nullptr;
    if (!vj_is_obj(value)) return nullptr;
    VjObj* obj = vj_as_obj(value);
    if (!obj || obj->type != VJ_OBJ_FILE) return nullptr;
    return (VjFileObject*)obj;
}

static VjFile* unwrap_file(VjValue value) {
    VjFileObject const* wrapped = unwrap_file_object(value);
    return wrapped ? wrapped->file : nullptr;
}

// ============================================================================
// Console I/O Functions
// ============================================================================

VjValue vj_io_print(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    for (int i = 0; i < arg_count; i++) {
        if (i > 0) printf(" ");

        VjValue const val = args[i];
        if (vj_is_null(val)) {
            printf("null");
        } else if (vj_is_bool(val)) {
            printf("%s", vj_as_bool(val) ? "true" : "false");
        } else if (vj_is_int(val)) {
            printf("%lld", (long long)vj_as_int(val));
        } else if (vj_is_number(val)) {
            printf("%g", vj_as_number(val));
        } else if (vj_is_string(val)) {
            write_stdout_string(vj_as_string(val));
        } else {
            printf("<object>");
        }
    }
    
    return vj_null_value();
}

VjValue vj_io_println(VjVM* vm, VjValue* args, int arg_count) {
    vj_io_print(vm, args, arg_count);
    printf("\n");
    return vj_null_value();
}

VjValue vj_io_input(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    // Print prompt if provided
    if (arg_count >= 1 && vj_is_string(args[0])) {
        write_stdout_string(vj_as_string(args[0]));
        fflush(stdout);
    }
    
    char buffer[1024];
    if (fgets(buffer, sizeof(buffer), stdin) == nullptr) {
        return vj_null_value();
    }
    
    // Remove trailing newline
    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[--len] = '\0';
    }
    
    return vj_string_value(buffer);
}

VjValue vj_io_eprint(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    for (int i = 0; i < arg_count; i++) {
        if (i > 0) fprintf(stderr, " ");

        VjValue const val = args[i];
        if (vj_is_null(val)) {
            fprintf(stderr, "null");
        } else if (vj_is_bool(val)) {
            fprintf(stderr, "%s", vj_as_bool(val) ? "true" : "false");
        } else if (vj_is_int(val)) {
            fprintf(stderr, "%lld", (long long)vj_as_int(val));
        } else if (vj_is_number(val)) {
            fprintf(stderr, "%g", vj_as_number(val));
        } else if (vj_is_string(val)) {
            write_stderr_string(vj_as_string(val));
        } else {
            fprintf(stderr, "<object>");
        }
    }
    
    return vj_null_value();
}

VjValue vj_io_eprintln(VjVM* vm, VjValue* args, int arg_count) {
    vj_io_eprint(vm, args, arg_count);
    fprintf(stderr, "\n");
    return vj_null_value();
}

// ============================================================================
// File I/O Functions
// ============================================================================

VjValue vj_io_open(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_null_value();
    }
    
    const char* path = vj_as_cstring(args[0]);
    
    // Default mode is "r" (read)
    VjFileMode mode = VJ_FILE_READ;
    if (arg_count >= 2 && vj_is_string(args[1])) {
        mode = parse_mode_string(vj_as_cstring(args[1]));
    }
    
    VjFile* file = vj_file_open(path, mode);
    if (!file) {
        return vj_null_value();
    }
    
    return wrap_file(file);
}

VjValue vj_io_close(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) {
        return vj_bool_value(false);
    }
    
    VjFileObject* wrapped = unwrap_file_object(args[0]);
    VjFile* file = wrapped ? wrapped->file : nullptr;
    if (!file || !file->is_open) {
        return vj_bool_value(false);
    }
    
    vj_file_close(file);
    wrapped->file = nullptr;
    return vj_bool_value(true);
}

VjValue vj_io_read(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) {
        return vj_null_value();
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_null_value();
    }
    
    // Determine read size: default is 4096 or specified size
    size_t size = 4096;
    if (arg_count >= 2 && vj_is_int(args[1])) {
        int64_t const requested = vj_as_int(args[1]);
        if (requested > 0) {
            size = (size_t)requested;
        }
    }
    
    char* buffer = (char*)vj_heap_alloc(size + 1);
    if (!buffer) {
        return vj_null_value();
    }

    int64_t const bytes_read = vj_file_read(file, buffer, size);
    if (bytes_read < 0) {
        vj_heap_free(buffer);
        return vj_null_value();
    }
    
    buffer[bytes_read] = '\0';
    VjValue result = vj_value_string(vj_string_new(buffer, (size_t)bytes_read));
    vj_heap_free(buffer);
    
    return result;
}

VjValue vj_io_readLine(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) {
        return vj_null_value();
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_null_value();
    }
    
    char buffer[4096];
    int64_t len = vj_file_read_line(file, buffer, sizeof(buffer));
    if (len < 0) {
        return vj_null_value();
    }
    
    // Remove trailing newline/carriage return
    while (len > 0 && (buffer[len - 1] == '\n' || buffer[len - 1] == '\r')) {
        buffer[--len] = '\0';
    }
    
    return vj_string_value(buffer);
}

VjValue vj_io_readAll(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_null_value();
    }
    
    const char* path = vj_as_cstring(args[0]);
    size_t size;
    char* contents = vj_file_read_all(path, &size);
    
    if (!contents) {
        return vj_null_value();
    }
    
    VjValue result = vj_value_string(vj_string_new(contents, size));
    vj_heap_free(contents);
    return result;
}

VjValue vj_io_write(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2) {
        return vj_int_value(0);
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_int_value(0);
    }

    int64_t const written = write_value_to_file(file, args[1]);
    return vj_int_value(written >= 0 ? written : 0);
}

VjValue vj_io_writeLine(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2) {
        return vj_int_value(0);
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_int_value(0);
    }

    int64_t const written = write_value_to_file(file, args[1]);
    if (written < 0) {
        return vj_int_value(0);
    }

    int64_t const nl = vj_file_write_string(file, "\n");
    return vj_int_value(written + (nl >= 0 ? nl : 0));
}

VjValue vj_io_flush(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) {
        return vj_bool_value(false);
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_bool_value(false);
    }
    
    return vj_bool_value(vj_file_flush(file));
}

VjValue vj_io_seek(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2) {
        return vj_bool_value(false);
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_bool_value(false);
    }
    
    if (!vj_is_int(args[1])) {
        return vj_bool_value(false);
    }

    int64_t const offset = vj_as_int(args[1]);

    // Default origin is beginning of file
    VjSeekOrigin origin = VJ_SEEK_SET;
    if (arg_count >= 3) {
        if (vj_is_int(args[2])) {
            int64_t const orig_val = vj_as_int(args[2]);
            if (orig_val == 1) {
                origin = VJ_SEEK_CUR;
            } else if (orig_val == 2) {
                origin = VJ_SEEK_END;
            }
        } else if (vj_is_string(args[2])) {
            const char* orig_str = vj_as_cstring(args[2]);
            if (strcmp(orig_str, "cur") == 0 || strcmp(orig_str, "current") == 0) {
                origin = VJ_SEEK_CUR;
            } else if (strcmp(orig_str, "end") == 0) {
                origin = VJ_SEEK_END;
            }
        }
    }
    
    return vj_bool_value(vj_file_seek(file, offset, origin));
}

VjValue vj_io_tell(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) {
        return vj_int_value(-1);
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_int_value(-1);
    }
    
    return vj_int_value(vj_file_tell(file));
}

VjValue vj_io_eof(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1) {
        return vj_bool_value(true);
    }
    
    VjFile* file = unwrap_file(args[0]);
    if (!file || !file->is_open) {
        return vj_bool_value(true);
    }
    
    return vj_bool_value(vj_file_eof(file));
}

// ============================================================================
// File System Functions
// ============================================================================

VjValue vj_io_exists(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_bool_value(false);
    }
    
    return vj_bool_value(vj_file_exists(vj_as_cstring(args[0])));
}

VjValue vj_io_isDir(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_bool_value(false);
    }
    
    return vj_bool_value(vj_is_directory(vj_as_cstring(args[0])));
}

VjValue vj_io_mkdir(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_bool_value(false);
    }

    VjString* const path = vj_as_string(args[0]);
    return vj_bool_value(path && vj::runtime::fs_create_directory(
                                     path->chars, path->length));
}

VjValue vj_io_remove(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_bool_value(false);
    }
    
    return vj_bool_value(vj_remove(vj_as_cstring(args[0])));
}

VjValue vj_io_rename(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 2 || !vj_is_string(args[0]) || !vj_is_string(args[1])) {
        return vj_bool_value(false);
    }
    
    return vj_bool_value(vj_rename(vj_as_cstring(args[0]), vj_as_cstring(args[1])));
}

VjValue vj_io_listDir(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_null_value();
    }
    
    const char* path = vj_as_cstring(args[0]);
    
#ifdef _WIN32
    // Windows implementation using _findfirst/_findnext
    char search_path[1024];
    snprintf(search_path, sizeof(search_path), "%s\\*", path);
    
    struct _finddata_t file_info;
    intptr_t handle = _findfirst(search_path, &file_info);
    
    if (handle == -1) {
        return vj_null_value();
    }
    
    // Create array to hold results
    VjArray* arr = vj_array_new(16);
    if (!arr) {
        _findclose(handle);
        return vj_null_value();
    }
    
    do {
        // Skip . and ..
        if (strcmp(file_info.name, ".") == 0 || strcmp(file_info.name, "..") == 0) {
            continue;
        }
        vj_array_push(arr, vj_string_value(file_info.name));
    } while (_findnext(handle, &file_info) == 0);
    
    _findclose(handle);
    return vj_value_array(arr);
#else
    // Use the C++ filesystem iterator so each call owns its iterator state;
    // this avoids the global-directory-stream assumptions flagged for readdir.
    std::error_code error;
    std::filesystem::directory_iterator entries{
        std::filesystem::path(path), error};
    if (error) {
        return vj_null_value();
    }
    
    // Create array to hold results
    VjArray* arr = vj_array_new(16);
    if (!arr) {
        return vj_null_value();
    }

    std::filesystem::directory_iterator const end;
    while (!error && entries != end) {
        std::string const name = entries->path().filename().string();
        // Skip . and ..
        if (name != "." && name != "..") {
            vj_array_push(arr, vj_string_value(name.c_str()));
        }
        entries.increment(error);
    }

    return vj_value_array(arr);
#endif
}

VjValue vj_io_cwd(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    (void)args;
    (void)arg_count;
    
    char buffer[1024];
    if (getcwd(buffer, sizeof(buffer)) == nullptr) {
        return vj_null_value();
    }
    
    return vj_string_value(buffer);
}

VjValue vj_io_chdir(VjVM* vm, VjValue* args, int arg_count) {
    (void)vm;
    
    if (arg_count < 1 || !vj_is_string(args[0])) {
        return vj_bool_value(false);
    }
    
    return vj_bool_value(chdir(vj_as_cstring(args[0])) == 0);
}

} // namespace vj::stdlib

#undef vj_io_print
#undef vj_io_println
#undef vj_io_input
#undef vj_io_eprint
#undef vj_io_eprintln
#undef vj_io_open
#undef vj_io_close
#undef vj_io_read
#undef vj_io_readLine
#undef vj_io_readAll
#undef vj_io_write
#undef vj_io_writeLine
#undef vj_io_flush
#undef vj_io_seek
#undef vj_io_tell
#undef vj_io_eof
#undef vj_io_exists
#undef vj_io_isDir
#undef vj_io_mkdir
#undef vj_io_remove
#undef vj_io_rename
#undef vj_io_listDir
#undef vj_io_cwd
#undef vj_io_chdir
