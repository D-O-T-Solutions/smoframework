<p align="center">
  <img src="docs/public/logo.svg" width="112" alt="SMO anchor logo">
</p>

# SMO Framework

**Secure Mesh Operation** — a Linux CLI project exploring capability-scoped
operations and distributed execution in mesh environments.

[Developer documentation](docs/index.md) · [Project status](docs/project/status.md) ·
[Roadmap](docs/project/roadmap.md) · [API guide](docs/api/index.md) ·
[Third-party review](docs/project/third-party.md)

## Start here

SMO contains CLI applications, C++ runtime/protocol libraries, cryptographic
providers, storage and compiler work. These components have different levels of
completion. **Native Windows is not supported yet**; it is a planned workstream.
Windows can already be used for source/docs development and platform-port work.

The published release (`v0.0.2`), CMake version (`0.0.5`) and latest development
commit (`v0.0.8-W4` in its message) are not aligned. Baseline CI is failing. Read
the [source-backed status report](docs/project/status.md) before resuming work;
historical test counts and RFC “frozen” labels are not current validation.

| Need | Start with |
| --- | --- |
| Understand the system | [Architecture](docs/guide/architecture.md) and [repository layout](docs/development/repository-layout.md) |
| Set up development | [Linux/Windows setup](docs/development/setup.md) |
| Work across two machines | [Git and handoff workflow](docs/development/workflow.md) |
| Find interfaces and gaps | [API maturity guide](docs/api/index.md) |
| Pick the next task | [Delivery roadmap](docs/project/roadmap.md) |
| Review a design | [RFC process](docs/design/process.md) and [RFC register](docs/design/rfcs.md) |
| Investigate older work | [Historical archive](docs/history/index.md) |

## Development

Existing GitHub Actions workflows provide runtime build/test/CD checks. The next
runtime milestone is recovering a reproducible Linux baseline, followed by
platform boundaries and native Windows CI. See [Contributing](CONTRIBUTING.md).

Documentation uses Node.js 22+ and VitePress:

```sh
npm ci --prefix docs
npm run check --prefix docs
npm run build --prefix docs
```

On this Windows workstation, run `scripts/setup-docs.ps1 -LibraryRoot D:\LIB`
first to keep new tooling and caches on drive D. The [Pages workflow](.github/workflows/docs.yml)
builds documentation on Windows and Linux, then publishes pushes to `main` to
GitHub Pages. See the [publishing guide](docs/development/documentation.md).

## License and dependencies

SMO's project license is [Apache-2.0](LICENSE). Third-party components retain their
own terms; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), the
[dependency register](third_party/dependencies.json), and
[unresolved provenance items](docs/project/third-party.md).

Copyright (c) 2026 Nguyen Duc Canh / Distributed Offensive Technology Solutions.
