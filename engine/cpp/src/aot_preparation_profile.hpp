#pragma once

#include <array>
#include "vj/compilation_timeline.hpp"
#include <limits>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#if defined(_WIN32)
#include <process.h>
#endif

namespace vj::engine::cpp {

// Diagnostic-only inclusive scopes. File output occurs after measured phases.
// Missing or failed output invalidates acquisition; it never selects execution.
class AotPreparationProfile final {
public:
    enum class NativeCategory : std::size_t {
        SemanticControl, FrameBaseReload, FrameValueAccess, InitializedFlags,
        CursorPublication, ResumeDispatch, HostCallback, PhiTransfer,
        PrologueEpilogue, Census, Count
    };
    enum class Phase : std::size_t {
        BodyMaterialization, RootPreparation, OwnerCreation, CatalogCompilation,
        SourceBinding, EntryPublication, IrConstruction, ModuleVerification,
        TargetSetup, MachineObjectGeneration, ObjectLoadingLookup, NativeEmission, CodeMemoryAdmission, Count
    };
    class Scope final {
    public:
        Scope(AotPreparationProfile& profile, Phase phase) noexcept
            : profile_(profile), phase_(phase) {
            if (profile_.enabled()) {
                profile_.assert_owner();
                started_ = CompilationTimeline::monotonic();
                cpu_started_ = CompilationTimeline::thread_cpu();
            }
        }
        ~Scope() {
            if (!profile_.enabled()) return;
            profile_.assert_owner();
            const auto cpu_end = CompilationTimeline::thread_cpu();
            const auto end = CompilationTimeline::monotonic();
            if (cpu_end < cpu_started_ || end < started_)
                invalid("phase clock decreased");
            const auto index = static_cast<std::size_t>(phase_);
            add(profile_.walls_[index], end - started_);
            add(profile_.cpus_[index], cpu_end - cpu_started_);
            add(profile_.calls_[index], 1);
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    private:
        AotPreparationProfile& profile_;
        Phase phase_;
        std::uint64_t started_ = 0, cpu_started_ = 0;
    };

    explicit AotPreparationProfile(const char* scope) noexcept
        : path_(std::getenv("VJ_CPP_AOT_PREPARATION_PROFILE_FILE")), scope_(scope) {
        if (enabled()) {
            owner_ = std::this_thread::get_id();
            started_ = CompilationTimeline::monotonic();
            cpu_started_ = CompilationTimeline::thread_cpu();
        }
    }
    ~AotPreparationProfile() {
        if (!enabled()) return;
        assert_owner();
        const auto cpu_end = CompilationTimeline::thread_cpu();
        const auto end = CompilationTimeline::monotonic();
        if (cpu_end < cpu_started_ || end < started_) invalid("owner clock decreased");
        const auto cpu = cpu_end - cpu_started_;
        const double total = milliseconds(end - started_);
        FILE* output = std::fopen(path_, "a");
        if (!output) { output_failure(); return; }
        constexpr std::array<const char*, static_cast<std::size_t>(Phase::Count)> names{
            "body_materialization", "root_preparation", "owner_creation", "catalog_compilation",
            "source_binding", "entry_publication", "ir_construction", "module_verification",
            "target_setup", "machine_object_generation", "object_loading_lookup", "native_emission", "code_memory_admission"
        };
        bool failed = std::fprintf(output,
            "{\"schema\":5,\"scope\":\"%s\",\"emitter\":\"%s\",\"completed\":%s,\"total_ms\":%.6f,"
            "\"wall_clock\":\"%s\",\"cpu_clock\":\"CLOCK_THREAD_CPUTIME_ID\",\"pid\":%u,\"start_ns\":\"%llu\",\"end_ns\":\"%llu\",\"thread_cpu_ns\":\"%llu\",\"thread_cpu_ms\":%.6f,"
            "\"functions\":%llu,\"llvm_blocks\":%llu,\"llvm_instructions\":%llu,"
            "\"object_bytes\":%llu,\"checked_blocks\":%llu,\"checked_instructions\":%llu,"
            "\"assembly_bytes\":%llu,\"native_instructions\":%llu,\"dispatch_tables\":%llu,\"dispatch_table_bytes\":%llu,\"phase_ms\":{", scope_, emitter, completed_ ? "true" : "false",
            total, wall_clock_name(), process_id(), static_cast<unsigned long long>(started_),
            static_cast<unsigned long long>(end), static_cast<unsigned long long>(cpu), milliseconds(cpu),
            static_cast<unsigned long long>(functions),
            static_cast<unsigned long long>(llvm_blocks),
            static_cast<unsigned long long>(llvm_instructions),
            static_cast<unsigned long long>(object_bytes),
            static_cast<unsigned long long>(checked_blocks),
            static_cast<unsigned long long>(checked_instructions),
            static_cast<unsigned long long>(assembly_bytes),
            static_cast<unsigned long long>(native_instructions),
            static_cast<unsigned long long>(dispatch_tables),
            static_cast<unsigned long long>(dispatch_table_bytes)) < 0;
        for (std::size_t index = 0; index < names.size(); ++index)
            failed = (std::fprintf(output, "%s\"%s\":%.6f", index ? "," : "",
                names[index], milliseconds(walls_[index])) < 0) || failed;
        failed = (std::fputs("},\"phase_thread_cpu_ms\":{", output) == EOF) || failed;
        for (std::size_t index = 0; index < names.size(); ++index)
            failed = (std::fprintf(output, "%s\"%s\":%.6f", index ? "," : "",
                names[index], milliseconds(cpus_[index])) < 0) || failed;
        failed = (std::fputs("},\"phase_samples\":{", output) == EOF) || failed;
        for (std::size_t index = 0; index < names.size(); ++index)
            failed = (std::fprintf(output, "%s\"%s\":{\"calls\":%llu,\"wall_ns\":\"%llu\",\"thread_cpu_ns\":\"%llu\"}",
                index ? "," : "", names[index], static_cast<unsigned long long>(calls_[index]),
                static_cast<unsigned long long>(walls_[index]), static_cast<unsigned long long>(cpus_[index])) < 0) || failed;
        failed = (std::fprintf(output, "},\"native_counts_available\":%s,\"native_categories\":{", native_counts_available ? "true" : "false") < 0) || failed;
        constexpr std::array category_names{
            "semantic_control", "frame_base_reload", "frame_value_access",
            "initialized_flags", "cursor_publication", "resume_dispatch",
            "host_callback", "phi_transfer", "prologue_epilogue", "census"
        };
        static_assert(category_names.size() == static_cast<std::size_t>(NativeCategory::Count));
        for (std::size_t index = 0; index < category_names.size(); ++index)
            failed = (std::fprintf(output, "%s\"%s\":%llu", index ? "," : "",
                category_names[index], static_cast<unsigned long long>(native_categories[index])) < 0) || failed;
        failed = (std::fputs("}}\n", output) == EOF) || failed;
        failed = (std::fclose(output) != 0) || failed;
        if (failed) output_failure();
    }
    [[nodiscard]] bool enabled() const noexcept { return path_ && path_[0] != '\0'; }
    void complete() noexcept { completed_ = true; }
    AotPreparationProfile(const AotPreparationProfile&) = delete;
    AotPreparationProfile& operator=(const AotPreparationProfile&) = delete;

