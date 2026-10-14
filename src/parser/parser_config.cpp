/**
 * @file parser_config.cpp
 * @brief Parser configuration system — C++20 compilation
 *
 * Migration of src/parser/parser_config.c (407 LOC).
 * Strategy: recompile as C++20 with minimal changes.
 * Public functions use the native C++20 linkage of this translation unit.
 *
 * C++20 changes vs parser_config.c:
 *  - NULL → nullptr
 *  - C-style cast removed where applicable
 *  - static constexpr for integer constants
 *  - Otherwise identical logic
 */

#include "vj/parser_config.hpp"
#include "vj/platform.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using enum ParserLanguageMode;
using enum ParserFeatureFlags;
using enum ParserWarningLevel;
using enum ParserWarningFlags;
using enum ParserRecoveryStrategy;

// ============================================================================
// Global Configuration (module-level singleton)
// ============================================================================

static ParserConfig global_config;
static bool global_config_initialized = false;

static void ensure_global_initialized() {
    if (!global_config_initialized) {
        parser_config_init(&global_config);
        global_config_initialized = true;
    }
}

// ============================================================================
// Helper Functions
// ============================================================================

static bool env_bool(const char* name, bool default_value) {
    const char* val = vj_platform_getenv(name);
    if (!val) {
        return default_value;
    }
    return (val[0] == '1' || val[0] == 't' || val[0] == 'T' || val[0] == 'y' || val[0] == 'Y');
}

static size_t env_size(const char* name, size_t default_value) {
    const char* val = vj_platform_getenv(name);
    if (!val) {
        return default_value;
    }
    char* end;
    long const result = std::strtol(val, &end, 10);
    if (end == val || result < 0) {
        return default_value;
    }
    return static_cast<size_t>(result);
}

// ============================================================================
// Configuration Initialization
// ============================================================================

void parser_config_init(ParserConfig* config) {
    if (!config) {
        return;
    }

    config->mode = VJ_MODE_DEFAULT;
    config->features = parser_feature_bits(VJ_FEATURES_DEFAULT);

    config->max_errors = VJ_DEFAULT_MAX_ERRORS;
    config->recovery_strategy = VJ_RECOVERY_PANIC;
    config->suggestions_enabled = true;

    config->warning_level = VJ_WARN_LEVEL_DEFAULT;
    config->enabled_warnings = parser_warning_bits(VJ_WARN_DEFAULT);
    config->warnings_as_errors = false;

    config->max_depth = VJ_DEFAULT_MAX_DEPTH;
    config->max_params = VJ_DEFAULT_MAX_PARAMS;
    config->max_args = VJ_DEFAULT_MAX_ARGS;
    config->max_locals = VJ_DEFAULT_MAX_LOCALS;

    config->trace_enabled = false;
    config->dump_ast = false;
    config->dump_tokens = false;

    config->tab_width = VJ_DEFAULT_TAB_WIDTH;
    config->use_color = (vj_platform_getenv("NO_COLOR") == nullptr);

    config->userdata = nullptr;
}

