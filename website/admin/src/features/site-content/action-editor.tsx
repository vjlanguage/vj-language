import { contentId } from '@/lib/content-id'
import {
  pageAnchors, routePath, routePaths, type Action, type Destination, type RouteId, type Target,
} from '../../../../content/contracts'
import { OrderedFields, SelectField, TextField } from './editor-fields'
import { fieldLabel, twoColumns } from './field-labels'

const routeOptions = (Object.entries(routePaths) as [RouteId, string][])
  .map(([value, label]) => ({ value, label }))

const targetTypes = [
  { value: 'route', label: 'Website page' },
  { value: 'anchor', label: 'Section on this page' },
  { value: 'external', label: 'Managed destination' },
  { value: 'asset', label: 'Resource library asset' },
] as const

const openings = [
  { value: 'inherit', label: 'Use destination preference' },
  { value: 'same', label: 'Open in the same tab' },
  { value: 'new', label: 'Open in a new tab' },
] as const

export type ActionCatalog = {
  pages: RouteId[]
  destinations: Destination[]
  assets: { id: string; filename: string }[]
  allowAnchors?: boolean
}

function createAction(): Action {
  return { id: contentId(), label: '', target: { kind: 'route', routeId: 'home' } }
}

export function ActionFields({ action, onChange, catalog }: {
  action: Action
  onChange: (action: Action) => void
  catalog: ActionCatalog
}) {
  const { target } = action

  function setTarget(next: Target) {
    onChange({ ...action, target: next, openInNewTab: next.kind === 'external' ? action.openInNewTab : undefined })
  }

  function changeTargetKind(kind: Target['kind']) {
    switch (kind) {
      case 'route': setTarget({ kind, routeId: 'home' }); break
      case 'anchor': setTarget({ kind, anchorId: pageAnchors[0] }); break
      case 'external': setTarget({ kind, destinationId: catalog.destinations[0]?.id ?? '' }); break
      case 'asset': setTarget({ kind, assetId: catalog.assets[0]?.id ?? '' }); break
    }
  }

  return (
    <>
      <TextField label='Link text' value={action.label} onChange={(label) => onChange({ ...action, label })} />
      <div className={twoColumns}>
        <SelectField label='Link type' value={target.kind} options={targetTypes.filter(({ value }) => value !== 'anchor' || catalog.allowAnchors)} onChange={changeTargetKind} />
        {target.kind === 'route' && (
          <SelectField label='Website page' value={target.routeId} options={referenceOptions([
              ...routeOptions.map(({ value, label }) => ({ id: value, label })),
              ...catalog.pages.map(id => ({ id, label: routePath(id) })),
            ], target.routeId) as { value: RouteId; label: string }[]}
            onChange={(routeId) => setTarget({ kind: 'route', routeId })} />
        )}
        {target.kind === 'anchor' && (
          <SelectField label='Section anchor' value={target.anchorId}
            options={pageAnchors.map((value) => ({ value, label: '#' + value }))}
            onChange={(anchorId) => setTarget({ kind: 'anchor', anchorId })} />
        )}
        {target.kind === 'external' && (
          <SelectField label='Managed destination' value={target.destinationId}
            options={referenceOptions(catalog.destinations.map(({ id, enabled }) => ({ id, label: fieldLabel(id) + (enabled ? '' : ' (hidden)') })), target.destinationId)}
            onChange={(destinationId) => setTarget({ kind: 'external', destinationId })} />
        )}
        {target.kind === 'asset' && (
          <SelectField label='Ready asset' value={target.assetId}
            options={referenceOptions(catalog.assets.map(({ id, filename }) => ({ id, label: filename })), target.assetId)}
            onChange={(assetId) => setTarget({ kind: 'asset', assetId })} />
        )}
      </div>
      {target.kind === 'external' && (
        <SelectField label='Open link'
          value={action.openInNewTab === undefined ? 'inherit' : action.openInNewTab ? 'new' : 'same'}
          options={openings} onChange={(value) => onChange({ ...action, openInNewTab: value === 'inherit' ? undefined : value === 'new' })} />
      )}
    </>
  )
}

function referenceOptions(available: { id: string; label: string }[], selected: string) {
  const choices = available.map(({ id, label }) => ({ value: id, label }))
  if (!selected) return [{ value: '', label: 'Choose an item', disabled: true }, ...choices]
  if (!choices.some(({ value }) => value === selected)) {
    return [{ value: selected, label: `Unavailable (${selected})`, disabled: true }, ...choices]
  }
  return choices
}

export function ActionList({ actions = [], onChange, catalog, title = 'Links', fixed = false }: {
  actions?: Action[]
  onChange: (actions: Action[]) => void
  catalog: ActionCatalog
  title?: string
  fixed?: boolean
}) {
  if (fixed) {
    return (
      <div className='grid gap-3'>
        <h3 className='text-sm font-semibold'>{title}</h3>
        {actions.map((action) => (
          <fieldset key={action.id} className='grid min-w-0 gap-3 rounded-lg border p-3'>
            <legend className='px-1 text-sm font-medium'>{fieldLabel(action.id)}</legend>
            <ActionFields action={action} catalog={catalog}
              onChange={(updated) => onChange(actions.map((item) => item.id === action.id ? updated : item))} />
          </fieldset>
        ))}
      </div>
    )
  }

  return <OrderedFields title={title} itemLabel='link' values={actions} onChange={onChange} create={createAction}
    identify={(action) => action.id}
    render={(action, set) => <ActionFields action={action} onChange={set} catalog={catalog} />} />
}
