#!/usr/bin/env node

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { spawn, spawnSync } = require('node:child_process');

const [codeArg, vsixArg, compilerArg, vjls, vjfmt] = process.argv.slice(2);
if (!codeArg || !vsixArg || !compilerArg) {
    throw new Error('usage: test_vscode_rust_release.js <code> <vsix> <extracted-rust-vj> [vjls [vjfmt]]');
}
const [code, vsix, compiler] = [codeArg, vsixArg, compilerArg].map(value => path.resolve(value));

const root = fs.realpathSync(fs.mkdtempSync(path.join(os.tmpdir(), 'vscode-vj-rust-')));
const userData = path.join(root, 'user');
const extensions = path.join(root, 'extensions');
const workspace = path.join(root, 'workspace');
const harness = path.join(root, 'harness');
const result = path.join(root, 'result.json');
const checkout = path.resolve(__dirname, '../../..');
if (fs.realpathSync(compiler).startsWith(fs.realpathSync(checkout) + path.sep)) {
    throw new Error('Extract the Rust release outside the checkout before running the editor smoke.');
}
for (const directory of [path.join(userData, 'User'), extensions, workspace, harness]) {
    fs.mkdirSync(directory, { recursive: true });
}
function writeJson(file, value) {
    fs.writeFileSync(file, JSON.stringify(value, null, 2));
}
const settings = { 'vj.compiler.path': compiler };
if (vjls) {
    settings['vj.languageServer.backend'] = 'native';
    settings['vj.vjlsPath'] = path.resolve(vjls);
}
if (vjfmt) settings['vj.format.vjfmtPath'] = path.resolve(vjfmt);
writeJson(path.join(userData, 'User', 'settings.json'), settings);
writeJson(path.join(workspace, 'vj.json'), {
    manifestVersion: 1, name: 'editor-smoke', version: '0.1.0', entry: 'main.vj', exports: { '.': 'main.vj' }
});
fs.writeFileSync(path.join(workspace, 'main.vj'), [
    'import strings from "std.string"',
    'func main() -> int {',
    'let count = strings.byteLen("vj")',
    'let result = count - 2',
    'return result',
    '}',
    ''
].join('\n'));
writeJson(path.join(harness, 'package.json'), {
    name: 'vj-rust-release-smoke', version: '0.0.1',
    engines: { vscode: '^1.75.0' }, main: './extension.js', activationEvents: ['*']
});

