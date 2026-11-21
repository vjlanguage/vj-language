import { Search } from "lucide-react";
import { useEffect, useState } from "react";
import { useNavigate } from "react-router-dom";
import { Button } from "./components/ui/button";
import { Input } from "./components/ui/input";
import { Dialog as DialogRoot, DialogContent, DialogDescription, DialogTitle, DialogTrigger } from "./components/ui/dialog";
import { useTranslation } from "react-i18next";

export function ReaderSearch() {
  const { t } = useTranslation();
  const [open, setOpen] = useState(false);
  const navigate = useNavigate();

  useEffect(() => {
    const handleShortcut = (event: KeyboardEvent) => {
      if ((event.metaKey || event.ctrlKey) && !event.altKey && event.key.toLowerCase() === "k") {
        event.preventDefault();
        setOpen((previous) => !previous);
      }
    };
    window.addEventListener("keydown", handleShortcut);
    return () => window.removeEventListener("keydown", handleShortcut);
  }, []);

  return <DialogRoot open={open} onOpenChange={setOpen}>
    <DialogTrigger asChild>
      <Button type="button" variant="outline" className="reader-search-trigger" aria-keyshortcuts="Control+K Meta+K">
        <Search size={17} aria-hidden="true" /><span>{t("search")}</span><kbd aria-hidden="true">⌘ K</kbd>
      </Button>
    </DialogTrigger>
    <DialogContent className="reader-dialog sm:max-w-none">
      <DialogTitle>{t("searchTitle")}</DialogTitle>
      <DialogDescription>{t("searchDescription")}</DialogDescription>
      <form onSubmit={(event) => {
        event.preventDefault();
        const query = String(new FormData(event.currentTarget).get("q") ?? "").trim();
        if (!query) return;
        setOpen(false);
        navigate({ pathname: "/search", search: new URLSearchParams({ q: query }).toString() });
      }}>
        <Input type="search" name="q" aria-label={t("searchLabel")} placeholder={t("searchPlaceholder")} required />
        <Button type="submit">{t("search")}</Button>
      </form>
    </DialogContent>
  </DialogRoot>;
}
