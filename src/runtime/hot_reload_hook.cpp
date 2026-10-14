#include "vj/runtime/hot_reload_hook_impl.hpp"

namespace vj::runtime {
namespace {

VjHotReloadPollHook* g_hot_reload_poll_hook = nullptr;
void* g_hot_reload_poll_hook_user_data = nullptr;

}  // namespace

void hot_reload_runtime_set_poll_hook_impl(VjHotReloadPollHook* hook, void* user_data) {
    g_hot_reload_poll_hook = hook;
    g_hot_reload_poll_hook_user_data = user_data;
}

void hot_reload_runtime_clear_poll_hook_impl(void) {
    g_hot_reload_poll_hook = nullptr;
    g_hot_reload_poll_hook_user_data = nullptr;
}

void hot_reload_pump_poll_hook_impl(void) {
    if (g_hot_reload_poll_hook) {
        g_hot_reload_poll_hook(g_hot_reload_poll_hook_user_data);
    }
}

}  // namespace vj::runtime
