import { useEffect, useRef, useState, type ComponentProps } from 'react'
import { CancelledError, useMutation, useQuery, useQueryClient } from '@tanstack/react-query'
import MDEditor from '@uiw/react-md-editor/common'
import { z } from 'zod'
import { Button } from '@/components/ui/button'
import { Input } from '@/components/ui/input'
import { Textarea } from '@/components/ui/textarea'
import { ConfirmAction } from '@/components/confirm-action'
import { Failure } from '@/components/status'
import { adminRequest } from '@/lib/api'
import { assetsQuery, type AdminAsset } from '@/lib/cms-api'
import { updateAsset, uploadAsset, type UploadProgress } from '@/lib/asset-upload'
import { isCurrentSession } from '@/lib/query'
import {
  createMarkdownTemplate, deleteMarkdownTemplate, markdownTemplatesQuery,
  type MarkdownTemplate, updateMarkdownTemplate,
} from '@/lib/markdown-templates'
import './markdown-editor.css'

type Props = Pick<ComponentProps<'textarea'>, 'id' | 'name' | 'aria-describedby' | 'aria-invalid' | 'onBlur'> & {
  value: string
  onChange: (value: string) => void
  onBusy: (busy: boolean) => void
}

export function MarkdownEditor({ value, onChange, onBusy, ...props }: Props) {
  const [preview, setPreview] = useState(false)
  const [progress, setProgress] = useState<UploadProgress>()
  const [library, setLibrary] = useState(false)
  const [imageSearch, setImageSearch] = useState('')
  const [templatesOpen, setTemplatesOpen] = useState(false)
  const [templateName, setTemplateName] = useState('')
  const [templateBody, setTemplateBody] = useState('')
  const [editingTemplate, setEditingTemplate] = useState<MarkdownTemplate>()
  const [templatePreview, setTemplatePreview] = useState<MarkdownTemplate>()
  const [templateSearch, setTemplateSearch] = useState('')
  const [templatePage, setTemplatePage] = useState(1)
  const [templateBusy, setTemplateBusy] = useState(false)
  const [templateError, setTemplateError] = useState<Error | null>(null)
  const [failedFiles, setFailedFiles] = useState<File[]>([])
  const [uploadError, setUploadError] = useState<Error | null>(null)
  const root = useRef<HTMLDivElement>(null)
  const currentValue = useRef(value)
  useEffect(() => { currentValue.current = value }, [value])
  const client = useQueryClient()
  const assets = useQuery({ ...assetsQuery, enabled: library })
  const templates = useQuery({ ...markdownTemplatesQuery, enabled: templatesOpen })
  const visibleTemplates = (templates.data?.items ?? []).filter((template) =>
    template.name.toLocaleLowerCase().includes(templateSearch.trim().toLocaleLowerCase()))
  const templatePageCount = Math.max(1, Math.ceil(visibleTemplates.length / 10))
  const pageTemplates = visibleTemplates.slice((templatePage - 1) * 10, templatePage * 10)
  const renderedTemplate = useQuery({
    queryKey: ['admin', 'markdown-template-preview', templatePreview?.id, templatePreview?.bodySource],
    enabled: Boolean(templatePreview),
    queryFn: ({ signal }) => adminRequest('/posts/preview', z.object({ bodyHtml: z.string() }), {
      method: 'POST', body: { body: templatePreview?.bodySource ?? '' }, signal,
    }),
  })
  const images = assets.data?.items.filter(asset =>
    asset.kind === 'media' && asset.status === 'ready' && asset.contentType.startsWith('image/'))
  const matchingImages = images?.filter(image =>
    image.filename.toLocaleLowerCase().includes(imageSearch.trim().toLocaleLowerCase()))
  const rendered = useQuery({
    queryKey: ['post-preview', value],
    enabled: preview && Boolean(value.trim()),
    gcTime: 0,
    queryFn: ({ signal }) => adminRequest('/posts/preview', z.object({ bodyHtml: z.string() }), {
      method: 'POST', body: { body: value }, signal,
    }),
  })

  function insertText(text: string) {
    const editor = root.current?.querySelector('textarea')
    if (!editor) return
    const start = editor.selectionStart
    const next = currentValue.current.slice(0, start) + text + currentValue.current.slice(editor.selectionEnd)
    currentValue.current = next
    onChange(next)
    requestAnimationFrame(() => {
      editor.focus()
      editor.setSelectionRange(start + text.length, start + text.length)
    })
  }

  function insert(asset: AdminAsset) {
    const alt = asset.filename.replace(/[\r\n[\]\\]/g, ' ')
    insertText('![' + alt + '](/api/public/assets/' + encodeURIComponent(asset.id) + ')')
    setLibrary(false)
  }

  async function saveTemplate() {
    const input = { name: templateName, bodySource: editingTemplate ? templateBody : value }
    if (!input.name.trim() || !input.bodySource.trim() || templateBusy) return
    setTemplateBusy(true)
    setTemplateError(null)
    try {
      if (editingTemplate) await updateMarkdownTemplate(editingTemplate, input)
      else await createMarkdownTemplate(input)
      if (isCurrentSession(client)) await client.invalidateQueries({ queryKey: markdownTemplatesQuery.queryKey, exact: true })
      setEditingTemplate(undefined)
      setTemplateName('')
      setTemplateBody('')
    } catch (error) {
      setTemplateError(error instanceof Error ? error : new Error(String(error)))
    } finally {
      setTemplateBusy(false)
    }
  }

  async function removeTemplate(template: MarkdownTemplate) {
    await deleteMarkdownTemplate(template)
    if (isCurrentSession(client)) await client.invalidateQueries({ queryKey: markdownTemplatesQuery.queryKey, exact: true })
    if (editingTemplate?.id === template.id) {
      setEditingTemplate(undefined)
      setTemplateName('')
      setTemplateBody('')
    }
  }

  const upload = useMutation({
    mutationFn: async (files: File[]) => {
      const uploaded: AdminAsset[] = []
      const failed: File[] = []
      const failures: string[] = []
      for (const file of files) {
        try {
          uploaded.push(await uploadAsset(client, file, 'media', setProgress))
        } catch (error) {
          if (error instanceof CancelledError) throw error
          failed.push(file)
          failures.push(`${file.name}: ${error instanceof Error ? error.message : 'Upload failed.'}`)
        }
      }
      return { uploaded, failed, failures }
    },
    onMutate: () => { setUploadError(null); onBusy(true) },
    onSuccess: async ({ uploaded, failed, failures }) => {
      if (!isCurrentSession(client)) return
      for (const asset of uploaded) await updateAsset(client, asset)
      if (uploaded.length) {
        const editor = root.current?.querySelector('textarea')
        const text = currentValue.current
        const start = editor?.selectionStart ?? text.length
        const end = editor?.selectionEnd ?? start
        const references = uploaded.map((asset) => {
          const alt = asset.filename.replace(/[\r\n[\]\\]/g, ' ')
          return `![${alt}](/api/public/assets/${encodeURIComponent(asset.id)})`
        }).join('\n\n')
        const next = `${text.slice(0, start)}${references}${text.slice(end)}`
        currentValue.current = next
        onChange(next)
        requestAnimationFrame(() => {
          editor?.focus()
          editor?.setSelectionRange(start + references.length, start + references.length)
        })
      }
      setFailedFiles(failed)
      setUploadError(failures.length ? new Error(failures.join(' · ')) : null)
    },
    onError: (error) => { setUploadError(error instanceof Error ? error : new Error(String(error))) },
    onSettled: () => { setProgress(undefined); onBusy(false) },
  })
  const picker = useRef<HTMLInputElement>(null)
  return (
    <div ref={root} className='min-w-0 rounded-lg border' data-color-mode='light'>
      <div className='flex flex-wrap items-center gap-2 border-b p-2'>
        <Button type='button' size='sm' variant='outline' disabled={upload.isPending}
          onClick={() => setPreview(!preview)}>{preview ? 'Write' : 'Preview'}</Button>
        {!preview && <>
          <Button type='button' size='sm' variant='ghost' aria-expanded={library}
            onClick={() => setLibrary(!library)}>Image library</Button>
          <Button type='button' size='sm' variant='ghost' aria-expanded={templatesOpen}
            onClick={() => setTemplatesOpen(!templatesOpen)}>Templates</Button>
          <Input type='file' hidden ref={picker} accept='image/*' onChange={event => {
            const files = Array.from(event.target.files ?? [])
            event.target.value = ''
            if (files.length) upload.mutate(files)
          }} multiple />
          <Button type='button' size='sm' variant='ghost' disabled={upload.isPending}
            onClick={() => picker.current?.click()}>{upload.isPending ? 'Uploading…' : 'Upload images'}</Button>
        </>}
        <span className='ml-auto text-xs text-muted-foreground'>{Array.from(value).length.toLocaleString('en')} / 100,000</span>
      </div>
      {progress && <p role='status' className='px-3 py-2 text-sm'>
        {`Uploaded ${progress.loaded.toLocaleString()} bytes`}
      </p>}
      {uploadError && <Failure error={uploadError} />}
      {failedFiles.length > 0 && <div className='flex flex-wrap items-center gap-2 px-3 py-2'>
        <Button type='button' size='sm' variant='outline' disabled={upload.isPending}
          onClick={() => upload.mutate(failedFiles)}>Retry failed uploads ({failedFiles.length})</Button>
        <Button type='button' size='sm' variant='ghost' disabled={upload.isPending}
          onClick={() => { setFailedFiles([]); setUploadError(null) }}>Dismiss upload retries</Button>
      </div>}
      {!preview && templatesOpen && <section aria-label='Markdown templates' className='grid gap-3 border-b p-3'>
        <label htmlFor='markdown-template-search' className='grid gap-2 text-sm font-medium'>Find template
          <Input id='markdown-template-search' type='search' value={templateSearch} onChange={event => {
            setTemplateSearch(event.target.value)
            setTemplatePage(1)
          }} />
        </label>
        <div className='grid gap-2 sm:grid-cols-[minmax(0,1fr)_auto] sm:items-end'>
          <label htmlFor='markdown-template-name' className='grid gap-2 text-sm font-medium'>Template name
            <Input id='markdown-template-name' value={templateName} maxLength={100}
              onChange={event => setTemplateName(event.target.value)} />
          </label>
          <Button type='button' variant='outline' disabled={templateBusy || !templateName.trim() || !(editingTemplate ? templateBody : value).trim()}
            onClick={() => void saveTemplate()}>{templateBusy ? 'Saving…' : editingTemplate ? 'Save template' : 'Save current as template'}</Button>
        </div>
        {editingTemplate && <div className='grid gap-2'>
          <label htmlFor='markdown-template-body' className='text-sm font-medium'>Template Markdown</label>
          <Textarea id='markdown-template-body' value={templateBody} rows={5} disabled={templateBusy} onChange={event => setTemplateBody(event.target.value)} />
          <Button type='button' variant='ghost' className='w-fit' disabled={templateBusy} onClick={() => {
            setEditingTemplate(undefined)
            setTemplateName('')
            setTemplateBody('')
          }}>Cancel template edit</Button>
        </div>}
        {templateError && <Failure error={templateError} />}
        {templates.isPending ? <p role='status' className='text-sm'>Loading templates…</p> :
          templates.isError ? <Failure error={templates.error} retry={() => void templates.refetch()} /> :
          visibleTemplates.length === 0 ? <p className='text-sm text-muted-foreground'>No Markdown templates found.</p> :
          <ul className='grid gap-2'>
            {pageTemplates.map(template => <li key={template.id} className='flex flex-wrap items-center gap-2 rounded-md border p-2'>
              <span className='mr-auto min-w-0 break-words text-sm font-medium'>{template.name}</span>
              <Button type='button' size='sm' variant='outline' disabled={templateBusy || upload.isPending}
                onClick={() => { insertText(template.bodySource); setTemplatesOpen(false) }}>Insert</Button>
              <Button type='button' size='sm' variant='outline' disabled={templateBusy || upload.isPending}
                onClick={() => setTemplatePreview(template)}>Preview</Button>
              <Button type='button' size='sm' variant='ghost' disabled={templateBusy || upload.isPending}
                onClick={() => { setEditingTemplate(template); setTemplateName(template.name); setTemplateBody(template.bodySource); setTemplateError(null) }}>Edit</Button>
              <ConfirmAction trigger={<Button type='button' size='sm' variant='ghost' disabled={templateBusy || upload.isPending}>Delete</Button>}
                title='Delete this template?' description={`“${template.name}” will be removed from the shared template list.`}
                label='Delete template' mutationFn={() => removeTemplate(template)}
                successMessage='Template deleted.' />
            </li>)}
          </ul>}
        {templatePageCount > 1 && <nav aria-label='Template pages' className='flex items-center gap-2'>
          <Button type='button' size='sm' variant='outline' disabled={templatePage <= 1}
            onClick={() => setTemplatePage(templatePage - 1)}>Previous templates</Button>
          <span>Page {templatePage} of {templatePageCount}</span>
          <Button type='button' size='sm' variant='outline' disabled={templatePage >= templatePageCount}
            onClick={() => setTemplatePage(templatePage + 1)}>Next templates</Button>
        </nav>}
        {templatePreview && <section aria-label='Template preview' className='grid gap-3 border-t pt-3'>
          <h3 className='font-semibold'>{templatePreview.name}</h3>
          {renderedTemplate.isPending ? <p role='status'>Rendering template…</p> :
            renderedTemplate.isError ? <Failure error={renderedTemplate.error} retry={() => void renderedTemplate.refetch()} /> :
              <article className='post-preview' dangerouslySetInnerHTML={{ __html: renderedTemplate.data.bodyHtml }} />}
          <Button type='button' size='sm' variant='outline' className='w-fit'
            onClick={() => setTemplatePreview(undefined)}>Close template preview</Button>
        </section>}
      </section>}
      {!preview && library && <div className='grid max-h-64 gap-2 overflow-auto border-b p-3'>
        <label htmlFor='markdown-image-search' className='grid gap-2 text-sm font-medium'>Search images
          <Input id='markdown-image-search' type='search' value={imageSearch} onChange={event => setImageSearch(event.target.value)} />
        </label>
        <div className='flex flex-wrap gap-2'>
        {assets.isPending ? 'Loading images…' : assets.isError ?
          <Failure error={assets.error} retry={() => void assets.refetch()} /> :
          matchingImages?.length ? matchingImages.map(image => (
            <Button key={image.id} type='button' variant='outline' disabled={upload.isPending}
              onClick={() => insert(image)}>{image.filename}</Button>
          )) : images?.length ? 'No matching images.' : 'No uploaded images yet.'}
        </div>
      </div>}
      <div hidden={preview}>
        <MDEditor value={value} onChange={text => { currentValue.current = text ?? ''; onChange(text ?? '') }} preview='edit'
          extraCommands={[]} height={420} minHeight={240}
          textareaProps={{ ...props, readOnly: upload.isPending, 'aria-required': true, placeholder: 'Write in Markdown…',
            onPaste: event => {
              const files = Array.from(event.clipboardData.files).filter(file => file.type.startsWith('image/'))
              if (!files.length) return
              event.preventDefault()
              if (!upload.isPending) upload.mutate(files)
            },
            onDragOver: event => {
              if (event.dataTransfer.types.includes('Files')) {
                event.preventDefault()
                event.dataTransfer.dropEffect = upload.isPending ? 'none' : 'copy'
              }
            },
            onDrop: event => {
              const files = Array.from(event.dataTransfer.files)
              if (!files.length) return
              event.preventDefault()
              if (files.some(file => !file.type.startsWith('image/'))) {
                setUploadError(new Error('Drop image files into the Markdown editor.'))
                return
              }
              if (!upload.isPending) upload.mutate(files)
            } }} />
      </div>
      {preview && <div className='min-h-60 p-5' aria-live='polite'>
        {!value.trim() ? 'Write something to preview it.' : rendered.isPending ? 'Rendering…' :
          rendered.isError ? <Failure error={rendered.error} retry={() => void rendered.refetch()} /> :
          <article className='post-preview' dangerouslySetInnerHTML={{ __html: rendered.data.bodyHtml.replace(
            /<img src="\/api\/public\/assets\/([a-zA-Z0-9-]+)"/g, '<img src="/api/admin/assets/$1/download"',
          ) }} />}
      </div>}
    </div>
  )
}
