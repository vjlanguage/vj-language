/**
 * VJ Debug Session
 *
 * Implements the Debug Adapter Protocol (DAP) for VJ language debugging.
 * Handles all DAP requests and translates them to VjDebugRuntime calls.
 */

import {
    LoggingDebugSession,
    CapabilitiesEvent,
    InitializedEvent,
    TerminatedEvent,
    StoppedEvent,
    BreakpointEvent,
    OutputEvent,
    Thread,
    StackFrame,
    Scope,
    Source,
    Handles,
    Breakpoint
} from '@vscode/debugadapter';
import { DebugProtocol } from '@vscode/debugprotocol';
import { VjDebugRuntime, VjStackFrame, VjVariable, VjScope, VjBreakpoint, VjFunctionBreakpoint } from './vjDebugRuntime';
import * as path from 'path';

/**
 * Launch request arguments
 */
interface LaunchRequestArguments extends DebugProtocol.LaunchRequestArguments {
    /** Path to the VJ program to debug */
    program: string;
    /** Command line arguments to pass to the program */
    args?: string[];
    /** Stop at entry point */
    stopOnEntry?: boolean;
    /** Working directory */
    cwd?: string;
    /** Enable debug logging */
    trace?: boolean;
    compilerPath?: string;
}

/**
 * Attach request arguments
 */
interface AttachRequestArguments extends DebugProtocol.AttachRequestArguments {
    /** Port to connect to */
    port?: number;
    /** Host to connect to */
    host?: string;
}

/**
 * VJ Debug Session
 *
 * Main class that handles all Debug Adapter Protocol requests.
 */
export class VjDebugSession extends LoggingDebugSession {
    // Single thread ID (VJ is single-threaded)
    private static THREAD_ID = 1;

    // Runtime instance
    private _runtime: VjDebugRuntime;

    // Variable handles
    private _variableHandles = new Handles<string>();

    // Configuration done flag
    private _configure!: () => void;
    private readonly _configured = new Promise<void>(resolve => { this._configure = resolve; });

    // Source file being debugged
    private _sourceFile: string = '';

    /**
     * Create a new debug session
     */
    public constructor() {
        super('vj-debug.log');

        // Set up line and column start at 1 (1-indexed)
        this.setDebuggerLinesStartAt1(true);
        this.setDebuggerColumnsStartAt1(true);

        // Create runtime
        this._runtime = new VjDebugRuntime();

        // Set up runtime event handlers
        this._runtime.on('stopOnEntry', () => {
            this.sendEvent(new StoppedEvent('entry', VjDebugSession.THREAD_ID));
        });

        this._runtime.on('stopOnStep', () => {
            this.sendEvent(new StoppedEvent('step', VjDebugSession.THREAD_ID));
        });

        this._runtime.on('stopOnBreakpoint', (reason: string) => {
            this.sendEvent(new StoppedEvent(reason || 'breakpoint', VjDebugSession.THREAD_ID));
        });

        this._runtime.on('stopOnPause', () => {
            this.sendEvent(new StoppedEvent('pause', VjDebugSession.THREAD_ID));
        });

        this._runtime.on('stopOnException', (exception: string) => {
            this.sendEvent(new StoppedEvent('exception', VjDebugSession.THREAD_ID, exception));
        });

        this._runtime.on('breakpointValidated', (bp: VjBreakpoint) => {
            this.sendEvent(new BreakpointEvent('changed', {
                verified: bp.verified,
                id: bp.id
            } as DebugProtocol.Breakpoint));
        });

        this._runtime.on('output', (text: string, category: string) => {
            const e: DebugProtocol.OutputEvent = new OutputEvent(text + '\n');
            e.body.category = category === 'stderr' ? 'stderr' : 'stdout';
            this.sendEvent(e);
        });

        this._runtime.on('end', () => {
            this.sendEvent(new TerminatedEvent());
        });
    }

    /**
     * Initialize request - first request sent by VS Code
     */
    protected initializeRequest(response: DebugProtocol.InitializeResponse, args: DebugProtocol.InitializeRequestArguments): void {
        response.body = {
            supportsConfigurationDoneRequest: true,
            supportsEvaluateForHovers: true,
            supportsTerminateRequest: true
        };
        this.sendResponse(response);
    }

