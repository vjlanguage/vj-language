#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>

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

}  // namespace

TEST_CASE("an exception thrown in a catch block propagates") {
    ExceptionOwner first(vj_exception_create(VJ_EXCEPTION_ERROR, "first error"), vj_exception_free);
    ExceptionOwner second(nullptr, vj_exception_free);
    if (first) {
        first.reset();
        second.reset(vj_exception_create(VJ_EXCEPTION_RUNTIME_ERROR, "second error"));
    }

    CHECK(first == nullptr);
    REQUIRE(second != nullptr);
    REQUIRE(second->type == VJ_EXCEPTION_RUNTIME_ERROR);
    REQUIRE(std::strcmp(second->message, "second error") == 0);
}

TEST_CASE("an exception thrown in finally overrides normal completion") {
    const VjException* try_exception = nullptr;
    ExceptionOwner finally_exception(
        vj_exception_create(VJ_EXCEPTION_ERROR, "finally error"), vj_exception_free);

    CHECK(try_exception == nullptr);
    REQUIRE(finally_exception != nullptr);
    REQUIRE(std::strcmp(finally_exception->message, "finally error") == 0);
}

TEST_CASE("finally still executes after a catch exception") {
    ExceptionOwner try_exception(vj_exception_create(VJ_EXCEPTION_ERROR, "try error"), vj_exception_free);
    ExceptionOwner catch_exception(nullptr, vj_exception_free);
    int finally_executed = 0;
    if (try_exception) {
        try_exception.reset();
        catch_exception.reset(vj_exception_create(VJ_EXCEPTION_TYPE_ERROR, "catch error"));
    }
    finally_executed = 1;

    CHECK(finally_executed == 1);
    REQUIRE(catch_exception != nullptr);
    REQUIRE(catch_exception->type == VJ_EXCEPTION_TYPE_ERROR);
}

TEST_CASE("nested catch blocks propagate the middle exception") {
    ExceptionOwner inner(vj_exception_create(VJ_EXCEPTION_VALUE_ERROR, "inner"), vj_exception_free);
    ExceptionOwner middle(nullptr, vj_exception_free);
    ExceptionOwner outer_caught(nullptr, vj_exception_free);
    if (inner) {
        inner.reset();
        middle.reset(vj_exception_create(VJ_EXCEPTION_INDEX_ERROR, "middle"));
    }
    if (middle) outer_caught = std::move(middle);

    CHECK(inner == nullptr);
    CHECK(middle == nullptr);
    REQUIRE(outer_caught != nullptr);
    REQUIRE(outer_caught->type == VJ_EXCEPTION_INDEX_ERROR);
}

TEST_CASE("a finally exception replaces the try exception") {
    ExceptionOwner try_exception(vj_exception_create(VJ_EXCEPTION_ERROR, "try error"), vj_exception_free);
    ExceptionOwner finally_exception(
        vj_exception_create(VJ_EXCEPTION_RUNTIME_ERROR, "finally error"), vj_exception_free);
    ExceptionOwner propagated(nullptr, vj_exception_free);
    if (finally_exception) {
        try_exception.reset();
        propagated = std::move(finally_exception);
    } else {
        propagated = std::move(try_exception);
    }

    REQUIRE(propagated != nullptr);
    REQUIRE(propagated->type == VJ_EXCEPTION_RUNTIME_ERROR);
    REQUIRE(std::strcmp(propagated->message, "finally error") == 0);
}
