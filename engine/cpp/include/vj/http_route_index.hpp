#pragma once

#include <algorithm>
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vj::engine::cpp {
struct HttpRoutePattern {
    std::string method;
    std::string pattern;
};

// Immutable matching metadata. Handler values and parameter decoding remain
// with the caller; returned indices refer to its original registration table.
class HttpRouteIndex final {
    struct TextHash {
        using is_transparent = void;
        std::size_t operator()(std::string_view text) const noexcept {
            return std::hash<std::string_view>{}(text);
        }
    };
    using Edges = std::unordered_map<std::string, std::size_t, TextHash, std::equal_to<>>;
    struct Node {
        Edges literals;
        std::optional<std::size_t> parameter;
        std::optional<std::size_t> terminal;
    };
    struct PatternShape {
        std::vector<bool> parameters;
    };
    struct MethodRoutes {
        Edges exact;
        std::optional<std::size_t> parameter_root;
    };
public:
    class Scratch final {
        friend class HttpRouteIndex;
        std::vector<std::string_view> segments;
        std::vector<std::pair<std::size_t, std::size_t>> pending;
        std::vector<std::size_t> candidates;
    };

    explicit HttpRouteIndex(std::span<const HttpRoutePattern> routes)
        : shapes_(routes.size()) {
        std::vector<std::string_view> segments;
        for (std::size_t index = 0; index < routes.size(); ++index) {
            const auto& route = routes[index];
            if (!route.pattern.starts_with(':') && route.pattern.find("/:") == std::string::npos) {
                methods_[route.method].exact.try_emplace(route.pattern, index);
                continue;
            }
            split(route.pattern, segments);
            auto& shape = shapes_[index];
            bool valid = true;
            for (auto segment : segments) {
                const bool parameter = segment.starts_with(':');
                shape.parameters.push_back(parameter);
                if (parameter && segment.size() == 1) valid = false;
            }
            if (!valid) continue;
            auto& root = methods_[route.method].parameter_root;
            if (!root) {
                root = nodes_.size();
                nodes_.emplace_back();
            }
            auto node = *root;
            for (auto segment : segments) {
                if (segment.starts_with(':')) {
                    if (!nodes_[node].parameter) {
                        const auto child = nodes_.size();
                        nodes_.emplace_back();
                        nodes_[node].parameter = child;
                    }
                    node = *nodes_[node].parameter;
                } else {
                    const auto edge = nodes_[node].literals.find(segment);
                    if (edge == nodes_[node].literals.end()) {
                        const auto child = nodes_.size();
                        nodes_.emplace_back();
                        nodes_[node].literals.emplace(std::string(segment), child);
                        node = child;
                    } else {
                        node = edge->second;
                    }
                }
            }
            // Equivalent shapes differ only in parameter names. A later
            // duplicate cannot replace the earlier registration under the
            // strict specificity relation, even after an intervening match.
            if (!nodes_[node].terminal) nodes_[node].terminal = index;
        }
    }

    std::optional<std::size_t> match(std::string_view method, std::string_view path,
                                    Scratch& scratch) const {
        const auto routes = methods_.find(method);
        if (routes == methods_.end()) return std::nullopt;
        const auto exact = routes->second.exact.find(path);
        if (exact != routes->second.exact.end()) return exact->second;
        if (!routes->second.parameter_root) return std::nullopt;

        scratch.segments.clear();
        scratch.pending.clear();
        scratch.candidates.clear();
        struct EndBorrow {
            Scratch& scratch;
            ~EndBorrow() { scratch.segments.clear(); }
        } end_borrow{scratch};
        split(path, scratch.segments);
        scratch.pending.emplace_back(*routes->second.parameter_root, 0);
        while (!scratch.pending.empty()) {
            const auto [node, position] = scratch.pending.back();
            scratch.pending.pop_back();
            if (position == scratch.segments.size()) {
                if (nodes_[node].terminal) scratch.candidates.push_back(*nodes_[node].terminal);
                continue;
            }
            const auto segment = scratch.segments[position];
            const auto edge = nodes_[node].literals.find(segment);
            if (edge != nodes_[node].literals.end())
                scratch.pending.emplace_back(edge->second, position + 1);
            if (!segment.empty() && nodes_[node].parameter)
                scratch.pending.emplace_back(*nodes_[node].parameter, position + 1);
        }
        std::sort(scratch.candidates.begin(), scratch.candidates.end());
        std::optional<std::size_t> selected;
        for (auto index : scratch.candidates) {
            if (!selected || more_specific(shapes_[index], shapes_[*selected])) selected = index;
        }
        return selected;
    }
private:
    static void split(std::string_view text, std::vector<std::string_view>& output) {
        output.clear();
        std::size_t position = 0;
        while (true) {
            const auto slash = text.find('/', position);
            if (slash == std::string_view::npos) {
                output.push_back(text.substr(position));
                return;
            }
            output.push_back(text.substr(position, slash - position));
            position = slash + 1;
        }
    }
    static bool more_specific(const PatternShape& left, const PatternShape& right) {
        bool strict = false;
        for (std::size_t i = 0; i < left.parameters.size(); ++i) {
            if (left.parameters[i] && !right.parameters[i]) return false;
            if (!left.parameters[i] && right.parameters[i]) strict = true;
        }
        return strict;
    }
    std::unordered_map<std::string, MethodRoutes, TextHash, std::equal_to<>> methods_;
    std::vector<Node> nodes_;
    std::vector<PatternShape> shapes_;
};
} // namespace vj::engine::cpp
