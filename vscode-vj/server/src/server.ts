/**
 * VJ Language Server
 *
 * Provides language features for VJ programming language
 */

import { openInstalledStdlib } from './installedStdlib';
import {
    createConnection,
    TextDocuments,
    ProposedFeatures,
    InitializeParams,
    InitializeResult,
    TextDocumentSyncKind,
    CompletionItem,
    CompletionItemKind,
    Hover,
    MarkupKind,
    Definition,
    Location,
    DocumentSymbol,
    SymbolKind,
    DiagnosticSeverity,
    Diagnostic,
    SignatureHelp,
    SignatureInformation,
    ParameterInformation,
    CodeAction,
    CodeActionKind,
    CodeLens,
    CodeLensParams,
    TextEdit,
    Range,
    Position,
    TextDocumentPositionParams,
    ReferenceParams,
    DocumentSymbolParams,
    WorkspaceSymbolParams,
    WorkspaceSymbol,
    CodeActionParams,
    RenameParams,
    WorkspaceEdit,
    PrepareRenameParams,
    PrepareRenameResult,
    DocumentHighlight,
    DocumentHighlightKind,
    DocumentHighlightParams,
    FoldingRange,
    FoldingRangeKind,
    FoldingRangeParams,
    DocumentLink,
    DocumentLinkParams,
    SelectionRange,
    SelectionRangeParams,
    LinkedEditingRanges,
    LinkedEditingRangeParams,
    InlayHint,
    InlayHintKind,
    InlayHintParams,
    SemanticTokensBuilder,
    CallHierarchyItem,
    CallHierarchyIncomingCall,
    CallHierarchyOutgoingCall,
    TypeHierarchyItem,
    DidChangeConfigurationNotification,
    DidChangeWatchedFilesNotification,
    FileChangeType,
    DocumentFormattingParams
} from 'vscode-languageserver/node';

import { TextDocument } from 'vscode-languageserver-textdocument';
import { ASTNode, IncrementalParseState, VJParser } from './parser';
import { VJSymbolTable } from './symbols';
import { VJDiagnostics } from './diagnostics';
import { collectReexportCollisionDiagnostics } from './reexportCollisions';
import {
    formatTextWithVjfmt,
    fullDocumentFormatEdit,
    resolveVjfmtPath
} from './formatting';
import {
    arrayElementTypeName,
    collectExportedStructTypeFromAST,
    collectExportedStructFieldsFromAST,
    collectInterfaceMethodsFromAST,
    findInterfaceMethodNode,
    lookupStructFields as lookupStructFieldsCore,
    normalizeStructTypeName,
    parseIndexedMemberReceiver,
    ResolveExportedStructType,
    resolveModuleAliasReceiverStructType,
    resolveReceiverStructType as resolveReceiverStructTypeCore
} from './memberCompletion';
import { parseNamedImportCompletionContext } from './namedImportCompletion';
import {
    collectExportedDeclarationsFromAST,
    collectExportedFunctionOverloadsFromAST,
    collectFunctionOverloadsFromAST,
    declarationInfoFromMethodFunction,
    ExportedDeclarationInfo,
    parseCallCallee
} from './exportedDeclarations';
import { getQualifiedAccessAtOffset } from './qualifiedAccess';
import { extractDocCommentAbove } from './docComments';
import {
    astExportsName,
    buildSameDocumentRenameEdits,
    collectImportDeclarations,
    collectImporterExportReferences,
    collectImporterFileRenameEdits,
    isRenameBlockedName,
    isValidVJIdentifier,
    resolveExportRenameOrigin
} from './renameSupport';
import {
    GENERIC_BUILTIN_TYPES,
    parseGenericTypeArgContext
} from './genericTypeCompletion';
import { parseTypeAnnotationContext } from './typeAnnotationCompletion';
import { computeUnusedImportRemoval } from './unusedImportEdit';
import { parseOpenInterpolationPrefixAt } from './interpolationCompletion';
import { parseEnumVariantContext } from './enumVariantCompletion';
import { collectCommentFoldingRanges, collectFoldingRangesFromAst } from './foldingRanges';
import { collectImportPathRanges } from './importDocumentLinks';
import { collectSelectionSpansAt } from './selectionRanges';
import { collectInferredTypeInlayHints } from './inlayHints';
import { computeOrganizeImportsEdits } from './organizeImports';
import {
    activeParameterIndex,
    clampActiveParameterForRest,
    estimateCallArity,
    pickActiveSignatureIndex
} from './signatureHelp';
import { fuzzyMatchScore } from './fuzzyMatch';
import {
    collectLexicalSemanticTokenSpans,
    collectSemanticTokenSpans,
    flattenNestedSemanticSymbols,
    SEMANTIC_TOKEN_METHOD_INDEX,
    SEMANTIC_TOKEN_MODIFIERS,
    SEMANTIC_TOKEN_TYPES
} from './semanticTokens';
import { collectCallableDeclarations,
    CallableDecl,
    collectCallSites,
    HierarchyRange,
    MODULE_CALLER_NAME,
    collectExportedCallableDeclarations,
    collectImplMethodsForReceivers,
    findImplMethodContext,
    findImplMethodCallable,
    findImplMethodFunction,
    importerCalleeNamesForExport,
    incomingCallsFor,
    methodIdentifierRangeInCall,
    outgoingCallsFor,
    prepareCallHierarchyAt,
    resolveMethodCallee
} from './callHierarchy';
import { computeExtractVariableEdit } from './extractVariable';
import { computeExtractFunctionEdit } from './extractFunction';
import {
    collectTypeDeclarations,
    concreteImplementorsFor,
    implementationsFor,
    inherentImplementationsForNames,
    prepareTypeHierarchyAt,
    subtypesFor,
    supertypesFor,
    TypeDecl
} from './typeHierarchy';
import {
    findExportedTypeDeclarationLocation,
    resolveTypeDefinitionTarget
} from './typeDefinition';
import {
    collectIndexableSymbolsFromAst,
    IndexedWorkspaceSymbol,
    listVjFilesUnder,
    readVjFileForIndex
} from './workspaceIndex';
import {
    collectImplMethodCodeLenses,
    collectReferenceCodeLenses,
    formatReferenceCodeLensTitle
} from './referenceCodeLens';
import { URI } from 'vscode-uri';
import { discoverVJMetadataPath, loadVJMetadataManifest, metadataCompletionNames, metadataDefinition, metadataHover, VJMetadataManifest } from './metadataManifest';

// Create connection
const connection = createConnection(ProposedFeatures.all);

// Document manager
const documents: TextDocuments<TextDocument> = new TextDocuments(TextDocument);

// Symbol tables per document
const symbolTables: Map<string, VJSymbolTable> = new Map();
const importedSymbolBindings: Map<string, Map<string, ImportedSymbolBinding>> = new Map();
/** Closed-file / disk workspace symbol index (open docs prefer live symbolTables). */
const workspaceSymbolIndex: Map<string, IndexedWorkspaceSymbol[]> = new Map();

interface ImportedSymbolBinding {
    name: string;
    modulePath: string;
    resolveToModule?: boolean;
}

// Parser instance
const parser = new VJParser();
const parseStates = new Map<string, IncrementalParseState>();

// Settings
interface VJSettings {
    maxNumberOfProblems: number;
    compilerPath: string;
    metadataPath?: string;
    format?: { vjfmtPath?: string };
}

const defaultSettings: VJSettings = {
    maxNumberOfProblems: 100,
    compilerPath: '',
    metadataPath: ''
};

let globalSettings: VJSettings = defaultSettings;
const documentSettings: Map<string, Thenable<VJSettings>> = new Map();
let canonicalMetadata: VJMetadataManifest | null = null;
let canonicalMetadataKey = '';
let canonicalMetadataPath = '';
/** Optional vjfmt path from initialize / configuration. */
let configuredVjfmtPath = '';
let installedStdlibRoot: string | null = null;

function refreshCanonicalMetadata(settings: VJSettings): void {
    const metadataPath = settings.metadataPath || discoverVJMetadataPath();
    const key = `${settings.compilerPath}\n${metadataPath}`;
    if (key === canonicalMetadataKey) return;
    canonicalMetadataKey = key;
    canonicalMetadataPath = metadataPath;
    canonicalMetadata = loadVJMetadataManifest(settings.compilerPath, metadataPath);
}

let hasConfigurationCapability = false;
let hasWorkspaceFolderCapability = false;

// =================
// ============================================================================

connection.onInitialize((params: InitializeParams): InitializeResult => {
    const capabilities = params.capabilities;

    hasConfigurationCapability = !!(
        capabilities.workspace && !!capabilities.workspace.configuration
    );
    hasWorkspaceFolderCapability = !!(
        capabilities.workspace && !!capabilities.workspace.workspaceFolders
    );

    const initOptions = (params.initializationOptions || {}) as {
        vjfmtPath?: string;
        compilerPath?: string;
    };
    if (typeof initOptions.vjfmtPath === 'string' && initOptions.vjfmtPath.trim()) {
        configuredVjfmtPath = initOptions.vjfmtPath.trim();
    }

    if (typeof initOptions.compilerPath === 'string' && initOptions.compilerPath.trim()) {
        try {
            installedStdlibRoot = openInstalledStdlib(initOptions.compilerPath.trim());
        } catch (error) {
            connection.console.error(`Could not load installed VJ standard library: ${String(error)}`);
        }
    }

    const result: InitializeResult = {
        capabilities: {
            textDocumentSync: TextDocumentSyncKind.Incremental,
            completionProvider: {
                resolveProvider: true,
                triggerCharacters: ['.', ':', '<', '"', "'", '/', '$', '{']
            },
            hoverProvider: true,
            definitionProvider: true,
            referencesProvider: true,
            documentHighlightProvider: true,
            documentFormattingProvider: true,
            foldingRangeProvider: true,
            documentLinkProvider: {
                resolveProvider: false
            },
            selectionRangeProvider: true,
            linkedEditingRangeProvider: true,
            inlayHintProvider: {
                resolveProvider: false
            },
            semanticTokensProvider: {
                legend: {
                    tokenTypes: [...SEMANTIC_TOKEN_TYPES],
                    tokenModifiers: [...SEMANTIC_TOKEN_MODIFIERS]
                },
                full: true,
                range: false
            },
            callHierarchyProvider: true,
            typeHierarchyProvider: true,
            implementationProvider: true,
            typeDefinitionProvider: true,
            codeLensProvider: {
                resolveProvider: false
            },
            documentSymbolProvider: true,
            workspaceSymbolProvider: true,
            codeActionProvider: {
                codeActionKinds: [
                    CodeActionKind.QuickFix,
                    CodeActionKind.Refactor,
                    CodeActionKind.RefactorExtract,
                    CodeActionKind.Source,
                    CodeActionKind.SourceOrganizeImports
                ]
            },
            signatureHelpProvider: {
                triggerCharacters: ['(', ','],
                retriggerCharacters: [',']
            },
            renameProvider: {
                prepareProvider: true
            }
        }
    };

    if (hasWorkspaceFolderCapability) {
        result.capabilities.workspace = {
            workspaceFolders: {
                supported: true
            }
        };
    }

    return result;
});

connection.onInitialized(() => {
    if (hasConfigurationCapability) {
        connection.client.register(DidChangeConfigurationNotification.type, undefined);
    }
    connection.client.register(DidChangeWatchedFilesNotification.type, undefined);
    connection.console.log('VJ Language Server initialized');
    void rebuildWorkspaceSymbolIndex().then(count => {
        connection.console.log(`Workspace symbol index: ${count} .vj file(s).`);
    });
});

function indexVjUriFromText(uri: string, text: string): void {
    const ast = parser.parse(text).ast;
    workspaceSymbolIndex.set(uri, collectIndexableSymbolsFromAst(uri, ast));
}

function indexVjUriFromDisk(uri: string): void {
    const fsPath = URI.parse(uri).fsPath;
    const text = readVjFileForIndex(fsPath);
    if (text === null) {
        workspaceSymbolIndex.delete(uri);
        return;
    }
    indexVjUriFromText(uri, text);
}

async function rebuildWorkspaceSymbolIndex(): Promise<number> {
    workspaceSymbolIndex.clear();
    if (!hasWorkspaceFolderCapability) {
        return 0;
    }
    const folders = await connection.workspace.getWorkspaceFolders();
    if (!folders) {
        return 0;
    }
    let fileCount = 0;
    for (const folder of folders) {
        const root = URI.parse(folder.uri).fsPath;
        for (const fsPath of listVjFilesUnder(root)) {
            const uri = URI.file(fsPath).toString();
            indexVjUriFromDisk(uri);
            fileCount++;
        }
    }
    return fileCount;
}

// ============================================================================
// Configuration
// ============================================================================

connection.onDidChangeConfiguration(change => {
    if (hasConfigurationCapability) {
        documentSettings.clear();
    } else {
        globalSettings = <VJSettings>(
            (change.settings.vj || defaultSettings)
        );
    }
    documents.all().forEach(validateDocument);
});

function getDocumentSettings(resource: string): Thenable<VJSettings> {
    if (!hasConfigurationCapability) {
        return Promise.resolve(globalSettings);
    }
    let result = documentSettings.get(resource);
    if (!result) {
        result = connection.workspace.getConfiguration({
            scopeUri: resource,
            section: 'vj'
        });
        documentSettings.set(resource, result);
    }
    return result;
}

// ============================================================================
// Document Lifecycle
// ============================================================================

documents.onDidOpen(e => {
    validateDocument(e.document);
});

documents.onDidClose(e => {
    documentSettings.delete(e.document.uri);
    symbolTables.delete(e.document.uri);
    importedSymbolBindings.delete(e.document.uri);
    parseStates.delete(e.document.uri);
});

connection.onDidChangeWatchedFiles(async (params) => {
    const changes = params.changes.filter(change =>
        change.type === FileChangeType.Changed ||
        change.type === FileChangeType.Created ||
        change.type === FileChangeType.Deleted
    );

    if (changes.length === 0) {
        return;
    }

    const vjChanges = changes.filter(change => change.uri.endsWith('.vj'));

    if (vjChanges.length === 0) {
        return;
    }

    // Remove stale state for deleted files so future opens are parsed from disk.
    for (const change of vjChanges) {
        if (change.type === FileChangeType.Deleted) {
            symbolTables.delete(change.uri);
            importedSymbolBindings.delete(change.uri);
            workspaceSymbolIndex.delete(change.uri);
            parseStates.delete(change.uri);
        } else {
            // Keep closed-file workspace index fresh.
            if (!documents.get(change.uri)) {
                indexVjUriFromDisk(change.uri);
            }
        }
    }

    // Refresh every open document when workspace .vj files change so:
    // - diagnostics are recalculated from updated imported module content
    // - definitions/references reflect fresh text from changed files without restart
    const openDocuments = documents.all();
    for (const openDocument of openDocuments) {
        await validateDocument(openDocument);
    }

    connection.console.log(
        `Refreshed ${openDocuments.length} open documents for ${vjChanges.length} file-system change(s).`
    );
});

documents.onDidChangeContent(change => {
    validateDocument(change.document);
});

async function validateDocument(textDocument: TextDocument): Promise<void> {
    try {
        const settings = await getDocumentSettings(textDocument.uri);
        refreshCanonicalMetadata(settings);
        const text = textDocument.getText();

        // Parse (top-level incremental when prior state exists) and build symbol table
        const previous = parseStates.get(textDocument.uri);
        const parseResult = parser.parseIncremental(text, previous);
        parseStates.set(textDocument.uri, { text, result: parseResult });
        const bindings = buildImportedSymbolBindings(parseResult.ast, textDocument.uri);
        importedSymbolBindings.set(textDocument.uri, bindings);

        const symbolTable = new VJSymbolTable();
        symbolTable.setImportedReturnTypes(
            collectImportedReturnTypes(bindings, textDocument.uri)
        );
        symbolTable.setImportedValueTypes(
            collectImportedValueTypes(bindings, textDocument.uri)
        );
        const importedMethodMetadata = collectImportedMethodMetadata(bindings, textDocument.uri);
        symbolTable.setImportedMethodMetadata(
            importedMethodMetadata.methods,
            importedMethodMetadata.typeParameters
        );
        symbolTable.buildFromAST(parseResult.ast);
        symbolTables.set(textDocument.uri, symbolTable);
        workspaceSymbolIndex.set(
            textDocument.uri,
            collectIndexableSymbolsFromAst(textDocument.uri, parseResult.ast)
        );

        const importedExportedNames = collectImportedModuleExportedNames(parseResult.ast, textDocument.uri);

        // Collect diagnostics
        const diagnostics = new VJDiagnostics(settings.maxNumberOfProblems);
        const problems = diagnostics.analyzeWithExternalNames(parseResult, symbolTable, importedExportedNames);
        problems.push(
            ...collectReexportCollisionDiagnostics(
                parseResult.ast,
                textDocument.uri,
                resolveImportPath,
                loadModuleAstCached
            )
        );

        connection.sendDiagnostics({
            uri: textDocument.uri,
            diagnostics: problems
        });
    } catch (error) {
        connection.console.error(`Error validating document: ${error}`);
        importedSymbolBindings.delete(textDocument.uri);
        // Send empty diagnostics on error to avoid stale errors
        connection.sendDiagnostics({
            uri: textDocument.uri,
            diagnostics: []
        });
    }
}

// ============================================================================
// Completion
// ============================================================================

connection.onCompletion((params: TextDocumentPositionParams): CompletionItem[] => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return [];

    const text = document.getText();
    const offset = document.offsetAt(params.position);
    const symbolTable = symbolTables.get(params.textDocument.uri);

    const items: CompletionItem[] = [];

    // Get context (what's before cursor)
    const fullLineText = text.substring(
        text.lastIndexOf('\n', offset - 1) + 1,
        offset
    );
    // Inside `...${expr` (including multiline templates), complete against the expression prefix.
    const interpolationPrefix = parseOpenInterpolationPrefixAt(text, offset);
    const insideInterpolation = interpolationPrefix !== null;
    const lineText = insideInterpolation ? interpolationPrefix! : fullLineText;

    // Import completions do not apply inside template interpolations.
    if (!insideInterpolation) {
        // Import path completion: from "std.… / express/… / ./…
        const importPathItems = collectImportPathCompletions(
            params.textDocument.uri,
            fullLineText
        );
        if (importPathItems) {
            return importPathItems;
        }

        // Named import members: import { | } from "express/request"
        const namedImportItems = collectNamedImportCompletions(
            params.textDocument.uri,
            text,
            offset
        );
        if (namedImportItems) {
            return namedImportItems;
        }
    }

    // Enum variants: Color:: / Color::Re (local or imported)
    const enumItems = collectEnumVariantCompletions(
        symbolTable,
        params.textDocument.uri,
        lineText
    );
    if (enumItems) {
        return enumItems;
    }

    // Generic type arguments: Foo< / identity<in / Box<T,
    const genericItems = collectGenericTypeArgCompletions(symbolTable, lineText);
    if (genericItems) {
        return genericItems;
    }

    // Type annotations: name: / ) -> / as  (not inside ${…})
    if (!insideInterpolation) {
        const typeAnnoItems = collectTypeAnnotationCompletions(
            symbolTable,
            params.textDocument.uri,
            lineText
        );
        if (typeAnnoItems) {
            return typeAnnoItems;
        }
    }

    // Indexed member: points[0]. / items[i].fi
    const indexedReceiver = parseIndexedMemberReceiver(lineText);
    if (indexedReceiver && symbolTable) {
        const indexedFields =
            collectIndexedStructFieldCompletions(
                symbolTable,
                params.textDocument.uri,
                indexedReceiver.root,
                indexedReceiver.partial
            ) || [];
        const elemType = arrayElementTypeName(
            symbolTable.getBindingType(indexedReceiver.root)
        );
        const indexedMethods = elemType
            ? collectImplMethodCompletionsForType(
                  params.textDocument.uri,
                  text,
                  normalizeStructTypeName(elemType) || elemType,
                  indexedReceiver.partial,
                  `${indexedReceiver.root}[]`
              )
            : [];
        const indexedItems = indexedFields.concat(indexedMethods);
        if (indexedItems.length > 0) {
            return indexedItems;
        }
    }

    // Member completion: module-alias exports, struct fields, or chains
    // (req.route. / mod.Request. / mod.Request.route. / value?.)
    const memberMatch = lineText.match(
        /([a-zA-Z_]\w*(?:\([^)]*\))?(?:\?\.[a-zA-Z_]\w*|\.[a-zA-Z_]\w*)*)\??\.\s*([a-zA-Z_]\w*)?$/
    );
    if (memberMatch) {
        const rawReceiver = memberMatch[1];
        // `a?.b` → `a.b` for type resolution; nullability is peeled in
        // normalizeStructTypeName / binding types (`Leaf?`).
        const receiver = rawReceiver.replace(/\?/g, '');
        const partial = memberMatch[2] || '';
        if (!receiver.includes('.')) {
            const moduleItems = collectModuleAliasMemberCompletions(
                params.textDocument.uri,
                lineText
            );
            if (moduleItems) {
                return moduleItems;
            }
        }
        // Struct fields + impl methods (local or imported concrete type).
        // Position on the receiver root so match-arm subject shadows resolve.
        const receiverRoot = rawReceiver.split(/[.?]/)[0]?.replace(/\(.*$/, '') || receiver;
        const receiverRootStart = Math.max(0, lineText.lastIndexOf(receiverRoot));
        const receiverRootPos = {
            line: params.position.line,
            character: receiverRootStart + Math.max(0, receiverRoot.length - 1)
        };
        const fieldItems =
            collectStructFieldCompletions(
                symbolTable,
                params.textDocument.uri,
                receiver,
                partial,
                receiverRootPos
            ) || [];
        const methodItems =
            collectImplMethodCompletions(
                symbolTable,
                params.textDocument.uri,
                text,
                receiver,
                partial
            ) || [];
        const interfaceItems =
            collectInterfaceMethodCompletions(
                symbolTable,
                params.textDocument.uri,
                text,
                receiver,
                partial
            ) || [];
        const seenLabels = new Set(
            fieldItems.concat(methodItems).map(i => i.label)
        );
        const dedupedInterface = interfaceItems.filter(i => {
            if (seenLabels.has(i.label)) {
                return false;
            }
            seenLabels.add(i.label);
            return true;
        });
        const memberItems = fieldItems.concat(methodItems).concat(dedupedInterface);
        if (memberItems.length > 0) {
            return memberItems;
        }
        return [];
    }

    // Keyword completions — keep aligned with shipped product keywords
    // Inside interpolations, skip declaration/module keywords that are rarely useful.
    const keywords = insideInterpolation
        ? ['true', 'false', 'null', 'undefined', 'this', 'await']
        : [
            // Control flow
            'if', 'else', 'elif', 'while', 'for', 'break', 'continue', 'return', 'match', 'defer',
            // Concurrency (Closed 2026-07-31; Promise API is std.promise)
            'async', 'await',
            // Error handling
            'try', 'catch', 'finally', 'throw',
            // Declarations
            'func', 'struct', 'enum', 'interface', 'type', 'let', 'const', 'mut', 'mod', 'pub',
            // Modules
            'import', 'export', 'from', 'as',
            // Literals
            'true', 'false', 'null', 'undefined',
            // Object
            'this', 'super', 'in'
        ];

    for (const kw of keywords) {
        if (kw.startsWith(getWordAtPosition(lineText))) {
            items.push({
                label: kw,
                kind: CompletionItemKind.Keyword,
                detail: 'keyword'
            });
        }
    }

    // Type completions — product surface (no language Map/Set/Promise)
    if (!insideInterpolation) {
        const types = [
            'int', 'float', 'string', 'bool', 'void', 'any', 'object', 'unknown'
        ];

        for (const t of types) {
            if (t.startsWith(getWordAtPosition(lineText))) {
                items.push({
                    label: t,
                    kind: CompletionItemKind.TypeParameter,
                    detail: 'type'
                });
            }
        }
    }

    // Symbol completions from symbol table
    if (symbolTable) {
        const symbols = symbolTable.getAllSymbols();
        for (const sym of symbols) {
            // Prefer short names; skip Enum::Variant entries in general list
            // (those are offered via Enum:: context).
            if (sym.name.includes('::')) {
                continue;
            }
            if (sym.name.startsWith(getWordAtPosition(lineText))) {
                items.push({
                    label: sym.name,
                    kind: symbolKindToCompletionKind(sym.kind),
                    detail: sym.type || sym.kind,
                    documentation: sym.documentation
                });
            }
        }
    }

    // Global builtin completions only. Module APIs come from imports / std.*.
    const builtins = [
        { name: 'print', signature: 'print(value: any) -> void', doc: 'Print value to stdout' },
        { name: 'println', signature: 'println(value: any) -> void', doc: 'Print value with newline' },
        { name: 'eprint', signature: 'eprint(value: any) -> void', doc: 'Print value to stderr' },
        { name: 'eprintln', signature: 'eprintln(value: any) -> void', doc: 'Print value to stderr with newline' },
        { name: 'flush', signature: 'flush() -> void', doc: 'Flush stdout buffer' },
        { name: 'clear', signature: 'clear() -> void', doc: 'Clear screen (ANSI escape codes)' },
        { name: 'readln', signature: 'readln() -> string', doc: 'Read line from stdin' },
        { name: 'len', signature: 'len(collection: any) -> int', doc: 'Get length of collection' },
        { name: 'assert', signature: 'assert(condition: bool, message?: string) -> void', doc: 'Assert condition is true' },
        { name: 'str', signature: 'str(value: any) -> string', doc: 'Convert value to string' },
    ];

    for (const fn of builtins) {
        if (!isPublicBuiltinName(fn.name)) continue;
        if (fn.name.startsWith(getWordAtPosition(lineText))) {
            items.push({
                label: fn.name,
                kind: CompletionItemKind.Function,
                detail: fn.signature,
                documentation: fn.doc,
                insertText: fn.name + '($1)',
                insertTextFormat: 2 // Snippet
            });
        }
    }

    // Canonical compiler metadata is an additional source of truth for
    // closed/generated artifacts. It is intentionally additive: live source
    // symbols and language builtins keep their existing precedence.
    const metadataPrefix = getWordAtPosition(lineText);
    for (const entry of metadataCompletionNames(canonicalMetadata, metadataPrefix)) {
        items.push({
            label: entry.label,
            kind: entry.kind === 'type' ? CompletionItemKind.Struct : CompletionItemKind.Function,
            detail: entry.detail
        });
    }

    return items;
});

