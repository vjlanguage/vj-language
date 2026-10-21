# HTTP generation handoff acceptance ordering

The native ReleaseSafe product acquisition aborts at the handoff fixture's
assumption that receiving HTTP200 orders a posted callback after coordinator
closure. HostLoop actually executes posted callbacks before persistent completion
sources. Transport output drainage and service/source settlement therefore need
not have occurred when that callback reads the state. The native Fast acquisition
passes the same fixture; compiler speed is not an ordering contract.

The correction belongs to the fixture. Retain its continuous-loop work bridge and
register an owner-thread completion watcher after the client receives HTTP200.
That watcher requires non-Failed state and an unexpired steady deadline, waits
for exact Closed using its own one-shot wakeup, then unregisters before publishing
the replacement generation and starting its coordinator. The deadline is captured
by value. The client independently bounds readiness waiting, validates HTTP201,
and posts the new drain. Both coordinators must finish Closed, and the client
joins before loop/session destruction. There is no runtime hook, manual pumping,
sleep, or weaker state predicate. Sequential stop/restart loops were considered
but rejected because they would reduce the original continuous-loop coverage.

Acceptance requires fresh Fast and Safe product suites with this fixture, followed
by unchanged build-invalidation and application gates. This scheduling correction
does not attribute or close the historical reset-acknowledgement failure.
