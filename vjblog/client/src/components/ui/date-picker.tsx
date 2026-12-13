import { useState } from "react";
import { CalendarDays } from "lucide-react";
import { Button } from "./button";
import { Calendar } from "./calendar";
import { Popover, PopoverContent, PopoverTrigger } from "./popover";
import { NativeSelect, NativeSelectOption } from "./native-select";

function parseDate(value: string) {
  const match = /^(\d{4})-(\d{2})-(\d{2})$/.exec(value);
  return match ? new Date(Number(match[1]), Number(match[2]) - 1, Number(match[3])) : undefined;
}

function formatDate(value: Date) {
  return `${value.getFullYear()}-${String(value.getMonth() + 1).padStart(2, "0")}-${String(value.getDate()).padStart(2, "0")}`;
}

export function DatePicker({ id, name, label, value, onChange }: { id: string; name?: string; label: string; value: string; onChange: (value: string) => void }) {
  const [open, setOpen] = useState(false);
  const selected = parseDate(value);
  return <div className="grid gap-1.5">
    <label htmlFor={id} className="text-sm font-medium">{label}</label>
    {name && <input type="hidden" name={name} value={value} />}
    <Popover open={open} onOpenChange={setOpen}>
      <PopoverTrigger asChild><Button id={id} type="button" variant="outline" aria-haspopup="dialog" aria-expanded={open} className="justify-start">
        <CalendarDays aria-hidden="true" />{selected ? selected.toLocaleDateString() : label}
      </Button></PopoverTrigger>
      <PopoverContent align="start" className="w-auto p-0">
        <Calendar mode="single" captionLayout="dropdown" startMonth={new Date(2000, 0)} endMonth={new Date(new Date().getFullYear() + 5, 11)}
          selected={selected} onSelect={(date) => { onChange(date ? formatDate(date) : ""); setOpen(false); }} autoFocus />
        {selected && <div className="border-t p-2"><Button type="button" variant="ghost" size="sm" onClick={() => { onChange(""); setOpen(false); }}>Clear date</Button></div>}
      </PopoverContent>
    </Popover>
  </div>;
}

export function DateTimePicker({ id, label, value, timezone, onChange }: { id: string; label: string; value: string; timezone: string; onChange: (value: string) => void }) {
  const match = /^(\d{4}-\d{2}-\d{2})T(\d{2}):(\d{2})(?::(\d{2}))?$/.exec(value);
  const date = match?.[1] ?? "";
  const hour = match?.[2] ?? "00";
  const minute = match?.[3] ?? "00";
  const seconds = match?.[4] ?? "00";
  return <div className="grid gap-2" aria-labelledby={`${id}-label`}>
    <span id={`${id}-label`} className="text-sm font-medium">{label} ({timezone})</span>
    <div className="grid gap-2 sm:grid-cols-[minmax(0,1fr)_6rem_6rem]">
      <DatePicker id={`${id}-date`} label="Date" value={date} onChange={(next) => onChange(`${next}T${hour}:${minute}:${seconds}`)} />
      <TimeSelect id={`${id}-hour`} label="Hour" value={hour} values={Array.from({ length: 24 }, (_, i) => String(i).padStart(2, "0"))}
        onChange={(next) => onChange(`${date}T${next}:${minute}:${seconds}`)} />
      <TimeSelect id={`${id}-minute`} label="Minute" value={minute} values={Array.from({ length: 60 }, (_, i) => String(i).padStart(2, "0"))}
        onChange={(next) => onChange(`${date}T${hour}:${next}:${seconds}`)} />
    </div>
    <input type="hidden" id={id} value={value} readOnly />
  </div>;
}

function TimeSelect({ id, label, value, values, onChange }: { id: string; label: string; value: string; values: string[]; onChange: (value: string) => void }) {
  return <label className="grid gap-1.5 text-sm font-medium" htmlFor={id}>{label}
    <NativeSelect id={id} value={value} onChange={(event) => onChange(event.target.value)}>
      {values.map((item) => <NativeSelectOption key={item} value={item}>{item}</NativeSelectOption>)}
    </NativeSelect>
  </label>;
}
