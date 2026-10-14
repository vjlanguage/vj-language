#include "../test.h"
#include "vj/types.hpp"

#include "vj/value.hpp"
#include "vj/crypto.hpp"
#include "vj/collections.hpp"
#include "vj/l5.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <thread>
#include <vector>

#ifndef _WIN32
#include <sys/stat.h>
#endif

namespace {

// Native worker RSS includes platform/toolchain startup mappings. Product
// fixtures use an explicit quota so the default public policy remains a
// conservative API contract while the dedicated memory-boundary tests still
// verify fail-closed enforcement.
constexpr size_t kNativeWorkerFixtureMemoryBytes = 128u * 1024u * 1024u;

}  // namespace

// L5 matrix ownership: L5-M01,L5-M15,L5-M16,L5-M66
TEST(test_l5_expression_matrix) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "pure L5 capability should be created");

    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                   "1 + 2 * 3", 9, nullptr, 0, &error);
    ASSERT(artifact != nullptr, "pure expression should compile through LL(*) and semantic validation");
    VjL5ExecutionResult result{};
    ASSERT(vj_l5_execute(capability, artifact, &result), "pure expression should execute in an isolated VM");
    ASSERT(vj_is_int(result.value) && vj_as_int(result.value) == 7,
           "pure expression result should preserve the typed integer value");
    ASSERT(result.instructions_executed > 0, "L5 execution must record instruction usage");
    vj_l5_execution_result_release(&result);
    VjL5ExecutionResult native_result{};
    ASSERT(!vj_l5_execute_target(capability, artifact, VJ_L5_TARGET_NATIVE, &native_result) &&
               native_result.code == VJ_L5_ERROR_POLICY_DENIED,
           "native execution must fail closed until a native L5 target is accepted");
    vj_l5_artifact_destroy(artifact);
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M34,L5-M43,L5-M48,L5-M49,L5-M69,L5-M71,L5-M72
TEST(test_l5_native_scalar_expression_target) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.evaluation_mode = VJ_L5_EVALUATION_ISOLATED;
    policy.allow_native = true;
    policy.max_wall_time_ms = 10000;
    policy.max_memory_bytes = kNativeWorkerFixtureMemoryBytes;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "isolated native L5 capability should be created");
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                   "1 + 2 * 3", 9, nullptr, 0, &error);
    ASSERT(artifact != nullptr, "native scalar expression should compile");
    VjL5ExecutionResult result{};
    ASSERT(vj_l5_execute_target(capability, artifact, VJ_L5_TARGET_NATIVE, &result),
           result.message[0] ? result.message : "native scalar expression should execute");
    ASSERT(vj_is_int(result.value) && vj_as_int(result.value) == 7,
           "native scalar expression should preserve the VJ value ABI");
    ASSERT(result.instructions_executed > 0 &&
               result.instructions_executed <= policy.max_instructions,
           "native scalar execution must report its bounded translated-IR tick count");
    vj_l5_execution_result_release(&result);
    const char* configured_worker = vj_platform_getenv("VJ_L5_NATIVE_WORKER_PATH");
    const std::string saved_worker = configured_worker ? configured_worker : "";
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", ""),
           "native worker test must be able to clear the worker path");
    VjL5ExecutionResult missing_worker_result{};
    ASSERT(!vj_l5_execute_target(capability, artifact, VJ_L5_TARGET_NATIVE,
                                 &missing_worker_result) &&
               missing_worker_result.code == VJ_L5_ERROR_POLICY_DENIED,
           "native execution must fail closed when the isolated worker is unavailable");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "native worker test must restore the worker path");
    VjL5Policy low_memory_policy = policy;
    low_memory_policy.max_memory_bytes = 1;
    VjL5Capability* low_memory_capability =
        vj_l5_capability_create(&low_memory_policy, &error);
    VjL5ExecutionResult low_memory_result{};
    ASSERT(low_memory_capability &&
               !vj_l5_execute_target(low_memory_capability, artifact, VJ_L5_TARGET_NATIVE,
                                      &low_memory_result) &&
               low_memory_result.code == VJ_L5_ERROR_MEMORY_LIMIT,
           "native worker RSS must be terminated at the memory boundary");
    vj_l5_capability_destroy(low_memory_capability);

    VjL5Policy compile_timeout_policy = policy;
    compile_timeout_policy.max_wall_time_ms = 1;
    VjL5Capability* compile_timeout_capability =
        vj_l5_capability_create(&compile_timeout_policy, &error);
    VjL5ExecutionResult compile_timeout_result{};
    ASSERT(compile_timeout_capability &&
               !vj_l5_execute_target(compile_timeout_capability, artifact,
                                      VJ_L5_TARGET_NATIVE, &compile_timeout_result) &&
               compile_timeout_result.code == VJ_L5_ERROR_TIME_LIMIT,
           "native compilation must consume the L5 wall-time budget");
    vj_l5_execution_result_release(&compile_timeout_result);
    vj_l5_capability_destroy(compile_timeout_capability);

    VjL5Policy instruction_limit_policy = policy;
    instruction_limit_policy.max_instructions = 1;
    VjL5Capability* instruction_limit_capability =
        vj_l5_capability_create(&instruction_limit_policy, &error);
    VjL5ExecutionResult instruction_limit_result{};
    ASSERT(instruction_limit_capability &&
               !vj_l5_execute_target(instruction_limit_capability, artifact,
                                      VJ_L5_TARGET_NATIVE, &instruction_limit_result) &&
               instruction_limit_result.code == VJ_L5_ERROR_INSTRUCTION_LIMIT,
           "native artifact instruction upper bound must be enforced before compilation");
    vj_l5_execution_result_release(&instruction_limit_result);
    vj_l5_capability_destroy(instruction_limit_capability);

    std::string counted_source = "func countedRule() -> int { return 0";
    for (int index = 0; index < 100; ++index) counted_source += " + 1";
    counted_source += " }";
    VjL5Artifact* counted_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, counted_source.data(),
        counted_source.size(), "countedRule", 11, &error);
    ASSERT(counted_artifact != nullptr,
           error.message[0] ? error.message : "native instruction-count fixture should compile");
    VjL5Policy counted_policy = policy;
    counted_policy.max_instructions = 32;
    VjL5Capability* counted_capability =
        vj_l5_capability_create(&counted_policy, &error);
    VjL5ExecutionResult counted_result{};
    ASSERT(counted_capability &&
               !vj_l5_execute_target(counted_capability, counted_artifact,
                                      VJ_L5_TARGET_NATIVE, &counted_result) &&
               counted_result.code == VJ_L5_ERROR_INSTRUCTION_LIMIT,
           counted_result.message[0]
               ? counted_result.message
               : "native translated-IR ticks must stop a dynamic loop at the budget");
    vj_l5_execution_result_release(&counted_result);
    vj_l5_capability_destroy(counted_capability);
    vj_l5_artifact_destroy(counted_artifact);

    const char* allocation_source =
        "func allocationRule(value: int) -> [[int]] { return [[value], [value]] }";
    VjL5Artifact* allocation_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, allocation_source,
        std::strlen(allocation_source), "allocationRule", 14, &error);
    ASSERT(allocation_artifact != nullptr,
           error.message[0] ? error.message : "native allocation fixture should compile");
    VjL5Policy allocation_policy = policy;
    allocation_policy.max_allocations = 1;
    VjL5Capability* allocation_capability =
        vj_l5_capability_create(&allocation_policy, &error);
    VjValue allocation_args[1] = {vj_value_int(7)};
    VjL5ExecutionResult allocation_result{};
    ASSERT(allocation_capability &&
               !vj_l5_execute_target_with_args(allocation_capability, allocation_artifact,
                                                VJ_L5_TARGET_NATIVE, allocation_args, 1,
                                                &allocation_result) &&
               allocation_result.code == VJ_L5_ERROR_ALLOCATION_LIMIT,
           allocation_result.message[0]
               ? allocation_result.message
               : "native allocation budget must stop value allocation before publication");
    vj_l5_execution_result_release(&allocation_result);
    vj_l5_capability_destroy(allocation_capability);
    vj_l5_artifact_destroy(allocation_artifact);

    std::string deep_source = "func deepRule() -> int { return 0";
    for (int index = 0; index < 4000; ++index) deep_source += " + 1";
    deep_source += " }";
    VjL5Artifact* deep_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, deep_source.data(), deep_source.size(),
        "deepRule", 8, &error);
    ASSERT(deep_artifact == nullptr && error.message[0] != '\0',
           error.message[0] ? error.message :
           "deep native source must fail with a bounded traversal diagnostic");

    vj_l5_artifact_destroy(artifact);
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M04,L5-M36,L5-M64,L5-M65,L5-M67
TEST(test_l5_policy_and_forbidden_effects) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "default policy should be valid");
    const char* import_source = "import fs from \"std.fs\"";
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                   import_source, std::strlen(import_source),
                                                   nullptr, 0, &error);
    ASSERT(artifact == nullptr && error.code == VJ_L5_ERROR_FORBIDDEN_EFFECT,
           "imports and host effects must fail closed before compilation");
    artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                    "print(1)", 8, nullptr, 0, &error);
    ASSERT(artifact == nullptr && error.code == VJ_L5_ERROR_FORBIDDEN_EFFECT,
           "unqualified output builtins must fail closed before compilation");
    artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                    "_io_print(1)", 12, nullptr, 0, &error);
    ASSERT(artifact == nullptr && error.code == VJ_L5_ERROR_FORBIDDEN_EFFECT,
           "internal output bindings must fail closed before compilation");
    vj_l5_capability_revoke(capability);
    ASSERT(vj_l5_capability_is_revoked(capability), "revocation must be observable");
    artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION, "1", 1,
                                    nullptr, 0, &error);
    ASSERT(artifact == nullptr && error.code == VJ_L5_ERROR_CAPABILITY_REVOKED,
           "revoked capabilities must reject future compilation");
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M10,L5-M14,L5-M35
TEST(test_l5_module_generation_and_budget) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_instructions = 64;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "bounded module capability should be created");
    const char* source = "func entry() -> int { return 41 + 1 }";
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_MODULE,
                                                   source, strlen(source), "entry", 5, &error);
    ASSERT(artifact != nullptr, "module source should generate a portable artifact");
    VjL5ExecutionResult result{};
    ASSERT(vj_l5_execute(capability, artifact, &result), "generated module should load and execute");
    ASSERT(vj_is_int(result.value) && vj_as_int(result.value) == 42,
           "generated module must return its typed result");
    vj_l5_execution_result_release(&result);
    vj_l5_artifact_destroy(artifact);
    vj_l5_capability_destroy(capability);

    VjL5Capability* effect_capability = vj_l5_capability_create(&policy, &error);
    const char* effect_source = "func entry() -> any { return print(1) }";
    VjL5Artifact* effect_artifact = vj_l5_compile_source(
        effect_capability, VJ_L5_SOURCE_MODULE, effect_source, strlen(effect_source),
        "entry", 5, &error);
    ASSERT(effect_artifact == nullptr && error.code == VJ_L5_ERROR_FORBIDDEN_EFFECT,
           "module fragments must reject output builtins before compilation");
    vj_l5_capability_destroy(effect_capability);
}

