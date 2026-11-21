import type { ReactNode } from "react";

export function errorMessage(reason: unknown, fallback: string) { return reason instanceof Error && reason.message ? reason.message : fallback; }

export function StatusPanel({ label, detail, tone, busy, children }: { label: string; detail?: string; tone?: "error"; busy?: boolean; children?: ReactNode }) {
  return <div className={`status-panel${tone ? ` ${tone}` : ""}`} role={tone ? "alert" : "status"} aria-live="polite" aria-busy={busy}><p>{label}</p>{detail && <p className="status-detail">{detail}</p>}{children}</div>;
}
