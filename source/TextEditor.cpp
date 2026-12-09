#include "TextEditor.h"
#include "Utf8.h"
#include <algorithm>
#include <cctype>

namespace
{
    int characterClass(unsigned char c)
    {
        if (std::isspace(c)) return 0;
        if (std::isalnum(c) || c == '_' || c >= 128) return 1;
        return 2;
    }
}

const TextDocument& TextEditor::getDocument() const { return m_doc; }
const TextCursor& TextEditor::getCursor() const { return m_cursor; }
TextCursor& TextEditor::getCursor() { return m_cursor; }

void TextEditor::setCursor(int row, int col, bool extend)
{
    row = std::max(0, std::min(row, m_doc.getLines() - 1));
    const auto line = m_doc.getLine(row);
    col = Utf8::clampBoundary(line, std::max(0, std::min(col, static_cast<int>(line.size()))));
    m_cursor.setPosition(row, col, extend);
    m_preferredCol = -1;
}

bool TextEditor::deleteSelection()
{
    if (!m_cursor.hasSelection()) return false;
    const auto first = m_cursor.selectionStart();
    m_doc.deleteRange(first, m_cursor.selectionEnd());
    setCursor(first.row, first.col);
    return true;
}

void TextEditor::selectAll()
{
    setCursor(0, 0);
    const int row = m_doc.getLines() - 1;
    setCursor(row, m_doc.getLineLength(row), true);
}

void TextEditor::insertChar(char character)
{
    insertText(std::string(1, character));
}

void TextEditor::insertText(const std::string& text)
{
    if (text.empty()) return;
    deleteSelection();
    int row = m_cursor.getRow(), col = m_cursor.getCol();
    for (char c : text)
    {
        if (c == '\n') { m_doc.insertLine(row, col); ++row; col = 0; }
        else { m_doc.insertChar(row, col, c); ++col; }
    }
    setCursor(row, col);
}

void TextEditor::backspace(bool word)
{
    if (deleteSelection()) return;

    if (word)
    {
        moveLeft(true, true);
        deleteSelection();
        return;
    }

    const int row = m_cursor.getRow();
    const int col = m_cursor.getCol();

    if (col > 0)
    {
        const int previous = Utf8::previous(m_doc.getLine(row), col);
        m_doc.deleteRange(row, previous, col);
        setCursor(row, previous);
    }
    else if (row > 0)
    {
        const int previousEnd = m_doc.getLineLength(row - 1);
        m_doc.mergeLines(row);
        setCursor(row - 1, previousEnd);
    }
}

void TextEditor::deleteChar()
{
    if (deleteSelection()) return;
    const int row = m_cursor.getRow(), col = m_cursor.getCol();
    if (col < m_doc.getLineLength(row))
        m_doc.deleteRange(row, col, Utf8::next(m_doc.getLine(row), col));
    else if (row + 1 < m_doc.getLines()) m_doc.mergeLines(row + 1);
    m_preferredCol = -1;
}

void TextEditor::enter() { insertText("\n"); }
void TextEditor::clear() { m_doc.clear(); setCursor(0, 0); }

void TextEditor::moveLeft(bool extend, bool word)
{
    if (!extend && m_cursor.hasSelection())
    {
        const auto first = m_cursor.selectionStart();
        setCursor(first.row, first.col);
        return;
    }
    int row = m_cursor.getRow(), col = m_cursor.getCol();
    if (col == 0 && row > 0) { --row; col = m_doc.getLineLength(row); }
    else if (col > 0)
    {
        const auto line = m_doc.getLine(row);
        col = Utf8::previous(line, col);
        if (word)
        {
            while (col > 0 && characterClass(line[col]) == 0) col = Utf8::previous(line, col);
            const int type = characterClass(line[col]);
            while (col > 0)
            {
                const int prev = Utf8::previous(line, col);
                if (characterClass(line[prev]) != type) break;
                col = prev;
            }
        }
    }
    setCursor(row, col, extend);
}

void TextEditor::moveRight(bool extend, bool word)
{
    if (!extend && m_cursor.hasSelection())
    {
        const auto last = m_cursor.selectionEnd();
        setCursor(last.row, last.col);
        return;
    }
    int row = m_cursor.getRow(), col = m_cursor.getCol();
    const auto line = m_doc.getLine(row);
    const int length = static_cast<int>(line.size());
    if (col == length && row + 1 < m_doc.getLines()) { ++row; col = 0; }
    else if (col < length)
    {
        if (!word) col = Utf8::next(line, col);
        else
        {
            const int type = characterClass(line[col]);
            while (col < length && characterClass(line[col]) == type) col = Utf8::next(line, col);
            while (col < length && characterClass(line[col]) == 0) col = Utf8::next(line, col);
        }
    }
    setCursor(row, col, extend);
}

void TextEditor::moveRows(int delta, bool extend)
{
    if (m_preferredCol < 0) m_preferredCol = m_cursor.getCol();
    const int row = std::max(0, std::min(m_cursor.getRow() + delta, m_doc.getLines() - 1));
    const auto line = m_doc.getLine(row);
    const int col = Utf8::clampBoundary(line, std::min(m_preferredCol, static_cast<int>(line.size())));
    m_cursor.setPosition(row, col, extend);
}
void TextEditor::moveUp(bool extend) { moveRows(-1, extend); }
void TextEditor::moveDown(bool extend) { moveRows(1, extend); }
void TextEditor::moveHome(bool extend, bool document)
{
    setCursor(document ? 0 : m_cursor.getRow(), 0, extend);
}
void TextEditor::moveEnd(bool extend, bool document)
{
    const int row = document ? m_doc.getLines() - 1 : m_cursor.getRow();
    setCursor(row, m_doc.getLineLength(row), extend);
}
