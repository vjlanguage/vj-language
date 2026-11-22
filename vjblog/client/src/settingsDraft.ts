type Settings = Readonly<Record<string, string>>;

export function mergeSettingsDraft(published: Settings, draft: Settings, latest: Settings) {
  const edits = Object.entries(draft).filter(([key, value]) => value !== published[key]);
  const overlappingFields = edits
    .filter(([key, value]) => latest[key] !== published[key] && latest[key] !== value)
    .map(([key]) => key);
  return { form: { ...latest, ...Object.fromEntries(edits) }, overlappingFields };
}
