import { CancelledError, type QueryClient } from '@tanstack/react-query'
import { assetsQuery, completeAsset, reserveAsset, type AdminAsset, type AssetKind } from '@/lib/cms-api'
import { isCurrentSession, sessionSignal } from '@/lib/query'

export type UploadProgress =
  | { stage: 'reserving' }
  | { stage: 'uploading'; loaded: number; total: number }
  | { stage: 'verifying' }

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

  progress({ stage: 'reserving' })
  const { asset, upload } = await reserveAsset({
    filename: file.name, contentType: file.type || 'application/octet-stream', kind, size: file.size,
  }, signal)
  checkOwnership()
  await updateAsset(client, asset)
  checkOwnership()

  progress({ stage: 'uploading', loaded: 0, total: file.size })
  await putFile(upload, file, signal, (loaded, total) => progress({ stage: 'uploading', loaded, total }))
  checkOwnership()

  progress({ stage: 'verifying' })
  return completeAsset(asset.id, signal)
}

function putFile(
  upload: { url: string; headers: Record<string, string> },
  file: File,
  signal: AbortSignal,
  progress: (loaded: number, total: number) => void,
) {
  return new Promise<void>((resolve, reject) => {
    const xhr = new XMLHttpRequest()
    const abort = () => xhr.abort()

    xhr.addEventListener('loadend', () => signal.removeEventListener('abort', abort), { once: true })
    xhr.addEventListener('load', () => {
      if (xhr.status >= 200 && xhr.status < 300) resolve()
      else reject(new Error(`Object storage rejected the upload (${xhr.status}).`))
    })
    xhr.addEventListener('error', () => reject(new Error('Could not upload the file to object storage.')))
    xhr.addEventListener('abort', () => reject(new CancelledError()))
    xhr.upload.addEventListener('progress', (event) => progress(event.loaded, event.lengthComputable ? event.total : file.size))

    xhr.open('PUT', upload.url)
    for (const [header, value] of Object.entries(upload.headers)) xhr.setRequestHeader(header, value)
    signal.addEventListener('abort', abort, { once: true })
    try {
      xhr.send(file)
    } catch (error) {
      signal.removeEventListener('abort', abort)
      reject(error)
    }
  })
}
