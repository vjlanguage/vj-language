# Third-Party Dependency Manifest

> **目的**: 追踪所有 VJ Language 外部依赖的版本、来源、许可证及迁移状态。
> **维护规则**: 每次引入/升级/移除依赖时必须更新此文件，并在对应 PR 中注明变更。
> **最后更新**: 2026-08-12
> **状态版本**: `stage-9c-yyjson-only` + Phase A submodule set (raylib/libuv/CAF)

---

## 字段说明

| 字段 | 含义 |
|------|------|
| **Name** | 库的官方名称 |
| **Role** | 在项目中的用途（一句话） |
| **Type** | `vendored-src`（源码拷贝到 repo）/ `system`（依赖系统安装）/ `zig-dep`（build.zig.zon）|
| **Location** | 在仓库中的路径 |
| **Version** | 当前使用版本（精确到 patch） |
| **Upstream URL** | 官方 repo 或下载来源 |
| **License** | SPDX 许可证标识符 |
| **Language** | 库本身的实现语言 |
| **Build Integration** | 如何接入 build.zig |
| **Migration Target** | C++20 迁移后替换为何物（`keep` = 保留 / `replace:XXX` = 替换 / `remove` = 移除） |
| **Migration Phase** | 计划在哪个迁移阶段处理 |
| **Status** | `active` / `under-review` / `deprecated` / `replaced` |
| **Notes** | 补丁、已知问题、特殊说明 |

## Submodule policy

上游源码型依赖统一以 Git submodule 管理，父仓库只提交 `.gitmodules` 和固定的 gitlink，不再把上游源码文件全量提交到 VJ 仓库。当前已转换的路径包括：`third_party/vendor/abseil`、`benchmark`、`CLI11`、`doctest`、`dotenv`、`fmt`、`spdlog`、`zlib`，以及 `src/vendor/cJSON`、`libsodium`、`mbedtls`、`mimalloc`、`uSockets`、`uWebSockets`、`utf8proc`、`yyjson`、`zstd`。

所有第三方源码均通过 `.gitmodules` 固定到 GitHub submodule。SQLite 使用 `vjlanguage/sqlite` 的 `vj-amalgamation-3.45.2` fork commit，bcrypt 使用 `vjlanguage/libbcrypt` fork，xxHash 使用 `Cyan4973/xxHash` 的 v0.8.2 tag；VJ 自有的 xxHash adapter 位于 `include/vj_xxhash.h` 和 `src/utils/vj_xxhash_impl.c`。cmark-gfm 的 CMake 生成头由 Zig 写入 build cache，不再提交为第三方文件。

---

## 当前依赖列表

### CURRENT-HOST-001 · raylib

| 字段 | 值 |
|------|----|
| **Name** | raylib |
| **Role** | Game host `HostWindow`/`HostGfx`/`HostInput`/`HostAudio` (HOST-001..004); Phase A primary host backend |
| **Type** | `vendored-src` (git submodule) |
| **Location** | `third_party/vendor/raylib/` |
| **Version** | submodule tip (`master`, shallow) |
| **Upstream URL** | https://github.com/raysan5/raylib |
| **License** | zlib |
| **Language** | C (+ Objective-C GLFW on macOS) |
| **Build Integration** | `build.zig` `addRaylibSources` → `libvj_raylib.a` + VM/host bridge `src/stdlib/host_raylib.cpp`; never Homebrew |
| **Migration Target** | `keep` |
| **Migration Phase** | Post Stage Five host productization |
| **Status** | `active` |
| **Notes** | Gate: `make check-vj-raylib-host`. Portable language release excludes `libvj_raylib.a` (HOST-005). Sibling Phase A libs: CURRENT-HOST-002 libuv, CURRENT-HOST-003 CAF. |

---

### CURRENT-HOST-002 · libuv

