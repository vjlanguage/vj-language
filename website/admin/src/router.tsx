import { createRootRoute, createRoute, createRouter, lazyRouteComponent, Link, notFound, Outlet, redirect } from '@tanstack/react-router'
import { AdminShell } from '@/components/admin-shell'
import { Button } from '@/components/ui/button'
import { collectionSchema } from '@/lib/content'
import { localeSchema, routeSchema } from '@/lib/cms-api'

const ContentList = lazyRouteComponent(() => import('@/features/content-list'), 'ContentList')
const ContentEditor = lazyRouteComponent(() => import('@/features/content-editor'), 'ContentEditor')
const ExistingEditor = lazyRouteComponent(() => import('@/features/content-editor'), 'ExistingEditor')
const PageEditor = lazyRouteComponent(() => import('@/features/site-content/pages'), 'PageEditor')
const ExistingRelease = lazyRouteComponent(() => import('@/features/releases'), 'ExistingRelease')

const rootRoute = createRootRoute({
  component: Outlet,
  notFoundComponent: () => (
    <main className='mx-auto grid max-w-md gap-4 p-6'>
      <h1 className='page-title'>Page not found</h1>
      <Button asChild className='w-fit'>
        <Link to='/$collection' params={{ collection: 'posts' }}>Go to blog posts</Link>
      </Button>
    </main>
  ),
})

const adminRoute = createRoute({
  getParentRoute: () => rootRoute,
  id: '_admin',
  component: AdminShell,
})

const indexRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/',
  beforeLoad: () => {
    throw redirect({ to: '/$collection', params: { collection: 'posts' }, replace: true })
  },
})

const adminDocumentRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/index.html',
  beforeLoad: () => {
    throw redirect({ to: '/$collection', params: { collection: 'posts' }, replace: true })
  },
})

const mediaRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/media',
  beforeLoad: () => {
    throw redirect({ to: '/resources', replace: true })
  },
})

const collectionRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/$collection',
  params: {
    parse: (raw) => {
      const result = collectionSchema.safeParse(raw.collection)
      if (!result.success) throw notFound()
      return { collection: result.data }
    },
    stringify: ({ collection }) => ({ collection }),
  },
})

const listRoute = createRoute({
  getParentRoute: () => collectionRoute,
  path: '/',
  component: function CollectionListPage() {
    const { collection } = collectionRoute.useParams()
    return <ContentList key={collection} collection={collection} />
  },
})

const newRoute = createRoute({
  getParentRoute: () => collectionRoute,
  path: '/new',
  component: function NewEntryPage() {
    const { collection } = collectionRoute.useParams()
    return <ContentEditor key={collection} collection={collection} />
  },
})

const editRoute = createRoute({
  getParentRoute: () => collectionRoute,
  path: '/$id',
  component: function EditEntryPage() {
    const { collection, id } = editRoute.useParams()
    return <ExistingEditor key={id} collection={collection} id={id} />
  },
})

const settingsRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/settings',
  validateSearch: (raw): { locale?: 'en' | 'zh' } => {
    const locale = localeSchema.safeParse(raw.locale)
    return locale.success ? { locale: locale.data } : {}
  },
  component: lazyRouteComponent(() => import('@/features/site-settings'), 'SiteSettings'),
})

const pagesRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/pages',
  component: lazyRouteComponent(() => import('@/features/site-content/pages'), 'Pages'),
})

const pageEditRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/pages/$page/$locale',
  params: {
    parse: (raw) => {
      const page = routeSchema.safeParse(raw.page)
      const locale = localeSchema.safeParse(raw.locale)
      if (!page.success || !locale.success) throw notFound()
      return { page: page.data, locale: locale.data }
    },
    stringify: (params) => params,
  },
  component: function EditPage() {
    const { page, locale } = pageEditRoute.useParams()
    return <PageEditor id={page} locale={locale} />
  },
})

const destinationsRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/destinations',
  component: lazyRouteComponent(() => import('@/features/site-content/destinations'), 'Destinations'),
})

const resourcesRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/resources',
  component: lazyRouteComponent(() => import('@/features/resources'), 'Resources'),
})

const releasesRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/releases',
  component: lazyRouteComponent(() => import('@/features/releases'), 'Releases'),
})

const newReleaseRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/releases/new',
  component: lazyRouteComponent(() => import('@/features/releases'), 'NewRelease'),
})

const editReleaseRoute = createRoute({
  getParentRoute: () => adminRoute,
  path: '/releases/$id',
  component: function EditRelease() {
    const { id } = editReleaseRoute.useParams()
    return <ExistingRelease key={id} id={id} />
  },
})

export const router = createRouter({
  routeTree: rootRoute.addChildren([
    adminRoute.addChildren([
      indexRoute, adminDocumentRoute, mediaRoute,
      collectionRoute.addChildren([listRoute, newRoute, editRoute]),
      pagesRoute, pageEditRoute, settingsRoute, destinationsRoute, resourcesRoute,
      releasesRoute, newReleaseRoute, editReleaseRoute,
    ]),
  ]),
  basepath: import.meta.env.BASE_URL,
  scrollRestoration: true,
})

declare module '@tanstack/react-router' {
  interface Register {
    router: typeof router
  }
}
