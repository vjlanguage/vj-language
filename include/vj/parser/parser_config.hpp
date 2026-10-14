#pragma once
/**
 * @file parser_config.hpp
 * @brief VJ Language Parser configuration — C++20 type declarations
 *
 * Migration target for src/parser/parser_config.c (407 LOC).
 * Design: POD struct + free-function builder helpers (no virtual functions).
 * The C `ParserConfig` typedef is preserved unchanged so existing C callers
 * continue to work — this header adds C++-friendly factory helpers only.
 */

#include "vj/parser_config.hpp"  // C ParserConfig typedef (source of truth)

#include <cstdint>

namespace vj::parser {

// ============================================================================
// C++20 builder helpers for ParserConfig
//
// Usage:
//   ::ParserConfig cfg = vj::parser::config_default();
//   cfg = vj::parser::config_with_mode(cfg, VJ_MODE_STRICT);
//   cfg = vj::parser::config_enable_feature(cfg, VJ_FEATURE_GENERICS);
// ============================================================================

/// Return a default-initialised configuration (equivalent to parser_config_init).
[[nodiscard]] ::ParserConfig config_default() noexcept;

/// Return a copy of cfg with the given language mode applied.
[[nodiscard]] ::ParserConfig config_with_mode(::ParserConfig cfg, ParserLanguageMode mode) noexcept;

/// Return a copy of cfg with the specified feature flag(s) enabled.
[[nodiscard]] ::ParserConfig config_enable_feature(::ParserConfig cfg,
                                                   uint32_t feature_flags) noexcept;

/// Return a copy of cfg with the specified feature flag(s) disabled.
[[nodiscard]] ::ParserConfig config_disable_feature(::ParserConfig cfg,
                                                    uint32_t feature_flags) noexcept;

/// Return the development/debug configuration (tracing + AST dump enabled).
[[nodiscard]] ::ParserConfig config_dev() noexcept;

/// Return true if the given feature flag is set in cfg.
[[nodiscard]] constexpr bool config_has_feature(const ::ParserConfig& cfg, uint32_t flag) noexcept {
    return (cfg.features & flag) != 0;
}

}  // namespace vj::parser
