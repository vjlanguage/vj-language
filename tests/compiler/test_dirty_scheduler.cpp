#include "vj/dirty_scheduler.hpp"

#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

static int failures = 0;

static void expect(bool condition, const char* name) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", name);
        failures++;
    }
}

static void test_chain() {
    std::map<std::string, std::set<std::string>> const graph = {
        {"app", {"service"}},
        {"service", {"model"}},
        {"model", {}},
    };
    std::vector<std::vector<std::string>> levels;
    std::string error;
    expect(vj_schedule_dirty_dependency_levels(graph, levels, error), "chain schedules");
    expect(levels == std::vector<std::vector<std::string>>{{"model"}, {"service"}, {"app"}},
           "chain ordering");
}

static void test_diamond_and_siblings() {
    std::map<std::string, std::set<std::string>> const graph = {
        {"app", {"left", "right"}},
        {"left", {"shared"}},
        {"right", {"shared"}},
        {"shared", {}},
        {"sibling", {}},
    };
    std::vector<std::vector<std::string>> levels;
    std::string error;
    expect(vj_schedule_dirty_dependency_levels(graph, levels, error), "diamond schedules");
    expect(levels.size() == 3, "diamond level count");
    expect(levels[0] == std::vector<std::string>{"shared", "sibling"}, "independent level");
    expect(levels[1] == std::vector<std::string>{"left", "right"}, "diamond middle level");
    expect(levels[2] == std::vector<std::string>{"app"}, "diamond root level");
}

static void test_cycle() {
    std::map<std::string, std::set<std::string>> const graph = {
        {"left", {"right"}},
        {"right", {"left"}},
    };
    std::vector<std::vector<std::string>> levels;
    std::string error;
    expect(!vj_schedule_dirty_dependency_levels(graph, levels, error), "cycle rejected");
    expect(!error.empty(), "cycle diagnostic");
    expect(levels.empty(), "cycle produces no partial schedule");
}

// NOLINTNEXTLINE(bugprone-exception-escape): standalone test entry; uncaught exceptions terminate the test process.
int main() {
    test_chain();
    test_diamond_and_siblings();
    test_cycle();
    std::printf("Dirty scheduler tests: %d passed, %d failed\n", failures == 0 ? 5 : 0,
                failures);
    return failures == 0 ? 0 : 1;
}