connection.onCompletionResolve((item: CompletionItem): CompletionItem => {
    // Add additional info when item is selected
    return item;
});

// ============================================================================
// Hover
// ============================================================================

connection.onHover((params: TextDocumentPositionParams): Hover | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    const text = document.getText();
    const offset = document.offsetAt(params.position);
    const access = getQualifiedAccessAtOffset(text, offset);
    if (!access) return null;

    const word = access.name;

    const canonicalHover = metadataHover(canonicalMetadata, word);
    if (canonicalHover) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: canonicalHover
            }
        };
    }

    // Enum variant: Color::Red
    if (access.onMember && access.object && access.separator === '::') {
        const enumHover = hoverForEnumVariant(symbolTable, access.object, access.name);
        if (enumHover) {
            return enumHover;
        }
    }

    // Module-alias member: net.serverReply / express.Request.route
    if (access.onMember && access.object && access.separator !== '::') {
        const deepHover = hoverForModuleAliasChain(
            params.textDocument.uri,
            access.object,
            access.name
        );
        if (deepHover) {
            return deepHover;
        }
        const importedHover = hoverForImportedExport(
            params.textDocument.uri,
            access.object,
            access.name
        );
        if (importedHover) {
            return importedHover;
        }
        const methodHover = hoverForMethodCall(
            params.textDocument.uri,
            text,
            access.object,
            access.name
        );
        if (methodHover) {
            return methodHover;
        }
    }

    // Look up local / retained binding (locals survive function-scope pop).
    // Same-name locals in different functions must use the cursor position.
    if (symbolTable) {
        const symbol =
            symbolTable.lookupCompletedAtPosition(
                word,
                params.position.line,
                params.position.character
            ) || symbolTable.lookupCompleted(word);
        if (symbol) {
            const contents: string[] = [];
            const bindingType =
                symbolTable.getBindingTypeAtPosition(
                    word,
                    params.position.line,
                    params.position.character
                ) ||
                symbol.type;

            // Type signature
            if (symbol.signature) {
                contents.push('```vj\n' + symbol.signature + '\n```');
            } else if (bindingType && bindingType !== 'unknown') {
                contents.push('```vj\n' + symbol.name + ': ' + bindingType + '\n```');
            } else if (symbol.type) {
                contents.push('```vj\n' + symbol.name + ': ' + symbol.type + '\n```');
            }

            // Documentation
            if (symbol.documentation) {
                contents.push(symbol.documentation);
            }

            return {
                contents: {
                    kind: MarkupKind.Markdown,
                    value: contents.join('\n\n')
                }
            };
        }
    }

    // Named import / module alias identifier
    const importHover = hoverForImportedExport(params.textDocument.uri, word, null);
    if (importHover) {
        return importHover;
    }

    // Built-in function info
    const funcInfo = getBuiltinFunctionInfo(word);
    if (funcInfo) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: funcInfo
            }
        };
    }

    // Built-in type info
    const typeInfo = getBuiltinTypeInfo(word);
    if (typeInfo) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: typeInfo
            }
        };
    }

    // Built-in constant / value info
    const valueInfo = getBuiltinValueInfo(word);
    if (valueInfo) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: valueInfo
            }
        };
    }

    // Keywords
    const keywordInfo = getKeywordInfo(word);
    if (keywordInfo) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: keywordInfo
            }
        };
    }

    return null;
});

/** Hover for `EnumName::Variant`. */
function hoverForEnumVariant(
    symbolTable: VJSymbolTable | undefined,
    enumName: string,
    variantName: string
): Hover | null {
    if (!symbolTable) {
        return null;
    }
    const qualified = symbolTable.lookupCompleted(`${enumName}::${variantName}`);
    if (qualified) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: '```vj\n' + `${enumName}::${variantName}` + '\n```'
            }
        };
    }
    const enumSym = symbolTable.lookupCompleted(enumName);
    if (enumSym?.kind === 'enum') {
        const member = (enumSym.children || []).find(c => c.name === variantName);
        if (member) {
            return {
                contents: {
                    kind: MarkupKind.Markdown,
                    value: '```vj\n' + `${enumName}::${variantName}` + '\n```'
                }
            };
        }
    }
    return null;
}

/** Go-to-definition for `EnumName::Variant`. */
function definitionForEnumVariant(
    symbolTable: VJSymbolTable | undefined,
    documentUri: string,
    enumName: string,
    variantName: string
): Location | null {
    if (!symbolTable) {
        return null;
    }
    const qualified = symbolTable.lookupCompleted(`${enumName}::${variantName}`);
    const memberLoc = qualified?.location
        || (symbolTable.lookupCompleted(enumName)?.children || [])
            .find(c => c.name === variantName)?.location;
    if (!memberLoc) {
        return null;
    }
    return Location.create(
        memberLoc.uri || documentUri,
        Range.create(
            Position.create(memberLoc.line, memberLoc.column),
            Position.create(memberLoc.line, memberLoc.column + variantName.length)
        )
    );
}

/**
 * Hover for deep module-alias chains: `express.Request.route` (object may be dotted).
 * Returns null for single-segment `alias.member` (handled by hoverForImportedExport).
 */
function hoverForModuleAliasChain(
    documentUri: string,
    object: string,
    fieldName: string
): Hover | null {
    if (!object.includes('.')) {
        return null;
    }
    const alias = object.split('.')[0];
    const binding = importedSymbolBindings.get(documentUri)?.get(alias);
    if (!binding || !(binding.name === 'default' || binding.resolveToModule)) {
        return null;
    }
    const targetUri = resolveModuleAliasTargetUri(documentUri, binding);
    if (!targetUri) {
        return null;
    }
    const bindings = importedSymbolBindings.get(documentUri);
    const structType = resolveModuleAliasReceiverStructType(
        object,
        bindings,
        (modulePath) => resolveImportPath(modulePath, documentUri),
        loadModuleAstCached,
        resolveExportedStructType
    );
    if (!structType) {
        return null;
    }
    const ast = loadModuleAstCached(targetUri);
    if (!ast) {
        return null;
    }
    const fields = collectExportedStructFieldsFromAST(ast, structType);
    const field = fields?.find(f => f.name === fieldName);
    if (!field) {
        return null;
    }
    const qualified = `${object}.${fieldName}`;
    const body = field.type && field.type !== 'unknown'
        ? '```vj\n' + `${qualified}: ${field.type}` + '\n```'
        : `\`${qualified}\``;
    return {
        contents: {
            kind: MarkupKind.Markdown,
            value: [body, `Field on \`${structType}\` from \`${binding.modulePath}\``].join('\n\n')
        }
    };
}

/** Go-to-definition for `alias.Struct.field` (object may be dotted). */
function definitionForModuleAliasChain(
    documentUri: string,
    object: string,
    fieldName: string
): Location | null {
    const parts = object.split('.');
    const alias = parts[0];
    const binding = importedSymbolBindings.get(documentUri)?.get(alias);
    if (!binding || !(binding.name === 'default' || binding.resolveToModule)) {
        return null;
    }
    const targetUri = resolveModuleAliasTargetUri(documentUri, binding);
    if (!targetUri) {
        return null;
    }
    const ast = loadModuleAstCached(targetUri);
    if (!ast) {
        return null;
    }

    // alias.ExportName — jump to the export (same as shallow path, but object may be alias only)
    if (parts.length === 1) {
        return null;
    }

    // Cursor on field of alias.Struct[.field*]
    const bindings = importedSymbolBindings.get(documentUri);
    const structType = resolveModuleAliasReceiverStructType(
        object,
        bindings,
        (modulePath) => resolveImportPath(modulePath, documentUri),
        loadModuleAstCached,
        resolveExportedStructType
    );
    if (!structType) {
        return null;
    }
    const fieldLoc = findExportedStructFieldLocation(ast, structType, fieldName);
    if (!fieldLoc) {
        return null;
    }
    return Location.create(
        targetUri,
        Range.create(
            Position.create(fieldLoc.line, fieldLoc.column),
            Position.create(fieldLoc.line, fieldLoc.column + fieldName.length)
        )
    );
}

/** Location of a field inside `export struct StructName { … }` (0-based). */
function findExportedStructFieldLocation(
    ast: ASTNode,
    structName: string,
    fieldName: string
): { line: number; column: number } | null {
    return findStructFieldLocation(ast, structName, fieldName, true);
}

/** Location of a field inside a local or exported `struct StructName { … }` (0-based). */
function findStructFieldLocation(
    ast: ASTNode,
    structName: string,
    fieldName: string,
    exportedOnly = false
): { line: number; column: number } | null {
    let found: { line: number; column: number } | null = null;
    const considerStruct = (structNode: ASTNode): void => {
        if (found || structNode.type !== 'StructDeclaration' || structNode.name !== structName) {
            return;
        }
        for (const field of structNode.children || []) {
            if (field.type === 'StructField' && field.name === fieldName && field.location) {
                found = {
                    line: field.location.start.line - 1,
                    column: field.location.start.column - 1
                };
                return;
            }
        }
    };
    const visit = (node: ASTNode): void => {
        if (found) {
            return;
        }
        if (exportedOnly) {
            if (node.type === 'ExportDeclaration' && node.children) {
                for (const child of node.children) {
                    considerStruct(child);
                }
            }
        } else if (node.type === 'StructDeclaration') {
            considerStruct(node);
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);
    return found;
}

/**
 * Go-to-definition for `receiver.field` when `receiver` is a local binding whose
 * type is a (possibly applied) struct — including match type-pattern narrowing.
 */
function definitionForStructFieldMember(
    documentUri: string,
    documentText: string,
    receiverExpr: string,
    fieldName: string,
    position: { line: number; character: number }
): Location | null {
    if (!receiverExpr || receiverExpr.includes('.') || !fieldName) {
        return null;
    }
    const symbolTable = symbolTables.get(documentUri);
    if (!symbolTable) {
        return null;
    }
    const receiverType =
        symbolTable.getBindingTypeAtPosition(receiverExpr, position.line, position.character) ||
        symbolTable.getBindingType(receiverExpr);
    if (!receiverType || receiverType === 'unknown' || receiverType === 'any') {
        return null;
    }
    const owner = receiverType.includes('<')
        ? receiverType.slice(0, receiverType.indexOf('<')).trim()
        : receiverType.trim().replace(/\?+$/, '');
    if (!owner) {
        return null;
    }
    const ast = parser.parse(documentText).ast;
    const fieldLoc = findStructFieldLocation(ast, owner, fieldName);
    if (!fieldLoc) {
        return null;
    }
    return Location.create(
        documentUri,
        Range.create(
            Position.create(fieldLoc.line, fieldLoc.column),
            Position.create(fieldLoc.line, fieldLoc.column + fieldName.length)
        )
    );
}

/** Hover for a named import, module alias, or alias.member export. */
function hoverForImportedExport(
    documentUri: string,
    localName: string,
    memberName: string | null
): Hover | null {
    // Deep chains are handled separately.
    if (localName.includes('.')) {
        return null;
    }
    const binding = importedSymbolBindings.get(documentUri)?.get(localName);
    if (!binding) {
        return null;
    }

    const isModuleAlias = binding.name === 'default' || !!binding.resolveToModule;

    if (memberName) {
        if (!isModuleAlias) {
            return null;
        }
        const targetUri = resolveModuleAliasTargetUri(documentUri, binding);
        if (!targetUri) {
            return null;
        }
        const info = collectExportedDeclarationsFromModule(targetUri).get(memberName);
        if (!info) {
            return null;
        }
        const body = info.signature
            ? '```vj\n' + info.signature + '\n```'
            : `\`${localName}.${memberName}\``;
        const doc = loadExportDocComment(targetUri, memberName);
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: [body, doc, `Export from \`${binding.modulePath}\``]
                    .filter(Boolean)
                    .join('\n\n')
            }
        };
    }

    if (isModuleAlias) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: `**module** \`${localName}\` → \`${binding.modulePath}\``
            }
        };
    }

    const targetUri = resolveImportPath(binding.modulePath, documentUri);
    if (!targetUri) {
        return null;
    }
    const exportName = binding.name || localName;
    const info = collectExportedDeclarationsFromModule(targetUri).get(exportName);
    const doc = loadExportDocComment(targetUri, exportName);
    if (info?.signature) {
        return {
            contents: {
                kind: MarkupKind.Markdown,
                value: ['```vj\n' + info.signature + '\n```', doc, `Named import from \`${binding.modulePath}\``]
                    .filter(Boolean)
                    .join('\n\n')
            }
        };
    }
    return {
        contents: {
            kind: MarkupKind.Markdown,
            value: [`\`${exportName}\` from \`${binding.modulePath}\``, doc]
                .filter(Boolean)
                .join('\n\n')
        }
    };
}

function collectImportedReturnTypes(
    bindings: Map<string, ImportedSymbolBinding>,
    documentUri: string
): Map<string, string> {
    const exportedFunctions = (moduleUri: string, exportName: string): ExportedDeclarationInfo[] => {
        const visit = (uri: string, name: string, seen: Set<string>): ExportedDeclarationInfo[] => {
            const key = `${uri}#${name}`;
            if (seen.has(key)) return [];
            seen.add(key);
            const ast = loadModuleAstCached(uri);
            if (!ast) return [];
            const direct = collectExportedFunctionOverloadsFromAST(ast, name);
            if (direct.length > 0) return direct;
            for (const node of ast.children || []) {
                if (node.type !== 'ExportDeclaration' || !node.value) continue;
                const targetUri = resolveImportPath(node.value, uri);
                if (!targetUri) continue;
                const specifiers = node.children || [];
                if (specifiers.some(
                    child => child.type === 'ExportNamespaceSpecifier' &&
                        (!child.name || child.name === '*')
                )) {
                    const found = visit(targetUri, name, seen);
                    if (found.length > 0) return found;
                }
                for (const child of specifiers) {
                    if (child.type !== 'ExportSpecifier') continue;
                    const publicName = child.value || child.name;
                    if (publicName !== name || !child.name) continue;
                    const found = visit(targetUri, child.name, seen);
                    if (found.length > 0) return found;
                }
            }
            return [];
        };
        return visit(moduleUri, exportName, new Set<string>());
    };
    const result = new Map<string, string>();
    for (const [localName, binding] of bindings) {
        const targetUri = resolveImportPath(binding.modulePath, documentUri);
        if (!targetUri) {
            continue;
        }

        const isModuleAlias = binding.name === 'default' || !!binding.resolveToModule;
        if (isModuleAlias) {
            const moduleUri = resolveModuleAliasTargetUri(documentUri, binding) || targetUri;
            // boxes.makeBox → key "boxes.makeBox"
            for (const info of collectExportedDeclarationsFromModule(moduleUri).values()) {
                if (info.kind === 'function' && info.returnType && info.returnType !== 'void') {
                    result.set(`${localName}.${info.name}`, info.returnType);
                }
            }
            continue;
        }

        const exportName = binding.name || localName;
        const functions = exportedFunctions(targetUri, exportName);
        const info = functions.find(item => item.returnType && item.returnType !== 'void');
        if (info?.returnType) {
            result.set(localName, info.returnType);
        }
    }
    return result;
}

function collectImportedMethodMetadata(
    bindings: Map<string, ImportedSymbolBinding>,
    documentUri: string
): {
    methods: Map<string, Map<string, string>>;
    typeParameters: Map<string, string[]>;
} {
    const methods = new Map<string, Map<string, string>>();
    const typeParameters = new Map<string, string[]>();
    for (const binding of bindings.values()) {
        if (binding.name === 'default' || binding.resolveToModule) continue;
        const targetUri = resolveImportPath(binding.modulePath, documentUri);
        if (!targetUri) continue;
        const owner = binding.name || '';
        if (!owner) continue;
        const origin = resolveExportedStructOrigin(targetUri, owner);
        const originUri = origin?.moduleUri || targetUri;
        const originName = origin?.typeExportName || owner;
        const ast = loadModuleAstCached(originUri);
        if (!ast) continue;
        const exported = resolveExportedStructType(targetUri, owner);
        if (exported) {
            typeParameters.set(owner, [...exported.typeParameters]);
        }
        const entries = new Map<string, string>();
        for (const decl of collectImplMethodsForReceivers(ast, new Set([originName]))) {
            const method = findImplMethodFunction(ast, decl.name, new Set([originName]));
            const info = method ? declarationInfoFromMethodFunction(method) : null;
            if (info?.returnType) entries.set(decl.name, info.returnType);
        }
        if (entries.size > 0) methods.set(owner, entries);
    }
    return { methods, typeParameters };
}

function collectImportedValueTypes(
    bindings: Map<string, ImportedSymbolBinding>,
    documentUri: string
): Map<string, string> {
    const result = new Map<string, string>();
    for (const [localName, binding] of bindings) {
        const targetUri = resolveImportPath(binding.modulePath, documentUri);
        if (!targetUri) {
            continue;
        }

        const isModuleAlias = binding.name === 'default' || !!binding.resolveToModule;
        if (isModuleAlias) {
            for (const info of collectExportedDeclarationsFromModule(targetUri).values()) {
                if (info.valueType) {
                    result.set(`${localName}.${info.name}`, info.valueType);
                }
            }
            continue;
        }

        const exportName = binding.name || localName;
        const info = collectExportedDeclarationsFromModule(targetUri).get(exportName);
        if (info?.valueType) {
            result.set(localName, info.valueType);
        }
    }
    return result;
}

function loadExportDocComment(moduleUri: string, exportName: string): string | null {
    try {
        const fs = require('fs');
        const content = fs.readFileSync(URI.parse(moduleUri).fsPath, 'utf8');
        const pos = findSymbolInFile(content, exportName);
        if (!pos) {
            return null;
        }
        return extractDocCommentAbove(content, pos.line);
    } catch {
        return null;
    }
}

// ============================================================================
// Go to Definition
// ============================================================================

/**
 * Get the import path string at the cursor position, if any.
 * Returns the path content (without quotes) if the cursor is on a string
 * that looks like an import path, or null otherwise.
 */
function getImportPathAtPosition(document: TextDocument, position: Position): { path: string; line: number } | null {
    const text = document.getText();
    const lineText = text.split('\n')[position.line];
    if (!lineText) return null;

    // Check if this line has an import statement
    const importMatch = lineText.match(/^\s*import\s+.*?(?:from\s+)?["']([^"']+)["']/);
    if (!importMatch) return null;

    const pathStr = importMatch[1];
    const pathStart = lineText.indexOf(pathStr);
    const pathEnd = pathStart + pathStr.length;

    // Check if cursor is within the path string (include the quotes)
    if (position.character >= pathStart - 1 && position.character <= pathEnd + 1) {
        return { path: pathStr, line: position.line };
    }

    return null;
}

/**
 * Get the imported symbol name at the cursor position, and its source module path.
 * e.g., for `import { add, subtract } from "./math_ops"` with cursor on `add`,
 * returns { name: 'add', modulePath: './math_ops' }.
 */
