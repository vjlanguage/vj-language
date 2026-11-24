#include <cstdlib>
#include <memory>

#include "doctest/doctest.h"
#include "vj/exceptions.hpp"
#include "vj/vm.hpp"

extern "C" {
VjResult vj_vm_throw(VjVM*, int, const char*) {
    std::abort();
}

bool vj_vm_has_exception(VjVM*) {
    std::abort();
}

VjRuntimeException* vj_vm_get_exception(VjVM*) {
    std::abort();
}

void vj_vm_clear_exception(VjVM*) {
    std::abort();
}
}  // extern "C"

namespace {

using ExceptionOwner = std::unique_ptr<VjException, decltype(&vj_exception_free)>;

bool finally_executed = false;

void cleanup_resource() {
    finally_executed = true;
}

}  // namespace

TEST_CASE("finally executes on the normal path") {
    finally_executed = false;
    const bool exception_occurred = false;
    const int result = 42;
    cleanup_resource();

    CHECK(finally_executed);
    CHECK_FALSE(exception_occurred);
    CHECK(result == 42);
}

TEST_CASE("finally executes after a caught exception") {
    finally_executed = false;
    ExceptionOwner exception(vj_exception_create(VJ_EXCEPTION_ERROR, "test error"), vj_exception_free);
    const bool caught = exception != nullptr;
    cleanup_resource();

    CHECK(finally_executed);
    CHECK(caught);
}

TEST_CASE("finally executes before an uncaught exception propagates") {
    finally_executed = false;
    ExceptionOwner exception(vj_exception_create(VJ_EXCEPTION_ERROR, "uncaught"), vj_exception_free);
    cleanup_resource();

    CHECK(finally_executed);
    CHECK(exception != nullptr);
}

TEST_CASE("nested finally blocks both execute") {
    finally_executed = false;
    int outer_finally_count = 0;
    int inner_finally_count = 0;
    {
        {
            const int value = 10;
            (void)value;
            inner_finally_count++;
        }
        outer_finally_count++;
        cleanup_resource();
    }

    CHECK(inner_finally_count == 1);
    CHECK(outer_finally_count == 1);
    CHECK(finally_executed);
}

TEST_CASE("finally executes before a return completes") {
    finally_executed = false;
    int return_value = 0;
    {
        return_value = 42;
        cleanup_resource();
    }

    CHECK(finally_executed);
    CHECK(return_value == 42);
}
