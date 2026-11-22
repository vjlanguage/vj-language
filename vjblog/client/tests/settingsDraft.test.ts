import { expect, test } from "vitest";
import { mergeSettingsDraft } from "../src/settingsDraft";

const published = { site_title: "Original", site_tagline: "Original tagline", settings_revision: "1" };

test("preserves independent edits and uses the latest published revision", () => {
  const draft = { ...published, site_title: "Draft title" };
  const latest = { ...published, site_tagline: "New tagline", settings_revision: "2" };
  expect(mergeSettingsDraft(published, draft, latest)).toEqual({
    form: { ...latest, site_title: "Draft title" },
    overlappingFields: [],
  });
});

test("identifies conflicting edits and retains the draft value for review", () => {
  const draft = { ...published, site_title: "Draft title" };
  const latest = { ...published, site_title: "Published title", settings_revision: "2" };
  expect(mergeSettingsDraft(published, draft, latest)).toEqual({
    form: { ...latest, site_title: "Draft title" },
    overlappingFields: ["site_title"],
  });
});

test("does not report a conflict when both sessions used the same value", () => {
  const draft = { ...published, site_title: "Shared title" };
  const latest = { ...draft, settings_revision: "2" };
  expect(mergeSettingsDraft(published, draft, latest)).toEqual({ form: latest, overlappingFields: [] });
});
