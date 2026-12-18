#pragma once
#include "Geometry.h"
#include "LanguageManager.h"
class TextRenderer;
namespace AppStyle
{
    struct Theme;
}

struct MenuAction
{
    Label id = Label::Count;
    int index = -1;
};
class SubMenu
{
    struct Item
    {
        std::string name, shortcut;
        MenuAction action;
        bool checked, enabled;
    };
    std::vector<Item> m_items;
    Rect m_bounds;

  public:
    void add(std::string name, MenuAction action, const std::string &shortcut = "", bool checked = false,
             bool enabled = true);
    void place(int x, int y, int width, int height, TextRenderer &text, int parentLeft = -1);
    int itemAt(Point p) const;
    MenuAction action(int index) const;
    Rect bounds() const { return m_bounds; }
    void draw(TextRenderer &text, const AppStyle::Theme &theme, int active = -1) const;
};
