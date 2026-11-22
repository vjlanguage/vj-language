import { Languages } from "lucide-react";
import { useTranslation } from "react-i18next";
import { Button } from "./components/ui/button";
import {
  DropdownMenu, DropdownMenuContent, DropdownMenuRadioGroup, DropdownMenuRadioItem, DropdownMenuTrigger,
} from "./components/ui/dropdown-menu";
import { languages } from "./i18n";

export function ReaderLanguageMenu() {
  const { t, i18n } = useTranslation();
  return <DropdownMenu dir={i18n.dir()}>
    <DropdownMenuTrigger asChild>
      <Button type="button" variant="outline" size="icon" className="reader-header-button reader-language-trigger"
        aria-label={t("language")}>
        <Languages aria-hidden="true" />
      </Button>
    </DropdownMenuTrigger>
    <DropdownMenuContent align="end" sideOffset={8} className="reader-language-menu" aria-label={t("language")}>
      <DropdownMenuRadioGroup value={i18n.resolvedLanguage ?? "en"} onValueChange={(language) => void i18n.changeLanguage(language)}>
        {Object.entries(languages).map(([language, label]) =>
          <DropdownMenuRadioItem key={language} value={language}>
            <span lang={language} dir={i18n.dir(language)}>{label}</span>
          </DropdownMenuRadioItem>)}
      </DropdownMenuRadioGroup>
    </DropdownMenuContent>
  </DropdownMenu>;
}
