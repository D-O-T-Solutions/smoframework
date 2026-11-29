// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
#include "clipboard.hpp"
#include "clipboard_detail.hpp"

#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#else
#include <cerrno>
#include <unistd.h>
#endif

#if defined(__linux__) && defined(SMO_HAVE_X11) && SMO_HAVE_X11
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <dlfcn.h>
#include <poll.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
// Xlib's macro collides with the public scoped enum.
#undef None
#define SMO_CLIPBOARD_X11 1
#endif

namespace smo {
    namespace {
        using namespace std::chrono_literals;
        using clipboard_detail::max_text_bytes;

        bool osc52_enabled()
        {
            const char* enabled = std::getenv("SMO_CLIPBOARD_OSC52");
            if (!enabled || std::strcmp(enabled, "1") != 0)
                return false;
#if defined(_WIN32)
            DWORD mode = 0;
            return _isatty(_fileno(stdout)) != 0 && GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) &&
                   (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
            const char* term = std::getenv("TERM");
            return isatty(STDOUT_FILENO) != 0 && term && std::strcmp(term, "dumb") != 0;
#endif
        }

        bool osc52_copy(const std::string& text)
        {
            static std::mutex output_mutex;
            std::lock_guard<std::mutex> lock(output_mutex);
            if (!osc52_enabled())
                return false;
            return clipboard_detail::emit_osc52(text, [](std::string_view sequence) {
                std::size_t offset = 0;
                while (offset < sequence.size())
                {
#if defined(_WIN32)
                    DWORD written = 0;
                    if (!WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), sequence.data() + offset,
                                   static_cast<DWORD>(sequence.size() - offset), &written, nullptr) ||
                        !written)
                        return false;
#else
            const auto written = write(STDOUT_FILENO, sequence.data() + offset, sequence.size() - offset);
            if (written < 0 && errno == EINTR) continue;
            if (written <= 0) return false;
#endif
                    offset += static_cast<std::size_t>(written);
                }
                return true;
            });
        }

#if defined(_WIN32)
        class Window
        {
        public:
            Window()
                : handle_(CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr,
                                          GetModuleHandleW(nullptr), nullptr))
            {
            }
            ~Window()
            {
                if (handle_)
                    DestroyWindow(handle_);
            }
            HWND get() const { return handle_; }

        private:
            HWND handle_;
        };

        class ClipboardLock
        {
        public:
            explicit ClipboardLock(HWND owner)
            {
                const auto deadline = std::chrono::steady_clock::now() + 200ms;
                do
                {
                    if (OpenClipboard(owner))
                    {
                        opened_ = true;
                        break;
                    }
                    std::this_thread::sleep_for(5ms);
                } while (std::chrono::steady_clock::now() < deadline);
            }
            ~ClipboardLock()
            {
                if (opened_)
                    CloseClipboard();
            }
            explicit operator bool() const { return opened_; }

        private:
            bool opened_ = false;
        };

        bool native_copy(const std::string& text)
        {
            std::u16string units;
            if (!clipboard_detail::utf8_to_utf16(text, units))
                return false;
            const SIZE_T bytes = (units.size() + 1) * sizeof(wchar_t);
            HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (!memory)
                return false;
            void* destination = GlobalLock(memory);
            if (!destination)
            {
                GlobalFree(memory);
                return false;
            }
            static_assert(sizeof(wchar_t) == sizeof(char16_t), "Win32 needs UTF-16 wchar_t");
            std::memcpy(destination, units.data(), units.size() * sizeof(char16_t));
            static_cast<wchar_t*>(destination)[units.size()] = 0;
            GlobalUnlock(memory);

            Window window;
            if (!window.get())
            {
                GlobalFree(memory);
                return false;
            }
            ClipboardLock clipboard(window.get());
            if (!clipboard || !EmptyClipboard() || !SetClipboardData(CF_UNICODETEXT, memory))
            {
                GlobalFree(memory);
                return false;
            }
            // Successful SetClipboardData transfers the HGLOBAL to the operating system.
            return true;
        }

        std::string native_paste()
        {
            ClipboardLock clipboard(nullptr);
            if (!clipboard || !IsClipboardFormatAvailable(CF_UNICODETEXT))
                return {};
            const HANDLE memory = GetClipboardData(CF_UNICODETEXT);
            if (!memory)
                return {};
            const SIZE_T bytes = GlobalSize(memory);
            if (bytes < sizeof(wchar_t))
                return {};
            const auto* source = static_cast<const wchar_t*>(GlobalLock(memory));
            if (!source)
                return {};
            // Never scan an unbounded or unterminated block supplied by another process.
            const std::size_t limit = (std::min)(bytes / sizeof(wchar_t), max_text_bytes + 1);
            std::size_t length = 0;
            while (length < limit && source[length])
                ++length;
            std::u16string units;
            if (length < limit)
            {
                units.reserve(length);
                for (std::size_t i = 0; i < length; ++i)
                    units.push_back(static_cast<char16_t>(source[i]));
            }
            GlobalUnlock(memory);
            if (length == limit)
                return {};
            std::string result;
            if (!clipboard_detail::utf16_to_utf8(units, result))
                return {};
            return result;
        }
