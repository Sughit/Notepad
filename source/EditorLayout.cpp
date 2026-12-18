#include <utility>
#include "EditorLayout.h"
#include "TextDocument.h"
#include "TextRenderer.h"
#include "Utf8.h"
#include <algorithm>
#include <unordered_map>

int EditorLayout::Row::x(int col) const
{
    auto it = std::lower_bound(bytes.begin(), bytes.end(), col);
    return it == bytes.end() ? width() : pixels[it - bytes.begin()];
}
void EditorLayout::rebuild(const TextDocument &doc, TextRenderer &renderer, int wrapWidth)
{
    m_rows.clear();
    m_width = 0;
    m_count = doc.getLines() - 1;
    std::unordered_map<std::string, int> widths;
    for (int line = 0; line < doc.getLines(); ++line)
    {
        const auto text = doc.getLine(line);
        int length = static_cast<int>(text.size()), start = 0;
        m_count += Utf8::count(text);
        do
        {
            Row row{line, start, start, {start}, {0}};
            size_t split = 0;
            while (row.last < length)
            {
                int next = Utf8::next(text, row.last);
                auto glyph = text.substr(row.last, next - row.last);
                auto entry = widths.emplace(glyph, 0);
                if (entry.second) entry.first->second = renderer.width(glyph);
                int x = row.width() + entry.first->second;
                if (wrapWidth > 0 && x > wrapWidth && row.last > start)
                {
                    if (split)
                    {
                        row.bytes.resize(split);
                        row.pixels.resize(split);
                        row.last = row.bytes.back();
                    }
                    break;
                }
                row.bytes.push_back(next);
                row.pixels.push_back(x);
                row.last = next;
                if (glyph == " " || glyph == "-" || glyph == "\t") split = row.bytes.size();
            }
            start = row.last;
            m_width = std::max(m_width, row.width());
            m_rows.push_back(std::move(row));
        } while (start < length);
    }
}
int EditorLayout::index(TextPosition p) const
{
    auto it = std::upper_bound(m_rows.begin(), m_rows.end(), p, [](TextPosition pos, const Row &r) {
        return pos < TextPosition{r.line, r.first};
    });
    return std::max(0, static_cast<int>(it - m_rows.begin()) - 1);
}
TextPosition EditorLayout::hit(int i, int x, bool character) const
{
    const auto &r = row(i);
    auto it = std::upper_bound(r.pixels.begin(), r.pixels.end(), x);
    size_t n = it == r.pixels.begin() ? 0 : it - r.pixels.begin() - 1;
    if (!character && n + 1 < r.bytes.size() && 2 * x >= r.pixels[n] + r.pixels[n + 1]) ++n;
    return {r.line, r.bytes[n]};
}
