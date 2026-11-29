// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
#pragma once

#include <cstddef>
#include <filesystem>
#include <iosfwd>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace smo::console {
    inline constexpr std::size_t max_line_bytes = 16384;
    inline constexpr std::size_t max_history_entries = 1000;

    // A single UTF-8 line. Cursor offsets are bytes, always at codepoint boundaries.
    // Editing is by codepoint, not grapheme; terminal display assumes one cell per
    // codepoint (combining marks, wide characters and bidi need a richer renderer).
    class EditBuffer
    {
    public:
        const std::string& text() const { return text_; }
        std::size_t cursor() const { return cursor_; }
        bool set(std::string_view text);
        bool insert(std::string_view text);
        void left();
        void right();
        void home() { cursor_ = 0; }
        void end() { cursor_ = text_.size(); }
        void backspace();
        void erase();
        // Only completes the first word, with the cursor at that word's end.
        // A unique match gets a space; ambiguous matches extend a common prefix.
        bool complete(const std::vector<std::string>& commands);

    private:
        std::string text_;
        std::size_t cursor_ = 0;
    };

    class History
    {
    public:
        explicit History(std::size_t limit = 1000);
        bool add(std::string_view line);
        const std::vector<std::string>& entries() const { return entries_; }
        void reset_navigation();
        std::string previous(std::string_view draft);
        std::string next(std::string_view current);
        // Failed loads leave current history intact. Missing files are errors;
        // callers may choose to ignore no_such_file_or_directory on first use.
        std::error_code load(const std::filesystem::path& path);
        std::error_code save(const std::filesystem::path& path) const;

    private:
        std::size_t limit_;
        std::vector<std::string> entries_;
        std::size_t position_ = 0;
        std::string draft_;
    };

    enum class ReadStatus
    {
        line,
        eof,
        interrupted,
        terminated,
        error
    };
    struct ReadResult
    {
        ReadStatus status;
        std::string line;
        std::error_code error;
        int signal = 0;
    };

    // One foreground console reader at a time. POSIX TTY reads temporarily own
    // terminal attributes and signal dispositions, restoring both with RAII.
    // Windows consoles use native key events; redirected/custom streams use
    // bounded stream input. Interactive rendering assumes one cell/codepoint;
    // long lines are displayed through a single-row horizontal viewport.
    class LineEditor
    {
    public:
        explicit LineEditor(std::vector<std::string> commands = {}, std::size_t history_limit = 1000);
        LineEditor(std::istream& input, std::ostream& output, std::vector<std::string> commands = {},
                   std::size_t history_limit = 1000);
        ReadResult read_line(std::string_view prompt);
        History& history() { return history_; }

    private:
        std::istream& input_;
        std::ostream& output_;
        std::vector<std::string> commands_;
        History history_;
    };
} // namespace smo::console
