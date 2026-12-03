#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <richedit.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>
#include "ext.h"
#include "ext_obex.h"
#include "ext_dictionary.h"
#include "ext_dictobj.h"

namespace {
using Microsoft::WRL::ComPtr;
constexpr wchar_t windowClass[] = L"LyricsNotepadMaxWindow";
constexpr wchar_t fontName[] = L"Microsoft YaHei UI";
constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN;
constexpr DWORD extendedStyle = WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE;
constexpr UINT renderSizeMessage = WM_APP + 1;

enum class Shape { rectangle, text, disc, ring, line, triangle, roundedRectangle };

struct Command {
    Shape shape;
    std::array<float, 4> position;
    UINT32 color;
    float weight;
    std::wstring text;
    std::optional<float> rowCenter{};
    ComPtr<IDWriteTextLayout> textLayout{};
    float baseline = 0;
};

void createTextLayout(IDWriteFactory& writing, D2D1_SIZE_F size, Command& command)
{
    if (command.text.empty()) return;
    ComPtr<IDWriteTextFormat> format;
    if (FAILED(writing.CreateTextFormat(fontName, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                       DWRITE_FONT_STRETCH_NORMAL, command.weight, L"", format.GetAddressOf()))) return;
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    ComPtr<IDWriteTextLayout> layout;
    if (FAILED(writing.CreateTextLayout(command.text.data(), static_cast<UINT32>(command.text.size()), format.Get(),
                                       size.width, size.height, layout.GetAddressOf()))) return;
    DWRITE_LINE_METRICS metrics{};
    UINT32 count = 0;
    if (FAILED(layout->GetLineMetrics(&metrics, 1, &count))) return;
    command.baseline = metrics.baseline;
    command.textLayout = std::move(layout);
}

void centerRowContents(std::vector<Command>& commands)
{
    auto first = commands.begin();
    while (first != commands.end()) {
        if (!first->rowCenter) {
            ++first;
            continue;
        }

        auto last = first;
        float top = std::numeric_limits<float>::infinity();
        float bottom = -top;
        do {
            const auto& command = *last++;
            if (command.textLayout) {
                DWRITE_OVERHANG_METRICS ink{};
                if (SUCCEEDED(command.textLayout->GetOverhangMetrics(&ink))) {
                    const float origin = command.position[1] - command.baseline;
                    const float inkTop = origin - ink.top;
                    const float inkBottom = origin + command.textLayout->GetMaxHeight() + ink.bottom;
                    if (inkBottom > inkTop) {
                        top = std::min(top, inkTop);
                        bottom = std::max(bottom, inkBottom);
                    }
                }
            } else if (command.shape == Shape::line) {
                const float halfStroke = command.weight / 2;
                top = std::min(top, std::min(command.position[1], command.position[3]) - halfStroke);
                bottom = std::max(bottom, std::max(command.position[1], command.position[3]) + halfStroke);
            }
        } while (last != commands.end() && last->rowCenter == first->rowCenter);

        if (bottom > top) {
            const float shift = *first->rowCenter - (top + bottom) / 2;
            for (auto item = first; item != last; ++item) {
                item->position[1] += shift;
                if (item->shape == Shape::line) item->position[3] += shift;
            }
        }
        first = last;
    }
}

class Window;

struct External {
    t_object object;
    void* outlet;
    t_qelem* openRequest;
    Window* window;
};

t_class* externalClass;

class PerMonitorScope {
public:
    PerMonitorScope() : previous_(SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {}
    ~PerMonitorScope() { if (previous_) SetThreadDpiAwarenessContext(previous_); }
    PerMonitorScope(const PerMonitorScope&) = delete;
    PerMonitorScope& operator=(const PerMonitorScope&) = delete;

private:
    DPI_AWARENESS_CONTEXT previous_;
};

std::wstring fromUtf8(const char* text)
{
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0);
    if (length < 2) return {};
    std::wstring result(length, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, result.data(), length);
    result.pop_back();
    return result;
}

std::string toUtf8(const wchar_t* text)
{
    const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (length < 2) return {};
    std::string result(length, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), length, nullptr, nullptr);
    result.pop_back();
    return result;
}

COLORREF editorColor(UINT32 rgb)
{
    return RGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
}

