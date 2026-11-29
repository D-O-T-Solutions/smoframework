// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
#include "line_editor.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <limits>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace smo::console {
    namespace {
        constexpr std::size_t max_history_file_bytes = 8 * 1024 * 1024;

        // Validate one Unicode scalar, rejecting terminal controls as well as
        // malformed/overlong UTF-8. No locale or terminal escape interpretation.
        std::size_t scalar_size(std::string_view s, std::size_t at)
        {
            const auto first = static_cast<unsigned char>(s[at]);
            if (first < 0x80)
                return first >= 0x20 && first != 0x7f ? 1 : 0;
            unsigned count = first >= 0xc2 && first <= 0xdf   ? 2
                             : first >= 0xe0 && first <= 0xef ? 3
                             : first >= 0xf0 && first <= 0xf4 ? 4
                                                              : 0;
            if (!count || at + count > s.size())
                return 0;
            unsigned value = first & ((1u << (7 - count)) - 1);
            for (unsigned i = 1; i < count; ++i)
            {
                const auto next = static_cast<unsigned char>(s[at + i]);
                if ((next & 0xc0) != 0x80)
                    return 0;
                value = (value << 6) | (next & 0x3f);
            }
            if ((count == 2 && value < 0x80) || (count == 3 && value < 0x800) || (count == 4 && value < 0x10000) ||
                value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff) || (value >= 0x80 && value <= 0x9f))
                return 0;
            return count;
        }

        bool valid_line(std::string_view s)
        {
            if (s.size() > max_line_bytes)
                return false;
            for (std::size_t i = 0; i < s.size();)
            {
                const auto n = scalar_size(s, i);
                if (!n)
                    return false;
                i += n;
            }
            return true;
        }

        std::size_t previous_scalar(std::string_view s, std::size_t at)
        {
            if (at)
                --at;
            while (at && (static_cast<unsigned char>(s[at]) & 0xc0) == 0x80)
                --at;
            return at;
        }

#ifndef _WIN32
        std::size_t scalar_count(std::string_view s)
        {
            std::size_t n = 0;
            for (unsigned char c : s)
                if ((c & 0xc0) != 0x80)
                    ++n;
            return n;
        }
#endif

        struct View
        {
            std::string text;
            std::size_t cursor;
        };
        View viewport(const EditBuffer& buffer, std::size_t width)
        {
            width = std::max<std::size_t>(1, width);
            std::size_t start = buffer.cursor();
            std::size_t left = 0;
            while (start && left < width - 1)
            {
                start = previous_scalar(buffer.text(), start);
                ++left;
            }
            std::size_t end = start;
            for (std::size_t n = 0; end < buffer.text().size() && n < width; ++n)
                end += scalar_size(buffer.text(), end);
            return {buffer.text().substr(start, end - start), left};
        }

        ReadResult failure(std::error_code ec)
        {
            return {ReadStatus::error, {}, ec};
        }
        std::error_code io_error()
        {
            return std::make_error_code(std::errc::io_error);
        }

        ReadResult read_stream(std::istream& input, std::ostream& output, std::string_view prompt)
        {
            output << prompt << std::flush;
            if (!output)
                return failure(io_error());
            std::string line;
            bool too_long = false;
            char c = 0;
            while (input.get(c))
            {
                if (c == '\n')
                    break;
                if (line.size() < max_line_bytes + 1)
                    line.push_back(c);
                else
                    too_long = true;
            }
            if (input.bad() || (input.fail() && !input.eof()))
                return failure(io_error());
            if (input.eof() && line.empty() && !too_long)
                return {ReadStatus::eof, {}, {}};
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (too_long || line.size() > max_line_bytes)
                return failure(std::make_error_code(std::errc::value_too_large));
            if (!valid_line(line))
                return failure(std::make_error_code(std::errc::illegal_byte_sequence));
            return {ReadStatus::line, std::move(line), {}};
        }

