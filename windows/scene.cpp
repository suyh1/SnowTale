#include "scene.hpp"
#include "season_art.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr uint32_t snow = 0xfff2faff, ice = 0xffc0dfea, coal = 0xff292e37, red = 0xffc54342;
constexpr std::array<uint32_t, 4> paint{0xffffbb45, red, 0xffb87546, 0xff8bcce9};
constexpr uint32_t lights[4][4] = {{0xffeb6762, 0xfff9ce68, 0xff79c9a6, 0xff9ac9f2},
                                   {0xffffdf89, 0xffffaf55, 0xffffeac1, 0xffeba165},
                                   {0xffa1e6ee, 0xffa4baf9, 0xffcedbff, 0xff89cbe4},
                                   {0xfff49ba7, 0xfff46b79, 0xffffe1ee, 0xffe6b1d0}};
void drawTree(Canvas& c, float x, float y, float size, int gifts) {
    size += gifts * 1.6f;
    c.rect(x - 3, y - 10, 6, 10, 0xff7e523a);
    for (int i = 0; i < 3; ++i) {
        float top = y - size * (1.f - i * .19f);
        c.triangle(x, top, size * (.17f + i * .055f), size * .48f, i == 0 ? 0xff468b69 : 0xff306c56);
        c.disc(x - size * .055f, top + size * .28f, 2, 0xffffcc68);
        c.disc(x + size * .09f, top + size * .38f, 1.9f, red);
    }
    c.disc(x, y - size, 2.6f, 0xffffdf89);
    for (int i = 0; i < gifts; ++i) {
        float row = (i + .5f) / 8.f;
        float left = x + std::sin(i * 2.4f) * size * (.08f + row * .13f);
        float top = y - size * (.74f - row * .55f);
        c.rect(left, top, 5, 5, i % 2 ? red : 0xff80bdd2);
        c.rect(left + 2, top, 1, 5, 0xffffd379);
    }
}
float approach(float value, float target, float rate, float dt) {
    return target + (value - target) * std::exp(-rate * dt);
}
bool hitCompanion(bool classic, int kind, const BuddyMotion& m, float localX, float aboveFeet) {
    // The long tails and ears belong to the grip area, as does an open parachute.
    struct Extent { float back, front, height; };
    constexpr Extent winter[] = {{20, 21, 35}, {17, 15, 36}, {18, 21, 40},
                                 {14, 14, 35}, {15, 16, 36}, {17, 14, 40}};
    constexpr Extent seasonal[] = {{18, 16, 44}, {23, 18, 34}, {15, 15, 34},
                                   {22, 20, 25}, {19, 16, 34}, {25, 18, 31}};
    const auto& e = classic ? winter[kind] : seasonal[kind];
    float forward = localX * m.facing;
    if (forward >= -e.back - 3 - 4 * m.flight && forward <= e.front + 3 &&
        aboveFeet >= -4 - 4 * m.flight && aboveFeet <= e.height + 3 + 11 * m.flight)
        return true;
    float canopyBase = 24 + 27 * m.chute;
    return m.chute > .3f && std::abs(forward + 1 + m.swing * 5) <= 4 + 20 * m.chute &&
           aboveFeet >= canopyBase - 4 && aboveFeet <= canopyBase + 8 + 10 * m.chute;
}
void drawSnowman(Canvas& c, float x, float y, float r) {
    c.disc(x, y - r, r, snow);
    c.disc(x, y - 2.2f * r, .72f * r, snow);
    c.disc(x, y - 3.2f * r, .58f * r, snow);
    c.rect(x - .60f * r, y - 2.87f * r, 1.2f * r, 2.4f, red);
    c.rect(x + .26f * r, y - 2.8f * r, 2, 5, red);
    c.disc(x - .18f * r, y - 3.35f * r, 1, coal);
    c.disc(x + .22f * r, y - 3.35f * r, 1, coal);
    c.line(x, y - 3.16f * r, x + .55f * r, y - 3.06f * r, 2, 0xffe69446);
    c.disc(x, y - 2.2f * r, 1.2f, coal);
}
void drawTruck(Canvas& c, float x, float y, int style) {
    c.rect(x - 18, y - 15, 30, 10, paint[style]);
    c.rect(x - 7, y - 23, 13, 11, paint[style]);
    c.rect(x - 5, y - 21, 8, 6, 0xffb5dbe9);
    c.line(x + 12, y - 5, x + 20, y - 2, 3, ice);
    c.line(x + 20, y - 2, x + 25, y - 12, 4, ice);
    for (float wheel : {x - 11, x + 6}) {
        c.disc(wheel, y - 5, 5, coal);
        c.disc(wheel, y - 5, 2, ice);
    }
}
} // namespace

