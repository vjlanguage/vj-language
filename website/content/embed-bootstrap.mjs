import { readFileSync, writeFileSync } from 'node:fs'

const seed = JSON.parse(readFileSync(new URL('./bootstrap.json', import.meta.url), 'utf8'))
// Keep interpolation in code samples literal until the CMS parses the JSON.
const encode = value => JSON.stringify(value).replaceAll('${', '\\u0024{')
const pageDefinitions = seed.pages.map((page, index) => {
  return `func seedPage${index}() -> string {
    return ${JSON.stringify(encode(page))};
}`
}).join('\n\n')
const pageArray = seed.pages.map((_, index) => `seedPage${index}()`).join(' + "," + ')
const shell = encode({ sites: seed.sites, destinations: seed.destinations }).slice(1)
const suffix = JSON.stringify(`],${shell}`)
const source = `${pageDefinitions}

export func seedData() -> string {
    return "{\\"pages\\":[" + ${pageArray} + ${suffix};
}
`
writeFileSync(new URL('../api/src/cmsSeeds.vj', import.meta.url), source)
