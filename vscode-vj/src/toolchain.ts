import * as fs from 'fs';
import * as path from 'path';

export function resolveCompilerPath(configuredPath: string, workspaceRoots: string[]): string {
    const executable = process.platform === 'win32' ? 'vj.exe' : 'vj';
    const pathDirectories = (process.env.PATH || '').split(path.delimiter).filter(Boolean);
    const searchPath = (name: string) => pathDirectories.map(directory => path.resolve(directory, name));
    const setting = configuredPath.trim();
    const candidates = setting
        ? [
            ...(path.isAbsolute(setting) ? [setting] : workspaceRoots.map(root => path.resolve(root, setting))),
            ...(!/[\\/]/.test(setting) ? searchPath(setting) : [])
        ]
        : [
            ...workspaceRoots.flatMap(root => ['zig-out/bin', 'build', 'bin', 'v/bin']
                .map(directory => path.join(root, directory, executable))),
            ...searchPath(executable)
        ];
    return candidates.find(candidate => {
        try {
            fs.accessSync(candidate, fs.constants.X_OK);
            return fs.statSync(candidate).isFile();
        } catch {
            return false;
        }
    }) || setting || executable;
}
