import { contentId } from '@/lib/content-id'
import { Accordion, AccordionContent, AccordionItem, AccordionTrigger } from '@/components/ui/accordion'
import { iconIds, isCustomRouteId, type Card, type Example, type IconId, type Intro, type RouteId, type Section, type Snippet } from '../../../../content/contracts'
import { ActionList, type ActionCatalog } from './action-editor'
import { useState } from 'react'
import { OrderedFields, SelectField, TextField, TextList } from './editor-fields'
import { fieldLabel, twoColumns } from './field-labels'

type EditorProps<T> = { value: T; onChange: (value: T) => void }

export function FixedFields({ value = {}, onChange }: EditorProps<Record<string, string> | undefined>) {
  if (!Object.keys(value).length) return null

  return (
    <div className={twoColumns}>
      {Object.entries(value).map(([key, text]) => (
        <TextField key={key} label={fieldLabel(key)} value={text} multiline onChange={(updated) => onChange({ ...value, [key]: updated })} />
      ))}
    </div>
  )
}

export function IntroFields({ value, onChange, catalog }: EditorProps<Intro> & { catalog: ActionCatalog }) {
  return (
    <div className='grid min-w-0 gap-4'>
      <div className={twoColumns}>
        <TextField label='Title' value={value.title} onChange={(title) => onChange({ ...value, title })} />
        {value.eyebrow !== undefined && <TextField label='Eyebrow' value={value.eyebrow} onChange={(eyebrow) => onChange({ ...value, eyebrow })} />}
      </div>
      {value.body !== undefined && <TextField label='Description' value={value.body} onChange={(body) => onChange({ ...value, body })} multiline />}
      {value.badges !== undefined && <TextList title='Badges' itemLabel='badge' values={value.badges} onChange={(badges) => onChange({ ...value, badges })} />}
      {value.actions !== undefined && <ActionList actions={value.actions} onChange={(actions) => onChange({ ...value, actions })} catalog={catalog} />}
    </div>
  )
}

const languages = [
  { value: 'vj', label: 'VJ' },
  { value: 'bash', label: 'Shell' },
  { value: 'text', label: 'Plain text' },
] as const
const icons = iconIds.map((value) => ({ value, label: fieldLabel(value) }))

function SnippetFields({ value, onChange }: EditorProps<Snippet>) {
  return (
    <>
      <div className={twoColumns}>
        <TextField label='Filename' value={value.filename ?? ''} onChange={(filename) => onChange({ ...value, filename })} code />
        <SelectField label='Language' value={value.language} onChange={(language) => onChange({ ...value, language })} options={languages} />
      </div>
      <TextField label='Code' value={value.code} onChange={(code) => onChange({ ...value, code })} code multiline />
    </>
  )
}

function Snippets({ value = [], onChange }: EditorProps<Snippet[] | undefined>) {
  return (
    <OrderedFields<Snippet> title='Code snippets' itemLabel='snippet' values={value} onChange={onChange}
      create={() => ({ id: contentId(), language: 'text', code: '' })} identify={(snippet) => snippet.id}
      render={(snippet, set) => <SnippetFields value={snippet} onChange={set} />} />
  )
}

type CardSlotFields = Exclude<keyof Card, 'id' | 'title' | 'fields'>
const iconCard = ['body', 'icon'] as const
const linksCard = [...iconCard, 'actions'] as const
const listCard = [...iconCard, 'items'] as const
const featureCard = [...iconCard, 'badges'] as const
const cardSlots: Record<string, { fields: readonly CardSlotFields[]; named?: string[] }> = {
  priorities: { fields: ['body'] },
  annualPlans: { fields: ['label', 'body', 'items'] },
  agentDownloads: { fields: linksCard, named: ['releaseTarget'] },
  ownerSources: { fields: linksCard },
  reference: { fields: linksCard },
  operations: { fields: linksCard },
  architecture: { fields: linksCard },
  customCards: { fields: linksCard },
  releaseEntries: { fields: ['items'], named: ['date', 'version', 'artifactStem', 'status'] },
  docsLinks: { fields: linksCard },
  evidenceLinks: { fields: linksCard },
  landingChecklist: { fields: linksCard },
  installCtas: { fields: ['body', 'label', 'actions', 'snippets'] },
  publicStoryCards: { fields: listCard },
  informationArchitectureCards: { fields: listCard, named: ['route'] },
  sourceLanes: { fields: listCard },
  routeCards: { fields: iconCard, named: ['route'] },
  guidelines: { fields: ['items'] },
  coreFeatures: { fields: featureCard },
  advancedFeatures: { fields: featureCard },
}

