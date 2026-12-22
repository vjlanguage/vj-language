/**
 * VJ Language Extension for VS Code
 * 
 * This extension provides language support for VJ including:
 * - Syntax highlighting
 * - Code completion
 * - Go to definition
 * - Find references
 * - Hover information
 * - Diagnostics
 * - Debugging
 */

import * as path from 'path';
import * as fs from 'fs';
import * as vscode from 'vscode';
import { resolveCompilerPath } from './toolchain';
import {
    LanguageClient,
    LanguageClientOptions,
    ServerOptions,
    TransportKind
} from 'vscode-languageclient/node';

let client: LanguageClient;

// These values are the native language-tooling compatibility contract. They
// intentionally track the compiler headers, not the independently versioned
// VS Code extension package.
const NATIVE_LANGUAGE_VERSION = '1.0.0-rc.3';
const NATIVE_PARSER_VERSION = '0.1.0';
const NATIVE_GRAMMAR_VERSION = 'llstar-native-2026-08-07';
const NATIVE_SERVER_SCHEMA_VERSION = 1;
const NATIVE_AST_SCHEMA_VERSION = 1;
const NATIVE_SEMANTIC_INDEX_VERSION = 1;
const NATIVE_WORKFLOW_IR_VERSION = 42;

// Output channel for logging
let outputChannel: vscode.OutputChannel;

/**
 * Debug Adapter Factory
 * Creates debug adapter executables for VJ debugging
 */
class VjDebugAdapterFactory implements vscode.DebugAdapterDescriptorFactory {
    createDebugAdapterDescriptor(
        session: vscode.DebugSession,
        executable: vscode.DebugAdapterExecutable | undefined
    ): vscode.ProviderResult<vscode.DebugAdapterDescriptor> {
        // Return the executable defined in package.json
        return executable;
    }
}

/**
 * Debug Configuration Provider
 * Provides and resolves debug configurations for VJ
 */
class VjDebugConfigurationProvider implements vscode.DebugConfigurationProvider {
    /**
     * Provide initial debug configurations
     */
    provideDebugConfigurations(
        folder: vscode.WorkspaceFolder | undefined,
        token?: vscode.CancellationToken
    ): vscode.ProviderResult<vscode.DebugConfiguration[]> {
        return [
            {
                type: 'vj',
                request: 'launch',
                name: 'Debug VJ Program',
                program: '${file}',
                stopOnEntry: true,
                cwd: '${workspaceFolder}'
            }
        ];
    }

    /**
     * Resolve a debug configuration before it is used
     */
    resolveDebugConfiguration(
        folder: vscode.WorkspaceFolder | undefined,
        config: vscode.DebugConfiguration,
        token?: vscode.CancellationToken
    ): vscode.ProviderResult<vscode.DebugConfiguration> {
        // If no config is provided, use the active editor
        if (!config.type && !config.request && !config.name) {
            const editor = vscode.window.activeTextEditor;
            if (editor && editor.document.languageId === 'vj') {
                config.type = 'vj';
                config.request = 'launch';
                config.name = 'Debug VJ Program';
                config.program = editor.document.uri.fsPath;
                config.stopOnEntry = true;
                config.cwd = folder?.uri.fsPath || path.dirname(editor.document.uri.fsPath);
            }
        }

        // Validate program path
        if (config.request === 'attach') {
            return config;
        }
        if (!config.program) {
            return vscode.window.showInformationMessage('Cannot find a VJ program to debug').then(_ => {
                return undefined;
            });
        }

        // Set default values
        if (config.stopOnEntry === undefined) {
            config.stopOnEntry = true;
        }
        if (!config.cwd) {
            config.cwd = folder?.uri.fsPath || path.dirname(config.program);
        }

        return config;
    }

    resolveDebugConfigurationWithSubstitutedVariables(
        folder: vscode.WorkspaceFolder | undefined,
        config: vscode.DebugConfiguration
    ): vscode.DebugConfiguration {
        if (config.request === 'launch') {
            config.compilerPath = compilerFor(vscode.Uri.file(config.program), folder?.uri.fsPath);
        }
        return config;
    }
}

function compilerFor(uri?: vscode.Uri, root?: string): string {
    const setting = vscode.workspace.getConfiguration('vj', uri).get('compiler.path', '');
    const roots = root ? [root] : (vscode.workspace.workspaceFolders || []).map(folder => folder.uri.fsPath);
    return resolveCompilerPath(setting, roots);
}

