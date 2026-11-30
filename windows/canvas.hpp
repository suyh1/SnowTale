#pragma once
#include <windows.h>
#include <cstdint>

// A reusable, top-down premultiplied BGRA surface for the desktop compositor.
class Canvas {
public:
    Canvas() = default;
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    ~Canvas();
    bool resize(int width, int height, float dpiScale);
    void clear();
    void disc(float x, float y, float radius, uint32_t color);
    void rect(float x, float y, float w, float h, uint32_t color);
    void line(float x, float y, float endX, float endY, float thickness, uint32_t color);
    void triangle(float x, float y, float halfWidth, float height, uint32_t color);
    bool present(HWND window, POINT origin);
    bool hasVisiblePixels() const;

private:
    void release();
    void pixel(int x, int y, uint32_t rgb, unsigned alpha);
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    uint32_t* pixels = nullptr;
    int width = 0, height = 0;
    float scale = 1;
};