function getImportedSymbolAtPosition(document: TextDocument, position: Position, word: string): ImportedSymbolBinding | null {
    const text = document.getText();
    const lines = text.split('\n');
    const directBinding = importedSymbolBindings.get(document.uri)?.get(word);
    if (directBinding) {
        return directBinding;
    }

    // Search all import lines for this symbol
    for (const line of lines) {
        // Named import: import { foo, bar } from "path"
        const namedMatch = line.match(/^\s*(?:import|use)\s*\{([^}]+)\}\s*from\s*["']([^"']+)["']/);
        if (namedMatch) {
            const names = namedMatch[1].split(',').map(n => {
                const parts = n.trim().split(/\s+as\s+/);
                return { original: parts[0].trim(), alias: parts[1]?.trim() };
            });
            const found = names.find(n => (n.alias || n.original) === word);
            if (found) {
                return { name: found.original, modulePath: namedMatch[2] };
            }
        }

        // VJ-style module alias: import math::io as io
        const moduleAliasMatch = line.match(/^\s*(?:import|use)\s+([A-Za-z_][A-Za-z0-9_]*(?:(?:\.|::)[A-Za-z_][A-Za-z0-9_]*)*)\s+as\s+([A-Za-z_]\w*)\s*$/);
        if (moduleAliasMatch && moduleAliasMatch[2] === word) {
            return { name: moduleAliasMatch[1], modulePath: moduleAliasMatch[1], resolveToModule: true };
        }

        // VJ-style selective import: import math::io::{Foo as Bar}
        const selectiveMatch = line.match(/^\s*(?:import|use)\s+([A-Za-z_][A-Za-z0-9_]*(?:(?:\.|::)[A-Za-z_][A-Za-z0-9_]*)*)\s*::\s*\{([^}]+)\}\s*$/);
        if (selectiveMatch) {
            const names = selectiveMatch[2].split(',').map(n => {
                const parts = n.trim().split(/\s+as\s+/);
                return { original: parts[0].trim(), alias: parts[1]?.trim() };
            });
            const found = names.find(n => (n.alias || n.original) === word);
            if (found) {
                return { name: found.original, modulePath: selectiveMatch[1].trim() };
            }
        }

        // Default import: import name from "path" (or use)
        const defaultMatch = line.match(/^\s*(?:import|use)\s+([a-zA-Z_]\w*)\s+from\s*["']([^"']+)["']/);
        if (defaultMatch && defaultMatch[1] === word) {
            return { name: 'default', modulePath: defaultMatch[2] };
        }
    }

    return null;
}

/**
 * Resolve an import path to an absolute file URI.
 * Handles relative paths (./foo, ../bar) resolved from the importing file's directory.
 * Adds .vj extension if missing.
 */
function resolveImportPath(importPath: string, currentDocUri: string): string | null {
    const path = require('path');
    const fs = require('fs');

    const currentFilePath = URI.parse(currentDocUri).fsPath;
    const currentDir = path.dirname(currentFilePath);
    const normalizedImportPath = normalizeImportPath(importPath);

    // Relative import: ./foo or ../bar
    if (normalizedImportPath.startsWith('./') || normalizedImportPath.startsWith('../')) {
        let resolved = path.resolve(currentDir, normalizedImportPath);

        // Add .vj extension if not present
        if (!resolved.endsWith('.vj')) {
            if (fs.existsSync(resolved + '.vj')) {
                resolved = resolved + '.vj';
            } else if (fs.existsSync(resolved + '/index.vj')) {
                resolved = resolved + '/index.vj';
            } else if (fs.existsSync(resolved)) {
                // File exists without extension (unlikely but handle it)
            } else {
                resolved = resolved + '.vj';  // Default to .vj
            }
        }

        return URI.file(resolved).toString();
    }

    // Standard library / package paths: std.math, std/string, express/app, …
    if (!normalizedImportPath.startsWith('.')) {
        let resolved = path.resolve(currentDir, normalizedImportPath);
        if (!resolved.endsWith('.vj')) {
            if (fs.existsSync(resolved + '.vj')) {
                resolved = resolved + '.vj';
            } else if (fs.existsSync(resolved + '/index.vj')) {
                resolved = resolved + '/index.vj';
            }
        }
        if (fs.existsSync(resolved)) {
            return URI.file(resolved).toString();
        }

        const stdlibRoot = (normalizedImportPath.startsWith(`std${path.sep}`) ? installedStdlibRoot : null)
            ?? findWorkspaceStdlibRoot(currentFilePath);
        if (stdlibRoot) {
            let fromStdlib = path.join(stdlibRoot, normalizedImportPath);
            if (!fromStdlib.endsWith('.vj')) {
                if (fs.existsSync(fromStdlib + '.vj')) {
                    fromStdlib = fromStdlib + '.vj';
                } else if (fs.existsSync(path.join(fromStdlib, 'index.vj'))) {
                    fromStdlib = path.join(fromStdlib, 'index.vj');
                } else {
                    fromStdlib = fromStdlib + '.vj';
                }
            }
            if (fs.existsSync(fromStdlib)) {
                return URI.file(fromStdlib).toString();
            }
        }
    }

    return null;
}

/** Walk up from a source file to find repo `stdlib/` or `zig-out/stdlib/`. */
function findWorkspaceStdlibRoot(fromFile: string): string | null {
    const path = require('path');
    const fs = require('fs');
    let dir = path.dirname(fromFile);
    for (let i = 0; i < 16; i++) {
        const candidates = [
            path.join(dir, 'stdlib'),
            path.join(dir, 'zig-out', 'stdlib'),
        ];
        for (const candidate of candidates) {
            if (
                fs.existsSync(path.join(candidate, 'std')) ||
                fs.existsSync(path.join(candidate, 'express'))
            ) {
                return candidate;
            }
        }
        const parent = path.dirname(dir);
        if (parent === dir) {
            break;
        }
        dir = parent;
    }
    return null;
}

function collectImportedModuleExportedNames(root: ASTNode, currentDocUri: string): Set<string> {
    const names = new Set<string>();
    const visited = new Set<string>();

    const visit = (node: ASTNode): void => {
        if (node.type === 'ImportDeclaration' && node.value && node.children) {
            for (const child of node.children) {
                if (
                    child.type === 'ImportSpecifier' &&
                    child.name &&
                    !child.value &&
                    child.name === node.value
                ) {
                    const targetUri = resolveImportPath(child.name, currentDocUri);
                    if (!targetUri || visited.has(targetUri)) {
                        continue;
                    }

                    visited.add(targetUri);
                    collectExportedSymbolsFromModule(targetUri).forEach(exportedName => {
                        names.add(exportedName);
                    });
                }
            }
        }

        for (const child of node.children || []) {
            visit(child);
        }
    };

    visit(root);
    return names;
}

function collectExportedSymbolsFromModule(moduleUri: string): Set<string> {
    const fs = require('fs');
    const modulePath = URI.parse(moduleUri).fsPath;
    if (!fs.existsSync(modulePath)) {
        return new Set();
    }

    try {
        const source = fs.readFileSync(modulePath, 'utf8');
        const parseResult = parser.parse(source);
        const exportedNames = new Set<string>();
        collectExportedNamesFromAST(parseResult.ast, exportedNames);
        return exportedNames;
    } catch {
        return new Set();
    }
}

function collectExportedNamesFromAST(node: ASTNode, target: Set<string>): void {
        if (node.type === 'ExportDeclaration' && node.children) {
            for (const child of node.children) {
                if (child.type === 'ExportSpecifier') {
                    const exportedName = child.value || child.name;
                    if (exportedName) {
                        target.add(exportedName);
                    }
                    continue;
                }

            if (child.type === 'ExportDefaultDeclaration') {
                continue;
            }

            if (child.name) {
                target.add(child.name);
            }
        }

        return;
    }

    for (const child of node.children || []) {
        collectExportedNamesFromAST(child, target);
    }
}

/**
 * Find the line number where a symbol (function, variable, struct, etc.) is defined
 * in the target file's text content.
 */
function findSymbolInFile(fileContent: string, symbolName: string, preferredLine?: number): { line: number; column: number } | null {
    const lines = fileContent.split('\n');
    const matches: { line: number; column: number }[] = [];
    for (let i = 0; i < lines.length; i++) {
        const line = lines[i];

        // Match: func name(, let name, const name, struct name, enum name, etc.
        const patterns = [
            new RegExp(`\\b(?:func|fn)\\s+${escapeRegex(symbolName)}\\s*[(<]`),
            new RegExp(`\\b(?:let|const|var)\\s+(?:mut\\s+)?${escapeRegex(symbolName)}\\b`),
            new RegExp(`\\bstruct\\s+${escapeRegex(symbolName)}\\b`),
            new RegExp(`\\benum\\s+${escapeRegex(symbolName)}\\b`),
            new RegExp(`\\binterface\\s+${escapeRegex(symbolName)}\\b`),
            new RegExp(`\\bclass\\s+${escapeRegex(symbolName)}\\b`),
            new RegExp(`\\btype\\s+${escapeRegex(symbolName)}\\b`),
            // Also match export func name(
            new RegExp(`\\bexport\\s+(?:async\\s+)?(?:func|fn)\\s+${escapeRegex(symbolName)}\\s*[(<]`),
            new RegExp(`\\basync\\s+(?:func|fn)\\s+${escapeRegex(symbolName)}\\s*[(<]`),
            new RegExp(`\\bexport\\s+struct\\s+${escapeRegex(symbolName)}\\b`),
        ];

        for (const pattern of patterns) {
            const match = line.match(pattern);
            if (match) {
                const col = line.indexOf(symbolName, match.index);
                if (col >= 0) {
                    matches.push({ line: i, column: col });
                }
            }
        }
    }

    if (matches.length === 0) {
        return null;
    }

    if (preferredLine === undefined) {
        return matches[0];
    }

    let best = matches[0];
    let bestDistance = Math.abs(matches[0].line - preferredLine);

    for (const m of matches) {
        const distance = Math.abs(m.line - preferredLine);
        if (distance < bestDistance) {
            best = m;
            bestDistance = distance;
        }
    }

    return best;
}

function escapeRegex(s: string): string {
    return s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
}

/** True when `exportedName` is bound by `export * as exportedName from "…"`. */
function isModuleNamespaceExport(moduleUri: string, exportedName: string): boolean {
    const ast = loadModuleAstCached(moduleUri);
    if (!ast) return false;
    for (const node of ast.children || []) {
        if (node.type !== 'ExportDeclaration' || !node.value) continue;
        for (const child of node.children || []) {
            if (
                child.type === 'ExportNamespaceSpecifier' &&
                child.name === exportedName &&
                child.name !== '*'
            ) {
                return true;
            }
        }
    }
    return false;
}

/**
 * Origin module URI for a module-alias binding.
 * Follows named imports of `export * as name from "…"` to the re-export origin.
 */
function resolveModuleAliasTargetUri(
    documentUri: string,
    binding: ImportedSymbolBinding
): string | null {
    const targetUri = resolveImportPath(binding.modulePath, documentUri);
    if (!targetUri) return null;
    if (binding.name === 'default' || binding.name === binding.modulePath) {
        return targetUri;
    }
    if (!binding.resolveToModule) return targetUri;
    const ast = loadModuleAstCached(targetUri);
    if (!ast) return targetUri;
    for (const node of ast.children || []) {
        if (node.type !== 'ExportDeclaration' || !node.value) continue;
        for (const child of node.children || []) {
            if (
                child.type === 'ExportNamespaceSpecifier' &&
                child.name === binding.name &&
                child.name !== '*'
            ) {
                return resolveImportPath(node.value, targetUri) || targetUri;
            }
        }
    }
    return targetUri;
}

function buildImportedSymbolBindings(
    root: ASTNode,
    documentUri?: string
): Map<string, ImportedSymbolBinding> {
    const bindings = new Map<string, ImportedSymbolBinding>();

    const visit = (node: ASTNode): void => {
        if (node.type === 'ImportDeclaration') {
            const modulePath = node.value;
            if (!modulePath) {
                return;
            }

            for (const child of node.children || []) {
                if (child.type === 'ImportSpecifier') {
                    if (!child.name) continue;
                    const localName = child.name === 'default' ? child.value : (child.value || child.name);
                    if (!localName) continue;
                    let resolveToModule = false;
                    if (documentUri) {
                        const targetUri = resolveImportPath(modulePath, documentUri);
                        if (targetUri && isModuleNamespaceExport(targetUri, child.name)) {
                            resolveToModule = true;
                        }
                    }
                    bindings.set(localName, {
                        name: child.name,
                        modulePath,
                        ...(resolveToModule ? { resolveToModule: true } : {})
                    });
                } else if (child.type === 'ImportNamespaceSpecifier' && child.name) {
                    bindings.set(child.name, {
                        name: modulePath,
                        modulePath,
                        resolveToModule: true
                    });
                }
            }
        }

        for (const child of node.children || []) {
            visit(child);
        }
    };

    visit(root);
    return bindings;
}

function normalizeImportPath(importPath: string): string {
    if (importPath.startsWith('.') || importPath.startsWith('/') || /^[A-Za-z]:[\\/]/.test(importPath)) {
        return importPath;
    }

    const hasNamespaceSeparator = importPath.includes('::') || /[A-Za-z0-9_]+(?:\.[A-Za-z0-9_]+)+/.test(importPath);
    if (!hasNamespaceSeparator) {
        return importPath;
    }

    return importPath.split('::').join(require('path').sep).split('.').join(require('path').sep);
}

function installedStdlibDefinition(moduleUri: string, symbol: string, visited = new Set<string>()): Location | null {
    if (!installedStdlibRoot || visited.has(moduleUri)) return null;
    const fs = require('fs');
    const path = require('path');
    const file = URI.parse(moduleUri).fsPath;
    if (path.dirname(file) !== path.join(installedStdlibRoot, 'std')) return null;
    visited.add(moduleUri);
    const declarations = fs.readFileSync(file, 'utf8') as string;
    const position = findSymbolInFile(declarations, symbol);
    if (position) {
        return Location.create(moduleUri, Range.create(
            position.line, position.column, position.line, position.column + symbol.length
        ));
    }
    for (const line of declarations.split('\n')) {
        const reexport = /^export \{ (.+) \} from "([^"]+)"$/.exec(line);
        if (!reexport) continue;
        for (const binding of reexport[1].split(', ')) {
            const [original, alias] = binding.split(' as ');
            if ((alias ?? original) !== symbol) continue;
            const target = resolveImportPath(reexport[2], moduleUri);
            return target ? installedStdlibDefinition(target, original, visited) : null;
        }
    }
    return null;
}

connection.onDefinition((params: TextDocumentPositionParams): Definition | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const fs = require('fs');

    // 1. Check if cursor is on an import path string → navigate to file
    const importPath = getImportPathAtPosition(document, params.position);
    if (importPath) {
        const targetUri = resolveImportPath(importPath.path, params.textDocument.uri);
        if (targetUri) {
            return Location.create(
                targetUri,
                Range.create(Position.create(0, 0), Position.create(0, 0))
            );
        }
    }

    // 2. Qualified access: net.serverReply → jump to export in module
    const access = getQualifiedAccessAtOffset(document.getText(), document.offsetAt(params.position));
    if (!access) return null;
    const word = access.name;

    const canonicalDefinition = metadataDefinition(
        canonicalMetadata, canonicalMetadataPath, word
    );
    if (canonicalDefinition) {
        const span = canonicalDefinition.span;
        return Location.create(
            URI.file(canonicalDefinition.sourceFile).toString(),
            Range.create(
                Position.create(Math.max(0, span.startLine - 1), Math.max(0, span.startColumn - 1)),
                Position.create(Math.max(0, span.endLine - 1), Math.max(0, span.endColumn - 1))
            )
        );
    }

    if (access.onMember && access.object && access.separator === '::') {
        const enumDef = definitionForEnumVariant(
            symbolTables.get(params.textDocument.uri),
            params.textDocument.uri,
            access.object,
            access.name
        );
        if (enumDef) {
            return enumDef;
        }
    }

    if (access.onMember && access.object && access.separator !== '::') {
        const deepDef = definitionForModuleAliasChain(
            params.textDocument.uri,
            access.object,
            access.name
        );
        if (deepDef) {
            return deepDef;
        }
        const aliasBinding = importedSymbolBindings.get(params.textDocument.uri)?.get(access.object);
        const isModuleAlias = !!aliasBinding &&
            (aliasBinding.name === 'default' || !!aliasBinding.resolveToModule);
        if (aliasBinding && isModuleAlias) {
            const targetUri = resolveModuleAliasTargetUri(
                params.textDocument.uri,
                aliasBinding
            );
            if (targetUri) {
                try {
                    const stdlibDefinition = installedStdlibDefinition(targetUri, access.name);
                    if (stdlibDefinition) return stdlibDefinition;
                    const content = fs.readFileSync(URI.parse(targetUri).fsPath, 'utf-8');
                    const symbolPos = findSymbolInFile(content, access.name);
                    if (symbolPos) {
                        return Location.create(
                            targetUri,
                            Range.create(
                                Position.create(symbolPos.line, symbolPos.column),
                                Position.create(symbolPos.line, symbolPos.column + access.name.length)
                            )
                        );
                    }
                } catch {
                    // fall through to file top
                }
                return Location.create(
                    targetUri,
                    Range.create(Position.create(0, 0), Position.create(0, 0))
                );
            }
        }
        const methodDef = definitionForMethodCall(
            params.textDocument.uri,
            document.getText(),
            access.object,
            access.name,
            document.offsetAt(params.position)
        );
        if (methodDef) {
            return methodDef;
        }
        const fieldDef = definitionForStructFieldMember(
            params.textDocument.uri,
            document.getText(),
            access.object,
            access.name,
            params.position
        );
        if (fieldDef) {
            return fieldDef;
        }
    }

    // 3. Check if the word is an imported symbol → navigate to definition in source file
    const importedSymbol = getImportedSymbolAtPosition(document, params.position, word);
    if (importedSymbol) {
        const targetUri = resolveImportPath(importedSymbol.modulePath, params.textDocument.uri);
        if (targetUri) {
            // Try to read the target file and find the symbol definition
            try {
                const targetPath = URI.parse(targetUri).fsPath;
                if (importedSymbol.name !== 'default' && !importedSymbol.resolveToModule) {
                    const stdlibDefinition = installedStdlibDefinition(targetUri, importedSymbol.name);
                    if (stdlibDefinition) return stdlibDefinition;
                    const content = fs.readFileSync(targetPath, 'utf-8');
                    const symbolPos = findSymbolInFile(content, importedSymbol.name);
                    if (symbolPos) {
                        return Location.create(
                            targetUri,
                            Range.create(
                                Position.create(symbolPos.line, symbolPos.column),
                                Position.create(symbolPos.line, symbolPos.column + importedSymbol.name.length)
                            )
                        );
                    }
                }
            } catch {
                // File not readable, fall through
            }

            // Fallback: navigate to top of file
            return Location.create(
                targetUri,
                Range.create(Position.create(0, 0), Position.create(0, 0))
            );
        }
    }

    // 4. Existing behavior: look up in local symbol table (incl. retained locals)
    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const symbol = symbolTable.lookupCompleted(word);
    if (symbol && symbol.location) {
        const symbolLine = symbol.location.line;
        let targetColumn = symbol.location.column;

        const symbolPos = findSymbolInFile(document.getText(), word, symbolLine);
        if (symbolPos) {
            targetColumn = symbolPos.column;
        }

        return Location.create(
            symbol.location.uri || params.textDocument.uri,
            Range.create(
                Position.create(symbol.location.line, targetColumn),
                Position.create(symbol.location.line, targetColumn + word.length)
            )
        );
    }

    return null;
});

// ============================================================================
// Go to Implementation (interface → impl Interface for Type)
// ============================================================================

/**
 * Concrete implementors of an exported interface in open + indexed closed
 * importers (`impl LocalAlias for Type` / `impl alias.Interface for Type`).
 */
function collectCrossFileInterfaceImplementors(
    definitionUri: string,
    defAst: ASTNode,
    interfaceName: string
): TypeDecl[] {
    const ifaceDecl = collectTypeDeclarations(defAst).find(
        d => d.name === interfaceName && d.kind === 'interface'
    );
    if (!ifaceDecl || !astExportsName(defAst, interfaceName)) {
        return [];
    }

    const out: TypeDecl[] = [];
    const seen = new Set<string>();
    const addImporter = (importerUri: string, importerText: string): void => {
        if (importerUri === definitionUri) {
            return;
        }
        const importerAst = parser.parse(importerText).ast;
        const aliases = importerCalleeNamesForExport(
            importerAst,
            interfaceName,
            modulePath => resolveImportPath(modulePath, importerUri),
            definitionUri
        );
        if (aliases.length === 0) {
            return;
        }
        const resolveConcrete = (typeSpelling: string): TypeDecl | null => {
            const spelling = typeSpelling.trim();
            if (!spelling) {
                return null;
            }
            let moduleUri: string | null = null;
            let exportName: string | null = null;
            const dot = spelling.indexOf('.');
            if (dot > 0 && spelling.indexOf('.', dot + 1) < 0) {
                const alias = spelling.slice(0, dot);
                const member = spelling.slice(dot + 1);
                const binding = (
                    importedSymbolBindings.get(importerUri) ||
                    buildImportedSymbolBindings(importerAst, importerUri)
                ).get(alias);
                if (!binding || !(binding.name === 'default' || binding.resolveToModule)) {
                    return null;
                }
                moduleUri = resolveModuleAliasTargetUri(importerUri, binding);
                exportName = member;
            } else if (dot < 0) {
                const bindings =
                    importedSymbolBindings.get(importerUri) ||
                    buildImportedSymbolBindings(importerAst, importerUri);
                const binding = bindings.get(spelling);
                if (!binding || binding.name === 'default' || binding.resolveToModule) {
                    return null;
                }
                moduleUri = resolveImportPath(binding.modulePath, importerUri);
                exportName = binding.name || spelling;
            } else {
                return null;
            }
            if (!moduleUri || !exportName) {
                return null;
            }
            const modAst = loadModuleAstCached(moduleUri);
            if (!modAst || !findExportedTypeDeclarationLocation(modAst, exportName)) {
                return null;
            }
            const decl = collectTypeDeclarations(modAst).find(d => d.name === exportName);
            return decl ? { ...decl, uri: moduleUri } : null;
        };

        for (const decl of concreteImplementorsFor(importerAst, aliases, resolveConcrete)) {
            const itemUri = decl.uri || importerUri;
            const key = `${itemUri}|${decl.name}@${decl.selectionRange.startLine}:${decl.selectionRange.startCharacter}|${decl.detail || ''}`;
            if (seen.has(key)) {
                continue;
            }
            seen.add(key);
            out.push({ ...decl, uri: itemUri });
        }
    };

    for (const other of documents.all()) {
        addImporter(other.uri, other.getText());
    }

    const fs = require('fs') as typeof import('fs');
    for (const uri of workspaceSymbolIndex.keys()) {
        if (documents.get(uri)) {
            continue;
        }
        let text: string;
        try {
            text = fs.readFileSync(URI.parse(uri).fsPath, 'utf8');
        } catch {
            continue;
        }
        addImporter(uri, text);
    }

    return out;
}

/**
 * Inherent `impl Type` blocks in open + indexed closed importers of an exported
 * concrete type (`impl Point`, `impl Paint`, `impl geo.Point`).
 */
function collectCrossFileInherentImplementors(
    definitionUri: string,
    defAst: ASTNode,
    typeName: string
): TypeDecl[] {
    const typeDecl = collectTypeDeclarations(defAst).find(
        d => d.name === typeName && d.kind !== 'interface'
    );
    if (!typeDecl || !astExportsName(defAst, typeName)) {
        return [];
    }

    const out: TypeDecl[] = [];
    const seen = new Set<string>();
    const addImporter = (importerUri: string, importerText: string): void => {
        if (importerUri === definitionUri) {
            return;
        }
        const importerAst = parser.parse(importerText).ast;
        const aliases = importerCalleeNamesForExport(
            importerAst,
            typeName,
            modulePath => resolveImportPath(modulePath, importerUri),
            definitionUri
        );
        if (aliases.length === 0) {
            return;
        }
        for (const decl of inherentImplementationsForNames(
            importerAst,
            aliases,
            typeDecl.kind
        )) {
            const key = `${importerUri}|${decl.detail}@${decl.selectionRange.startLine}:${decl.selectionRange.startCharacter}`;
            if (seen.has(key)) {
                continue;
            }
            seen.add(key);
            out.push({ ...decl, uri: importerUri });
        }
    };

    for (const other of documents.all()) {
        addImporter(other.uri, other.getText());
    }

    const fs = require('fs') as typeof import('fs');
    for (const uri of workspaceSymbolIndex.keys()) {
        if (documents.get(uri)) {
            continue;
        }
        let text: string;
        try {
            text = fs.readFileSync(URI.parse(uri).fsPath, 'utf8');
        } catch {
            continue;
        }
        addImporter(uri, text);
    }

    return out;
}

