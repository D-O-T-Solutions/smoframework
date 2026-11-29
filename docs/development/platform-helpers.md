# Platform helpers: Linux and Windows

`tooling/platform` owns the clipboard and interactive line editor. These freshly
authored Apache-2.0 modules replace the retired helpers whose historical
[provenance remains unresolved](../project/helper-provenance.md). This is the
first native platform boundary; the full SMO runtime still targets Linux.

## Implemented contracts

| Module | Linux | Windows | Limits |
| --- | --- | --- | --- |
| Clipboard | Optional X11 CLIPBOARD owner and reader | Native Win32 Unicode clipboard | Valid UTF-8, no embedded NUL, at most 64 KiB; empty paste also represents failure |
| Interactive editor | POSIX TTY with scoped terminal/signal restoration | Win32 console input events and mode restoration | UTF-8 codepoint editing; no full grapheme, wide-character or bidirectional layout |
| Noninteractive input | Bounded streams | Bounded streams | At most 16 KiB per command; malformed text/control input is rejected |
| History | Same-directory atomic replacement, mode 0600 | Same-directory replacement with Win32 file APIs | At most 1,000 entries, 8 MiB file limit; errors returned to the caller |

The editor implements insertion/deletion, cursor movement, command-name
completion, history navigation, cancellation and EOF. It does not implement the
GNU Readline API. CLI command execution remains in `cmd/smo-cli`; the editor does
not execute commands. A missing home directory skips CLI history persistence.

Clipboard availability describes backend capability, not a guarantee that another
application will release the clipboard immediately. Failed/unsupported operations
return failure; ordinary stdout is not advertised as a clipboard.

### Clipboard environments

- Windows uses a valid owner window and transfers allocated Unicode text to the
  operating system on successful `SetClipboardData`.
- Linux uses installed Xlib headers when available, then loads `libX11.so.6`
  dynamically. There is no mandatory link-time X11 dependency. Ownership lasts
  while this process lives and owns the selection; INCR receives are unsupported.
- Native Wayland and Cocoa backends are deferred. Wayland sessions need XWayland
  for the X11 path. A headless session has no native clipboard.
- `SMO_CLIPBOARD_OSC52=1` explicitly enables a terminal copy-only fallback where
  no native backend is available. A successful return means the request was
  emitted; terminals do not acknowledge ownership. Paste is never advertised.
- Xlib requires thread initialization before other Xlib use in the process and
  retains its usual fatal behavior if the display connection dies. The current
  SMO consumers have no other Xlib callers; embedding applications must review
  that process-wide integration constraint.

System APIs and system Xlib retain their own terms. No Xlib implementation or
headers are vendored; record exact system-package evidence for release builds.

## Build and verify the boundary separately

This build does not configure or download the Linux runtime's dependencies.
On this Windows workstation, use the existing compiler and keep output on D:

```powershell
$helperCompiler = (Get-Command clang++).Source
cmake -S tooling/platform -B D:/LIB/smoframework/helper-build -G Ninja `
  "-DCMAKE_CXX_COMPILER=$helperCompiler" -DCMAKE_BUILD_TYPE=Release
cmake --build D:/LIB/smoframework/helper-build --parallel 4
ctest --test-dir D:/LIB/smoframework/helper-build --output-on-failure
```

On Linux with GCC or Clang:

```sh
cmake -S tooling/platform -B out/helpers -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug -DSMO_HELPERS_SANITIZERS=ON
cmake --build out/helpers --parallel 4
ctest --test-dir out/helpers --output-on-failure
```

`SMO_HELPERS_WITH_X11=OFF` verifies the build without X11. For native X11 builds,
install the system Xlib development headers before configuring.

Default clipboard tests validate conversion, size limits, backend selection and
OSC52 encoding without touching the user's clipboard. Default editor tests also
exercise a separate POSIX PTY or a new hidden Windows console, including history,
completion, cancellation/EOF and restoration. They do not inject into the user's
active console.

The [Platform Helpers workflow](https://github.com/diofteso/smoframework/actions/workflows/platform-helpers.yml)
builds with GCC 11, Clang 14 and MSVC. Linux jobs exercise ASan/UBSan, Xvfb native
clipboard transfers between processes, and the no-X11 build. Windows uses a
disposable hosted runner for native clipboard tests. Run `smo_test_clipboard
--native` only in such a disposable session: it replaces that session's clipboard.

## Verification status

At [`87efa67`](https://github.com/diofteso/smoframework/actions/runs/46285743907),
all three jobs pass: GCC 11 and Clang 14 on Linux, and MSVC on Windows. This includes
the isolated terminal/console tests, native cross-process clipboard checks,
Linux ASan/UBSan and no-X11 builds. Regressions cover maximum-length LF/CRLF/EOF
history entries and adding history text that aliases an entry being evicted.

The local LLVM-MinGW build and both default test executables also pass on Windows,
including hidden console tests. Full Linux runtime/package integration is tracked
in [CI findings](../project/ci-status.md). A successful helper run establishes this
boundary's tested behavior, not a native Windows runtime or complete mesh integration.
