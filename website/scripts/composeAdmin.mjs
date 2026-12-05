import { access, cp, rm } from 'node:fs/promises'
import { fileURLToPath } from 'node:url'

const website = new URL('../', import.meta.url)
const source = new URL('admin/dist/', website)
const destination = new URL('dist/admin/', website)

await access(new URL('dist/index.html', website))
await access(new URL('index.html', source))
await rm(destination, { recursive: true, force: true })
await cp(source, destination, { recursive: true })
console.log(`Combined website and admin assets in ${fileURLToPath(new URL('dist/', website))}`)
