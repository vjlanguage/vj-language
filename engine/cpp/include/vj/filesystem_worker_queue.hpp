#pragma once
#include "vj/native_filesystem.hpp"
#include "vj/native_worker_queue.hpp"
namespace vj::engine::cpp {
class FilesystemWorkerQueue final {
public:
    struct Request {
        std::uint64_t id;
        NativeFilesystemOperation operation;
        std::filesystem::path cwd;
        std::string path;
        std::vector<std::uint8_t> contents;
    };
    struct Completion {
        std::uint64_t id;
        NativeFilesystemResult result;
    };
    FilesystemWorkerQueue(std::size_t workers, std::size_t capacity,
        void (*notify)(void*) noexcept = nullptr, void* context = nullptr)
        : queue_(workers, capacity, notify, context) {}
    bool submit(Request& request, std::error_code& error) {
        error.clear();
        const bool write = request.operation == NativeFilesystemOperation::WriteBytes ||
            request.operation == NativeFilesystemOperation::WriteBytesNew;
        if (request.operation < NativeFilesystemOperation::AbsolutePath ||
            request.operation > NativeFilesystemOperation::RemoveFile ||
            request.path.empty() || request.path.find('\0') != std::string::npos ||
            !request.cwd.is_absolute() ||
            request.cwd.native().find('\0') != std::filesystem::path::string_type::npos ||
            (!write && !request.contents.empty())) {
            error = std::make_error_code(std::errc::invalid_argument); return false;
        }
        if (!queue_.submit(request)) {
            error = std::make_error_code(std::errc::resource_unavailable_try_again); return false;
        }
        return true;
    }
    auto take() { return queue_.take(); }
    auto wait_take(std::chrono::milliseconds timeout) { return queue_.wait_take(timeout); }
    auto pending_results() { return queue_.pending_results(); }
    void stop() noexcept { queue_.stop(); }
private:
    struct Perform {
        Completion operator()(Request&& request) const noexcept {
            try { return {request.id, native_filesystem_call(request.operation,
                request.cwd, request.path, request.contents)}; }
            catch (const std::bad_alloc&) {
                return {request.id, std::make_error_code(std::errc::not_enough_memory)};
            } catch (const std::filesystem::filesystem_error& error) {
                return {request.id, error.code()};
            } catch (...) {
                return {request.id, std::make_error_code(std::errc::io_error)};
            }
        }
    };
    NativeWorkerQueue<Request,Completion,Perform> queue_;
};
}
