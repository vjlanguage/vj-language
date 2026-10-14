const assert = require('assert');
const path = require('path');
const vscode = require('vscode');

suite('VEJS Extension', () => {
    test('sample fixture opens in vejs language mode and activates the extension command', async () => {
        const fixturePath = path.resolve(__dirname, '..', 'fixtures', 'sample.vejs');
        const document = await vscode.workspace.openTextDocument(fixturePath);
        await vscode.window.showTextDocument(document);

        assert.strictEqual(document.languageId, 'vejs');

        const extension = vscode.extensions.getExtension('vj-lang.vejs-template');
        assert.ok(extension, 'VEJS extension must be discoverable by its published id');
        await extension.activate();

        const allCommands = await vscode.commands.getCommands(true);
        assert.ok(allCommands.includes('vejs.showSupportInfo'));

        await vscode.commands.executeCommand('workbench.action.closeAllEditors');
    });

    test('legacy .vjes fixture also opens in vejs language mode', async () => {
        const fixturePath = path.resolve(__dirname, '..', 'fixtures', 'legacy-sample.vjes');
        const document = await vscode.workspace.openTextDocument(fixturePath);
        await vscode.window.showTextDocument(document);

        assert.strictEqual(document.languageId, 'vejs');

        await vscode.commands.executeCommand('workbench.action.closeAllEditors');
    });
});
