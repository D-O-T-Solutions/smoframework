# Contributing to SMO

SMO is currently a Linux CLI project with experimental mesh/runtime components.
Native Windows support is planned. Start with the [project status](docs/project/status.md)
and [developer setup](docs/development/setup.md).

Use the [issue forms](https://github.com/D-O-T-Solutions/smoframework/issues/new/choose)
for non-security bugs/features and [Discussions](https://github.com/D-O-T-Solutions/smoframework/discussions)
for questions or open-ended ideas. Security reports must use
[GitHub private reporting](https://github.com/D-O-T-Solutions/smoframework/security/advisories/new)
only; see [SECURITY.md](SECURITY.md). No security-response SLA is promised.

## Work on main

```sh
git status
git switch main
git pull --ff-only
```

The maintainer's current workflow is direct development on `main`. Make focused
commits and push each finished chunk before handing work to the other machine.
Only one machine should publish changes at a time. Pull before starting the next
chunk; do not force-push over remote work. External contributions can still use
pull requests. Uncommitted files, libraries and build directories do not transfer.
Read CI for the exact commit; an old test count is not a current build result.

Before a change is ready:

- Explain the user-visible problem, scope, validation, and remaining limitations.
- Update affected guides/API documentation with the implementation.
- Link the requirement/RFC section and any [audit gap](docs/project/quality-audit.md)
  to the implementation, relevant behavior checks and current guide. Record a
  reasoned design change or deferral when the intended contract changes.
- Keep generated files, local credentials, and build output out of commits.
- Record new dependencies in `third_party/dependencies.json`, including provenance
  and license evidence. Preserve upstream notices.
- For protocol/ABI, source-layout, or platform-boundary changes, use the
  [design process](docs/design/process.md). A discussion is not acceptance.

## Checks

The existing GitHub Actions workflows own C++ build, test, sanitizer, packaging,
and benchmark checks. See the [pinned CI evidence](docs/project/ci-status.md) for
the recovered Linux baseline and separate integration/performance gaps. Linux
contributors can also use the commands in the setup guide.

For documentation (Node.js 22 or newer):

```sh
npm ci --prefix docs
npm run check --prefix docs
npm run build --prefix docs
```

On this Windows workstation, use `scripts/setup-docs.ps1` to place downloaded
tooling under `D:\LIB`. See [documentation maintenance](docs/development/documentation.md).

## Handoff

Every handoff needs: `main` + commit SHA, goal, changed areas, commands/results,
known blockers, and the next concrete step. Use the [handoff template](docs/templates/handoff.md).
The [roadmap](docs/project/roadmap.md) is the active work queue; historical sprint
documents remain evidence in the archive.
