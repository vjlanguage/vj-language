/**
 * @file event_loop_interop.cpp
 * @brief C ABI bridge for the C++20 event-loop implementation.
 */

#include "vj/runtime/event_loop_impl.hpp"
#include "vj/event_loop.hpp"

void vj_event_loop_set_host_pump(VjEventLoopHostPumpFn* fn) {
    vj::runtime::event_loop_set_host_pump_impl(fn);
}

bool vj_next_tick_enqueue(VjNextTickFn* fn, void* user_data) {
    return vj::runtime::next_tick_enqueue_impl(fn, user_data);
}

bool vj_microtask_enqueue(VjMicrotaskFn* fn, void* user_data) {
    return vj::runtime::microtask_enqueue_impl(fn, user_data);
}

size_t vj_event_loop_drain_next_ticks(void) {
    return vj::runtime::event_loop_drain_next_ticks_impl();
}

size_t vj_event_loop_drain_microtasks(void) {
    return vj::runtime::event_loop_drain_microtasks_impl();
}

size_t vj_event_loop_drain_once(void) {
    return vj::runtime::event_loop_drain_once_impl();
}

size_t vj_event_loop_drain_until_idle(void) {
    return vj::runtime::event_loop_drain_until_idle_impl();
}

size_t vj_event_loop_next_tick_pending(void) {
    return vj::runtime::event_loop_next_tick_pending_impl();
}

size_t vj_event_loop_microtask_pending(void) {
    return vj::runtime::event_loop_microtask_pending_impl();
}

void vj_event_loop_reset_for_tests(void) {
    vj::runtime::event_loop_reset_for_tests_impl();
}
