#include "vj/codegen_module.hpp"
#include <atomic>
namespace {
std::atomic<unsigned> calls{0};
bool initialize() noexcept {
    ++calls;
    return !VJ_TEST_TARGET_FAIL;
}
const vj::engine::cpp::CodegenTargetApi api{
    VJ_TEST_TARGET_VERSION, VJ_TEST_TARGET_SIZE,
    VJ_TEST_TARGET_IDENTITY,
    VJ_TEST_TARGET_NULL_INITIALIZER ? nullptr : initialize};
}
#if defined(_WIN32)
#define VJ_TEST_EXPORT __declspec(dllexport)
#else
#define VJ_TEST_EXPORT __attribute__((visibility("default")))
#endif
#if !VJ_TEST_TARGET_MISSING_QUERY
extern "C" VJ_TEST_EXPORT const vj::engine::cpp::CodegenTargetApi*
vj_cpp_codegen_target_query() noexcept { return &api; }
#endif
extern "C" VJ_TEST_EXPORT unsigned vj_test_registration_calls() noexcept {
    return calls.load();
}