connection.onImplementation((params: TextDocumentPositionParams): Location[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const word = getWordAtDocumentPosition(document, params.position);
    if (!word) return null;

    const definitionUri = params.textDocument.uri;
    const defAst = parser.parse(document.getText()).ast;
    const locations: Location[] = [];
    const seen = new Set<string>();
    const pushDecl = (uri: string, decl: TypeDecl): void => {
        const itemUri = decl.uri || uri;
        const key = `${itemUri}|${decl.name}@${decl.selectionRange.startLine}:${decl.selectionRange.startCharacter}`;
        if (seen.has(key)) {
            return;
        }
        seen.add(key);
        locations.push(
            Location.create(itemUri, hierarchyRangeToLsp(decl.selectionRange))
        );
    };

    for (const decl of implementationsFor(defAst, word)) {
        pushDecl(definitionUri, decl);
    }
    for (const decl of collectCrossFileInterfaceImplementors(definitionUri, defAst, word)) {
        pushDecl(definitionUri, decl);
    }
    for (const decl of collectCrossFileInherentImplementors(definitionUri, defAst, word)) {
        pushDecl(definitionUri, decl);
    }

    return locations.length > 0 ? locations : null;
});

// ============================================================================
// Go to Type Definition (binding → its type declaration)
// ============================================================================

connection.onTypeDefinition((params: TextDocumentPositionParams): Definition | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const word = getWordAtDocumentPosition(document, params.position);
    if (!word) return null;

    const bindingType = symbolTable.getBindingType(word);
    let targetName = resolveTypeDefinitionTarget(bindingType);

    // Cursor already on a type / typed symbol: use its own name when it is a type kind.
    if (!targetName) {
        const sym = symbolTable.lookupCompleted(word);
        if (
            sym &&
            (sym.kind === 'struct' ||
                sym.kind === 'enum' ||
                sym.kind === 'interface' ||
                sym.kind === 'class' ||
                sym.kind === 'type')
        ) {
            targetName = word;
        } else if (sym?.type) {
            targetName = resolveTypeDefinitionTarget(sym.type);
        }
    }

    if (!targetName) {
        return null;
    }

    const typeSym = symbolTable.lookupCompleted(targetName);
    if (typeSym?.location && typeSym.kind !== 'variable' && typeSym.type !== 'import') {
        // Prefer a real local type declaration over an import binding stub.
        if (
            typeSym.kind === 'struct' ||
            typeSym.kind === 'enum' ||
            typeSym.kind === 'interface' ||
            typeSym.kind === 'class' ||
            typeSym.kind === 'type'
        ) {
            return Location.create(
                typeSym.location.uri || params.textDocument.uri,
                Range.create(
                    Position.create(typeSym.location.line, typeSym.location.column),
                    Position.create(
                        typeSym.location.line,
                        typeSym.location.column + targetName.length
                    )
                )
            );
        }
    }

    const imported = typeDefinitionInImports(params.textDocument.uri, targetName);
    if (imported) {
        return imported;
    }

    return null;
});

/** Locate `typeName` among modules imported by `documentUri`. */
function typeDefinitionInImports(documentUri: string, typeName: string): Location | null {
    const bindings = importedSymbolBindings.get(documentUri);
    if (!bindings) {
        return null;
    }

    const tryModule = (moduleUri: string, name: string): Location | null => {
        const ast = loadModuleAstCached(moduleUri);
        if (!ast) {
            return null;
        }
        const hit = findExportedTypeDeclarationLocation(ast, name);
        if (!hit) {
            return null;
        }
        return Location.create(
            moduleUri,
            Range.create(
                Position.create(hit.line, hit.column),
                Position.create(hit.line, hit.column + hit.length)
            )
        );
    };

    // Named import of the type itself first.
    for (const [localName, binding] of bindings) {
        const isModuleAlias = binding.name === 'default' || !!binding.resolveToModule;
        if (isModuleAlias) {
            continue;
        }
        const exportName = binding.name || localName;
        if (localName !== typeName && exportName !== typeName) {
            continue;
        }
        const moduleUri = resolveImportPath(binding.modulePath, documentUri);
        if (!moduleUri) {
            continue;
        }
        const hit = tryModule(moduleUri, exportName);
        if (hit) {
            return hit;
        }
    }

    // Search every imported module for an exported type with this name.
    const seen = new Set<string>();
    for (const binding of bindings.values()) {
        const moduleUri = resolveImportPath(binding.modulePath, documentUri);
        if (!moduleUri || seen.has(moduleUri)) {
            continue;
        }
        seen.add(moduleUri);
        const hit = tryModule(moduleUri, typeName);
        if (hit) {
            return hit;
        }
    }

    return null;
}

// ============================================================================
// Find References
// ============================================================================

/**
 * When the cursor is on an `impl` / interface method (definition or
 * `recv.method` call), resolve the defining method and its receiver type name.
 */
function resolveMethodReferenceContext(
    documentUri: string,
    documentText: string,
    position: { line: number; character: number },
    offset: number,
    word: string
): {
    definitionUri: string;
    defAst: ASTNode;
    defText: string;
    methodName: string;
    receiverType: string;
    selectionRange: HierarchyRange;
} | null {
    const ast = parser.parse(documentText).ast;
    const access = getQualifiedAccessAtOffset(documentText, offset);

    if (access?.onMember && access.object && access.separator === '.') {
        const target = resolveMethodCallTarget(
            documentUri,
            documentText,
            access.object,
            access.name
        );
        if (!target?.decl.receiverType) {
            return null;
        }
        let defText = documentText;
        let defAst = ast;
        if (target.uri !== documentUri) {
            const open = documents.get(target.uri);
            if (open) {
                defText = open.getText();
            } else {
                try {
                    defText = require('fs').readFileSync(
                        URI.parse(target.uri).fsPath,
                        'utf8'
                    );
                } catch {
                    return {
                        definitionUri: target.uri,
                        defAst: ast,
                        defText: documentText,
                        methodName: target.decl.name,
                        receiverType: target.decl.receiverType,
                        selectionRange: target.decl.selectionRange
                    };
                }
            }
            defAst = parser.parse(defText).ast;
        }
        const defDecl =
            findImplMethodCallable(defAst, target.decl.name, [
                target.decl.receiverType
            ]) || target.decl;
        return {
            definitionUri: target.uri,
            defAst,
            defText,
            methodName: defDecl.name,
            receiverType: defDecl.receiverType || target.decl.receiverType,
            selectionRange: defDecl.selectionRange
        };
    }

    const prepared = prepareCallHierarchyAt(
        ast,
        offset,
        position.line,
        position.character,
        word
    );
    if (!prepared?.receiverType) {
        return null;
    }
    const bare =
        prepared.receiverType.split('.').pop() || prepared.receiverType;
    return {
        definitionUri: documentUri,
        defAst: ast,
        defText: documentText,
        methodName: prepared.name,
        receiverType: bare,
        selectionRange: prepared.selectionRange
    };
}

/** Definition + `recv.method()` call sites (same doc + importers of the type). */
function collectMethodReferenceLocations(
    ctx: {
        definitionUri: string;
        defAst: ASTNode;
        defText: string;
        methodName: string;
        receiverType: string;
        selectionRange: HierarchyRange;
    },
    includeDeclaration: boolean
): Location[] {
    const locations: Location[] = [];
    const seen = new Set<string>();
    const pushRange = (uri: string, range: HierarchyRange): void => {
        const key = `${uri}|${range.startLine}:${range.startCharacter}:${range.endLine}:${range.endCharacter}`;
        if (seen.has(key)) {
            return;
        }
        seen.add(key);
        locations.push(Location.create(uri, hierarchyRangeToLsp(range)));
    };

    if (includeDeclaration) {
        pushRange(ctx.definitionUri, ctx.selectionRange);
    }

    const pushGroups = (
        uri: string,
        sourceText: string,
        groups: Array<{ from: CallableDecl; fromRanges: HierarchyRange[] }>
    ): void => {
        for (const g of groups) {
            for (const r of g.fromRanges) {
                const nameRange =
                    methodIdentifierRangeInCall(sourceText, r, ctx.methodName) || r;
                pushRange(uri, nameRange);
            }
        }
    };

    pushGroups(
        ctx.definitionUri,
        ctx.defText,
        incomingCallsFor(ctx.defAst, ctx.methodName, {
            methodReceiverType: ctx.receiverType,
            resolveReceiverType: (chain: string) => {
                const table = symbolTables.get(ctx.definitionUri);
                const constrained = table?.getBindingConstraintTypes(chain.split('.')[0]) || [];
                if (constrained.includes(ctx.receiverType)) return ctx.receiverType;
                return resolveCallHierarchyReceiverType(ctx.definitionUri, chain);
            }
        })
    );

    if (!astExportsName(ctx.defAst, ctx.receiverType)) {
        return locations;
    }

    const addImporter = (importerUri: string, importerText: string): void => {
        if (importerUri === ctx.definitionUri) {
            return;
        }
        const importerAst = parser.parse(importerText).ast;
        const aliases = importerCalleeNamesForExport(
            importerAst,
            ctx.receiverType,
            modulePath => resolveImportPath(modulePath, importerUri),
            ctx.definitionUri,
            (moduleUri, exportedName) =>
                resolveExportedStructOrigin(moduleUri, exportedName)?.moduleUri === ctx.definitionUri
        );
        if (aliases.length === 0) {
            return;
        }
        const resolveImporterReceiver = (receiverChain: string): string | null => {
            if (documents.get(importerUri)) {
                return resolveCallHierarchyReceiverType(importerUri, receiverChain);
            }
            const bindings = buildImportedSymbolBindings(importerAst, importerUri);
            const table = new VJSymbolTable();
            table.setImportedReturnTypes(
                collectImportedReturnTypes(bindings, importerUri)
            );
            table.setImportedValueTypes(
                collectImportedValueTypes(bindings, importerUri)
            );
            table.buildFromAST(importerAst);
            return resolveReceiverStructTypeCore(
                table,
                receiverChain,
                bindings,
                modulePath => resolveImportPath(modulePath, importerUri),
                loadModuleAstCached,
                resolveExportedStructType
            );
        };
        pushGroups(
            importerUri,
            importerText,
            incomingCallsFor(importerAst, ctx.methodName, {
                methodReceiverType: aliases,
                resolveReceiverType: resolveImporterReceiver
            })
        );
    };

    for (const other of documents.all()) {
        addImporter(other.uri, other.getText());
    }
    const fs = require('fs') as typeof import('fs');
    for (const uri of workspaceSymbolIndex.keys()) {
        if (documents.get(uri)) {
            continue;
        }
        let text: string;
        try {
            text = fs.readFileSync(URI.parse(uri).fsPath, 'utf8');
        } catch {
            continue;
        }
        addImporter(uri, text);
    }

    return locations;
}

function workspaceEditFromLocations(
    locations: Location[],
    newName: string
): WorkspaceEdit | null {
    const changes: { [uri: string]: TextEdit[] } = {};
    for (const loc of locations) {
        const edit = TextEdit.replace(loc.range, newName);
        if (!changes[loc.uri]) {
            changes[loc.uri] = [];
        }
        changes[loc.uri].push(edit);
    }
    return Object.keys(changes).length > 0 ? { changes } : null;
}

connection.onReferences((params: ReferenceParams): Location[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const word = getWordAtDocumentPosition(document, params.position);
    if (!word) return null;

    const methodCtx = resolveMethodReferenceContext(
        params.textDocument.uri,
        document.getText(),
        params.position,
        document.offsetAt(params.position),
        word
    );
    if (methodCtx) {
        const methodLocs = collectMethodReferenceLocations(
            methodCtx,
            params.context.includeDeclaration !== false
        );
        return methodLocs.length > 0 ? methodLocs : null;
    }

    const locations: Location[] = [];
    const seen = new Set<string>();

    const pushLoc = (uri: string, line: number, column: number, length: number): void => {
        const key = `${uri}|${line}|${column}|${length}`;
        if (seen.has(key)) {
            return;
        }
        seen.add(key);
        locations.push(
            Location.create(
                uri,
                Range.create(
                    Position.create(line, column),
                    Position.create(line, column + length)
                )
            )
        );
    };

    const documentAst = parser.parse(document.getText()).ast;
    const exportOrigin = symbolTable.hasLocalDefinition(word)
        ? resolveExportRenameOrigin(
            documentAst,
            params.textDocument.uri,
            word,
            modulePath => resolveImportPath(modulePath, params.textDocument.uri),
            uri => loadAstForUri(uri)
        )
        : null;

    const includeDeclaration = params.context.includeDeclaration !== false;

    if (exportOrigin) {
        const { definitionUri, exportedName } = exportOrigin;
        const defDoc = documents.get(definitionUri);
        if (defDoc) {
            const defTable = symbolTables.get(definitionUri) || (() => {
                const table = new VJSymbolTable();
                table.buildFromAST(parser.parse(defDoc.getText()).ast);
                return table;
            })();
            for (const ref of defTable.findReferences(exportedName, { includeDeclaration })) {
                pushLoc(definitionUri, ref.line, ref.column, exportedName.length);
            }
        } else {
            const defAst = loadAstForUri(definitionUri);
            if (defAst) {
                const defTable = new VJSymbolTable();
                defTable.buildFromAST(defAst);
                for (const ref of defTable.findReferences(exportedName, { includeDeclaration })) {
                    pushLoc(definitionUri, ref.line, ref.column, exportedName.length);
                }
            }
        }

        for (const loc of collectExportImporterLocations(definitionUri, exportedName, false)) {
            pushLoc(
                loc.uri,
                loc.range.start.line,
                loc.range.start.character,
                loc.range.end.character - loc.range.start.character
            );
        }
    } else {
        const references = symbolTable.findReferencesAtPosition(
            word,
            params.position.line,
            params.position.character,
            { includeDeclaration }
        );
        for (const ref of references) {
            pushLoc(ref.uri || params.textDocument.uri, ref.line, ref.column, word.length);
        }
    }

    return locations.length > 0 ? locations : null;
});

// ============================================================================
// Code Lens (reference counts on top-level declarations)
// ============================================================================

/** Importer reference locations for an exported symbol (open + indexed closed). */
function collectExportImporterLocations(
    definitionUri: string,
    exportedName: string,
    includeClosedDocuments: boolean = true
): Location[] {
    const locations: Location[] = [];
    const seen = new Set<string>();
    const push = (uri: string, line: number, column: number, length: number): void => {
        const key = `${uri}|${line}:${column}:${length}`;
        if (seen.has(key)) {
            return;
        }
        seen.add(key);
        locations.push(
            Location.create(
                uri,
                Range.create(
                    Position.create(line, column),
                    Position.create(line, column + length)
                )
            )
        );
    };

    const addImporter = (importerUri: string, importerText: string): void => {
        if (importerUri === definitionUri) {
            return;
        }
        const importerAst = parser.parse(importerText).ast;
        const otherTable = documents.get(importerUri)
            ? symbolTables.get(importerUri)
            : (() => {
                  const table = new VJSymbolTable();
                  table.buildFromAST(importerAst);
                  return table;
              })();
        const refs = collectImporterExportReferences(
            importerAst,
            exportedName,
            modulePath => resolveImportPath(modulePath, importerUri),
            definitionUri,
            localName => otherTable?.findReferences(localName) || []
        );
        for (const ref of refs) {
            push(importerUri, ref.line, ref.column, ref.length);
        }
    };

    for (const other of documents.all()) {
        addImporter(other.uri, other.getText());
    }

    if (!includeClosedDocuments) {
        return locations;
    }

    const fs = require('fs') as typeof import('fs');
    for (const uri of workspaceSymbolIndex.keys()) {
        if (documents.get(uri)) {
            continue;
        }
        let text: string;
        try {
            text = fs.readFileSync(URI.parse(uri).fsPath, 'utf8');
        } catch {
            continue;
        }
        addImporter(uri, text);
    }

    return locations;
}

connection.onCodeLens((params: CodeLensParams): CodeLens[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const text = document.getText();
    const ast = parser.parse(text).ast;
    const items = collectReferenceCodeLenses(ast, name => {
        const refs = symbolTable.findReferences(name);
        const seen = new Set<string>();
        let count = 0;
        for (const ref of refs) {
            const key = `${ref.line}:${ref.column}`;
            if (seen.has(key)) {
                continue;
            }
            seen.add(key);
            count++;
        }
        return count;
    });

    const lenses: CodeLens[] = items.map(item => {
        const range = Range.create(
            Position.create(item.line, item.character),
            Position.create(item.line, item.character + item.length)
        );
        const locations: Location[] = [];
        const seen = new Set<string>();
        for (const ref of symbolTable.findReferences(item.name)) {
            const key = `${params.textDocument.uri}|${ref.line}:${ref.column}`;
            if (seen.has(key)) {
                continue;
            }
            seen.add(key);
            locations.push(
                Location.create(
                    params.textDocument.uri,
                    Range.create(
                        Position.create(ref.line, ref.column),
                        Position.create(ref.line, ref.column + item.name.length)
                    )
                )
            );
        }
        if (item.exported) {
            for (const loc of collectExportImporterLocations(params.textDocument.uri, item.name)) {
                const r = loc.range.start;
                const key = `${loc.uri}|${r.line}:${r.character}`;
                if (seen.has(key)) {
                    continue;
                }
                seen.add(key);
                locations.push(loc);
            }
        }
        return {
            range,
            command: {
                title: formatReferenceCodeLensTitle(locations.length),
                command: 'editor.action.showReferences',
                arguments: [
                    params.textDocument.uri,
                    Position.create(item.line, item.character),
                    locations
                ]
            }
        };
    });

    for (const item of collectImplMethodCodeLenses(ast)) {
        if (!item.receiverType) {
            continue;
        }
        const locations = collectMethodReferenceLocations(
            {
                definitionUri: params.textDocument.uri,
                defAst: ast,
                defText: text,
                methodName: item.name,
                receiverType: item.receiverType,
                selectionRange: {
                    startLine: item.line,
                    startCharacter: item.character,
                    endLine: item.line,
                    endCharacter: item.character + item.length
                }
            },
            true
        );
        lenses.push({
            range: Range.create(
                Position.create(item.line, item.character),
                Position.create(item.line, item.character + item.length)
            ),
            command: {
                title: formatReferenceCodeLensTitle(locations.length),
                command: 'editor.action.showReferences',
                arguments: [
                    params.textDocument.uri,
                    Position.create(item.line, item.character),
                    locations
                ]
            }
        });
    }

    return lenses.length > 0 ? lenses : null;
});

// ============================================================================
// Inlay Hints (inferred binding types)
// ============================================================================

connection.languages.inlayHint.on((params: InlayHintParams): InlayHint[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const ast = parser.parse(document.getText()).ast;
    const hints = collectInferredTypeInlayHints(ast, (name, line, character) =>
        line === undefined || character === undefined
            ? symbolTable.getBindingType(name)
            : symbolTable.getBindingTypeAtPosition(name, line, character)
    );
    const startLine = params.range.start.line;
    const endLine = params.range.end.line;

    return hints
        .filter(h => h.line >= startLine && h.line <= endLine)
        .map(h => {
            const hint = InlayHint.create(
                Position.create(h.line, h.character),
                h.label,
                InlayHintKind.Type
            );
            hint.paddingLeft = true;
            return hint;
        });
});

// ============================================================================
// Semantic Tokens (symbol-kind highlighting)
// ============================================================================

connection.languages.semanticTokens.on(params => {
    const document = documents.get(params.textDocument.uri);
    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable || !document) {
        return { data: [] };
    }

    const text = document.getText();
    const parseResult = parser.parse(text);
    const ast = parseResult.ast;
    const tokenSymbols = flattenNestedSemanticSymbols(symbolTable.getAllSymbols());
    const methodNames = new Set(
        tokenSymbols.filter(s => s.kind === 'method').map(s => s.name)
    );
    const methodCallSpans = [];
    if (methodNames.size > 0) {
        for (const site of collectCallSites(ast)) {
            const lastDot = site.calleeName.lastIndexOf('.');
            if (lastDot <= 0) {
                continue;
            }
            const method = site.calleeName.slice(lastDot + 1);
            if (!methodNames.has(method)) {
                continue;
            }
            const nameRange = methodIdentifierRangeInCall(
                text,
                site.callRange,
                method
            );
            if (!nameRange) {
                continue;
            }
            methodCallSpans.push({
                line: nameRange.startLine,
                character: nameRange.startCharacter,
                length: method.length,
                typeIndex: SEMANTIC_TOKEN_METHOD_INDEX,
                modifiers: 0
            });
        }
    }

    const lexicalSpans = collectLexicalSemanticTokenSpans(parseResult.tokens);
    const builder = new SemanticTokensBuilder();
    const spans = collectSemanticTokenSpans(
        tokenSymbols,
        name => symbolTable.findReferences(name),
        [...methodCallSpans, ...lexicalSpans]
    );
    for (const span of spans) {
        builder.push(span.line, span.character, span.length, span.typeIndex, span.modifiers);
    }
    return builder.build();
});

// ============================================================================
// Call Hierarchy (same-document callers / callees)
// ============================================================================

function hierarchyRangeToLsp(range: HierarchyRange): Range {
    return Range.create(
        Position.create(range.startLine, range.startCharacter),
        Position.create(range.endLine, range.endCharacter)
    );
}

function callHierarchyItemFromDecl(uri: string, decl: CallableDecl): CallHierarchyItem {
    const itemUri = decl.uri || uri;
    const isModule = decl.name === MODULE_CALLER_NAME || decl.detail === 'module';
    const kind = isModule
        ? SymbolKind.Module
        : decl.receiverType
          ? SymbolKind.Method
          : SymbolKind.Function;
    return {
        name: decl.name,
        kind,
        detail: decl.detail,
        uri: itemUri,
        range: hierarchyRangeToLsp(decl.range),
        selectionRange: hierarchyRangeToLsp(decl.selectionRange),
        data: { name: decl.name, receiverType: decl.receiverType }
    };
}

/** Resolve `alias.member` call callees to exported functions in the aliased module. */
function resolveModuleAliasCallee(
    documentUri: string,
    calleeName: string
): CallableDecl | null {
    const dot = calleeName.indexOf('.');
    if (dot <= 0 || calleeName.indexOf('.', dot + 1) >= 0) {
        return null;
    }
    const alias = calleeName.slice(0, dot);
    const member = calleeName.slice(dot + 1);
    const binding = importedSymbolBindings.get(documentUri)?.get(alias);
    if (!binding || !(binding.name === 'default' || binding.resolveToModule)) {
        return null;
    }
    const moduleUri = resolveImportPath(binding.modulePath, documentUri);
    if (!moduleUri) {
        return null;
    }
    const ast = loadModuleAstCached(moduleUri);
    if (!ast) {
        return null;
    }
    const decl = collectExportedCallableDeclarations(ast).find(d => d.name === member);
    if (!decl) {
        return null;
    }
    return {
        ...decl,
        uri: moduleUri,
        detail: decl.detail || `${alias}.${member}`
    };
}

