#include "season_art.hpp"
#include <cmath>

namespace {
constexpr uint32_t ivory = 0xfffff1d8, charcoal = 0xff363d45;
// Motifs use a common twenty-unit drawing grid for desktop toys, pedestals and processions.
struct Brush {
    Canvas& c;
    float x, y, u;
    void oval(float a, float b, float w, float h, uint32_t color) {
        c.ellipse(x + a * u, y + b * u, w * u, h * u, color);
    }
    void stroke(float a, float b, float d, float e, float w, uint32_t color) {
        c.line(x + a * u, y + b * u, x + d * u, y + e * u, w * u, color);
    }
    void fill(std::initializer_list<POINT> points, uint32_t color) { c.polygon(x, y, u, points, color); }
};
void flower(Brush& b, float x, float y, float r, uint32_t petal, uint32_t pollen) {
    for (int i = 0; i < 5; ++i) {
        float a = i * 1.25664f;
        b.oval(x + r * .6f * std::sin(a), y - r * .6f * std::cos(a), r * .52f, r * .52f, petal);
    }
    b.oval(x, y, r * .28f, r * .28f, pollen);
}
} // namespace

void drawMotif(Canvas& c, const Theme& t, Motif motif, float x, float y, float size) {
    Brush b{c, x, y, size / 10};
    auto ink = t.ink, color = t.color, light = t.highlight;
    switch (motif) {
    case Motif::Knot:
        for (int k : {-2, 0, 2}) {
            b.stroke(k - 5, -2, k, 3, 1.6f, color);
            b.stroke(k, 3, k + 5, -2, 1.6f, color);
            b.stroke(k + 5, -2, k, -7, 1.6f, color);
            b.stroke(k, -7, k - 5, -2, 1.6f, color);
        }
        b.stroke(-3, 2, -1, 5, 1.2f, light);
        b.stroke(3, 2, 1, 5, 1.2f, light);
        for (int k : {-2, 2}) {
            b.oval(k, 5, 1, 1, light);
            b.stroke(k, 6, k, 10, 1.7f, color);
        }
        break;
    case Motif::RabbitLantern:
        b.stroke(-6, -3, 0, -9, .6f, ink);
        b.stroke(0, -9, 5, -4, .6f, ink);
        b.oval(-1, 2, 7, 4.8f, light);
        b.oval(4, -1, 3.6f, 3.8f, ivory);
        b.fill({{2, -3}, {-3, -8}, {-1, -8}, {5, -4}}, ivory);
        b.oval(5, -2, .9f, .9f, color);
        b.oval(-7, 0, 2, 2, ivory);
        b.stroke(-6, 6, 5, 6, 1.5f, color);
        for (int k : {-4, 4})
            b.oval(k, 7, 1.4f, 1.4f, ink);
        break;
    case Motif::Paddy:
        for (int k : {-1, 1}) {
            float a = 4.f * k;
            b.stroke(a, 7, a - 4, -3, 1.4f, color);
            b.stroke(a, 7, a + 1, -8, 1.1f, light);
            b.stroke(a, 7, a + 4, -1, 1.2f, color);
            b.stroke(a - 4, 8, a + 2, 8, .8f, ink);
        }
        break;
    case Motif::LotusLeaf:
        b.stroke(-1, 8, 1, -4, 1.2f, ink);
        b.oval(0, -3, 9, 4, color);
        b.fill({{0, -3}, {-5, 0}, {-1, 1}}, ink);
        b.stroke(1, -3, 6, -5, .6f, light);
        b.oval(-4, -4, 1.1f, 1.1f, ivory);
        break;
    case Motif::Fan:
        b.oval(0, -3, 7.8f, 6.4f, light);
        for (int k : {-2, -1, 0, 1, 2})
            b.stroke(0, 3, 3 * k, -6 + std::abs(k), .6f, color);
        b.stroke(0, 3, 0, 9, 1.3f, ink);
        break;
    case Motif::Icicle:
        b.fill({{-9, -6}, {8, -6}, {8, -3}, {5, 2}, {4, -2}, {0, 9}, {-2, -1}, {-5, 4}, {-7, -2}}, color);
        b.stroke(-8, -6, 8, -6, 2, light);
        b.stroke(1, -3, 0, 4, .8f, light);
        break;
    case Motif::Lantern:
        b.stroke(0, -10, 0, 10, 1.1f, light);
        b.oval(0, -1, 8, 6.5f, ink);
        b.oval(0, -1, 7, 6, color);
        b.oval(0, -1, 3.4f, 6, light);
        b.stroke(-3, -7, 3, -7, 1.5f, light);
        b.stroke(-3, 5, 3, 5, 1.5f, light);
        for (int k : {-1, 0, 1})
            b.stroke(k, 7, k, 10, 0.7f, color);
        break;
    case Motif::Firework:
    case Motif::Snowflake:
        for (int i = 0; i < (motif == Motif::Firework ? 9 : 6); ++i) {
            float a = i * (motif == Motif::Firework ? .69813f : 1.0472f), dx = std::sin(a), dy = std::cos(a);
            if (motif == Motif::Firework) {
                b.stroke(3 * dx, 3 * dy, 7 * dx, 7 * dy, 1.2f, i % 2 ? color : light);
                b.oval(9 * dx, 9 * dy, .75f, .75f, light);
            } else {
                b.stroke(0, 0, 9 * dx, 9 * dy, 1.1f, light);
                for (int side : {-1, 1})
                    b.stroke(5 * dx, 5 * dy, 7 * dx + side * 2 * dy, 7 * dy - side * 2 * dx, 1, color);
            }
        }
        b.oval(0, 0, 1.5f, 1.5f, light);
        break;
    case Motif::Blossom:
    case Motif::Plum:
        b.stroke(-7, 9, 3, -5, 1.9f, ink);
        b.stroke(-3, 4, -8, -2, 1.2f, ink);
        b.stroke(0, 0, 8, -2, 1.2f, ink);
        flower(b, 3, -6, 3.7f, color, light);
        flower(b, -7, -3, 2.8f, color, light);
        flower(b, 7, -2, 2.3f, light, color);
        break;
    case Motif::Bowl:
    case Motif::Dumpling:
        b.fill({{-9, 0}, {9, 0}, {6, 6}, {3, 8}, {-3, 8}, {-7, 5}}, color);
        b.oval(0, .2f, 9, 2.5f, ink);
        if (motif == Motif::Bowl) {
            for (int i = -2; i <= 2; ++i)
                b.oval(i * 2.3f, -.3f + (i % 2), 1.6f, 1.2f, i % 2 ? light : color);
        } else {
            for (int i = -1; i <= 1; ++i) {
                b.oval(i * 4, -1, 2.8f, 2.8f, ivory);
                b.stroke(i * 4 - 1, -3, i * 4, -1, 0.65f, color);
            }
        }
        b.stroke(-3, -4, -4, -7, .8f, light);
        b.stroke(2, -5, 3, -9, .8f, light);
        break;
    case Motif::Dragon:
        b.fill({{-8, 8},
                {-7, 1},
                {-6, -3},
                {-9, -5},
                {-4, -5},
                {-5, -8},
                {0, -5},
                {4, -5},
                {5, -2},
                {10, -1},
                {10, 2},
                {4, 3},
                {0, 2},
                {-3, 7}},
               color);
        b.stroke(-4, -4, -3, -9, 1.3f, light);
        b.stroke(-3, -7, -6, -9, 1, light);
        b.oval(2, -3, 1.6f, 1.6f, ivory);
        b.oval(2.4f, -3, .8f, .8f, ink);
        b.stroke(6, 2, 8, 5, .8f, light);
        b.stroke(8, 5, 11, 4, .8f, light);
        break;
    case Motif::Boat:
        b.fill({{-11, -2}, {-7, 1}, {5, 1}, {7, -3}, {10, -3}, {7, 4}, {4, 6}, {-5, 6}, {-9, 3}}, color);
        b.stroke(-6, 3, 5, 3, 1.4f, light);
        b.fill({{4, 1}, {5, -6}, {8, -9}, {7, -6}, {10, -6}, {12, -4}, {10, -2}, {7, -3}, {7, 1}}, color);
        b.oval(8, -5, .7f, .7f, ivory);
        for (int k : {-4, 0, 4}) {
            b.oval(k, -1, 1.15f, 1.15f, light);
            b.stroke(k, 1, k - 3, 8, .8f, ink);
        }
        break;
    case Motif::Sapling:
    case Motif::Leaf:
        if (motif == Motif::Sapling) {
            b.stroke(0, 8, 0, -4, 1.4f, ink);
            b.fill({{0, 1}, {-6, 0}, {-9, -6}, {-4, -5}, {0, -2}}, color);
            b.fill({{0, -2}, {2, -7}, {8, -9}, {7, -4}, {3, -1}}, light);
            b.oval(0, 8, 5, 1.5f, ink);
        } else {
            b.fill({{-7, 6},
                    {-8, 0},
                    {-9, -3},
                    {-4, -2},
                    {-4, -7},
                    {-1, -4},
                    {4, -10},
                    {4, -5},
                    {9, -6},
                    {7, 0},
                    {9, 1},
                    {2, 5}},
                   color);
            b.stroke(-9, 9, 5, -5, 1, ink);
            b.stroke(-3, 3, 3, 2, .8f, light);
        }
        break;
    case Motif::Grain:
    case Motif::Reed:
        for (int k = -1; k <= 1; ++k) {
            float tip = k * 5.f;
            b.stroke(-1 + k, 9, tip, -6 + (k & 1), 1, ink);
            if (motif == Motif::Reed) {
                b.oval(tip, -5, 1.8f, 4.6f, light);
                b.stroke(tip - 1, -5, tip - 3, -8, .7f, color);
            } else
                for (int i = 0; i < 3; ++i) {
                    float a = tip * (1 - i * .14f), v = -6 + i * 2.4f;
                    b.oval(a - 1.2f, v, 1.4f, 2, color);
                    b.oval(a + 1.2f, v - 1, 1.35f, 1.9f, light);
                }
        }
        break;
    case Motif::Pinwheel:
        b.stroke(0, -1, 0, 10, 1.1f, ink);
        b.fill({{0, 0}, {-7, -5}, {-3, -9}}, color);
        b.fill({{0, 0}, {5, -7}, {9, -3}}, light);
        b.fill({{0, 0}, {7, 5}, {3, 9}}, color);
        b.fill({{0, 0}, {-5, 7}, {-9, 3}}, light);
        b.oval(0, 0, 1.2f, 1.2f, ink);
        break;
    case Motif::Magpie:
    case Motif::Swallow:
        b.fill({{-10, -8},
                {-3, -6},
                {2, -1},
                {5, -4},
                {8, -3},
                {10, -1},
                {7, 0},
                {3, 3},
                {-1, 4},
                {-8, 8},
                {-5, 2},
                {-10, 3},
                {-4, -1}},
               ink);
        b.fill({{-5, -4}, {-1, -2}, {2, 1}, {-1, 2}}, motif == Motif::Magpie ? ivory : color);
        b.oval(6, -2, .65f, .65f, light);
        break;
    case Motif::MoonRabbit:
        b.oval(1, -1, 8.5f, 8.5f, light);
        b.oval(5, -4, 1.5f, 1.5f, color);
        b.oval(-3, 5, 5, 3.5f, ivory);
        b.oval(-5, 1, 3.1f, 3.1f, ivory);
        b.oval(-6, -3, 1, 3.6f, ivory);
        b.oval(-3, -2, 1, 3.3f, ivory);
        b.oval(-6, 1, .65f, .65f, ink);
        b.oval(2, 5, 1.6f, 1.6f, ivory);
        break;
    case Motif::Summit:
        b.fill({{-10, 7}, {-3, -5}, {2, 0}, {6, -8}, {11, 7}}, ink);
        b.fill({{-5, -2}, {-3, -5}, {0, -2}, {-2, -3}}, light);
        b.fill({{2, 0}, {6, -8}, {9, 0}, {6, -2}, {5, 0}, {4, -2}}, light);
        b.stroke(-7, 8, 8, 8, 1, color);
        break;
    case Motif::Kite:
        b.fill({{0, -9}, {8, -2}, {0, 6}, {-8, -2}}, color);
        b.fill({{0, -9}, {8, -2}, {0, -1}}, light);
        b.stroke(-7, -2, 7, -2, .7f, ink);
        b.stroke(0, -8, 0, 6, .7f, ink);
        b.stroke(0, 6, 3, 9, .8f, ink);
        b.stroke(3, 9, 6, 8, .8f, color);
        break;
    case Motif::Frog:
        b.oval(0, 5, 8, 2.5f, ink);
        b.oval(0, 1, 6.5f, 5, color);
        for (int k : {-1, 1}) {
            b.oval(4 * k, -3, 2.6f, 2.6f, light);
            b.oval(4 * k, -3, .9f, 1.2f, ink);
        }
        b.stroke(-2, 2, 2, 2, .9f, ink);
        break;
    case Motif::Willow:
        b.stroke(-4, 9, -3, -6, 1.8f, ink);
        b.stroke(-3, -6, 4, -8, 1.2f, ink);
        for (int k = -2; k <= 2; ++k) {
            float a = k * 2.7f;
            b.stroke(-3, -6, a, -7, 1, ink);
            b.stroke(a, -7, a + 1, 2 - std::abs(k), .8f, color);
            for (int j = 0; j < 3; ++j)
                b.oval(a + 1, -5 + j * 2, 1.1f, 1.6f, j % 2 ? light : color);
        }
        break;
    case Motif::Lotus:
        b.oval(-1, 5, 8.5f, 2.5f, ink);
        b.stroke(1, 5, 1, -2, .9f, ink);
        b.fill({{-8, -5}, {-3, -4}, {0, -9}, {3, -5}, {8, -6}, {5, 0}, {0, 2}, {-4, 0}}, color);
        b.fill({{-3, -3}, {0, -7}, {3, -3}, {0, 0}}, light);
        break;
    case Motif::Cicada:
        b.oval(0, -1, 2.5f, 6, ink);
        for (int k : {-1, 1}) {
            b.oval(k * 4, 2, 2.8f, 6, light);
            b.stroke(k * 2, -3, k * 5, 6, .8f, color);
        }
        b.oval(0, -5, 3, 2.6f, ink);
        break;
    case Motif::Dew:
        b.fill({{-10, 4}, {-3, 2}, {9, -2}, {7, 4}, {-2, 8}}, ink);
        b.fill({{-3, -1}, {1, -9}, {5, -1}}, color);
        b.oval(1, -1, 4, 4, color);
        b.oval(0, -2, 1, 1.5f, light);
        break;
    }
}

