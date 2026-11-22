import { useTranslation } from "react-i18next";
import { defaultAfterOssChange, hasEnabledDefault } from "./storagePreferences";
import { Checkbox } from "./components/ui/checkbox";
import { Label } from "./components/ui/label";
import { Button as ShadcnButton } from "./components/ui/button";
import { Input } from "./components/ui/input";
import { NativeSelect, NativeSelectOption } from "./components/ui/native-select";
import { useState } from "react";
import { Link } from "react-router-dom";
import { setPluginEnabled, testStoragePlugin, updateMediaPluginSettings, type AdminPlugins, type MediaStorageProvider } from "./api";
import { errorMessage, StatusPanel } from "./StatusPanel";

export function AdminPluginControls({ plugins, onSaved }: { plugins: AdminPlugins; onSaved: () => void }) {
  const { t } = useTranslation();
  const local = plugins.items.find((plugin) => plugin.id === "local");
  const oss = plugins.items.find((plugin) => plugin.id === "oss");
  const [localEnabled, setLocalEnabled] = useState(local?.enabled ?? true);
  const [ossEnabled, setOssEnabled] = useState(oss?.enabled ?? false);
  const [uploadFolder, setUploadFolder] = useState(oss?.configuration?.upload_folder ?? "");
  const [defaultProvider, setDefaultProvider] = useState(plugins.default_media_storage);
  const [action, setAction] = useState<"save" | "test" | "toggle" | null>(null);
  const [feedback, setFeedback] = useState<{ text: string; error?: true } | null>(null);
  const [connectionResults, setConnectionResults] = useState<Record<string, { text: string; failed: boolean }>>({});
  const [updatedActivation, setUpdatedActivation] = useState<Record<string, boolean>>({});
  const changed = localEnabled !== (local?.enabled ?? true) || ossEnabled !== (oss?.enabled ?? false) ||
    uploadFolder !== (oss?.configuration?.upload_folder ?? "") || defaultProvider !== plugins.default_media_storage;
  const enabledProviders: Record<MediaStorageProvider, boolean> = { local: localEnabled, oss: ossEnabled };
  const storageProviders = plugins.items.filter(
    (plugin): plugin is typeof plugin & { id: MediaStorageProvider } =>
      plugin.capability === "media-storage" && (plugin.id === "local" || plugin.id === "oss"),
  );
  const needsDefault = !hasEnabledDefault(storageProviders, enabledProviders, defaultProvider);

  async function save() {
    setAction("save");
    setFeedback(null);
    try {
      await updateMediaPluginSettings({
        local_enabled: localEnabled,
        oss_enabled: ossEnabled,
        oss_upload_prefix: uploadFolder,
        default_media_storage: defaultProvider,
      });
      onSaved();
    } catch (error) {
      setFeedback({ text: errorMessage(error, "Unable to save plugin settings."), error: true });
    } finally {
      setAction(null);
    }
  }

  async function test(id: string, name: string) {
    setAction("test");
    setFeedback(null);
    try {
      await testStoragePlugin(id);
      setConnectionResults((current) => ({ ...current, [id]: { text: `${name} storage check passed.`, failed: false } }));
    } catch (error) {
      const text = errorMessage(error, `${name} storage check failed.`);
      setConnectionResults((current) => ({ ...current, [id]: { text, failed: true } }));
    } finally {
      setAction(null);
    }
  }

  async function togglePlugin(id: string, name: string, enabled: boolean) {
    setAction("toggle");
    setFeedback(null);
    try {
      const saved = await setPluginEnabled(id, enabled);
      setUpdatedActivation((current) => ({ ...current, [id]: saved.enabled }));
      setFeedback({ text: `${name} ${saved.enabled ? "enabled" : "disabled"}.` });
    } catch (error) {
      setFeedback({ text: errorMessage(error, `Unable to update ${name}.`), error: true });
    } finally {
      setAction(null);
    }
  }

  return <>
    <div className="taxonomy-list">
      {plugins.items.map((plugin) => {
        const enabled = updatedActivation[plugin.id] ?? plugin.enabled;
        const connection = connectionResults[plugin.id];
        const readiness = plugin.id === "oss"
          ? (plugin.ready ? "Server configuration present" : "Server configuration missing")
          : (plugin.ready ? "Ready" : "Unavailable");
        return (
          <article key={plugin.id} className="taxonomy-card">
            <h2>{plugin.name}</h2>
            {plugin.id === plugins.default_media_storage && <p>Default media storage</p>}
            {plugin.toggle_enabled ? <>
              <p>{enabled ? "Enabled" : "Disabled"}</p>
              <ShadcnButton type="button" disabled={action !== null} onClick={() => void togglePlugin(plugin.id, plugin.name, !enabled)}>
                {t(enabled ? "disablePlugin" : "enablePlugin", { name: plugin.name })}
              </ShadcnButton>
            </> : <p>{plugin.enabled ? "Enabled" : "Disabled"} · {readiness}</p>}
            {plugin.configuration && <dl className="plugin-config">
              {Object.entries(plugin.configuration).map(([name, value]) => (
                <div key={name}>
                  <dt>{name === "public_origin" ? "Public image proxy" : name.replaceAll("_", " ")}</dt>
                  <dd>{value || (name === "public_origin" ? "Served by VJ Blog" : "—")}</dd>
                </div>
              ))}
            </dl>}
            {plugin.connection_test && <ShadcnButton type="button" disabled={action !== null} onClick={() => void test(plugin.id, plugin.name)}>
              {t("checkPlugin", { name: plugin.name })}
            </ShadcnButton>}
            {connection && <StatusPanel label={connection.text} tone={connection.failed ? "error" : undefined} />}
            {plugin.id === "oss" && plugin.pending_cleanup !== undefined &&
              <p><Link to="/admin/plugins/oss-cleanup">Objects awaiting cleanup: {plugin.pending_cleanup}</Link></p>}
            {plugin.id === "oss" && Number(plugin.failed_cleanup) > 0 &&
              <p><Link to="/admin/plugins/oss-cleanup?status=failed&sort=recent_failure">Cleanup failures: {plugin.failed_cleanup}</Link></p>}
          </article>
        );
      })}
    </div>
    {feedback && <StatusPanel label={feedback.text} tone={feedback.error ? "error" : undefined} />}
    {oss && <form className="admin-form plugin-settings" onSubmit={(event) => {
      event.preventDefault();
      if (changed && !needsDefault && action === null) void save();
    }}>
      <h2>Storage settings</h2>
      <p>Changing the default applies to new uploads. Existing media stays with its current provider.</p>
      <Label className="plugin-toggle">
        <Checkbox checked={localEnabled} disabled={action !== null}
          onCheckedChange={(checked) => setLocalEnabled((checked === true))} />
        Enable local filesystem for new uploads
      </Label>
      <Label className="plugin-toggle">
        <Checkbox checked={ossEnabled} disabled={action !== null}
          onCheckedChange={(checked) => {
            const enabled = (checked === true);
            setOssEnabled(enabled);
            setDefaultProvider(defaultAfterOssChange(enabled, oss.ready, localEnabled, defaultProvider));
          }} />
        Enable Alibaba Cloud OSS for new uploads
      </Label>
      <Label htmlFor="default-media-storage">Default for new uploads</Label>
      <NativeSelect id="default-media-storage" value={defaultProvider} disabled={action !== null}
        onChange={(event) => setDefaultProvider(event.target.value as MediaStorageProvider)}>
        {storageProviders.map(({ id, name }) =>
          <NativeSelectOption key={id} value={id} disabled={!enabledProviders[id]}>{name}</NativeSelectOption>)}
      </NativeSelect>
      <Label htmlFor="oss-upload-folder">OSS upload folder</Label>
      <Input id="oss-upload-folder" value={uploadFolder} disabled={action !== null} maxLength={64}
        pattern="[A-Za-z0-9_\-]{1,64}" aria-describedby="oss-upload-folder-help"
        onChange={(event) => setUploadFolder(event.target.value)} />
      <p id="oss-upload-folder-help">Optional folder under the configured OSS prefix. Use letters, digits, hyphens, or underscores. Only new uploads use the updated folder.</p>
      {needsDefault && <p>Select an enabled provider as the default before saving.</p>}
      <ShadcnButton type="submit" disabled={!changed || needsDefault || action !== null}>
        {t(action === "save" ? "savingContent" : "saveStorageSettings")}
      </ShadcnButton>
    </form>}
  </>;
}
