const fs = require('node:fs')
const path = require('node:path')
const { createRequire } = require('node:module')
const load = createRequire(path.resolve(process.argv[2], 'package.json'))
const mime = load('mime-types')
const entries = Object.entries(mime.types).sort(([left], [right]) => left < right ? -1 : left > right ? 1 : 0)
const lines = values => values.map(value => `    ${JSON.stringify(value)},`).join('\n')
const charsets=Object.entries(load('mime-db')).filter(([,value])=>value.charset).sort(([left],[right])=>left<right?-1:left>right?1:0)
const source = `const extensions = [\n${lines(entries.map(([name]) => name))}\n]\n\nconst mediaTypes = [\n${lines(entries.map(([, type]) => type))}\n]\n\nconst charsetTypes = [\n${lines(charsets.map(([type])=>type))}\n]\n\nconst charsets = [\n${lines(charsets.map(([,value])=>value.charset))}\n]\n`
const lookup = `
func search(names: [string], value: string) -> int {
    mut start = 0
    mut end = names.length
    while start < end {
        let middle = start + (end - start) / 2
        if names[middle] == value { return middle; }
        if names[middle] < value { start = middle + 1; }
        else { end = middle; }
    }
    return -1
}
export func lookup(extension: string) -> string? {
    let index = search(extensions, extension)
    if index < 0 { return null; }
    return mediaTypes[index]
}
export func charset(mediaType: string) -> string? {
    let index = search(charsetTypes, mediaType)
    if index < 0 { return null; }
    return charsets[index]
}
`
fs.writeFileSync(path.resolve(__dirname, '../src/mimeData.vj'), source + lookup)
const licenses = ['mime-types', 'mime-db'].map(name => `${name} ${load(`${name}/package.json`).version}\n\n${fs.readFileSync(path.join(path.dirname(load.resolve(`${name}/package.json`)), 'LICENSE'), 'utf8')}`)
fs.writeFileSync(path.resolve(__dirname, '../src/MIME-LICENSE.txt'), licenses.join('\n\n'))
if (process.argv[3]) fs.writeFileSync(process.argv[3], JSON.stringify({ versions: { mimeTypes: load('mime-types/package.json').version, mimeDb: load('mime-db/package.json').version }, entries, charsets: charsets.map(([type,value])=>[type,value.charset]) }, null, 2) + '\n')
