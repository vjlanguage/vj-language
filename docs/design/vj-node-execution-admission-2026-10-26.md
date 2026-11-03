# Node execution admission

The Linux x86 environment runs under Rosetta. A live kernel command line
contained `--no-opt -r /proc/.reset`, although the declared command contained
neither option. The preload removes its first three entries from
`process.execArgv`. The official executable hash, version and dependency ISA
therefore cannot establish ordinary Node execution.

## Boundary and invariants

An independent Python process must verify the actual kernel command line and executable
for the collector and each Node application. The parent owns the expected
executable and arguments. A collector has exactly one declared script argument;
normalizing that script's relative path is allowed. Application arguments must
match the parent's invocation exactly. Missing observations, extra arguments,
an executable device/inode mismatch, changing process start identity or nonempty
`NODE_OPTIONS` reject performance admission. Node's own `/proc` view is not the
authority: the translator reports a different executable to an external observer.
No flag is removed or overridden to bypass the environment.

Read the application identity after readiness and before timed load. Capture it
again immediately after timed load, outside the CPU interval. Failure follows the
existing server retirement path and cannot produce a scored report. This does
not change language semantics, compilation tiers, GC, cancellation or shutdown.

The guard has one shared owner in the measurement tooling. Both maintained
HTTP collectors use it before building packages or starting applications. Tests
cover concealed flags, script arguments, environment injection, executable
identity and unavailable observations; real probes must reject this environment.
These checks establish invocation fidelity, not native-hardware qualification.

## Evidence and migration

Keep sealed Blog acquisition bytes intact. Publish a separate supersession that
withdraws its 36 ordinary-Node acceptance decisions. Express raw responses and
percentile replay remain valid observations of the restricted environment; no
ordinary-Node performance score is published. Pure correctness results retain
their exact observed environment and do not qualify optimized Node behavior.

Use an isolated Linux x86 runtime that passes execution admission before new
comparisons. Changing the runtime requires fresh applicable correctness evidence;
ARM remains an independent target. Overall progress and ordinary-Node ratios
remain unknown until current evidence establishes them.

## Sources

- [Linux proc filesystem](https://www.kernel.org/doc/html/latest/filesystems/proc.html): kernel process arguments, environment, executable and process identity.
- [Node command-line configuration](https://nodejs.org/api/cli.html#node_optionsoptions): environment options can configure execution before the application.
- [Pinned Node V8 flags](https://raw.githubusercontent.com/nodejs/node/v24.22.1/deps/v8/src/flags/flag-definitions.h): `opt` aliases `turbofan`; the observed option disables TurboFan, not every compilation tier.
