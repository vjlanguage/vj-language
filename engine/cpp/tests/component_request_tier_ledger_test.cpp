#include "vj/component_request_tier_ledger.hpp"
#include "vj/component_cost_profile.hpp"

#include <cstdlib>
#include <limits>
#include <cstdio>
#include <string>
#include <vector>

using Ledger = vj::engine::cpp::ComponentRequestTierLedger<2>;

static void require(bool condition) {
    if (!condition) std::abort();
}

static std::uint64_t clock_value() { return 1; }

int main() {
    const Ledger::Identity first{1, 7, 4, 1};
    const Ledger::Identity reused{2, 7, 4, 2};
    Ledger ledger;
    {
        Ledger::Scope outer(ledger, first);
        ledger.record(3, 1, 4);
        ledger.record(3, 1, 9, true);
        ledger.capture_abort(first);
        {
            Ledger::Suspend unrelated(ledger);
            require(!ledger.active());
        }
        require(ledger.active());
        {
            Ledger::Scope inner(ledger, reused);
            ledger.record(3, 1, 8);
        }
        ledger.record(3, 1, 2);
    }
    require(!ledger.incomplete());
    require(ledger.size() == 2);
    require(ledger.entry(0).identity == first && ledger.entry(0).instructions[1] == 6);
    require(ledger.entry(0).borrowed_instructions[1] == 9);
    require(ledger.entry(0).abort_captured && ledger.entry(0).abort_instructions[1] == 4);
    require(ledger.entry(0).abort_borrowed_instructions[1] == 9);
    require(!ledger.entry(1).abort_captured);
    require(ledger.entry(1).identity == reused && ledger.entry(1).instructions[1] == 8);
    {
        Ledger::Scope outer(ledger, first);
        ledger.record(4, 0, 1);
    }
    require(ledger.incomplete() && ledger.size() == 2);

    Ledger overflow;
    {
        Ledger::Scope scope(overflow, first);
        overflow.record(3, 1, std::numeric_limits<std::uint64_t>::max());
        overflow.record(3, 1, 1);
    }
    require(overflow.incomplete());
    require(overflow.entry(0).instructions[1] == std::numeric_limits<std::uint64_t>::max());

    Ledger unknown;
    unknown.record(3, 1, 1);
    require(unknown.incomplete() && unknown.size() == 0);
    Ledger invalid;
    {
        Ledger::Scope scope(invalid, {1, 7, 4, 0});
        invalid.record(3, 1, 1);
    }
    require(invalid.incomplete() && invalid.size() == 0);
    Ledger repeated_abort;
    {
        Ledger::Scope scope(repeated_abort, first);
        repeated_abort.record(3, 1, 1);
    }
    repeated_abort.capture_abort(first);
    repeated_abort.capture_abort(first);
    require(repeated_abort.incomplete());

    auto* file = std::tmpfile();
    require(file != nullptr);
    {
        using Profile = vj::engine::cpp::ComponentCostProfile;
        Profile profile(file, clock_value);
        const std::vector<std::string> names{"target"};
        profile.bind(names);
        {
            Profile::RequestTierLedger::Scope scope(profile.request_tier_ledger(), {17, 7, 4, 2});
            profile.record_rooted_native_instructions(Profile::RootedNativeTier::Jit, 6, 0);
            profile.record_borrowed_native_instructions(Profile::RootedNativeTier::Jit, 9, 0);
        }
        profile.close();
    }
    require(std::fseek(file, 0, SEEK_SET) == 0);
    std::string output;
    char buffer[1024];
    while (auto count = std::fread(buffer, 1, sizeof(buffer), file)) output.append(buffer, count);
    require(output.find("\"request\":17,\"owner\":7,\"slot\":4,\"generation\":2,\"function\":0,\"instructions\":[0,6,0],\"borrowedInstructions\":[0,9,0]") != std::string::npos);
    require(std::fclose(file) == 0);
}
