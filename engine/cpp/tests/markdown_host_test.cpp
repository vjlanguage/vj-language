#include "vj/markdown_host.hpp"
#include <cassert>
#include <thread>
#include <vector>
using namespace vj::engine::cpp;
static std::string render(std::string_view source) {
    ValueStore values; std::string error; VjValue result{};
    const auto input = values.make_string(source, error); assert(input);
    assert(call_markdown_host(values, VJCompilerHostIdentity::MarkdownRenderHtml,
        static_cast<std::uint32_t>(VJCompilerHostType::String), {&*input, 1}, result, error) == VJ_STATUS_OK);
    const auto output = values.string_view(result, error); assert(output); return std::string(*output);
}
int main() {
    // Exercise first-use registration concurrently, with independent owners.
    std::vector<std::thread> threads;
    for (int worker = 0; worker < 4; ++worker) threads.emplace_back([] {
        for (int i = 0; i < 25; ++i) assert(render("**safe**") == "<p><strong>safe</strong></p>\n");
    });
    for (auto& thread : threads) thread.join();
    assert(render("").empty());
    assert(render("# Title\n\nHello **world**.") == "<h1>Title</h1>\n<p>Hello <strong>world</strong>.</p>\n");
    assert(render("~~gone~~") == "<p><del>gone</del></p>\n");
    assert(render("|a|b|\n|-|-|\n|1|2|\n").find("<table>") != std::string::npos);
    assert(render("- [x] finished\n- [ ] pending\n").find("type=\"checkbox\"") != std::string::npos);
    assert(render("https://example.com").find("href=\"https://example.com\"") != std::string::npos);
    assert(render("```\n<script>code</script>\n```\n").find("&lt;script&gt;") != std::string::npos);
    assert(render("<script>alert(1)</script>").find("<script>") == std::string::npos);
    assert(render("[x](javascript:alert%281%29)").find("javascript:") == std::string::npos);
    assert(render("Unicode: \xc3\xa9").find("\xc3\xa9") != std::string::npos);
    const auto nul = render(std::string_view("before\0after", 12));
    assert(nul.find("before") != std::string::npos && nul.find("after") != std::string::npos);
    ValueStore values; std::string error; VjValue result{VJ_VALUE_INT, 0, 42};
    const VjValue bad{VJ_VALUE_INT, 0, 0};
    assert(call_markdown_host(values, VJCompilerHostIdentity::MarkdownRenderHtml,
        static_cast<std::uint32_t>(VJCompilerHostType::String), {&bad, 1}, result, error) == VJ_STATUS_FAILED);
    assert(result.tag == VJ_VALUE_INT && result.payload == 42);
    assert(call_markdown_host(values, VJCompilerHostIdentity::MarkdownRenderHtml, 0, {}, result, error) == VJ_STATUS_FAILED);
}
