#include "doctest/doctest.h"

#include "vj/markdown_host.hpp"

#include <array>
#include <atomic>
#include <thread>
#include <vector>

using namespace vj::engine::cpp;

namespace {

struct RenderResult {
    bool succeeded = false;
    std::string html;
};

RenderResult render(std::string_view source) {
    ValueStore values;
    std::string error;
    VjValue result{};
    const auto input = values.make_string(source, error);
    if (!input || call_markdown_host(values, VJCompilerHostIdentity::MarkdownRenderHtml,
            static_cast<std::uint32_t>(VJCompilerHostType::String), {&*input, 1}, result, error) != VJ_STATUS_OK)
        return {};
    const auto output = values.string_view(result, error);
    if (!output) return {};
    return {true, std::string(*output)};
}

} // namespace

TEST_CASE("Markdown host renders safe HTML and supports concurrent first use") {
    std::array<std::atomic<bool>, 100> concurrent_results{};
    std::vector<std::thread> threads;
    for (std::size_t worker = 0; worker < 4; ++worker) {
        threads.emplace_back([worker, &concurrent_results] {
            for (std::size_t index = 0; index < 25; ++index)
                concurrent_results[worker * 25 + index].store(
                    render("**safe**").html == "<p><strong>safe</strong></p>\n", std::memory_order_relaxed);
        });
    }
    for (auto& thread : threads) thread.join();
    for (const auto& result : concurrent_results) CHECK(result.load(std::memory_order_relaxed));

    const auto empty = render("");
    REQUIRE(empty.succeeded);
    CHECK(empty.html.empty());
    CHECK(render("# Title\n\nHello **world**.").html == "<h1>Title</h1>\n<p>Hello <strong>world</strong>.</p>\n");
    CHECK(render("~~gone~~").html == "<p><del>gone</del></p>\n");
    CHECK(render("|a|b|\n|-|-|\n|1|2|\n").html.find("<table>") != std::string::npos);
    CHECK(render("- [x] finished\n- [ ] pending\n").html.find("type=\"checkbox\"") != std::string::npos);
    CHECK(render("https://example.com").html.find("href=\"https://example.com\"") != std::string::npos);
    CHECK(render("```\n<script>code</script>\n```\n").html.find("&lt;script&gt;") != std::string::npos);
    CHECK(render("<script>alert(1)</script>").html.find("<script>") == std::string::npos);
    CHECK(render("[x](javascript:alert%281%29)").html.find("javascript:") == std::string::npos);
    CHECK(render("Unicode: \xc3\xa9").html.find("\xc3\xa9") != std::string::npos);
    const auto nul = render(std::string_view("before\0after", 12));
    REQUIRE(nul.succeeded);
    CHECK(nul.html.find("before") != std::string::npos);
    CHECK(nul.html.find("after") != std::string::npos);

    ValueStore values;
    std::string error;
    VjValue result{VJ_VALUE_INT, 0, 42};
    const VjValue bad{VJ_VALUE_INT, 0, 0};
    CHECK(call_markdown_host(values, VJCompilerHostIdentity::MarkdownRenderHtml,
        static_cast<std::uint32_t>(VJCompilerHostType::String), {&bad, 1}, result, error) == VJ_STATUS_FAILED);
    CHECK(result.tag == VJ_VALUE_INT);
    CHECK(result.payload == 42);
    CHECK(call_markdown_host(values, VJCompilerHostIdentity::MarkdownRenderHtml, 0, {}, result, error) == VJ_STATUS_FAILED);
}
