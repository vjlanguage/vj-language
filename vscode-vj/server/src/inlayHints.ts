/**
 * Inlay hints for inferred binding types on untyped `let` / `const` / if-let.
 */

import type { ASTNode } from './parser';

export interface InferredTypeHint {
    /** 0-based line. */
    line: number;
    /** 0-based character (insert after the binding name). */
    character: number;
    label: string;
}

function isUsefulInferredType(typeName: string | undefined): typeName is string {
    return !!typeName && typeName !== 'unknown' && typeName !== 'import' && typeName !== 'any';
}

/**
 * Collect `: T` inlay hints for untyped bindings whose inferred type is known.
 */
export function collectInferredTypeInlayHints(
    ast: ASTNode,
    getBindingType: (name: string, line?: number, character?: number) => string | undefined
): InferredTypeHint[] {
    const hints: InferredTypeHint[] = [];

    const visit = (node: ASTNode): void => {
        if (
            (node.type === 'VariableDeclaration' || node.type === 'LetBinding') &&
            node.name &&
            !node.dataType &&
            node.location
        ) {
            const inferred = getBindingType(
                node.name,
                node.location.start.line - 1,
                node.location.start.column - 1
            );
            if (isUsefulInferredType(inferred)) {
                hints.push({
                    line: node.location.start.line - 1,
                    character:
                        node.location.start.column - 1 +
                        (node.type === 'LetBinding' ? 'let '.length : 0) +
                        node.name.length,
                    label: `: ${inferred}`
                });
            }
        }
        if (
            node.type === 'ConstructorPattern' &&
            node.isTypePattern &&
            node.name &&
            node.children?.length === 1
        ) {
            const binding = node.children[0];
            if (binding.type === 'Identifier' && binding.name && binding.location) {
                const inferred = getBindingType(
                    binding.name,
                    binding.location.start.line - 1,
                    binding.location.start.column - 1
                );
                if (isUsefulInferredType(inferred)) {
                    hints.push({
                        line: binding.location.start.line - 1,
                        character: binding.location.start.column - 1 + binding.name.length,
                        label: `: ${inferred}`
                    });
                }
            }
        }
        for (const child of node.children || []) {
            visit(child);
        }
    };

    visit(ast);
    return hints;
}