class Window {
public:
    explicit Window(External* external) : external_(external)
    {
        dictobj_register(editorValue_, &editorValueName_);
    }

    ~Window()
    {
        external_ = nullptr;
        if (window_) DestroyWindow(window_);
        object_free(editorValue_);
    }

    void open()
    {
        if (window_) {
            ShowWindow(window_, SW_SHOWNOACTIVATE);
            if (isEditing()) focusEditor();
            else focusOwner();
            return;
        }

        PerMonitorScope perMonitor;
        const HWND foreground = GetForegroundWindow();
        DWORD pid = 0;
        GetWindowThreadProcessId(foreground, &pid);
        const HWND owner = pid == GetCurrentProcessId() ? GetAncestor(foreground, GA_ROOTOWNER) : nullptr;
        const HMONITOR monitor = MonitorFromWindow(owner, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO monitorInfo{};
        monitorInfo.cbSize = sizeof(monitorInfo);
        if (!GetMonitorInfoW(monitor, &monitorInfo)) return;

        const UINT initialDpi = owner ? GetDpiForWindow(owner) : GetDpiForSystem();
        auto bounds = savedBounds_;
        if (IsRectEmpty(&bounds)) {
            bounds = {0, 0, MulDiv(400, initialDpi, 96), MulDiv(600, initialDpi, 96)};
            AdjustWindowRectExForDpi(&bounds, style, FALSE, extendedStyle, initialDpi);
            const RECT work = monitorInfo.rcWork;
            OffsetRect(&bounds, (work.left + work.right - bounds.left - bounds.right) / 2,
                       (work.top + work.bottom - bounds.top - bounds.bottom) / 2);
        } else if (!MonitorFromRect(&bounds, MONITOR_DEFAULTTONULL)) {
            OffsetRect(&bounds, monitorInfo.rcWork.left - bounds.left, monitorInfo.rcWork.top - bounds.top);
        }

        HWND handle = CreateWindowExW(extendedStyle, windowClass, L"Lyrics Notepad", style,
                                      bounds.left, bounds.top, bounds.right - bounds.left, bounds.bottom - bounds.top,
                                      owner, nullptr, module(), this);
        if (!handle) {
            object_error(&external_->object, "Could not open the Lyrics Notepad window (%lu).", GetLastError());
            return;
        }
        applyTheme();
        signal("popup_opened");
        publishSize();
        ShowWindow(handle, SW_SHOWNOACTIVATE);
        focusOwner();
    }

    void setFrame(std::vector<Command> commands, UINT32 foreground, UINT32 background)
    {
        const bool recolorEditor = foreground_ != foreground || background_ != background;
        if (!writing_) {
            DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                reinterpret_cast<IUnknown**>(writing_.GetAddressOf()));
        }
        if (writing_) {
            for (auto& command : commands) {
                if (command.shape == Shape::text) createTextLayout(*writing_.Get(), clientSize_, command);
            }
        }
        centerRowContents(commands);
        commands_ = std::move(commands);
        foreground_ = foreground;
        background_ = background;
        if (window_) {
            if (recolorEditor) applyTheme();
            InvalidateRect(window_, nullptr, FALSE);
        }
    }

    void beginEdit(const wchar_t* text, bool wholeDocument)
    {
        if (!window_) return;
        if (!editor_ && !createEditor()) {
            object_error(&external_->object, "Could not open the lyrics editor.");
            signal("editor_failed");
            return;
        }
        updatingEditor_ = true;
        std::wstring paragraphs(text);
        std::replace(paragraphs.begin(), paragraphs.end(), L'\n', L'\r');
        SetWindowTextW(editor_, paragraphs.c_str());
        updateEditorSize();
        ShowWindow(editor_, SW_SHOWNA);
        setReadingMode(false);
        focusEditor();
        SendMessageW(editor_, EM_SETSEL, wholeDocument ? 0 : -1, -1);
        updatingEditor_ = false;
    }

    void endEdit()
    {
        if (!isEditing()) return;
        const bool hadFocus = GetForegroundWindow() == window_;
        setReadingMode(true);
        ShowWindow(editor_, SW_HIDE);
        if (hadFocus) focusOwner();
    }

