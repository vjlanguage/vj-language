#include "vj/native_https.hpp"
#include "vj/utf8_scalars.hpp"
#include <yyjson.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>

#if defined(__linux__) || defined(__APPLE__)
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace vj::engine::cpp {
namespace {
// Stable libcurl easy API option numbers. Resolving the installed library
// keeps the target's TLS backend and CA configuration with its OS packages.
enum CurlOption : int {
    write_data = 10001, url = 10002, read_data = 10009,
    write_function = 20011, read_function = 20012, request_headers = 10023,
    header_data = 10029, custom_request = 10036, no_progress = 43, no_body = 44,
    upload = 46, follow_location = 52, progress_data = 10057,
    verify_peer = 64, ca_info = 10065, header_function = 20079, verify_host = 81,
    no_signal = 99, upload_size = 30115, protocols = 181, timeout_ms = 155,
    connect_timeout_ms = 156, progress_function = 20219, path_as_is = 234,
    disallow_username = 278,
};
constexpr int response_code = 0x200002;
constexpr long https_protocol = 1L << 1;
constexpr std::size_t read_abort = 0x10000000;
constexpr std::uint64_t transfer_limit = 4096ULL * 1024 * 1024;
constexpr std::size_t header_limit = 64 * 1024;

struct CurlApi {
    void* library = nullptr;
    int (*global_init)(long) = nullptr;
    void* (*easy_init)() = nullptr;
    void (*easy_cleanup)(void*) = nullptr;
    int (*setopt)(void*, int, ...) = nullptr;
    int (*perform)(void*) = nullptr;
    int (*getinfo)(void*, int, ...) = nullptr;
    void* (*append_header)(void*, const char*) = nullptr;
    void (*free_headers)(void*) = nullptr;
    bool ready = false;

    CurlApi() {
#if defined(__APPLE__)
        library = dlopen("/usr/lib/libcurl.4.dylib", RTLD_NOW | RTLD_LOCAL);
#else
        library = dlopen("libcurl.so.4", RTLD_NOW | RTLD_LOCAL);
#endif
        if (!library) return;
        ready = load(global_init, "curl_global_init") && load(easy_init, "curl_easy_init") &&
            load(easy_cleanup, "curl_easy_cleanup") && load(setopt, "curl_easy_setopt") &&
            load(perform, "curl_easy_perform") && load(getinfo, "curl_easy_getinfo") &&
            load(append_header, "curl_slist_append") && load(free_headers, "curl_slist_free_all") &&
            global_init(3L) == 0;
    }

    template<class Function>
    bool load(Function& destination, const char* name) {
        destination = reinterpret_cast<Function>(dlsym(library, name));
        return destination != nullptr;
    }
};

using File = std::unique_ptr<std::FILE, decltype(&std::fclose)>;

bool safe_path(std::string_view path) {
    return !path.empty() && path.front() == '/' && path.find('\0') == path.npos;
}

File open_file(std::string_view path, bool writable, std::uint64_t& size) {
    File file(nullptr, &std::fclose);
    if (!safe_path(path)) return file;
    const int descriptor = ::open(std::string(path).c_str(),
        O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK | (writable ? O_WRONLY : O_RDONLY));
    if (descriptor < 0) return file;
    struct stat attributes{};
    if (::fstat(descriptor, &attributes) == 0 && S_ISREG(attributes.st_mode) &&
        attributes.st_size >= 0 && (!writable ||
            (::fchmod(descriptor, 0600) == 0 && ::ftruncate(descriptor, 0) == 0))) {
        size = static_cast<std::uint64_t>(attributes.st_size);
        file.reset(::fdopen(descriptor, writable ? "wb" : "rb"));
        if (file) return file;
    }
    ::close(descriptor);
    return file;
}

bool header_name(std::string_view value) {
    constexpr std::string_view tokens = "!#$%&'*+-.^`_|~";
    if (value.empty()) return false;
    for (unsigned char ch : value) {
        if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') || tokens.find(ch) != tokens.npos) continue;
        return false;
    }
    return true;
}

bool header_value(std::string_view value) {
    for (unsigned char ch : value)
        if ((ch < 32 && ch != '\t') || ch == 127) return false;
    return true;
}

std::string lowercase(std::string_view name) {
    std::string output(name);
    for (auto& ch : output)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + ('a' - 'A'));
    return output;
}

std::string_view field(yyjson_val* value) {
    if (!yyjson_is_str(value)) return {};
    return {yyjson_get_str(value), yyjson_get_len(value)};
}

struct Transfer {
    std::FILE* input;
    std::FILE* output;
    const std::function<bool()>& cancelled;
    std::uint64_t remaining;
    std::map<std::string, std::string> headers;
    std::size_t header_bytes = 0;
};

std::size_t write_body(char* data, std::size_t size, std::size_t count, void* context) {
    auto& transfer = *static_cast<Transfer*>(context);
    const auto length = size * count;
    if (length > transfer.remaining || transfer.cancelled()) return 0;
    transfer.remaining -= length;
    return transfer.output ? std::fwrite(data, 1, length, transfer.output) : length;
}

std::size_t read_body(char* data, std::size_t size, std::size_t count, void* context) {
    auto& transfer = *static_cast<Transfer*>(context);
    if (!transfer.input || transfer.cancelled()) return read_abort;
    const auto read = std::fread(data, 1, size * count, transfer.input);
    return std::ferror(transfer.input) ? read_abort : read;
}

std::size_t read_header(char* data, std::size_t size, std::size_t count, void* context) {
    auto& transfer = *static_cast<Transfer*>(context);
    const auto length = size * count;
    if (length > header_limit - transfer.header_bytes) return 0;
    transfer.header_bytes += length;
    const std::string_view line(data, length);
    if (line.starts_with("HTTP/")) transfer.headers.clear();
    const auto colon = line.find(':');
    if (colon == line.npos || !header_name(line.substr(0, colon))) return length;
    auto value = line.substr(colon + 1);
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r' ||
            value.back() == ' ' || value.back() == '\t')) value.remove_suffix(1);
    while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) value.remove_prefix(1);
    if (!header_value(value) || !valid_utf8(value)) return length;
    try {
        auto [entry, inserted] = transfer.headers.try_emplace(lowercase(line.substr(0, colon)), value);
        if (!inserted) entry->second.append(", ").append(value);
        return length;
    } catch (...) {
        return 0;
    }
}