| 字段 | 值 |
|------|----|
| **Name** | libuv |
| **Role** | Async/event/IO bridge under `std.task` (`timer`, `poolResult`, TCP/UDP loopback probes) |
| **Type** | `vendored-src` (git submodule) |
| **Location** | `third_party/vendor/libuv/` |
| **Version** | 1.52.2-dev (submodule `1157b32`) |
| **Upstream URL** | https://github.com/libuv/libuv |
| **License** | MIT |
| **Language** | C |
| **Build Integration** | `build.zig` `addLibuvSources` / `addLibuvSubmodule` → `libvj_libuv.a` + bridge `src/stdlib/task_libuv.cpp`; never Homebrew |
| **Migration Target** | `keep` |
| **Migration Phase** | Post Stage Five concurrency / std.task productization |
| **Status** | `active` |
| **Notes** | Phase A–C evidence done: LIBUV-001 timer, LIBUV-002 poolResult, LIBUV-003 tcp/udp loopback. Gate: `make check-vj-libuv-task-bridge`. Full public socket API is out of this Phase A scope. Owner proposal: `docs/plan/vj-language-prop-2026-07-30-libuv-async-bridge.md`. |

---

### CURRENT-HOST-003 · CAF (actor-framework)

| 字段 | 值 |
|------|----|
| **Name** | CAF (C++ Actor Framework) |
| **Role** | Actor/messaging backend for `std.mailbox` (send / tryReceive / close) |
| **Type** | `vendored-src` (git submodule) |
| **Location** | `third_party/vendor/actor-framework/` |
| **Version** | 1.1.0 (submodule `0378ece`; cmake builds `libcaf_core.a`) |
| **Upstream URL** | https://github.com/actor-framework/actor-framework |
| **License** | BSD-3-Clause |
| **Language** | C++17+ |
| **Build Integration** | `scripts/build/tooling/build_vj_caf_core.sh` → `libcaf_core.a`; VJ bridge `src/stdlib/mailbox_bridge.cpp` + `stdlib/std/mailbox.vj`; never Homebrew |
| **Migration Target** | `keep` |
| **Migration Phase** | Post Stage Five concurrency / mailbox productization |
| **Status** | `active` |
| **Notes** | Phase A API shape + Phase B CAF-backed mailbox done (CAF-001 ping/pong). Gate: `make check-vj-caf-mailbox-api`. No new `actor`/`channel`/`async`/`await` syntax. Owner proposal: `docs/plan/vj-language-prop-2026-07-30-caf-actor-mailbox.md`. |

---

### CURRENT-001 · yyjson

| 字段 | 值 |
|------|----|
| **Name** | yyjson |
| **Role** | JSON 解析与序列化（VJ 语言运行时、stdlib JSON、Express typed metadata substrate） |
| **Type** | `vendored-src` |
| **Location** | `src/vendor/yyjson/` |
| **Version** | 0.12.0 |
| **Upstream URL** | https://github.com/ibireme/yyjson |
| **License** | MIT |
| **Language** | C |
| **Build Integration** | `build.zig` 直接编译 `src/vendor/yyjson/yyjson.c`，主程序、native runtime、相关测试统一链接该实现 |
| **Migration Target** | `keep` |
| **Migration Phase** | Phase 9C（Express 商业可交付化） |
| **Status** | `active` |
| **Notes** | 这是当前唯一被支持的 JSON substrate。项目自有源码不再接受 `cJSON` 或 `VJ_USE_YYJSON` 条件分叉。 |

---

### CURRENT-001B · modern-uuid

| 字段 | 值 |
|------|----|
| **Name** | modern-uuid |
| **Role** | NanoID、UUID v4 等 ID 生成（`std.crypto.nanoid()` / `std.crypto.uuid()`） |
| **Type** | `vendored-src` (git submodule) |
| **Location** | `third_party/vendor/modern-uuid/` |
| **Version** | 2.5 |
| **Upstream URL** | https://github.com/gershnik/modern-uuid |
| **License** | BSD-3-Clause |
| **Language** | C++20 + C |
| **Build Integration** | `build.zig` `addModernUuid()` 编译 vendor 源码 + `src/stdlib/modern_uuid_bridge.cpp`；native runtime 由 `native_codegen.cpp` 镜像 |
| **Migration Target** | `keep` |
| **Migration Phase** | Stage 11 / vjblog upload paths |
| **Status** | `active` |
| **Notes** | Git submodule。VJ 桥接层仅暴露 nanoid 与 UUID v4；`vj_random_uuid()` 亦改由 modern-uuid 实现。 |