void parser_config_from_env(ParserConfig* config) {
    if (!config) {
        return;
    }

    parser_config_init(config);

    config->max_errors = env_size("VJ_MAX_ERRORS", config->max_errors);
    config->max_depth = env_size("VJ_MAX_DEPTH", config->max_depth);
    config->max_params = env_size("VJ_MAX_PARAMS", config->max_params);
    config->tab_width = env_size("VJ_TAB_WIDTH", config->tab_width);

    if (env_bool("VJ_STRICT_MODE", false)) {
        parser_config_set_mode(config, VJ_MODE_STRICT);
    }

    if (env_bool("VJ_ALLOW_TRAILING_COMMA", true)) {
        config->features |= parser_feature_bits(VJ_FEATURE_TRAILING_COMMA);
    } else {
        config->features &= ~parser_feature_bits(VJ_FEATURE_TRAILING_COMMA);
    }

    if (env_bool("VJ_IMPLICIT_SEMICOLON", true)) {
        config->features |= parser_feature_bits(VJ_FEATURE_IMPLICIT_SEMI);
    } else {
        config->features &= ~parser_feature_bits(VJ_FEATURE_IMPLICIT_SEMI);
    }

    if (env_bool("VJ_WARN_UNUSED", false)) {
        config->enabled_warnings |= parser_warning_bits(VJ_WARN_UNUSED_VAR) |
                                    parser_warning_bits(VJ_WARN_UNUSED_FUNC) |
                                    parser_warning_bits(VJ_WARN_UNUSED_PARAM);
    }

    if (env_bool("VJ_WARN_ALL", false)) {
        config->enabled_warnings = VJ_WARN_ALL;
    }

    config->warnings_as_errors = env_bool("VJ_WERROR", false);
    config->trace_enabled = env_bool("VJ_PARSER_TRACE", false);
    config->dump_ast = env_bool("VJ_DUMP_AST", false);
    config->dump_tokens = env_bool("VJ_DUMP_TOKENS", false);

    if (vj_platform_getenv("NO_COLOR") != nullptr) {
        config->use_color = false;
    } else if (env_bool("VJ_COLOR", true)) {
        config->use_color = true;
    }

    config->suggestions_enabled = env_bool("VJ_SUGGESTIONS", true);
}

void parser_config_copy(const ParserConfig* src, ParserConfig* dst) {
    if (!src || !dst) {
        return;
    }
    std::memcpy(dst, src, sizeof(ParserConfig));
    // userdata pointer is shallow-copied (not deep-cloned)
}

// ============================================================================
// Feature Management
// ============================================================================

bool parser_config_has_feature(const ParserConfig* config, ParserFeatureFlags feature) {
    if (!config) {
        return false;
    }
    return (config->features & parser_feature_bits(feature)) != 0;
}

void parser_config_enable_feature(ParserConfig* config, ParserFeatureFlags feature) {
    if (config) {
        config->features |= parser_feature_bits(feature);
    }
}

void parser_config_disable_feature(ParserConfig* config, ParserFeatureFlags feature) {
    if (config) {
        config->features &= ~parser_feature_bits(feature);
    }
}

// ============================================================================
// Warning Management
// ============================================================================

bool parser_config_has_warning(const ParserConfig* config, ParserWarningFlags warning) {
    if (!config) {
        return false;
    }
    return (config->enabled_warnings & parser_warning_bits(warning)) != 0;
}

void parser_config_enable_warning(ParserConfig* config, ParserWarningFlags warning) {
    if (config) {
        config->enabled_warnings |= parser_warning_bits(warning);
    }
}

void parser_config_disable_warning(ParserConfig* config, ParserWarningFlags warning) {
    if (config) {
        config->enabled_warnings &= ~parser_warning_bits(warning);
    }
}

// ============================================================================
// Mode Configuration
// ============================================================================

void parser_config_set_mode(ParserConfig* config, ParserLanguageMode mode) {
    if (!config) {
        return;
    }

    config->mode = mode;

    switch (mode) {
        case VJ_MODE_STRICT:
            config->features = parser_feature_bits(VJ_FEATURE_TYPE_INFERENCE) |
                               parser_feature_bits(VJ_FEATURE_TERNARY);
            config->warning_level = VJ_WARN_LEVEL_STRICT;
            config->enabled_warnings = VJ_WARN_ALL;
            config->warnings_as_errors = true;
            config->suggestions_enabled = true;
            break;

        case VJ_MODE_COMPAT:
            config->features = VJ_FEATURES_ALL;
            config->warning_level = VJ_WARN_LEVEL_MINIMAL;
            config->enabled_warnings = parser_warning_bits(VJ_WARN_NONE);
            config->warnings_as_errors = false;
            config->suggestions_enabled = true;
            break;

        case VJ_MODE_EXPERIMENTAL:
            config->features = VJ_FEATURES_ALL;
            config->warning_level = VJ_WARN_LEVEL_DEFAULT;
            config->enabled_warnings = parser_warning_bits(VJ_WARN_DEFAULT) |
                                       parser_warning_bits(VJ_WARN_DEPRECATED);
            config->warnings_as_errors = false;
            config->suggestions_enabled = true;
            break;

        case VJ_MODE_DEFAULT:
        default:
            config->features = parser_feature_bits(VJ_FEATURES_DEFAULT);
            config->warning_level = VJ_WARN_LEVEL_DEFAULT;
            config->enabled_warnings = parser_warning_bits(VJ_WARN_DEFAULT);
            config->warnings_as_errors = false;
            config->suggestions_enabled = true;
            break;
    }
}

