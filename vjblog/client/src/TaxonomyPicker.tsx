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

  return <fieldset>
    <legend>{label}</legend>
    {selected.length > 0 && <ul className="term-selection">
      {selected.map((id) => <li key={id}>
        {labels.data?.get(id) ?? `#${id}`}
        {" "}<button type="button" className="secondary-button" onClick={() => onChange(selected.filter((item) => item !== id))}>Remove</button>
      </li>)}
    </ul>}
    {labels.error !== null && <p role="alert">Unable to load selected names. <button type="button" onClick={labels.retry}>Try again</button></p>}
    <button type="button" className="secondary-button" aria-expanded={open} onClick={() => setOpen(!open)}>Find {collection}</button>
    {open && <div>
      <div className="cms-filters">
        <label>Search {collection}<input type="search" value={input} onChange={(event) => setInput(event.target.value)}
          onKeyDown={(event) => {
            if (event.key === "Enter" && !event.nativeEvent.isComposing) {
              event.preventDefault();
              apply();
            }
          }} /></label>
        <button type="button" onClick={apply}>Search</button>
      </div>
      {results.loading && <p role="status">Loading {collection}…</p>}
      {results.error !== null && <p role="alert">Unable to load {collection}. <button type="button" onClick={results.retry}>Try again</button></p>}
      {data?.items.length === 0 && <p>No matching {collection}.</p>}
      {data?.items.map(({ id, name }) => <label className="plugin-toggle" key={id}>
        <input type="checkbox" checked={selected.includes(id)} onChange={(event) =>
          onChange(event.target.checked ? (single ? [id] : [...selected, id]) : selected.filter((item) => item !== id))
        } />{name}
      </label>)}
      {pages > 1 && <nav className="pagination" aria-label={`${label} result pages`}>
        <button type="button" disabled={page <= 1} onClick={() => setSearch({ ...search, page: page - 1 })}>Previous</button>
        <span>Page {page} of {pages}</span>
        <button type="button" disabled={page >= pages} onClick={() => setSearch({ ...search, page: page + 1 })}>Next</button>
      </nav>}
    </div>}
  </fieldset>;
}