---

### LEGACY-001 · cJSON

| 字段 | 值 |
|------|----|
| **Name** | cJSON |
| **Role** | 历史 JSON 依赖，仅保留为仓库遗留资产审计对象，不属于当前产品运行时 |
| **Type** | `vendored-src` |
| **Location** | `src/vendor/cJSON/` |
| **Version** | 1.7.19 |
| **Upstream URL** | https://github.com/DaveGamble/cJSON |
| **License** | MIT |
| **Language** | C |
| **Build Integration** | 不参与主程序、native runtime、stdlib JSON 或 Express 的当前构建图 |
| **Migration Target** | `remove` |
| **Migration Phase** | Post-Stage-9C cleanup |
| **Status** | `deprecated` |
| **Notes** | 保留原因仅限历史追溯/清理窗口。任何新的项目自有源码都不得依赖它。 |

---

### CURRENT-002 · Mongoose

| 字段 | 值 |
|------|----|
| **Name** | Mongoose |
| **Role** | 嵌入式 HTTP/WebSocket 服务器（stdlib `std.net`、`express` 模块的网络层） |
| **Type** | `vendored-src` |
| **Location** | `removed`（原路径：`src/vendor/mongoose/`） |
| **Version** | 7.20 |
| **Upstream URL** | https://github.com/cesanta/mongoose |
| **License** | GPL-2.0 (商用需授权) |
| **Language** | C |
| **Build Integration** | 已从 `build.zig` 移除（不再编译 `mongoose.c`） |
| **Migration Target** | `replace:vj-net-adapter`（已切换至 `libuv` + `uWebSockets`） |
| **Migration Phase** | Phase 9.2（Stdlib/第三方收口） |
| **Status** | `removed` |
| **Notes** | ✅ 已完成 GPL 依赖移除：VM 网络层不再依赖 Mongoose。当前 `std.net` 进入适配层过渡态，等待新后端接入。|

---

### CURRENT-003 · SQLite

| 字段 | 值 |
|------|----|
| **Name** | SQLite |
| **Role** | 关系型数据库引擎（stdlib `std.db` 模块） |
| **Type** | `vendored-src` |
| **Location** | `src/vendor/sqlite/` |
| **Version** | 3.45.2 |
| **Upstream URL** | https://www.sqlite.org/download.html |
| **License** | Public Domain |
| **Language** | C |
| **Build Integration** | 由 `build.zig` 编译 `sqlite3.c`（官方 amalgamation）|
| **Migration Target** | `keep` — SQLite 为 C 库，无需替换；C++ 封装层使用 RAII wrapper |
| **Migration Phase** | Phase 9（添加 RAII C++ wrapper，不替换底层） |
| **Status** | `active` |
| **Notes** | amalgamation 无外部依赖，升级只需替换单文件。当前版本 3.45.2 支持 JSON1/FTS5/WAL。|

---

### CURRENT-004 · linenoise (fork)

| 字段 | 值 |
|------|----|
| **Name** | linenoise (antirez/VJ fork) |
| **Role** | REPL 行编辑库（历史记录、Tab 补全、语法提示） |
| **Type** | `vendored-src` (fork, 已修改) |
| **Location** | `src/repl/linenoise.c`, `include/vj/linenoise.h` |
| **Version** | fork from antirez/linenoise (具体 commit 未记录) |
| **Upstream URL** | https://github.com/antirez/linenoise |
| **License** | BSD-2-Clause |
| **Language** | C |
| **Build Integration** | 作为 `src/repl/` 模块的一部分直接编译 |
| **Migration Target** | `replace:replxx` （C++，功能更完整，MIT 许可）或封装为 RAII wrapper 保留 |
| **Migration Phase** | Phase 6（Lexer/Parser 前端迁移时顺带处理 REPL 层） |
| **Status** | `active` |
| **Notes** | 与 antirez 原版有功能扩展（hints callback、ANSI 高亮）。迁移前需对比 diff 确认自定义逻辑。|

---

### CURRENT-005 · LLVM (optional)

