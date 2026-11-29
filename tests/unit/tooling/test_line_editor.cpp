// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
#include "tooling/platform/line_editor.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#endif

using namespace smo::console;

namespace {
    void require(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    void pure_tests(const std::filesystem::path& directory)
    {
        EditBuffer b;
        require(b.set("a\xc3\xa9\xf0\x9f\x98\x80z"), "UTF-8 accepted");
        b.left();
        b.left();
        require(b.cursor() == 3, "left uses codepoint boundary");
        b.erase();
        require(b.text() == "a\xc3\xa9z", "delete entire supplementary scalar");
        b.backspace();
        require(b.text() == "az" && b.cursor() == 1, "backspace entire multibyte scalar");
        b.home();
        b.backspace();
        b.erase();
        b.end();
        b.right();
        require(b.text() == "z" && b.cursor() == 1, "boundary edits");
        for (const std::string& invalid :
             {std::string("\xc0\xaf"), std::string("\xed\xa0\x80"), std::string("\xf4\x90\x80\x80"),
              std::string("\x80"), std::string("\xc2\x85"), std::string("\x1b[2J"), std::string("x\ny"),
              std::string("x\0y", 3)})
        {
            require(!b.set(invalid), "reject invalid UTF-8/control");
            require(b.text() == "z", "invalid assignment is transactional");
        }
        require(b.set(std::string(max_line_bytes, 'x')), "maximum line accepted");
        require(!b.insert("y") && !b.set(std::string(max_line_bytes + 1, 'x')), "line size bounded");
        require(b.set("he") && b.complete({"help", "hello"}) && b.text() == "hel", "common prefix completion");
        require(b.set("hel") && b.complete({"help"}) && b.text() == "help ", "unique command completion");
        require(b.set("help argument") && !b.complete({"help"}), "no completion in arguments");
        require(b.set("\xc3") == false, "truncated UTF-8 rejected");
        require(b.set("") && !b.complete({"\xc3\xa9", "\xc3\xaa"}), "common prefix preserves scalar boundary");

        History history(2);
        require(history.add("one") && history.add("two") && history.add("two") && history.add("three"),
                "history additions");
        require(history.entries() == std::vector<std::string>({"two", "three"}), "history count/dedup bounded");
        require(history.previous("draft") == "three" && history.previous("ignored") == "two", "history previous");
        require(history.previous("ignored") == "two" && history.next("") == "three" && history.next("") == "draft",
                "history restores draft");
        require(!history.add("bad\nentry"), "history rejects controls");
        History aliased(2);
        const std::string first_entry(100, 'a'), second_entry(100, 'b');
        require(aliased.add(first_entry) && aliased.add(second_entry) && aliased.add(aliased.entries().front()) &&
                    aliased.entries() == std::vector<std::string>{second_entry, first_entry},
                "history copies aliased input before evicting its source");
        History disabled(0);
        require(!disabled.add("x") && disabled.previous("draft") == "draft", "disabled history");
        History capped(max_history_entries + 50);
        for (std::size_t i = 0; i < max_history_entries + 10; ++i)
            capped.add(std::to_string(i));
        require(capped.entries().size() == max_history_entries, "configured history has hard bound");

        const auto path = directory / "history";
        require(!history.save(path), "history save");
        History restored(2);
        require(!restored.load(path) && restored.entries() == history.entries(), "history persistence round trip");
#ifndef _WIN32
        struct stat info
        {
        };
        require(stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600, "private history file permissions");
        chmod(path.c_str(), 0666);
        require(!history.save(path) && stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600,
                "replacement corrects existing permissive mode");
#endif
        require(restored.load(directory / "missing") == std::errc::no_such_file_or_directory, "missing history error");
        require(restored.entries() == history.entries(), "failed load preserves history");
        require(static_cast<bool>(history.save(directory / "missing-parent" / "history")), "save failure reported");
        {
            std::ofstream bad(path, std::ios::binary);
            bad << std::string(max_line_bytes + 2, 'x') << '\n';
        }
        require(restored.load(path) == std::errc::value_too_large && restored.entries() == history.entries(),
                "oversized history rejected transactionally");
        const std::string boundary(max_line_bytes, 'x');
        History boundary_history;
        for (const auto* ending : {"\n", "\r\n", ""})
        {
            {
                std::ofstream file(path, std::ios::binary);
                file << boundary << ending;
            }
            require(!boundary_history.load(path) && boundary_history.entries() == std::vector<std::string>{boundary},
                    "maximum-length history accepts LF, CRLF and unterminated EOF");
        }
        {
            std::ofstream file(path, std::ios::binary);
            file << boundary << 'x';
        }
        require(boundary_history.load(path) == std::errc::value_too_large &&
                    boundary_history.entries() == std::vector<std::string>{boundary},
                "oversized unterminated history reports size error and preserves state");
        {
            std::ofstream bad(path, std::ios::binary);
            bad << "\x1b[31m\n";
        }
        require(restored.load(path) == std::errc::illegal_byte_sequence, "untrusted history controls rejected");
        {
            std::ofstream large(path, std::ios::binary);
            for (int i = 0; i < 9 * 1024; ++i)
                large << std::string(1023, 'x') << '\n';
        }
        require(restored.load(path) == std::errc::value_too_large, "total history file size bounded");

        std::istringstream input("first\r\n\nlast");
        std::ostringstream output;
        LineEditor stream(input, output);
        require(stream.read_line("> ").line == "first", "CRLF stream");
        auto empty = stream.read_line("> ");
        require(empty.status == ReadStatus::line && empty.line.empty(), "empty stream line");
        require(stream.read_line("> ").line == "last" && stream.read_line("> ").status == ReadStatus::eof,
                "unterminated final stream line and EOF");
        std::istringstream oversized(std::string(max_line_bytes + 100, 'x') + "\nnext\n");
        LineEditor bounded(oversized, output);
        require(bounded.read_line("").error == std::errc::value_too_large && bounded.read_line("").line == "next",
                "oversized stream drains to next line");
        std::istringstream invalid("\xc0\xaf\n");
        LineEditor checked(invalid, output);
        require(checked.read_line("").error == std::errc::illegal_byte_sequence, "stream validation");
        std::istringstream broken;
        broken.setstate(std::ios::badbit);
        LineEditor failed(broken, output);
        require(failed.read_line("").status == ReadStatus::error, "stream error distinct from EOF");
    }

#ifdef _WIN32
    void key(HANDLE input, WORD virtual_key, wchar_t character = 0, DWORD modifiers = 0)
    {
        INPUT_RECORD record{};
        record.EventType = KEY_EVENT;
        record.Event.KeyEvent = {TRUE, 1, virtual_key, 0, {}, modifiers};
        record.Event.KeyEvent.uChar.UnicodeChar = character;
        DWORD written = 0;
        require(WriteConsoleInputW(input, &record, 1, &written) && written == 1, "inject isolated console key");
    }

    int console_child()
    {
        const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        DWORD original = 0;
        require(GetConsoleMode(input, &original) != 0, "isolated console exists");
        auto restored = [&]() {
            DWORD mode = 0;
            require(GetConsoleMode(input, &mode) && mode == original, "console input mode restored");
        };
        LineEditor editor({"help", "status"});
        key(input, 'H', L'h');
        key(input, 'E', L'e');
        key(input, VK_TAB, L'\t');
        key(input, VK_LEFT);
        key(input, VK_BACK, L'\b');
        key(input, 'P', L'p');
        key(input, VK_END);
        key(input, VK_RETURN, L'\r');
        auto line = editor.read_line("TEST> ");
        require(line.status == ReadStatus::line && line.line == "help ", "native completion and cursor editing");
        restored();
        editor.history().add("status");
        key(input, VK_UP);
        key(input, VK_RETURN, L'\r');
        require(editor.read_line("TEST> ").line == "status", "native history");
        restored();
        key(input, 'X', L'x');
        key(input, 'C', 3, LEFT_CTRL_PRESSED);
        require(editor.read_line("TEST> ").status == ReadStatus::interrupted, "native Ctrl-C");
        restored();
        key(input, 'D', 4, LEFT_CTRL_PRESSED);
        require(editor.read_line("TEST> ").status == ReadStatus::eof, "native Ctrl-D EOF");
        restored();
        key(input, 'Z', 26, LEFT_CTRL_PRESSED);
        require(editor.read_line("TEST> ").status == ReadStatus::eof, "native Ctrl-Z EOF");
        restored();
        key(input, 0, 0xd83d);
        key(input, 0, 0xde00);
        key(input, VK_BACK, L'\b');
        key(input, 'O', L'o');
        key(input, 'K', L'k');
        key(input, VK_RETURN, L'\r');
        require(editor.read_line("TEST> ").line == "ok", "native UTF-16 surrogate input/codepoint deletion");
        restored();
        return 0;
    }

    void interactive_test()
    {
        wchar_t executable[32768]{};
        require(GetModuleFileNameW(nullptr, executable, 32768) != 0, "test executable path");
        std::wstring command = L"\"" + std::wstring(executable) + L"\" --console-child";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION child{};
        require(CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, nullptr,
                               &startup, &child) != 0,
                "launch isolated hidden console");
        const DWORD waited = WaitForSingleObject(child.hProcess, 15000);
        if (waited != WAIT_OBJECT_0)
        {
            TerminateProcess(child.hProcess, 99);
            WaitForSingleObject(child.hProcess, 5000);
        }
        DWORD exit = 99;
        GetExitCodeProcess(child.hProcess, &exit);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
        require(waited == WAIT_OBJECT_0 && exit == 0, "isolated hidden Windows console tests");
    }
#else
    int terminal_child()
    {
        termios original{};
        require(tcgetattr(STDIN_FILENO, &original) == 0, "PTY terminal state");
        struct sigaction original_int
        {
        };
        require(sigaction(SIGINT, nullptr, &original_int) == 0, "original signal action");
        auto restored = [&]() {
            termios state{};
            struct sigaction action
            {
            };
            require(tcgetattr(STDIN_FILENO, &state) == 0 && state.c_lflag == original.c_lflag &&
                        state.c_iflag == original.c_iflag && state.c_cc[VMIN] == original.c_cc[VMIN] &&
                        state.c_cc[VTIME] == original.c_cc[VTIME],
                    "PTY terminal restored");
            require(sigaction(SIGINT, nullptr, &action) == 0 && action.sa_handler == original_int.sa_handler,
                    "signal disposition restored");
        };
        LineEditor editor({"help", "status"});
        require(editor.read_line("TEST1> ").line == "help ", "PTY completion/edit keys");
        restored();
        editor.history().add("status");
        require(editor.read_line("TEST2> ").line == "status", "PTY history");
        restored();
        require(editor.read_line("TEST3> ").status == ReadStatus::interrupted, "PTY SIGINT");
        restored();
        auto terminated = editor.read_line("TEST4> ");
        require(terminated.status == ReadStatus::terminated && terminated.signal == SIGTERM, "PTY SIGTERM");
        restored();
        require(editor.read_line("TEST5> ").status == ReadStatus::eof, "PTY Ctrl-D");
        restored();
        return 0;
    }

