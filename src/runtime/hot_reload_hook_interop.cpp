/**
 * @file hot_reload_hook_interop.cpp
 * @brief C ABI bridge for hot-reload poll hooks.
 */

#include "vj/runtime/hot_reload_hook_impl.hpp"
#include "vj/hot_reload.hpp"

void vj_hot_reload_runtime_set_poll_hook(VjHotReloadPollHook* hook, void* user_data) {
    vj::runtime::hot_reload_runtime_set_poll_hook_impl(hook, user_data);
}

void vj_hot_reload_runtime_clear_poll_hook(void) {
    vj::runtime::hot_reload_runtime_clear_poll_hook_impl();
}

void vj_hot_reload_pump_poll_hook(void) {
    vj::runtime::hot_reload_pump_poll_hook_impl();
}