    static HMODULE module()
    {
        HMODULE handle = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           windowClass, &handle);
        return handle;
    }

    static LRESULT CALLBACK dispatch(HWND handle, UINT message, WPARAM wParam, LPARAM lParam)
    {
        auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(handle, GWLP_USERDATA));
        if (message == WM_NCCREATE) {
            self = static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
            self->window_ = handle;
            self->dpi_ = GetDpiForWindow(handle);
            SetWindowLongPtrW(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        return self ? self->handleMessage(message, wParam, lParam) : DefWindowProcW(handle, message, wParam, lParam);
    }

private:
    bool isEditing() const
    {
        return editor_ && (GetWindowLongPtrW(editor_, GWL_STYLE) & WS_VISIBLE) != 0;
    }

    void setReadingMode(bool reading)
    {
        const auto current = GetWindowLongPtrW(window_, GWL_EXSTYLE);
        const auto noActivate = static_cast<LONG_PTR>(WS_EX_NOACTIVATE);
        SetWindowLongPtrW(window_, GWL_EXSTYLE, reading ? current | noActivate : current & ~noActivate);
    }

    void focusEditor() const
    {
        SetForegroundWindow(window_);
        SetFocus(editor_);
    }

    void focusOwner() const
    {
        const HWND owner = GetWindow(window_, GW_OWNER);
        if (owner && GetForegroundWindow() != owner) SetForegroundWindow(owner);
    }

    LRESULT handleMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message) {
        case WM_GETMINMAXINFO: {
            RECT minimum{0, 0, pixels(256), pixels(144)};
            AdjustWindowRectExForDpi(&minimum, style, FALSE, extendedStyle, dpi_);
            auto* limits = reinterpret_cast<MINMAXINFO*>(lParam);
            limits->ptMinTrackSize = {minimum.right - minimum.left, minimum.bottom - minimum.top};
            return 0;
        }
        case WM_DPICHANGED: {
            dpi_ = HIWORD(wParam);
            const auto& rect = *reinterpret_cast<RECT*>(lParam);
            if (target_) target_->SetDpi(static_cast<float>(dpi_), static_cast<float>(dpi_));
            SetWindowPos(window_, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            updateEditorFont();
            resize();
            return 0;
        }
        case WM_SIZE:
            if (wParam != SIZE_MINIMIZED) resize();
            return 0;
        case renderSizeMessage:
            resizePending_ = false;
            publishSize();
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT paint;
            BeginPaint(window_, &paint);
            draw();
            EndPaint(window_, &paint);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_MOUSEACTIVATE:
            return isEditing() ? MA_ACTIVATE : MA_NOACTIVATE;
        case WM_NCLBUTTONDOWN:
            if (!isEditing() && wParam != HTCLOSE) focusOwner();
            return DefWindowProcW(window_, message, wParam, lParam);
        case WM_LBUTTONDOWN:
            if (!isEditing()) focusOwner();
            SetCapture(window_);
            pointer("click", lParam);
            return 0;
        case WM_LBUTTONDBLCLK:
            SetCapture(window_);
            pointer("double_click", lParam);
            return 0;
        case WM_MOUSEMOVE:
            if (wParam & MK_LBUTTON) pointer("drag", lParam, 1);
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == window_) ReleaseCapture();
            return 0;
        case WM_CAPTURECHANGED:
            signal("drag_end");
            return 0;
        case WM_MOUSEWHEEL: {
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            ScreenToClient(window_, &point);
            coordinates("wheel", point.x, point.y, GET_WHEEL_DELTA_WPARAM(wParam) / static_cast<float>(WHEEL_DELTA));
            return 0;
        }
        case WM_COMMAND:
            if (reinterpret_cast<HWND>(lParam) == editor_ && HIWORD(wParam) == EN_CHANGE && !updatingEditor_) sendEdit();
            return 0;
        case WM_EXITSIZEMOVE:
            if (!isEditing() && GetForegroundWindow() == window_) focusOwner();
            return 0;
        case WM_CLOSE:
            GetWindowRect(window_, &savedBounds_);
            signal("popup_closed");
            if (GetForegroundWindow() == window_) focusOwner();
            DestroyWindow(window_);
            return 0;
        case WM_NCDESTROY: {
            const HWND handle = window_;
            brush_.Reset();
            target_.Reset();
            commands_.clear();
            window_ = editor_ = nullptr;
            clientSize_ = {};
            resizePending_ = false;
            SetWindowLongPtrW(handle, GWLP_USERDATA, 0);
            return DefWindowProcW(handle, message, wParam, lParam);
        }
        default:
            return DefWindowProcW(window_, message, wParam, lParam);
        }
    }

    int pixels(int value) const { return MulDiv(value, dpi_, 96); }

    float dips(long value) const { return value * 96.0f / dpi_; }

    void signal(const char* message)
    {
        if (external_) outlet_anything(external_->outlet, gensym(message), 0, nullptr);
    }

    void coordinates(const char* message, long x, long y, float extra = 0)
    {
        if (!external_) return;
        t_atom atoms[3];
        atom_setfloat(atoms, dips(x));
        atom_setfloat(atoms + 1, dips(y));
        atom_setfloat(atoms + 2, extra);
        outlet_anything(external_->outlet, gensym(message), 3, atoms);
    }

    void pointer(const char* message, LPARAM position, float extra = 0)
    {
        coordinates(message, GET_X_LPARAM(position), GET_Y_LPARAM(position), extra);
    }

    void publishSize()
    {
        RECT client{};
        if (!window_ || !GetClientRect(window_, &client) || client.right <= 0 || client.bottom <= 0) return;
        const auto size = D2D1::SizeF(dips(client.right), dips(client.bottom));
        if (size.width == clientSize_.width && size.height == clientSize_.height) return;
        clientSize_ = size;
        coordinates("resize", client.right, client.bottom);
    }

    void resize()
    {
        RECT client{};
        if (!GetClientRect(window_, &client)) return;
        if (target_ && client.right > 0 && client.bottom > 0) {
            const auto size = D2D1::SizeU(client.right, client.bottom);
            const auto current = target_->GetPixelSize();
            if ((size.width != current.width || size.height != current.height) && FAILED(target_->Resize(size))) {
                brush_.Reset();
                target_.Reset();
            }
        }
        updateEditorSize();
        if (!resizePending_) resizePending_ = PostMessageW(window_, renderSizeMessage, 0, 0) != FALSE;
        InvalidateRect(window_, nullptr, FALSE);
    }

    bool createEditor()
    {
        static HMODULE richEdit = LoadLibraryExW(L"Msftedit.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!richEdit) return false;
        editor_ = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
                                  WS_CHILD | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN,
                                  0, 0, 0, 0, window_, nullptr, module(), nullptr);
        if (!editor_) return false;
        SendMessageW(editor_, EM_SETTEXTMODE, TM_PLAINTEXT, 0);
        SendMessageW(editor_, EM_EXLIMITTEXT, 0, 0x7ffffffe);
        SendMessageW(editor_, EM_SETEVENTMASK, 0, ENM_CHANGE);
        applyTheme();
        updateEditorFont();
        return true;
    }

    void applyTheme()
    {
        const BOOL dark = ((background_ >> 16) + ((background_ >> 8) & 255) + (background_ & 255)) < 384;
        DwmSetWindowAttribute(window_, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
        if (!editor_) return;
        SendMessageW(editor_, EM_SETBKGNDCOLOR, 0, editorColor(background_));
        updateEditorFont();
    }

    void updateEditorFont()
    {
        if (!editor_) return;
        const bool wasUpdating = updatingEditor_;
        updatingEditor_ = true;
        CHARFORMAT2W format{};
        format.cbSize = sizeof(format);
        format.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR;
        format.yHeight = 270; // 18 DIPs in twips.
        format.crTextColor = editorColor(foreground_);
        wcscpy_s(format.szFaceName, fontName);
        SendMessageW(editor_, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&format));
        updatingEditor_ = wasUpdating;
    }

    void updateEditorSize()
    {
        if (!editor_) return;
        RECT bounds{};
        GetClientRect(window_, &bounds);
        MoveWindow(editor_, pixels(12), pixels(12), std::max(1L, bounds.right - pixels(24)),
                   std::max(1L, bounds.bottom - pixels(70)), TRUE);
    }

    void sendEdit()
    {
        if (!external_) return;
        std::wstring text(GetWindowTextLengthW(editor_) + 1, L'\0');
        GetWindowTextW(editor_, text.data(), static_cast<int>(text.size()));
        const auto utf8 = toUtf8(text.c_str());
        dictionary_appendstring(editorValue_, gensym("text"), utf8.c_str());
        t_atom atom;
        atom_setsym(&atom, editorValueName_);
        outlet_anything(external_->outlet, gensym("dictionary"), 1, &atom);
    }

    bool prepareTarget()
    {
        if (target_) return true;
        if (!drawing_ && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, drawing_.GetAddressOf()))) return false;
        RECT client{};
        GetClientRect(window_, &client);
        if (client.right <= 0 || client.bottom <= 0) return false;
        const float dpi = static_cast<float>(dpi_);
        const auto properties = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                              D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_IGNORE), dpi, dpi);
        const auto hwnd = D2D1::HwndRenderTargetProperties(window_, D2D1::SizeU(client.right, client.bottom));
        if (FAILED(drawing_->CreateHwndRenderTarget(properties, hwnd, target_.GetAddressOf()))) return false;
        if (FAILED(target_->CreateSolidColorBrush(D2D1::ColorF(0u), brush_.GetAddressOf()))) {
            target_.Reset();
            return false;
        }
        return true;
    }

    void drawTriangle(float x, float y, float baseX, float halfHeight)
    {
        if (!triangle_) {
            ComPtr<ID2D1PathGeometry> shape;
            ComPtr<ID2D1GeometrySink> path;
            if (FAILED(drawing_->CreatePathGeometry(shape.GetAddressOf())) ||
                FAILED(shape->Open(path.GetAddressOf()))) return;
            path->BeginFigure(D2D1::Point2F(0, -1), D2D1_FIGURE_BEGIN_FILLED);
            path->AddLine(D2D1::Point2F(1, 0));
            path->AddLine(D2D1::Point2F(0, 1));
            path->EndFigure(D2D1_FIGURE_END_CLOSED);
            if (FAILED(path->Close())) return;
            triangle_ = std::move(shape);
        }
        target_->SetTransform(D2D1::Matrix3x2F(x - baseX, 0, 0, halfHeight, baseX, y));
        target_->FillGeometry(triangle_.Get(), brush_.Get());
        target_->SetTransform(D2D1::Matrix3x2F::Identity());
    }

    void draw()
    {
        if (!prepareTarget()) return;
        target_->BeginDraw();
        target_->Clear(D2D1::ColorF(background_));
        const auto align = [this](float distance) {
            const float scale = dpi_ / 96.0f;
            return std::round(distance * scale) / scale;
        };
        for (const auto& command : commands_) {
            brush_->SetColor(D2D1::ColorF(command.color));
            const auto& [x, y, a, b] = command.position;
            switch (command.shape) {
            case Shape::rectangle:
                target_->FillRectangle(D2D1::RectF(align(x), align(y), align(x + a), align(y + b)), brush_.Get());
                break;
            case Shape::text:
                if (command.textLayout) {
                    target_->DrawTextLayout(D2D1::Point2F(x, y - command.baseline), command.textLayout.Get(), brush_.Get());
                }
                break;
            case Shape::disc:
                target_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), a, a), brush_.Get());
                break;
            case Shape::ring:
                target_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), a, a), brush_.Get(), command.weight);
                break;
            case Shape::line:
                target_->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(a, b), brush_.Get(), command.weight);
                break;
            case Shape::triangle:
                drawTriangle(x, y, a, b);
                break;
            case Shape::roundedRectangle: {
                const float left = align(x);
                const float top = align(y);
                const auto bounds = D2D1::RectF(left, top, left + align(a), top + align(b));
                target_->FillRoundedRectangle(D2D1::RoundedRect(bounds, command.weight, command.weight), brush_.Get());
                break;
            }
            }
        }
        if (target_->EndDraw() == D2DERR_RECREATE_TARGET) {
            brush_.Reset();
            target_.Reset();
            InvalidateRect(window_, nullptr, FALSE);
        }
    }

    External* external_;
    t_dictionary* editorValue_ = dictionary_new();
    t_symbol* editorValueName_ = nullptr;
    HWND window_ = nullptr;
    HWND editor_ = nullptr;
    UINT dpi_ = 96;
    RECT savedBounds_{};
    D2D1_SIZE_F clientSize_{};
    bool updatingEditor_ = false;
    bool resizePending_ = false;
    UINT32 foreground_ = 0xb3b3b3;
    UINT32 background_ = 0x242424;
    std::vector<Command> commands_;
    ComPtr<ID2D1Factory> drawing_;
    ComPtr<ID2D1PathGeometry> triangle_;
    ComPtr<IDWriteFactory> writing_;
    ComPtr<ID2D1HwndRenderTarget> target_;
    ComPtr<ID2D1SolidColorBrush> brush_;
};