void drawOffering(Canvas& c, ThemeId id, float x, float y, float size) {
    const auto& t = themeInfo(id);
    Brush b{c, x, y, size / 10};
    if (id == ThemeId::DragonBoat) {
        b.fill({{-9, 6}, {-5, -2}, {2, -8}, {9, 5}, {2, 8}}, t.color);
        b.stroke(-5, -1, 5, 6, 1.5f, t.highlight);
        b.stroke(5, -3, -4, 6, 1.3f, t.ink);
    } else if (id == ThemeId::SpringFestival || id == ThemeId::NewYearsEve) {
        b.fill({{-6, -8}, {6, -8}, {6, 8}, {-6, 8}}, 0xffda463e);
        b.stroke(-6, -6, 0, -1, 1, t.highlight);
        b.stroke(0, -1, 6, -6, 1, t.highlight);
        b.oval(0, 0, 2, 2, t.highlight);
    } else if (id == ThemeId::MidAutumn) {
        flower(b, 0, 0, 7, t.color, t.highlight);
    } else
        drawMotif(c, t, t.motif, x, y, size);
}

void drawSeasonStand(Canvas& c, ThemeId id, float x, float floor, int n, float size) {
    const auto& t = themeInfo(id);
    float r = size + n * .65f;
    c.ellipse(x, floor - 2, r * .91f, 2.7f, t.ink);
    c.rect(x - r * .58f, floor - 6, r * 1.16f, 4, t.color);
    drawMotif(c, t, t.motif, x, floor - r - 6, r);
    for (int i = 0; i < n; ++i) {
        float a = 2.9f + i * .57f;
        drawOffering(c, id, x + std::cos(a) * r * .99f, floor - 7 - r + std::sin(a) * r, 3.1f);
    }
}

