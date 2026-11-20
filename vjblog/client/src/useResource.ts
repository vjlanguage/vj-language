import { useEffect, useState } from "react";

export function useResource<T>(loader: () => Promise<T>, key: string, enabled = true) {
  const [data, setData] = useState<T | null>(null);
  const [error, setError] = useState<unknown>(null);
  const [loading, setLoading] = useState(enabled);
  const [attempt, setAttempt] = useState(0);
  const requestKey = JSON.stringify([key, enabled, attempt]);
  const [activeKey, setActiveKey] = useState(requestKey);
  useEffect(() => {
    setActiveKey(requestKey);
    let active = true;
    if (!enabled) { setData(null); setError(null); setLoading(false); return () => { active = false; }; }
    setData(null); setError(null); setLoading(true);
    loader().then((value) => { if (active) setData(value); }).catch((reason: unknown) => { if (active) setError(reason); }).finally(() => { if (active) setLoading(false); });
    return () => { active = false; };
  }, [requestKey]);
  const current = activeKey === requestKey;
  return { data: current ? data : null, error: current ? error : null, loading: current ? loading : enabled, retry: () => setAttempt((value) => value + 1) };
}

