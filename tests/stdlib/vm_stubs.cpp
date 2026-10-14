// VM stubs for stdlib tests
// Provides minimal stub implementations of VM functions used by stdlib

#include <cstring>

#include "vj/exceptions.hpp"
#include "vj/vm.hpp"


static int g_last_throw_type = VJ_EXCEPTION_NONE;
static int g_throw_count = 0;
static char g_last_throw_message[256] = {0};

extern "C" void vj_test_reset_vm_throw_stub(void) {
    g_last_throw_type = VJ_EXCEPTION_NONE;
    g_throw_count = 0;
    g_last_throw_message[0] = '\0';
}

extern "C" int vj_test_get_last_throw_type(void) {
    return g_last_throw_type;
}

extern "C" int vj_test_get_throw_count(void) {
    return g_throw_count;
}

extern "C" const char* vj_test_get_last_throw_message(void) {
    return g_last_throw_message;
}

// Stub implementation of vj_vm_throw for testing
// Just returns VJ_RESULT_EXCEPTION since we don't have a real VM
VjResult vj_vm_throw(VjVM* vm, int type, const char* message) {
    (void)vm;
    g_last_throw_type = type;
    g_throw_count++;
    if (message) {
        std::strncpy(g_last_throw_message, message, sizeof(g_last_throw_message) - 1);
        g_last_throw_message[sizeof(g_last_throw_message) - 1] = '\0';
    } else {
        g_last_throw_message[0] = '\0';
    }
    return VJ_RESULT_EXCEPTION;
}
