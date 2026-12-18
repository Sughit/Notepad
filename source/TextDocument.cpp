#include "TextDocument.h"
#include <algorithm>

void TextDocument::destroyTree(Node *node)
{
    if (!node) return;

    destroyTree(node->L);
    destroyTree(node->R);

    delete node;
}

void TextDocument::appendRange(const Node *node, int first, int last, std::string &result) const
{
    if (!node || first >= last) return;

    int leftSize = node->L ? node->L->subtreeSize : 0;
    int pieceEnd = leftSize + node->piece.length;

    // Subarborele stang
    if (first < leftSize)
    {
        appendRange(node->L, first, std::min(last, leftSize), result);
    }

    // Piesa din nodul curent
    int start = std::max(first, leftSize);
    int end = std::min(last, pieceEnd);

    if (start < end)
    {
        const std::string &buffer = node->piece.buffer ? m_pieceTable.addBuffer : m_pieceTable.originBuffer;

        result.append(buffer, node->piece.start + start - leftSize, end - start);
    }

    // Subarborele drept
    if (last > pieceEnd)
    {
        appendRange(node->R, std::max(0, first - pieceEnd), last - pieceEnd, result);
    }
}

TextDocument::~TextDocument()
{
    destroyTree(m_pieceTable.root);
}
int TextDocument::offset(TextPosition p) const
{
    return m_pieceTable.findRowColPosition(m_pieceTable.root, p.row, p.col);
}
std::string TextDocument::range(TextPosition first, TextPosition last) const
{
    std::string result;
    appendRange(m_pieceTable.root, offset(first), offset(last), result);
    return result;
}
bool TextDocument::replace(TextPosition first, TextPosition last, std::string text)
{
    auto &table = m_pieceTable;
    int start = offset(first), end = offset(last);
    if (start < 0 || end < start) return false;
    // The prefix arrays include index zero. Check before removing a selection.
    constexpr size_t capacity = sizeof(table.addBufferNewlines) / sizeof(int) - 1;
    const int remaining = table.size(table.root) - (end - start);
    if (remaining < 0 || static_cast<size_t>(remaining) > capacity || text.size() > capacity - remaining)
        return false;
    table.lastInsertPosition = -1;
    table.lastInsertNode = nullptr;
    if (start != end)
    {
        Node *left, *middle, *right;
        table.split(table.root, start, left, middle);
        table.split(middle, end - start, middle, right);
        destroyTree(middle);
        table.root = table.merge(left, right);
    }
    // Reclaim bytes from earlier deletions using the existing PieceTable API.
    if (table.addBuffer.size() + text.size() > capacity)
    {
        std::string compact;
        appendRange(table.root, 0, remaining, compact);
        compact.insert(start, text);
        destroyTree(table.root);
        table.root = nullptr;
        table.addBuffer.clear();
        text.swap(compact);
        start = 0;
    }
    if (!text.empty())
    {
        int base = static_cast<int>(table.addBuffer.size());
        table.insertAddBuffer(text);
        Piece piece(1, base, static_cast<int>(text.size()),
                    static_cast<int>(std::count(text.begin(), text.end(), '\n')));
        table.insertPiece(piece, start);
    }
    ++m_revision;
    return true;
}
std::string TextDocument::getLine(int row) const
{
    if (row < 0 || row >= getLines()) return "";

    int start = m_pieceTable.findRowColPosition(m_pieceTable.root, row, 0);

    if (start == -1) return "";

    std::string result;

    appendRange(m_pieceTable.root, start, start + getLineLength(row), result);

    return result;
}

int TextDocument::getLines() const
{
    if (!m_pieceTable.root) return 1;

    return m_pieceTable.root->subtreeNewlinesSize + 1;
}

int TextDocument::getLineLength(int row) const
{
    if (row < 0 || row >= getLines()) return 0;

    int start = m_pieceTable.findRowColPosition(m_pieceTable.root, row, 0);

    if (row == getLines() - 1) return m_pieceTable.size(m_pieceTable.root) - start;

    int end = m_pieceTable.findRowColPosition(m_pieceTable.root, row + 1, 0);

    return end - start - 1;
}
