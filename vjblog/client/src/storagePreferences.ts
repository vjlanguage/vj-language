import type { MediaStorageProvider } from "./api";

export function defaultAfterOssChange(
  enabled: boolean, ready: boolean, localEnabled: boolean, current: MediaStorageProvider,
): MediaStorageProvider {
  if (enabled && ready) return "oss";
  if (!enabled && current === "oss" && localEnabled) return "local";
  return current;
}

export function hasEnabledDefault(
  providers: readonly { id: MediaStorageProvider }[],
  enabled: Record<MediaStorageProvider, boolean>,
  current: MediaStorageProvider,
) {
  return providers.some(({ id }) => id === current && enabled[id]);
}
