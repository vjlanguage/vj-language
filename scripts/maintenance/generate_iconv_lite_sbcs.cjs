'use strict';

const fs = require('node:fs');
const path = require('node:path');

const [packageRoot, outputPath] = process.argv.slice(2);
if (!packageRoot || !outputPath) {
  throw new Error('usage: generate_iconv_lite_sbcs.cjs ICONV_LITE_PACKAGE_ROOT OUTPUT_HEADER');
}

const resolvedPackageRoot = path.resolve(packageRoot);
const metadata = JSON.parse(fs.readFileSync(path.join(resolvedPackageRoot, 'package.json'), 'utf8'));
if (metadata.version !== '0.7.3') {
  throw new Error(`expected iconv-lite 0.7.3, received ${metadata.version}`);
}

const iconv = require(resolvedPackageRoot);
iconv.encodingExists('utf8');
const encodings = iconv.encodings;

function canonicalize(encoding) {
  return String(encoding).toLowerCase().replace(/:\d{4}$|[^0-9a-z]/g, '');
}

function resolveSingleByte(name) {
  let encoding = canonicalize(name);
  const seen = new Set();
  while (!seen.has(encoding)) {
    seen.add(encoding);
    const definition = encodings[encoding];
    if (typeof definition === 'string') {
      encoding = canonicalize(definition);
      continue;
    }
    if (definition && typeof definition === 'object' && definition.type === '_sbcs' &&
        typeof definition.chars === 'string' &&
        (definition.chars.length === 128 || definition.chars.length === 256)) {
      return { key: encoding, chars: definition.chars };
    }
    if (definition && typeof definition === 'object' && typeof definition.type === 'string') {
      encoding = canonicalize(definition.type);
      continue;
    }
    return null;
  }
  return null;
}

const codecByKey = new Map();
const aliasesByKey = new Map();
for (const name of Object.keys(encodings)) {
  const resolved = resolveSingleByte(name);
  if (!resolved) continue;
  const existing = codecByKey.get(resolved.key);
  if (existing && existing.chars !== resolved.chars) {
    throw new Error(`conflicting iconv-lite table for ${resolved.key}`);
  }
  codecByKey.set(resolved.key, resolved);
  const normalizedName = canonicalize(name);
  const aliases = aliasesByKey.get(resolved.key) || new Set();
  aliases.add(normalizedName);
  aliasesByKey.set(resolved.key, aliases);
}

const codecs = [...codecByKey.values()].sort((a, b) => a.key.localeCompare(b.key));
if (codecs.length !== 81) {
  throw new Error(`expected 81 iconv-lite SBCS codecs, found ${codecs.length}`);
}
const codecIndex = new Map(codecs.map((codec, index) => [codec.key, index]));
const aliases = [];
for (const [key, names] of aliasesByKey) {
  for (const name of names) aliases.push({ name, codec: codecIndex.get(key) });
}
aliases.sort((a, b) => a.name.localeCompare(b.name));
for (let index = 1; index < aliases.length; index++) {
  if (aliases[index - 1].name === aliases[index].name &&
      aliases[index - 1].codec !== aliases[index].codec) {
    throw new Error(`conflicting iconv-lite SBCS alias ${aliases[index].name}`);
  }
}
const uniqueAliases = aliases.filter((alias, index) => index === 0 || alias.name !== aliases[index - 1].name);

function tableValues(chars) {
  const values = [];
  if (chars.length === 128) {
    for (let codeUnit = 0; codeUnit < 128; codeUnit++) values.push(codeUnit);
    for (let index = 0; index < chars.length; index++) values.push(chars.charCodeAt(index));
  } else {
    for (let index = 0; index < chars.length; index++) values.push(chars.charCodeAt(index));
  }
  return values;
}

const lines = [
  '#pragma once',
  '',
  '// Character maps and aliases from iconv-lite 0.7.3 encodings/sbcs-data.js and sbcs-data-generated.js.',
  '#include <array>',
  '#include <cstdint>',
  '#include <string_view>',
  '',
  'namespace vj::engine::cpp::iconv_lite_0_7_3 {',
  'struct SbcsCodec { std::array<char16_t, 256> chars; std::uint16_t sourceLength; };',
  'struct SbcsAlias { std::string_view name; std::uint8_t codecIndex; };',
  `inline constexpr std::array<SbcsCodec, ${codecs.length}> codecs{{`,
];
for (const codec of codecs) {
  const values = tableValues(codec.chars);
  lines.push('    SbcsCodec{{');
  for (let index = 0; index < values.length; index += 8) {
    lines.push(`        ${values.slice(index, index + 8).map(value => `0x${value.toString(16).padStart(4, '0')}`).join(', ')},`);
  }
  lines.push(`    }, ${codec.chars.length}},`);
}
lines.push('}};', `inline constexpr std::array<SbcsAlias, ${uniqueAliases.length}> aliases{{`);
for (const alias of uniqueAliases) {
  lines.push(`    SbcsAlias{"${alias.name}", ${alias.codec}},`);
}
lines.push('}};', '} // namespace vj::engine::cpp::iconv_lite_0_7_3', '');
fs.writeFileSync(outputPath, lines.join('\n'));
console.log(`generated ${codecs.length} SBCS codecs and ${uniqueAliases.length} aliases from iconv-lite ${metadata.version}`);
