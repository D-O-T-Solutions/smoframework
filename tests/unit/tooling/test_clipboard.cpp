// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
// Exercise the same include order as a caller that has already included Xlib.
#define None 0L
#include "tooling/platform/clipboard.hpp"
#if !defined(None)
#error "clipboard.hpp must preserve an existing Xlib None macro"
#endif
static_assert(None == 0L, "clipboard.hpp must restore the original None macro");
#undef None
#include "tooling/platform/clipboard_detail.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>
#include <vector>
#if defined(_WIN32)
#include <process.h>
#elif defined(__linux__)
#include <cerrno>
#include <csignal>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
    int failures = 0;
    void check(bool condition, const char* description)
    {
        if (!condition)
        {
            std::cerr << "FAIL: " << description << '\n';
            ++failures;
        }
    }
    const std::string first = "native clipboard: caf\xc3\xa9 \xe4\xb8\xad \xf0\x9f\x98\x80\nline 2";
    const std::string second = "independent owner: \xe2\x9c\x93";

    void deterministic_tests()
    {
        using namespace smo;
        using namespace smo::clipboard_detail;
        static_assert(static_cast<int>(ClipboardBackend::None) == 0);
        static_assert(static_cast<int>(ClipboardBackend::Win32) == 1);
        static_assert(static_cast<int>(ClipboardBackend::Cocoa) == 2);
        static_assert(static_cast<int>(ClipboardBackend::X11) == 3);
        static_assert(static_cast<int>(ClipboardBackend::OSC52) == 4);
        static_assert(static_cast<int>(ClipboardBackend::Stdout) == 5);
        const std::vector<std::string> valid = {"",
                                                "ASCII\n\r\t",
                                                "\x7f",
                                                "\xc2\x80",
                                                "\xdf\xbf",
                                                "\xe0\xa0\x80",
                                                "\xed\x9f\xbf",
                                                "\xee\x80\x80",
                                                "\xef\xbf\xbf",
                                                "\xf0\x90\x80\x80",
                                                "\xf4\x8f\xbf\xbf",
                                                first};
        for (const auto& text : valid)
        {
            std::u16string units;
            std::string result;
            check(utf8_to_utf16(text, units), "valid UTF-8 decodes");
            check(utf16_to_utf8(units, result) && result == text, "Unicode round trip preserves bytes");
        }
        const std::vector<std::string> invalid = {std::string("a\0b", 3),
                                                  "\x80",
                                                  "\xbf",
                                                  "\xc0\xaf",
                                                  "\xc1\xbf",
                                                  "\xc2",
                                                  "\xe0\x80\xaf",
                                                  "\xed\xa0\x80",
                                                  "\xf0\x80\x80\xaf",
                                                  "\xf4\x90\x80\x80",
                                                  "\xf5\x80\x80\x80",
                                                  "\xff",
                                                  "\xe2\x82",
                                                  "\xe2x\xac"};
        for (const auto& text : invalid)
        {
            std::u16string result = u"stale";
            check(!utf8_to_utf16(text, result) && result.empty(), "invalid UTF-8 rejects and clears output");
            check(!valid_text(text), "validation rejects malformed text");
        }
        for (const auto& units : std::vector<std::u16string>{std::u16string(1, 0),
                                                             std::u16string(1, 0xd800),
                                                             std::u16string(1, 0xdc00),
                                                             {0xd800, u'a'},
                                                             {0xdc00, 0xd800}})
        {
            std::string result = "stale";
            check(!utf16_to_utf8(units, result) && result.empty(), "invalid UTF-16 rejects and clears output");
        }
        check(valid_text(std::string(max_text_bytes, 'a')), "exact UTF-8 size limit accepted");
        check(!valid_text(std::string(max_text_bytes + 1, 'a')), "oversize UTF-8 rejected");
        std::string result;
        check(!utf16_to_utf8(std::u16string(max_text_bytes / 2, 0x800), result),
              "UTF-16 conversion enforces encoded UTF-8 byte limit");
        check(base64("") == "" && base64("f") == "Zg==" && base64("fo") == "Zm8=" && base64("foo") == "Zm9v" &&
                  base64("\xff\xff\xff") == "////",
              "base64 vectors");
        std::string emitted;
        check(emit_osc52("hello",
                         [&](std::string_view data) {
                             emitted = data;
                             return true;
                         }) &&
                  emitted == "\033]52;c;aGVsbG8=\007",
              "OSC52 exact framing");
        bool called = false;
        check(!emit_osc52(std::string("\0", 1),
                          [&](std::string_view) {
                              called = true;
                              return true;
                          }) &&
                  !called,
              "OSC52 validation happens before output");
        check(!emit_osc52("hello", [](std::string_view) { return false; }), "OSC52 writer failure propagates");
        check(utf8_to_latin1("caf\xc3\xa9", result) && result == "caf\xe9", "lossless Latin-1 export");
        check(!utf8_to_latin1("\xe2\x82\xac", result) && result.empty(), "lossy Latin-1 export rejected");
        check(latin1_to_utf8("\x80\xff") == "\xc2\x80\xc3\xbf", "Latin-1 import is not UTF-8 passthrough");
        for (unsigned flags = 0; flags < 16; ++flags)
        {
            const auto info = select_backend(flags & 1, flags & 2, flags & 4, flags & 8);
            const auto expected = flags & 1   ? ClipboardBackend::Win32
                                  : flags & 2 ? ClipboardBackend::Cocoa
                                  : flags & 4 ? ClipboardBackend::X11
                                  : flags & 8 ? ClipboardBackend::OSC52
                                              : ClipboardBackend::None;
            check(info.backend == expected, "backend precedence is deterministic");
            check(info.caps.copy == (flags != 0), "copy capability matches chosen backend");
            check(info.caps.paste == ((flags & 7) != 0), "OSC52 never advertises paste");
            check(info.name && *info.name, "backend name is nonempty");
        }
    }

    bool native_peer()
    {
        if (smo::clipboard_paste() != first || !smo::clipboard_copy(second))
            return false;
#if defined(__linux__)
        // Keep the independent X11 owner alive until the parent has requested text.
        std::cout << "R" << std::flush;
        char stop = 0;
        std::cin.get(stop);
#endif
        return true;
    }

    bool cross_process(const char* executable)
    {
#if defined(_WIN32)
        const auto result = _spawnl(_P_WAIT, executable, executable, "--native-peer", nullptr);
        return result == 0 && smo::clipboard_paste() == second;
#elif defined(__linux__)
        int to_child[2], from_child[2];
        if (pipe(to_child) != 0)
            return false;
        if (pipe(from_child) != 0)
        {
            close(to_child[0]);
            close(to_child[1]);
            return false;
        }
        const pid_t pid = fork();
        if (pid == 0)
        {
            if (dup2(to_child[0], STDIN_FILENO) < 0 || dup2(from_child[1], STDOUT_FILENO) < 0)
                _exit(126);
            close(to_child[0]);
            close(to_child[1]);
            close(from_child[0]);
            close(from_child[1]);
            execl(executable, executable, "--native-peer", static_cast<char*>(nullptr));
            _exit(127);
        }
        close(to_child[0]);
        close(from_child[1]);
        if (pid < 0)
        {
            close(to_child[1]);
            close(from_child[0]);
            return false;
        }
        pollfd fd{from_child[0], POLLIN, 0};
        char ready = 0;
        bool ok = poll(&fd, 1, 5000) > 0 && read(from_child[0], &ready, 1) == 1 && ready == 'R';
        if (ok)
            ok = smo::clipboard_paste() == second;
        // A signal avoids SIGPIPE if a broken child has already exited.
        kill(pid, SIGTERM);
        close(to_child[1]);
        close(from_child[0]);
        int status = 0;
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
        {
        }
        return ok;
#else
        (void)executable;
        return false;
#endif
    }

    void native_tests(const char* executable)
    {
        const auto info = smo::clipboard_info();
        std::cout << "Native backend: " << info.name << '\n';
        check((info.backend == smo::ClipboardBackend::Win32 || info.backend == smo::ClipboardBackend::X11) &&
                  info.caps.copy && info.caps.paste,
              "native backend required (use disposable Windows or Xvfb)");
        if (failures)
            return;
        check(smo::clipboard_copy(first), "native Unicode copy");
        check(smo::clipboard_paste() == first, "native Unicode paste");
        check(cross_process(executable), "independent process reads and replaces native clipboard");
        const std::string boundary(smo::clipboard_detail::max_text_bytes, 'x');
        check(smo::clipboard_copy(boundary) && smo::clipboard_paste() == boundary, "native size boundary round trip");
        check(!smo::clipboard_copy(std::string("bad\0text", 8)), "native rejects embedded NUL");
        check(!smo::clipboard_copy("\xc0\xaf"), "native rejects malformed UTF-8");
        check(!smo::clipboard_copy(boundary + "x"), "native rejects oversize text");
        check(smo::clipboard_paste() == boundary, "rejected copy preserves current clipboard");
        check(smo::clipboard_copy("") && smo::clipboard_paste().empty(), "native empty text copy");
    }
} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--native-peer")
        return native_peer() ? 0 : 1;
    if (argc > 2 || (argc == 2 && std::string(argv[1]) != "--native"))
    {
        std::cerr << "Usage: test_clipboard [--native]\n";
        return 2;
    }
    deterministic_tests();
    // The default suite never calls any OS clipboard API or starts an X11 worker.
    if (argc == 2)
        native_tests(argv[0]);
    if (failures)
        return 1;
    std::cout << "Clipboard tests passed" << (argc == 2 ? " (including native)" : " (deterministic)") << '\n';
    return 0;
}
