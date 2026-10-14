/** Canonical compiler metadata consumed by tooling, never reconstructed here. */

import { execFileSync } from 'child_process';
import { existsSync, readdirSync, statSync } from 'fs';
import { dirname, isAbsolute, join, resolve } from 'path';

export interface VJMetadataSourceSpan {
    startLine: number;
    startColumn: number;
    endLine: number;
    endColumn: number;
}

export interface VJMetadataField {
    name: string;
    typeId: number;
    visibility: number;
    index: number;
}

export interface VJMetadataType {
    id: number;
    kind: number;
    flags: number;
    name: string;
    fields: VJMetadataField[];
    sourceSpan?: VJMetadataSourceSpan;
}

export interface VJMetadataFunction {
    id: number;
    flags: number;
    visibility: number;
    name: string;
    returnTypeId: number;
    sourceSpan?: VJMetadataSourceSpan;
}

export interface VJMetadataManifest {
    schemaVersion: number;
    profile: number;
    artifactIdentity: string | number;
    moduleName: string;
    sourceFile: string;
    types: VJMetadataType[];
    functions: VJMetadataFunction[];
}

/** Find compiler-owned artifacts when the editor has not configured one.
 * Discovery is deterministic and bounded to workspace-owned locations. */
export function discoverVJMetadataPath(workspaceRoot: string = process.cwd()): string {
    const configured = process.env.VJ_METADATA_PATH;
    const candidates = configured ? [configured] : [
        join(workspaceRoot, '.vj', 'metadata.vjbc'),
        join(workspaceRoot, '.vj', 'metadata.bin'),
        join(workspaceRoot, 'zig-out', 'metadata.vjbc'),
        join(workspaceRoot, 'zig-out', 'metadata.bin')
    ];
    for (const candidate of candidates) {
        if (existsSync(candidate)) return resolve(candidate);
    }
    const cacheRoot = join(workspaceRoot, '.vj-run-cache');
    if (!existsSync(cacheRoot)) return '';
    const queue = [cacheRoot];
    let visited = 0;
    while (queue.length > 0 && visited < 512) {
        const current = queue.shift() as string;
        visited++;
        let entries: string[];
        try { entries = readdirSync(current); } catch { continue; }
        for (const entry of entries) {
            const path = join(current, entry);
            if (entry.endsWith('.vjbc') || entry.endsWith('.metadata')) {
                return resolve(path);
            }
            try {
                if (!entry.startsWith('.') || entry === 'linked' || entry === 'shared-modules') {
                    if (existsSync(path) && statSync(path).isDirectory()) queue.push(path);
                }
            } catch { /* ignore disappeared cache entries */ }
        }
    }
    return '';
}

/** Load the compiler-owned manifest. Invalid or unavailable artifacts fail closed. */
export function loadVJMetadataManifest(
    compilerPath: string,
    metadataPath: string
): VJMetadataManifest | null {
    const resolvedMetadataPath = metadataPath || discoverVJMetadataPath();
    if (!compilerPath || !resolvedMetadataPath) return null;
    try {
        const output = execFileSync(
            compilerPath,
            ['inspect-metadata', '--json', resolvedMetadataPath],
            { encoding: 'utf8', timeout: 3000, maxBuffer: 8 * 1024 * 1024 }
        );
        const manifest = JSON.parse(output) as VJMetadataManifest;
        if (!manifest || typeof manifest.moduleName !== 'string' ||
            !Array.isArray(manifest.types) || !Array.isArray(manifest.functions)) {
            return null;
        }
        return manifest;
    } catch {
        return null;
    }
}

export function metadataCompletionNames(
    manifest: VJMetadataManifest | null,
    prefix: string
): Array<{ label: string; detail: string; kind: 'type' | 'function' }> {
    if (!manifest) return [];
    const items: Array<{ label: string; detail: string; kind: 'type' | 'function' }> = [];
    for (const type of manifest.types) {
        if (type.name.startsWith(prefix)) {
            items.push({ label: type.name, detail: `canonical type #${type.id}`, kind: 'type' });
        }
    }
    for (const fn of manifest.functions) {
        if (fn.name.startsWith(prefix)) {
            items.push({ label: fn.name, detail: `canonical function #${fn.id}`, kind: 'function' });
        }
    }
    return items;
}

export function metadataHover(
    manifest: VJMetadataManifest | null,
    name: string
): string | null {
    if (!manifest) return null;
    const type = manifest.types.find(candidate => candidate.name === name);
    if (type) {
        const fields = type.fields.map(field => `${field.name}: type#${field.typeId}`).join(', ');
        return `**Canonical type** \`${type.name}\`\\n\\n- module: \`${manifest.moduleName}\`\\n- type id: \`${type.id}\`\\n- artifact identity: \`${manifest.artifactIdentity}\`\\n- fields: ${fields || 'none'}`;
    }
    const fn = manifest.functions.find(candidate => candidate.name === name);
    if (fn) {
        return `**Canonical function** \`${fn.name}\`\\n\\n- module: \`${manifest.moduleName}\`\\n- function id: \`${fn.id}\`\\n- return type id: \`${fn.returnTypeId}\`\\n- artifact identity: \`${manifest.artifactIdentity}\``;
    }
    return null;
}

export function metadataDefinition(
    manifest: VJMetadataManifest | null,
    metadataPath: string,
    name: string
): { sourceFile: string; span: VJMetadataSourceSpan } | null {
    if (!manifest) return null;
    const candidate = manifest.types.find(type => type.name === name) ||
        manifest.functions.find(fn => fn.name === name);
    if (!candidate || !candidate.sourceSpan || !manifest.sourceFile) return null;
    const candidates = isAbsolute(manifest.sourceFile)
        ? [manifest.sourceFile]
        : [resolve(dirname(metadataPath), manifest.sourceFile), resolve(manifest.sourceFile)];
    const sourceFile = candidates.find(candidatePath => existsSync(candidatePath));
    if (!sourceFile) return null;
    return { sourceFile, span: candidate.sourceSpan };
}
