# AOT Owner Startup Attribution

Status: the observation-only C++ scopes are implemented, reviewed and qualified.
AOT Debug 60/60, ReleaseFast, three route gates and 31 ordinary-source gates pass.
No performance fix is claimed.

The predecessor acquisition of thirty serialized instrumented ordinary-source processes validate 30,000
responses and normal exits. Median first valid response is 102.314 ms. A separate
captured spike is 188.504 ms, with owner creation 88.032 ms versus the cohort median
9.754 ms; native emission is 38.675 ms versus 37.087 ms. This observation does not
retroactively establish the cause of the untraced scored 207.220 ms spike.

## Owning boundaries and measurement contract

`CompiledContinuationOwner::create` borrows an authenticated provider module, then
creates its private LLVM owner. `CodegenModule::load` owns serialized library
loading and process-lifetime target registration. The provider owns host-target
selection and LLJIT creation. Registry owners must remain pinned through process
exit; executable publication and activation lifetimes remain unchanged.

Extend the existing opt-in preparation profile with two schema-3 scope records:
`provider_module` attributes `object_loading_lookup` to platform library loading
and `target_setup` to target registration; `continuation_native_owner` attributes
`target_setup` to host target detection, `owner_creation` to LLJIT construction,
and `source_binding` to diagnostic code-profile attachment. Parent runtime owner
creation remains inclusive of both children and their diagnostic output overhead.
Other work, lock acquisition and bookkeeping remain in the inclusive residual;
child scopes must not be added to parent scopes. No permanent alternative loader,
cache, execution selector or bypass is introduced.

The unchanged profile environment variable controls observation only. Disabled
scopes do not read clocks or produce output. Failures emit incomplete records and
must invalidate diagnostic acquisition. No symbol or provider ABI changes.
Qualify Debug, ordinary product routes, complete static checking, and current
response/lifecycle checks before acquiring new attribution. Diagnostic verifiers
must require exact scope order, complete records, finite nonnegative timings,
zero generated-code counts in owner records, and parent/child consistency.
Historical performance scores remain tied to their original source generation.

## Current attribution results

Three initial detailed runs and thirty subsequent serialized runs validate 33,000
response bodies/headers and normal exits. The thirty-run median first valid
response is 102.192 ms. Platform library loading has a 10.106 ms median; target
registration is 0.034 ms, host detection 0.023 ms, and LLJIT creation 0.120 ms.
Runtime owner creation is 10.469 ms, including child observer output. Dynamic
loading is the dominant normal owner cost; it must not be called LLVM compilation
or attributed to LLJIT construction. Native emission remains 36.884 ms at the
median and is still larger than normal owner setup.

The detailed observer cohort does not reproduce the earlier 188.504 ms or scored
207.220 ms spikes. The former is localized to the inclusive owner boundary in its
own traced predecessor cohort. Its internal cause and the scored spike's cause
remain unknown. No failed scored round is removed or superseded by diagnostics.

`otool -L` confirms that the provider depends on the installed monolithic
`/opt/homebrew/opt/llvm@18/lib/libLLVM.dylib`. Its resolved identity was captured
only after this diagnostic acquisition; this does not independently authenticate
that external dependency throughout earlier runs. Future scored acquisition must
bind external compiler-library identity before and after acquisition.

## Next design comparison

Compare the steady native-emission owner and the compiler-library loading boundary
separately. Constant slot offsets currently require scratch-register materialization
although target loads/stores can encode many of them directly. Target instruction
selection should fold encodable offsets, with precise unsigned ARM64 scaled-offset
and signed x86 displacement limits, a general large-offset form, and independent
boundary/state tests. Canonical roots, initialization bytes, phi staging, callbacks
and publication cannot change. This is a proposed next implementation; no gain
is assigned before equivalent application measurement.

For the loader boundary, compare a deliberately scoped AOT object-emission/loader
component against the present provider plus monolithic LLVM dependency. Moving the
same load before the measurement clock or caching it in another process would not
solve ordinary product startup. Static or dedicated linking requires explicit
registry ownership, failure, executable lifetime and platform qualification; it is
not selected by assumption. LLJIT creation itself is too small in these observations
to explain the normal gap.
