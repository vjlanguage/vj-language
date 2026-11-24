/**
 * @file test_parser_session.cpp
 * @brief Typed C++ parser session contract tests.
 */

#include <cstdio>
#include <utility>

#include "doctest/doctest.h"
#include <cstring>
#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/parser/llstar_parser_impl.hpp"
#include "vj/preprocessor.hpp"

TEST_CASE("test_session_create") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    vj::parser::ParserSession* session =
        vj::parser::ParserSession::create("let x = 42;", arena);
    REQUIRE_MESSAGE(session != nullptr, "LL(*) parser session should be created");
    vj::parser::ParserSession::destroy(session);
    arena_destroy(arena);
}

TEST_CASE("test_session_guard_move_and_reset") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    auto owner = vj::parser::ParserSessionGuard::create("let x = 42;", arena);
    REQUIRE_MESSAGE(owner, "parser session guard should own a created session");
    REQUIRE_MESSAGE(owner->parse_program() != nullptr, "guard should expose parser session operations");
    auto moved = std::move(owner);
    REQUIRE_MESSAGE((!owner && moved), "parser session guard should transfer ownership");
    moved.reset();
    REQUIRE_MESSAGE(!moved, "parser session guard reset should destroy the session");
    arena_destroy(arena);
}

TEST_CASE("test_llstar_parser_handle_move_and_reset") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    LLStarParser* raw = vj::parser::llstar_parser_create_impl("let x = 42;", arena);
    REQUIRE_MESSAGE(raw != nullptr, "typed parser implementation should be created");
    vj::parser::LLStarParserHandle handle(raw);
    REQUIRE_MESSAGE(handle.valid(), "parser handle should own the parser");
    vj::parser::LLStarParserHandle moved(std::move(handle));
    REQUIRE_MESSAGE(!handle.valid(), "moved-from parser handle should be empty");
    REQUIRE_MESSAGE(moved.valid(), "moved parser handle should retain ownership");
    moved.reset();
    REQUIRE_MESSAGE(!moved.valid(), "reset parser handle should be empty");
    arena_destroy(arena);
}

TEST_CASE("test_session_parses_program_and_tracks_count") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    vj::parser::ParserSession* session =
        vj::parser::ParserSession::create("let x: int = 42;", arena);
    REQUIRE_MESSAGE(session != nullptr, "parser session should be created");
    REQUIRE_MESSAGE(session->parse_program() != nullptr, "LL(*) should parse a program");
    REQUIRE_MESSAGE(session->parse_count() == 1, "parse count should be tracked");
    vj::parser::ParserSession::destroy(session);
    arena_destroy(arena);
}

TEST_CASE("test_session_preprocessor_and_errors") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    Preprocessor* pp = preprocessor_create(arena);
    vj::parser::ParserSession* session = vj::parser::ParserSession::create(
        "#define ANSWER 42\nlet x = ANSWER;", arena, pp);
    REQUIRE_MESSAGE(session != nullptr, "preprocessor parser session should be created");
    REQUIRE_MESSAGE(session->parse_program() != nullptr, "LL(*) should parse expanded source");
    vj::parser::ParserSession::destroy(session);
    arena_destroy(arena);

    arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    session = vj::parser::ParserSession::create("let x = ;", arena);
    REQUIRE_MESSAGE(session != nullptr, "invalid source session should be created");
    session->parse_program();
    REQUIRE_MESSAGE(session->has_errors(), "LL(*) should report invalid syntax");
    vj::parser::ParserSession::destroy(session);
    arena_destroy(arena);
}

TEST_CASE("test_session_diagnostics_controls") {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    vj::parser::ParserSession* session =
        vj::parser::ParserSession::create("let x = ;", arena);
    REQUIRE_MESSAGE(session != nullptr, "parser session should be created");
    session->set_suppress_diagnostics(true);
    session->parse_program();
    REQUIRE_MESSAGE(session->error_count() > 0, "error count should be available");
    REQUIRE_MESSAGE(session->error_message() != nullptr, "error message should be available");
    const vj::parser::ParserTokenLocation location = session->error_location();
    REQUIRE_MESSAGE(location.line > 0, "error location should be typed and populated");
    const vj::parser::ParserDiagnosticView diagnostic = session->diagnostic();
    REQUIRE_MESSAGE(diagnostic.has_error, "typed diagnostic should report the parser error");
    REQUIRE_MESSAGE(!diagnostic.message.empty(), "typed diagnostic should expose its message");
    REQUIRE_MESSAGE(diagnostic.location.line == location.line,
                    "typed diagnostic should preserve the error location");
    vj::parser::ParserSession::destroy(session);
    arena_destroy(arena);
}
