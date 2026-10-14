const path = require('path');
const Mocha = require('mocha');

async function run() {
    const mocha = new Mocha({
        ui: 'tdd',
        color: true,
        timeout: 20000
    });

    mocha.addFile(path.resolve(__dirname, 'vejs-extension.test.js'));

    return new Promise((resolve, reject) => {
        mocha.run((failures) => {
            if (failures > 0) {
                reject(new Error(`${failures} VEJS tests failed.`));
                return;
            }
            resolve();
        });
    });
}

module.exports = { run };
