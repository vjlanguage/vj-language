#include "doctest/doctest.h"
#include "vj/dirty_scheduler.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

TEST_CASE("dirty dependency scheduler orders a chain") {
    const std::map<std::string, std::set<std::string>> graph = {
        {"app", {"service"}},
        {"service", {"model"}},
        {"model", {}},
    };
    std::vector<std::vector<std::string>> levels;
    std::string error;
    CHECK(vj_schedule_dirty_dependency_levels(graph, levels, error));
    CHECK(levels == std::vector<std::vector<std::string>>{{"model"}, {"service"}, {"app"}});
}

TEST_CASE("dirty dependency scheduler orders diamonds and siblings") {
    const std::map<std::string, std::set<std::string>> graph = {
        {"app", {"left", "right"}},
        {"left", {"shared"}},
        {"right", {"shared"}},
        {"shared", {}},
        {"sibling", {}},
    };
    std::vector<std::vector<std::string>> levels;
    std::string error;
    CHECK(vj_schedule_dirty_dependency_levels(graph, levels, error));
    CHECK(levels.size() == 3);
    CHECK(levels[0] == std::vector<std::string>{"shared", "sibling"});
    CHECK(levels[1] == std::vector<std::string>{"left", "right"});
    CHECK(levels[2] == std::vector<std::string>{"app"});
}

TEST_CASE("dirty dependency scheduler rejects cycles without partial output") {
    const std::map<std::string, std::set<std::string>> graph = {
        {"left", {"right"}},
        {"right", {"left"}},
    };
    std::vector<std::vector<std::string>> levels;
    std::string error;
    CHECK_FALSE(vj_schedule_dirty_dependency_levels(graph, levels, error));
    CHECK_FALSE(error.empty());
    CHECK(levels.empty());
}
