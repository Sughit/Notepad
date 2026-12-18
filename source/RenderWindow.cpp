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
    const wchar_t* const WindowProperty = L"Notepad.RenderWindow.Input";

    int bound(int value, int lo, int hi) 
    { 
        return std::max(lo, std::min(value, hi)); 
    }

    bool contains(const RECT& r, Point p)
    { 
        return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom; 
    }

    int scale(int value, int numerator, int denominator)
    { 
        return denominator > 0 ? static_cast<int>(static_cast<long long>(value) * numerator / denominator) : 0; 
    }
}

RenderWindow::RenderWindow(int width, int height)
{
    initwindow(width, height, "Notepad", 0, 0, false);
    m_window = FindWindowA(nullptr, "Notepad");
    if (!m_window) { throw std::runtime_error("Could not find Notepad window"); }
    LONG_PTR style = GetWindowLongPtr(m_window, GWL_STYLE);
    SetWindowLongPtr(m_window, GWL_STYLE, style | WS_THICKFRAME | WS_MAXIMIZEBOX);
    SetWindowPos(m_window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    m_text = std::make_unique<TextRenderer>(m_window);

    // WinBGIm owns the message loop; intercept input without creating another loop.
    m_originalProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(m_window, GWLP_WNDPROC));
    if (!m_originalProc || !SetPropW(m_window, WindowProperty, this))
        throw std::runtime_error("Could not attach Notepad input");
    SetLastError(0);
    if (!SetWindowLongPtrW(m_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&RenderWindow::windowProc)) && GetLastError())
    {
        RemovePropW(m_window, WindowProperty);
        throw std::runtime_error("Could not install Notepad input procedure");
    }
}

RenderWindow::~RenderWindow()
{
    if (IsWindow(m_window))
    {
        if (m_originalProc) SetWindowLongPtrW(m_window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(m_originalProc));
        RemovePropW(m_window, WindowProperty);
    }
    m_text.reset();
    closegraph();
}

LRESULT CALLBACK RenderWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto* self = static_cast<RenderWindow*>(GetPropW(hwnd, WindowProperty));
    if (!self) return DefWindowProcW(hwnd, message, wParam, lParam);
    switch (message)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetCapture(hwnd);
        self->queueInput(WM_LBUTTONDOWN, wParam, lParam);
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
    case WM_KEYDOWN:
    case WM_CHAR:
        self->queueInput(message, wParam, lParam);
        return 0;
    case WM_PAINT:
    {
        const auto result = CallWindowProcW(self->m_originalProc, hwnd, message, wParam, lParam);
        self->m_paintRequested.store(true);
        return result;
    }
    }
    return CallWindowProcW(self->m_originalProc, hwnd, message, wParam, lParam);
}

void RenderWindow::queueInput(UINT message, WPARAM wParam, LPARAM lParam)
{
    EditorInputEvent event{message, wParam, lParam,
        (GetKeyState(VK_SHIFT) & 0x8000) != 0, (GetKeyState(VK_CONTROL) & 0x8000) != 0};
    std::lock_guard<std::mutex> lock(m_inputMutex);
    if (message == WM_MOUSEMOVE && !m_input.empty() && m_input.back().message == WM_MOUSEMOVE)
        m_input.back() = event;
    else m_input.push_back(event);
}

std::vector<EditorInputEvent> RenderWindow::takeInput()
{
    std::vector<EditorInputEvent> result;
    std::lock_guard<std::mutex> lock(m_inputMutex);
    result.swap(m_input);
    return result;
}

void RenderWindow::syncViewport(const TextDocument& doc)
{
    RECT client{};
    GetClientRect(m_window, &client);
    if (m_measuredRevision != doc.revision())
    {
        m_text->begin(false);
        m_contentWidth = 0;
        for (int row = 0; row < doc.getLines(); ++row)
            m_contentWidth = std::max(m_contentWidth, m_text->width(doc.getLine(row)));
        m_text->end();
        m_measuredRevision = doc.revision();
        m_needsRedraw = true;
    }

    const int left = AppStyle::EditorPaddingX;
    const int top = AppStyle::MenuHeight + AppStyle::EditorPaddingY;
    const int baseWidth = std::max(0, static_cast<int>(client.right) - 2 * left);
    const int baseHeight = std::max(0, static_cast<int>(client.bottom) - top);
    bool vertical = false, horizontal = false;
    // One scrollbar can cause the other to become necessary.
    for (int pass = 0; pass < 3; ++pass)
    {
        vertical = vertical || static_cast<long long>(doc.getLines()) * AppStyle::EditorLineHeight > std::max(0, baseHeight - (horizontal ? ScrollbarSize : 0));
        horizontal = horizontal || m_contentWidth > std::max(0, baseWidth - (vertical ? ScrollbarSize : 0));
    }
    const int right = std::max(left, static_cast<int>(client.right) - left - (vertical ? ScrollbarSize : 0));
    const int bottom = std::max(top, static_cast<int>(client.bottom) - (horizontal ? ScrollbarSize : 0));
    if (m_view.right != right || m_view.bottom != bottom || m_vertical != vertical || m_horizontal != horizontal)
        m_needsRedraw = true;
    m_vertical = vertical;
    m_horizontal = horizontal;
    m_view = {left, top, right, bottom};
    m_visibleRows = std::max(1, (bottom - top) / AppStyle::EditorLineHeight);
    m_maxRow = vertical ? std::max(0, doc.getLines() - m_visibleRows) : 0;
    m_maxX = horizontal ? std::max(0, m_contentWidth - (right - left) + 1) : 0;
    m_vbar.track = {std::max(0, static_cast<int>(client.right) - ScrollbarSize), AppStyle::MenuHeight,
                    client.right, bottom};
    m_hbar.track = {0, bottom, std::max(0, static_cast<int>(client.right) - (vertical ? ScrollbarSize : 0)), client.bottom};
    setScroll(m_firstRow, m_scrollX);
}

