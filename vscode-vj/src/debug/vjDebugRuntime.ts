/**
 * VJ Debug Runtime
 *
 * Handles communication with the VJ debug server process via stdin/stdout JSON protocol.
 * This is the bridge between the Debug Adapter and the VJ VM's debugger.
 */

import { EventEmitter } from 'events';
import { spawn, ChildProcess } from 'child_process';
import * as net from 'net';
import * as path from 'path';
import * as vscode from 'vscode';
import * as fs from 'fs';

/**
 * Breakpoint information
 */
export interface VjBreakpoint {
    id: number;
    line: number;
    verified: boolean;
    source?: string;
    condition?: string;
    hitCount?: number;
}

/**
 * Function breakpoint information
 */
export interface VjFunctionBreakpoint {
    id: number;
    name: string;
    verified: boolean;
    message?: string;
}

/**
 * Stack frame information
 */
export interface VjInstructionBreakpoint {
    id: number;
    verified: boolean;
    message?: string;
    instructionReference?: string;
    offset?: number;
}

export interface VjStackFrame {
    id: number;
    name: string;
    file: string;
    line: number;
    column: number;
    moduleId?: number;
    instructionPointerReference?: string;
}

/**
 * Variable information
 */
export interface VjVariable {
    name: string;
    value: string;
    type: string;
    variablesReference: number;
    namedVariables?: number;
    indexedVariables?: number;
}

/**
 * Scope information
 */
export interface VjScope {
    name: string;
    variablesReference: number;
    expensive: boolean;
}

/**
 * Debug event types
 */
export type StopReason = 'entry' | 'breakpoint' | 'step' | 'pause' | 'exception' | 'goto';

/**
 * Debug request sent to VJ
 */
interface DebugRequest {
    seq: number;
    type: 'request';
    command: string;
    arguments?: any;
}

/**
 * Debug response from VJ
 */
interface DebugResponse {
    seq: number;
    request_seq: number;
    type: 'response' | 'event';
    command?: string;
    success: boolean;
    message?: string;
    body?: any;
}

/**
 * Debug event from VJ
 */
interface DebugEvent {
    seq: number;
    type: 'event';
    event: string;
    body?: any;
}

/**
 * VJ Debug Runtime
 *
 * Manages the VJ debug process and communicates via JSON protocol over stdio.
 */
export class VjDebugRuntime extends EventEmitter {
    private _process: ChildProcess | null = null;
    private _socket: net.Socket | null = null;
    private _seq: number = 1;
    private _pendingRequests: Map<number, { resolve: (value: any) => void; reject: (error: any) => void }> = new Map();
    private _breakpoints: Map<string, VjBreakpoint[]> = new Map();
    private _functionBreakpoints: Map<string, VjFunctionBreakpoint> = new Map();
    private _breakpointId: number = 1;
    private _sourceFile: string = '';
    private _outputChannel: vscode.OutputChannel;
    private _buffer: string = '';

    // Exception breakpoint settings
    private _breakOnAllExceptions: boolean = false;
    private _breakOnUncaughtExceptions: boolean = true;

    // Variable references for scopes
    private _localScopeRef: number = 1000;
    private _globalScopeRef: number = 2000;
    private _closureScopeRef: number = 3000;

    private _currentLine: number = 1;
    private _isRunning: boolean = false;
    private _stopOnEntry: boolean = true;

    constructor() {
        super();
        this._outputChannel = vscode.window.createOutputChannel('VJ Debugger');
    }

