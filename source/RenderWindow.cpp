#include "RenderWindow.h"
#include "AppStyle.h"
#include "LanguageManager.h"
#include "TextEditor.h"
#include "Utf8.h"
#include <graphics.h>
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <windowsx.h>

namespace
{
    const wchar_t *const WindowProperty = L"Notepad.RenderWindow.Input";

    int bound(int value, int lo, int hi)
    {
        return std::max(lo, std::min(value, hi));
    }

    bool contains(const RECT &r, Point p)
    {
        return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom;
    }

    int scale(int value, int numerator, int denominator)
    {
        return denominator > 0 ? static_cast<int>(static_cast<long long>(value) * numerator / denominator)
                               : 0;
    }
} // namespace

RenderWindow::RenderWindow(int width, int height)
{
    std::string title = "Notepad " + std::to_string(GetCurrentProcessId());
    initwindow(width, height, &title[0], 0, 0, false);
    m_window = FindWindowA(nullptr, title.c_str());
    if (!m_window)
    {
        throw std::runtime_error("Could not find Notepad window");
    }
    SetWindowTextW(m_window, L"Notepad");
    LONG_PTR style = GetWindowLongPtr(m_window, GWL_STYLE);
    SetWindowLongPtr(m_window, GWL_STYLE, style | WS_THICKFRAME | WS_MAXIMIZEBOX);
    SetWindowPos(m_window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    m_text = std::make_unique<TextRenderer>(m_window);

    // WinBGIm owns the message loop; intercept input without creating another loop.
    m_originalProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(m_window, GWLP_WNDPROC));
    if (!m_originalProc || !SetPropW(m_window, WindowProperty, this))
        throw std::runtime_error("Could not attach Notepad input");
    SetLastError(0);
    if (!SetWindowLongPtrW(m_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&RenderWindow::windowProc)) &&
        GetLastError())
    {
        RemovePropW(m_window, WindowProperty);
        throw std::runtime_error("Could not install Notepad input procedure");
    }
}

RenderWindow::~RenderWindow()
{
    if (IsWindow(m_window))
    {
        if (m_originalProc)
            SetWindowLongPtrW(m_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(m_originalProc));
        RemovePropW(m_window, WindowProperty);
    }
    m_text.reset();
    closegraph();
}

LRESULT CALLBACK RenderWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto *self = static_cast<RenderWindow *>(GetPropW(hwnd, WindowProperty));
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    switch (message)
    {
    case WM_GETMINMAXINFO: {
        auto info = reinterpret_cast<MINMAXINFO *>(lParam);
        info->ptMinTrackSize.x = 550;
        info->ptMinTrackSize.y = AppStyle::MenuHeight + 13 * AppStyle::SubMenuRowHeight +
                                 GetSystemMetrics(SM_CYCAPTION) + 2 * GetSystemMetrics(SM_CYSIZEFRAME) + 16;
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetCapture(hwnd);
        self->queueInput(message, wParam, lParam);
        return 0;
    case WM_LBUTTONUP:
        self->queueInput(message, wParam, lParam);
        if (GetCapture() == hwnd) ReleaseCapture();
        return 0;
    case WM_MOUSEMOVE:
        if (wParam & MK_LBUTTON) self->queueInput(message, wParam, lParam);
        break;
    case WM_CAPTURECHANGED:
    case WM_CANCELMODE:
    case WM_KILLFOCUS:
        self->queueInput(message, wParam, lParam);
        break;
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
    case WM_CLOSE:
        self->queueInput(message, wParam, lParam);
        return 0;
    case WM_KEYDOWN: {
        // WinBGIm may dispatch WM_CHAR through the ANSI code page. Recover
        // comma-below letters from the active keyboard layout before conversion.
        BYTE keys[256] = {};
        wchar_t value[8] = {};
        const unsigned scan = (lParam >> 16) & 255;
        self->m_romanian[scan] = 0;
        if (GetKeyboardState(keys) &&
            ToUnicodeEx(static_cast<UINT>(wParam), scan, keys, value, 8, 4, GetKeyboardLayout(0)) == 1)
        {
            switch (value[0])
            {
            case 0x0219:
            case 0x0218:
            case 0x021A:
            case 0x021B:
            case 0x015E:
            case 0x015F:
            case 0x0162:
            case 0x0163:
                self->m_romanian[scan] = value[0];
                break;
            }
        }
        self->queueInput(message, wParam, lParam);
        return 0;
    }
    case WM_CHAR: {
        auto &recovered = self->m_romanian[(lParam >> 16) & 255];
        if (recovered)
        {
            wParam = recovered;
            recovered = 0;
        }
        self->queueInput(message, wParam, lParam);
        return 0;
    }

    case WM_PAINT: {
        const auto result = CallWindowProcW(self->m_originalProc, hwnd, message, wParam, lParam);
        self->m_paintRequested.store(true);
        return result;
    }
    }
    return CallWindowProcW(self->m_originalProc, hwnd, message, wParam, lParam);
}