    void interactive_test()
    {
        const int master = posix_openpt(O_RDWR | O_NOCTTY);
        require(master >= 0, "open PTY master");
        require(grantpt(master) == 0 && unlockpt(master) == 0, "prepare PTY");
        const char* slave_name = ptsname(master);
        require(slave_name != nullptr, "PTY slave name");
        const std::string slave_path(slave_name);
        const pid_t child = fork();
        require(child >= 0, "fork PTY test");
        if (!child)
        {
            close(master);
            if (setsid() < 0)
                _exit(90);
            const int slave = open(slave_path.c_str(), O_RDWR);
            if (slave < 0 || ioctl(slave, TIOCSCTTY, 0) < 0)
                _exit(91);
            if (dup2(slave, STDIN_FILENO) < 0 || dup2(slave, STDOUT_FILENO) < 0 || dup2(slave, STDERR_FILENO) < 0)
                _exit(92);
            if (slave > STDERR_FILENO)
                close(slave);
            try
            {
                _exit(terminal_child());
            }
            catch (...)
            {
                _exit(93);
            }
        }
        try
        {
            std::string received;
            auto prompt = [&](const char* expected) {
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
                while (std::chrono::steady_clock::now() < deadline)
                {
                    pollfd fd{master, POLLIN, 0};
                    if (poll(&fd, 1, 100) > 0)
                    {
                        char buffer[1024];
                        const auto n = read(master, buffer, sizeof(buffer));
                        if (n > 0)
                            received.append(buffer, static_cast<std::size_t>(n));
                        else
                            break;
                        if (const auto found = received.find(expected); found != std::string::npos)
                        {
                            received.erase(0, found + std::string(expected).size());
                            return;
                        }
                    }
                }
                throw std::runtime_error("PTY prompt timeout");
            };
            auto send = [&](const std::string& text) {
                require(write(master, text.data(), text.size()) == static_cast<ssize_t>(text.size()), "write PTY keys");
            };
            prompt("TEST1> ");
            send("he\t\x1b[D\x7fp\x1b[F\r");
            prompt("TEST2> ");
            send("\x1b[A\r");
            prompt("TEST3> ");
            require(kill(child, SIGINT) == 0, "send PTY SIGINT");
            prompt("TEST4> ");
            require(kill(child, SIGTERM) == 0, "send PTY SIGTERM");
            prompt("TEST5> ");
            send(std::string(1, 4));
            int status = 0;
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            while (waitpid(child, &status, WNOHANG) == 0)
            {
                if (std::chrono::steady_clock::now() > deadline)
                    throw std::runtime_error("PTY child timeout");
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            require(WIFEXITED(status) && WEXITSTATUS(status) == 0, "PTY interactive child tests");
            close(master);
        }
        catch (...)
        {
            kill(child, SIGKILL);
            waitpid(child, nullptr, 0);
            close(master);
            throw;
        }
    }
#endif
} // namespace

int main(int argc, char** argv)
{
    try
    {
#ifdef _WIN32
        if (argc == 2 && std::string(argv[1]) == "--console-child")
            return console_child();
        const auto id = GetCurrentProcessId();
#else
        (void)argc;
        (void)argv;
        const auto id = getpid();
#endif
        const auto directory = std::filesystem::temp_directory_path() / ("smo-line-editor-test-" + std::to_string(id));
        require(std::filesystem::create_directory(directory), "create private test directory");
        try
        {
            pure_tests(directory);
            interactive_test();
        }
        catch (...)
        {
            std::filesystem::remove_all(directory);
            throw;
        }
        std::filesystem::remove_all(directory);
        std::cout << "line editor tests passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "line editor test failed: " << error.what() << '\n';
        return 1;
    }
}
