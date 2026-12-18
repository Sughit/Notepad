#include "InputManager.h"
#include "AppStyle.h"
#include "RenderWindow.h"
#include "TextEditor.h"
#include "Utf8.h"
#include <windowsx.h>
#include <cstring>
#include <cstdlib>
#include <algorithm>

namespace
{
    bool copySelection(HWND hwnd, const std::string &text)
    {
        if (text.empty()) return false;
        std::string crlf;
        for (char c : text)
        {
            if (c == '\n') crlf += '\r';
            crlf += c;
        }
        const auto wide = Utf8::toWide(crlf);
        size_t bytes = (wide.size() + 1) * sizeof(wchar_t);
        HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (!block) return false;
        auto data = GlobalLock(block);
        if (!data)
        {
            GlobalFree(block);
            return false;
        }
        std::memcpy(data, wide.c_str(), bytes);
        GlobalUnlock(block);
        bool copied = false;
        if (OpenClipboard(hwnd))
        {
            copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, block);
            CloseClipboard();
        }
        if (!copied) GlobalFree(block);
        return copied;
    }
    std::string readClipboard(HWND hwnd)
    {
        if (!OpenClipboard(hwnd)) return {};
        std::string text;
        HANDLE block = GetClipboardData(CF_UNICODETEXT);
        if (block)
        {
            const auto data = static_cast<const wchar_t *>(GlobalLock(block));
            if (data)
            {
                size_t n = GlobalSize(block) / sizeof(wchar_t);
                const auto end = std::find(data, data + n, L'\0');
                std::wstring normalized;
                for (auto p = data; p < end; ++p)
                {
                    if (*p == L'\r')
                    {
                        if (p + 1 < end && p[1] == L'\n') ++p;
                        normalized += L'\n';
                    }
                    else if (*p == L'\t')
                        normalized.append(AppStyle::TabSpaces, L' ');
                    else
                        normalized += *p;
                }
                GlobalUnlock(block);
                text = Utf8::fromWide(normalized);
            }
        }
        CloseClipboard();
        return text;
    }
    std::string dateTime()
    {
        SYSTEMTIME now{};
        GetLocalTime(&now);
        wchar_t date[128] = {}, time[128] = {};
        GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &now, nullptr, date, 128);
        GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &now, nullptr, time, 128);
        return Utf8::fromWide(std::wstring(time) + L" " + date);
    }
} // namespace
bool InputManager::execute(MenuAction action, TextEditor &editor, RenderWindow &window, LanguageManager &lang)
{
    m_preferredX = -1;
    switch (action.id)
    {
    case Label::Exit:
        window.exit();
        return false;
    case Label::Undo:
    case Label::Redo:
        editor.undo(action.id == Label::Redo);
        break;
    case Label::Cut:
    case Label::Copy:
        if (copySelection(window.handle(), editor.selectedText()) && action.id == Label::Cut)
            editor.erase(false);
        break;
    case Label::Paste:
    case Label::DateTime: {
        auto text = action.id == Label::Paste ? readClipboard(window.handle()) : dateTime();
        if (!text.empty() && !editor.insertText(text))
            MessageBoxW(window.handle(), Utf8::toWide(lang.label(Label::Limit)).c_str(), L"Notepad",
                        MB_OK | MB_ICONWARNING);
        break;
    }
    case Label::DeleteText:
        editor.erase(false);
        break;
    case Label::SelectAll:
        editor.selectAll();
        break;
    case Label::Language:
        lang.select(action.index);
        return false;
    case Label::Count:
        return false;
    default:
        window.applyView(action.id, action.index);
    }
    return true;
}
bool InputManager::handleKey(const EditorInputEvent &event, TextEditor &editor, RenderWindow &window,
                             LanguageManager &lang)
{
    bool shift = event.shift, ctrl = event.control;
    auto key = event.wParam;
    window.closeMenu();
    if (ctrl)
    {
        switch (key)
        {
        case 'A':
            return execute({Label::SelectAll}, editor, window, lang);
        case 'C':
            return execute({Label::Copy}, editor, window, lang);
        case 'X':
            return execute({Label::Cut}, editor, window, lang);
        case 'V':
            return execute({Label::Paste}, editor, window, lang);
        case 'Z':
            return execute({shift ? Label::Redo : Label::Undo}, editor, window, lang);
        case 'Y':
            return execute({Label::Redo}, editor, window, lang);
        case VK_ADD:
        case VK_OEM_PLUS:
            return execute({Label::ZoomIn}, editor, window, lang);
        case VK_SUBTRACT:
        case VK_OEM_MINUS:
            return execute({Label::ZoomOut}, editor, window, lang);
        case '0':
            return execute({Label::ResetZoom}, editor, window, lang);
        }
    }
    if (key == VK_UP || key == VK_DOWN || key == VK_PRIOR || key == VK_NEXT)
    {
        int delta = (key == VK_UP || key == VK_PRIOR) ? -1 : 1;
        if (key == VK_PRIOR || key == VK_NEXT) delta *= window.visibleRows();
        auto p = window.navigate(editor.getCursor().position(), delta, m_preferredX);
        editor.setCursor(p.row, p.col, shift);
        return true;
    }
    m_preferredX = -1;
    switch (key)
    {
    case VK_LEFT:
        editor.moveLeft(shift, ctrl);
        break;
    case VK_RIGHT:
        editor.moveRight(shift, ctrl);
        break;
    case VK_HOME:
    case VK_END: {
        bool home = key == VK_HOME;
        if (ctrl)
        {
            auto &doc = editor.getDocument();
            int last = doc.getLines() - 1;
            editor.setCursor(home ? 0 : last, home ? 0 : doc.getLineLength(last), shift);
        }
        else
        {
            auto p = window.navigate(editor.getCursor().position(), home ? -1 : 1, m_preferredX, true);
            editor.setCursor(p.row, p.col, shift);
        }
        break;
    }
    case VK_DELETE:
    case VK_BACK:
        editor.erase(key == VK_BACK, ctrl);
        break;
    case VK_RETURN:
        if (!editor.insertText("\n")) MessageBeep(MB_ICONWARNING);
        break;
    case VK_TAB:
        if (!editor.insertText(std::string(AppStyle::TabSpaces, ' '))) MessageBeep(MB_ICONWARNING);
        break;
    case VK_F5:
        return execute({Label::DateTime}, editor, window, lang);
    default:
        return false;
    }
    return true;
}
bool InputManager::handleCharacter(const EditorInputEvent &event, TextEditor &editor)
{
    wchar_t c = static_cast<wchar_t>(event.wParam);
    if (c < 32 || c == 127 || event.control)
    {
        m_highSurrogate = 0;
        return false;
    }
    if (c >= 0xD800 && c <= 0xDBFF)
    {
        m_highSurrogate = c;
        return false;
    }
    std::wstring units;
    if (c >= 0xDC00 && c <= 0xDFFF)
    {
        if (!m_highSurrogate) return false;
        units += m_highSurrogate;
    }
    m_highSurrogate = 0;
    switch (c)
    {
    case 0x015E:
        c = 0x0218;
        break;
    case 0x015F:
        c = 0x0219;
        break;
    case 0x0162:
        c = 0x021A;
        break;
    case 0x0163:
        c = 0x021B;
        break;
    }
    units += c;
    auto text = Utf8::fromWide(units);
    if (text.empty()) return false;
    if (!editor.insertText(text)) MessageBeep(MB_ICONWARNING);
    return true;
}
void InputManager::extendMouse(TextEditor &editor, RenderWindow &window, bool autoScroll)
{
    const Point point{m_mouseX, m_mouseY};
    const auto position =
        autoScroll ? window.dragSelectionPoint(point, editor.getDocument()) : window.documentPosition(point);
    editor.setCursor(position.row, position.col, true);
}