// L5 matrix ownership: L5-M32,L5-M33,L5-M53,L5-M57,L5-M58
TEST(test_l5_module_dependency_bundle) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_source_bytes = 16 * 1024;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "dependency bundle capability should be created");
    const char* dependency_source =
        "export func add(a: int, b: int) -> int { return a + b }";
    const char* entry_source =
        "import { add } from \"./dep\"; func entry() -> int { return add(40, 2) }";
    VjL5ModuleSource dependency{
        "/l5/dep.vj", std::strlen("/l5/dep.vj"), dependency_source,
        std::strlen(dependency_source)};
    VjL5ModuleSource entry{
        "/l5/entry.vj", std::strlen("/l5/entry.vj"), entry_source,
        std::strlen(entry_source)};
    VjL5Artifact* artifact = vj_l5_compile_module_bundle(
        capability, &entry, &dependency, 1, "entry", 5, &error);
    ASSERT(artifact != nullptr,
           "host-supplied dependency bundle must compile without filesystem fallback");
    VjL5ExecutionResult result{};
    const bool executed = vj_l5_execute(capability, artifact, &result);
    ASSERT(executed && vj_is_int(result.value) && vj_as_int(result.value) == 42,
           "linked L5 dependency bundle must execute its imported function");
    vj_l5_execution_result_release(&result);
    vj_l5_artifact_destroy(artifact);

    VjL5Artifact* missing = vj_l5_compile_module_bundle(
        capability, &entry, nullptr, 0, "entry", 5, &error);
    ASSERT(missing == nullptr && error.code == VJ_L5_ERROR_DEPENDENCY_DENIED,
           "missing in-memory dependency must fail closed");

    const char* host_fallback_path = "/tmp/vj_l5_host_fallback.vj";
    const char* host_entry_path = "/tmp/vj_l5_host_entry.vj";
    FILE* host_file = std::fopen(host_fallback_path, "wb");
    ASSERT(host_file != nullptr, "filesystem fallback fixture should be writable");
    const char* host_source =
        "export func add(a: int, b: int) -> int { return a + b }";
    ASSERT(std::fwrite(host_source, 1, std::strlen(host_source), host_file) ==
               std::strlen(host_source),
           "filesystem fallback fixture should be complete");
    std::fclose(host_file);
    const char* host_entry_source =
        "import { add } from \"./vj_l5_host_fallback\";"
        " func entry() -> int { return add(1, 2) }";
    VjL5ModuleSource host_entry{
        host_entry_path, std::strlen(host_entry_path), host_entry_source,
        std::strlen(host_entry_source)};
    VjL5Artifact* host_fallback = vj_l5_compile_module_bundle(
        capability, &host_entry, nullptr, 0, "entry", 5, &error);
    ASSERT(host_fallback == nullptr && error.code == VJ_L5_ERROR_DEPENDENCY_DENIED,
           "L5 bundle must reject a dependency even when a matching host file exists");
    std::remove(host_fallback_path);

    VjL5ModuleSource duplicate_entry = dependency;
    duplicate_entry.virtual_path = entry.virtual_path;
    duplicate_entry.virtual_path_length = entry.virtual_path_length;
    VjL5Artifact* duplicate = vj_l5_compile_module_bundle(
        capability, &entry, &duplicate_entry, 1, "entry", 5, &error);
    ASSERT(duplicate == nullptr && error.code == VJ_L5_ERROR_DEPENDENCY_DENIED,
           "a dependency must not reuse the entry module identity");
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M58
TEST(test_l5_policy_size_boundary) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_output_bytes = std::numeric_limits<size_t>::max();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability == nullptr && error.code == VJ_L5_ERROR_POLICY_DENIED,
           "maximum output quota must be rejected before capacity arithmetic can wrap");
}

// L5 matrix ownership: L5-M17,L5-M41,L5-M54
TEST(test_l5_capability_destroy_during_execution) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_instructions = 1000000000ULL;
    policy.max_wall_time_ms = 5000;
    policy.max_memory_bytes = 128 * 1024 * 1024;
    policy.max_output_bytes = 16 * 1024 * 1024;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "cooperative cancellation capability should be created");

    policy.max_source_bytes = 512 * 1024;
    vj_l5_capability_destroy(capability);
    capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "large bounded cancellation capability should be created");
    VjL5TrustStore* trust_store = vj_l5_trust_store_create(&error);
    ASSERT(trust_store && vj_l5_capability_bind_trust_store(capability, trust_store, &error),
           "capability-bound trust store should initialize before cancellation");
    std::string source = "func entry() -> any { return [";
    for (int i = 0; i < 60000; ++i) {
        source += "1,";
    }
    source += "] }\n";
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_MODULE,
                                                   source.c_str(), source.size(), "entry", 5,
                                                   &error);
    ASSERT(artifact != nullptr, "long-running module should compile for cancellation testing");

    VjL5ExecutionResult result{};
    std::thread worker([&]() {
        ASSERT(!vj_l5_execute(capability, artifact, &result),
               "revoked long-running execution must not publish a result");
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    vj_l5_capability_destroy(capability);
    worker.join();
    ASSERT(result.code == VJ_L5_ERROR_CAPABILITY_REVOKED,
           "capability destruction during execution must revoke at a VM safe point");
    ASSERT(result.owner == nullptr, "cancelled execution must not retain a VM owner");

    vj_l5_artifact_destroy(artifact);
    vj_l5_trust_store_destroy(trust_store);
}

// L5 matrix ownership: L5-M19
TEST(test_l5_realm_memory_peak_accounting) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_memory_bytes = 32 * 1024;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "realm memory meter capability should be created");

    std::string expression = "[";
    for (int i = 0; i < 8000; ++i) expression += "1,";
    expression += "]";
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                   expression.c_str(), expression.size(), nullptr,
                                                   0, &error);
    ASSERT(artifact != nullptr, "allocation-heavy expression should compile");
    VjL5ExecutionResult result{};
    bool const executed = vj_l5_execute(capability, artifact, &result);
    ASSERT(!executed &&
               result.code == VJ_L5_ERROR_MEMORY_LIMIT,
           "realm peak allocation must stop execution before result publication");
    ASSERT(result.owner == nullptr, "memory-limited execution must not retain its VM owner");
    vj_l5_artifact_destroy(artifact);
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M20
TEST(test_l5_allocation_count_budget) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_allocations = 1;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "allocation count capability should be created");
    std::string expression = "[";
    for (int i = 0; i < 100; ++i) expression += "1,";
    expression += "]";
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                   expression.c_str(), expression.size(), nullptr,
                                                   0, &error);
    ASSERT(artifact != nullptr, "allocation count fixture should compile");
    VjL5ExecutionResult result{};
    bool const executed = vj_l5_execute(capability, artifact, &result);
    ASSERT(!executed &&
               result.code == VJ_L5_ERROR_ALLOCATION_LIMIT,
           "allocation count budget must fail closed before result publication");
    ASSERT(result.owner == nullptr, "allocation-limited execution must not retain VM owner");
    vj_l5_artifact_destroy(artifact);
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M21
TEST(test_l5_artifact_store_lease_drain) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "artifact lease capability should be created");
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                   "42", 2, nullptr, 0, &error);
    VjL5ArtifactStore* store = vj_l5_artifact_store_create(&error);
    uint64_t generation = 0;
    ASSERT(artifact && store &&
               vj_l5_artifact_store_publish(store, artifact, &generation, &error) &&
               generation != 0,
           "artifact lease fixture should publish successfully");

    const VjL5Artifact* active = vj_l5_artifact_store_acquire_active(store);
    ASSERT(active != nullptr, "active artifact lease should be acquired");
    std::atomic<bool> destroy_started{false};
    std::atomic<bool> destroy_finished{false};
    std::thread destroyer([&]() {
        destroy_started.store(true, std::memory_order_release);
        vj_l5_artifact_store_destroy(store);
        destroy_finished.store(true, std::memory_order_release);
    });
    while (!destroy_started.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    ASSERT(!destroy_finished.load(std::memory_order_acquire),
           "store destruction must wait for active artifact leases");
    vj_l5_artifact_store_release_active(active);
    destroyer.join();
    ASSERT(destroy_finished.load(std::memory_order_acquire),
           "store destruction must complete after lease release");
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M56
TEST(test_l5_artifact_store_result_lease) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    VjL5Artifact* artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_EXPRESSION, "42", 2, nullptr, 0, &error);
    VjL5ArtifactStore* store = vj_l5_artifact_store_create(&error);
    uint64_t generation = 0;
    ASSERT(capability && artifact && store &&
               vj_l5_artifact_store_publish(store, artifact, &generation, &error),
           "result lease fixture should publish an artifact");

    const VjL5Artifact* active = vj_l5_artifact_store_acquire_active(store);
    VjL5ExecutionResult result{};
    ASSERT(active && vj_l5_execute(capability, active, &result) && result.owner,
           "successful execution should retain a result owner");
    vj_l5_artifact_store_release_active(active);

    std::atomic<bool> destroy_finished{false};
    std::thread destroyer([&]() {
        vj_l5_artifact_store_destroy(store);
        destroy_finished.store(true, std::memory_order_release);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    ASSERT(!destroy_finished.load(std::memory_order_acquire),
           "store destruction must wait while a result retains its artifact module");
    vj_l5_execution_result_release(&result);
    destroyer.join();
    ASSERT(destroy_finished.load(std::memory_order_acquire),
           "store destruction must complete after result release");
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M45
TEST(test_l5_concurrent_generation_rollback) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    VjL5ArtifactStore* store = vj_l5_artifact_store_create(&error);
    ASSERT(capability && store, "concurrent generation fixture should initialize");

    VjL5Artifact* first = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                "10", 2, nullptr, 0, &error);
    VjL5Artifact* second = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                 "20", 2, nullptr, 0, &error);
    VjL5Artifact* third = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                "30", 2, nullptr, 0, &error);
    uint64_t generations[3] = {};
    ASSERT(first && second && third &&
               vj_l5_artifact_store_publish(store, first, &generations[0], &error) &&
               vj_l5_artifact_store_publish(store, second, &generations[1], &error) &&
               vj_l5_artifact_store_publish(store, third, &generations[2], &error),
           "concurrent generation fixture should publish all versions");

    std::atomic<bool> failed{false};
    std::atomic<unsigned> completed{0};
    auto reader = [&]() {
        for (unsigned iteration = 0; iteration < 250 && !failed.load(); ++iteration) {
            const VjL5Artifact* active = vj_l5_artifact_store_acquire_active(store);
            if (!active) {
                failed.store(true);
                return;
            }
            VjL5ExecutionResult result{};
            const bool executed = vj_l5_execute(capability, active, &result);
            const bool valid = executed && vj_is_int(result.value) &&
                               (vj_as_int(result.value) == 10 ||
                                vj_as_int(result.value) == 20 ||
                                vj_as_int(result.value) == 30);
            if (!valid) failed.store(true);
            if (executed) vj_l5_execution_result_release(&result);
            vj_l5_artifact_store_release_active(active);
            if (valid) completed.fetch_add(1);
        }
    };
    auto rollback = [&]() {
        for (unsigned iteration = 0; iteration < 500 && !failed.load(); ++iteration) {
            VjL5Error rollback_error{};
            if (!vj_l5_artifact_store_rollback(
                    store, generations[iteration % 3], &rollback_error)) {
                failed.store(true);
                return;
            }
        }
    };
    std::thread reader_one(reader);
    std::thread reader_two(reader);
    std::thread rollback_thread(rollback);
    reader_one.join();
    reader_two.join();
    rollback_thread.join();
    ASSERT(!failed.load() && completed.load() > 0,
           "concurrent active reads and rollback must preserve valid generation results");

    ASSERT(vj_l5_artifact_store_rollback(store, generations[0], &error),
           "final rollback must select the requested generation");
    const VjL5Artifact* active = vj_l5_artifact_store_acquire_active(store);
    VjL5ExecutionResult final_result{};
    ASSERT(active && vj_l5_execute(capability, active, &final_result) &&
               vj_is_int(final_result.value) && vj_as_int(final_result.value) == 10,
           "selected rollback generation must execute deterministically");
    vj_l5_execution_result_release(&final_result);
    vj_l5_artifact_store_release_active(active);
    vj_l5_artifact_store_destroy(store);
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M46
TEST(test_l5_concurrent_heap_result_ownership) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_memory_bytes = 8 * 1024 * 1024;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    const char* source = "func entry() -> any { return [1, 2, 3] }";
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_MODULE,
                                                   source, std::strlen(source), "entry", 5,
                                                   &error);
    ASSERT(capability && artifact, "concurrent heap-result fixture should compile");

    std::atomic<bool> failed{false};
    auto worker = [&]() {
        for (unsigned iteration = 0; iteration < 100 && !failed.load(); ++iteration) {
            VjL5ExecutionResult result{};
            if (!vj_l5_execute(capability, artifact, &result) || !result.owner) {
                failed.store(true);
                return;
            }
            vj_l5_execution_result_release(&result);
        }
    };
    std::thread first_worker(worker);
    std::thread second_worker(worker);
    first_worker.join();
    second_worker.join();
    ASSERT(!failed.load(),
           "concurrent heap results must retain and release realm-owned VM values safely");
    vj_l5_artifact_destroy(artifact);
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M47
TEST(test_l5_concurrent_compile_execute_destroy) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "concurrent compiler fixture should initialize");

    std::atomic<bool> failed{false};
    auto worker = [&]() {
        for (unsigned iteration = 0; iteration < 100 && !failed.load(); ++iteration) {
            const std::string source = std::to_string(40 + (iteration % 3)) + " + 2";
            VjL5Error local_error{};
            VjL5Artifact* artifact = vj_l5_compile_source(
                capability, VJ_L5_SOURCE_EXPRESSION, source.data(), source.size(),
                nullptr, 0, &local_error);
            if (!artifact) {
                failed.store(true);
                return;
            }
            VjL5ExecutionResult result{};
            const bool executed = vj_l5_execute(capability, artifact, &result);
            const bool valid = executed && vj_is_int(result.value) &&
                               vj_as_int(result.value) >= 42 &&
                               vj_as_int(result.value) <= 44;
            if (executed) vj_l5_execution_result_release(&result);
            vj_l5_artifact_destroy(artifact);
            if (!valid) {
                failed.store(true);
                return;
            }
        }
    };
    std::thread first_worker(worker);
    std::thread second_worker(worker);
    first_worker.join();
    second_worker.join();
    ASSERT(!failed.load(),
           "concurrent L5 compile, execute, and artifact destruction must remain safe");
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M23
TEST(test_l5_bounded_mutation_fuzz) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.max_source_bytes = 1024;
    policy.max_instructions = 10000;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "bounded mutation capability should be created");
    const char* seeds[] = {
        "1 + 2 * 3",
        "func entry() -> int { return 42 }",
        "[1, 2, 3]",
        "if true { return 1 }",
        "func entry(value: int) -> int { return value + 1 }",
        "struct Point { x: int }",
        "print(1)",
        "_io_print(1)",
        "import fs from \"std.fs\"",
        "func entry() -> int { return randomInt(1, 4) }",
    };
    uint32_t state = 0x6d5a56a1U;
    for (size_t iteration = 0; iteration < 512; ++iteration) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        std::string source = seeds[state % (sizeof(seeds) / sizeof(seeds[0]))];
        const size_t mutations = 1 + (state % 4);
        for (size_t mutation = 0; mutation < mutations && !source.empty(); ++mutation) {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            const size_t position = state % source.size();
            source[position] = static_cast<char>(32 + (state % 95));
        }
        const VjL5SourceMode mode = source.find("func ") == 0
            ? VJ_L5_SOURCE_MODULE
            : VJ_L5_SOURCE_EXPRESSION;
        const char* entry = mode == VJ_L5_SOURCE_MODULE ? "entry" : nullptr;
        const size_t entry_length = entry ? 5 : 0;
        VjL5Artifact* artifact = vj_l5_compile_source(
            capability, mode, source.data(), source.size(), entry, entry_length, &error);
        ASSERT(error.abi_version == VJ_L5_ABI_VERSION,
               "mutation validation must preserve the public error ABI");
        if (artifact) vj_l5_artifact_destroy(artifact);
    }
    vj_l5_capability_destroy(capability);
}

