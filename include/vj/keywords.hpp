// Keyword lookup for vjlanguage lexer

#ifndef VJ_KEYWORDS_HPP
#define VJ_KEYWORDS_HPP

#include "token.hpp"
#include <stddef.h>

// Lookup keyword by name
// Returns the corresponding VJTokenType if it's a keyword,
// otherwise returns TOKEN_IDENTIFIER
VJTokenType keyword_lookup(const char* text, size_t length);

#endif // VJ_KEYWORDS_H
