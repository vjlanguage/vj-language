#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/cpp_product_runner.h"
#include "vj/standalone_program.hpp"
#include "vj/checked_program_artifact.hpp"
#include "vj/lexer.hpp"
#include "vj/module.hpp"
#include "module/package_resolver.hpp"
#include "vj/package_compilation.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/platform.hpp"
#include "vj/preprocessor.hpp"
#include "vj/process_args.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include "vj/runtime/env_file.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/token.hpp"
#include "vj/type.hpp"
#include "vj/version.hpp"
#include "../engine/cpp/src/cpp_product_diagnostics.hpp"
#include "utils/vj_alloc.hpp"
// The release CLI must relink when the unified component-tier runtime changes.

#include <array>
#include <charconv>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <exception>
#include <new>
#include <algorithm>
#include <string>
#include <vector>
#include <fstream>
#include <set>
#include <thread>
#include <sodium.h>
#if defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#endif

#ifndef VJ_SEMANTIC_INPUT_FINGERPRINT
#define VJ_SEMANTIC_INPUT_FINGERPRINT ""
#endif

#include "frontend.hpp"

namespace {

using vj::compiler::Frontend;

struct Trace {
    vj::runtime::StartupTraceState state;
    Trace() { vj::runtime::startup_trace_init(&state); }
    ~Trace() { vj::runtime::startup_trace_close(&state); }
    static void event(void* context, const char* phase, double milliseconds) {
        auto& trace = *static_cast<Trace*>(context);
        vj::runtime::startup_trace_event(&trace.state, phase, milliseconds);
    }
    static void process_event(void*, const char* phase, double milliseconds) {
        vj::runtime::startup_trace_process_event(phase, milliseconds);
    }
};


void help() {
    std::puts(VJ_CLI_VERSION_LINE "\nUsage: vj run <file.vj|program.vjp> [-- arguments]\n"
        "       vj build <file.vj> --emit program -o <program.vjp>\n"
        "       vj build <file.vj> --emit executable [--aot] -o <binary> (Linux or macOS)\n"
        "       vj build <entry.vj> --emit semantic-interface -o <interfaces.vjsi>\n"
        "       vj build <entry.vj> --emit semantic-pack -o <stdlib.vjsi>\n"
        "       vj check <file.vj>\n       vj lex <file.vj>\n"
        "       vj build-info\n       vj version\n"
        "Run options: --aot and --sqlite-profile=rollback-full|rollback-persist-full|wal-full-local\n"
        "Environment options before the entry: --env-file <path> or --no-env\n"
        "Run loads the entry package's .env defaults; existing process values win.");
}

bool checked_artifact(const char* path) {
    if (std::filesystem::path(path).extension() == ".vjp") return true;
    std::FILE* file = std::fopen(path, "rb");
    if (!file) return false;
    char magic[4]{};
    const bool matched = std::fread(magic, 1, sizeof(magic), file) == sizeof(magic) &&
        std::memcmp(magic, "VJCP", sizeof(magic)) == 0;
    std::fclose(file);
    return matched;
}

void install_arguments(const std::string& path, int argc, char** argv, int argument_start) {
    std::vector<char*> arguments{const_cast<char*>(path.c_str())};
    for (int index = argument_start; index < argc; ++index) arguments.push_back(argv[index]);
    vj_process_args_set(static_cast<int>(arguments.size()), arguments.data());
}

bool sha256_file(const std::string& path, std::string& output) {
    std::FILE* input = std::fopen(path.c_str(), "rb");
    if (!input) return false;
#if defined(__APPLE__)
    CC_SHA256_CTX state;
    CC_SHA256_Init(&state);
#else
    crypto_hash_sha256_state state{};
    crypto_hash_sha256_init(&state);
#endif
    std::array<unsigned char, 65536> buffer{};
    while (const auto count = std::fread(buffer.data(), 1, buffer.size(), input)) {
#if defined(__APPLE__)
        CC_SHA256_Update(&state, buffer.data(), count);
#else
        crypto_hash_sha256_update(&state, buffer.data(), count);
#endif
    }
    const bool clean = std::ferror(input) == 0;
    std::fclose(input);
    if (!clean) return false;
    std::array<unsigned char, crypto_hash_sha256_BYTES> digest{};
#if defined(__APPLE__)
    CC_SHA256_Final(digest.data(), &state);
#else
    crypto_hash_sha256_final(&state, digest.data());
#endif
    output.clear();
    output.reserve(digest.size() * 2);
    char encoded[3]{};
    for (const auto byte : digest) {
        std::snprintf(encoded, sizeof(encoded), "%02x", byte);
        output.append(encoded);
    }
    return true;
}

// CheckedProgramArtifact authenticates its payload with the digest field
// itself zeroed/excluded.  The package sidecar stores that same canonical
// content digest so a trusted immutable package can skip rereading the whole
// payload through SHA-256 during ordinary startup.
bool sha256_checked_artifact_content(const std::string& path, std::string& output) {
    std::FILE* input = std::fopen(path.c_str(), "rb");
    if (!input) return false;
#if defined(__APPLE__)
    CC_SHA256_CTX state;
    CC_SHA256_Init(&state);
#else
    crypto_hash_sha256_state state{};
    crypto_hash_sha256_init(&state);
#endif
    std::array<unsigned char, 65536> buffer{};
    std::size_t offset = 0;
    while (const auto count = std::fread(buffer.data(), 1, buffer.size(), input)) {
        const std::size_t begin = offset;
        const std::size_t end = offset + count;
        const auto update = [&](std::size_t range_begin, std::size_t range_end) {
            if (range_end <= range_begin) return;
#if defined(__APPLE__)
            CC_SHA256_Update(&state, buffer.data() + (range_begin - begin),
                static_cast<CC_LONG>(range_end - range_begin));
#else
            crypto_hash_sha256_update(&state, buffer.data() + (range_begin - begin),
                range_end - range_begin);
#endif
        };
        if (begin < 56) update(begin, std::min(end, std::size_t{56}));
        if (end > 88) update(std::max(begin, std::size_t{88}), end);
        offset = end;
    }
    const bool clean = std::ferror(input) == 0;
    std::fclose(input);
    if (!clean || offset < 88) return false;
    std::array<unsigned char, crypto_hash_sha256_BYTES> digest{};
#if defined(__APPLE__)
    CC_SHA256_Final(digest.data(), &state);
#else
    crypto_hash_sha256_final(&state, digest.data());
#endif
    output.clear();
    output.reserve(digest.size() * 2);
    char encoded[3]{};
    for (const auto byte : digest) {
        std::snprintf(encoded, sizeof(encoded), "%02x", byte);
        output.append(encoded);
    }
    return true;
}

struct CheckedPackageSourceMetadata {
    std::uintmax_t size = 0;
    std::int64_t mtime = 0;
};

struct CheckedPackageArtifactMetadata {
    std::uintmax_t size = 0;
    std::int64_t mtime = 0;
    std::string digest;
};

bool checked_package_source_metadata(const std::string& path,
                                     CheckedPackageSourceMetadata& metadata) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error) || error) return false;
    metadata.size = std::filesystem::file_size(path, error);
    if (error) return false;
    const auto time = std::filesystem::last_write_time(path, error);
    if (error) return false;
    metadata.mtime = std::chrono::duration_cast<std::chrono::nanoseconds>(
        time.time_since_epoch()).count();
    return true;
}