| 字段 | 值 |
|------|----|
| **Name** | LLVM |
| **Role** | 原生代码后端（x86-64/ARM64 代码生成，可选特性） |
| **Type** | `system` (动态检测，非必须) |
| **Location** | 系统路径；`build.zig` 通过 `llvm-config` 动态探测 |
| **Version** | 系统安装版本（支持 14–18） |
| **Upstream URL** | https://llvm.org/ |
| **License** | Apache-2.0 with LLVM Exceptions |
| **Language** | C++ |
| **Build Integration** | `build.zig` 检测 `llvm-config` 可用性；用 `-DVJLANG_USE_LLVM=1` 启用 |
| **Migration Target** | `keep` — LLVM C API 与 C++20 兼容；C++ binding 层用 `std::unique_ptr` 管理 |
| **Migration Phase** | Phase 8（VM/Runtime 迁移时处理 LLVM binding 层） |
| **Status** | `active` |
| **Notes** | 编译期可选；CI matrix 需同时测试 with/without LLVM 两条路径 |

---

### CURRENT-006 · dotenv (Zig)

| 字段 | 值 |
|------|----|
| **Name** | dotenv |
| **Role** | 从 `.env` 文件加载环境变量（用于构建系统/工具链配置） |
| **Type** | `zig-dep` |
| **Location** | `build.zig.zon` `.dependencies.dotenv` |
| **Version** | 0.2.2 |
| **Upstream URL** | https://github.com/dying-will-bullet/dotenv |
| **License** | MIT |
| **Language** | Zig |
| **Build Integration** | `build.zig.zon` 自动管理；`zig build --fetch` 下载 |
| **Migration Target** | `keep` — Zig 依赖，不受 C++20 迁移影响 |
| **Migration Phase** | N/A |
| **Status** | `active` |
| **Notes** | 仅构建时使用，不进入运行时二进制 |

---

### CURRENT-008 · uSockets

| 字段 | 值 |
|------|----|
| **Name** | uSockets |
| **Role** | uWebSockets 运行时依赖（事件循环/Socket 基础层） |
| **Type** | `vendored-src` |
| **Location** | `src/vendor/uSockets/` |
| **Version** | 0.8.8 |
| **Upstream URL** | https://github.com/uNetworking/uSockets |
| **License** | Apache-2.0 |
| **Language** | C |
| **Build Integration** | `build.zig` 按平台编译 `src/*.c`（macOS: `-DLIBUS_USE_KQUEUE`，Linux: `-DLIBUS_USE_EPOLL`，统一 `-DLIBUS_NO_SSL`）并链接到 `net_backend` 静态库 |
| **Migration Target** | `keep` |
| **Migration Phase** | Phase 9.2 |
| **Status** | `active` |
| **Notes** | 与 uWebSockets 配套引入；提供 `us_internal_*` 与 loop/poll 所需符号。 |

---

### CURRENT-009 · uWebSockets

| 字段 | 值 |
|------|----|
| **Name** | uWebSockets |
| **Role** | WebSocket 服务端后端（`_net_ws_*` 事件与发送路径） |
| **Type** | `vendored-src` |
| **Location** | `src/vendor/uWebSockets/` |
| **Version** | 20.65.0 |
| **Upstream URL** | https://github.com/uNetworking/uWebSockets |
| **License** | Apache-2.0 |
| **Language** | C++ |
| **Build Integration** | header-only 集成，配合 uSockets 与 `net_backend_uws.cpp` 编译；构建参数含 `-DUWS_NO_ZLIB -DLIBUS_NO_SSL` |
| **Migration Target** | `keep` |
| **Migration Phase** | Phase 9.2 |
| **Status** | `active` |
| **Notes** | WS 适配实现位于 `src/vm/net_backend_uws.cpp`；`WebSocketBehavior` 采用逐字段赋值，避免 move-only 聚合初始化问题。 |

---

## 计划引入依赖（C++20 迁移目标）

### PLANNED-005 · cpp-httplib

