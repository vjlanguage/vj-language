'use strict';

const { execFileSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const [packageRoot, repositoryRoot = path.resolve(__dirname, '../..')] = process.argv.slice(2);
if (!packageRoot) {
  throw new Error('usage: verify_iconv_lite_0_7_3_tables.cjs ICONV_LITE_PACKAGE_ROOT [REPOSITORY_ROOT]');
}

const temporaryRoot = fs.mkdtempSync(path.join(os.tmpdir(), 'vj-iconv-lite-0.7.3-'));
const tables = [
  ['generate_iconv_lite_sbcs.cjs', 'iconv_lite_0_7_3_sbcs.hpp'],
  ['generate_iconv_lite_eucjp_0212.cjs', 'iconv_lite_0_7_3_eucjp_0212.hpp'],
];

try {
  for (const [generatorName, tableName] of tables) {
    const generatedPath = path.join(temporaryRoot, tableName);
    execFileSync(process.execPath, [
      path.join(repositoryRoot, 'scripts/maintenance', generatorName),
      packageRoot,
      generatedPath,
    ], { stdio: 'pipe' });

    const checkedInPath = path.join(repositoryRoot, 'engine/cpp/include/vj', tableName);
    const generated = fs.readFileSync(generatedPath);
    const checkedIn = fs.readFileSync(checkedInPath);
    if (!generated.equals(checkedIn)) {
      throw new Error(`${tableName} differs from the pinned iconv-lite 0.7.3 output`);
    }
    process.stdout.write(`PASS ${tableName}: byte-for-byte match with iconv-lite 0.7.3\n`);
  }
} finally {
  fs.rmSync(temporaryRoot, { recursive: true, force: true });
}
