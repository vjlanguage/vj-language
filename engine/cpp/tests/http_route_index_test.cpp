#include "vj/http_route_index.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace vj::engine::cpp;

static std::vector<std::string_view> split(std::string_view text) {
    std::vector<std::string_view> result;
    std::size_t start = 0;
    for (;;) {
        const auto end = text.find('/', start);
        result.push_back(text.substr(start, end == text.npos ? text.npos : end - start));
        if (end == text.npos) return result;
        start = end + 1;
    }
}
// Literal reference to the selected VJ linear matcher, not a product fallback.
static std::optional<std::size_t> reference(std::span<const HttpRoutePattern> routes,
    std::string_view method, std::string_view path) {
    const auto actual = split(path);
    std::optional<std::size_t> selected;
    for (std::size_t index = 0; index < routes.size(); ++index) {
        if (routes[index].method != method) continue;
        const auto pattern = split(routes[index].pattern);
        if (pattern.size() != actual.size()) continue;
        bool matches = true;
        for (std::size_t i = 0; i < pattern.size(); ++i) {
            if (pattern[i].starts_with(':')) {
                if (pattern[i].size() <= 1 || actual[i].empty()) matches = false;
            } else if (pattern[i] != actual[i]) matches = false;
        }
        if (!matches) continue;
        if (!selected) { selected = index; continue; }
        const auto previous = split(routes[*selected].pattern);
        bool comparable = true, strict = false;
        for (std::size_t i = 0; i < pattern.size(); ++i) {
            const bool a = pattern[i].starts_with(':'), b = previous[i].starts_with(':');
            if (a && !b) comparable = false;
            if (!a && b) strict = true;
        }
        if (comparable && strict) selected = index;
    }
    return selected;
}
int main() {
    const std::vector<std::string> patterns{
        "", "/", "/a", "/a/", "/:x", "/:", "/:x/b", "/a/:y", "/a/b", "/:z/:q", "/a//b", "/λ/%2F"
    };
    const std::vector<std::string> paths{
        "", "/", "/a", "/a/", "/b", "/a/b", "/b/b", "/a/a", "/a//b", "/λ/%2F", "/λ/%ZZ", "/a/%2F", "/a/:x"
    };
    std::size_t checks = 0;
    HttpRouteIndex::Scratch scratch;
    for (const auto& first : patterns) for (const auto& second : patterns)
        for (const auto& third : patterns) {
            const std::vector<HttpRoutePattern> routes{{"GET", first}, {"GET", second}, {"GET", third}, {"POST", first}};
            const HttpRouteIndex index(routes);
            for (const auto& path : paths) for (auto method : {"GET", "POST", "HEAD"}) {
                assert(index.match(method, path, scratch) == reference(routes, method, path));
                ++checks;
            }
        }
    std::mt19937 generator(20261003);
    for (std::size_t trial = 0; trial < 1000; ++trial) {
        std::vector<HttpRoutePattern> routes;
        for (std::size_t i = 0; i < 40; ++i)
            routes.push_back({generator() % 2 ? "GET" : "POST", patterns[generator() % patterns.size()]});
        const HttpRouteIndex index(routes);
        for (const auto& path : paths) for (auto method : {"GET", "POST", "HEAD"}) {
            assert(index.match(method, path, scratch) == reference(routes, method, path));
            ++checks;
        }
    }
    const HttpRouteIndex empty(std::span<const HttpRoutePattern>{});
    assert(!empty.match("GET", "/a", scratch));
    const HttpRouteIndex owned = [] {
        const std::vector<HttpRoutePattern> temporary{{"GET", "/a/:name"}, {"GET", "/a/b"}};
        return HttpRouteIndex(temporary);
    }();
    assert(owned.match("GET", "/a/b", scratch) == 1);
    assert(owned.match("GET", "/a/c", scratch) == 0);
    assert(!owned.match("get", "/a/b", scratch));
    std::string deep;
    for (std::size_t i = 0; i < 4096; ++i) deep += "/a";
    const std::vector<HttpRoutePattern> deep_routes{{"GET", deep}};
    const HttpRouteIndex deep_index(deep_routes);
    assert(deep_index.match("GET", deep, scratch) == 0);
    assert(!deep_index.match("GET", deep + "/b", scratch));
    assert(owned.match("GET", "/a/c", scratch) == 0);
    checks += 6;
    std::cout << "ROUTE_INDEX_DIFFERENTIAL_PASS checks=" << checks << '\n';
}