// ============================================================================
// Validation
// ============================================================================

bool parser_config_validate(const ParserConfig* config) {
    if (!config) {
        return false;
    }

    if (config->max_depth == 0) {
        return false;
    }
    if (config->max_params == 0) {
        return false;
    }
    if (config->max_args == 0) {
        return false;
    }
    if (config->tab_width == 0 || config->tab_width > 16) {
        return false;
    }

    return true;
}

// ============================================================================
// Printing helpers
// ============================================================================

static const char* mode_name(ParserLanguageMode mode) {
    switch (mode) {
        case VJ_MODE_DEFAULT:
            return "default";
        case VJ_MODE_STRICT:
            return "strict";
        case VJ_MODE_COMPAT:
            return "compat";
        case VJ_MODE_EXPERIMENTAL:
            return "experimental";
        default:
            return "unknown";
    }
}

static const char* recovery_name(ParserRecoveryStrategy strategy) {
    switch (strategy) {
        case VJ_RECOVERY_PANIC:
            return "panic";
        case VJ_RECOVERY_PHRASE:
            return "phrase";
        case VJ_RECOVERY_INSERTION:
            return "insertion";
        case VJ_RECOVERY_DELETION:
            return "deletion";
        case VJ_RECOVERY_ADAPTIVE:
            return "adaptive";
        default:
            return "unknown";
    }
}

static const char* warning_level_name(ParserWarningLevel level) {
    switch (level) {
        case VJ_WARN_LEVEL_OFF:
            return "off";
        case VJ_WARN_LEVEL_MINIMAL:
            return "minimal";
        case VJ_WARN_LEVEL_DEFAULT:
            return "default";
        case VJ_WARN_LEVEL_STRICT:
            return "strict";
        case VJ_WARN_LEVEL_PEDANTIC:
            return "pedantic";
        default:
            return "unknown";
    }
}

