import { useQuery } from '@tanstack/react-query'
import { assetsQuery, destinationsQuery, pagesQuery } from '@/lib/cms-api'
import { isCustomRouteId } from '../../../../content/contracts'
import type { ActionCatalog } from './action-editor'

export function useActionCatalog() {
  const destinations = useQuery(destinationsQuery)
  const assets = useQuery(assetsQuery)
  const pages = useQuery(pagesQuery)
  const catalog: ActionCatalog = {
    pages: [...new Set(pages.data?.items.map(page => page.id).filter(isCustomRouteId) ?? [])],
    destinations: destinations.data?.items ?? [],
    assets: assets.data?.items.filter((asset) => asset.kind === 'media' && asset.status === 'ready') ?? [],
  }

  return {
    catalog,
    isPending: destinations.isPending || assets.isPending || pages.isPending,
    error: destinations.error ?? assets.error ?? pages.error,
    retry: () => {
      if (destinations.isError) void destinations.refetch()
      if (pages.isError) void pages.refetch()
      if (assets.isError) void assets.refetch()
    },
  }
}
