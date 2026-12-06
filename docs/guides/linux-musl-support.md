# Linux musl support

VJ release artifacts include `linux-musl-x86_64` and `linux-musl-aarch64` targets. This support has two independently verified parts: the VJLang CLI runs on musl Linux, and that CLI can build native and AOT programs that run on the same musl target.

## Qualified environments

The table lists exact environments exercised for this support change. It does not imply that every release of the listed distribution, or every distribution using musl, has been tested.

| Distribution and version | Architecture | musl | Kernel used | Result |
| --- | --- | --- | --- | --- |
| Alpine Linux 3.18.12 | x86_64 | 1.2.4 | Linux 5.10.221 | CLI, source run, maintained module-import example, checked program, native executable, and AOT executable passed; `qemu64` and `x86_64-v2` CPU profiles passed. |
| Alpine Linux 3.18.12 | AArch64 | 1.2.4 | Linux 5.10.221 | CLI and the same representative program flows passed on a Cortex-A72 profile. |
| Alpine Linux 3.24.4 | x86_64 | 1.2.6 | LinuxKit container host | CLI and representative program flows passed. |
| Alpine Linux 3.25.0 | x86_64 | 1.2.6 | LinuxKit container host | CLI and representative program flows passed. |
| Alpine Linux 3.25.0 | AArch64 | 1.2.6 | LinuxKit container host | CLI and representative program flows passed. |
| OpenWrt 25.12.6 `armsr/armv8` (`aarch64_generic`) | AArch64 | 1.2.5 | LinuxKit 7.0.12 host kernel in a chroot | CLI and representative program flows passed in the OpenWrt userland. This did not boot or test the OpenWrt kernel. |

The release targets set Linux 5.10 as their kernel baseline. The oldest kernel actually exercised was 5.10.221; earlier 5.10 patch releases have not been tested. The oldest tested musl release is 1.2.4. The x86_64 artifact passed on the generic `qemu64` CPU profile, and the AArch64 artifact passed on Cortex-A72; other CPU models are not individually qualified here.

## Installation and runtime requirements

Download the archive matching both the release version and machine architecture, then extract it and add the extracted bundle's `bin` directory to `PATH`:

```sh
tar -xzf vj-<version>-linux-musl-<architecture>.tar.gz
export PATH="$PWD/vj-<version>-linux-musl-<architecture>/bin:$PATH"
vj --version
```

Use `x86_64` or `aarch64` for `<architecture>`. The archive is a portable tarball; it does not require a distribution-specific package manager. The host must provide the matching musl loader and libc:

- x86_64: `/lib/ld-musl-x86_64.so.1`
- AArch64: `/lib/ld-musl-aarch64.so.1`

The archive bundles its private LLD/LLVM runtime libraries and the C++ runtime libraries needed by the linker. `RUNTIME-DEPENDENCIES.txt` in each archive records the exact ELF dependency closure. Running the CLI and its bundled linker does not require a system Zig, LLVM installation, or system C++ compiler; release smoke tests also ran with an empty `PATH`.

The CLI can run VJ source, build checked programs, and emit native or AOT executables. These outputs were built and executed in matching musl environments on both architectures. For example:

```sh
vj run examples/tutorial/01HelloWorld.vj
vj build app.vj -o app
vj run app
vj build app.vj --emit executable -o app-native
./app-native
vj build app.vj --emit executable --aot -o app-aot
./app-aot
```

The runtime evidence covers these representative flows and the maintained `13BasicModuleImportSmoke.vj` example. It does not establish compatibility for every VJ package, external C library, or application workload.