async function runFile(uri?: vscode.Uri): Promise<vscode.TaskExecution | undefined> {
    const document = uri ? await vscode.workspace.openTextDocument(uri) : vscode.window.activeTextEditor?.document;
    if (!document || document.languageId !== 'vj' || document.uri.scheme !== 'file') {
        void vscode.window.showInformationMessage('Open a saved VJ file to run it.');
        return;
    }
    if (document.isDirty && !await document.save()) {
        return;
    }
    const folder = vscode.workspace.getWorkspaceFolder(document.uri);
    const cwd = folder?.uri.fsPath || path.dirname(document.uri.fsPath);
    const execution = new vscode.ProcessExecution(compilerFor(document.uri, cwd),
        ['run', document.uri.fsPath], { cwd });
    const task = new vscode.Task({ type: 'vj', action: 'run' }, folder || vscode.TaskScope.Global,
        `Run ${path.basename(document.uri.fsPath)}`, 'VJ', execution);
    return vscode.tasks.executeTask(task);
}

export function activate(context: vscode.ExtensionContext) {
    outputChannel = vscode.window.createOutputChannel('VJ Language');
    outputChannel.appendLine('VJ Language extension is activating...');
    console.log('VJ Language extension is now active');

    // Get configuration
    const config = vscode.workspace.getConfiguration('vj');
    const requestedBackend = config.get<'typescript' | 'native'>('languageServer.backend', 'typescript');
    const configuredVjlsPath = resolveVjlsPath();
    const backend = requestedBackend === 'native' && !configuredVjlsPath
        ? 'typescript'
        : requestedBackend;
    if (requestedBackend === 'native' && backend === 'typescript') {
        const message = 'No vj.vjlsPath configured; using the TypeScript language server';
        outputChannel.appendLine(message);
        void vscode.window.showWarningMessage(message);
    }
    let serverOptions: ServerOptions;
    try {
        serverOptions = resolveServerOptions(context, backend, outputChannel, configuredVjlsPath);
    } catch (error) {
        const message = String(error instanceof Error ? error.message : error);
        outputChannel.appendLine(message);
        void vscode.window.showErrorMessage(message);
        return;
    }

    const compilerPath = compilerFor();
    let installedStdlibRoot: string | null = null;
    if (backend === 'native') {
        try {
            const { openInstalledStdlib } = require('../server/src/installedStdlib') as {
                openInstalledStdlib(compilerPath: string): string | null;
            };
            installedStdlibRoot = openInstalledStdlib(compilerPath);
        } catch (error) {
            outputChannel.appendLine(`Could not index the installed standard library: ${String(error)}`);
        }
    }

    // Client options
    const clientOptions: LanguageClientOptions = {
        documentSelector: [{ scheme: 'file', language: 'vj' }],
        synchronize: {
            fileEvents: vscode.workspace.createFileSystemWatcher('**/*.vj')
        },
        initializationOptions: {
            maxNumberOfProblems: config.get('maxNumberOfProblems', 100),
            compilerPath,
            installedStdlibRoot,
            // Formatting is owned by the language server (native in-process or
            // TypeScript → vjfmt). Do not shell out from the extension client.
            vjfmtPath: config.get('format.vjfmtPath', ''),
            backend,
            nativeServer: backend === 'native' ? 'vjls' : undefined,
            languageVersion: NATIVE_LANGUAGE_VERSION,
            parserVersion: NATIVE_PARSER_VERSION,
            grammarVersion: NATIVE_GRAMMAR_VERSION,
            serverSchemaVersion: NATIVE_SERVER_SCHEMA_VERSION,
            astSchemaVersion: NATIVE_AST_SCHEMA_VERSION,
            semanticIndexVersion: NATIVE_SEMANTIC_INDEX_VERSION,
            workflowIrVersion: NATIVE_WORKFLOW_IR_VERSION
        }
    };

    // Create the language client
    client = new LanguageClient(
        'vjLanguageServer',
        'VJ Language Server',
        serverOptions,
        clientOptions
    );

    outputChannel.appendLine('Starting language client...');

    // Register commands
    context.subscriptions.push(
        vscode.commands.registerCommand('vj.runFile', runFile),
        vscode.commands.registerCommand('vj.restartServer', async () => {
            outputChannel.appendLine('Restarting server...');
            await client.stop();
            await client.start();
            vscode.window.showInformationMessage('VJ Language Server restarted');
        })
    );

    // Start the client
    client.start().then(async () => {
        if (backend === 'typescript') {
            outputChannel.appendLine('TypeScript language server started successfully');
            return;
        }
        const serverInfo = client.initializeResult?.serverInfo as unknown as
            Record<string, unknown> | undefined;
        const compatible = serverInfo?.name === 'vjls' &&
            typeof serverInfo.version === 'string' &&
            serverInfo.languageVersion === NATIVE_LANGUAGE_VERSION &&
            serverInfo.parserVersion === NATIVE_PARSER_VERSION &&
            serverInfo.grammarVersion === NATIVE_GRAMMAR_VERSION &&
            serverInfo.serverSchemaVersion === NATIVE_SERVER_SCHEMA_VERSION &&
            serverInfo.astSchemaVersion === NATIVE_AST_SCHEMA_VERSION &&
            serverInfo.semanticIndexVersion === NATIVE_SEMANTIC_INDEX_VERSION &&
            serverInfo.workflowIrVersion === NATIVE_WORKFLOW_IR_VERSION &&
            typeof serverInfo.targetPlatform === 'string' &&
            typeof serverInfo.buildRevision === 'string' &&
            serverInfo.buildRevision.length > 0;
        if (!compatible) {
            const message = 'Incompatible native vjls language-tooling identity';
            outputChannel.appendLine(message);
            await vscode.window.showErrorMessage(message);
            await client.stop();
            return;
        }
        outputChannel.appendLine(`Native vjls identity: ${JSON.stringify(serverInfo)}`);
        outputChannel.appendLine('Language client started successfully');
    }).catch((error) => {
        outputChannel.appendLine(`Failed to start language client: ${error}`);
    });

    // Status bar item
    const statusBarItem = vscode.window.createStatusBarItem(
        vscode.StatusBarAlignment.Right,
        100
    );
    statusBarItem.text = '$(check) VJ';
    statusBarItem.tooltip = 'VJ Language Server is running';
    statusBarItem.command = 'vj.restartServer';
    statusBarItem.show();
    context.subscriptions.push(statusBarItem);

    // Update status bar based on client state
    client.onDidChangeState((event) => {
        if (event.newState === 1) { // Stopped
            statusBarItem.text = '$(x) VJ';
            statusBarItem.tooltip = 'VJ Language Server stopped';
        } else if (event.newState === 2) { // Running
            statusBarItem.text = '$(check) VJ';
            statusBarItem.tooltip = 'VJ Language Server is running';
        }
    });

    // Register debug adapter
    const debugAdapterFactory = new VjDebugAdapterFactory();
    context.subscriptions.push(
        vscode.debug.registerDebugAdapterDescriptorFactory('vj', debugAdapterFactory)
    );

    // Register debug configuration provider
    const debugConfigProvider = new VjDebugConfigurationProvider();
    context.subscriptions.push(
        vscode.debug.registerDebugConfigurationProvider('vj', debugConfigProvider)
    );

    outputChannel.appendLine('Debug adapter registered');
}

