import { Label } from "./components/ui/label";
import { Button as ShadcnButton } from "./components/ui/button";
import { Input } from "./components/ui/input";
import { NativeSelect, NativeSelectOption } from "./components/ui/native-select";
import { DatePicker } from "./components/ui/date-picker";
import { useState } from "react";
import { useTranslation } from "react-i18next";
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
  const { t } = useTranslation();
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
      <Label>{t("searchImages")} <Input type="search" value={input} onChange={(event) => setInput(event.target.value)}
        onKeyDown={(event) => {
          if (event.key === "Enter" && !event.nativeEvent.isComposing) {
            event.preventDefault();
            applySearch();
          }
        }} /></Label>
      <DatePicker id="media-uploaded-from" label={t("uploadedDateFrom")} value={from} onChange={setFrom} />
      <DatePicker id="media-uploaded-through" label={t("uploadedDateThrough")} value={through} onChange={setThrough} />
      <ShadcnButton type="button" onClick={applySearch} disabled={invalidDates}>{t("search")}</ShadcnButton>
      <Label>{t("mediaStorage")}
        <NativeSelect aria-label={t("mediaStorage")} value={search.provider} onChange={(event) => {
          const provider = event.target.value;
          setSearch((current) => ({ ...current, provider, page: 1 }));
        }}>
          <NativeSelectOption value="">{t("allStorage")}</NativeSelectOption>
          <NativeSelectOption value="oss">Alibaba Cloud OSS</NativeSelectOption>
          <NativeSelectOption value="local">{t("localStorageLabel")}</NativeSelectOption>
        </NativeSelect>
      </Label>
    </div>
    {invalidDates && <p role="alert">{t("invalidUploadDates")}</p>}
    {resource.loading && <p role="status">{t("loading")}</p>}
    {resource.error !== null && <div role="alert">{t("readerLoadFailed")} <ShadcnButton type="button" onClick={resource.retry}>{t("retry")}</ShadcnButton></div>}
    {data && <>
      {data.items.length === 0 && <p>{t("noMatchingImages")}</p>}
      <div className="markdown-media">
        {data.items.map((item) => <ShadcnButton type="button" key={item.id} variant="outline" className="secondary-button" disabled={disabled} onClick={() => onSelect(item)}>
          <img src={styledMediaImage(item.storage_path, "thumb")} alt="" loading="lazy"
            onError={(event) => restoreOriginalMediaImage(event.currentTarget, item.storage_path)} />
          <span>{item.original_name}</span>
        </ShadcnButton>)}
      </div>
      {totalPages > 1 && <nav className="pagination" aria-label={t("imagePages")}>
        <ShadcnButton type="button" disabled={currentPage <= 1} onClick={() => setSearch({ ...search, page: currentPage - 1 })}>{t("previousPage")}</ShadcnButton>
        <span>{t("pageOf", { page: currentPage, total: totalPages })}</span>
        <ShadcnButton type="button" disabled={currentPage >= totalPages} onClick={() => setSearch({ ...search, page: currentPage + 1 })}>{t("nextPage")}</ShadcnButton>
      </nav>}
    </>}
  </section>;
}