void openWindow(External* self)
{
    self->window->open();
}

void requestOpen(External* self)
{
    qelem_set(self->openRequest);
}

void showEditor(External* self, t_symbol* name, t_atom_long wholeDocument)
{
    auto* dictionary = dictobj_findregistered_retain(name);
    if (!dictionary) return;
    const char* text = nullptr;
    if (!dictionary_getstring(dictionary, gensym("text"), &text) && text) {
        self->window->beginEdit(fromUtf8(text).c_str(), wholeDocument != 0);
    }
    dictobj_release(dictionary);
}

void hideEditor(External* self)
{
    self->window->endEdit();
}

void frame(External* self, t_symbol* name)
{
    auto* dictionary = dictobj_findregistered_retain(name);
    if (!dictionary) return;
    t_atom_long foreground = 0;
    t_atom_long background = 0;
    dictionary_getlong(dictionary, gensym("foreground"), &foreground);
    dictionary_getlong(dictionary, gensym("background"), &background);

    std::vector<Command> commands;
    long count = 0;
    t_atom* rows = nullptr;
    if (!dictionary_getatoms(dictionary, gensym("commands"), &count, &rows)) {
        commands.reserve(count);
        for (long index = 0; index < count; ++index) {
            const auto* row = static_cast<t_dictionary*>(atom_getobj(rows + index));
            if (!row) continue;
            long fieldCount = 0;
            t_atom* fields = nullptr;
            if (dictionary_getatoms(row, gensym("position"), &fieldCount, &fields) || fieldCount != 4) continue;
            t_atom_long shape = 0;
            t_atom_long color = 0;
            double weight = 0;
            dictionary_getlong(row, gensym("shape"), &shape);
            dictionary_getlong(row, gensym("color"), &color);
            dictionary_getfloat(row, gensym("weight"), &weight);
            Command command{static_cast<Shape>(shape), {}, static_cast<UINT32>(color), static_cast<float>(weight), {}};
            double rowCenter = 0;
            if (!dictionary_getfloat(row, gensym("rowCenter"), &rowCenter)) command.rowCenter = static_cast<float>(rowCenter);
            for (size_t axis = 0; axis < command.position.size(); ++axis) {
                command.position[axis] = static_cast<float>(atom_getfloat(fields + axis));
            }
            if (command.shape == Shape::text) {
                const char* text = nullptr;
                if (!dictionary_getstring(row, gensym("text"), &text) && text) command.text = fromUtf8(text);
            }
            commands.push_back(std::move(command));
        }
    }
    dictobj_release(dictionary);
    self->window->setFrame(std::move(commands), static_cast<UINT32>(foreground), static_cast<UINT32>(background));
}

