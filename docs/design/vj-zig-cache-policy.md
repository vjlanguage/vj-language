# Zig build cache policy

Ordinary builds use `scripts/maintenance/vj_build.sh`. The entrypoint resolves
separate local and global cache roots from the complete target and build
configuration identity. Matching builds reuse their caches; x86 and ARM, and
different OS/ABI or configurations, must not share generated cache entries.

The guarded build enables persistent caching and automatic maintenance by
default. For each architecture, local and global managed target roots are
counted together: the soft limit is 4 GiB and the hard limit is 6 GiB.
Maintenance removes least-recently-used idle identities above the soft limit.
After the build process exits and its cache locks are released, an oversized
current identity may also be removed if the hard limit remains exceeded. A
subsequent build of an evicted identity will be cold. Builds are refused if
the pre-build hard limit cannot be safely reclaimed.

These thresholds are maintenance boundaries, not filesystem quotas: a running
build can temporarily exceed them. Locked and unclassified roots are retained;
an unreclaimable excess can remain after a build, with a warning. The build
guard separately checks free disk space. Experimental roots, artifacts, logs,
evidence, unrelated Zig caches, and processes that bypass the guarded entrypoint
are not automatically bounded by this policy. Owners must budget and retire
experiments separately.

The defaults can be overridden with `VJ_ZIG_CACHE_ARCH_SOFT_LIMIT_KB` and
`VJ_ZIG_CACHE_ARCH_HARD_LIMIT_KB`. Set `VJ_ZIG_CACHE_MODE=ephemeral` for a
disposable build when warm-cache reuse is not wanted. `VJ_BUILD_AUTO_PRUNE=0`
disables automatic maintenance. The guarded entrypoint reads these four settings
from the repository `.env`; existing process environment values take precedence.
Other `.env` settings are not automatically passed to the build. Inspect the managed target caches without
deleting them using:

```sh
python3 scripts/maintenance/vj_zig_cache.py prune --phase maintenance --check-only
```