static std::string read_l5_fixture(const char* path) {
    std::FILE* file = std::fopen(path, "rb");
    if (!file) return {};
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return {};
    }
    const long size = std::ftell(file);
    if (size < 0 || std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return {};
    }
    std::string contents(static_cast<size_t>(size), '\0');
    const bool read_ok = contents.empty() ||
                         std::fread(contents.data(), 1, contents.size(), file) == contents.size();
    std::fclose(file);
    return read_ok ? contents : std::string{};
}

// L5 matrix ownership: L5-M37,L5-M38,L5-M39,L5-M59,L5-M60,L5-M61,L5-M62,L5-M63,L5-M68,L5-M70,L5-M73,L5-M74,L5-M75,L5-M76,L5-M77,L5-M78,L5-M79,L5-M80,L5-M81,L5-M82,L5-M85,L5-M92,L5-M94,L5-M95
TEST(test_l5_product_fixtures) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "product fixture capability should be created");

    const std::string eval_source = read_l5_fixture("tests/misc/testL5RuntimeEvalProduct.vj");
    VjL5Artifact* eval_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, eval_source.data(), eval_source.size(),
        "evaluateTenantRule", 18, &error);
    ASSERT(eval_artifact != nullptr, "server/plugin product fixture should compile");
    VjValue eval_args[2] = {vj_value_int(40), vj_value_int(42)};
    VjL5ExecutionResult eval_result{};
    ASSERT(vj_l5_execute_target_with_args(capability, eval_artifact,
                                          VJ_L5_TARGET_BYTECODE_VM, eval_args, 2,
                                          &eval_result) &&
               vj_is_bool(eval_result.value) && vj_as_bool(eval_result.value),
           "server/plugin product fixture should evaluate with host arguments");
    vj_l5_execution_result_release(&eval_result);
    VjL5ExecutionResult invalid_args_result{};
    ASSERT(!vj_l5_execute_target_with_args(capability, eval_artifact,
                                           VJ_L5_TARGET_BYTECODE_VM, nullptr, 1,
                                           &invalid_args_result) &&
               invalid_args_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "missing host arguments must fail closed");
    VjValue oversized_args[256]{};
    ASSERT(!vj_l5_execute_target_with_args(capability, eval_artifact,
                                           VJ_L5_TARGET_BYTECODE_VM, oversized_args, 256,
                                           &invalid_args_result) &&
               invalid_args_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "oversized host argument vectors must fail closed");
    VjValue forged_object{};
    forged_object.bits = QNAN | (static_cast<uint64_t>(VJ_TAG_OBJECT) << TAG_SHIFT) | 1U;
    ASSERT(!vj_l5_execute_target_with_args(capability, eval_artifact,
                                           VJ_L5_TARGET_BYTECODE_VM, &forged_object, 1,
                                           &invalid_args_result) &&
               invalid_args_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "cross-realm object pointers must fail closed");
    const std::string eval_rejected = read_l5_fixture("tests/misc/testL5RuntimeEvalRejected.vj");
    VjL5Artifact* rejected = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, eval_rejected.data(), eval_rejected.size(),
        "evaluateTenantRule", 18, &error);
    ASSERT(rejected == nullptr && error.code == VJ_L5_ERROR_FORBIDDEN_EFFECT,
           "product fixture must reject output effects before compilation");

    const std::string codegen_source = read_l5_fixture("tests/misc/testL5RuntimeCodegenProduct.vj");
    VjL5Artifact* codegen_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, codegen_source.data(), codegen_source.size(),
        "generatedTenantRule", 19, &error);
    ASSERT(codegen_artifact != nullptr, "codegen product fixture should compile to an artifact");
    VjL5ExecutionResult codegen_result{};
    ASSERT(vj_l5_execute(capability, codegen_artifact, &codegen_result) &&
               vj_is_int(codegen_result.value) && vj_as_int(codegen_result.value) == 42,
           "codegen product fixture should execute its stable entry point");
    vj_l5_execution_result_release(&codegen_result);
    VjL5ExecutionResult native_module_result{};
    ASSERT(!vj_l5_execute_target(capability, codegen_artifact, VJ_L5_TARGET_NATIVE,
                                 &native_module_result) &&
               native_module_result.code == VJ_L5_ERROR_POLICY_DENIED,
           "native target must require explicit native policy for module artifacts");
    VjL5Policy native_policy = vj_l5_default_policy();
    native_policy.evaluation_mode = VJ_L5_EVALUATION_ISOLATED;
    native_policy.allow_native = true;
    native_policy.max_memory_bytes = kNativeWorkerFixtureMemoryBytes;
    native_policy.max_wall_time_ms = 10000;
    VjL5Capability* native_capability = vj_l5_capability_create(&native_policy, &error);
    ASSERT(native_capability != nullptr, "native module capability should be created");
    VjL5ExecutionResult native_args_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, eval_artifact,
                                          VJ_L5_TARGET_NATIVE, eval_args, 2,
                                          &native_args_result) &&
               vj_is_bool(native_args_result.value) &&
               vj_as_bool(native_args_result.value),
           native_args_result.message[0]
               ? native_args_result.message
               : "native worker should preserve typed scalar arguments");
    vj_l5_execution_result_release(&native_args_result);
    VjValue mismatched_int_args[2] = {vj_value_bool(true), vj_value_int(42)};
    VjL5ExecutionResult mismatched_int_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, eval_artifact,
                                           VJ_L5_TARGET_NATIVE, mismatched_int_args, 2,
                                           &mismatched_int_result) &&
               mismatched_int_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "native worker must reject a bool supplied to an int parameter before spawning");
    vj_l5_execution_result_release(&mismatched_int_result);

    const char* native_float_source =
        "func floatRule(value: float) -> float { return value + 0.5 }";
    VjL5Artifact* native_float_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, native_float_source,
        std::strlen(native_float_source), "floatRule", 9, &error);
    ASSERT(native_float_artifact != nullptr, "native float module should compile");
    VjValue float_args[1] = {vj_value_double(1.25)};
    VjL5ExecutionResult native_float_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, native_float_artifact,
                                          VJ_L5_TARGET_NATIVE, float_args, 1,
                                          &native_float_result) &&
               vj_is_double(native_float_result.value) &&
               vj_as_double(native_float_result.value) > 1.749999 &&
               vj_as_double(native_float_result.value) < 1.750001,
           native_float_result.message[0]
               ? native_float_result.message
               : "native worker should preserve float scalar arguments");
    vj_l5_execution_result_release(&native_float_result);
    VjValue null_float_args[1] = {vj_value_null()};
    VjL5ExecutionResult null_float_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, native_float_artifact,
                                           VJ_L5_TARGET_NATIVE, null_float_args, 1,
                                           &null_float_result) &&
               null_float_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "native worker must reject null for a float parameter before spawning");
    vj_l5_execution_result_release(&null_float_result);
    vj_l5_artifact_destroy(native_float_artifact);

    const char* native_bool_source =
        "func boolRule(value: bool) -> bool { return value }";
    VjL5Artifact* native_bool_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, native_bool_source,
        std::strlen(native_bool_source), "boolRule", 8, &error);
    ASSERT(native_bool_artifact != nullptr, "native bool module should compile");
    VjValue bool_args[1] = {vj_value_bool(true)};
    VjL5ExecutionResult native_bool_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, native_bool_artifact,
                                          VJ_L5_TARGET_NATIVE, bool_args, 1,
                                          &native_bool_result) &&
               vj_is_bool(native_bool_result.value) &&
               vj_as_bool(native_bool_result.value),
           native_bool_result.message[0]
               ? native_bool_result.message
               : "native worker should preserve bool scalar arguments");
    vj_l5_execution_result_release(&native_bool_result);
    vj_l5_artifact_destroy(native_bool_artifact);
    VjL5ExecutionResult native_module_success{};
    ASSERT(vj_l5_execute_target(native_capability, codegen_artifact,
                                VJ_L5_TARGET_NATIVE, &native_module_success) &&
               vj_is_int(native_module_success.value) &&
               vj_as_int(native_module_success.value) == 42,
           native_module_success.message[0]
               ? native_module_success.message
               : "pure module artifact should execute in the isolated native worker");
    vj_l5_execution_result_release(&native_module_success);

