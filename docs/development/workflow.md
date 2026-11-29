# Working across Windows and Linux

Share **source and decisions through Git**. Each machine keeps its own toolchain,
libraries, caches, secrets and output directories.

## Start work

```sh
git status
git fetch origin
git switch main
git pull --ff-only
git switch -c chore/describe-one-task
```

If the other machine already created the branch:

```sh
git fetch origin
git switch --track origin/chore/describe-one-task
```

If it already exists locally, switch to it and use `git pull --ff-only` after
checking for local changes. Do not force-push over the other machine's work.

## Handoff

Commit and push before changing machines. Include the commit SHA, CI link, what
works, what is unverified and the next concrete task using the
[handoff template](../templates/handoff.md). A branch identifies a stream of work;
the SHA identifies the exact source that was checked.

Use separate branches for concurrent tasks. Coordinate before editing the same
files on both machines. If a merge conflicts, inspect both changes and rerun the
relevant checks rather than replacing one machine's work wholesale.

## Verification responsibilities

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
