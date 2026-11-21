import { Checkbox } from "./components/ui/checkbox";
import { FieldLegend } from "./components/ui/field";
import { FieldSet } from "./components/ui/field";
import { Label } from "./components/ui/label";
import { Button as ShadcnButton } from "./components/ui/button";
import { Input } from "./components/ui/input";
import { useState } from "react";
import { listAdminCollection } from "./api";
import { useResource } from "./useResource";

export function TaxonomyPicker({ collection, selected, onChange, single = false }: {
  collection: "categories" | "tags";
  selected: string[];
  onChange: (ids: string[]) => void;
  single?: boolean;
}) {
  const label = collection === "categories" ? "Categories" : "Tags";
  const [open, setOpen] = useState(false);
  const [input, setInput] = useState("");
  const [search, setSearch] = useState({ q: "", page: 1 });
  const labels = useResource(async () => {
    const groups = Array.from({ length: Math.ceil(selected.length / 100) }, (_, index) =>
      selected.slice(index * 100, (index + 1) * 100),
    );
    const results = await Promise.all(groups.map((ids) => listAdminCollection(collection,
      new URLSearchParams({ ids: ids.join(","), page_size: "100" }),
    )));
    return new Map(results.flatMap(({ items }) => items.map((item) => [item.id, item.name])));
  }, `terms:${collection}:${selected.join(",")}`, selected.length > 0);
  const query = new URLSearchParams({ q: search.q, page: String(search.page), page_size: "20" });
  const results = useResource(() => listAdminCollection(collection, query), `terms:${collection}:${query}`, open);
  const data = results.data;
  const page = Number(data?.page ?? 1);
  const pages = Number(data?.total_pages ?? 0);
  const apply = () => setSearch({ q: input.trim(), page: 1 });

  return <FieldSet>
    <FieldLegend>{label}</FieldLegend>
    {selected.length > 0 && <ul className="term-selection">
      {selected.map((id) => <li key={id}>
        {labels.data?.get(id) ?? `#${id}`}
        {" "}<ShadcnButton type="button" className="secondary-button" onClick={() => onChange(selected.filter((item) => item !== id))}>Remove</ShadcnButton>
      </li>)}
    </ul>}
    {labels.error !== null && <p role="alert">Unable to load selected names. <ShadcnButton type="button" onClick={labels.retry}>Try again</ShadcnButton></p>}
    <ShadcnButton type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>Find {collection}</ShadcnButton>
    {open && <div>
      <div className="cms-filters">
        <Label>Search {collection}<Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
          onKeyDown={(event) => {
            if (event.key === "Enter" && !event.nativeEvent.isComposing) {
              event.preventDefault();
              apply();
            }
          }} /></Label>
        <ShadcnButton type="button" onClick={apply}>Search</ShadcnButton>
      </div>
      {results.loading && <p role="status">Loading {collection}…</p>}
      {results.error !== null && <p role="alert">Unable to load {collection}. <ShadcnButton type="button" onClick={results.retry}>Try again</ShadcnButton></p>}
      {data?.items.length === 0 && <p>No matching {collection}.</p>}
      {data?.items.map(({ id, name }) => <Label className="plugin-toggle" key={id}>
        <Checkbox checked={selected.includes(id)} onCheckedChange={(checked) =>
          onChange((checked === true) ? (single ? [id] : [...selected, id]) : selected.filter((item) => item !== id))
        } />{name}
      </Label>)}
      {pages > 1 && <nav className="pagination" aria-label={`${label} result pages`}>
        <ShadcnButton type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>Previous</ShadcnButton>
        <span>Page {page} of {pages}</span>
        <ShadcnButton type="button" disabled={page >= pages} onClick={() => setSearch({ ...search, page: page + 1 })}>Next</ShadcnButton>
      </nav>}
    </div>}
  </FieldSet>;
}
