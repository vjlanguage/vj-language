import { expect, test } from "vitest";
import i18n, { i18nReady, languages, resources } from "../src/i18n";

test("switches interface text and interpolates names in English and Chinese", async () => {
  await i18nReady;
  expect(i18n.getFixedT("en")("replyTo", { name: "Ada" })).toBe("Reply to Ada");
  expect(i18n.getFixedT("zh-CN")("replyTo", { name: "Ada" })).toBe("回复 Ada");
  await i18n.changeLanguage("de");
  expect(i18n.resolvedLanguage).toBe("en");
  expect(i18n.t("search")).toBe("Search");
});

test.each(Object.keys(languages) as (keyof typeof languages)[])(
  "resolves %s with complete reader and CMS dictionaries",
  async (language) => {
    await i18nReady;
    await i18n.changeLanguage(language);
    expect(i18n.resolvedLanguage).toBe(language);
    const englishKeys = Object.keys(i18n.getResourceBundle("en", "translation")).sort();
    expect(Object.keys(i18n.getResourceBundle(language, "translation")).sort()).toEqual(englishKeys);
    expect(i18n.dir()).toBe(language === "ar" ? "rtl" : "ltr");
    const placeholders = (message: string) =>
      [...new Set(Array.from(message.matchAll(/\{\{\s*(\w+)\s*\}\}/g), ([, name]) => name))].sort();
    for (const [key, english] of Object.entries(resources.en.translation)) {
      const message = resources[language].translation[key as keyof typeof resources.en.translation];
      expect(placeholders(message), `${language}:${key}`).toEqual(placeholders(english));
    }
    expect(i18n.t("pageOf", { page: 2, total: 9 })).toMatch(/(?=.*2)(?=.*9)/);
    expect(i18n.t("commentLink", { name: "Ada" })).toContain("Ada");
  },
);