    private enableRuntimeCapabilities(capabilities: { runtime?: string; supportsConditionalBreakpoints?: boolean } | undefined): void {
        if (capabilities?.runtime !== 'rust') {
            this.enableLegacyCapabilities();
        } else if (capabilities.supportsConditionalBreakpoints) {
            this.sendEvent(new CapabilitiesEvent({ supportsConditionalBreakpoints: true }));
        }
    }

    private enableLegacyCapabilities(): void {
        const capabilities: DebugProtocol.Capabilities = {};

        // Function-entry breakpoints (DAP setFunctionBreakpoints → VM VJ_BP_FUNCTION).
        capabilities.supportsFunctionBreakpoints = true;

        // Conditional / hit-count line breakpoints are wired through the VJ
        // debug server into the VM debugger.
        capabilities.supportsConditionalBreakpoints = true;

        // Hit conditions use the DAP hitCondition string as a 1-based hit count.
        capabilities.supportsHitConditionalBreakpoints = true;

        // Support evaluate for hovers
        capabilities.supportsEvaluateForHovers = true;

        // Logpoints: breakpoint logMessage → DAP Output, no stop.
        capabilities.supportsLogPoints = true;

        // Support step back (not implemented yet)
        capabilities.supportsStepBack = false;

        // Locals/globals edits go through DAP setVariable → VM debugger slots.
        capabilities.supportsSetVariable = true;

        // Support restarting frame
        capabilities.supportsRestartFrame = false;

        // Goto / step-in target selection (current function / CALL sites).
        capabilities.supportsGotoTargetsRequest = true;
        capabilities.supportsStepInTargetsRequest = true;

        // Debug Console completions from paused locals/globals (and object fields).
        capabilities.supportsCompletionsRequest = true;
        capabilities.completionTriggerCharacters = ['.', '['];

        // Loaded BCModules → DAP Modules / Loaded Sources views.
        capabilities.supportsModulesRequest = true;
        capabilities.supportsLoadedSourcesRequest = true;

        // Exception filters support optional DAP conditions via filterOptions.
        capabilities.supportsExceptionFilterOptions = true;
        capabilities.exceptionBreakpointFilters = [
            {
                filter: 'all',
                label: 'All Exceptions',
                default: false,
                supportsCondition: true
            },
            {
                filter: 'uncaught',
                label: 'Uncaught Exceptions',
                default: true,
                supportsCondition: true
            },
            {
                filter: 'caught',
                label: 'Caught Exceptions',
                default: false,
                supportsCondition: true
            }
        ];

        // Support terminate request
        capabilities.supportsTerminateRequest = true;

        // Exception details panel after an exception stop.
        capabilities.supportsExceptionInfoRequest = true;

        // Variable value-change watchpoints (DAP data breakpoints → VM watchpoints).
        capabilities.supportsDataBreakpoints = true;

        // Bytecode memory / disassembly via m{module}:{offset} refs.
        capabilities.supportsReadMemoryRequest = true;
        capabilities.supportsDisassembleRequest = true;

        // Support cancel request (interrupts a running continue/step).
        capabilities.supportsCancelRequest = true;

        // Breakable lines from loaded module debug line tables.
        capabilities.supportsBreakpointLocationsRequest = true;

        // Support clipboard context
        capabilities.supportsClipboardContext = false;

        // Support stepping granularity
        capabilities.supportsSteppingGranularity = false;

        // Bytecode-offset instruction breakpoints (DAP setInstructionBreakpoints).
        capabilities.supportsInstructionBreakpoints = true;

        this.sendEvent(new CapabilitiesEvent(capabilities));
    }

    /**
     * Configuration done request - called after all breakpoints are set
     */
    protected configurationDoneRequest(response: DebugProtocol.ConfigurationDoneResponse, args: DebugProtocol.ConfigurationDoneArguments): void {
        super.configurationDoneRequest(response, args);
        this._configure();
    }

