/**
 * @file parser_config.hpp
 * @brief Parser configuration system for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module provides a flexible configuration system for the parser,
 * allowing control over parsing behavior, error handling, and feature flags.
 * 
 * Configuration can be set programmatically or via environment variables.
 * 
 * @par Environment Variables:
 * - VJ_MAX_ERRORS: Maximum number of errors before stopping (default: 16)
 * - VJ_STRICT_MODE: Enable strict mode (0 or 1, default: 0)
 * - VJ_ALLOW_TRAILING_COMMA: Allow trailing commas (0 or 1, default: 1)
 * - VJ_IMPLICIT_SEMICOLON: Enable Go-style implicit semicolons (0 or 1, default: 1)
 * - VJ_WARN_UNUSED: Warn about unused variables (0 or 1, default: 0)
 * - VJ_PARSER_TRACE: Enable parser tracing (0 or 1, default: 0)
 * 
 * @par Example Usage:
 * @code
 * ParserConfig config;
 * parser_config_init(&config);
 * 
 * // Customize configuration
 * config.max_errors = 32;
 * config.strict_mode = true;
 * 
 * // Initialize parser with config
 * Parser parser;
 * parser_init_with_config(&parser, &lexer, &arena, &config);
 * @endcode
 */

#ifndef VJ_PARSER_CONFIG_HPP
#define VJ_PARSER_CONFIG_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// ============================================================================
// Version Information
// ============================================================================

#define VJ_PARSER_VERSION_MAJOR 0
#define VJ_PARSER_VERSION_MINOR 1
#define VJ_PARSER_VERSION_PATCH 0

#define VJ_PARSER_VERSION_STRING "0.1.0"

// ============================================================================
// Default Values
// ============================================================================

#define VJ_DEFAULT_MAX_ERRORS          16
#define VJ_DEFAULT_MAX_DEPTH           256
#define VJ_DEFAULT_MAX_PARAMS          255
#define VJ_DEFAULT_MAX_ARGS            255
#define VJ_DEFAULT_MAX_LOCALS          65536
#define VJ_DEFAULT_TAB_WIDTH           4

// ============================================================================
// Language Mode
// ============================================================================

/**
 * @brief Language compatibility modes
 * 
 * These modes affect which language features are enabled.
 */
enum class ParserLanguageMode : unsigned char {
    VJ_MODE_DEFAULT = 0,        // Standard vjlanguage mode
    VJ_MODE_STRICT,             // Stricter syntax rules
    VJ_MODE_COMPAT,             // Compatibility mode (more lenient)
    VJ_MODE_EXPERIMENTAL        // Enable experimental features
};

// ============================================================================
// Feature Flags
// ============================================================================

/**
 * @brief Individual parser feature flags
 * 
 * Use bitwise operations to combine flags.
 */
enum class ParserFeatureFlags : uint32_t {
    VJ_FEATURE_NONE = 0,
    
    // Syntax features
    VJ_FEATURE_TRAILING_COMMA    = (1 << 0),  // Allow trailing commas in lists
    VJ_FEATURE_IMPLICIT_SEMI     = (1 << 1),  // Go-style implicit semicolons
    VJ_FEATURE_OPTIONAL_PARENS   = (1 << 2),  // Optional parentheses in conditions
    
    // Type features
    VJ_FEATURE_TYPE_INFERENCE    = (1 << 3),  // Enable type inference
    VJ_FEATURE_NULLABLE_TYPES    = (1 << 4),  // Enable nullable types (T?)
    VJ_FEATURE_UNION_TYPES       = (1 << 5),  // Enable union types (A | B)
    
    // Function features
    VJ_FEATURE_ARROW_FUNCTIONS   = (1 << 6),  // Arrow function syntax
    VJ_FEATURE_DEFAULT_PARAMS    = (1 << 7),  // Default parameter values
    VJ_FEATURE_VARIADIC          = (1 << 8),  // Variadic functions
    VJ_FEATURE_NAMED_ARGS        = (1 << 9),  // Named arguments
    
    // Expression features
    VJ_FEATURE_TERNARY           = (1 << 10), // Ternary operator
    VJ_FEATURE_NULL_COALESCE     = (1 << 11), // Null coalescing (??)
    VJ_FEATURE_OPTIONAL_CHAIN    = (1 << 12), // Optional chaining (?.)
    VJ_FEATURE_SPREAD            = (1 << 13), // Spread operator (...)
    
    // Statement features
    VJ_FEATURE_PATTERN_MATCH     = (1 << 14), // Pattern matching
    VJ_FEATURE_DESTRUCTURING     = (1 << 15), // Destructuring assignment
    