void InputManager::update(TextEditor &editor, RenderWindow &window, LanguageManager &language)
{
    window.syncViewport(editor.getDocument());
    for (const auto &event : window.takeInput())
    {
        const Point point{GET_X_LPARAM(event.lParam), GET_Y_LPARAM(event.lParam)};
        switch (event.message)
        {
        case WM_CLOSE:
            window.exit();
            return;
        case WM_LBUTTONDBLCLK:
        case WM_LBUTTONDOWN: {
            m_selecting = false;
            window.endScrollbarDrag();
            m_preferredX = -1;
            MenuAction action;
            if (window.menuClick(point, language, action))
            {
                m_lastClick = 0;
                if (execute(action, editor, window, language)) window.ensureCursorVisible(editor);
                break;
            }
            if (window.scrollbarClick(point) || !window.insideEditor(point)) break;
            auto now = GetTickCount64();
            bool twice = event.message == WM_LBUTTONDBLCLK ||
                         (m_lastClick && now - m_lastClick <= GetDoubleClickTime() &&
                          2 * std::abs(point.x - m_clickPoint.x) <= GetSystemMetrics(SM_CXDOUBLECLK) &&
                          2 * std::abs(point.y - m_clickPoint.y) <= GetSystemMetrics(SM_CYDOUBLECLK));
            m_clickPoint = point;
            m_lastClick = twice ? 0 : now;
            const auto position = window.documentPosition(point, twice);
            if (twice)
            {
                editor.selectWord(position);
                break;
            }
            editor.setCursor(position.row, position.col, event.shift);
            m_selecting = true;
            m_mouseX = point.x;
            m_mouseY = point.y;
            m_lastAutoScroll = GetTickCount64();
            break;
        }
        case WM_MOUSEMOVE:
            if (window.draggingScrollbar())
                window.dragScrollbar(point);
            else if (m_selecting)
            {
                m_mouseX = point.x;
                m_mouseY = point.y;
                if (!window.outsideViewport(point))
                    extendMouse(editor, window, false);
                else if (GetTickCount64() - m_lastAutoScroll >= 45)
                {
                    extendMouse(editor, window, true);
                    m_lastAutoScroll = GetTickCount64();
                }
            }
            break;
        case WM_LBUTTONUP:
            if (window.draggingScrollbar())
                window.dragScrollbar(point);
            else if (m_selecting)
            {
                m_mouseX = point.x;
                m_mouseY = point.y;
                extendMouse(editor, window, window.outsideViewport(point));
            }
            m_selecting = false;
            window.endScrollbarDrag();
            break;
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
        case WM_KILLFOCUS:
            if (event.message == WM_KILLFOCUS) window.closeMenu();
            m_selecting = false;
            m_highSurrogate = 0;
            window.endScrollbarDrag();
            break;
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL: {
            const bool horizontal = event.message == WM_MOUSEHWHEEL || event.shift;
            int &pending = horizontal ? m_horizontalWheel : m_verticalWheel;
            const int delta = GET_WHEEL_DELTA_WPARAM(event.wParam);
            pending += event.message == WM_MOUSEHWHEEL ? delta : -delta;
            const int steps = pending / WHEEL_DELTA;
            pending %= WHEEL_DELTA;
            if (horizontal)
                window.scrollBy(0, steps * 48);
            else
            {
                UINT lines = 3;
                SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
                const int amount = lines == WHEEL_PAGESCROLL ? window.visibleRows() : static_cast<int>(lines);
                window.scrollBy(steps * amount, 0);
            }
            if (m_selecting && !window.outsideViewport({m_mouseX, m_mouseY}))
                extendMouse(editor, window, false);
            break;
        }
        case WM_KEYDOWN:
            if (handleKey(event, editor, window, language)) window.ensureCursorVisible(editor);
            break;
        case WM_CHAR:
            if (handleCharacter(event, editor)) window.ensureCursorVisible(editor);
            break;
        }
    }
    if (m_selecting && window.outsideViewport({m_mouseX, m_mouseY}) &&
        GetTickCount64() - m_lastAutoScroll >= 45)
    {
        extendMouse(editor, window, true);
        m_lastAutoScroll = GetTickCount64();
    }
}