fs.writeFileSync(path.join(harness, 'extension.js'), String.raw`
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vscode = require('vscode');

async function waitFor(label, probe) {
    const deadline = Date.now() + 20000;
    do {
        const answer = await probe();
        if (answer) return answer;
        await new Promise(resolve => setTimeout(resolve, 100));
    } while (Date.now() < deadline);
    throw new Error('Timed out waiting for ' + label);
}

async function run() {
    const folder = vscode.workspace.workspaceFolders[0];
    const uri = vscode.Uri.joinPath(folder.uri, 'main.vj');
    const doc = await vscode.workspace.openTextDocument(uri);
    await vscode.window.showTextDocument(doc);
    const extension = vscode.extensions.getExtension('vj-lang.vj-language');
    assert.ok(extension, 'VSIX installed');
    await extension.activate();

    const positionAfter = text => {
        const offset = doc.getText().indexOf(text);
        assert.notEqual(offset, -1, text);
        return doc.positionAt(offset + text.length);
    };
    await waitFor('compiled stdlib module completion', async () => {
        const completion = await vscode.commands.executeCommand('vscode.executeCompletionItemProvider',
            uri, positionAfter('"std.str'));
        return completion?.items.some(item => (item.label.label || item.label) === 'std.string');
    });
    await waitFor('compiled stdlib member completion', async () => {
        const completion = await vscode.commands.executeCommand('vscode.executeCompletionItemProvider',
            uri, positionAfter('strings.'), '.');
        return completion?.items.some(item => (item.label.label || item.label) === 'byteLen');
    });
    const definitions = await vscode.commands.executeCommand('vscode.executeDefinitionProvider',
        uri, positionAfter('strings.byteL'));
    const definition = definitions?.[0];
    assert.ok(definition, 'byteLen definition');
    const target = definition.targetUri || definition.uri;
    assert.notEqual(target.fsPath, uri.fsPath);
    const checkout = fs.realpathSync(process.env.VJ_RUST_EDITOR_SMOKE_CHECKOUT);
    assert.ok(!fs.realpathSync(target.fsPath).startsWith(checkout + path.sep), 'definition outside checkout');
    const declaration = await vscode.workspace.openTextDocument(target);
    const range = definition.targetSelectionRange || definition.range;
    assert.match(declaration.lineAt(range.start.line).text, /func byteLen/);

    const formatting = await vscode.commands.executeCommand('vscode.executeFormatDocumentProvider',
        uri, { tabSize: 4, insertSpaces: true });
    assert.ok(formatting?.length, 'formatting provider produces edits');
    const edits = new vscode.WorkspaceEdit();
    edits.set(uri, formatting);
    assert.equal(await vscode.workspace.applyEdit(edits), true);
    assert.match(doc.getText(), /^    let count/m);
    assert.equal(await doc.save(), true);

    const taskResults = [];
    const taskTracker = vscode.tasks.onDidEndTaskProcess(event => taskResults.push(event));
    const execution = await vscode.commands.executeCommand('vj.runFile', uri);
    assert.ok(execution, 'run starts a process');
    const finished = await waitFor('Rust CLI exit', () => taskResults.find(event =>
        event.execution === execution || event.execution.task.definition.type === 'vj'));
    assert.equal(finished.exitCode, 0);
    taskTracker.dispose();

    const messages = [];
    const tracker = vscode.debug.registerDebugAdapterTrackerFactory('vj', {
        createDebugAdapterTracker() {
            return { onDidSendMessage: message => messages.push(message) };
        }
    });
    const breakpointLine = positionAfter('let result').line;
    const breakpoint = new vscode.SourceBreakpoint(new vscode.Location(uri, new vscode.Position(breakpointLine, 0)));
    vscode.debug.addBreakpoints([breakpoint]);
    const started = await vscode.debug.startDebugging(folder, {
        type: 'vj', request: 'launch', name: 'Rust VJ release', program: uri.fsPath,
        cwd: folder.uri.fsPath, stopOnEntry: true
    });
    assert.equal(started, true, JSON.stringify(messages.slice(-6)));
    const stopped = (reason, start = 0) => waitFor(reason, () => messages.slice(start).find(message =>
        message.type === 'event' && message.event === 'stopped' && message.body.reason === reason));
    await stopped('entry');
    const session = vscode.debug.activeDebugSession;
    assert.ok(session);
    const initial = await session.customRequest('stackTrace', { threadId: 1 });
    assert.equal(fs.realpathSync(initial.stackFrames[0].source.path), fs.realpathSync(uri.fsPath));

    const afterEntry = messages.length;
    await session.customRequest('continue', { threadId: 1 });
    await stopped('breakpoint', afterEntry);
    const stack = await session.customRequest('stackTrace', { threadId: 1 });
    assert.equal(stack.stackFrames[0].line, breakpointLine + 1);
    const scopes = await session.customRequest('scopes', { frameId: stack.stackFrames[0].id });
    const locals = scopes.scopes.find(scope => scope.name === 'Locals');
    assert.ok(locals, 'locals scope');
    const variables = await session.customRequest('variables', { variablesReference: locals.variablesReference });
    assert.equal(variables.variables.find(variable => variable.name === 'count')?.value, '2');

    const afterBreakpoint = messages.length;
    await session.customRequest('next', { threadId: 1 });
    await stopped('step', afterBreakpoint);
    const step = await session.customRequest('stackTrace', { threadId: 1 });
    assert.ok(step.stackFrames[0].line > breakpointLine + 1);
    await session.customRequest('continue', { threadId: 1 });
    await waitFor('terminated', () => messages.find(message => message.event === 'terminated'));
    tracker.dispose();
    return {
        compiler: vscode.workspace.getConfiguration('vj').get('compiler.path'),
        moduleCompletion: 'std.string', memberCompletion: 'byteLen', definition: target.fsPath,
        formatEdits: formatting.length, runExitCode: finished.exitCode,
        debug: ['entry', 'breakpoint', 'locals', 'step', 'terminated']
    };
}

exports.activate = async () => {
    const resultPath = process.env.VJ_RUST_EDITOR_SMOKE_RESULT;
    try {
        fs.writeFileSync(resultPath, JSON.stringify(await run(), null, 2));
    } catch (error) {
        fs.writeFileSync(resultPath, JSON.stringify({ error: String(error.stack || error) }, null, 2));
    }
    await vscode.commands.executeCommand('workbench.action.closeWindow');
};
`);

const args = ['--skip-welcome', '--disable-workspace-trust', '--user-data-dir', userData, '--extensions-dir', extensions];
if (process.platform === 'linux' && process.getuid() === 0) args.push('--no-sandbox');
const install = spawnSync(code, [...args, '--install-extension', vsix], { cwd: root, stdio: 'inherit' });
if (install.status !== 0) throw new Error('VSIX installation failed');
const editor = spawn(code, [...args, '--new-window', '--extensionDevelopmentPath', harness, workspace], {
    cwd: root,
    env: { ...process.env, VJ_RUST_EDITOR_SMOKE_RESULT: result, VJ_RUST_EDITOR_SMOKE_CHECKOUT: checkout },
    stdio: 'inherit'
});
console.log('Clean editor profile: ' + root);
const deadline = Date.now() + 90000;
const poll = setInterval(() => {
    if (fs.existsSync(result)) {
        clearInterval(poll);
        const report = JSON.parse(fs.readFileSync(result, 'utf8'));
        console.log(JSON.stringify(report, null, 2));
        editor.kill('SIGTERM');
        process.exit(report.error ? 1 : 0);
    }
    if (Date.now() > deadline) {
        clearInterval(poll);
        editor.kill('SIGTERM');
        console.error('No result from clean VS Code extension host');
        process.exit(1);
    }
}, 250);
editor.on('error', error => {
    clearInterval(poll);
    throw error;
});