/** Resolve `p` / `a.b` call-hierarchy receiver chains to a concrete type name. */
function resolveCallHierarchyReceiverType(
    documentUri: string,
    receiverChain: string
): string | null {
    const table = symbolTables.get(documentUri);
    if (!table) {
        return null;
    }
    return resolveReceiverStructTypeCore(
        table,
        receiverChain,
        importedSymbolBindings.get(documentUri),
        modulePath => resolveImportPath(modulePath, documentUri),
        loadModuleAstCached,
        resolveExportedStructType
    );
}


/** Receiver type spellings to match against `impl` receivers. */
function methodReceiverTypeNames(
    documentUri: string,
    receiverExpr: string
): Set<string> | null {
    const table = symbolTables.get(documentUri);
    const constrainedOwners = table?.getBindingConstraintTypes(receiverExpr.split('.')[0]) || [];
    const receiverType = resolveCallHierarchyReceiverType(documentUri, receiverExpr);
    if (!receiverType && constrainedOwners.length === 0) {
        return null;
    }
    const typeNames = new Set<string>(constrainedOwners);
    if (receiverType) {
        typeNames.add(receiverType);
        const bare = receiverType.split('.').pop();
        if (bare) {
            typeNames.add(bare);
        }
    }
    return typeNames;
}

function simpleArgumentType(documentUri: string, node: ASTNode | undefined): string | undefined {
    if (!node) return undefined;
    if (node.type === 'StringLiteral' || node.type === 'InterpolatedString') return 'string';
    if (node.type === 'BooleanLiteral') return 'bool';
    if (node.type === 'NumberLiteral') {
        const raw = typeof node.raw === 'string' ? node.raw : String(node.value ?? '');
        return /[.eE]/.test(raw) && !/^0[xX]/.test(raw) ? 'float' : 'int';
    }
    if (node.type === 'CastExpression' && node.dataType) return node.dataType;
    if (node.type === 'Identifier' && node.name) {
        return symbolTables.get(documentUri)?.getBindingType(node.name);
    }
    return undefined;
}

function memberCallArgumentTypesAt(
    ast: ASTNode,
    documentUri: string,
    receiverExpr: string,
    method: string,
    offset: number
): string[] | undefined {
    const receiverName = (node: ASTNode | undefined): string | null => {
        if (!node) return null;
        if (node.type === 'Identifier') return node.name || null;
        if (node.type === 'MemberExpression' && node.name) {
            const parent = receiverName(node.children?.[0]);
            return parent ? `${parent}.${node.name}` : null;
        }
        return null;
    };
    let found: string[] | undefined;
    const visit = (node: ASTNode): void => {
        if (found !== undefined) return;
        if (node.type === 'CallExpression' && node.children?.[0]) {
            const callee = node.children[0];
            if (callee.type === 'MemberExpression' && callee.name &&
                receiverName(callee.children?.[0]) === receiverExpr &&
                callee.name === method &&
                (offset < 0 || (node.location.start.offset <= offset &&
                    offset <= node.location.end.offset))) {
                found = node.children.slice(1).map(argument =>
                    simpleArgumentType(documentUri, argument) || ''
                );
                return;
            }
        }
        node.children?.forEach(visit);
    };
    visit(ast);
    return found;
}

/**
 * Resolve `recv.method` to a local or imported concrete `impl` method target.
 */
/**
 * Locate an interface `MethodSignature` for `recv.method` (local or imported).
 */
function resolveInterfaceMethodNode(
    documentUri: string,
    documentText: string,
    receiverExpr: string,
    method: string,
    argumentCount?: number,
    argumentTypes?: string[]
): { uri: string; node: ASTNode; source: string } | null {
    const typeNames = methodReceiverTypeNames(documentUri, receiverExpr);
    if (!typeNames) {
        return null;
    }
    const selectedArgumentCount = argumentCount === undefined
        ? memberCallArgumentCountAt(parser.parse(documentText).ast, receiverExpr, method, -1)
        : argumentCount;
    const selectedArgumentTypes = argumentTypes === undefined
        ? memberCallArgumentTypesAt(parser.parse(documentText).ast, documentUri, receiverExpr, method, -1)
        : argumentTypes;

    const localAst = parser.parse(documentText).ast;
    const localNode = findInterfaceMethodNode(
        localAst, typeNames, method, selectedArgumentCount, selectedArgumentTypes
    );
    if (localNode) {
        return { uri: documentUri, node: localNode, source: documentText };
    }

    for (const typeName of typeNames) {
        const imported = resolveImportedConcreteTypeModule(documentUri, typeName);
        if (!imported) {
            continue;
        }
        const modAst = loadModuleAstCached(imported.moduleUri);
        if (!modAst) {
            continue;
        }
        const remote = findInterfaceMethodNode(
            modAst,
            [imported.typeExportName, typeName],
            method,
            selectedArgumentCount,
            selectedArgumentTypes
        );
        if (!remote) {
            continue;
        }
        let source = '';
        const open = documents.get(imported.moduleUri);
        if (open) {
            source = open.getText();
        } else {
            try {
                source = require('fs').readFileSync(
                    URI.parse(imported.moduleUri).fsPath,
                    'utf8'
                );
            } catch {
                source = '';
            }
        }
        return { uri: imported.moduleUri, node: remote, source };
    }
    return null;
}

function callableDeclFromInterfaceMethod(
    node: ASTNode,
    source: string,
    receiverType: string
): CallableDecl | null {
    if (!node.name || !node.location) {
        return null;
    }
    const fullRange = {
        startLine: node.location.start.line - 1,
        startCharacter: node.location.start.column - 1,
        endLine: node.location.end.line - 1,
        endCharacter: node.location.end.column - 1
    };
    const selectionRange =
        (source
            ? methodIdentifierRangeInCall(source, fullRange, node.name)
            : null) || {
            startLine: fullRange.startLine,
            startCharacter: fullRange.startCharacter,
            endLine: fullRange.startLine,
            endCharacter: fullRange.startCharacter + node.name.length
        };
    return {
        name: node.name,
        receiverType,
        detail: `interface ${receiverType}`,
        range: fullRange,
        selectionRange
    };
}

function resolveMethodCallTarget(
    documentUri: string,
    documentText: string,
    receiverExpr: string,
    method: string,
    argumentCount?: number,
    argumentTypes?: string[]
): { uri: string; decl: CallableDecl } | null {
    if (!method || method.includes('.')) {
        return null;
    }
    if (argumentCount === undefined) {
        const ast = parser.parse(documentText).ast;
        argumentCount = memberCallArgumentCountAt(ast, receiverExpr, method, -1);
        argumentTypes = argumentTypes ?? memberCallArgumentTypesAt(
            ast, documentUri, receiverExpr, method, -1
        );
    }
    const typeNames = methodReceiverTypeNames(documentUri, receiverExpr);
    if (!typeNames) {
        return null;
    }
    const constrainedReceiver = symbolTables
        .get(documentUri)
        ?.getBindingConstraintTypes(receiverExpr.split('.')[0]) || [];

    const localDecl = constrainedReceiver.length > 0
        ? null
        : findImplMethodCallable(parser.parse(documentText).ast, method, typeNames);
    if (localDecl) {
        return { uri: documentUri, decl: localDecl };
    }

    const cross = resolveCrossFileMethodCallee(
        documentUri,
        `${receiverExpr}.${method}`
    );
    if (cross?.uri) {
        return { uri: cross.uri, decl: cross };
    }

    const iface = resolveInterfaceMethodNode(
        documentUri,
        documentText,
        receiverExpr,
        method,
        argumentCount,
        argumentTypes
    );
    if (!iface) {
        return null;
    }
    const receiverType =
        [...typeNames].find(t => !t.includes('.')) ||
        [...typeNames][0] ||
        method;
    const decl = callableDeclFromInterfaceMethod(
        iface.node,
        iface.source,
        receiverType
    );
    return decl ? { uri: iface.uri, decl } : null;
}

/**
 * Signature help for `recv.method(` — local/imported `impl` or interface methods.
 * Leading `self` is omitted from the call-site parameter list.
 */
function resolveMethodCallSignature(
    documentUri: string,
    documentText: string,
    calleeName: string
): ExportedDeclarationInfo | null {
    const lastDot = calleeName.lastIndexOf('.');
    if (lastDot <= 0) {
        return null;
    }
    const receiver = calleeName.slice(0, lastDot);
    const method = calleeName.slice(lastDot + 1);
    if (!method || method.includes('.')) {
        return null;
    }

    const typeNames = methodReceiverTypeNames(documentUri, receiver);
    if (!typeNames) {
        return null;
    }

    const localContext = findImplMethodContext(
        parser.parse(documentText).ast, method, typeNames
    );
    if (localContext) {
        const applied = [...typeNames].find(type => type.includes('<'));
        const substitutions = new Map<string, string>();
        if (applied) {
            const open = applied.indexOf('<');
            const args = applied.slice(open + 1, -1).split(',').map(arg => arg.trim());
            localContext.ownerTypeParameters.forEach((name, index) => {
                if (args[index]) substitutions.set(name, args[index]);
            });
        }
        return declarationInfoFromMethodFunction(localContext.method, substitutions);
    }

    const cross = resolveCrossFileMethodCallee(documentUri, calleeName);
    if (cross?.uri) {
        if (cross.receiverType) {
            typeNames.add(cross.receiverType);
            const crossBare = cross.receiverType.split('.').pop();
            if (crossBare) {
                typeNames.add(crossBare);
            }
        }
        const modAst = loadModuleAstCached(cross.uri);
        if (modAst) {
            const remoteFn = findImplMethodFunction(modAst, method, typeNames);
            if (remoteFn) {
                return declarationInfoFromMethodFunction(remoteFn);
            }
        }
    }

    const iface = resolveInterfaceMethodNode(
        documentUri,
        documentText,
        receiver,
        method
    );
    return iface ? declarationInfoFromMethodFunction(iface.node) : null;
}

function hoverForMethodCall(
    documentUri: string,
    documentText: string,
    receiverExpr: string,
    method: string
): Hover | null {
    const info = resolveMethodCallSignature(
        documentUri,
        documentText,
        `${receiverExpr}.${method}`
    );
    if (!info?.signature) {
        return null;
    }
    return {
        contents: {
            kind: MarkupKind.Markdown,
            value: '```vj\n' + info.signature + '\n```'
        }
    };
}

function memberCallArgumentCountAt(
    ast: ASTNode,
    receiverExpr: string,
    method: string,
    offset: number
): number | undefined {
    const receiverName = (node: ASTNode | undefined): string | null => {
        if (!node) return null;
        if (node.type === 'Identifier') return node.name || null;
        if (node.type === 'MemberExpression' && node.name) {
            const parent = receiverName(node.children?.[0]);
            return parent ? `${parent}.${node.name}` : null;
        }
        return null;
    };
    let found: number | undefined;
    const visit = (node: ASTNode): void => {
        if (found !== undefined) return;
        if (node.type === 'CallExpression' && node.children?.[0]) {
            const callee = node.children[0];
            if (callee.type === 'MemberExpression' && callee.name &&
                receiverName(callee.children?.[0]) === receiverExpr &&
                callee.name === method &&
                (offset < 0 || (node.location.start.offset <= offset &&
                    offset <= node.location.end.offset))) {
                found = Math.max(0, node.children.length - 1);
                return;
            }
        }
        node.children?.forEach(visit);
    };
    visit(ast);
    return found;
}

function definitionForMethodCall(
    documentUri: string,
    documentText: string,
    receiverExpr: string,
    method: string,
    offset?: number
): Location | null {
    const argumentCount = offset === undefined
        ? undefined
        : memberCallArgumentCountAt(
            parser.parse(documentText).ast, receiverExpr, method, offset
        );
    const target = resolveMethodCallTarget(
        documentUri,
        documentText,
        receiverExpr,
        method,
        argumentCount
    );
    if (!target) {
        return null;
    }
    return Location.create(
        target.uri,
        hierarchyRangeToLsp(target.decl.selectionRange)
    );
}

/**
 * When `receiverType` is an imported / module-aliased concrete type, resolve
 * the exporting module URI and export type name.
 */
function resolveImportedConcreteTypeModule(
    documentUri: string,
    receiverType: string
): { moduleUri: string; typeExportName: string } | null {
    const applicationOpen = receiverType.indexOf('<');
    const normalizedReceiver = applicationOpen >= 0
        ? receiverType.slice(0, applicationOpen).trim()
        : receiverType.trim();
    const typeDot = normalizedReceiver.indexOf('.');
    if (typeDot > 0 && normalizedReceiver.indexOf('.', typeDot + 1) < 0) {
        const alias = normalizedReceiver.slice(0, typeDot);
        const member = normalizedReceiver.slice(typeDot + 1);
        const binding = importedSymbolBindings.get(documentUri)?.get(alias);
        if (!binding || !(binding.name === 'default' || binding.resolveToModule)) {
            return null;
        }
        const moduleUri = resolveImportPath(binding.modulePath, documentUri);
        if (!moduleUri) return null;
        return resolveExportedStructOrigin(moduleUri, member) ||
            { moduleUri, typeExportName: member };
    }
    if (typeDot < 0) {
        const binding = importedSymbolBindings.get(documentUri)?.get(normalizedReceiver);
        if (!binding || binding.name === 'default' || binding.resolveToModule) {
            return null;
        }
        const moduleUri = resolveImportPath(binding.modulePath, documentUri);
        if (!moduleUri) return null;
        return resolveExportedStructOrigin(moduleUri, binding.name || normalizedReceiver) ||
            { moduleUri, typeExportName: binding.name || normalizedReceiver };
    }
    return null;
}

/**
 * Resolve `recv.method` / `a.b.method` to an impl method declared on an imported
 * (or module-aliased) concrete type in its exporting module.
 */
function resolveCrossFileMethodCallee(
    documentUri: string,
    calleeName: string
): CallableDecl | null {
    const lastDot = calleeName.lastIndexOf('.');
    if (lastDot <= 0) {
        return null;
    }
    const receiver = calleeName.slice(0, lastDot);
    const method = calleeName.slice(lastDot + 1);
    if (!method || method.includes('.')) {
        return null;
    }

    const receiverType = resolveCallHierarchyReceiverType(documentUri, receiver);
    if (!receiverType) {
        return null;
    }

    const imported = resolveImportedConcreteTypeModule(documentUri, receiverType);
    if (!imported) {
        return null;
    }
    const { moduleUri, typeExportName } = imported;
    const modAst = loadModuleAstCached(moduleUri);
    if (!modAst) {
        return null;
    }

    const decl = collectCallableDeclarations(modAst).find(
        d =>
            d.name === method &&
            !!d.receiverType &&
            (d.receiverType === typeExportName ||
                d.receiverType === receiverType ||
                d.receiverType.split('.').pop() === typeExportName)
    );
    if (!decl) {
        return null;
    }
    return {
        ...decl,
        uri: moduleUri,
        receiverType: typeExportName,
        detail: decl.detail || `impl ${typeExportName}`
    };
}

connection.languages.callHierarchy.onPrepare(params => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const text = document.getText();
    const offset = document.offsetAt(params.position);
    const word = getWordAtDocumentPosition(document, params.position) || '';
    const ast = parser.parse(text).ast;
    const decl = prepareCallHierarchyAt(
        ast,
        offset,
        params.position.line,
        params.position.character,
        word,
        callee =>
            resolveModuleAliasCallee(params.textDocument.uri, callee) ||
            resolveMethodCallee(ast, callee, chain =>
                resolveCallHierarchyReceiverType(params.textDocument.uri, chain)
            ) ||
            resolveCrossFileMethodCallee(params.textDocument.uri, callee)
    );
    if (!decl) return null;
    return [callHierarchyItemFromDecl(params.textDocument.uri, decl)];
});

connection.languages.callHierarchy.onIncomingCalls(params => {
    const document = documents.get(params.item.uri);
    if (!document) return null;

    const itemData = (params.item.data || {}) as { name?: string; receiverType?: string };
    const name = itemData.name || params.item.name;
    const methodReceiverType = itemData.receiverType;
    const definitionUri = params.item.uri;
    const defText = document.getText();
    const defAst = parser.parse(defText).ast;

    const resolveReceiverType = (receiverChain: string): string | null =>
        resolveCallHierarchyReceiverType(definitionUri, receiverChain);

    const result: CallHierarchyIncomingCall[] = [];
    const pushGroups = (
        groups: Array<{ from: CallableDecl; fromRanges: HierarchyRange[] }>,
        fallbackUri: string
    ): void => {
        for (const g of groups) {
            result.push({
                from: callHierarchyItemFromDecl(fallbackUri, g.from),
                fromRanges: g.fromRanges.map(hierarchyRangeToLsp)
            });
        }
    };

    pushGroups(
        incomingCallsFor(
            defAst,
            name,
            methodReceiverType
                ? { methodReceiverType, resolveReceiverType }
                : undefined
        ),
        definitionUri
    );

    const scanImporters = (
        exportedName: string,
        collectGroups: (
            importerUri: string,
            importerAst: ASTNode,
            aliases: string[]
        ) => Array<{ from: CallableDecl; fromRanges: HierarchyRange[] }>
    ): void => {
        const seenFrom = new Set<string>();
        const addImporter = (importerUri: string, importerText: string): void => {
            if (importerUri === definitionUri || seenFrom.has(importerUri)) {
                return;
            }
            seenFrom.add(importerUri);
            const importerAst = parser.parse(importerText).ast;
            const aliases = importerCalleeNamesForExport(
                importerAst,
                exportedName,
                modulePath => resolveImportPath(modulePath, importerUri),
                definitionUri
            );
            if (aliases.length === 0) {
                return;
            }
            const groups = collectGroups(importerUri, importerAst, aliases).map(g => ({
                from: { ...g.from, uri: importerUri },
                fromRanges: g.fromRanges
            }));
            pushGroups(groups, importerUri);
        };

        for (const other of documents.all()) {
            addImporter(other.uri, other.getText());
        }

        const fs = require('fs') as typeof import('fs');
        for (const uri of workspaceSymbolIndex.keys()) {
            if (documents.get(uri)) {
                continue;
            }
            let text: string;
            try {
                text = fs.readFileSync(URI.parse(uri).fsPath, 'utf8');
            } catch {
                continue;
            }
            addImporter(uri, text);
        }
    };

    // Cross-file: callers in open + closed importers of an exported function.
    if (!methodReceiverType && astExportsName(defAst, name)) {
        scanImporters(name, (_importerUri, importerAst, aliases) =>
            incomingCallsFor(importerAst, aliases)
        );
    }

    // Cross-file: method callers in importers of an exported receiver type.
    if (methodReceiverType && astExportsName(defAst, methodReceiverType)) {
        scanImporters(methodReceiverType, (importerUri, importerAst, aliases) => {
            const resolveImporterReceiver = (receiverChain: string): string | null => {
                if (documents.get(importerUri)) {
                    return resolveCallHierarchyReceiverType(importerUri, receiverChain);
                }
                const bindings = buildImportedSymbolBindings(importerAst, importerUri);
                const table = new VJSymbolTable();
                table.setImportedReturnTypes(
                    collectImportedReturnTypes(bindings, importerUri)
                );
                table.setImportedValueTypes(
                    collectImportedValueTypes(bindings, importerUri)
                );
                table.buildFromAST(importerAst);
                return resolveReceiverStructTypeCore(
                    table,
                    receiverChain,
                    bindings,
                    modulePath => resolveImportPath(modulePath, importerUri),
                    loadModuleAstCached,
                    resolveExportedStructType
                );
            };
            return incomingCallsFor(importerAst, name, {
                methodReceiverType: aliases,
                resolveReceiverType: resolveImporterReceiver
            });
        });
    }

    return result;
});

connection.languages.callHierarchy.onOutgoingCalls(params => {
    const document = documents.get(params.item.uri);
    if (!document) return null;

    const name =
        (params.item.data && (params.item.data as { name?: string }).name) || params.item.name;
    const ast = parser.parse(document.getText()).ast;
    const groups = outgoingCallsFor(ast, name, callee =>
        resolveModuleAliasCallee(params.item.uri, callee) ||
        resolveMethodCallee(ast, callee, chain =>
            resolveCallHierarchyReceiverType(params.item.uri, chain)
        ) ||
        resolveCrossFileMethodCallee(params.item.uri, callee)
    );
    const result: CallHierarchyOutgoingCall[] = groups.map(g => ({
        to: callHierarchyItemFromDecl(g.to.uri || params.item.uri, g.to),
        fromRanges: g.fromRanges.map(hierarchyRangeToLsp)
    }));
    return result;
});

// ============================================================================
// Type Hierarchy (impl Interface for Type)
// ============================================================================

function typeHierarchySymbolKind(kind: TypeDecl['kind']): SymbolKind {
    switch (kind) {
        case 'struct':
            return SymbolKind.Struct;
        case 'enum':
            return SymbolKind.Enum;
        case 'interface':
            return SymbolKind.Interface;
        case 'class':
            return SymbolKind.Class;
        default:
            return SymbolKind.Class;
    }
}

function typeHierarchyItemFromDecl(uri: string, decl: TypeDecl): TypeHierarchyItem {
    const itemUri = decl.uri || uri;
    return {
        name: decl.name,
        kind: typeHierarchySymbolKind(decl.kind),
        detail: decl.detail,
        uri: itemUri,
        range: hierarchyRangeToLsp(decl.range),
        selectionRange: hierarchyRangeToLsp(decl.selectionRange),
        data: { name: decl.name }
    };
}

connection.languages.typeHierarchy.onPrepare(params => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const word = getWordAtDocumentPosition(document, params.position) || '';
    const ast = parser.parse(document.getText()).ast;
    const decl = prepareTypeHierarchyAt(
        ast,
        params.position.line,
        params.position.character,
        word
    );
    if (!decl) return null;
    return [typeHierarchyItemFromDecl(params.textDocument.uri, decl)];
});

/** Resolve `Paint` / `draw.Drawable` impl interface spellings to exported decls. */
function resolveInterfaceSpellingToDecl(
    documentUri: string,
    interfaceSpelling: string
): TypeDecl | null {
    const spelling = interfaceSpelling.trim();
    if (!spelling) {
        return null;
    }

    let moduleUri: string | null = null;
    let exportName: string | null = null;
    const dot = spelling.indexOf('.');
    if (dot > 0 && spelling.indexOf('.', dot + 1) < 0) {
        const alias = spelling.slice(0, dot);
        const member = spelling.slice(dot + 1);
        const binding = importedSymbolBindings.get(documentUri)?.get(alias);
        if (!binding || !(binding.name === 'default' || binding.resolveToModule)) {
            return null;
        }
        moduleUri = resolveImportPath(binding.modulePath, documentUri);
        exportName = member;
    } else if (dot < 0) {
        const binding = importedSymbolBindings.get(documentUri)?.get(spelling);
        if (!binding || binding.name === 'default' || binding.resolveToModule) {
            return null;
        }
        moduleUri = resolveImportPath(binding.modulePath, documentUri);
        exportName = binding.name || spelling;
    } else {
        return null;
    }

    if (!moduleUri || !exportName) {
        return null;
    }
    const modAst = loadModuleAstCached(moduleUri);
    if (!modAst || !findExportedTypeDeclarationLocation(modAst, exportName)) {
        return null;
    }
    const decl = collectTypeDeclarations(modAst).find(
        d => d.name === exportName && d.kind === 'interface'
    );
    return decl ? { ...decl, uri: moduleUri } : null;
}