void RenderWindow::queueInput(UINT message, WPARAM wParam, LPARAM lParam)
{
    EditorInputEvent event{message, wParam, lParam, (GetKeyState(VK_SHIFT) & 0x8000) != 0,
                           (GetKeyState(VK_CONTROL) & 0x8000) != 0 && !(GetKeyState(VK_MENU) & 0x8000)};
    std::lock_guard<std::mutex> lock(m_inputMutex);
    if (message == WM_MOUSEMOVE && !m_input.empty() && m_input.back().message == WM_MOUSEMOVE)
        m_input.back() = event;
    else
        m_input.push_back(event);
}

std::vector<EditorInputEvent> RenderWindow::takeInput()
{
    std::vector<EditorInputEvent> result;
    std::lock_guard<std::mutex> lock(m_inputMutex);
    result.swap(m_input);
    return result;
}

void RenderWindow::syncViewport(const TextDocument &doc)
{
    RECT client{};
    GetClientRect(m_window, &client);

    int width = client.right, height = client.bottom - (m_options.status ? AppStyle::StatusHeight : 0);
    if (!m_layoutDirty && m_layoutWidth == width && m_layoutHeight == height &&
        m_measuredRevision == doc.revision())
        return;
    m_layoutWidth = width;
    m_layoutHeight = height;
    m_measuredRevision = doc.revision();
    m_needsRedraw = true;
    m_layoutDirty = false;
    int left = AppStyle::EditorPaddingX, top = AppStyle::MenuHeight + AppStyle::EditorPaddingY;
    int available = std::max(1, width - 2 * left);
    m_text->begin(false);
    m_text->useEditorFont(true);
    m_lineHeight = m_text->height() + 3;
    m_layout.rebuild(doc, *m_text, m_options.wrap ? available : 0);
    bool vertical = m_layout.size() * m_lineHeight > height - top;
    if (vertical && m_options.wrap) m_layout.rebuild(doc, *m_text, std::max(1, available - ScrollbarSize));
    m_text->end();
    m_horizontal = !m_options.wrap && m_layout.width() > available - (vertical ? ScrollbarSize : 0);
    int bottom = std::max(top, height - (m_horizontal ? ScrollbarSize : 0));
    m_vertical = m_layout.size() * m_lineHeight > bottom - top;
    int right = std::max(left + 1, width - left - (m_vertical ? ScrollbarSize : 0));
    m_view = {left, top, right, bottom};
    m_visibleRows = std::max(1, (bottom - top) / m_lineHeight);
    m_maxRow = std::max(0, m_layout.size() - m_visibleRows);
    m_maxX = m_horizontal ? std::max(0, m_layout.width() - (right - left) + 1) : 0;
    m_vbar.track = {std::max(0, static_cast<int>(client.right) - ScrollbarSize), AppStyle::MenuHeight,
                    client.right, bottom};
    m_hbar.track = {0, bottom, std::max(0, static_cast<int>(client.right) - (m_vertical ? ScrollbarSize : 0)),
                    height};
    setScroll(m_firstRow, m_scrollX);
}

void RenderWindow::updateThumbs()
{
    auto thumb = [](RECT track, bool vertical, int page, int maximum, int value) {
        const int length =
            std::max(0, static_cast<int>(vertical ? track.bottom - track.top : track.right - track.left));
        const int size = std::min(length, std::max(18, scale(length, page, page + maximum)));
        const int offset = scale(length - size, value, maximum);
        if (vertical)
        {
            track.top += offset;
            track.bottom = track.top + size;
        }
        else
        {
            track.left += offset;
            track.right = track.left + size;
        }
        return track;
    };
    m_vbar.thumb = thumb(m_vbar.track, true, m_visibleRows, m_maxRow, m_firstRow);
    m_hbar.thumb = thumb(m_hbar.track, false, std::max(1, static_cast<int>(m_view.right - m_view.left)),
                         m_maxX, m_scrollX);
}

