#include <cstring>
#include <memory>
#include <cstdlib>

#include "doctest/doctest.h"
#include "vj/exceptions.hpp"
#include "vj/vm.hpp"
#include "vj_alloc.hpp"

// These cases exercise exception objects without a VM implementation.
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

}  // namespace

TEST_CASE("exception propagation preserves the initial state") {
    ExceptionOwner exception(vj_exception_create(VJ_EXCEPTION_ERROR, "test error"), vj_exception_free);
    REQUIRE(exception != nullptr);
    REQUIRE(exception->type == VJ_EXCEPTION_ERROR);
    REQUIRE(std::strcmp(exception->message, "test error") == 0);
    REQUIRE(exception->cause == nullptr);
    REQUIRE(exception->frame_count == 0);
}

TEST_CASE("exceptions retain their cause chain") {
    ExceptionOwner inner(vj_exception_create(VJ_EXCEPTION_VALUE_ERROR, "inner error"), vj_exception_free);
    REQUIRE(inner != nullptr);

    ExceptionOwner outer(vj_exception_create(VJ_EXCEPTION_RUNTIME_ERROR, "outer error"), vj_exception_free);
    REQUIRE(outer != nullptr);
    outer->cause = inner.get();
    inner.release();

    REQUIRE(outer->cause != nullptr);
    REQUIRE(outer->cause->type == VJ_EXCEPTION_VALUE_ERROR);
    REQUIRE(std::strcmp(outer->cause->message, "inner error") == 0);
}

TEST_CASE("exceptions retain captured stack frames") {
    ExceptionOwner exception(vj_exception_create(VJ_EXCEPTION_ERROR, "error with stack"), vj_exception_free);
    REQUIRE(exception != nullptr);

    exception->frames = static_cast<VjStackFrame*>(vj_heap_alloc(sizeof(VjStackFrame) * 3));
    REQUIRE(exception->frames != nullptr);
    exception->frame_count = 3;

    exception->frames[0].function_name = "main";
    exception->frames[0].file_name = "test.vj";
    exception->frames[0].line = 10;
    exception->frames[1].function_name = "foo";
    exception->frames[1].file_name = "test.vj";
    exception->frames[1].line = 5;
    exception->frames[2].function_name = "bar";
    exception->frames[2].file_name = "test.vj";
    exception->frames[2].line = 2;

    REQUIRE(exception->frame_count == 3);
    REQUIRE(std::strcmp(exception->frames[0].function_name, "main") == 0);
    REQUIRE(exception->frames[0].line == 10);
}

TEST_CASE("exception types remain distinct") {
    ExceptionOwner type_error(vj_exception_create(VJ_EXCEPTION_TYPE_ERROR, "type error"), vj_exception_free);
    REQUIRE(type_error != nullptr);
    REQUIRE(type_error->type == VJ_EXCEPTION_TYPE_ERROR);

    ExceptionOwner index_error(vj_exception_create(VJ_EXCEPTION_INDEX_ERROR, "index error"), vj_exception_free);
    REQUIRE(index_error != nullptr);
    REQUIRE(index_error->type == VJ_EXCEPTION_INDEX_ERROR);

    ExceptionOwner key_error(vj_exception_create(VJ_EXCEPTION_KEY_ERROR, "key error"), vj_exception_free);
    REQUIRE(key_error != nullptr);
    REQUIRE(key_error->type == VJ_EXCEPTION_KEY_ERROR);

    REQUIRE(type_error->type != index_error->type);
    REQUIRE(index_error->type != key_error->type);
    REQUIRE(type_error->type != key_error->type);
}