connection.languages.typeHierarchy.onSupertypes(params => {
    const document = documents.get(params.item.uri);
    if (!document) return null;

    const name =
        (params.item.data && (params.item.data as { name?: string }).name) || params.item.name;
    const ast = parser.parse(document.getText()).ast;
    return supertypesFor(ast, name, spelling =>
        resolveInterfaceSpellingToDecl(params.item.uri, spelling)
    ).map(d => typeHierarchyItemFromDecl(params.item.uri, d));
});

connection.languages.typeHierarchy.onSubtypes(params => {
    const document = documents.get(params.item.uri);
    if (!document) return null;

    const name =
        (params.item.data && (params.item.data as { name?: string }).name) || params.item.name;
    const definitionUri = params.item.uri;
    const defAst = parser.parse(document.getText()).ast;
    const items: TypeHierarchyItem[] = [];
    const seen = new Set<string>();
    const push = (fallbackUri: string, decl: TypeDecl): void => {
        const item = typeHierarchyItemFromDecl(fallbackUri, decl);
        const key = `${item.uri}|${decl.name}@${decl.selectionRange.startLine}:${decl.selectionRange.startCharacter}`;
        if (seen.has(key)) {
            return;
        }
        seen.add(key);
        items.push(item);
    };

    for (const decl of subtypesFor(defAst, name)) {
        push(definitionUri, decl);
    }
    for (const decl of collectCrossFileInterfaceImplementors(definitionUri, defAst, name)) {
        push(definitionUri, decl);
    }

    return items;
});

// ============================================================================
// Linked Editing Ranges (sync-edit same-document occurrences)
// ============================================================================

connection.languages.onLinkedEditingRange((params: LinkedEditingRangeParams): LinkedEditingRanges | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const word = getWordAtDocumentPosition(document, params.position);
    if (!word || !isValidVJIdentifier(word) || isRenameBlockedName(word)) {
        return null;
    }

    // Only link when this document owns a local definition (avoid rewriting imports blindly).
    if (!symbolTable.hasLocalDefinition(word)) {
        return null;
    }

    const refs = symbolTable.findReferencesAtPosition(
        word,
        params.position.line,
        params.position.character
    );
    if (refs.length < 2) {
        return null;
    }

    const seen = new Set<string>();
    const ranges: Range[] = [];
    for (const ref of refs) {
        const key = `${ref.line}:${ref.column}`;
        if (seen.has(key)) {
            continue;
        }
        seen.add(key);
        ranges.push(
            Range.create(
                Position.create(ref.line, ref.column),
                Position.create(ref.line, ref.column + word.length)
            )
        );
    }

    return {
        ranges,
        wordPattern: '[A-Za-z_][A-Za-z0-9_]*'
    };
});

// ============================================================================
// Selection Ranges (expand selection)
// ============================================================================

connection.onSelectionRanges((params: SelectionRangeParams): SelectionRange[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const ast = parser.parse(document.getText()).ast;
    return params.positions.map(position => {
        const offset = document.offsetAt(position);
        const spans = collectSelectionSpansAt(ast, offset);
        if (spans.length === 0) {
            // Fallback: current word / empty range at cursor
            return SelectionRange.create(Range.create(position, position));
        }

        // Build outer→inner parent chain; return innermost.
        let current: SelectionRange | undefined;
        for (let i = spans.length - 1; i >= 0; i--) {
            const span = spans[i];
            const range = Range.create(
                Position.create(span.start.line - 1, span.start.column - 1),
                Position.create(span.end.line - 1, span.end.column - 1)
            );
            current = SelectionRange.create(range, current);
        }
        return current!;
    });
});

// ============================================================================
// Document Links (import paths)
// ============================================================================

connection.onDocumentLinks((params: DocumentLinkParams): DocumentLink[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const fs = require('fs');
    const links: DocumentLink[] = [];
    for (const span of collectImportPathRanges(document.getText())) {
        const targetUri = resolveImportPath(span.path, params.textDocument.uri);
        if (!targetUri) {
            continue;
        }
        try {
            if (!fs.existsSync(URI.parse(targetUri).fsPath)) {
                continue;
            }
        } catch {
            continue;
        }
        links.push(
            DocumentLink.create(
                Range.create(
                    Position.create(span.line, span.startCharacter),
                    Position.create(span.line, span.endCharacter)
                ),
                targetUri
            )
        );
    }
    return links;
});

// ============================================================================
// Document Formatting (delegates to native vjfmt)
// ============================================================================

connection.onDocumentFormatting((params: DocumentFormattingParams): TextEdit[] | null => {
        const document = documents.get(params.textDocument.uri);
        if (!document) return null;

        // Prefer initialize / cached settings. Do not await workspace/configuration
        // here — stdio parity clients do not answer that request.
        const settingsPath = globalSettings.format?.vjfmtPath || '';
        const vjfmtPath = resolveVjfmtPath(configuredVjfmtPath || settingsPath);
        if (!vjfmtPath) {
            return [];
        }
        const original = document.getText();
        const formatted = formatTextWithVjfmt(original, vjfmtPath);
        if (formatted === null) {
            return [];
        }
        return fullDocumentFormatEdit(original, formatted);
    });

// ============================================================================
// Folding Ranges
// ============================================================================

connection.onFoldingRanges((params: FoldingRangeParams): FoldingRange[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const text = document.getText();
    const parseResult = parser.parse(text);
    const ranges = [
        ...collectFoldingRangesFromAst(parseResult.ast),
        ...collectCommentFoldingRanges(text)
    ];
    return ranges.map(r => {
        const fold = FoldingRange.create(r.startLine, r.endLine);
        if (r.kind === 'comment') {
            fold.kind = FoldingRangeKind.Comment;
        } else {
            fold.kind = FoldingRangeKind.Region;
        }
        return fold;
    });
});

// ============================================================================
// Document Highlight (same-document occurrences)
// ============================================================================

connection.onDocumentHighlight((params: DocumentHighlightParams): DocumentHighlight[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const word = getWordAtDocumentPosition(document, params.position);
    if (!word || !isValidVJIdentifier(word) || isRenameBlockedName(word)) {
        return null;
    }

    const methodCtx = resolveMethodReferenceContext(
        params.textDocument.uri,
        document.getText(),
        params.position,
        document.offsetAt(params.position),
        word
    );
    if (methodCtx) {
        const locs = collectMethodReferenceLocations(methodCtx, true).filter(
            loc => loc.uri === params.textDocument.uri
        );
        if (locs.length === 0) {
            return null;
        }
        const writeKey = `${methodCtx.selectionRange.startLine}:${methodCtx.selectionRange.startCharacter}`;
        const seen = new Set<string>();
        const highlights: DocumentHighlight[] = [];
        for (const loc of locs) {
            const key = `${loc.range.start.line}:${loc.range.start.character}`;
            if (seen.has(key)) {
                continue;
            }
            seen.add(key);
            const isDef =
                methodCtx.definitionUri === params.textDocument.uri && key === writeKey;
            highlights.push(
                DocumentHighlight.create(
                    loc.range,
                    isDef ? DocumentHighlightKind.Write : DocumentHighlightKind.Read
                )
            );
        }
        return highlights;
    }

    const references = symbolTable.findReferences(word);
    if (references.length === 0) {
        return null;
    }

    const writeKeys = new Set<string>();
    const defSym = symbolTable.lookupCompleted(word);
    if (defSym?.location) {
        writeKeys.add(`${defSym.location.line}:${defSym.location.column}`);
    }

    const seen = new Set<string>();
    const highlights: DocumentHighlight[] = [];
    for (const ref of references) {
        const key = `${ref.line}:${ref.column}`;
        if (seen.has(key)) {
            continue;
        }
        seen.add(key);
        highlights.push(
            DocumentHighlight.create(
                Range.create(
                    Position.create(ref.line, ref.column),
                    Position.create(ref.line, ref.column + word.length)
                ),
                writeKeys.has(key) ? DocumentHighlightKind.Write : DocumentHighlightKind.Read
            )
        );
    }
    return highlights.length > 0 ? highlights : null;
});

// ============================================================================
// Rename (same-document + open-document cross-file for exports)
// ============================================================================

function textEditsFromPosList(
    edits: Array<{ line: number; start: number; end: number; newText: string }>
): TextEdit[] {
    return edits.map(edit =>
        TextEdit.replace(
            Range.create(
                Position.create(edit.line, edit.start),
                Position.create(edit.line, edit.end)
            ),
            edit.newText
        )
    );
}

connection.onPrepareRename((params: PrepareRenameParams): PrepareRenameResult | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const word = getWordAtDocumentPosition(document, params.position);
    if (!word || !isValidVJIdentifier(word) || isRenameBlockedName(word)) {
        return null;
    }

    const methodCtx = resolveMethodReferenceContext(
        params.textDocument.uri,
        document.getText(),
        params.position,
        document.offsetAt(params.position),
        word
    );
    if (methodCtx) {
        const range = identifierRangeAtPosition(document, params.position, word);
        if (!range) {
            return null;
        }
        return { range, placeholder: methodCtx.methodName };
    }

    // Require a local definition in this document (works for nested locals).
    if (!symbolTable.hasLocalDefinition(word)) {
        return null;
    }

    const range = identifierRangeAtPosition(document, params.position, word);
    if (!range) {
        return null;
    }

    return { range, placeholder: word };
});

connection.onRenameRequest((params: RenameParams): WorkspaceEdit | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    const word = getWordAtDocumentPosition(document, params.position);
    if (!word || !isValidVJIdentifier(word) || isRenameBlockedName(word)) {
        return null;
    }

    const newName = params.newName.trim();
    if (!isValidVJIdentifier(newName) || isRenameBlockedName(newName)) {
        return null;
    }

    const methodCtx = resolveMethodReferenceContext(
        params.textDocument.uri,
        document.getText(),
        params.position,
        document.offsetAt(params.position),
        word
    );
    if (methodCtx) {
        const methodLocs = collectMethodReferenceLocations(methodCtx, true);
        return workspaceEditFromLocations(methodLocs, newName);
    }

    if (!symbolTable.hasLocalDefinition(word)) {
        return null;
    }

    const documentAst = parser.parse(document.getText()).ast;
    const exportOrigin = resolveExportRenameOrigin(
        documentAst,
        params.textDocument.uri,
        word,
        modulePath => resolveImportPath(modulePath, params.textDocument.uri),
        uri => loadAstForUri(uri)
    );

    const changes: { [uri: string]: TextEdit[] } = {};

    if (exportOrigin) {
        const { definitionUri, exportedName } = exportOrigin;
        const defDoc = documents.get(definitionUri);
        let defEdits: ReturnType<typeof buildSameDocumentRenameEdits> = [];
        if (defDoc) {
            const defTable = symbolTables.get(definitionUri) || (() => {
                const table = new VJSymbolTable();
                table.buildFromAST(parser.parse(defDoc.getText()).ast);
                return table;
            })();
            defEdits = buildSameDocumentRenameEdits(
                defTable.findReferences(exportedName),
                exportedName,
                newName
            );
        } else {
            const defAst = loadAstForUri(definitionUri);
            if (defAst) {
                const defTable = new VJSymbolTable();
                defTable.buildFromAST(defAst);
                defEdits = buildSameDocumentRenameEdits(
                    defTable.findReferences(exportedName),
                    exportedName,
                    newName
                );
            }
        }
        if (defEdits.length > 0) {
            changes[definitionUri] = textEditsFromPosList(defEdits);
        }

        for (const other of documents.all()) {
            if (other.uri === definitionUri) {
                continue;
            }
            const otherAst = parser.parse(other.getText()).ast;
            const otherTable = symbolTables.get(other.uri);
            const fileEdits = collectImporterFileRenameEdits(
                otherAst,
                exportedName,
                newName,
                modulePath => resolveImportPath(modulePath, other.uri),
                definitionUri,
                localName => otherTable?.findReferences(localName) || []
            );
            if (fileEdits.length > 0) {
                changes[other.uri] = textEditsFromPosList(fileEdits);
            }
        }

        const fs = require('fs') as typeof import('fs');
        for (const uri of workspaceSymbolIndex.keys()) {
            if (uri === definitionUri || documents.get(uri) || changes[uri]) {
                continue;
            }
            let text: string;
            try {
                text = fs.readFileSync(URI.parse(uri).fsPath, 'utf8');
            } catch {
                continue;
            }
            const otherAst = parser.parse(text).ast;
            const otherTable = new VJSymbolTable();
            otherTable.buildFromAST(otherAst);
            const fileEdits = collectImporterFileRenameEdits(
                otherAst,
                exportedName,
                newName,
                modulePath => resolveImportPath(modulePath, uri),
                definitionUri,
                localName => otherTable.findReferences(localName)
            );
            if (fileEdits.length > 0) {
                changes[uri] = textEditsFromPosList(fileEdits);
            }
        }

        return Object.keys(changes).length > 0 ? { changes } : null;
    }

    // Non-exported (and aliased import locals): same-document only by design.
    const edits = buildSameDocumentRenameEdits(
        symbolTable.findReferences(word),
        word,
        newName
    );
    if (edits.length === 0) {
        return null;
    }
    return {
        changes: {
            [params.textDocument.uri]: textEditsFromPosList(edits)
        }
    };
});

function identifierRangeAtPosition(
    document: TextDocument,
    position: Position,
    expectedWord: string
): Range | null {
    const text = document.getText();
    let offset = document.offsetAt(position);
    if (offset > 0 && offset <= text.length && !/[a-zA-Z0-9_]/.test(text[offset] || '')) {
        if (/[a-zA-Z0-9_]/.test(text[offset - 1])) {
            offset--;
        }
    }
    let start = offset;
    let end = offset;
    while (start > 0 && /[a-zA-Z0-9_]/.test(text[start - 1])) {
        start--;
    }
    while (end < text.length && /[a-zA-Z0-9_]/.test(text[end])) {
        end++;
    }
    const word = text.slice(start, end);
    if (word !== expectedWord) {
        return null;
    }
    return Range.create(document.positionAt(start), document.positionAt(end));
}

// ============================================================================
// Document Symbols
// ============================================================================

connection.onDocumentSymbol((params: DocumentSymbolParams): DocumentSymbol[] | null => {
    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    return sortDocumentSymbols(symbolTable.getDocumentSymbols());
});

connection.onWorkspaceSymbol((params: WorkspaceSymbolParams): WorkspaceSymbol[] => {
    const query = params.query.trim();
    const ranked: Array<{ score: number; symbol: WorkspaceSymbol }> = [];
    const seen = new Set<string>();

    const push = (
        name: string,
        kind: string,
        uri: string,
        line: number,
        column: number,
        endLine: number,
        endColumn: number
    ): void => {
        const score = fuzzyMatchScore(name, query);
        if (score === null) {
            return;
        }
        let el = endLine;
        let ec = endColumn;
        if (el < line || (el === line && ec < column)) {
            el = line;
            ec = column + name.length;
        }
        const key = `${uri}|${name}|${line}|${column}`;
        if (seen.has(key)) {
            return;
        }
        seen.add(key);
        ranked.push({
            score,
            symbol: {
                name,
                kind: symbolKindToSymbolKind(kind),
                location: Location.create(
                    uri,
                    Range.create(
                        Position.create(line, column),
                        Position.create(el, ec)
                    )
                ),
                containerName: undefined
            }
        });
    };

    // Live open-document tables first (includes locals).
    for (const [documentUri, symbolTable] of symbolTables.entries()) {
        for (const symbol of symbolTable.getAllSymbols()) {
            if (!symbol.location) continue;
            push(
                symbol.name,
                symbol.kind,
                symbol.location.uri || documentUri,
                symbol.location.line,
                symbol.location.column,
                symbol.location.endLine ?? symbol.location.line,
                symbol.location.endColumn ?? (symbol.location.column + symbol.name.length)
            );
        }
    }

    // Closed-file / disk index for URIs not currently open in the editor.
    for (const [uri, indexed] of workspaceSymbolIndex.entries()) {
        if (documents.get(uri)) {
            continue;
        }
        for (const symbol of indexed) {
            push(
                symbol.name,
                symbol.kind,
                symbol.uri,
                symbol.line,
                symbol.column,
                symbol.endLine,
                symbol.endColumn
            );
        }
    }

    ranked.sort((a, b) => {
        if (b.score !== a.score) {
            return b.score - a.score;
        }
        return a.symbol.name.localeCompare(b.symbol.name);
    });
    return ranked.map(r => r.symbol);
});

// ============================================================================
// Signature Help
// ============================================================================

connection.onSignatureHelp((params: TextDocumentPositionParams): SignatureHelp | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const symbolTable = symbolTables.get(params.textDocument.uri);
    if (!symbolTable) return null;

    // Find function call context
    const text = document.getText();
    const offset = document.offsetAt(params.position);

    // Find the opening paren of the call containing the cursor.
    let parenDepth = 0;
    let funcStart = -1;

    for (let i = offset - 1; i >= 0; i--) {
        const ch = text[i];
        if (ch === ')') parenDepth++;
        else if (ch === '(') {
            if (parenDepth === 0) {
                funcStart = i;
                break;
            }
            parenDepth--;
        }
    }

    if (funcStart === -1) return null;

    const callee = parseCallCallee(text, funcStart);
    if (!callee) return null;

    const resolveActive = (params: Array<{ name: string; type?: string }>): number => {
        const names = params.map(p => p.name);
        const raw = activeParameterIndex(text, funcStart, offset, names);
        return clampActiveParameterForRest(
            raw,
            params.map(p => p.type)
        );
    };

    // Module-alias call: math.sqrt( — or method call: recv.method(
    if (callee.alias) {
        const importedOverloads = resolveImportedFunctionOverloads(
            params.textDocument.uri,
            callee.alias,
            callee.name
        );
        if (importedOverloads.length > 0) {
            const arity = estimateCallArity(text, funcStart, offset);
            const activeSignature = pickActiveSignatureIndex(importedOverloads, arity);
            const activeDecl = importedOverloads[activeSignature];
            return signatureHelpFromOverloads(
                importedOverloads,
                resolveActive(activeDecl.parameters || []),
                activeSignature
            );
        }
        const methodSig = resolveMethodCallSignature(
            params.textDocument.uri,
            text,
            `${callee.alias}.${callee.name}`
        );
        if (methodSig) {
            return signatureHelpFromExport(
                methodSig,
                resolveActive(methodSig.parameters || [])
            );
        }
        return null;
    }

    const funcName = callee.name;

    // Local free-function overloads (AST), then symbol-table fallback.
    const overloads = collectFunctionOverloadsFromAST(
        parser.parse(text).ast,
        funcName
    );
    if (overloads.length > 0) {
        const arity = estimateCallArity(text, funcStart, offset);
        const activeSignature = pickActiveSignatureIndex(overloads, arity);
        const activeDecl = overloads[activeSignature];
        return signatureHelpFromOverloads(
            overloads,
            resolveActive(activeDecl.parameters || []),
            activeSignature
        );
    }

    const symbol = symbolTable.lookup(funcName);
    if (
        symbol &&
        (symbol.kind === 'function' || symbol.kind === 'method') &&
        symbol.parameters
    ) {
        const formatParam = (p: {
            name: string;
            type: string;
            defaultValue?: string;
        }): string =>
            p.defaultValue ? `${p.name}: ${p.type} = ${p.defaultValue}` : `${p.name}: ${p.type}`;
        const params = symbol.parameters.map(p =>
            ParameterInformation.create(formatParam(p), p.documentation)
        );
        const activeParameter = resolveActive(symbol.parameters);

        return {
            signatures: [{
                label: symbol.signature || `${funcName}(${symbol.parameters.map(formatParam).join(', ')})`,
                documentation: symbol.documentation,
                parameters: params
            }],
            activeSignature: 0,
            activeParameter
        };
    }

    // Named import: createRequest( (including exported overloads)
    const namedOverloads = resolveImportedFunctionOverloads(
        params.textDocument.uri,
        funcName,
        null
    );
    if (namedOverloads.length > 0) {
        const arity = estimateCallArity(text, funcStart, offset);
        const activeSignature = pickActiveSignatureIndex(namedOverloads, arity);
        const activeDecl = namedOverloads[activeSignature];
        return signatureHelpFromOverloads(
            namedOverloads,
            resolveActive(activeDecl.parameters || []),
            activeSignature
        );
    }

    return getBuiltinSignature(funcName);
});

// ============================================================================
// Code Actions
// ============================================================================

