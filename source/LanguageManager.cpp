#include "LanguageManager.h"
#include <fstream>
#include <algorithm>

LanguageManager::LanguageManager(const std::string &path)
{
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line))
    {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (line.compare(0, 9, "Language ") == 0)
            m_languages.push_back({line.substr(9), {}});
        else if (!m_languages.empty())
            m_languages.back().labels.push_back(line);
    }
    m_languages.erase(std::remove_if(m_languages.begin(), m_languages.end(),
                                     [](const Language &lang) {
                                         return lang.name.empty() ||
                                                lang.labels.size() != static_cast<size_t>(Label::Count);
                                     }),
                      m_languages.end());
    if (m_languages.empty())
        m_languages.push_back({"English",
                               {"File",
                                "Edit",
                                "View",
                                "New",
                                "Load",
                                "Save",
                                "Exit",
                                "Undo",
                                "Redo",
                                "Cut",
                                "Copy",
                                "Paste",
                                "Delete",
                                "Find",
                                "Find next",
                                "Find previous",
                                "Replace",
                                "Go to",
                                "Select all",
                                "Time and date",
                                "Language",
                                "Zoom",
                                "Zoom in",
                                "Zoom out",
                                "Reset zoom",
                                "Status bar",
                                "Word wrap",
                                "Christmas mode",
                                "Theme",
                                "Line",
                                "Column",
                                "Characters",
                                "Text exceeds the document size limit.",
                                "Font"}});
}
