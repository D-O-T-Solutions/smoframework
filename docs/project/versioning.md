# Version and release policy

## Current baseline

Current development: **main / Unreleased**, targeting **v0.1.0-alpha.1**.
There is **no usable published release**. Historical **v0.0.2** is marked
unusable/withdrawn as of 2026-11-29 at the maintainer's request. Its tag and commit
remain intact; the GitHub entry is flagged as a prerelease to remove it from
stable/latest selection, not to retroactively claim a new release.
The `v0.0.8-W4` commit label is a worklog marker, not a release. Root CMake's
`0.0.5` is legacy build metadata pending reconciliation with a tested baseline.
See the [timeline](./timeline.md) and root `CHANGELOG.md`.

## Next planned milestone: v0.1.0-alpha.1

This is an accepted target, not a created tag or available package. It covers the
recovered Linux baseline and a reproducible authenticated two-node workflow from
invitation through one permitted operation and its audit result. Native Windows
support is not part of this first alpha's support claim.

Before publishing, align CMake/CLI/package/image versions, validate the exact
commit, resolve redistribution blockers and complete the release checklist below.
Until that work is done, use a commit SHA when identifying a development build;
the legacy CMake `0.0.5` does not establish a released version.

## Rules from this point forward

- Develop on `main` using focused commits, with one machine publishing a work chunk
  at a time. Record meaningful changes under `Unreleased` in `CHANGELOG.md`.
- Keep release numbers separate from sprint/task names. Use task IDs such as
  `WASM-01` or `PORT-01` for work in progress.
- Use semantic release tags `vMAJOR.MINOR.PATCH`; explicit prereleases use labels
  such as `v0.1.0-rc.1`. A pre-1.0 API remains subject to the documented compatibility policy.
- Create annotated tags only for a selected, tested commit. Preserve existing tags;
  do not move them or invent retrospective releases for untagged milestones.
- CMake `PROJECT_VERSION` remains the existing build-version authority. Before a
  release, derive or align CLI, CPack/RPM and image metadata with it instead of
  keeping independent version literals. This alignment is part of baseline recovery.

## Release checklist

1. Select the scope and next version after Linux baseline recovery. This repository
   cleanup does not choose or publish a new runtime release.
2. Update build/CLI/package metadata and move the relevant `Unreleased` entries into
   a dated changelog section. List remaining compatibility/platform limitations.
3. Verify build, CTest, sanitizer/security checks, required lint and the source/binary
   package paths for the exact commit. Include PQC ON/OFF and the intended platforms.
4. Verify dependency provenance and required notices for those artifacts.
5. Create an annotated tag on the validated SHA and publish release notes/artifacts
   with links to its CI evidence. Check that tag-triggered package jobs use that
   same version rather than an old hardcoded image tag.
6. Open the next `Unreleased` section on `main`.

Documentation-only changes deploy the site; they do not need a runtime release tag.
New version policy does not turn old completion statements into fresh validation.
