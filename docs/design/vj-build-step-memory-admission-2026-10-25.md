# Build-step memory admission

The build graph assigns Zig `max_rss` claims to the CLI, checked runner,
component product test, and native cursor test in `build/runtime.zig`. Their
current claims are 4 GiB, 4 GiB, 6 GiB, and 4 GiB respectively. These values
configure build-step admission; they are not runtime memory limits.

The recorded October OOM investigation and measured peaks are historical; its
raw logs are not retained with this note. Use the current build graph for step
ownership and [CI configuration](../../.github/workflows/ci.yml) for the Zig
version.
