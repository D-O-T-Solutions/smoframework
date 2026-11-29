<div align="center">
  <a href="https://diofteso.github.io/smoframework/">
    <img src="docs/public/logo.svg" width="104" alt="Secure Mesh Operation anchor logo">
  </a>
  <h1>Secure Mesh Operation</h1>
  <p><strong>Linux CLI tooling for capability-scoped mesh operations.</strong></p>
  <p>A C++20 codebase for exploring contracts, distributed execution, and mesh networking.</p>
</div>

<p align="center">
  <a href="https://github.com/sponsors/dotlinux26"><img src="https://img.shields.io/badge/GitHub-Sponsor-ea4aaa?style=for-the-badge&logo=githubsponsors&logoColor=white" alt="Sponsor dotlinux26 on GitHub"></a>
  <a href="https://ko-fi.com/dotlinux26"><img src="https://img.shields.io/badge/Ko--fi-Support%20SMO-ff5e5b?style=for-the-badge&logo=kofi&logoColor=white" alt="Support SMO on Ko-fi"></a>
  <a href="https://diofteso.github.io/smoframework/project/support.html"><img src="https://img.shields.io/badge/Support-Donate-4f46e5?style=for-the-badge" alt="All donation and support options"></a>
</p>

<p align="center">
  <a href="https://github.com/diofteso/smoframework/actions/workflows/ci.yml"><img src="https://github.com/diofteso/smoframework/actions/workflows/ci.yml/badge.svg?branch=main" alt="Runtime CI"></a>
  <a href="https://github.com/diofteso/smoframework/actions/workflows/docs.yml"><img src="https://github.com/diofteso/smoframework/actions/workflows/docs.yml/badge.svg?branch=main" alt="Documentation CI"></a>
  <a href="https://github.com/diofteso/smoframework/releases"><img src="https://img.shields.io/badge/release-none%20usable-orange" alt="No usable published release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-Apache--2.0-4f46e5" alt="Project license: Apache-2.0"></a>
  <a href="docs/development/setup.md"><img src="https://img.shields.io/badge/runtime-Linux-334155?logo=linux&logoColor=white" alt="Current runtime target: Linux"></a>
</p>

<p align="center">
  <a href="#getting-started">Getting started</a> ·
  <a href="https://diofteso.github.io/smoframework/">Documentation</a> ·
  <a href="docs/api/index.md">API guide</a> ·
  <a href="docs/project/status.md">Project status</a> ·
  <a href="docs/project/roadmap.md">Roadmap</a> ·
  <a href="#contributing">Contributing</a> ·
  <a href="docs/project/support.md">Donate</a>
</p>

<p align="center">
  <a href="https://github.com/diofteso/smoframework/issues/new/choose">Report a bug</a> ·
  <a href="https://github.com/diofteso/smoframework/discussions">Discussions</a> ·
  <a href="SECURITY.md">Security policy</a> ·
  <a href="https://github.com/diofteso/smoframework/security/advisories/new">Report a vulnerability privately</a>
</p>

## Overview