#ifndef _WIN32
    const char* configured_worker = vj_platform_getenv("VJ_L5_NATIVE_WORKER_PATH");
    const std::string saved_worker = configured_worker ? configured_worker : "";
    ASSERT(chmod("tests/runtime/l5_malformed_scalar_worker.sh", 0755) == 0,
           "malformed worker fixture must be executable");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH",
                             "tests/runtime/l5_malformed_scalar_worker.sh"),
           "malformed worker test must install its worker path");
    VjL5ExecutionResult malformed_scalar_result{};
    ASSERT(!vj_l5_execute_target(native_capability, codegen_artifact,
                                 VJ_L5_TARGET_NATIVE, &malformed_scalar_result) &&
               malformed_scalar_result.code == VJ_L5_ERROR_RUNTIME &&
               malformed_scalar_result.owner == nullptr,
           "host must reject a forged NaN-box pointer in the native result wire");
    vj_l5_execution_result_release(&malformed_scalar_result);
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "malformed worker test must restore the worker path");

    ASSERT(chmod("tests/runtime/l5_malformed_usage_worker.sh", 0755) == 0,
           "malformed usage worker fixture must be executable");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH",
                             "tests/runtime/l5_malformed_usage_worker.sh"),
           "malformed usage worker test must install its worker path");
    VjL5ExecutionResult malformed_usage_result{};
    ASSERT(!vj_l5_execute_target(native_capability, codegen_artifact,
                                 VJ_L5_TARGET_NATIVE, &malformed_usage_result) &&
               malformed_usage_result.code == VJ_L5_ERROR_RUNTIME &&
               malformed_usage_result.owner == nullptr,
           "host must reject a worker result with an impossible instruction counter");
    vj_l5_execution_result_release(&malformed_usage_result);
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "malformed usage worker test must restore the worker path");

    VjL5Policy protocol_policy = native_policy;
    protocol_policy.max_wall_time_ms = 10000;
    VjL5Capability* protocol_capability =
        vj_l5_capability_create(&protocol_policy, &error);
    ASSERT(protocol_capability != nullptr,
           "cooperative cancellation protocol capability should be created");
    ASSERT(chmod("tests/runtime/l5_cooperative_cancel_worker.sh", 0755) == 0,
           "cooperative worker fixture must be executable");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH",
                             "tests/runtime/l5_cooperative_cancel_worker.sh"),
           "cooperative worker test must install its worker path");
    VjL5ExecutionResult protocol_result{};
    std::thread protocol_thread([&]() {
        const bool executed = vj_l5_execute_target(
            protocol_capability, codegen_artifact, VJ_L5_TARGET_NATIVE, &protocol_result);
        ASSERT(!executed, "cooperatively cancelled worker must not publish a result");
    });
    bool worker_started = false;
    for (int attempt = 0; attempt < 500; ++attempt) {
        std::string marker = "tests/runtime/l5_cooperative_cancel_worker.started";
        std::FILE* marker_file = std::fopen(marker.c_str(), "rb");
        if (marker_file) {
            std::fclose(marker_file);
            worker_started = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ASSERT(worker_started, "cooperative worker fixture must reach the worker phase");
    vj_l5_capability_revoke(protocol_capability);
    protocol_thread.join();
    ASSERT(protocol_result.code == VJ_L5_ERROR_CAPABILITY_REVOKED &&
               protocol_result.owner == nullptr &&
               std::strstr(protocol_result.message, "cooperative") != nullptr,
           protocol_result.message[0] ? protocol_result.message
                                      : "worker cancellation must use the cooperative protocol");
    vj_l5_execution_result_release(&protocol_result);
    vj_l5_capability_destroy(protocol_capability);
    std::remove("tests/runtime/l5_cooperative_cancel_worker.started");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "cooperative worker test must restore the worker path");
#else
    const char* malformed_worker = vj_platform_getenv("VJ_L5_MALFORMED_WORKER_PATH");
    const char* configured_worker = vj_platform_getenv("VJ_L5_NATIVE_WORKER_PATH");
    const std::string saved_worker = configured_worker ? configured_worker : "";
    ASSERT(malformed_worker && malformed_worker[0] != '\0',
           "Windows malformed worker fixture must be installed by the build");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", malformed_worker),
           "Windows malformed worker test must install its worker path");
    ASSERT(vj_platform_setenv("VJ_L5_MALFORMED_WORKER_MODE", "scalar"),
           "Windows malformed scalar worker mode must be configured");
    VjL5ExecutionResult malformed_scalar_result{};
    ASSERT(!vj_l5_execute_target(native_capability, codegen_artifact,
                                 VJ_L5_TARGET_NATIVE, &malformed_scalar_result) &&
               malformed_scalar_result.code == VJ_L5_ERROR_RUNTIME &&
               malformed_scalar_result.owner == nullptr,
           "Windows host must reject a forged NaN-box pointer in the result wire");
    vj_l5_execution_result_release(&malformed_scalar_result);
    ASSERT(vj_platform_setenv("VJ_L5_MALFORMED_WORKER_MODE", "usage"),
           "Windows malformed usage worker mode must be configured");
    VjL5ExecutionResult malformed_usage_result{};
    ASSERT(!vj_l5_execute_target(native_capability, codegen_artifact,
                                 VJ_L5_TARGET_NATIVE, &malformed_usage_result) &&
               malformed_usage_result.code == VJ_L5_ERROR_RUNTIME &&
               malformed_usage_result.owner == nullptr,
           "Windows host must reject an impossible instruction counter");
    vj_l5_execution_result_release(&malformed_usage_result);
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "Windows malformed worker test must restore the worker path");
    const char* cooperative_worker = vj_platform_getenv("VJ_L5_COOPERATIVE_WORKER_PATH");
    ASSERT(cooperative_worker && cooperative_worker[0] != '\0',
           "Windows cooperative worker fixture must be installed by the build");
    VjL5Policy protocol_policy = native_policy;
    protocol_policy.max_wall_time_ms = 10000;
    VjL5Capability* protocol_capability =
        vj_l5_capability_create(&protocol_policy, &error);
    ASSERT(protocol_capability != nullptr,
           "Windows cooperative cancellation capability should be created");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", cooperative_worker),
           "Windows cooperative worker test must install its worker path");
    VjL5ExecutionResult protocol_result{};
    std::thread protocol_thread([&]() {
        const bool executed = vj_l5_execute_target(
            protocol_capability, codegen_artifact, VJ_L5_TARGET_NATIVE, &protocol_result);
        ASSERT(!executed, "Windows cooperatively cancelled worker must not publish a result");
    });
    bool worker_started = false;
    for (int attempt = 0; attempt < 500; ++attempt) {
        std::FILE* marker_file =
            std::fopen("tests/runtime/l5_cooperative_cancel_worker.started", "rb");
        if (marker_file) {
            std::fclose(marker_file);
            worker_started = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ASSERT(worker_started, "Windows cooperative worker fixture must reach the worker phase");
    vj_l5_capability_revoke(protocol_capability);
    protocol_thread.join();
    ASSERT(protocol_result.code == VJ_L5_ERROR_CAPABILITY_REVOKED &&
               protocol_result.owner == nullptr &&
               std::strstr(protocol_result.message, "cooperative") != nullptr,
           protocol_result.message[0] ? protocol_result.message
                                      : "Windows worker cancellation must use the cooperative protocol");
    vj_l5_execution_result_release(&protocol_result);
    vj_l5_capability_destroy(protocol_capability);
    std::remove("tests/runtime/l5_cooperative_cancel_worker.started");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "Windows cooperative worker test must restore the worker path");
#endif

    VjL5Policy native_cancel_policy = native_policy;
    native_cancel_policy.max_source_bytes = 512 * 1024;
    native_cancel_policy.max_wall_time_ms = 5000;
    VjL5Capability* native_cancel_capability =
        vj_l5_capability_create(&native_cancel_policy, &error);
    ASSERT(native_cancel_capability != nullptr,
           "native cancellation capability should be created");
    std::string native_cancel_source =
        "func cancellationRule(value: int) -> [int] { return [";
    for (int index = 0; index < 4000; ++index) {
        if (index != 0) native_cancel_source += ",";
        native_cancel_source += "value";
    }
    native_cancel_source += "] }";
    VjL5Artifact* native_cancel_artifact = vj_l5_compile_source(
        native_cancel_capability, VJ_L5_SOURCE_MODULE, native_cancel_source.data(),
        native_cancel_source.size(), "cancellationRule", 16, &error);
    ASSERT(native_cancel_artifact != nullptr,
           error.message[0] ? error.message : "native cancellation fixture should compile");
    VjValue native_cancel_args[1] = {vj_value_int(7)};
    VjL5ExecutionResult native_cancel_result{};
    std::thread native_cancel_thread([&]() {
        const bool executed = vj_l5_execute_target_with_args(
            native_cancel_capability, native_cancel_artifact, VJ_L5_TARGET_NATIVE,
            native_cancel_args, 1, &native_cancel_result);
        ASSERT(!executed, "revoked native worker must not publish a result");
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    vj_l5_capability_destroy(native_cancel_capability);
    native_cancel_thread.join();
    ASSERT(native_cancel_result.code == VJ_L5_ERROR_CAPABILITY_REVOKED &&
               native_cancel_result.owner == nullptr,
           native_cancel_result.message[0]
               ? native_cancel_result.message
               : "native worker cancellation must map to capability revocation");
    vj_l5_execution_result_release(&native_cancel_result);
    vj_l5_artifact_destroy(native_cancel_artifact);

    const char* helper_source =
        "func addOne(value: int) -> int { return value + 1 } "
        "func helperRule(value: int) -> int { return addOne(value) }";
    VjL5Artifact* helper_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, helper_source,
        std::strlen(helper_source), "helperRule", 10, &error);
    ASSERT(helper_artifact != nullptr, "acyclic helper module should compile");
    VjValue helper_args[1] = {vj_value_int(41)};
    VjL5ExecutionResult helper_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, helper_artifact,
                                          VJ_L5_TARGET_NATIVE, helper_args, 1,
                                          &helper_result) &&
               vj_is_int(helper_result.value) && vj_as_int(helper_result.value) == 42,
           helper_result.message[0]
               ? helper_result.message
               : "acyclic direct helper calls should remain in the native lane");
    vj_l5_execution_result_release(&helper_result);
    vj_l5_artifact_destroy(helper_artifact);

    const char* heap_return_source =
        "func stringRule() -> string { return \"worker-owned\" }";
    VjL5Artifact* heap_return_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, heap_return_source,
        std::strlen(heap_return_source), "stringRule", 10, &error);
    ASSERT(heap_return_artifact != nullptr, "heap-return module should compile in VM mode");
    VjL5ExecutionResult heap_native_result{};
    const bool heap_native_ok = vj_l5_execute_target(native_capability, heap_return_artifact,
                                                     VJ_L5_TARGET_NATIVE, &heap_native_result);
    ASSERT(heap_native_ok &&
               vj_is_string(heap_native_result.value) &&
               vj_as_string(heap_native_result.value)->length == 12 &&
               std::memcmp(vj_as_string(heap_native_result.value)->chars,
                           "worker-owned", 12) == 0,
           heap_native_result.message[0]
               ? heap_native_result.message
               : "native worker must round-trip a length-delimited string result");
    vj_l5_execution_result_release(&heap_native_result);
    vj_l5_artifact_destroy(heap_return_artifact);

    const char* string_echo_source =
        "func echoRule(value: string) -> string { return value }";
    VjL5Artifact* string_echo_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, string_echo_source,
        std::strlen(string_echo_source), "echoRule", 8, &error);
    ASSERT(string_echo_artifact != nullptr,
           error.message[0] ? error.message : "string argument module should compile in VM mode");
    VjString* string_input = vj_string_new("host-wire", 9);
    ASSERT(string_input != nullptr, "string argument fixture should allocate");
    VjValue string_args[1] = {vj_value_string(string_input)};
    VjL5ExecutionResult string_echo_result{};
    const bool string_echo_ok = vj_l5_execute_target_with_args(
        native_capability, string_echo_artifact, VJ_L5_TARGET_NATIVE,
        string_args, 1, &string_echo_result);
    ASSERT(string_echo_ok && vj_is_string(string_echo_result.value) &&
               vj_as_string(string_echo_result.value)->length == 9 &&
               std::memcmp(vj_as_string(string_echo_result.value)->chars,
                           "host-wire", 9) == 0,
           string_echo_result.message[0]
               ? string_echo_result.message
               : "native worker must round-trip a length-delimited string argument");
    vj_l5_execution_result_release(&string_echo_result);
    vj_l5_artifact_destroy(string_echo_artifact);

    const char* recursive_source =
        "func recursiveRule(value: int) -> int { return recursiveRule(value) }";
    VjL5Artifact* recursive_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, recursive_source,
        std::strlen(recursive_source), "recursiveRule", 13, &error);
    ASSERT(recursive_artifact != nullptr, "recursive module should remain executable in VM mode");
    VjL5ExecutionResult recursive_native_result{};
    ASSERT(!vj_l5_execute_target(native_capability, recursive_artifact,
                                 VJ_L5_TARGET_NATIVE, &recursive_native_result) &&
               recursive_native_result.code == VJ_L5_ERROR_POLICY_DENIED,
           "native worker must reject recursive call graphs before spawning");
    vj_l5_execution_result_release(&recursive_native_result);
    vj_l5_artifact_destroy(recursive_artifact);

    const char* array_source =
        "func arrayRule(value: [int]) -> [int] { return value }";
    VjL5Artifact* array_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, array_source,
        std::strlen(array_source), "arrayRule", 9, &error);
    ASSERT(array_artifact != nullptr,
           error.message[0] ? error.message : "array native module should compile");
    VjArray* array_input = vj_array_new(3);
    ASSERT(array_input != nullptr, "array native fixture should allocate input");
    vj_array_push(array_input, vj_value_int(7));
    vj_array_push(array_input, vj_value_int(11));
    vj_array_push(array_input, vj_value_int(13));
    VjValue array_args[1] = {vj_value_array(array_input)};
    VjL5ExecutionResult array_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, array_artifact,
                                          VJ_L5_TARGET_NATIVE, array_args, 1,
                                          &array_result) &&
               vj_is_array(array_result.value) &&
               vj_as_array(array_result.value)->count == 3 &&
               vj_as_int(vj_array_get(vj_as_array(array_result.value), 0)) == 7 &&
               vj_as_int(vj_array_get(vj_as_array(array_result.value), 2)) == 13,
           array_result.message[0] ? array_result.message
                                   : "native worker must round-trip a bounded scalar array");
    vj_l5_execution_result_release(&array_result);

    VjArray* mismatched_array_input = vj_array_new(1);
    ASSERT(mismatched_array_input != nullptr,
           "typed array mismatch fixture should allocate input");
    vj_array_push(mismatched_array_input,
                  vj_value_string(vj_string_new("wrong", 5)));
    VjValue mismatched_array_args[1] = {vj_value_array(mismatched_array_input)};
    VjL5ExecutionResult mismatched_array_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, array_artifact,
                                           VJ_L5_TARGET_NATIVE, mismatched_array_args, 1,
                                           &mismatched_array_result) &&
               mismatched_array_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "native worker must reject an element that violates a typed array ABI");
    vj_l5_execution_result_release(&mismatched_array_result);
    vj_l5_artifact_destroy(array_artifact);

    const char* nested_array_source =
        "func nestedArrayRule(value: [[int]]) -> [[int]] { return value }";
    VjL5Artifact* nested_array_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, nested_array_source,
        std::strlen(nested_array_source), "nestedArrayRule", 15, &error);
    ASSERT(nested_array_artifact != nullptr,
           error.message[0] ? error.message : "nested array native module should compile");
    VjArray* nested_first = vj_array_new(2);
    VjArray* nested_second = vj_array_new(1);
    VjArray* nested_input = vj_array_new(2);
    ASSERT(nested_first && nested_second && nested_input,
           "nested array native fixture should allocate its graph");
    vj_array_push(nested_first, vj_value_int(17));
    vj_array_push(nested_first, vj_value_int(19));
    vj_array_push(nested_second, vj_value_int(23));
    vj_array_push(nested_input, vj_value_array(nested_first));
    vj_array_push(nested_input, vj_value_array(nested_second));
    VjValue nested_args[1] = {vj_value_array(nested_input)};
    VjL5ExecutionResult nested_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, nested_array_artifact,
                                          VJ_L5_TARGET_NATIVE, nested_args, 1,
                                          &nested_result) && vj_is_array(nested_result.value) &&
               vj_as_array(nested_result.value)->count == 2 &&
               vj_is_array(vj_array_get(vj_as_array(nested_result.value), 0)) &&
               vj_as_int(vj_array_get(
                   vj_as_array(vj_array_get(vj_as_array(nested_result.value), 0)), 1)) == 19,
           nested_result.message[0] ? nested_result.message
                                    : "native worker must round-trip bounded nested arrays");
    vj_l5_execution_result_release(&nested_result);
    vj_l5_artifact_destroy(nested_array_artifact);

    const char* object_source =
        "func objectRule(value: any) -> any { return value }";
    VjL5Artifact* object_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, object_source,
        std::strlen(object_source), "objectRule", 10, &error);
    ASSERT(object_artifact != nullptr,
           error.message[0] ? error.message : "object native module should compile");
    VjObject* nested_object_input = vj_object_new(8, 1);
    ASSERT(nested_object_input != nullptr, "nested object native fixture should allocate input");
    vj_object_set_field_name(nested_object_input, 0, vj_string_new("leaf", 4));
    nested_object_input->fields[0] = vj_value_int(47);
    VjObject* object_input = vj_object_new(7, 3);
    ASSERT(object_input != nullptr, "object native fixture should allocate input");
    vj_object_set_field_name(object_input, 0, vj_string_new("first", 5));
    vj_object_set_field_name(object_input, 1, vj_string_new("second", 6));
    vj_object_set_field_name(object_input, 2, vj_string_new("nested", 6));
    object_input->fields[0] = vj_value_int(31);
    object_input->fields[1] = vj_value_string(vj_string_new("object-wire", 11));
    object_input->fields[2] = vj_value_object(nested_object_input);
    VjValue object_args[1] = {vj_value_object(object_input)};
    VjL5ExecutionResult object_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, object_artifact,
                                          VJ_L5_TARGET_NATIVE, object_args, 1,
                                          &object_result) && vj_is_object(object_result.value) &&
               vj_as_object(object_result.value)->field_count == 3 &&
               vj_as_int(vj_as_object(object_result.value)->fields[0]) == 31 &&
               vj_is_string(vj_as_object(object_result.value)->fields[1]) &&
               vj_as_string(vj_as_object(object_result.value)->fields[1])->length == 11 &&
               vj_is_object(vj_as_object(object_result.value)->fields[2]) &&
               vj_as_object(vj_as_object(object_result.value)->fields[2])->field_count == 1 &&
               vj_as_int(vj_as_object(vj_as_object(object_result.value)->fields[2])->fields[0]) == 47,
           object_result.message[0] ? object_result.message
                                    : "native worker must round-trip a bounded dynamic object");
    vj_l5_execution_result_release(&object_result);

    VjValue forged_function = vj_value_function(reinterpret_cast<VjFunction*>(1));
    VjL5ExecutionResult forged_function_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, object_artifact,
                                            VJ_L5_TARGET_NATIVE, &forged_function, 1,
                                            &forged_function_result) &&
               forged_function_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "native worker must reject function values before wire serialization");
    vj_l5_execution_result_release(&forged_function_result);
    const uintptr_t forged_heap_address = static_cast<uintptr_t>(0x1000);
    VjValue forged_string = vj_value_string(reinterpret_cast<VjString*>(forged_heap_address));
    VjValue forged_array = vj_value_array(reinterpret_cast<VjArray*>(forged_heap_address));
    VjValue forged_object_value = vj_value_object(reinterpret_cast<VjObject*>(forged_heap_address));
    for (VjValue forged_value : {forged_string, forged_array, forged_object_value}) {
        VjL5ExecutionResult forged_heap_result{};
        ASSERT(!vj_l5_execute_target_with_args(native_capability, object_artifact,
                                                VJ_L5_TARGET_NATIVE, &forged_value, 1,
                                                &forged_heap_result) &&
                   forged_heap_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
               "native worker must reject an unregistered heap pointer before wire serialization");
        vj_l5_execution_result_release(&forged_heap_result);
    }

    VjMap* unsupported_map = vj_map_new();
    ASSERT(unsupported_map != nullptr, "native map rejection fixture should allocate");
    vj_map_set(unsupported_map, vj_value_string(vj_string_new("key", 3)),
               vj_value_int(7));
    VjValue map_value = vj_value_obj(reinterpret_cast<VjObj*>(unsupported_map));
    VjL5ExecutionResult map_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, object_artifact,
                                           VJ_L5_TARGET_NATIVE, &map_value, 1,
                                           &map_result) &&
               map_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "native worker must reject opaque map values before wire serialization");
    vj_l5_execution_result_release(&map_result);
    vj_map_free(unsupported_map);

    VjObject* interface_data = vj_object_new(0, 0);
    VjInterface* unsupported_interface = vj_interface_new(interface_data, nullptr, 1);
    ASSERT(unsupported_interface != nullptr,
           "native interface rejection fixture should allocate");
    VjValue interface_value = vj_value_obj(reinterpret_cast<VjObj*>(unsupported_interface));
    VjL5ExecutionResult interface_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, object_artifact,
                                           VJ_L5_TARGET_NATIVE, &interface_value, 1,
                                           &interface_result) &&
               interface_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "native worker must reject interface values before wire serialization");
    vj_l5_execution_result_release(&interface_result);
    vj_l5_artifact_destroy(object_artifact);

    const char* object_array_source =
        "func objectArrayRule(value: any) -> any { return value }";
    VjL5Artifact* object_array_artifact = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, object_array_source,
        std::strlen(object_array_source), "objectArrayRule", 15, &error);
    ASSERT(object_array_artifact != nullptr,
           error.message[0] ? error.message : "object array boundary fixture should compile");
    VjObject* array_object = vj_object_new(9, 1);
    VjArray* object_array_input = vj_array_new(1);
    ASSERT(array_object && object_array_input,
           "object array boundary fixture should allocate its graph");
    vj_object_set_field_name(array_object, 0, vj_string_new("value", 5));
    array_object->fields[0] = vj_value_int(53);
    vj_array_push(object_array_input, vj_value_object(array_object));
    VjValue object_array_args[1] = {vj_value_array(object_array_input)};
    VjL5ExecutionResult object_array_result{};
    ASSERT(vj_l5_execute_target_with_args(native_capability, object_array_artifact,
                                          VJ_L5_TARGET_NATIVE, object_array_args, 1,
                                          &object_array_result) &&
               vj_is_array(object_array_result.value) &&
               vj_as_array(object_array_result.value)->count == 1 &&
               vj_is_object(vj_array_get(vj_as_array(object_array_result.value), 0)) &&
               vj_as_int(vj_as_object(vj_array_get(
                   vj_as_array(object_array_result.value), 0))->fields[0]) == 53,
           object_array_result.message[0]
               ? object_array_result.message
               : "native worker must round-trip object graphs inside arrays");
    vj_l5_execution_result_release(&object_array_result);
    vj_l5_artifact_destroy(object_array_artifact);

    vj_l5_capability_destroy(native_capability);
    vj_l5_artifact_destroy(eval_artifact);
    vj_l5_artifact_destroy(codegen_artifact);

    const std::string codegen_rejected = read_l5_fixture("tests/misc/testL5RuntimeCodegenRejected.vj");
    VjL5Artifact* rejected_codegen = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_MODULE, codegen_rejected.data(), codegen_rejected.size(),
        "generatedTenantRule", 19, &error);
    ASSERT(rejected_codegen == nullptr && error.code == VJ_L5_ERROR_FORBIDDEN_EFFECT,
           "codegen product fixture must reject implicit filesystem imports");
    vj_l5_capability_destroy(capability);
}

