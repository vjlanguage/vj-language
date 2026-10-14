#!/usr/bin/env node

const fs = require('fs');
const os = require('os');
const path = require('path');
const { pathToFileURL } = require('url');
const { spawn, spawnSync } = require('child_process');

const [codePath, vsixPath, workspacePath, sourcePath, backend = 'native', vjlsPath = '', vjfmtPath = ''] = process.argv.slice(2);
if (!codePath || !vsixPath || !workspacePath || !sourcePath) {
    console.error('usage: test_vscode_native_editor_smoke.js <code> <vsix> <workspace> <source.vj> [native|typescript] [standalone-vjls-path] [vjfmt-path]');
    process.exit(2);
}

// The clean-profile editor process may resolve relative CLI paths against its
// own launch directory. Normalize every artifact and source path before
// passing it across the VS Code process boundary.
const absolutePath = value => value ? path.resolve(value) : value;
const resolvedCodePath = absolutePath(codePath);
const resolvedVsixPath = absolutePath(vsixPath);
const resolvedWorkspacePath = absolutePath(workspacePath);
const resolvedSourcePath = absolutePath(sourcePath);
const resolvedVjlsPath = absolutePath(vjlsPath);
const resolvedVjfmtPath = absolutePath(vjfmtPath);

const root = fs.mkdtempSync(path.join(os.tmpdir(), 'vj-vscode-editor-smoke-'));
const userData = path.join(root, 'user-data');
const extensions = path.join(root, 'extensions');
const harness = path.join(root, 'harness');
const resultPath = path.join(root, 'result.json');
fs.mkdirSync(userData);
fs.mkdirSync(extensions);
fs.mkdirSync(harness);
fs.mkdirSync(path.join(userData, 'User'));
const settings = { 'vj.languageServer.backend': backend };
if (resolvedVjlsPath) settings['vj.vjlsPath'] = resolvedVjlsPath;
if (resolvedVjfmtPath) settings['vj.format.vjfmtPath'] = resolvedVjfmtPath;
fs.writeFileSync(path.join(userData, 'User', 'settings.json'), JSON.stringify(settings, null, 2));

const harnessPackage = {
    name: 'vj-editor-smoke-harness',
    version: '0.0.1',
    engines: { vscode: '^1.75.0' },
    main: './extension.js',
    activationEvents: ['*']
};
fs.writeFileSync(path.join(harness, 'package.json'), JSON.stringify(harnessPackage, null, 2));

