#include "buddy_art.hpp"
#include "season_art.hpp"
#include <algorithm>
#include <cmath>

BuddyBrush BuddyBrush::part(float x, float y, float radians) const {
    auto pivot = axes.map(x, y);
    if (radians == 0)
        return {canvas, {pivot, axes.xAxis, axes.yAxis}};
    float c = std::cos(radians), s = std::sin(radians);
    return {canvas, {pivot, {axes.xAxis.x * c + axes.yAxis.x * s, axes.xAxis.y * c + axes.yAxis.y * s},
                            {axes.yAxis.x * c - axes.xAxis.x * s, axes.yAxis.y * c - axes.xAxis.y * s}}};
}
void BuddyBrush::oval(float x, float y, float rx, float ry, uint32_t color) const {
    canvas.oval(axes, x, y, rx, ry, color);
}
void BuddyBrush::dot(float x, float y, float radius, uint32_t color) const { oval(x, y, radius, radius, color); }
void BuddyBrush::fill(std::initializer_list<BuddyPoint> points, uint32_t color) const {
    canvas.contour(axes, points, color);
}
void BuddyBrush::line(float x1, float y1, float x2, float y2, float width, uint32_t color) const {
    auto a = axes.map(x1, y1), b = axes.map(x2, y2);
    float scale = std::hypot(axes.xAxis.x, axes.xAxis.y);
    canvas.line(a.x, a.y, b.x, b.y, width * scale, color);
}
void BuddyBrush::curve(BuddyPoint from, BuddyPoint control, BuddyPoint to, float width, uint32_t color) const {
    // Subdivide more strongly bent curves; short, nearly straight seams need few segments.
    float bend = std::hypot(from.x - 2 * control.x + to.x, from.y - 2 * control.y + to.y);
    int segments = std::clamp(int(std::ceil(std::sqrt(bend * std::hypot(axes.xAxis.x, axes.xAxis.y)))), 2, 16);
    auto prev = from;
    for (int i = 1; i <= segments; ++i) {
        float t = float(i) / segments, u = 1 - t;
        BuddyPoint next{u * u * from.x + 2 * u * t * control.x + t * t * to.x,
                        u * u * from.y + 2 * u * t * control.y + t * t * to.y};
        line(prev.x, prev.y, next.x, next.y, width, color);
        prev = next;
    }
}

namespace {
float ease(float start, float end, float t) {
    float v = std::clamp((t - start) / (end - start), 0.f, 1.f);
    return v * v * (3 - 2 * v);
}

void drawCanopy(BuddyBrush root, const Theme& theme, bool classic, const BuddyMotion& m) {
    float spread = m.chute;
    if (spread < .02f)
        return;
    uint32_t ink = classic ? 0xff69434a : theme.ink;
    uint32_t silk = classic ? 0xffc04a45 : theme.color;
    uint32_t lining = classic ? 0xffffe7bb : theme.highlight;
    auto canopy = root.part(-1 - m.swing * 5, -24 - 27 * spread, -.08f * m.swing);
    canopy.axes.xAxis.x *= .1f + .9f * spread;
    canopy.axes.xAxis.y *= .1f + .9f * spread;
    canopy.axes.yAxis.x *= .35f + .65f * spread;
    canopy.axes.yAxis.y *= .35f + .65f * spread;
    for (int side : {-1, 1}) {
        auto tip = canopy.axes.map(side * 20.f, 1), knot = root.axes.map(side * 8.f, -19);
        float weight = std::abs(root.axes.xAxis.x);
        root.canvas.line(tip.x, tip.y, knot.x, knot.y, 1.15f * weight, ink);
        tip = canopy.axes.map(side * 8.f, 1.8f);
        root.canvas.line(tip.x, tip.y, knot.x, knot.y, .7f * weight, lining);
    }
    canopy.fill({{-21,2},{-19,-4},{-13,-10},{-5,-13},{1,-14},{9,-12},{16,-8},{20,-3},{21,2},
                 {15,.5f},{9,3},{3,.8f},{-2,3},{-8,.8f},{-14,3}}, ink);
    canopy.fill({{-20,0},{-17,-5},{-12,-9},{-4,-12},{1,-13},{9,-11},{15,-7},{19,-2},{20,.5f},
                 {15,-.9f},{9,1.6f},{3,-.6f},{-2,1.5f},{-8,-.6f},{-14,1.6f}}, silk);
    canopy.fill({{-14,1.6f},{-12,-4},{-8,-9},{-3,-12},{1,-13},{-3,-9},{-6,-4},{-8,-.6f}}, lining);
    canopy.fill({{1,-13},{6,-10},{9,-6},{12,-3},{15,-.9f},{9,1.6f},{7,-4},{4,-10}}, lining);
    canopy.line(.8f, -15, .8f, -13, 1.5f, ink);
    canopy.dot(.8f, -15, 1.2f, lining);
}
} // namespace

