/**
 * @file vj_native_markdown.cpp
 * @brief Markdown builtins for LLVM native executables.
 */

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "cmark-gfm.h"
#include "cmark-gfm-core-extensions.h"
#include "cmark-gfm-extension_api.h"

#include <cstring>
#include <cstdint>

namespace vj::runtime {

namespace {

void attach_core_extensions(cmark_parser* parser) {
    cmark_gfm_core_extensions_ensure_registered();
    const char* names[] = {"table", "strikethrough", "autolink", "tagfilter", // NOLINT(misc-const-correctness): markdown extension slots.
                           "tasklist"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        cmark_syntax_extension* ext = cmark_find_syntax_extension(names[i]);
        if (ext) {
            cmark_parser_attach_syntax_extension(parser, ext);
        }
    }
}

}  // namespace

VjNativeString* markdown_render_html_impl(const VjNativeString* source) {
    if (!source) {
        return vj_string_from_bytes("", 0);
    }

    const char* text = vj_native_string_data(source);
    int64_t const len = vj_native_string_length(source);
    if (!text || len <= 0) {
        return vj_string_from_bytes("", 0);
    }

    cmark_parser* parser = cmark_parser_new(CMARK_OPT_DEFAULT);
    if (!parser) {
        return vj_string_from_bytes("", 0);
    }

    attach_core_extensions(parser);
    cmark_parser_feed(parser, text, (size_t)len);
    cmark_node* doc = cmark_parser_finish(parser);
    cmark_parser_free(parser);

    if (!doc) {
        return vj_string_from_bytes("", 0);
    }

    char* html = cmark_render_html(doc, CMARK_OPT_DEFAULT, nullptr);
    cmark_node_free(doc);

    VjNativeString* result = vj_string_from_bytes("", 0);
    if (html) {
        result = vj_string_from_bytes(html, (int64_t)strlen(html));
        vj_heap_free(html);
    }
    return result;
}

}  // namespace vj::runtime
