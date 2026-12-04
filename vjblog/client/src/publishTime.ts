export function localPublishTime(value: string) {
  if (!value) return "";
  const date = new Date(value.includes("T") ? value : `${value.replace(" ", "T")}Z`);
  if (!Number.isFinite(date.getTime())) return "";
  return new Date(date.getTime() - date.getTimezoneOffset() * 60_000).toISOString().slice(0, 19);
}

export function sqlitePublishTime(local: string) {
  return new Date(local).toISOString().slice(0, 19).replace("T", " ");
}
