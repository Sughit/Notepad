#include "MenuBar.h"
#include "AppStyle.h"
#include "TextRenderer.h"
using namespace AppStyle;
void MenuBar::refresh(const LanguageManager &lang, TextRenderer &text, const ViewOptions &options, int width,
                      int height)
{
    int x = MenuLeftPadding;
    for (int i = 0; i < 3; ++i)
    {
        int w = text.width(lang.label(static_cast<Label>(i))) + 2 * MenuButtonPadding;
        m_buttons[i] = {x, 0, w, MenuHeight};
        x += w + MenuButtonGap;
    }
    if (m_active < 0) return;
    m_main = SubMenu{};
    auto add = [&](Label id, const char *key = "", bool enabled = true, bool checked = false) {
        m_main.add(lang.label(id), {id}, key, checked, enabled);
    };
    switch (m_active)
    {
    case 0:
        add(Label::NewFile, "Ctrl+N", false);
        add(Label::Load, "Ctrl+O", false);
        add(Label::Save, "Ctrl+S", false);
        add(Label::Exit, "Alt+F4");
        break;
    case 1:
        add(Label::Undo, "Ctrl+Z");
        add(Label::Redo, "Ctrl+Y");
        add(Label::Cut, "Ctrl+X");
        add(Label::Copy, "Ctrl+C");
        add(Label::Paste, "Ctrl+V");
        add(Label::DeleteText, "Del");
        add(Label::Find, "Ctrl+F", false);
        add(Label::FindNext, "F3", false);
        add(Label::FindPrevious, "Shift+F3", false);
        add(Label::Replace, "Ctrl+H", false);
        add(Label::GoTo, "Ctrl+G", false);
        add(Label::SelectAll, "Ctrl+A");
        add(Label::DateTime, "F5");
        break;
    case 2:
        add(Label::Language, ">");
        add(Label::Zoom, ">");
        add(Label::Status, "", true, options.status);
        add(Label::Wrap, "", true, options.wrap);
        add(Label::Christmas, "", true, options.christmas);
        add(Label::Theme, ">");
        add(Label::Font, ">");
        break;
    }
    m_main.place(m_buttons[m_active].x, MenuHeight, width, height, text);
    if (m_childIndex < 0) return;
    m_child = SubMenu{};
    switch (m_main.action(m_childIndex).id)
    {
    case Label::Language:
        for (int i = 0; i < lang.count(); ++i)
            m_child.add(lang.languageName(i), {Label::Language, i}, "", i == lang.activeIndex());
        break;
    case Label::Zoom:
        m_child.add(lang.label(Label::ZoomIn), {Label::ZoomIn}, "Ctrl++");
        m_child.add(lang.label(Label::ZoomOut), {Label::ZoomOut}, "Ctrl+-");
        m_child.add(lang.label(Label::ResetZoom), {Label::ResetZoom}, "Ctrl+0");
        break;
    case Label::Font:
        for (int i = 0; i < FontCount; ++i)
            m_child.add(fonts[i], {Label::Font, i}, "", i == options.fontByTheme[options.theme]);
        break;
    case Label::Theme: {
        int i = 0;
        for (const auto &theme : themes)
            m_child.add(theme.name, {Label::Theme, i++});
        break;
    }
    default:
        break;
    }
    auto b = m_main.bounds();
    m_child.place(b.x + b.width, b.y + m_childIndex * SubMenuRowHeight, width, height, text, b.x);
}
bool MenuBar::click(Point point, MenuAction &result)
{
    for (int i = 0; i < 3; ++i)
        if (m_buttons[i].contains(point))
        {
            m_active = m_active == i ? -1 : i;
            m_childIndex = -1;
            return true;
        }
    if (m_active < 0) return point.y < MenuHeight;
    int child = m_childIndex < 0 ? -1 : m_child.itemAt(point);
    int item = m_main.itemAt(point);
    if (child >= 0)
        result = m_child.action(child);
    else if (item >= 0)
    {
        result = m_main.action(item);
        if (result.id == Label::Count) return true;
        if (result.id == Label::Language || result.id == Label::Theme || result.id == Label::Font ||
            result.id == Label::Zoom)
        {
            m_childIndex = m_childIndex == item ? -1 : item;
            result = {};
            return true;
        }
    }
    close();
    return true;
}
void MenuBar::draw(int width, const LanguageManager &lang, TextRenderer &text, const Theme &theme) const
{
    text.fillRect(0, 0, width, MenuHeight, theme.menu);
    for (int i = 0; i < 3; ++i)
    {
        const auto &b = m_buttons[i];
        if (i == m_active) text.fillRect(b.x, 0, b.width, b.height, theme.active);
        text.drawColored(b.x + MenuButtonPadding, (MenuHeight - text.height()) / 2,
                         lang.label(static_cast<Label>(i)), theme.foreground);
    }
    if (m_active >= 0) m_main.draw(text, theme, m_childIndex);
    if (m_childIndex >= 0) m_child.draw(text, theme);
}
