#pragma once

#include <stdbool.h>
#include <stdint.h>

namespace vj::stdlib {

int64_t vj_mailbox_create_impl(void);
bool vj_mailbox_send_impl(int64_t handle, int64_t message);
bool vj_mailbox_try_receive_impl(int64_t handle, int64_t* out_message);
int64_t vj_mailbox_try_receive_any_impl(int64_t handle);
bool vj_mailbox_close_impl(int64_t handle);
bool vj_mailbox_is_mailbox_impl(int64_t handle);

} // namespace vj::stdlib
