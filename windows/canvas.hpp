#pragma once
#include <windows.h>
#include <cstdint>
#include <initializer_list>
#include <vector>

struct CanvasPoint {
    float x, y;
};
struct CanvasTransform {
    CanvasPoint origin, xAxis, yAxis;
    CanvasPoint map(float x, float y) const {
        return {origin.x + x * xAxis.x + y * yAxis.x, origin.y + x * xAxis.y + y * yAxis.y};
    }
};

// A reusable, top-down premultiplied BGRA surface for the desktop compositor.
class Canvas {
public:
    Canvas() = default;
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;
    ~Canvas();
    bool resize(int width, int height, float dpiScale);
    void clear();
    void clearArea(RECT pixelsToClear);
    void disc(float x, float y, float radius, uint32_t color);
    void ellipse(float x, float y, float rx, float ry, uint32_t color);
    void polygon(float x, float y, float unit, std::initializer_list<POINT> points, uint32_t color);
    void contour(const CanvasTransform& transform, std::initializer_list<CanvasPoint> path, uint32_t color);
    void oval(const CanvasTransform& transform, float x, float y, float rx, float ry, uint32_t color);
    void rect(float x, float y, float w, float h, uint32_t color);
    void line(float x, float y, float endX, float endY, float thickness, uint32_t color);
    void triangle(float x, float y, float halfWidth, float height, uint32_t color);
    bool present(HWND window, POINT origin);
    void composite(HDC target, int x, int y) const;
    bool hasVisiblePixels() const;

private:
    void release();
    void pixel(int x, int y, uint32_t rgb, unsigned alpha);
    template<class Scan>
    void rasterize(float left, float top, float right, float bottom, uint32_t color, Scan scan);
    std::vector<float> coverage, intersections;
    std::vector<CanvasPoint> vertices;
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    uint32_t* pixels = nullptr;
    int width = 0, height = 0;
    float scale = 1;
};
