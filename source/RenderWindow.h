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
class TextDocument;

struct EditorInputEvent
{
    UINT message;  // tipul evenimentului Windows
    WPARAM wParam; // informatie suplimentara, poate fi de exemplu codul tastei
    LPARAM lParam; // informatie suplimentare, poate fi de exemplu coordonatele mouse-ului
    bool shift;    // daca shift este apasat in acel moment
    bool control;  // daca ctrl este apasat in acel moment
};

class RenderWindow
{
  private:
    static constexpr int ScrollbarSize = 14;
    enum class ScrollAxis
    {
        None,
        Vertical,
        Horizontal
    };
    struct Scrollbar
    {
        RECT track = {}, thumb = {};
    };

    // Fereastra si input
    HWND m_window = nullptr;                  // handle-ul ferestrei
    WNDPROC m_originalProc = nullptr;         // procedure originala de tratare a mesajelor Windows
    std::mutex m_inputMutex;                  // protejeaza evenimentele primite impotriva accesului simultan
    std::vector<EditorInputEvent> m_input;    // coada evenimentelor primite
    std::atomic<bool> m_paintRequested{true}; // indicator pentru redesenare solicitat de Windows
    std::unique_ptr<TextRenderer> m_text;     // pointer catre TextRenderer
    MenuBar m_menu;

    // Optimizare
    bool m_needsRedraw = true;
    int m_previousWidth = -1, m_previousHeight = -1, m_previousLanguage = -1;
    TextPosition m_previousCursor{-1, -1}, m_previousAnchor{-1, -1};
    std::uint64_t m_measuredRevision = static_cast<std::uint64_t>(-1);
    EditorLayout m_layout;
    ViewOptions m_options;
    int m_lineHeight = 0, m_layoutWidth = -1, m_layoutHeight = -1;
    bool m_layoutDirty = true, m_running = true;
    std::uint64_t m_phase = 0;
    wchar_t m_romanian[256] = {};
    void render(const TextEditor &editor, const LanguageManager &language);

    // Zona vizibila si scroll
    int m_firstRow = 0, m_scrollX = 0;
    int m_maxRow = 0, m_maxX = 0, m_visibleRows = 1;
    RECT m_view = {};
    bool m_vertical = false, m_horizontal = false;
    Scrollbar m_vbar, m_hbar;
    ScrollAxis m_dragAxis = ScrollAxis::None;
    int m_dragOffset = 0;

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    void queueInput(UINT message, WPARAM wParam, LPARAM lParam);
    void drawEditor(const TextEditor &editor);
    void drawScrollbars();
    void updateThumbs();
    void setScroll(int row, int x);

  public:
    RenderWindow(int width, int height);
    ~RenderWindow();
    RenderWindow(const RenderWindow &) = delete;
    RenderWindow &operator=(const RenderWindow &) = delete;

    void update(const TextEditor &editor, const LanguageManager &language);
    bool menuClick(Point point, const LanguageManager &language, MenuAction &result);
    void closeMenu()
    {
        m_menu.close();
        m_needsRedraw = true;
    }
    void applyView(Label id, int index);
    HWND handle() const { return m_window; }
    bool running() const { return m_running; }
    void exit() { m_running = false; }
    TextPosition navigate(TextPosition p, int delta, int &preferredX, bool edge = false) const;
    TextPosition documentPosition(Point point, bool character = false) const;

    std::vector<EditorInputEvent> takeInput();
    void syncViewport(const TextDocument &document);
    void ensureCursorVisible(const TextEditor &editor);
    void scrollBy(int rows, int pixels);
    int visibleRows() const { return m_visibleRows; }
    bool scrollbarClick(Point point);
    void dragScrollbar(Point point);
    void endScrollbarDrag() { m_dragAxis = ScrollAxis::None; }
    bool draggingScrollbar() const { return m_dragAxis != ScrollAxis::None; }
    bool insideEditor(Point point) const;
    bool outsideViewport(Point point) const;
    TextPosition dragSelectionPoint(Point point, const TextDocument &document);
};