void RenderWindow::setScroll(int row, int x)
{
    row = bound(row, 0, m_maxRow);
    x = bound(x, 0, m_maxX);
    if (row != m_firstRow || x != m_scrollX) m_needsRedraw = true;
    m_firstRow = row;
    m_scrollX = x;
    updateThumbs();
}

void RenderWindow::scrollBy(int rows, int pixels)
{
    setScroll(m_firstRow + rows, m_scrollX + pixels);
}

void RenderWindow::ensureCursorVisible(const TextEditor &editor)
{
    const auto &doc = editor.getDocument();
    syncViewport(doc);
    const auto cursor = editor.getCursor().position();
    int row = m_firstRow, x = m_scrollX;
    int visual = m_layout.index(cursor);
    if (visual < row) row = visual;
    if (visual >= row + m_visibleRows) row = visual - m_visibleRows + 1;
    int caretX = m_layout.row(visual).x(cursor.col);
    const int width = std::max(1, static_cast<int>(m_view.right - m_view.left));
    if (caretX < x) x = caretX;
    if (caretX >= x + width) x = caretX - width + 1;
    setScroll(row, x);
}

void RenderWindow::drawEditor(const TextEditor &editor)
{
    const auto &doc = editor.getDocument();
    const auto &cursor = editor.getCursor();
    const auto start = cursor.selectionStart(), end = cursor.selectionEnd();
    const int saved = m_text->pushClip(m_view.left, m_view.top, m_view.right + 1, m_view.bottom);
    const int x = m_view.left - m_scrollX;
    const COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
    const COLORREF selectedText = GetSysColor(COLOR_HIGHLIGHTTEXT);

    m_text->useEditorFont(true);
    const auto &theme = AppStyle::themes[m_options.theme];
    const COLORREF lights[] = {RGB(223, 48, 70), RGB(18, 161, 96), RGB(235, 152, 16), RGB(51, 125, 235),
                               RGB(187, 67, 211)};
    int caretRow = m_layout.index(cursor.position());
    int previous = -1;
    std::string line;
    for (int i = m_firstRow; i < m_layout.size(); ++i)
    {
        int y = m_view.top + (i - m_firstRow) * m_lineHeight;
        if (y >= m_view.bottom) break;
        const auto &r = m_layout.row(i);
        if (previous != r.line)
        {
            line = doc.getLine(r.line);
            previous = r.line;
        }
        int a = 0, b = 0;
        if (cursor.hasSelection() && r.line >= start.row && r.line <= end.row)
        {
            a = r.line == start.row ? r.x(start.col) : 0;
            b = r.line == end.row ? r.x(end.col) : r.width();
            if (r.line < end.row && r.last == static_cast<int>(line.size())) b += m_text->width(" ");
            m_text->fillRect(x + a, y, b - a, m_lineHeight, highlight);
        }
        if (m_options.christmas)
        {
            for (size_t j = 0; j + 1 < r.bytes.size(); ++j)
            {
                int left = r.pixels[j];
                if (x + left > m_view.right) break;
                if (x + r.pixels[j] < m_view.left) continue;
                auto color = (left >= a && left < b) ? selectedText : lights[(m_phase + j + i) % 5];
                m_text->drawColored(x + left, y, line.substr(r.bytes[j], r.bytes[j + 1] - r.bytes[j]), color);
            }
        }
        else
        {
            auto part = line.substr(r.first, r.last - r.first);
            m_text->drawColored(x, y, part, theme.foreground);
            if (b > a)
            {
                int clip = m_text->pushClip(x + a, y, x + b, y + m_lineHeight);
                m_text->drawColored(x, y, part, selectedText);
                m_text->popClip(clip);
            }
        }
        if (i == caretRow)
        {
            int cx = x + r.x(cursor.getCol());
            m_text->drawLine(cx, y, cx, y + m_text->height(), theme.foreground);
        }
    }
    m_text->useEditorFont(false);
    m_text->popClip(saved);
}

