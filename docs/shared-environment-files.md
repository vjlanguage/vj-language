# Shared `.env` configuration

Python, C++ hosts, Node.js launchers and VJ applications can use one UTF-8 `.env`
file. Existing process variables override file values, including an explicitly
empty process value. Values remain strings; applications perform their own
validation. Files contain literal data, without shell execution or interpolation.

For VJ Blog:

```sh
cd vjblog
cp .env.example .env
# Edit .env with the local artifact and data directories.
npm run build:api
npm run migrate
npm start
```

The Node package scripts and the Vite/same-origin client launchers load `.env`
before selecting compiler, artifact, proxy, or client-server settings and pass
the resulting environment to VJ where applicable. Direct `vj run api.vj` also loads the entry
package's `.env`: it uses the nearest `vj.json` directory, or the entry directory
without a manifest. Checked artifacts under `.vjbuild` use the same package file.
Other commands load an explicit file only; `build --run` also loads defaults.

```sh
vj run --env-file /path/to/shared.env app.vj
vj run --no-env app.vj
```

Options go before the entry file. `VJ_ENV_FILE` selects an explicit file for VJ
and the Node package launchers. Missing automatic `.env` is allowed; missing
explicit files fail. `--no-env` disables VJ file loading, while inherited process
variables still apply. VJ applications keep using `std.env.get`.

Python tools can import `load_env` from `scripts/env/env_file.py` at startup.
For any language or executable, the shared launcher avoids repeated assignments:

```sh
python3 scripts/env/run.py --env-file vjblog/.env -- python3 app.py
python3 scripts/env/run.py --env-file vjblog/.env -- node app.mjs
python3 scripts/env/run.py --env-file vjblog/.env -- ./bin/cpp-service
python3 scripts/env/run.py --env-file vjblog/.env -- vj run app.vj
```

The launcher replaces its process, preserving the application's exit status and
signal ownership on POSIX. It uses `.env` in its working directory when no file
is specified. Python reads `os.environ`, Node reads `process.env`, and C++ reads
`std::getenv`. A standalone C++ host may call
`vj::runtime::load_env_file(path, required, error)` from
`vj/runtime/env_file.hpp` before starting threads (with the repository's
`include` and `engine/cpp/include` include paths).

Portable syntax uses ASCII identifier keys, optional `export`, comments, empty
values, single/double quoted values and quoted multiline text. The last file
assignment wins. Unquoted `#` begins a comment; quoted hash/equal signs and spaces
are literal. Double-quoted `\\n` becomes a newline. `${NAME}` is literal data.
Use this subset when sharing files; Node accepts additional dotenv syntax that
the portable C++/Python loaders intentionally reject. CRLF and UTF-8 BOM work.

Real `.env` files are ignored by Git. Commit templates with placeholders only.
The production template remains `vjblog/config/env.example`; the root package
`.env.example` is for local development. Vite client variables follow Vite's own
public `VITE_` convention; server secret configuration is not a client env file.

Portable files use LF or CRLF; lone carriage returns are outside the shared format and rejected by the C++ and Python loaders. Python reads bytes before explicit decoding/normalization so universal-newline handling cannot change quoted values silently.

For empty values use `KEY=` or `KEY=""`. Whitespace-only bare assignments such as `KEY=   ` are outside the portable format and rejected by C++/Python: Node can consume the following line for that input. Quoted empty values avoid this native-parser ambiguity.

Use a literal space after the optional `export` directive; export followed by a tab is outside the portable subset. The ordinary identifier `export` can still be assigned with `export =value`. Node 20.12 or newer and Python 3.10 or newer are required for the provided tooling; current functional verification uses Node 24.14.1 and Python 3.13.13.
