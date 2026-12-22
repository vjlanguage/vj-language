/**
 * Document formatting via the native vjfmt owner.
 *
 * The TypeScript language server must own `textDocument/formatting` and
 * delegate to the native formatter binary — not the VS Code extension client.
 */

import { execFileSync } from 'child_process';
import * as fs from 'fs';
import * as os from 'os';
import * as path from 'path';
import { Position, Range, TextEdit } from 'vscode-languageserver/node';

function candidateExists(candidate: string): boolean {
    try {
        return fs.existsSync(candidate) && fs.statSync(candidate).isFile();
    } catch {
        return false;
    }
}

/**
 * Resolve the native vjfmt executable path.
 * Order: explicit config, env, bundled executable, workspace build, bare `vjfmt` on PATH.
 */
export function resolveVjfmtPath(configured?: string): string | undefined {
    const explicit = (configured || '').trim();
    if (explicit) {
        if (explicit === 'vjfmt' || candidateExists(explicit)) {
            return explicit;
        }
    }
    const fromEnv = (process.env.VJ_VJFMT_PATH || process.env.VJFMT_PATH || '').trim();
    if (fromEnv && candidateExists(fromEnv)) {
        return fromEnv;
    }

    const bundled = path.resolve(__dirname, '..', '..', 'bin', 'vjfmt');
    if (candidateExists(bundled)) {
        return bundled;
    }

    const roots = [process.cwd(), __dirname];
    for (const root of roots) {
        let dir = root;
        for (let depth = 0; depth < 10; depth++) {
            const candidate = path.join(dir, 'zig-out', 'bin', 'vjfmt');
            if (candidateExists(candidate)) {
                return candidate;
            }
            const parent = path.dirname(dir);
            if (parent === dir) {
                break;
            }
            dir = parent;
        }
    }
    return 'vjfmt';
}

/**
 * Format `text` with vjfmt. Returns null when the formatter is unavailable or
 * fails. Synchronous so LSP request ordering (format before shutdown) stays
 * deterministic under batched stdio clients.
 */
export function formatTextWithVjfmt(text: string, vjfmtPath: string): string | null {
    const tempDir = fs.mkdtempSync(path.join(os.tmpdir(), 'vjls-ts-fmt-'));
    const tempFile = path.join(tempDir, 'document.vj');
    try {
        fs.writeFileSync(tempFile, text, 'utf8');
        execFileSync(vjfmtPath, [tempFile], {
            timeout: 15000,
            maxBuffer: 4 * 1024 * 1024,
            stdio: ['ignore', 'pipe', 'pipe']
        });
        return fs.readFileSync(tempFile, 'utf8');
    } catch {
        return null;
    } finally {
        fs.rmSync(tempDir, { recursive: true, force: true });
    }
}

/** Full-document TextEdit when formatted text differs from the original. */
export function fullDocumentFormatEdit(
    original: string,
    formatted: string
): TextEdit[] {
    if (formatted === original) {
        return [];
    }
    const lines = original.split('\n');
    const endLine = Math.max(0, lines.length - 1);
    const endCharacter = lines.length > 0 ? lines[lines.length - 1].length : 0;
    return [
        TextEdit.replace(
            Range.create(Position.create(0, 0), Position.create(endLine, endCharacter)),
            formatted
        )
    ];
}