void RenderWindow::drawScrollbars()
{
    auto draw = [this](const Scrollbar &bar) {
        const auto &theme = AppStyle::themes[m_options.theme];
        const auto &r = bar.track;
        const auto &t = bar.thumb;
        m_text->fillRect(r.left, r.top, r.right - r.left, r.bottom - r.top, theme.menu);
        m_text->fillRect(t.left + 2, t.top + 2, t.right - t.left - 4, t.bottom - t.top - 4, theme.muted);
    };
    if (m_vertical) draw(m_vbar);
    if (m_horizontal) draw(m_hbar);
}

void RenderWindow::render(const TextEditor &editor, const LanguageManager &language)
{
    m_text->begin();
    RECT client{};
    GetClientRect(m_window, &client);
    const auto &theme = AppStyle::themes[m_options.theme];
    m_text->fillRect(0, 0, client.right, client.bottom, theme.background);
    m_menu.refresh(language, *m_text, m_options, client.right, client.bottom);
    drawEditor(editor);
    drawScrollbars();

    if (m_options.status)
    {
        int y = client.bottom - AppStyle::StatusHeight;
        m_text->fillRect(0, y, client.right, AppStyle::StatusHeight, theme.status);
        auto p = editor.getCursor().position();
        int col = Utf8::count(editor.getDocument().getLine(p.row).substr(0, p.col)) + 1;
        auto field = [&](Label id, int n) { return language.label(id) + " " + std::to_string(n); };
        auto status = field(Label::Line, p.row + 1) + "   " + field(Label::Column, col) + "   " +
                      field(Label::Characters, m_layout.characters()) + "   " +
                      std::to_string(m_options.zoom) + "%";
        m_text->drawColored(AppStyle::EditorPaddingX, y + (AppStyle::StatusHeight - m_text->height()) / 2,
                            status, theme.foreground);
    }
    m_menu.draw(client.right, language, *m_text, theme);
    m_text->end();
}

void RenderWindow::update(const TextEditor &editor, const LanguageManager &language)
{
    syncViewport(editor.getDocument());
    RECT client{};
    GetClientRect(m_window, &client);
    const auto &cursor = editor.getCursor();

    if (m_options.christmas && m_phase != GetTickCount64() / 350)
    {
        m_phase = GetTickCount64() / 350;
        m_needsRedraw = true;
    }
    const bool painted = m_paintRequested.exchange(false);
    if (m_needsRedraw || painted || client.right != m_previousWidth || client.bottom != m_previousHeight ||
        language.activeIndex() != m_previousLanguage || cursor.position() != m_previousCursor ||
        cursor.anchor() != m_previousAnchor)
    {
        render(editor, language);
        m_needsRedraw = false;
        m_previousWidth = client.right;
        m_previousHeight = client.bottom;
        m_previousLanguage = language.activeIndex();
        m_previousCursor = cursor.position();
        m_previousAnchor = cursor.anchor();
    }
}

bool RenderWindow::menuClick(Point point, const LanguageManager &language, MenuAction &result)
{
    RECT client{};
    GetClientRect(m_window, &client);
    m_text->begin(false);
    m_menu.refresh(language, *m_text, m_options, client.right, client.bottom);
    m_text->end();
    m_needsRedraw = true;
    return m_menu.click(point, result);
}
void RenderWindow::applyView(Label id, int index)
{
    switch (id)
    {
    case Label::Theme:
        m_options.theme = index;
        break;
    case Label::Font:
        m_options.fontByTheme[m_options.theme] = index;
        break;
    case Label::Christmas:
        m_options.christmas = !m_options.christmas;
        break;
    case Label::Status:
        m_options.status = !m_options.status;
        break;
    case Label::Wrap:
        m_options.wrap = !m_options.wrap;
        break;
    case Label::ZoomIn:
    case Label::ZoomOut:
    case Label::ResetZoom:
        m_options.zoom =
            id == Label::ResetZoom ? 100 : bound(m_options.zoom + (id == Label::ZoomIn ? 10 : -10), 50, 300);

        break;
    default:
        return;
    }
    if (id == Label::Font || id == Label::Theme || id == Label::ZoomIn || id == Label::ZoomOut ||
        id == Label::ResetZoom)
    {
        const int font = m_options.fontByTheme[m_options.theme];
        m_text->setEditorFont(AppStyle::fonts[font], MulDiv(AppStyle::FontSize, m_options.zoom, 100));
    }
    m_layoutDirty = true;
}
TextPosition RenderWindow::documentPosition(Point point, bool character) const
{
    int i = m_firstRow + std::max(0, point.y - static_cast<int>(m_view.top)) / m_lineHeight;
    if (i >= m_layout.size())
    {
        const auto &r = m_layout.row(m_layout.size() - 1);
        return {r.line, r.last};
    }
    return m_layout.hit(i, point.x - m_view.left + m_scrollX, character);
}
TextPosition RenderWindow::navigate(TextPosition p, int delta, int &preferredX, bool edge) const
{
    int i = m_layout.index(p);
    const auto &current = m_layout.row(i);
    if (edge)
    {
        preferredX = -1;
        if (delta < 0) return {current.line, current.first};
    }
    else
    {
        if (preferredX < 0) preferredX = current.x(p.col);
        i = bound(i + delta, 0, m_layout.size() - 1);
    }
    const auto &target = m_layout.row(i);
    auto dest = edge ? TextPosition{target.line, target.last} : m_layout.hit(i, preferredX);
    if (dest.col == target.last && i + 1 < m_layout.size() && m_layout.row(i + 1).line == target.line &&
        target.bytes.size() > 1)
        dest.col = target.bytes[target.bytes.size() - 2];
    return dest;
}
bool RenderWindow::insideEditor(Point point) const
{
    return point.y >= AppStyle::MenuHeight && point.y < m_view.bottom && point.x >= 0 &&
           point.x < m_view.right + AppStyle::EditorPaddingX;
}