| 字段 | 值 |
|------|----|  
| **Name** | cpp-httplib |
| **Role** | 嵌入式 HTTP/HTTPS 服务器与客户端（替代 Mongoose，消除 GPL-2.0 风险） |
| **Type** | `vendored-src`（header-only，单文件 `httplib.h`） |
| **Version** | 0.18.x (latest stable) |
| **Upstream URL** | https://github.com/yhirose/cpp-httplib |
| **License** | MIT |
| **Language** | C++11 |
| **Build Integration** | Zig 集成只需 `addIncludePath`，无需编译额外 .cpp 文件 |
| **Migration Target** | `add`（替换 CURRENT-002 Mongoose） |
| **Migration Phase** | Phase 8（VM/Runtime 迁移时同步替换） |
| **Status** | `planned` |
| **Notes** | 支持 HTTP/1.1、HTTPS（OpenSSL/MbedTLS 可选）、chunked、multipart、WebSocket。API 风格：`svr.Get("/path", handler)` + `svr.listen(host, port)`。TLS 需 `-DCPPHTTPLIB_OPENSSL_SUPPORT` 并链接 OpenSSL。|

---

### PLANNED-006 · uWebSockets

| 字段 | 值 |
|------|----|  
| **Name** | uWebSockets |
| **Role** | 高性能 WebSocket / HTTP 服务器（用于需要低延迟、高并发的场景，与 cpp-httplib 互补） |
| **Type** | `vendored-src`（header-only，依赖 uSockets 静态库） |
| **Version** | 20.x (latest stable) |
| **Upstream URL** | https://github.com/uNetworking/uWebSockets |
| **License** | Apache-2.0 |
| **Language** | C++20 |
| **Build Integration** | 需同时编译 uSockets（C 库，`libuSockets.a`），再 `addIncludePath` + `addObjectFile` 集成进 build.zig |
| **Migration Target** | `add`（高并发/WebSocket 场景补充，与 cpp-httplib 分工：cpp-httplib 用于 HTTP REST，uWebSockets 用于 WebSocket/SSE） |
| **Migration Phase** | Phase 8（与 cpp-httplib 同步 PoC，按实际需求选择部署） |
| **Status** | `planned` |
| **Notes** | 用 C++20 编写，与迁移目标一致。基于 libuv/epoll/kqueue，吞吐量是 Mongoose 10x+。依赖 uSockets（MIT）和 OpenSSL（可选 TLS）。Zig 集成需额外编译 uSockets 的 `src/*.c`，比 cpp-httplib 集成略复杂。Phase 8 PoC 同时验证两者，按性能需求决定最终采用范围。|

---

### PLANNED-001 · {fmt}

| 字段 | 值 |
|------|----|
| **Name** | {fmt} |
| **Role** | 格式化输出（替代 `printf`/`sprintf`，类型安全，编译期格式检查） |
| **Type** | `vendored-src`（目标：source-only header，或编译单文件） |
| **Version** | 11.x (latest stable) |
| **Upstream URL** | https://github.com/fmtlib/fmt |
| **License** | MIT |
| **Language** | C++11/20 |
| **Migration Target** | `add` |
| **Migration Phase** | Phase 2（PoC）→ Phase 3（全量替换） |
| **Status** | `planned` |
| **Notes** | C++20 `std::format` 是其子集，但 libstdc++/libc++ 实现成熟度不一。PoC 阶段验证 Zig build 集成可行性。|

---

### PLANNED-002 · spdlog

| 字段 | 值 |
|------|----|
| **Name** | spdlog |
| **Role** | 结构化日志（替代分散的 `fprintf(stderr, ...)` 调用，支持 sink、level、格式化） |
| **Type** | `vendored-src` |
| **Version** | 1.14.x (latest stable) |
| **Upstream URL** | https://github.com/gabime/spdlog |
| **License** | MIT |
| **Language** | C++11 |
| **Migration Target** | `add` |
| **Migration Phase** | Phase 2（PoC）→ Phase 3（全量替换） |
| **Status** | `planned` |
| **Notes** | 依赖 {fmt}（内置 bundled fmt 或用外部 fmt）。PoC 验证内置 fmt vs 外部 fmt 版本冲突。|

---

### PLANNED-003 · CLI11

