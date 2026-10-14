# GitHub Syntax Highlighting Support for VJ Language

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## Overview

GitHub uses **[github-linguist/linguist](https://github.com/github-linguist/linguist)** for language detection and syntax highlighting. To get `.vj` files highlighted on GitHub, we need to submit a Pull Request to linguist.

---

## Immediate Workaround (Done)

A `.gitattributes` file has been added to the repository root that maps `.vj` files to C-style highlighting:

```gitattributes
*.vj linguist-language=C
*.vj linguist-detectable
```

This provides **approximate highlighting now** since VJ has C-like syntax. Once VJ is officially added to linguist, we'll update this to `linguist-language=VJ`.

> **Any repo containing `.vj` files can copy this `.gitattributes` for immediate highlighting.**

---

## Full Plan: Add VJ to GitHub Linguist

### Prerequisites (must all be met before submitting)

GitHub linguist maintainers require:

1. **Significant usage**: The language must have a "significant number" of unique `:user/:repo` results on GitHub search. Aim for **200+ repositories** with `.vj` files.
2. **Published grammar**: A TextMate grammar must be hosted in a public repository. We already have one at `vscode-vj/syntaxes/vj.tmLanguage.json`.
3. **Unique file extension**: `.vj` must not conflict with existing languages in linguist. Currently `.vj` is not claimed.

### Step-by-Step

#### Step 1: Publish the TextMate Grammar (Required)

The grammar at `vscode-vj/syntaxes/vj.tmLanguage.json` needs to be in a **standalone, publicly accessible repository** (or referenced from one). Options:

- **Option A**: Use the VS Code extension repo (`vj-lang/vj-language`) — it already hosts the grammar.
- **Option B**: Create a dedicated `vj-lang/vj.tmbundle` repository.

**Recommended**: Option A — the grammar is already at `vj-lang/vj-language`, just ensure it's publicly accessible.

#### Step 2: Fork github-linguist/linguist

```bash
gh repo fork github-linguist/linguist --clone
cd linguist
```

#### Step 3: Add Language Definition

Edit `lib/linguist/languages.yml` and add (see `github-linguist/languages.yml` in this repo for a template):

```yaml
VJ:
  type: programming
  color: "#4B8BBE"
  extensions:
    - ".vj"
  tm_scope: source.vj
  ace_mode: text
  language_id: <assigned by maintainers>
```

#### Step 4: Add Grammar Submodule

```bash
cd vendor/grammars
git submodule add https://github.com/vj-lang/vj-language.git vj-language
```

Then map it in `grammars.yml`:

```yaml
vendor/grammars/vj-language:
  - source.vj
```

#### Step 5: Add Sample Files

Copy representative `.vj` files to `samples/VJ/`:
- `hello.vj` — basic syntax
- `structs.vj` — types, impl, enum, match
- `preprocessor.vj` — preprocessor directives

We've prepared these in `github-linguist/samples/VJ/`.

#### Step 6: Run Linguist Tests

```bash
bundle install
bundle exec rake samples    # Verify samples are classified correctly
bundle exec rake test        # Full test suite
```

#### Step 7: Submit PR

PR title: `Add VJ language`

The PR description should include:
- Language homepage URL
- Link to the grammar repository
- Number of repos on GitHub using `.vj` files
- Link to the language specification/docs

---

## Prepared Files

| File | Purpose |
|------|---------|
| `.gitattributes` (repo root) | Immediate workaround — maps `.vj` → C highlighting |
| `github-linguist/languages.yml` | Template for linguist's `languages.yml` entry |
| `github-linguist/samples/VJ/hello.vj` | Sample: basic syntax |
| `github-linguist/samples/VJ/structs.vj` | Sample: structs, enums, impl, match |
| `github-linguist/samples/VJ/preprocessor.vj` | Sample: preprocessor, control flow, error handling |
| `github-linguist/.gitattributes` | Template `.gitattributes` for other VJ repos |

---

## Timeline & Checklist

- [x] Create TextMate grammar (`vscode-vj/syntaxes/vj.tmLanguage.json`)
- [x] Add `.gitattributes` workaround for immediate C-style highlighting
- [x] Prepare linguist PR artifacts (language definition, samples)
- [ ] Ensure grammar repo (`vj-lang/vj-language`) is public on GitHub
- [ ] Grow `.vj` file adoption to 200+ repos (linguist requirement)
- [ ] Fork linguist and submit PR
- [ ] After merge, remove `linguist-language=C` from `.gitattributes` and replace with `linguist-language=VJ`

---

## References

- [Linguist: Adding a Language](https://github.com/github-linguist/linguist/blob/main/CONTRIBUTING.md)
- [Linguist: languages.yml](https://github.com/github-linguist/linguist/blob/main/lib/linguist/languages.yml)
- [TextMate Grammar Spec](https://macromates.com/manual/en/language_grammars)