Developed by [DiOfTeSo](https://github.com/diofteso)
(Distributed Offensive Technology Solutions), maintained by
[@dotlinux26](https://github.com/dotlinux26).

**Secure Mesh Operation (SMO)** brings together command-line applications, a
contract runtime, network/session protocols, cryptographic providers, and
SQLite-backed storage in a C++20 project.

The current runtime targets **Linux**. Development can take place on Windows or
Linux, with source shared through Git and runtime checks handled by the existing
CI/CD. Native Windows support is a planned engineering workstream.

The first isolated [platform helpers](docs/development/platform-helpers.md)
provide a native Linux/Windows line editor and clipboard boundary with dedicated
component CI. This does not yet port the complete runtime to Windows.

> [!IMPORTANT]
> **Unreleased development.** Historical release [v0.0.2](https://github.com/diofteso/smoframework/releases/tag/v0.0.2)
> is unusable and withdrawn from recommended use. Required Linux CI is recovered;
> this does not make the unfinished runtime or client SDK release-ready. Current
> work is `main / Unreleased`, targeting **v0.1.0-alpha.1** after the
> [roadmap gates](docs/project/roadmap.md). See [project status](docs/project/status.md)
> for remaining gaps; the inherited CMake `0.0.5` is not a published replacement.

## Explore the codebase

| Area | What lives here | Entry points |
| --- | --- | --- |
| Command-line tools | CLI, node daemon, administration and debugging tools | [`cmd/`](cmd/) |
| Execution and contracts | Runtime kernel, plans, lifecycle and native contracts | [`core/runtime/`](core/runtime/), [`contract/`](contract/) |
| Mesh communication | Packets, sessions, transport and network services | [`protocol/`](protocol/), [`core/network/`](core/network/) |
| Identity and providers | Identity, capabilities and cryptographic suite implementations | [`core/identity/`](core/identity/), [`providers/`](providers/) |
| Storage and compiler | Domain stores, intent/SMIR compilation and WASM emitter work | [`storage/`](storage/), [`compiler/`](compiler/) |

See the [architecture map](docs/guide/architecture.md) for how these areas connect,
and the [API guide](docs/api/index.md) for implemented interfaces and SDK gaps.

## Getting started

### Get the source

```sh
git clone https://github.com/diofteso/smoframework.git
cd smoframework
```

### Linux runtime development

The build requires **CMake 3.20+**, a **C++20** toolchain, a C compiler/assembler,
Git, and **OpenSSL 3** development headers. CMake fetches additional dependencies.

```sh
cmake -S . -B out/linux-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DWITH_PQC=ON
cmake --build out/linux-release --parallel
ctest --test-dir out/linux-release --output-on-failure
```

These commands describe the existing build path; current failures and dependency
configuration gaps are tracked in [project status](docs/project/status.md).
Use [Actions](https://github.com/diofteso/smoframework/actions) for the
result on your exact commit. Full prerequisites are in the [setup guide](docs/development/setup.md).

### Documentation development

With **Node.js 22+**:

```sh
npm ci --prefix docs
npm run check --prefix docs
npm run dev --prefix docs
```

On this Windows workstation, install the docs toolchain under `D:\LIB` first:

```powershell
.\scripts\setup-docs.ps1 -LibraryRoot D:\LIB
npm.cmd run dev --prefix docs
```

The site uses VitePress, local search, light mode by default, and locally bundled
Lucide navigation icons. It builds to static files for GitHub Pages.

## Development roadmap

| Stage | Outcome |
| --- | --- |
| Repository foundation | Clear documentation, dependency/license evidence and handoff workflow |
| Linux baseline | Reproducible build and test results, coherent feature flags and version metadata |
| Platform boundaries | Isolated OS interfaces for networking, processes, files and terminal behavior |
| Native Windows | Dedicated build/test CI, working CLI and Linux/Windows interoperability checks |
| Developer SDK | Selected public APIs, compiled examples, package exports and release evidence |

The [delivery roadmap](docs/project/roadmap.md) defines concrete tasks and exit
criteria for each stage. Native Windows is planned; it is not a current runtime target.

## Documentation and support

| Resource | Purpose |
| --- | --- |
| [Documentation website](https://diofteso.github.io/smoframework/) | Searchable developer guides and project reference |
| [Status report](docs/project/status.md) | Audited baseline, component maturity and known gaps |
| [History and milestones](docs/project/timeline.md) | Reconstructed commit/tag timeline and the incomplete WASM handoff |
| [Changelog](CHANGELOG.md) | Published releases and unreleased work |
| [Versioning policy](docs/project/versioning.md) | How tested commits become future releases |
| [Developer setup](docs/development/setup.md) | Prerequisites and Windows/Linux workflows |
| [API guide](docs/api/index.md) | Runtime/contract interfaces and experimental SDK surfaces |
| [Repository layout](docs/development/repository-layout.md) | Where source, docs, tests and generated output belong |
| [RFC process](docs/design/process.md) | How proposals become reviewed decisions |
| [Historical archive](docs/history/index.md) | Earlier discussions, sprint plans and architecture reports |

Report reproducible bugs or propose focused improvements through
[GitHub Issues](https://github.com/diofteso/smoframework/issues).
Include your commit SHA, platform/toolchain, reproduction steps and relevant CI output.

## Contributing

Read [CONTRIBUTING.md](CONTRIBUTING.md) and choose a task from the
[roadmap](docs/project/roadmap.md). The maintainer works directly on `main`;
external contributors can open a focused pull request.
Update affected docs with the implementation and record what was verified.

For work across two machines, follow the [Git workflow](docs/development/workflow.md)
and use the [handoff template](docs/templates/handoff.md). Source and decisions
travel through Git; libraries, credentials and build caches stay local.

## Support development

If SMO is useful to you, support **Nguyen Duc Canh (@dotlinux26)** through
[GitHub Sponsors](https://github.com/sponsors/dotlinux26),
[Ko-fi](https://ko-fi.com/dotlinux26).
See the [support guide](docs/project/support.md) for direct-support contact details and other ways to help.

## License

SMO project code is licensed under [Apache-2.0](LICENSE).
Third-party components retain their own terms. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md),
the [dependency register](third_party/dependencies.json), and
[open provenance items](docs/project/third-party.md).

Copyright (c) 2026 Nguyen Duc Canh / Distributed Offensive Technology Solutions.