// L5 matrix ownership: L5-M83,L5-M84,L5-M86,L5-M87,L5-M88,L5-M89,L5-M90,L5-M93,L5-M96
TEST(test_l5_vm_native_parity) {
    VjL5Error error{};
    VjL5Policy vm_policy = vj_l5_default_policy();
    VjL5Capability* vm_capability = vj_l5_capability_create(&vm_policy, &error);
    VjL5Policy native_policy = vm_policy;
    native_policy.evaluation_mode = VJ_L5_EVALUATION_ISOLATED;
    native_policy.allow_native = true;
    native_policy.max_wall_time_ms = 10000;
    native_policy.max_memory_bytes = kNativeWorkerFixtureMemoryBytes;
    VjL5Capability* native_capability = vj_l5_capability_create(&native_policy, &error);
    ASSERT(vm_capability && native_capability,
           "VM/native parity capabilities must be created");

    const char* scalar_source =
        "func parityScalar(value: int) -> int { return value * 2 + 1 }";
    VjL5Artifact* scalar_artifact = vj_l5_compile_source(
        vm_capability, VJ_L5_SOURCE_MODULE, scalar_source, std::strlen(scalar_source),
        "parityScalar", 12, &error);
    ASSERT(scalar_artifact != nullptr,
           error.message[0] ? error.message : "L5 scalar parity artifact should compile");
    VjValue scalar_args[1] = {vj_value_int(20)};
    VjL5ExecutionResult vm_scalar{};
    VjL5ExecutionResult native_scalar{};
    ASSERT(vj_l5_execute_target_with_args(vm_capability, scalar_artifact,
                                          VJ_L5_TARGET_BYTECODE_VM, scalar_args, 1,
                                          &vm_scalar),
           "L5 VM scalar parity execution should succeed");
    ASSERT(vj_l5_execute_target_with_args(native_capability, scalar_artifact,
                                          VJ_L5_TARGET_NATIVE, scalar_args, 1,
                                          &native_scalar),
           native_scalar.message[0] ? native_scalar.message
                                    : "L5 native scalar parity execution should succeed");
    ASSERT(vj_is_int(vm_scalar.value) && vj_is_int(native_scalar.value) &&
               vj_as_int(vm_scalar.value) == vj_as_int(native_scalar.value) &&
               vj_as_int(vm_scalar.value) == 41,
           "L5 VM/native scalar results must be identical");
    vj_l5_execution_result_release(&vm_scalar);
    vj_l5_execution_result_release(&native_scalar);
    vj_l5_artifact_destroy(scalar_artifact);

    const char* aggregate_source =
        "func parityAggregate(value: int) -> [int] { return [value, value + 1] }";
    VjL5Artifact* aggregate_artifact = vj_l5_compile_source(
        vm_capability, VJ_L5_SOURCE_MODULE, aggregate_source, std::strlen(aggregate_source),
        "parityAggregate", 15, &error);
    ASSERT(aggregate_artifact != nullptr,
           error.message[0] ? error.message : "L5 aggregate parity artifact should compile");
    VjL5ExecutionResult vm_aggregate{};
    VjL5ExecutionResult native_aggregate{};
    ASSERT(vj_l5_execute_target_with_args(vm_capability, aggregate_artifact,
                                          VJ_L5_TARGET_BYTECODE_VM, scalar_args, 1,
                                          &vm_aggregate),
           "L5 VM aggregate parity execution should succeed");
    ASSERT(vj_l5_execute_target_with_args(native_capability, aggregate_artifact,
                                          VJ_L5_TARGET_NATIVE, scalar_args, 1,
                                          &native_aggregate),
           native_aggregate.message[0] ? native_aggregate.message
                                        : "L5 native aggregate parity execution should succeed");
    const VjArray* vm_array = vj_is_array(vm_aggregate.value)
        ? vj_as_array(vm_aggregate.value) : nullptr;
    const VjArray* native_array = vj_is_array(native_aggregate.value)
        ? vj_as_array(native_aggregate.value) : nullptr;
    ASSERT(vm_array && native_array && vm_array->count == 2 &&
               native_array->count == vm_array->count &&
               vj_is_int(vj_array_get(const_cast<VjArray*>(vm_array), 0)) &&
               vj_is_int(vj_array_get(const_cast<VjArray*>(native_array), 0)) &&
               vj_as_int(vj_array_get(const_cast<VjArray*>(vm_array), 0)) ==
                   vj_as_int(vj_array_get(const_cast<VjArray*>(native_array), 0)) &&
               vj_as_int(vj_array_get(const_cast<VjArray*>(vm_array), 1)) ==
                   vj_as_int(vj_array_get(const_cast<VjArray*>(native_array), 1)),
           "L5 VM/native aggregate results must preserve shape and values");
    vj_l5_execution_result_release(&vm_aggregate);
    vj_l5_execution_result_release(&native_aggregate);
    vj_l5_artifact_destroy(aggregate_artifact);

    const char* string_source =
        "func parityString(value: string) -> string { return value }";
    VjL5Artifact* string_artifact = vj_l5_compile_source(
        vm_capability, VJ_L5_SOURCE_MODULE, string_source, std::strlen(string_source),
        "parityString", 12, &error);
    ASSERT(string_artifact != nullptr,
           error.message[0] ? error.message : "L5 string parity artifact should compile");
    VjString* parity_input_string = vj_string_new("parity", 6);
    ASSERT(parity_input_string != nullptr, "L5 string parity input should allocate");
    VjValue string_args[1] = {vj_value_string(parity_input_string)};
    VjL5ExecutionResult vm_string{};
    VjL5ExecutionResult native_string{};
    ASSERT(vj_l5_execute_target_with_args(vm_capability, string_artifact,
                                          VJ_L5_TARGET_BYTECODE_VM, string_args, 1,
                                          &vm_string) &&
               vj_l5_execute_target_with_args(native_capability, string_artifact,
                                               VJ_L5_TARGET_NATIVE, string_args, 1,
                                               &native_string),
           native_string.message[0] ? native_string.message
                                    : "L5 VM/native string parity execution should succeed");
    ASSERT(vj_is_string(vm_string.value) && vj_is_string(native_string.value) &&
               vj_as_string(vm_string.value)->length == 6 &&
               vj_as_string(native_string.value)->length == 6 &&
               std::memcmp(vj_as_string(vm_string.value)->chars, "parity", 6) == 0 &&
               std::memcmp(vj_as_string(native_string.value)->chars, "parity", 6) == 0,
           "L5 VM/native string results must preserve value and length");
    vj_l5_execution_result_release(&vm_string);
    vj_l5_execution_result_release(&native_string);
    vj_l5_artifact_destroy(string_artifact);

    const char* object_source =
        "func parityObject(value: any) -> any { return value }";
    VjL5Artifact* object_artifact = vj_l5_compile_source(
        vm_capability, VJ_L5_SOURCE_MODULE, object_source, std::strlen(object_source),
        "parityObject", 12, &error);
    ASSERT(object_artifact != nullptr,
           error.message[0] ? error.message : "L5 object parity artifact should compile");
    VjObject* parity_object = vj_object_new(8, 2);
    ASSERT(parity_object != nullptr, "L5 object parity input should allocate");
    vj_object_set_field_name(parity_object, 0, vj_string_new("count", 5));
    vj_object_set_field_name(parity_object, 1, vj_string_new("label", 5));
    parity_object->fields[0] = vj_value_int(23);
    parity_object->fields[1] = vj_value_string(vj_string_new("same", 4));
    VjValue object_args[1] = {vj_value_object(parity_object)};
    VjL5ExecutionResult vm_object{};
    VjL5ExecutionResult native_object{};
    ASSERT(vj_l5_execute_target_with_args(vm_capability, object_artifact,
                                          VJ_L5_TARGET_BYTECODE_VM, object_args, 1,
                                          &vm_object) &&
               vj_l5_execute_target_with_args(native_capability, object_artifact,
                                               VJ_L5_TARGET_NATIVE, object_args, 1,
                                               &native_object),
           native_object.message[0] ? native_object.message
                                    : "L5 VM/native object parity execution should succeed");
    const VjObject* vm_object_value = vj_is_object(vm_object.value)
        ? vj_as_object(vm_object.value) : nullptr;
    const VjObject* native_object_value = vj_is_object(native_object.value)
        ? vj_as_object(native_object.value) : nullptr;
    ASSERT(vm_object_value && native_object_value &&
               vm_object_value->field_count == 2 &&
               native_object_value->field_count == vm_object_value->field_count &&
               vj_is_int(vm_object_value->fields[0]) &&
               vj_is_int(native_object_value->fields[0]) &&
               vj_as_int(vm_object_value->fields[0]) == 23 &&
               vj_as_int(native_object_value->fields[0]) == 23 &&
               vj_is_string(vm_object_value->fields[1]) &&
               vj_is_string(native_object_value->fields[1]) &&
               std::memcmp(vj_as_string(vm_object_value->fields[1])->chars, "same", 4) == 0 &&
               std::memcmp(vj_as_string(native_object_value->fields[1])->chars, "same", 4) == 0,
           "L5 VM/native object results must preserve fields and values");
    vj_l5_execution_result_release(&vm_object);
    vj_l5_execution_result_release(&native_object);
    vj_l5_artifact_destroy(object_artifact);

    const char* nested_source =
        "func parityNested(value: [[int]]) -> [[int]] { return value }";
    VjL5Artifact* nested_artifact = vj_l5_compile_source(
        vm_capability, VJ_L5_SOURCE_MODULE, nested_source, std::strlen(nested_source),
        "parityNested", 12, &error);
    ASSERT(nested_artifact != nullptr,
           error.message[0] ? error.message : "L5 nested parity artifact should compile");
    VjArray* nested_left = vj_array_new(2);
    VjArray* nested_right = vj_array_new(1);
    VjArray* nested_value = vj_array_new(2);
    ASSERT(nested_left && nested_right && nested_value,
           "L5 nested parity input should allocate");
    vj_array_push(nested_left, vj_value_int(5));
    vj_array_push(nested_left, vj_value_int(8));
    vj_array_push(nested_right, vj_value_int(13));
    vj_array_push(nested_value, vj_value_array(nested_left));
    vj_array_push(nested_value, vj_value_array(nested_right));
    VjValue nested_args[1] = {vj_value_array(nested_value)};
    VjL5ExecutionResult vm_nested{};
    VjL5ExecutionResult native_nested{};
    ASSERT(vj_l5_execute_target_with_args(vm_capability, nested_artifact,
                                          VJ_L5_TARGET_BYTECODE_VM, nested_args, 1,
                                          &vm_nested) &&
               vj_l5_execute_target_with_args(native_capability, nested_artifact,
                                               VJ_L5_TARGET_NATIVE, nested_args, 1,
                                               &native_nested),
           native_nested.message[0] ? native_nested.message
                                    : "L5 VM/native nested parity execution should succeed");
    const VjArray* vm_nested_value = vj_is_array(vm_nested.value)
        ? vj_as_array(vm_nested.value) : nullptr;
    const VjArray* native_nested_value = vj_is_array(native_nested.value)
        ? vj_as_array(native_nested.value) : nullptr;
    ASSERT(vm_nested_value && native_nested_value && vm_nested_value->count == 2 &&
               native_nested_value->count == vm_nested_value->count &&
               vj_is_array(vj_array_get(const_cast<VjArray*>(vm_nested_value), 0)) &&
               vj_is_array(vj_array_get(const_cast<VjArray*>(native_nested_value), 0)) &&
               vj_as_int(vj_array_get(
                   vj_as_array(vj_array_get(const_cast<VjArray*>(vm_nested_value), 0)), 1)) ==
                   vj_as_int(vj_array_get(
                   vj_as_array(vj_array_get(const_cast<VjArray*>(native_nested_value), 0)), 1)) &&
               vj_as_int(vj_array_get(
                   vj_as_array(vj_array_get(const_cast<VjArray*>(vm_nested_value), 1)), 0)) ==
                   vj_as_int(vj_array_get(
                   vj_as_array(vj_array_get(const_cast<VjArray*>(native_nested_value), 1)), 0)),
           "L5 VM/native nested results must preserve aggregate shape and values");
    vj_l5_execution_result_release(&vm_nested);
    vj_l5_execution_result_release(&native_nested);
    vj_l5_artifact_destroy(nested_artifact);

    const char* struct_source =
        "struct ParityPoint { x: int, label: string }\n"
        "func parityStruct(value: ParityPoint) -> ParityPoint { return value }";
    VjL5Artifact* struct_artifact = vj_l5_compile_source(
        vm_capability, VJ_L5_SOURCE_MODULE, struct_source, std::strlen(struct_source),
        "parityStruct", 12, &error);
    ASSERT(struct_artifact != nullptr,
           error.message[0] ? error.message : "L5 typed struct parity artifact should compile");
    const char* factory_source =
        "struct ParityPoint { x: int, label: string }\n"
        "func makeParityPoint() -> ParityPoint { "
        "return ParityPoint { x: 29, label: \"typed\" } }";
    VjL5Artifact* factory_artifact = vj_l5_compile_source(
        vm_capability, VJ_L5_SOURCE_MODULE, factory_source, std::strlen(factory_source),
        "makeParityPoint", 15, &error);
    ASSERT(factory_artifact != nullptr,
           error.message[0] ? error.message : "L5 typed struct factory should compile");
    VjL5ExecutionResult factory_result{};
    ASSERT(vj_l5_execute_target(vm_capability, factory_artifact,
                                VJ_L5_TARGET_BYTECODE_VM, &factory_result) &&
               vj_is_object(factory_result.value),
           "L5 typed struct factory should produce an object");
    VjObject* parity_point = vj_as_object(factory_result.value);
    const uint32_t parity_point_type_id = parity_point->type_id;
    VjValue struct_args[1] = {factory_result.value};
    VjL5ExecutionResult vm_struct{};
    VjL5ExecutionResult native_struct{};
    ASSERT(vj_l5_execute_target_with_args(vm_capability, struct_artifact,
                                          VJ_L5_TARGET_BYTECODE_VM, struct_args, 1,
                                          &vm_struct) &&
               vj_l5_execute_target_with_args(native_capability, struct_artifact,
                                               VJ_L5_TARGET_NATIVE, struct_args, 1,
                                               &native_struct),
           native_struct.message[0] ? native_struct.message
                                    : "L5 VM/native typed struct parity should succeed");
    ASSERT(vj_is_object(vm_struct.value) && vj_is_object(native_struct.value) &&
               vj_as_object(vm_struct.value)->type_id == parity_point_type_id &&
               vj_as_object(native_struct.value)->type_id == parity_point_type_id &&
               vj_as_int(vj_as_object(vm_struct.value)->fields[0]) == 29 &&
               vj_as_int(vj_as_object(native_struct.value)->fields[0]) == 29 &&
               vj_is_string(vj_as_object(vm_struct.value)->fields[1]) &&
               vj_is_string(vj_as_object(native_struct.value)->fields[1]) &&
               std::memcmp(vj_as_string(vj_as_object(vm_struct.value)->fields[1])->chars,
                           "typed", 5) == 0 &&
               std::memcmp(vj_as_string(vj_as_object(native_struct.value)->fields[1])->chars,
                           "typed", 5) == 0,
           "L5 VM/native typed struct results must preserve identity and fields");
#ifndef _WIN32
    const char* configured_worker = vj_platform_getenv("VJ_L5_NATIVE_WORKER_PATH");
    const std::string saved_worker = configured_worker ? configured_worker : "";
    char type_id_text[32]{};
    std::snprintf(type_id_text, sizeof(type_id_text), "%u", parity_point_type_id);
    ASSERT(chmod("tests/runtime/l5_malformed_struct_worker.sh", 0755) == 0,
           "malformed struct worker fixture must be executable");
    ASSERT(vj_platform_setenv("VJ_L5_FORGED_STRUCT_TYPE_ID", type_id_text),
           "malformed struct worker test must publish the expected type identity");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH",
                             "tests/runtime/l5_malformed_struct_worker.sh"),
           "malformed struct worker test must install its worker path");
    VjL5ExecutionResult malformed_struct_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, struct_artifact,
                                            VJ_L5_TARGET_NATIVE, struct_args, 1,
                                            &malformed_struct_result) &&
               malformed_struct_result.code == VJ_L5_ERROR_RUNTIME &&
               malformed_struct_result.owner == nullptr,
           malformed_struct_result.message[0]
               ? malformed_struct_result.message
               : "host must reject a forged typed struct result with a wrong field schema");
    vj_l5_execution_result_release(&malformed_struct_result);
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "malformed struct worker test must restore the worker path");
#else
    const char* malformed_worker = vj_platform_getenv("VJ_L5_MALFORMED_WORKER_PATH");
    const char* configured_worker = vj_platform_getenv("VJ_L5_NATIVE_WORKER_PATH");
    const std::string saved_worker = configured_worker ? configured_worker : "";
    char type_id_text[32]{};
    std::snprintf(type_id_text, sizeof(type_id_text), "%u", parity_point_type_id);
    ASSERT(malformed_worker && malformed_worker[0] != '\0',
           "Windows malformed struct worker fixture must be installed by the build");
    ASSERT(vj_platform_setenv("VJ_L5_FORGED_STRUCT_TYPE_ID", type_id_text),
           "Windows malformed struct worker must publish the expected type identity");
    ASSERT(vj_platform_setenv("VJ_L5_MALFORMED_WORKER_MODE", "struct"),
           "Windows malformed struct worker mode must be configured");
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", malformed_worker),
           "Windows malformed struct worker must install its worker path");
    VjL5ExecutionResult malformed_struct_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, struct_artifact,
                                            VJ_L5_TARGET_NATIVE, struct_args, 1,
                                            &malformed_struct_result) &&
               malformed_struct_result.code == VJ_L5_ERROR_RUNTIME &&
               malformed_struct_result.owner == nullptr,
           "Windows host must reject a forged typed struct result schema");
    vj_l5_execution_result_release(&malformed_struct_result);
    ASSERT(vj_platform_setenv("VJ_L5_NATIVE_WORKER_PATH", saved_worker.c_str()),
           "Windows malformed struct worker must restore the worker path");