    /**
     * Launch request - start debugging
     */
    protected async launchRequest(response: DebugProtocol.LaunchResponse, args: LaunchRequestArguments): Promise<void> {
        // Validate program path
        if (!args.program) {
            this.sendErrorResponse(response, 1001, 'Program path is required');
            return;
        }

        this._sourceFile = args.program;

        // Start the debug session
        try {
            const capabilities = await this._runtime.start(
                args.program,
                args.args || [],
                args.cwd,
                args.compilerPath,
                args.trace
            );

            this.enableRuntimeCapabilities(capabilities);
            this.sendEvent(new InitializedEvent());
            await this._configured;
        } catch (error) {
            this.sendErrorResponse(response, 1002, `Failed to launch: ${error}`);
            return;
        }

        this.sendResponse(response);
        if (args.stopOnEntry !== false) {
            this.sendEvent(new StoppedEvent('entry', VjDebugSession.THREAD_ID));
        } else {
            try {
                await this._runtime.continue();
            } catch (error) {
                this.sendEvent(new OutputEvent(String(error) + '\n', 'stderr'));
                await this._runtime.terminate();
            }
        }
    }

    /**
     * Attach request - attach to running program
     */
    protected async attachRequest(response: DebugProtocol.AttachResponse, args: AttachRequestArguments): Promise<void> {
        try {
            const host = args.host || '127.0.0.1';
            const port = args.port || 9229;

            // Connect to running debug server
            const capabilities = await this._runtime.attach(host, port);
            this.enableRuntimeCapabilities(capabilities);
            this.sendEvent(new InitializedEvent());
            await this._configured;
            this.sendResponse(response);
            this.sendEvent(new StoppedEvent('entry', VjDebugSession.THREAD_ID));
        } catch (error) {
            this.sendErrorResponse(response, 1003, `Failed to attach: ${error}`);
        }
    }

    /**
     * Disconnect request - end debug session
     */
    protected async disconnectRequest(response: DebugProtocol.DisconnectResponse, args: DebugProtocol.DisconnectArguments): Promise<void> {
        try {
            await this._runtime.disconnect(args.terminateDebuggee);
            this.sendResponse(response);
        } catch (error) {
            this.sendErrorResponse(response, 1004, `Failed to disconnect: ${error}`);
        }
    }

    /**
     * Terminate request - terminate the debuggee
     */
    protected async terminateRequest(response: DebugProtocol.TerminateResponse, args: DebugProtocol.TerminateArguments): Promise<void> {
        await this._runtime.terminate();
        this.sendResponse(response);
    }

    /**
     * Set breakpoints request
     */
    protected async setBreakPointsRequest(response: DebugProtocol.SetBreakpointsResponse, args: DebugProtocol.SetBreakpointsArguments): Promise<void> {
        const sourcePath = args.source.path || '';
        const clientBreakpoints = args.breakpoints || [];

        // Clear existing breakpoints for this file
        this._runtime.clearBreakpoints(sourcePath);

        // Set new breakpoints
        const breakpointsToSet = clientBreakpoints.map(bp => ({
            line: this.convertClientLineToDebugger(bp.line),
            condition: bp.condition,
            hitCondition: bp.hitCondition,
            logMessage: bp.logMessage
        }));

        const actualBreakpoints = await this._runtime.setBreakpoints(sourcePath, breakpointsToSet);

        // Convert to DAP breakpoints
        const breakpoints: DebugProtocol.Breakpoint[] = actualBreakpoints.map(bp => ({
            id: bp.id,
            verified: bp.verified,
            line: this.convertDebuggerLineToClient(bp.line),
            message: bp.message,
            source: this.createSource(sourcePath)
        }));

        response.body = {
            breakpoints
        };

        this.sendResponse(response);
    }

    /**
     * Set function breakpoints request
     */
    protected async setFunctionBreakPointsRequest(response: DebugProtocol.SetFunctionBreakpointsResponse, args: DebugProtocol.SetFunctionBreakpointsArguments): Promise<void> {
        try {
            const breakpointsToSet = (args.breakpoints || []).map(bp => ({
                name: bp.name,
                condition: bp.condition
            }));

            const actualBreakpoints = await this._runtime.setFunctionBreakpoints(breakpointsToSet);

            response.body = {
                breakpoints: actualBreakpoints.map(bp => ({
                    id: bp.id,
                    verified: bp.verified,
                    message: bp.message
                }))
            };

            this.sendResponse(response);
        } catch (error) {
            // On error, return unverified breakpoints
            response.body = {
                breakpoints: (args.breakpoints || []).map(bp => ({
                    verified: false,
                    message: `Failed to set function breakpoint: ${error}`
                }))
            };
            this.sendResponse(response);
        }
    }