    /**
     * Start debugging a VJ program
     */
    public async start(program: string, stopOnEntry: boolean, args: string[] = [], cwd?: string): Promise<void> {
        const programPath = this.resolveProgramPath(program, cwd || path.dirname(program));
        if (!programPath) {
            throw new Error('Program path is required for debug launch');
        }

        if (!fs.existsSync(programPath)) {
            throw new Error(`Program file does not exist: ${programPath}`);
        }

        this._sourceFile = programPath;
        this._stopOnEntry = stopOnEntry;
        this._currentLine = 1;
        this._isRunning = true;

        this._outputChannel.appendLine(`Starting debug session for: ${programPath}`);

        // Resolve the VJ compiler path from configuration or workspace defaults
        const config = vscode.workspace.getConfiguration('vj');
        let vjPath = config.get<string>('compiler.path', '');
        vjPath = this.resolveCompilerPath(vjPath, cwd || path.dirname(program));

        if (!vjPath) {
            vjPath = 'vj';
        }

        this._outputChannel.appendLine(`Using VJ compiler: ${vjPath}`);

        try {
            let spawnError: Error | null = null;

            // Spawn the VJ debug process
            const debugArgs = ['debug', programPath, ...args];
            this._outputChannel.appendLine(`Command: ${vjPath} ${debugArgs.join(' ')}`);

            this._process = spawn(vjPath, debugArgs, {
                cwd: cwd || path.dirname(program),
                stdio: ['pipe', 'pipe', 'pipe']
            });

            // Handle stdout (debug protocol messages)
            this._process.stdout?.on('data', (data: Buffer) => {
                this.handleData(data.toString());
            });

            // Handle stderr (program output and errors)
            this._process.stderr?.on('data', (data: Buffer) => {
                const text = data.toString();
                this._outputChannel.appendLine(`[stderr] ${text}`);
                this.emit('output', text, 'stderr');
            });

            // Handle process exit
            this._process.on('exit', (code: number | null) => {
                this._outputChannel.appendLine(`VJ process exited with code: ${code}`);
                this._isRunning = false;
                this.emit('end');
            });

            this._process.on('error', (error: Error) => {
                spawnError = error;
                this._outputChannel.appendLine(`VJ process error: ${error.message}`);
                this._isRunning = false;
                this.emit('end');
            });

            // Wait a bit for the process to start
            await new Promise(resolve => setTimeout(resolve, 100));

            if (spawnError || !this._process || this._process.killed) {
                throw spawnError || new Error(`Failed to start debug process for ${programPath}`);
            }

            if (this._process && !this._process.killed) {
                // Initialize the debug session
                await this.sendRequest('initialize', {});

                if (stopOnEntry) {
                    this.emit('stopOnEntry');
                }
            }
        } catch (error) {
            this._outputChannel.appendLine(`Failed to start VJ: ${error}`);
            throw error;
        }
    }

    /**
     * Resolve the VJ program path for debug launch.
     */
    private resolveProgramPath(program: string, cwd: string): string {
        const trimmedProgram = program.trim();
        if (!trimmedProgram) {
            return '';
        }

        const baseDir = cwd || process.cwd();
        const resolvedProgram = path.isAbsolute(trimmedProgram)
            ? trimmedProgram
            : path.resolve(baseDir, trimmedProgram);

        return path.normalize(resolvedProgram);
    }

    /**
     * Resolve the compiler executable used for debug launch.
     */
    private resolveCompilerPath(configuredPath: string, cwd: string): string {
        const explicitPath = (configuredPath || '').trim();
        if (explicitPath) {
            const candidate = path.isAbsolute(explicitPath)
                ? explicitPath
                : path.resolve(cwd, explicitPath);
            if (fs.existsSync(candidate)) {
                return candidate;
            }
            return explicitPath;
        }

        const workspaceCandidateRoots = cwd ? [cwd] : [];
        const workspaceFolders = vscode.workspace.workspaceFolders || [];
        for (const folder of workspaceFolders) {
            workspaceCandidateRoots.push(folder.uri.fsPath);
        }

        const binaryCandidates = [
            ...new Set(workspaceCandidateRoots),
        ].flatMap((root) => [
            path.join(root, 'zig-out', 'bin', 'vj'),
            path.join(root, 'zig-out', 'bin', 'vj.exe'),
            path.join(root, 'build', 'vj'),
            path.join(root, 'build', 'vj.exe'),
            path.join(root, 'bin', 'vj'),
            path.join(root, 'bin', 'vj.exe'),
            path.join(root, 'v', 'bin', 'vj'),
            path.join(root, 'v', 'bin', 'vj.exe')
        ]);

        const found = binaryCandidates.find((candidate) => fs.existsSync(candidate));
        return found || (process.platform === 'win32' ? 'vj.exe' : 'vj');
    }

