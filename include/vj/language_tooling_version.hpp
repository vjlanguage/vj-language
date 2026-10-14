#ifndef VJ_LANGUAGE_TOOLING_VERSION_HPP
#define VJ_LANGUAGE_TOOLING_VERSION_HPP

/* Compatibility identity shared by native language tooling. */
#include "vj/bytecode.hpp"
#include "vj/parser_config.hpp"
#include "vj/version.hpp"
#include "vj/workflow.hpp"

#define VJ_AST_SCHEMA_VERSION 1
#define VJ_SEMANTIC_INDEX_VERSION 1
#define VJ_LSP_SERVER_SCHEMA_VERSION 1
#define VJ_LSP_GRAMMAR_VERSION "llstar-native-2026-08-07"

#ifndef VJ_BUILD_REVISION
#define VJ_BUILD_REVISION "unknown"
#endif

#if defined(__APPLE__)
#define VJ_TOOLING_TARGET_PLATFORM "macos"
#elif defined(__linux__)
#define VJ_TOOLING_TARGET_PLATFORM "linux"
#elif defined(_WIN32)
#define VJ_TOOLING_TARGET_PLATFORM "windows"
#else
#define VJ_TOOLING_TARGET_PLATFORM "unknown"
#endif

#endif
