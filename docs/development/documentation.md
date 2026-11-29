# Maintaining the documentation

## Where a document belongs

| Kind | Home | Required evidence |
| --- | --- | --- |
| How to use or develop SMO now | `docs/guide`, `docs/development`, `docs/api` | Current source paths and executable commands where possible |
| Current progress and next work | `docs/project` | Baseline SHA, date and CI links; explicit limitations |
| Unresolved conformance/provenance gap | `docs/project/quality-audit.md` | Stable gap ID, source evidence, disposition and closure condition |
| Release history and next release | Root `CHANGELOG.md`, `docs/project/versioning.md` | Tested SHA/tag and release evidence; untagged work stays Unreleased |
| New design proposal | `RFC/` | Unique ID and review state; use the RFC template |
| Accepted engineering decision | `docs/decisions` | Context, decision, consequences and follow-up |
| Historical research/sprint notes | `docs/archive` | Original content retained, migration inventory, archive status |

Historical documents describe what was intended or observed at the time. They do
not silently override current guides or prove an implementation is complete.
When code and a design disagree, record the gap and resolve it explicitly.
Use the [audit workflow](../project/quality-audit.md) to connect the requirement,
decision, source/build target, behavior tests, exact CI commit and current guide.
Keep detailed unresolved findings in its gap register; status and roadmap link
to that record rather than maintaining competing copies of the finding.

## Site commands

From the repository root, install with `scripts/setup-docs.ps1` on this Windows
workstation or `npm ci --prefix docs` on Linux. Then:

```sh
npm run check --prefix docs
npm run dev --prefix docs
npm run build --prefix docs
npm run preview --prefix docs
```

The site uses VitePress, a pinned lockfile, built-in local search, a custom theme,
and the `/smoframework/` base path. New visitors start in light mode; the theme
toggle preserves an explicit user choice. It has no runtime backend. The
[document library](../library/) discovers every repository Markdown file during
each build, including module READMEs, RFCs and the historical archive. Imported
documents have sanitized readers, source links and explicit historical/design
labels. Local search indexes their contents; the catalog and sidebar group them
into collapsible categories. Generated readers are ignored by Git.
The source-backed API register is curated; generated Doxygen is a later task once
supported public interfaces have been selected.

## Publishing

`.github/workflows/docs.yml` checks/builds docs on Ubuntu and Windows for pull
requests. Every push to `main` rebuilds the inventory and publishes the Linux build through the official GitHub
Pages Actions. Pull requests never publish or receive Pages write permission.

The repository's Pages source must be **GitHub Actions**. The expected project URL
is `https://d-o-t-solutions.github.io/smoframework/`; it becomes live only after a
successful deployment. See [VitePress deployment](https://vitepress.dev/guide/deploy)
and [GitHub custom Pages workflows](https://docs.github.com/en/pages/getting-started-with-github-pages/using-custom-workflows-with-github-pages).

## Review rules

Keep current pages concise and navigable. Do not copy old test counts into badges.
API examples must name their maturity and source; do not invent a working SDK
around declaration-only classes. Record unresolved dependency provenance instead
of guessing licenses. Update the status date/SHA when a new runtime audit is made.
