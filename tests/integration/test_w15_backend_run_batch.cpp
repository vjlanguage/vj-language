/**
 * @file test_w15_backend_run_batch.cpp
 * @brief Week 15 Day 74 — batch Codegen + VM integration via `vj run`
 */

#include "../test.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdlib>
#include <dirent.h>
#include <sys/syslimits.h>
#include <dirent.h>
#include <sys/unistd.h>
#include <sys/_types/_off_t.h>
#include <sys/_types/_pid_t.h>
#include <sys/signal.h>
#include <sys/_types/_ssize_t.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <limits.h>
#include <cerrno>
#include <cstdint>
#include <fcntl.h>
#include <string>
#include <vector>

namespace {

const char* vj_bin = std::getenv("VJ_VJ_BINARY");
constexpr size_t MAX_PATH_LEN = 512;
const int STRESS_REPEAT_COUNT = 25;
const char* k_stress_lane_owner = "Stage 9 GA launch-gate owner";
const char* k_stress_lane_pass_criteria =
    "stress proofs must be runnable tests with assert-backed checks, standard `func main() -> "
    "int`, and no legacy top-level `main();` double invocation.";
const char* k_historical_vj_run_stress_build_step_name = "test-vj-run-historical-stress";
const char* k_historical_vj_run_stress_build_owner =
    "Stage 9 product owner: named historical `vj run` stress target";
const char* k_imported_module_same_test_stress_runner_owner =
    "Stage 9 product owner: imported-module same-test stress runners";
const char* k_historical_helper_library_stress_owner =
    "Stage 9 historical flake owner: helper-library quick blockers";
const char* k_historical_module_order_stress_owner =
    "Stage 9 historical flake owner: transitive-import module-order flakes";
const char* k_historical_json_native_value_stress_owner =
    "Stage 9 historical flake owner: JSON imported native-value flakes";

enum BatchMode : uint8_t {
    BATCH_MODE_QUICK,
    BATCH_MODE_LONG,
    BATCH_MODE_STRESS,
};

enum BatchSkipReason : uint8_t {
    BATCH_SKIP_NONE,
    BATCH_SKIP_MISSING_PATH,
    BATCH_SKIP_DEBUG,
    BATCH_SKIP_HELPER_LIBRARY,
    BATCH_SKIP_NON_RELEASE_MODULE,
    BATCH_SKIP_FIXTURE_ONLY,
    BATCH_SKIP_STRESS_ONLY,
    BATCH_SKIP_PROFILE,
    BATCH_SKIP_DUPLICATE_PATH_ALIAS,
    BATCH_SKIP_NEGATIVE_FIXTURE,
    BATCH_SKIP_NO_ASSERT,
    BATCH_SKIP_NO_STANDARD_MAIN,
    BATCH_SKIP_LEGACY_TOP_LEVEL_MAIN,
    BATCH_SKIP_DEFERRED_DEBT,
};

enum BatchPolicyMode : uint8_t {
    BATCH_POLICY_QUICK = 1 << 0,
    BATCH_POLICY_LONG = 1 << 1,
    BATCH_POLICY_STRESS = 1 << 2,
};

using BatchPolicyPredicate = bool (*)(const char* path, const char* normalized_path);

struct BatchSelectionPolicy {
    const char* policy_name;
    BatchSkipReason reason;
    int applies_to_modes;
    BatchPolicyPredicate predicate;
};

struct BatchLaneManifest {
    BatchMode mode;
    const char* cli_arg;
    const char* mode_name;
    const char* batch_label;
    const char* build_step_name;
    bool uses_declared_suite_manifest;
};

struct BatchTimeoutPolicyManifest {
    BatchMode mode;
    const char* default_policy_name;
    int default_timeout_sec;
    const char* override_policy_name;
    int override_timeout_sec;
};

struct QuickBatchExclusionManifest {
    const char* path;
    BatchSkipReason reason;
    const char* policy_name;
    const char* rationale;
    const char* coverage_owner;
};

const BatchLaneManifest K_BATCH_LANE_MANIFEST[] = {
    {
        BATCH_MODE_QUICK,
        "quick",
        "quick",
        "quick batch",
        "test-w15-backend",
        false,
    },
    {
        BATCH_MODE_LONG,
        "long",
        "long",
        "long-running batch",
        "test-w15-backend-long",
        false,
    },
    {
        BATCH_MODE_STRESS,
        "stress",
        "stress",
        "stress batch",
        "test-w15-backend-stress",
        true,
    },
};

const BatchTimeoutPolicyManifest K_BATCH_TIMEOUT_POLICY_MANIFEST[] = {
    {
        BATCH_MODE_QUICK,
        "quick integration timeout",
        8,
        nullptr,
        0,
    },
    {
        BATCH_MODE_LONG,
        "long-running integration timeout",
        20,
        "profile fixture timeout",
        60,
    },
    {
        BATCH_MODE_STRESS,
        "stress suite timeout",
        12,
        nullptr,
        0,
    },
};

const QuickBatchExclusionManifest K_QUICK_BATCH_EXCLUSION_MANIFEST[] = {
    {
        "tests/express/testStress.vj",
        BATCH_SKIP_STRESS_ONLY,
        "stress-only path",
        "dedicated stress fixture stays out of the focused quick release lane",
        "test-w15-backend-stress declared suite",
    },
    {
        "tests/express/testNestedRouterStressLoop.vj",
        BATCH_SKIP_STRESS_ONLY,
        "stress-only path",
        "nested-router stress loop stays out of the focused quick release lane",
        "test-w15-backend-stress declared suite",
    },
    {
        "tests/misc/testEdgeLargeFile.vj",
        BATCH_SKIP_DEFERRED_DEBT,
        "deferred synthetic-large proof",
        "synthetic oversized parse fixture stays out of the focused quick release lane",
        "stage11 deferred VJ test debt manifest",
    },
};

BatchMode g_batch_mode = BATCH_MODE_QUICK;

using VjFileList = std::vector<std::string>;

struct BatchSelectionDiagnostics {
    size_t total_candidates = 0;
    size_t selected = 0;
    size_t skipped_missing = 0;
    size_t skipped_debug = 0;
    size_t skipped_helper_library = 0;
    size_t skipped_non_release_module = 0;
    size_t skipped_fixture_only = 0;
    size_t skipped_stress_only = 0;
    size_t skipped_deferred_debt = 0;
    size_t skipped_profile = 0;
    size_t skipped_duplicate_path_alias = 0;
    size_t skipped_negative_fixture = 0;
    size_t skipped_no_assert = 0;
    size_t skipped_no_standard_main = 0;
    size_t skipped_legacy_top_level_main = 0;
    std::string first_skipped_missing_path;
    std::string first_skipped_debug_path;
    std::string first_skipped_helper_library_path;
    std::string first_skipped_non_release_module_path;
    std::string first_skipped_fixture_only_path;
    std::string first_skipped_stress_only_path;
    std::string first_skipped_deferred_debt_path;
    std::string first_skipped_profile_path;
    std::string first_skipped_duplicate_path_alias_path;
    std::string first_skipped_negative_fixture_path;
    std::string first_skipped_no_assert_path;
    std::string first_skipped_no_standard_main_path;
    std::string first_skipped_legacy_top_level_main_path;
};

struct StressDeclarationDiagnostics {
    size_t total_declared = 0;
    size_t runnable = 0;
    size_t missing = 0;
    size_t helper_library = 0;
    size_t non_release_module = 0;
    size_t debug_only = 0;
    size_t profile_fixture = 0;
    size_t duplicate_declaration = 0;
    size_t non_assert_backed = 0;
    size_t non_standard_main = 0;
    size_t legacy_top_level_main = 0;
    std::string first_missing_path;
    std::string first_helper_library_path;
    std::string first_non_release_module_path;
    std::string first_debug_only_path;
    std::string first_profile_fixture_path;
    std::string first_duplicate_declaration_path;
    std::string first_non_assert_backed_path;
    std::string first_non_standard_main_path;
    std::string first_legacy_top_level_main_path;
};

struct ScopedTempPath {
    explicit ScopedTempPath(const std::string& path = std::string()) : path_(path) {}
    ScopedTempPath(const ScopedTempPath&) = delete;
    ScopedTempPath& operator=(const ScopedTempPath&) = delete;

    ~ScopedTempPath() {
        if (!path_.empty()) {
            unlink(path_.c_str());
        }
    }

    void reset(const std::string& next_path) {
        path_ = next_path;
    }

    const std::string& get_path() const { return path_; }

private:
    std::string path_;
};

bool file_contains_assert_call(const char* path);
bool source_contains_assert_call_in_code(const char* source);
bool file_has_standard_main_entrypoint(const char* path);
bool source_contains_standard_main_entrypoint_in_code(const char* source);
bool file_has_legacy_top_level_main_invocation(const char* path);
bool source_contains_legacy_top_level_main_invocation_in_code(const char* source);
const char* first_collected_path_without_standard_main_entrypoint(BatchMode mode);
const char* first_collected_path_with_legacy_top_level_main_invocation(BatchMode mode);
const char* first_debug_stress_path(void);
const char* first_profile_stress_path(void);
const char* first_non_release_test_named_stress_path(void);
bool file_exists(const char* path);
std::string normalize_declared_test_path(const char* path);
std::string normalize_existing_test_path_for_classification(const char* path);
bool is_stress_only_path(const char* path);
bool is_deferred_debt_path(const char* path);
bool is_helper_library_path(const char* path);
const char* path_basename(const char* path);
bool is_release_test_module_path(const char* path);
bool contains_case_insensitive(const char* haystack, const char* needle);
const BatchLaneManifest* batch_lane_manifest(BatchMode mode);
size_t batch_lane_manifest_count(void);
const BatchTimeoutPolicyManifest* batch_timeout_policy_manifest(BatchMode mode);
size_t batch_timeout_policy_manifest_count(void);
const QuickBatchExclusionManifest* quick_batch_exclusion_manifest(void);
size_t quick_batch_exclusion_manifest_count(void);
const char* batch_timeout_policy_name(BatchMode mode, const char* path);
int batch_timeout_policy_seconds(BatchMode mode, const char* path);
const char* batch_lane_build_step_name(BatchMode mode);
const char* batch_lane_batch_label(BatchMode mode);
bool batch_lane_uses_declared_suite_manifest(BatchMode mode);
size_t batch_lane_policy_count(BatchMode mode);
const char* batch_lane_policy_name_at(BatchMode mode, size_t index);
const char* batch_lane_policy_name_for_reason(BatchMode mode, BatchSkipReason reason);
const std::string* batch_selection_first_path_for_reason(
    const BatchSelectionDiagnostics& diagnostics,
    BatchSkipReason reason);
BatchSkipReason batch_selection_primary_blocker_reason(
    const BatchSelectionDiagnostics& diagnostics,
    BatchMode mode);
bool batch_lane_policy_applies_to_mode(const BatchSelectionPolicy& policy, BatchMode mode);
bool policy_missing_path(const char* path, const char* normalized_path);
bool policy_debug_path(const char* path, const char* normalized_path);
bool policy_helper_library_path(const char* path, const char* normalized_path);
bool policy_non_release_module(const char* path, const char* normalized_path);
bool policy_fixture_only_path(const char* path, const char* normalized_path);
bool policy_stress_only_path(const char* path, const char* normalized_path);
bool policy_deferred_debt_path(const char* path, const char* normalized_path);
bool policy_profile_path(const char* path, const char* normalized_path);
bool policy_negative_fixture_path(const char* path, const char* normalized_path);
bool policy_no_assert_path(const char* path, const char* normalized_path);
bool policy_no_standard_main_path(const char* path, const char* normalized_path);
bool policy_legacy_top_level_main_path(const char* path, const char* normalized_path);
bool declared_test_paths_equivalent(const char* left, const char* right);
std::string canonicalize_existing_test_path(const char* path);
bool existing_test_paths_equivalent(const char* left, const char* right);
BatchSkipReason classify_skip_reason(const char* path, BatchMode mode);
void record_skip_reason(BatchSelectionDiagnostics* diagnostics,
                               BatchSkipReason reason,
                               const char* path);
void print_batch_selection_diagnostics(BatchMode mode,
                                              const BatchSelectionDiagnostics& diagnostics);
void collect_stress_declaration_diagnostics(const char* const* paths,
                                                   size_t count,
                                                   StressDeclarationDiagnostics* diagnostics);
bool stress_declaration_diagnostics_has_blockers(
    const StressDeclarationDiagnostics& diagnostics);
void print_stress_declaration_diagnostics(const StressDeclarationDiagnostics& diagnostics);
void record_stress_declaration_primary_blocker(StressDeclarationDiagnostics* diagnostics,
                                                      const char* path);
const char* remember_path_for_report(const std::string& path);

bool is_identifier_char(char ch) {
    return (std::isalnum(static_cast<unsigned char>(ch)) != 0) || ch == '_';
}

bool matches_identifier_token(const char* source, size_t index, const char* token) {
    if (!source || !token) return false;

    const size_t token_len = strlen(token);
    if (strncmp(source + index, token, token_len) != 0) return false;
    if (index > 0 && is_identifier_char(source[index - 1])) return false;
    if (is_identifier_char(source[index + token_len])) return false;
    return true;
}

size_t skip_ascii_whitespace(const char* source, size_t index) {
    if (!source) return index;

    while (source[index] != '\0' &&
           std::isspace(static_cast<unsigned char>(source[index]))) {
        ++index;
    }

    return index;
}

char preceding_significant_char(const char* source, size_t index) {
    if (!source || index == 0) return '\0';

    size_t cursor = index;
    while (cursor > 0) {
        const char ch = source[cursor - 1];
        if (!std::isspace(static_cast<unsigned char>(ch))) {
            return ch;
        }
        --cursor;
    }

    return '\0';
}

bool has_qualified_member_access_before_token(const char* source, size_t index) {
    const char ch = preceding_significant_char(source, index);
    return ch == '.';
}

bool preceding_keyword_is(const char* source, size_t index, const char* keyword) {
    if (!source || !keyword) return false;

    size_t cursor = index;
    while (cursor > 0 && std::isspace(static_cast<unsigned char>(source[cursor - 1]))) {
        --cursor;
    }

    const size_t keyword_len = strlen(keyword);
    if (cursor < keyword_len) return false;

    const size_t start = cursor - keyword_len;
    if (strncmp(source + start, keyword, keyword_len) != 0) return false;
    if (start > 0 && is_identifier_char(source[start - 1])) return false;
    return true;
}

bool ends_with(const char* name, const char* suffix) {
    size_t const name_len = strlen(name);
    size_t const suffix_len = strlen(suffix);
    if (name_len < suffix_len) return false;
    return strcmp(name + name_len - suffix_len, suffix) == 0;
}

bool starts_with_test_prefix(const char* name) {
    if (!name) return false;
    if (strncmp(name, "test_", 5) == 0) return true;
    if (strncmp(name, "test", 4) != 0) return false;

    const unsigned char next = static_cast<unsigned char>(name[4]);
    return (std::isupper(next) != 0) || (std::isdigit(next) != 0);
}

bool is_helper_or_fixture_test_support_basename(const char* name) {
    if (!name || starts_with_test_prefix(name)) {
        return false;
    }
    return ends_with(name, "Helper.vj") || ends_with(name, "HelperLib.vj") ||
           ends_with(name, "Fixture.vj");
}

bool path_has_prefix(const char* path, const char* prefix) {
    size_t const len = strlen(prefix);
    return strncmp(path, prefix, len) == 0 && (path[len] == '/' || path[len] == '\0');
}

bool is_profile_path(const char* path) {
    return path != nullptr &&
           (strstr(path, "_profile.vj") != nullptr || strstr(path, "Profile") != nullptr);
}

bool is_quick_path_timeout_override(const char* path) {
    return path != nullptr && strcmp(path, "tests/express/testDirectHandlers.vj") == 0;
}

const BatchSelectionPolicy K_LONG_AND_QUICK_LANE_POLICIES[] = {
    {
        "missing path",
        BATCH_SKIP_MISSING_PATH,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_missing_path,
    },
    {
        "debug-only module",
        BATCH_SKIP_DEBUG,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_debug_path,
    },
    {
        "helper library module",
        BATCH_SKIP_HELPER_LIBRARY,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_helper_library_path,
    },
    {
        "non-release module",
        BATCH_SKIP_NON_RELEASE_MODULE,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_non_release_module,
    },
    {
        "fixture-only quarantine",
        BATCH_SKIP_FIXTURE_ONLY,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_fixture_only_path,
    },
    {
        "stress-only path",
        BATCH_SKIP_STRESS_ONLY,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_stress_only_path,
    },
    {
        "deferred synthetic-large proof",
        BATCH_SKIP_DEFERRED_DEBT,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_deferred_debt_path,
    },
    {
        "negative semantic fixture",
        BATCH_SKIP_NEGATIVE_FIXTURE,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_negative_fixture_path,
    },
    {
        "quick-only profile path",
        BATCH_SKIP_PROFILE,
        BATCH_POLICY_QUICK,
        policy_profile_path,
    },
    {
        "assert-backed proof requirement",
        BATCH_SKIP_NO_ASSERT,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_no_assert_path,
    },
    {
        "standard main() -> int requirement",
        BATCH_SKIP_NO_STANDARD_MAIN,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_no_standard_main_path,
    },
    {
        "legacy top-level main() double invocation",
        BATCH_SKIP_LEGACY_TOP_LEVEL_MAIN,
        BATCH_POLICY_QUICK | BATCH_POLICY_LONG,
        policy_legacy_top_level_main_path,
    },
};

const BatchLaneManifest* batch_lane_manifest(BatchMode mode) {
    for (const auto& lane : K_BATCH_LANE_MANIFEST) {
        if (lane.mode == mode) {
            return &lane;
        }
    }
    return nullptr;
}

size_t batch_lane_manifest_count(void) {
    return sizeof(K_BATCH_LANE_MANIFEST) / sizeof(K_BATCH_LANE_MANIFEST[0]);
}

const BatchTimeoutPolicyManifest* batch_timeout_policy_manifest(BatchMode mode) {
    for (const auto& policy : K_BATCH_TIMEOUT_POLICY_MANIFEST) {
        if (policy.mode == mode) {
            return &policy;
        }
    }
    return nullptr;
}

size_t batch_timeout_policy_manifest_count(void) {
    return sizeof(K_BATCH_TIMEOUT_POLICY_MANIFEST) / sizeof(K_BATCH_TIMEOUT_POLICY_MANIFEST[0]);
}

const QuickBatchExclusionManifest* quick_batch_exclusion_manifest(void) {
    return K_QUICK_BATCH_EXCLUSION_MANIFEST;
}

size_t quick_batch_exclusion_manifest_count(void) {
    return sizeof(K_QUICK_BATCH_EXCLUSION_MANIFEST) / sizeof(K_QUICK_BATCH_EXCLUSION_MANIFEST[0]);
}

const char* batch_timeout_policy_name(BatchMode mode, const char* path) {
    const BatchTimeoutPolicyManifest* policy = batch_timeout_policy_manifest(mode);
    if (!policy) return nullptr;

    if (policy->override_policy_name && is_profile_path(path)) {
        return policy->override_policy_name;
    }
    return policy->default_policy_name;
}

int batch_timeout_policy_seconds(BatchMode mode, const char* path) {
    const BatchTimeoutPolicyManifest* policy = batch_timeout_policy_manifest(mode);
    if (!policy) return 0;

    if (policy->override_policy_name && is_profile_path(path)) {
        return policy->override_timeout_sec;
    }
    if (mode == BATCH_MODE_QUICK && is_quick_path_timeout_override(path)) {
        return 12;
    }
    return policy->default_timeout_sec;
}

const char* batch_lane_build_step_name(BatchMode mode) {
    const BatchLaneManifest* lane = batch_lane_manifest(mode);
    return lane ? lane->build_step_name : nullptr;
}

const char* batch_lane_batch_label(BatchMode mode) {
    const BatchLaneManifest* lane = batch_lane_manifest(mode);
    return lane ? lane->batch_label : "unknown batch";
}

bool batch_lane_uses_declared_suite_manifest(BatchMode mode) {
    const BatchLaneManifest* lane = batch_lane_manifest(mode);
    return lane ? lane->uses_declared_suite_manifest : false;
}

bool batch_lane_policy_applies_to_mode(const BatchSelectionPolicy& policy, BatchMode mode) {
    if (mode == BATCH_MODE_QUICK) {
        return (policy.applies_to_modes & BATCH_POLICY_QUICK) != 0;
    }
    if (mode == BATCH_MODE_LONG) {
        return (policy.applies_to_modes & BATCH_POLICY_LONG) != 0;
    }
    return (policy.applies_to_modes & BATCH_POLICY_STRESS) != 0;
}

size_t batch_lane_policy_count(BatchMode mode) {
    size_t count = 0;
    for (const auto& policy : K_LONG_AND_QUICK_LANE_POLICIES) {
        if (batch_lane_policy_applies_to_mode(policy, mode)) {
            ++count;
        }
    }
    return count;
}

const char* batch_lane_policy_name_at(BatchMode mode, size_t index) {
    size_t cursor = 0;
    for (const auto& policy : K_LONG_AND_QUICK_LANE_POLICIES) {
        if (!batch_lane_policy_applies_to_mode(policy, mode)) {
            continue;
        }
        if (cursor == index) {
            return policy.policy_name;
        }
        ++cursor;
    }
    return nullptr;
}

const char* batch_lane_policy_name_for_reason(BatchMode mode, BatchSkipReason reason) {
    for (const auto& policy : K_LONG_AND_QUICK_LANE_POLICIES) {
        if (!batch_lane_policy_applies_to_mode(policy, mode)) {
            continue;
        }
        if (policy.reason == reason) {
            return policy.policy_name;
        }
    }
    return nullptr;
}

bool policy_missing_path(const char* path, const char* /*unused*/) {
    return !file_exists(path);
}

bool policy_debug_path(const char* /*path*/, const char* normalized_path) {
    return path_has_prefix(normalized_path, "tests/debug");
}

bool policy_helper_library_path(const char* /*path*/, const char* normalized_path) {
    return is_helper_library_path(normalized_path);
}

bool policy_non_release_module(const char* /*path*/, const char* normalized_path) {
    return !path_has_prefix(normalized_path, "tests/fixtures") &&
           !is_release_test_module_path(normalized_path);
}

bool policy_fixture_only_path(const char* /*path*/, const char* normalized_path) {
    return path_has_prefix(normalized_path, "tests/fixtures");
}

bool policy_stress_only_path(const char* /*path*/, const char* normalized_path) {
    return is_stress_only_path(normalized_path);
}

bool policy_deferred_debt_path(const char* path, const char* /*unused*/) {
    return is_deferred_debt_path(path);
}

bool policy_profile_path(const char* /*unused*/, const char* normalized_path) {
    return is_profile_path(normalized_path);
}

bool policy_negative_fixture_path(const char* /*unused*/, const char* normalized_path) {
    if (!normalized_path) return false;
    if (ends_with(normalized_path, "Invalid.vj") ||
        ends_with(normalized_path, "Forbidden.vj")) return true;

    const char* basename = strrchr(normalized_path, '/');
    basename = basename ? basename + 1 : normalized_path;
    return starts_with_test_prefix(basename) &&
           strncmp(basename, "testInvalid", strlen("testInvalid")) == 0;
}

bool policy_no_assert_path(const char* path, const char* /*unused*/) {
    return !file_contains_assert_call(path);
}

bool policy_no_standard_main_path(const char* path, const char* /*unused*/) {
    return !file_has_standard_main_entrypoint(path);
}

bool policy_legacy_top_level_main_path(const char* path, const char* /*unused*/) {
    return file_has_legacy_top_level_main_invocation(path);
}

bool is_helper_library_path(const char* path) {
    if (path == nullptr) return false;
    if (strncmp(path, "tests/fixtures/", strlen("tests/fixtures/")) == 0) return false;
    const char* basename = path_basename(path);
    return strstr(path, "_helper_lib.vj") != nullptr || strstr(path, "_lib.vj") != nullptr ||
           (basename != nullptr && ends_with(basename, "Lib.vj"));
}

const char* path_basename(const char* path) {
    if (!path) return nullptr;
    const char* slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

bool is_release_test_module_path(const char* path) {
    if (!path) return false;

    const std::string normalized = normalize_declared_test_path(path);
    if (normalized.empty() || !path_has_prefix(normalized.c_str(), "tests")) return false;
    if (path_has_prefix(normalized.c_str(), "tests/fixtures")) return false;

    const char* basename = path_basename(normalized.c_str());
    return (basename != nullptr) && starts_with_test_prefix(basename) &&
           ends_with(basename, ".vj") && !is_helper_or_fixture_test_support_basename(basename);
}

bool contains_case_insensitive(const char* haystack, const char* needle) {
    if (!haystack || !needle || needle[0] == '\0') return false;

    const size_t needle_len = strlen(needle);
    for (size_t i = 0; haystack[i] != '\0'; ++i) {
        size_t j = 0;
        while (haystack[i + j] != '\0' && j < needle_len &&
               std::tolower(static_cast<unsigned char>(haystack[i + j])) ==
                   std::tolower(static_cast<unsigned char>(needle[j]))) {
            ++j;
        }
        if (j == needle_len) {
            return true;
        }
    }

    return false;
}

std::string normalize_declared_test_path(const char* path) {
    if (!path || path[0] == '\0') return "";

    std::string normalized(path);
    while (normalized.size() >= 2 && normalized[0] == '.' && normalized[1] == '/') {
        normalized.erase(0, 2);
    }

    std::string collapsed_slashes;
    collapsed_slashes.reserve(normalized.size());
    bool previous_was_slash = false;
    for (char const ch : normalized) {
        if (ch == '/') {
            if (previous_was_slash) {
                continue;
            }
            previous_was_slash = true;
        } else {
            previous_was_slash = false;
        }
        collapsed_slashes.push_back(ch);
    }

    std::vector<std::string> segments;
    size_t cursor = 0;
    while (cursor < collapsed_slashes.size()) {
        size_t const next_slash = collapsed_slashes.find('/', cursor);
        std::string const segment = collapsed_slashes.substr(
            cursor, next_slash == std::string::npos ? std::string::npos : next_slash - cursor);

        if (segment.empty() || segment == ".") {
            // Ignore no-op path segments so declared proof aliases normalize together.
        } else if (segment == "..") {
            if (!segments.empty() && segments.back() != "..") {
                segments.pop_back();
            } else {
                segments.push_back(segment);
            }
        } else {
            segments.push_back(segment);
        }

        if (next_slash == std::string::npos) {
            break;
        }
        cursor = next_slash + 1;
    }

    std::string collapsed_segments;
    for (size_t i = 0; i < segments.size(); ++i) {
        if (i > 0) {
            collapsed_segments.push_back('/');
        }
        collapsed_segments += segments[i];
    }

    return collapsed_segments;
}

bool declared_test_paths_equivalent(const char* left, const char* right) {
    if (!left || !right) return false;
    return normalize_declared_test_path(left) == normalize_declared_test_path(right);
}

std::string normalize_existing_test_path_for_classification(const char* path) {
    if (!path || path[0] == '\0') return "";

    char resolved[PATH_MAX];
    if (realpath(path, resolved) == nullptr) {
        return normalize_declared_test_path(path);
    }

    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) != nullptr) {
        const size_t cwd_len = strlen(cwd);
        if (strncmp(resolved, cwd, cwd_len) == 0 &&
            (resolved[cwd_len] == '/' || resolved[cwd_len] == '\0')) {
            const char* repo_relative = resolved + cwd_len;
            if (repo_relative[0] == '/') {
                ++repo_relative;
            }
            return normalize_declared_test_path(repo_relative);
        }
    }

