import { useCallback, useEffect, useRef, useState, type FormEvent } from "react"
import { ArrowLeft, ArrowUpRight, ChevronRight, Package, Search } from "lucide-react"
import { Badge } from "@/components/ui/badge"
import { Button } from "@/components/ui/button"
import { Card, CardContent, CardDescription, CardHeader, CardTitle } from "@/components/ui/card"
import { Input } from "@/components/ui/input"

type PackageSummary = {
  name: string
  summary: string
  license: string
  documentationUrl: string
}

type PackageList = {
  items: PackageSummary[]
  nextCursor: string
}

type PackageDetail = PackageSummary & { versions: string[] }

type VersionDetail = PackageSummary & {
  version: string
  requiredVj: string
  targets: string[]
}

async function readJson<T>(path: string, signal?: AbortSignal): Promise<T> {
  const response = await fetch(path, { signal, headers: { Accept: "application/json" } })
  if (!response.ok) throw new Error(`Registry returned ${response.status}`)
  return response.json() as Promise<T>
}

function selectedPackage(): string {
  return new URLSearchParams(window.location.search).get("package") || ""
}

function Header() {
  return (
    <header className="border-b border-border bg-card">
      <div className="mx-auto flex max-w-6xl items-center justify-between gap-4 px-5 py-4">
        <a className="flex items-center gap-3 font-semibold tracking-tight" href="/" aria-label="VJ Packages home">
          <span className="grid size-10 place-items-center rounded-lg bg-primary text-sm font-bold text-primary-foreground">VJ</span>
          <span>Packages</span>
        </a>
        <a className="inline-flex items-center gap-1 text-sm font-medium text-muted-foreground hover:text-foreground" href="https://vjlang.com/">
          VJ Language <ArrowUpRight aria-hidden="true" className="size-4" />
        </a>
      </div>
    </header>
  )
}

function Catalog({ onSelect, restorePackage, onRestored }: { onSelect: (name: string) => void; restorePackage: string; onRestored: () => void }) {
  const [input, setInput] = useState("")
  const [query, setQuery] = useState("")
  const [refresh, setRefresh] = useState(0)
  const [items, setItems] = useState<PackageSummary[]>([])
  const [cursor, setCursor] = useState("")
  const [loading, setLoading] = useState(true)
  const [error, setError] = useState("")
  const requestId = useRef(0)

  useEffect(() => {
    const controller = new AbortController()
    const id = ++requestId.current
    const params = new URLSearchParams({ query })
    setLoading(true)
    setError("")
    setItems([])
    setCursor("")
    readJson<PackageList>(`/api/v1/packages?${params}`, controller.signal)
      .then((result) => { if (id === requestId.current) { setItems(result.items); setCursor(result.nextCursor) } })
      .catch((reason: unknown) => { if (id === requestId.current && !controller.signal.aborted) setError(String(reason)) })
      .finally(() => { if (id === requestId.current) setLoading(false) })
    return () => controller.abort()
  }, [query, refresh])

  useEffect(() => {
    if (!restorePackage || loading) return
    const target = Array.from(document.querySelectorAll<HTMLButtonElement>("[data-package-name]"))
      .find((button) => button.dataset.packageName === restorePackage)
    target?.focus()
    onRestored()
  }, [items, loading, restorePackage, onRestored])

  async function loadMore() {
    if (!cursor || loading) return
    const id = ++requestId.current
    setLoading(true)
    setError("")
    try {
      const params = new URLSearchParams({ query, cursor })
      const result = await readJson<PackageList>(`/api/v1/packages?${params}`)
      if (id === requestId.current) {
        setItems((current) => [...current, ...result.items])
        setCursor(result.nextCursor)
      }
    } catch (reason) {
      if (id === requestId.current) setError(String(reason))
    } finally {
      if (id === requestId.current) setLoading(false)
    }
  }

  function submit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault()
    requestId.current++
    setQuery(input.trim())
    setRefresh((value) => value + 1)
  }

  return (
    <section aria-labelledby="catalog-title" className="space-y-6">
      <div className="flex flex-col justify-between gap-5 sm:flex-row sm:items-end">
        <div>
          <p className="eyebrow">Explore</p>
          <h2 id="catalog-title" tabIndex={-1} className="text-2xl font-semibold tracking-tight">Published packages</h2>
        </div>
        <form onSubmit={submit} role="search" className="flex w-full max-w-sm gap-2">
          <label htmlFor="package-search" className="sr-only">Search package names</label>
          <Input id="package-search" type="search" placeholder="Search package names" value={input} onChange={(event) => setInput(event.target.value)} />
          <Button type="submit"><Search aria-hidden="true" className="size-4" />Search</Button>
        </form>
      </div>
      {error && <p role="alert" className="rounded-md border border-destructive/30 bg-destructive/5 p-4 text-sm text-destructive">Could not load packages: {error}</p>}
      <p role="status" aria-live="polite" className="text-sm text-muted-foreground">{loading ? (items.length ? "Loading more packages…" : "Loading packages…") : error ? "Package results could not be loaded." : `${items.length} packages shown.`}</p>
      {!loading && items.length === 0 && !error ? <Card><CardContent className="pt-6 text-muted-foreground">No published packages match this search yet.</CardContent></Card> : null}
      <ul className="grid gap-4 sm:grid-cols-2" aria-label="Published packages">
        {items.map((item) => (
          <li key={item.name}>
            <Card className="h-full transition-colors hover:border-primary/35">
              <CardHeader>
                <div className="flex items-start justify-between gap-3">
                  <CardTitle className="flex items-center gap-2 break-all"><Package className="size-5 shrink-0 text-primary" aria-hidden="true" />{item.name}</CardTitle>
                  <Badge variant="outline">{item.license}</Badge>
                </div>
                <CardDescription>{item.summary}</CardDescription>
              </CardHeader>
              <CardContent>
                <Button variant="ghost" className="-ml-4" data-package-name={item.name} aria-label={`View versions for ${item.name}`} onClick={() => onSelect(item.name)}>View versions <ChevronRight className="size-4" aria-hidden="true" /></Button>
              </CardContent>
            </Card>
          </li>
        ))}
      </ul>
      {cursor && <Button variant="outline" onClick={loadMore} disabled={loading}>Load more packages</Button>}
    </section>
  )
}

