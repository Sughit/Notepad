#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace AppStyle
{
    constexpr int InitialWidth = 1200;
    constexpr int InitialHeight = 750;
    constexpr int FrameDelayMs = 16;

    constexpr int MenuHeight = 34;
    constexpr int MenuLeftPadding = 10;
    constexpr int MenuButtonPadding = 13;
    constexpr int MenuButtonGap = 3;

    constexpr int SubMenuMinWidth = 160;
    constexpr int SubMenuRowHeight = 30;
    constexpr int SubMenuPadding = 12;
    constexpr int SubMenuCheckWidth = 18;

    constexpr int EditorPaddingX = 12;
    constexpr int EditorPaddingY = 9;
    constexpr int FontSize = 18;
    constexpr int StatusHeight = 28;
    constexpr int TabSpaces = 4;
    constexpr const char *fonts[] = {"Consolas", "Lucida Console", "Georgia",
                                     "Segoe UI", "Courier New",    "Verdana"};
    struct Theme
    {
        const char *name;
        int defaultFont;
        COLORREF background, foreground;
        COLORREF menu, popup, status, active, border, muted;
    };
    constexpr Theme themes[] = {
        {"Classic", 0, RGB(255, 255, 255), RGB(24, 30, 40), RGB(237, 241, 247), RGB(252, 253, 255),
         RGB(225, 233, 244), RGB(201, 225, 253), RGB(165, 180, 200), RGB(99, 111, 128)},
        {"Midnight", 1, RGB(21, 27, 42), RGB(229, 234, 248), RGB(31, 40, 61), RGB(39, 49, 73),
         RGB(27, 36, 55), RGB(57, 78, 118), RGB(75, 93, 128), RGB(156, 171, 200)},
        {"Sepia", 2, RGB(249, 240, 217), RGB(69, 48, 31), RGB(237, 220, 186), RGB(255, 248, 229),
         RGB(229, 208, 169), RGB(222, 194, 146), RGB(174, 142, 99), RGB(130, 105, 79)},
        {"Forest", 3, RGB(17, 44, 37), RGB(208, 242, 217), RGB(24, 58, 48), RGB(30, 68, 56), RGB(12, 37, 31),
         RGB(45, 93, 75), RGB(74, 119, 99), RGB(150, 185, 164)}};
    constexpr int ThemeCount = sizeof(themes) / sizeof(themes[0]);
    constexpr int FontCount = sizeof(fonts) / sizeof(fonts[0]);
} // namespace AppStyle