int progress(void* context, std::int64_t, std::int64_t, std::int64_t, std::int64_t) {
    return static_cast<Transfer*>(context)->cancelled() ? 1 : 0;
}

bool save_metadata(std::FILE* file, long status, const Transfer& transfer) {
    std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)> doc(
        yyjson_mut_doc_new(nullptr), &yyjson_mut_doc_free);
    if (!doc) return false;
    auto* root = yyjson_mut_obj(doc.get());
    auto* headers = yyjson_mut_obj(doc.get());
    if (!root || !headers) return false;
    yyjson_mut_doc_set_root(doc.get(), root);
    const auto code = std::to_string(status);
    if (!yyjson_mut_obj_add_str(doc.get(), root, "status", code.c_str()) ||
        !yyjson_mut_obj_add_val(doc.get(), root, "headers", headers)) return false;
    for (const auto& [name, value] : transfer.headers) {
        if (!yyjson_mut_obj_add_str(doc.get(), headers, name.c_str(), value.c_str())) return false;
    }
    return yyjson_mut_write_fp(file, doc.get(), 0, nullptr, nullptr) && std::fflush(file) == 0;
}

bool allowed_method(std::string_view method) {
    return method == "GET" || method == "HEAD" || method == "PUT" ||
        method == "POST" || method == "PATCH" || method == "DELETE" || method == "OPTIONS";
}
}

