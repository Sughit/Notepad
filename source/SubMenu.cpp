#include <utility>
#include "SubMenu.h"
#include "TextRenderer.h"
#include "AppStyle.h"
#include <algorithm>
using namespace AppStyle;
void SubMenu::add(std::string name, MenuAction action, const std::string &shortcut, bool checked,
                  bool enabled)
{
    m_items.push_back({std::move(name), shortcut, action, checked, enabled});
}
void SubMenu::place(int x, int y, int width, int height, TextRenderer &text, int parentLeft)
{
    int w = SubMenuMinWidth, h = static_cast<int>(m_items.size()) * SubMenuRowHeight;
    for (const auto &item : m_items)
        w = std::max(w, SubMenuCheckWidth + 3 * SubMenuPadding + text.width(item.name) +
                            text.width(item.shortcut));
    if (x + w > width && parentLeft >= 0) x = parentLeft - w;
    m_bounds = {std::max(0, std::min(x, width - w)), std::max(MenuHeight, std::min(y, height - h)), w, h};
}
int SubMenu::itemAt(Point p) const
{
    return m_bounds.contains(p) ? (p.y - m_bounds.y) / SubMenuRowHeight : -1;
}
MenuAction SubMenu::action(int index) const
{
    const auto &item = m_items.at(index);
    return item.enabled ? item.action : MenuAction{};
}
void SubMenu::draw(TextRenderer &text, const Theme &theme, int active) const
{
    const Rect &b = m_bounds;
    text.fillRect(b.x, b.y, b.width, b.height, theme.popup);
    for (int i = 0; i < static_cast<int>(m_items.size()); ++i)
    {
        const auto &item = m_items[i];
        int y = b.y + i * SubMenuRowHeight;
        if (active == i) text.fillRect(b.x, y, b.width, SubMenuRowHeight, theme.active);
        y += (SubMenuRowHeight - text.height()) / 2;
        COLORREF color = item.enabled ? theme.foreground : theme.muted;
        if (item.checked) text.drawColored(b.x + 6, y, "\xE2\x9C\x93", color);
        text.drawColored(b.x + SubMenuCheckWidth + SubMenuPadding, y, item.name, color);
        text.drawColored(b.x + b.width - SubMenuPadding - text.width(item.shortcut), y, item.shortcut, color);
    }
    text.frameRect(b.x, b.y, b.width, b.height, theme.border);
}
