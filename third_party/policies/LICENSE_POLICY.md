# VJ Third-Party License Policy

> **Created**: 2026-05-02  
> **Status**: Active  
> **Scope**: All third-party libraries vendored or linked into VJ language runtime, tools, and stdlib.

---

## 1. Allowed License Tiers

| Tier | Licenses | Usage |
|------|----------|-------|
| **Green** (preferred) | MIT, BSD-2, BSD-3, Apache-2.0, ISC, Unlicense, CC0 | No restrictions; use freely |
| **Yellow** (requires review) | LGPL-2.1, LGPL-3.0, MPL-2.0 | Allowed if dynamically linked OR isolation layer exists; document in manifest |
| **Red** (blocked) | GPL-2.0, GPL-3.0, AGPL, SSPL, BSL, proprietary | **Blocked by default** — requires explicit written approval and legal review |

---

## 2. Current Library Status

| Library | Version | License | Tier | Path |
|---------|---------|---------|------|------|
| fmt | 11.1.4 | MIT | 🟢 Green | `third_party/vendor/fmt/` |
| spdlog | 1.14.1 | MIT | 🟢 Green | `third_party/vendor/spdlog/` |
| CLI11 | 2.4.2 | BSD-3 | 🟢 Green | `third_party/vendor/CLI11/` |
| doctest | 2.4.11 | MIT | 🟢 Green | `third_party/vendor/doctest/` |
| Google Benchmark | 1.8.4 | Apache-2.0 | 🟢 Green | `third_party/vendor/benchmark/` |
| xxHash | 0.8.2 | BSD-2 | 🟢 Green | `third_party/vendor/xxhash/` GitHub submodule; VJ adapter in `include/vj_xxhash.h` |
| zstd | 1.5.7 | BSD-3 + GPLv2 dual | 🟢 Green | system (`/usr/local/opt/zstd` or `/opt/homebrew/opt/zstd`) |
| cJSON | 1.7.19 | MIT | 🟢 Green | `src/vendor/cJSON/` (legacy only; not part of current product runtime) |
| SQLite | 3.x | Public Domain | 🟢 Green | `src/vendor/sqlite/` |
| linenoise | — | BSD-2 | 🟢 Green | vendored |
| mimalloc | 2.x | MIT | 🟢 Green | `src/vendor/mimalloc/` |
| abseil | 20240116 | Apache-2.0 | 🟢 Green | `third_party/vendor/abseil/` |
| uWebSockets | latest | Apache-2.0 | 🟢 Green | `src/vendor/uWebSockets/` |
| yyjson | 0.12.0 | MIT | 🟢 Green | `src/vendor/yyjson/` |
| re2 | 2025-11-05 | BSD-3 | 🟢 Green | `src/vendor/re2/`（GitHub source vendored） |
| utf8proc | 2.11.3 | MIT | 🟢 Green | `src/vendor/utf8proc/`（GitHub source vendored） |
| libsodium | 1.0.22-RELEASE | ISC | 🟢 Green | `src/vendor/libsodium/`（GitHub source vendored） |
| modern-uuid | 2.5 | BSD-3 | 🟢 Green | `third_party/vendor/modern-uuid/`（git submodule） |

---

## 3. Approval Process for New Libraries

1. **Check license tier** — must be Green or Yellow with documented justification.
2. **Check CVE status** — run `scripts/quality/sca_scan.sh` and verify no critical CVEs.
3. **Add to manifest** — update `third_party/THIRD_PARTY_MANIFEST.md` with name, version, license, purpose, upgrade strategy.
4. **Update this policy table** — add row to Section 2.
5. **Code review gate** — PR must include SCA scan output.

---

## 4. GPL Contamination Prevention

- **Never** statically link GPL libraries into VJ runtime or tools.  
- zstd uses the **BSD-3 license** for its library (not GPLv2); the GPLv2 only applies to zstd CLI tools. Our usage (library API) is BSD-3.
- Mongoose was removed in 2026-01 specifically due to GPL-2.0 risk; the active network path is now owned by libuv/uWebSockets.
- If a Yellow-tier library is linked dynamically, document the isolation boundary in the manifest.

---

## 5. Upgrade Policy

| Tier | Upgrade cadence | SCA re-scan required |
|------|----------------|----------------------|
| Green | Monthly or on CVE advisory | Yes |
| Yellow | Quarterly + on CVE advisory | Yes, plus isolation review |
| Red | N/A (blocked) | N/A |

All version pins are tracked in `third_party/THIRD_PARTY_MANIFEST.md`.

---

## 6. Enforcement

- `scripts/quality/sca_scan.sh` runs on every CI push (lint job).
- Any GPL detection causes CI to **fail**.
- Any new dependency without a manifest entry causes CI to **warn**.
- License upgrade (e.g., library relicenses to GPL) triggers immediate Red review.

---

## 7. Contact

License policy questions → project maintainers. For legal review of Yellow/Red cases, escalate before merging.