function CardFields({ value, onChange, catalog, slotId }: EditorProps<Card> & { catalog: ActionCatalog; slotId: string }) {
  const slot = cardSlots[slotId]
  const fields = slot?.fields ?? iconCard
  const named = slot?.named && Object.fromEntries(slot.named.map((name) => [name, value.fields?.[name] ?? '']))

  return (
    <>
      <div className={twoColumns}>
        <TextField label='Title' value={value.title} onChange={(title) => onChange({ ...value, title })} />
        {fields.includes('label') && <TextField label='Label' value={value.label ?? ''} onChange={(label) => onChange({ ...value, label })} />}
      </div>
      {fields.includes('icon') && <SelectField<IconId | ''> label='Icon' value={value.icon ?? ''} options={[{ value: '', label: 'Default' }, ...icons]}
        onChange={(icon) => onChange({ ...value, icon: icon || undefined })} />}
      {fields.includes('body') && <TextField label='Description' value={value.body ?? ''} onChange={(body) => onChange({ ...value, body })} multiline />}
      <FixedFields value={named} onChange={(fields) => onChange({ ...value, fields })} />
      {fields.includes('badges') && <TextList title='Badges' itemLabel='badge' values={value.badges} onChange={(badges) => onChange({ ...value, badges })} />}
      {fields.includes('items') && <TextList title='List items' itemLabel='item' values={value.items} onChange={(items) => onChange({ ...value, items })} multiline />}
      {fields.includes('snippets') && <Snippets value={value.snippets} onChange={(snippets) => onChange({ ...value, snippets })} />}
      {fields.includes('actions') && <ActionList actions={value.actions} onChange={(actions) => onChange({ ...value, actions })} catalog={catalog} />}
    </>
  )
}

function ExampleFields({ value, onChange }: EditorProps<Example>) {
  return (
    <>
      <div className={twoColumns}>
        <TextField label='Title' value={value.title} onChange={(title) => onChange({ ...value, title })} />
        <TextField label='Category' value={value.category} onChange={(category) => onChange({ ...value, category })} />
      </div>
      <SelectField label='Icon' value={value.icon} options={icons} onChange={(icon) => onChange({ ...value, icon })} />
      <TextField label='Description' value={value.description} onChange={(description) => onChange({ ...value, description })} multiline />
      <SnippetFields value={value.snippet} onChange={(snippet) => onChange({ ...value, snippet })} />
    </>
  )
}

const cardLabels = { cards: 'card', facts: 'fact', steps: 'step' } as const