std::string canonical_path(std::string_view path) {
    std::error_code error;
    const auto value = std::filesystem::weakly_canonical(std::filesystem::path(path), error);
    return error ? std::string{} : value.string();
}

std::string checked_package_manifest_path(const std::string& artifact) {
    return artifact + ".manifest";
}

template<class Integer>
bool parse_input_integer(std::string_view text, Integer& value) {
    if (text.empty()) return false;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

bool valid_input_digest(std::string_view text) {
    if (text.size() != 64) return false;
    for (const auto ch : text) if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return false;
    return true;
}

std::string encode_input(std::string_view bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2);
    for (unsigned char ch : bytes) { result += digits[ch >> 4]; result += digits[ch & 15]; }
    return result;
}

bool decode_input(std::string_view encoded, std::string& output) {
    if (encoded.size() % 2 || encoded.size() > 32768) return false;
    output.clear();
    auto nibble = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        return -1;
    };
    for (std::size_t index = 0; index < encoded.size(); index += 2) {
        const auto high = nibble(encoded[index]), low = nibble(encoded[index + 1]);
        if (high < 0 || low < 0 || (high == 0 && low == 0)) return false;
        output += static_cast<char>((high << 4) | low);
    }
    return true;
}

std::vector<std::string_view> input_fields(std::string_view line) {
    std::vector<std::string_view> result;
    for (;;) {
        const auto separator = line.find('\t');
        result.push_back(line.substr(0, separator));
        if (separator == std::string_view::npos) break;
        line.remove_prefix(separator + 1);
    }
    return result;
}