void drawProcession(Canvas& c, const Theme& t, float x, float y, float time) {
    float wave = std::sin(time * 3);
    switch (t.flight) {
    case Flight::DancingDragon:
        for (int i = 7; i > 0; --i) {
            float v = y + std::sin(time * 4 - i * .7f) * 6;
            c.disc(x - i * 5.f, v, 4.4f, t.color);
            c.disc(x - i * 5.f, v - 2, 1.4f, t.highlight);
        }
        drawMotif(c, t, Motif::Dragon, x, y + wave * 3, 13);
        break;
    case Flight::DragonBoat:
        drawMotif(c, t, Motif::Boat, x, y, 26);
        for (int k = -1; k <= 1; ++k) {
            c.disc(x + k * 8.f, y - 1, 2.7f, t.highlight);
            c.line(x + k * 8.f, y + 3, x + k * 8.f - 7 + wave * 4, y + 18, 1.9f, t.color);
        }
        break;
    case Flight::Kite:
        for (int i = 0; i < 5; ++i)
            c.line(x - 10 - i * 7.f, y + 9 + std::sin(time + i * .5f) * 3, x - 17 - i * 7.f,
                   y + 9 + std::sin(time + (i + 1) * .5f) * 3, 1, t.highlight);
        drawMotif(c, t, Motif::Kite, x, y, 19);
        drawMotif(c, t, Motif::Kite, x - 34, y + 8 + wave * 2, 9);
        break;
    case Flight::Birds:
        for (int i = 0; i < (t.motif == Motif::Magpie ? 2 : 3); ++i)
            drawMotif(c, t, t.motif == Motif::Magpie ? Motif::Magpie : Motif::Swallow, x - i * 21.f,
                      y + std::sin(time * 4 + i) * 3 + (i % 2) * 8, i == 0 ? 14.f : 10.f);
        break;
    case Flight::Moon:
        c.ellipse(x - 9, y + 12, 25, 3, t.color);
        drawMotif(c, t, t.motif == Motif::MoonRabbit ? Motif::MoonRabbit : Motif::Snowflake, x, y, 17);
        break;
    case Flight::Lanterns:
        for (int i = 0; i < 3; ++i)
            drawMotif(c, t, Motif::Lantern, x - i * 19.f, y + (i % 2) * 8 + std::sin(time + i) * 2,
                      14.f - i * 2);
        break;
    case Flight::Skiff: {
        Brush b{c, x, y, 2};
        b.fill({{-13, 1}, {-7, 3}, {7, 3}, {14, 0}, {9, 6}, {-7, 6}}, t.ink);
        b.stroke(-6, 4, 8, 4, 1, t.highlight);
        b.stroke(6, 2, 11 + wave, 9, 1, t.color);
        drawMotif(c, t, t.motif, x - 3, y - 5, 10);
        break;
    }
    }
}

