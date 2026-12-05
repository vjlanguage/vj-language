# Direct call publication boundary

The selected C++ component runtime admits direct-call sites into the checked program, then validates the active site and target before `ComponentJobFrames::enter_admitted_call`. The call plan is cached on the activation; scheduler handoff remains the boundary for operations the native path cannot execute. Owners are `engine/cpp/include/vj/checked_component_program.hpp` and `engine/cpp/include/vj/component_job_frames.hpp`.

This October 2026 decision record does not establish a distinct public activation ABI or performance result. Current behavior is defined by the checked call-site types, frame implementation, and registered product-session tests.
