import { queryOptions } from '@tanstack/react-query'
import { z } from 'zod'
import {
  iconIds, isCustomRouteId, locales, routePaths, type BuiltinRouteId, type CustomRouteId, type Locale, type PageDocument, type RouteId, type Section, type SiteDocument,
} from '../../../content/contracts'
import { adminRequest, ApiError } from '@/lib/api'

const builtinRouteSchema = z.enum(Object.keys(routePaths) as BuiltinRouteId[])
export const routeSchema = z.union([builtinRouteSchema, z.custom<CustomRouteId>(value => typeof value === 'string' && isCustomRouteId(value))])
export const localeSchema = z.enum(locales)
const id = z.string()
const date = z.iso.datetime()
const fields = z.record(z.string(), z.string())
const texts = z.array(z.string())
const destinationSchema = z.object({ id, url: z.string(), enabled: z.boolean(), newTab: z.boolean() })
const actionSchema = z.object({
  id, label: z.string(), openInNewTab: z.boolean().optional(), target: z.discriminatedUnion('kind', [
    z.object({ kind: z.literal('route'), routeId: routeSchema }),
    z.object({ kind: z.literal('anchor'), anchorId: id }),
    z.object({ kind: z.literal('external'), destinationId: id }),
    z.object({ kind: z.literal('asset'), assetId: id }),
  ]),
})
const actions = z.array(actionSchema)
const intro = z.object({
  title: z.string(), eyebrow: z.string().optional(), body: z.string().optional(),
  badges: texts.optional(), actions: actions.optional(),
})
const icon = z.enum(iconIds)
const snippet = z.object({
  id: id.optional(), filename: z.string().optional(), language: z.enum(['bash', 'vj', 'text']), code: z.string(),
})
const card = z.object({
  id, title: z.string(), label: z.string().optional(), body: z.string().optional(), badges: texts.optional(),
  items: texts.optional(), fields: fields.optional(), icon: icon.optional(),
  snippets: z.array(snippet).optional(), actions: actions.optional(),
})
const example = z.object({
  id, title: z.string(), description: z.string(), category: z.string(), icon, snippet,
})
const block = z.object({ id, intro: intro.optional(), fields: fields.optional() })
const product = z.enum(['toolchain', 'vscode'])
const section: z.ZodType<Section> = z.lazy(() => z.discriminatedUnion('kind', [
  block.extend({ kind: z.literal('prose'), paragraphs: texts }),
  block.extend({ kind: z.literal('list'), ordered: z.boolean(), items: texts }),
  block.extend({ kind: z.enum(['cards', 'facts', 'steps']), cards: z.array(card) }),
  block.extend({ kind: z.literal('code'), snippets: z.array(snippet) }),
  block.extend({ kind: z.literal('examples'), items: z.array(example) }),
  block.extend({ kind: z.literal('actions'), actions }),
  block.extend({ kind: z.literal('group'), sections: z.array(section) }),
  block.extend({ kind: z.literal('feed'), collection: z.enum(['posts', 'releases']), emptyLabel: z.string() }),
  block.extend({ kind: z.literal('downloads'), product, emptyLabel: z.string() }),
]))
const pageSchema: z.ZodType<PageDocument> = z.object({
  id: routeSchema, locale: localeSchema, seo: z.object({ title: z.string(), description: z.string() }),
  hero: intro, sections: z.array(section), archiveNotice: z.string().optional(),
})
const editorial = z.object({ title: z.string(), description: z.string(), back: z.string(), missing: z.string() })
const siteSchema: z.ZodType<SiteDocument> = z.object({
  locale: localeSchema, siteName: z.string(), languageLabel: z.string(), tagline: z.string(),
  description: z.string(), navigation: actions, primaryAction: actionSchema, headerLinks: actions,
  footerGroups: z.array(z.object({ id, title: z.string(), links: actions })),
  copyright: z.string(), securityDeclaration: z.string(), securityDeclarationIconAssetId: z.string(), legalLinks: actions,
  notices: z.partialRecord(builtinRouteSchema, z.string()),
  menuLabels: z.object({ open: z.string(), close: z.string(), language: z.string(), theme: z.string() }),
  editorial: z.object({ posts: editorial, releases: editorial }),
})

export const assetKindSchema = z.enum(['bundle', 'checksum-manifest', 'vsix', 'media'])
const releaseAssetKind = assetKindSchema.exclude(['media'])
const assetMetadata = z.object({
  filename: z.string(), contentType: z.string(), size: z.number().int().nonnegative(),
})
const assetSchema = assetMetadata.extend({
  id, kind: assetKindSchema, status: z.enum(['pending', 'ready']), expiresAt: z.string().optional(),
})
const releaseAsset = z.object({ assetId: id, kind: releaseAssetKind, target: z.string().optional() })
const releaseTranslation = z.object({
  locale: localeSchema, title: z.string(), summary: z.string(), notes: z.string(),
})
const releaseInput = z.object({
  product, version: z.string(), slug: z.string(), channel: z.enum(['candidate', 'production']),
  translations: z.array(releaseTranslation), assets: z.array(releaseAsset), issuerEvidence: z.string(),
})
const releaseSchema = releaseInput.extend({
  id, status: z.enum(['draft', 'published', 'withdrawn']), legacy: z.boolean().optional(),
  publishedAt: date.nullable(), createdAt: date, updatedAt: date,
  assets: z.array(releaseAsset.extend(assetMetadata.shape)),
})

export type AdminAsset = z.infer<typeof assetSchema>
export type AssetKind = AdminAsset['kind']
export type AssetMetadata = z.infer<typeof assetMetadata> & { kind: AssetKind }
export type AdminRelease = z.infer<typeof releaseSchema>
export type ReleaseValues = z.infer<typeof releaseInput>

