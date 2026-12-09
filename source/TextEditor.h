#pragma once
#include "TextDocument.h"
#include "TextCursor.h"

class TextEditor
{
private:
    TextDocument m_doc;
    TextCursor m_cursor;
    int m_preferredCol = -1;

public:
    const TextDocument& getDocument() const;
    const TextCursor& getCursor() const;
    TextCursor& getCursor();

    void insertChar(char character);
    void insertText(const std::string& text);
    bool deleteSelection();
    void selectAll();
    void setCursor(int row, int col, bool extend = false);
    void moveRows(int delta, bool extend = false);
    void backspace(bool word = false);
    void deleteChar();
    void enter();
    void clear();

    void moveLeft(bool extend = false, bool word = false);
    void moveRight(bool extend = false, bool word = false);
    void moveUp(bool extend = false);
    void moveDown(bool extend = false);
    void moveHome(bool extend = false, bool document = false);
    void moveEnd(bool extend = false, bool document = false);
};
