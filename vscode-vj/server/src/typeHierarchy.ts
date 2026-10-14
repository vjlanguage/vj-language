/**
 * Same-document type hierarchy from structs/enums/interfaces + `impl … for`.
 */

import type { ASTNode } from './parser';

export interface TypeHierarchyRange {
    startLine: number;
    startCharacter: number;
    endLine: number;
    endCharacter: number;
}

export interface TypeDecl {
    name: string;
    kind: 'struct' | 'enum' | 'interface' | 'class' | 'type';
    detail?: string;
    range: TypeHierarchyRange;
    selectionRange: TypeHierarchyRange;
    /** When set, Go to Implementation / type hierarchy navigates to this document. */
    uri?: string;
}

function toRange(loc: ASTNode['location']): TypeHierarchyRange {
    return {
        startLine: loc.start.line - 1,
        startCharacter: loc.start.column - 1,
        endLine: loc.end.line - 1,
        endCharacter: loc.end.column - 1
    };
}

function nameSelectionRange(name: string, loc: ASTNode['location']): TypeHierarchyRange {
    return {
        startLine: loc.start.line - 1,
        startCharacter: loc.start.column - 1,
        endLine: loc.start.line - 1,
        endCharacter: loc.start.column - 1 + name.length
    };
}

function containsPosition(
    range: TypeHierarchyRange,
    line: number,
    character: number
): boolean {
    if (line < range.startLine || line > range.endLine) {
        return false;
    }
    if (line === range.startLine && character < range.startCharacter) {
        return false;
    }
    if (line === range.endLine && character > range.endCharacter) {
        return false;
    }
    return true;
}

function stripGenerics(name: string): string {
    const idx = name.indexOf('<');
    return (idx >= 0 ? name.slice(0, idx) : name).trim();
}

function declFromTypeNode(node: ASTNode): TypeDecl | null {
    if (!node.name || !node.location) {
        return null;
    }
    let kind: TypeDecl['kind'];
    switch (node.type) {
        case 'StructDeclaration':
            kind = 'struct';
            break;
        case 'EnumDeclaration':
            kind = 'enum';
            break;
        case 'InterfaceDeclaration':
            kind = 'interface';
            break;
        case 'ClassDeclaration':
            kind = 'class';
            break;
        case 'TypeAlias':
            kind = 'type';
            break;
        default:
            return null;
    }
    return {
        name: node.name,
        kind,
        detail: kind,
        range: toRange(node.location),
        selectionRange: nameSelectionRange(node.name, node.location)
    };
}

