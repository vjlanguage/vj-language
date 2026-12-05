import { type Action, type Card, type Intro, type PageDocument, type Section, type Snippet } from '../../../../content/contracts'
import { Badge } from '@/components/ui/badge'
import type { ActionCatalog } from './action-editor'
import { contentPanel, fieldLabel } from './field-labels'

function PreviewLinks({ actions, catalog }: { actions?: Action[]; catalog: ActionCatalog }) {
  const labels = actions?.filter(({ target }) => {
    if (target.kind === 'external') return catalog.destinations.some((entry) => entry.id === target.destinationId && entry.enabled)
    if (target.kind === 'asset') return catalog.assets.some((entry) => entry.id === target.assetId)
    return true
  }) ?? []
  return labels.length ? <ul className='flex flex-wrap gap-2'>{labels.map(({ id, label }) => (
    <li key={id}><Badge variant='outline'>{label}</Badge></li>
  ))}</ul> : null
}

function Badges({ values }: { values?: string[] }) {
  return values?.length ? <ul className='flex flex-wrap gap-2'>{values.map((text, index) => (
    <li key={index}><Badge variant='secondary'>{text}</Badge></li>
  ))}</ul> : null
}

function PreviewIntro({ intro, catalog, hero }: { intro?: Intro; catalog: ActionCatalog; hero?: boolean }) {
  if (!intro) return null
  return (
    <div className='grid gap-2'>
      {intro.eyebrow && <p className='text-sm text-muted-foreground'>{intro.eyebrow}</p>}
      {hero ? <h2 className='text-2xl font-semibold'>{intro.title}</h2> : <h3 className='text-lg font-semibold'>{intro.title}</h3>}
      {intro.body && <p className='whitespace-pre-wrap'>{intro.body}</p>}
      <Badges values={intro.badges} />
      <PreviewLinks actions={intro.actions} catalog={catalog} />
    </div>
  )
}

function PreviewSnippets({ snippets }: { snippets?: Snippet[] }) {
  return snippets?.map(({ id, filename, code }, index) => (
    <div key={id ?? index} className='min-w-0 overflow-hidden rounded-lg border bg-muted/60'>
      {filename && <div className='truncate border-b px-3 py-2 font-mono text-xs'>{filename}</div>}
      <pre className='overflow-auto px-3 py-2 text-sm'><code>{code}</code></pre>
    </div>
  ))
}

function TextValues({ values, ordered }: { values?: string[]; ordered?: boolean }) {
  if (!values?.length) return null
  const Tag = ordered ? 'ol' : 'ul'
  return <Tag className={ordered ? 'ml-5 list-decimal' : 'ml-5 list-disc'}>{values.map((text, index) => <li key={index}>{text}</li>)}</Tag>
}

function PreviewCard({ card, catalog }: { card: Card; catalog: ActionCatalog }) {
  return (
    <div className='grid min-w-0 content-start gap-2 rounded-lg border p-3'>
      {card.label && <p className='text-xs text-muted-foreground'>{card.label}</p>}
      <h4 className='font-medium'>{card.title}</h4>
      {card.body && <p className='whitespace-pre-wrap'>{card.body}</p>}
      <Badges values={card.badges} />
      <TextValues values={card.items} />
      <PreviewSnippets snippets={card.snippets} />
      <PreviewLinks actions={card.actions} catalog={catalog} />
    </div>
  )
}

function PreviewSection({ section, catalog }: { section: Section; catalog: ActionCatalog }) {
  let content
  switch (section.kind) {
    case 'prose':
      content = section.paragraphs.map((text, index) => <p key={index} className='whitespace-pre-wrap'>{text}</p>)
      break
    case 'list':
      content = <TextValues values={section.items} ordered={section.ordered} />
      break
    case 'cards':
    case 'facts':
    case 'steps':
      content = <div className='grid min-w-0 gap-3 sm:grid-cols-2'>{section.cards.map((card) => <PreviewCard key={card.id} card={card} catalog={catalog} />)}</div>
      break
    case 'code':
      content = <PreviewSnippets snippets={section.snippets} />
      break
    case 'examples':
      content = section.items.map((item) => (
        <div key={item.id} className='grid min-w-0 gap-2 rounded-lg border p-3'>
          <h4 className='font-medium'>{item.title}</h4>
          <p>{item.description}</p>
          <PreviewSnippets snippets={[item.snippet]} />
        </div>
      ))
      break
    case 'actions':
      content = <PreviewLinks actions={section.actions} catalog={catalog} />
      break
    case 'group':
      content = section.sections.map((child) => <PreviewSection key={child.id} section={child} catalog={catalog} />)
      break
    case 'feed':
    case 'downloads':
      content = <p className='text-muted-foreground'>{section.emptyLabel}</p>
      break
  }
  return (
    <section className='grid min-w-0 gap-3 border-t pt-4'>
      {!section.intro?.title && <h3 className='font-medium'>{fieldLabel(section.id)}</h3>}
      <PreviewIntro intro={section.intro} catalog={catalog} />
      {section.fields && <dl className='grid gap-2 md:grid-cols-2'>{Object.entries(section.fields).map(([key, text]) => (
        <div key={key}><dt className='text-xs font-medium text-muted-foreground'>{fieldLabel(key)}</dt><dd>{text}</dd></div>
      ))}</dl>}
      {content}
    </section>
  )
}

export function PagePreview({ document, catalog }: { document: PageDocument; catalog: ActionCatalog }) {
  return (
    <article className={contentPanel} lang={document.locale} aria-label='Page content preview'>
      <PreviewIntro intro={document.hero} catalog={catalog} hero />
      {document.archiveNotice && <p className='rounded-lg border bg-muted/60 p-3'>{document.archiveNotice}</p>}
      {document.sections.map((section) => <PreviewSection key={section.id} section={section} catalog={catalog} />)}
    </article>
  )
}
