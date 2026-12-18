#include "Utf8.h"
#include <algorithm>

namespace
{
    bool continuation(unsigned char c)
    {
        return (c & 0xC0) == 0x80;
    }
} 

int Utf8::previous(const std::string &text, int offset)
{
    return clampBoundary(text, offset - 1);
}
int Utf8::next(const std::string &text, int offset)
{
    int n = static_cast<int>(text.size());
    if (offset >= n) return n;
    do
    {
        ++offset;
    } while (offset < n && continuation(text[offset]));
    return offset;
}
int Utf8::clampBoundary(const std::string &text, int offset)
{
    int n = static_cast<int>(text.size());
    offset = std::max(0, std::min(n, offset));
    while (offset > 0 && offset < n && continuation(text[offset]))
        --offset;
    return offset;
}
int Utf8::count(const std::string &text)
{
    return static_cast<int>(
        std::count_if(text.begin(), text.end(), [](unsigned char c) { return !continuation(c); }));
}
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
std::wstring Utf8::toWide(const std::string &utf8)
{
    if (utf8.empty())
    {
        return {};
    }

    const int count = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (count <= 0)
    {
        return {};
    }

    std::wstring result(count, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &result[0], count);
    return result;
}
std::string Utf8::fromWide(const std::wstring &text)
{
    int length = static_cast<int>(text.size());
    int size =
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), length, nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), length, &result[0], size, nullptr,
                        nullptr);
    return result;
}
#endif