| 字段 | 值 |
|------|----|
| **Name** | CLI11 |
| **Role** | 命令行参数解析（替代手写 `argv` 解析，支持子命令/help 自动生成） |
| **Type** | `vendored-src`（header-only，单文件 `CLI11.hpp`） |
| **Version** | 2.4.x (latest stable) |
| **Upstream URL** | https://github.com/CLIUtils/CLI11 |
| **License** | BSD-3-Clause |
| **Language** | C++11 |
| **Migration Target** | `add` |
| **Migration Phase** | Phase 2（PoC）→ Phase 3（全量替换） |
| **Status** | `planned` |
| **Notes** | Header-only，Zig 集成只需加 include path。Phase 2 验证与现有 main.c 参数接口的兼容性。|

---

### PLANNED-004 · nlohmann/json (评估中)

| 字段 | 值 |
|------|----|
| **Name** | nlohmann/json |
| **Role** | C++ JSON 库（历史评估项；当前产品线已统一为 yyjson substrate） |
| **Type** | `vendored-src`（header-only，单文件 `json.hpp`） |
| **Version** | 3.11.x (latest stable) |
| **Upstream URL** | https://github.com/nlohmann/json |
| **License** | MIT |
| **Language** | C++11/17/20 |
| **Migration Target** | `add`（仅当未来出现明确 yyjson 之外的新需求时再重审） |
| **Migration Phase** | Phase 9 |
| **Status** | `under-review` |
| **Notes** | 备选：simdjson（SIMD 加速，适合大文件解析）。Phase 2 PoC 根据性能需求决策。|

---

## 许可证合规摘要

| 库 | 许可证 | 闭源商用 | Copyleft 风险 | 备注 |
|----|--------|----------|---------------|------|
| yyjson | MIT | ✅ 允许 | 无 | 当前唯一产品级 JSON substrate |
| cJSON | MIT | ✅ 允许 | 无 | 仅历史遗留，非当前运行时依赖 |
| Mongoose | GPL-2.0 | ⚠️ 需授权 | **高** | ~~已决策替换为 cpp-httplib，Phase 8 移除~~ |
| cpp-httplib (计划) | MIT | ✅ 允许 | 无 | 替换 Mongoose，消除 GPL 风险 |
| uWebSockets (计划) | Apache-2.0 | ✅ 允许 | 无 | 高并发/WebSocket 场景，与 cpp-httplib 互补 |
| SQLite | Public Domain | ✅ 允许 | 无 | — |
| linenoise | BSD-2-Clause | ✅ 允许 | 无 | — |
| LLVM | Apache-2.0+LE | ✅ 允许 | 无 | — |
| dotenv | MIT | ✅ 允许 | 无 | — |
| {fmt} (计划) | MIT | ✅ 允许 | 无 | — |
| spdlog (计划) | MIT | ✅ 允许 | 无 | — |
| CLI11 (计划) | BSD-3-Clause | ✅ 允许 | 无 | — |
| nlohmann/json (计划) | MIT | ✅ 允许 | 无 | 历史评估项，当前未进入产品主线 |

> ✅ **RESOLVED**: Mongoose 已决策替换为 cpp-httplib (MIT)，Phase 8 实施。GPL-2.0 风险消除。

---

## 变更记录

| 日期 | 操作 | 库 | 操作人 | 关联 PR/Phase |
|------|------|----|--------|---------------|
| 2026-05-01 | `init` | 全部现有依赖 | — | Phase 0 baseline |
| 2026-05-01 | `deprecate` | Mongoose 7.20 | — | GPL-2.0 风险，决策替换为 cpp-httplib |
| 2026-05-01 | `plan-add` | cpp-httplib 0.18.x | — | Phase 8 替换 Mongoose，PLANNED-005 |
| 2026-05-01 | `plan-add` | uWebSockets 20.x | — | Phase 8 高并发/WebSocket 补充，PLANNED-006 |

---

## 维护 SOP

1. **引入新依赖**: 填写 `PLANNED-XXX` 条目 → PoC 验证 → 移至 `CURRENT-XXX`，更新状态为 `active`
2. **升级依赖**: 更新 Version 字段，在变更记录中加行，注明 changelog diff
3. **移除依赖**: 将 Status 改为 `replaced` 或 `removed`，填写替换原因
4. **许可证变更**: 立即更新许可证合规摘要，并通知 code owner