    /**
     * Handle incoming data from the debug process
     */
    private handleData(data: string): void {
        this._buffer += data;

        // Process complete JSON messages (one per line)
        const lines = this._buffer.split('\n');
        this._buffer = lines.pop() || '';

        for (const line of lines) {
            if (line.trim()) {
                try {
                    const message = JSON.parse(line);
                    this.handleMessage(message);
                } catch (e) {
                    // Not JSON, treat as program output
                    this.emit('output', line, 'stdout');
                }
            }
        }
    }

    /**
     * Handle a debug protocol message
     */
    private handleMessage(message: DebugResponse | DebugEvent): void {
        if (message.type === 'response') {
            const pending = this._pendingRequests.get(message.request_seq);
            if (pending) {
                this._pendingRequests.delete(message.request_seq);
                if (message.success) {
                    pending.resolve(message.body);
                } else {
                    pending.reject(new Error(message.message || 'Request failed'));
                }
            }
        } else if (message.type === 'event') {
            this.handleEvent(message as DebugEvent);
        }
    }

    /**
     * Handle a debug event
     */
    private handleEvent(event: DebugEvent): void {
        switch (event.event) {
            case 'stopped':
                const reason = event.body?.reason as StopReason;
                this._currentLine = event.body?.line || this._currentLine;
                this.emit('stopOnBreakpoint', reason);
                break;
            case 'output':
                this.emit('output', event.body?.output, event.body?.category || 'stdout');
                break;
            case 'terminated':
                this._isRunning = false;
                this.emit('end');
                break;
            case 'breakpointValidated':
                const bp = event.body?.breakpoint as VjBreakpoint;
                if (bp) {
                    this.emit('breakpointValidated', bp);
                }
                break;
        }
    }

    /**
     * Send a request to the debug process
     */
    private async sendRequest(command: string, args?: any): Promise<any> {
        // Check if we have an active connection (process or socket)
        const hasProcess = this._process && !this._process.killed;
        const hasSocket = this._socket && !this._socket.destroyed;

        if (!hasProcess && !hasSocket) {
            // Mock mode - return mock responses
            return this.mockRequest(command, args);
        }

        const seq = this._seq++;
        const request: DebugRequest = {
            seq,
            type: 'request',
            command,
            arguments: args
        };

        return new Promise((resolve, reject) => {
            this._pendingRequests.set(seq, { resolve, reject });

            const message = JSON.stringify(request) + '\n';
            if (hasSocket) {
                this._socket!.write(message);
            } else {
                this._process!.stdin?.write(message);
            }

            // Timeout after 5 seconds
            setTimeout(() => {
                if (this._pendingRequests.has(seq)) {
                    this._pendingRequests.delete(seq);
                    reject(new Error(`Request ${command} timed out`));
                }
            }, 5000);
        });
    }

    /**
     * Mock request handler for when VJ is not available
     */
    private mockRequest(command: string, args?: any): any {
        switch (command) {
            case 'initialize':
                return { supportsConfigurationDoneRequest: true };
            case 'setBreakpoints':
                return { breakpoints: args?.breakpoints?.map((bp: any, i: number) => ({
                    id: this._breakpointId++,
                    verified: true,
                    line: bp.line
                })) || [] };
            case 'stackTrace':
                return {
                    stackFrames: [{
                        id: 1,
                        name: 'main',
                        source: { path: this._sourceFile },
                        line: this._currentLine,
                        column: 1
                    }],
                    totalFrames: 1
                };
            case 'scopes':
                return {
                    scopes: [
                        { name: 'Locals', variablesReference: this._localScopeRef, expensive: false },
                        { name: 'Globals', variablesReference: this._globalScopeRef, expensive: true }
                    ]
                };
            case 'variables':
                if (args?.variablesReference === this._localScopeRef) {
                    return {
                        variables: [
                            { name: 'x', value: '42', type: 'int', variablesReference: 0 },
                            { name: 'message', value: '"Hello, VJ!"', type: 'string', variablesReference: 0 }
                        ]
                    };
                } else if (args?.variablesReference === this._globalScopeRef) {
                    return {
                        variables: [
                            { name: 'PI', value: '3.14159', type: 'float', variablesReference: 0 }
                        ]
                    };
                }
                return { variables: [] };
            case 'evaluate':
                return { result: '<evaluation not available in mock mode>', variablesReference: 0 };
            case 'setVariable':
                return {
                    value: args?.value ?? '',
                    type: 'unknown',
                    variablesReference: 0
                };
            default:
                return {};
        }
    }

