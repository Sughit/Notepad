#pragma once

struct TextPosition
{
    int row = 0;
    int col = 0;
};

inline bool operator==(TextPosition a, TextPosition b)
{
    return a.row == b.row && a.col == b.col;
}
inline bool operator!=(TextPosition a, TextPosition b) { return !(a == b); }
inline bool operator<(TextPosition a, TextPosition b)
{
    return a.row < b.row || (a.row == b.row && a.col < b.col);
}

class TextCursor
{
private:
    TextPosition m_position;
    TextPosition m_anchor;

public:
    int getRow() const;
    int getCol() const;
    TextPosition position() const { return m_position; }
    TextPosition anchor() const { return m_anchor; }
    bool hasSelection() const { return m_position != m_anchor; }
    TextPosition selectionStart() const;
    TextPosition selectionEnd() const;
    void setPosition(int r, int c, bool extend = false);
    void clearSelection() { m_anchor = m_position; }
};
