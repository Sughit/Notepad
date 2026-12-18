#pragma once
#include <string>
#include <cstdint>
#include "TextCursor.h"
#include "PieceTable.h"

class TextDocument
{
  private:
    std::string m_initial = "";
    mutable PieceTable m_pieceTable{m_initial};

    std::uint64_t m_revision = 0;

    int offset(TextPosition position) const;
    void destroyTree(Node *node);
    void appendRange(const Node *node, int first, int last, std::string &result) const;

  public:
    TextDocument() = default;
    ~TextDocument();
    TextDocument(const TextDocument &) = delete;
    TextDocument &operator=(const TextDocument &) = delete;
    std::uint64_t revision() const { return m_revision; }
    std::string range(TextPosition first, TextPosition last) const;
    bool replace(TextPosition first, TextPosition last, std::string text);
    std::string getLine(int row) const;
    int getLines() const;
    int getLineLength(int row) const;
};
