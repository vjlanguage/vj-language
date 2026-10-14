/**
 * @file event_loop.h
 * @brief Node-aligned event-loop queues (nextTick + microtask + drain).
 *
 * Contract: docs/plan/vj-language-async-await-contract-2026-07-31.md §8–§9
 * Design: docs/plan/vj-language-promise-event-loop-implementation-design-2026-07-31.md
 *
 * Drain order (CJS-like host default):
 *   nextTick (to empty, interleaved) → microtasks → macrotask/libuv (later)
 */

#ifndef VJ_EVENT_LOOP_HPP
#define VJ_EVENT_LOOP_HPP

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

using VjMicrotaskFn = void(void* user_data);
using VjNextTickFn = void(void* user_data);

/** Cleanup invoked only when an owned queued payload is discarded. */
using VjEventLoopDiscardFn = void (*)(void* user_data);

/**
 * Optional host pump (VM/native task bridge). Invoked from owner drain so
 * parked async bodies resume after libuv completions.
 */
using VjEventLoopHostPumpFn = size_t(size_t max_jobs);

/** Enqueue a nextTick job (Node process.nextTick priority). */
bool vj_next_tick_enqueue(VjNextTickFn* fn, void* user_data);

/** Enqueue a microtask. Returns false on allocation failure. */
bool vj_microtask_enqueue(VjMicrotaskFn* fn, void* user_data);

/** Install host task pump used by `drain_until_idle` (thread-local). */
void vj_event_loop_set_host_pump(VjEventLoopHostPumpFn* fn);

/** Drain the nextTick queue exhaustively. Returns jobs executed. */
size_t vj_event_loop_drain_next_ticks(void);

/** Drain the microtask queue exhaustively. Returns jobs executed. */
size_t vj_event_loop_drain_microtasks(void);

/**
 * One queue-checkpoint turn: nextTick → microtasks → repeat while either
 * queue gained work. Does not block on libuv macrotasks.
 */
size_t vj_event_loop_drain_once(void);

/**
 * Owner drain (Q5): host task pump → queue checkpoints → libuv `UV_RUN_ONCE`
 * until queues, host pump, and the libuv loop are idle. After each libuv
 * macrotask callback returns, queue checkpoints run again (Node).
 */
size_t vj_event_loop_drain_until_idle(void);

/** Pending nextTick count (test/diagnostics). */
size_t vj_event_loop_next_tick_pending(void);

/** Pending microtask count (test/diagnostics). */
size_t vj_event_loop_microtask_pending(void);

/** Drop all pending jobs without running (shutdown/tests). */
void vj_event_loop_reset_for_tests(void);

#endif /* VJ_EVENT_LOOP_H */
