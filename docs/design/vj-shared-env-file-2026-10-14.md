# Shared environment files

Date: 2026-10-14. Status: implemented and verified on the recorded macOS hosts.

Use one UTF-8 `.env` file for Python tools, C++ hosts, Node.js launchers and VJ
applications. Existing process variables, including empty values, take priority.
The last declaration of a key in a file wins. Parsing completes before values
are installed. Configuration loading happens once before threads/application
effects; it does not become a per-request host effect or a runtime selector.

The shared format follows the portable part of the
[Node.js dotenv specification](https://nodejs.org/api/environment_variables.html):
ASCII identifier keys, `KEY=value`, optional `export`, blank lines, comments,
single/double quoted values, quoted multiline text, and literal values without
shell evaluation or variable expansion. Unquoted surrounding whitespace is
trimmed and `#` begins a comment; quoted spaces/hash/equal signs are retained.
Double-quoted `\\n` becomes a newline as in Node's parser. Other backslashes are
literal. Accept UTF-8 BOM and normalize CRLF. The C++ and Python portable loaders reject malformed key/assignment,
unterminated quote, non-comment trailing quoted text, NUL and invalid UTF-8.
The portable contract does not include backtick quotes or shell escapes. Node may accept additional syntax outside this portable contract; files intended for all hosts use only the shared format.

VJ run loads `.env` from the nearest entry package `vj.json` directory, or the
entry directory when no manifest exists. This also locates the same file when
running `.vjbuild/api`. Explicit `--env-file PATH` is required to exist; missing
automatic `.env` is allowed. `--no-env` supports hermetic deployment/testing.
Loading precedes tracing/runtime configuration and retains ordinary source and
artifact execution. Configuration values are never written into artifacts.

A reusable C++ header exposes the same loader to standalone hosts. Python tools
use a reusable loader and a launcher that passes the resulting process environment
to any executable. Node package launchers use the native `process.loadEnvFile`
before reading configuration. All languages keep their existing getenv APIs;
one shared fixture must prove matching values and override precedence.

Use safe `.env.example` templates; real `.env` files remain ignored. Do not copy
existing secret values into examples, logs, error messages or evidence. Syntax
errors include file/line context without the value. Missing explicit files and
read/install failures return a nonzero startup status. In-process loaders require
startup ownership; they are not thread-safe environment mutation APIs.

Acceptance covers cross-language fixture values, process precedence, malformed
input failure before an application marker, missing optional/required files,
source/artifact VJ reads, Python launcher status/signal behavior and Node package
entry integration. Recheck ordinary package/runtime gates because VJ startup
changes. This is configuration/bootstrap tooling for backend and automation
development, not another value model, scheduler or execution strategy.

Portable files use LF or CRLF; lone carriage returns are outside the shared format and rejected by the C++ and Python loaders. Python reads bytes before explicit decoding/normalization so universal-newline handling cannot change quoted values silently.

For empty values use `KEY=` or `KEY=""`. Whitespace-only bare assignments such as `KEY=   ` are outside the portable format and rejected by C++/Python: Node can consume the following line for that input. Quoted empty values avoid this native-parser ambiguity.

Use a literal space after the optional `export` directive; export followed by a tab is outside the portable subset. The ordinary identifier `export` can still be assigned with `export =value`. Node 20.12 or newer and Python 3.10 or newer are required for the provided tooling; current functional verification uses Node 24.14.1 and Python 3.13.13.

## Verification and scope

One shared non-secret fixture produces the same expected strings through Node,
Python, the C++ parser and ordinary VJ source/artifact startup. Process overrides
(including empty values), parse-before-install, BOM/CRLF, malformed files, missing
optional/required files, empty explicit paths, no-env operation, child exit seven
and POSIX SIGTERM behavior pass. Package launchers load the same defaults before
reading configuration. Real `.env` files were not inspected or copied into
evidence. Current C++/Python reviews have no findings after corrections; static
analyzers are unavailable. Windows execution/Unicode/signal acceptance is not
established. Node's parser accepts wider syntax outside the portable contract.

The user designated this as ancillary configuration convenience. It does not
change the main rooted-native/runtime objective or its correctness/performance
completion rules. Mainline work resumed with current native workload diagnostics
after these configuration checks and the complete scoped Blog GA passed.
