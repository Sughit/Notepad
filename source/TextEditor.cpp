#include <utility>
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
} // namespace

void TextEditor::setCursor(int row, int col, bool extend)
{
    row = std::max(0, std::min(row, m_doc.getLines() - 1));
    const auto line = m_doc.getLine(row);
    col = Utf8::clampBoundary(line, std::max(0, std::min(col, static_cast<int>(line.size()))));
    m_cursor.setPosition(row, col, extend);
}

void TextEditor::selectAll()
{
    setCursor(0, 0);
    const int row = m_doc.getLines() - 1;
    setCursor(row, m_doc.getLineLength(row), true);
}

void TextEditor::moveLeft(bool extend, bool word)
{
    if (!extend && m_cursor.hasSelection())
    {
        const auto first = m_cursor.selectionStart();
        setCursor(first.row, first.col);
        return;
    }
    int row = m_cursor.getRow(), col = m_cursor.getCol();
    if (col == 0 && row > 0)
    {
        --row;
        col = m_doc.getLineLength(row);
    }
    else if (col > 0)
    {
        const auto line = m_doc.getLine(row);
        col = Utf8::previous(line, col);
        if (word)
        {
            while (col > 0 && characterClass(line[col]) == 0)
                col = Utf8::previous(line, col);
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
    if (col == length && row + 1 < m_doc.getLines())
    {
        ++row;
        col = 0;
    }
    else if (col < length)
    {
        if (!word)
            col = Utf8::next(line, col);
        else
        {
            const int type = characterClass(line[col]);
            while (col < length && characterClass(line[col]) == type)
                col = Utf8::next(line, col);
            while (col < length && characterClass(line[col]) == 0)
                col = Utf8::next(line, col);
        }
    }
    setCursor(row, col, extend);
}

std::string TextEditor::selectedText() const
{
    return m_doc.range(m_cursor.selectionStart(), m_cursor.selectionEnd());
}
bool TextEditor::replace(TextPosition first, TextPosition last, const std::string &text)
{
    if (first == last && text.empty()) return true;
    Change edit{first, last, first, m_doc.range(first, last), text, m_cursor, {}};
    if (!m_doc.replace(first, last, text)) return false;
    for (char c : text)
    {
        if (c == '\n')
            edit.newEnd = {edit.newEnd.row + 1, 0};
        else
            ++edit.newEnd.col;
    }
    setCursor(edit.newEnd.row, edit.newEnd.col);
    edit.after = m_cursor;
    m_undo.push_back(std::move(edit));
    m_redo.clear();
    return true;
}
bool TextEditor::insertText(const std::string &text)
{
    return replace(m_cursor.selectionStart(), m_cursor.selectionEnd(), text);
}
void TextEditor::erase(bool backward, bool word)
{
    if (m_cursor.hasSelection())
    {
        insertText("");
        return;
    }
    const auto before = m_cursor;
    if (backward)
        moveLeft(true, word);
    else
        moveRight(true, word);
    auto first = m_cursor.selectionStart(), last = m_cursor.selectionEnd();
    m_cursor = before;
    replace(first, last, "");
}
void TextEditor::undo(bool redo)
{
    auto &source = redo ? m_redo : m_undo;
    auto &dest = redo ? m_undo : m_redo;
    if (source.empty()) return;
    auto &edit = source.back();
    if (!m_doc.replace(edit.start, redo ? edit.oldEnd : edit.newEnd, redo ? edit.added : edit.removed))
        return;
    m_cursor = redo ? edit.after : edit.before;
    dest.push_back(std::move(edit));
    source.pop_back();
}
void TextEditor::selectWord(TextPosition p)
{
    setCursor(p.row, p.col);
    const auto line = m_doc.getLine(p.row);
    if (p.col >= static_cast<int>(line.size())) return;
    int first = p.col, last = p.col, type = characterClass(line[p.col]);
    while (first > 0)
    {
        int prev = Utf8::previous(line, first);
        if (characterClass(line[prev]) != type) break;
        first = prev;
    }
    while (last < static_cast<int>(line.size()) && characterClass(line[last]) == type)
        last = Utf8::next(line, last);
    setCursor(p.row, first);
    setCursor(p.row, last, true);
}