#ifdef _WIN32
        std::error_code native_error()
        {
            return {static_cast<int>(GetLastError()), std::system_category()};
        }
        std::wstring wide(std::string_view text)
        {
            if (text.empty())
                return {};
            const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()),
                                              nullptr, 0);
            if (!n)
                return {};
            std::wstring result(static_cast<std::size_t>(n), 0);
            MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), static_cast<int>(text.size()),
                                result.data(), n);
            return result;
        }

        std::string utf8(unsigned scalar)
        {
            std::string s;
            if (scalar < 0x80)
                s += static_cast<char>(scalar);
            else if (scalar < 0x800)
            {
                s += static_cast<char>(0xc0 | (scalar >> 6));
                s += static_cast<char>(0x80 | (scalar & 63));
            }
            else if (scalar < 0x10000)
            {
                s += static_cast<char>(0xe0 | (scalar >> 12));
                s += static_cast<char>(0x80 | ((scalar >> 6) & 63));
                s += static_cast<char>(0x80 | (scalar & 63));
            }
            else
            {
                s += static_cast<char>(0xf0 | (scalar >> 18));
                s += static_cast<char>(0x80 | ((scalar >> 12) & 63));
                s += static_cast<char>(0x80 | ((scalar >> 6) & 63));
                s += static_cast<char>(0x80 | (scalar & 63));
            }
            return s;
        }

        class ConsoleMode
        {
        public:
            ConsoleMode(HANDLE input, DWORD original) : input_(input), original_(original) {}
            bool enable()
            {
                // Receive Ctrl-C as a key; do not install a process-global
                // control handler or change the output code page.
                return SetConsoleMode(input_,
                                      (original_ | ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT) &
                                          ~static_cast<DWORD>(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT |
                                                              ENABLE_PROCESSED_INPUT | ENABLE_QUICK_EDIT_MODE)) != 0;
            }
            ~ConsoleMode() { SetConsoleMode(input_, original_); }

        private:
            HANDLE input_;
            DWORD original_;
        };

        ReadResult read_console(HANDLE input, HANDLE output, DWORD mode, std::string_view prompt, History& history,
                                const std::vector<std::string>& commands)
        {
            ConsoleMode scoped(input, mode);
            if (!scoped.enable())
                return failure(native_error());
            DWORD written = 0;
            auto write = [&](std::wstring_view s) {
                return WriteConsoleW(output, s.data(), static_cast<DWORD>(s.size()), &written, nullptr) != 0;
            };
            if (!write(wide(prompt)))
                return failure(native_error());
            CONSOLE_SCREEN_BUFFER_INFO info{};
            if (!GetConsoleScreenBufferInfo(output, &info))
                return failure(native_error());
            COORD origin = info.dwCursorPosition;
            EditBuffer buffer;
            unsigned high_surrogate = 0;
            auto redraw = [&]() {
                if (!GetConsoleScreenBufferInfo(output, &info))
                    return false;
                // A resize can invalidate the original column.
                origin.X = std::min<SHORT>(origin.X, static_cast<SHORT>(info.dwSize.X - 1));
                origin.Y = std::min<SHORT>(origin.Y, static_cast<SHORT>(info.dwSize.Y - 1));
                const auto available = std::max<int>(1, info.dwSize.X - origin.X - 1);
                const auto view = viewport(buffer, static_cast<std::size_t>(available));
                if (!FillConsoleOutputCharacterW(output, L' ', static_cast<DWORD>(available), origin, &written) ||
                    !SetConsoleCursorPosition(output, origin) || !write(wide(view.text)))
                    return false;
                COORD cursor = origin;
                cursor.X += static_cast<SHORT>(view.cursor);
                return SetConsoleCursorPosition(output, cursor) != 0;
            };
            history.reset_navigation();
            for (;;)
            {
                INPUT_RECORD event{};
                DWORD count = 0;
                if (!ReadConsoleInputW(input, &event, 1, &count))
                    return failure(native_error());
                if (event.EventType == WINDOW_BUFFER_SIZE_EVENT)
                {
                    if (!redraw())
                        return failure(native_error());
                    continue;
                }
                if (event.EventType != KEY_EVENT || !event.Event.KeyEvent.bKeyDown)
                    continue;
                const auto& key = event.Event.KeyEvent;
                const bool ctrl = (key.dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
                const unsigned c = key.uChar.UnicodeChar;
                if (c == 3 || (ctrl && key.wVirtualKeyCode == 'C'))
                {
                    write(L"^C\r\n");
                    return {ReadStatus::interrupted, {}, {}};
                }
                if ((c == 4 || c == 26 || (ctrl && (key.wVirtualKeyCode == 'D' || key.wVirtualKeyCode == 'Z'))) &&
                    buffer.text().empty())
                {
                    write(L"\r\n");
                    return {ReadStatus::eof, {}, {}};
                }
                if (key.wVirtualKeyCode == VK_RETURN)
                {
                    if (!write(L"\r\n"))
                        return failure(native_error());
                    return {ReadStatus::line, buffer.text(), {}};
                }
                for (unsigned repeat = 0; repeat < std::max<WORD>(1, key.wRepeatCount); ++repeat)
                {
                    switch (key.wVirtualKeyCode)
                    {
                    case VK_LEFT:
                        buffer.left();
                        break;
                    case VK_RIGHT:
                        buffer.right();
                        break;
                    case VK_HOME:
                        buffer.home();
                        break;
                    case VK_END:
                        buffer.end();
                        break;
                    case VK_BACK:
                        buffer.backspace();
                        break;
                    case VK_DELETE:
                        buffer.erase();
                        break;
                    case VK_UP:
                        buffer.set(history.previous(buffer.text()));
                        break;
                    case VK_DOWN:
                        buffer.set(history.next(buffer.text()));
                        break;
                    case VK_TAB:
                        buffer.complete(commands);
                        break;
                    default:
                        if (c >= 0xd800 && c <= 0xdbff)
                            high_surrogate = c;
                        else if (c >= 0xdc00 && c <= 0xdfff)
                        {
                            if (high_surrogate)
                                buffer.insert(utf8(0x10000 + ((high_surrogate - 0xd800) << 10) + c - 0xdc00));
                            high_surrogate = 0;
                        }
                        else
                        {
                            high_surrogate = 0;
                            if (c >= 0x20)
                                buffer.insert(utf8(c));
                        }
                        break;
                    }
                }
                if (!redraw())
                    return failure(native_error());
            }
        }
#else
        volatile sig_atomic_t pending_signal = 0;
        extern "C" void record_signal(int signal)
        {
            pending_signal = signal;
        }

        class TerminalMode
        {
        public:
            bool enable()
            {
                if (tcgetattr(STDIN_FILENO, &original_) < 0)
                    return false;
                pending_signal = 0;
                struct sigaction action
                {
                };
                action.sa_handler = record_signal;
                sigemptyset(&action.sa_mask);
                for (std::size_t i = 0; i < signals_.size(); ++i)
                {
                    if (sigaction(signals_[i], &action, &previous_[i]) < 0)
                        return false;
                    ++installed_;
                }
                auto raw = original_;
                raw.c_lflag &= static_cast<tcflag_t>(~(ECHO | ICANON | IEXTEN));
                raw.c_iflag &= static_cast<tcflag_t>(~(IXON | ICRNL | INLCR | IGNCR | ISTRIP));
                raw.c_cc[VMIN] = 0;
                raw.c_cc[VTIME] = 0;
                if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) < 0)
                    return false;
                active_ = true;
                return true;
            }
            void restore()
            {
                if (active_)
                {
                    // tcsetattr may be interrupted; restoration must still run.
                    while (tcsetattr(STDIN_FILENO, TCSANOW, &original_) < 0 && errno == EINTR)
                    {
                    }
                    active_ = false;
                }
                while (installed_)
                {
                    --installed_;
                    sigaction(signals_[installed_], &previous_[installed_], nullptr);
                }
            }
            ~TerminalMode() { restore(); }

        private:
            termios original_{};
            const std::array<int, 4> signals_{SIGINT, SIGTERM, SIGHUP, SIGTSTP};
            std::array<struct sigaction, 4> previous_{};
            std::size_t installed_ = 0;
            bool active_ = false;
        };

        ReadResult read_terminal(std::ostream& output, std::string_view prompt, History& history,
                                 const std::vector<std::string>& commands)
        {
            TerminalMode mode;
            if (!mode.enable())
                return failure({errno, std::generic_category()});
            output << prompt << std::flush;
            if (!output)
                return failure(io_error());
            EditBuffer buffer;
            history.reset_navigation();
            // Preserve the prompt and avoid wrapping by horizontally scrolling
            // the edit area. ANSI prompt decoration is excluded from its width.
            std::size_t prompt_cells = 0;
            bool escape = false;
            for (unsigned char c : prompt)
            {
                if (c == 0x1b)
                {
                    escape = true;
                    continue;
                }
                if (escape)
                {
                    if (c >= 0x40 && c <= 0x7e && c != '[')
                        escape = false;
                    continue;
                }
                if ((c & 0xc0) != 0x80)
                    ++prompt_cells;
            }
            auto redraw = [&]() {
                winsize size{};
                const std::size_t columns =
                    ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col ? size.ws_col : 80;
                const auto view = viewport(buffer, columns > prompt_cells + 1 ? columns - prompt_cells - 1 : 1);
                output << '\r' << prompt << view.text << "\x1b[K";
                const auto back = scalar_count(view.text) - view.cursor;
                if (back)
                    output << "\x1b[" << back << 'D';
                output << std::flush;
                return static_cast<bool>(output);
            };
            auto byte = [](unsigned char& c, int timeout) -> int {
                pollfd descriptor{STDIN_FILENO, POLLIN, 0};
                const int ready = poll(&descriptor, 1, timeout);
                if (ready < 0)
                    return errno == EINTR ? 0 : -1;
                if (!ready)
                    return 0;
                const auto count = ::read(STDIN_FILENO, &c, 1);
                if (count < 0)
                    return errno == EINTR || errno == EAGAIN ? 0 : -1;
                return count == 1 ? 1 : -2;
            };
            std::string encoded;
            for (;;)
            {
                if (pending_signal)
                {
                    const int signal = pending_signal;
                    mode.restore();
                    output << '\n' << std::flush;
                    if (signal == SIGTSTP)
                    {
                        // Suspend only after the terminal and handlers have
                        // been restored; resume starts a fresh prompt.
                        raise(SIGTSTP);
                        return {ReadStatus::interrupted, {}, {}, signal};
                    }
                    return {signal == SIGINT ? ReadStatus::interrupted : ReadStatus::terminated, {}, {}, signal};
                }
                unsigned char c = 0;
                const int got = byte(c, 100);
                if (!got)
                    continue;
                if (got < 0)
                    return got == -2 ? ReadResult{ReadStatus::eof, {}, {}} : failure({errno, std::generic_category()});
                if (c == '\r' || c == '\n')
                {
                    output << '\n' << std::flush;
                    return output ? ReadResult{ReadStatus::line, buffer.text(), {}} : failure(io_error());
                }
                if (c == 3)
                {
                    output << "^C\n" << std::flush;
                    return {ReadStatus::interrupted, {}, {}};
                }
                if (c == 4 && buffer.text().empty())
                    return {ReadStatus::eof, {}, {}};
                if (c == 0x1b)
                {
                    encoded.clear();
                    unsigned char next = 0;
                    if (byte(next, 30) == 1 && (next == '[' || next == 'O'))
                    {
                        std::string sequence;
                        while (sequence.size() < 12 && byte(next, 30) == 1)
                        {
                            sequence += static_cast<char>(next);
                            if (next >= 0x40 && next <= 0x7e)
                                break;
                        }
                        if (sequence == "A")
                            buffer.set(history.previous(buffer.text()));
                        else if (sequence == "B")
                            buffer.set(history.next(buffer.text()));
                        else if (sequence == "C")
                            buffer.right();
                        else if (sequence == "D")
                            buffer.left();
                        else if (sequence == "H" || sequence == "1~" || sequence == "7~")
                            buffer.home();
                        else if (sequence == "F" || sequence == "4~" || sequence == "8~")
                            buffer.end();
                        else if (sequence == "3~")
                            buffer.erase();
                    }
                }
                else if (c == 1)
                    buffer.home();
                else if (c == 5)
                    buffer.end();
                else if (c == 2)
                    buffer.left();
                else if (c == 6)
                    buffer.right();
                else if (c == 4)
                    buffer.erase();
                else if (c == 8 || c == 127)
                    buffer.backspace();
                else if (c == '\t')
                    buffer.complete(commands);
                else if (c >= 0x20)
                {
                    if ((c & 0xc0) != 0x80)
                        encoded.clear();
                    encoded += static_cast<char>(c);
                    if (valid_line(encoded))
                    {
                        buffer.insert(encoded);
                        encoded.clear();
                    }
                    else if (encoded.size() >= 4)
                        encoded.clear();
                }
                if (!redraw())
                    return failure(io_error());
            }
        }
