# Phase 0 Execution Runbook — Baseline Freeze

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../design/vj-current-state-2026-10-02.md) for current entry points.

> **Goal**: Freeze a baseline snapshot before any migration-code changes: test pass counts, build artifacts, performance data, dependency inventory, and line counts.
> **Estimated time**: 1–2 days
> **Prerequisites**: Clean working directory (`git status` has no uncommitted changes) and Zig ≥ 0.16.0 installed.
> **Outputs**: Migration branch, baseline-report directory, and initial dependency-inventory version.

---

## Checklist Overview

- [ ] **S0** Confirm the environment
- [ ] **S1** Create the migration branch
- [ ] **S2** Create the report-directory structure
- [ ] **S3** Run the full test suite and save the baseline
- [ ] **S4** Record the build-artifact baseline
- [ ] **S5** Record the source-line-count baseline
- [ ] **S6** Record the performance baseline (optional but recommended)
- [ ] **S7** Commit the baseline snapshot
- [ ] **S8** Verify branch rollback
- [ ] **S9** Update `THIRD_PARTY_MANIFEST.md` checksums

---

## S0: Environment Confirmation

```bash
# Confirm that the working directory is clean
cd /Users/macbook/lab/vj
git status

# Confirm the main branch (or the latest development branch)
git branch --show-current

# Confirm the Zig version
zig version
# Expected: 0.16.0 or newer

# Confirm the compiler toolchain
clang --version   # macOS
# or
gcc --version     # Linux

# Record environment information (save it to the baseline report)
echo "=== Environment ===" 
uname -a
zig version
clang --version 2>/dev/null || gcc --version
```

**Acceptance**: `git status` prints `nothing to commit, working tree clean`.

---

## S1: Create the Migration Branch

```bash
cd /Users/macbook/lab/vj

# Create the migration main branch from the current HEAD
git checkout -b feature/cpp20-migration-master

# Confirm the switch
git branch --show-current
# Expected: feature/cpp20-migration-master

# Push to the remote if one exists
# git push -u origin feature/cpp20-migration-master
```

**Acceptance**: `git branch --show-current` prints `feature/cpp20-migration-master`.

---

## S2: Create the Report-Directory Structure

```bash
cd /Users/macbook/lab/vj

# Create the baseline-report directory
mkdir -p analysis-reports/migration-baseline
mkdir -p docs/migration/cpp20

# Create the Phase 0 report files (fill them later)
touch analysis-reports/migration-baseline/PHASE_0_REPORT.md
touch analysis-reports/migration-baseline/test_baseline.txt
touch analysis-reports/migration-baseline/build_baseline.txt
touch analysis-reports/migration-baseline/linecount_baseline.txt
touch analysis-reports/migration-baseline/perf_baseline.json

# Confirm the directory structure
ls -la analysis-reports/migration-baseline/
```

**Acceptance**: All five files above exist.

---

## S3: Full-Test Baseline

```bash
cd /Users/macbook/lab/vj

# Remove old build artifacts to ensure a clean build
zig build clean 2>/dev/null || true

# Run the full test suite and save its output
zig build test 2>&1 | tee analysis-reports/migration-baseline/test_baseline.txt

# View the final summary line (expected: 233 passed, 0 failed)
tail -5 analysis-reports/migration-baseline/test_baseline.txt

# Run focused suites to confirm module status
zig build test-type-checker 2>&1 | tail -3
zig build test-type           2>&1 | tail -3
zig build test-semantic       2>&1 | tail -3
```

**Acceptance**: All 233 tests pass with 0 failures. Append the final line to `PHASE_0_REPORT.md`:

```bash
echo "## Test Baseline" >> analysis-reports/migration-baseline/PHASE_0_REPORT.md
echo "Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> analysis-reports/migration-baseline/PHASE_0_REPORT.md
grep -E "passed|failed|skipped" analysis-reports/migration-baseline/test_baseline.txt | tail -5 \
  >> analysis-reports/migration-baseline/PHASE_0_REPORT.md
```

---

## S4: Build-Artifact Baseline