void drawDrift(Canvas& c, const Theme& t, float x, float y, float r, float phase) {
    auto color = (std::sin(phase) > 0 ? t.color : t.highlight) & 0xffffff;
    color |= r < 1.6f ? 0xa0000000 : 0xdc000000;
    switch (t.drift) {
    case Drift::Rain:
        c.line(x, y, x - 1.2f * r, y + 2.8f * r, .9f, color);
        break;
    case Drift::Ribbon: {
        float bend = std::sin(phase * 2) * r;
        c.line(x - bend, y - r * 1.8f, x + bend, y, r * .75f, color);
        c.line(x + bend, y, x - bend * .6f, y + r * 1.4f, r * .6f, color);
        break;
    }
    case Drift::Petal:
        c.ellipse(x, y, r * (.75f + .4f * std::sin(phase)), r * 1.15f, color);
        if (r > 2)
            c.ellipse(x + .65f * r, y - .4f * r, r * .65f, r * .7f, color);
        break;
    case Drift::Leaf:
        c.polygon(x, y, r * .32f, {{-5, 2}, {-2, -2}, {5, -3}, {3, 1}, {-2, 3}}, color);
        break;
    case Drift::Grain:
        c.ellipse(x, y, r * .63f, r * 1.25f, color);
        break;
    case Drift::Star:
        c.polygon(x, y, r * .30f, {{0, -6}, {1, -1}, {5, 0}, {1, 1}, {0, 6}, {-1, 1}, {-5, 0}, {-1, -1}},
                  color);
        break;
    case Drift::Spark:
        c.line(x, y, x + r, y - r * 1.6f, r * .85f, color);
        break;
    case Drift::Snow:
        c.disc(x, y, r * .8f, color);
        if (r > 2.5f) {
            c.line(x - r * 1.4f, y, x + r * 1.4f, y, 1, color);
            c.line(x, y - r * 1.4f, x, y + r * 1.4f, 1, color);
        }
        break;
    }
}