    /**
     * Continue execution
     */
    public async continue(): Promise<void> {
        if (this._process && !this._process.killed) {
            await this.sendRequest('continue');
        } else {
            // Mock mode - simulate running to end
            this._isRunning = false;
            setTimeout(() => this.emit('end'), 100);
        }
    }

    /**
     * Step to next line (step over)
     */
    public async stepOver(): Promise<void> {
        if (this._process && !this._process.killed) {
            await this.sendRequest('next');
        } else {
            // Mock mode - increment line
            this._currentLine++;
            setTimeout(() => this.emit('stopOnStep'), 50);
        }
    }

    /**
     * Step into function (optional DAP stepInTargets id).
     */
    public async stepIn(targetId?: number): Promise<void> {
        if (this._process && !this._process.killed) {
            await this.sendRequest(
                'stepIn',
                targetId !== undefined ? { targetId } : undefined
            );
        } else {
            // Mock mode - increment line
            this._currentLine++;
            setTimeout(() => this.emit('stopOnStep'), 50);
        }
    }

    /**
     * Step out of function
     */
    public async stepOut(): Promise<void> {
        if (this._process && !this._process.killed) {
            await this.sendRequest('stepOut');
        } else {
            // Mock mode - increment line
            this._currentLine++;
            setTimeout(() => this.emit('stopOnStep'), 50);
        }
    }

    /**
     * Pause execution
     */
    public async pause(): Promise<void> {
        if (this._process && !this._process.killed) {
            await this.sendRequest('pause');
        }
        this.emit('stopOnPause');
    }

    /**
     * Get stack trace
     */
    public async getStackTrace(): Promise<VjStackFrame[]> {
        const response = await this.sendRequest('stackTrace', { startFrame: 0, levels: 20 });
        const frames = response?.stackFrames;
        if (!Array.isArray(frames) || frames.length === 0) {
            return [{
                id: 1,
                name: 'main',
                file: this._sourceFile,
                line: this._currentLine,
                column: 1
            }];
        }
        return frames.map((frame: any, index: number) => ({
            id: frame.id ?? index,
            name: frame.name ?? '<frame>',
            file: frame.source?.path || this._sourceFile,
            line: frame.line ?? 1,
            column: frame.column ?? 1,
            instructionPointerReference: frame.instructionPointerReference
        }));
    }

    /**
     * Bytecode instruction breakpoints (m{module}:{offset} + optional relative offset).
     */
    public async setInstructionBreakpoints(
        breakpoints: Array<{ instructionReference: string; offset?: number; condition?: string }>
    ): Promise<VjInstructionBreakpoint[]> {
        const response = await this.sendRequest('setInstructionBreakpoints', { breakpoints });
        const list = Array.isArray(response?.breakpoints) ? response.breakpoints : [];
        return list.map((bp: any, index: number) => ({
            id: bp.id || this._breakpointId++,
            verified: bp.verified !== false && !!bp.id,
            message: bp.message,
            instructionReference: bp.instructionReference || breakpoints[index]?.instructionReference,
            offset: bp.offset ?? breakpoints[index]?.offset
        }));
    }

    /**
     * Read bytecode bytes (base64) at m{module}:{offset}.
     */
    public async readMemory(
        memoryReference: string,
        offset?: number,
        count?: number
    ): Promise<{ address: string; data: string; unreadableBytes?: number }> {
        const response = await this.sendRequest('readMemory', {
            memoryReference,
            offset,
            count
        });
        return {
            address: response?.address ?? memoryReference,
            data: response?.data ?? '',
            unreadableBytes: response?.unreadableBytes
        };
    }

    /**
     * Disassemble bytecode starting at m{module}:{offset}.
     */
    public async disassemble(
        memoryReference: string,
        offset?: number,
        instructionOffset?: number,
        instructionCount?: number
    ): Promise<Array<{
        address: string;
        instructionBytes?: string;
        instruction: string;
        line?: number;
    }>> {
        const response = await this.sendRequest('disassemble', {
            memoryReference,
            offset,
            instructionOffset,
            instructionCount
        });
        const list = Array.isArray(response?.instructions) ? response.instructions : [];
        return list.map((insn: any) => ({
            address: insn.address ?? memoryReference,
            instructionBytes: insn.instructionBytes,
            instruction: insn.instruction ?? '',
            line: insn.line
        }));
    }

