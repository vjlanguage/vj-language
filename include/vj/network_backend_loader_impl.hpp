#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

bool vj_net_has_active_servers_impl(void);
int vj_net_poll_active_servers_impl(int timeout_ms);
void vj_net_stop_all_servers_impl(void);
void vj_stdlib_net_mark_roots_impl(void (*mark_value)(VjValue));
void vj_stdlib_register_net_impl(VjVM* vm);

} // namespace vj::vm
