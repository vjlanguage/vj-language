export const adminPageSizes = ["20", "50", "100"] as const;

export function positivePage(value: string | null) {
  const parsed = Number(value ?? "1");
  return Number.isInteger(parsed) && parsed > 0 ? parsed : 1;
}

export function applyAdminListFilters(params: URLSearchParams, form: FormData) {
  const next = new URLSearchParams(params);
  for (const [name, value] of form) {
    const entry = String(value).trim();
    if (entry) next.set(name, entry);
    else next.delete(name);
  }
  next.delete("page");
  return next;
}
