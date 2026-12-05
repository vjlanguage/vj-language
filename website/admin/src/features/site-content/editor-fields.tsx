import { useId, type ChangeEvent, type ReactNode } from 'react'
import { ArrowDownIcon, ArrowUpIcon, PlusIcon, Trash2Icon } from 'lucide-react'
import { Button } from '@/components/ui/button'
import { Input } from '@/components/ui/input'
import { Label } from '@/components/ui/label'
import { Textarea } from '@/components/ui/textarea'
import { cn } from '@/lib/utils'

import { fieldLabel } from './field-labels'

export function TextField({
  label, value, onChange, multiline, code, disabled, type = 'text', placeholder,
}: {
  label: string
  value: string
  onChange: (value: string) => void
  multiline?: boolean
  code?: boolean
  disabled?: boolean
  type?: 'text' | 'url'
  placeholder?: string
}) {
  const id = useId()
  const props = {
    id,
    disabled,
    placeholder,
    value,
    onChange: (event: ChangeEvent<HTMLInputElement | HTMLTextAreaElement>) => onChange(event.target.value),
    className: cn(code && 'font-mono'),
    spellCheck: !code,
  }

  return (
    <div className='grid min-w-0 gap-2'>
      <Label htmlFor={id}>{label}</Label>
      {multiline
        ? <Textarea {...props} className={cn('resize-y', props.className)} rows={code ? 4 : 2} />
        : <Input {...props} type={type} />}
    </div>
  )
}

export function SelectField<T extends string>({
  label, value, onChange, options, disabled,
}: {
  label: string
  value: T
  onChange: (value: T) => void
  options: readonly { value: T; label: string; disabled?: boolean }[]
  disabled?: boolean
}) {
  const id = useId()

  return (
    <div className='grid min-w-0 gap-2'>
      <Label htmlFor={id}>{label}</Label>
      <select
        id={id}
        className='h-9 w-full rounded-md border border-input bg-background px-2 text-base shadow-xs outline-none focus-visible:border-ring focus-visible:ring-[3px] focus-visible:ring-ring/50 disabled:opacity-50 md:text-sm'
        disabled={disabled}
        value={value}
        onChange={(event) => {
          const option = options.find((item) => item.value === event.target.value)
          if (option && !option.disabled) onChange(option.value)
        }}
      >
        {options.map((option) => <option key={option.value} value={option.value} disabled={option.disabled}>{option.label}</option>)}
      </select>
    </div>
  )
}

export function CheckField({
  label, checked, onChange,
}: {
  label: string
  checked: boolean
  onChange: (checked: boolean) => void
}) {
  const id = useId()
  return (
    <div className='flex items-center gap-2'>
      <input id={id} type='checkbox' className='size-4 accent-primary' checked={checked} onChange={(event) => onChange(event.target.checked)} />
      <Label htmlFor={id}>{label}</Label>
    </div>
  )
}

export function OrderedFields<T>({
  title, itemLabel, values, onChange, create, identify, render,
}: {
  title: string
  itemLabel: string
  values: T[]
  onChange: (values: T[]) => void
  create: () => T
  identify?: (value: T) => string | undefined
  render: (item: T, set: (item: T) => void, index: number) => ReactNode
}) {
  const heading = useId()

  function move(index: number, direction: number) {
    const reordered = values.slice()
    const target = index + direction
    const item = reordered[index]
    reordered[index] = reordered[target]
    reordered[target] = item
    onChange(reordered)
  }

  return (
    <section className='grid min-w-0 gap-3' aria-labelledby={heading}>
      <div className='flex flex-wrap items-center justify-between gap-2'>
        <h3 id={heading} className='text-sm font-semibold'>{title}</h3>
        <Button type='button' size='sm' variant='outline' onClick={() => onChange([...values, create()])}>
          <PlusIcon aria-hidden='true' /> Add {itemLabel}
        </Button>
      </div>
      {values.length > 0 && (
        <ol className='grid gap-2'>
          {values.map((item, index) => (
            <li key={identify?.(item) ?? index} className='grid min-w-0 gap-3 rounded-lg border bg-background/60 p-3 sm:p-4'>
              <div className='flex items-center justify-between gap-2'>
                <span className='text-xs font-medium text-muted-foreground'>{fieldLabel(itemLabel)} {index + 1}</span>
                <div className='flex gap-1'>
                  <Button type='button' size='icon' variant='ghost' aria-label={`Move ${itemLabel} ${index + 1} up`} disabled={index === 0} onClick={() => move(index, -1)}><ArrowUpIcon aria-hidden='true' /></Button>
                  <Button type='button' size='icon' variant='ghost' aria-label={`Move ${itemLabel} ${index + 1} down`} disabled={index === values.length - 1} onClick={() => move(index, 1)}><ArrowDownIcon aria-hidden='true' /></Button>
                  <Button type='button' size='icon' variant='ghost' className='text-destructive' aria-label={`Remove ${itemLabel} ${index + 1}`} onClick={() => onChange(values.filter((_, i) => i !== index))}><Trash2Icon aria-hidden='true' /></Button>
                </div>
              </div>
              {render(item, (next) => onChange(values.map((value, i) => i === index ? next : value)), index)}
            </li>
          ))}
        </ol>
      )}
    </section>
  )
}

export function TextList({
  title, itemLabel, values = [], onChange, multiline,
}: {
  title: string
  itemLabel: string
  values?: string[]
  onChange: (values: string[]) => void
  multiline?: boolean
}) {
  return (
    <OrderedFields title={title} itemLabel={itemLabel} values={values} onChange={onChange} create={() => ''}
      render={(value, set, index) => <TextField label={`${fieldLabel(itemLabel)} ${index + 1} text`} value={value} onChange={set} multiline={multiline} />} />
  )
}
