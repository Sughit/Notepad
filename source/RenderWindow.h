#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "EditorLayout.h"
#include "MenuBar.h"
#include "TextRenderer.h"
#include "TextCursor.h"
#include <memory>
#include <vector>
#include <mutex>
#include <atomic>
#include <cstdint>

class LanguageManager;
class TextEditor;

struct EditorInputEvent
{
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    bool shift;
    bool control;
};

class RenderWindow
{
private:
    static constexpr int ScrollbarSize = 14;
    enum class ScrollAxis { None, Vertical, Horizontal };
    struct Scrollbar { RECT track = {}, thumb = {}; };

    HWND m_window = nullptr;
    WNDPROC m_originalProc = nullptr;
    std::mutex m_inputMutex;
    std::vector<EditorInputEvent> m_input;
    std::atomic<bool> m_paintRequested{true};
    std::unique_ptr<TextRenderer> m_text;
    MenuBar m_menu;

    bool m_needsRedraw = true;
    int m_previousWidth = -1, m_previousHeight = -1, m_previousLanguage = -1;
    TextPosition m_previousCursor{-1, -1}, m_previousAnchor{-1, -1};
    std::uint64_t m_previousRevision = static_cast<std::uint64_t>(-1);
    std::uint64_t m_measuredRevision = static_cast<std::uint64_t>(-1);
    int m_contentWidth = 0;
    int m_firstRow = 0, m_scrollX = 0;
    int m_maxRow = 0, m_maxX = 0, m_visibleRows = 1;
    RECT m_view = {};
    bool m_vertical = false, m_horizontal = false;
    Scrollbar m_vbar, m_hbar;
    ScrollAxis m_dragAxis = ScrollAxis::None;
    int m_dragOffset = 0;

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    void queueInput(UINT message, WPARAM wParam, LPARAM lParam);
    void drawEditor(const TextEditor& editor);
    void drawScrollbars();
    void updateThumbs();
    void setScroll(int row, int x);

public:
    RenderWindow(int width, int height);
    ~RenderWindow();
    RenderWindow(const RenderWindow&) = delete;
    RenderWindow& operator=(const RenderWindow&) = delete;

    void render(const TextEditor& editor, const LanguageManager& language);
    void update(const TextEditor& editor, const LanguageManager& language);
    bool menuClick(Point point, LanguageManager& language);
    DocumentPosition documentPosition(Point point, const TextDocument& document);

    std::vector<EditorInputEvent> takeInput();
    void syncViewport(const TextDocument& document);
    void ensureCursorVisible(const TextEditor& editor);
    void scrollBy(int rows, int pixels);
    int visibleRows() const { return m_visibleRows; }
    bool scrollbarClick(Point point);
    void dragScrollbar(Point point);
    void endScrollbarDrag() { m_dragAxis = ScrollAxis::None; }
    bool draggingScrollbar() const { return m_dragAxis != ScrollAxis::None; }
    bool insideEditor(Point point) const;
    bool outsideViewport(Point point) const;
    DocumentPosition dragSelectionPoint(Point point, const TextDocument& document);
};
