# VJ Blog media storage plugins

## Scope

Add an administrator-managed plugin registry to VJ Blog, with local filesystem and Alibaba Cloud OSS as the first two media storage providers. Allow both providers to serve existing assets while one selected provider receives new uploads. Keep the current editor, paste handler, and media library on the same media API.

## Ownership

| Owner | Responsibility |
| --- | --- |
| VJ Blog media API | Authorize operations, validate files, allocate media records, and dispatch storage operations. |
| Backend provider | Store, replace, delete, and resolve a media object. Report configuration readiness. |
| Plugin registry | Associate stable IDs with registered providers, expose display information and configuration fields, and persist the enabled state and default provider. |
| React plugin manager | List registered plugins, show readiness and the current upload destination, and allow administrators to configure, test, enable, disable, and select a provider. |
| Provider-specific UI | Supply configuration controls when the registry's standard field types are insufficient. Clipboards and Markdown insertion remain shared editor features. |

Register trusted provider modules with the application build. Deliver multiple independently managed providers in the first release. Runtime installation, uploaded executable code, package marketplaces, and hot loading require a separate execution and trust contract.

## Media identity and configuration

Persist the provider ID and object key on each media record. Existing records belong to the local provider, with their current paths intact. Select the provider once per new upload. Resolve reads, replacements, and deletes through the record's owner, including files with references in existing articles. Keep the public media URL stable across default changes. The registry must reject disabling the active default until another ready provider is selected. Disabling a provider for new uploads must preserve access to its historical assets.

Keep the OSS endpoint, region, bucket, and dedicated VJ Blog object prefix in the provider configuration. Keep credentials in the server environment or deployment secret store and show readiness in the management UI. Use VJ Blog credentials scoped to its configured prefix. The Shiyuge implementation provides an STS and SDK reference. Its credentials and write permissions are separate from VJ Blog provisioning.

## Delivery order

1. Extract the existing filesystem provider from the media mutation handlers. Backfill ownership for existing media and verify upload, replace, delete, and serving through the normal editor and media library.
2. Add administrator-only registry APIs and the Plugins screen. Cover persistent settings, readiness checks, and default selection. Exercise the registry with the local provider and the OSS provider in a controlled test configuration.
3. Connect OSS writes, replacements and deletes. Resolve durable public delivery through the provider and keep temporary signatures outside article Markdown. Verify real cloud access with an isolated VJ Blog prefix once scoped credentials and a delivery endpoint are available.
4. Verify the full CMS flow in the browser. Paste a screenshot into Markdown, confirm the object and media record exist, then preview and publish. Switch the default in both directions and verify existing media remain accessible and editable. Verify authorization and behavior when the selected provider is unavailable.

## Implementation status

The VJ service owns authorization, validation, and persisted provider
selection and media ownership. The supervised OSS adapter uses the Alibaba
Cloud SDK for connection probes and object operations. VJ submits validated
binary writes to a private local request directory. The adapter streams
public media through the same origin, preserving the stored URLs when the
default changes.

The Chromium, VJ HTTP, and SDK fixture checks covered plugin settings,
clipboard upload, preview, publication, switching providers, and retrieval,
replacement, and deletion through the original owner. A live run used an
isolated prefix in the configured Alibaba Cloud bucket. Chromium pasted a
PNG via the clipboard shortcut, rendered it in both editor preview and
published article, and retained access after switching back to local
storage. The acceptance run removed its test object and confirmed a 404.

This belongs to the VJ Blog application. The registry makes storage operations explicit and testable for backend and automation workloads. Provider-specific behavior stays behind one media contract, and the VJ language and runtime gain no plugin mechanism from this change.
