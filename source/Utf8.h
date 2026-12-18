#pragma once
#include <string>

namespace Utf8
{
    int count(const std::string &text);
    std::wstring toWide(const std::string &text);
    std::string fromWide(const std::wstring &text);
    int previous(const std::string &text, int offset);
    int next(const std::string &text, int offset);
    int clampBoundary(const std::string &text, int offset);
} // namespace Utf8
