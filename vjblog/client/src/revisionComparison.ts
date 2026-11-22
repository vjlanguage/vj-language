const fields = ["title", "slug", "excerpt", "status"] as const;

type RevisionMetadata = Record<(typeof fields)[number], string>;

export function changedRevisionFields(current: RevisionMetadata, revision: RevisionMetadata) {
  return fields.filter((key) => current[key] !== revision[key]);
}
