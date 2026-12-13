import { CancelledError, type QueryClient } from '@tanstack/react-query'
import { assetsQuery, uploadAssetFile, type AdminAsset, type AssetKind } from '@/lib/cms-api'
import { isCurrentSession, sessionSignal } from '@/lib/query'

export type UploadProgress =
  | { stage: 'uploading'; loaded: number; total: number }

const idleTimeoutMs = 60_000

async function uploadStep<T>(
  session: AbortSignal,
  message: string,
  run: (signal: AbortSignal, activity: (waitingForStorage?: boolean) => void) => Promise<T>,
) {
  const deadline = new AbortController()
  const signal = AbortSignal.any([session, deadline.signal])
  let timer: number | undefined
  const activity = (waitingForStorage = false) => {
    window.clearTimeout(timer)
    timer = window.setTimeout(() => deadline.abort(), waitingForStorage ? 1900_000 : idleTimeoutMs)
  }
  activity()
  try {
    return await run(signal, activity)
  } catch (error) {
    if (session.aborted) throw new CancelledError()
    if (deadline.signal.aborted) throw new Error(message, { cause: error })
    throw error
  } finally {
    window.clearTimeout(timer)
  }
}

export async function updateAsset(client: QueryClient, asset: AdminAsset) {
  const filter = { queryKey: assetsQuery.queryKey, exact: true }
  await client.cancelQueries(filter)
  if (!isCurrentSession(client)) return

  const data = client.getQueryData(assetsQuery.queryKey)
  if (!data) {
    void client.invalidateQueries(filter)
    return
  }

  const existing = data.items.some(({ id }) => id === asset.id)
  client.setQueryData(assetsQuery.queryKey, {
    ...data,
    items: existing ? data.items.map((item) => item.id === asset.id ? asset : item) : [asset, ...data.items],
  })
}

export async function uploadAsset(
  client: QueryClient, file: File, kind: AssetKind, progress: (value: UploadProgress) => void,
) {
  const signal = sessionSignal(client)
  if (!signal) throw new CancelledError()
  const checkOwnership = () => {
    if (signal.aborted || !isCurrentSession(client)) throw new CancelledError()
  }

  progress({ stage: 'uploading', loaded: 0, total: file.size })
  const asset = await uploadStep(signal, 'The website API stopped responding.', (step, activity) =>
    uploadAssetFile(file, kind, step, (loaded, total) => {
      activity(file.size > 128 * 1024 ** 2 && loaded === total)
      progress({ stage: 'uploading', loaded, total })
    }))
  checkOwnership()
  return asset
}