    /**
     * Set exception breakpoints request
     */
    protected async setExceptionBreakPointsRequest(response: DebugProtocol.SetExceptionBreakpointsResponse, args: DebugProtocol.SetExceptionBreakpointsArguments): Promise<void> {
        try {
            const filterOptions = (args.filterOptions || []).map(opt => ({
                filterId: opt.filterId,
                condition: opt.condition
            }));
            await this._runtime.setExceptionBreakpoints(args.filters || [], filterOptions);
            this.sendResponse(response);
        } catch (error) {
            // Exception breakpoints are optional, so still send success
            this.sendResponse(response);
        }
    }

    /**
     * Exception info for the Variables / Exception panel after an exception stop.
     */
    protected async exceptionInfoRequest(
        response: DebugProtocol.ExceptionInfoResponse,
        args: DebugProtocol.ExceptionInfoArguments
    ): Promise<void> {
        try {
            const info = await this._runtime.exceptionInfo(args.threadId);
            response.body = {
                exceptionId: info.exceptionId,
                description: info.description,
                breakMode: info.breakMode as DebugProtocol.ExceptionBreakMode,
                details: info.details
            };
            this.sendResponse(response);
        } catch (error) {
            response.success = false;
            response.message = error instanceof Error ? error.message : 'No exception information';
            this.sendResponse(response);
        }
    }

    /**
     * Data breakpoint info (Variables panel → break on value change)
     */
    protected async dataBreakpointInfoRequest(
        response: DebugProtocol.DataBreakpointInfoResponse,
        args: DebugProtocol.DataBreakpointInfoArguments
    ): Promise<void> {
        try {
            const info = await this._runtime.dataBreakpointInfo(
                args.name,
                args.variablesReference
            );
            response.body = {
                dataId: info.dataId,
                description: info.description,
                accessTypes: info.accessTypes as DebugProtocol.DataBreakpointAccessType[] | undefined
            };
            this.sendResponse(response);
        } catch (error) {
            response.body = {
                dataId: null,
                description: error instanceof Error ? error.message : 'Variable not watchable'
            };
            this.sendResponse(response);
        }
    }

    /**
     * Set data breakpoints (watchpoints)
     */
    protected async setDataBreakpointsRequest(
        response: DebugProtocol.SetDataBreakpointsResponse,
        args: DebugProtocol.SetDataBreakpointsArguments
    ): Promise<void> {
        try {
            const breakpoints = await this._runtime.setDataBreakpoints(
                (args.breakpoints || []).map(bp => ({
                    dataId: bp.dataId,
                    accessType: bp.accessType
                }))
            );
            response.body = {
                breakpoints: breakpoints.map(bp => ({
                    id: bp.id,
                    verified: bp.verified,
                    message: bp.message
                }))
            };
            this.sendResponse(response);
        } catch (error) {
            response.body = {
                breakpoints: (args.breakpoints || []).map(() => ({
                    verified: false,
                    message: error instanceof Error ? error.message : 'Failed to set data breakpoint'
                }))
            };
            this.sendResponse(response);
        }
    }

    /**
     * Threads request
     */
    protected threadsRequest(response: DebugProtocol.ThreadsResponse): void {
        // VJ is single-threaded, return one thread
        response.body = {
            threads: [
                new Thread(VjDebugSession.THREAD_ID, 'Main Thread')
            ]
        };
        this.sendResponse(response);
    }

