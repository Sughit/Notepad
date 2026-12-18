#pragma once
#include "TextDocument.h"
#include <vector>
class TextEditor
{
    struct Change
    {
        TextPosition start, oldEnd, newEnd;
        std::string removed, added;
        TextCursor before, after;
    };
    TextDocument m_doc;
    TextCursor m_cursor;
    std::vector<Change> m_undo, m_redo;
    bool replace(TextPosition first, TextPosition last, const std::string &text);

  public:
    const TextDocument &getDocument() const { return m_doc; }
    const TextCursor &getCursor() const { return m_cursor; }
    std::string selectedText() const;
    bool insertText(const std::string &text);
    void erase(bool backward, bool word = false);
    void undo(bool redo = false);
    void selectAll();
    void selectWord(TextPosition position);
    void setCursor(int row, int col, bool extend = false);
    void moveLeft(bool extend = false, bool word = false);
    void moveRight(bool extend = false, bool word = false);
};