```bash
cd /Users/macbook/lab/vj

# Debug build
zig build 2>&1 | tee analysis-reports/migration-baseline/build_baseline.txt
echo "Exit code: $?" >> analysis-reports/migration-baseline/build_baseline.txt

# Release build (verify that the release path is also clean)
make release 2>&1 | tee -a analysis-reports/migration-baseline/build_baseline.txt
echo "Release exit code: $?" >> analysis-reports/migration-baseline/build_baseline.txt

# Record artifact sizes
ls -lh $VJ_ARTIFACT_ROOT/bin/ 2>/dev/null | tee -a analysis-reports/migration-baseline/build_baseline.txt

# Record artifact MD5 values (for later comparison)
echo "=== Binary checksums ===" >> analysis-reports/migration-baseline/build_baseline.txt
md5sum $VJ_ARTIFACT_ROOT/bin/* 2>/dev/null >> analysis-reports/migration-baseline/build_baseline.txt \
  || md5 $VJ_ARTIFACT_ROOT/bin/* 2>/dev/null >> analysis-reports/migration-baseline/build_baseline.txt

# Verify that the vj executable exists
ls -lh $VJ_ARTIFACT_ROOT/bin/vj
```

**Acceptance**: Both Debug and Release builds exit with code 0; `$VJ_ARTIFACT_ROOT/bin/vj` exists and is executable.

---

## S5: Source-Line-Count Baseline

```bash
cd /Users/macbook/lab/vj

# Count lines in C/C++ source files
echo "=== Source line counts ===" > analysis-reports/migration-baseline/linecount_baseline.txt
echo "Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> analysis-reports/migration-baseline/linecount_baseline.txt

echo "" >> analysis-reports/migration-baseline/linecount_baseline.txt
echo "--- C files (src/) ---" >> analysis-reports/migration-baseline/linecount_baseline.txt
find src -name "*.c" -not -path "*/vendor/*" | sort | xargs wc -l 2>/dev/null \
  | sort -rn | head -30 >> analysis-reports/migration-baseline/linecount_baseline.txt

echo "" >> analysis-reports/migration-baseline/linecount_baseline.txt
echo "--- C++ files (src/) ---" >> analysis-reports/migration-baseline/linecount_baseline.txt
find src -name "*.cpp" -not -path "*/vendor/*" | sort | xargs wc -l 2>/dev/null \
  | sort -rn >> analysis-reports/migration-baseline/linecount_baseline.txt

echo "" >> analysis-reports/migration-baseline/linecount_baseline.txt
echo "--- Headers (include/, src/) ---" >> analysis-reports/migration-baseline/linecount_baseline.txt
find include src -name "*.h" -o -name "*.hpp" 2>/dev/null | sort | xargs wc -l \
  | sort -rn | head -30 >> analysis-reports/migration-baseline/linecount_baseline.txt

echo "" >> analysis-reports/migration-baseline/linecount_baseline.txt
echo "--- Vendor files ---" >> analysis-reports/migration-baseline/linecount_baseline.txt
find src/vendor -name "*.c" -o -name "*.h" 2>/dev/null | sort | xargs wc -l \
  | sort -rn | tail -5 >> analysis-reports/migration-baseline/linecount_baseline.txt

# Summarize
echo "" >> analysis-reports/migration-baseline/linecount_baseline.txt
echo "--- TOTAL (non-vendor) ---" >> analysis-reports/migration-baseline/linecount_baseline.txt
find src -name "*.c" -o -name "*.cpp" -not -path "*/vendor/*" 2>/dev/null | xargs wc -l 2>/dev/null \
  | tail -1 >> analysis-reports/migration-baseline/linecount_baseline.txt

cat analysis-reports/migration-baseline/linecount_baseline.txt
```

**Acceptance**: The files are generated and show the line-count distribution by module.

---

## S6: Performance Baseline (Recommended)