bool write_checked_package_manifest(const std::string& artifact, const std::string& entry,
                                    const VJModuleLoader* loader, std::string& error) {
    error.clear();
    if (!loader || !loader->cache) { error = "checked package manifest has no module cache"; return false; }
    std::set<std::string> sources;
    sources.insert(entry);
    for (std::size_t index = 0; index < loader->cache->module_count; ++index) {
        const auto* module = loader->cache->module_list[index];
        if (!module || !module->resolved_path) continue;
        const auto source = canonical_path(module->resolved_path);
        std::error_code stat_error;
        if (!source.empty() && std::filesystem::is_regular_file(source, stat_error) && !stat_error)
            sources.insert(source);
    }
    VjResolutionInputs resolution;
    if (!module_loader_resolution_inputs(loader, resolution) || resolution.edges.empty()) {
        error = "checked package has no authorized resolution inputs";
        return false;
    }
    for (const auto& [root, admitted] : resolution.manifests) {
        VjPackageManifest current;
        if (!vj_package_manifest_read(admitted->source_path, current, error) ||
            current.source_bytes != admitted->source_bytes) {
            error = "manifest changed during checked package compilation: " + root;
            return false;
        }
        sources.insert(admitted->source_path);
    }
    std::vector<std::pair<std::string, std::string>> records;
    for (const auto& source : sources) {
        std::string digest;
        if (!sha256_file(source, digest)) {
            error = "checked package manifest could not fingerprint source: " + source;
            return false;
        }
        records.emplace_back(source, std::move(digest));
    }
    const auto manifest = checked_package_manifest_path(artifact);
    const auto generation = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto temporary = manifest + ".tmp-" + std::to_string(generation);
    std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
    if (!output) { error = "checked package manifest could not be opened"; return false; }
    CheckedPackageSourceMetadata artifact_metadata;
    if (!checked_package_source_metadata(artifact, artifact_metadata)) {
        error = "checked package manifest could not stat artifact";
        return false;
    }
    std::string artifact_digest;
    if (!sha256_checked_artifact_content(artifact, artifact_digest)) {
        error = "checked package manifest could not fingerprint artifact";
        return false;
    }
    output << "format=vj-checked-package/v4\nentry=" << encode_input(entry) << '\n';
    output << "resolution-count=" << resolution.edges.size() << '\n';
    output << "manifest-count=" << resolution.manifests.size() << '\n';
    for (const auto& [root, manifest_input] : resolution.manifests)
        output << "manifest\t" << encode_input(root) << '\t'
               << encode_input(manifest_input->source_path) << '\n';
    for (const auto& edge : resolution.edges)
        output << "resolution\t" << encode_input(edge.project_root) << '\t'
               << encode_input(edge.importer) << '\t' << encode_input(edge.specifier) << '\t'
               << encode_input(edge.target) << '\n';
    output << "artifact\t" << artifact_metadata.size << '\t' << artifact_metadata.mtime
           << '\t' << artifact_digest << '\n';
    for (const auto& [source, digest] : records) {
        CheckedPackageSourceMetadata metadata;
        if (!checked_package_source_metadata(source, metadata)) {
            error = "checked package manifest could not stat source: " + source;
            return false;
        }
        output << "source\t" << encode_input(source) << '\t' << metadata.size << '\t'
               << metadata.mtime << '\t' << digest << '\n';
    }
    output.close();
    if (!output) { error = "checked package manifest could not be written"; return false; }
    std::error_code rename_error;
    std::filesystem::rename(temporary, manifest, rename_error);
    if (rename_error) { std::filesystem::remove(temporary); error = rename_error.message(); return false; }
    return true;
}

