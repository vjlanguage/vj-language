import { useState } from "react";
import { listAdminCollection, type AdminMedia } from "./api";
import { styledMediaImage } from "./mediaImages";
import { useResource } from "./useResource";
import "./markdownEditor.css";

export function MediaImagePicker({ label, disabled, version = 0, onSelect }: {
  label: string;
  disabled?: boolean;
  version?: number;
  onSelect: (item: AdminMedia) => void;
}) {
  const [search, setSearch] = useState({ q: "", page: 1 });
  const [input, setInput] = useState("");
  const query = new URLSearchParams({ q: search.q, page: String(search.page), page_size: "20", mime: "image" });
  const resource = useResource(() => listAdminCollection("media", query), `${version}:${query}`);
  const data = resource.data;
  const currentPage = Number(data?.page ?? 1);
  const totalPages = Number(data?.total_pages ?? 0);
  const applySearch = () => setSearch({ q: input.trim(), page: 1 });
  return <section aria-label={label}>
    <div className="cms-filters">
      <label>Search images <input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            applySearch();
          }
        }} /></label>
      <button type="button" onClick={applySearch}>Search</button>
    </div>
    {resource.loading && <p role="status">Loading images…</p>}
    {resource.error !== null && <div role="alert">Unable to load images. <button type="button" onClick={resource.retry}>Try again</button></div>}
    {data && <>
      {data.items.length === 0 && <p>No matching images.</p>}
      <div className="markdown-media">
        {data.items.map((item) => <button type="button" key={item.id} className="secondary-button" disabled={disabled} onClick={() => onSelect(item)}>
          <img src={styledMediaImage(item.storage_path, "thumb")} alt="" loading="lazy" />
          <span>{item.original_name}</span>
        </button>)}
      </div>
      {totalPages > 1 && <nav className="pagination" aria-label="Image pages">
        <button type="button" disabled={currentPage <= 1} onClick={() => setSearch({ ...search, page: currentPage - 1 })}>Previous</button>
        <span>Page {currentPage} of {totalPages}</span>
        <button type="button" disabled={currentPage >= totalPages} onClick={() => setSearch({ ...search, page: currentPage + 1 })}>Next</button>
      </nav>}
    </>}
  </section>;
}
