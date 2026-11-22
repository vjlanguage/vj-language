// @vitest-environment jsdom
import { cleanup, render, screen, waitFor } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, expect, test } from "vitest";
import { ReaderLanguageMenu } from "../src/ReaderLanguageMenu";
import i18n, { i18nReady, languages } from "../src/i18n";

afterEach(async () => {
  cleanup();
  await i18nReady;
  await i18n.changeLanguage("en");
});

test("switches locale from the language menu and updates document direction", async () => {
  await i18nReady;
  await i18n.changeLanguage("en");
  const user = userEvent.setup();
  render(<ReaderLanguageMenu />);

  await user.click(screen.getByRole("button", { name: "Language" }));
  expect(screen.getAllByRole("menuitemradio")).toHaveLength(Object.keys(languages).length);
  await user.click(screen.getByRole("menuitemradio", { name: "العربية" }));

  await waitFor(() => {
    expect(i18n.resolvedLanguage).toBe("ar");
    expect(document.documentElement.lang).toBe("ar");
    expect(document.documentElement.dir).toBe("rtl");
  });

  await user.click(screen.getByRole("button", { name: "اللغة" }));
  await user.click(screen.getByRole("menuitemradio", { name: "简体中文" }));
  await waitFor(() => {
    expect(i18n.resolvedLanguage).toBe("zh-CN");
    expect(document.documentElement.lang).toBe("zh-CN");
    expect(document.documentElement.dir).toBe("ltr");
  });
});
