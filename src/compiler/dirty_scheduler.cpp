#include "vj/dirty_scheduler.hpp"

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

bool vj_schedule_dirty_dependency_levels(
    const std::map<std::string, std::set<std::string>>& dependencies,
    std::vector<std::vector<std::string>>& levels,
    std::string& error) {
    levels.clear();
    error.clear();

    std::set<std::string> remaining;
    for (const auto& entry : dependencies) {
        remaining.insert(entry.first);
        for (const std::string& dependency : entry.second) {
            remaining.insert(dependency);
        }
    }

    while (!remaining.empty()) {
        std::vector<std::string> ready;
        for (const std::string& candidate : remaining) {
            const auto entry = dependencies.find(candidate);
            bool complete = true;
            if (entry != dependencies.end()) {
                for (const std::string& dependency : entry->second) {
                    if (remaining.contains(dependency)) {
                        complete = false;
                        break;
                    }
                }
            }
            if (complete) {
                ready.push_back(candidate);
            }
        }

        if (ready.empty()) {
            error = "Module cache dependency graph contains a cycle in the dirty closure";
            levels.clear();
            return false;
        }

        for (const std::string& module : ready) {
            remaining.erase(module);
        }
        levels.push_back(std::move(ready));
    }
    return true;
}
