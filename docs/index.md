---
layout: home
title: Secure Mesh Operation
description: Linux CLI tooling and an experimental capability-scoped mesh runtime. Source-backed developer documentation, architecture, and project status.
hero:
  name: SMO Framework
  text: A clearer path through the mesh.
  tagline: Linux CLI tooling. Capability-scoped execution. An open development map for what exists and what comes next.
  image:
    src: /mesh.svg
    alt: A mesh of connected nodes surrounding the SMO anchor
  actions:
    - theme: brand
      text: Start developing
      link: /development/setup
    - theme: alt
      text: See project status
      link: /project/status
features:
  - title: Understand the system
    details: Follow the CLI, runtime, protocol, and storage boundaries from a single architecture map.
    link: /guide/architecture
    linkText: Explore the architecture
  - title: Build on real interfaces
    details: Find C++ extension points and distinguish implemented code from declarations and design proposals.
    link: /api/
    linkText: Read the API guide
  - title: Work across two machines
    details: Share source through Git. Keep Linux runtime validation and Windows port work explicit.
    link: /development/workflow
    linkText: Follow the workflow
---

<div class="home-note">
<span class="eyebrow">PROJECT NOTEBOOK · OPEN DEVELOPMENT</span>

## Know where you stand before you build.

SMO is an early Linux CLI project. Mesh networking, contracts, cryptographic
providers, and a WebAssembly emitter exist in the source tree, with different
levels of completion. Native Windows support is a planned workstream.

The latest published release, CMake version, and development milestones currently
disagree. The [status report](./project/status.md) records the evidence instead of
presenting a single misleading version. Start there when returning to the project.

<div class="home-paths">

**New to the code?** Read [architecture](./guide/architecture.md), then [repository layout](./development/repository-layout.md).

**Resuming development?** Read [status](./project/status.md), then the [roadmap](./project/roadmap.md).

**Reviewing a dependency?** Open the [third-party register](./project/third-party.md) and its unresolved provenance items.

</div>
</div>