    // Advanced features
    VJ_FEATURE_MACROS            = (1 << 16), // Compile-time macros
    VJ_FEATURE_GENERICS          = (1 << 17), // Generic types
    VJ_FEATURE_ASYNC             = (1 << 18), // Async/await
    
    // Default feature set
    VJ_FEATURES_DEFAULT = ((1 << 0) | (1 << 1) | (1 << 3) | (1 << 7) | (1 << 10))
};

[[nodiscard]] constexpr uint32_t parser_feature_bits(ParserFeatureFlags feature) noexcept {
    return static_cast<uint32_t>(feature);
}

// All features enabled (defined as constant to avoid C11 enum range issues)
#define VJ_FEATURES_ALL ((uint32_t)0xFFFFFFFF)

// ============================================================================
// Warning Levels
// ============================================================================

/**
 * @brief Warning severity levels
 */
enum class ParserWarningLevel : unsigned char {
    VJ_WARN_LEVEL_OFF = 0,      // Disable all warnings
    VJ_WARN_LEVEL_MINIMAL,      // Only critical warnings
    VJ_WARN_LEVEL_DEFAULT,      // Standard warnings
    VJ_WARN_LEVEL_STRICT,       // All warnings as errors
    VJ_WARN_LEVEL_PEDANTIC      // Maximum strictness
};

/**
 * @brief Individual warning flags
 */
enum class ParserWarningFlags : uint32_t {
    VJ_WARN_NONE = 0,
    
    VJ_WARN_UNUSED_VAR         = (1 << 0),   // Unused variables
    VJ_WARN_UNUSED_FUNC        = (1 << 1),   // Unused functions
    VJ_WARN_UNUSED_PARAM       = (1 << 2),   // Unused parameters
    VJ_WARN_UNUSED_IMPORT      = (1 << 3),   // Unused imports
    VJ_WARN_SHADOWING          = (1 << 4),   // Variable shadowing
    VJ_WARN_IMPLICIT_ANY       = (1 << 5),   // Implicit any type
    VJ_WARN_UNREACHABLE        = (1 << 6),   // Unreachable code
    VJ_WARN_DEPRECATED         = (1 << 7),   // Deprecated features
    VJ_WARN_PERFORMANCE        = (1 << 8),   // Performance issues
    VJ_WARN_STYLE              = (1 << 9),   // Style issues
    VJ_WARN_SUSPICIOUS         = (1 << 10),  // Suspicious constructs
    
    // Common warning sets
    VJ_WARN_DEFAULT = ((1 << 0) | (1 << 4) | (1 << 6) | (1 << 7))
};

[[nodiscard]] constexpr uint32_t parser_warning_bits(ParserWarningFlags warning) noexcept {
    return static_cast<uint32_t>(warning);
}

// All warnings enabled (defined as constant to avoid C11 enum range issues)
#define VJ_WARN_ALL ((uint32_t)0xFFFFFFFF)

// ============================================================================
// Error Recovery Strategy
// ============================================================================

/**
 * @brief Error recovery strategy
 */
enum class ParserRecoveryStrategy : unsigned char {
    VJ_RECOVERY_PANIC,          // Panic mode recovery (skip to sync point)
    VJ_RECOVERY_PHRASE,         // Phrase-level recovery
    VJ_RECOVERY_INSERTION,      // Try inserting missing tokens
    VJ_RECOVERY_DELETION,       // Try deleting unexpected tokens
    VJ_RECOVERY_ADAPTIVE        // Adaptive strategy (tries multiple approaches)
};

// ============================================================================
// Parser Configuration
// ============================================================================

/**
 * @brief Complete parser configuration
 */
struct ParserConfig {
    // === Language Mode ===
    ParserLanguageMode mode;
    
    // === Feature Flags ===
    uint32_t features;          // Bitwise OR of ParserFeatureFlags
    
    // === Error Handling ===
    size_t max_errors;          // Maximum errors before stopping (0 = unlimited)
    ParserRecoveryStrategy recovery_strategy;
    bool suggestions_enabled;   // Enable error suggestions
    
    // === Warnings ===
    ParserWarningLevel warning_level;
    uint32_t enabled_warnings;  // Bitwise OR of ParserWarningFlags
    bool warnings_as_errors;    // Treat warnings as errors
    
    // === Limits ===
    size_t max_depth;           // Maximum nesting depth
    size_t max_params;          // Maximum function parameters
    size_t max_args;            // Maximum call arguments
    size_t max_locals;          // Maximum local variables per scope
    