#endif

    vj_l5_execution_result_release(&vm_struct);
    vj_l5_execution_result_release(&native_struct);
    vj_l5_execution_result_release(&factory_result);
    vj_l5_artifact_destroy(factory_artifact);

    VjObject* wrong_struct = vj_object_new(0, 2);
    ASSERT(wrong_struct != nullptr, "L5 typed struct mismatch input should allocate");
    wrong_struct->fields[0] = vj_value_int(29);
    wrong_struct->fields[1] = vj_value_string(vj_string_new("typed", 5));
    VjValue wrong_struct_args[1] = {vj_value_object(wrong_struct)};
    VjL5ExecutionResult wrong_struct_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, struct_artifact,
                                            VJ_L5_TARGET_NATIVE, wrong_struct_args, 1,
                                            &wrong_struct_result) &&
               wrong_struct_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "L5 native typed struct ABI must reject a mismatched object type");
    vj_l5_execution_result_release(&wrong_struct_result);

    VjObject* wrong_shape = vj_object_new(parity_point_type_id, 2);
    ASSERT(wrong_shape != nullptr, "L5 typed struct shape mismatch should allocate");
    vj_object_set_field_name(wrong_shape, 0, vj_string_new("x", 1));
    vj_object_set_field_name(wrong_shape, 1, vj_string_new("unexpected", 10));
    wrong_shape->fields[0] = vj_value_int(29);
    wrong_shape->fields[1] = vj_value_string(vj_string_new("typed", 5));
    VjValue wrong_shape_args[1] = {vj_value_object(wrong_shape)};
    VjL5ExecutionResult wrong_shape_result{};
    ASSERT(!vj_l5_execute_target_with_args(native_capability, struct_artifact,
                                            VJ_L5_TARGET_NATIVE, wrong_shape_args, 1,
                                            &wrong_shape_result) &&
               wrong_shape_result.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "L5 native typed struct ABI must reject a wrong field schema");
    vj_l5_execution_result_release(&wrong_shape_result);
    vj_l5_artifact_destroy(struct_artifact);

    vj_l5_capability_destroy(native_capability);
    vj_l5_capability_destroy(vm_capability);
}

