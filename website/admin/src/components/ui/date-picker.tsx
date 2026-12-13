import { useState } from 'react'
import { CalendarDaysIcon, XIcon } from 'lucide-react'
import { Button } from '@/components/ui/button'
import { Calendar } from '@/components/ui/calendar'
import { Label } from '@/components/ui/label'
import { Popover, PopoverContent, PopoverTrigger } from '@/components/ui/popover'
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select'

function parseDate(value: string) {
  const match = /^(\d{4})-(\d{2})-(\d{2})$/.exec(value)
  return match ? new Date(Number(match[1]), Number(match[2]) - 1, Number(match[3])) : undefined
}

function dateValue(value: Date) {
  return `${value.getFullYear()}-${String(value.getMonth() + 1).padStart(2, '0')}-${String(value.getDate()).padStart(2, '0')}`
}

export function DatePicker({ id, name, label, value, onChange, clearable = true }: {
  id: string
  name?: string
  label: string
  value: string
  onChange: (value: string) => void
  clearable?: boolean
}) {
  const [open, setOpen] = useState(false)
  const selected = parseDate(value)
  return (
    <div className='grid min-w-0 gap-2'>
      <Label htmlFor={id}>{label}</Label>
      <Popover open={open} onOpenChange={setOpen}>
        <PopoverTrigger asChild>
          <Button id={id} type='button' variant='outline' aria-haspopup='dialog' aria-expanded={open}
            className='w-full justify-start text-left font-normal'>
            <CalendarDaysIcon aria-hidden='true' />
            {selected ? selected.toLocaleDateString() : 'Choose a date'}
          </Button>
        </PopoverTrigger>
        {name && <input type='hidden' name={name} value={value} />}
        <PopoverContent align='start' className='w-auto p-0'>
          <Calendar mode='single' captionLayout='dropdown' startMonth={new Date(2000, 0)} endMonth={new Date(new Date().getFullYear() + 5, 11)} selected={selected} onSelect={(date) => {
            onChange(date ? dateValue(date) : '')
            setOpen(false)
          }} autoFocus />
          {clearable && value && <div className='border-t p-2'>
            <Button type='button' variant='ghost' size='sm' onClick={() => { onChange(''); setOpen(false) }}>
              <XIcon aria-hidden='true' /> Clear date
            </Button>
          </div>}
        </PopoverContent>
      </Popover>
    </div>
  )
}

export function DateTimePicker({ id, label, value, onChange, timezone }: {
  id: string
  label: string
  value: string
  onChange: (value: string) => void
  timezone?: string
}) {
  const parts = /^(\d{4}-\d{2}-\d{2})T(\d{2}):(\d{2})(?::(\d{2}))?$/.exec(value)
  const date = parts?.[1] ?? ''
  const hour = parts?.[2] ?? '00'
  const minute = parts?.[3] ?? '00'
  const second = parts?.[4] ?? '00'
  const setDate = (next: string) => onChange(`${next}T${hour}:${minute}:${second}`)
  const setTime = (nextHour: string, nextMinute: string) => onChange(`${date}T${nextHour}:${nextMinute}:${second}`)

  return (
    <div className='grid min-w-0 gap-2'>
      <span id={`${id}-label`} className='text-sm font-medium'>{label}{timezone ? ` (${timezone})` : ''}</span>
      <div className='grid min-w-0 gap-2 sm:grid-cols-[minmax(0,1fr)_6rem_6rem]'>
        <DatePicker id={`${id}-date`} label='Date' value={date} onChange={setDate} clearable={false} />
        <TimePart id={`${id}-hour`} label='Hour' value={hour} values={Array.from({ length: 24 }, (_, index) => String(index).padStart(2, '0'))}
          onChange={(next) => setTime(next, minute)} />
        <TimePart id={`${id}-minute`} label='Minute' value={minute} values={Array.from({ length: 60 }, (_, index) => String(index).padStart(2, '0'))}
          onChange={(next) => setTime(hour, next)} />
      </div>
      <input type='hidden' id={id} value={value} readOnly aria-labelledby={`${id}-label`} />
    </div>
  )
}

function TimePart({ id, label, value, values, onChange }: {
  id: string
  label: string
  value: string
  values: string[]
  onChange: (value: string) => void
}) {
  return (
    <div className='grid min-w-0 gap-2'>
      <Label htmlFor={id}>{label}</Label>
      <Select value={value} onValueChange={onChange}>
        <SelectTrigger id={id} className='w-full'><SelectValue /></SelectTrigger>
        <SelectContent>{values.map((item) => <SelectItem key={item} value={item}>{item}</SelectItem>)}</SelectContent>
      </Select>
    </div>
  )
}