const harnessSource = String.raw`
const fs = require('fs');
const vscode = require('vscode');

const sourcePath = process.env.VJ_EDITOR_SMOKE_SOURCE;
const resultPath = process.env.VJ_EDITOR_SMOKE_RESULT;
const timeoutMs = 30000;

function positionOf(document, needle) {
    const offset = document.getText().indexOf(needle);
    if (offset < 0) throw new Error('missing source needle: ' + needle);
    return document.positionAt(offset);
}

function rangeOf(document, needle) {
    const offset = document.getText().indexOf(needle);
    if (offset < 0) throw new Error('missing source range needle: ' + needle);
    return new vscode.Range(document.positionAt(offset), document.positionAt(offset + needle.length));
}

async function waitFor(label, predicate) {
    const deadline = Date.now() + timeoutMs;
    while (Date.now() < deadline) {
        if (await predicate()) return;
        await new Promise(resolve => setTimeout(resolve, 250));
    }
    throw new Error('timeout waiting for ' + label);
}

async function run() {
    const extension = vscode.extensions.getExtension('vj-lang.vj-language');
    if (!extension) throw new Error('installed VJ extension was not found');

    const path = require('path');
    const sourceUri = vscode.Uri.file(process.env.VJ_EDITOR_SMOKE_SOURCE);
    const diagnosticUri = vscode.Uri.file(
        path.join(path.dirname(sourcePath), 'workflowInvalid.vj'));
    const document = await vscode.workspace.openTextDocument(sourceUri);
    const editor = await vscode.window.showTextDocument(document);
    await vscode.workspace.openTextDocument(diagnosticUri);
    await extension.activate();

    await waitFor('native language client activation', () => extension.isActive);
    await waitFor('initial diagnostics', () => vscode.languages.getDiagnostics(diagnosticUri).length > 0);

    const diagnosticsBefore = vscode.languages.getDiagnostics(diagnosticUri);
    const symbolResult = await vscode.commands.executeCommand(
        'vscode.executeDocumentSymbolProvider', sourceUri);
    const completionResult = await vscode.commands.executeCommand(
        'vscode.executeCompletionItemProvider', sourceUri, positionOf(document, 'answer'));
    const definitionResult = await vscode.commands.executeCommand(
        'vscode.executeDefinitionProvider', sourceUri, positionOf(document, 'answer'));
    const referencesResult = await vscode.commands.executeCommand(
        'vscode.executeReferenceProvider', sourceUri, positionOf(document, 'answer'));
    const documentHighlightsResult = await vscode.commands.executeCommand(
        'vscode.executeDocumentHighlights', sourceUri, positionOf(document, 'local'));
    const renameResult = await vscode.commands.executeCommand(
        'vscode.executeDocumentRenameProvider', sourceUri,
        positionOf(document, 'answer'), 'renamedAnswer');
    const formatResult = await vscode.commands.executeCommand(
        'vscode.executeFormatDocumentProvider', sourceUri,
        { tabSize: 4, insertSpaces: true });
    const documentLinksResult = await vscode.commands.executeCommand(
        'vscode.executeLinkProvider', sourceUri);
    const codeLensesResult = await vscode.commands.executeCommand(
        'vscode.executeCodeLensProvider', sourceUri);
    const inlayUri = vscode.Uri.file(path.join(path.dirname(sourcePath), 'inlayHintScopes.vj'));
    const inlayDocument = await vscode.workspace.openTextDocument(inlayUri);
    const inlayHintsResult = await vscode.commands.executeCommand(
        'vscode.executeInlayHintProvider', inlayUri,
        new vscode.Range(new vscode.Position(0, 0), new vscode.Position(inlayDocument.lineCount, 0)));
    const semanticUri = vscode.Uri.file(path.join(path.dirname(sourcePath), 'semanticUndefined.vj'));
    const semanticDocument = await vscode.workspace.openTextDocument(semanticUri);
    await waitFor('quick-fix diagnostics', () => vscode.languages.getDiagnostics(semanticUri).length > 0);
    const semanticDiagnostics = vscode.languages.getDiagnostics(semanticUri);
    const codeActionsResult = await vscode.commands.executeCommand(
        'vscode.executeCodeActionProvider', semanticUri, semanticDiagnostics[0].range,
        'quickfix');
    const extractUri = vscode.Uri.file(path.join(path.dirname(sourcePath), 'nestedScopes.vj'));
    const extractDocument = await vscode.workspace.openTextDocument(extractUri);
    const extractActionsResult = await vscode.commands.executeCommand(
        'vscode.executeCodeActionProvider', extractUri, rangeOf(extractDocument, 'value + 1'),
        'refactor.extract');
    const importsUri = vscode.Uri.file(path.join(path.dirname(sourcePath), 'organizeImports.vj'));
    const importsDocument = await vscode.workspace.openTextDocument(importsUri);
    const organizeImportsResult = await vscode.commands.executeCommand(
        'vscode.executeCodeActionProvider', importsUri,
        new vscode.Range(new vscode.Position(0, 0), new vscode.Position(importsDocument.lineCount, 0)),
        'source.organizeImports');
    const typeHierarchyResult = await vscode.commands.executeCommand(
        'vscode.prepareTypeHierarchy', sourceUri, positionOf(document, 'Widget'));
    let supertypeResult = [];
    const typeHierarchyItems = Array.isArray(typeHierarchyResult)
        ? typeHierarchyResult : typeHierarchyResult ? [typeHierarchyResult] : [];
    if (typeHierarchyItems.length > 0) {
        supertypeResult = await vscode.commands.executeCommand(
            'vscode.provideSupertypes', typeHierarchyItems[0]);
    }

    const overlayPath = path.join(
        require('os').tmpdir(), 'vj-editor-smoke-overlay-' + process.pid + '.vj');
    require('fs').writeFileSync(overlayPath, document.getText());
    const overlayDocument = await vscode.workspace.openTextDocument(vscode.Uri.file(overlayPath));
    const overlayEditor = await vscode.window.showTextDocument(overlayDocument);
    await overlayEditor.edit(edit => edit.insert(new vscode.Position(0, 0), 'func broken( {\n'));
    await waitFor('unsaved overlay diagnostics', () =>
        vscode.languages.getDiagnostics(overlayDocument.uri).length > 0);
    const overlayDiagnostics = vscode.languages.getDiagnostics(overlayDocument.uri);

    await vscode.commands.executeCommand('vj.restartServer');
    await waitFor('diagnostics after native server restart', () =>
        vscode.languages.getDiagnostics(diagnosticUri).length > 0);
    const diagnosticsAfterRestart = vscode.languages.getDiagnostics(diagnosticUri);

    const result = {
        backend: process.env.VJ_EDITOR_SMOKE_BACKEND,
        extensionActive: extension.isActive,
        diagnosticsBefore: diagnosticsBefore.length,
        diagnosticsAfterRestart: diagnosticsAfterRestart.length,
        overlayDiagnostics: overlayDiagnostics.length,
        symbols: Array.isArray(symbolResult) ? symbolResult.length : -1,
        completions: completionResult && Array.isArray(completionResult.items)
            ? completionResult.items.length : -1,
        definitions: Array.isArray(definitionResult) ? definitionResult.length : -1,
        references: Array.isArray(referencesResult) ? referencesResult.length : -1,
        documentHighlights: Array.isArray(documentHighlightsResult) ? documentHighlightsResult.length : -1,
        documentLinks: Array.isArray(documentLinksResult) ? documentLinksResult.length : -1,
        codeLenses: Array.isArray(codeLensesResult) ? codeLensesResult.length : -1,
        inlayHints: Array.isArray(inlayHintsResult) ? inlayHintsResult.length : -1,
        codeActions: Array.isArray(codeActionsResult) ? codeActionsResult.length : -1,
        extractVariableAction: Array.isArray(extractActionsResult)
            ? extractActionsResult.some(action => String(action?.title || '').startsWith('Extract variable')) : false,
        extractFunctionAction: Array.isArray(extractActionsResult)
            ? extractActionsResult.some(action => String(action?.title || '').startsWith('Extract function')) : false,
        organizeImportsAction: Array.isArray(organizeImportsResult)
            ? organizeImportsResult.some(action => action?.title === 'Organize Imports') : false,
        typeHierarchy: typeHierarchyItems.length,
        typeHierarchySupertypes: Array.isArray(supertypeResult) ? supertypeResult.length : -1,
        renameEdit: Boolean(renameResult),
        formattingEdits: Array.isArray(formatResult) ? formatResult.length : -1
    };
    if (!result.extensionActive || result.diagnosticsBefore < 1 ||
        result.diagnosticsAfterRestart < 1 || result.overlayDiagnostics < 1 ||
        result.symbols < 1 || result.completions < 1 || result.definitions < 1 ||
        result.references < 1 || result.documentLinks < 1 || result.codeLenses < 1 ||
        result.documentHighlights < 1 ||
        result.inlayHints < 1 || result.codeActions < 1 || !result.extractVariableAction ||
        !result.extractFunctionAction || !result.organizeImportsAction ||
        result.typeHierarchy < 1 || result.typeHierarchySupertypes < 1 ||
        !result.renameEdit || result.formattingEdits < 1) {
        throw new Error('editor assertions failed: ' + JSON.stringify(result));
    }
    try { fs.unlinkSync(overlayPath); } catch (_) {}
    fs.writeFileSync(resultPath, JSON.stringify(result, null, 2));
    await vscode.commands.executeCommand('workbench.action.closeWindow');
}

run().catch(error => {
    fs.writeFileSync(resultPath, JSON.stringify({ error: String(error.stack || error) }, null, 2));
    vscode.commands.executeCommand('workbench.action.closeWindow').then(() => process.exit(1));
});
`;
fs.writeFileSync(path.join(harness, 'extension.js'), harnessSource);