bool native_https_transfer(std::string_view metadata_path,
    std::span<const std::uint8_t> options, const std::function<bool()>& cancelled) {
    if (!safe_path(metadata_path) || options.empty() || options.size() > header_limit || cancelled()) return false;
    const std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read(reinterpret_cast<const char*>(options.data()), options.size(), 0), &yyjson_doc_free);
    auto* object = yyjson_doc_get_root(doc.get());
    if (!yyjson_is_obj(object)) return false;
    const auto method = field(yyjson_obj_get(object, "method"));
    const auto address = field(yyjson_obj_get(object, "url"));
    const auto request_path = field(yyjson_obj_get(object, "requestBodyPath"));
    const auto response_path = field(yyjson_obj_get(object, "responseBodyPath"));
    auto* limit_value = yyjson_obj_get(object, "maxBodyBytes");
    auto* deadline_value = yyjson_obj_get(object, "deadlineUnixSeconds");
    if (!yyjson_is_uint(limit_value) || !yyjson_is_uint(deadline_value)) return false;
    const auto limit = yyjson_get_uint(limit_value);
    const auto deadline = yyjson_get_uint(deadline_value);
    if (!allowed_method(method) || !address.starts_with("https://") || !header_value(address) ||
        address.find_first_of(" \t") != address.npos || limit > transfer_limit ||
        (!request_path.empty() && (method == "GET" || method == "HEAD")) ||
        (!response_path.empty() && response_path == metadata_path) ||
        (!request_path.empty() && (request_path == response_path || request_path == metadata_path))) return false;

    static const CurlApi api;
    if (!api.ready) return false;
    struct Headers {
        const CurlApi& api;
        void* list = nullptr;
        ~Headers() { if (list) api.free_headers(list); }
        bool append(const std::string& line) {
            auto* next = api.append_header(list, line.c_str());
            if (!next) return false;
            list = next;
            return true;
        }
    } headers{api};
    auto* fields = yyjson_obj_get(object, "headers");
    if (!yyjson_is_arr(fields)) return false;
    yyjson_val* item;
    std::size_t index, count;
    yyjson_arr_foreach(fields, index, count, item) {
        const auto name = field(yyjson_obj_get(item, "name"));
        const auto value = field(yyjson_obj_get(item, "value"));
        if (!header_name(name) || !header_value(value)) return false;
        const auto lower = lowercase(name);
        if (lower == "content-length" || lower == "transfer-encoding" || lower == "host" ||
            lower == "connection" || lower == "proxy-authorization") return false;
        if (!headers.append(std::string(name) + (value.empty() ? ";" : ": " + std::string(value)))) return false;
    }
    std::uint64_t input_size = 0, ignored_size = 0;
    auto input = open_file(request_path, false, input_size);
    if ((!request_path.empty() && !input) || input_size > transfer_limit) return false;
    auto output = open_file(response_path, true, ignored_size);
    if (!response_path.empty() && !output) return false;
    auto metadata = open_file(metadata_path, true, ignored_size);
    if (!metadata) return false;
    const std::chrono::seconds transfer_timeout{input_size > 128ULL * 1024 * 1024 ? 1800 : 24};
    Transfer transfer{input.get(), output.get(), cancelled, limit, {}};
    std::unique_ptr<void, decltype(api.easy_cleanup)> handle(api.easy_init(), api.easy_cleanup);
    if (!handle) return false;
    const auto set = [&](CurlOption option, auto value) {
        return api.setopt(handle.get(), option, value) == 0;
    };
    const std::string request_url(address);
    const std::string request_method(method);
    if (!set(url, request_url.c_str()) || !set(protocols, https_protocol) || !set(no_signal, 1L) ||
        !set(timeout_ms, static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(transfer_timeout).count())) ||
        !set(connect_timeout_ms, 4000L) || !set(follow_location, 0L) || !set(verify_peer, 1L) ||
        !set(verify_host, 2L) || !set(path_as_is, 1L) || !set(disallow_username, 1L) ||
        !set(custom_request, request_method.c_str()) || !set(request_headers, headers.list) ||
        !set(write_function, &write_body) || !set(write_data, &transfer) ||
        !set(header_function, &read_header) || !set(header_data, &transfer) ||
        !set(no_progress, 0L) || !set(progress_function, &progress) || !set(progress_data, &transfer)) return false;
    const char* certificate_file = std::getenv("SSL_CERT_FILE");
    if (certificate_file && *certificate_file && !set(ca_info, certificate_file)) return false;
    if (method == "HEAD" && !set(no_body, 1L)) return false;
    if (input && (!set(upload, 1L) || !set(upload_size, static_cast<std::int64_t>(input_size)) ||
            !set(read_function, &read_body) || !set(read_data, &transfer))) return false;

    const auto now = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    const auto completion_margin = static_cast<std::uint64_t>(transfer_timeout.count() + 6);
    if (cancelled() || (deadline && (now < 0 || deadline <= static_cast<std::uint64_t>(now) + completion_margin))) return false;
    if (api.perform(handle.get()) != 0 || cancelled() || (output && std::fflush(output.get()) != 0)) return false;
    long status = 0;
    if (api.getinfo(handle.get(), response_code, &status) != 0 || status < 100 || status > 599) return false;
    return save_metadata(metadata.get(), status, transfer);
}
}
#else
namespace vj::engine::cpp {
bool native_https_transfer(std::string_view,
    std::span<const std::uint8_t>, const std::function<bool()>&) { return false; }
}
#endif
