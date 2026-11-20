# macOS ARM64 Candidate Installation

The local `v1.0.0-rc.1` archive is a release candidate. The macOS ARM64 GA
asset and supported platform matrix have not been finalized. Use an archive
that was built and verified for the host; retain its published checksum when
one is available.

Extract each candidate into its own directory. The archive contains a
`vj-v1.0.0-rc.1-macos-aarch64` directory with the executable and its runtime
files. For example, from the directory containing the verified archive:

```sh
mkdir -p "$HOME/.local/share/vj/releases/candidate-a"
tar -xzf vj-v1.0.0-rc.1-macos-aarch64.tar.gz \
  -C "$HOME/.local/share/vj/releases/candidate-a"
ln -s "$HOME/.local/share/vj/releases/candidate-a/vj-v1.0.0-rc.1-macos-aarch64" \
  "$HOME/.local/share/vj/current"
"$HOME/.local/share/vj/current/bin/vj" --version
```

To upgrade, place the replacement archive in the current directory, extract it
into `releases/candidate-b`, check its executable, and update `current`:

```sh
mkdir -p "$HOME/.local/share/vj/releases/candidate-b"
tar -xzf vj-v1.0.0-rc.1-macos-aarch64.tar.gz \
  -C "$HOME/.local/share/vj/releases/candidate-b"
"$HOME/.local/share/vj/releases/candidate-b/vj-v1.0.0-rc.1-macos-aarch64/bin/vj" --version
ln -sfn "$HOME/.local/share/vj/releases/candidate-b/vj-v1.0.0-rc.1-macos-aarch64" \
  "$HOME/.local/share/vj/current"
"$HOME/.local/share/vj/current/bin/vj" --version
```

Keep the previous directory until the replacement is validated. To roll back:

```sh
ln -sfn "$HOME/.local/share/vj/releases/candidate-a/vj-v1.0.0-rc.1-macos-aarch64" \
  "$HOME/.local/share/vj/current"
"$HOME/.local/share/vj/current/bin/vj" --version
```

Applications and data outside the installation directory are not moved by
these steps.

The local archive is not a signed and notarized production release. Other
targets require their own native validation, and an installed archive does
not establish full language or package support. For project issues, use the
[VJ repository issue tracker](https://github.com/vjlanguage/vj-v2/issues) and
include the version, target, command, and diagnostic without credentials.