    return normalize_declared_test_path(resolved);
}

std::string canonicalize_existing_test_path(const char* path) {
    if (!path || path[0] == '\0') return "";

    char resolved[PATH_MAX];
    if (realpath(path, resolved) != nullptr) {
        return resolved;
    }

    return normalize_declared_test_path(path);
}

bool existing_test_paths_equivalent(const char* left, const char* right) {
    if (!left || !right) return false;
    return canonicalize_existing_test_path(left) == canonicalize_existing_test_path(right);
}

bool source_contains_assert_call_at(const char* source, size_t index) {
    if (!matches_identifier_token(source, index, "assert")) return false;
    if (has_qualified_member_access_before_token(source, index)) return false;
    if (preceding_keyword_is(source, index, "func")) return false;

    const size_t cursor = skip_ascii_whitespace(source, index + strlen("assert"));
    return source[cursor] == '(';
}

bool source_contains_standard_main_entrypoint_at(const char* source, size_t index) {
    if (!matches_identifier_token(source, index, "func")) return false;

    size_t cursor = skip_ascii_whitespace(source, index + strlen("func"));
    if (!matches_identifier_token(source, cursor, "main")) return false;

    cursor = skip_ascii_whitespace(source, cursor + strlen("main"));
    if (source[cursor] != '(') return false;

    cursor = skip_ascii_whitespace(source, cursor + 1);
    if (source[cursor] != ')') return false;

    cursor = skip_ascii_whitespace(source, cursor + 1);
    if (source[cursor] != '-' || source[cursor + 1] != '>') return false;

    cursor = skip_ascii_whitespace(source, cursor + 2);
    if (strncmp(source + cursor, "int", 3) != 0) return false;
    return !is_identifier_char(source[cursor + 3]);
}

bool is_stress_only_path(const char* path) {
    if (!path) return false;
    if (path_has_prefix(path, "tests/stress")) return true;

    const char* basename = path_basename(path);
    return (basename != nullptr) && contains_case_insensitive(basename, "stress");
}

bool is_deferred_debt_path(const char* path) {
    return path != nullptr && strcmp(path, "tests/misc/testEdgeLargeFile.vj") == 0;
}

const char* batch_mode_name(BatchMode mode) {
    const BatchLaneManifest* lane = batch_lane_manifest(mode);
    return lane ? lane->mode_name : "unknown";
}

int timeout_for_path(BatchMode mode, const char* path) {
    return batch_timeout_policy_seconds(mode, path);
}

[[maybe_unused]] bool should_skip_path(const char* path, BatchMode mode) {
    return classify_skip_reason(path, mode) != BATCH_SKIP_NONE;
}

BatchSkipReason classify_skip_reason(const char* path, BatchMode mode) {
    const std::string effective_path = normalize_existing_test_path_for_classification(path);
    const char* classified_path = effective_path.empty() ? path : effective_path.c_str();

    for (const auto& policy : K_LONG_AND_QUICK_LANE_POLICIES) {
        if (!batch_lane_policy_applies_to_mode(policy, mode)) {
            continue;
        }
        if (policy.predicate(path, classified_path)) {
            return policy.reason;
        }
    }
    return BATCH_SKIP_NONE;
}

void record_skip_reason(BatchSelectionDiagnostics* diagnostics, BatchSkipReason reason,
                        const char* path) {
    if (!diagnostics || reason == BATCH_SKIP_NONE || !path) return;

    auto remember_first = [path](std::string& slot) {
        if (slot.empty()) {
            slot = path;
        }
    };

    switch (reason) {
        case BATCH_SKIP_MISSING_PATH:
            diagnostics->skipped_missing++;
            remember_first(diagnostics->first_skipped_missing_path);
            break;
        case BATCH_SKIP_DEBUG:
            diagnostics->skipped_debug++;
            remember_first(diagnostics->first_skipped_debug_path);
            break;
        case BATCH_SKIP_HELPER_LIBRARY:
            diagnostics->skipped_helper_library++;
            remember_first(diagnostics->first_skipped_helper_library_path);
            break;
        case BATCH_SKIP_NON_RELEASE_MODULE:
            diagnostics->skipped_non_release_module++;
            remember_first(diagnostics->first_skipped_non_release_module_path);
            break;
        case BATCH_SKIP_FIXTURE_ONLY:
            diagnostics->skipped_fixture_only++;
            remember_first(diagnostics->first_skipped_fixture_only_path);
            break;
        case BATCH_SKIP_STRESS_ONLY:
            diagnostics->skipped_stress_only++;
            remember_first(diagnostics->first_skipped_stress_only_path);
            break;
        case BATCH_SKIP_DEFERRED_DEBT:
            diagnostics->skipped_deferred_debt++;
            remember_first(diagnostics->first_skipped_deferred_debt_path);
            break;
        case BATCH_SKIP_PROFILE:
            diagnostics->skipped_profile++;
            remember_first(diagnostics->first_skipped_profile_path);
            break;
        case BATCH_SKIP_DUPLICATE_PATH_ALIAS:
            diagnostics->skipped_duplicate_path_alias++;
            remember_first(diagnostics->first_skipped_duplicate_path_alias_path);
            break;
        case BATCH_SKIP_NEGATIVE_FIXTURE:
            diagnostics->skipped_negative_fixture++;
            remember_first(diagnostics->first_skipped_negative_fixture_path);
            break;
        case BATCH_SKIP_NO_ASSERT:
            diagnostics->skipped_no_assert++;
            remember_first(diagnostics->first_skipped_no_assert_path);
            break;
        case BATCH_SKIP_NO_STANDARD_MAIN:
            diagnostics->skipped_no_standard_main++;
            remember_first(diagnostics->first_skipped_no_standard_main_path);
            break;
        case BATCH_SKIP_LEGACY_TOP_LEVEL_MAIN:
            diagnostics->skipped_legacy_top_level_main++;
            remember_first(diagnostics->first_skipped_legacy_top_level_main_path);
            break;
        case BATCH_SKIP_NONE:
            break;
    }
}

void print_diagnostic_line(const char* label, size_t count, const std::string& first_path) {
    if (count == 0) return;
    printf("      skipped %-22s %zu", label, count);
    if (!first_path.empty()) {
        printf(" (first: %s)", first_path.c_str());
    }
    printf("\n");
}

void print_batch_selection_diagnostics(BatchMode mode,
                                       const BatchSelectionDiagnostics& diagnostics) {
    printf("      selection scan: %zu candidates, %zu runnable in %s mode\n",
           diagnostics.total_candidates,
           diagnostics.selected,
           batch_mode_name(mode));
    print_diagnostic_line("missing", diagnostics.skipped_missing,
                          diagnostics.first_skipped_missing_path);
    print_diagnostic_line("debug-only", diagnostics.skipped_debug,
                          diagnostics.first_skipped_debug_path);
    print_diagnostic_line("helper-library", diagnostics.skipped_helper_library,
                          diagnostics.first_skipped_helper_library_path);
    print_diagnostic_line("non-release-module", diagnostics.skipped_non_release_module,
                          diagnostics.first_skipped_non_release_module_path);
    print_diagnostic_line("fixture-only", diagnostics.skipped_fixture_only,
                          diagnostics.first_skipped_fixture_only_path);
    if (mode != BATCH_MODE_STRESS) {
        print_diagnostic_line("stress-only", diagnostics.skipped_stress_only,
                              diagnostics.first_skipped_stress_only_path);
        print_diagnostic_line("deferred-debt", diagnostics.skipped_deferred_debt,
                              diagnostics.first_skipped_deferred_debt_path);
    }
    if (mode == BATCH_MODE_QUICK) {
        print_diagnostic_line("profile", diagnostics.skipped_profile,
                              diagnostics.first_skipped_profile_path);
    }
    print_diagnostic_line("duplicate-path-alias", diagnostics.skipped_duplicate_path_alias,
                          diagnostics.first_skipped_duplicate_path_alias_path);
    print_diagnostic_line("negative-fixture", diagnostics.skipped_negative_fixture,
                          diagnostics.first_skipped_negative_fixture_path);
    if (mode != BATCH_MODE_STRESS) {
        print_diagnostic_line("no-assert", diagnostics.skipped_no_assert,
                              diagnostics.first_skipped_no_assert_path);
        print_diagnostic_line("no-standard-main", diagnostics.skipped_no_standard_main,
                              diagnostics.first_skipped_no_standard_main_path);
        print_diagnostic_line("legacy-top-level-main",
                              diagnostics.skipped_legacy_top_level_main,
                              diagnostics.first_skipped_legacy_top_level_main_path);
    }
}

bool batch_skip_reason_blocks_release_lane(BatchSkipReason reason) {
    switch (reason) {
        case BATCH_SKIP_STRESS_ONLY:
        case BATCH_SKIP_DEFERRED_DEBT:
        case BATCH_SKIP_NEGATIVE_FIXTURE:
        case BATCH_SKIP_FIXTURE_ONLY:
        case BATCH_SKIP_NONE:
            return false;
        default:
            return true;
    }
}

bool batch_selection_diagnostics_has_blockers(const BatchSelectionDiagnostics& diagnostics) {
    return diagnostics.skipped_missing > 0 ||
           diagnostics.skipped_helper_library > 0 ||
           diagnostics.skipped_debug > 0 ||
           diagnostics.skipped_profile > 0 ||
           diagnostics.skipped_non_release_module > 0 ||
           diagnostics.skipped_duplicate_path_alias > 0 ||
           diagnostics.skipped_no_assert > 0 ||
           diagnostics.skipped_no_standard_main > 0 ||
           diagnostics.skipped_legacy_top_level_main > 0;
}