    /**
     * Cancel / cooperatively halt a running continue or step.
     */
    public async cancel(): Promise<void> {
        await this.sendRequest('cancel', {});
    }

    public async stepInTargets(
        frameId: number
    ): Promise<Array<{ id: number; label: string; line?: number }>> {
        const response = await this.sendRequest('stepInTargets', { frameId });
        const list = Array.isArray(response?.targets) ? response.targets : [];
        return list.map((t: any) => ({
            id: t.id,
            label: t.label ?? `call@${t.id}`,
            line: t.line
        }));
    }

    public async gotoTargets(
        path: string,
        line: number,
        endLine?: number
    ): Promise<Array<{ id: number; label: string; line: number }>> {
        const response = await this.sendRequest('gotoTargets', {
            source: { path },
            line,
            endLine
        });
        const list = Array.isArray(response?.targets) ? response.targets : [];
        return list.map((t: any) => ({
            id: t.id,
            label: t.label ?? `line ${t.line}`,
            line: t.line ?? line
        }));
    }

    public async goto(targetId: number, path?: string): Promise<void> {
        await this.sendRequest('goto', {
            targetId,
            source: path ? { path } : undefined
        });
    }

    /**
     * Get scopes for a stack frame
     */
    public async getScopes(frameId: number): Promise<VjScope[]> {
        const response = await this.sendRequest('scopes', { frameId });
        return response?.scopes || [
            { name: 'Locals', variablesReference: this._localScopeRef, expensive: false },
            { name: 'Globals', variablesReference: this._globalScopeRef, expensive: true }
        ];
    }

    /**
     * Get variables for a scope
     */
    public async getVariables(variablesReference: number): Promise<VjVariable[]> {
        const response = await this.sendRequest('variables', { variablesReference });
        return response?.variables || [];
    }

    /**
     * Evaluate an expression
     */
    public async evaluate(expression: string, frameId?: number, context?: string): Promise<{ result: string; variablesReference: number }> {
        const response = await this.sendRequest('evaluate', { expression, frameId, context });
        return response || { result: '<unavailable>', variablesReference: 0 };
    }

    /**
     * Breakable source lines in [line, endLine] from loaded module debug info.
     */
    public async breakpointLocations(
        path: string,
        line: number,
        endLine?: number
    ): Promise<Array<{ line: number; column?: number; endLine?: number; endColumn?: number }>> {
        const response = await this.sendRequest('breakpointLocations', {
            source: { path },
            line,
            endLine
        });
        const list = Array.isArray(response?.breakpoints) ? response.breakpoints : [];
        return list.map((bp: any) => ({
            line: bp.line ?? line,
            column: bp.column,
            endLine: bp.endLine,
            endColumn: bp.endColumn
        }));
    }

    /**
     * VM-loaded modules (BCModule name + source path).
     */
    public async modules(): Promise<Array<{ id: number | string; name: string; path?: string }>> {
        const response = await this.sendRequest('modules', {});
        const list = Array.isArray(response?.modules) ? response.modules : [];
        return list.map((mod: any) => ({
            id: mod.id,
            name: mod.name ?? '<module>',
            path: mod.path
        }));
    }

    /**
     * Distinct source paths from loaded modules.
     */
    public async loadedSources(): Promise<Array<{ name: string; path: string }>> {
        const response = await this.sendRequest('loadedSources', {});
        const list = Array.isArray(response?.sources) ? response.sources : [];
        return list
            .filter((src: any) => typeof src?.path === 'string' && src.path.length > 0)
            .map((src: any) => ({
                name: src.name ?? src.path,
                path: src.path
            }));
    }

    /**
     * Debug Console / watch completions from paused locals, globals, or object fields.
     */
    public async completions(
        text: string,
        column: number,
        frameId?: number,
        line?: number
    ): Promise<Array<{ label: string; text?: string; type?: string; detail?: string }>> {
        const response = await this.sendRequest('completions', {
            text,
            column,
            frameId,
            line
        });
        return Array.isArray(response?.targets) ? response.targets : [];
    }