#endif
    } // namespace

    bool EditBuffer::set(std::string_view text)
    {
        if (!valid_line(text))
            return false;
        text_.assign(text);
        cursor_ = text_.size();
        return true;
    }
    bool EditBuffer::insert(std::string_view text)
    {
        if (text.size() > max_line_bytes - text_.size() || !valid_line(text))
            return false;
        text_.insert(cursor_, text);
        cursor_ += text.size();
        return true;
    }
    void EditBuffer::left()
    {
        cursor_ = previous_scalar(text_, cursor_);
    }
    void EditBuffer::right()
    {
        if (cursor_ < text_.size())
            cursor_ += scalar_size(text_, cursor_);
    }
    void EditBuffer::backspace()
    {
        const auto before = previous_scalar(text_, cursor_);
        text_.erase(before, cursor_ - before);
        cursor_ = before;
    }
    void EditBuffer::erase()
    {
        if (cursor_ < text_.size())
            text_.erase(cursor_, scalar_size(text_, cursor_));
    }
    bool EditBuffer::complete(const std::vector<std::string>& commands)
    {
        const auto end = text_.find(' ');
        const auto word_end = end == std::string::npos ? text_.size() : end;
        if (cursor_ != word_end)
            return false;
        const auto prefix = text_.substr(0, cursor_);
        std::string common;
        std::size_t matches = 0;
        for (const auto& command : commands)
        {
            if (!valid_line(command) || command.find(' ') != std::string::npos ||
                command.compare(0, prefix.size(), prefix) != 0)
                continue;
            if (!matches++)
                common = command;
            else
            {
                std::size_t i = 0;
                while (i < common.size() && i < command.size() && common[i] == command[i])
                    ++i;
                // The shared byte prefix may end inside a UTF-8 codepoint.
                while (i && i < common.size() && (static_cast<unsigned char>(common[i]) & 0xc0) == 0x80)
                    --i;
                common.resize(i);
            }
        }
        if (!matches)
            return false;
        auto suffix = common.substr(prefix.size());
        if (matches == 1 && end == std::string::npos)
            suffix += ' ';
        return !suffix.empty() && insert(suffix);
    }

    History::History(std::size_t limit) : limit_(std::min(limit, max_history_entries)) {}
    bool History::add(std::string_view line)
    {
        if (!limit_ || line.empty() || !valid_line(line))
            return false;
        if (entries_.empty() || entries_.back() != line)
        {
            // The view may refer to an entry invalidated by eviction.
            std::string retained(line);
            if (entries_.size() == limit_)
                entries_.erase(entries_.begin());
            entries_.push_back(std::move(retained));
        }
        reset_navigation();
        return true;
    }
    void History::reset_navigation()
    {
        position_ = entries_.size();
        draft_.clear();
    }
    std::string History::previous(std::string_view draft)
    {
        if (position_ == entries_.size())
            draft_ = valid_line(draft) ? std::string(draft) : std::string();
        if (position_)
            --position_;
        return position_ < entries_.size() ? entries_[position_] : draft_;
    }
    std::string History::next(std::string_view current)
    {
        if (position_ >= entries_.size())
            return std::string(current);
        ++position_;
        return position_ < entries_.size() ? entries_[position_] : draft_;
    }
    std::error_code History::load(const std::filesystem::path& path)
    {
        errno = 0;
        std::ifstream file(path, std::ios::binary);
        if (!file)
            return errno ? std::error_code(errno, std::generic_category()) : io_error();
        History loaded(limit_);
        std::size_t bytes = 0;
        std::string line;
        char c = 0;
        while (file.get(c))
        {
            if (++bytes > max_history_file_bytes)
                return std::make_error_code(std::errc::value_too_large);
            if (c == '\n')
            {
                if (!line.empty() && line.back() == '\r')
                    line.pop_back();
                if (line.size() > max_line_bytes)
                    return std::make_error_code(std::errc::value_too_large);
                if (!line.empty() && !loaded.add(line))
                {
                    if (!valid_line(line))
                        return std::make_error_code(std::errc::illegal_byte_sequence);
                }
                line.clear();
            }
            else
            {
                // One extra byte permits CRLF after a maximum-length entry.
                if (line.size() >= max_line_bytes + 1)
                    return std::make_error_code(std::errc::value_too_large);
                line += c;
            }
        }
        if (file.bad())
            return io_error();
        if (!line.empty())
        {
            if (line.size() > max_line_bytes)
                return std::make_error_code(std::errc::value_too_large);
            if (!valid_line(line))
                return std::make_error_code(std::errc::illegal_byte_sequence);
            loaded.add(line);
        }
        entries_ = std::move(loaded.entries_);
        reset_navigation();
        return {};
    }
    std::error_code History::save(const std::filesystem::path& path) const
    {
        std::string content;
        for (const auto& entry : entries_)
        {
            if (content.size() + entry.size() + 1 > max_history_file_bytes)
                return std::make_error_code(std::errc::value_too_large);
            content += entry;
            content += '\n';
        }
#ifdef _WIN32
        std::filesystem::path temporary;
        HANDLE file = INVALID_HANDLE_VALUE;
        for (unsigned attempt = 0; attempt < 100; ++attempt)
        {
            temporary = path;
            temporary += L".tmp." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(attempt);
            file =
                CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file != INVALID_HANDLE_VALUE)
                break;
            if (GetLastError() != ERROR_FILE_EXISTS)
                return native_error();
        }
        if (file == INVALID_HANDLE_VALUE)
            return native_error();
        DWORD written = 0;
        std::error_code error;
        if (!WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr) ||
            written != content.size() || !FlushFileBuffers(file))
            error = native_error();
        if (!CloseHandle(file) && !error)
            error = native_error();
        if (!error && !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            error = native_error();
        if (error)
            DeleteFileW(temporary.c_str());
        return error;
#else
        std::string temporary = path.string() + ".tmp.XXXXXX";
        const int file = mkstemp(temporary.data());
        if (file < 0)
            return {errno, std::generic_category()};
        std::error_code error;
        if (fchmod(file, S_IRUSR | S_IWUSR) < 0)
            error = {errno, std::generic_category()};
        std::size_t offset = 0;
        while (!error && offset < content.size())
        {
            const auto count = ::write(file, content.data() + offset, content.size() - offset);
            if (count < 0 && errno == EINTR)
                continue;
            if (count <= 0)
                error = count < 0 ? std::error_code(errno, std::generic_category()) : io_error();
            else
                offset += static_cast<std::size_t>(count);
        }
        if (!error && fsync(file) < 0)
            error = {errno, std::generic_category()};
        if (::close(file) < 0 && !error)
            error = {errno, std::generic_category()};
        if (!error && ::rename(temporary.c_str(), path.c_str()) < 0)
            error = {errno, std::generic_category()};
        if (error)
            ::unlink(temporary.c_str());
        return error;
#endif
    }

    LineEditor::LineEditor(std::vector<std::string> commands, std::size_t limit)
        : LineEditor(std::cin, std::cout, std::move(commands), limit)
    {
    }
    LineEditor::LineEditor(std::istream& input, std::ostream& output, std::vector<std::string> commands,
                           std::size_t limit)
        : input_(input), output_(output), commands_(std::move(commands)), history_(limit)
    {
    }
    ReadResult LineEditor::read_line(std::string_view prompt)
    {
        if (&input_ == &std::cin && &output_ == &std::cout)
        {
#ifdef _WIN32
            const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
            const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
            DWORD input_mode = 0, output_mode = 0;
            if (GetConsoleMode(input, &input_mode) && GetConsoleMode(output, &output_mode))
                return read_console(input, output, input_mode, prompt, history_, commands_);
#else
            if (isatty(STDIN_FILENO) && isatty(STDOUT_FILENO))
                return read_terminal(output_, prompt, history_, commands_);
#endif
        }
        return read_stream(input_, output_, prompt);
    }
} // namespace smo::console
