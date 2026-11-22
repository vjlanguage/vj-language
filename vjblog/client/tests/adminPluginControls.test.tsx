// @vitest-environment jsdom
import { cleanup, render, screen } from "@testing-library/react";
import userEvent from "@testing-library/user-event";
import { afterEach, beforeEach, expect, test, vi } from "vitest";

const { updateSettings, setPluginEnabled, testStoragePlugin } = vi.hoisted(() => ({
  updateSettings: vi.fn(),
  setPluginEnabled: vi.fn(),
  testStoragePlugin: vi.fn(),
}));

vi.mock("../src/api", () => ({
  setPluginEnabled,
  testStoragePlugin,
  updateMediaPluginSettings: updateSettings,
}));

import i18n, { i18nReady } from "../src/i18n";
import { ReaderLanguageMenu } from "../src/ReaderLanguageMenu";
import { AdminPluginControls } from "../src/AdminPluginControls";

const plugins = {
  contract_version: "1",
  default_media_storage: "local" as const,
  items: [
    {
      id: "local", name: "Local filesystem", capability: "media-storage", enabled: true,
      ready: true, connection_test: false, toggle_enabled: false,
    },
    {
      id: "oss", name: "Aliyun OSS", capability: "media-storage", enabled: false,
      ready: true, connection_test: true, toggle_enabled: false,
      configuration: { region: "cn-shanghai", endpoint: "oss.example.test", bucket: "blog", prefix: "media", upload_folder: "" },
    },
  ],
};

afterEach(() => {
  cleanup();
  vi.clearAllMocks();
});

beforeEach(async () => {
  await i18nReady;
  await i18n.changeLanguage("en");
  vi.stubGlobal("ResizeObserver", class {
    observe() {}
    unobserve() {}
    disconnect() {}
  });
});

test("saves the selected default provider and upload folder only after OSS is enabled", async () => {
  updateSettings.mockResolvedValue({});
  const onSaved = vi.fn();
  const user = userEvent.setup();
  render(<AdminPluginControls plugins={plugins} onSaved={onSaved} />);

  const save = screen.getByRole("button", { name: "Save storage settings" });
  expect((save as HTMLButtonElement).disabled).toBe(true);
  await user.click(screen.getByRole("checkbox", { name: "Enable Alibaba Cloud OSS for new uploads" }));
  expect((screen.getByRole("combobox", { name: "Default for new uploads" }) as HTMLSelectElement).value).toBe("oss");
  await user.type(screen.getByRole("textbox", { name: "OSS upload folder" }), "vjblog");
  expect((save as HTMLButtonElement).disabled).toBe(false);
  await user.click(save);

  expect(updateSettings).toHaveBeenCalledExactlyOnceWith({
    local_enabled: true,
    oss_enabled: true,
    oss_upload_prefix: "vjblog",
    default_media_storage: "oss",
  });
  expect(onSaved).toHaveBeenCalledOnce();
});

test("requires an enabled default before saving storage changes", async () => {
  const noProvider = {
    ...plugins,
    items: plugins.items.map((plugin) => ({
      ...plugin,
      enabled: false,
      ready: plugin.id === "oss" ? false : plugin.ready,
    })),
  };
  const user = userEvent.setup();
  render(<AdminPluginControls plugins={noProvider} onSaved={vi.fn()} />);

  expect(screen.getByText("Select an enabled provider as the default before saving.")).toBeTruthy();
  expect((screen.getByRole("button", { name: "Save storage settings" }) as HTMLButtonElement).disabled).toBe(true);
  await user.click(screen.getByRole("checkbox", { name: "Enable Alibaba Cloud OSS for new uploads" }));

  expect((screen.getByRole("combobox", { name: "Default for new uploads" }) as HTMLSelectElement).value).toBe("local");
  expect((screen.getByRole("button", { name: "Save storage settings" }) as HTMLButtonElement).disabled).toBe(true);
  expect(updateSettings).not.toHaveBeenCalled();
});