    /**
     * Set a variable in the current paused scope (locals preferred over globals).
     */
    public async setVariable(
        variablesReference: number,
        name: string,
        value: string
    ): Promise<{ value: string; type?: string; variablesReference: number }> {
        const response = await this.sendRequest('setVariable', {
            variablesReference,
            name,
            value
        });
        if (!response) {
            throw new Error(`Failed to set variable '${name}'`);
        }
        return {
            value: response.value ?? value,
            type: response.type,
            variablesReference: response.variablesReference ?? 0
        };
    }

    /**
     * Set breakpoints for a file
     */
    public async setBreakpoints(
        path: string,
        breakpoints: {
            line: number;
            condition?: string;
            hitCondition?: string;
            logMessage?: string;
        }[]
    ): Promise<VjBreakpoint[]> {
        const response = await this.sendRequest('setBreakpoints', {
            source: { path },
            breakpoints
        });

        const verifiedBreakpoints: VjBreakpoint[] = (response?.breakpoints || []).map((bp: any, index: number) => ({
            id: bp.id || this._breakpointId++,
            line: bp.line || breakpoints[index].line,
            verified: bp.verified !== false,
            source: path,
            condition: breakpoints[index].condition
        }));

        this._breakpoints.set(path, verifiedBreakpoints);
        return verifiedBreakpoints;
    }

    /**
     * Clear all breakpoints for a file
     */
    public clearBreakpoints(path: string): void {
        this._breakpoints.delete(path);
    }

    /**
     * Get current source file
     */
    public get sourceFile(): string {
        return this._sourceFile;
    }

    /**
     * Get current line
     */
    public get currentLine(): number {
        return this._currentLine;
    }

    /**
     * Stop the debug session
     */
    public async terminate(): Promise<void> {
        this._isRunning = false;

        // Try to send terminate request before closing
        const hasConnection = (this._process && !this._process.killed) || (this._socket && !this._socket.destroyed);
        if (hasConnection) {
            try {
                await this.sendRequest('terminate');
            } catch {
                // Ignore errors during termination
            }
        }

        // Close process
        if (this._process && !this._process.killed) {
            this._process.kill();
        }
        this._process = null;

        // Close socket
        if (this._socket && !this._socket.destroyed) {
            this._socket.destroy();
        }
        this._socket = null;
    }

    /**
     * Disconnect from the debug session
     */
    public async disconnect(): Promise<void> {
        await this.terminate();
    }

    /**
     * Attach to a running VJ debug server
     */
    public async attach(host: string, port: number): Promise<void> {
        this._outputChannel.appendLine(`Attaching to ${host}:${port}`);

        return new Promise((resolve, reject) => {
            this._socket = new net.Socket();

            this._socket.on('connect', async () => {
                this._outputChannel.appendLine('Connected to debug server');
                this._isRunning = true;

                // Handle data from socket
                this._socket!.on('data', (data: Buffer) => {
                    this.handleData(data.toString());
                });

                try {
                    // Initialize the debug session
                    await this.sendRequest('initialize', {});
                    this.emit('stopOnEntry');
                    resolve();
                } catch (error) {
                    reject(error);
                }
            });

            this._socket.on('error', (error: Error) => {
                this._outputChannel.appendLine(`Socket error: ${error.message}`);
                reject(error);
            });

            this._socket.on('close', () => {
                this._outputChannel.appendLine('Connection closed');
                this._isRunning = false;
                this.emit('end');
            });

            this._socket.connect(port, host);
        });
    }

    /**
     * Set function breakpoints
     */
    public async setFunctionBreakpoints(breakpoints: { name: string; condition?: string }[]): Promise<VjFunctionBreakpoint[]> {
        // Clear existing function breakpoints
        this._functionBreakpoints.clear();

        const response = await this.sendRequest('setFunctionBreakpoints', {
            breakpoints
        });

        const verifiedBreakpoints: VjFunctionBreakpoint[] = (response?.breakpoints || breakpoints).map((bp: any, index: number) => {
            const fbp: VjFunctionBreakpoint = {
                id: bp.id || this._breakpointId++,
                name: bp.name || breakpoints[index].name,
                verified: bp.verified !== false,
                message: bp.message
            };
            this._functionBreakpoints.set(fbp.name, fbp);
            return fbp;
        });

        return verifiedBreakpoints;
    }

