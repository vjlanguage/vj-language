#include "../test.h"

#include "vj/runtime/vj_native_net_impl.hpp"
#include "vj/runtime/types_impl.hpp"

#include <cstdint>

static void ordinary_handler_stub() {}
static void frame_handler_stub(void*, void*) {}

static void run_route_plan_generation_tests() {
    const uint64_t initial_generation =
        vj::runtime::native_net_http_auto_handler_generation_impl();
    const uint64_t type_generation = vj::runtime::type_metadata_generation_impl();

    TEST_ASSERT(!vj::runtime::native_net_http_route_plan_generation_stale_impl(
                    false, initial_generation, type_generation),
                "an unbuilt route plan must not be stale");
    TEST_ASSERT(!vj::runtime::native_net_http_route_plan_generation_stale_impl(
                    true, initial_generation, type_generation),
                "a current route plan must not be stale");

    vj::runtime::native_net_register_http_middleware_handler_impl(
        reinterpret_cast<void*>(&ordinary_handler_stub),
        reinterpret_cast<void*>(&frame_handler_stub),
        static_cast<int64_t>(vj::runtime::VjHttpMiddlewareDecision::continue_request),
        500, nullptr, 0);
    const uint64_t after_middleware =
        vj::runtime::native_net_http_auto_handler_generation_impl();
    TEST_ASSERT(after_middleware > initial_generation,
                "middleware registration must advance the generation");
    TEST_ASSERT(vj::runtime::native_net_http_route_plan_generation_stale_impl(
                    true, initial_generation,
                    vj::runtime::type_metadata_generation_impl()),
                "a built route plan must become stale after registration");

    vj::runtime::native_net_register_http_error_handler_impl(
        reinterpret_cast<void*>(&ordinary_handler_stub),
        reinterpret_cast<void*>(&frame_handler_stub));
    TEST_ASSERT(vj::runtime::native_net_http_auto_handler_generation_impl() >
                    after_middleware,
                "error-handler registration must advance the generation");
}

int main() {
    run_route_plan_generation_tests();
    return 0;
}
