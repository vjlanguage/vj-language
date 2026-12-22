import * as fs from 'fs';
import * as os from 'os';
import * as path from 'path';

interface Name { span: { start: number; end: number }; }
type NamePath = { Single: Name } | { Qualified: Name[] };
interface VJType {
    kind: { Name: NamePath } | { Apply: { constructor: NamePath; arguments: VJType[] } } |
        { Array: VJType } | { Pointer: VJType } | { Optional: VJType } |
        { Union: VJType[] } | { Function: { parameters: VJType[]; result: VJType } };
}
interface Parameter { name: Name; ty: VJType | null; mutable: boolean; variadic: boolean; }
interface Signature {
    name: Name;
    asynchronous?: boolean;
    type_parameters?: Name[];
    parameters: Parameter[];
    return_type: VJType | null;
}
interface Declaration { name: Name; type_parameters: Name[]; }
interface ImportSpec {
    specifier: string;
    bindings: Array<{ kind: 'Default' | 'Namespace' | { Named: Name }; local_name: Name }>;
}
interface Item {
    exported: boolean;
    kind: { Function: Signature } | { Import: ImportSpec } |
        { Struct: Declaration & { fields: Parameter[] } } |
        { Enum: Declaration & { variants: Array<{ name: Name; payload: VJType[] }> } } |
        { TypeAlias: Declaration & { ty: VJType } } |
        { Impl: { target_type: VJType; interface_type: VJType | null; methods: Signature[] } };
}
interface CompiledModule { source: string; items: Item[]; }

function declarationView(module: CompiledModule): string {
    // VJRSTD stores UTF-8 spelling operands at their original byte offsets.
    // Read only names from those operands. Function bodies never enter the view.
    const bytes = Buffer.from(module.source);
    const name = ({ span }: Name) => bytes.toString('utf8', span.start, span.end);
    const qualified = (value: NamePath) => 'Single' in value
        ? name(value.Single) : value.Qualified.map(name).join('.');
    function type({ kind }: VJType): string {
        if ('Name' in kind) return qualified(kind.Name);
        if ('Apply' in kind) return `${qualified(kind.Apply.constructor)}<${kind.Apply.arguments.map(type).join(', ')}>`;
        if ('Array' in kind) return `[${type(kind.Array)}]`;
        if ('Pointer' in kind) return `*${type(kind.Pointer)}`;
        if ('Optional' in kind) return `${type(kind.Optional)}?`;
        if ('Union' in kind) return kind.Union.map(type).join(' | ');
        return `(${kind.Function.parameters.map(type).join(', ')}) -> ${type(kind.Function.result)}`;
    }
    const parameters = (names: Name[] = []) => names.length ? `<${names.map(name).join(', ')}>` : '';
    const parameter = (value: Parameter) =>
        `${value.mutable ? 'mut ' : ''}${name(value.name)}${value.ty ? `: ${type(value.ty)}` : ''}${value.variadic ? '...' : ''}`;
    const signature = (value: Signature) =>
        `${value.asynchronous ? 'async ' : ''}func ${name(value.name)}${parameters(value.type_parameters)}` +
        `(${value.parameters.map(parameter).join(', ')})${value.return_type ? ` -> ${type(value.return_type)}` : ''}`;
    const output = ['// Declarations from the installed VJ standard library.'];
    const declarationBody = '{ throw "Editor declaration has no implementation" }';
    for (const { exported, kind } of module.items) {
        if ('Import' in kind) {
            const { specifier, bindings } = kind.Import;
            const source = JSON.stringify(specifier);
            const named = [];
            for (const binding of bindings) {
                const local = name(binding.local_name);
                if (typeof binding.kind === 'object') {
                    const original = name(binding.kind.Named);
                    named.push(local === original ? original : `${original} as ${local}`);
                } else if (binding.kind === 'Default') {
                    output.push(`import ${local} from ${source}`);
                }
            }
            if (named.length) output.push(`${exported ? 'export' : 'import'} { ${named.join(', ')} } from ${source}`);
        } else if ('Function' in kind && exported) {
            output.push(`export ${signature(kind.Function)} ${declarationBody}`);
        } else if ('Struct' in kind && exported) {
            const value = kind.Struct;
            output.push(`export struct ${name(value.name)}${parameters(value.type_parameters)} { ${value.fields.map(parameter).join(', ')} }`);
        } else if ('Enum' in kind && exported) {
            const value = kind.Enum;
            const variants = value.variants.map(variant =>
                name(variant.name) + (variant.payload.length ? `(${variant.payload.map(type).join(', ')})` : ''));
            output.push(`export enum ${name(value.name)}${parameters(value.type_parameters)} { ${variants.join(', ')} }`);
        } else if ('TypeAlias' in kind && exported) {
            const value = kind.TypeAlias;
            output.push(`export type ${name(value.name)}${parameters(value.type_parameters)} = ${type(value.ty)}`);
        } else if ('Impl' in kind && !kind.Impl.interface_type) {
            output.push(`impl ${type(kind.Impl.target_type)} {`);
            output.push(...kind.Impl.methods.map(method => `    ${signature(method)} ${declarationBody}`));
            output.push('}');
        }
    }
    return output.join('\n') + '\n';
}

export function openInstalledStdlib(compilerPath: string): string | null {
    if (!path.isAbsolute(compilerPath)) return null;
    const header = Buffer.from('VJRSTD\x04');
    let root: string | undefined;
    try {
        const installed = fs.realpathSync(compilerPath);
        const archive = fs.readFileSync(path.join(path.dirname(installed), '..', 'stdlib', 'stdlib.vjp'));
        if (!archive.subarray(0, header.length).equals(header)) {
            throw new Error('Unsupported installed Rust standard-library package');
        }
        const modules = JSON.parse(archive.subarray(header.length).toString('utf8')) as Record<string, CompiledModule>;
        root = fs.mkdtempSync(path.join(os.tmpdir(), 'vj-editor-stdlib-'));
        const std = path.join(root, 'std');
        fs.mkdirSync(std);
        for (const [key, module] of Object.entries(modules)) {
            if (!/^[A-Za-z_][A-Za-z_0-9]*\.vj$/.test(key)) {
                throw new Error(`Invalid standard-library module name: ${key}`);
            }
            fs.writeFileSync(path.join(std, key), declarationView(module), { mode: 0o444 });
        }
        const cleanupRoot = root;
        process.once('exit', () => fs.rmSync(cleanupRoot, { recursive: true, force: true }));
        return root;
    } catch (error) {
        if (root) fs.rmSync(root, { recursive: true, force: true });
        if ((error as NodeJS.ErrnoException).code === 'ENOENT') return null;
        throw error;
    }
}