void RenderWindow::updateThumbs()
{
    auto thumb = [](RECT track, bool vertical, int page, int maximum, int value)
    {
        const int length = std::max(0, static_cast<int>(vertical ? track.bottom - track.top : track.right - track.left));
        const int size = std::min(length, std::max(18, scale(length, page, page + maximum)));
        const int offset = scale(length - size, value, maximum);
        if (vertical) { track.top += offset; track.bottom = track.top + size; }
        else { track.left += offset; track.right = track.left + size; }
        return track;
    };
    m_vbar.thumb = thumb(m_vbar.track, true, m_visibleRows, m_maxRow, m_firstRow);
    m_hbar.thumb = thumb(m_hbar.track, false, std::max(1, static_cast<int>(m_view.right - m_view.left)), m_maxX, m_scrollX);
}

void RenderWindow::setScroll(int row, int x)
{
    row = bound(row, 0, m_maxRow); x = bound(x, 0, m_maxX);
    if (row != m_firstRow || x != m_scrollX) m_needsRedraw = true;
    m_firstRow = row; m_scrollX = x;
    updateThumbs();
}

void RenderWindow::scrollBy(int rows, int pixels) { setScroll(m_firstRow + rows, m_scrollX + pixels); }

void RenderWindow::ensureCursorVisible(const TextEditor& editor)
{
    const auto& doc = editor.getDocument();
    syncViewport(doc);
    const auto cursor = editor.getCursor().position();
    int row = m_firstRow, x = m_scrollX;
    if (cursor.row < row) row = cursor.row;
    if (cursor.row >= row + m_visibleRows) row = cursor.row - m_visibleRows + 1;
    m_text->begin(false);
    const int caretX = m_text->width(doc.getLine(cursor.row).substr(0, cursor.col));
    m_text->end();
    const int width = std::max(1, static_cast<int>(m_view.right - m_view.left));
    if (caretX < x) x = caretX;
    if (caretX >= x + width) x = caretX - width + 1;
    setScroll(row, x);
}

void RenderWindow::drawEditor(const TextEditor& editor)
{
    const auto& doc = editor.getDocument();
    const auto& cursor = editor.getCursor();
    const auto start = cursor.selectionStart(), end = cursor.selectionEnd();
    const int saved = m_text->pushClip(m_view.left, m_view.top, m_view.right + (AppStyle::EditorPaddingX > 0 ? 1 : 0), m_view.bottom);
    const int x = m_view.left - m_scrollX;
    const COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
    const COLORREF selectedText = GetSysColor(COLOR_HIGHLIGHTTEXT);
    for (int row = m_firstRow; row < doc.getLines(); ++row)
    {
        const int y = m_view.top + (row - m_firstRow) * AppStyle::EditorLineHeight;
        if (y >= m_view.bottom) break;
        const auto line = doc.getLine(row);
        const int length = static_cast<int>(line.size());
        if (cursor.hasSelection() && row >= start.row && row <= end.row)
        {
            const int a = row == start.row ? start.col : 0;
            const int b = row == end.row ? end.col : length;
            const int x1 = x + m_text->width(line.substr(0, a));
            const int x2 = x + m_text->width(line.substr(0, b));
            const int newlineWidth = row < end.row ? std::max(1, m_text->width(" ")) : 0;
            m_text->fillRect(x1, y, x2 - x1 + newlineWidth, AppStyle::EditorLineHeight, highlight);
            m_text->draw(x, y, line);
            if (b > a)
            {
                const int selectedClip = m_text->pushClip(x1, y, x2, y + AppStyle::EditorLineHeight);
                m_text->drawColored(x, y, line, selectedText);
                m_text->popClip(selectedClip);
            }
        }
        else m_text->draw(x, y, line);
    }
    const int cy = m_view.top + (cursor.getRow() - m_firstRow) * AppStyle::EditorLineHeight;
    if (cy >= m_view.top && cy < m_view.bottom)
        m_text->drawCursor(x + m_text->width(doc.getLine(cursor.getRow()).substr(0, cursor.getCol())), cy);
    m_text->popClip(saved);
}

