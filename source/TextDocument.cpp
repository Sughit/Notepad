#include "TextDocument.h"
#include <algorithm>

void TextDocument::destroyTree(Node* node)
{
    if (!node) return;

    destroyTree(node->L);
    destroyTree(node->R);

    delete node;
}

void TextDocument::eraseAt(int pos, int length)
{
    if (length <= 0) return;

    Node* left = nullptr;
    Node* middle = nullptr;
    Node* right = nullptr;

    m_pieceTable.lastInsertNode = nullptr;
    m_pieceTable.lastInsertPosition = -1;

    m_pieceTable.split(m_pieceTable.root, pos, left, middle);
    m_pieceTable.split(middle, length, middle, right);

    destroyTree(middle);

    m_pieceTable.root = m_pieceTable.merge(left, right);
    ++m_revision;
}

void TextDocument::appendRange(const Node* node, int first, int last, std::string& result) const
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
        const std::string& buffer = node->piece.buffer
            ? m_pieceTable.addBuffer
            : m_pieceTable.originBuffer;

        result.append(buffer, node->piece.start + start - leftSize, end - start);
    }

    // Subarborele drept
    if (last > pieceEnd)
    {
        appendRange(node->R, std::max(0, first - pieceEnd), last - pieceEnd, result);
    }
}

void TextDocument::insertChar(int row, int col, char character)
{
    m_pieceTable.insertCharacter(character, row, col);
    ++m_revision;
}

void TextDocument::deleteRange(int row, int first, int last)
{
    deleteRange({row, first}, {row, last});
}

void TextDocument::deleteRange(TextPosition first, TextPosition last)
{
    if (last < first) std::swap(first, last);
    int start = m_pieceTable.findRowColPosition(m_pieceTable.root, first.row, first.col);
    int end = m_pieceTable.findRowColPosition(m_pieceTable.root, last.row, last.col);

    if (start == -1 || end == -1 || start >= end) return; 

    eraseAt(start, end - start);
}

void TextDocument::insertLine(int row, int col)
{
    insertChar(row, col, '\n');
}

void TextDocument::mergeLines(int row)
{
    if (row <= 0 || row >= getLines()) return;

    int pos = m_pieceTable.findRowColPosition(m_pieceTable.root, row, 0);

    if (pos > 0) { eraseAt(pos - 1, 1); }
}

void TextDocument::clear()
{
    ++m_revision;
    destroyTree(m_pieceTable.root);

    m_pieceTable.root = nullptr;

    m_pieceTable.originBuffer.clear();
    m_pieceTable.addBuffer.clear();

    m_pieceTable.originBufferNewlines[0] = 0;
    m_pieceTable.addBufferNewlines[0] = 0;

    m_pieceTable.lastInsertPosition = -1;
    m_pieceTable.lastInsertNode = nullptr;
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
