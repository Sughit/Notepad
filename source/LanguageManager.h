#pragma once
#include <string>
#include <vector>

enum class Label
{
    File,
    Edit,
    View,
    NewFile,
    Load,
    Save,
    Exit,
    Undo,
    Redo,
    Cut,
    Copy,
    Paste,
    DeleteText,
    Find,
    FindNext,
    FindPrevious,
    Replace,
    GoTo,
    SelectAll,
    DateTime,
    Language,
    Zoom,
    ZoomIn,
    ZoomOut,
    ResetZoom,
    Status,
    Wrap,
    Christmas,
    Theme,
    Line,
    Column,
    Characters,
    Limit,
    Font,
    Count
};
class LanguageManager
{
    struct Language
    {
        std::string name;
        std::vector<std::string> labels;
    };
    std::vector<Language> m_languages;
    int m_activeIndex = 0;

  public:
    explicit LanguageManager(const std::string &path);
    int count() const { return static_cast<int>(m_languages.size()); }
    int activeIndex() const { return m_activeIndex; }
    void select(int index)
    {
        if (index >= 0 && index < count()) m_activeIndex = index;
    }
    const std::string &languageName(int index) const { return m_languages.at(index).name; }
    const std::string &label(Label id) const
    {
        return m_languages[m_activeIndex].labels.at(static_cast<int>(id));
    }
};
