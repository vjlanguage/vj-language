import { Label } from "./components/ui/label";
import { Button as ShadcnButton } from "./components/ui/button";
import { Input } from "./components/ui/input";
import { NativeSelect, NativeSelectOption } from "./components/ui/native-select";
import { useState } from "react";
import { listAdminCollection, type AdminMedia } from "./api";
import { restoreOriginalMediaImage, styledMediaImage } from "./mediaImages";
import { useResource } from "./useResource";
import "./markdownEditor.css";

export function MediaImagePicker({ label, disabled, version = 0, onSelect }: {
  label: string;
  disabled?: boolean;
  version?: number;
  onSelect: (item: AdminMedia) => void;
}) {
  const [search, setSearch] = useState({ q: "", provider: "", from: "", through: "", page: 1 });
  const [input, setInput] = useState("");
  const [from, setFrom] = useState("");
  const [through, setThrough] = useState("");
  const invalidDates = Boolean(from && through && from > through);
  const query = new URLSearchParams({ q: search.q, page: String(search.page), page_size: "20", mime: "image" });
  if (search.provider) query.set("provider", search.provider);
  if (search.from) query.set("uploaded_from", search.from);
  if (search.through) query.set("uploaded_through", search.through);
  const resource = useResource(() => listAdminCollection("media", query), `${version}:${query}`);
  const data = resource.data;
  const currentPage = Number(data?.page ?? 1);
  const totalPages = Number(data?.total_pages ?? 0);
  const applySearch = () => {
    if (!invalidDates) setSearch((current) => ({ ...current, q: input.trim(), from, through, page: 1 }));
  };
  return <section aria-label={label}>
    <div className="cms-filters">
      <Label>Search images <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            applySearch();
          }
        }} /></Label>
      <Label>Uploaded from <Input type="date" value={from} onChange={(event) => setFrom(event.target.value)} /></Label>
      <Label>Uploaded through <Input type="date" value={through} onChange={(event) => setThrough(event.target.value)} /></Label>
      <ShadcnButton type="button" onClick={applySearch} disabled={invalidDates}>Search</ShadcnButton>
      <Label>Storage
        <NativeSelect value={search.provider} onChange={(event) => {
          const provider = event.target.value;
          setSearch((current) => ({ ...current, provider, page: 1 }));
        }}>
          <NativeSelectOption value="">All storage</NativeSelectOption>
          <NativeSelectOption value="oss">Alibaba Cloud OSS</NativeSelectOption>
          <NativeSelectOption value="local">Local storage</NativeSelectOption>
        </NativeSelect>
      </Label>
    </div>
    {invalidDates && <p role="alert">The upload end date must be on or after the start date.</p>}
    {resource.loading && <p role="status">Loading images…</p>}
    {resource.error !== null && <div role="alert">Unable to load images. <ShadcnButton type="button" onClick={resource.retry}>Try again</ShadcnButton></div>}
    {data && <>
      {data.items.length === 0 && <p>No matching images.</p>}
      <div className="markdown-media">
        {data.items.map((item) => <ShadcnButton type="button" key={item.id} className="secondary-button" disabled={disabled} onClick={() => onSelect(item)}>
          <img src={styledMediaImage(item.storage_path, "thumb")} alt="" loading="lazy"
            onError={(event) => restoreOriginalMediaImage(event.currentTarget, item.storage_path)} />
          <span>{item.original_name}</span>
        </ShadcnButton>)}
      </div>
      {totalPages > 1 && <nav className="pagination" aria-label="Image pages">
        <ShadcnButton type="button" disabled={currentPage <= 1} onClick={() => setSearch({ ...search, page: currentPage - 1 })}>Previous</ShadcnButton>
        <span>Page {currentPage} of {totalPages}</span>
        <ShadcnButton type="button" disabled={currentPage >= totalPages} onClick={() => setSearch({ ...search, page: currentPage + 1 })}>Next</ShadcnButton>
      </nav>}
    </>}
  </section>;
}
