import * as vscode from 'vscode';

let outputChannel: vscode.OutputChannel | undefined;

export function activate(context: vscode.ExtensionContext) {
    outputChannel = vscode.window.createOutputChannel('VEJS Template');
    const trace = vscode.workspace.getConfiguration('vejs').get<string>('trace.activation', 'off');
    if (trace !== 'off') {
        outputChannel.appendLine('VEJS Template extension activated');
    }

    context.subscriptions.push(
        vscode.commands.registerCommand('vejs.showSupportInfo', async () => {
            const message = [
                'VEJS Template is active.',
                'Language mode: .vejs',
                'Embedded VJ tags reuse the VJ Language grammar.',
                'Current scope: syntax highlighting, snippets, and editor ergonomics.'
            ].join('\n');
            await vscode.window.showInformationMessage('VEJS Template support is active');
            const doc = await vscode.workspace.openTextDocument({
                content: message,
                language: 'markdown'
            });
            await vscode.window.showTextDocument(doc, { preview: false });
        })
    );
}

export function deactivate() {
    if (outputChannel) {
        outputChannel.dispose();
        outputChannel = undefined;
    }
}
