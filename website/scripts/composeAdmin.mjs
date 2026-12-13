import { access } from 'node:fs/promises'

const website = new URL('../', import.meta.url)
await access(new URL('dist/frontend/index.html', website))
await access(new URL('dist/admin/index.html', website))
console.log('Built independent public and admin assets in dist/frontend and dist/admin')