function Detail({ name, onBack }: { name: string; onBack: () => void }) {
  const [item, setItem] = useState<PackageDetail | null>(null)
  const [version, setVersion] = useState<VersionDetail | null>(null)
  const [loading, setLoading] = useState(true)
  const [error, setError] = useState("")
  const [versionError, setVersionError] = useState("")
  const [versionLoading, setVersionLoading] = useState(false)
  const versionRequestId = useRef(0)

  useEffect(() => {
    const controller = new AbortController()
    const id = ++versionRequestId.current
    setLoading(true)
    setError("")
    setVersionError("")
    setVersionLoading(false)
    setItem(null)
    setVersion(null)
    readJson<PackageDetail>(`/api/v1/packages/${encodeURIComponent(name)}`, controller.signal)
      .then((result) => {
        setItem(result)
        if (result.versions[0]) {
          setVersionLoading(true)
          readJson<VersionDetail>(`/api/v1/packages/${encodeURIComponent(name)}/versions/${encodeURIComponent(result.versions[0])}`, controller.signal)
            .then((selected) => { if (id === versionRequestId.current) setVersion(selected) })
            .catch((reason: unknown) => { if (id === versionRequestId.current && !controller.signal.aborted) setVersionError(String(reason)) })
            .finally(() => { if (id === versionRequestId.current) setVersionLoading(false) })
        }
      })
      .catch((reason: unknown) => { if (!controller.signal.aborted) setError(String(reason)) })
      .finally(() => { if (!controller.signal.aborted) setLoading(false) })
    return () => { controller.abort(); versionRequestId.current++ }
  }, [name])

  async function showVersion(value: string) {
    const id = ++versionRequestId.current
    setVersionError("")
    setVersionLoading(true)
    try {
      const selected = await readJson<VersionDetail>(`/api/v1/packages/${encodeURIComponent(name)}/versions/${encodeURIComponent(value)}`)
      if (id === versionRequestId.current) setVersion(selected)
    } catch (reason) {
      if (id === versionRequestId.current) setVersionError(String(reason))
    } finally {
      if (id === versionRequestId.current) setVersionLoading(false)
    }
  }

  return (
    <section className="space-y-6" aria-labelledby="detail-title">
      <Button variant="ghost" className="-ml-4" onClick={onBack}><ArrowLeft className="size-4" aria-hidden="true" />Back to catalog</Button>
      <h2 id="detail-title" tabIndex={-1} className="text-2xl font-semibold tracking-tight">{name}</h2>
      <p role="status" aria-live="polite" className="text-sm text-muted-foreground">{loading ? "Loading package…" : error ? "Package details could not be loaded." : versionLoading ? "Loading version…" : versionError ? "Version details could not be loaded." : version ? `Version ${version.version} details loaded.` : "Package details loaded."}</p>
      {error && <p role="alert" className="rounded-md border border-destructive/30 bg-destructive/5 p-4 text-sm text-destructive">Could not load package: {error}</p>}
      {item && !loading && !error && (
        <Card>
          <CardHeader>
            <div className="flex flex-wrap items-center gap-3"><Badge variant="outline">{item.license}</Badge></div>
            <CardDescription>{item.summary}</CardDescription>
          </CardHeader>
          <CardContent className="space-y-6">
            <div><h3 className="mb-2 text-sm font-semibold">Published versions</h3><div className="flex flex-wrap gap-2">{item.versions.map((value) => <Button key={value} size="sm" variant={version?.version === value ? "default" : "outline"} onClick={() => showVersion(value)} aria-label={`Show ${item.name} version ${value}`} aria-pressed={version?.version === value}>{value}</Button>)}</div></div>
            {versionError && <p role="alert" className="text-sm text-destructive">Could not load that version: {versionError}. Select it again to retry.</p>}
            {version && <div><h3 className="mb-2 text-sm font-semibold">Version {version.version}</h3><p className="text-sm text-muted-foreground">Requires VJ {version.requiredVj} · Targets: {version.targets.join(", ")}</p></div>}
            {item.documentationUrl && <a className="inline-flex items-center gap-1 text-sm font-medium text-primary hover:underline" href={item.documentationUrl}>Documentation <ArrowUpRight className="size-4" aria-hidden="true" /></a>}
          </CardContent>
        </Card>
      )}
    </section>
  )
}

