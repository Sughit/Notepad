#pragma once
#include <cstdint>

class TextEditor;
class RenderWindow;
class LanguageManager;
struct EditorInputEvent;

class InputManager
{
private:
    bool m_selecting = false;
    int m_mouseX = 0, m_mouseY = 0;
    int m_verticalWheel = 0, m_horizontalWheel = 0;
    std::uint64_t m_lastAutoScroll = 0;
    wchar_t m_highSurrogate = 0;

    bool handleKey(const EditorInputEvent& event, TextEditor& editor, RenderWindow& window);
    bool handleCharacter(const EditorInputEvent& event, TextEditor& editor);
    void extendMouse(TextEditor& editor, RenderWindow& window, bool autoScroll);

public:
    void update(TextEditor& editor, RenderWindow& window, LanguageManager& language);
};
