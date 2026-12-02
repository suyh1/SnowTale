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
    coverage.resize(w);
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

// Subpixel coverage keeps small eyes, tapered feathers and tilted outlines smooth
// on the transparent overlay. Composite once per pixel, including translucent edges.
template<class Scan>
void Canvas::rasterize(float left, float top, float right, float bottom, uint32_t color, Scan scan) {
    int x0 = std::max(0, int(std::floor(left))), x1 = std::min(width, int(std::ceil(right)));
    int y0 = std::max(0, int(std::floor(top))), y1 = std::min(height, int(std::ceil(bottom)));
    if (x0 >= x1 || y0 >= y1)
        return;
    constexpr int samples = 3;
    const float alpha = float(color >> 24) / samples;
    auto span = [&](float start, float end) {
        start = std::max(float(x0), start);
        end = std::min(float(x1), end);
        if (start >= end)
            return;
        int first = int(start), last = int(std::ceil(end)) - 1;
        if (first == last) {
            coverage[first] += end - start;
            return;
        }
        coverage[first] += first + 1 - start;
        for (int x = first + 1; x < last; ++x)
            coverage[x] += 1;
        coverage[last] += end - last;
    };
    for (int row = y0; row < y1; ++row) {
        std::fill(coverage.begin() + x0, coverage.begin() + x1, 0.f);
        for (int s = 0; s < samples; ++s)
            scan(row + (s + .5f) / samples, span);
        for (int x = x0; x < x1; ++x) {
            auto a = unsigned(std::min(coverage[x], float(samples)) * alpha + .5f);
            if (a == 255)
                pixels[size_t(row) * width + x] = color;
            else if (a)
                pixel(x, row, color, a);
        }
    }
}

void Canvas::contour(const CanvasTransform& transform, std::initializer_list<CanvasPoint> path, uint32_t color) {
    if (path.size() < 3)
        return;
    vertices.clear();
    intersections.resize(path.size());
    for (auto point : path) {
        auto v = transform.map(point.x, point.y);
        vertices.push_back({v.x * scale, v.y * scale});
    }
    float l = vertices[0].x, t = vertices[0].y, r = l, b = t;
    for (auto v : vertices) {
        l = std::min(l, v.x);
        r = std::max(r, v.x);
        t = std::min(t, v.y);
        b = std::max(b, v.y);
    }
    rasterize(l, t, r, b, color, [&](float y, auto span) {
        size_t count = 0;
        auto prev = vertices.back();
        for (auto v : vertices) {
            if ((prev.y > y) != (v.y > y))
                intersections[count++] = prev.x + (y - prev.y) * (v.x - prev.x) / (v.y - prev.y);
            prev = v;
        }
        std::sort(intersections.begin(), intersections.begin() + count);
        for (size_t i = 1; i < count; i += 2)
            span(intersections[i - 1], intersections[i]);
    });
}

void Canvas::oval(const CanvasTransform& transform, float x, float y, float rx, float ry, uint32_t color) {
    if (rx <= 0 || ry <= 0)
        return;
    auto center = transform.map(x, y);
    float cx = center.x * scale, cy = center.y * scale;
    float a = transform.xAxis.x * rx * scale, b = transform.xAxis.y * rx * scale;
    float c = transform.yAxis.x * ry * scale, d = transform.yAxis.y * ry * scale;
    float w = std::hypot(a, c), h = std::hypot(b, d);
    if (h < .001f)
        return;
    float shear = (a * b + c * d) / (h * h), radius = std::abs(a * d - b * c) / h;
    rasterize(cx - w, cy - h, cx + w, cy + h, color, [&](float scan, auto span) {
        float dy = scan - cy, v = dy / h;
        if (std::abs(v) < 1) {
            float half = radius * std::sqrt(1 - v * v), mid = cx + shear * dy;
            span(mid - half, mid + half);
        }
    });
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
