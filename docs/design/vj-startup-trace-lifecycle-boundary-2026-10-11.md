# Startup Trace Lifecycle Boundary

The component product runner previously wrapped the complete scheduler drive in
`cpp.component-scheduler-drive`. For a standalone HTTP server, that call remains
active while the event loop waits for requests and shutdown. Its duration was
therefore lifecycle time, not startup time, and could not be used for startup
attribution.

The runner now records that phase only for short-lived products. Standalone
services still emit the explicit `startup.begin`, `vm.execute.begin`,
`listener.ready`, `vm.execute.end`, and `startup.end` events, while their
long-lived execution is excluded from startup phase duration. This preserves the
ordinary server path and corrects the evidence boundary without changing
scheduling or shutdown behavior.

The startup trace verifier and the VJ Blog async source/program lifecycle gate
pass after this change. Startup phase durations must still be treated as
implementation evidence until a fixed, equivalent workload establishes the
formal performance baseline.