void Scene::setTheme(ThemeId next) {
    if (activeTheme == next)
        return;
    if (landingOf(themeInfo(activeTheme).drift) != landingOf(themeInfo(next).drift)) {
        for (auto& b : banks)
            std::fill(b.depth.begin(), b.depth.end(), 0.f);
        flakes.clear();
        truck = -100;
        plowWindow = 0;
        sinceSweep = 0;
    }
    // These slots represent different animals when switching between Christmas and the seasonal cast.
    // Respawn them in their own habitat, including when the old animal was being dragged.
    for (auto& b : bodies)
        if (buddyHabitat(activeTheme, b.kind) != buddyHabitat(next, b.kind))
            b.r = 0;
    removeExpiredBodies();
    activeTheme = next;
    ornaments = {};
    gifts.clear();
    shots.clear();
    loose.clear();
    sleigh = -200;
    lastGift = sinceFlight = 0;
}

float Scene::random(float low, float high) { return std::uniform_real_distribution<float>(low, high)(rng); }
Scene::Flake Scene::flake(bool anywhere) {
    float layer = random(0, 1);
    return {random(0, float(width)), anywhere ? random(0, float(height)) : random(-20, -2), .85f + layer * 2,
            22 + layer * 56, random(0, 6.28f)};
}
void Scene::resize(int w, int h) {
    width = std::max(1, w);
    height = std::max(1, h);
    flakes.clear();
    banks.clear();
    windowTracks.clear();
    loose.clear();
    truck = -100;
    plowWindow = 0;
    bodies.clear();
    gifts.clear();
    shots.clear();
    ornaments = {};
    held = -1;
    surfaces({});
}
float Scene::floorAt(float x, float from, float to) const {
    for (const auto& b : banks) {
        if (x < b.edge.left || x >= b.edge.right)
            continue;
        float y = b.edge.y - b.depth[(int(x) - b.edge.left) / column];
        if (from <= y + 2 && to >= y)
            return y;
    }
    return float(height);
}
int Scene::stageAt(int x) const {
    for (const auto& b : banks)
        if (b.edge.id == 1 && x >= b.edge.left && x < b.edge.right)
            return b.edge.y;
    return height;
}
void Scene::sweep() {
    if (landingOf(themeInfo(activeTheme).drift) != Landing::pile)
        return;
    if (truck < -50)
        truck = -40;
    sinceSweep = 0;
}
void Scene::fly() {
    if (sleigh < -150)
        sleigh = -140;
    sinceFlight = 0;
}
void Scene::snowman() {
    if (bodies.size() >= 38)
        return;
    float x = random(width * .15f, width * .85f);
    bodies.push_back({x, float(stageAt(int(x))) - 35, 0, 0, 9, -2});
}
void Scene::burst() {
    for (auto& f : flakes)
        f = flake(true);
}
void Scene::scatter(float x, float y, int count) {
    for (int i = 0; i < count && !flakes.empty(); ++i) {
        auto& flake = flakes[rng() % flakes.size()];
        flake.state = DropState::falling;
        flake.age = 0;
        flake.x = x + random(-13, 13);
        flake.y = y - random(3, 24);
    }
}
bool Scene::hasSettledSnow() const {
    for (const auto& b : banks)
        if (std::any_of(b.depth.begin(), b.depth.end(), [](float v) { return v > 0; }))
            return true;
    return false;
}
void Scene::syncBuddies(const Settings& cfg) {
    std::array<int, 6> seen{};
    for (auto& b : bodies) {
        bool keep = b.kind < 0 ? cfg.balls != 0 : ++seen[b.kind] <= (cfg.pets ? cfg.counts[b.kind] : 0);
        if (!keep)
            b.r = 0;
    }
    removeExpiredBodies();
    if (!cfg.pets)
        return;
    for (int k = 0; k < 6; ++k) {
        for (int i = seen[k]; i < cfg.counts[k]; ++i) {
            float x = random(width * .06f, width * .94f);
            float pace = random(13, 23) * (k % 2 ? 1 : -1);
            bodies.push_back({x, float(stageAt(int(x))) - 2, pace, 0, 16, k});
            auto& b = bodies.back();
            b.pace = pace;
            b.paceChangeAt = time + random(2, 8);
            b.actionAfter = time + random(8, 28);
            b.motion.clock = random(0, 40);
            b.motion.phase = random(0, 6.28f);
            b.motion.facing = pace < 0 ? -1.f : 1.f;
        }
    }
}
void Scene::removeExpiredBodies() {
    for (int i = int(bodies.size()) - 1; i >= 0; --i) {
        if (bodies[i].r > 0)
            continue;
        bodies.erase(bodies.begin() + i);
        if (held == i)
            held = -1;
        else if (held > i)
            --held;
    }
}
void Scene::mergeBalls() {
    if (held >= 0)
        return;
    for (size_t i = 0; i < bodies.size(); ++i) {
        auto& base = bodies[i];
        if (base.kind != -1 || !base.grounded)
            continue;
        std::array<size_t, 2> hits{};
        int n = 0;
        for (size_t j = i + 1; j < bodies.size() && n < 2; ++j) {
            const auto& b = bodies[j];
            if (b.kind == -1 && std::abs(b.x - base.x) < base.r + b.r + 5 &&
                std::abs(b.y - base.y) < base.r * 4)
                hits[n++] = j;
        }
        if (n == 2) {
            base.kind = -2;
            base.r = std::clamp(base.r, 6.f, 12.f);
            bodies.erase(bodies.begin() + hits[1]);
            bodies.erase(bodies.begin() + hits[0]);
            return;
        }
    }
}
void Scene::beginThrow(Body& buddy) {
    if (buddy.motion.throwTime >= 0)
        return;
    buddy.motion.throwTime = 0;
    buddy.actionAfter = time + random(12, 30);
}
bool Scene::climb(Body& b, float dt) {
    for (const auto& bank : banks) {
        const auto& e = bank.edge;
        if (e.id <= 1)
            continue;
        int side = std::abs(b.x - e.left) < std::abs(b.x - e.right) ? e.left : e.right;
        if (std::abs(b.x - side) > 6)
            continue;
        if (!b.climbing) {
            if (!b.grounded || time < b.actionAfter || e.y >= b.y - 16 || e.y < b.y - 200)
                continue;
            b.climbing = e.id;
            b.climbBase = b.y;
        }
        if (b.climbing != e.id)
            continue;
        b.motion.facing = side == e.left ? 1.f : -1.f;
        b.climbTop = float(e.y);
        b.x = float(side);
        // Each hand finds the next rung before the body pulls itself up.
        b.y -= dt * (30.f + 9.f * std::cos(2.f * b.motion.phase));
        b.vx = 0;
        b.vy = 0;
        b.grounded = false;
        if (b.y <= e.y - 1) {
            int topX = std::clamp(side + (side == e.left ? 4 : -4), e.left, e.right - 1);
            b.x = float(topX);
            b.y = e.y - bank.depth[(topX - e.left) / column];
            b.pace = std::abs(b.pace) * b.motion.facing;
            b.grounded = true;
            b.climbing = 0;
            b.actionAfter = time + random(5, 18);
        }
        return true;
    }
    b.climbing = 0;
    return false;
}
void Scene::noticePointer(Body& b, float dt, Pointer mouse, bool visible) {
    auto& m = b.motion;
    const bool inPond = buddyHabitat(activeTheme, b.kind) == BuddyHabitat::pond;
    float dx = mouse.x - b.x, above = b.y - (inPond ? 12.f * koiPond().scale : 20.f) - mouse.y;
    float proximity = visible ? std::clamp((88.f - std::hypot(dx, above)) / 48.f, 0.f, 1.f) : 0.f;
    m.attention = approach(m.attention, proximity, 9, dt);
    m.look = approach(m.look, std::clamp(above / 36.f, -1.f, 1.f) * proximity, 10, dt);
    if (b.grounded && proximity > .5f && std::abs(dx) > 4 && m.throwTime < 0)
        m.facing = dx > 0 ? 1.f : -1.f;

    float pointerTravel = std::hypot(mouse.x - previous.x, mouse.y - previous.y);
    bool watching = (b.grounded || inPond) && proximity > .65f && !mouse.down && m.throwTime < 0 && pointerTravel < 64 * dt;
    b.hoverTime = watching ? b.hoverTime + dt : 0.f;
    if (b.hoverTime > .48f && time >= b.greetAfter) {
        b.greetStart = time;
        b.greetAfter = time + random(4.5f, 8.f);
    }
    float elapsed = time - b.greetStart;
    m.greeting = elapsed < 1.f ? std::sin(3.14159f * elapsed) : 0.f;
}
void Scene::carryBuddy(Body& b, float dt, Pointer mouse) {
    float x = std::clamp(mouse.x + grabOffsetX, 0.f, float(width - 1));
    float y = std::clamp(mouse.y + grabOffsetY, std::min(18.f, float(height)), float(height));
    b.vx = approach(b.vx, std::clamp((x - b.x) / dt, -480.f, 480.f), 13, dt);
    b.vy = approach(b.vy, std::clamp((y - b.y) / dt, -580.f, 580.f), 13, dt);
    b.x = x;
    b.y = y;
    b.grounded = false;
    b.climbing = 0;
    b.motion.throwTime = -1;
    b.greetStart = -10;
    b.motion.greeting = 0;
}
void Scene::moveBuddy(Body& b, float dt, bool pause) {
    auto& m = b.motion;
    if (b.grounded) {
        if (time >= b.paceChangeAt) {
            b.resting = !b.resting;
            b.paceChangeAt = time + (b.resting ? random(1.2f, 2.8f) : random(4, 10));
        }
        bool stand = pause || b.resting || m.attention > .5f || m.throwTime >= 0 || m.landing > .35f;
        b.vx = approach(b.vx, stand ? 0.f : b.pace, 12, dt);
        if (!stand && std::abs(b.vx) > 3)
            m.facing = b.vx > 0 ? 1.f : -1.f;
    } else {
        b.vx *= std::exp(-(0.6f + 1.8f * m.chute) * dt);
    }
    float margin = std::min(b.r, (width - 1) * .5f);
    float right = width - 1 - margin;
    b.x += b.vx * dt;
    if (b.x < margin || b.x > right) {
        float direction = b.x < margin ? 1.f : -1.f;
        b.x = std::clamp(b.x, margin, right);
        b.vx = direction * std::abs(b.vx);
        b.pace = direction * std::abs(b.pace);
    }
    b.vy = std::min(b.vy + 440 * dt, 220.f - 138.f * m.chute);
    float next = b.y + b.vy * dt;
    // A walking foot can step onto the next bank column even if its snow is a little deeper.
    float floor = floorAt(b.x, b.grounded ? b.y - 5.f : b.y, next);
    if (b.vy >= 0 && next >= floor) {
        if (!b.grounded && b.vy > 36) {
            m.landing = std::clamp(b.vy / 132.f, .25f, 1.f);
            if (std::abs(b.vx) > 5)
                b.pace = std::copysign(std::abs(b.pace), b.vx);
        }
        b.grounded = true;
        b.y = floor;
        b.vy = 0;
    } else {
        b.grounded = false;
        // Keep a tossed character in reach when the pointer flicks towards the top of the desktop.
        float ceiling = std::min(float(height), 18.f);
        b.y = std::max(ceiling, next);
        if (next < ceiling)
            b.vy = std::max(0.f, b.vy);
    }
}
void Scene::stepGroundBuddy(Body& b, float dt, bool selected, bool carried, Pointer mouse) {
    auto& m = b.motion;
    float oldX = b.x, oldY = b.y;
    bool climbing = false;
    if (carried) {
        carryBuddy(b, dt, mouse);
    } else if (selected && mouse.down) {
        // Keep the original grip point still until the gesture becomes a drag.
        b.vx = b.vy = 0;
        climbing = b.climbing != 0;
    } else {
        if (b.climbing || (!selected && m.throwTime < 0 && m.attention < .5f))
            climbing = climb(b, dt);
        if (!climbing) {
            if (!selected && b.grounded && time > b.actionAfter + 7)
                beginThrow(b);
            moveBuddy(b, dt, selected);
        }
    }
    float travel = b.grounded && !carried ? std::abs(b.x - oldX) : 0.f;
    float advance = climbing ? std::abs(b.y - oldY) * .39f : travel * .34f;
    m.phase = std::fmod(m.phase + advance, 6.283185f);
    m.walk = approach(m.walk, std::min(1.f, travel / (dt * 13.f)), 12, dt);
    m.climb = approach(m.climb, climbing ? 1.f : 0.f, 12, dt);
    bool airborne = !b.grounded && !carried && !climbing;
    m.air = approach(m.air, airborne ? 1.f : 0.f, 12, dt);
    bool deploy = airborne && b.vy > 72 && m.air > .65f;
    m.chute = approach(m.chute, deploy ? 1.f : 0.f, deploy ? 6.f : 13.f, dt);
    float sway = (carried || airborne) ? -b.vx * m.facing / 265.f : 0.f;
    sway += m.chute * .44f * std::sin(m.clock * 3.1f);
    m.swing = approach(m.swing, std::clamp(sway, -1.f, 1.f), 8, dt);
}