#endif

#if defined(SMO_CLIPBOARD_X11)
        // Resolve against the official Xlib declarations. No X11 ABI structures are
        // redeclared, and an installed X11 runtime is optional even in an X11 build.
        struct XApi
        {
            void* library = nullptr;
#define SMO_X_FUNCTIONS(X)                                                                                             \
    X(XInitThreads);                                                                                                   \
    X(XOpenDisplay);                                                                                                   \
    X(XCloseDisplay);                                                                                                  \
    X(XCreateSimpleWindow);                                                                                            \
    X(XDestroyWindow);                                                                                                 \
    X(XInternAtom);                                                                                                    \
    X(XSetSelectionOwner);                                                                                             \
    X(XGetSelectionOwner);                                                                                             \
    X(XConvertSelection);                                                                                              \
    X(XChangeProperty);                                                                                                \
    X(XDeleteProperty);                                                                                                \
    X(XGetWindowProperty);                                                                                             \
    X(XSendEvent);                                                                                                     \
    X(XFlush);                                                                                                         \
    X(XEventsQueued);                                                                                                  \
    X(XNextEvent);                                                                                                     \
    X(XFree);                                                                                                          \
    X(XSetErrorHandler);
#define SMO_X_MEMBER(name) decltype(&::name) name = nullptr
            SMO_X_FUNCTIONS(SMO_X_MEMBER)
#undef SMO_X_MEMBER
            bool load()
            {
                library = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
                if (!library)
                    return false;
#define SMO_X_LOAD(name)                                                                                               \
    name = reinterpret_cast<decltype(name)>(dlsym(library, #name));                                                    \
    if (!name)                                                                                                         \
    return false
                SMO_X_FUNCTIONS(SMO_X_LOAD)
#undef SMO_X_LOAD
                return true;
            }
            ~XApi()
            {
                if (library)
                    dlclose(library);
            }
        };
#undef SMO_X_FUNCTIONS

        class XClipboard
        {
            struct Request
            {
                bool copy = false;
                std::string text;
                std::mutex mutex;
                std::condition_variable ready;
                bool done = false;
                bool success = false;
                std::atomic<bool> cancelled{false};
            };
            XApi api_;
            Display* display_ = nullptr;
            Window window_ = 0;
            Atom clipboard_ = 0, utf8_ = 0, targets_ = 0, property_ = 0, mime_ = 0;
            std::string owned_text_;
            std::mutex queue_mutex_;
            std::condition_variable initialized_;
            std::deque<std::shared_ptr<Request>> queue_;
            bool initialized = false;
            bool available_ = false;
            // Xlib has a process-global protocol-error callback. Consume only errors
            // on our private connection (e.g. a requestor destroyed its window).
            static inline std::atomic<Display*> error_display_{nullptr};
            static inline std::atomic<XErrorHandler> previous_handler_{nullptr};
            static int on_error(Display* display, XErrorEvent* error)
            {
                if (display == error_display_.load())
                    return 0;
                const auto previous = previous_handler_.load();
                return previous ? previous(display, error) : 0;
            }

            void put_text(Window requestor, Atom property, Atom type, const std::string& text)
            {
                // Even the minimum X11 maximum-request size permits these chunks.
                // This is one ordinary property, not the optional INCR protocol.
                std::size_t offset = 0;
                do
                {
                    const auto bytes = (std::min)(std::size_t{4096}, text.size() - offset);
                    api_.XChangeProperty(
                        display_, requestor, property, type, 8, offset ? PropModeAppend : PropModeReplace,
                        reinterpret_cast<const unsigned char*>(text.data() + offset), static_cast<int>(bytes));
                    offset += bytes;
                } while (offset < text.size());
            }

            void respond(const XSelectionRequestEvent& request)
            {
                XEvent reply{};
                auto& event = reply.xselection;
                event.type = SelectionNotify;
                event.display = display_;
                event.requestor = request.requestor;
                event.selection = request.selection;
                event.target = request.target;
                event.time = request.time;
                event.property = 0;
                const Atom property = request.property ? request.property : request.target;
                if (request.selection == clipboard_ && api_.XGetSelectionOwner(display_, clipboard_) == window_)
                {
                    if (request.target == targets_)
                    {
                        const Atom supported[] = {targets_, utf8_, mime_, XA_STRING};
                        api_.XChangeProperty(display_, request.requestor, property, XA_ATOM, 32, PropModeReplace,
                                             reinterpret_cast<const unsigned char*>(supported), 4);
                        event.property = property;
                    }
                    else if (request.target == utf8_ || request.target == mime_)
                    {
                        put_text(request.requestor, property, request.target, owned_text_);
                        event.property = property;
                    }
                    else if (request.target == XA_STRING)
                    {
                        std::string latin1;
                        if (clipboard_detail::utf8_to_latin1(owned_text_, latin1))
                        {
                            put_text(request.requestor, property, XA_STRING, latin1);
                            event.property = property;
                        }
                    }
                }
                api_.XSendEvent(display_, request.requestor, False, 0, &reply);
                api_.XFlush(display_);
            }

            bool next_event(XEvent& event, std::chrono::steady_clock::time_point deadline)
            {
                while (std::chrono::steady_clock::now() < deadline)
                {
                    if (api_.XEventsQueued(display_, QueuedAlready) > 0)
                    {
                        api_.XNextEvent(display_, &event);
                        return true;
                    }
                    pollfd fd{ConnectionNumber(display_), POLLIN, 0};
                    const int ready = poll(&fd, 1, 5);
                    if (ready < 0 && errno == EINTR)
                        continue;
                    if (ready < 0 || (ready > 0 && (fd.revents & (POLLERR | POLLHUP | POLLNVAL))))
                        return false;
                    if (ready > 0)
                        api_.XEventsQueued(display_, QueuedAfterReading);
                }
                return false;
            }

            bool convert(Atom target, std::string& output, const Request& request)
            {
                // A distinct requestor prevents a late reply to a timed-out conversion
                // from being mistaken for a later request (even for the same target).
                const Window requestor =
                    api_.XCreateSimpleWindow(display_, DefaultRootWindow(display_), 0, 0, 1, 1, 0, 0, 0);
                if (!requestor)
                    return false;
                api_.XConvertSelection(display_, clipboard_, target, property_, requestor, CurrentTime);
                api_.XFlush(display_);
                bool success = false;
                const auto deadline = std::chrono::steady_clock::now() + 350ms;
                XEvent event{};
                while (!request.cancelled && next_event(event, deadline))
                {
                    if (event.type == SelectionRequest)
                    {
                        respond(event.xselectionrequest);
                        continue;
                    }
                    if (event.type == SelectionClear)
                    {
                        if (api_.XGetSelectionOwner(display_, clipboard_) != window_)
                            owned_text_.clear();
                        continue;
                    }
                    if (event.type != SelectionNotify || event.xselection.requestor != requestor ||
                        event.xselection.selection != clipboard_ || event.xselection.target != target)
                        continue;
                    if (event.xselection.property != property_)
                        break;
                    Atom actual_type = 0;
                    int format = 0;
                    unsigned long count = 0, remaining = 0;
                    unsigned char* data = nullptr;
                    const int status = api_.XGetWindowProperty(
                        display_, requestor, property_, 0, static_cast<long>((max_text_bytes + 3) / 4), True,
                        AnyPropertyType, &actual_type, &format, &count, &remaining, &data);
                    if (status == Success && actual_type == target && format == 8 && !remaining &&
                        count <= max_text_bytes && (data || !count))
                    {
                        const std::string bytes(data ? reinterpret_cast<char*>(data) : "", count);
                        output = target == XA_STRING ? clipboard_detail::latin1_to_utf8(bytes) : bytes;
                        success = clipboard_detail::valid_text(output);
                    }
                    if (data)
                        api_.XFree(data);
                    break;
                }
                api_.XDestroyWindow(display_, requestor);
                api_.XFlush(display_);
                return success;
            }

            void execute(const std::shared_ptr<Request>& request)
            {
                bool success = false;
                std::string result;
                if (!request->cancelled)
                {
                    if (request->copy)
                    {
                        owned_text_ = request->text;
                        api_.XSetSelectionOwner(display_, clipboard_, window_, CurrentTime);
                        api_.XFlush(display_);
                        success = api_.XGetSelectionOwner(display_, clipboard_) == window_;
                        if (!success)
                            owned_text_.clear();
                    }
                    else if (api_.XGetSelectionOwner(display_, clipboard_) == window_)
                    {
                        result = owned_text_;
                        success = true;
                    }
                    else if (api_.XGetSelectionOwner(display_, clipboard_) != 0)
                    {
                        success = convert(utf8_, result, *request);
                        if (!success && !request->cancelled)
                            success = convert(mime_, result, *request);
                        if (!success && !request->cancelled)
                            success = convert(XA_STRING, result, *request);
                    }
                }
                std::lock_guard<std::mutex> lock(request->mutex);
                request->success = success;
                if (!request->copy)
                    request->text = success ? std::move(result) : std::string{};
                request->done = true;
                request->ready.notify_all();
            }

            void run()
            {
                bool ok = api_.load() && api_.XInitThreads() != 0;
                if (ok)
                    display_ = api_.XOpenDisplay(nullptr);
                if (display_)
                {
                    error_display_.store(display_);
                    previous_handler_ = api_.XSetErrorHandler(&on_error);
                    window_ = api_.XCreateSimpleWindow(display_, DefaultRootWindow(display_), 0, 0, 1, 1, 0, 0, 0);
                    clipboard_ = api_.XInternAtom(display_, "CLIPBOARD", False);
                    utf8_ = api_.XInternAtom(display_, "UTF8_STRING", False);
                    targets_ = api_.XInternAtom(display_, "TARGETS", False);
                    property_ = api_.XInternAtom(display_, "_SMO_CLIPBOARD_TEXT", False);
                    mime_ = api_.XInternAtom(display_, "text/plain;charset=utf-8", False);
                    ok = window_ && clipboard_ && utf8_ && targets_ && property_ && mime_;
                }
                else
                    ok = false;
                {
                    std::lock_guard<std::mutex> lock(queue_mutex_);
                    available_ = ok;
                    initialized = true;
                }
                initialized_.notify_all();
                if (!ok)
                    return;
                for (;;)
                {
                    std::shared_ptr<Request> request;
                    {
                        std::lock_guard<std::mutex> lock(queue_mutex_);
                        if (!queue_.empty())
                        {
                            request = queue_.front();
                            queue_.pop_front();
                        }
                    }
                    if (request)
                        execute(request);
                    // Bound event batches so hostile request streams cannot starve local calls.
                    for (unsigned count = 0; count < 32; ++count)
                    {
                        XEvent event{};
                        if (!next_event(event, std::chrono::steady_clock::now() + 5ms))
                            break;
                        if (event.type == SelectionRequest)
                            respond(event.xselectionrequest);
                        else if (event.type == SelectionClear &&
                                 api_.XGetSelectionOwner(display_, clipboard_) != window_)
                            owned_text_.clear();
                    }
                }
            }

        public:
            XClipboard()
            {
                std::thread([this] { run(); }).detach();
            }
            bool available()
            {
                std::unique_lock<std::mutex> lock(queue_mutex_);
                initialized_.wait_for(lock, 500ms, [this] { return initialized; });
                return initialized && available_;
            }
            bool submit(bool copy, std::string& text)
            {
                if (!available())
                    return false;
                auto request = std::make_shared<Request>();
                request->copy = copy;
                if (copy)
                    request->text = text;
                {
                    std::lock_guard<std::mutex> lock(queue_mutex_);
                    if (queue_.size() >= 16)
                        return false;
                    queue_.push_back(request);
                }
                std::unique_lock<std::mutex> lock(request->mutex);
                if (!request->ready.wait_for(lock, 1500ms, [&] { return request->done; }))
                {
                    request->cancelled = true;
                    return false;
                }
                if (!copy && request->success)
                    text = std::move(request->text);
                return request->success;
            }
        };

        XClipboard& xclipboard()
        {
            // The worker and Display deliberately live until process exit: X11 text
            // belongs to the owner process, and static teardown must not race its thread.
            static XClipboard* const instance = new XClipboard;
            return *instance;
        }
#endif
    } // namespace

    ClipboardInfo clipboard_info()
    {
#if defined(_WIN32)
        return clipboard_detail::select_backend(true, false, false, false);
#elif defined(SMO_CLIPBOARD_X11)
        return clipboard_detail::select_backend(false, false, xclipboard().available(), osc52_enabled());
#else
        return clipboard_detail::select_backend(false, false, false, osc52_enabled());
#endif
    }

    ClipboardCaps clipboard_caps()
    {
        return clipboard_info().caps;
    }
    ClipboardBackend clipboard_backend()
    {
        return clipboard_info().backend;
    }
    bool clipboard_available()
    {
        const auto caps = clipboard_caps();
        return caps.copy || caps.paste;
    }

    bool clipboard_copy(const std::string& text)
    {
        if (!clipboard_detail::valid_text(text))
            return false;
#if defined(_WIN32)
        return native_copy(text);
#elif defined(SMO_CLIPBOARD_X11)
        if (xclipboard().available())
        {
            std::string value = text;
            return xclipboard().submit(true, value);
        }
#endif
        return osc52_copy(text);
    }

    std::string clipboard_paste()
    {
#if defined(_WIN32)
        return native_paste();
#elif defined(SMO_CLIPBOARD_X11)
        std::string text;
        if (xclipboard().submit(false, text))
            return text;
#endif
        return {};
    }
} // namespace smo