bool read_checked_package_manifest(const std::string& artifact, const std::string& entry,
                                   std::string& error) {
    error.clear();
    std::ifstream input(checked_package_manifest_path(artifact), std::ios::binary);
    if (!input) return false;
    std::string line, format, recorded_entry;
    bool entry_seen = false;
    bool artifact_seen = false;
    std::set<std::string> seen;
    std::vector<VjResolutionEdge> edges;
    std::map<std::string, std::string> manifest_inputs;
    std::set<std::tuple<std::string, std::string, std::string, std::string>> edge_keys;
    std::string resolution_count, manifest_count;
    bool resolution_count_seen = false, manifest_count_seen = false;
    std::array<char, 131073> line_buffer{};
    std::size_t acquired_bytes = 0, acquired_records = 0;
    while (input.getline(line_buffer.data(), line_buffer.size())) {
        acquired_bytes += static_cast<std::size_t>(input.gcount());
        if (acquired_bytes > 16 * 1024 * 1024 || ++acquired_records > 200000 ||
            edges.size() > 100000 || seen.size() > 100000 || manifest_inputs.size() > 100000) return false;
        line.assign(line_buffer.data(), static_cast<std::size_t>(input.gcount()) - (input.eof() ? 0 : 1));
        if (line.starts_with("resolution-count=")) {
            if (resolution_count_seen) return false;
            resolution_count_seen = true;
            resolution_count = line.substr(17);
            continue;
        }
        if (line.starts_with("manifest-count=")) {
            if (manifest_count_seen) return false;
            manifest_count_seen = true;
            manifest_count = line.substr(15);
            continue;
        }
        if (line.starts_with("manifest\t")) {
            const auto fields = input_fields(line);
            std::string root, path;
            if (fields.size() != 3 || !decode_input(fields[1], root) || root.empty() ||
                !decode_input(fields[2], path) || path.empty() ||
                !manifest_inputs.emplace(root, path).second) return false;
            continue;
        }
        if (line.starts_with("resolution\t")) {
            const auto fields = input_fields(line);
            VjResolutionEdge edge;
            if (fields.size() != 5 || !decode_input(fields[1], edge.project_root) ||
                !decode_input(fields[2], edge.importer) || !decode_input(fields[3], edge.specifier) ||
                !decode_input(fields[4], edge.target) || edge.specifier.empty() || edge.target.empty() ||
                !edge_keys.emplace(edge.project_root, edge.importer, edge.specifier, edge.target).second)
                return false;
            edges.push_back(std::move(edge));
            continue;
        }
        if (line == "format=vj-checked-package/v4") {
            if (!format.empty()) return false; format = line; continue;
        }
        if (line.rfind("entry=", 0) == 0) {
            if (entry_seen) return false;
            entry_seen = true;
            if (!decode_input(std::string_view(line).substr(6), recorded_entry)) return false;
            continue;
        }
        if (line.rfind("artifact\t", 0) == 0) {
            if (artifact_seen || format != "format=vj-checked-package/v4") return false;
            artifact_seen = true;
            const auto first = line.find('\t', 9);
            const auto second = first == std::string::npos ? std::string::npos : line.find('\t', first + 1);
            if (first == std::string::npos || second == std::string::npos || second + 1 >= line.size()) return false;
            std::uintmax_t recorded_size = 0;
            std::int64_t recorded_mtime = 0;
            if (!parse_input_integer(std::string_view(line).substr(9, first - 9), recorded_size) ||
                !parse_input_integer(std::string_view(line).substr(first + 1, second - first - 1), recorded_mtime)) return false;
            const auto recorded_digest = line.substr(second + 1);
            if (!valid_input_digest(recorded_digest)) return false;
            CheckedPackageSourceMetadata current;
            if (!checked_package_source_metadata(artifact, current) ||
                current.size != recorded_size || current.mtime != recorded_mtime) return false;
            // Pair these resolution inputs with the actual checked payload, even
            // when another valid artifact preserves the recorded size and time.
            std::string actual_digest;
            if (!sha256_checked_artifact_content(artifact, actual_digest) ||
                actual_digest != recorded_digest) return false;
            continue;
        }
        if (line.rfind("source\t", 0) != 0) return false;
        const auto first = line.find('\t', 7);
        const auto second = first == std::string::npos ? std::string::npos : line.find('\t', first + 1);
        const auto third = second == std::string::npos ? std::string::npos : line.find('\t', second + 1);
        if (first == std::string::npos || second == std::string::npos || third == std::string::npos ||
            first == 7 || second == first + 1 || third == second + 1 || third + 1 >= line.size()) return false;
        std::string source;
        if (!decode_input(std::string_view(line).substr(7, first - 7), source) || source.empty()) return false;
        std::uintmax_t recorded_size = 0;
        std::int64_t recorded_mtime = 0;
        if (!parse_input_integer(std::string_view(line).substr(first + 1, second - first - 1), recorded_size) ||
            !parse_input_integer(std::string_view(line).substr(second + 1, third - second - 1), recorded_mtime)) return false;
        const auto recorded_digest = line.substr(third + 1);
        if (!seen.insert(source).second || !valid_input_digest(recorded_digest)) return false;
        CheckedPackageSourceMetadata current;
        if (!checked_package_source_metadata(source, current) ||
            current.size != recorded_size || current.mtime != recorded_mtime) return false;
        // Content identity is part of the package contract.  Size and
        // nanosecond mtime are useful diagnostics, but they are not sufficient
        // invalidation keys: a source edit can preserve both values.  Mature
        // package systems use an input fingerprint before reusing compiled
        // output, so every ordinary launch verifies the recorded digest.
        std::string current_digest;
        if (!sha256_file(source, current_digest) || current_digest != recorded_digest) return false;
    }
    if (!input.eof() || format.empty() || !entry_seen || recorded_entry != entry ||
        !artifact_seen || seen.find(entry) == seen.end() || edges.empty() ||
        resolution_count != std::to_string(edges.size()) ||
        manifest_count != std::to_string(manifest_inputs.size())) return false;
    VjPackageResolutionSession replay;
    auto replay_edge = [&](const VjResolutionEdge& edge) {
        if (!seen.contains(edge.target) || (!edge.importer.empty() && !seen.contains(edge.importer)))
            return false;
        const VjPackageResolverConfig config{edge.project_root.empty() ? nullptr : edge.project_root.c_str(),
                                           nullptr, 0, &replay};
        std::array<char, 16384> target{};
        return vj_package_resolve(&config, edge.specifier.c_str(),
                                  edge.importer.empty() ? nullptr : edge.importer.c_str(),
                                  target.data(), target.size()) && edge.target == target.data();
    };
    const auto entry_edge = std::find_if(edges.begin(), edges.end(), [&](const auto& edge) {
        return edge.importer.empty() && edge.target == entry;
    });
    if (entry_edge == edges.end() || !replay_edge(*entry_edge)) return false;
    for (const auto& edge : edges) if (!replay_edge(edge)) return false;
    const auto fresh = replay.snapshot_inputs();
    if (fresh.manifests.size() != manifest_inputs.size()) return false;
    for (const auto& [root, manifest] : fresh.manifests) {
        const auto known = manifest_inputs.find(root);
        if (known == manifest_inputs.end() || known->second != manifest->source_path ||
            !seen.contains(manifest->source_path)) return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv) try {
#if defined(__linux__) || defined(__APPLE__)
    const auto self = vj::standalone::self_path();
    std::string standalone_error;
    const auto embedded = vj::standalone::read(self.c_str(), standalone_error);
    if (!standalone_error.empty()) {
        std::fprintf(stderr, "Error: %s\n", standalone_error.c_str());
        return 1;
    }
    if (embedded) {
        const char* executable_path = vj_platform_get_exe_path();
        const char* configured_env = std::getenv("VJ_ENV_FILE");
        const auto env_path = configured_env ? std::filesystem::path(configured_env)
            : vj::runtime::entry_env_file(executable_path ? executable_path : argv[0]);
        if (!vj::runtime::load_env_file(env_path, configured_env != nullptr, standalone_error)) {
            std::fprintf(stderr, "Error: %s\n", standalone_error.c_str());
            return 1;
        }
        Trace trace;
        const auto hook = trace.state.output ? Trace::event : nullptr;
        char error[1024]{};
        std::string entry;
        bool aot = false;
        std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native;
        auto program = vj_cpp_product_read_artifact(self.c_str(), self.c_str(),
            entry, error, sizeof(error), hook, &trace, &aot, &native, nullptr, *embedded);
        if (program) {
            vj_process_args_set(argc, argv);
            if (const auto status = vj_cpp_product_run_process(std::move(program), entry.c_str(),
                    error, sizeof(error), hook, &trace, true, VjCppSqliteProfile::RollbackFull,
                    aot, std::move(native))) return *status;
        }
        std::fprintf(stderr, "Error: %s\n", error);
        return 1;
    }
#endif
    if (argc < 2 || std::strcmp(argv[1], "help") == 0 || std::strcmp(argv[1], "--help") == 0 ||
        std::strcmp(argv[1], "-h") == 0) { help(); return 0; }
    if (std::strcmp(argv[1], "version") == 0 || std::strcmp(argv[1], "--version") == 0 ||
        std::strcmp(argv[1], "-V") == 0) { std::puts(VJ_CLI_VERSION_LINE); return 0; }
    if (std::strcmp(argv[1], "build-info") == 0) {
        std::printf("{\"schema\":\"vj-build-info/v1\",\"executionSolution\":\"%s\",\"startupPolicy\":\"component\","
            "\"buildConfiguration\":{\"target\":\"%s\",\"targetTriple\":\"%s\",\"optimization\":\"%s\","
            "\"linkage\":\"%s\",\"sanitizer\":\"%s\",\"llvmAvailable\":%s}}\n",
            VJ_CPP_EXECUTION_SOLUTION_NAME, VJ_CPP_BUILD_TARGET, VJ_CPP_BUILD_TRIPLE,
            VJ_CPP_BUILD_OPTIMIZATION, VJ_CPP_BUILD_LINKAGE, VJ_CPP_BUILD_SANITIZER,
            VJ_CPP_BUILD_LLVM ? "true" : "false");
        return 0;
    }
    const std::string command = argv[1];
    if (command != "run" && command != "build" && command != "check" && command != "lex") {
        std::fprintf(stderr, "Error: unknown command '%s'\n", argv[1]); return 1;
    }
    const char* input = nullptr;
    const char* output = nullptr;
    const char* emit = "program";
    int argument_start = argc;
    bool run_after = false;
    bool aot_package = false;
    const char* env_file = std::getenv("VJ_ENV_FILE");
    bool no_env = false;
    auto storage = VjCppSqliteProfile::RollbackFull;
    for (int index = 2; index < argc; ++index) {
        const char* argument = argv[index];
        if (std::strcmp(argument, "--") == 0) { argument_start = index + 1; break; }
        if (std::strcmp(argument, "--env-file") == 0 && index + 1 < argc) env_file = argv[++index];
        else if (std::strcmp(argument, "--no-env") == 0) no_env = true;
        else if (command == "build" && std::strcmp(argument, "-o") == 0 && index + 1 < argc) output = argv[++index];
        else if (command == "build" && std::strcmp(argument, "--emit") == 0 && index + 1 < argc) {
            emit = argv[++index];
            if (std::strcmp(emit, "program") != 0 &&
                std::strcmp(emit, "executable") != 0 &&
                std::strcmp(emit, "semantic-pack") != 0 &&
                std::strcmp(emit, "semantic-interface") != 0) {
                std::fprintf(stderr,
                    "Error: build output must be program, executable, semantic-interface, or semantic-pack\n");
                return 1;
            }
        } else if (command == "build" && std::strcmp(argument, "--run") == 0) run_after = true;
        else if ((command == "run" || command == "build") && std::strcmp(argument, "--aot") == 0) aot_package = true;
        else if (command == "run" && std::strncmp(argument, "--sqlite-profile=", 17) == 0) {
            const char* profile = argument + 17;
            if (std::strcmp(profile, "rollback-full") == 0) storage = VjCppSqliteProfile::RollbackFull;
            else if (std::strcmp(profile, "rollback-persist-full") == 0) storage = VjCppSqliteProfile::RollbackPersistFull;
            else if (std::strcmp(profile, "wal-full-local") == 0) storage = VjCppSqliteProfile::WalFullLocal;
            else { std::fprintf(stderr, "Error: invalid SQLite profile\n"); return 1; }
        } else if (argument[0] == '-') { std::fprintf(stderr, "Error: unknown option '%s'\n", argument); return 1; }
        else if (!input) {
            input = argument;
            if (command == "run") {
                argument_start = index + 1;
                if (argument_start < argc && std::strcmp(argv[argument_start], "--") == 0) ++argument_start;
                break;
            }
        }
        else { std::fprintf(stderr, "Error: one entry source is required; use imports for dependencies\n"); return 1; }
    }
    if (!input) { help(); return 1; }
    const bool executable_output = command == "build" && std::strcmp(emit, "executable") == 0;
    if (aot_package && command == "build" && std::strcmp(emit, "program") != 0 && !executable_output) {
        std::fprintf(stderr, "Error: --aot requires --emit program or --emit executable\n"); return 1;
    }
    if (executable_output) {
#if !defined(__linux__) && !defined(__APPLE__)
        std::fprintf(stderr, "Error: standalone executable emission requires a Linux or macOS build\n");
        return 1;
#endif
        std::error_code same_file;
        if (!output || std::filesystem::equivalent(input, output, same_file) || run_after) {
            std::fprintf(stderr, "Error: --emit executable requires a separate -o path; launch that file directly\n");
            return 1;
        }
    }
    if(!no_env && (command=="run" || run_after || env_file)){
        std::string error;
        const auto path=env_file ? std::filesystem::path(env_file) : vj::runtime::entry_env_file(input);
        if(!vj::runtime::load_env_file(path,env_file!=nullptr,error)){
            std::fprintf(stderr,"Error: %s\n",error.c_str());return 1;
        }
    }
    Trace trace;
    const auto trace_hook = trace.state.output ? Trace::event : nullptr;
    void* trace_context = trace.state.output ? &trace : nullptr;
    const char* executable = vj_platform_get_exe_path();
    if (!executable || !*executable) executable = argv[0];
    char error[1024]{};
    const auto run_product = [&](std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> program,
                                 const std::string& source_path, bool aot_package,
                                 std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image,
                                 bool signal_shutdown, bool source_launch = false) {
        const auto status = vj_cpp_product_run_process(std::move(program), source_path.c_str(),
            error, sizeof(error), trace_hook, trace_context, signal_shutdown, storage, aot_package,
            std::move(native_image), source_launch);
        if (!status) std::fprintf(stderr, "Error: %s\n", error);
        return status.value_or(1);
    };
#ifndef _WIN32
    constexpr bool standalone = true;
#else
    constexpr bool standalone = false;
#endif
    if (command == "run" && checked_artifact(input)) {
        std::string source_path;
        bool artifact_aot_package = false;
        std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> artifact_native_image;
        const auto artifact_trace_hook = std::getenv("VJ_STARTUP_TRACE_FILE")
            ? Trace::process_event : nullptr;
        vj::engine::cpp::product_detail::StartupPhaseTimer artifact_load_phase(
            artifact_trace_hook, nullptr, "artifact.load");
        auto program = vj_cpp_product_read_artifact(input, executable, source_path, error, sizeof(error),
            artifact_trace_hook, nullptr, &artifact_aot_package, &artifact_native_image);
        artifact_load_phase.finish();
        if (!program) { std::fprintf(stderr, "Error: %s\n", error); return 1; }
        install_arguments(source_path, argc, argv, argument_start);
        return run_product(program, source_path, artifact_aot_package,
            std::move(artifact_native_image), standalone);
    }
    // A checked program is the normal package form for source launches when
    // its authenticated source manifest still matches the complete reachable
    // source set. Source-cold diagnostics explicitly disable this handoff via
    // VJ_RUN_USE_ADJACENT_ARTIFACT=0.
    const char* use_adjacent_artifact = std::getenv("VJ_RUN_USE_ADJACENT_ARTIFACT");
    if (command == "run" && std::filesystem::path(input).extension() == ".vj" &&
        (!use_adjacent_artifact || std::strcmp(use_adjacent_artifact, "0") != 0)) {
        const auto entry = canonical_path(input);
        auto artifact_path = std::filesystem::path(entry);
        artifact_path.replace_extension(".vjp");
        std::string manifest_error;
        const auto manifest_started = std::chrono::steady_clock::now();
        const bool manifest_valid = !entry.empty() &&
            std::filesystem::is_regular_file(artifact_path) &&
            read_checked_package_manifest(artifact_path.string(), entry, manifest_error);
        if (trace_hook) {
            trace_hook(trace_context, "package.manifest-validate", std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - manifest_started).count());
        }
        if (manifest_valid) {
            std::string source_path;
            bool artifact_aot_package = false;
            std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> artifact_native_image;
            auto program = vj_cpp_product_read_artifact(artifact_path.c_str(), executable,
                source_path, error, sizeof(error), trace_hook, trace_context, &artifact_aot_package,
                &artifact_native_image, nullptr);
            if (program && canonical_path(source_path) == entry) {
                install_arguments(source_path, argc, argv, argument_start);
                return run_product(std::move(program), source_path, artifact_aot_package,
                    std::move(artifact_native_image), standalone);
            }
        }
    }
    const auto extension = std::filesystem::path(input).extension();
    if (extension == ".vjbc" || extension == ".vjimg") {
        std::fprintf(stderr, "Error: retired bytecode/startup images are not executable\n"); return 1;
    }
    Frontend frontend;
    if (!frontend.read(input)) return 1;
    if (command == "lex") {
        Lexer lexer;
        lexer_init(&lexer, frontend.source);
        for (;;) {
            const auto token = lexer_next_token(&lexer);
            std::printf("%s %.*s\n", token_type_to_string(token.type), static_cast<int>(token.length), token.lexeme);
            if (token.type == TOKEN_ERROR) return 1;
            if (token.type == TOKEN_EOF) return 0;
        }
    }
    std::fflush(stdout);
    if (!frontend.check(&Trace::event, &trace)) return 1;
    if (command == "check") return 0;
    if (command == "build") {
        if (std::strcmp(emit, "semantic-pack") == 0 ||
            std::strcmp(emit, "semantic-interface") == 0) {
            std::string default_output = std::filesystem::path(input).replace_extension(".vjsi").string();
            if (!output) output = default_output.c_str();
            auto* loader = frontend.analyzer
                ? static_cast<VJModuleLoader*>(frontend.analyzer->module_loader) : nullptr;
            const auto pack_kind = std::strcmp(emit, "semantic-interface") == 0
                ? VJSemanticPackKind::APPLICATION
                : VJSemanticPackKind::INSTALLED_DEPENDENCIES;
            if (!loader || !module_semantic_pack_write(
                    loader, output, VJ_CLI_VERSION_LINE, VJ_SEMANTIC_INPUT_FINGERPRINT,
                    pack_kind)) {
                std::fprintf(stderr,
                    "Error: semantic interface production failed; inspect the compiler diagnostics above\n");
                return 1;
            }
            std::printf("=== Semantic %s Built ===\n  Interface pack: %s\n",
                pack_kind == VJSemanticPackKind::APPLICATION ? "Interface" : "Pack", output);
            return 0;
        }
        std::string default_output = std::filesystem::path(input).replace_extension(".vjp").string();
        if (!output) output = default_output.c_str();
        auto program = vj_cpp_product_compile(frontend.analyzer, "main", executable, error, sizeof(error), trace_hook, trace_context);
        if (!program || !vj_cpp_product_write_artifact(*program, frontend.path.c_str(), executable,
                output, error, sizeof(error), aot_package, executable_output)) { std::fprintf(stderr, "Error: %s\n", error); return 1; }
        if (executable_output) {
            std::printf("=== Build Succeeded ===\n  Executable: %s\n", output);
            return 0;
        }
        auto* loader = frontend.analyzer
            ? static_cast<VJModuleLoader*>(frontend.analyzer->module_loader) : nullptr;
        std::string manifest_error;
        if (!write_checked_package_manifest(output, frontend.path, loader, manifest_error)) {
            std::snprintf(error, sizeof(error), "%s", manifest_error.c_str());
            std::fprintf(stderr, "Error: %s\n", error); return 1;
        }
        std::printf("=== Build Succeeded ===\n  Checked program: %s\n", output);
        if (!run_after) return 0;
        std::string source_path;
        bool artifact_aot_package = false;
        std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> artifact_native_image;
        auto component = vj_cpp_product_read_artifact(output, executable, source_path, error, sizeof(error),
            trace_hook, trace_context, &artifact_aot_package, &artifact_native_image);
        if (!component) { std::fprintf(stderr, "Error: %s\n", error); return 1; }
        install_arguments(source_path, argc, argv, argument_start);
        return run_product(std::move(component), source_path, artifact_aot_package,
            std::move(artifact_native_image), standalone);
    }
    // `run` is a product command. Source compilation remains available through
    // `check` and `build`; ordinary execution crosses the same authenticated
    // package boundary as an adjacent .vjp launch.
    if (command == "run") {
        std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> artifact_native_image;
        std::string source_path = frontend.path;
        bool artifact_aot_package = false;
        std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> component;
        auto package = vj_cpp_product_compile(frontend.analyzer, "main", executable, error, sizeof(error),
            trace_hook, trace_context, frontend.generation_token());
        component = package
            ? vj_cpp_product_prepare_component(std::move(package), error, sizeof(error), &artifact_native_image,
                trace_hook, trace_context, aot_package)
            : std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram>{};
        artifact_aot_package = aot_package;
        if (!component) {
            std::fprintf(stderr, "Error: %s\n", error);
            return 1;
        }
        // Ordinary `run` executes the in-memory checked source publication.
        // Artifact creation is an explicit `build`/package operation. A
        // hidden background publisher used to lower every deferred body a
        // second time while the product was starting, competing with the
        // runtime and making source-cold startup depend on artifact I/O.
        install_arguments(source_path, argc, argv, argument_start);
        return run_product(std::move(component), source_path, artifact_aot_package,
            std::move(artifact_native_image), standalone, /*source_launch=*/true);
    }
    std::fprintf(stderr, "Error: command did not select an executable package path\n");
    return 1;
}
catch (const std::bad_alloc&) {
    std::fprintf(stderr, "Error: compiler allocation failed\n"); return 1;
} catch (const std::exception& error) {
    std::fprintf(stderr, "Error: %s\n", error.what()); return 1;
}
