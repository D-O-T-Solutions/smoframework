# Clipboard and readline helper provenance trace

Reviewed **2026-11-29**, source snapshot `8566d61`. This records a bounded
repository/history and Internet search for LIC-02. At that snapshot both helpers
existed and were built into CLI/tooling paths. Their implementation presence and
their provenance/licensing evidence are separate questions.

## Current disposition

The maintainer chose to remove both old helpers after this search. Their six
files and build references are removed from the current tree. Freshly authored
project-owned replacements live in `tooling/platform`, with Apache-2.0 headers,
Linux/Windows behavior checks and [documented contracts](../development/platform-helpers.md).
They were authored from consumer requirements and OS APIs without reading or
copying the retired implementations; this is not a formal clean-room certification.

The hashes and introduction references below describe retired historical blobs,
not current source files. Their historical origin remains unresolved; Git history
and the dependency register's `retiredDependencies` retain that fact. Native
[replacement CI at `87efa67`](https://github.com/diofteso/smoframework/actions/runs/46285743907)
passes on Linux GCC/Clang and Windows MSVC. Linux runtime/package integration also
passes at `6ef8284`, including Fedora 39/40 installed CLI checks. LIC-02 is closed
by replacement for current distribution; see the [gap register](./quality-audit.md).

## Confirmed repository history

| Helper | Introduction | What the commit establishes |
| --- | --- | --- |
| Clipboard source/header/CMake | [`15df01d`](https://github.com/diofteso/smoframework/commit/15df01de759dabdc1a61c4c7e6b7fd7457eb77d0), 2026-07-17 01:37:28 +07 | A clipboard provider with native/fallback backends was added; its MIT SPDX line was already present |
| Readline-compatible source/two headers | [`afda82d`](https://github.com/diofteso/smoframework/commit/afda82dd5c1f08b7b2ba76a35c2a961c90f54537), 2026-07-16 22:47:49 +07 | A minimal readline stub was added to avoid requiring system readline headers |

All six inspected current Git blobs match their introduction blobs. The commits
record the maintainer as Git author/committer; that does not independently
establish original authorship, an external upstream or copyright ownership.

Useful design references were recovered in `RFC/0032-context-cli.md:549–558` and
`docs/archive/specification/SPEC.md:1201,2723,2731`. They describe the provider/stub
and its intended role, but do not identify an external source citation.

## Internet/code-search scope

Exact/distinctive searches included `X11Procs`, `SMO_CLIPBOARD_PROP`, combined
`ClipboardBackend`/`OSC52`, and readline stub declarations involving
`rl_line_buffer[1024]` and signal/completion helpers. Public web search and
authenticated GitHub code search did not identify the origin in this bounded pass.

Actual candidate implementations were inspected, not just search titles:

| Candidate | Pinned source inspected | Comparison result |
| --- | --- | --- |
| dacap/clip | [X11](https://github.com/dacap/clip/blob/964847c26261f00c5e5bf9ceab622347b75cf85d/clip_x11.cpp), [Win32](https://github.com/dacap/clip/blob/964847c26261f00c5e5bf9ceab622347b75cf85d/clip_win.cpp), `964847c`, before SMO introduction | No whole-file match or local distinctive identifiers; that X11 implementation uses XCB rather than the local manual Xlib/dlopen wrapper |
| jtanx/libclipboard | [X11 source](https://github.com/jtanx/libclipboard/blob/3d2cb08d90a18a9e5010ee0a27c83aa4b4f877a7/src/clipboard_x11.c), `3d2cb08` | No whole-file/distinctive-identifier match; generic platform/API overlap is insufficient |
| antirez/linenoise | [Source](https://github.com/antirez/linenoise/blob/a473823d74b93eab2ba83480df16ed37617493f2/linenoise.c), `a473823` | No whole-file match; shared standard I/O/EOF handling does not establish origin |
| NetBSD libedit | `lib/libedit/readline.c`, Git blob `bc13c82f9840c06912506c167fa12889b0f19c33`; [upstream location](https://github.com/NetBSD/src/tree/trunk/lib/libedit) | No whole-file match; the local fixed-buffer definition was absent |

GNU readline/libedit documentation also shares API names. API compatibility alone
does not identify copied implementation or justify assigning that project's license
to these files. Candidate licenses are not adopted as the local helpers' licenses.

Historical Markdown/text snapshots at `afda82d`, `15df01d` and `ac67a0b` were
searched, including URLs near helper mentions and candidate project names in
changes. No external attribution citation was recovered in that scope. This
does not prove that no citation ever existed in another file, machine, chat or
unindexed source, nor that the implementation is original.

## File identity for follow-up

SHA-256 values below normalize CRLF to LF:

| File | SHA-256 |
| --- | --- |
| `third_party/clipboard/clipboard.cpp` | `02df62e1f56a638369ceb7f7460fabf6db0e3610908662c2ce62227faaf770d9` |
| `third_party/clipboard/clipboard.hpp` | `1a6efd04695963db015be967bedd1faa76ea7524bfc7d3b67b5c8f7634d56186` |
| `third_party/clipboard/CMakeLists.txt` | `6a6d74cc4d939ac485bfd83902291ece864757e3042ec1e53daed747e55d39ad` |
| `third_party/readline/readline.cpp` | `9830c037b3e99f84bcf2d23610c21083677bf9c9ecaa7193c131ad6aff20f235` |
| `third_party/readline/readline/readline.h` | `366c0d7c3a9fea925c646daa6e2241f3980649ec1b3a2f7604d4b385b0f3ef65` |
| `third_party/readline/readline/history.h` | `6a847e719bc6f262ea6cf461a18264c6b92e2f4175c396b99499f375b8f5dcbd` |

## Functional scope observed

The clipboard implementation contains native/fallback backend code; this trace
did not exercise desktop copy/paste on every platform. Windows-specific helper
branches do not establish native Windows runtime support for SMO.

The readline-compatible implementation reads a line and provides a small
compatibility surface. `add_history`, `read_history`, `write_history`, key binding
and several redisplay/signal functions are stubs/no-ops. Its presence in a CLI
build is not evidence of full history, line-editing or completion behavior.
Keep usage documentation scoped accordingly until real behavior is tested.

## Disposition

**LIC-02 remains open.** The MIT identifier in clipboard source is preserved;
no new holder, upstream version or grant is invented. No code/license relabeling
was performed during the trace.

Further local records may recover the source citation. If they do not, choose a
controlled disposition: specify and implement a reviewed replacement, adopt a
pinned upstream implementation with verified terms, or defer the dependent
feature from distribution. A replacement is not described as clean-room work
unless that procedure was actually followed.
