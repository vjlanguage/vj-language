#!/usr/bin/env bash
# VJLANG-STDLIB-LAYER-003.3: Prove SQLite is the only in-tree L3 backend and
# that a fictional out-of-tree driver can satisfy the SPI.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$ROOT"

FAIL=0
fail() { echo "FAIL: $1"; FAIL=1; }

echo "=== check_vj_database_spi_fixture.sh ==="

# 1. SQLite-only inventory assertions
echo "[1] Running database driver inventory check..."
python3 scripts/checks/language/check_vj_database_driver_inventory.py || fail "driver inventory check failed"

# 2. vj_db_init only calls vj_db_sqlite_register
echo "[2] Checking vj_db_init registers only SQLite..."
if ! grep -q 'vj_db_sqlite_register' src/stdlib/db.cpp; then
    fail "db.cpp does not call vj_db_sqlite_register in vj_db_init"
fi
if grep -q 'vj_db_postgres_register\|vj_db_mysql_register' src/stdlib/db.cpp; then
    fail "db.cpp registers a non-SQLite driver in-tree"
fi

# 3. No PG/MySQL driver .cpp under src/stdlib/
echo "[3] Checking no PG/MySQL driver in src/stdlib/..."
if ls src/stdlib/db_postgres*.cpp src/stdlib/db_mysql*.cpp 2>/dev/null | grep -q .; then
    fail "found PG/MySQL driver source in src/stdlib/"
fi

# 4. No libpq/mysqlclient references in src/stdlib/
echo "[4] Checking no libpq/mysqlclient in src/stdlib/..."
if grep -rq 'libpq\|mysqlclient\|PQconnectdb\|mysql_real_connect' src/stdlib/; then
    fail "found libpq or mysqlclient references in src/stdlib/"
fi

# 5. Fictional driver lives under tests/ only
echo "[5] Checking fictional driver is test-only..."
if grep -rq 'fictional' src/stdlib/ stdlib/; then
    fail "found 'fictional' driver reference in stdlib or src/stdlib"
fi
if ! test -f tests/stdlib/test_db_spi_fixture.cpp; then
    fail "missing test_db_spi_fixture.cpp"
fi

# 6. Build and run the SPI fixture test
echo "[6] Building and running SPI fixture test..."
"$ROOT/scripts/maintenance/vj_build.sh" test-db-spi-fixture || fail "SPI fixture test build/run failed"

# 7. Build and run existing DB tests
echo "[7] Verifying existing DB tests still pass..."
"$ROOT/scripts/maintenance/vj_build.sh" test-db || fail "existing DB tests failed"

echo ""
if [ "$FAIL" -eq 0 ]; then
    echo "PASS: SQLite-only L3 verified; fictional SPI fixture passed"
    echo "PASS: No PG/MySQL driver in src/stdlib; fictional driver in tests/ only"
else
    echo "FAILED: one or more checks above failed"
    exit 1
fi