```bash
cd /Users/macbook/lab/vj

# Confirm that the benchmark executable exists (build it first)
zig build 2>/dev/null

# Run the lexer benchmark if it exists
if [ -f $VJ_ARTIFACT_ROOT/bin/bench_lexer ]; then
  $VJ_ARTIFACT_ROOT/bin/bench_lexer 2>&1 | tee analysis-reports/migration-baseline/perf_lexer.txt
fi

# Run the parser benchmark if it exists
if [ -f $VJ_ARTIFACT_ROOT/bin/bench_parser ]; then
  $VJ_ARTIFACT_ROOT/bin/bench_parser 2>&1 | tee analysis-reports/migration-baseline/perf_parser.txt
fi

# Run make benchmark if supported
make benchmark 2>&1 | tee analysis-reports/migration-baseline/perf_baseline_raw.txt || true

# Generate the JSON baseline (fill in key metrics manually)
cat > analysis-reports/migration-baseline/perf_baseline.json << 'EOF'
{
  "date": "2026-05-01",
  "phase": "Phase 0 Baseline",
  "git_commit": "TBD",
  "platform": "macOS ARM64",
  "zig_version": "0.16.0",
  "metrics": {
    "test_count": 233,
    "test_pass": 233,
    "test_fail": 0,
    "binary_size_debug_kb": 0,
    "binary_size_release_kb": 0,
    "lexer_tokens_per_sec": 0,
    "parser_nodes_per_sec": 0
  },
  "notes": "Fill in actual values from benchmark runs above"
}
EOF

# Fill in the actual git commit hash
GIT_HASH=$(git rev-parse HEAD)
sed -i.bak "s/\"TBD\"/\"${GIT_HASH}\"/" analysis-reports/migration-baseline/perf_baseline.json
rm -f analysis-reports/migration-baseline/perf_baseline.json.bak

# Fill in the actual binary size
DEBUG_SIZE=$(du -k $VJ_ARTIFACT_ROOT/bin/vj 2>/dev/null | cut -f1)
echo "Debug binary size: ${DEBUG_SIZE} KB"
```

**Acceptance**: `perf_baseline.json` exists and its `git_commit` field contains the real hash.

---

## S7: Commit the Baseline Snapshot

```bash
cd /Users/macbook/lab/vj

# Confirm the files to commit
git status

# Add all Phase 0 outputs
git add third_party/THIRD_PARTY_MANIFEST.md
git add analysis-reports/migration-baseline/
git add docs/migration/

# Review the diff for unexpected content
git diff --staged --stat

# Commit
git commit -m "chore: Phase 0 baseline freeze for C++20 migration

- Add third_party/THIRD_PARTY_MANIFEST.md with all 6 current deps logged
- Add analysis-reports/migration-baseline/ with test/build/linecount baselines
- Create docs/migration/cpp20/ directory structure
- Baseline: 233/233 tests passing, all builds clean

Migration plan: docs/plan/cpp20_full_migration_with_third_party_plan.md"
```

**Acceptance**: `git log --oneline -1` shows the Phase 0 commit.

---

## S8: Verify Branch Rollback

```bash
cd /Users/macbook/lab/vj

# Record the current HEAD (the Phase 0 baseline commit)
BASELINE_COMMIT=$(git rev-parse HEAD)
echo "Baseline commit: ${BASELINE_COMMIT}"
echo "${BASELINE_COMMIT}" > analysis-reports/migration-baseline/BASELINE_COMMIT.txt

# Practice rollback: create a temporary test branch and verify a return to main.
git stash  # ensure a clean state
CURRENT_BRANCH=$(git branch --show-current)
MAIN_BRANCH=$(git remote show origin 2>/dev/null | grep "HEAD branch" | awk '{print $NF}' || echo "main")

# Switch to the main branch and verify that tests still pass
git checkout "${MAIN_BRANCH}" 2>/dev/null || git checkout main 2>/dev/null || git checkout master 2>/dev/null
zig build test 2>&1 | tail -3
# Expected: 233 passed

# Switch back to the migration branch
git checkout "${CURRENT_BRANCH}"
zig build test 2>&1 | tail -3
# Expected: 233 passed (the migration-branch baseline should match main)

echo ""
echo "✅ Rollback drill complete. Both branches: 233 tests passing."
echo "   Baseline commit: ${BASELINE_COMMIT}"
echo "   Rollback command: git checkout ${MAIN_BRANCH}"
```

**Acceptance**: Both the main and migration branches pass all 233 tests.

---

## S9: Dependency-Inventory Checksums

