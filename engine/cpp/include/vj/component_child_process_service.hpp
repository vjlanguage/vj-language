#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace vj::engine::cpp {

// Owns one POSIX child and three independent, unframed byte streams. Blocking
// operations run on native workers, never the component event loop. At most one
// operation may use each stream at a time; close follows completion or cancellation.
class ComponentChildProcess final {
public:
    struct Read {
        std::vector<std::uint8_t> bytes;
        bool eof = false;
    };

    ComponentChildProcess(const ComponentChildProcess&) = delete;
    ComponentChildProcess& operator=(const ComponentChildProcess&) = delete;
    ~ComponentChildProcess();

    static std::unique_ptr<ComponentChildProcess> launch(
        std::string_view executable, std::span<const std::string> arguments,
        std::string_view working_directory, std::string& error);

    bool read_stdout(std::size_t maximum, const std::function<bool()>& cancelled,
                     Read& result, std::string& error);
    bool read_stderr(std::size_t maximum, const std::function<bool()>& cancelled,
                     Read& result, std::string& error);
    bool write_stdin(std::span<const std::uint8_t> data,
                     const std::function<bool()>& cancelled, std::string& error);
    bool close_stdin(std::string& error);
    bool wait(const std::function<bool()>& cancelled, int& exit_status, std::string& error);
    bool terminate(std::string& error);
    void close() noexcept;

private:
    ComponentChildProcess(int pid, int input, int output, int diagnostic) noexcept;
    bool read_from(int& descriptor, std::size_t maximum,
                   const std::function<bool()>& cancelled, Read& result,
                   std::string& error);

    int pid_ = -1;
    int input_ = -1;
    int output_ = -1;
    int diagnostic_ = -1;
    bool reaped_ = false;
    int exit_status_ = 0;
};

} // namespace vj::engine::cpp