function resolveServerOptions(
    context: vscode.ExtensionContext,
    backend: 'typescript' | 'native',
    output: vscode.OutputChannel,
    configuredVjlsPath?: string
): ServerOptions {
    if (backend === 'typescript') {
        const modulePath = context.asAbsolutePath(path.join('server', 'dist', 'server.js'));
        output.appendLine(`TypeScript language server path: ${modulePath}`);
        if (!fs.existsSync(modulePath)) {
            throw new Error(`TypeScript language server bundle is missing: ${modulePath}`);
        }
        return {
            run: { module: modulePath, transport: TransportKind.ipc },
            debug: { module: modulePath, transport: TransportKind.ipc }
        };
    }

    const vjlsPath = configuredVjlsPath;
    if (!vjlsPath) {
        throw new Error('Native vjls path is unavailable');
    }
    output.appendLine(`Native vjls path: ${vjlsPath}`);
    return {
        run: { command: vjlsPath, args: ['--stdio'] },
        debug: { command: vjlsPath, args: ['--stdio'] }
    };
}

function resolveVjlsPath(): string | undefined {
    const config = vscode.workspace.getConfiguration('vj');
    const configured = config.get<string>('vjlsPath', '').trim();
    return configured || undefined;
}

export function deactivate(): Thenable<void> | undefined {
    if (!client) {
        return undefined;
    }
    return client.stop();
}
