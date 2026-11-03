#include "vj/runtime/startup_trace_impl.hpp"
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <cerrno>
#include <fstream>
#include <cstdio>
#include <filesystem>
#include <string>
#include <chrono>

namespace {
long long integer_field(const std::string& line, const char* name) {
    const std::string key = std::string("\"") + name + "\":";
    const auto offset = line.find(key);
    assert(offset != std::string::npos);
    const char* begin = line.c_str() + offset + key.size();
    char* end = nullptr;
    errno = 0;
    const auto value = std::strtoll(begin, &end, 10);
    assert(errno == 0 && end != begin && (*end == ',' || *end == '}'));
    return value;
}
void set_environment(const char* name, const char* value) {
#ifdef _WIN32
    assert(_putenv_s(name, value ? value : "") == 0);
#else
    assert(value ? setenv(name, value, 1) == 0 : unsetenv(name) == 0);
#endif
}
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const bool enabled = std::strcmp(argv[1], "enabled") == 0;
    const bool empty = std::strcmp(argv[1], "empty") == 0;
    assert(enabled || empty || std::strcmp(argv[1], "disabled") == 0);
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto trace_path = std::filesystem::temp_directory_path() /
        ("vj-startup-trace-clock-" + std::to_string(unique) + ".jsonl");
    std::filesystem::remove(trace_path);
    const auto trace_path_text = trace_path.string();
    set_environment("VJ_STARTUP_TRACE_FILE", enabled ? trace_path_text.c_str() : empty ? "" : nullptr);
    set_environment("VJ_STARTUP_TRACE_PRESERVE", nullptr);
    vj::runtime::startup_trace_mark_process_entry();
    vj::runtime::StartupTraceState parent;
    vj::runtime::startup_trace_init(&parent);
    assert((parent.output != nullptr) == enabled);
    vj::runtime::startup_trace_event(&parent, "parent.before", 0.0);
    if (enabled) {
        // A later observation must not replace the original main-entry anchor.
        vj::runtime::startup_trace_mark_process_entry();
        vj::runtime::StartupTraceState child;
        vj::runtime::startup_trace_init(&child);
        assert(child.output == parent.output && !child.owns_output);
        assert(child.started == parent.started);
        vj::runtime::startup_trace_event(&child, "child.event", 0.0);
        vj::runtime::startup_trace_process_phase("child.phase", 1.0, 0.5, "test");
        vj::runtime::startup_trace_close(&child);
    }
    vj::runtime::startup_trace_event(&parent, "parent.after", 0.0);
    // Baseline invocation events are interleaved with another phase in a
    // service. Consecutive-only coalescing must not allow these diagnostics to
    // grow once per call.
    if (enabled) {
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-baseline.invoke.before.f1", 0.0);
        vj::runtime::startup_trace_event(&parent, "scheduler.turn", 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-baseline.invoke.before.f2", 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-baseline.invoke.after.f1", 0.0);
        vj::runtime::startup_trace_event(&parent, "scheduler.turn", 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-baseline.invoke.after.f2", 0.0);
        // Dynamic phase identities must not reopen an unbounded per-call
        // writer after the fixed aggregation table is full.
        // Exercise the failure mode that previously produced a multi-gigabyte
        // trace: a long-lived service interleaving unbounded dynamic phase
        // identities.  The runtime must keep one bounded overflow summary,
        // regardless of how many observations arrive.
        for (int index = 0; index < 100000; ++index) {
            char phase[96];
            std::snprintf(phase, sizeof(phase), "dynamic.phase.%d", index);
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
        }
        // The historical disk incident came from baseline call sites whose
        // function identity changed on every invocation and was interleaved
        // with scheduler events.  Exercise that exact shape: the admission
        // witness must aggregate/overflow in memory and never reopen a JSONL
        // record for each call.
        for (int index = 0; index < 150000; ++index) {
            char phase[96];
            std::snprintf(phase, sizeof(phase),
                "cpp.component-baseline.invoke.before.f%d", index);
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
            vj::runtime::startup_trace_event(&parent, "scheduler.turn", 0.0);
        }
        // Fixed compiler profile phases remain available after the dynamic
        // table is full, without reopening the old unbounded writer.
        vj::runtime::startup_trace_event(&parent,
            "cpp.lowering.function-declarations", 1.25);
        // GC lifecycle witnesses are reserved independently of the dynamic
        // phase table. They must remain visible after the table is saturated.
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-gc.collect.begin", 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-gc.collect.complete", 0.25);
        // Dependency admission phases are also priority-profile records. They
        // must survive after dynamic identities saturate the ordinary table.
        constexpr const char* dependency_phases[] = {
            "cpp.lowering.dependencies.discover-provider",
            "cpp.lowering.dependencies.producer-identity",
            "cpp.lowering.dependencies.read-artifact",
            "cpp.lowering.dependencies.compose-metadata",
            "cpp.lowering.dependencies.link-storage",
            "cpp.lowering.dependencies.freeze-component",
        };
        for (const char* phase : dependency_phases)
            vj::runtime::startup_trace_event(&parent, phase, 0.5);
        // Checked dependency artifact decoding is also a bounded startup
        // profile. These phases must remain visible after dynamic identities
        // exhaust the repeated-phase table.
        constexpr const char* artifact_phases[] = {
            "artifact.file-read",
            "artifact.file-read.io",
            "artifact.file-read.digest",
            "artifact.integrity",
            "artifact.transfer-decode",
            "artifact.layouts-decode",
            "artifact.execution-image-decode",
            "artifact.native-image-decode",
            "artifact.complete-unit-decode",
            "artifact.complete-unit.catalog-decode",
            "artifact.complete-unit.storage-link",
            "artifact.complete-unit.storage-link.owner-selection",
            "artifact.complete-unit.storage-link.metadata",
            "artifact.complete-unit.storage-link.initialization",
            "artifact.complete-unit.storage-link.relocations",
            "artifact.complete-unit.storage-link.publication",
            "artifact.complete-unit.optimized-publish",
            "artifact.linked-metadata-decode",
            "artifact.complete-unit.tables-reencode",
            "artifact.complete-unit.tables-encode",
            "artifact.complete-unit.tables-compare",
            "artifact.tables-decode",
        };
        for (const char* phase : artifact_phases)
            vj::runtime::startup_trace_event(&parent, phase, 0.25);
    }
    vj::runtime::startup_trace_close(&parent);
    if (enabled) vj::runtime::startup_trace_process_event("fallback.event", 0.0);
    std::ifstream input(trace_path);
    assert(input.is_open() == enabled);
    if (enabled) {
        std::string line;
        long long anchor = 0;
        std::size_t records = 0;
        std::size_t baseline_repeat_records = 0;
        long long baseline_repeat_count = 0;
        long long overflow_count = 0;
        bool phase_overflow = false;
        while (std::getline(input, line)) {
            assert(line.find("\"schema\":\"vj.startup.v1\"") != std::string::npos);
            const auto entry = integer_field(line, "process_entry_unix_us");
            const auto observed = integer_field(line, "observed_unix_us");
            if (anchor == 0) anchor = entry;
            assert(entry == anchor && anchor > 0 && observed >= anchor);
            assert(integer_field(line, "trace_pid") > 0);
            if (line.find("\"kind\":\"repeat\"") != std::string::npos &&
                line.find("cpp.component-baseline.invoke.") != std::string::npos) {
                ++baseline_repeat_records;
                baseline_repeat_count += integer_field(line, "count");
            }
            if (line.find("\"kind\":\"phase-overflow\"") != std::string::npos) {
                phase_overflow = true;
                overflow_count += integer_field(line, "count");
            }
            ++records;
        }
        // The trace contains the fixed compiler/dependency/artifact profile
        // records plus bounded lifecycle summaries. Keep a ceiling so a
        // future priority-list expansion cannot silently restore per-event
        // output.
        assert(input.eof() && records < 120 && phase_overflow);
        assert(baseline_repeat_records == 2 && baseline_repeat_count == 150002);
        assert(overflow_count >= 99900);
        input.clear();
        input.seekg(0);
        bool priority_profile_recorded = false;
        bool gc_begin_recorded = false;
        bool gc_complete_recorded = false;
        std::size_t dependency_profile_records = 0;
        std::size_t artifact_profile_records = 0;
        while (std::getline(input, line)) {
            if (line.find("\"phase\":\"cpp.lowering.function-declarations\"") != std::string::npos)
                priority_profile_recorded = true;
            if (line.find("\"phase\":\"cpp.component-gc.collect.begin\"") != std::string::npos)
                gc_begin_recorded = true;
            if (line.find("\"phase\":\"cpp.component-gc.collect.complete\"") != std::string::npos)
                gc_complete_recorded = true;
            for (const char* phase : {
                "cpp.lowering.dependencies.discover-provider",
                "cpp.lowering.dependencies.producer-identity",
                "cpp.lowering.dependencies.read-artifact",
                "cpp.lowering.dependencies.compose-metadata",
                "cpp.lowering.dependencies.link-storage",
                "cpp.lowering.dependencies.freeze-component",
            }) {
                if (line.find(std::string("\"phase\":\"") + phase + "\"") != std::string::npos)
                    ++dependency_profile_records;
            }
            for (const char* phase : {
                "artifact.file-read",
                "artifact.file-read.io",
                "artifact.file-read.digest",
                "artifact.integrity",
                "artifact.transfer-decode",
                "artifact.layouts-decode",
                "artifact.execution-image-decode",
                "artifact.native-image-decode",
                "artifact.complete-unit-decode",
                "artifact.complete-unit.catalog-decode",
                "artifact.complete-unit.storage-link",
                "artifact.complete-unit.storage-link.owner-selection",
                "artifact.complete-unit.storage-link.metadata",
                "artifact.complete-unit.storage-link.initialization",
                "artifact.complete-unit.storage-link.relocations",
                "artifact.complete-unit.storage-link.publication",
                "artifact.complete-unit.optimized-publish",
                "artifact.linked-metadata-decode",
                "artifact.complete-unit.tables-reencode",
                "artifact.complete-unit.tables-encode",
                "artifact.complete-unit.tables-compare",
                "artifact.tables-decode",
            }) {
                if (line.find(std::string("\"phase\":\"") + phase + "\"") != std::string::npos)
                    ++artifact_profile_records;
            }
        }
        assert(priority_profile_recorded);
        assert(gc_begin_recorded && gc_complete_recorded);
        assert(dependency_profile_records == 6);
        assert(artifact_profile_records == 22);
    }
    input.close();
    std::filesystem::remove(trace_path);
    return 0;
}
