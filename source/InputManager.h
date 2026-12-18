#pragma once
#include "MenuBar.h"
#include <cstdint>
class TextEditor;
class RenderWindow;
struct EditorInputEvent;

class InputManager
{
    bool m_selecting = false;
    int m_mouseX = 0, m_mouseY = 0, m_preferredX = -1;
    int m_verticalWheel = 0, m_horizontalWheel = 0;
    std::uint64_t m_lastAutoScroll = 0, m_lastClick = 0;
    Point m_clickPoint;
    wchar_t m_highSurrogate = 0;
    bool handleKey(const EditorInputEvent &event, TextEditor &editor, RenderWindow &window,
                   LanguageManager &language);
    bool execute(MenuAction action, TextEditor &editor, RenderWindow &window, LanguageManager &language);
    bool handleCharacter(const EditorInputEvent &event, TextEditor &editor);
    void extendMouse(TextEditor &editor, RenderWindow &window, bool autoScroll);

  public:
    void update(TextEditor &editor, RenderWindow &window, LanguageManager &language);
};
