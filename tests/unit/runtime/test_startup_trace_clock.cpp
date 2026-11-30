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
    set_environment("VJ_STARTUP_TRACE_MAX_BYTES", "268435456");
    set_environment("VJ_STARTUP_TRACE_MAX_EVENTS", "2000000");
    vj::runtime::startup_trace_mark_process_entry();
    vj::runtime::StartupTraceState parent;
    vj::runtime::startup_trace_init(&parent);
    assert((parent.output != nullptr) == enabled);
    assert(parent.max_bytes == vj::runtime::kStartupTraceHardMaxBytes);
    assert(parent.max_events == vj::runtime::kStartupTraceHardMaxEvents);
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
        for (double duration : {0.5, 1.5, 2.0})
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.jit-compile-duration", duration);
        for (double duration : {3.5, 5.5})
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.trace-published", duration);
        for (const char* phase : {"cpp.component-tier.native-baseline-published",
                                 "cpp.component-tier.native-optimized-published"}) {
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
        }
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
        for (const char* phase : {"cpp.scheduler.advance", "cpp.component-tier.jit-scheduled-to-published"}) {
            vj::runtime::startup_trace_event(&parent, phase, 0.25);
            vj::runtime::startup_trace_event(&parent, phase, 1.25);
        }
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.trace-published.function.service::run", 0.0);
        // Per-function trace code-generation timings must remain available
        // after the generic dynamic phase table is saturated, but aggregate
        // into a single bounded duration profile.
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-trace.compile.f123", 0.25);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-trace.compile.f456", 1.25);
        const auto provenance = std::string("cpp.semantic-function.owner.") + std::string(120, 'a');
        vj::runtime::startup_trace_event(&parent, provenance.c_str(), 0.0);
        const auto runtime_owner = std::string("cpp.runtime-function.owner.") + std::string(120, 'b');
        vj::runtime::startup_trace_event(&parent, runtime_owner.c_str(), 0.0);
        vj::runtime::startup_trace_event(&parent, "cpp.runtime-function.count.1", 0.0);
        const auto provider = std::string("cpp.package.checked-provider.admitted.") + std::string(64, 'c');
        vj::runtime::startup_trace_event(&parent, provider.c_str(), 0.0);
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
        // Trace planning and publication are separate costs; preserve the
        // plan-build timing after dynamic package phases saturate the table.
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-trace.plan-built", 0.125);
        // Tier feedback boundaries are release-critical evidence. They must
        // remain visible after high-cardinality source/function phases have
        // saturated the dynamic table, just like trace publication itself.
        constexpr const char* tier_threshold_phases[] = {
            "cpp.component-tier.jit-feedback-threshold",
            "cpp.component-tier.trace-feedback-threshold",
            "cpp.component-tier.trace-backedge-threshold",
            "cpp.component-tier.trace-async-resume-threshold",
            "cpp.component-tier.trace-feedback-threshold.value.128",
            "cpp.component-tier.trace-backedge-threshold.value.64",
            "cpp.component-tier.trace-async-resume-threshold.value.32",
        };
        for (const char* phase : tier_threshold_phases)
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
        for (int index = 0; index < 4; ++index)
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.optimized-feedback-threshold.function.total", 0.0);
        for (int index = 0; index < 3; ++index)
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.trace-backedge-threshold.function.total", 0.0);
        for (int index = 0; index < 5; ++index)
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.trace-async-resume-threshold.function.total", 0.0);
        // Async JIT lifecycle totals must remain observable when dynamic
        // function/package phases have filled the ordinary aggregation table.
        constexpr const char* jit_lifecycle_phases[] = {
            "cpp.component-tier.jit-task-attempt",
            "cpp.component-tier.jit-ticketless-attempt",
            "cpp.component-tier.jit-ticketless-failed",
            "cpp.component-tier.jit-submit-failed",
            "cpp.component-tier.jit-ticketless-submit-failed",
            "cpp.component-tier.jit-task-retired",
            "cpp.component-tier.jit-ticketless-retired",
            "cpp.component-tier.jit-ticketless-published",
        };
        for (const char* phase : jit_lifecycle_phases)
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.jit-published", 2.75);
        constexpr const char* trace_accounting_phases[] = {
            "cpp.component-tier.trace-schedule-attempt",
            "cpp.component-tier.trace-schedule-existing",
            "cpp.component-tier.trace-schedule-rejected",
            "cpp.component-tier.trace-schedule-busy",
            "cpp.component-tier.trace-schedule-submitted",
            "cpp.component-tier.trace-compile-published",
            "cpp.component-tier.trace-compile-rejected",
            "cpp.component-tier.trace-compile-retryable",
            "cpp.component-tier.trace-compile-cancelled",
            "cpp.component-tier.trace-build-rejected.async-body",
            "cpp.component-tier.trace-build-rejected.no-blocks",
            "cpp.component-tier.trace-build-rejected.no-region",
            "cpp.component-tier.trace-build-rejected.unavailable",
        };
        for (const char* phase : trace_accounting_phases) {
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
            vj::runtime::startup_trace_event(&parent, phase, 0.0);
        }
        for (int index = 0; index < 3; ++index)
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.jit-published.function.total", 0.0);
        for (int index = 0; index < 2; ++index)
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.native-promotion.function.total", 0.0);
        for (int index = 0; index < 4; ++index)
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.jit-failed.no-profitable-version.function.total", 0.0);
        // Function-level promotion rejection attribution has its own bounded
        // table and survives saturation of the generic dynamic phase table.
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.jit-failed.no-profitable-version.function.httpRouter::dispatch", 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.jit-failed.no-profitable-version.function.httpRouter::dispatch", 0.0);
        for (int index = 0; index < 96; ++index) {
            const auto phase = "cpp.component-tier.jit-failed.no-profitable-version.function.synthetic." +
                std::to_string(index);
            vj::runtime::startup_trace_event(&parent, phase.c_str(), 0.0);
        }
        // No-region trace rejections need function attribution independent of
        // the generic dynamic phase table and of JIT attribution capacity.
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.trace-rejected.no-region.function.blogWorker::runLoop", 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.trace-rejected.no-region.function.blogWorker::runLoop", 0.0);
        for (int index = 0; index < 96; ++index) {
            const auto phase = "cpp.component-tier.trace-rejected.no-region.function.synthetic." +
                std::to_string(index);
            vj::runtime::startup_trace_event(&parent, phase.c_str(), 0.0);
        }
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.trace-rejected.no-region.function.synthetic.overflow-a", 0.0);
        vj::runtime::startup_trace_event(&parent,
            "cpp.component-tier.trace-rejected.no-region.function.synthetic.overflow-b", 0.0);
        for (int index = 0; index < 3; ++index)
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.jit-feedback-threshold.function.total", 0.0);
        // Dependency admission phases are also priority-profile records. They
        // must survive after dynamic identities saturate the ordinary table.
        constexpr const char* dependency_phases[] = {
            "cpp.lowering.dependencies.discover-provider",
            "cpp.lowering.dependencies",
            "cpp.lowering.dependencies.producer-identity",
            "cpp.lowering.dependencies.read-artifact",
            "cpp.lowering.dependencies.compose-metadata",
            "cpp.lowering.dependencies.link-storage",
            "cpp.lowering.dependencies.freeze-component",
        };
        for (const char* phase : dependency_phases)
            vj::runtime::startup_trace_event(&parent, phase, 0.5);
        constexpr const char* admission_phases[] = {
            "cpp.admission.link-closure",
            "cpp.admission.linked-publication",
            "cpp.admission.functions",
            "cpp.admission.cfg-copy-validate",
            "cpp.admission.cfg-dominance-borrow",
        };
        for (const char* phase : admission_phases)
            vj::runtime::startup_trace_event(&parent, phase, 0.125);
        for (const char* phase : {
            "cpp.admission.cfg-copy-validate",
            "cpp.admission.cfg-dominance-borrow",
        })
            vj::runtime::startup_trace_event(&parent, phase, 0.125);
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
        constexpr const char* source_cold_phases[] = {
            "source.parse",
            "semantic.interface-pack",
            "cpp.package-discovery",
            "cpp.package-dependency-admission",
            "semantic.analysis",
            "cpp.checked-program-lowering",
            "cpp.checked-program-admission",
        };
        for (std::size_t phase_index = 0;
             phase_index < std::size(source_cold_phases); ++phase_index) {
            for (double duration_ms : {1.0, 2.0, 3.0})
                vj::runtime::startup_trace_event(&parent, source_cold_phases[phase_index], duration_ms);
        }
        vj::runtime::startup_trace_event(&parent, "cpp.component-tier.jit-queue-delay", 1.0);
        for (double duration : {4.0, 6.0})
            vj::runtime::startup_trace_event(&parent,
                "cpp.component-tier.jit-compile-failed-duration", duration);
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
        bool semantic_provenance_recorded = false;
        bool runtime_owner_recorded = false;
        bool runtime_count_recorded = false;
        bool provider_recorded = false;
        bool jit_duration_summary_recorded = false;
        unsigned jit_intervals = 0;
        unsigned tier_publication_timeline_records = 0;
        unsigned jit_failed_intervals = 0;
        bool advance_duration_summary_recorded = false;
        bool jit_publication_duration_summary_recorded = false;
        bool jit_failed_duration_summary_recorded = false;
        bool trace_duration_summary_recorded = false;
        bool trace_publication_owner_recorded = false;
        bool trace_compile_duration_summary_recorded = false;
        std::size_t source_cold_duration_summaries = 0;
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
            if (line.find(std::string("cpp.semantic-function.owner.") + std::string(120, 'a')) != std::string::npos)
                semantic_provenance_recorded = true;
            if (line.find(std::string("cpp.runtime-function.owner.") + std::string(120, 'b')) != std::string::npos)
                runtime_owner_recorded = true;
            if (line.find("cpp.runtime-function.count.1") != std::string::npos)
                runtime_count_recorded = true;
            if (line.find(std::string("cpp.package.checked-provider.admitted.") + std::string(64, 'c')) != std::string::npos)
                provider_recorded = true;
            if (line.find("\"phase\":\"cpp.component-tier.jit-compile-interval\"") != std::string::npos)
                ++jit_intervals;
            if (line.find("\"kind\":\"tier-publication-boundary\"") != std::string::npos) {
                assert(integer_field(line, "last_observed_unix_us") > 0);
                const bool jit = line.find("cpp.component-tier.jit-published") != std::string::npos;
                assert(integer_field(line, "count") == (jit ? 1 : 2));
                ++tier_publication_timeline_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.jit-compile-failed-interval\"") != std::string::npos)
                ++jit_failed_intervals;
            if (line.find("\"kind\":\"duration-summary\"") != std::string::npos &&
                line.find("\"phase\":\"cpp.component-tier.jit-compile-duration\"") != std::string::npos) {
                assert(integer_field(line, "sample_count") == 3);
                assert(line.find("\"duration_sum_ms\":4.000000") != std::string::npos);
                assert(line.find("\"duration_min_ms\":0.500000") != std::string::npos);
                assert(line.find("\"duration_max_ms\":2.000000") != std::string::npos);
                jit_duration_summary_recorded = true;
            }
            if (line.find("\"kind\":\"duration-summary\"") != std::string::npos) {
                const bool advance = line.find("\"phase\":\"cpp.scheduler.advance\"") != std::string::npos;
                const bool publication = line.find("\"phase\":\"cpp.component-tier.jit-scheduled-to-published\"") != std::string::npos;
                if (advance || publication) {
                    assert(integer_field(line, "sample_count") == 2);
                    assert(line.find("\"duration_sum_ms\":1.500000") != std::string::npos);
                    assert(line.find("\"duration_min_ms\":0.250000") != std::string::npos);
                    assert(line.find("\"duration_max_ms\":1.250000") != std::string::npos);
                    advance_duration_summary_recorded |= advance;
                    jit_publication_duration_summary_recorded |= publication;
                }
            }
            if (line.find("\"kind\":\"duration-summary\"") != std::string::npos &&
                line.find("\"phase\":\"cpp.component-tier.jit-compile-failed-duration\"") != std::string::npos) {
                assert(integer_field(line, "sample_count") == 2);
                assert(line.find("\"duration_sum_ms\":10.000000") != std::string::npos);
                assert(line.find("\"duration_min_ms\":4.000000") != std::string::npos);
                assert(line.find("\"duration_max_ms\":6.000000") != std::string::npos);
                jit_failed_duration_summary_recorded = true;
            }
            if (line.find("\"phase\":\"cpp.component-tier.trace-published.function.service::run\"") != std::string::npos)
                trace_publication_owner_recorded = true;
            if (line.find("\"kind\":\"duration-summary\"") != std::string::npos &&
                line.find("\"phase\":\"cpp.component-tier.trace-published\"") != std::string::npos) {
                assert(integer_field(line, "sample_count") == 2);
                assert(line.find("\"duration_sum_ms\":9.000000") != std::string::npos);
                assert(line.find("\"duration_min_ms\":3.500000") != std::string::npos);
                assert(line.find("\"duration_max_ms\":5.500000") != std::string::npos);
                trace_duration_summary_recorded = true;
            }
            if (line.find("\"kind\":\"duration-summary\"") != std::string::npos &&
                line.find("\"phase\":\"cpp.component-trace.compile-duration\"") != std::string::npos) {
                assert(integer_field(line, "sample_count") == 2);
                assert(line.find("\"duration_sum_ms\":1.500000") != std::string::npos);
                assert(line.find("\"duration_min_ms\":0.250000") != std::string::npos);
                assert(line.find("\"duration_max_ms\":1.250000") != std::string::npos);
                trace_compile_duration_summary_recorded = true;
            }
            bool source_cold_phase = false;
            if (line.find("\"kind\":\"duration-summary\"") != std::string::npos) {
                for (const char* phase : {
                    "source.parse",
                    "semantic.interface-pack",
                    "cpp.package-discovery",
                    "cpp.package-dependency-admission",
                    "semantic.analysis",
                    "cpp.checked-program-lowering",
                    "cpp.checked-program-admission",
                }) {
                    if (line.find(std::string("\"phase\":\"") + phase + "\"") ==
                        std::string::npos)
                        continue;
                    source_cold_phase = true;
                    break;
                }
            }
            if (source_cold_phase) {
                assert(integer_field(line, "sample_count") == 3);
                assert(line.find("\"duration_sum_ms\":6.000000") != std::string::npos);
                assert(line.find("\"duration_min_ms\":1.000000") != std::string::npos);
                assert(line.find("\"duration_max_ms\":3.000000") != std::string::npos);
                ++source_cold_duration_summaries;
            }
            ++records;
        }
        // The trace includes fixed compiler/dependency/artifact phases and
        // bounded per-function attribution. Keep a ceiling so priority-list
        // growth cannot restore per-event output.
        // The dedicated bounded no-region function table adds at most one
        // record per retained function plus its repeat/overflow summaries.
        assert(input.eof() && records < 398 && phase_overflow);
        assert(semantic_provenance_recorded);
        assert(runtime_owner_recorded && runtime_count_recorded);
        assert(provider_recorded);
        assert(trace_publication_owner_recorded);
        assert(baseline_repeat_records == 2 && baseline_repeat_count == 150002);
        assert(overflow_count >= 99900);
        assert(advance_duration_summary_recorded && jit_publication_duration_summary_recorded);
        assert(jit_intervals == 3 && jit_failed_intervals == 2);
        assert(tier_publication_timeline_records == 4);
        assert(jit_duration_summary_recorded && jit_failed_duration_summary_recorded &&
               trace_duration_summary_recorded && trace_compile_duration_summary_recorded &&
               source_cold_duration_summaries == 7);
        input.clear();
        input.seekg(0);
        bool priority_profile_recorded = false;
        bool gc_begin_recorded = false;
        bool gc_complete_recorded = false;
        bool trace_plan_build_recorded = false;
        bool jit_failure_function_recorded = false;
        bool jit_failure_function_overflow_recorded = false;
        bool trace_no_region_function_recorded = false;
        bool trace_no_region_function_overflow_recorded = false;
        std::uint64_t jit_failure_function_repeats = 0;
        std::uint64_t jit_failure_function_overflow_count = 0;
        std::uint64_t trace_no_region_function_repeats = 0;
        std::uint64_t trace_no_region_function_overflow_count = 0;
        std::size_t tier_threshold_records = 0;
        std::size_t jit_publication_records = 0;
        std::size_t native_promotion_records = 0;
        std::size_t jit_failure_category_records = 0;
        std::size_t jit_feedback_records = 0;
        unsigned long long jit_publication_repeats = 0;
        unsigned long long native_promotion_repeats = 0;
        unsigned long long jit_failure_category_repeats = 0;
        unsigned long long jit_feedback_repeats = 0;
        std::size_t optimized_feedback_records = 0;
        unsigned long long optimized_feedback_repeats = 0;
        std::size_t backedge_feedback_records = 0;
        unsigned long long backedge_feedback_repeats = 0;
        std::size_t async_feedback_records = 0;
        unsigned long long async_feedback_repeats = 0;
        std::size_t trace_accounting_records = 0;
        unsigned long long trace_accounting_repeats = 0;
        std::size_t trace_threshold_value_records = 0;
        std::size_t jit_lifecycle_records = 0;
        std::size_t jit_published_records = 0;
        bool jit_published_retained_timestamp = false;
        std::size_t dependency_profile_records = 0;
        std::size_t artifact_profile_records = 0;
        std::size_t admission_profile_records = 0;
        unsigned long long admission_profile_repeats = 0;
        while (std::getline(input, line)) {
            const bool repeated = line.find("\"kind\":\"repeat\"") != std::string::npos;
            for (const char* phase : {
                "cpp.component-tier.trace-schedule-attempt",
                "cpp.component-tier.trace-schedule-existing",
                "cpp.component-tier.trace-schedule-rejected",
                "cpp.component-tier.trace-schedule-busy",
                "cpp.component-tier.trace-schedule-submitted",
                "cpp.component-tier.trace-compile-published",
                "cpp.component-tier.trace-compile-rejected",
                "cpp.component-tier.trace-compile-retryable",
                "cpp.component-tier.trace-compile-cancelled",
                "cpp.component-tier.trace-build-rejected.async-body",
                "cpp.component-tier.trace-build-rejected.no-blocks",
                "cpp.component-tier.trace-build-rejected.no-region",
                "cpp.component-tier.trace-build-rejected.unavailable",
            }) {
                if (line.find(std::string("\"phase\":\"") + phase + "\"") != std::string::npos) {
                    if (repeated) trace_accounting_repeats += integer_field(line, "count");
                    else ++trace_accounting_records;
                }
            }
            if (line.find("\"phase\":\"cpp.component-tier.jit-published.function.total\"") !=
                std::string::npos) {
                if (repeated) jit_publication_repeats += integer_field(line, "count");
                else ++jit_publication_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.native-promotion.function.total\"") !=
                std::string::npos) {
                if (repeated) native_promotion_repeats += integer_field(line, "count");
                else ++native_promotion_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.jit-failed.no-profitable-version.function.total\"") !=
                std::string::npos) {
                if (repeated) jit_failure_category_repeats += integer_field(line, "count");
                else ++jit_failure_category_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.jit-failed.no-profitable-version.function.httpRouter::dispatch\"") !=
                std::string::npos) {
                if (repeated) jit_failure_function_repeats += integer_field(line, "count");
                else jit_failure_function_recorded = true;
            }
            if (line.find("\"phase\":\"cpp.component-tier.trace-rejected.no-region.function.blogWorker::runLoop\"") !=
                std::string::npos) {
                if (repeated) trace_no_region_function_repeats += integer_field(line, "count");
                else trace_no_region_function_recorded = true;
            }
            if (line.find("\"kind\":\"overflow\"") != std::string::npos &&
                line.find("\"phase\":\"cpp.component-tier.trace-rejected.no-region.function\"") !=
                    std::string::npos) {
                trace_no_region_function_overflow_recorded = true;
                trace_no_region_function_overflow_count += integer_field(line, "count");
            }
            if (line.find("\"kind\":\"overflow\"") != std::string::npos &&
                line.find("\"phase\":\"cpp.component-tier.jit-failed.no-profitable-version.function\"") !=
                    std::string::npos) {
                jit_failure_function_overflow_recorded = true;
                jit_failure_function_overflow_count += integer_field(line, "count");
            }
            if (line.find("\"phase\":\"cpp.component-tier.jit-feedback-threshold.function.total\"") !=
                std::string::npos) {
                if (repeated) jit_feedback_repeats += integer_field(line, "count");
                else ++jit_feedback_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.optimized-feedback-threshold.function.total\"") !=
                std::string::npos) {
                if (repeated) optimized_feedback_repeats += integer_field(line, "count");
                else ++optimized_feedback_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.trace-backedge-threshold.function.total\"") !=
                std::string::npos) {
                if (repeated) backedge_feedback_repeats += integer_field(line, "count");
                else ++backedge_feedback_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.trace-async-resume-threshold.function.total\"") !=
                std::string::npos) {
                if (repeated) async_feedback_repeats += integer_field(line, "count");
                else ++async_feedback_records;
            }
            if (line.find("\"phase\":\"cpp.lowering.function-declarations\"") != std::string::npos)
                priority_profile_recorded = true;
            if (line.find("\"phase\":\"cpp.component-gc.collect.begin\"") != std::string::npos)
                gc_begin_recorded = true;
            if (line.find("\"phase\":\"cpp.component-gc.collect.complete\"") != std::string::npos)
                gc_complete_recorded = true;
            if (line.find("\"phase\":\"cpp.component-trace.plan-built\"") != std::string::npos)
                trace_plan_build_recorded = true;
            for (const char* phase : {
                "cpp.component-tier.jit-feedback-threshold",
                "cpp.component-tier.trace-feedback-threshold",
                "cpp.component-tier.trace-backedge-threshold",
                "cpp.component-tier.trace-async-resume-threshold",
            }) {
                if (line.find(std::string("\"phase\":\"") + phase + "\"") != std::string::npos)
                    ++tier_threshold_records;
            }
            for (const char* phase : {
                "cpp.component-tier.trace-feedback-threshold.value.128",
                "cpp.component-tier.trace-backedge-threshold.value.64",
                "cpp.component-tier.trace-async-resume-threshold.value.32",
            }) {
                if (line.find(std::string("\"phase\":\"") + phase + "\"") != std::string::npos)
                    ++trace_threshold_value_records;
            }
            for (const char* phase : {
                "cpp.component-tier.jit-task-attempt",
                "cpp.component-tier.jit-ticketless-attempt",
                "cpp.component-tier.jit-ticketless-failed",
                "cpp.component-tier.jit-submit-failed",
                "cpp.component-tier.jit-ticketless-submit-failed",
                "cpp.component-tier.jit-task-retired",
                "cpp.component-tier.jit-ticketless-retired",
                "cpp.component-tier.jit-ticketless-published",
            }) {
                if (line.find(std::string("\"phase\":\"") + phase + "\"") != std::string::npos)
                    ++jit_lifecycle_records;
            }
            if (line.find("\"phase\":\"cpp.component-tier.jit-published\"") !=
                std::string::npos) {
                ++jit_published_records;
                jit_published_retained_timestamp = line.find("\"elapsed_ms\":") !=
                        std::string::npos &&
                    line.find("\"duration_ms\":2.750") != std::string::npos;
            }
            for (const char* phase : {
                "cpp.lowering.dependencies.discover-provider",
                "cpp.lowering.dependencies",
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
                "cpp.admission.link-closure",
                "cpp.admission.linked-publication",
                "cpp.admission.functions",
                "cpp.admission.cfg-copy-validate",
                "cpp.admission.cfg-dominance-borrow",
            }) {
                if (line.find(std::string("\"phase\":\"") + phase + "\"") != std::string::npos) {
                    if (repeated) admission_profile_repeats += integer_field(line, "count");
                    else ++admission_profile_records;
                }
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
        assert(trace_plan_build_recorded);
        assert(tier_threshold_records == 4);
        assert(jit_publication_records == 1 && jit_publication_repeats == 2);
        assert(native_promotion_records == 1 && native_promotion_repeats == 1);
        assert(jit_failure_category_records == 1 && jit_failure_category_repeats == 3);
        assert(jit_failure_function_recorded && jit_failure_function_repeats == 1);
        assert(jit_failure_function_overflow_recorded && jit_failure_function_overflow_count == 2);
        assert(trace_no_region_function_recorded && trace_no_region_function_repeats == 1);
        assert(trace_no_region_function_overflow_recorded &&
               trace_no_region_function_overflow_count == 3);
        assert(jit_feedback_records == 1 && jit_feedback_repeats == 2);
        assert(optimized_feedback_records == 1 && optimized_feedback_repeats == 3);
        assert(backedge_feedback_records == 1 && backedge_feedback_repeats == 2);
        assert(async_feedback_records == 1 && async_feedback_repeats == 4);
        assert(trace_accounting_records + trace_accounting_repeats == 26);
        assert(trace_threshold_value_records == 3);
        assert(jit_lifecycle_records == 8);
        assert(jit_published_records == 1 && jit_published_retained_timestamp);
        assert(dependency_profile_records == 7);
        assert(admission_profile_records == 5 && admission_profile_repeats == 2);
        assert(artifact_profile_records == 22);
    }
    input.close();
    std::filesystem::remove(trace_path);
    return 0;
}
