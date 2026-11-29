# Dependency maintenance

The machine-readable register is [dependencies.json](dependencies.json).
[THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) and
[license copies](licenses/) preserve attribution evidence. The current review and
unresolved provenance items are in [the developer docs](../docs/project/third-party.md).

## Adding or updating a dependency

1. Record upstream URL, immutable version/ref where available, delivery mode,
   build declarations, scope and license evidence in the register.
2. Compare vendored files with the exact upstream release. Record SHA-256 digests
   (this register normalizes CRLF to LF for text comparisons). Mark local changes.
3. Keep upstream headers, licenses and applicable NOTICE files intact. A top-level
   license may not cover every bundled algorithm or subcomponent.
4. Update CMake/npm declarations and notices together. Use a fresh, ignored build
   directory and the existing CI to verify both enabled/disabled feature paths.
5. Review license and provenance gaps before redistributing a release. Never guess
   a license from a directory name or apply SMO's Apache license to external code.

Do not upgrade cryptographic dependencies as an incidental cleanup. Changes need
their own compatibility/security review and tests. The duplicated liboqs declarations
are currently recorded as a baseline defect, not silently changed here.

`clipboard/` and `readline/` need provenance review. The latter is a small
readline-compatible implementation; its name alone does not establish that it is
GNU Readline or establish GPL applicability. Preserve that uncertainty until its
origin is confirmed.
