#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

class TextRenderer
{
  private:
    HWND m_window = nullptr;            // identificatorul ferestrei
    HDC m_windowDc = nullptr;           // contextul grafic al ferestrei
    HDC m_dc = nullptr;                 // contextul grafic in care se deseneaza in prezent
    HBITMAP m_buffer = nullptr;         // imaginea temporara folosita la randare
    HGDIOBJ m_previousBitmap = nullptr; // bitmap-ul folosit anterior din contextul grafic
    HGDIOBJ m_previousFont = nullptr;   // fontul anterior
    HFONT m_font = nullptr;             // fontul creat de render
    HFONT m_editorFont = nullptr;
    int m_frameWidth = 0;   // latimea buffer-ului grafic
    int m_frameHeight = 0;  // inaltimea buffer-ului grafic
    bool m_isFrame = false; // indica daca se utilizeaza randarea intr-un buffer

  public:
    explicit TextRenderer(HWND window);
    ~TextRenderer();

    TextRenderer(const TextRenderer &) = delete;
    TextRenderer &operator=(const TextRenderer &) = delete;

    void setEditorFont(const std::string &name, int size);
    void useEditorFont(bool editor);
    void begin(bool frame = true);
    void end();
    void draw(int x, int y, const std::string &utf8);
    void drawColored(int x, int y, const std::string &utf8, COLORREF color);
    int pushClip(int left, int top, int right, int bottom);
    void popClip(int saved);
    void fillRect(int x, int y, int width, int height, COLORREF color);
    void frameRect(int x, int y, int width, int height, COLORREF color);
    void drawLine(int x1, int y1, int x2, int y2, COLORREF color);
    int width(const std::string &utf8);
    int height();
};