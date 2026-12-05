# Documentation Maintenance

Date: 2026-12-05. Status: Documentation lifecycle and evidence guidance.

## Lifecycle and ownership

Current guidance belongs in the small entry-point set listed by the checker below.
It needs applicable source references and explicit evidence limits. A new current
entry must be reviewed and added to that set. Retained records have a VJ-DOC-SCOPE
notice: historical, scoped-record, or component-snapshot. Do not turn a scoped
measurement into a whole-product claim or resume a queue because it has unchecked
items. New scoped records require an applicability notice with the review date.
Update the checker date when performing a new reconciliation audit.

Generated/vendor files and immutable evidence archives are excluded from prose
rewrites. A prose link into evidence is checked for local presence; if missing,
preserve its identifier as unavailable rather than pointing at another result.
Correct confirmed relocations, verify inbound links before removing or moving
content, and retain meaningful historical findings. External URL availability
requires a separate network check when relied on for current claims.

## Version-bound examples and API documentation

Before promoting an example or API page to current verified guidance, record:

- Language and toolchain version, exact implementation/strategy, and platform.
- Dependency identities and applicable manifest/lockfile contract.
- Source invocation, expected output, errors, and side effects.
- Executed checks and retained source/artifact identities.

API signatures should come from their owner when generation is available; prose
must explain semantics and limitations. No generated API catalog is claimed here.
Historical VJ snippets remain unqualified until this admission process passes.
Doc-example inventory scripts written for retired queues must not automatically
compile historical material or certify it for a new product path.

## Reproduce lifecycle and local-link checks

Run this block from the repository root with Python 3 and rg. It reads project
Markdown, ignores fenced/inline code, verifies lifecycle coverage and local targets,
and reports example counts. It does not execute examples, browse remote URLs, or
prove runtime correctness. Markdown anchors and modified current-source assertions
also require review as described in the audit report.

```python
from pathlib import Path
from urllib.parse import unquote
import subprocess,re,json,collections
root=Path.cwd()
files=[Path(x) for x in subprocess.check_output(['rg','--files','--hidden','-g','*.md','-g','!**/.git/**','-g','!**/vendor/**','-g','!**/third_party/**','-g','!**/node_modules/**','-g','!**/target/**','-g','!zig-out/**','-g','!**/evidence/**','-g','!**/.zig-cache/**'],text=True).splitlines()]
current=set('''README.md AGENTS.md docs/README.md docs/design/README.md docs/CONTRIBUTING.md docs/guides/first-time-setup.md docs/guides/TESTING.md docs/guides/README.md docs/features/package-manager.md docs/design/vj-agent-first-direction-2026-10-02.md docs/design/vj-current-architecture-2026-11-09.md docs/plan/vj-documentation-cleanup-2026-10-02.md .github/copilot-instructions.md .github/agents/vj.agent.md website/README.md docs/guides/documentation-maintenance.md docs/completed/vj-documentation-reconciliation-audit-2026-10-02.md docs/completed/vj-documentation-reconciliation-inventory-2026-10-02.md'''.split())
issues=[];link_count=0;classes=collections.Counter();snippets=collections.Counter();reference_count=0
for p in files:
 s=p.read_text()
 if str(p) in current:classes['current']+=1
 else:
  m=re.search(r'<!-- VJ-DOC-SCOPE: ([\w-]+); reviewed 2026-10-02 -->',s)
  if not m:issues.append([str(p),'missing lifecycle'])
  else:classes[m[1]]+=1
 snippets['current' if str(p) in current else 'retained']+=len(re.findall(r'^```(?:vj|vejs)\s*$',s,re.M))
 # Exclude fenced code and inline literals. They can contain sample Markdown syntax.
 prose=re.sub(r'^(```|~~~)[^\n]*\n.*?^\1[^\n]*$','',s,flags=re.M|re.S)
 prose=re.sub(r'`+[^`\n]*`+', lambda m: ' ' * len(m[0]), prose)
 urls=re.findall(r'!?\[[^\]\n]+\]\(([^\s)]+)(?:\s+"[^"\n]*")?\)',prose)
 definitions=re.findall(r'^\s*\[[^\]\n]+\]:\s*(\S+)',prose,re.M)
 reference_count+=len(definitions);urls+=definitions
 for url in urls:
  url=url.strip('<>')
  if re.match(r'[a-zA-Z][\w+.-]*:',url) or url.startswith('//'):continue
  path=url.split('#')[0]
  if not path:continue
  link_count+=1
  target=root/path.lstrip('/') if path.startswith('/') else p.parent/unquote(path)
  if not target.exists():issues.append([str(p),'missing local target',url])

print(json.dumps({'files':len(files),'classes':classes,'local_links':link_count,'reference_definitions':reference_count,'vj_examples':snippets,'issues':issues},indent=2))

assert not issues, "Documentation scope or local-link failures"
```

For changed whitespace, run git diff --check. For website content changes, run
npm run build --prefix website and npm run lint --prefix website, then verify the
changed routes locally. Build success does not certify publication or release.

The [audit](../completed/vj-documentation-reconciliation-audit-2026-10-02.md)
records the 2026-10-02 cleanup. Use the [current architecture](../design/vj-current-architecture-2026-11-09.md) for product routing.