    /**
     * Stack trace request
     */
    protected async stackTraceRequest(response: DebugProtocol.StackTraceResponse, args: DebugProtocol.StackTraceArguments): Promise<void> {
        const frames = await this._runtime.getStackTrace();

        const stackFrames: StackFrame[] = frames.map((frame) => {
            const stackFrame = new StackFrame(
                frame.id,
                frame.name,
                this.createSource(frame.file),
                this.convertDebuggerLineToClient(frame.line),
                frame.column
            );
            if (frame.instructionPointerReference) {
                stackFrame.instructionPointerReference = frame.instructionPointerReference;
            }
            return stackFrame;
        });

        response.body = {
            stackFrames,
            totalFrames: frames.length
        };

        this.sendResponse(response);
    }

    /**
     * Instruction breakpoints at bytecode offsets (m{module}:{offset} refs).
     */
    protected async setInstructionBreakpointsRequest(
        response: DebugProtocol.SetInstructionBreakpointsResponse,
        args: DebugProtocol.SetInstructionBreakpointsArguments
    ): Promise<void> {
        try {
            const breakpointsToSet = (args.breakpoints || []).map(bp => ({
                instructionReference: bp.instructionReference,
                offset: bp.offset,
                condition: bp.condition
            }));
            const actual = await this._runtime.setInstructionBreakpoints(breakpointsToSet);
            response.body = {
                breakpoints: actual.map(bp => ({
                    id: bp.id,
                    verified: bp.verified,
                    message: bp.message,
                    instructionReference: bp.instructionReference,
                    offset: bp.offset
                }))
            };
            this.sendResponse(response);
        } catch (error) {
            response.body = {
                breakpoints: (args.breakpoints || []).map(bp => ({
                    verified: false,
                    message: `Failed to set instruction breakpoint: ${error}`,
                    instructionReference: bp.instructionReference,
                    offset: bp.offset
                }))
            };
            this.sendResponse(response);
        }
    }

    /**
     * Read bytecode memory at m{module}:{offset}.
     */
    protected async readMemoryRequest(
        response: DebugProtocol.ReadMemoryResponse,
        args: DebugProtocol.ReadMemoryArguments
    ): Promise<void> {
        try {
            const result = await this._runtime.readMemory(
                args.memoryReference,
                args.offset,
                args.count
            );
            response.body = {
                address: result.address,
                data: result.data,
                unreadableBytes: result.unreadableBytes
            };
            this.sendResponse(response);
        } catch (error) {
            response.success = false;
            response.message = error instanceof Error ? error.message : 'readMemory failed';
            this.sendResponse(response);
        }
    }

    /**
     * Disassemble bytecode at m{module}:{offset}.
     */
    protected async disassembleRequest(
        response: DebugProtocol.DisassembleResponse,
        args: DebugProtocol.DisassembleArguments
    ): Promise<void> {
        try {
            const instructions = await this._runtime.disassemble(
                args.memoryReference,
                args.offset,
                args.instructionOffset,
                args.instructionCount
            );
            response.body = {
                instructions: instructions.map(insn => ({
                    address: insn.address,
                    instructionBytes: insn.instructionBytes,
                    instruction: insn.instruction,
                    line: insn.line
                }))
            };
            this.sendResponse(response);
        } catch (error) {
            response.success = false;
            response.message = error instanceof Error ? error.message : 'disassemble failed';
            this.sendResponse(response);
        }
    }

    /**
     * Cancel a long-running continue/step (cooperative halt → terminated).
     */
    protected async cancelRequest(
        response: DebugProtocol.CancelResponse,
        _args: DebugProtocol.CancelArguments
    ): Promise<void> {
        try {
            await this._runtime.cancel();
            this.sendResponse(response);
        } catch (error) {
            response.success = false;
            response.message = error instanceof Error ? error.message : 'cancel failed';
            this.sendResponse(response);
        }
    }

    /**
     * Scopes request
     */
    protected async scopesRequest(response: DebugProtocol.ScopesResponse, args: DebugProtocol.ScopesArguments): Promise<void> {
        const scopes = await this._runtime.getScopes(args.frameId);

        response.body = {
            scopes: scopes.map(scope => new Scope(
                scope.name,
                scope.variablesReference,
                scope.expensive
            ))
        };

        this.sendResponse(response);
    }