void drawCompanion(Canvas& canvas, ThemeId id, int kind, float x, float floor,
                   const BuddyMotion& m, float size) {
    const auto& theme = themeInfo(id);
    const bool classic = id == ThemeId::Christmas;
    const auto habitat = buddyHabitat(id, kind);
    const float load = ease(0, .16f, m.throwTime) * (1 - ease(.16f, .27f, m.throwTime));
    const float release = ease(.16f, .30f, m.throwTime) * (1 - ease(.36f, .70f, m.throwTime));
    const float gait = std::max(m.walk, m.climb);
    const float phase = std::sin(m.phase);
    const float breath = std::sin(m.clock * 2.2f);
    const float cheer = m.greeting * (.7f + .3f * std::sin(m.clock * 16));
    const float occupied = std::max({gait, m.attention, m.held, m.air, load, release});
    const float fidget = ease(.08f, .39f, m.idleTime) * (1 - ease(.75f, 1.1f, m.idleTime)) * (1 - occupied);
    const float blinkPhase = std::fmod(m.clock, 3.3f + .16f * kind);
    const float blink = ease(.02f, .105f, blinkPhase) * (1 - ease(.105f, .24f, blinkPhase));
    BuddyPose p{
        phase * gait, std::abs(std::cos(m.phase)) * gait, breath, blink,
        std::clamp(m.look * m.attention + .20f * cheer + .15f * release, -1.f, 1.f),
        std::max({cheer, release, (.5f + .5f * phase) * m.climb}),
        std::max(m.held, m.air * .8f),
        std::clamp(.48f * std::sin(m.phase - .65f) * gait + .22f * breath + .65f * m.swing, -1.f, 1.f),
        cheer, m.climb, fidget, fidget * std::sin(m.idleTime * (13.f + kind)),
        m.flight, m.wingbeat, m.swim, phase, std::sin(m.phase - .8f), m.alight};

    BuddyBrush root{canvas, {{x, floor}, {size * m.facing, 0}, {0, size}}};
    const float contact = 1 - std::max({m.air, m.held, m.climb});
    if (habitat != BuddyHabitat::pond && contact > .05f)
        root.oval(0, -.9f, 10.5f + 1.4f * m.landing, 1.5f, (uint32_t(contact * 64) << 24) | 0x362e3d);
    if (habitat == BuddyHabitat::ground)
        drawCanopy(root, theme, classic, m);

    const bool hops = !classic && (kind == 0 || kind == 1 || kind == 5);
    const bool waddles = classic && kind == 1;
    float lift = hops ? std::max(0.f, phase) * 2.8f : .7f * std::abs(phase);
    float tilt = (waddles ? .085f : .025f) * p.step + (.11f + .18f * m.flight + .06f * m.swim) * m.swing
                 + .09f * release - .10f * load;
    float pivotY = habitat == BuddyHabitat::pond ? -12.f : -12.f * m.flight;
    auto body = root.part(-1.8f * load + 1.5f * release, pivotY - lift * m.walk, tilt).part(0, -pivotY);
    float compress = .14f * m.landing + .075f * load;
    float stretchX = 1 + .50f * compress - .026f * m.held;
    float stretchY = 1 - compress + .012f * breath + .045f * m.held;
    body.axes.xAxis.x *= stretchX;
    body.axes.xAxis.y *= stretchX;
    body.axes.yAxis.x *= stretchY;
    body.axes.yAxis.y *= stretchY;
    if (classic)
        drawChristmasCharacter(body, kind, p);
    else
        drawSeasonCharacter(body, theme, kind, p);

    if (m.throwTime >= 0 && m.throwTime < .26f) {
        float windup = ease(0, .13f, m.throwTime), flick = ease(.16f, .26f, m.throwTime);
        auto hand = root.axes.map(10 - 2 * load + 8 * flick, -13 - 2 * windup - 4 * flick);
        float r = size * (1 + 2.4f * windup);
        if (classic) {
            canvas.disc(hand.x, hand.y, r, 0xff8faebb);
            canvas.disc(hand.x, hand.y - .55f * size, r * .83f, 0xfff8fcff);
        } else
            drawOffering(canvas, id, hand.x, hand.y, r);
    }
}