void RenderWindow::drawScrollbars()
{
    auto draw = [this](const Scrollbar& bar)
    {
        const auto& r = bar.track; const auto& t = bar.thumb;
        m_text->fillRect(r.left, r.top, r.right - r.left, r.bottom - r.top, GetSysColor(COLOR_3DFACE));
        m_text->fillRect(t.left + 2, t.top + 2, t.right - t.left - 4, t.bottom - t.top - 4, GetSysColor(COLOR_3DSHADOW));
    };
    if (m_vertical) draw(m_vbar);
    if (m_horizontal) draw(m_hbar);
}

void RenderWindow::render(const TextEditor& editor, const LanguageManager& language)
{
    syncViewport(editor.getDocument());
    m_text->begin();
    RECT client{}; GetClientRect(m_window, &client);
    m_text->fillRect(0, 0, client.right, client.bottom, AppStyle::EditorBackground);
    m_menu.refresh(language, *m_text);
    drawEditor(editor);
    drawScrollbars();
    m_menu.drawBackground(client.right, *m_text);
    m_menu.drawText(*m_text);
    m_text->end();
}

void RenderWindow::update(const TextEditor& editor, const LanguageManager& language)
{
    syncViewport(editor.getDocument());
    RECT client{}; GetClientRect(m_window, &client);
    const auto& cursor = editor.getCursor();
    const auto revision = editor.getDocument().revision();
    const bool painted = m_paintRequested.exchange(false);
    if (m_needsRedraw || painted || client.right != m_previousWidth || client.bottom != m_previousHeight ||
        language.activeIndex() != m_previousLanguage || cursor.position() != m_previousCursor ||
        cursor.anchor() != m_previousAnchor || revision != m_previousRevision)
    {
        render(editor, language);
        m_needsRedraw = false;
        m_previousWidth = client.right; m_previousHeight = client.bottom;
        m_previousLanguage = language.activeIndex();
        m_previousCursor = cursor.position(); m_previousAnchor = cursor.anchor();
        m_previousRevision = revision;
    }
}

bool RenderWindow::menuClick(Point point, LanguageManager& language)
{
    m_text->begin(false);
    const auto result = m_menu.click(point, language, *m_text);
    m_text->end();
    m_needsRedraw = true;
    return result == MenuBar::ClickResult::Consumed;
}

DocumentPosition RenderWindow::documentPosition(Point point, const TextDocument& doc)
{
    const int row = m_firstRow + std::max(0, point.y - static_cast<int>(m_view.top)) / AppStyle::EditorLineHeight;
    if (row >= doc.getLines())
    {
        const int last = doc.getLines() - 1;
        return {last, doc.getLineLength(last)};
    }
    const auto line = doc.getLine(row);
    const int target = point.x - m_view.left + m_scrollX;
    int col = 0, previousWidth = 0;
    m_text->begin(false);
    while (target > 0 && col < static_cast<int>(line.size()))
    {
        const int next = Utf8::next(line, col);
        if (next <= col) break;
        const int width = m_text->width(line.substr(0, next));
        if (target < previousWidth + (width - previousWidth + 1) / 2) break;
        col = next; previousWidth = width;
    }
    m_text->end();
    return {row, col};
}

bool RenderWindow::insideEditor(Point point) const
{
    return point.y >= AppStyle::MenuHeight && point.y < m_view.bottom &&
        point.x >= 0 && point.x < m_view.right + AppStyle::EditorPaddingX;
}

bool RenderWindow::outsideViewport(Point point) const
{
    return point.y < m_view.top || point.y >= m_view.bottom || point.x < m_view.left || point.x >= m_view.right;
}

DocumentPosition RenderWindow::dragSelectionPoint(Point point, const TextDocument& doc)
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
    return documentPosition(point, doc);
}

bool RenderWindow::scrollbarClick(Point point)
{
    if (m_vertical && contains(m_vbar.track, point))
    {
        if (contains(m_vbar.thumb, point)) { m_dragAxis = ScrollAxis::Vertical; m_dragOffset = point.y - m_vbar.thumb.top; }
        else scrollBy(point.y < m_vbar.thumb.top ? -m_visibleRows : m_visibleRows, 0);
        return true;
    }
    if (m_horizontal && contains(m_hbar.track, point))
    {
        if (contains(m_hbar.thumb, point)) { m_dragAxis = ScrollAxis::Horizontal; m_dragOffset = point.x - m_hbar.thumb.left; }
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
        const int travel = (m_vbar.track.bottom - m_vbar.track.top) - (m_vbar.thumb.bottom - m_vbar.thumb.top);
        const int offset = bound(point.y - m_vbar.track.top - m_dragOffset, 0, std::max(0, travel));
        setScroll(scale(offset, m_maxRow, travel), m_scrollX);
    }
    else if (m_dragAxis == ScrollAxis::Horizontal)
    {
        const int travel = (m_hbar.track.right - m_hbar.track.left) - (m_hbar.thumb.right - m_hbar.thumb.left);
        const int offset = bound(point.x - m_hbar.track.left - m_dragOffset, 0, std::max(0, travel));
        setScroll(m_firstRow, scale(offset, m_maxX, travel));
    }
}