    // === Debugging ===
    bool trace_enabled;         // Enable parser tracing
    bool dump_ast;              // Dump AST after parsing
    bool dump_tokens;           // Dump tokens before parsing
    
    // === Formatting ===
    size_t tab_width;           // Tab width for error display
    bool use_color;             // Use ANSI colors in output
    
    // === Extensions ===
    void* userdata;             // User-provided data
    
};

// ============================================================================
// Configuration API
// ============================================================================

/**
 * @brief Initialize configuration with default values
 * 
 * @param config Configuration to initialize
 */
void parser_config_init(ParserConfig* config);

/**
 * @brief Initialize configuration from environment variables
 * 
 * Reads VJ_* environment variables and applies them.
 * 
 * @param config Configuration to initialize
 */
void parser_config_from_env(ParserConfig* config);

/**
 * @brief Clone a configuration
 * 
 * @param src Source configuration
 * @param dst Destination configuration
 */
void parser_config_copy(const ParserConfig* src, ParserConfig* dst);

/**
 * @brief Check if a feature is enabled
 * 
 * @param config Configuration to check
 * @param feature Feature flag to check
 * @return true if feature is enabled
 */
bool parser_config_has_feature(const ParserConfig* config, ParserFeatureFlags feature);

/**
 * @brief Enable a feature
 * 
 * @param config Configuration to modify
 * @param feature Feature to enable
 */
void parser_config_enable_feature(ParserConfig* config, ParserFeatureFlags feature);

/**
 * @brief Disable a feature
 * 
 * @param config Configuration to modify
 * @param feature Feature to disable
 */
void parser_config_disable_feature(ParserConfig* config, ParserFeatureFlags feature);

/**
 * @brief Check if a warning is enabled
 * 
 * @param config Configuration to check
 * @param warning Warning flag to check
 * @return true if warning is enabled
 */
bool parser_config_has_warning(const ParserConfig* config, ParserWarningFlags warning);

/**
 * @brief Enable a warning
 * 
 * @param config Configuration to modify
 * @param warning Warning to enable
 */
void parser_config_enable_warning(ParserConfig* config, ParserWarningFlags warning);

/**
 * @brief Disable a warning
 * 
 * @param config Configuration to modify
 * @param warning Warning to disable
 */
void parser_config_disable_warning(ParserConfig* config, ParserWarningFlags warning);

/**
 * @brief Set language mode and apply appropriate defaults
 * 
 * @param config Configuration to modify
 * @param mode Language mode to set
 */
void parser_config_set_mode(ParserConfig* config, ParserLanguageMode mode);

/**
 * @brief Validate configuration
 * 
 * Checks for invalid or conflicting settings.
 * 
 * @param config Configuration to validate
 * @return true if configuration is valid
 */
bool parser_config_validate(const ParserConfig* config);

/**
 * @brief Print configuration summary
 * 
 * @param config Configuration to print
 * @param out Output file stream
 */
void parser_config_print(const ParserConfig* config, FILE* out);

// ============================================================================
// Preset Configurations
// ============================================================================

/**
 * @brief Get default configuration (balanced settings)
 * 
 * @param config Configuration to initialize
 */
void parser_config_preset_default(ParserConfig* config);

/**
 * @brief Get strict configuration (maximum strictness)
 * 
 * @param config Configuration to initialize
 */
void parser_config_preset_strict(ParserConfig* config);

/**
 * @brief Get lenient configuration (maximum compatibility)
 * 
 * @param config Configuration to initialize
 */
void parser_config_preset_lenient(ParserConfig* config);

/**
 * @brief Get development configuration (debug features enabled)
 * 
 * @param config Configuration to initialize
 */
void parser_config_preset_development(ParserConfig* config);

/**
 * @brief Get production configuration (optimized for performance)
 * 
 * @param config Configuration to initialize
 */
void parser_config_preset_production(ParserConfig* config);

// ============================================================================
// Global Configuration (optional)
// ============================================================================

/**
 * @brief Get the global default configuration
 * 
 * This is used when no configuration is explicitly provided.
 * 
 * @return Pointer to global configuration
 */
const ParserConfig* parser_config_get_global(void);

/**
 * @brief Set the global default configuration
 * 
 * @param config Configuration to set as global default
 */
void parser_config_set_global(const ParserConfig* config);

/**
 * @brief Reset global configuration to defaults
 */
void parser_config_reset_global(void);

#endif // VJ_PARSER_CONFIG_H