void freeExternal(External* self)
{
    qelem_free(self->openRequest);
    delete self->window;
}

void* newExternal()
{
    auto* self = static_cast<External*>(object_alloc(externalClass));
    if (self) {
        self->outlet = outlet_new(self, nullptr);
        self->openRequest = qelem_new(self, reinterpret_cast<method>(openWindow));
        self->window = new Window(self);
    }
    return self;
}
} // namespace

void ext_main(void*)
{
    WNDCLASSW type{};
    type.style = CS_DBLCLKS;
    type.lpfnWndProc = Window::dispatch;
    type.hInstance = Window::module();
    type.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    type.lpszClassName = windowClass;
    RegisterClassW(&type);

    auto* object = class_new("lyrics-notepad-window-v7", reinterpret_cast<method>(newExternal),
                             reinterpret_cast<method>(freeExternal), sizeof(External), nullptr, 0);
    class_addmethod(object, reinterpret_cast<method>(requestOpen), "open", 0);
    class_addmethod(object, reinterpret_cast<method>(frame), "dictionary", A_SYM, 0);
    class_addmethod(object, reinterpret_cast<method>(showEditor), "edit", A_SYM, A_LONG, 0);
    class_addmethod(object, reinterpret_cast<method>(hideEditor), "finish_edit", 0);
    class_register(CLASS_BOX, object);
    externalClass = object;
}