void drawSeasonBuddy(Canvas& c, const Theme& t, int kind, float x, float y, float stride, bool floating) {
    if (floating) {
        c.line(x - 12, y - 25, x - 3, y - 12, 1, t.ink);
        c.line(x + 12, y - 25, x + 3, y - 12, 1, t.ink);
        c.ellipse(x, y - 25, 13, 4, t.highlight);
    }
    Brush b{c, x, y - 9, 1};
    if (kind == 1 || kind == 5) {
        drawMotif(c, t, kind == 1 ? Motif::Swallow : Motif::Magpie, x, y - 10 - stride, 10);
    } else if (kind == 3) {
        b.fill({{-4, 0}, {-10, -5}, {-8, 0}, {-10, 5}}, t.color);
        b.oval(1, 0, 7, 4.5f, ivory);
        b.oval(2, -1, 3, 3, t.color);
        b.oval(6, -1, 1, 1, charcoal);
    } else {
        uint32_t fur = kind == 4 ? 0xffd29a63 : ivory;
        b.oval(-3 - stride, 7, 2.8f, 1.8f, fur);
        b.oval(3 + stride, 7, 2.8f, 1.8f, fur);
        b.oval(0, 2, 5.5f, 6, fur);
        if (kind == 0) {
            for (int k : {-1, 1}) {
                b.oval(k * 3, -11, 1.8f, 4.5f, fur);
                b.oval(k * 3, -12, .7f, 2.5f, t.color);
            }
        } else if (kind == 2) {
            for (int k : {-1, 1})
                b.oval(k * 4, -9, 2.5f, 2.5f, charcoal);
        } else
            b.fill({{-6, -6}, {-5, -13}, {-1, -9}, {2, -9}, {6, -12}, {6, -5}}, fur);
        b.oval(0, -5, 6, 5, fur);
        for (int k : {-1, 1})
            b.oval(k * 2.5f, -6, kind == 2 ? 1.9f : .85f, kind == 2 ? 2 : 1, charcoal);
        b.oval(0, -3, .95f, .8f, charcoal);
        b.stroke(-3, 0, 3, 1, 1.7f, t.color);
    }
}
