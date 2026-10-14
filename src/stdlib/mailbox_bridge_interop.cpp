#include "stdlib/mailbox_bridge.hpp"

#include "vj/mailbox_bridge_impl.hpp"

extern "C" {

int64_t vj_mailbox_create(void) {
    return vj::stdlib::vj_mailbox_create_impl();
}

bool vj_mailbox_send(int64_t handle, int64_t message) {
    return vj::stdlib::vj_mailbox_send_impl(handle, message);
}

bool vj_mailbox_try_receive(int64_t handle, int64_t* out_message) {
    return vj::stdlib::vj_mailbox_try_receive_impl(handle, out_message);
}

int64_t vj_mailbox_try_receive_any(int64_t handle) {
    return vj::stdlib::vj_mailbox_try_receive_any_impl(handle);
}

bool vj_mailbox_close(int64_t handle) {
    return vj::stdlib::vj_mailbox_close_impl(handle);
}

bool vj_mailbox_is_mailbox(int64_t handle) {
    return vj::stdlib::vj_mailbox_is_mailbox_impl(handle);
}

}