bool RenderWindow::outsideViewport(Point point) const
{
    return point.y < m_view.top || point.y >= m_view.bottom || point.x < m_view.left ||
           point.x >= m_view.right;
}

TextPosition RenderWindow::dragSelectionPoint(Point point, const TextDocument &doc)
{
    if (point.y < m_view.top)
    {
        if (m_firstRow == 0) return {0, 0};
        scrollBy(-1, 0);
    }
    if (point.y >= m_view.bottom)
    {
        if (m_firstRow == m_maxRow)
        {
            const int last = doc.getLines() - 1;
            return {last, doc.getLineLength(last)};
        }
        scrollBy(1, 0);
    }
    if (point.x < m_view.left) scrollBy(0, -16);
    if (point.x >= m_view.right) scrollBy(0, 16);
    point.x = bound(point.x, m_view.left, std::max(m_view.left, m_view.right - 1));
    point.y = bound(point.y, m_view.top, std::max(m_view.top, m_view.bottom - 1));
    return documentPosition(point);
}

bool RenderWindow::scrollbarClick(Point point)
{
    if (m_vertical && contains(m_vbar.track, point))
    {
        if (contains(m_vbar.thumb, point))
        {
            m_dragAxis = ScrollAxis::Vertical;
            m_dragOffset = point.y - m_vbar.thumb.top;
        }
        else
            scrollBy(point.y < m_vbar.thumb.top ? -m_visibleRows : m_visibleRows, 0);
        return true;
    }
    if (m_horizontal && contains(m_hbar.track, point))
    {
        if (contains(m_hbar.thumb, point))
        {
            m_dragAxis = ScrollAxis::Horizontal;
            m_dragOffset = point.x - m_hbar.thumb.left;
        }
        else
        {
            const int page = std::max(1, static_cast<int>(m_view.right - m_view.left));
            scrollBy(0, point.x < m_hbar.thumb.left ? -page : page);
        }
        return true;
    }
    return false;
}

void RenderWindow::dragScrollbar(Point point)
{
    if (m_dragAxis == ScrollAxis::Vertical)
    {
        const int travel =
            (m_vbar.track.bottom - m_vbar.track.top) - (m_vbar.thumb.bottom - m_vbar.thumb.top);
        const int offset = bound(point.y - m_vbar.track.top - m_dragOffset, 0, std::max(0, travel));
        setScroll(scale(offset, m_maxRow, travel), m_scrollX);
    }
    else if (m_dragAxis == ScrollAxis::Horizontal)
    {
        const int travel =
            (m_hbar.track.right - m_hbar.track.left) - (m_hbar.thumb.right - m_hbar.thumb.left);
        const int offset = bound(point.x - m_hbar.track.left - m_dragOffset, 0, std::max(0, travel));
        setScroll(m_firstRow, scale(offset, m_maxX, travel));
    }
}