const std::string* batch_selection_first_path_for_reason(
    const BatchSelectionDiagnostics& diagnostics, BatchSkipReason reason) {
    switch (reason) {
        case BATCH_SKIP_MISSING_PATH:
            if (!diagnostics.first_skipped_missing_path.empty()) {
                return &diagnostics.first_skipped_missing_path;
            }
            break;
        case BATCH_SKIP_DEBUG:
            if (!diagnostics.first_skipped_debug_path.empty()) {
                return &diagnostics.first_skipped_debug_path;
            }
            break;
        case BATCH_SKIP_HELPER_LIBRARY:
            if (!diagnostics.first_skipped_helper_library_path.empty()) {
                return &diagnostics.first_skipped_helper_library_path;
            }
            break;
        case BATCH_SKIP_NON_RELEASE_MODULE:
            if (!diagnostics.first_skipped_non_release_module_path.empty()) {
                return &diagnostics.first_skipped_non_release_module_path;
            }
            break;
        case BATCH_SKIP_FIXTURE_ONLY:
            if (!diagnostics.first_skipped_fixture_only_path.empty()) {
                return &diagnostics.first_skipped_fixture_only_path;
            }
            break;
        case BATCH_SKIP_STRESS_ONLY:
            if (!diagnostics.first_skipped_stress_only_path.empty()) {
                return &diagnostics.first_skipped_stress_only_path;
            }
            break;
        case BATCH_SKIP_DEFERRED_DEBT:
            if (!diagnostics.first_skipped_deferred_debt_path.empty()) {
                return &diagnostics.first_skipped_deferred_debt_path;
            }
            break;
        case BATCH_SKIP_PROFILE:
            if (!diagnostics.first_skipped_profile_path.empty()) {
                return &diagnostics.first_skipped_profile_path;
            }
            break;
        case BATCH_SKIP_DUPLICATE_PATH_ALIAS:
            if (!diagnostics.first_skipped_duplicate_path_alias_path.empty()) {
                return &diagnostics.first_skipped_duplicate_path_alias_path;
            }
            break;
        case BATCH_SKIP_NEGATIVE_FIXTURE:
            if (!diagnostics.first_skipped_negative_fixture_path.empty()) {
                return &diagnostics.first_skipped_negative_fixture_path;
            }
            break;
        case BATCH_SKIP_NO_ASSERT:
            if (!diagnostics.first_skipped_no_assert_path.empty()) {
                return &diagnostics.first_skipped_no_assert_path;
            }
            break;
        case BATCH_SKIP_NO_STANDARD_MAIN:
            if (!diagnostics.first_skipped_no_standard_main_path.empty()) {
                return &diagnostics.first_skipped_no_standard_main_path;
            }
            break;
        case BATCH_SKIP_LEGACY_TOP_LEVEL_MAIN:
            if (!diagnostics.first_skipped_legacy_top_level_main_path.empty()) {
                return &diagnostics.first_skipped_legacy_top_level_main_path;
            }
            break;
        case BATCH_SKIP_NONE:
            break;
    }
    return nullptr;
}

BatchSkipReason batch_selection_primary_blocker_reason(const BatchSelectionDiagnostics& diagnostics,
                                                       BatchMode mode) {
    for (const auto& policy : K_LONG_AND_QUICK_LANE_POLICIES) {
        if (!batch_lane_policy_applies_to_mode(policy, mode)) {
            continue;
        }

        if (!batch_skip_reason_blocks_release_lane(policy.reason)) {
            continue;
        }

        if (batch_selection_first_path_for_reason(diagnostics, policy.reason) != nullptr) {
            return policy.reason;
        }
    }

    if (batch_skip_reason_blocks_release_lane(BATCH_SKIP_DUPLICATE_PATH_ALIAS) &&
        batch_selection_first_path_for_reason(diagnostics, BATCH_SKIP_DUPLICATE_PATH_ALIAS) != nullptr) {
        return BATCH_SKIP_DUPLICATE_PATH_ALIAS;
    }

    return BATCH_SKIP_NONE;
}

const char* batch_selection_primary_blocker_message(const BatchSelectionDiagnostics& diagnostics,
                                                    BatchMode mode) {
    const BatchSkipReason primary_reason = batch_selection_primary_blocker_reason(diagnostics, mode);
    if (primary_reason == BATCH_SKIP_NONE) {
        return "selection diagnostics found blocked proof paths";
    }

    const std::string* first_path = batch_selection_first_path_for_reason(diagnostics, primary_reason);
    if (!first_path || first_path->empty()) {
        return "selection diagnostics found blocked proof paths";
    }

    const char* policy_name = batch_lane_policy_name_for_reason(mode, primary_reason);
    if (!policy_name) {
        if (primary_reason == BATCH_SKIP_DUPLICATE_PATH_ALIAS) {
            policy_name = "duplicate filesystem alias";
        } else {
            policy_name = "blocked proof class";
        }
    }

    return remember_path_for_report(std::string(policy_name).append(" ").append(*first_path));
}

void collect_stress_declaration_diagnostics(const char* const* paths, size_t count,
                                            StressDeclarationDiagnostics* diagnostics) {
    if (!paths || !diagnostics) return;

    *diagnostics = StressDeclarationDiagnostics{};
    diagnostics->total_declared = count;

    auto remember_first = [](std::string& slot, const char* path) {
        if (slot.empty() && path) {
            slot = path;
        }
    };

    for (size_t i = 0; i < count; ++i) {
        const char* path = paths[i];
        const std::string effective_path = normalize_existing_test_path_for_classification(path);
        const char* classified_path = effective_path.empty() ? path : effective_path.c_str();
        bool blocked = false;

        if (!file_exists(path)) {
            record_stress_declaration_primary_blocker(diagnostics, path);
            blocked = true;
        } else if (path_has_prefix(classified_path, "tests/debug")) {
            diagnostics->debug_only++;
            remember_first(diagnostics->first_debug_only_path, path);
            blocked = true;
        } else if (is_helper_library_path(classified_path)) {
            diagnostics->helper_library++;
            remember_first(diagnostics->first_helper_library_path, path);
            blocked = true;
        } else if (!is_release_test_module_path(classified_path)) {
            diagnostics->non_release_module++;
            remember_first(diagnostics->first_non_release_module_path, path);
            blocked = true;
        } else if (is_profile_path(classified_path)) {
            diagnostics->profile_fixture++;
            remember_first(diagnostics->first_profile_fixture_path, path);
            blocked = true;
        } else if (!file_contains_assert_call(path)) {
            diagnostics->non_assert_backed++;
            remember_first(diagnostics->first_non_assert_backed_path, path);
            blocked = true;
        } else if (!file_has_standard_main_entrypoint(path)) {
            diagnostics->non_standard_main++;
            remember_first(diagnostics->first_non_standard_main_path, path);
            blocked = true;
        } else if (file_has_legacy_top_level_main_invocation(path)) {
            diagnostics->legacy_top_level_main++;
            remember_first(diagnostics->first_legacy_top_level_main_path, path);
            blocked = true;
        }

        if (!blocked) {
            for (size_t j = i + 1; j < count; ++j) {
                if (existing_test_paths_equivalent(path, paths[j])) {
                    diagnostics->duplicate_declaration++;
                    remember_first(diagnostics->first_duplicate_declaration_path, path);
                    blocked = true;
                    break;
                }
            }
        }

        if (!blocked) {
            diagnostics->runnable++;
        }
    }
}

void record_stress_declaration_primary_blocker(StressDeclarationDiagnostics* diagnostics,
                                               const char* path) {
    if (!diagnostics || !path) return;

    if (!file_exists(path)) {
        diagnostics->missing++;
        if (diagnostics->first_missing_path.empty()) {
            diagnostics->first_missing_path = path;
        }
        return;
    }

    const std::string effective_path = normalize_existing_test_path_for_classification(path);
    const char* classified_path = effective_path.empty() ? path : effective_path.c_str();

    if (path_has_prefix(classified_path, "tests/debug")) {
        diagnostics->debug_only++;
        if (diagnostics->first_debug_only_path.empty()) {
            diagnostics->first_debug_only_path = path;
        }
        return;
    }

    if (is_helper_library_path(classified_path)) {
        diagnostics->helper_library++;
        if (diagnostics->first_helper_library_path.empty()) {
            diagnostics->first_helper_library_path = path;
        }
        return;
    }

    if (!is_release_test_module_path(classified_path)) {
        diagnostics->non_release_module++;
        if (diagnostics->first_non_release_module_path.empty()) {
            diagnostics->first_non_release_module_path = path;
        }
        return;
    }

    if (is_profile_path(classified_path)) {
        diagnostics->profile_fixture++;
        if (diagnostics->first_profile_fixture_path.empty()) {
            diagnostics->first_profile_fixture_path = path;
        }
        return;
    }

    if (!file_contains_assert_call(path)) {
        diagnostics->non_assert_backed++;
        if (diagnostics->first_non_assert_backed_path.empty()) {
            diagnostics->first_non_assert_backed_path = path;
        }
        return;
    }

    if (!file_has_standard_main_entrypoint(path)) {
        diagnostics->non_standard_main++;
        if (diagnostics->first_non_standard_main_path.empty()) {
            diagnostics->first_non_standard_main_path = path;
        }
        return;
    }

    if (file_has_legacy_top_level_main_invocation(path)) {
        diagnostics->legacy_top_level_main++;
        if (diagnostics->first_legacy_top_level_main_path.empty()) {
            diagnostics->first_legacy_top_level_main_path = path;
        }
    }
}

bool stress_declaration_diagnostics_has_blockers(const StressDeclarationDiagnostics& diagnostics) {
    return diagnostics.missing > 0 ||
           diagnostics.helper_library > 0 ||
           diagnostics.non_release_module > 0 ||
           diagnostics.debug_only > 0 ||
           diagnostics.profile_fixture > 0 ||
           diagnostics.duplicate_declaration > 0 ||
           diagnostics.non_assert_backed > 0 ||
           diagnostics.non_standard_main > 0 ||
           diagnostics.legacy_top_level_main > 0;
}

void print_stress_declaration_diagnostics(const StressDeclarationDiagnostics& diagnostics) {
    printf("      stress declaration scan: %zu declared, %zu runnable\n",
           diagnostics.total_declared,
           diagnostics.runnable);
    print_diagnostic_line("missing", diagnostics.missing, diagnostics.first_missing_path);
    print_diagnostic_line("helper-library", diagnostics.helper_library,
                          diagnostics.first_helper_library_path);
    print_diagnostic_line("non-release-module", diagnostics.non_release_module,
                          diagnostics.first_non_release_module_path);
    print_diagnostic_line("debug-only", diagnostics.debug_only,
                          diagnostics.first_debug_only_path);
    print_diagnostic_line("profile", diagnostics.profile_fixture,
                          diagnostics.first_profile_fixture_path);
    print_diagnostic_line("duplicate-declaration", diagnostics.duplicate_declaration,
                          diagnostics.first_duplicate_declaration_path);
    print_diagnostic_line("no-assert", diagnostics.non_assert_backed,
                          diagnostics.first_non_assert_backed_path);
    print_diagnostic_line("no-standard-main", diagnostics.non_standard_main,
                          diagnostics.first_non_standard_main_path);
    print_diagnostic_line("legacy-top-level-main", diagnostics.legacy_top_level_main,
                          diagnostics.first_legacy_top_level_main_path);
}

void collect_from_dir(VjFileList* list, const char* dir, BatchMode mode,
                      BatchSelectionDiagnostics* diagnostics = nullptr) {
    if (!list || !dir) return;

    DIR* d = opendir(dir);
    if (!d) return;

    struct dirent* entry;
    while ((entry = readdir(d)) != nullptr) { // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        if (entry->d_name[0] == '.') continue;

        char child[MAX_PATH_LEN];
        snprintf(child, MAX_PATH_LEN, "%s/%s", dir, entry->d_name);

        bool is_dir = false;
        if (entry->d_type == DT_DIR) {
            is_dir = true;
        } else if (entry->d_type == DT_UNKNOWN || entry->d_type == DT_LNK) {
            struct stat st;
            if (stat(child, &st) == 0 && S_ISDIR(st.st_mode)) {
                is_dir = true;
            }
        }

        if (is_dir) {
            collect_from_dir(list, child, mode, diagnostics);
            continue;
        }

        if (!ends_with(entry->d_name, ".vj")) continue;
        if (!starts_with_test_prefix(entry->d_name)) continue;
        if (diagnostics) {
            diagnostics->total_candidates++;
        }

        const BatchSkipReason skip_reason = classify_skip_reason(child, mode);
        if (skip_reason != BATCH_SKIP_NONE) {
            record_skip_reason(diagnostics, skip_reason, child);
            continue;
        }

        bool duplicate_alias = false;
        for (const std::string& existing_path : *list) {
            if (existing_test_paths_equivalent(existing_path.c_str(), child)) {
                duplicate_alias = true;
                break;
            }
        }
        if (duplicate_alias) {
            record_skip_reason(diagnostics, BATCH_SKIP_DUPLICATE_PATH_ALIAS, child);
            continue;
        }

        list->emplace_back(child);
        if (diagnostics) {
            diagnostics->selected++;
        }
    }
    closedir(d);
}

void collect_vj_files(VjFileList* list, BatchMode mode) {
    list->clear();
    collect_from_dir(list, "tests", mode);
    std::sort(list->begin(), list->end());
}

bool file_exists(const char* path) {
    return access(path, F_OK) == 0;
}

bool file_contains_assert_call(const char* path) {
    if (!path) return false;

    FILE* file = fopen(path, "r");
    if (!file) return false;

    constexpr size_t buffer_len = 1024;
    char buffer[buffer_len];
    std::string source;
    while (fgets(buffer, sizeof(buffer), file) != nullptr) {
        source += buffer;
    }

    fclose(file);
    return source_contains_assert_call_in_code(source.c_str());
}

bool file_has_standard_main_entrypoint(const char* path) {
    if (!path) return false;

    FILE* file = fopen(path, "r");
    if (!file) return false;

    constexpr size_t buffer_len = 1024;
    char buffer[buffer_len];
    std::string source;
    while (fgets(buffer, sizeof(buffer), file) != nullptr) {
        source += buffer;
    }

    fclose(file);
    return source_contains_standard_main_entrypoint_in_code(source.c_str());
}

bool file_has_legacy_top_level_main_invocation(const char* path) {
    if (!path) return false;

    FILE* file = fopen(path, "r");
    if (!file) return false;

    constexpr size_t buffer_len = 1024;
    char buffer[buffer_len];
    std::string source;
    while (fgets(buffer, sizeof(buffer), file) != nullptr) {
        source += buffer;
    }

    fclose(file);
    return source_contains_legacy_top_level_main_invocation_in_code(source.c_str());
}

bool source_contains_assert_call_in_code(const char* source) {
    if (!source) return false;

    enum ScanState : uint8_t {
        SCAN_CODE,
        SCAN_LINE_COMMENT,
        SCAN_BLOCK_COMMENT,
        SCAN_STRING,
    };

    ScanState state = SCAN_CODE;
    for (size_t i = 0; source[i] != '\0'; ++i) {
        const char ch = source[i];
        const char next = source[i + 1];

        switch (state) {
            case SCAN_CODE:
                if (ch == '/' && next == '/') {
                    state = SCAN_LINE_COMMENT;
                    ++i;
                    continue;
                }
                if (ch == '/' && next == '*') {
                    state = SCAN_BLOCK_COMMENT;
                    ++i;
                    continue;
                }
                if (ch == '"') {
                    state = SCAN_STRING;
                    continue;
                }
                if (source_contains_assert_call_at(source, i)) {
                    return true;
                }
                break;

            case SCAN_LINE_COMMENT:
                if (ch == '\n') {
                    state = SCAN_CODE;
                }
                break;

            case SCAN_BLOCK_COMMENT:
                if (ch == '*' && next == '/') {
                    state = SCAN_CODE;
                    ++i;
                }
                break;

            case SCAN_STRING:
                if (ch == '\\' && next != '\0') {
                    ++i;
                    continue;
                }
                if (ch == '"') {
                    state = SCAN_CODE;
                }
                break;
        }
    }

    return false;
}

bool source_contains_standard_main_entrypoint_in_code(const char* source) {
    if (!source) return false;

    enum ScanState : uint8_t {
        SCAN_CODE,
        SCAN_LINE_COMMENT,
        SCAN_BLOCK_COMMENT,
        SCAN_STRING,
    };

    ScanState state = SCAN_CODE;
    for (size_t i = 0; source[i] != '\0'; ++i) {
        const char ch = source[i];
        const char next = source[i + 1];

        switch (state) {
            case SCAN_CODE:
                if (ch == '/' && next == '/') {
                    state = SCAN_LINE_COMMENT;
                    ++i;
                    continue;
                }
                if (ch == '/' && next == '*') {
                    state = SCAN_BLOCK_COMMENT;
                    ++i;
                    continue;
                }
                if (ch == '"') {
                    state = SCAN_STRING;
                    continue;
                }
                if (source_contains_standard_main_entrypoint_at(source, i)) {
                    return true;
                }
                break;

            case SCAN_LINE_COMMENT:
                if (ch == '\n') {
                    state = SCAN_CODE;
                }
                break;

            case SCAN_BLOCK_COMMENT:
                if (ch == '*' && next == '/') {
                    state = SCAN_CODE;
                    ++i;
                }
                break;

            case SCAN_STRING:
                if (ch == '\\' && next != '\0') {
                    ++i;
                    continue;
                }
                if (ch == '"') {
                    state = SCAN_CODE;
                }
                break;
        }
    }

    return false;
}