    /**
     * Set exception breakpoints (optional per-filter conditions via filterOptions).
     */
    public async setExceptionBreakpoints(
        filters: string[],
        filterOptions?: Array<{ filterId: string; condition?: string }>
    ): Promise<void> {
        this._breakOnAllExceptions = filters.includes('all');
        this._breakOnUncaughtExceptions = filters.includes('uncaught') || filters.includes('all');

        const options = (filterOptions && filterOptions.length > 0)
            ? filterOptions
            : filters.map(f => ({ filterId: f, condition: undefined as string | undefined }));

        await this.sendRequest('setExceptionBreakpoints', {
            filters,
            filterOptions: options
        });

        this._outputChannel.appendLine(
            `Exception breakpoints: all=${this._breakOnAllExceptions}, uncaught=${this._breakOnUncaughtExceptions}`
        );
    }

    /**
     * Fetch DAP exceptionInfo for the latest exception stop.
     */
    public async exceptionInfo(threadId?: number): Promise<{
        exceptionId: string;
        description?: string;
        breakMode: string;
        details?: {
            message?: string;
            typeName?: string;
            fullTypeName?: string;
            stackTrace?: string;
        };
    }> {
        const response = await this.sendRequest('exceptionInfo', { threadId: threadId ?? 1 });
        return {
            exceptionId: response?.exceptionId ?? 'exception',
            description: response?.description,
            breakMode: response?.breakMode ?? 'unhandled',
            details: response?.details
        };
    }

    /**
     * Ask whether a Variables-panel name can become a data breakpoint.
     */
    public async dataBreakpointInfo(
        name: string,
        variablesReference?: number
    ): Promise<{ dataId: string | null; description: string; accessTypes?: string[] }> {
        const response = await this.sendRequest('dataBreakpointInfo', {
            name,
            variablesReference
        });
        return {
            dataId: response?.dataId ?? null,
            description: response?.description ?? name,
            accessTypes: response?.accessTypes
        };
    }

    /**
     * Install value-change watchpoints (replaces the previous data-breakpoint set).
     */
    public async setDataBreakpoints(
        breakpoints: { dataId: string; accessType?: string }[]
    ): Promise<{ id: number; verified: boolean; message?: string }[]> {
        const response = await this.sendRequest('setDataBreakpoints', { breakpoints });
        return (response?.breakpoints || []).map((bp: any, index: number) => ({
            id: bp.id || this._breakpointId++,
            verified: bp.verified !== false,
            message: bp.message || breakpoints[index]?.dataId
        }));
    }

    /**
     * Check if we should break on all exceptions
     */
    public get breakOnAllExceptions(): boolean {
        return this._breakOnAllExceptions;
    }

    /**
     * Check if we should break on uncaught exceptions
     */
    public get breakOnUncaughtExceptions(): boolean {
        return this._breakOnUncaughtExceptions;
    }

    /**
     * Get source code for a given source reference
     * Used for dynamically loaded or generated code
     */
    public async getSource(sourceReference: number): Promise<{ content: string; mimeType?: string } | null> {
        try {
            const response = await this.sendRequest('source', {
                sourceReference
            });

            if (response?.content) {
                return {
                    content: response.content,
                    mimeType: response.mimeType || 'text/x-vj'
                };
            }
        } catch (error) {
            this._outputChannel.appendLine(`Failed to get source for reference ${sourceReference}: ${error}`);
        }

        return null;
    }

    /**
     * Map of source references to source info for dynamically loaded code
     */
    private _dynamicSources: Map<number, { name: string; content: string }> = new Map();
    private _nextSourceReference: number = 1000;  // Start above file-based references

    /**
     * Register a dynamic source (e.g., eval'd code, REPL input)
     */
    public registerDynamicSource(name: string, content: string): number {
        const ref = this._nextSourceReference++;
        this._dynamicSources.set(ref, { name, content });
        return ref;
    }

    /**
     * Get content of a registered dynamic source
     */
    public getDynamicSource(sourceReference: number): { name: string; content: string } | undefined {
        return this._dynamicSources.get(sourceReference);
    }
}