const commonArgs = [
    '--no-sandbox', '--disable-gpu', '--skip-welcome', '--disable-workspace-trust',
    '--user-data-dir', userData, '--extensions-dir', extensions
];
const install = spawnSync(resolvedCodePath, [...commonArgs, '--install-extension', resolvedVsixPath, '--force'], {
    encoding: 'utf8', stdio: 'inherit'
});
if (install.status !== 0) process.exit(install.status || 1);

const child = spawn(resolvedCodePath, [
    ...commonArgs, '--extensionDevelopmentPath', harness, '--new-window',
    '--folder-uri', pathToFileURL(resolvedWorkspacePath).toString(), '--goto', resolvedSourcePath
], {
    env: {
        ...process.env,
        VJ_EDITOR_SMOKE_SOURCE: resolvedSourcePath,
        VJ_EDITOR_SMOKE_RESULT: resultPath,
        VJ_EDITOR_SMOKE_BACKEND: backend
    },
    stdio: 'inherit'
});

const deadline = Date.now() + 60000;
const poll = setInterval(() => {
    if (fs.existsSync(resultPath)) {
        clearInterval(poll);
        const result = JSON.parse(fs.readFileSync(resultPath, 'utf8'));
        console.log(JSON.stringify(result, null, 2));
        child.kill('SIGTERM');
        process.exit(result.error ? 1 : 0);
    }
    if (Date.now() > deadline) {
        clearInterval(poll);
        child.kill('SIGTERM');
        console.error('timed out waiting for VS Code editor smoke result');
        process.exit(1);
    }
}, 250);

child.on('exit', code => {
    if (fs.existsSync(resultPath)) return;
    if (code !== 0) {
        clearInterval(poll);
        console.error('VS Code exited before producing editor smoke evidence');
        process.exit(code || 1);
    }
});