bool source_contains_legacy_top_level_main_invocation_in_code(const char* source) {
    if (!source) return false;

    enum ScanState : uint8_t {
        SCAN_CODE,
        SCAN_LINE_COMMENT,
        SCAN_BLOCK_COMMENT,
        SCAN_STRING,
    };

    ScanState state = SCAN_CODE;
    int brace_depth = 0;
    for (size_t i = 0; source[i] != '\0'; ++i) {
        const char ch = source[i];
        const char next = source[i + 1];

        switch (state) {
            case SCAN_CODE:
                if (ch == '/' && next == '/') {
                    state = SCAN_LINE_COMMENT;
                    ++i;
                    continue;
                }
                if (ch == '/' && next == '*') {
                    state = SCAN_BLOCK_COMMENT;
                    ++i;
                    continue;
                }
                if (ch == '"') {
                    state = SCAN_STRING;
                    continue;
                }
                if (ch == '{') {
                    ++brace_depth;
                    continue;
                }
                if (ch == '}') {
                    if (brace_depth > 0) {
                        --brace_depth;
                    }
                    continue;
                }
                if (brace_depth == 0 &&
                    strncmp(source + i, "main", 4) == 0 &&
                    (i == 0 || !is_identifier_char(source[i - 1])) &&
                    !is_identifier_char(source[i + 4]) &&
                    !has_qualified_member_access_before_token(source, i)) {
                    size_t cursor = skip_ascii_whitespace(source, i + 4);
                    if (source[cursor] != '(') {
                        break;
                    }

                    cursor = skip_ascii_whitespace(source, cursor + 1);
                    if (source[cursor] != ')') {
                        break;
                    }

                    cursor = skip_ascii_whitespace(source, cursor + 1);
                    if (source[cursor] == ';') {
                        return true;
                    }
                }
                break;

            case SCAN_LINE_COMMENT:
                if (ch == '\n') {
                    state = SCAN_CODE;
                }
                break;

            case SCAN_BLOCK_COMMENT:
                if (ch == '*' && next == '/') {
                    state = SCAN_CODE;
                    ++i;
                }
                break;

            case SCAN_STRING:
                if (ch == '\\' && next != '\0') {
                    ++i;
                    continue;
                }
                if (ch == '"') {
                    state = SCAN_CODE;
                }
                break;
        }
    }

    return false;
}

void sanitize_output_snippet(char* text) {
    if (!text) return;
    for (char* cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == '\n' || *cursor == '\r' || *cursor == '\t') {
            *cursor = ' ';
        }
    }
}

bool is_failure_token_delimiter(char ch) {
    return ch == '\0' || (std::isspace(static_cast<unsigned char>(ch)) != 0) || ch == '!' ||
           ch == ':' || ch == '.' || ch == ',' || ch == ')' || ch == ']' || ch == '}';
}

bool line_contains_failed_token(const char* line, size_t len) {
    if (!line || len < 6) {
        return false;
    }

    for (size_t i = 0; i + 6 <= len; ++i) {
        if (strncmp(line + i, "FAILED", 6) != 0) {
            continue;
        }

        const char before = (i == 0) ? '\0' : line[i - 1];
        const char after = (i + 6 >= len) ? '\0' : line[i + 6];
        if (!is_failure_token_delimiter(before) || !is_failure_token_delimiter(after)) {
            continue;
        }
        return true;
    }

    return false;
}

bool line_has_failure_marker(const char* line, size_t len) {
    if (!line || len == 0) {
        return false;
    }

    size_t start = 0;
    while (start < len && (line[start] == ' ' || line[start] == '\t' || line[start] == '\r')) {
        start++;
    }
    if (start >= len) {
        return false;
    }

    const size_t remaining = len - start;
    if (remaining >= 6 && strncmp(line + start, "[FAIL]", 6) == 0) {
        return true;
    }
    if (remaining >= 5 && strncmp(line + start, "FAIL:", 5) == 0) {
        return true;
    }
    if (remaining >= 4 && strncmp(line + start, "FAIL", 4) == 0 &&
        (remaining == 4 || line[start + 4] == ' ' || line[start + 4] == '\t')) {
        return true;
    }
    if (line_contains_failed_token(line + start, remaining)) {
        return true;
    }

    return false;
}

bool output_has_failure_marker_text(const char* text) {
    if (!text) {
        return false;
    }

    const char* cursor = text;
    while (*cursor != '\0') {
        const char* line_end = strchr(cursor, '\n');
        size_t const line_len = line_end ? (size_t)(line_end - cursor) : strlen(cursor);
        if (line_has_failure_marker(cursor, line_len)) {
            return true;
        }
        if (!line_end) {
            break;
        }
        cursor = line_end + 1;
    }

    return false;
}

bool capture_file_has_failure_marker(const char* capture_path) {
    if (!capture_path) {
        return false;
    }

    FILE* file = fopen(capture_path, "r");
    if (!file) {
        return false;
    }

    constexpr size_t buffer_len = 1024;
    char buffer[buffer_len];
    std::string output;
    while (fgets(buffer, sizeof(buffer), file) != nullptr) {
        output += buffer;
    }

    fclose(file);
    return output_has_failure_marker_text(output.c_str());
}

void append_failure_output(const char* capture_path, char* errbuf, size_t errbuf_len) {
    if (!capture_path || !errbuf || errbuf_len == 0) return;

    struct stat st;
    if (stat(capture_path, &st) != 0 || st.st_size <= 0) return;

    FILE* file = fopen(capture_path, "r");
    if (!file) return;

    constexpr size_t snippet_len = 160;
    char snippet[snippet_len + 1];
    memset(snippet, 0, sizeof(snippet));

    long start = 0;
    if (st.st_size > static_cast<off_t>(snippet_len)) {
        start = static_cast<long>(st.st_size - static_cast<off_t>(snippet_len));
    }
    if (fseek(file, start, SEEK_SET) != 0) {
        fclose(file);
        return;
    }

    size_t const read_len = fread(snippet, 1, snippet_len, file);
    fclose(file);
    if (read_len == 0) return;

    snippet[read_len] = '\0';
    sanitize_output_snippet(snippet);

    size_t const used = strlen(errbuf);
    if (used >= errbuf_len - 1) return;
    snprintf(errbuf + used, errbuf_len - used, " | output: %s", snippet);
}

[[maybe_unused]] bool append_path(VjFileList* list, const char* path) {
    if (!list || !path) return false;
    list->emplace_back(path);
    return true;
}

bool list_contains_path(const VjFileList* list, const char* path) {
    if (!list || !path) return false;
    return std::find(list->begin(), list->end(), path) != list->end();
}

bool append_path_once(VjFileList* list, const char* path) {
    if (!list || !path) return false;
    if (list_contains_path(list, path)) return false;
    list->emplace_back(path);
    return true;
}

const char* remember_path_for_report(const std::string& path) {
    static std::string remembered_path;
    remembered_path = path;
    return remembered_path.c_str();
}

const char* k_stress_paths[] = {
    "tests/express/testCrossModuleFix.vj",
    "tests/express/testMiddleware.vj",
    "tests/express/testJsonBodyParserMiddleware.vj",
    "tests/express/testUrlencodedBodyParserMiddleware.vj",
    "tests/express/testMiddlewarePublicChainContract.vj",
    "tests/express/testStaticMiddleware.vj",
    "tests/express/testDirectHandlers.vj",
    "tests/express/testDirectHandlersImportSmoke.vj",
    "tests/express/testModDirectRoute.vj",
    "tests/express/testModDirectRouteInferred.vj",
    "tests/express/testRouterRouteBuilderContract.vj",
    "tests/express/testAppRouteBuilderContract.vj",
    "tests/express/testAppMountContract.vj",
    "tests/express/testRouterImportedMultiRoute.vj",
    "tests/express/testModCanonicalRouterExports.vj",
    "tests/express/testThrowErrorPipelineContract.vj",
    "tests/express/testErrorMiddlewareFailureEscalation.vj",
    "tests/express/testDispatchBuiltinErrorContract.vj",
    "tests/express/testNegativePathHttpContract.vj",
    "tests/express/testModErrorMiddlewareSurface.vj",
    "tests/express/testModAggregateSurface.vj",
    "tests/express/testModRequestAccessors.vj",
    "tests/express/testModRequestAliasLiteral.vj",
    "tests/express/testModReexportIdentity.vj",
    "tests/express/testAppSettingsTypedContract.vj",
    "tests/express/testAppBooleanSettingsContract.vj",
    "tests/express/testAppLocals.vj",
    "tests/express/testMiddlewareRuntimeIgnoresCompatJson.vj",
    "tests/express/testModAppBooleanSettingsContract.vj",
    "tests/express/testModTypeExports.vj",
    "tests/express/testModFunctionsSplitTypes.vj",
    "tests/express/testMountedRouterExample.vj",
    "tests/express/testTodoApiExample.vj",
    "tests/express/testRouterRecordLocalBindingContract.vj",
    "tests/express/testNestedSubrouters.vj",
    "tests/express/testNestedRouterStressLoop.vj",
    "tests/express/testNestedRouterBaseurlContract.vj",
    "tests/express/testNestedRouterParentChildParams.vj",
    "tests/express/testNestedRouterDuplicateParamShadowing.vj",
    "tests/express/testResponse.vj",
    "tests/express/testResponseLifecycle.vj",
    "tests/express/testResponseRequestContextContract.vj",
    "tests/express/testResponseHeaderHandlerLocalContract.vj",
    "tests/express/testParamHandlerRuntimeIgnoresCompatJson.vj",
    "tests/express/testRequestBodyValueContract.vj",
    "tests/express/testViewContractAndRenderErrors.vj",
    "tests/express/testModInlineViewRegression.vj",
    "tests/express/testApp.vj",
    "tests/express/testHeadOptionsContract.vj",
    "tests/express/testTemplateLocalsIntegration.vj",
    "tests/bugs/testFuncTypeAliasCrossModule.vj",
    "tests/bugs/testFuncArrayFieldCrossModule.vj",
    "tests/bugs/testModuleAliasConstantAccess.vj",
    "tests/bugs/testAppCreateOnly.vj",
    "tests/bugs/testCrossModule.vj",
    "tests/bugs/testWithComplexImports.vj",
    "tests/bugs/testVmStructLoopRegression.vj",
    "tests/bugs/testVmStructLoopMinimal.vj",
    "tests/express/testAppImportedMiddlewareMerge.vj",
    "tests/express/testAppRebuildWithImportedMiddlewareMerge.vj",
    "tests/express/testNewFeatures.vj",
    "tests/bugs/testJsonStructFieldsRegression.vj",
    "tests/bugs/testJsonArraySetRegression.vj",
    "tests/bugs/testJsonSiblingExports.vj",
    "tests/bugs/testJsonNativeValuesRegression.vj",
    "tests/express/testJsonNodeTypeRegression.vj",
    "tests/express/testRouterDataIgnoresMiddlewareCompatJson.vj",
    "tests/bugs/testJsonTransitiveImportedGetters.vj",
    "tests/bugs/testExactRouterPattern.vj",
    "tests/bugs/testVoidReturnCrossModule.vj",
    "tests/bugs/testCrossModuleStruct.vj",
    "tests/bugs/testImportedStruct.vj",
    "tests/bugs/testImportedStructNestedFieldExplicitAnnotation.vj",
    "tests/bugs/testReexportedFuncArrayStructField.vj",
    "tests/bugs/testStructFieldAccess.vj",
    "tests/bugs/testFunctionArrayCallbackArg.vj",
    "tests/bugs/testFuncArgThroughArray.vj",
    "tests/bugs/testFuncArgViaMiddlewareChain.vj",
    "tests/bugs/testThreeArgFunctionCallback.vj",
    "tests/bugs/testFuncArrayRepushCall.vj",
    "tests/bugs/testNamedFunctionAsCallbackArg.vj",
    "tests/bugs/testFuncFieldStructCall.vj",
    "tests/bugs/testFuncFieldLambdaStructCall.vj",
    "tests/bugs/testFuncFieldDebug.vj",
    "tests/bugs/testMiddlewareHandlerNameProbe.vj",
    "tests/bugs/testCrossModuleStructAccess.vj",
    "tests/misc/testCrossModuleHandler.vj",
    "tests/module/workstream2/testModuleHelperOnlyImport.vj",
    "tests/bugs/testCallHandlerImportedExportGate.vj",
    "tests/module/workstream2/testModuleGlobalImport.vj",
    "tests/module/workstream2/testModuleTwoHopImport.vj",
    "tests/module/workstream2/testModuleThreeHopImport.vj",
    "tests/module/workstream2/testModuleDiamondImport.vj",
    "tests/module/workstream2/testModuleEntryPhaseImport.vj",
};

const char* k_helper_library_modules[] = {
    "tests/express/directHandlersImportHelperLib.vj",
    "tests/bugs/callHandlerImportedExportHelperLib.vj",
};

const char* k_historical_helper_library_stress_paths[] = {
    "tests/express/testDirectHandlersImportSmoke.vj",
    "tests/bugs/testCallHandlerImportedExportGate.vj",
};

const char* k_historical_module_order_stress_paths[] = {
    "tests/module/workstream2/testModuleTwoHopImport.vj",
    "tests/module/workstream2/testModuleThreeHopImport.vj",
    "tests/module/workstream2/testModuleDiamondImport.vj",
    "tests/module/workstream2/testModuleEntryPhaseImport.vj",
};

const char* k_historical_json_native_value_stress_paths[] = {
    "tests/bugs/testJsonSiblingExports.vj",
    "tests/bugs/testJsonNativeValuesRegression.vj",
    "tests/bugs/testJsonTransitiveImportedGetters.vj",
    "tests/express/testJsonNodeTypeRegression.vj",
};

struct HistoricalFlakeStressOwner {
    const char* owner_name;
    const char* const* proof_paths;
    size_t proof_path_count;
};

const HistoricalFlakeStressOwner K_HISTORICAL_FLAKE_STRESS_OWNERS[] = {
    {
        k_historical_helper_library_stress_owner,
        k_historical_helper_library_stress_paths,
        sizeof(k_historical_helper_library_stress_paths) /
            sizeof(k_historical_helper_library_stress_paths[0]),
    },
    {
        k_historical_module_order_stress_owner,
        k_historical_module_order_stress_paths,
        sizeof(k_historical_module_order_stress_paths) /
            sizeof(k_historical_module_order_stress_paths[0]),
    },
    {
        k_historical_json_native_value_stress_owner,
        k_historical_json_native_value_stress_paths,
        sizeof(k_historical_json_native_value_stress_paths) /
            sizeof(k_historical_json_native_value_stress_paths[0]),
    },
};

size_t helper_library_module_count(void) {
    return sizeof(k_helper_library_modules) / sizeof(k_helper_library_modules[0]);
}

bool stress_suite_declares_path(const char* path) {
    if (!path) return false;
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); ++i) {
        if (strcmp(k_stress_paths[i], path) == 0) {
            return true;
        }
    }
    return false;
}

struct StressSuiteManifest {
    const char* owner;
    const char* pass_criteria;
    const char* const* proof_paths;
    size_t proof_path_count;
};

const StressSuiteManifest K_STRESS_SUITE_MANIFEST = {
    k_stress_lane_owner,
    k_stress_lane_pass_criteria,
    k_stress_paths,
    sizeof(k_stress_paths) / sizeof(k_stress_paths[0]),
};

struct HistoricalVjRunStressManifest {
    const char* build_step_name;
    const char* owner;
    const StressSuiteManifest* suite_manifest;
    const HistoricalFlakeStressOwner* historical_owners;
    size_t historical_owner_count;
};

const HistoricalVjRunStressManifest K_HISTORICAL_VJ_RUN_STRESS_MANIFEST = {
    k_historical_vj_run_stress_build_step_name,
    k_historical_vj_run_stress_build_owner,
    &K_STRESS_SUITE_MANIFEST,
    K_HISTORICAL_FLAKE_STRESS_OWNERS,
    sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS) / sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS[0]),
};

struct ImportedModuleSameTestStressRunnerManifest {
    const char* owner;
    int repeat_count;
    const HistoricalVjRunStressManifest* historical_manifest;
    const HistoricalFlakeStressOwner* imported_module_owners;
    size_t imported_module_owner_count;
};

const ImportedModuleSameTestStressRunnerManifest
    K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST = {
        k_imported_module_same_test_stress_runner_owner,
        STRESS_REPEAT_COUNT,
        &K_HISTORICAL_VJ_RUN_STRESS_MANIFEST,
        K_HISTORICAL_FLAKE_STRESS_OWNERS,
        sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS) / sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS[0]),
};

std::string render_imported_module_same_test_stress_runner_summary(
    const ImportedModuleSameTestStressRunnerManifest& manifest) {
    std::string summary;
    char line[512];

    snprintf(line, sizeof(line), "    imported-module same-test runner owner: %s\n", manifest.owner);
    summary += line;
    snprintf(line, sizeof(line), "    imported-module same-test repeat count: %d\n", manifest.repeat_count);
    summary += line;
    summary += "    imported-module same-test runner groups:\n";

    for (size_t owner_index = 0; owner_index < manifest.imported_module_owner_count; ++owner_index) {
        const HistoricalFlakeStressOwner& owner = manifest.imported_module_owners[owner_index];
        snprintf(line, sizeof(line), "      - %s: %zu files x %d repeats\n",
                 owner.owner_name, owner.proof_path_count, manifest.repeat_count);
        summary += line;
    }

    return summary;
}

void print_imported_module_same_test_stress_runner_summary(
    const ImportedModuleSameTestStressRunnerManifest& manifest) {
    const std::string summary = render_imported_module_same_test_stress_runner_summary(manifest);
    printf("%s", summary.c_str());
}

void collect_stress_files(VjFileList* list) {
    list->clear();
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        (void)append_path_once(list, k_stress_paths[i]);
    }
}

const char* first_missing_stress_path(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (!file_exists(k_stress_paths[i])) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

const char* first_helper_library_stress_path(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (is_helper_library_path(k_stress_paths[i])) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

bool has_named_stress_counterpart_for_helper_library_module(const char* helper_path) {
    if (!helper_path) return false;

    const char* helper_basename = path_basename(helper_path);
    if (!helper_basename) return false;

    const char* helper_stem_start = helper_basename;
    if (strncmp(helper_stem_start, "test_", 5) == 0) {
        helper_stem_start += 5;
    }
    if (strncmp(helper_stem_start, "test", 4) == 0 &&
        std::isupper(static_cast<unsigned char>(helper_stem_start[4]))) {
        helper_stem_start += 4;
    }

    const char* helper_stem_end = strstr(helper_stem_start, "_helper_lib.vj");
    if (!helper_stem_end) {
        helper_stem_end = strstr(helper_stem_start, "_lib.vj");
    }
    if (!helper_stem_end) {
        helper_stem_end = strstr(helper_stem_start, "HelperLib.vj");
    }
    if (!helper_stem_end || helper_stem_end <= helper_stem_start) return false;

    std::string const helper_stem(helper_stem_start, helper_stem_end - helper_stem_start);
    if (helper_stem.empty()) return false;

    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); ++i) {
        const char* stress_basename = path_basename(k_stress_paths[i]);
        if (stress_basename && contains_case_insensitive(stress_basename, helper_stem.c_str())) {
            return true;
        }
    }
    return false;
}