    /**
     * Variables request
     */
    protected async variablesRequest(response: DebugProtocol.VariablesResponse, args: DebugProtocol.VariablesArguments): Promise<void> {
        const variables = await this._runtime.getVariables(args.variablesReference);

        response.body = {
            variables: variables.map(v => ({
                name: v.name,
                value: v.value,
                type: v.type,
                variablesReference: v.variablesReference,
                namedVariables: v.namedVariables,
                indexedVariables: v.indexedVariables
            }))
        };

        this.sendResponse(response);
    }

    /**
     * Evaluate request (watch, hover, repl)
     */
    protected async evaluateRequest(response: DebugProtocol.EvaluateResponse, args: DebugProtocol.EvaluateArguments): Promise<void> {
        const result = await this._runtime.evaluate(args.expression, args.frameId, args.context);

        response.body = {
            result: result.result,
            variablesReference: result.variablesReference
        };

        this.sendResponse(response);
    }

    /**
     * Possible breakpoint lines in a source range (from bytecode line tables).
     */
    protected async breakpointLocationsRequest(
        response: DebugProtocol.BreakpointLocationsResponse,
        args: DebugProtocol.BreakpointLocationsArguments
    ): Promise<void> {
        try {
            const locations = await this._runtime.breakpointLocations(
                args.source?.path || '',
                this.convertClientLineToDebugger(args.line),
                args.endLine !== undefined
                    ? this.convertClientLineToDebugger(args.endLine)
                    : undefined
            );
            response.body = {
                breakpoints: locations.map(loc => ({
                    line: this.convertDebuggerLineToClient(loc.line),
                    column: loc.column,
                    endLine: loc.endLine !== undefined
                        ? this.convertDebuggerLineToClient(loc.endLine)
                        : undefined,
                    endColumn: loc.endColumn
                }))
            };
            this.sendResponse(response);
        } catch (error) {
            response.body = { breakpoints: [] };
            this.sendResponse(response);
        }
    }

    /**
     * Loaded VM modules (name + source path).
     */
    protected async modulesRequest(
        response: DebugProtocol.ModulesResponse,
        _args: DebugProtocol.ModulesArguments
    ): Promise<void> {
        try {
            const modules = await this._runtime.modules();
            response.body = {
                modules: modules.map(mod => ({
                    id: mod.id,
                    name: mod.name,
                    path: mod.path
                })),
                totalModules: modules.length
            };
            this.sendResponse(response);
        } catch (error) {
            response.body = { modules: [], totalModules: 0 };
            this.sendResponse(response);
        }
    }

    /**
     * Distinct source files from loaded modules.
     */
    protected async loadedSourcesRequest(
        response: DebugProtocol.LoadedSourcesResponse,
        _args: DebugProtocol.LoadedSourcesArguments
    ): Promise<void> {
        try {
            const sources = await this._runtime.loadedSources();
            response.body = {
                sources: sources.map(src => ({
                    name: src.name,
                    path: src.path
                }))
            };
            this.sendResponse(response);
        } catch (error) {
            response.body = { sources: [] };
            this.sendResponse(response);
        }
    }

    /**
     * Completions for the Debug Console / watch expressions.
     */
    protected async completionsRequest(
        response: DebugProtocol.CompletionsResponse,
        args: DebugProtocol.CompletionsArguments
    ): Promise<void> {
        try {
            const targets = await this._runtime.completions(
                args.text,
                args.column,
                args.frameId,
                args.line
            );
            response.body = {
                targets: targets.map(t => ({
                    label: t.label,
                    text: t.text,
                    detail: t.detail,
                    type: t.type as DebugProtocol.CompletionItemType | undefined
                }))
            };
            this.sendResponse(response);
        } catch (error) {
            response.body = { targets: [] };
            this.sendResponse(response);
        }
    }

    /**
     * Set variable request (Variables panel edits)
     */
    protected async setVariableRequest(
        response: DebugProtocol.SetVariableResponse,
        args: DebugProtocol.SetVariableArguments
    ): Promise<void> {
        try {
            const result = await this._runtime.setVariable(
                args.variablesReference,
                args.name,
                args.value
            );
            response.body = {
                value: result.value,
                type: result.type,
                variablesReference: result.variablesReference
            };
            this.sendResponse(response);
        } catch (err) {
            this.sendErrorResponse(
                response,
                1,
                err instanceof Error ? err.message : 'Failed to set variable'
            );
        }
    }

