#include "native_compilation_profile.hpp"

#include <cassert>
#include <cstring>

int main(int argc, char** argv) {
    using Profile = vj::engine::cpp::NativeCompilationProfile;
    assert(argc == 2);
    const bool enabled = std::strcmp(argv[1], "enabled") == 0;
    Profile parent(1, 19);
    assert(parent.enabled() == enabled);
    parent.functions = 2;
    parent.emitted_functions = 1;
    parent.checked_instructions = 17;
    parent.emitted_checked_instructions = 9;
    parent.next(Profile::Phase::Validation);
    parent.next(Profile::Phase::Roots);
    parent.next(Profile::Phase::Ir);
    parent.next(Profile::Phase::Materialization);
    {
        Profile nested(2, UINT32_MAX);
        nested.next(Profile::Phase::Setup);
        nested.next(Profile::Phase::Object);
        nested.complete();
    }
    parent.next(Profile::Phase::Commit);
    parent.complete();
}
