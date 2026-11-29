// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
#pragma once
#include "clipboard.hpp"
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace smo::clipboard_detail {
    inline constexpr std::size_t max_text_bytes = 64 * 1024;

    // These conversion and protocol helpers have no dependency on a user's clipboard.
    inline bool utf8_to_utf16(std::string_view text, std::u16string& out)
    {
        out.clear();
        if (text.size() > max_text_bytes)
            return false;
        std::u16string result;
        for (std::size_t i = 0; i < text.size();)
        {
            const auto lead = static_cast<unsigned char>(text[i++]);
            std::uint32_t cp = lead;
            unsigned remaining = 0;
            std::uint32_t minimum = 0;
            if (lead < 0x80)
            {
                if (!lead)
                    return false;
            }
            else if (lead >= 0xc2 && lead <= 0xdf)
            {
                cp &= 0x1f;
                remaining = 1;
                minimum = 0x80;
            }
            else if (lead >= 0xe0 && lead <= 0xef)
            {
                cp &= 0x0f;
                remaining = 2;
                minimum = 0x800;
            }
            else if (lead >= 0xf0 && lead <= 0xf4)
            {
                cp &= 0x07;
                remaining = 3;
                minimum = 0x10000;
            }
            else
                return false;
            if (remaining > text.size() - i)
                return false;
            while (remaining--)
            {
                const auto byte = static_cast<unsigned char>(text[i++]);
                if ((byte & 0xc0) != 0x80)
                    return false;
                cp = (cp << 6) | (byte & 0x3f);
            }
            if (cp < minimum || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
                return false;
            if (cp <= 0xffff)
                result.push_back(static_cast<char16_t>(cp));
            else
            {
                cp -= 0x10000;
                result.push_back(static_cast<char16_t>(0xd800 + (cp >> 10)));
                result.push_back(static_cast<char16_t>(0xdc00 + (cp & 0x3ff)));
            }
        }
        out = std::move(result);
        return true;
    }

    inline bool utf16_to_utf8(std::u16string_view text, std::string& out)
    {
        out.clear();
        if (text.size() > max_text_bytes)
            return false;
        std::string result;
        for (std::size_t i = 0; i < text.size(); ++i)
        {
            std::uint32_t cp = text[i];
            if (!cp)
                return false;
            if (cp >= 0xd800 && cp <= 0xdbff)
            {
                if (++i == text.size() || text[i] < 0xdc00 || text[i] > 0xdfff)
                    return false;
                cp = 0x10000 + ((cp - 0xd800) << 10) + (text[i] - 0xdc00);
            }
            else if (cp >= 0xdc00 && cp <= 0xdfff)
                return false;
            if (cp < 0x80)
                result.push_back(static_cast<char>(cp));
            else if (cp < 0x800)
            {
                result.push_back(static_cast<char>(0xc0 | (cp >> 6)));
                result.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
            }
            else if (cp < 0x10000)
            {
                result.push_back(static_cast<char>(0xe0 | (cp >> 12)));
                result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
                result.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
            }
            else
            {
                result.push_back(static_cast<char>(0xf0 | (cp >> 18)));
                result.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
                result.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
                result.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
            }
            if (result.size() > max_text_bytes)
                return false;
        }
        out = std::move(result);
        return true;
    }

    inline bool valid_text(std::string_view text)
    {
        std::u16string unused;
        return utf8_to_utf16(text, unused);
    }

    inline std::string base64(std::string_view text)
    {
        constexpr char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string result;
        result.reserve(((text.size() + 2) / 3) * 4);
        for (std::size_t i = 0; i < text.size(); i += 3)
        {
            const auto a = static_cast<unsigned char>(text[i]);
            const auto b = i + 1 < text.size() ? static_cast<unsigned char>(text[i + 1]) : 0;
            const auto c = i + 2 < text.size() ? static_cast<unsigned char>(text[i + 2]) : 0;
            result.push_back(digits[a >> 2]);
            result.push_back(digits[((a & 3) << 4) | (b >> 4)]);
            result.push_back(i + 1 < text.size() ? digits[((b & 15) << 2) | (c >> 6)] : '=');
            result.push_back(i + 2 < text.size() ? digits[c & 63] : '=');
        }
        return result;
    }

    inline ClipboardInfo select_backend(bool win32, bool cocoa, bool x11, bool osc52)
    {
        if (win32)
            return {ClipboardBackend::Win32, {true, true}, "Win32"};
        if (cocoa)
            return {ClipboardBackend::Cocoa, {true, true}, "Cocoa (pbcopy/pbpaste)"};
        if (x11)
            return {ClipboardBackend::X11, {true, true}, "X11"};
        if (osc52)
            return {ClipboardBackend::OSC52, {true, false}, "OSC52 (request only)"};
        return {};
    }

    template <class Writer> bool emit_osc52(std::string_view text, Writer&& write)
    {
        if (!valid_text(text))
            return false;
        const std::string sequence = "\033]52;c;" + base64(text) + "\007";
        return write(std::string_view(sequence));
    }

    // X11 STRING is ISO-8859-1, not UTF-8. Refuse lossy conversions.
    inline bool utf8_to_latin1(std::string_view text, std::string& out)
    {
        out.clear();
        std::u16string units;
        if (!utf8_to_utf16(text, units))
            return false;
        for (const auto unit : units)
        {
            if (unit > 255)
            {
                out.clear();
                return false;
            }
            out.push_back(static_cast<char>(unit));
        }
        return true;
    }

    inline std::string latin1_to_utf8(std::string_view text)
    {
        std::string result;
        for (const unsigned char byte : text)
        {
            if (byte < 0x80)
                result.push_back(static_cast<char>(byte));
            else
            {
                result.push_back(static_cast<char>(0xc0 | (byte >> 6)));
                result.push_back(static_cast<char>(0x80 | (byte & 0x3f)));
            }
        }
        return result;
    }
} // namespace smo::clipboard_detail