    /**
     * Continue request
     */
    protected async continueRequest(response: DebugProtocol.ContinueResponse, args: DebugProtocol.ContinueArguments): Promise<void> {
        await this._runtime.continue();
        response.body = {
            allThreadsContinued: true
        };
        this.sendResponse(response);
    }

    /**
     * Next (step over) request
     */
    protected async nextRequest(response: DebugProtocol.NextResponse, args: DebugProtocol.NextArguments): Promise<void> {
        await this._runtime.stepOver();
        this.sendResponse(response);
    }

    /**
     * Step in request
     */
    protected async stepInRequest(response: DebugProtocol.StepInResponse, args: DebugProtocol.StepInArguments): Promise<void> {
        await this._runtime.stepIn(args.targetId);
        this.sendResponse(response);
    }

    protected async stepInTargetsRequest(
        response: DebugProtocol.StepInTargetsResponse,
        args: DebugProtocol.StepInTargetsArguments
    ): Promise<void> {
        try {
            const targets = await this._runtime.stepInTargets(args.frameId);
            response.body = { targets };
            this.sendResponse(response);
        } catch (error) {
            response.success = false;
            response.message = error instanceof Error ? error.message : 'stepInTargets failed';
            this.sendResponse(response);
        }
    }

    protected async gotoTargetsRequest(
        response: DebugProtocol.GotoTargetsResponse,
        args: DebugProtocol.GotoTargetsArguments
    ): Promise<void> {
        try {
            const path = args.source?.path || '';
            const endLine = (args as { endLine?: number }).endLine;
            const targets = await this._runtime.gotoTargets(path, args.line, endLine);
            response.body = { targets };
            this.sendResponse(response);
        } catch (error) {
            response.success = false;
            response.message = error instanceof Error ? error.message : 'gotoTargets failed';
            this.sendResponse(response);
        }
    }

    protected async gotoRequest(
        response: DebugProtocol.GotoResponse,
        args: DebugProtocol.GotoArguments
    ): Promise<void> {
        try {
            await this._runtime.goto(args.targetId);
            this.sendResponse(response);
        } catch (error) {
            response.success = false;
            response.message = error instanceof Error ? error.message : 'goto failed';
            this.sendResponse(response);
        }
    }

    /**
     * Step out request
     */
    protected async stepOutRequest(response: DebugProtocol.StepOutResponse, args: DebugProtocol.StepOutArguments): Promise<void> {
        await this._runtime.stepOut();
        this.sendResponse(response);
    }

    /**
     * Pause request
     */
    protected async pauseRequest(response: DebugProtocol.PauseResponse, args: DebugProtocol.PauseArguments): Promise<void> {
        try {
            await this._runtime.pause();
            this.sendResponse(response);
        } catch (error) {
            this.sendErrorResponse(response, 1005, `Failed to pause: ${error}`);
        }
    }

    /**
     * Source request
     * Retrieves source code for dynamically loaded or generated code
     */
    protected async sourceRequest(response: DebugProtocol.SourceResponse, args: DebugProtocol.SourceArguments): Promise<void> {
        const sourceReference = args.sourceReference;

        // First check for locally registered dynamic sources
        const dynamicSource = this._runtime.getDynamicSource(sourceReference);
        if (dynamicSource) {
            response.body = {
                content: dynamicSource.content,
                mimeType: 'text/x-vj'
            };
            this.sendResponse(response);
            return;
        }

        // Try to get source from the runtime (e.g., from the VJ debug server)
        try {
            const source = await this._runtime.getSource(sourceReference);
            if (source) {
                response.body = {
                    content: source.content,
                    mimeType: source.mimeType
                };
                this.sendResponse(response);
                return;
            }
        } catch (error) {
            // Fall through to error response
        }

        this.sendErrorResponse(response, 1004, 'Source not available');
    }

    /**
     * Helper: Create a Source object
     */
    private createSource(filePath: string): Source {
        return new Source(
            path.basename(filePath),
            this.convertDebuggerPathToClient(filePath),
            undefined,
            undefined,
            'vj-adapter-data'
        );
    }
}
