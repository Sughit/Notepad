#pragma once
#include <string>
#include <cstdint>
#include "TextCursor.h"
#include "PieceTable.h"

class TextDocument
{
private:
    std::string m_initial = "";
    mutable PieceTable m_pieceTable{ m_initial };

    std::uint64_t m_revision = 0;

    void destroyTree(Node* node);
    void eraseAt(int pos, int length);
    void appendRange(const Node* node, int first, int last, std::string& result) const;

public:
    void insertChar(int row, int col, char character);
    void deleteRange(int row, int first, int last);
    void deleteRange(TextPosition first, TextPosition last);
    std::uint64_t revision() const { return m_revision; }
    void insertLine(int row, int col);
    void mergeLines(int row);
    void clear();

    std::string getLine(int row) const;
    int getLines() const;
    int getLineLength(int row) const;
};