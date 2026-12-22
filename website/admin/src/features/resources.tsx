import { useRef, useState } from 'react'
import { useQuery, useQueryClient } from '@tanstack/react-query'
import { DownloadIcon, Trash2Icon, UploadIcon } from 'lucide-react'
import { ConfirmAction } from '@/components/confirm-action'
import { Failure, Loading } from '@/components/status'
import { Badge } from '@/components/ui/badge'
import { Button } from '@/components/ui/button'
import { Input } from '@/components/ui/input'
import { Progress as ProgressBar } from '@/components/ui/progress'
import { Label } from '@/components/ui/label'
import { useAdminMutation } from '@/hooks/use-admin-mutation'
import { updateAsset, uploadAsset, type UploadProgress } from '@/lib/asset-upload'
import { assetDownloadUrl, assetsQuery, uploadPolicyQuery, deleteAsset, type AssetKind } from '@/lib/cms-api'
import { SelectField } from './site-content/editor-fields'
import { contentPanel } from './site-content/field-labels'

const assetKindLabels = {
  bundle: 'Toolchain bundle',
  'checksum-manifest': 'Checksum manifest',
  vsix: 'VS Code extension',
  media: 'Website media',
} as const

function formatSize(bytes: number) {
  if (bytes < 1024) return `${bytes} B`
  if (bytes < 1024 ** 2) return `${(bytes / 1024).toFixed(1)} KiB`
  if (bytes < 1024 ** 3) return `${(bytes / 1024 ** 2).toFixed(1)} MiB`
  return `${(bytes / 1024 ** 3).toFixed(2)} GiB`
}

const kinds = (Object.keys(assetKindLabels) as AssetKind[]).map((value) => ({ value, label: assetKindLabels[value] }))

export function Resources() {
  const assets = useQuery(assetsQuery)
  const policy = useQuery(uploadPolicyQuery)
  const client = useQueryClient()

  return (
    <section className='grid gap-5'>
      <div>
        <h1 className='page-title'>Resource library</h1>
        <p className='page-description'>Upload website media and release files. Select Toolchain bundle for compiler archives, VJ Documentation MCP, and VJ Skills.</p>
      </div>
      {policy.data && <UploadForm maxUploadMiB={policy.data.maxUploadMiB} />}
      {policy.isPending && <Loading>Loading upload settings…</Loading>}
      {policy.isError && <Failure error={policy.error} retry={() => void policy.refetch()} />}
      {assets.isPending && <Loading>Loading resources…</Loading>}
      {assets.isError && <Failure error={assets.error} retry={() => void assets.refetch()} />}
      {assets.data?.items.length === 0 && <p className='text-sm text-muted-foreground'>No resources have been uploaded.</p>}
      {assets.data && (
        <ul className='grid gap-3'>
          {assets.data.items.map((asset) => (
            <li key={asset.id} className='flex min-w-0 flex-wrap items-center justify-between gap-3 rounded-xl border bg-card p-4 shadow-xs'>
              <div className='min-w-0'>
                <h2 className='font-medium wrap-anywhere'>{asset.filename}</h2>
                <p className='mt-1 text-xs text-muted-foreground'>
                  {assetKindLabels[asset.kind]} · {formatSize(asset.size)}{asset.kind !== 'media' && ` · ${asset.id.slice(0, 8)}`}
                </p>
              </div>
              <div className='flex flex-wrap items-center gap-2'>
                <Badge variant={asset.status === 'ready' ? 'outline' : 'secondary'}>{asset.status === 'ready' ? 'Ready' : 'Pending'}</Badge>
                {asset.status === 'ready' && (
                  <Button asChild variant='outline' size='sm'>
                    <a href={assetDownloadUrl(asset.id)} target='_blank' rel='noreferrer' aria-label={`Download ${asset.filename}`}><DownloadIcon aria-hidden='true' /> Download</a>
                  </Button>
                )}
                <ConfirmAction
                  trigger={<Button type='button' variant='ghost' size='icon' aria-label={`Delete ${asset.filename}`} className='text-destructive'><Trash2Icon aria-hidden='true' /></Button>}
                  title='Delete this resource?' description={`“${asset.filename}” will be removed from the resource library if it is unused.`}
                  label='Delete resource' mutationFn={() => deleteAsset(asset.id)}
                  onSuccess={() => client.invalidateQueries({ queryKey: assetsQuery.queryKey, exact: true })}
                  successMessage='Resource deleted.' />
              </div>
            </li>
          ))}
        </ul>
      )}
    </section>
  )
}

function UploadForm({ maxUploadMiB }: { maxUploadMiB: number }) {
  const client = useQueryClient()
  const input = useRef<HTMLInputElement>(null)
  const [file, setFile] = useState<File | null>(null)
  const [kind, setKind] = useState<AssetKind>('media')
  const [progress, setProgress] = useState<UploadProgress | null>(null)
  const invalidSize = file !== null && (file.size === 0 || file.size > maxUploadMiB * 1024 ** 2)
  const upload = useAdminMutation({
    mutationFn: ({ file, kind }: { file: File; kind: AssetKind }) => uploadAsset(client, file, kind, setProgress),
    onSuccess: (asset) => updateAsset(client, asset),
    successMessage: (asset) => `${asset.filename} is ready.`,
  })
  return (
    <form className={contentPanel} onSubmit={(event) => {
      event.preventDefault()
      if (!file || invalidSize || upload.isPending) return
      upload.mutate({ file, kind }, () => {
        setFile(null)
        setProgress(null)
        if (input.current) input.current.value = ''
      })
    }}>
      <h2 className='font-semibold'>Upload file</h2>
      <fieldset className='grid min-w-0 gap-4 sm:grid-cols-2' disabled={upload.isPending}>
        <SelectField label='Resource type' value={kind} options={kinds} onChange={(newKind) => { setKind(newKind); setProgress(null); upload.reset() }} />
        <div className='grid min-w-0 gap-2'>
          <Label htmlFor='resource-file'>File</Label>
          <Input id='resource-file' ref={input} type='file' onChange={(event) => {
            setFile(event.target.files?.item(0) ?? null)
            setProgress(null)
            upload.reset()
          }} />
        </div>
      </fieldset>
      {file && <p className='text-sm wrap-anywhere text-muted-foreground'>{file.name} · {formatSize(file.size)}</p>}
      {invalidSize && <p role='alert' className='text-sm text-destructive'>Choose a file between 1 byte and {maxUploadMiB} MiB.</p>}
      {upload.isPending && progress && <Progress value={progress} />}
      {upload.error && <Failure error={upload.error} />}
      <Button type='submit' disabled={!file || invalidSize || upload.isPending} className='w-fit justify-self-end'>
        <UploadIcon aria-hidden='true' /> {upload.isPending ? 'Uploading…' : upload.error ? 'Retry upload' : 'Upload file'}
      </Button>
    </form>
  )
}

function Progress({ value }: { value: UploadProgress }) {
  const percent = Math.min(100, Math.round(value.loaded * 100 / value.total))
  return (
    <div className='grid gap-2'>
      <Label htmlFor='resource-progress'>Sending file to object storage ({percent}%)</Label>
      <ProgressBar id='resource-progress' value={percent} aria-label={`Upload progress ${percent}%`} />
    </div>
  )
}
