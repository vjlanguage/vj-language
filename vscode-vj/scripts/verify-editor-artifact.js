const crypto = require('crypto');
const fs = require('fs');
const os = require('os');
const path = require('path');
const cp = require('child_process');

const extensionRoot = path.resolve(__dirname, '..');
const packageJson = JSON.parse(fs.readFileSync(path.join(extensionRoot, 'package.json'), 'utf8'));
const sourceParser = path.join(extensionRoot, 'server', 'dist', 'parser.js');
const vsix = path.join(extensionRoot, `vj-language-${packageJson.version}.vsix`);

const installedRoots = [
    process.env.VJ_CURSOR_EXTENSION_DIR || path.join(os.homedir(), '.cursor', 'extensions', `vj-lang.vj-language-${packageJson.version}`),
    process.env.VJ_VSCODE_EXTENSION_DIR || path.join(os.homedir(), '.vscode', 'extensions', `vj-lang.vj-language-${packageJson.version}`),
];

function fail(message) {
    throw new Error(message);
}

function sha256(file) {
    return crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex');
}

if (!fs.existsSync(sourceParser)) fail(`compiled parser not found: ${sourceParser}`);
if (!fs.existsSync(vsix)) fail(`VSIX not found: ${vsix}`);

const archiveListing = cp.execFileSync('unzip', ['-l', vsix], { encoding: 'utf8' });
if (!archiveListing.includes('extension/server/dist/parser.js')) {
    fail('VSIX does not contain extension/server/dist/parser.js');
}

const sourceHash = sha256(sourceParser);
for (const root of installedRoots) {
    const parserPath = path.join(root, 'server', 'dist', 'parser.js');
    if (!fs.existsSync(parserPath)) fail(`installed parser not found: ${parserPath}`);
    if (sha256(parserPath) !== sourceHash) fail(`installed parser hash mismatch: ${parserPath}`);

    delete require.cache[require.resolve(parserPath)];
    const { VJParser } = require(parserPath);
    if (typeof VJParser !== 'function') fail(`installed parser does not export VJParser: ${parserPath}`);

    const result = new VJParser().parse(`
        import * as legacy from "module";
        activity consume(value: [int]) effect external;
        func release(input: string) -> string {
            consume() with [1, ...[2]];
            return input;
        }
    `);
    const errors = result.errors.filter(error => error.severity === 'error');
    const warnings = result.errors.filter(error => error.severity === 'warning');
    if (errors.length !== 0) fail(`installed parser smoke failed: ${parserPath}: ${JSON.stringify(errors)}`);
    if (!warnings.some(warning => warning.message.includes('Legacy wildcard import'))) {
        fail(`installed parser lost legacy import warning: ${parserPath}`);
    }
    console.log(`editor artifact: PASS ${parserPath}`);
}

console.log(`editor artifact: PASS ${path.basename(vsix)} (${sourceHash})`);
