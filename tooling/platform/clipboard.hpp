// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
#pragma once
#include <string>

// Xlib defines None as a macro. Preserve it for the including translation unit
// while protecting these declarations. Code spelling ClipboardBackend::None
// after Xlib headers must first undefine that macro.
#pragma push_macro("None")
#undef None

namespace smo {
    enum class ClipboardBackend
    {
        None = 0,
        Win32 = 1,
        Cocoa = 2,
        X11 = 3,
        OSC52 = 4,
        Stdout = 5
    };
    struct ClipboardCaps
    {
        bool copy = false;
        bool paste = false;
    };
    struct ClipboardInfo
    {
        ClipboardBackend backend = ClipboardBackend::None;
        ClipboardCaps caps{};
        const char* name = "unavailable";
    };
    struct ClipboardData
    {
        std::string text;
    };

    // UTF-8 text only, at most 64 KiB. Invalid UTF-8 and embedded NUL are rejected.
    // Empty paste means either empty text or failure, for compatibility with callers.
    // X11 ownership lasts until replaced or process exit. Large INCR transfers are
    // unsupported. Wayland requires XWayland or the explicit OSC52 fallback.
    // OSC52 is copy-only and requires SMO_CLIPBOARD_OSC52=1 and a terminal stdout;
    // success means the request was emitted (terminals do not acknowledge ownership).
    // Stdout is retained as an enum value but is never a clipboard backend.
    bool clipboard_copy(const std::string& text);
    std::string clipboard_paste();
    bool clipboard_available();
    ClipboardInfo clipboard_info();
    ClipboardCaps clipboard_caps();
    ClipboardBackend clipboard_backend();
} // namespace smo

#pragma pop_macro("None")
