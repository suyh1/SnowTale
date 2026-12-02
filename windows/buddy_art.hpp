#pragma once
#include "canvas.hpp"
#include "themes.hpp"

enum class BuddyHabitat { ground, sky, pond };
constexpr BuddyHabitat buddyHabitat(ThemeId theme, int kind) {
    if (theme != ThemeId::Christmas) {
        if (kind == 1 || kind == 5) // Spring swallow and magpie.
            return BuddyHabitat::sky;
        if (kind == 3) // Koi.
            return BuddyHabitat::pond;
    }
    return BuddyHabitat::ground;
}

// Continuous inputs from the desktop simulation. Time is in seconds, gait phase in radians.
struct BuddyMotion {
    float phase = 0, clock = 0, facing = 1, walk = 0;
    float attention = 0, look = 0, greeting = 0, throwTime = -1;
    float held = 0, air = 0, chute = 0, climb = 0, landing = 0, swing = 0;
    float idleTime = 0;
    float flight = 0, wingbeat = 0, swim = 0, alight = 0;
};

struct BuddyPose {
    float step, lift, breath, blink, look, reach, tuck, sway, cheer, climb, fidget, beat;
    float flight, wingbeat, swim, stroke, strokeTrail, alight;
};

using BuddyPoint = CanvasPoint;

// Each part inherits its parent's axes. Mirroring happens once at the feet, so the
// illustrated head, gaze, limbs and accessories all turn in the same direction.
struct BuddyBrush {
    Canvas& canvas;
    CanvasTransform axes;
    BuddyBrush part(float x, float y, float radians = 0) const;
    void oval(float x, float y, float rx, float ry, uint32_t color) const;
    void dot(float x, float y, float radius, uint32_t color) const;
    void line(float x1, float y1, float x2, float y2, float width, uint32_t color) const;
    void fill(std::initializer_list<BuddyPoint> points, uint32_t color) const;
    void curve(BuddyPoint from, BuddyPoint control, BuddyPoint to, float width, uint32_t color) const;
};

void drawChristmasCharacter(BuddyBrush b, int kind, const BuddyPose& pose);
void drawSeasonCharacter(BuddyBrush b, const Theme& theme, int kind, const BuddyPose& pose);
void drawCompanion(Canvas& canvas, ThemeId theme, int kind, float x, float floor,
                   const BuddyMotion& motion, float size = 1.f);