const char* first_debug_stress_path(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (path_has_prefix(k_stress_paths[i], "tests/debug")) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

const char* first_profile_stress_path(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (is_profile_path(k_stress_paths[i])) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

const char* first_non_release_test_named_stress_path(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (!is_release_test_module_path(k_stress_paths[i])) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

const char* first_duplicate_stress_path_declaration(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); ++i) {
        for (size_t j = i + 1; j < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); ++j) {
            if (existing_test_paths_equivalent(k_stress_paths[i], k_stress_paths[j])) {
                return k_stress_paths[i];
            }
        }
    }
    return nullptr;
}

const char* first_non_assert_backed_stress_path(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (!file_contains_assert_call(k_stress_paths[i])) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

const char* first_stress_path_without_standard_main_entrypoint(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (!file_has_standard_main_entrypoint(k_stress_paths[i])) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

const char* first_stress_path_with_legacy_top_level_main_invocation(void) {
    for (size_t i = 0; i < sizeof(k_stress_paths) / sizeof(k_stress_paths[0]); i++) {
        if (file_has_legacy_top_level_main_invocation(k_stress_paths[i])) {
            return k_stress_paths[i];
        }
    }
    return nullptr;
}

const char* first_non_assert_backed_quick_path(void) {
    VjFileList files;
    collect_from_dir(&files, "tests", BATCH_MODE_QUICK);
    std::sort(files.begin(), files.end());

    for (const std::string& path : files) {
        if (!file_contains_assert_call(path.c_str())) {
            return remember_path_for_report(path);
        }
    }
    return nullptr;
}

const char* first_non_assert_backed_long_path(void) {
    VjFileList files;
    collect_from_dir(&files, "tests", BATCH_MODE_LONG);
    std::sort(files.begin(), files.end());

    for (const std::string& path : files) {
        if (!file_contains_assert_call(path.c_str())) {
            return remember_path_for_report(path);
        }
    }
    return nullptr;
}

const char* first_collected_path_without_standard_main_entrypoint(BatchMode mode) {
    VjFileList files;
    collect_from_dir(&files, "tests", mode);
    std::sort(files.begin(), files.end());

    for (const std::string& path : files) {
        if (!file_has_standard_main_entrypoint(path.c_str())) {
            return remember_path_for_report(path);
        }
    }
    return nullptr;
}

const char* first_collected_path_with_legacy_top_level_main_invocation(BatchMode mode) {
    VjFileList files;
    collect_from_dir(&files, "tests", mode);
    std::sort(files.begin(), files.end());

    for (const std::string& path : files) {
        if (file_has_legacy_top_level_main_invocation(path.c_str())) {
            return remember_path_for_report(path);
        }
    }
    return nullptr;
}

bool run_vj_file_once(const char* path, int timeout_sec, char* errbuf, size_t errbuf_len) {
    char capture_template[] = "/tmp/vj-w15-batch-XXXXXX";
    int const capture_fd = mkstemp(capture_template);
    if (capture_fd < 0) {
        snprintf(errbuf, errbuf_len, "mkstemp failed: %s", strerror(errno)); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        return false;
    }

    pid_t const pid = fork();
    if (pid < 0) {
        close(capture_fd);
        unlink(capture_template);
        snprintf(errbuf, errbuf_len, "fork failed: %s", strerror(errno)); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        return false;
    }

    if (pid == 0) {
        alarm(timeout_sec);
        dup2(capture_fd, STDOUT_FILENO);
        dup2(capture_fd, STDERR_FILENO);
        close(capture_fd);
        execl(vj_bin, vj_bin, "run", path, nullptr);
        _exit(127);
    }

    close(capture_fd);

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            unlink(capture_template);
            snprintf(errbuf, errbuf_len, "waitpid failed: %s", strerror(errno)); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
            return false;
        }
    }

    if (status == 0) {
        if (capture_file_has_failure_marker(capture_template)) {
            snprintf(errbuf, errbuf_len, "reported failure marker in output");
            append_failure_output(capture_template, errbuf, errbuf_len);
            unlink(capture_template);
            return false;
        }
        unlink(capture_template);
        return true;
    }

    if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM) {
        snprintf(errbuf, errbuf_len, "timed out after %d seconds", timeout_sec);
        append_failure_output(capture_template, errbuf, errbuf_len);
        unlink(capture_template);
        return false;
    }

    if (WIFEXITED(status)) {
        snprintf(errbuf, errbuf_len, "exit code %d", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        snprintf(errbuf, errbuf_len, "signal %d", WTERMSIG(status));
    } else {
        snprintf(errbuf, errbuf_len, "unknown failure status %d", status);
    }
    append_failure_output(capture_template, errbuf, errbuf_len);
    unlink(capture_template);
    return false;
}

bool run_shared_module_cache_prewarm_once(const char* path, bool prepare_entry_cache,
                                          int timeout_sec, char* errbuf, size_t errbuf_len) {
    char capture_template[] = "/tmp/vj-w15-prewarm-XXXXXX";
    int const capture_fd = mkstemp(capture_template);
    if (capture_fd < 0) {
        snprintf(errbuf, errbuf_len, "mkstemp failed: %s", strerror(errno)); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        return false;
    }

    pid_t const pid = fork();
    if (pid < 0) {
        close(capture_fd);
        unlink(capture_template);
        snprintf(errbuf, errbuf_len, "fork failed: %s", strerror(errno)); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
        return false;
    }

    if (pid == 0) {
        alarm(timeout_sec);
        dup2(capture_fd, STDOUT_FILENO);
        dup2(capture_fd, STDERR_FILENO);
        close(capture_fd);
        execl(vj_bin, vj_bin, "run",
              prepare_entry_cache ? "--prepare-entry-cache" : "--prepare-module-cache", path,
              nullptr);
        _exit(127);
    }

    close(capture_fd);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            unlink(capture_template);
            snprintf(errbuf, errbuf_len, "waitpid failed: %s", strerror(errno)); // NOLINT(concurrency-mt-unsafe): serial test harness boundary.
            return false;
        }
    }

    if (status == 0) {
        unlink(capture_template);
        return true;
    }

    if (WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM) {
        snprintf(errbuf, errbuf_len, "timed out after %d seconds", timeout_sec);
    } else if (WIFEXITED(status)) {
        snprintf(errbuf, errbuf_len, "exit code %d", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        snprintf(errbuf, errbuf_len, "signal %d", WTERMSIG(status));
    } else {
        snprintf(errbuf, errbuf_len, "unknown failure status %d", status);
    }
    append_failure_output(capture_template, errbuf, errbuf_len);
    unlink(capture_template);
    return false;
}

BatchMode parse_mode(int argc, char** argv) {
    if (argc < 2) return BATCH_MODE_QUICK;
    for (const auto& lane : K_BATCH_LANE_MANIFEST) {
        if (strcmp(argv[1], lane.cli_arg) == 0) {
            return lane.mode;
        }
    }
    return BATCH_MODE_QUICK;
}

TEST(batch_output_detects_bracket_fail_marker) {
    ASSERT(output_has_failure_marker_text("[FAIL] hidden regression\n"),
           "bracket FAIL marker should be treated as a batch failure");
}

TEST(batch_output_detects_plain_fail_marker) {
    ASSERT(output_has_failure_marker_text("  FAIL: hidden regression\n"),
           "plain FAIL marker should be treated as a batch failure");
}

TEST(batch_output_detects_bare_fail_marker) {
    ASSERT(output_has_failure_marker_text("FAIL deep recursion\n"),
           "bare FAIL prefix should be treated as a batch failure");
}

TEST(batch_output_detects_summary_failed_marker) {
    ASSERT(output_has_failure_marker_text("Some tests FAILED!\n"),
           "summary FAILED marker should be treated as a batch failure");
}

TEST(batch_output_ignores_non_failure_failed_substring) {
    ASSERT(!output_has_failure_marker_text("error_code=RESPONSE_SEND_FAILED\n"),
           "embedded FAILED substrings should not be treated as batch failures");
}

TEST(batch_output_ignores_pass_output) {
    ASSERT(!output_has_failure_marker_text("PASS\nall good\n"),
           "non-failure output should not be treated as a batch failure");
}

TEST(capture_file_detects_failure_marker_across_buffer_boundary) {
    char capture_template[] = "/tmp/vj-w15-marker-XXXXXX";
    int const capture_fd = mkstemp(capture_template);
    ASSERT(capture_fd >= 0, "mkstemp should create a capture file for boundary testing");

    std::string content(1012, 'a');
    content += " FAILED! hidden regression across boundary\n";

    const ssize_t written = write(capture_fd, content.c_str(), content.size());
    close(capture_fd);
    ASSERT(written == static_cast<ssize_t>(content.size()),
           "boundary test should write the full capture payload");

    const bool found = capture_file_has_failure_marker(capture_template);
    unlink(capture_template);
    ASSERT(found,
           "failure markers that cross capture-buffer boundaries should still be detected");
}

TEST(assert_detector_ignores_comments_and_strings) {
    ASSERT(!source_contains_assert_call_in_code("// assert(comment only)\nfunc main() -> int { return 0; }\n"),
           "comment-only assert text should not count as runnable proof");
    ASSERT(!source_contains_assert_call_in_code("func main() -> int { print(\"assert(string only)\"); return 0; }\n"),
           "string-literal assert text should not count as runnable proof");
    ASSERT(!source_contains_assert_call_in_code("func assert(value: bool) -> int { return 0; }\nfunc main() -> int { return 0; }\n"),
           "declaring a helper named assert should not count as an assert-backed proof");
    ASSERT(!source_contains_assert_call_in_code("func main() -> int { myassert(true); return 0; }\n"),
           "identifier suffixes ending in assert should not count as the builtin assert proof");
    ASSERT(!source_contains_assert_call_in_code("func main() -> int { checker.assert(true); return 0; }\n"),
           "member-qualified assert calls should not count as builtin assert-backed proof");
    ASSERT(!source_contains_assert_call_in_code("func main() -> int { checker . assert(true); return 0; }\n"),
           "member-qualified assert calls should stay excluded even with spacing around the dot");
}

TEST(assert_detector_finds_real_assert_calls) {
    ASSERT(source_contains_assert_call_in_code("func main() -> int {\n    assert(true, \"real proof\");\n    return 0;\n}\n"),
           "real assert call should count as runnable proof");
    ASSERT(source_contains_assert_call_in_code("func main() -> int {\n    assert (true, \"whitespace proof\");\n    return 0;\n}\n"),
           "assert calls with whitespace before ( should count as runnable proof");
    ASSERT(source_contains_assert_call_in_code("func main() -> int {\n    assert\n    (true, \"newline proof\");\n    return 0;\n}\n"),
           "assert calls split across whitespace should count as runnable proof");
}

TEST(main_entrypoint_detector_ignores_comments_and_strings) {
    ASSERT(!source_contains_standard_main_entrypoint_in_code("// func main() -> int\nfunc notMain() -> int { return 0; }\n"),
           "comment-only main signature text should not count as a standard proof entrypoint");
    ASSERT(!source_contains_standard_main_entrypoint_in_code("func notMain() -> int { print(\"func main() -> int\"); return 0; }\n"),
           "string-literal main signature text should not count as a standard proof entrypoint");
    ASSERT(!source_contains_standard_main_entrypoint_in_code("prefixfunc main() -> int\n"),
           "prefixed identifier text should not count as a real main signature");
    ASSERT(!source_contains_standard_main_entrypoint_in_code("func main() -> integer { return 0; }\n"),
           "longer return-type identifiers should not count as the standard int entrypoint");
}

TEST(main_entrypoint_detector_finds_real_standard_entrypoint) {
    ASSERT(source_contains_standard_main_entrypoint_in_code("func helper() -> int { return 1; }\nfunc main() -> int {\n    return helper();\n}\n"),
           "real standard main entrypoint should count as a runnable proof");
    ASSERT(source_contains_standard_main_entrypoint_in_code("func main () -> int {\n    return 0;\n}\n"),
           "main entrypoints with whitespace before () should count as runnable proof");
    ASSERT(source_contains_standard_main_entrypoint_in_code("func\nmain()\n->\nint {\n    return 0;\n}\n"),
           "main entrypoints split across whitespace should count as runnable proof");
}

TEST(legacy_main_invocation_detector_ignores_comments_strings_and_in_function_calls) {
    ASSERT(!source_contains_legacy_top_level_main_invocation_in_code("// main();\nfunc main() -> int { return 0; }\n"),
           "comment-only main invocation text should not count as a legacy top-level call");
    ASSERT(!source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { print(\"main();\"); return 0; }\n"),
           "string-literal main invocation text should not count as a legacy top-level call");
    ASSERT(!source_contains_legacy_top_level_main_invocation_in_code("func helper() -> int { main(); return 0; }\nfunc main() -> int { return 0; }\n"),
           "in-function main calls should not count as legacy top-level proof wiring");
    ASSERT(!source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { return 0; }\nhelper_main();\n"),
           "top-level identifiers ending in main should not count as legacy double-invocation wiring");
    ASSERT(!source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { return 0; }\nhelper.main();\n"),
           "member-qualified top-level main calls should not count as legacy double-invocation wiring");
    ASSERT(!source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { return 0; }\nhelper . main();\n"),
           "member-qualified top-level main calls should stay excluded even with spacing around the dot");
    ASSERT(!source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { return 0; }\nhelper_main ();\n"),
           "identifier suffixes with whitespace before () should not count as legacy double-invocation wiring");
}

TEST(legacy_main_invocation_detector_finds_real_top_level_call) {
    ASSERT(source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { return 0; }\n\nmain();\n"),
           "real top-level main call should count as legacy proof wiring");
    ASSERT(source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { return 0; }\n\nmain ( );\n"),
           "top-level main call with whitespace should still count as legacy proof wiring");
    ASSERT(source_contains_legacy_top_level_main_invocation_in_code("func main() -> int { return 0; }\n\nmain()\n;\n"),
           "top-level main call split across whitespace should still count as legacy proof wiring");
}

TEST(quick_batch_skips_helper_library_modules) {
    VjFileList files;
    collect_vj_files(&files, BATCH_MODE_QUICK);
    for (size_t i = 0; i < helper_library_module_count(); ++i) {
        ASSERT(!list_contains_path(&files, k_helper_library_modules[i]),
               "quick batch should skip helper library modules that are not runnable proofs");
    }
}

TEST(quick_batch_helper_library_blockers_must_have_named_stress_coverage) {
    for (size_t i = 0; i < helper_library_module_count(); ++i) {
        ASSERT(has_named_stress_counterpart_for_helper_library_module(k_helper_library_modules[i]),
               "helper-library quick-blocker must be represented by a named stress smoke path");
    }
}

TEST(release_batches_skip_dedicated_stress_fixtures) {
    VjFileList quick_files;
    collect_vj_files(&quick_files, BATCH_MODE_QUICK);
    ASSERT(!list_contains_path(&quick_files, "tests/express/testStress.vj"),
           "quick batch should skip dedicated stress fixtures");
    ASSERT(!list_contains_path(&quick_files, "tests/express/testNestedRouterStressLoop.vj"),
           "quick batch should skip nested-router stress-only fixtures");

    VjFileList long_files;
    collect_vj_files(&long_files, BATCH_MODE_LONG);
    ASSERT(!list_contains_path(&long_files, "tests/express/testStress.vj"),
           "long batch should skip dedicated stress fixtures");
    ASSERT(!list_contains_path(&long_files, "tests/express/testNestedRouterStressLoop.vj"),
           "long batch should skip nested-router stress-only fixtures");
}

TEST(stress_path_detector_catches_future_named_fixtures) {
    ASSERT(is_stress_only_path("tests/express/testFutureStressCase.vj"),
           "stress-named fixtures should stay out of non-stress release lanes");
    ASSERT(is_stress_only_path("tests/stress/testRouterSoak.vj"),
           "tests/stress fixtures should stay out of non-stress release lanes");
    ASSERT(!is_stress_only_path("tests/express/testRouterContract.vj"),
           "ordinary supported regressions should stay eligible for non-stress release lanes");
}

TEST(quick_batch_collects_only_assert_backed_release_proofs) {
    const char* invalid_path = first_non_assert_backed_quick_path();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "quick batch should only collect assert-backed release proofs");
}

TEST(long_batch_collects_only_assert_backed_release_proofs) {
    const char* invalid_path = first_non_assert_backed_long_path();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "long batch should only collect assert-backed release proofs");
}

TEST(quick_batch_collects_only_standard_main_entrypoint_proofs) {
    const char* invalid_path = first_collected_path_without_standard_main_entrypoint(BATCH_MODE_QUICK);
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "quick batch should only collect proofs with a standard main() -> int entrypoint");
}

TEST(long_batch_collects_only_standard_main_entrypoint_proofs) {
    const char* invalid_path = first_collected_path_without_standard_main_entrypoint(BATCH_MODE_LONG);
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "long batch should only collect proofs with a standard main() -> int entrypoint");
}

TEST(quick_batch_avoids_legacy_top_level_main_double_invocation) {
    const char* invalid_path = first_collected_path_with_legacy_top_level_main_invocation(BATCH_MODE_QUICK);
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "quick batch should avoid legacy top-level main() double invocation");
}

TEST(long_batch_avoids_legacy_top_level_main_double_invocation) {
    const char* invalid_path = first_collected_path_with_legacy_top_level_main_invocation(BATCH_MODE_LONG);
    ASSERT(invalid_path == nullptr,
                        invalid_path ? invalid_path
                                     : "long batch should avoid legacy top-level main() double invocation");
}

TEST(batch_lane_manifest_lists_explicit_categories) {
    ASSERT(batch_lane_manifest_count() == 3,
           "Week 15 batch runner should keep exactly three explicit lane categories");
    ASSERT(strcmp(batch_lane_batch_label(BATCH_MODE_QUICK), "quick batch") == 0,
           "quick lane should keep an explicit quick-batch label");
    ASSERT(strcmp(batch_lane_batch_label(BATCH_MODE_LONG), "long-running batch") == 0,
           "long lane should keep an explicit long-running batch label");
    ASSERT(strcmp(batch_lane_batch_label(BATCH_MODE_STRESS), "stress batch") == 0,
           "stress lane should keep an explicit stress-batch label");
    ASSERT(strcmp(batch_lane_build_step_name(BATCH_MODE_QUICK), "test-w15-backend") == 0,
           "quick lane should stay bound to the default Week 15 build step");
    ASSERT(strcmp(batch_lane_build_step_name(BATCH_MODE_LONG), "test-w15-backend-long") == 0,
           "long lane should stay bound to the long-running Week 15 build step");
    ASSERT(strcmp(batch_lane_build_step_name(BATCH_MODE_STRESS), "test-w15-backend-stress") == 0,
           "stress lane should stay bound to the explicit Week 15 stress build step");
    ASSERT(!batch_lane_uses_declared_suite_manifest(BATCH_MODE_QUICK),
           "quick lane should keep collector-owned file discovery instead of the explicit stress manifest");
    ASSERT(!batch_lane_uses_declared_suite_manifest(BATCH_MODE_LONG),
           "long lane should keep collector-owned file discovery instead of the explicit stress manifest");
    ASSERT(batch_lane_uses_declared_suite_manifest(BATCH_MODE_STRESS),
           "stress lane should stay on the explicit declared proof manifest");
}

