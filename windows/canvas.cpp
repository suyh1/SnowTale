#include "canvas.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <array>

Canvas::~Canvas() { release(); }
void Canvas::release() {
    if (previous)
        SelectObject(dc, previous);
    if (bitmap)
        DeleteObject(bitmap);
    if (dc)
        DeleteDC(dc);
    dc = nullptr;
    previous = bitmap = nullptr;
    pixels = nullptr;
}

bool Canvas::resize(int w, int h, float dpiScale) {
    if (pixels && w == width && h == height && scale == dpiScale)
        return true;
    release();
    width = w;
    height = h;
    scale = dpiScale;
    if (w <= 0 || h <= 0)
        return false;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    dc = CreateCompatibleDC(nullptr);
    void* data = nullptr;
    bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    if (!dc || !bitmap) {
        release();
        return false;
    }
    previous = SelectObject(dc, bitmap);
    pixels = static_cast<uint32_t*>(data);
    clear();
    return true;
}

void Canvas::clear() { std::memset(pixels, 0, size_t(width) * height * sizeof(*pixels)); }
void Canvas::clearArea(RECT area) {
    RECT bounds{0, 0, width, height}, clipped{};
    if (IntersectRect(&clipped, &area, &bounds))
        for (int y = clipped.top; y < clipped.bottom; ++y)
            std::fill_n(pixels + size_t(y) * width + clipped.left, clipped.right - clipped.left, 0u);
}
bool Canvas::hasVisiblePixels() const {
    return pixels && std::any_of(pixels, pixels + size_t(width) * height, [](uint32_t p) { return p >> 24; });
}
void Canvas::pixel(int x, int y, uint32_t rgb, unsigned a) {
    auto& dst = pixels[size_t(y) * width + x];
    const unsigned inv = 255 - a;
    auto channel = [&](unsigned shift) {
        return ((((rgb >> shift) & 255) * a + ((dst >> shift) & 255) * inv + 127) / 255) << shift;
    };
    dst = ((a + ((dst >> 24) * inv + 127) / 255) << 24) | channel(16) | channel(8) | channel(0);
}
void Canvas::disc(float cx, float cy, float r, uint32_t color) {
    cx *= scale;
    cy *= scale;
    r *= scale;
    float outer = r + 0.5f;
    for (int y = std::max(0, int(std::floor(cy - outer))); y < std::min(height, int(cy + outer + 1)); ++y) {
        for (int x = std::max(0, int(std::floor(cx - outer))); x < std::min(width, int(cx + outer + 1));
             ++x) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            float d2 = dx * dx + dy * dy;
            if (d2 >= outer * outer)
                continue;
            float coverage = std::min(1.f, outer - std::sqrt(d2));
            pixel(x, y, color, unsigned((color >> 24) * coverage));
        }
    }
}
void Canvas::ellipse(float x, float y, float rx, float ry, uint32_t color) {
    x *= scale;
    y *= scale;
    rx *= scale;
    ry *= scale;
    if (rx <= 0 || ry <= 0)
        return;
    for (int row = std::max(0, int(std::floor(y - ry))); row < std::min(height, int(std::ceil(y + ry)));
         ++row) {
        float v = (row + .5f - y) / ry;
        float span = rx * std::sqrt(std::max(0.f, 1 - v * v));
        for (int col = std::max(0, int(std::floor(x - span)));
             col < std::min(width, int(std::ceil(x + span))); ++col) {
            float coverage = std::min({1.f, col + 1 - (x - span), x + span - col});
            pixel(col, row, color, unsigned((color >> 24) * coverage));
        }
    }
}
void Canvas::polygon(float x, float y, float unit, std::initializer_list<POINT> points, uint32_t color) {
    std::array<float, 16> hits;
    if (points.size() < 3 || points.size() > hits.size() || unit <= 0)
        return;
    x *= scale;
    y *= scale;
    unit *= scale;
    auto bounds =
        std::minmax_element(points.begin(), points.end(), [](POINT a, POINT b) { return a.y < b.y; });
    int top = std::max(0, int(std::ceil(y + bounds.first->y * unit - .5f)));
    int bottom = std::min(height, int(std::ceil(y + bounds.second->y * unit - .5f)));
    for (int row = top; row < bottom; ++row) {
        float scan = (row + .5f - y) / unit;
        int n = 0;
        POINT prev = *(points.end() - 1);
        for (POINT p : points) {
            if ((prev.y > scan) != (p.y > scan))
                hits[n++] = x + unit * (prev.x + (scan - prev.y) * (p.x - prev.x) / (p.y - prev.y));
            prev = p;
        }
        std::sort(hits.begin(), hits.begin() + n);
        for (int i = 1; i < n; i += 2)
            for (int col = std::max(0, int(std::ceil(hits[i - 1] - .5f)));
                 col < std::min(width, int(std::ceil(hits[i] - .5f))); ++col)
                pixel(col, row, color, color >> 24);
    }
}
void Canvas::rect(float x, float y, float w, float h, uint32_t color) {
    int x0 = std::max(0, int(std::round(x * scale))), x1 = std::min(width, int(std::round((x + w) * scale)));
    int y0 = std::max(0, int(std::round(y * scale))), y1 = std::min(height, int(std::round((y + h) * scale)));
    for (int row = y0; row < y1; ++row)
        for (int col = x0; col < x1; ++col)
            pixel(col, row, color, color >> 24);
}
void Canvas::line(float x, float y, float endX, float endY, float thickness, uint32_t color) {
    float dx = endX - x, dy = endY - y;
    int steps = std::max(1, int(std::ceil(std::max(std::abs(dx), std::abs(dy)) * scale)));
    for (int i = 0; i <= steps; ++i) {
        float t = float(i) / steps;
        disc(x + dx * t, y + dy * t, thickness * 0.5f, color);
    }
}
void Canvas::triangle(float x, float y, float halfWidth, float h, uint32_t color) {
    int rows = std::max(1, int(std::ceil(h * scale)));
    for (int i = 0; i < rows; ++i) {
        float span = halfWidth * (i + 0.5f) / rows;
        rect(x - span, y + i / scale, 2 * span, 1 / scale, color);
    }
}
void Canvas::composite(HDC target, int x, int y) const {
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    AlphaBlend(target, x, y, width, height, dc, 0, 0, width, height, blend);
}
bool Canvas::present(HWND window, POINT origin) {
    POINT source{};
    SIZE size{width, height};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    return UpdateLayeredWindow(window, nullptr, &origin, &size, dc, &source, 0, &blend, ULW_ALPHA) != FALSE;
}