    bool native_counts_available = true;
    std::uint64_t functions = 0;
    std::uint64_t llvm_blocks = 0;
    std::uint64_t llvm_instructions = 0;
    std::uint64_t object_bytes = 0;
    std::uint64_t checked_blocks = 0;
    std::uint64_t checked_instructions = 0;
    std::uint64_t assembly_bytes = 0;
    std::uint64_t native_instructions = 0;
    std::uint64_t dispatch_tables = 0;
    std::uint64_t dispatch_table_bytes = 0;
    // Disjoint static emission counts, not executed instruction or CPU counts.
    std::array<std::uint64_t, static_cast<std::size_t>(NativeCategory::Count)> native_categories{};
    const char* emitter = "runtime";
private:
    static double milliseconds(std::uint64_t nanoseconds) noexcept {
        return static_cast<double>(nanoseconds) / 1e6;
    }
    static void add(std::uint64_t& target, std::uint64_t value) noexcept {
        if (value > std::numeric_limits<std::uint64_t>::max() - target)
            invalid("phase counter overflow");
        target += value;
    }
    [[noreturn]] static void invalid(const char* message) noexcept {
        std::fprintf(stderr, "AOT preparation observation invalid: %s\n", message);
        std::abort();
    }
    void assert_owner() const noexcept {
        if (std::this_thread::get_id() != owner_) invalid("scope crossed its owner thread");
    }
    static const char* wall_clock_name() noexcept {
#if defined(__APPLE__)
        return "mach_continuous_time_ns";
#elif defined(_WIN32)
        return "unqualified_windows";
#else
        return "CLOCK_MONOTONIC_ns";
#endif
    }
    static std::uint32_t process_id() noexcept {
#if defined(_WIN32)
        return static_cast<std::uint32_t>(::_getpid());
#else
        return static_cast<std::uint32_t>(::getpid());
#endif
    }
    static void output_failure() noexcept {
        std::fputs("AOT preparation profile output failed; diagnostic acquisition is invalid\n", stderr);
    }
    const char* path_;
    const char* scope_;
    bool completed_ = false;
    std::thread::id owner_{};
    std::uint64_t started_ = 0, cpu_started_ = 0;
    std::array<std::uint64_t, static_cast<std::size_t>(Phase::Count)> walls_{}, cpus_{}, calls_{};
};

} // namespace vj::engine::cpp