connection.onCodeAction((params: CodeActionParams): CodeAction[] | null => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const actions: CodeAction[] = [];
    const only = params.context.only;
    const wantsOrganizeImports =
        !only ||
        only.some(
            kind =>
                kind === CodeActionKind.SourceOrganizeImports ||
                kind === CodeActionKind.Source ||
                kind.startsWith(CodeActionKind.SourceOrganizeImports)
        );

    if (wantsOrganizeImports) {
        const ast = parser.parse(document.getText()).ast;
        const edits = computeOrganizeImportsEdits(document.getText(), collectImportDeclarations(ast));
        if (edits.length > 0) {
            actions.push({
                title: 'Organize Imports',
                kind: CodeActionKind.SourceOrganizeImports,
                edit: {
                    changes: {
                        [params.textDocument.uri]: edits.map(edit =>
                            TextEdit.replace(
                                Range.create(
                                    document.positionAt(edit.start),
                                    document.positionAt(edit.end)
                                ),
                                edit.newText
                            )
                        )
                    }
                }
            });
        }
    }

    const wantsExtract =
        !only ||
        only.some(
            kind =>
                kind === CodeActionKind.RefactorExtract ||
                kind === CodeActionKind.Refactor ||
                kind.startsWith(CodeActionKind.RefactorExtract)
        );

    if (wantsExtract) {
        const sel = params.range;
        const start = document.offsetAt(sel.start);
        const end = document.offsetAt(sel.end);
        const text = document.getText();
        const extractVar = computeExtractVariableEdit(text, start, end);
        if (extractVar) {
            actions.push({
                title: `Extract variable '${extractVar.variableName}'`,
                kind: CodeActionKind.RefactorExtract,
                edit: {
                    changes: {
                        [params.textDocument.uri]: [
                            TextEdit.insert(
                                document.positionAt(extractVar.insertOffset),
                                extractVar.insertText
                            ),
                            TextEdit.replace(
                                Range.create(
                                    document.positionAt(extractVar.replaceStart),
                                    document.positionAt(extractVar.replaceEnd)
                                ),
                                extractVar.replaceText
                            )
                        ]
                    }
                }
            });
        }

        const ast = parser.parse(text).ast;
        const extractFn = computeExtractFunctionEdit(text, ast, start, end);
        if (extractFn) {
            actions.push({
                title: `Extract function '${extractFn.functionName}'`,
                kind: CodeActionKind.RefactorExtract,
                edit: {
                    changes: {
                        [params.textDocument.uri]: [
                            TextEdit.insert(
                                document.positionAt(extractFn.insertOffset),
                                extractFn.insertText
                            ),
                            TextEdit.replace(
                                Range.create(
                                    document.positionAt(extractFn.replaceStart),
                                    document.positionAt(extractFn.replaceEnd)
                                ),
                                extractFn.replaceText
                            )
                        ]
                    }
                }
            });
        }
    }

    // Diagnostic quick fixes are skipped when the client asked only for source/refactor actions.
    if (only && !only.some(kind =>
        kind === CodeActionKind.QuickFix ||
        kind === CodeActionKind.Empty ||
        kind.startsWith('quickfix')
    )) {
        return actions;
    }

    for (const diagnostic of params.context.diagnostics) {
        // Quick fixes based on diagnostic code
        if (diagnostic.code === 'undefined-variable') {
            const word = document.getText(diagnostic.range);

            // Suggest declaring variable
            actions.push({
                title: `Declare variable '${word}'`,
                kind: CodeActionKind.QuickFix,
                diagnostics: [diagnostic],
                edit: {
                    changes: {
                        [params.textDocument.uri]: [
                            TextEdit.insert(
                                Position.create(diagnostic.range.start.line, 0),
                                `let ${word} = undefined;\n`
                            )
                        ]
                    }
                }
            });
        } else if (diagnostic.code === 'missing-import') {
            const word = document.getText(diagnostic.range);

            actions.push({
                title: `Import '${word}'`,
                kind: CodeActionKind.QuickFix,
                diagnostics: [diagnostic],
                edit: {
                    changes: {
                        [params.textDocument.uri]: [
                            TextEdit.insert(
                                Position.create(0, 0),
                                `import { ${word} } from "module";\n`
                            )
                        ]
                    }
                }
            });
        } else if (
            diagnostic.code === 'unused-variable' ||
            diagnostic.code === 'unused-function' ||
            diagnostic.code === 'unused-parameter' ||
            diagnostic.code === 'unused-import'
        ) {
            const word = document.getText(diagnostic.range);
            const kindLabel =
                diagnostic.code === 'unused-function' ? 'function' :
                diagnostic.code === 'unused-parameter' ? 'parameter' :
                diagnostic.code === 'unused-import' ? 'import' :
                'variable';

            if (diagnostic.code === 'unused-import') {
                const nameStart = document.offsetAt(diagnostic.range.start);
                const nameEnd = document.offsetAt(diagnostic.range.end);
                const removal = computeUnusedImportRemoval(document.getText(), nameStart, nameEnd);
                if (removal) {
                    actions.push({
                        title: `Remove unused import '${word}'`,
                        kind: CodeActionKind.QuickFix,
                        diagnostics: [diagnostic],
                        edit: {
                            changes: {
                                [params.textDocument.uri]: [
                                    TextEdit.del(Range.create(
                                        document.positionAt(removal.start),
                                        document.positionAt(removal.end)
                                    ))
                                ]
                            }
                        }
                    });
                }
            } else {
                actions.push({
                    title: `Remove unused ${kindLabel} '${word}'`,
                    kind: CodeActionKind.QuickFix,
                    diagnostics: [diagnostic],
                    edit: {
                        changes: {
                            [params.textDocument.uri]: [
                                TextEdit.del(extendRangeToLine(document, diagnostic.range))
                            ]
                        }
                    }
                });
            }

            actions.push({
                title: `Prefix with underscore`,
                kind: CodeActionKind.QuickFix,
                diagnostics: [diagnostic],
                edit: {
                    changes: {
                        [params.textDocument.uri]: [
                            TextEdit.replace(diagnostic.range, '_' + word)
                        ]
                    }
                }
            });
        } else if (diagnostic.code === 'unreachable-code') {
            actions.push({
                title: 'Remove unreachable code',
                kind: CodeActionKind.QuickFix,
                diagnostics: [diagnostic],
                edit: {
                    changes: {
                        [params.textDocument.uri]: [
                            TextEdit.del(extendRangeToLine(document, diagnostic.range))
                        ]
                    }
                }
            });
        }
    }

    return actions;
});

// ============================================================================
// Custom Requests
// ============================================================================

connection.onRequest('vj/syntaxTree', (params: { textDocument: { uri: string } }) => {
    const document = documents.get(params.textDocument.uri);
    if (!document) return null;

    const parseResult = parser.parse(document.getText());
    return parseResult.ast;
});

// ============================================================================
// Helper Functions
// ============================================================================

function getWordAtPosition(lineText: string): string {
    const match = lineText.match(/[a-zA-Z_][a-zA-Z0-9_]*$/);
    return match ? match[0] : '';
}

/**
 * Completions for `alias.` after `import alias from "…"`.
 * Returns null when the receiver is not a module alias.
 */
function collectModuleAliasMemberCompletions(
    documentUri: string,
    lineText: string
): CompletionItem[] | null {
    const memberMatch = lineText.match(/([a-zA-Z_]\w*)\.\s*([a-zA-Z_]\w*)?$/);
    if (!memberMatch) {
        return null;
    }

    const alias = memberMatch[1];
    const partial = memberMatch[2] || '';
    const binding = importedSymbolBindings.get(documentUri)?.get(alias);
    if (!binding) {
        return null;
    }

    // Module-alias imports are stored as name "default" (or resolveToModule).
    const isModuleAlias = binding.name === 'default' || !!binding.resolveToModule;
    if (!isModuleAlias) {
        return null;
    }

    const targetUri = resolveModuleAliasTargetUri(documentUri, binding);
    if (!targetUri) {
        return null;
    }

    const items: CompletionItem[] = [];
    for (const decl of collectExportedDeclarationsFromModule(targetUri).values()) {
        if (decl.kind === 'module') {
            continue;
        }
        if (decl.name.startsWith('_')) {
            continue;
        }
        if (partial && !decl.name.startsWith(partial)) {
            continue;
        }
        const kind =
            decl.kind === 'struct' ? CompletionItemKind.Struct :
            decl.kind === 'function' ? CompletionItemKind.Function :
            CompletionItemKind.Text;
        items.push({
            label: decl.name,
            kind,
            detail: decl.signature || `${alias}.${decl.name}`,
            documentation: `Export from ${binding.modulePath}`,
            insertText: decl.name
        });
    }
    return items;
}

/**
 * Resolve a function export for signature help.
 * - `localName` alone: named import binding (`createRequest`)
 * - `localName` + `memberName`: module-alias call (`math`, `sqrt`)
 */
function resolveImportedFunctionSignature(
    documentUri: string,
    localName: string,
    memberName: string | null
): ExportedDeclarationInfo | null {
    const overloads = resolveImportedFunctionOverloads(
        documentUri,
        localName,
        memberName
    );
    return overloads.length > 0 ? overloads[overloads.length - 1] : null;
}

/** All exported free-function overloads for a named / module-alias import. */
function resolveImportedFunctionOverloads(
    documentUri: string,
    localName: string,
    memberName: string | null
): ExportedDeclarationInfo[] {
    const binding = importedSymbolBindings.get(documentUri)?.get(localName);
    if (!binding) {
        return [];
    }

    const targetUri = memberName
        ? resolveModuleAliasTargetUri(documentUri, binding)
        : resolveImportPath(binding.modulePath, documentUri);
    if (!targetUri) {
        return [];
    }

    if (memberName) {
        const isModuleAlias = binding.name === 'default' || !!binding.resolveToModule;
        if (!isModuleAlias) {
            return [];
        }
        const modAst = loadModuleAstCached(targetUri);
        if (modAst) {
            const overloads = collectExportedFunctionOverloadsFromAST(modAst, memberName);
            if (overloads.length > 0) {
                return overloads;
            }
        }
        const decl = collectExportedDeclarationsFromModule(targetUri).get(memberName);
        return decl?.kind === 'function' ? [decl] : [];
    }

    const exportName = binding.name === 'default' ? localName : (binding.name || localName);
    const modAst = loadModuleAstCached(targetUri);
    if (modAst) {
        const overloads = collectExportedFunctionOverloadsFromAST(modAst, exportName);
        if (overloads.length > 0) {
            return overloads;
        }
    }
    const decl = collectExportedDeclarationsFromModule(targetUri).get(exportName);
    return decl?.kind === 'function' ? [decl] : [];
}


function signatureHelpFromExport(
    decl: ExportedDeclarationInfo,
    activeParameter: number
): SignatureHelp | null {
    return signatureHelpFromOverloads([decl], activeParameter, 0);
}

function signatureHelpFromOverloads(
    decls: ExportedDeclarationInfo[],
    activeParameterForFirst: number,
    activeSignature: number
): SignatureHelp | null {
    if (decls.length === 0) {
        return null;
    }
    const formatParam = (p: { name: string; type: string; defaultValue?: string }): string =>
        p.defaultValue ? `${p.name}: ${p.type} = ${p.defaultValue}` : `${p.name}: ${p.type}`;
    const signatures = decls
        .filter(d => !!d.parameters)
        .map(decl => ({
            label: decl.signature || `fn ${decl.name}(...)`,
            parameters: (decl.parameters || []).map(p =>
                ParameterInformation.create(formatParam(p))
            )
        }));
    if (signatures.length === 0) {
        return null;
    }
    const sigIndex = Math.min(Math.max(activeSignature, 0), signatures.length - 1);
    const activeDecl = decls[sigIndex];
    const activeParameter = clampActiveParameterForRest(
        activeParameterForFirst,
        (activeDecl.parameters || []).map(p => p.type)
    );
    return {
        signatures,
        activeSignature: sigIndex,
        activeParameter
    };
}

function collectExportedDeclarationsFromModule(
    moduleUri: string
): Map<string, ExportedDeclarationInfo> {
    const ast = loadModuleAstCached(moduleUri);
    if (!ast) {
        return new Map();
    }
    return collectExportedDeclarationsFromAST(ast);
}

const exportedStructFieldAstCache = new Map<string, ASTNode | null>();

/** Resolve a public struct through any number of named or wildcard re-exports. */
const resolveExportedStructType: ResolveExportedStructType = (
    moduleUri: string,
    structName: string
): ReturnType<typeof collectExportedStructTypeFromAST> => {
    const visit = (uri: string, name: string, seen: Set<string>): ReturnType<typeof collectExportedStructTypeFromAST> => {
        const key = `${uri}#${name}`;
        if (seen.has(key)) return null;
        seen.add(key);
        const ast = loadModuleAstCached(uri);
        if (!ast) return null;
        const direct = collectExportedStructTypeFromAST(ast, name);
        if (direct) return direct;
        for (const node of ast.children || []) {
            if (node.type !== 'ExportDeclaration' || !node.value) continue;
            const targetUri = resolveImportPath(node.value, uri);
            if (!targetUri) continue;
            const specifiers = node.children || [];
            if (specifiers.some(
                child => child.type === 'ExportNamespaceSpecifier' &&
                    (!child.name || child.name === '*')
            )) {
                const found = visit(targetUri, name, seen);
                if (found) return found;
            }
            for (const child of specifiers) {
                if (child.type !== 'ExportSpecifier') continue;
                const publicName = child.value || child.name;
                if (publicName !== name || !child.name) continue;
                const found = visit(targetUri, child.name, seen);
                if (found) return found;
            }
        }
        return null;
    };
    return visit(moduleUri, structName, new Set<string>());
};

function resolveExportedStructOrigin(
    moduleUri: string,
    structName: string
): { moduleUri: string; typeExportName: string } | null {
    const visit = (uri: string, name: string, seen: Set<string>): { moduleUri: string; typeExportName: string } | null => {
        const key = `${uri}#${name}`;
        if (seen.has(key)) return null;
        seen.add(key);
        const ast = loadModuleAstCached(uri);
        if (!ast) return null;
        if (collectExportedStructTypeFromAST(ast, name)) {
            return { moduleUri: uri, typeExportName: name };
        }
        for (const node of ast.children || []) {
            if (node.type !== 'ExportDeclaration' || !node.value) continue;
            const targetUri = resolveImportPath(node.value, uri);
            if (!targetUri) continue;
            const specifiers = node.children || [];
            if (specifiers.some(
                child => child.type === 'ExportNamespaceSpecifier' &&
                    (!child.name || child.name === '*')
            )) {
                const found = visit(targetUri, name, seen);
                if (found) return found;
            }
            for (const child of specifiers) {
                if (child.type !== 'ExportSpecifier') continue;
                const publicName = child.value || child.name;
                if (publicName !== name || !child.name) continue;
                const found = visit(targetUri, child.name, seen);
                if (found) return found;
            }
        }
        return null;
    };
    return visit(moduleUri, structName, new Set<string>());
}

/**
 * Completions for `impl` methods on a concrete type (local AST + exporting module).
 */
function collectImplMethodCompletionsForType(
    documentUri: string,
    documentText: string,
    typeName: string,
    partial: string,
    detailReceiver: string
): CompletionItem[] {
    const typeNames = new Set<string>([typeName]);
    const bare = typeName.split('.').pop();
    if (bare) {
        typeNames.add(bare);
    }

    const byName = new Map<string, { decl: CallableDecl; ast: ASTNode; uri: string }>();
    const addFrom = (ast: ASTNode, uri: string): void => {
        for (const decl of collectImplMethodsForReceivers(ast, typeNames)) {
            if (partial && !decl.name.startsWith(partial)) {
                continue;
            }
            if (!byName.has(decl.name)) {
                byName.set(decl.name, { decl, ast, uri });
            }
        }
    };

    addFrom(parser.parse(documentText).ast, documentUri);
    const imported = resolveImportedConcreteTypeModule(documentUri, typeName);
    if (imported) {
        typeNames.add(imported.typeExportName);
        const modAst = loadModuleAstCached(imported.moduleUri);
        if (modAst) {
            addFrom(modAst, imported.moduleUri);
        }
    }

    const items: CompletionItem[] = [];
    for (const { decl, ast } of byName.values()) {
        const fn = findImplMethodFunction(ast, decl.name, typeNames);
        const info = fn ? declarationInfoFromMethodFunction(fn) : null;
        items.push({
            label: decl.name,
            kind: CompletionItemKind.Method,
            detail: info?.signature || `${detailReceiver}.${decl.name}`,
            insertText: decl.name
        });
    }
    return items;
}

/** Completions for `instance.method` with local or imported concrete `impl` methods. */
function collectImplMethodCompletions(
    symbolTable: VJSymbolTable | undefined,
    documentUri: string,
    documentText: string,
    receiver: string,
    partial: string
): CompletionItem[] | null {
    if (!symbolTable) {
        return null;
    }
    const bindings = importedSymbolBindings.get(documentUri);
    const typeName = resolveReceiverStructTypeCore(
        symbolTable,
        receiver,
        bindings,
        modulePath => resolveImportPath(modulePath, documentUri),
        loadModuleAstCached,
        resolveExportedStructType
    );
    if (!typeName) {
        return null;
    }
    const items = collectImplMethodCompletionsForType(
        documentUri,
        documentText,
        typeName,
        partial,
        receiver
    );
    return items.length > 0 ? items : null;
}

/**
 * Completions for methods declared on an interface type (local or imported).
 */
function collectInterfaceMethodCompletionsForType(
    documentUri: string,
    documentText: string,
    typeName: string,
    partial: string,
    detailReceiver: string
): CompletionItem[] {
    const bare = typeName.split('.').pop() || typeName;
    const byName = new Map<
        string,
        { name: string; signature: string }
    >();
    const addFrom = (ast: ASTNode, ifaceName: string): void => {
        for (const method of collectInterfaceMethodsFromAST(ast, ifaceName)) {
            if (partial && !method.name.startsWith(partial)) {
                continue;
            }
            if (!byName.has(method.name)) {
                byName.set(method.name, {
                    name: method.name,
                    signature: method.signature
                });
            }
        }
    };

    addFrom(parser.parse(documentText).ast, bare);
    addFrom(parser.parse(documentText).ast, typeName);

    const imported = resolveImportedConcreteTypeModule(documentUri, typeName);
    if (imported) {
        const modAst = loadModuleAstCached(imported.moduleUri);
        if (modAst) {
            addFrom(modAst, imported.typeExportName);
        }
    }

    const items: CompletionItem[] = [];
    for (const method of byName.values()) {
        items.push({
            label: method.name,
            kind: CompletionItemKind.Method,
            detail: method.signature || `${detailReceiver}.${method.name}`,
            insertText: method.name
        });
    }
    return items;
}

/** Completions for `recv.` when `recv` is typed as an interface. */
function collectInterfaceMethodCompletions(
    symbolTable: VJSymbolTable | undefined,
    documentUri: string,
    documentText: string,
    receiver: string,
    partial: string
): CompletionItem[] | null {
    if (!symbolTable) {
        return null;
    }
    const bindings = importedSymbolBindings.get(documentUri);
    const typeName = resolveReceiverStructTypeCore(
        symbolTable,
        receiver,
        bindings,
        modulePath => resolveImportPath(modulePath, documentUri),
        loadModuleAstCached,
        resolveExportedStructType
    );
    if (!typeName) {
        return null;
    }
    const items = collectInterfaceMethodCompletionsForType(
        documentUri,
        documentText,
        typeName,
        partial,
        receiver
    );
    return items.length > 0 ? items : null;
}

/** Completions for `instance.` / `instance.field.` with local or imported struct types. */
function collectStructFieldCompletions(
    symbolTable: VJSymbolTable | undefined,
    documentUri: string,
    receiver: string,
    partial: string,
    rootPosition?: { line: number; character: number }
): CompletionItem[] | null {
    if (!symbolTable) {
        return null;
    }

    const bindings = importedSymbolBindings.get(documentUri);
    const resolveModuleUri = (modulePath: string) => resolveImportPath(modulePath, documentUri);
    const typeName = resolveReceiverStructTypeCore(
        symbolTable,
        receiver,
        bindings,
        resolveModuleUri,
        loadModuleAstCached,
        resolveExportedStructType,
        rootPosition
    );
    if (!typeName) {
        return null;
    }

    const fields = lookupStructFieldsCore(
        symbolTable,
        typeName,
        bindings,
        resolveModuleUri,
        loadModuleAstCached,
        resolveExportedStructType
    );
    if (!fields || fields.length === 0) {
        return null;
    }

    const items: CompletionItem[] = [];
    for (const field of fields) {
        if (!field.name || field.name.startsWith('_')) {
            continue;
        }
        if (partial && !field.name.startsWith(partial)) {
            continue;
        }
        items.push({
            label: field.name,
            kind: CompletionItemKind.Field,
            detail: field.type ? `${receiver}.${field.name}: ${field.type}` : `${receiver}.${field.name}`,
            insertText: field.name
        });
    }
    return items.length > 0 ? items : null;
}

/** Field completion for `arr[i].` when `arr` is `[Struct]` / `[Struct]?`. */
function collectIndexedStructFieldCompletions(
    symbolTable: VJSymbolTable,
    documentUri: string,
    rootName: string,
    partial: string
): CompletionItem[] | null {
    const arrType = symbolTable.getBindingType(rootName);
    const elemRaw = arrayElementTypeName(arrType);
    const typeName = elemRaw ? normalizeStructTypeName(elemRaw) : null;
    if (!typeName) {
        return null;
    }

    const bindings = importedSymbolBindings.get(documentUri);
    const resolveModuleUri = (modulePath: string) => resolveImportPath(modulePath, documentUri);
    const fields = lookupStructFieldsCore(
        symbolTable,
        typeName,
        bindings,
        resolveModuleUri,
        loadModuleAstCached,
        resolveExportedStructType
    );
    if (!fields || fields.length === 0) {
        return null;
    }

    const items: CompletionItem[] = [];
    const receiver = `${rootName}[]`;
    for (const field of fields) {
        if (!field.name || field.name.startsWith('_')) {
            continue;
        }
        if (partial && !field.name.startsWith(partial)) {
            continue;
        }
        items.push({
            label: field.name,
            kind: CompletionItemKind.Field,
            detail: field.type ? `${receiver}.${field.name}: ${field.type}` : `${receiver}.${field.name}`,
            insertText: field.name
        });
    }
    return items.length > 0 ? items : null;
}

function loadModuleAstCached(moduleUri: string): ASTNode | null {
    if (exportedStructFieldAstCache.has(moduleUri)) {
        return exportedStructFieldAstCache.get(moduleUri) || null;
    }

    const fs = require('fs');
    const modulePath = URI.parse(moduleUri).fsPath;
    if (!fs.existsSync(modulePath)) {
        exportedStructFieldAstCache.set(moduleUri, null);
        return null;
    }

    try {
        const source = fs.readFileSync(modulePath, 'utf8');
        const parseResult = parser.parse(source);
        exportedStructFieldAstCache.set(moduleUri, parseResult.ast);
        return parseResult.ast;
    } catch {
        exportedStructFieldAstCache.set(moduleUri, null);
        return null;
    }
}

/** Prefer open-document AST, else on-disk parse (for export rename/refs). */
function loadAstForUri(uri: string): ASTNode | null {
    const open = documents.get(uri);
    if (open) {
        return parser.parse(open.getText()).ast;
    }
    return loadModuleAstCached(uri);
}

/**
 * Completions for enum variants after `EnumName::`.
 * Resolves local enums and named imports of exported enums.
 */
function collectEnumVariantCompletions(
    symbolTable: VJSymbolTable | undefined,
    documentUri: string,
    lineText: string
): CompletionItem[] | null {
    const ctx = parseEnumVariantContext(lineText);
    if (!ctx) {
        return null;
    }

    const members: string[] = [];
    const enumSym = symbolTable?.lookup(ctx.enumName);
    if (enumSym?.kind === 'enum') {
        for (const member of enumSym.children || []) {
            if (member.name) {
                members.push(member.name);
            }
        }
    } else {
        const binding = importedSymbolBindings.get(documentUri)?.get(ctx.enumName);
        if (binding && binding.name !== 'default' && !binding.resolveToModule) {
            const exportInfo = lookupImportedExportInfo(documentUri, binding);
            if (exportInfo?.kind === 'enum' && exportInfo.enumMembers) {
                members.push(...exportInfo.enumMembers);
            } else if (!exportInfo || exportInfo.kind === 'other') {
                // Fallback: load module AST and find export enum by export name.
                const targetUri = resolveImportPath(binding.modulePath, documentUri);
                if (targetUri) {
                    const fromAst = collectExportedEnumMembersFromModule(
                        targetUri,
                        binding.name === 'default' ? ctx.enumName : binding.name
                    );
                    members.push(...fromAst);
                }
            }
        }
    }

    const items: CompletionItem[] = [];
    for (const memberName of members) {
        if (ctx.partial && !memberName.startsWith(ctx.partial)) {
            continue;
        }
        items.push({
            label: memberName,
            kind: CompletionItemKind.EnumMember,
            detail: `${ctx.enumName}::${memberName}`,
            insertText: memberName
        });
    }
    // Context matched; return list (possibly empty) so we don't fall through to types.
    return items;
}

/** Collect variant names for an exported enum from a module AST. */
function collectExportedEnumMembersFromModule(
    moduleUri: string,
    exportName: string
): string[] {
    const decls = collectExportedDeclarationsFromModule(moduleUri);
    const decl = decls.get(exportName);
    if (decl?.kind === 'enum' && decl.enumMembers) {
        return decl.enumMembers;
    }
    return [];
}