function SectionItems({ value, onChange, catalog, page }: EditorProps<Section> & { catalog: ActionCatalog; page: RouteId }) {
  switch (value.kind) {
    case 'prose':
      return <TextList title='Paragraphs' itemLabel='paragraph' values={value.paragraphs}
        onChange={(paragraphs) => onChange({ ...value, paragraphs })} multiline />
    case 'list':
      return <TextList title='List items' itemLabel='item' values={value.items}
        onChange={(items) => onChange({ ...value, items })} multiline />
    case 'cards':
    case 'facts':
    case 'steps':
      return <OrderedFields title={fieldLabel(value.kind)} itemLabel={cardLabels[value.kind]} values={value.cards}
        onChange={(cards) => onChange({ ...value, cards })} create={() => ({ id: contentId(), title: '' })}
        identify={(card) => card.id} render={(card, set) => <CardFields value={card} onChange={set} catalog={catalog} slotId={isCustomRouteId(page) ? 'customCards' : value.id} />} />
    case 'code':
      return <Snippets value={value.snippets} onChange={(snippets) => onChange({ ...value, snippets: snippets ?? [] })} />
    case 'examples':
      return <OrderedFields<Example> title='Examples' itemLabel='example' values={value.items}
        onChange={(items) => onChange({ ...value, items })}
        create={() => ({
          id: contentId(), title: '', category: '', description: '', icon: 'Code2',
          snippet: { language: 'vj', code: '' },
        })}
        identify={(example) => example.id} render={(example, set) => <ExampleFields value={example} onChange={set} />} />
    case 'actions':
      return <ActionList fixed={fixedPlacements(page, value.id)} actions={value.actions} onChange={(actions) => onChange({ ...value, actions })} catalog={catalog} />
    case 'group':
      if (page === 'roadmap' && value.id === 'timeline') {
        return <OrderedFields<Section> title='Milestones' itemLabel='milestone' values={value.sections}
          onChange={(sections) => onChange({ ...value, sections })}
          identify={(milestone) => milestone.id}
          create={() => ({ id: contentId(), kind: 'group', intro: { title: '', eyebrow: '', body: '' }, sections: [
            { id: 'annualPlans', kind: 'cards', cards: [] },
          ] })}
          render={(milestone, set) => milestone.kind === 'group' && <>
            <IntroFields value={milestone.intro ?? { title: '' }} onChange={(intro) => set({ ...milestone, intro })} catalog={catalog} />
            <Sections value={milestone.sections} onChange={(sections) => set({ ...milestone, sections })} catalog={catalog} page={page} />
          </>} />
      }
      return <Sections value={value.sections} onChange={(sections) => onChange({ ...value, sections })} catalog={catalog} page={page} />
    case 'feed':
    case 'downloads':
      return <TextField label='Empty state message' value={value.emptyLabel} onChange={(emptyLabel) => onChange({ ...value, emptyLabel })} multiline />
  }
}

function fixedPlacements(page: RouteId, id: string) {
  return (page === 'api' && id === 'documentationLinks') || (page === 'download' && id === 'actions')
}

export function Sections({ value, onChange, catalog, page }: EditorProps<Section[]> & { catalog: ActionCatalog; page: RouteId }) {
  return (
    <Accordion type='multiple' className='grid min-w-0 gap-3'>
      {value.map((section, index) => {
        const set = (updated: Section) => onChange(value.map((current, i) => i === index ? updated : current))

        return (
          <AccordionItem value={section.id} key={section.id} className='min-w-0 rounded-lg border bg-card px-4 shadow-xs'>
            <AccordionTrigger className='py-3'>
              {fieldLabel(section.id)}
            </AccordionTrigger>
            <AccordionContent className='grid min-w-0 gap-5 border-t p-3 sm:p-4'>
              {section.intro && <IntroFields value={section.intro} onChange={(intro) => set({ ...section, intro })} catalog={catalog} />}
              <FixedFields value={section.fields} onChange={(fields) => set({ ...section, fields })} />
              <SectionItems value={section} onChange={set} catalog={catalog} page={page} />
            </AccordionContent>
          </AccordionItem>
        )
      })}
    </Accordion>
  )
}

const sectionKinds = [
  { value: 'prose', label: 'Text' },
  { value: 'cards', label: 'Cards' },
  { value: 'actions', label: 'Links and download buttons' },
  { value: 'list', label: 'List' },
  { value: 'code', label: 'Code' },
] as const

export function CustomSections({ value, onChange, catalog, page }: EditorProps<Section[]> & { catalog: ActionCatalog; page: RouteId }) {
  const [kind, setKind] = useState<typeof sectionKinds[number]['value']>('prose')
  function create(): Section {
    const block = { id: contentId(), intro: { title: '' } }
    switch (kind) {
      case 'prose': return { ...block, kind, paragraphs: [] }
      case 'cards': return { ...block, kind, cards: [] }
      case 'actions': return { ...block, kind, actions: [] }
      case 'list': return { ...block, kind, ordered: false, items: [] }
      case 'code': return { ...block, kind, snippets: [] }
    }
  }

  return (
    <>
      <SelectField label='New section type' value={kind} options={sectionKinds} onChange={setKind} />
      <OrderedFields title='Page sections' itemLabel='section' values={value} onChange={onChange}
        create={create} identify={block => block.id}
        render={(block, set) => <>
          <p className='text-sm font-medium'>{sectionKinds.find(option => option.value === block.kind)?.label}</p>
          {block.intro && <IntroFields value={block.intro} onChange={intro => set({ ...block, intro })} catalog={catalog} />}
          <SectionItems value={block} onChange={set} catalog={catalog} page={page} />
        </>} />
    </>
  )
}
