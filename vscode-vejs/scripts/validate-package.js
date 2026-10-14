const fs = require('fs');
const path = require('path');

function fail(message) {
    console.error(`[FAIL] ${message}`);
    process.exit(1);
}

function ok(message) {
    console.log(`[PASS] ${message}`);
}

const root = path.resolve(__dirname, '..');
const pkg = JSON.parse(fs.readFileSync(path.join(root, 'package.json'), 'utf8'));

if (pkg.name !== 'vejs-template') {
    fail('package name must stay vejs-template');
}
ok('package name stays vejs-template');

if (pkg.main !== './dist/extension.js') {
    fail('main entrypoint must point to dist/extension.js');
}
ok('main entrypoint points to dist/extension.js');

const languages = pkg.contributes && pkg.contributes.languages ? pkg.contributes.languages : [];
if (!languages.some((entry) => entry.id === 'vejs' && Array.isArray(entry.extensions) && entry.extensions.includes('.vejs') && entry.extensions.includes('.vjes'))) {
    fail('vejs language contribution must register the .vejs and .vjes extensions');
}
ok('vejs language contribution registers the .vejs and .vjes extensions');

if (!languages.some((entry) => entry.id === 'vejs' && entry.icon && entry.icon.light === './images/icon.svg' && entry.icon.dark === './images/icon.svg')) {
    fail('vejs language contribution must declare the shared file icon');
}
ok('vejs language contribution declares the shared file icon');

const grammars = pkg.contributes && pkg.contributes.grammars ? pkg.contributes.grammars : [];
if (!grammars.some((entry) => entry.language === 'vejs' && entry.path === './syntaxes/vejs.tmLanguage.json')) {
    fail('vejs grammar contribution must point at syntaxes/vejs.tmLanguage.json');
}
ok('vejs grammar contribution points at syntaxes/vejs.tmLanguage.json');

if (!Array.isArray(pkg.extensionDependencies) || !pkg.extensionDependencies.includes('vj-lang.vj-language')) {
    fail('vejs must keep the dependency on vj-lang.vj-language');
}
ok('vejs depends on vj-lang.vj-language');

for (const relativePath of [
    'README.md',
    'PUBLISHING.md',
    'docs/KNOWN_LIMITATIONS.md',
    'docs/TROUBLESHOOTING.md',
    'snippets/vejs.code-snippets',
    'syntaxes/vejs.tmLanguage.json',
    'language-configuration.json'
]) {
    const absolutePath = path.join(root, relativePath);
    if (!fs.existsSync(absolutePath)) {
        fail(`required shipped/support file missing: ${relativePath}`);
    }
    ok(`required shipped/support file present: ${relativePath}`);
}
