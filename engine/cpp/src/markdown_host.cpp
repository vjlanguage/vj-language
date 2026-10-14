#include "vj/markdown_host.hpp"
#include "cmark-gfm.h"
#include "cmark-gfm-core-extensions.h"
#include "cmark-gfm-extension_api.h"
#include <memory>
#include <mutex>
#include <limits>

namespace vj::engine::cpp {
VjStatus call_markdown_host(ValueStore& values,
    VJCompilerHostIdentity identity, std::uint32_t result_type,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    error.clear();
    const auto fail = [&](const char* message) { error = message; return VJ_STATUS_FAILED; };
    if (identity != VJCompilerHostIdentity::MarkdownRenderHtml ||
        result_type != static_cast<std::uint32_t>(VJCompilerHostType::String) || arguments.size() != 1)
        return fail("C++ Markdown host identity, result, or argument mismatch");
    const auto source = values.string_view(arguments[0], error);
    if (!source) return VJ_STATUS_FAILED;
    if (source->size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return fail("Markdown input exceeds the native parser range");
    static std::once_flag registration;
    std::call_once(registration, [] { cmark_gfm_core_extensions_ensure_registered(); });
    constexpr auto options = CMARK_OPT_DEFAULT | CMARK_OPT_VALIDATE_UTF8;
    std::unique_ptr<cmark_parser, decltype(&cmark_parser_free)> parser(cmark_parser_new(options), cmark_parser_free);
    if (!parser) return fail("Cannot allocate Markdown parser");
    for (const auto* name : {"table", "strikethrough", "autolink", "tagfilter", "tasklist"}) {
        auto* extension = cmark_find_syntax_extension(name);
        if (!extension || !cmark_parser_attach_syntax_extension(parser.get(), extension))
            return fail("Cannot attach required Markdown extension");
    }
    cmark_parser_feed(parser.get(), source->data(), source->size());
    std::unique_ptr<cmark_node, decltype(&cmark_node_free)> document(cmark_parser_finish(parser.get()), cmark_node_free);
    if (!document) return fail("Markdown parse failed");
    auto* allocator = cmark_get_default_mem_allocator();
    const auto release = [allocator](char* output) { if (output) allocator->free(output); };
    std::unique_ptr<char, decltype(release)> html(cmark_render_html_with_mem(document.get(), options,
        cmark_parser_get_syntax_extensions(parser.get()), allocator), release);
    if (!html) return fail("Markdown rendering failed");
    const auto value = values.make_string(html.get(), error);
    if (!value) return VJ_STATUS_FAILED;
    result = *value; return VJ_STATUS_OK;
}
} // namespace vj::engine::cpp
