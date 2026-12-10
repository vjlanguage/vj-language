'use strict';

const fs = require('node:fs');
const path = require('node:path');

const [packageRoot, outputPath] = process.argv.slice(2);
if (!packageRoot || !outputPath) {
  throw new Error('usage: generate_iconv_lite_eucjp_0212.cjs ICONV_LITE_PACKAGE_ROOT OUTPUT_HEADER');
}

const resolvedPackageRoot = path.resolve(packageRoot);
const metadata = JSON.parse(fs.readFileSync(path.join(resolvedPackageRoot, 'package.json'), 'utf8'));
if (metadata.version !== '0.7.3') {
  throw new Error(`expected iconv-lite 0.7.3, received ${metadata.version}`);
}

const iconv = require(resolvedPackageRoot);
iconv.encodingExists('eucjp');
const bytes = [];
const entries = [];
for (let lead = 0xa1; lead <= 0xfe; lead++) {
  for (let trail = 0xa1; trail <= 0xfe; trail++) {
    const output = Buffer.from(iconv.decode(Buffer.from([0x8f, lead, trail]), 'eucjp'), 'utf8');
    entries.push({ offset: bytes.length, length: output.length });
    for (const byte of output) bytes.push(byte);
  }
}
if (entries.length !== 94 * 94) throw new Error(`expected 8,836 EUC-JP 0212 mappings, found ${entries.length}`);

const lines = [
  '#pragma once',
  '',
  '// EUC-JP 0212 decoding results from iconv-lite 0.7.3 encodings/tables/eucjp.json.',
  '#include <array>',
  '#include <cstdint>',
  '',
  'namespace vj::engine::cpp::iconv_lite_0_7_3 {',
  'struct EucJp0212Mapping { std::uint32_t offset; std::uint8_t length; };',
  'inline constexpr char eucJp0212Utf8[] =',
];
for (let start = 0; start < bytes.length; start += 24) {
  lines.push(`    "${bytes.slice(start, start + 24).map(byte => `\\x${byte.toString(16).padStart(2, '0')}`).join('')}"`);
}
lines.push(';', `inline constexpr std::array<EucJp0212Mapping, ${entries.length}> eucJp0212Mappings{{`);
for (let start = 0; start < entries.length; start += 8) {
  lines.push(`    ${entries.slice(start, start + 8).map(entry => `{${entry.offset}, ${entry.length}}`).join(', ')},`);
}
lines.push('}};', '} // namespace vj::engine::cpp::iconv_lite_0_7_3', '');
fs.writeFileSync(outputPath, lines.join('\n'));
console.log(`generated ${entries.length} EUC-JP 0212 mappings from iconv-lite ${metadata.version}`);
