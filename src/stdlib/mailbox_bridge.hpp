/**
 * @file mailbox_bridge.h
 * @brief std.mailbox API (send/tryReceive/close).
 *
 * When built with VJ_HAS_CAF, the implementation is backed by CAF actors from
 * third_party/vendor/actor-framework (git submodule sources only).
 * See docs/plan/vj-language-prop-2026-07-30-caf-actor-mailbox.md.
 */

#ifndef VJ_MAILBOX_BRIDGE_H
#define VJ_MAILBOX_BRIDGE_H

#include <cstdint>

extern "C" {

/** Create a mailbox. Returns 0 on failure. */
int64_t vj_mailbox_create(void);

/** Enqueue one integer message. Fails closed after close / on invalid handle. */
bool vj_mailbox_send(int64_t handle, int64_t message);

/**
 * Dequeue one message. Returns true and writes `*out_message` when non-empty.
 * Returns false when empty, closed, or invalid (does not mutate *out_message
 * on failure unless out_message is null).
 */
bool vj_mailbox_try_receive(int64_t handle, int64_t* out_message);

/**
 * Native/LLVM path: returns NaN-boxed int bits, or null bits when empty/closed.
 */
int64_t vj_mailbox_try_receive_any(int64_t handle);

/** Close once; second close fails closed. */
bool vj_mailbox_close(int64_t handle);

bool vj_mailbox_is_mailbox(int64_t handle);

}

#endif /* VJ_MAILBOX_BRIDGE_H */
