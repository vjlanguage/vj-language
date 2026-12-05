import { useQuery } from '@tanstack/react-query'
import { assetsQuery, destinationsQuery } from '@/lib/cms-api'
import type { ActionCatalog } from './action-editor'

export function useActionCatalog() {
  const destinations = useQuery(destinationsQuery)
  const assets = useQuery(assetsQuery)
  const catalog: ActionCatalog = {
    destinations: destinations.data?.items ?? [],
    assets: assets.data?.items.filter((asset) => asset.kind === 'media' && asset.status === 'ready') ?? [],
  }

  return {
    catalog,
    isPending: destinations.isPending || assets.isPending,
    error: destinations.error ?? assets.error,
    retry: () => {
      if (destinations.isError) void destinations.refetch()
      if (assets.isError) void assets.refetch()
    },
  }
}