/** Collect local type declarations. */
export function collectTypeDeclarations(ast: ASTNode): TypeDecl[] {
    const out: TypeDecl[] = [];
    const visit = (node: ASTNode): void => {
        const decl = declFromTypeNode(node);
        if (decl) {
            out.push(decl);
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);
    return out;
}

interface ImplEdge {
    /** Concrete type being implemented for. */
    typeName: string;
    /** Interface / trait name when `impl Interface for Type`. */
    interfaceName?: string;
    range: TypeHierarchyRange;
    selectionRange: TypeHierarchyRange;
}

function collectImplEdges(ast: ASTNode): ImplEdge[] {
    const edges: ImplEdge[] = [];
    const visit = (node: ASTNode): void => {
        if (node.type === 'ImplBlock' && node.name && node.location) {
            const typeName = stripGenerics(node.name);
            edges.push({
                typeName,
                interfaceName: node.value ? stripGenerics(node.value) : undefined,
                range: toRange(node.location),
                selectionRange: nameSelectionRange(typeName, node.location)
            });
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };
    visit(ast);
    return edges;
}

/**
 * Inherent `impl Type { … }` blocks whose type spelling is in `typeNames`
 * (bare name, import alias, or `alias.Type`).
 */
export function inherentImplementationsForNames(
    ast: ASTNode,
    typeNames: string | string[],
    kind: TypeDecl['kind'] = 'struct'
): TypeDecl[] {
    const names = new Set(
        (Array.isArray(typeNames) ? typeNames : [typeNames]).map(n => stripGenerics(n))
    );
    const out: TypeDecl[] = [];
    for (const edge of collectImplEdges(ast)) {
        if (edge.interfaceName || !names.has(stripGenerics(edge.typeName))) {
            continue;
        }
        const leaf = stripGenerics(edge.typeName).split('.').pop() || edge.typeName;
        out.push({
            name: leaf,
            kind,
            detail: `impl ${edge.typeName}`,
            range: edge.range,
            selectionRange: edge.selectionRange
        });
    }
    return out;
}

/** Inherent `impl Type { … }` blocks for a concrete type (no `for` interface). */
export function inherentImplementationsFor(ast: ASTNode, typeName: string): TypeDecl[] {
    const target = stripGenerics(typeName);
    const decls = collectTypeDeclarations(ast);
    const concrete = decls.find(d => d.name === target);
    const kind = concrete?.kind || 'struct';
    return inherentImplementationsForNames(ast, target, kind);
}

/** Prepare type-hierarchy item for the type under the cursor. */
export function prepareTypeHierarchyAt(
    ast: ASTNode,
    line: number,
    character: number,
    word: string
): TypeDecl | null {
    const decls = collectTypeDeclarations(ast);
    for (const decl of decls) {
        if (containsPosition(decl.selectionRange, line, character)) {
            return decl;
        }
    }
    if (word) {
        for (const decl of decls) {
            if (decl.name === word) {
                return decl;
            }
        }
    }
    return null;
}

/**
 * Supertypes: interfaces from `impl Interface for Type` when Type is selected.
 * `resolveExternalInterface` resolves imported spellings (`Paint`, `draw.Drawable`)
 * to the interface declaration in another module.
 */
export function supertypesFor(
    ast: ASTNode,
    typeName: string,
    resolveExternalInterface?: (interfaceSpelling: string) => TypeDecl | null
): TypeDecl[] {
    const decls = collectTypeDeclarations(ast);
    const byName = new Map(decls.map(d => [d.name, d]));
    const edges = collectImplEdges(ast);
    const out: TypeDecl[] = [];
    const seen = new Set<string>();
    for (const edge of edges) {
        if (edge.typeName !== typeName || !edge.interfaceName) {
            continue;
        }
        const spelling = stripGenerics(edge.interfaceName);
        if (seen.has(spelling)) {
            continue;
        }
        seen.add(spelling);
        const iface = byName.get(spelling) || resolveExternalInterface?.(spelling) || null;
        if (iface) {
            out.push(iface);
        }
    }
    return out;
}

/**
 * Concrete types from `impl Interface for Type` whose interface spelling is in
 * `interfaceNames` (bare name, import alias, or `alias.Interface`).
 */
export function concreteImplementorsFor(
    ast: ASTNode,
    interfaceNames: string | string[],
    resolveExternalConcrete?: (typeSpelling: string) => TypeDecl | null
): TypeDecl[] {
    const names = new Set(
        (Array.isArray(interfaceNames) ? interfaceNames : [interfaceNames]).map(n =>
            stripGenerics(n)
        )
    );
    const decls = collectTypeDeclarations(ast);
    const byName = new Map(decls.map(d => [d.name, d]));
    const edges = collectImplEdges(ast);
    const out: TypeDecl[] = [];
    const seen = new Set<string>();
    for (const edge of edges) {
        if (!edge.interfaceName || !names.has(stripGenerics(edge.interfaceName))) {
            continue;
        }
        if (seen.has(edge.typeName)) {
            continue;
        }
        seen.add(edge.typeName);
        const spelling = stripGenerics(edge.typeName);
        const leaf = spelling.split('.').pop() || spelling;
        const concrete =
            byName.get(spelling) ||
            byName.get(leaf) ||
            resolveExternalConcrete?.(spelling) ||
            null;
        if (concrete) {
            out.push(concrete);
            continue;
        }
        // Imported / remote concrete type: still surface the impl site.
        out.push({
            name: leaf,
            kind: 'struct',
            detail: `impl ${edge.interfaceName} for ${edge.typeName}`,
            range: edge.range,
            selectionRange: edge.selectionRange
        });
    }
    return out;
}

/** Subtypes: concrete types from `impl Interface for Type` when Interface is selected. */
export function subtypesFor(ast: ASTNode, typeName: string): TypeDecl[] {
    return concreteImplementorsFor(ast, typeName);
}

/**
 * Go-to-implementation targets for a type name:
 * - interface → concrete types from `impl Interface for Type`
 * - other types → same-document inherent `impl Type { … }` blocks
 */
export function implementationsFor(ast: ASTNode, typeName: string): TypeDecl[] {
    const decls = collectTypeDeclarations(ast);
    const decl = decls.find(d => d.name === typeName);
    if (!decl) {
        return [];
    }
    if (decl.kind === 'interface') {
        return concreteImplementorsFor(ast, typeName);
    }
    return inherentImplementationsFor(ast, typeName);
}
