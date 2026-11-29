# Working across Windows and Linux

Share **source and decisions through Git**. Each machine keeps its own toolchain,
libraries, caches, secrets and output directories.

The organization is **DiOfTeSo** (`diofteso`), short for Distributed Offensive
Technology Solutions. Existing checkouts on either machine can update their
remote after the organization rename:

```sh
git remote set-url origin https://github.com/diofteso/smoframework.git
git remote -v
```

## Start work

```sh
git status
git fetch origin
git switch main
git pull --ff-only
```

The maintainer works directly on `main`. Check for local changes before pulling.
Commit useful work before switching machines. Only one machine should push a work
chunk at a time. If `pull --ff-only` cannot proceed, inspect the diverged changes
and resolve them deliberately; do not force-push over the other machine's work.

## Handoff

Commit and push before changing machines. Include the commit SHA, CI link, what
works, what is unverified and the next concrete task using the
[handoff template](../templates/handoff.md). A branch identifies a stream of work;
the SHA identifies the exact source that was checked.

Coordinate before editing the same files on both machines. Avoid simultaneous
independent pushes to `main`. If a merge conflicts, inspect both changes and rerun
relevant checks before publishing the combined result. External contributors may
still submit pull requests.

## Verification responsibilities

For new behavior or a substantial repair, identify the requirement/RFC section
and any [audit gap](../project/quality-audit.md), then link implementation, behavior
checks and current usage documentation in the same handoff. A green build alone
does not establish that a requirement is implemented. Close a gap only with the
evidence and disposition required by the audit workflow.

- **Linux runtime changes:** existing CI build/test/security jobs, plus targeted
  integration checks for changed behavior.
- **Docs/repository changes:** structural checks and a production site build on
  Linux and Windows. Visual checks for navigation, search, mobile and theme.
- **Windows port:** add dedicated native CI gates as each platform seam becomes
  executable. A green docs job does not establish Windows runtime support.

## Local data

Use `D:\LIB` for newly downloaded dependencies/cache on this Windows machine.
Keep OS/compiler-specific build output in separate ignored directories. Do not
copy `CMakeCache.txt` or an installed dependency tree between Windows and Linux.
`.gitattributes` defines text line endings so cross-OS edits remain reviewable.
