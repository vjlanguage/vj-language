<div align="center">

# VJ Language

**Write it. Run it. Build it.**

A language distribution for running VJ programs and building standalone executables on Linux and macOS.

[Download VJ](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3) · [Documentation](https://vjlanguage.github.io/vj-docs/) · [Quick start](#quick-start) · [Release notes](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3)

</div>

---

## Get VJ

Open the releases page and choose the v1.2.0-rc.3 release candidate, then download the archive that matches your machine. Every archive includes `bin/vjpm` for installing VJ packages. The compiler supports ahead-of-time (AOT) executables.

| Platform | Archive suffix | Requirements |
| :--- | :--- | :--- |
| Linux · x86-64 · glibc | [`linux-x86_64.tar.gz`](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3) | glibc 2.35+ |
| Linux · ARM64 · glibc | [`linux-aarch64.tar.gz`](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3) | glibc 2.35+ |
| Linux · x86-64 · musl | [`linux-musl-x86_64.tar.gz`](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3) | musl-based Linux |
| Linux · ARM64 · musl | [`linux-musl-aarch64.tar.gz`](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3) | musl-based Linux |
| macOS · Apple silicon | [`macos-aarch64.tar.gz`](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3) | macOS 13.3+ |

The [releases page](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3) provides SHA-256 checksums for the platform archives.

## Quick start

Extract the archive you downloaded, then enter the extracted directory. For example, on Apple silicon:

```sh
tar -xzf vj-v1.2.0-rc.3-macos-aarch64.tar.gz
cd vj-v1.2.0-rc.3-macos-aarch64
./bin/vj --version
./bin/vjpm --version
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

Continue with the [language guide and API reference](https://vjlanguage.github.io/vj-docs/), also available in [简体中文](https://vjlanguage.github.io/vj-docs/zh/).

AI agents can discover the Markdown documentation through [llms.txt](https://vjlanguage.github.io/vj-docs/llms.txt).

## VJ packages

Browse published packages at [packages.vjlang.com](https://packages.vjlang.com/). The [package guide](https://vjlanguage.github.io/vj-docs/guide/packages/) explains registry configuration, `vjpm install`, lockfiles, local paths, workspaces and publishing.

## Verify your download

Download `SHA256SUMS` from the same release page and place it beside all seven archives (five platform bundles, the documentation MCP package and the skills archive). Then run:

```sh
# macOS
shasum -a 256 -c SHA256SUMS

# Linux
sha256sum -c SHA256SUMS
```

If you downloaded only one archive, compare its SHA-256 digest with the matching line in `SHA256SUMS` instead.

## Release status

**v1.2.0-rc.3 is the latest release candidate.** [v1.1.0](https://github.com/vjlanguage/vj-language/releases/tag/v1.1.0) remains the stable release. All published archives pass release content and source-free packaging checks. The macOS binaries are ad-hoc signed and have not been notarized.

---

<div align="center">

[Explore the release →](https://github.com/vjlanguage/vj-language/releases/tag/v1.2.0-rc.3)

</div>
