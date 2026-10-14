/**
 * Completion context for enum variants: `Color::` / `Color::Re`.
 */

export interface EnumVariantContext {
    enumName: string;
    partial: string;
}

export function parseEnumVariantContext(lineText: string): EnumVariantContext | null {
    const match = lineText.match(/([A-Za-z_]\w*)::\s*([A-Za-z_]\w*)?$/);
    if (!match) {
        return null;
    }
    return {
        enumName: match[1],
        partial: match[2] || ''
    };
}
