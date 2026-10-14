#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace vj::runtime {

inline constexpr std::size_t kProcessChannelMaxFrame = 1U << 20;

// Shared framed IPC substrate used by both VM and native process owners.
// The descriptor must be a connected, non-blocking bidirectional stream.
bool process_channel_set_nonblocking(int fd) noexcept;
bool process_channel_send_frame_fd(int fd, const char* data, std::size_t size,
                                   std::int64_t timeout_ms) noexcept;
bool process_channel_receive_frame_fd(int fd, std::int64_t timeout_ms,
                                      std::int64_t max_bytes, std::string& out) noexcept;

}  // namespace vj::runtime