// L5 matrix ownership: L5-M24,L5-M25,L5-M26,L5-M27,L5-M28,L5-M29,L5-M30,L5-M31,L5-M98
TEST(test_l5_artifact_signature_boundary) {
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    policy.require_artifact_signature = true;
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "signature-required capability should be created");
    VjL5TrustStore* trust_store = vj_l5_trust_store_create(&error);
    ASSERT(trust_store && vj_l5_capability_bind_trust_store(capability, trust_store, &error),
           "signature-required capability must bind a host trust store");
    VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                   "40 + 2", 6, nullptr, 0, &error);
    ASSERT(artifact != nullptr, "signature fixture should compile");

    VjL5ExecutionResult unsigned_result{};
    ASSERT(!vj_l5_execute(capability, artifact, &unsigned_result) &&
               unsigned_result.code == VJ_L5_ERROR_SIGNATURE_INVALID,
           "signature-required execution must reject unsigned artifacts");

    uint8_t public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]{};
    uint8_t secret_key[64]{};
    uint8_t seed[32]{};
    ASSERT(vj_ed25519_seed_keypair(public_key, secret_key, seed),
           "deterministic signing key must be generated");
    ASSERT(vj_l5_trust_store_register_key(trust_store, public_key, &error),
           "publisher key must be registered in the host trust store");
    uint8_t digest[VJ_L5_ARTIFACT_DIGEST_SIZE]{};
    uint8_t signature[VJ_L5_ARTIFACT_SIGNATURE_SIZE]{};
    ASSERT(vj_l5_artifact_digest(artifact, digest) &&
               vj_ed25519_sign(signature, digest, sizeof(digest), secret_key),
           "artifact digest must be signable");
    ASSERT(vj_l5_artifact_attach_signature(artifact, public_key, signature, &error) &&
               vj_l5_artifact_is_signed(artifact) &&
               vj_l5_artifact_verify_signature(artifact),
           "valid publisher signature must attach and verify");
    VjL5ExecutionResult signed_result{};
    ASSERT(vj_l5_execute(capability, artifact, &signed_result) &&
               vj_is_int(signed_result.value) && vj_as_int(signed_result.value) == 42,
           "signature-verified artifact must execute");
    vj_l5_execution_result_release(&signed_result);

    signature[0] ^= 0x01;
    ASSERT(!vj_l5_artifact_attach_signature(artifact, public_key, signature, &error) &&
               error.code == VJ_L5_ERROR_SIGNATURE_INVALID,
           "tampered publisher signature must be rejected");
    ASSERT(vj_l5_trust_store_revoke_key(trust_store, public_key, &error) &&
               !vj_l5_trust_store_contains_key(trust_store, public_key),
           "publisher key revocation must immediately remove trust");
    VjL5ExecutionResult revoked_result{};
    ASSERT(!vj_l5_execute(capability, artifact, &revoked_result) &&
               revoked_result.code == VJ_L5_ERROR_TRUST_DENIED,
           "revoked publisher must be denied before execution");

    uint8_t rotated_public_key[VJ_L5_ARTIFACT_PUBLIC_KEY_SIZE]{};
    uint8_t rotated_secret_key[64]{};
    uint8_t rotated_seed[32]{};
    rotated_seed[0] = 29;
    rotated_seed[1] = 31;
    ASSERT(vj_ed25519_seed_keypair(rotated_public_key, rotated_secret_key, rotated_seed) &&
               vj_l5_trust_store_register_key(trust_store, rotated_public_key, &error),
           "rotated publisher key must be registered");
    uint8_t rotated_signature[VJ_L5_ARTIFACT_SIGNATURE_SIZE]{};
    ASSERT(vj_ed25519_sign(rotated_signature, digest, sizeof(digest), rotated_secret_key) &&
               vj_l5_artifact_attach_signature(artifact, rotated_public_key,
                                                rotated_signature, &error),
           "rotated publisher signature must attach");
    VjL5ExecutionResult rotated_result{};
    ASSERT(vj_l5_execute(capability, artifact, &rotated_result) &&
               vj_is_int(rotated_result.value) && vj_as_int(rotated_result.value) == 42,
           "rotated trusted publisher must execute");
    vj_l5_execution_result_release(&rotated_result);

    const char* trust_path = "/tmp/vj_l5_trust_store_test.bin";
    ASSERT(vj_l5_trust_store_save(trust_store, trust_path, std::strlen(trust_path), &error),
           "trust store must persist atomically");
#ifndef _WIN32
    struct stat trust_stat{};
    ASSERT(stat(trust_path, &trust_stat) == 0 && (trust_stat.st_mode & 0777) == 0600,
           "POSIX trust store must be owner-readable and owner-writable only");