void Scene::stepBuddy(Body& b, float dt, Pointer mouse, bool onScreen, bool selected) {
    auto& m = b.motion;
    m.clock += dt;
    m.landing = approach(m.landing, 0, 8, dt);
    bool carried = selected && dragging;
    m.held = approach(m.held, carried && mouse.down ? 1.f : 0.f, 14, dt);
    noticePointer(b, dt, mouse, onScreen && !carried && (!mouse.down || selected));
    if (selected && !mouse.down && !dragging)
        beginThrow(b);

    auto habitat = buddyHabitat(activeTheme, b.kind);
    switch (habitat) {
    case BuddyHabitat::sky:
        if (carried)
            carryBuddy(b, dt, mouse);
        stepBird(b, dt, selected, carried);
        break;
    case BuddyHabitat::pond:
        stepKoi(b, dt, selected, carried, mouse);
        break;
    case BuddyHabitat::ground:
        stepGroundBuddy(b, dt, selected, carried, mouse);
        break;
    }
    if (m.throwTime >= 0) {
        float elapsed = m.throwTime + dt;
        if (m.throwTime < .26f && elapsed >= .26f && shots.size() < 32) {
            float size = habitat == BuddyHabitat::pond ? koiPond().scale : 1.f;
            shots.push_back({b.x + m.facing * 18 * size, b.y - 19 * size, m.facing * random(110, 170),
                             -random(70, 120), .26f - m.throwTime});
        }
        m.throwTime = elapsed < .70f ? elapsed : -1.f;
    }
    bool resting = b.resting && b.grounded && !selected && !b.climbing && m.throwTime < 0 && m.attention < .12f;
    bool finishingGesture = m.idleTime > 0 && m.idleTime < 1.1f;
    m.idleTime = resting || finishingGesture ? m.idleTime + dt : 0;
}
void Scene::animateBodies(float dt, const Settings& cfg, Pointer mouse) {
    syncBuddies(cfg);
    float dx = mouse.x - previous.x, dy = mouse.y - previous.y;
    bool onScreen = mouse.x >= 0 && mouse.x < width && mouse.y >= 0 && mouse.y <= height;
    if (onScreen && mouse.down && !previous.down) {
        int target = -1;
        for (size_t i = bodies.size(); i > 0; --i) {
            const auto& b = bodies[i - 1];
            bool fish = buddyHabitat(activeTheme, b.kind) == BuddyHabitat::pond;
            float size = fish ? koiPond().scale : 1.f;
            float localX = mouse.x - b.x, aboveFeet = b.y - mouse.y;
            float toyHeight = b.r * (b.kind == -2 ? 4 : 2);
            bool hit = b.kind >= 0
                ? hitCompanion(activeTheme == ThemeId::Christmas, b.kind, b.motion, localX / size, aboveFeet / size)
                : std::abs(localX) < b.r + 6 && aboveFeet < toyHeight + 4 && aboveFeet > -6;
            if (!hit)
                continue;
            // The entire pond is drawn behind the other companions.
            if (!fish || target < 0)
                target = int(i - 1);
            if (!fish)
                break;
        }
        if (target >= 0) {
            held = target;
            grabbed = mouse;
            grabOffsetX = bodies[target].x - mouse.x;
            grabOffsetY = bodies[target].y - mouse.y;
            dragging = false;
        }
    }
    if (cfg.balls && onScreen && held < 0 && std::abs(dx) > 1 && std::abs(dx) < 60 && std::abs(dy) < 16) {
        for (auto& b : banks) {
            if (mouse.x < b.edge.left || mouse.x >= b.edge.right)
                continue;
            auto& d = b.depth[(int(mouse.x) - b.edge.left) / column];
            if (d < 1 || std::abs(mouse.y - (b.edge.y - d)) > 9)
                continue;
            auto ball = std::find_if(bodies.begin(), bodies.end(), [&](const Body& a) {
                return a.kind == -1 && std::abs(a.x - previous.x) < a.r + 10 && std::abs(a.y - mouse.y) < 18;
            });
            if (ball != bodies.end()) {
                ball->x = mouse.x;
                ball->r = std::min(22.f, ball->r + .3f * d);
            } else if (bodies.size() < 38)
                bodies.push_back({mouse.x, float(b.edge.y) - d, 0, 0, 4, -1});
            d = std::max(0.f, d - 2);
            break;
        }
    }
    if (held >= 0 && std::hypot(mouse.x - grabbed.x, mouse.y - grabbed.y) >= 5)
        dragging = true;
    for (size_t i = 0; i < bodies.size(); ++i) {
        auto& b = bodies[i];
        if (b.kind >= 0) {
            stepBuddy(b, dt, mouse, onScreen, int(i) == held);
            continue;
        }
        if (int(i) == held && mouse.down) {
            b.x = mouse.x;
            b.y = mouse.y + b.r;
            b.vx = std::clamp(dx / dt, -480.f, 480.f);
            b.vy = std::clamp(dy / dt, -580.f, 580.f);
            b.climbing = 0;
            b.grounded = false;
            continue;
        }
        b.x += b.vx * dt;
        if (b.x < b.r || b.x > width - b.r) {
            b.vx = -b.vx;
            b.x = std::clamp(b.x, 0.f, float(width - 1));
        }
        b.vy = std::min(b.vy + 500 * dt, 650.f);
        float next = b.y + b.vy * dt;
        float floor = floorAt(b.x, b.y, next);
        b.grounded = next >= floor && b.vy >= 0;
        if (b.grounded) {
            if (b.vy > 410) {
                scatter(b.x, floor, 16);
                b.r = 0;
            }
            b.y = floor;
            b.vy = 0;
            b.vx *= std::exp(-5 * dt);
        } else
            b.y = next;
    }
    if (!mouse.down)
        held = -1;
    removeExpiredBodies();
    mergeBalls();
    previous = mouse;
}
void Scene::update(float dt, const Settings& cfg, Pointer mouse) {
    dt = std::clamp(dt, .001f, .12f);
    time += dt;
    size_t target = cfg.battery ? std::min(cfg.flakes, 140) : cfg.flakes;
    if (flakes.size() > target)
        flakes.resize(target);
    while (flakes.size() < target)
        flakes.push_back(flake(true));
    float gust = std::sin(time * .47f) * 13 + cfg.wind * .65f;
    float fall = 1.15f + (cfg.flakes - 40) / 910.f * 1.95f;
    const auto drift = themeInfo(activeTheme).drift;
    float sway = drift == Drift::Rain ? 2.f : drift == Drift::Petal || drift == Drift::Leaf ? 23.f : 12.f;
    if (drift == Drift::Rain) {
        fall *= 1.9f;
        gust -= 18;
    } else if (drift == Drift::Petal || drift == Drift::Star)
        fall *= .72f;
    for (auto& f : flakes) {
        if (landingOf(drift) != Landing::pile) {
            updateTransient(f, landingOf(drift), dt, gust, fall);
            continue;
        }
        f.x += (gust + std::sin(time + f.phase) * sway) * dt;
        if (f.x < 0)
            f.x += width;
        if (f.x >= width)
            f.x -= width;
        float next = f.y + f.speed * fall * dt;
        bool landed = settle(f.x, f.y, next, cfg, .72f, f.r < 1.15f, 0);
        if (landed || next > height)
            f = flake(false);
        else
            f.y = next;
    }
    updateLooseSnow(dt, gust, cfg);
    animateBodies(dt, cfg, mouse);
    for (auto& shot : shots) {
        float flight = std::max(0.f, dt - shot.launchDelay);
        shot.launchDelay = 0;
        shot.x += shot.vx * flight;
        shot.vy += 260 * flight;
        float next = shot.y + shot.vy * flight;
        float floor = floorAt(shot.x, shot.y, next);
        if (shot.vy > 0 && next >= floor) {
            scatter(shot.x, floor, 6);
            shot.y = float(height + 1);
        } else
            shot.y = next;
    }
    shots.erase(std::remove_if(shots.begin(), shots.end(),
                               [this](const Shot& s) { return s.x < 0 || s.x > width || s.y > height; }),
                shots.end());
    if (landingOf(drift) == Landing::pile)
        updatePlow(dt, cfg);
    sinceFlight += dt;
    if (cfg.santa && sinceFlight >= cfg.flightSeconds)
        fly();
    if (sleigh >= -150) {
        float before = sleigh;
        sleigh += (width + 260) / 9.f * dt;
        lastGift += dt;
        if (lastGift > .55f) {
            gifts.push_back({sleigh, height * .15f, 15});
            lastGift = 0;
        }
        if (cfg.trees)
            for (int x : {34, width - 35})
                if (before < x && sleigh >= x)
                    gifts.push_back({float(x), height * .15f, 15});
        if (sleigh > width + 40)
            sleigh = -200;
    }
    std::vector<Gift> fallen;
    for (auto& g : gifts) {
        g.speed += 95 * dt;
        g.y += g.speed * dt;
        if (!cfg.trees || !g.ornament)
            continue;
        int tree = g.x < width * .5f ? 0 : 1;
        int x = tree == 0 ? 34 : width - 35, y = stageAt(x);
        if (std::abs(g.x - x) > 20 || g.y < y - 38 || g.y > y)
            continue;
        if (++ornaments[tree] >= 8) {
            ornaments[tree] = 0;
            for (int i = 0; i < 8; ++i)
                fallen.push_back({x + random(-20, 20), y - random(14, 40), random(-55, -20), false});
        }
        g.y = float(height + 1);
    }
    gifts.erase(
        std::remove_if(gifts.begin(), gifts.end(), [this](auto g) { return g.y >= stageAt(int(g.x)); }),
        gifts.end());
    gifts.insert(gifts.end(), fallen.begin(), fallen.end());
}
void Scene::draw(Canvas& c, const Settings& cfg) const {
    const bool classic = activeTheme == ThemeId::Christmas;
    const auto& t = themeInfo(activeTheme);
    uint32_t bankColor = classic ? 0xe3e2f3fc : (0xb6000000 | (t.color & 0xffffff));
    for (const auto& b : banks) {
        for (size_t i = 0; i < b.depth.size(); ++i) {
            float d = b.depth[i];
            if (d >= .5f)
                c.rect(float(b.edge.left) + i * column, b.edge.y - d, float(column), d, bankColor);
        }
    }
    if (cfg.lights) {
        auto garland = [&](int left, int right, int top) {
            float prevY = float(top);
            for (int x = left + 8; x < right; x += 8) {
                int i = (x - left) / 8;
                float y = top + std::abs(std::sin(i * .32f)) * 6;
                c.line(float(x - 8), prevY, float(x), y, 1.1f, 0xbb456358);
                if (i % 3 == 2) {
                    auto rgb = lights[cfg.palette][(i / 3) % 4];
                    if (!classic && cfg.palette == 0)
                        rgb = (i % 2) ? t.color : t.highlight;
                    if (!classic && i % 9 == 2) {
                        c.line(float(x), y, float(x), y + 3, 1, t.ink);
                        drawMotif(c, t, t.motif, float(x), y + 6, 3.5f);
                    }
                    c.disc(float(x), y + 2, 3.7f, 0x30000000 | (rgb & 0xffffff));
                    c.disc(float(x), y + 2, 1.9f,
                           (rgb & 0xffffff) | (uint32_t(210 + 40 * std::sin(time * 1.6f + i)) << 24));
                }
                prevY = y;
            }
        };
        garland(0, width, 0);
        for (const auto& b : banks)
            if (b.edge.id > 1)
                garland(b.edge.left, b.edge.right, b.edge.y);
    }
    if (cfg.trees) {
        for (int i = 0; i < 2; ++i) {
            int x = i == 0 ? 34 : width - 35;
            if (classic)
                drawTree(c, float(x), float(stageAt(x)), i == 0 ? 46.f : 56.f, ornaments[i]);
            else
                drawSeasonStand(c, activeTheme, float(x), float(stageAt(x)), ornaments[i],
                                i == 0 ? 18.f : 22.f);
        }
    }
    const bool showPond = !classic && cfg.pets && cfg.counts[3] > 0 &&
                          std::any_of(bodies.begin(), bodies.end(), [](const Body& b) { return b.kind == 3; });
    if (showPond) {
        float size = koiPond().scale;
        drawPond(c, false);
        for (const auto& b : bodies)
            if (b.kind == 3)
                drawCompanion(c, activeTheme, b.kind, b.x, b.y, b.motion, size);
        drawPond(c, true);
    }
    for (const auto& b : bodies) {
        if (buddyHabitat(activeTheme, b.kind) == BuddyHabitat::pond)
            continue;
        if (b.kind == -2) {
            if (classic)
                drawSnowman(c, b.x, b.y, b.r);
            else
                drawSeasonStand(c, activeTheme, b.x, b.y, 0, b.r * 1.55f);
        } else if (b.kind == -1) {
            if (classic)
                c.disc(b.x, b.y - b.r, b.r, snow);
            else
                drawOffering(c, activeTheme, b.x, b.y - b.r, b.r);
        } else {
            if (b.climbing) {
                float top = std::max(b.climbTop, b.y - 28.f);
                for (int side : {-1, 1})
                    c.line(b.x + side * 5, top, b.x + side * 5, b.climbBase, 1.6f, 0xff966c48);
                for (float rung = b.climbBase - 4; rung > top; rung -= 8)
                    c.line(b.x - 5, rung, b.x + 5, rung, 1.6f, 0xffe8c48e);
            }
            drawCompanion(c, activeTheme, b.kind, b.x, b.y, b.motion);
        }
    }
    for (const auto& shot : shots) {
        if (classic)
            c.disc(shot.x, shot.y, 3, snow);
        else
            drawOffering(c, activeTheme, shot.x, shot.y, 3.5f);
    }
    if (truck >= -50) {
        auto vehicle = [&](float y) {
            drawTruck(c, truck, y, cfg.plowStyle);
            if (!classic)
                drawMotif(c, t, t.motif, truck - 12, y - 18, 6);
        };
        if (!plowWindow)
            vehicle(float(stageAt(int(truck))));
        for (const auto& b : banks) {
            if (b.edge.id > 1 && (!plowWindow || b.edge.id == plowWindow) &&
                truck >= b.edge.left && truck < b.edge.right)
                vehicle(float(b.edge.y));
        }
    }
    if (sleigh >= -150 && !classic)
        drawProcession(c, t, sleigh, height * .15f + std::sin(time * 2) * 5, time);
    if (sleigh >= -150 && classic) {
        float y = height * .15f + std::sin(time * 2) * 5;
        c.rect(sleigh - 12, y - 3, 25, 8, red);
        c.line(sleigh - 15, y + 8, sleigh + 17, y + 8, 2, 0xffe6bd65);
        c.disc(sleigh, y - 8, 6, red);
        c.disc(sleigh, y - 14, 4, 0xffecc19f);
        c.disc(sleigh, y - 12, 3, snow);
        c.triangle(sleigh, y - 23, 5, 8, red);
        c.line(sleigh + 12, y, sleigh + 104, y - 3, 1, 0xffd7b884);
        for (int i = 0; i < 4; ++i) {
            BuddyMotion gallop;
            gallop.phase = time * 7 + i;
            gallop.clock = time + i;
            gallop.walk = gallop.air = 1;
            drawCompanion(c, activeTheme, 2, sleigh + 30 + i * 23, y + 7 + std::sin(gallop.phase) * 2,
                          gallop, .61f);
        }
    }
    for (const auto& g : gifts) {
        if (!classic) {
            drawOffering(c, activeTheme, g.x, g.y, 6);
            continue;
        }
        c.rect(g.x - 4, g.y - 4, 8, 8, red);
        c.rect(g.x - 1, g.y - 4, 2, 8, 0xffffce62);
        c.rect(g.x - 4, g.y - 1, 8, 2, 0xffffce62);
    }
    for (const auto& f : flakes) {
        float r = f.r * cfg.size / 100;
        if (!classic) {
            if (f.state == DropState::rolling) {
                c.ellipse(f.x, f.y - 1, r * 1.45f, r * .63f, 0xbc000000 | (t.color & 0xffffff));
                c.disc(f.x - r * .45f, f.y - 1.6f, r * .3f, t.highlight);
            } else if (f.state == DropState::impact && t.drift == Drift::Rain) {
                float progress = std::min(1.f, f.age / .32f);
                auto color = (uint32_t(165 * (1 - progress)) << 24) | (t.highlight & 0xffffff);
                c.ellipse(f.x, f.y - 1, r * (1 + progress * 3), .9f, color);
            } else if (f.state == DropState::dripping) {
                c.ellipse(f.x, f.y, r * .7f, r * 1.45f, 0xcf000000 | (t.color & 0xffffff));
            } else {
                if (f.state == DropState::impact)
                    r *= std::max(0.f, 1 - f.age / .32f);
                drawDrift(c, t, f.x, f.y, r, time * .85f + f.phase);
            }
            continue;
        }
        if (f.r > 2.55f) {
            for (int arm = 0; arm < 3; ++arm) {
                float a = f.phase + time * .18f + arm * 1.0472f, dx = std::cos(a) * r * 1.45f,
                      dy = std::sin(a) * r * 1.45f;
                c.line(f.x - dx, f.y - dy, f.x + dx, f.y + dy, 1, 0xdff3faff);
            }
        } else
            c.disc(f.x, f.y, r, f.r < 1.45f ? 0x99eaf6ff : 0xddeff9ff);
    }
    for (const auto& p : loose) {
        float r = p.radius * cfg.size / 100;
        if (classic) {
            c.disc(p.x, p.y, r, 0xf2eaf6ff);
            if (r > 2.4f)
                c.disc(p.x - r * .64f, p.y + r * .22f, r * .7f, 0xe2d7ecfa);
        } else
            drawDrift(c, t, p.x, p.y, r, p.age * 4 + p.radius);
    }
}