TEST(batch_timeout_policy_manifest_is_explicit_and_named) {
    ASSERT(batch_timeout_policy_manifest_count() == 3,
           "Week 15 batch runner should keep exactly three explicit timeout policy entries");
    ASSERT(strcmp(batch_timeout_policy_name(BATCH_MODE_QUICK, "tests/express/testApp.vj"),
                  "quick integration timeout") == 0,
           "quick lane should keep a named integration timeout policy");
    ASSERT(batch_timeout_policy_seconds(BATCH_MODE_QUICK, "tests/express/testApp.vj") == 8,
           "quick lane should keep the focused integration timeout budget");
    ASSERT(strcmp(batch_timeout_policy_name(BATCH_MODE_LONG, "tests/express/testRouter.vj"),
                  "long-running integration timeout") == 0,
           "long lane should keep a named long-running integration timeout policy");
    ASSERT(batch_timeout_policy_seconds(BATCH_MODE_LONG, "tests/express/testRouter.vj") == 20,
           "long lane should keep the named long-running integration timeout budget");
    ASSERT(strcmp(batch_timeout_policy_name(BATCH_MODE_LONG, "benchmarks/express/routerProfileBench.vj"),
                  "profile fixture timeout") == 0,
           "profile fixtures should stay on the explicit long-lane override policy");
    ASSERT(batch_timeout_policy_seconds(BATCH_MODE_LONG, "benchmarks/express/routerProfileBench.vj") == 60,
           "profile fixtures should keep the explicit longer timeout budget");
    ASSERT(strcmp(batch_timeout_policy_name(BATCH_MODE_STRESS, "tests/express/testStress.vj"),
                  "stress suite timeout") == 0,
           "stress lane should keep a named stress timeout policy");
    ASSERT(batch_timeout_policy_seconds(BATCH_MODE_STRESS, "tests/express/testStress.vj") == 12,
           "stress lane should keep the explicit stress timeout budget");
}

TEST(batch_timeout_policy_has_direct_handler_direct_override_in_quick_lane) {
    ASSERT(batch_timeout_policy_seconds(BATCH_MODE_QUICK, "tests/express/testDirectHandlers.vj") == 12,
           "quick lane should give direct-handler regression a longer timeout than default");
}

void assert_quick_exclusion_entries(const VjFileList& quick_files) {
    for (size_t i = 0; i < quick_batch_exclusion_manifest_count(); ++i) {
        const QuickBatchExclusionManifest& exclusion = quick_batch_exclusion_manifest()[i];
        ASSERT(classify_skip_reason(exclusion.path, BATCH_MODE_QUICK) == exclusion.reason,
               "manifested quick exclusion should still classify to its declared skip reason");
        if (exclusion.reason == BATCH_SKIP_STRESS_ONLY) {
            ASSERT(strcmp(exclusion.policy_name, "stress-only path") == 0,
                   "stress quick exclusion manifest should stay tied to the named stress-only policy");
            ASSERT(strcmp(exclusion.coverage_owner, "test-w15-backend-stress declared suite") == 0,
                   "stress quick exclusion manifest should keep each excluded proof tied to the stress owner");
        } else if (exclusion.reason == BATCH_SKIP_DEFERRED_DEBT) {
            ASSERT(strcmp(exclusion.policy_name, "deferred synthetic-large proof") == 0,
                   "deferred quick exclusion manifest should stay tied to the named deferred policy");
            ASSERT(strcmp(exclusion.coverage_owner, "stage11 deferred VJ test debt manifest") == 0,
                   "deferred quick exclusion manifest should keep each excluded proof tied to the deferred owner");
        } else {
            ASSERT(false, "quick exclusion manifest should only contain named stress-only or deferred proofs");
        }
        ASSERT(!list_contains_path(&quick_files, exclusion.path),
               "manifested quick exclusions should stay out of the focused quick proof set");
    }
}

TEST(quick_batch_exclusion_manifest_is_explicit_and_reviewed) {
    VjFileList quick_files;
    BatchSelectionDiagnostics diagnostics{};
    collect_from_dir(&quick_files, "tests", BATCH_MODE_QUICK, &diagnostics);

    size_t stress_exclusion_count = 0;
    size_t deferred_exclusion_count = 0;
    for (size_t i = 0; i < quick_batch_exclusion_manifest_count(); ++i) {
        const QuickBatchExclusionManifest& exclusion = quick_batch_exclusion_manifest()[i];
        if (exclusion.reason == BATCH_SKIP_STRESS_ONLY) {
            stress_exclusion_count++;
        } else if (exclusion.reason == BATCH_SKIP_DEFERRED_DEBT) {
            deferred_exclusion_count++;
        }
    }

    ASSERT(quick_batch_exclusion_manifest_count() == 3,
           "quick batch should keep exactly three intentionally excluded quick proofs");
    ASSERT(stress_exclusion_count == 2,
           "quick exclusion manifest should keep two explicit stress-only fixtures");
    ASSERT(deferred_exclusion_count == 1,
           "quick exclusion manifest should keep one deferred synthetic-large fixture");
    ASSERT(diagnostics.skipped_stress_only == stress_exclusion_count,
           "quick diagnostics should report the intentionally excluded stress-only proofs");
    ASSERT(diagnostics.skipped_deferred_debt == deferred_exclusion_count,
           "quick diagnostics should report the intentionally excluded deferred proofs");
    BatchSelectionDiagnostics named_exclusion_diagnostics{};
    named_exclusion_diagnostics.skipped_stress_only = stress_exclusion_count;
    named_exclusion_diagnostics.skipped_deferred_debt = deferred_exclusion_count;
    ASSERT(!batch_selection_diagnostics_has_blockers(named_exclusion_diagnostics),
           "intentional quick exclusions should stay non-blocking when isolated from proof debt");

    assert_quick_exclusion_entries(quick_files);
}

TEST(long_batch_has_explicit_named_classification_policies) {
    static const char* const expected_policy_names[] = {
        "missing path",
        "debug-only module",
        "helper library module",
        "non-release module",
        "fixture-only quarantine",
        "stress-only path",
        "deferred synthetic-large proof",
        "negative semantic fixture",
        "assert-backed proof requirement",
        "standard main() -> int requirement",
        "legacy top-level main() double invocation",
    };
    ASSERT(batch_lane_policy_count(BATCH_MODE_LONG) == 11,
           "long lane should be governed by one explicit policy set");
    for (size_t i = 0; i < sizeof(expected_policy_names) / sizeof(expected_policy_names[0]); ++i) {
        const char* actual_policy_name = batch_lane_policy_name_at(BATCH_MODE_LONG, i);
        ASSERT(actual_policy_name != nullptr,
               "long lane should expose each policy name by index");
        ASSERT(strcmp(actual_policy_name, expected_policy_names[i]) == 0,
               "long lane policy order should stay explicit and auditable");
    }

    ASSERT(batch_lane_policy_name_for_reason(BATCH_MODE_LONG, BATCH_SKIP_NO_STANDARD_MAIN) != nullptr,
           "long lane skip reason for main() entry contract must map to named policy");
}

TEST(quick_batch_has_explicit_named_classification_policies) {
    static const char* const expected_policy_names[] = {
        "missing path",
        "debug-only module",
        "helper library module",
        "non-release module",
        "fixture-only quarantine",
        "stress-only path",
        "deferred synthetic-large proof",
        "negative semantic fixture",
        "quick-only profile path",
        "assert-backed proof requirement",
        "standard main() -> int requirement",
        "legacy top-level main() double invocation",
    };
    ASSERT(batch_lane_policy_count(BATCH_MODE_QUICK) == 12,
           "quick lane should be governed by one explicit policy set");
    for (size_t i = 0; i < sizeof(expected_policy_names) / sizeof(expected_policy_names[0]); ++i) {
        const char* actual_policy_name = batch_lane_policy_name_at(BATCH_MODE_QUICK, i);
        ASSERT(actual_policy_name != nullptr,
               "quick lane should expose each policy name by index");
        ASSERT(strcmp(actual_policy_name, expected_policy_names[i]) == 0,
               "quick lane policy order should stay explicit and auditable");
    }

    ASSERT(batch_lane_policy_name_for_reason(BATCH_MODE_QUICK, BATCH_SKIP_NO_STANDARD_MAIN) != nullptr,
           "quick lane skip reason for main() entry contract must map to named policy");
}

TEST(skip_reason_prefers_primary_contract_blocker_in_selection_order) {
    char temp_template[] = "tests/integration/testW15PrimaryBlockerXXXXXX.vj";
    int const fd = mkstemps(temp_template, 3);
    ASSERT(fd >= 0, "mkstemps should create a temp proof file");

    const char* source = "func main() -> int { return 0; }\nmain();\n";
    const ssize_t written = write(fd, source, strlen(source));
    close(fd);
    ASSERT(written == static_cast<ssize_t>(strlen(source)),
           "temp proof fixture should be written fully");

    const BatchSkipReason quick_reason = classify_skip_reason(temp_template, BATCH_MODE_QUICK);
    unlink(temp_template);
    ASSERT(quick_reason == BATCH_SKIP_NO_ASSERT,
           "release-proof selection should report the first blocking contract reason before later checks");
}

TEST(quick_batch_selection_diagnostics_report_legacy_main_skips) {
    VjFileList files;
    BatchSelectionDiagnostics diagnostics{};
    collect_from_dir(&files, "tests", BATCH_MODE_QUICK, &diagnostics);
    std::sort(files.begin(), files.end());

    ASSERT(diagnostics.total_candidates >= diagnostics.selected,
           "selection diagnostics should account for every candidate proof");
    ASSERT((diagnostics.skipped_legacy_top_level_main == 0) ==
               diagnostics.first_skipped_legacy_top_level_main_path.empty(),
           "quick diagnostics should keep the legacy-main count and first path consistent");
}

TEST(selection_diagnostics_primary_blockers_fail_batch_mode) {
    BatchSelectionDiagnostics diagnostics{};
    diagnostics.skipped_missing = 1;
    diagnostics.first_skipped_missing_path = "tests/integration/testMissingBlocker.vj";

    ASSERT(batch_selection_diagnostics_has_blockers(diagnostics),
           "missing proof paths should block release-lane batch execution");
    const char* blocker = batch_selection_primary_blocker_message(diagnostics, BATCH_MODE_QUICK);
    ASSERT(blocker != nullptr && strstr(blocker, "missing path") != nullptr,
           "quick/long batch blocker output should report the primary blocked proof class");
    ASSERT(strstr(blocker, diagnostics.first_skipped_missing_path.c_str()) != nullptr,
           "quick/long batch blocker output should include the first blocked proof path");
}

TEST(quick_batch_selection_diagnostics_blocks_shortcut_classifications) {
    BatchSelectionDiagnostics diagnostics{};
    diagnostics.skipped_debug = 1;
    diagnostics.first_skipped_debug_path = "tests/integration/testDebugBlocker.vj";
    diagnostics.skipped_stress_only = 1;
    diagnostics.first_skipped_stress_only_path = "tests/express/testStressBlocker.vj";
    diagnostics.skipped_helper_library = 1;
    diagnostics.first_skipped_helper_library_path = "tests/express/testHelperLibraryBlocker.vj";
    diagnostics.skipped_profile = 1;
    diagnostics.first_skipped_profile_path = "tests/bench/testProfileBlocker.vj";

    ASSERT(batch_selection_diagnostics_has_blockers(diagnostics),
           "release-lane shortcut classifications other than stress-only should hard-fail quick/long batch selection");

    BatchSelectionDiagnostics profile_only_diagnostics{};
    profile_only_diagnostics.skipped_profile = 1;
    profile_only_diagnostics.first_skipped_profile_path = "tests/express/testProfileBlocker.vj";
    ASSERT(batch_selection_diagnostics_has_blockers(profile_only_diagnostics),
           "quick/long batch selection must hard-fail on profile-classification shortcuts");
}

TEST(quick_batch_selection_diagnostics_report_stress_only_without_blocking) {
    BatchSelectionDiagnostics diagnostics{};
    diagnostics.skipped_stress_only = 1;
    diagnostics.first_skipped_stress_only_path = "tests/express/testStressBlocker.vj";

    ASSERT(!batch_selection_diagnostics_has_blockers(diagnostics),
           "named stress-only fixtures should stay visible in quick diagnostics without blocking the quick lane");
    ASSERT(batch_selection_primary_blocker_reason(diagnostics, BATCH_MODE_QUICK) == BATCH_SKIP_NONE,
           "stress-only diagnostics should not become the quick-lane primary blocker");
}

TEST(long_batch_primary_blocker_message_uses_named_policy_label) {
    BatchSelectionDiagnostics diagnostics{};
    diagnostics.skipped_legacy_top_level_main = 1;
    diagnostics.first_skipped_legacy_top_level_main_path = "tests/express/testLegacyTopLevelMain.vj";

    const char* blocker = batch_selection_primary_blocker_message(diagnostics, BATCH_MODE_LONG);
    ASSERT(blocker != nullptr &&
           strstr(blocker, "legacy top-level main() double invocation") != nullptr,
           "long batch blocker output should use named policy label text");
    ASSERT(strstr(blocker, diagnostics.first_skipped_legacy_top_level_main_path.c_str()) != nullptr,
           "long batch blocker output should include the first legacy top-level main blocked path");
}

TEST(quick_batch_primary_blocker_message_uses_named_policy_label) {
    BatchSelectionDiagnostics diagnostics{};
    diagnostics.skipped_profile = 1;
    diagnostics.first_skipped_profile_path = "tests/express/testProfileProbe.vj";

    const char* blocker = batch_selection_primary_blocker_message(diagnostics, BATCH_MODE_QUICK);
    ASSERT(blocker != nullptr && strstr(blocker, "quick-only profile") != nullptr,
           "quick batch blocker output should use named policy label text");
    ASSERT(strstr(blocker, diagnostics.first_skipped_profile_path.c_str()) != nullptr,
           "quick batch blocker output should include the first quick-only profile blocked path");
}

TEST(quick_batch_selection_diagnostics_report_missing_broken_symlink_targets) {
    const std::string missing_target = "tests/integration/testW15MissingTargetFixture.vj";
    unlink(missing_target.c_str());

    char alias_template[] = "tests/integration/testW15MissingAliasXXXXXX.vj";
    int const alias_fd = mkstemps(alias_template, 3);
    ASSERT(alias_fd >= 0, "mkstemps should reserve a quick-batch alias path for a missing target");
    close(alias_fd);
    ASSERT(unlink(alias_template) == 0,
           "reserved quick-batch alias path should be removed before creating the broken symlink");
    ASSERT(symlink(missing_target.c_str(), alias_template) == 0,
           "broken quick-batch alias symlink should be created");

    VjFileList files;
    BatchSelectionDiagnostics diagnostics{};
    collect_from_dir(&files, "tests/integration", BATCH_MODE_QUICK, &diagnostics);

    ASSERT(!list_contains_path(&files, alias_template),
           "quick batch should not collect broken proof-path symlinks");
    ASSERT(diagnostics.skipped_missing > 0,
           "quick diagnostics should report broken proof-path symlinks as missing blockers");
    ASSERT(!diagnostics.first_skipped_missing_path.empty(),
           "quick diagnostics should remember the first broken proof-path symlink");

    unlink(alias_template);
}

TEST(quick_batch_selection_deduplicates_symlink_alias_paths) {
    char target_template[] = "tests/integration/testW15BatchTargetXXXXXX.vj";
    int const target_fd = mkstemps(target_template, 3);
    ASSERT(target_fd >= 0, "mkstemps should create a real quick-batch proof file");

    const char* source = "func main() -> int {\n    assert(true, \"ok\");\n    return 0;\n}\n";
    const ssize_t written = write(target_fd, source, strlen(source));
    close(target_fd);
    ASSERT(written == static_cast<ssize_t>(strlen(source)),
           "quick-batch target proof should be written fully");
    const std::string target_real_path = canonicalize_existing_test_path(target_template);

    char alias_template[] = "tests/integration/testW15BatchAliasXXXXXX.vj";
    int const alias_fd = mkstemps(alias_template, 3);
    ASSERT(alias_fd >= 0, "mkstemps should reserve a quick-batch alias path");
    close(alias_fd);
    unlink(alias_template);
    ASSERT(symlink(target_real_path.c_str(), alias_template) == 0,
           "quick-batch alias symlink should be created");

    VjFileList files;
    BatchSelectionDiagnostics diagnostics{};
    collect_from_dir(&files, "tests", BATCH_MODE_QUICK, &diagnostics);
    std::sort(files.begin(), files.end());

    size_t match_count = 0;
    for (const std::string& path : files) {
        if (existing_test_paths_equivalent(path.c_str(), target_template)) {
            ++match_count;
        }
    }

    unlink(alias_template);
    unlink(target_template);

    ASSERT(match_count == 1,
           "quick batch should keep only one runnable proof for a symlinked alias pair");
    ASSERT(diagnostics.skipped_duplicate_path_alias > 0,
           "quick diagnostics should report duplicate filesystem aliases explicitly");
    ASSERT(!diagnostics.first_skipped_duplicate_path_alias_path.empty(),
           "quick diagnostics should remember the first duplicate filesystem alias path");
}

TEST(quick_batch_skips_symlink_aliases_to_stress_only_fixtures) {
    const std::string stress_target = canonicalize_existing_test_path(
        "tests/express/testNestedRouterStressLoop.vj");
    ASSERT(!stress_target.empty(),
           "stress-fixture target should resolve before alias classification testing");

    char alias_template[] = "tests/integration/testW15NonstressAliasXXXXXX.vj";
    int const alias_fd = mkstemps(alias_template, 3);
    ASSERT(alias_fd >= 0, "mkstemps should reserve a quick-batch alias path for stress fixtures");
    close(alias_fd);
    unlink(alias_template);
    ASSERT(symlink(stress_target.c_str(), alias_template) == 0,
           "stress-fixture alias symlink should be created");

    VjFileList files;
    BatchSelectionDiagnostics diagnostics{};
    collect_from_dir(&files, "tests", BATCH_MODE_QUICK, &diagnostics);
    std::sort(files.begin(), files.end());

    ASSERT(!list_contains_path(&files, alias_template),
           "quick batch should skip symlink aliases that resolve to stress-only fixtures");
    ASSERT(diagnostics.skipped_stress_only > 0,
           "quick diagnostics should report stress-only alias skips explicitly");

    unlink(alias_template);
}

