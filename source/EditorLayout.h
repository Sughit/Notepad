#pragma once
#include "TextCursor.h"
#include <vector>
#include <string>
class TextDocument;
class TextRenderer;

class EditorLayout
{
  public:
    // Byte offsets in the logical line, pixel offsets in the displayed row.
    struct Row
    {
        int line, first, last;
        std::vector<int> bytes, pixels;
        int width() const { return pixels.back(); }
        int x(int col) const;
    };
    void rebuild(const TextDocument &doc, TextRenderer &renderer, int wrapWidth);
    int index(TextPosition position) const;
    TextPosition hit(int index, int x, bool character = false) const;
    int size() const { return static_cast<int>(m_rows.size()); }
    const Row &row(int index) const { return m_rows[index]; }
    int width() const { return m_width; }
    int characters() const { return m_count; }

  private:
    std::vector<Row> m_rows;
    int m_width = 0, m_count = 0;
};
