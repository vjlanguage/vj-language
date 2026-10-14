#ifndef VJ_VM_EVENT_LOOP_HOST_HPP
#define VJ_VM_EVENT_LOOP_HOST_HPP

#include "vj/vm.hpp"

#ifdef __cplusplus
extern "C" {
#endif

/** Drain the event loop owned by vm and fail on unhandled Promise rejection. */
VJ_API VjResult vj_vm_drain_event_loop_until_idle(VjVM* vm);


#ifdef __cplusplus
}
#endif

#endif