test("reports storage connection results and updates a toggleable plugin", async () => {
  testStoragePlugin.mockRejectedValueOnce(new Error("OSS request timed out."));
  setPluginEnabled.mockResolvedValueOnce({ enabled: false });
  const toggleable = {
    ...plugins,
    items: plugins.items.map((plugin) => plugin.id === "oss"
      ? { ...plugin, enabled: true, toggle_enabled: true }
      : plugin),
  };
  const user = userEvent.setup();
  render(<AdminPluginControls plugins={toggleable} onSaved={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Check Aliyun OSS" }));
  expect((await screen.findByRole("alert")).textContent).toContain("OSS request timed out.");
  await user.click(screen.getByRole("button", { name: "Disable Aliyun OSS" }));

  expect(testStoragePlugin).toHaveBeenCalledExactlyOnceWith("oss");
  expect(setPluginEnabled).toHaveBeenCalledExactlyOnceWith("oss", false);
  expect((await screen.findByRole("status")).textContent).toContain("Aliyun OSS disabled.");
});

test("keeps storage settings editable and reports a failed save", async () => {
  updateSettings.mockRejectedValueOnce(new Error("Settings could not be saved."));
  const onSaved = vi.fn();
  const user = userEvent.setup();
  render(<AdminPluginControls plugins={plugins} onSaved={onSaved} />);

  await user.click(screen.getByRole("checkbox", { name: "Enable Alibaba Cloud OSS for new uploads" }));
  await user.click(screen.getByRole("button", { name: "Save storage settings" }));

  expect((await screen.findByRole("alert")).textContent).toContain("Settings could not be saved.");
  expect(onSaved).not.toHaveBeenCalled();
  expect(screen.getByRole("button", { name: "Save storage settings" }).hasAttribute("disabled")).toBe(false);
});

test("reports a successful storage probe", async () => {
  testStoragePlugin.mockResolvedValueOnce({ ok: true });
  const user = userEvent.setup();
  render(<AdminPluginControls plugins={plugins} onSaved={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Check Aliyun OSS" }));

  expect((await screen.findByRole("status")).textContent).toContain("Aliyun OSS storage check passed.");
  expect(testStoragePlugin).toHaveBeenCalledExactlyOnceWith("oss");
});

test("switches the default after disabling local storage", async () => {
  updateSettings.mockResolvedValueOnce({});
  const enabledOss = {
    ...plugins,
    items: plugins.items.map((plugin) => plugin.id === "oss" ? { ...plugin, enabled: true } : plugin),
  };
  const user = userEvent.setup();
  render(<AdminPluginControls plugins={enabledOss} onSaved={vi.fn()} />);

  await user.click(screen.getByRole("checkbox", { name: "Enable local filesystem for new uploads" }));
  expect(screen.getByText("Select an enabled provider as the default before saving.")).toBeTruthy();
  await user.selectOptions(screen.getByRole("combobox", { name: "Default for new uploads" }), "oss");
  await user.click(screen.getByRole("button", { name: "Save storage settings" }));

  expect(updateSettings).toHaveBeenCalledExactlyOnceWith({
    local_enabled: false, oss_enabled: true, oss_upload_prefix: "", default_media_storage: "oss",
  });
});

test("reports a failed plugin activation request", async () => {
  setPluginEnabled.mockRejectedValueOnce(new Error("Plugin configuration is invalid."));
  const toggleable = {
    ...plugins,
    items: plugins.items.map((plugin) => plugin.id === "oss"
      ? { ...plugin, enabled: true, toggle_enabled: true }
      : plugin),
  };
  const user = userEvent.setup();
  render(<AdminPluginControls plugins={toggleable} onSaved={vi.fn()} />);

  await user.click(screen.getByRole("button", { name: "Disable Aliyun OSS" }));

  expect((await screen.findByRole("alert")).textContent).toContain("Plugin configuration is invalid.");
  expect(setPluginEnabled).toHaveBeenCalledExactlyOnceWith("oss", false);
});

test("switches plugin actions to the selected language and retains the provider action", async () => {
  testStoragePlugin.mockResolvedValueOnce({ ok: true });
  const user = userEvent.setup();
  render(<><ReaderLanguageMenu /><AdminPluginControls plugins={plugins} onSaved={vi.fn()} /></>);

  await user.click(screen.getByRole("button", { name: "Language" }));
  await user.click(screen.getByRole("menuitemradio", { name: "简体中文" }));
  expect(screen.queryByRole("button", { name: "Check Aliyun OSS" })).toBeNull();
  expect((screen.getByRole("button", { name: "保存存储设置" }) as HTMLButtonElement).disabled).toBe(true);
  await user.click(screen.getByRole("button", { name: "检查 Aliyun OSS" }));
  expect(testStoragePlugin).toHaveBeenCalledExactlyOnceWith("oss");
});