function list<S extends z.ZodType>(schema: S) {
  return z.object({ items: z.array(schema) })
}

export const pagesQuery = queryOptions({
  queryKey: ['admin', 'pages'],
  queryFn: ({ signal }) => adminRequest('/pages', list(z.object({ id: routeSchema, locale: localeSchema, title: z.string() })), { signal }),
})

export function pageQuery(id: RouteId, locale: Locale) {
  return queryOptions({
    queryKey: ['admin', 'pages', id, locale],
    queryFn: async ({ signal }): Promise<PageDocument> => {
      try {
        return await adminRequest(`/pages/${id}/${locale}`, pageSchema, { signal })
      } catch (error) {
        if (!isCustomRouteId(id) || !(error instanceof ApiError) || error.status !== 404) throw error
        return { id, locale, seo: { title: '', description: '' }, hero: { title: '', body: '' }, sections: [] }
      }
    },
  })
}

export function unpublishPage(id: CustomRouteId) {
  return adminRequest(`/pages/${id}`, z.undefined(), { method: 'DELETE' })
}

export function savePage(document: PageDocument) {
  return adminRequest(`/pages/${document.id}/${document.locale}`, pageSchema, { method: 'PUT', body: document })
}

export function siteQuery(locale: Locale) {
  return queryOptions({
    queryKey: ['admin', 'site', locale],
    queryFn: ({ signal }) => adminRequest(`/site/${locale}`, siteSchema, { signal }),
  })
}

export function saveSite(document: SiteDocument) {
  return adminRequest(`/site/${document.locale}`, siteSchema, { method: 'PUT', body: document })
}

export const destinationsQuery = queryOptions({
  queryKey: ['admin', 'destinations'],
  queryFn: ({ signal }) => adminRequest('/destinations', list(destinationSchema), { signal }),
})

export function saveDestination(destination: z.infer<typeof destinationSchema>, existing: boolean) {
  return adminRequest(existing ? `/destinations/${encodeURIComponent(destination.id)}` : '/destinations',
    destinationSchema, { method: existing ? 'PUT' : 'POST', body: destination })
}

export function deleteDestination(id: string) {
  return adminRequest(`/destinations/${encodeURIComponent(id)}`, z.undefined(), { method: 'DELETE' })
}

export const uploadPolicyQuery = queryOptions({
  queryKey: ['admin', 'upload-policy'],
  queryFn: ({ signal }) => adminRequest('/assets/policy', z.object({ maxUploadMiB: z.number().int().positive() }), { signal }),
})

export const assetsQuery = queryOptions({
  queryKey: ['admin', 'assets'],
  queryFn: ({ signal }) => adminRequest('/assets', list(assetSchema).extend({ maxUploadMiB: z.number().int().positive() }), { signal }),
})

export function uploadAssetFile(
  file: File, kind: AssetKind, signal: AbortSignal, onProgress: (loaded: number, total: number) => void,
): Promise<AdminAsset> {
  const form = new FormData()
  form.set('kind', kind)
  form.set('file', file, file.name)
  return new Promise((resolve, reject) => {
    const xhr = new XMLHttpRequest()
    const abort = () => xhr.abort()
    xhr.addEventListener('loadend', () => signal.removeEventListener('abort', abort), { once: true })
    xhr.addEventListener('load', () => {
      const data: unknown = (() => { try { return JSON.parse(xhr.responseText) } catch { return undefined } })()
      if (xhr.status < 200 || xhr.status >= 300) {
        const error = z.object({ message: z.string() }).safeParse(data)
        reject(new Error(error.success ? error.data.message : `Upload failed (${xhr.status}).`))
        return
      }
      const parsed = assetSchema.safeParse(data)
      if (!parsed.success) reject(new Error('The website API returned an unexpected response.'))
      else resolve(parsed.data)
    })
    xhr.addEventListener('error', () => reject(new Error('Could not reach the website API.')))
    xhr.addEventListener('abort', () => reject(new DOMException('Upload cancelled.', 'AbortError')))
    xhr.upload.addEventListener('progress', (event) => onProgress(event.loaded, event.lengthComputable ? event.total : file.size))
    xhr.open('POST', '/api/admin/assets')
    xhr.timeout = 0
    signal.addEventListener('abort', abort, { once: true })
    try { xhr.send(form) } catch (error) { signal.removeEventListener('abort', abort); reject(error) }
  })
}

export function deleteAsset(id: string) {
  return adminRequest(`/assets/${encodeURIComponent(id)}`, z.undefined(), { method: 'DELETE' })
}

export function assetDownloadUrl(id: string) {
  return `/api/admin/assets/${encodeURIComponent(id)}/download`
}

export const releasesQuery = queryOptions({
  queryKey: ['admin', 'releases'],
  queryFn: ({ signal }) => adminRequest('/releases', list(releaseSchema), { signal }),
})

function releasePath(id: string) {
  return `/releases/${encodeURIComponent(id)}`
}

export function releaseQuery(id: string) {
  return queryOptions({
    queryKey: ['admin', 'releases', id],
    queryFn: ({ signal }) => adminRequest(releasePath(id), releaseSchema, { signal }),
  })
}

export function saveRelease(release: ReleaseValues, id?: string) {
  return adminRequest(id ? releasePath(id) : '/releases', releaseSchema, { method: id ? 'PUT' : 'POST', body: release })
}

export function setReleaseStatus(id: string, operation: 'publish' | 'withdraw') {
  return adminRequest(`${releasePath(id)}/${operation}`, releaseSchema, { method: 'POST' })
}

export function deleteRelease(id: string) {
  return adminRequest(releasePath(id), z.undefined(), { method: 'DELETE' })
}
