#pragma once
/**
 * @file hot_reload_hook_impl.hpp
 * @brief C++20 hot-reload poll hook implementation hooks.
 */

#include "vj/hot_reload.hpp"

namespace vj::runtime {

void hot_reload_runtime_set_poll_hook_impl(VjHotReloadPollHook* hook, void* user_data);
void hot_reload_runtime_clear_poll_hook_impl(void);
void hot_reload_pump_poll_hook_impl(void);

}  // namespace vj::runtime
