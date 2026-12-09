#include "InputManager.h"
#include "AppStyle.h"
#include "LanguageManager.h"
#include "RenderWindow.h"
#include "TextEditor.h"
#include <windowsx.h>
#include <string>

bool InputManager::handleKey(const EditorInputEvent& event, TextEditor& editor, RenderWindow& window)
{
    const bool shift = event.shift, ctrl = event.control;
    switch (event.wParam)
    {
    case VK_LEFT: editor.moveLeft(shift, ctrl); break;
    case VK_RIGHT: editor.moveRight(shift, ctrl); break;
    case VK_UP: editor.moveUp(shift); break;
    case VK_DOWN: editor.moveDown(shift); break;
    case VK_HOME: editor.moveHome(shift, ctrl); break;
    case VK_END: editor.moveEnd(shift, ctrl); break;
    case VK_PRIOR: editor.moveRows(-window.visibleRows(), shift); break;
    case VK_NEXT: editor.moveRows(window.visibleRows(), shift); break;
    case VK_DELETE: editor.deleteChar(); break;
    case VK_BACK: editor.backspace(ctrl); break;
    case VK_RETURN: editor.enter(); break;
    case VK_TAB: editor.insertText(std::string(AppStyle::TabSpaces, ' ')); break;
    case 'A': if (ctrl) { editor.selectAll(); break; } return false;
    default: return false;
    }
    return true;
}

bool InputManager::handleCharacter(const EditorInputEvent& event, TextEditor& editor)
{
    // WM_KEYDOWN handles Backspace, Enter, Tab and shortcuts; do not insert their WM_CHAR twice.
    const wchar_t c = static_cast<wchar_t>(event.wParam);
    if (c < 32 || c == 127) { m_highSurrogate = 0; return false; }
    if (c >= 0xD800 && c <= 0xDBFF) { m_highSurrogate = c; return false; }
    wchar_t units[2] = {c, 0};
    int length = 1;
    if (c >= 0xDC00 && c <= 0xDFFF)
    {
        if (!m_highSurrogate) return false;
        units[0] = m_highSurrogate; units[1] = c; length = 2;
    }
    m_highSurrogate = 0;
    char utf8[8] = {};
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, units, length, utf8, sizeof(utf8), nullptr, nullptr);
    if (bytes <= 0) return false;
    editor.insertText(std::string(utf8, bytes));
    return true;
}

void InputManager::extendMouse(TextEditor& editor, RenderWindow& window, bool autoScroll)
{
    const Point point{m_mouseX, m_mouseY};
    const auto position = autoScroll ? window.dragSelectionPoint(point, editor.getDocument()) : window.documentPosition(point, editor.getDocument());
    editor.setCursor(position.row, position.col, true);
}

void InputManager::update(TextEditor& editor, RenderWindow& window, LanguageManager& language)
{
    window.syncViewport(editor.getDocument());
    for (const auto& event : window.takeInput())
    {
        const Point point{GET_X_LPARAM(event.lParam), GET_Y_LPARAM(event.lParam)};
        switch (event.message)
        {
        case WM_LBUTTONDOWN:
        {
            m_selecting = false;
            window.endScrollbarDrag();
            // Menu (including the open submenu) must get priority over editor clicks.
            if (window.menuClick(point, language) || window.scrollbarClick(point) || !window.insideEditor(point)) break;
            const auto position = window.documentPosition(point, editor.getDocument());
            editor.setCursor(position.row, position.col, event.shift);
            m_selecting = true;
            m_mouseX = point.x; m_mouseY = point.y;
            m_lastAutoScroll = GetTickCount64();
            break;
        }
        case WM_MOUSEMOVE:
            if (window.draggingScrollbar()) window.dragScrollbar(point);
            else if (m_selecting)
            {
                m_mouseX = point.x; m_mouseY = point.y;
                if (!window.outsideViewport(point)) extendMouse(editor, window, false);
                else if (GetTickCount64() - m_lastAutoScroll >= 45)
                {
                    extendMouse(editor, window, true);
                    m_lastAutoScroll = GetTickCount64();
                }
            }
            break;
        case WM_LBUTTONUP:
            if (window.draggingScrollbar()) window.dragScrollbar(point);
            else if (m_selecting)
            {
                m_mouseX = point.x; m_mouseY = point.y;
                extendMouse(editor, window, window.outsideViewport(point));
            }
            m_selecting = false;
            window.endScrollbarDrag();
            break;
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
        case WM_KILLFOCUS:
            m_selecting = false;
            m_highSurrogate = 0;
            window.endScrollbarDrag();
            break;
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        {
            const bool horizontal = event.message == WM_MOUSEHWHEEL || event.shift;
            int& pending = horizontal ? m_horizontalWheel : m_verticalWheel;
            const int delta = GET_WHEEL_DELTA_WPARAM(event.wParam);
            pending += event.message == WM_MOUSEHWHEEL ? delta : -delta;
            const int steps = pending / WHEEL_DELTA;
            pending %= WHEEL_DELTA;
            if (horizontal) window.scrollBy(0, steps * 48);
            else
            {
                UINT lines = 3;
                SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
                const int amount = lines == WHEEL_PAGESCROLL ? window.visibleRows() : static_cast<int>(lines);
                window.scrollBy(steps * amount, 0);
            }
            if (m_selecting && !window.outsideViewport({m_mouseX, m_mouseY})) extendMouse(editor, window, false);
            break;
        }
        case WM_KEYDOWN:
            if (handleKey(event, editor, window)) window.ensureCursorVisible(editor);
            break;
        case WM_CHAR:
            if (handleCharacter(event, editor)) window.ensureCursorVisible(editor);
            break;
        }
    }
    if (m_selecting && window.outsideViewport({m_mouseX, m_mouseY}) && GetTickCount64() - m_lastAutoScroll >= 45)
    {
        extendMouse(editor, window, true);
        m_lastAutoScroll = GetTickCount64();
    }
}