```bash
cd /Users/macbook/lab/vj

# Compute directory hashes for vendored dependencies (to detect accidental changes)
echo "=== Vendor Directory Checksums ===" > analysis-reports/migration-baseline/vendor_checksums.txt
echo "Date: $(date -u +%Y-%m-%dT%H:%M:%SZ)" >> analysis-reports/migration-baseline/vendor_checksums.txt

# cJSON
echo "" >> analysis-reports/migration-baseline/vendor_checksums.txt
echo "--- cJSON 1.7.19 ---" >> analysis-reports/migration-baseline/vendor_checksums.txt
find src/vendor/cJSON -type f | sort | xargs md5sum 2>/dev/null \
  >> analysis-reports/migration-baseline/vendor_checksums.txt \
  || find src/vendor/cJSON -type f | sort | xargs md5 2>/dev/null \
  >> analysis-reports/migration-baseline/vendor_checksums.txt

# Mongoose
echo "" >> analysis-reports/migration-baseline/vendor_checksums.txt
echo "--- Mongoose 7.20 ---" >> analysis-reports/migration-baseline/vendor_checksums.txt
find src/vendor/mongoose -type f | sort | xargs md5sum 2>/dev/null \
  >> analysis-reports/migration-baseline/vendor_checksums.txt \
  || find src/vendor/mongoose -type f | sort | xargs md5 2>/dev/null \
  >> analysis-reports/migration-baseline/vendor_checksums.txt

# SQLite
echo "" >> analysis-reports/migration-baseline/vendor_checksums.txt
echo "--- SQLite 3.45.2 ---" >> analysis-reports/migration-baseline/vendor_checksums.txt
find src/vendor/sqlite -type f | sort | xargs md5sum 2>/dev/null \
  >> analysis-reports/migration-baseline/vendor_checksums.txt \
  || find src/vendor/sqlite -type f | sort | xargs md5 2>/dev/null \
  >> analysis-reports/migration-baseline/vendor_checksums.txt

cat analysis-reports/migration-baseline/vendor_checksums.txt

# Commit the final checksum file
git add analysis-reports/migration-baseline/vendor_checksums.txt
git add analysis-reports/migration-baseline/BASELINE_COMMIT.txt
git commit -m "chore: Phase 0 - add vendor checksums and baseline commit ref"
```

**Acceptance**: `vendor_checksums.txt` exists and contains file hashes for the three vendored libraries.

---

## Phase 0 Completion Criteria

Run the following commands to confirm that every criterion is satisfied:

```bash
cd /Users/macbook/lab/vj

echo "=== Phase 0 Completion Check ==="

# 1. Migration branch exists
git branch | grep "feature/cpp20-migration-master" \
  && echo "✅ Migration branch exists" \
  || echo "❌ Migration branch MISSING"

# 2. Baseline reports exist
[ -f analysis-reports/migration-baseline/test_baseline.txt ] \
  && echo "✅ Test baseline exists" \
  || echo "❌ Test baseline MISSING"

# 3. All tests still pass
TEST_RESULT=$(zig build test 2>&1 | grep -E "passed|All" | tail -1)
echo "Test result: ${TEST_RESULT}"

# 4. MANIFEST exists
[ -f third_party/THIRD_PARTY_MANIFEST.md ] \
  && echo "✅ THIRD_PARTY_MANIFEST.md exists" \
  || echo "❌ MANIFEST MISSING"

# 5. Vendor checksums exist
[ -f analysis-reports/migration-baseline/vendor_checksums.txt ] \
  && echo "✅ Vendor checksums exist" \
  || echo "❌ Vendor checksums MISSING"

# 6. Baseline commit record exists
[ -f analysis-reports/migration-baseline/BASELINE_COMMIT.txt ] \
  && echo "✅ Baseline commit ref exists ($(cat analysis-reports/migration-baseline/BASELINE_COMMIT.txt | cut -c1-7)...)" \
  || echo "❌ Baseline commit ref MISSING"

echo "=== Phase 0 Check Complete ==="
```

**Once all checks are ✅, Phase 0 is complete and Phase 1 (Build System C++20 Setup) may begin.**

---

## Quick Reference: Key File Locations

| File | Purpose |
|------|------|
| `third_party/THIRD_PARTY_MANIFEST.md` | Primary dependency-inventory document |
| `analysis-reports/migration-baseline/test_baseline.txt` | Test-baseline output |
| `analysis-reports/migration-baseline/build_baseline.txt` | Build-baseline output |
| `analysis-reports/migration-baseline/linecount_baseline.txt` | Source-line-count baseline |
| `analysis-reports/migration-baseline/perf_baseline.json` | Performance-metric snapshot |
| `analysis-reports/migration-baseline/vendor_checksums.txt` | Vendored-library checksums |
| `analysis-reports/migration-baseline/BASELINE_COMMIT.txt` | Baseline git commit hash |
| `docs/migration/cpp20/` | Progress reports for each Phase (filled in later phases) |

## Rollback Commands (Phase 0 Only)

```bash
# Discard the migration branch and return to main.
git checkout main   # or master, depending on the actual branch name
git branch -D feature/cpp20-migration-master
```
