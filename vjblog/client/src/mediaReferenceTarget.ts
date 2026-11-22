export function mediaReferenceTarget(
  reference: { kind: string; id: string; label: string; state: string },
  role?: string,
) {
  const { kind, id, label, state } = reference;
  if (kind === "post" || kind === "page") {
    return state === "trash" ? `/admin/${kind}s?status=trash&q=${encodeURIComponent(label)}` : `/admin/${kind}s/${id}`;
  }
  if (kind === "post_history" || kind === "page_history") {
    return `/admin/${kind === "post_history" ? "posts" : "pages"}/${id}/revisions`;
  }
  if (role === "admin" && kind === "profile") return `/admin/users?q=${encodeURIComponent(label)}`;
  if (role === "admin" && kind === "setting") return "/admin/settings";
  return "";
}
