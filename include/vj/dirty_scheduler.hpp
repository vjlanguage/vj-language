#ifndef VJ_DIRTY_SCHEDULER_HPP
#define VJ_DIRTY_SCHEDULER_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

// Dependency edges point from an importer to the dirty modules it needs.
// Returned levels are ordered so every dependency is in an earlier level.
bool vj_schedule_dirty_dependency_levels(
    const std::map<std::string, std::set<std::string>>& dependencies,
    std::vector<std::vector<std::string>>& levels,
    std::string& error);

#endif