/**
 * Completions for generic type arguments after `Name<` (no space before `<`).
 */
function collectGenericTypeArgCompletions(
    symbolTable: VJSymbolTable | undefined,
    lineText: string
): CompletionItem[] | null {
    const ctx = parseGenericTypeArgContext(lineText);
    if (!ctx) {
        return null;
    }

    return buildTypeNameCompletions(symbolTable, undefined, ctx.partial);
}

/**
 * Completions in type positions (`name:`, `) ->`, `as`).
 * Prefers types over keywords / value builtins.
 */
function collectTypeAnnotationCompletions(
    symbolTable: VJSymbolTable | undefined,
    documentUri: string,
    lineText: string
): CompletionItem[] | null {
    const ctx = parseTypeAnnotationContext(lineText);
    if (!ctx) {
        return null;
    }

    return buildTypeNameCompletions(symbolTable, documentUri, ctx.partial);
}

function buildTypeNameCompletions(
    symbolTable: VJSymbolTable | undefined,
    documentUri: string | undefined,
    partial: string
): CompletionItem[] {
    const items: CompletionItem[] = [];
    const seen = new Set<string>();

    const push = (label: string, kind: CompletionItemKind, detail: string) => {
        if (seen.has(label)) {
            return;
        }
        if (partial && !label.startsWith(partial)) {
            return;
        }
        seen.add(label);
        items.push({
            label,
            kind,
            detail,
            insertText: label
        });
    };

    for (const t of GENERIC_BUILTIN_TYPES) {
        push(t, CompletionItemKind.TypeParameter, 'builtin type');
    }

    if (symbolTable) {
        for (const sym of symbolTable.getAllSymbols()) {
            if (sym.kind === 'struct' || sym.kind === 'enum' || sym.kind === 'type' || sym.kind === 'interface') {
                push(sym.name, symbolKindToCompletionKind(sym.kind), sym.signature || sym.kind);
            }
        }
    }

    if (documentUri) {
        const bindings = importedSymbolBindings.get(documentUri);
        if (bindings) {
            for (const [localName, binding] of bindings) {
                // Module aliases are value namespaces, not type names.
                if (binding.resolveToModule || binding.name === 'default') {
                    continue;
                }
                // Prefer type-like exports when the module resolves; otherwise still offer the binding.
                const exportInfo = lookupImportedExportInfo(documentUri, binding);
                if (exportInfo && exportInfo.kind === 'function') {
                    continue;
                }
                const detail = exportInfo?.kind === 'struct'
                    ? `struct from ${binding.modulePath}`
                    : `import from ${binding.modulePath}`;
                const kind = exportInfo?.kind === 'struct'
                    ? CompletionItemKind.Struct
                    : CompletionItemKind.Class;
                push(localName, kind, detail);
            }
        }
    }

    return items;
}

function lookupImportedExportInfo(
    documentUri: string,
    binding: ImportedSymbolBinding
): ExportedDeclarationInfo | null {
    const targetUri = resolveImportPath(binding.modulePath, documentUri);
    if (!targetUri) {
        return null;
    }
    try {
        const exports = collectExportedDeclarationsFromModule(targetUri);
        const exportName = binding.name === 'default' ? null : binding.name;
        if (!exportName) {
            return null;
        }
        return exports.get(exportName) || null;
    } catch {
        return null;
    }
}

/**
 * Completions inside `import { … } from "module"` brace lists.
 * Returns null when the cursor is not in a named-import brace context.
 */
function collectNamedImportCompletions(
    documentUri: string,
    text: string,
    offset: number
): CompletionItem[] | null {
    const ctx = parseNamedImportCompletionContext(text, offset);
    if (!ctx) {
        return null;
    }

    const targetUri = resolveImportPath(ctx.modulePath, documentUri);
    if (!targetUri) {
        return [];
    }

    const items: CompletionItem[] = [];
    for (const name of collectExportedSymbolsFromModule(targetUri)) {
        if (name.startsWith('_')) {
            continue;
        }
        if (ctx.alreadyImported.has(name)) {
            continue;
        }
        if (ctx.partial && !name.startsWith(ctx.partial)) {
            continue;
        }
        items.push({
            label: name,
            kind: CompletionItemKind.Reference,
            detail: `from "${ctx.modulePath}"`,
            documentation: `Named import from ${ctx.modulePath}`,
            insertText: name
        });
    }
    return items;
}

/**
 * Completions inside import string literals:
 * `from "std.` / `from "express/` / `from "./`
 */
function collectImportPathCompletions(
    documentUri: string,
    lineText: string
): CompletionItem[] | null {
    const pathMatch = lineText.match(/\b(?:from|import)\s+(["'])([^"']*)$/);
    if (!pathMatch) {
        return null;
    }

    const partial = pathMatch[2];
    const path = require('path');
    const fs = require('fs');
    const currentFilePath = URI.parse(documentUri).fsPath;
    const workspaceStdlibRoot = findWorkspaceStdlibRoot(currentFilePath);
    const items: CompletionItem[] = [];

    const pushEntry = (label: string, detail: string, insertText: string, isDir: boolean) => {
        items.push({
            label,
            kind: isDir ? CompletionItemKind.Folder : CompletionItemKind.File,
            detail,
            insertText
        });
    };

    // std. / std/
    if (partial === 'std' || partial.startsWith('std.') || partial.startsWith('std/')) {
        const stdlibRoot = installedStdlibRoot ?? workspaceStdlibRoot;
        if (stdlibRoot) {
            const stdDir = path.join(stdlibRoot, 'std');
            if (fs.existsSync(stdDir)) {
                const sep = partial.includes('/') ? '/' : '.';
                const prefix = partial.startsWith('std.') || partial.startsWith('std/')
                    ? partial.slice(4)
                    : '';
                for (const entry of fs.readdirSync(stdDir, { withFileTypes: true })) {
                    if (!entry.isFile() || !entry.name.endsWith('.vj')) continue;
                    const mod = entry.name.replace(/\.vj$/, '');
                    if (prefix && !mod.startsWith(prefix)) continue;
                    const full = `std${sep}${mod}`;
                    pushEntry(full, `stdlib/std/${mod}.vj`, full.slice(partial.length), false);
                }
            }
        }
        return items;
    }

    // express/
    if (partial === 'express' || partial.startsWith('express/')) {
        const stdlibRoot = workspaceStdlibRoot;
        if (stdlibRoot) {
            const expressDir = path.join(stdlibRoot, 'express');
            if (fs.existsSync(expressDir)) {
                const prefix = partial.startsWith('express/') ? partial.slice('express/'.length) : '';
                for (const entry of fs.readdirSync(expressDir, { withFileTypes: true })) {
                    if (!entry.isFile() || !entry.name.endsWith('.vj')) continue;
                    const mod = entry.name.replace(/\.vj$/, '');
                    if (prefix && !mod.startsWith(prefix)) continue;
                    const full = `express/${mod}`;
                    pushEntry(full, `stdlib/express/${mod}.vj`, full.slice(partial.length), false);
                }
            }
        }
        return items;
    }

    // Relative ./ or ../
    if (partial.startsWith('./') || partial.startsWith('../')) {
        const currentDir = path.dirname(currentFilePath);
        const slash = partial.lastIndexOf('/');
        const dirPart = slash >= 0 ? partial.slice(0, slash + 1) : partial;
        const namePrefix = slash >= 0 ? partial.slice(slash + 1) : '';
        const absDir = path.resolve(currentDir, dirPart);
        if (fs.existsSync(absDir) && fs.statSync(absDir).isDirectory()) {
            for (const entry of fs.readdirSync(absDir, { withFileTypes: true })) {
                if (entry.name.startsWith('.')) continue;
                if (namePrefix && !entry.name.startsWith(namePrefix)) continue;
                if (entry.isDirectory()) {
                    const full = dirPart + entry.name + '/';
                    pushEntry(full, 'directory', full.slice(partial.length), true);
                } else if (entry.name.endsWith('.vj')) {
                    const full = dirPart + entry.name.replace(/\.vj$/, '');
                    pushEntry(full, entry.name, full.slice(partial.length), false);
                }
            }
        }
        return items;
    }

    // Bare prefix at start of string: offer std / express seeds
    if (!partial.includes('/') && !partial.includes('.')) {
        if ('std'.startsWith(partial)) {
            pushEntry('std.', 'standard library', 'std.'.slice(partial.length), true);
        }
        if ('express'.startsWith(partial)) {
            pushEntry('express/', 'Express modules', 'express/'.slice(partial.length), true);
        }
        if (items.length > 0) {
            return items;
        }
    }

    return null;
}

function getWordAtDocumentPosition(document: TextDocument, position: Position): string | null {
    const text = document.getText();
    const offset = document.offsetAt(position);

    let start = offset;
    let end = offset;

    while (start > 0 && /[a-zA-Z0-9_]/.test(text[start - 1])) {
        start--;
    }
    while (end < text.length && /[a-zA-Z0-9_]/.test(text[end])) {
        end++;
    }

    if (start === end) return null;
    return text.substring(start, end);
}

function symbolKindToCompletionKind(kind: string): CompletionItemKind {
    switch (kind) {
        case 'function': return CompletionItemKind.Function;
        case 'variable': return CompletionItemKind.Variable;
        case 'constant': return CompletionItemKind.Constant;
        case 'class': return CompletionItemKind.Class;
        case 'interface': return CompletionItemKind.Interface;
        case 'struct': return CompletionItemKind.Struct;
        case 'enum': return CompletionItemKind.Enum;
        case 'type': return CompletionItemKind.TypeParameter;
        case 'module': return CompletionItemKind.Module;
        case 'property': return CompletionItemKind.Property;
        case 'method': return CompletionItemKind.Method;
        default: return CompletionItemKind.Text;
    }
}

function symbolKindToSymbolKind(kind: string): SymbolKind {
    switch (kind) {
        case 'function': return SymbolKind.Function;
        case 'variable': return SymbolKind.Variable;
        case 'constant': return SymbolKind.Constant;
        case 'class': return SymbolKind.Class;
        case 'interface': return SymbolKind.Interface;
        case 'struct': return SymbolKind.Struct;
        case 'enum': return SymbolKind.Enum;
        case 'enumMember': return SymbolKind.EnumMember;
        case 'type': return SymbolKind.TypeParameter;
        case 'module': return SymbolKind.Module;
        case 'property': return SymbolKind.Property;
        case 'method': return SymbolKind.Method;
        default: return SymbolKind.Variable;
    }
}

function sortDocumentSymbols(symbols: DocumentSymbol[]): DocumentSymbol[] {
    return symbols.sort((a, b) => {
        if (a.range.start.line !== b.range.start.line) {
            return a.range.start.line - b.range.start.line;
        }
        if (a.range.start.character !== b.range.start.character) {
            return a.range.start.character - b.range.start.character;
        }
        return a.name.localeCompare(b.name);
    });
}

function sortWorkspaceSymbols(symbols: WorkspaceSymbol[]): WorkspaceSymbol[] {
    return symbols.sort((a, b) => {
        const nameCompare = a.name.localeCompare(b.name);
        if (nameCompare !== 0) return nameCompare;

        if (a.location.uri !== b.location.uri) {
            return a.location.uri.localeCompare(b.location.uri);
        }

        const aStart = hasRange(a.location) ? a.location.range.start : Position.create(0, 0);
        const bStart = hasRange(b.location) ? b.location.range.start : Position.create(0, 0);

        if (aStart.line !== bStart.line) {
            return aStart.line - bStart.line;
        }
        if (aStart.character !== bStart.character) {
            return aStart.character - bStart.character;
        }

        return 0;
    });
}

function hasRange(location: WorkspaceSymbol['location']): location is { uri: string; range: import('vscode-languageserver').Range } {
    return 'range' in location;
}

function getBuiltinTypeInfo(typeName: string): string | null {
    const types: Record<string, string> = {
        'int': '**int** - 32-bit signed integer',
        'i8': '**i8** - 8-bit signed integer',
        'i16': '**i16** - 16-bit signed integer',
        'i32': '**i32** - 32-bit signed integer',
        'i64': '**i64** - 64-bit signed integer',
        'uint': '**uint** - 32-bit unsigned integer',
        'u8': '**u8** - 8-bit unsigned integer',
        'u16': '**u16** - 16-bit unsigned integer',
        'u32': '**u32** - 32-bit unsigned integer',
        'u64': '**u64** - 64-bit unsigned integer',
        'float': '**float** - 64-bit floating point',
        'f32': '**f32** - 32-bit floating point',
        'f64': '**f64** - 64-bit floating point',
        'bool': '**bool** - Boolean value (true or false)',
        'char': '**char** - Unicode character',
        'string': '**string** - UTF-8 encoded string',
        'void': '**void** - No value',
        'any': '**any** - Gradual dynamic type (soft assign/member requires narrowing)',
        'object': '**object** - Open JSON-shaped bag; narrow fields with `as T`',
        'unknown': '**unknown** - Opaque value until narrowed',
        'never': '**never** - Never returns (throws or infinite loop)',
        'Array': '**Array** - Dynamic array type `[T]`'
    };
    return types[typeName] || null;
}

function isPublicBuiltinName(name: string): boolean {
    if (name.startsWith('_')) return false;
    return !/^(map|set|vec)_(new|set|get|has|remove|keys|values|size|clear|free|add|push|pop|capacity|contains)$/.test(name);
}

function getBuiltinFunctionInfo(funcName: string): string | null {
    if (!isPublicBuiltinName(funcName)) return null;
    const builtins: Record<string, { sig: string; doc: string; module?: string; example?: string }> = {
        // I/O functions
        'print': { sig: 'print(value: any) -> void', doc: 'Print value to standard output without newline' },
        'println': { sig: 'println(value: any) -> void', doc: 'Print value with newline to standard output' },
        'eprint': { sig: 'eprint(value: any) -> void', doc: 'Print value to standard error' },
        'eprintln': { sig: 'eprintln(value: any) -> void', doc: 'Print value with newline to standard error' },
        'flush': { sig: 'flush() -> void', doc: 'Flush stdout buffer to ensure all output is written' },
        'clear': { sig: 'clear() -> void', doc: 'Clear the terminal screen using ANSI escape codes' },
        'readln': { sig: 'readln() -> string', doc: 'Read a line from standard input' },
        'len': { sig: 'len(collection: any) -> int', doc: 'Get length of a collection, array, or string' },
        'assert': { sig: 'assert(condition: bool, message?: string) -> void', doc: 'Assert that condition is true. Throws error if false.' },
        'sqrt': { sig: 'sqrt(value: float) -> float', doc: 'Compute square root of a number', module: 'std.math' },
        'sin': { sig: 'sin(value: float) -> float', doc: 'Compute sine (radians)', module: 'std.math' },
        'cos': { sig: 'cos(value: float) -> float', doc: 'Compute cosine (radians)', module: 'std.math' },
        'tan': { sig: 'tan(value: float) -> float', doc: 'Compute tangent (radians)', module: 'std.math' },
        'abs': { sig: 'abs(value: float) -> float', doc: 'Compute absolute value of a number', module: 'std.math' },
        'pow': { sig: 'pow(base: float, exponent: float) -> float', doc: 'Raise base to a power', module: 'std.math' },
        'gcd': { sig: 'gcd(a: int, b: int) -> int', doc: 'Compute greatest common divisor', module: 'std.math' },
        'lcm': { sig: 'lcm(a: int, b: int) -> int', doc: 'Compute least common multiple', module: 'std.math' },
        'floor': { sig: 'floor(value: float) -> float', doc: 'Round down to the next integer value', module: 'std.math' },
        'ceil': { sig: 'ceil(value: float) -> float', doc: 'Round up to the next integer value', module: 'std.math' },
        'round': { sig: 'round(value: float) -> float', doc: 'Round to nearest integer value', module: 'std.math' },
        'exp': { sig: 'exp(value: float) -> float', doc: 'Compute exponential of a number', module: 'std.math' },
        'log': { sig: 'log(value: float) -> float', doc: 'Compute natural logarithm', module: 'std.math' },
        'log10': { sig: 'log10(value: float) -> float', doc: 'Compute base-10 logarithm', module: 'std.math' },
        'asin': { sig: 'asin(value: float) -> float', doc: 'Compute inverse sine (radians)', module: 'std.math' },
        'acos': { sig: 'acos(value: float) -> float', doc: 'Compute inverse cosine (radians)', module: 'std.math' },
        'atan': { sig: 'atan(value: float) -> float', doc: 'Compute inverse tangent (radians)', module: 'std.math' },
        'sinh': { sig: 'sinh(value: float) -> float', doc: 'Compute hyperbolic sine', module: 'std.math' },
        'cosh': { sig: 'cosh(value: float) -> float', doc: 'Compute hyperbolic cosine', module: 'std.math' },
        'tanh': { sig: 'tanh(value: float) -> float', doc: 'Compute hyperbolic tangent', module: 'std.math' },

    };

    const fn = builtins[funcName];
    if (!fn) return null;

    let result = `\`\`\`vj\n${fn.sig}\n\`\`\`\n\n${fn.doc}`;
    if (fn.module) {
        result += `\n\n**Module:** \`${fn.module}\``;
    }
    if (fn.example) {
        result += `\n\n**Example:**\n\`\`\`vj\n${fn.example}\n\`\`\``;
    }
    return result;
}

function getBuiltinValueInfo(valueName: string): string | null {
    const values: Record<string, { sig: string; doc: string; module?: string }> = {
        'object': { sig: 'object', doc: 'Open JSON-shaped bag type (dynamic fields; narrow with `as T`)' },
        'unknown': { sig: 'unknown', doc: 'Opaque value until narrowed with `as T`' },
        'JsonValue': { sig: 'JsonValue', doc: 'Product JSON wire type from std/jsonValue', module: 'std/jsonValue' },
        'JsonValueOrNull': { sig: 'JsonValueOrNull', doc: 'JsonValue? wire alias from std/jsonValue', module: 'std/jsonValue' }
    };

    const value = values[valueName];
    if (!value) return null;

    let result = `\`\`\`vj\n${value.sig}\n\`\`\`\n\n${value.doc}`;
    if (value.module) {
        result += `\n\n**Module:** \`${value.module}\``;
    }

    return result;
}

function getKeywordInfo(keyword: string): string | null {
    const keywords: Record<string, string> = {
        'func': '**func** - Declare a function\n\n```vj\nfunc name(params) -> return_type {\n    body\n}\n```',
        'let': '**let** - Declare a variable (immutable by default)\n\n```vj\nlet x = 10\nlet name: string = "hello"\n```',
        'const': '**const** - Declare a compile-time constant\n\n```vj\nconst PI = 3.14159\n```',
        'mut': '**mut** - Declare a mutable variable\n\n```vj\nmut count = 0\ncount = count + 1\n```',
        'if': '**if** - Conditional statement\n\n```vj\nif condition {\n    // then\n} elif other {\n    // else if\n} else {\n    // else\n}\n```',
        'while': '**while** - Loop while condition is true\n\n```vj\nwhile condition {\n    body\n}\n```',
        'for': '**for** - Iteration loop\n\n```vj\nfor item in collection {\n    body\n}\nfor i in 0..10 {\n    body\n}\n```',
        'return': '**return** - Return from function\n\n```vj\nreturn value\n```',
        'break': '**break** - Exit loop early',
        'continue': '**continue** - Skip to next iteration',
        'struct': '**struct** - Define a structure type\n\n```vj\nstruct Point {\n    x: int,\n    y: int\n}\n```',
        'enum': '**enum** - Define an enumeration\n\n```vj\nenum Color {\n    Red,\n    Green,\n    Blue\n}\n```',
        'interface': '**interface** - Define an interface\n\n```vj\ninterface Drawable {\n    func draw()\n}\n```',
        'import': '**import** - Import a module\n\n```vj\nimport collections from "std.collections"\nimport promise from "std.promise"\nimport { parse, stringify } from "std.json"\n```',
        'export': '**export** - Export a symbol from module',
        'async': '**async** - Async function keyword (product surface). Promise helpers live in `std.promise`.\n\n```vj\nasync func load() -> int {\n    return await work()\n}\n```',
        'await': '**await** - Suspend until a thenable / `std.promise` value resolves (only inside `async`)',
        'match': '**match** - Pattern match expression',
        'defer': '**defer** - Run cleanup when scope exits',
        'mod': '**mod** - Nested module declaration',
        'pub': '**pub** - Public visibility modifier',
        'try': '**try** - Begin error handling block\n\n```vj\ntry {\n    riskyOperation()\n} catch (e) {\n    handle(e)\n}\n```',
        'catch': '**catch** - Handle exception (`catch (e)` form)',
        'throw': '**throw** - Throw an error\n\n```vj\nthrow "error message"\n```',
        'true': '**true** - Boolean true value',
        'false': '**false** - Boolean false value',
        'null': '**null** - Null/empty value',
        'this': '**this** - Reference to current object instance'
    };
    return keywords[keyword] || null;
}

function getBuiltinSignature(funcName: string): SignatureHelp | null {
    if (!isPublicBuiltinName(funcName)) return null;
    const builtins: Record<string, { label: string; doc: string; params: ParameterInformation[] }> = {
        'print': {
            label: 'print(value: any) -> void',
            doc: 'Print value to standard output',
            params: [ParameterInformation.create('value: any', 'Value to print')]
        },
        'println': {
            label: 'println(value: any) -> void',
            doc: 'Print value with newline to standard output',
            params: [ParameterInformation.create('value: any', 'Value to print')]
        },
        'eprint': {
            label: 'eprint(value: any) -> void',
            doc: 'Print value to standard error',
            params: [ParameterInformation.create('value: any', 'Value to print to stderr')]
        },
        'eprintln': {
            label: 'eprintln(value: any) -> void',
            doc: 'Print value with newline to standard error',
            params: [ParameterInformation.create('value: any', 'Value to print to stderr')]
        },
        'flush': {
            label: 'flush() -> void',
            doc: 'Flush stdout buffer to ensure all output is written',
            params: []
        },
        'clear': {
            label: 'clear() -> void',
            doc: 'Clear screen using ANSI escape codes',
            params: []
        },
        'readln': {
            label: 'readln() -> string',
            doc: 'Read a line from standard input',
            params: []
        },
        'len': {
            label: 'len(collection: any) -> int',
            doc: 'Get length of a collection or string',
            params: [ParameterInformation.create('collection: any', 'Collection or string')]
        },
        'assert': {
            label: 'assert(condition: bool, message?: string) -> void',
            doc: 'Assert that condition is true',
            params: [
                ParameterInformation.create('condition: bool', 'Condition to check'),
                ParameterInformation.create('message?: string', 'Optional error message')
            ]
        }
    };

    const builtin = builtins[funcName];
    if (!builtin) return null;

    return {
        signatures: [{
            label: builtin.label,
            documentation: builtin.doc,
            parameters: builtin.params
        }],
        activeSignature: 0,
        activeParameter: 0
    };
}

function extendRangeToLine(document: TextDocument, range: Range): Range {
    const line = document.getText(Range.create(
        Position.create(range.start.line, 0),
        Position.create(range.start.line + 1, 0)
    ));

    return Range.create(
        Position.create(range.start.line, 0),
        Position.create(range.start.line + 1, 0)
    );
}

// ============================================================================
// Start Server
// ============================================================================

documents.listen(connection);
connection.listen();
