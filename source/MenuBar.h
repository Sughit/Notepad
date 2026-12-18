#pragma once
#include "AppStyle.h"
#include "SubMenu.h"
#include <array>
struct ViewOptions
{
    bool status = true, wrap = false, christmas = false;
    int theme = 0, zoom = 100;
    std::array<int, AppStyle::ThemeCount> fontByTheme{};
    ViewOptions()
    {
        for (int i = 0; i < AppStyle::ThemeCount; ++i)
            fontByTheme[i] = AppStyle::themes[i].defaultFont;
    }
};
class MenuBar
{
    std::array<Rect, 3> m_buttons{};
    int m_active = -1, m_childIndex = -1;
    SubMenu m_main, m_child;

  public:
    void close() { m_active = m_childIndex = -1; }
    void refresh(const LanguageManager &lang, TextRenderer &text, const ViewOptions &options, int width,
                 int height);
    bool click(Point point, MenuAction &result);
    void draw(int width, const LanguageManager &lang, TextRenderer &text, const AppStyle::Theme &theme) const;
};
