const path = require('path');
const fs = require('fs');
const os = require('os');
const cp = require('child_process');
const { downloadAndUnzipVSCode, resolveCliPathFromVSCodeExecutablePath, runTests } = require('@vscode/test-electron');

async function main() {
    try {
        const extensionDevelopmentPath = path.resolve(__dirname, '..');
        const extensionTestsPath = path.resolve(__dirname, 'suite', 'index.js');
        const workspacePath = path.resolve(__dirname, 'fixtures');
        const vjDependencyVsix = path.resolve(__dirname, '..', '..', 'vscode-vj', 'vj-language-0.2.20.vsix');
        const vscodeExecutablePath = await downloadAndUnzipVSCode('1.127.0');
        const cliPath = resolveCliPathFromVSCodeExecutablePath(vscodeExecutablePath);
        const extensionsDir = path.join(os.tmpdir(), 'vejs-vscode-test-extensions');

        if (!fs.existsSync(vjDependencyVsix)) {
            throw new Error(`Missing required VJ dependency VSIX: ${vjDependencyVsix}`);
        }
        fs.mkdirSync(extensionsDir, { recursive: true });
        cp.execFileSync(cliPath, ['--install-extension', vjDependencyVsix, '--extensions-dir', extensionsDir], {
            stdio: 'inherit'
        });

        await runTests({
            vscodeExecutablePath,
            extensionDevelopmentPath,
            extensionTestsPath,
            launchArgs: [workspacePath, '--extensions-dir', extensionsDir]
        });
    } catch (error) {
        console.error('Failed to run VEJS extension tests');
        console.error(error);
        process.exit(1);
    }
}

main();
