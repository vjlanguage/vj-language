#include "vj/cpp_product_runner.h"
#include "vj/process_args.hpp"
#include "vj/runtime/env_file.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/version.hpp"
#include "vj/standalone_program.hpp"
#include "vj/standalone_bundle.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

const std::array<std::uint8_t, 32>& vj_run_paired_producer() noexcept;

namespace {

constexpr auto usage = "Usage: vj-run [--no-env | --env-file PATH] [--sqlite-profile=PROFILE] program.vjp [-- arguments]\n";

int fail(const char* error) {
    std::fprintf(stderr, "Error: %s\n", error);
    return 1;
}

struct Trace {
    vj::runtime::StartupTraceState state;
    Trace() { vj::runtime::startup_trace_init(&state); }
    ~Trace() { vj::runtime::startup_trace_close(&state); }
    static void event(void* context, const char* phase, double milliseconds) {
        auto& trace = *static_cast<Trace*>(context);
        vj::runtime::startup_trace_event(&trace.state, phase, milliseconds);
    }
};

} // namespace

int main(int argc, char** argv) try {
    const auto self = vj::standalone::self_path();
    std::string standalone_error;
    const auto embedded = vj::standalone::read(self.c_str(), standalone_error);
    if (!standalone_error.empty()) return fail(standalone_error.c_str());
    if (!embedded && argc == 2) {
        const std::string_view option(argv[1]);
        if (option == "--help" || option == "-h" || option == "help") {
            std::fputs(usage, stdout);
            return 0;
        }
        if (option == "--version" || option == "-V" || option == "version") {
            std::puts("vj-run " VJ_VERSION_STRING);
            return 0;
        }
    }

    const char* env_file = std::getenv("VJ_ENV_FILE");
    bool no_env = false;
    auto storage = VjCppSqliteProfile::RollbackFull;
    int index = 1;
    for (; !embedded && index < argc; ++index) {
        const std::string_view option(argv[index]);
        if (option.empty() || option.front() != '-') break;
        if (option == "--no-env") no_env = true;
        else if (option == "--env-file" && index + 1 < argc) env_file = argv[++index];
        else if (option.starts_with("--sqlite-profile=")) {
            const auto profile = option.substr(sizeof("--sqlite-profile=") - 1);
            if (profile == "rollback-full") storage = VjCppSqliteProfile::RollbackFull;
            else if (profile == "rollback-persist-full") storage = VjCppSqliteProfile::RollbackPersistFull;
            else if (profile == "wal-full-local") storage = VjCppSqliteProfile::WalFullLocal;
            else return fail("invalid SQLite profile");
        } else return fail("unknown vj-run option");
    }
    if (!embedded && index == argc) {
        std::fputs(usage, stderr);
        return 1;
    }
    const char* artifact = embedded ? self.c_str() : argv[index++];
    if (!embedded && index < argc && std::string_view(argv[index]) == "--") ++index;

    if (!no_env) {
        const auto entry = embedded ? std::filesystem::canonical(artifact) : std::filesystem::path(artifact);
        const auto path = env_file ? std::filesystem::path(env_file) : vj::runtime::entry_env_file(entry);
        std::string error;
        if (!vj::runtime::load_env_file(path, env_file != nullptr, error)) return fail(error.c_str());
    }

    vj::standalone::BundleResources resources;
    std::span<const std::uint8_t> payload;
    std::string bundle_entry;
    if (embedded) payload = *embedded;
    if (vj::standalone::Bundle::matches(payload)) {
        const auto bundle = vj::standalone::Bundle::parse(payload);
        const auto application = std::filesystem::path(argv[0]).filename().string();
        if (index < argc && std::string_view(argv[index]) == "--help") {
            std::printf("Usage: %s [", application.c_str());
            for (std::size_t i = 0; i < bundle.programs.size(); ++i) {
                const auto name = bundle.programs[i].name;
                std::printf("%s%.*s", i ? " | " : "", static_cast<int>(name.size()), name.data());
            }
            std::puts("]");
            return 0;
        }
        const auto command = index < argc ? std::string_view(argv[index++]) : bundle.programs.front().name;
        const auto program = std::find_if(bundle.programs.begin(), bundle.programs.end(),
            [command](const auto& entry) { return entry.name == command; });
        if (program == bundle.programs.end()) return fail("unknown application command; see --help");
        if (program->bytes.empty()) return fail("empty application bundle program");
        payload = program->bytes;
        bundle_entry = std::filesystem::canonical(self).string();
        if (program == bundle.programs.begin()) resources.mount(bundle.resources);
    }

    Trace trace;
    const auto trace_event = trace.state.output ? Trace::event : nullptr;
    char error[1024]{};
    std::string entry_source;
    bool aot = false;
    auto program = vj_cpp_product_read_paired_artifact(artifact, vj_run_paired_producer(),
        entry_source, error, sizeof(error), trace_event, &trace, &aot, nullptr, nullptr,
        payload);
    if (!program) return fail(error);
    if (aot) return fail("vj-run requires an ordinary checked program artifact");

    std::vector<char*> arguments{embedded ? argv[0] : entry_source.data()};
    for (; index < argc; ++index) arguments.push_back(argv[index]);
    vj_process_args_set(static_cast<int>(arguments.size()), arguments.data());

    const auto status = vj_cpp_product_run_process(std::move(program), bundle_entry.empty() ? entry_source.c_str() : bundle_entry.c_str(),
        error, sizeof(error), trace_event, &trace, true, storage);
    return status ? *status : fail(error);
} catch (const std::exception& exception) {
    return fail(exception.what());
}
