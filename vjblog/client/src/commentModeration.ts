export const moderationActions = [
  ["approved", "Approve"],
  ["pending", "Move to pending"],
  ["spam", "Mark as spam"],
  ["trash", "Move to Trash"],
] as const;

export type ModerationAction = typeof moderationActions[number][0];

export function moderationAction(value: string): ModerationAction | undefined {
  return moderationActions.find(([status]) => status === value)?.[0];
}

export function moderationTargets(rows: readonly { id: string; version: string }[]) {
  return rows.map(({ id, version }) => ({ id, expected_version: version }));
}

export function moderationSummary(results: readonly { outcome: string }[]) {
  const updated = results.filter(({ outcome }) => !outcome).length;
  return updated === results.length
    ? `${updated} ${updated === 1 ? "comment" : "comments"} updated.`
    : `${updated} of ${results.length} comments updated. Review the results below.`;
}
