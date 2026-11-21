import { mkdir, readFile, readdir, rm, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { parse, postprocess, preprocess } from 'micromark';
import { decodeString } from 'micromark-util-decode-string';

async function main() {
  const [reportPath, markdownPath, ...args] = process.argv.slice(2);
  const outputDirectory = args[0] === '--preflight' ? undefined : args.shift();
  const [preflightOption, preflightPath, ...extra] = args;
  if (!reportPath || !markdownPath || extra.length ||
      (preflightOption !== undefined && (preflightOption !== '--preflight' || !preflightPath))) {
    throw new Error('Usage: node wxr-rewrite-markdown.mjs <transfer.json> <reviewed.md | source-directory output-directory> [--preflight preflight.json]');
  }

  const report = JSON.parse(await readFile(reportPath, 'utf8'));
  if (report.format !== 'vjblog-wxr-media-transfer' || report.version !== 1 || !Array.isArray(report.attachments)) {
    throw new Error('Expected a version 1 VJ Blog WXR media transfer report');
  }
  const urls = new Map();
  for (const attachment of report.attachments) {
    const { source_url: source, storage_path: destination, status } = attachment;
    const transferred = status === 'uploaded' || status === 'already_imported';
    const safePath = typeof destination === 'string' &&
      /^\/media\/(?:uploads|oss)\/[a-zA-Z0-9._/-]+$/.test(destination) &&
      !destination.split('/').some((segment) => segment === '.' || segment === '..');
    const target = transferred && safePath ? destination : null;
    if (typeof source !== 'string' || !source) continue;
    if (!urls.has(source)) urls.set(source, new Set());
    urls.get(source).add(target);
  }
  if (preflightPath) {
    const preflight = JSON.parse(await readFile(preflightPath, 'utf8'));
    if (preflight.format !== 'vjblog-wxr-preflight' || preflight.version !== 1 || !Array.isArray(preflight.attachments)) {
      throw new Error('Expected a version 1 VJ Blog WXR preflight report');
    }
    const transferred = new Set(report.attachments.map(({ source_id, source_url }) => JSON.stringify([source_id, source_url])));
    for (const { source_id, url } of preflight.attachments) {
      if (typeof url !== 'string' || !url || transferred.has(JSON.stringify([source_id, url]))) continue;
      if (!urls.has(url)) urls.set(url, new Set());
      urls.get(url).add(null);
    }
  }

  if (!outputDirectory) {
    process.stdout.write(rewrite(await readFile(markdownPath, 'utf8'), urls));
    return;
  }

  const entries = await readdir(markdownPath, { withFileTypes: true });
  const names = entries.filter((entry) => entry.isFile() && /^[1-9][0-9]*\.md$/.test(entry.name))
    .map((entry) => entry.name).sort();
  if (!names.length) throw new Error('No source-ID Markdown files found');
  const rewritten = new Map();
  const failures = [];
  for (const name of names) {
    try {
      rewritten.set(name, rewrite(await readFile(join(markdownPath, name), 'utf8'), urls));
    } catch (error) {
      failures.push(`${name}: ${error.message}`);
    }
  }
  if (failures.length) throw new Error(failures.join('\n'));

  await mkdir(outputDirectory);
  try {
    for (const [name, body] of rewritten) {
      await writeFile(join(outputDirectory, name), body, { flag: 'wx' });
    }
  } catch (error) {
    await rm(outputDirectory, { recursive: true });
    throw error;
  }
  console.log(`Prepared ${rewritten.size} Markdown files`);
}

function wordpressWidthSource(source) {
  if (!URL.canParse(source)) return undefined;
  const url = new URL(source);
  if (url.protocol !== 'https:' || !url.hostname.endsWith('.files.wordpress.com') ||
      url.username || url.password || url.port || url.hash ||
      !/^\?w=[1-9][0-9]*$/.test(url.search)) return undefined;
  return source.slice(0, source.indexOf('?'));
}

function rewrite(input, urls) {
  const bom = input.startsWith('\uFEFF') ? input[0] : '';
  const markdown = input.slice(bom.length);
  const events = postprocess(parse().document().write(preprocess()(markdown, undefined, true)));
  const edits = [];
  const unresolved = new Set();
  for (const [phase, token] of events) {
    if (phase !== 'enter' || !['resourceDestinationString', 'definitionDestinationString'].includes(token.type)) continue;
    const start = token.start.offset;
    const end = token.end.offset;
    const source = decodeString(markdown.slice(start, end));
    const targets = urls.get(source) ?? urls.get(wordpressWidthSource(source));
    if (!targets) continue;
    const [target] = targets;
    if (targets.size !== 1 || !target) {
      unresolved.add(source);
    } else {
      edits.push({ start, end, target });
    }
  }
  if (unresolved.size) throw new Error(`Resolve these attachment URLs before rewriting:\n${[...unresolved].join('\n')}`);

  let cursor = 0;
  const output = [bom];
  for (const { start, end, target } of edits) {
    output.push(markdown.slice(cursor, start), target);
    cursor = end;
  }
  output.push(markdown.slice(cursor));
  return output.join('');
}

main().catch((error) => {
  console.error(error.message);
  process.exitCode = 1;
});