void assert_release_escape_alias_is_rejected(
    const char* alias_path, const VjFileList& quick_files,
    const BatchSelectionDiagnostics& quick_diagnostics, const VjFileList& long_files,
    const BatchSelectionDiagnostics& long_diagnostics) {
    ASSERT(!list_contains_path(&quick_files, alias_path),
           "quick batch should reject symlink aliases that escape the tests release-module root");
    ASSERT(!list_contains_path(&long_files, alias_path),
           "long batch should reject symlink aliases that escape the tests release-module root");
    ASSERT(quick_diagnostics.skipped_non_release_module > 0,
           "quick diagnostics should report non-release-module alias skips explicitly");
    ASSERT(long_diagnostics.skipped_non_release_module > 0,
           "long diagnostics should report non-release-module alias skips explicitly");
    ASSERT(!quick_diagnostics.first_skipped_non_release_module_path.empty(),
           "quick diagnostics should remember the first non-release-module alias path");
    ASSERT(!long_diagnostics.first_skipped_non_release_module_path.empty(),
           "long diagnostics should remember the first non-release-module alias path");
}

void assert_primary_stress_diagnostics(const StressDeclarationDiagnostics& diagnostics) {
    ASSERT(diagnostics.total_declared == 5,
           "stress declaration diagnostics should count every declared proof path");
    ASSERT(diagnostics.runnable == 1,
           "stress declaration diagnostics should leave the non-duplicate valid declaration runnable");
    ASSERT(diagnostics.missing == 1,
           "stress declaration diagnostics should report missing declared proofs explicitly");
    ASSERT(diagnostics.helper_library == 1,
           "stress declaration diagnostics should report helper-library declarations explicitly");
    ASSERT(diagnostics.non_release_module == 1,
           "stress declaration diagnostics should report non-release declarations explicitly");
    ASSERT(diagnostics.duplicate_declaration == 1,
           "stress declaration diagnostics should report duplicate declarations explicitly");
    ASSERT(diagnostics.non_assert_backed == 0,
           "stress declaration diagnostics should not cascade missing or helper paths into no-assert blockers");
    ASSERT(diagnostics.non_standard_main == 0,
           "stress declaration diagnostics should not cascade missing or helper paths into no-standard-main blockers");
    ASSERT(diagnostics.legacy_top_level_main == 0,
           "stress declaration diagnostics should report only the primary structural blocker for helper declarations");
    ASSERT(!diagnostics.first_missing_path.empty(),
           "stress declaration diagnostics should remember the first missing path");
    ASSERT(!diagnostics.first_duplicate_declaration_path.empty(),
           "stress declaration diagnostics should remember the first duplicate declaration");
}

void assert_blocked_stress_diagnostics(const StressDeclarationDiagnostics& diagnostics) {
    ASSERT(diagnostics.total_declared == 4,
           "stress declaration diagnostics should count every blocked duplicate declaration");
    ASSERT(diagnostics.runnable == 0,
           "blocked stress declarations should not be counted as runnable proofs");
    ASSERT(diagnostics.helper_library == 2,
           "helper-library declarations should keep their primary blocker count per blocked path");
    ASSERT(diagnostics.missing == 2,
           "missing declarations should keep their primary blocker count per blocked path");
    ASSERT(diagnostics.duplicate_declaration == 0,
           "blocked declarations should not cascade into duplicate-declaration accounting");
    ASSERT(diagnostics.first_duplicate_declaration_path.empty(),
           "blocked declarations should not record a duplicate-declaration sample path");
}

TEST(release_batches_skip_symlink_aliases_that_escape_tests_root) {
    char target_template[] = "examples/testW15ReleaseEscapeXXXXXX.vj";
    int const target_fd = mkstemps(target_template, 3);
    ASSERT(target_fd >= 0, "mkstemps should create a non-tests proof target");
    const ScopedTempPath target_guard(target_template);

    const char* source = "func main() -> int {\n    assert(true, \"ok\");\n    return 0;\n}\n";
    const ssize_t written = write(target_fd, source, strlen(source));
    close(target_fd);
    ASSERT(written == static_cast<ssize_t>(strlen(source)),
           "non-tests proof target should be written fully");
    const std::string target_real_path = canonicalize_existing_test_path(target_template);

    char alias_template[] = "tests/integration/testW15EscapeAliasXXXXXX.vj";
    int const alias_fd = mkstemps(alias_template, 3);
    ASSERT(alias_fd >= 0, "mkstemps should reserve a release-lane alias path");
    const ScopedTempPath alias_guard(alias_template);
    close(alias_fd);
    unlink(alias_template);
    ASSERT(symlink(target_real_path.c_str(), alias_template) == 0,
           "release-lane alias symlink should be created");

    VjFileList quick_files;
    BatchSelectionDiagnostics quick_diagnostics{};
    collect_from_dir(&quick_files, "tests", BATCH_MODE_QUICK, &quick_diagnostics);
    std::sort(quick_files.begin(), quick_files.end());

    VjFileList long_files;
    BatchSelectionDiagnostics long_diagnostics{};
    collect_from_dir(&long_files, "tests", BATCH_MODE_LONG, &long_diagnostics);
    std::sort(long_files.begin(), long_files.end());

    assert_release_escape_alias_is_rejected(alias_template, quick_files, quick_diagnostics,
                                            long_files, long_diagnostics);
}

TEST(stress_declaration_diagnostics_report_primary_blockers) {
    char valid_template[] = "tests/integration/testW15StressValidXXXXXX.vj";
    int const valid_fd = mkstemps(valid_template, 3);
    ASSERT(valid_fd >= 0, "mkstemps should create a valid temp stress proof");
    const char* valid_source = "func main() -> int { assert(true, \"ok\"); return 0; }\n";
    const ssize_t valid_written = write(valid_fd, valid_source, strlen(valid_source));
    close(valid_fd);
    ASSERT(valid_written == static_cast<ssize_t>(strlen(valid_source)),
           "valid temp stress proof should be written fully");

    char helper_template[] = "tests/integration/testW15StressHelperXXXXXXLib.vj";
    int const helper_fd = mkstemps(helper_template, 7);
    ASSERT(helper_fd >= 0, "mkstemps should create a helper-library temp stress proof");
    const char* helper_source = "func main() -> int { return 0; }\nmain();\n";
    const ssize_t helper_written = write(helper_fd, helper_source, strlen(helper_source));
    close(helper_fd);
    ASSERT(helper_written == static_cast<ssize_t>(strlen(helper_source)),
           "helper-library temp stress proof should be written fully");

    const char* const paths[] = {
        valid_template,
        helper_template,
        "./examples/demos/hello.vj",
        "tests/integration/testW15MissingReleaseProof.vj",
        valid_template,
    };

    StressDeclarationDiagnostics diagnostics;
    collect_stress_declaration_diagnostics(paths, sizeof(paths) / sizeof(paths[0]), &diagnostics);

    unlink(valid_template);
    unlink(helper_template);

    assert_primary_stress_diagnostics(diagnostics);
}

TEST(stress_declaration_diagnostics_do_not_cascade_duplicates_after_primary_blockers) {
    char helper_template[] = "tests/integration/testW15StressBlockedDupXXXXXXLib.vj";
    int const helper_fd = mkstemps(helper_template, 7);
    ASSERT(helper_fd >= 0, "mkstemps should create a helper-library stress proof for blocker ordering");
    const char* helper_source = "func main() -> int { return 0; }\n";
    const ssize_t helper_written = write(helper_fd, helper_source, strlen(helper_source));
    close(helper_fd);
    ASSERT(helper_written == static_cast<ssize_t>(strlen(helper_source)),
           "helper-library blocker fixture should be written fully");

    const char* const paths[] = {
        helper_template,
        helper_template,
        "tests/integration/testW15MissingPrimaryBlocker.vj",
        "tests/integration/testW15MissingPrimaryBlocker.vj",
    };

    StressDeclarationDiagnostics diagnostics;
    collect_stress_declaration_diagnostics(paths, sizeof(paths) / sizeof(paths[0]), &diagnostics);

    unlink(helper_template);

    assert_blocked_stress_diagnostics(diagnostics);
}

TEST(stress_declaration_diagnostics_reject_helper_symlink_aliases) {
    const std::string helper_target = canonicalize_existing_test_path(
        "tests/bugs/callHandlerImportedExportHelperLib.vj");
    ASSERT(!helper_target.empty(),
           "helper-fixture target should resolve before alias classification testing");

    char alias_template[] = "tests/integration/testW15StressHelperAliasXXXXXX.vj";
    int const alias_fd = mkstemps(alias_template, 3);
    ASSERT(alias_fd >= 0, "mkstemps should reserve a stress alias path for helper fixtures");
    close(alias_fd);
    unlink(alias_template);
    ASSERT(symlink(helper_target.c_str(), alias_template) == 0,
           "helper-fixture alias symlink should be created");

    const char* const paths[] = {
        alias_template,
    };

    StressDeclarationDiagnostics diagnostics;
    collect_stress_declaration_diagnostics(paths, sizeof(paths) / sizeof(paths[0]), &diagnostics);

    ASSERT(diagnostics.helper_library == 1,
           "stress diagnostics should classify helper-fixture aliases by their resolved target");
    ASSERT(diagnostics.runnable == 0,
           "stress diagnostics should block helper-fixture aliases from runnable evidence");

    unlink(alias_template);
}

TEST(stress_declaration_diagnostics_reject_symlink_alias_duplicates) {
    char target_template[] = "tests/integration/testW15StressSymlinkTargetXXXXXX.vj";
    int const target_fd = mkstemps(target_template, 3);
    ASSERT(target_fd >= 0, "mkstemps should create a stress target proof file");

    const char* source = "func main() -> int { assert(true, \"ok\"); return 0; }\n";
    const ssize_t written = write(target_fd, source, strlen(source));
    close(target_fd);
    ASSERT(written == static_cast<ssize_t>(strlen(source)),
           "stress target proof should be written fully");
    const std::string target_real_path = canonicalize_existing_test_path(target_template);

    char alias_template[] = "tests/integration/testW15StressSymlinkAliasXXXXXX.vj";
    int const alias_fd = mkstemps(alias_template, 3);
    ASSERT(alias_fd >= 0, "mkstemps should reserve a stress alias path");
    close(alias_fd);
    unlink(alias_template);
    ASSERT(symlink(target_real_path.c_str(), alias_template) == 0,
           "stress alias symlink should be created");

    const char* const paths[] = {
        target_template,
        alias_template,
    };

    StressDeclarationDiagnostics diagnostics;
    collect_stress_declaration_diagnostics(paths, sizeof(paths) / sizeof(paths[0]), &diagnostics);

    unlink(alias_template);
    unlink(target_template);

    ASSERT(diagnostics.total_declared == 2,
           "stress symlink-alias diagnostics should count both declared paths");
    ASSERT(diagnostics.runnable == 1,
           "stress diagnostics should keep only one runnable proof from a symlink alias pair");
    ASSERT(diagnostics.duplicate_declaration == 1,
           "stress diagnostics should reject symlink aliases as duplicate declarations");
    ASSERT(!diagnostics.first_duplicate_declaration_path.empty(),
           "stress diagnostics should remember the first symlink alias duplicate");
}

TEST(stress_batch_collects_unique_supported_paths) {
    VjFileList files;
    collect_stress_files(&files);
    ASSERT(!files.empty(), "stress batch should collect at least one supported path");

    VjFileList sorted = files;
    std::sort(sorted.begin(), sorted.end());
    auto duplicate = std::adjacent_find(sorted.begin(), sorted.end());
    ASSERT(duplicate == sorted.end(),
           "stress batch should not repeat the same supported regression path");
}

TEST(stress_batch_declared_paths_are_unique_before_collection) {
    const char* duplicate_path = first_duplicate_stress_path_declaration();
    ASSERT(duplicate_path == nullptr,
           duplicate_path ? duplicate_path
                          : "stress path declarations should not rely on collector-side dedup");
}

TEST(stress_batch_declared_path_aliases_count_as_duplicates) {
    ASSERT(declared_test_paths_equivalent("tests/express/testApp.vj",
                                          "./tests/express/testApp.vj"),
           "leading ./ aliases should count as the same declared stress proof path");
    ASSERT(declared_test_paths_equivalent("tests//express///testApp.vj",
                                          "tests/express/testApp.vj"),
           "redundant slash aliases should count as the same declared stress proof path");
    ASSERT(declared_test_paths_equivalent("tests/express/../express/testApp.vj",
                                          "tests/express/testApp.vj"),
           "parent-directory aliases should count as the same declared stress proof path");
    ASSERT(declared_test_paths_equivalent("tests/./express/testApp.vj",
                                          "tests/express/testApp.vj"),
           "current-directory aliases should count as the same declared stress proof path");
    ASSERT(!declared_test_paths_equivalent("tests/express/testApp.vj",
                                           "tests/express/testAppLocals.vj"),
           "distinct declared stress proof paths should stay distinct");
}

TEST(existing_test_path_equivalence_resolves_symlink_aliases) {
    char target_template[] = "tests/integration/testW15ExistingTargetXXXXXX.vj";
    int const target_fd = mkstemps(target_template, 3);
    ASSERT(target_fd >= 0, "mkstemps should create a target proof for symlink alias testing");

    const char* source = "func main() -> int { assert(true, \"ok\"); return 0; }\n";
    const ssize_t written = write(target_fd, source, strlen(source));
    close(target_fd);
    ASSERT(written == static_cast<ssize_t>(strlen(source)),
           "symlink target proof should be written fully");
    const std::string target_real_path = canonicalize_existing_test_path(target_template);

    char alias_template[] = "tests/integration/testW15ExistingAliasXXXXXX.vj";
    int const alias_fd = mkstemps(alias_template, 3);
    ASSERT(alias_fd >= 0, "mkstemps should reserve a symlink alias path");
    close(alias_fd);
    unlink(alias_template);
    ASSERT(symlink(target_real_path.c_str(), alias_template) == 0,
           "symlink alias should be created for duplicate-proof testing");

    ASSERT(existing_test_paths_equivalent(target_template, alias_template),
           "existing proof paths that resolve to the same file should count as duplicates");

    unlink(alias_template);
    unlink(target_template);
}

TEST(release_test_module_detector_rejects_paths_that_escape_tests_root) {
    ASSERT(is_release_test_module_path("tests/express/../express/testApp.vj"),
           "normalized aliases that stay under tests/ should remain eligible release proofs");
    ASSERT(!is_release_test_module_path("tests/../examples/testFakeReleaseProof.vj"),
           "declared proof paths that normalize outside tests/ should be rejected");
    ASSERT(!is_release_test_module_path("tests/fixtures/stdlib/testJsonMod.vj"),
           "fixture-only modules should remain outside release proof selection");
    ASSERT(classify_skip_reason("tests/fixtures/stdlib/testJsonMod.vj", BATCH_MODE_QUICK) ==
               BATCH_SKIP_FIXTURE_ONLY,
           "fixture-only modules should use the explicit non-blocking quarantine policy");
}

TEST(stress_batch_declared_paths_exist) {
    const char* missing_path = first_missing_stress_path();
    ASSERT(missing_path == nullptr,
           missing_path ? missing_path
                        : "all declared stress proof paths should exist on disk");
}

TEST(stress_batch_declared_paths_stay_on_release_test_modules) {
    const char* invalid_path = first_non_release_test_named_stress_path();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "all declared stress proof paths should stay on tests/**/test_*.vj modules");
}

TEST(stress_batch_declared_paths_avoid_helper_library_modules) {
    const char* invalid_path = first_helper_library_stress_path();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "all declared stress proof paths should be runnable regression modules");
}

TEST(stress_batch_declared_paths_avoid_debug_modules) {
    const char* invalid_path = first_debug_stress_path();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "all declared stress proof paths should stay out of tests/debug");
}

TEST(stress_batch_declared_paths_avoid_profile_fixtures) {
    const char* invalid_path = first_profile_stress_path();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "all declared stress proof paths should stay out of perf/profile fixtures");
}

TEST(stress_batch_declared_paths_are_assert_backed) {
    const char* invalid_path = first_non_assert_backed_stress_path();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "all declared stress proof paths should be assert-backed regressions");
}

TEST(stress_batch_declared_paths_use_standard_main_entrypoint) {
    const char* invalid_path = first_stress_path_without_standard_main_entrypoint();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "all declared stress proof paths should use a standard main() -> int entrypoint");
}

TEST(stress_batch_declared_paths_avoid_legacy_top_level_main_invocation) {
    const char* invalid_path = first_stress_path_with_legacy_top_level_main_invocation();
    ASSERT(invalid_path == nullptr,
           invalid_path ? invalid_path
                        : "all declared stress proof paths should avoid legacy top-level main() double invocation");
}

TEST(stress_suite_manifest_is_explicit_and_reviewed) {
    ASSERT(K_STRESS_SUITE_MANIFEST.owner != nullptr,
           "stress suite manifest must name the owning reviewer");
    ASSERT(strlen(K_STRESS_SUITE_MANIFEST.owner) > 0,
           "stress suite manifest owner must be non-empty");
    ASSERT(K_STRESS_SUITE_MANIFEST.pass_criteria != nullptr,
           "stress suite manifest must include explicit pass criteria");
    ASSERT(strlen(K_STRESS_SUITE_MANIFEST.pass_criteria) > 0,
           "stress suite pass criteria must be non-empty");
    ASSERT(strstr(K_STRESS_SUITE_MANIFEST.pass_criteria, "assert-backed") != nullptr,
           "stress suite pass criteria must require runnable assert-backed proofs");
    ASSERT(strstr(K_STRESS_SUITE_MANIFEST.pass_criteria, "func main() -> int") != nullptr,
           "stress suite pass criteria must require the standard main() -> int contract");
    ASSERT(K_STRESS_SUITE_MANIFEST.proof_paths == k_stress_paths,
           "stress suite manifest proof list must point to the declared proof path set");
    ASSERT(K_STRESS_SUITE_MANIFEST.proof_path_count ==
               sizeof(k_stress_paths) / sizeof(k_stress_paths[0]),
           "stress suite manifest path count must match the declared stress proof list");
    for (size_t i = 0; i < K_STRESS_SUITE_MANIFEST.proof_path_count; i++) {
        ASSERT(K_STRESS_SUITE_MANIFEST.proof_paths[i] != nullptr,
               "every stress proof manifest entry must have a declared path");
        ASSERT(strlen(K_STRESS_SUITE_MANIFEST.proof_paths[i]) > 0,
               "every stress proof manifest path must be non-empty");
    }
}

