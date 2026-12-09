#include "TextCursor.h"

int TextCursor::getRow() const { return m_position.row; }
int TextCursor::getCol() const { return m_position.col; }

void TextCursor::setPosition(int r, int c, bool extend)
{
    m_position = {r, c};
    if (!extend) m_anchor = m_position;
}

TextPosition TextCursor::selectionStart() const
{
    return m_position < m_anchor ? m_position : m_anchor;
}

TextPosition TextCursor::selectionEnd() const
{
    return m_position < m_anchor ? m_anchor : m_position;
}
