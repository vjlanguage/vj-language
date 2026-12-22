const { spawnSync } = require('node:child_process');

const [command, ...args] = process.argv.slice(2);
const target = `${process.platform}-${process.arch}`;
if (!['package', 'publish'].includes(command)
    || !['darwin-arm64', 'darwin-x64', 'linux-arm64', 'linux-x64'].includes(target)
    || args.some(arg => arg === '-t' || arg === '--target' || arg.startsWith('--target='))) {
    console.error('Package or publish the VJ extension on its target macOS or Linux host.');
    process.exit(1);
}

const result = spawnSync('vsce', [command, '--target', target, ...args], { stdio: 'inherit' });
if (result.error) {
    console.error(result.error.message);
}
process.exit(result.status ?? 1);
