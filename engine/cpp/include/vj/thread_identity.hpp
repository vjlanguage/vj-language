#pragma once

#include <thread>

namespace vj::engine::cpp {

inline const std::thread::id& current_thread_id() noexcept {
    static thread_local const std::thread::id id = std::this_thread::get_id();
    return id;
}

} // namespace vj::engine::cpp
