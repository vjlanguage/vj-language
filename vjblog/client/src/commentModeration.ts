export const moderationActions = [
  ["approved", "approveComment"],
  ["pending", "moveToPending"],
  ["spam", "markAsSpam"],
  ["trash", "moveToTrash"],
] as const;

export type ModerationAction = typeof moderationActions[number][0];
export type CommentModerationCommand = ModerationAction | "erase";

export async function executeCommentModeration<T>(
  action: CommentModerationCommand,
  rows: readonly { id: string; version: string }[],
  operations: {
    moderate: (status: ModerationAction, items: { id: string; expected_version: string }[]) => Promise<T>;
    erase: (items: { id: string; expected_version: string }[]) => Promise<T>;
  },
): Promise<T> {
  const items = moderationTargets(rows);
  return action === "erase" ? operations.erase(items) : operations.moderate(action, items);
}

export function moderationAction(value: string): ModerationAction | undefined {
  return moderationActions.find(([status]) => status === value)?.[0];
}

export function moderationTargets(rows: readonly { id: string; version: string }[]) {
  return rows.map(({ id, version }) => ({ id, expected_version: version }));
}

export function moderationSummary(results: readonly { outcome: string }[]) {
  const updated = results.filter(({ outcome }) => !outcome).length;
  const total = results.length;
  const key = updated !== total ? "moderationPartial" : total === 1 ? "moderationOne" : "moderationSuccess";
  return { key, updated, total } as const;
}

export function moderationSelectionAfterResults<T extends { id: string }>(
  selected: readonly T[],
  submitted: readonly { id: string }[],
  results: readonly { id: string; retryable?: boolean }[],
) {
  const submittedIds = new Set(submitted.map(({ id }) => id));
  const retryableIds = new Set(results.filter(({ retryable }) => retryable).map(({ id }) => id));
  return selected.filter(({ id }) => !submittedIds.has(id) || retryableIds.has(id));
}
