# Contributing to SMO

SMO is currently a Linux CLI project with experimental mesh/runtime components.
Native Windows support is planned. Start with the [project status](docs/project/status.md)
and [developer setup](docs/development/setup.md).

## One change, one branch

```sh
git switch main
git pull --ff-only
git switch -c docs/short-description
```

Use `feat/`, `fix/`, `docs/`, or `chore/` branches. Push commits from one machine,
then fetch the branch on the other. Commit and push before handing work over;
uncommitted files, installed libraries, and build directories do not transfer.
Open a pull request into `main`. Read the CI result for the exact commit; an old
test count in a document is not a current build result.

Before a change is ready:

- Explain the user-visible problem, scope, validation, and remaining limitations.
- Update affected guides/API documentation with the implementation.
- Keep generated files, local credentials, and build output out of commits.
- Record new dependencies in `third_party/dependencies.json`, including provenance
  and license evidence. Preserve upstream notices.
- For protocol/ABI, source-layout, or platform-boundary changes, use the
  [design process](docs/design/process.md). A discussion is not acceptance.

## Checks

The existing GitHub Actions workflows own C++ build, test, sanitizer, packaging,
and benchmark checks. This repository reorganization does not establish a new
runtime baseline. Linux contributors can also use the commands in the setup guide.

For documentation (Node.js 22 or newer):

```sh
npm ci --prefix docs
npm run check --prefix docs
npm run build --prefix docs
```

On this Windows workstation, use `scripts/setup-docs.ps1` to place downloaded
tooling under `D:\LIB`. See [documentation maintenance](docs/development/documentation.md).

## Handoff

Every handoff needs: branch + commit SHA, goal, changed areas, commands/results,
known blockers, and the next concrete step. Use the [handoff template](docs/templates/handoff.md).
The [roadmap](docs/project/roadmap.md) is the active work queue; historical sprint
documents remain evidence in the archive.
