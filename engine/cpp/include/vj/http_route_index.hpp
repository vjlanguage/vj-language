#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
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
    using Terminals = std::vector<std::pair<std::size_t, std::size_t>>;
    struct ExactTerminal {
        std::string method;
        std::size_t index;
    };
    using Paths = std::unordered_map<std::string, std::vector<ExactTerminal>, TextHash, std::equal_to<>>;
    struct Node {
        Edges literals;
        std::optional<std::size_t> parameter;
        Terminals terminals;
    };
    struct PatternShape {
        std::vector<bool> parameters;
    };
public:
    struct Resolution {
        std::optional<std::size_t> index;
        bool path_exists = false;
        [[nodiscard]] std::int64_t encoded(bool distinguish_method_misses) const noexcept {
            return index ? static_cast<std::int64_t>(*index) :
                (distinguish_method_misses && path_exists ? -2 : -1);
        }
    };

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
                auto& terminals = exact_[route.pattern];
                if (std::none_of(terminals.begin(), terminals.end(), [&](const auto& entry) {
                        return entry.method == route.method;
                    }))
                    terminals.push_back({route.method, index});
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
            if (nodes_.empty()) nodes_.emplace_back();
            std::size_t node = 0;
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
            register_terminal(nodes_[node].terminals, method_id(route.method), index);
        }
    }

    std::optional<std::size_t> match(std::string_view method, std::string_view path,
                                    Scratch& scratch) const {
        return resolve(method, path, scratch).index;
    }

    Resolution resolve(std::string_view method, std::string_view path, Scratch& scratch) const {
        const auto exact = exact_.find(path);
        Resolution result{std::nullopt, exact != exact_.end()};
        if (result.path_exists) {
            for (const auto& terminal : exact->second)
                if (terminal.method == method) return {terminal.index, true};
        }
        const auto method_entry = methods_.find(method);
        if (nodes_.empty() || (result.path_exists && method_entry == methods_.end()))
            return result;

        scratch.segments.clear();
        scratch.pending.clear();
        scratch.candidates.clear();
        struct EndBorrow {
            Scratch& scratch;
            ~EndBorrow() { scratch.segments.clear(); }
        } end_borrow{scratch};
        split(path, scratch.segments);
        scratch.pending.emplace_back(0, 0);
        while (!scratch.pending.empty()) {
            const auto [node, position] = scratch.pending.back();
            scratch.pending.pop_back();
            if (position == scratch.segments.size()) {
                const auto& terminals = nodes_[node].terminals;
                if (terminals.empty()) continue;
                result.path_exists = true;
                if (method_entry == methods_.end()) return result;
                if (auto index = terminal_for(terminals, method_entry->second))
                    scratch.candidates.push_back(*index);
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
        for (auto index : scratch.candidates) {
            if (!result.index || more_specific(shapes_[index], shapes_[*result.index]))
                result.index = index;
        }
        return result;
    }
private:
    std::size_t method_id(const std::string& method) {
        return methods_.try_emplace(method, methods_.size()).first->second;
    }
    static std::optional<std::size_t> terminal_for(const Terminals& terminals, std::size_t method) {
        for (const auto& [registered_method, index] : terminals)
            if (registered_method == method) return index;
        return std::nullopt;
    }
    static void register_terminal(Terminals& terminals, std::size_t method, std::size_t index) {
        if (!terminal_for(terminals, method)) terminals.emplace_back(method, index);
    }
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
    Edges methods_;
    Paths exact_;
    std::vector<Node> nodes_;
    std::vector<PatternShape> shapes_;
};
} // namespace vj::engine::cpp