#endif
    VjL5TrustStore* loaded_store = vj_l5_trust_store_load(
        trust_path, std::strlen(trust_path), &error);
    ASSERT(loaded_store && vj_l5_trust_store_contains_key(loaded_store, rotated_public_key) &&
               !vj_l5_trust_store_contains_key(loaded_store, public_key),
           "loaded trust store must preserve rotation and revocation state");
    VjL5Capability* loaded_capability = vj_l5_capability_create(&policy, &error);
    ASSERT(loaded_capability &&
               vj_l5_capability_bind_trust_store(loaded_capability, loaded_store, &error),
           "loaded trust store must bind to a new capability");
    VjL5ExecutionResult loaded_result{};
    ASSERT(vj_l5_execute(loaded_capability, artifact, &loaded_result),
           "artifact must execute with the persisted trust decision");
    vj_l5_execution_result_release(&loaded_result);
    vj_l5_capability_destroy(loaded_capability);
    vj_l5_trust_store_destroy(loaded_store);
    std::remove(trust_path);
    const char* corrupt_path = "/tmp/vj_l5_corrupt_trust_store.bin";
    {
        std::FILE* corrupt = std::fopen(corrupt_path, "wb");
        const char payload[] = "not-a-vj-trust-store";
        ASSERT(corrupt && std::fwrite(payload, 1, sizeof(payload) - 1, corrupt) == sizeof(payload) - 1,
               "corrupt trust-store fixture must be writable");
        std::fclose(corrupt);
    }
    VjL5TrustStore* corrupt_store = vj_l5_trust_store_load(
        corrupt_path, std::strlen(corrupt_path), &error);
    ASSERT(corrupt_store == nullptr && error.code == VJ_L5_ERROR_TRUST_STORE,
           "corrupt persisted trust store must fail closed");
    std::remove(corrupt_path);

    auto write_trust_fixture = [](const char* path, const std::vector<uint8_t>& bytes) {
        std::FILE* file = std::fopen(path, "wb");
        if (!file) return false;
        const bool written = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
        const bool closed = std::fclose(file) == 0;
        return written && closed;
    };
    const uint8_t trust_header[] = {'V', 'J', '5', 'T', 'R', 'S', 'T', '1',
                                    1, 0, 0, 0, 1, 0, 0, 0};
    std::vector<uint8_t> invalid_state(trust_header, trust_header + sizeof(trust_header));
    invalid_state.resize(16 + 33, 0);
    invalid_state[16 + 32] = 2;
    const char* invalid_state_path = "/tmp/vj_l5_invalid_trust_state.bin";
    ASSERT(write_trust_fixture(invalid_state_path, invalid_state),
           "invalid trust-state fixture must be writable");
    VjL5TrustStore* invalid_state_store = vj_l5_trust_store_load(
        invalid_state_path, std::strlen(invalid_state_path), &error);
    ASSERT(invalid_state_store == nullptr && error.code == VJ_L5_ERROR_TRUST_STORE,
           "invalid persisted key state must fail closed");
    std::remove(invalid_state_path);

    const uint8_t duplicate_header[] = {'V', 'J', '5', 'T', 'R', 'S', 'T', '1',
                                        1, 0, 0, 0, 2, 0, 0, 0};
    std::vector<uint8_t> duplicate_keys(duplicate_header,
                                        duplicate_header + sizeof(duplicate_header));
    duplicate_keys.resize(16 + 66, 0);
    duplicate_keys[16 + 32] = 1;
    duplicate_keys[16 + 33 + 32] = 1;
    const char* duplicate_path = "/tmp/vj_l5_duplicate_trust_keys.bin";
    ASSERT(write_trust_fixture(duplicate_path, duplicate_keys),
           "duplicate trust-key fixture must be writable");
    VjL5TrustStore* duplicate_store = vj_l5_trust_store_load(
        duplicate_path, std::strlen(duplicate_path), &error);
    ASSERT(duplicate_store == nullptr && error.code == VJ_L5_ERROR_TRUST_STORE,
           "duplicate persisted keys must fail closed");
    std::remove(duplicate_path);
    vj_l5_artifact_destroy(artifact);
    vj_l5_capability_destroy(capability);
    vj_l5_trust_store_destroy(trust_store);
}

// L5 matrix ownership: L5-M02,L5-M03,L5-M05,L5-M06,L5-M07,L5-M08,L5-M09,L5-M11,L5-M12,L5-M13,L5-M18,L5-M22,L5-M42,L5-M55
TEST(test_l5_scenario_matrix) {
    struct Scenario {
        const char* name;
        const char* source;
        VjL5ErrorCode expected_compile_error;
    } compile_matrix[] = {
        {"syntax rejection", "1 +", VJ_L5_ERROR_PARSE},
        {"semantic rejection", "unknownName", VJ_L5_ERROR_SEMANTIC},
        {"effect rejection", "import fs", VJ_L5_ERROR_FORBIDDEN_EFFECT},
        {"unrestricted loop rejection", "func entry() -> int { while true { } }",
         VJ_L5_ERROR_FORBIDDEN_EFFECT},
    };
    VjL5Error error{};
    VjL5Policy policy = vj_l5_default_policy();
    VjL5Capability* capability = vj_l5_capability_create(&policy, &error);
    ASSERT(capability != nullptr, "matrix capability should be created");
    for (const Scenario& scenario : compile_matrix) {
        VjL5Artifact* artifact = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                       scenario.source, strlen(scenario.source),
                                                       nullptr, 0, &error);
        ASSERT(artifact == nullptr && error.code == scenario.expected_compile_error,
               scenario.name);
    }
    const char embedded_nul_source[] = {'1', '\0', '+', '2'};
    VjL5Artifact* embedded_nul = vj_l5_compile_source(
        capability, VJ_L5_SOURCE_EXPRESSION, embedded_nul_source,
        sizeof(embedded_nul_source), nullptr, 0, &error);
    ASSERT(embedded_nul == nullptr && error.code == VJ_L5_ERROR_INVALID_ARGUMENT,
           "length-delimited source with an embedded NUL must fail before parsing");
    const char* deterministic = "40 + 2";
    VjL5Artifact* first = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                deterministic, strlen(deterministic), nullptr, 0,
                                                &error);
    VjL5Artifact* second = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                 deterministic, strlen(deterministic), nullptr, 0,
                                                 &error);
    ASSERT(first && second && vj_l5_artifact_identity(first) == vj_l5_artifact_identity(second),
           "same source must produce a stable artifact identity");
    uint8_t first_digest[VJ_L5_ARTIFACT_DIGEST_SIZE]{};
    uint8_t second_digest[VJ_L5_ARTIFACT_DIGEST_SIZE]{};
    ASSERT(vj_l5_artifact_digest(first, first_digest) &&
               vj_l5_artifact_digest(second, second_digest) &&
               std::memcmp(first_digest, second_digest, VJ_L5_ARTIFACT_DIGEST_SIZE) == 0,
           "same source must produce a stable canonical artifact digest");
    VjL5Artifact* different = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                    "43", 2, nullptr, 0, &error);
    uint8_t different_digest[VJ_L5_ARTIFACT_DIGEST_SIZE]{};
    ASSERT(different && vj_l5_artifact_digest(different, different_digest) &&
               std::memcmp(first_digest, different_digest, VJ_L5_ARTIFACT_DIGEST_SIZE) != 0,
           "different artifact payloads must not share a digest");
    vj_l5_artifact_destroy(first);
    vj_l5_artifact_destroy(second);
    vj_l5_artifact_destroy(different);

    VjL5Policy small_source = vj_l5_default_policy();
    small_source.max_source_bytes = 2;
    VjL5Capability* bounded = vj_l5_capability_create(&small_source, &error);
    ASSERT(bounded != nullptr, "bounded source capability should be created");
    VjL5Artifact* oversized = vj_l5_compile_source(bounded, VJ_L5_SOURCE_EXPRESSION,
                                                     "123", 3, nullptr, 0, &error);
    ASSERT(oversized == nullptr && error.code == VJ_L5_ERROR_SOURCE_TOO_LARGE,
           "source quota must fail closed");
    vj_l5_capability_destroy(bounded);

    VjL5Policy output_policy = vj_l5_default_policy();
    output_policy.max_output_bytes = 1;
    VjL5Capability* output_capability = vj_l5_capability_create(&output_policy, &error);
    VjL5Artifact* output_artifact = vj_l5_compile_source(output_capability,
                                                          VJ_L5_SOURCE_EXPRESSION,
                                                          "123", 3, nullptr, 0, &error);
    VjL5ExecutionResult output_result{};
    ASSERT(output_artifact && !vj_l5_execute(output_capability, output_artifact, &output_result) &&
               output_result.code == VJ_L5_ERROR_OUTPUT_LIMIT,
           "output quota must fail closed");
    vj_l5_artifact_destroy(output_artifact);
    vj_l5_capability_destroy(output_capability);

    VjL5Policy memory_policy = vj_l5_default_policy();
    memory_policy.max_memory_bytes = 1;
    VjL5Capability* memory_capability = vj_l5_capability_create(&memory_policy, &error);
    VjL5Artifact* memory_artifact = vj_l5_compile_source(memory_capability,
                                                          VJ_L5_SOURCE_EXPRESSION,
                                                          "\"memory\"", 8, nullptr, 0, &error);
    VjL5ExecutionResult memory_result{};
    ASSERT(memory_artifact && !vj_l5_execute(memory_capability, memory_artifact, &memory_result) &&
               memory_result.code == VJ_L5_ERROR_MEMORY_LIMIT,
           "memory quota must be enforced inside the VM");
    vj_l5_artifact_destroy(memory_artifact);
    vj_l5_capability_destroy(memory_capability);

    VjL5Policy compile_budget_policy = vj_l5_default_policy();
    compile_budget_policy.max_wall_time_ms = 1;
    compile_budget_policy.max_source_bytes = 256 * 1024;
    VjL5Capability* compile_budget_capability =
        vj_l5_capability_create(&compile_budget_policy, &error);
    std::string compile_heavy_source = "func entry() -> any { return [";
    for (int index = 0; index < 40000; ++index) compile_heavy_source += "1,";
    compile_heavy_source += "] }";
    VjL5Artifact* compile_budget_artifact = vj_l5_compile_source(
        compile_budget_capability, VJ_L5_SOURCE_MODULE, compile_heavy_source.data(),
        compile_heavy_source.size(), "entry", 5, &error);
    ASSERT(compile_budget_capability && !compile_budget_artifact &&
               error.code == VJ_L5_ERROR_TIME_LIMIT,
           "compile phase must enforce the capability wall-time budget");
    vj_l5_capability_destroy(compile_budget_capability);

    VjL5Policy invalid_time_policy = vj_l5_default_policy();
    invalid_time_policy.max_wall_time_ms = 0;
    VjL5Capability* invalid_time_capability =
        vj_l5_capability_create(&invalid_time_policy, &error);
    ASSERT(invalid_time_capability == nullptr && error.code == VJ_L5_ERROR_POLICY_DENIED,
           "unbounded wall-time policy must be rejected");

    VjL5ArtifactStore* store = vj_l5_artifact_store_create(&error);
    VjL5Artifact* generation_one = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                        "10", 2, nullptr, 0, &error);
    VjL5Artifact* generation_two = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                        "20", 2, nullptr, 0, &error);
    uint64_t first_generation = 0;
    uint64_t second_generation = 0;
    ASSERT(store && generation_one && generation_two &&
               vj_l5_artifact_store_publish(store, generation_one, &first_generation, &error) &&
               vj_l5_artifact_store_publish(store, generation_two, &second_generation, &error) &&
               second_generation > first_generation &&
               vj_l5_artifact_store_active_generation(store) == second_generation,
           "artifact store must publish a new active generation atomically");
    VjL5ExecutionResult active_result{};
    ASSERT(vj_l5_execute(capability, vj_l5_artifact_store_active(store), &active_result) &&
               vj_is_int(active_result.value) && vj_as_int(active_result.value) == 20,
           "active artifact generation must execute in an isolated VM");
    vj_l5_execution_result_release(&active_result);
    ASSERT(vj_l5_artifact_store_rollback(store, first_generation, &error) &&
               vj_l5_artifact_store_active_generation(store) == first_generation,
           "artifact store must support generation rollback");
    vj_l5_artifact_store_destroy(store);

    VjL5Artifact* revocable = vj_l5_compile_source(capability, VJ_L5_SOURCE_EXPRESSION,
                                                    "7", 1, nullptr, 0, &error);
    vj_l5_capability_revoke(capability);
    VjL5ExecutionResult revoked_result{};
    ASSERT(revocable && !vj_l5_execute(capability, revocable, &revoked_result) &&
               revoked_result.code == VJ_L5_ERROR_CAPABILITY_REVOKED,
           "revocation must close execution of existing artifacts");
    vj_l5_artifact_destroy(revocable);
    vj_l5_capability_destroy(capability);
}

int main(void) {
    TEST_SUITE_BEGIN("VJ L5 runtime evaluation and code generation");
    RUN_TEST(test_l5_expression_matrix);
    RUN_TEST(test_l5_native_scalar_expression_target);
    RUN_TEST(test_l5_policy_and_forbidden_effects);
    RUN_TEST(test_l5_module_generation_and_budget);
    RUN_TEST(test_l5_module_dependency_bundle);
    RUN_TEST(test_l5_policy_size_boundary);
    RUN_TEST(test_l5_capability_destroy_during_execution);
    RUN_TEST(test_l5_realm_memory_peak_accounting);
    RUN_TEST(test_l5_allocation_count_budget);
    RUN_TEST(test_l5_artifact_store_lease_drain);
    RUN_TEST(test_l5_artifact_store_result_lease);
    RUN_TEST(test_l5_concurrent_generation_rollback);
    RUN_TEST(test_l5_concurrent_heap_result_ownership);
    RUN_TEST(test_l5_concurrent_compile_execute_destroy);
    RUN_TEST(test_l5_bounded_mutation_fuzz);
    RUN_TEST(test_l5_product_fixtures);
    RUN_TEST(test_l5_vm_native_parity);
    RUN_TEST(test_l5_artifact_signature_boundary);
    RUN_TEST(test_l5_scenario_matrix);
    TEST_SUITE_END();
}
