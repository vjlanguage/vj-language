<div align="center">

# VJ Language

**Write it. Run it. Build it.**

A language distribution for running VJ programs and building standalone executables on Linux and macOS.

[Download v1.0.0-rc.2](https://github.com/vjlanguage/vj-language/releases/tag/v1.0.0-rc.2) · [Quick start](#quick-start) · [Release notes](https://github.com/vjlanguage/vj-language/releases/tag/v1.0.0-rc.2)

</div>

---

## Get VJ

Choose the archive that matches your machine. All packages in this release are built without the LLVM backend and support ahead-of-time (AOT) executables.

| Platform | Download | Requirements |
| :--- | :--- | :--- |
| Linux · x86-64 · glibc | [Download](https://github.com/vjlanguage/vj-language/releases/download/v1.0.0-rc.2/vj-v1.0.0-rc.2-linux-x86_64.tar.gz) | glibc 2.35+ |
| Linux · ARM64 · glibc | [Download](https://github.com/vjlanguage/vj-language/releases/download/v1.0.0-rc.2/vj-v1.0.0-rc.2-linux-aarch64.tar.gz) | glibc 2.35+ |
| Linux · x86-64 · musl | [Download](https://github.com/vjlanguage/vj-language/releases/download/v1.0.0-rc.2/vj-v1.0.0-rc.2-linux-musl-x86_64.tar.gz) | musl-based Linux |
| Linux · ARM64 · musl | [Download](https://github.com/vjlanguage/vj-language/releases/download/v1.0.0-rc.2/vj-v1.0.0-rc.2-linux-musl-aarch64.tar.gz) | musl-based Linux |
| macOS · Apple silicon | [Download](https://github.com/vjlanguage/vj-language/releases/download/v1.0.0-rc.2/vj-v1.0.0-rc.2-macos-aarch64.tar.gz) | macOS 13.3+ |

The [release page](https://github.com/vjlanguage/vj-language/releases/tag/v1.0.0-rc.2) also provides SHA-256 checksums and an SPDX software bill of materials for each platform.

## Quick start

Extract the archive you downloaded, then enter the extracted directory. For example, on Apple silicon:

```sh
tar -xzf vj-v1.0.0-rc.2-macos-aarch64.tar.gz
cd vj-v1.0.0-rc.2-macos-aarch64
./bin/vj --version
```

Keep the extracted directory together: `vj` uses the bundled runtime and standard library. Use the corresponding archive and directory name for your Linux platform.

Create a file named `hello.vj`:

```vj
import io from "std.io"

func main() -> int {
    io.print("Hello, VJ!")
    return 0
}
```

Run it directly:

```sh
./bin/vj run hello.vj
```

Build and run a standalone AOT executable:

```sh
./bin/vj build hello.vj --emit executable --aot -o hello
./hello
```

Explore the available commands with `./bin/vj --help` and inspect build capabilities with `./bin/vj build-info`.

## Verify your download

Download `SHA256SUMS` from the same release page and place it beside the five archives. Then run:

```sh
# macOS
shasum -a 256 -c SHA256SUMS

# Linux
sha256sum -c SHA256SUMS
```

If you downloaded only one archive, compare its SHA-256 digest with the matching line in `SHA256SUMS` instead.

## Release status

**v1.0.0-rc.2 is a release candidate.** Each archive was extracted and tested for source execution, checked artifacts, standalone executables, and AOT executables. Linux x86-64 tests ran under emulation. The macOS binaries are ad-hoc signed and have not been notarized.

---

<div align="center">

[Explore the release →](https://github.com/vjlanguage/vj-language/releases/tag/v1.0.0-rc.2)

</div>