export default function App() {
  const [selected, setSelected] = useState(selectedPackage)
  const [restorePackage, setRestorePackage] = useState("")
  const previousSelected = useRef(selected)
  const consumeRestore = useCallback(() => setRestorePackage(""), [])

  useEffect(() => {
    const pop = () => setSelected((current) => {
      const next = selectedPackage()
      setRestorePackage(next ? "" : current)
      return next
    })
    window.addEventListener("popstate", pop)
    return () => window.removeEventListener("popstate", pop)
  }, [])

  useEffect(() => {
    if (previousSelected.current === selected) return
    previousSelected.current = selected
    const frame = requestAnimationFrame(() => {
      document.getElementById(selected ? "detail-title" : "catalog-title")?.focus()
    })
    return () => cancelAnimationFrame(frame)
  }, [selected])

  function select(name: string) {
    window.history.pushState({}, "", `/?package=${encodeURIComponent(name)}`)
    setRestorePackage(name)
    setSelected(name)
  }

  function back() {
    window.history.pushState({}, "", "/")
    setRestorePackage(selected)
    setSelected("")
  }

  return (
    <div className="min-h-screen bg-background text-foreground">
      <Header />
      <main className="mx-auto max-w-6xl px-5 pb-20 pt-14">
        <section className="mb-14 max-w-3xl">
          <p className="eyebrow">The VJ package registry</p>
          <h1 className="mt-3 text-4xl font-bold tracking-tight sm:text-5xl">Packages for VJ projects</h1>
          <p className="mt-5 text-lg leading-8 text-muted-foreground">Browse published packages, versions and supported targets. The catalog is independent from the VJ language website.</p>
        </section>
        {selected ? <Detail key={selected} name={selected} onBack={back} /> : <Catalog onSelect={select} restorePackage={restorePackage} onRestored={consumeRestore} />}
      </main>
      <footer className="border-t border-border py-6 text-center text-sm text-muted-foreground">VJ package metadata is served by the independent registry.</footer>
    </div>
  )
}
