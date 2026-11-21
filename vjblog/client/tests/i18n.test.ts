import { expect, test } from "vitest";
import i18n, { i18nReady } from "../src/i18n";

test("switches interface text and interpolates names in English and Chinese", async () => {
  await i18nReady;
  expect(i18n.getFixedT("en")("replyTo", { name: "Ada" })).toBe("Reply to Ada");
  expect(i18n.getFixedT("zh-CN")("replyTo", { name: "Ada" })).toBe("回复 Ada");
  await i18n.changeLanguage("de");
  expect(i18n.resolvedLanguage).toBe("en");
  expect(i18n.t("search")).toBe("Search");
});

test.each(["en", "zh-CN", "hi", "es", "ar", "fr", "bn"])(
  "resolves %s without missing reader dictionary keys",
  async (language) => {
    await i18nReady;
    await i18n.changeLanguage(language);
    expect(i18n.resolvedLanguage).toBe(language);
    const englishKeys = Object.keys(i18n.getResourceBundle("en", "translation")).sort();
    expect(Object.keys(i18n.getResourceBundle(language, "translation")).sort()).toEqual(englishKeys);
    expect(i18n.dir()).toBe(language === "ar" ? "rtl" : "ltr");
  },
);
