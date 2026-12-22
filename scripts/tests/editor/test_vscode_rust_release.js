#!/usr/bin/env node

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { spawn, spawnSync } = require('node:child_process');

const argsFromCli = process.argv.slice(2);
const advancedDebug = argsFromCli.includes('--advanced-debug');
const [codeArg, vsixArg, compilerArg, vjls, vjfmt] = argsFromCli.filter(value => value !== '--advanced-debug');
if (!codeArg || !vsixArg || !compilerArg) {
    throw new Error('usage: test_vscode_rust_release.js <code> <vsix> <extracted-rust-vj> [vjls [vjfmt]] [--advanced-debug]');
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
const { spawn } = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const vscode = require('vscode');
const messages = [];
const debugSessions = new Map();

async function waitFor(label, probe) {
    const deadline = Date.now() + 20000;
    do {
        const answer = await probe();
        if (answer) return answer;
        await new Promise(resolve => setTimeout(resolve, 100));
    } while (Date.now() < deadline);
    throw new Error('Timed out waiting for ' + label);
}

async function local(session, name) {
    const trace = await session.customRequest('stackTrace', { threadId: 1 });
    const frame = trace.stackFrames.find(item => item.name === 'main');
    assert.ok(frame, 'main frame');
    const scopes = await session.customRequest('scopes', { frameId: frame.id });
    const scope = scopes.scopes.find(item => item.name === 'Locals');
    assert.ok(scope);
    const result = await session.customRequest('variables', { variablesReference: scope.variablesReference });
    return { frame, value: result.variables.find(item => item.name === name)?.value };
}

async function checkAdvancedDebug(folder, compiler, messages) {
    const launch = vscode.Uri.joinPath(folder.uri, 'conditional.vj');
    fs.writeFileSync(launch.fsPath, [
        'import { args } from "std.processArgs"',
        'import { print } from "std.io"',
        'func main() -> int {',
        '    let input = args()',
        '    mut count = 0',
        '    while count < 5 {',
        '        count = count + 1',
        '    }',
        '    if input.length != 4 { return 3 }',
        '    if input[1] != "with spaces" || input[2] != "--flag" || input[3] != "" { return 4 }',
        '    print("argv-ok")',
        '    return 0',
        '}',
        ''
    ].join('\n'));
    const bp = new vscode.SourceBreakpoint(
        new vscode.Location(launch, new vscode.Position(6, 0)), true, 'count == 3');
    const invalid = new vscode.SourceBreakpoint(
        new vscode.Location(launch, new vscode.Position(4, 0)), true, 'count = 9');
    vscode.debug.addBreakpoints([bp, invalid]);
    const from = messages.length;
    assert.equal(await vscode.debug.startDebugging(folder, {
        type: 'vj', request: 'launch', name: 'Rust arguments and condition',
        program: launch.fsPath, cwd: folder.uri.fsPath, stopOnEntry: false,
        args: ['with spaces', '--flag', '']
    }), true);
    const conditionalStop = await waitFor('conditional stop', () => messages.slice(from).find(item =>
        item.event === 'stopped' && item.body.reason === 'breakpoint'));
    assert.ok(conditionalStop);
    const rejected = messages.slice(from).flatMap(item =>
        item.command === 'setBreakpoints' ? (item.body?.breakpoints || []) : [])
        .find(item => item.line === 5);
    assert.equal(rejected?.verified, false);
    assert.ok(rejected.message, 'invalid condition should report why it was rejected');
    const session = debugSessions.get('Rust arguments and condition');
    assert.ok(session);
    const condition = await local(session, 'count');
    assert.equal(condition.value, '3');
    assert.equal(condition.frame.line, 7);
    await session.customRequest('continue', { threadId: 1 });
    await waitFor('debuggee received exact argv', () => messages.slice(from).some(item =>
        item.event === 'output' && item.body.output.includes('argv-ok')));
    await waitFor('conditional session termination', () => messages.slice(from).some(item => item.event === 'terminated'));
    vscode.debug.removeBreakpoints([bp, invalid]);

    const attach = vscode.Uri.joinPath(folder.uri, 'attach.vj');
    const release = path.join(folder.uri.fsPath, 'detach-ok');
    fs.writeFileSync(attach.fsPath, [
        'import { exists } from "std.fs"',
        'import { print } from "std.io"',
        'func main() -> int {',
        '    mut count = 42',
        '    print("running")',
        '    while !exists("detach-ok") { count = count + 1 }',
        '    if count > 42 { print("detach-resumed") }',
        '    return 0',
        '}',
        ''
    ].join('\n'));
    const child = spawn(compiler, ['debug', attach.fsPath, '--listen', '0'], { cwd: folder.uri.fsPath });
    let stdout = '';
    let stderr = '';
    let exit;
    child.stdout.setEncoding('utf8').on('data', data => { stdout += data; });
    child.stderr.setEncoding('utf8').on('data', data => { stderr += data; });
    child.on('close', code => { exit = { code }; });
    try {
        const address = await waitFor('Rust debugger listening', () => /listening on 127\.0\.0\.1:(\d+)/.exec(stderr));
        const attachedFrom = messages.length;
        assert.equal(await vscode.debug.startDebugging(folder, {
            type: 'vj', request: 'attach', name: 'Attach to Rust debug process',
            host: '127.0.0.1', port: Number(address[1])
        }), true);
        await waitFor('attached entry stop', () => messages.slice(attachedFrom).some(item =>
            item.event === 'stopped' && item.body.reason === 'entry'));
        const attached = debugSessions.get('Attach to Rust debug process');
        assert.ok(attached);
        const frames = await attached.customRequest('stackTrace', { threadId: 1 });
        assert.equal(fs.realpathSync(frames.stackFrames[0].source.path), fs.realpathSync(attach.fsPath));
        await attached.customRequest('continue', { threadId: 1 });
        await waitFor('attached process started executing', () => stdout.includes('running'));
        await attached.customRequest('pause', { threadId: 1 });
        await waitFor('running Rust process paused', () => messages.slice(attachedFrom).some(item =>
            item.event === 'stopped' && item.body.reason === 'pause'));
        const paused = await local(attached, 'count');
        assert.ok(Number(paused.value) >= 42, JSON.stringify(paused));
        await attached.customRequest('continue', { threadId: 1 });
        await attached.customRequest('pause', { threadId: 1 });
        await waitFor('running Rust process paused again', () => messages.slice(attachedFrom)
            .filter(item => item.event === 'stopped' && item.body.reason === 'pause').length === 2);
        await attached.customRequest('disconnect', { terminateDebuggee: false });
        assert.equal(exit, undefined, 'detach must leave the process alive');
        fs.writeFileSync(release, '');
        const finished = await waitFor('detached Rust process exited normally', () => exit);
        assert.equal(finished.code, 0, stderr);
        assert.match(stdout, /detach-resumed/);
        return { conditionalBreakpoint: condition.value, argv: ['with spaces', '--flag', ''],
            attached: true, pausedLocal: paused.value, detachExitCode: finished.code };
    } finally {
        if (!exit) child.kill();
    }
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

    const tracker = vscode.debug.registerDebugAdapterTrackerFactory('vj', {
        createDebugAdapterTracker(session) {
            debugSessions.set(session.name, session);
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
    vscode.debug.removeBreakpoints([breakpoint]);
    const compiler = vscode.workspace.getConfiguration('vj').get('compiler.path');
    const advanced = process.env.VJ_RUST_EDITOR_ADVANCED_DEBUG === '1'
        ? await checkAdvancedDebug(folder, compiler, messages) : undefined;
    tracker.dispose();
    const falseErrors = vscode.languages.getDiagnostics(uri).filter(
        diagnostic => diagnostic.severity === vscode.DiagnosticSeverity.Error);
    assert.deepEqual(falseErrors.map(diagnostic => diagnostic.message), [],
        'valid code using the installed standard library must not produce errors');
    return {
        advanced,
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
        fs.writeFileSync(resultPath, JSON.stringify({ error: String(error.stack || error), debugMessages: messages.slice(-18) }, null, 2));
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
    env: { ...process.env, VJ_RUST_EDITOR_SMOKE_RESULT: result, VJ_RUST_EDITOR_SMOKE_CHECKOUT: checkout,
        VJ_RUST_EDITOR_ADVANCED_DEBUG: advancedDebug ? '1' : '0' },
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
