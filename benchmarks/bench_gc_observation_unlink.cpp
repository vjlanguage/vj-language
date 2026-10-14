// Isolate owner-heap collection from unrelated observation-list placement.
// Timing is diagnostic output, never a correctness threshold.
#include "vj/value.hpp"
#include "vj/vm.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

static void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

static void allocate(VjVM* vm, size_t count, std::vector<VjString*>& values) {
    auto* previous = vj_vm_native_enter(vm);
    for (size_t index = 0; index < count; ++index) {
        auto* value = vj_string_new("unlink-probe", 12);
        require(value != nullptr, "allocation failed");
        values.push_back(value);
    }
    vj_vm_native_leave(previous);
}

static void measure(size_t unrelated, bool prefix, int round) {
    const auto initial_bytes = vj_get_bytes_allocated();
    auto* victim = vj_vm_create();
    auto* survivor = vj_vm_create();
    require(victim && survivor, "VM creation failed");
    std::vector<VjString*> retired;
    std::vector<VjString*> retained;
    retired.reserve(2048);
    retained.reserve(unrelated);
    // Both arrangements have identical owner-local populations. Only allocation
    // order changes whether unrelated objects precede the victim global chain.
    if (!prefix) allocate(survivor, unrelated, retained);
    allocate(victim, 2048, retired);
    if (prefix) allocate(survivor, unrelated, retained);
    const auto start = std::chrono::steady_clock::now();
    vj_vm_collect_garbage(victim);
    const auto end = std::chrono::steady_clock::now();
    for (auto* value : retired) {
        require(!vj_gc_is_registered_object(reinterpret_cast<VjObj*>(value),
                                            VJ_OBJ_STRING), "victim retained");
    }
    // The survivor VM is not collected. These objects need not be stack roots:
    // collecting a distinct owner must not retire them.
    for (auto* value : retained) {
        require(vj_gc_is_registered_object(&value->obj, VJ_OBJ_STRING),
                "other owner retired");
        require(value->length == 12, "other owner corrupted");
    }
    vj_vm_destroy(victim);
    vj_vm_destroy(survivor);
    require(vj_get_bytes_allocated() == initial_bytes, "allocation accounting leak");
    const double ms = std::chrono::duration<double, std::milli>(end - start).count();
    std::printf("{\"round\":%d,\"victims\":2048,\"unrelated\":%zu,"
                "\"placement\":\"%s\",\"collection_ms\":%.6f,\"validated\":true}\n",
                round, unrelated, prefix ? "prefix" : "suffix", ms);
}

int main() {
    for (int round = 0; round < 3; ++round) {
        for (size_t unrelated : {size_t{0}, size_t{4096}, size_t{16384}}) {
            measure(unrelated, round % 2 == 0, round);
            measure(unrelated, round % 2 != 0, round);
        }
    }
}