void parser_config_print(const ParserConfig* config, FILE* out) {
    if (!config || !out) {
        return;
    }

    std::fprintf(out, "ParserConfig {\n");
    std::fprintf(out, "  Language Mode: %s\n", mode_name(config->mode));
    std::fprintf(out, "  \n");

    std::fprintf(out, "  Features (0x%08X):\n", config->features);
    if (config->features & parser_feature_bits(VJ_FEATURE_TRAILING_COMMA)) {
        std::fprintf(out, "    - trailing_comma\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_IMPLICIT_SEMI)) {
        std::fprintf(out, "    - implicit_semicolon\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_OPTIONAL_PARENS)) {
        std::fprintf(out, "    - optional_parens\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_TYPE_INFERENCE)) {
        std::fprintf(out, "    - type_inference\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_NULLABLE_TYPES)) {
        std::fprintf(out, "    - nullable_types\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_ARROW_FUNCTIONS)) {
        std::fprintf(out, "    - arrow_functions\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_DEFAULT_PARAMS)) {
        std::fprintf(out, "    - default_params\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_VARIADIC)) {
        std::fprintf(out, "    - variadic\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_TERNARY)) {
        std::fprintf(out, "    - ternary\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_NULL_COALESCE)) {
        std::fprintf(out, "    - null_coalesce\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_OPTIONAL_CHAIN)) {
        std::fprintf(out, "    - optional_chain\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_SPREAD)) {
        std::fprintf(out, "    - spread\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_PATTERN_MATCH)) {
        std::fprintf(out, "    - pattern_match\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_DESTRUCTURING)) {
        std::fprintf(out, "    - destructuring\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_MACROS)) {
        std::fprintf(out, "    - macros\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_GENERICS)) {
        std::fprintf(out, "    - generics\n");
    }
    if (config->features & parser_feature_bits(VJ_FEATURE_ASYNC)) {
        std::fprintf(out, "    - async\n");
    }
    std::fprintf(out, "  \n");

    std::fprintf(out, "  Error Handling:\n");
    std::fprintf(out, "    max_errors: %zu\n", config->max_errors);
    std::fprintf(out, "    recovery: %s\n", recovery_name(config->recovery_strategy));
    std::fprintf(out, "    suggestions: %s\n",
                 config->suggestions_enabled ? "enabled" : "disabled");
    std::fprintf(out, "  \n");

    std::fprintf(out, "  Warnings:\n");
    std::fprintf(out, "    level: %s\n", warning_level_name(config->warning_level));
    std::fprintf(out, "    flags: 0x%08X\n", config->enabled_warnings);
    std::fprintf(out, "    as_errors: %s\n", config->warnings_as_errors ? "yes" : "no");
    std::fprintf(out, "  \n");

    std::fprintf(out, "  Limits:\n");
    std::fprintf(out, "    max_depth: %zu\n", config->max_depth);
    std::fprintf(out, "    max_params: %zu\n", config->max_params);
    std::fprintf(out, "    max_args: %zu\n", config->max_args);
    std::fprintf(out, "    max_locals: %zu\n", config->max_locals);
    std::fprintf(out, "  \n");

    std::fprintf(out, "  Debug:\n");
    std::fprintf(out, "    trace: %s\n", config->trace_enabled ? "enabled" : "disabled");
    std::fprintf(out, "    dump_ast: %s\n", config->dump_ast ? "yes" : "no");
    std::fprintf(out, "    dump_tokens: %s\n", config->dump_tokens ? "yes" : "no");
    std::fprintf(out, "  \n");

    std::fprintf(out, "  Formatting:\n");
    std::fprintf(out, "    tab_width: %zu\n", config->tab_width);
    std::fprintf(out, "    use_color: %s\n", config->use_color ? "yes" : "no");

    std::fprintf(out, "}\n");
}

// ============================================================================
// Presets
// ============================================================================

void parser_config_preset_default(ParserConfig* config) {
    parser_config_init(config);
}

void parser_config_preset_strict(ParserConfig* config) {
    parser_config_init(config);
    parser_config_set_mode(config, VJ_MODE_STRICT);
    config->max_errors = 1;
}

void parser_config_preset_lenient(ParserConfig* config) {
    parser_config_init(config);
    parser_config_set_mode(config, VJ_MODE_COMPAT);
    config->max_errors = 100;
}

void parser_config_preset_development(ParserConfig* config) {
    parser_config_init(config);
    config->trace_enabled = true;
    config->dump_ast = true;
    config->suggestions_enabled = true;
    config->warning_level = VJ_WARN_LEVEL_PEDANTIC;
    config->enabled_warnings = VJ_WARN_ALL;
}

void parser_config_preset_production(ParserConfig* config) {
    parser_config_init(config);
    config->trace_enabled = false;
    config->dump_ast = false;
    config->dump_tokens = false;
    config->suggestions_enabled = false;
    config->warning_level = VJ_WARN_LEVEL_DEFAULT;
}

// ============================================================================
// Global Configuration
// ============================================================================

const ParserConfig* parser_config_get_global(void) {
    ensure_global_initialized();
    return &global_config;
}

void parser_config_set_global(const ParserConfig* config) {
    if (!config) {
        return;
    }
    parser_config_copy(config, &global_config);
    global_config_initialized = true;
}

void parser_config_reset_global(void) {
    parser_config_init(&global_config);
    global_config_initialized = true;
}