TEST(historical_flake_stress_owners_are_named_and_declared) {
    ASSERT(
        sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS) / sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS[0]) == 3,
        "historical flake inventory should keep three named stress-owner groups");
    for (size_t owner_index = 0; owner_index < sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS) /
                                                   sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS[0]);
         ++owner_index) {
        const HistoricalFlakeStressOwner& owner = K_HISTORICAL_FLAKE_STRESS_OWNERS[owner_index];
        ASSERT(owner.owner_name != nullptr, "historical flake stress owner name must be present");
        ASSERT(strlen(owner.owner_name) > 0, "historical flake stress owner name must be non-empty");
        ASSERT(owner.proof_paths != nullptr,
               "historical flake stress owner must point at declared proof paths");
        ASSERT(owner.proof_path_count > 0,
               "historical flake stress owner must own at least one declared proof path");
        for (size_t path_index = 0; path_index < owner.proof_path_count; ++path_index) {
            const char* proof_path = owner.proof_paths[path_index];
            ASSERT(proof_path != nullptr,
                   "historical flake stress owner proof path entries must be non-null");
            ASSERT(strlen(proof_path) > 0,
                   "historical flake stress owner proof path entries must be non-empty");
            ASSERT(stress_suite_declares_path(proof_path),
                   proof_path
                       ? proof_path
                       : "historical flake stress owner proof path must exist in the stress suite");
        }
    }
}

TEST(historical_vj_run_stress_manifest_is_explicit_and_tied_to_named_owner) {
    ASSERT(K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.build_step_name != nullptr,
           "historical vj run stress manifest must name the build step");
    ASSERT(strcmp(K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.build_step_name,
                  k_historical_vj_run_stress_build_step_name) == 0,
           "historical vj run stress manifest must stay tied to the named build owner");
    ASSERT(K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.owner != nullptr,
           "historical vj run stress manifest must name the Stage 9 product owner");
    ASSERT(strlen(K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.owner) > 0,
           "historical vj run stress manifest owner must be non-empty");
    ASSERT(K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.suite_manifest == &K_STRESS_SUITE_MANIFEST,
           "historical vj run stress manifest must reuse the declared stress suite manifest");
    ASSERT(
        K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.historical_owners == K_HISTORICAL_FLAKE_STRESS_OWNERS,
        "historical vj run stress manifest must point at the named historical flake owners");
    ASSERT(
        K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.historical_owner_count ==
            sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS) / sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS[0]),
        "historical vj run stress manifest owner count must match the declared historical flake "
        "owners");
    ASSERT(K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.suite_manifest->proof_paths == k_stress_paths,
           "historical vj run stress manifest must stay tied to the maintained stress proof set");
    ASSERT(
        K_HISTORICAL_VJ_RUN_STRESS_MANIFEST.suite_manifest->proof_path_count ==
            sizeof(k_stress_paths) / sizeof(k_stress_paths[0]),
        "historical vj run stress manifest proof count must match the declared stress proof list");
}

TEST(imported_module_same_testStress_runner_manifest_is_explicit_and_named) {
    ASSERT(K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.owner != nullptr,
           "imported-module same-test stress runner manifest must name the Stage 9 product owner");
    ASSERT(strlen(K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.owner) > 0,
           "imported-module same-test stress runner manifest owner must be non-empty");
    ASSERT(
        K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.repeat_count == STRESS_REPEAT_COUNT,
        "imported-module same-test stress runner manifest must stay tied to STRESS_REPEAT_COUNT");
    ASSERT(K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.historical_manifest ==
               &K_HISTORICAL_VJ_RUN_STRESS_MANIFEST,
           "imported-module same-test stress runner manifest must reuse the historical vj run "
           "stress manifest");
    ASSERT(K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.imported_module_owners ==
               K_HISTORICAL_FLAKE_STRESS_OWNERS,
           "imported-module same-test stress runner manifest must point at the named historical "
           "import owners");
    ASSERT(
        K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.imported_module_owner_count ==
            sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS) / sizeof(K_HISTORICAL_FLAKE_STRESS_OWNERS[0]),
        "imported-module same-test stress runner manifest owner count must match the named "
        "historical import owners");
    for (size_t owner_index = 0;
         owner_index <
         K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.imported_module_owner_count;
         ++owner_index) {
        const HistoricalFlakeStressOwner& owner =
            K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.imported_module_owners[owner_index];
        ASSERT(owner.owner_name != nullptr,
               "imported-module same-test stress runner owner name must be present");
        ASSERT(strlen(owner.owner_name) > 0,
               "imported-module same-test stress runner owner name must be non-empty");
        ASSERT(owner.proof_path_count > 0,
               "imported-module same-test stress runner owner must own at least one repeated proof path");
        for (size_t path_index = 0; path_index < owner.proof_path_count; ++path_index) {
            ASSERT(stress_suite_declares_path(owner.proof_paths[path_index]),
                   owner.proof_paths[path_index]
                       ? owner.proof_paths[path_index]
                       : "imported-module same-test stress runner path must stay in the declared stress suite");
        }
    }
}

TEST(imported_module_same_testStress_runner_live_output_is_named_and_repeat_counted) {
    const std::string summary = render_imported_module_same_test_stress_runner_summary(
        K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST);

    ASSERT(strstr(summary.c_str(),
                  "imported-module same-test runner owner: Stage 9 product owner: imported-module same-test stress runners") != nullptr,
           "live stress summary must print the imported-module same-test runner owner");
    ASSERT(strstr(summary.c_str(), "imported-module same-test repeat count: 25") != nullptr,
           "live stress summary must print the imported-module repeat count");
    ASSERT(strstr(summary.c_str(), "imported-module same-test runner groups:") != nullptr,
           "live stress summary must print the named imported-module runner groups header");

    for (size_t owner_index = 0;
         owner_index <
         K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.imported_module_owner_count;
         ++owner_index) {
        const HistoricalFlakeStressOwner& owner =
            K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST.imported_module_owners[owner_index];
        char expected_line[512];
        snprintf(expected_line, sizeof(expected_line), "%s: %zu files x %d repeats",
                 owner.owner_name, owner.proof_path_count, STRESS_REPEAT_COUNT);
        ASSERT(strstr(summary.c_str(), expected_line) != nullptr,
               "live stress summary must print each named imported-module runner group with repeat count");
    }
}

bool collect_batch_files(BatchMode mode, VjFileList* files) {
    if (files == nullptr) return false;
    if (mode == BATCH_MODE_STRESS) {
        printf("    stress suite manifest owner: %s\n", K_STRESS_SUITE_MANIFEST.owner);
        printf("    stress suite pass criteria: %s\n", K_STRESS_SUITE_MANIFEST.pass_criteria);
        print_imported_module_same_test_stress_runner_summary(
            K_IMPORTED_MODULE_SAME_TEST_STRESS_RUNNER_MANIFEST);
        StressDeclarationDiagnostics diagnostics;
        collect_stress_declaration_diagnostics(
            k_stress_paths, sizeof(k_stress_paths) / sizeof(k_stress_paths[0]), &diagnostics);
        print_stress_declaration_diagnostics(diagnostics);
        if (stress_declaration_diagnostics_has_blockers(diagnostics)) {
            if (!diagnostics.first_missing_path.empty()) {
                printf("    FAIL: stress suite includes missing proof path %s\n",
                       diagnostics.first_missing_path.c_str());
            } else if (!diagnostics.first_helper_library_path.empty()) {
                printf("    FAIL: stress suite includes helper library module %s\n",
                       diagnostics.first_helper_library_path.c_str());
            } else if (!diagnostics.first_non_release_module_path.empty()) {
                printf("    FAIL: stress suite includes non-release test module %s\n",
                       diagnostics.first_non_release_module_path.c_str());
            } else if (!diagnostics.first_debug_only_path.empty()) {
                printf("    FAIL: stress suite includes debug-only module %s\n",
                       diagnostics.first_debug_only_path.c_str());
            } else if (!diagnostics.first_profile_fixture_path.empty()) {
                printf("    FAIL: stress suite includes perf/profile fixture %s\n",
                       diagnostics.first_profile_fixture_path.c_str());
            } else if (!diagnostics.first_duplicate_declaration_path.empty()) {
                printf("    FAIL: stress suite declares duplicate proof path %s\n",
                       diagnostics.first_duplicate_declaration_path.c_str());
            } else if (!diagnostics.first_non_assert_backed_path.empty()) {
                printf("    FAIL: stress suite includes non-assert-backed proof %s\n",
                       diagnostics.first_non_assert_backed_path.c_str());
            } else if (!diagnostics.first_non_standard_main_path.empty()) {
                printf("    FAIL: stress suite includes non-standard main entrypoint %s\n",
                       diagnostics.first_non_standard_main_path.c_str());
            } else if (!diagnostics.first_legacy_top_level_main_path.empty()) {
                printf("    FAIL: stress suite includes legacy top-level main() proof %s\n",
                       diagnostics.first_legacy_top_level_main_path.c_str());
            } else {
                printf("    FAIL: stress suite declaration scan found blocked proof paths\n");
            }
            return false;
        }
        collect_stress_files(files);
    } else {
        BatchSelectionDiagnostics diagnostics{};
        collect_from_dir(files, "tests", mode, &diagnostics);
        std::sort(files->begin(), files->end());
        print_batch_selection_diagnostics(mode, diagnostics);
        if (batch_selection_diagnostics_has_blockers(diagnostics)) {
            printf("    FAIL: %s batch selection blocked by %s\n",
                   batch_mode_name(mode),
                   batch_selection_primary_blocker_message(diagnostics, mode));
            return false;
        }
    }

    if (files->empty()) {
        printf("    FAIL: no runnable test_*.vj files found for %s\n", batch_lane_batch_label(mode));
        return false;
    }
    return true;
}

bool run_batch_mode(BatchMode mode) {
    VjFileList files;
    if (!collect_batch_files(mode, &files)) return false;

    struct SharedCacheSeed {
        const char* path;
        bool prepare_entry_cache;
    };
    const SharedCacheSeed shared_cache_seeds[] = {
        {"stdlib/express/mod.vj", false},
        {"stdlib/express/app.vj", false},
        {"tests/bugs/testImportedAppGlobalThenErrorMiddlewareVoidShape.vj", true},
        {"tests/bugs/testAppBuildAboutDispatch.vj", true},
        {"tests/bugs/testWebAboutWrapperAndDispatch.vj", true},
        {"tests/bugs/testPublishedPageRequestSentinel.vj", true},
    };
    for (const SharedCacheSeed& shared_cache_seed : shared_cache_seeds) {
        if (!file_exists(shared_cache_seed.path)) {
            continue;
        }
        printf("    preparing shared module cache from %s (one-time setup)\n",
               shared_cache_seed.path);
        char prewarm_error[512];
        prewarm_error[0] = '\0';
        if (!run_shared_module_cache_prewarm_once(shared_cache_seed.path,
                                                  shared_cache_seed.prepare_entry_cache, 180,
                                                  prewarm_error,
                                                  sizeof(prewarm_error))) {
            printf("    FAIL: shared module cache prewarm (%s)\n", prewarm_error);
            return false;
        }
        printf("    shared module cache ready: %s\n", shared_cache_seed.path);
    }

    if (mode == BATCH_MODE_STRESS) {
        printf("\n    stress suite: %zu files x %d repeats\n", files.size(), STRESS_REPEAT_COUNT);
    } else {
        const BatchTimeoutPolicyManifest* timeout_policy = batch_timeout_policy_manifest(mode);
        printf("\n    %s: %zu files\n", batch_lane_batch_label(mode), files.size());
        if (timeout_policy) {
            printf("    running sequentially (%ds default timeout per file)...\n",
                   timeout_policy->default_timeout_sec);
        } else {
            printf("    running sequentially...\n");
        }
    }
    fflush(stdout);

    size_t passed = 0;
    size_t completed_runs = 0;
    size_t const expected =
        (mode == BATCH_MODE_STRESS) ? files.size() * (size_t)STRESS_REPEAT_COUNT : files.size();

    for (size_t i = 0; i < files.size(); i++) {
        const int repeats = (mode == BATCH_MODE_STRESS) ? STRESS_REPEAT_COUNT : 1;
        const int timeout_sec = timeout_for_path(mode, files[i].c_str());
        for (int iteration = 1; iteration <= repeats; iteration++) {
            char err[256];
            err[0] = '\0';

            bool const ok = run_vj_file_once(files[i].c_str(), timeout_sec, err, sizeof(err));
            completed_runs++;
            if (ok) {
                passed++;
            } else {
                if (mode == BATCH_MODE_STRESS) {
                    printf("    FAIL: %s [run %d/%d] (%s)\n",
                           files[i].c_str(), iteration, repeats, err);
                } else {
                    printf("    FAIL: %s (%s)\n", files[i].c_str(), err);
                }
                fflush(stdout);
            }

            if (completed_runs == expected || completed_runs % 10 == 0) {
                printf("    progress: %zu/%zu\n", completed_runs, expected);
                fflush(stdout);
            }
        }
    }

    printf("    %s: %zu/%zu passed\n", batch_lane_batch_label(mode), passed, expected);
    return passed == expected;
}

TEST(test_w15_backend_run_batch) {
    if (!file_exists(vj_bin)) {
        printf("    SKIP: %s not found (build vj first)\n", vj_bin);
        TEST_PASS();
        return;
    }

    ASSERT(run_batch_mode(g_batch_mode),
           "all selected vj tests should execute successfully for the chosen batch mode");
    TEST_PASS();
}

}  // namespace

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main(int argc, char** argv) {
    g_batch_mode = parse_mode(argc, argv);
    printf("=== Week 15 Backend (Codegen+VM) %s Batch ===\n\n", batch_mode_name(g_batch_mode));
    RUN_TEST(batch_output_detects_bracket_fail_marker);
    RUN_TEST(batch_output_detects_plain_fail_marker);
    RUN_TEST(batch_output_detects_bare_fail_marker);
    RUN_TEST(batch_output_detects_summary_failed_marker);
    RUN_TEST(batch_output_ignores_non_failure_failed_substring);
    RUN_TEST(batch_output_ignores_pass_output);
    RUN_TEST(capture_file_detects_failure_marker_across_buffer_boundary);
    RUN_TEST(assert_detector_ignores_comments_and_strings);
    RUN_TEST(assert_detector_finds_real_assert_calls);
    RUN_TEST(main_entrypoint_detector_ignores_comments_and_strings);
    RUN_TEST(main_entrypoint_detector_finds_real_standard_entrypoint);
    RUN_TEST(legacy_main_invocation_detector_ignores_comments_strings_and_in_function_calls);
    RUN_TEST(legacy_main_invocation_detector_finds_real_top_level_call);
    RUN_TEST(quick_batch_skips_helper_library_modules);
    RUN_TEST(quick_batch_helper_library_blockers_must_have_named_stress_coverage);
    RUN_TEST(historical_flake_stress_owners_are_named_and_declared);
    RUN_TEST(release_batches_skip_dedicated_stress_fixtures);
    RUN_TEST(stress_path_detector_catches_future_named_fixtures);
    RUN_TEST(quick_batch_collects_only_assert_backed_release_proofs);
    RUN_TEST(long_batch_collects_only_assert_backed_release_proofs);
    RUN_TEST(quick_batch_collects_only_standard_main_entrypoint_proofs);
    RUN_TEST(long_batch_collects_only_standard_main_entrypoint_proofs);
    RUN_TEST(quick_batch_avoids_legacy_top_level_main_double_invocation);
    RUN_TEST(long_batch_avoids_legacy_top_level_main_double_invocation);
    RUN_TEST(batch_lane_manifest_lists_explicit_categories);
    RUN_TEST(batch_timeout_policy_manifest_is_explicit_and_named);
    RUN_TEST(quick_batch_exclusion_manifest_is_explicit_and_reviewed);
    RUN_TEST(long_batch_has_explicit_named_classification_policies);
    RUN_TEST(quick_batch_has_explicit_named_classification_policies);
    RUN_TEST(skip_reason_prefers_primary_contract_blocker_in_selection_order);
    RUN_TEST(quick_batch_selection_diagnostics_report_legacy_main_skips);
    RUN_TEST(selection_diagnostics_primary_blockers_fail_batch_mode);
    RUN_TEST(long_batch_primary_blocker_message_uses_named_policy_label);
    RUN_TEST(quick_batch_primary_blocker_message_uses_named_policy_label);
    RUN_TEST(quick_batch_selection_diagnostics_report_missing_broken_symlink_targets);
    RUN_TEST(quick_batch_selection_deduplicates_symlink_alias_paths);
    RUN_TEST(quick_batch_skips_symlink_aliases_to_stress_only_fixtures);
    RUN_TEST(release_batches_skip_symlink_aliases_that_escape_tests_root);
    RUN_TEST(stress_declaration_diagnostics_report_primary_blockers);
    RUN_TEST(stress_declaration_diagnostics_do_not_cascade_duplicates_after_primary_blockers);
    RUN_TEST(stress_declaration_diagnostics_reject_helper_symlink_aliases);
    RUN_TEST(stress_batch_collects_unique_supported_paths);
    RUN_TEST(stress_batch_declared_paths_are_unique_before_collection);
    RUN_TEST(stress_batch_declared_path_aliases_count_as_duplicates);
    RUN_TEST(existing_test_path_equivalence_resolves_symlink_aliases);
    RUN_TEST(stress_declaration_diagnostics_reject_symlink_alias_duplicates);
    RUN_TEST(release_test_module_detector_rejects_paths_that_escape_tests_root);
    RUN_TEST(stress_batch_declared_paths_exist);
    RUN_TEST(stress_batch_declared_paths_stay_on_release_test_modules);
    RUN_TEST(stress_batch_declared_paths_avoid_helper_library_modules);
    RUN_TEST(stress_batch_declared_paths_avoid_debug_modules);
    RUN_TEST(stress_batch_declared_paths_avoid_profile_fixtures);
    RUN_TEST(stress_batch_declared_paths_are_assert_backed);
    RUN_TEST(stress_batch_declared_paths_use_standard_main_entrypoint);
    RUN_TEST(stress_batch_declared_paths_avoid_legacy_top_level_main_invocation);
    RUN_TEST(stress_suite_manifest_is_explicit_and_reviewed);
    RUN_TEST(historical_vj_run_stress_manifest_is_explicit_and_tied_to_named_owner);
    RUN_TEST(imported_module_same_testStress_runner_manifest_is_explicit_and_named);
    RUN_TEST(imported_module_same_testStress_runner_live_output_is_named_and_repeat_counted);
    RUN_TEST(test_w15_backend_run_batch);
    TEST_END();
}
