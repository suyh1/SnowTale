#include "scene.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr int column = 4;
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
void drawBuddy(Canvas& c, float x, float y, int kind, float stride, bool parachute) {
    constexpr uint32_t colors[]{0xffb98152, 0xff35475b, 0xffa57950, 0xffbe794d, 0xfff2f5ee, 0xff599272};
    uint32_t fur = colors[kind];
    if (parachute) {
        c.line(x - 13, y - 26, x - 4, y - 10, 1, ice);
        c.line(x + 13, y - 26, x + 4, y - 10, 1, ice);
        for (int i = -1; i <= 1; ++i)
            c.disc(x + i * 7.f, y - 29 - 2.f * (i == 0), 5.5f, i == 0 ? snow : red);
    }
    c.disc(x - 3 - stride, y - 2, 2.8f, fur);
    c.disc(x + 3 + stride, y - 2, 2.8f, fur);
    c.disc(x, y - 8, 6, fur);
    c.disc(x, y - 15, 6, fur);
    if (kind == 0 || kind == 4) {
        c.disc(x - 5, y - 19, kind == 0 ? 3.5f : 2.2f, fur);
        c.disc(x + 5, y - 19, 2.5f, fur);
    } else if (kind == 2) {
        for (int sign : {-1, 1}) {
            c.line(x + sign * 3, y - 19, x + sign * 6, y - 25, 1.6f, 0xff774a34);
            c.line(x + sign * 5, y - 22, x + sign * 8, y - 23, 1.5f, 0xff774a34);
        }
    } else if (kind == 5) {
        c.triangle(x, y - 27, 7, 10, red);
        c.disc(x, y - 27, 1.8f, snow);
    }
    if (kind == 1)
        c.disc(x, y - 8, 4, snow);
    if (kind == 3) {
        c.disc(x, y - 6, 1, snow);
        c.disc(x, y - 10, 1, snow);
    }
    c.disc(x - 2, y - 16, 1, coal);
    c.disc(x + 2, y - 16, 1, coal);
    c.disc(x, y - 13, 1.5f, kind == 2 ? red : (kind == 1 ? 0xfff2af49 : coal));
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
    bodies.clear();
    gifts.clear();
    shots.clear();
    ornaments = {};
    held = -1;
    surfaces({});
}
void Scene::surfaces(const std::vector<Ledge>& edges) {
    std::vector<Bank> next;
    auto add = [&](Ledge e) {
        if (e.left >= e.right)
            return;
        Bank b{e, {}};
        size_t count = (e.right - e.left + column - 1) / column;
        auto old = std::find_if(banks.begin(), banks.end(), [&](const Bank& v) {
            return v.edge.id == e.id && !v.depth.empty() && v.edge.left < e.right && e.left < v.edge.right;
        });
        if (old != banks.end()) {
            if (std::abs(old->edge.left - e.left) < 40 && std::abs(old->edge.y - e.y) < 36) {
                b.depth = std::move(old->depth);
            } else {
                for (size_t i = 0; i < old->depth.size() && !flakes.empty(); i += 3) {
                    if (old->depth[i] < 1)
                        continue;
                    auto& f = flakes[rng() % flakes.size()];
                    f.x = float(old->edge.left + i * column);
                    f.y = float(old->edge.y);
                }
            }
        }
        b.depth.resize(count, 0);
        next.push_back(std::move(b));
    };
    for (const auto& e : edges)
        add(e);
    add({0, 0, width, height});
    std::sort(next.begin(), next.end(), [](const Bank& a, const Bank& b) { return a.edge.y < b.edge.y; });
    banks = std::move(next);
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
    auto end = std::remove_if(bodies.begin(), bodies.end(), [&](const Body& b) {
        if (b.kind < 0)
            return !cfg.balls;
        return ++seen[b.kind] > (cfg.pets ? cfg.counts[b.kind] : 0);
    });
    if (end != bodies.end()) {
        bodies.erase(end, bodies.end());
        held = -1;
    }
    if (!cfg.pets)
        return;
    for (int k = 0; k < 6; ++k) {
        for (int i = seen[k]; i < cfg.counts[k]; ++i) {
            float x = random(width * .06f, width * .94f);
            bodies.push_back({x, float(stageAt(int(x))) - 2, random(10, 22) * (k % 2 ? 1 : -1), 0, 7, k});
            bodies.back().actionAfter = time + random(8, 28);
        }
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
void Scene::fire(Body& buddy) {
    if (shots.size() >= 32)
        return;
    float direction = buddy.vx < 0 ? -1.f : 1.f;
    shots.push_back({buddy.x + direction * 9, buddy.y - 12, direction * random(110, 170), -random(70, 120)});
    buddy.cannonUntil = time + .45f;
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
        b.x = float(side);
        b.y -= dt * 38;
        b.vy = 0;
        b.grounded = false;
        if (b.y <= e.y - 1) {
            b.x += side == e.left ? 3 : -3;
            b.y = float(e.y) - 2;
            b.vx = side == e.left ? 16.f : -16.f;
            b.climbing = 0;
            b.actionAfter = time + random(5, 18);
        }
        return true;
    }
    b.climbing = 0;
    return false;
}
void Scene::animateBodies(float dt, const Settings& cfg, Pointer mouse) {
    syncBuddies(cfg);
    float dx = mouse.x - previous.x, dy = mouse.y - previous.y;
    bool onScreen = mouse.x >= 0 && mouse.x < width && mouse.y >= 0 && mouse.y <= height;
    if (onScreen && mouse.down && !previous.down) {
        for (size_t i = bodies.size(); i > 0; --i) {
            const auto& b = bodies[i - 1];
            float tall = b.kind == -2 ? b.r * 4 : (b.kind < 0 ? b.r * 2 : 26);
            if (std::abs(b.x - mouse.x) < b.r + 6 && mouse.y > b.y - tall - 4 && mouse.y < b.y + 6) {
                held = int(i - 1);
                grabbed = mouse;
                break;
            }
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
    if (!mouse.down && held >= 0) {
        auto& b = bodies[held];
        if (b.kind >= 0 && std::hypot(mouse.x - grabbed.x, mouse.y - grabbed.y) < 5)
            fire(b);
        held = -1;
    }
    for (size_t i = 0; i < bodies.size(); ++i) {
        auto& b = bodies[i];
        if (int(i) == held) {
            b.x = mouse.x;
            b.y = mouse.y + b.r;
            b.vx = std::clamp(dx / dt, -480.f, 480.f);
            b.vy = std::clamp(dy / dt, -580.f, 580.f);
            b.climbing = 0;
            b.grounded = false;
            continue;
        }
        if (b.kind >= 0 && climb(b, dt))
            continue;
        if (b.kind >= 0 && b.grounded && time > b.actionAfter + 7)
            fire(b);
        b.x += b.vx * dt;
        if (b.x < b.r || b.x > width - b.r) {
            b.vx = -b.vx;
            b.x = std::clamp(b.x, 0.f, float(width - 1));
        }
        b.vy = std::min(b.vy + 500 * dt, b.kind >= 0 ? 110.f : 650.f);
        float next = b.y + b.vy * dt;
        float floor = floorAt(b.x, b.y, next);
        b.grounded = next >= floor && b.vy >= 0;
        if (b.grounded) {
            if (b.kind < 0 && b.vy > 410) {
                scatter(b.x, floor, 16);
                b.r = 0;
            }
            b.y = floor;
            b.vy = 0;
            if (b.kind < 0)
                b.vx *= std::exp(-5 * dt);
            else if (std::abs(b.vx) < 8 || std::abs(b.vx) > 45)
                b.vx = b.vx < 0 ? -14.f : 14.f;
        } else
            b.y = next;
    }
    auto end = std::remove_if(bodies.begin(), bodies.end(), [](const Body& b) { return b.r == 0; });
    if (end != bodies.end()) {
        bodies.erase(end, bodies.end());
        held = -1;
    }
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
    for (auto& f : flakes) {
        f.x += (gust + std::sin(time + f.phase) * 12) * dt;
        if (f.x < 0)
            f.x += width;
        if (f.x >= width)
            f.x -= width;
        float next = f.y + f.speed * fall * dt;
        bool landed = false;
        for (auto& b : banks) {
            if (f.x < b.edge.left || f.x >= b.edge.right || (b.edge.id > 1 && f.r < 1.15f))
                continue;
            size_t index = (int(f.x) - b.edge.left) / column;
            float top = b.edge.y - b.depth[index];
            if (f.y > top + 1 || next < top)
                continue;
            for (size_t j = index > 0 ? index - 1 : 0; j <= std::min(index + 1, b.depth.size() - 1); ++j) {
                float cap = cfg.depth * (b.edge.id > 1 ? .68f : 1.f);
                b.depth[j] = std::min(cap, b.depth[j] + (j == index ? .72f : .35f));
            }
            landed = true;
            break;
        }
        if (landed || next > height)
            f = flake(false);
        else
            f.y = next;
    }
    animateBodies(dt, cfg, mouse);
    for (auto& shot : shots) {
        shot.x += shot.vx * dt;
        shot.vy += 260 * dt;
        float next = shot.y + shot.vy * dt;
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
    sinceSweep += dt;
    sinceFlight += dt;
    if (cfg.plow && sinceSweep >= cfg.plowSeconds)
        sweep();
    if (cfg.plow && truck < -50 && sinceSweep > 8 && int(time) != int(time - dt)) {
        for (const auto& b : banks) {
            if (b.edge.id > 1)
                continue;
            auto full =
                std::count_if(b.depth.begin(), b.depth.end(), [&](float d) { return d > cfg.depth * .8f; });
            if (size_t(full) > b.depth.size() / 2) {
                sweep();
                break;
            }
        }
    }
    if (cfg.santa && sinceFlight >= cfg.flightSeconds)
        fly();
    if (truck >= -50) {
        float prev = truck;
        truck += (width + 90) / 7.f * cfg.plowSpeed / 100 * dt;
        for (auto& b : banks) {
            for (int x = std::max(b.edge.left, int(prev)); x < std::min(b.edge.right, int(truck + 18)); ++x) {
                auto& d = b.depth[(x - b.edge.left) / column];
                if (d > 2)
                    scatter(float(x), float(b.edge.y), 1);
                d = 0;
            }
        }
        if (truck > width + 40)
            truck = -100;
    }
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
    for (const auto& b : banks) {
        for (size_t i = 0; i < b.depth.size(); ++i) {
            float d = b.depth[i];
            if (d >= .5f)
                c.rect(float(b.edge.left) + i * column, b.edge.y - d, float(column), d, 0xe3e2f3fc);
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
        drawTree(c, 34, float(stageAt(34)), 46, ornaments[0]);
        drawTree(c, float(width - 35), float(stageAt(width - 35)), 56, ornaments[1]);
    }
    for (const auto& b : bodies) {
        if (b.kind == -2)
            drawSnowman(c, b.x, b.y, b.r);
        else if (b.kind == -1)
            c.disc(b.x, b.y - b.r, b.r, snow);
        else {
            if (b.climbing) {
                for (int side : {-1, 1})
                    c.line(b.x + side * 4, b.y, b.x + side * 4, b.climbBase, 1.2f, 0xffb0804c);
                for (float rung = b.climbBase - 5; rung > b.y; rung -= 8)
                    c.rect(b.x - 4, rung, 8, 1.5f, ice);
                c.disc(b.x - 2, b.y + 3, 2.1f, red);
                c.disc(b.x + 2, b.y + 3, 2.1f, red);
            }
            drawBuddy(c, b.x, b.y, b.kind, std::sin(time * 6 + b.kind) * 1.4f, !b.grounded && b.vy > 90);
            if (time < b.cannonUntil)
                c.line(b.x, b.y - 9, b.x + (b.vx < 0 ? -10 : 10), b.y - 14, 4, 0xff6796a9);
        }
    }
    for (const auto& shot : shots)
        c.disc(shot.x, shot.y, 3, snow);
    if (truck >= -50) {
        drawTruck(c, truck, float(stageAt(int(truck))), cfg.plowStyle);
        for (const auto& b : banks) {
            if (b.edge.id > 1 && truck >= b.edge.left && truck < b.edge.right)
                drawTruck(c, truck, float(b.edge.y), cfg.plowStyle);
        }
    }
    if (sleigh >= -150) {
        float y = height * .15f + std::sin(time * 2) * 5;
        c.rect(sleigh - 12, y - 3, 25, 8, red);
        c.line(sleigh - 15, y + 8, sleigh + 17, y + 8, 2, 0xffe6bd65);
        c.disc(sleigh, y - 8, 6, red);
        c.disc(sleigh, y - 14, 4, 0xffecc19f);
        c.disc(sleigh, y - 12, 3, snow);
        c.triangle(sleigh, y - 23, 5, 8, red);
        c.line(sleigh + 12, y, sleigh + 104, y - 3, 1, 0xffd7b884);
        for (int i = 0; i < 4; ++i)
            drawBuddy(c, sleigh + 30 + i * 23, y + 4 + std::sin(time * 5 + i) * 3, 2, std::sin(time * 6 + i),
                      false);
    }
    for (const auto& g : gifts) {
        c.rect(g.x - 4, g.y - 4, 8, 8, red);
        c.rect(g.x - 1, g.y - 4, 2, 8, 0xffffce62);
        c.rect(g.x - 4, g.y - 1, 8, 2, 0xffffce62);
    }
    for (const auto& f : flakes) {
        float r = f.r * cfg.size / 100;
        if (f.r > 2.55f) {
            for (int arm = 0; arm < 3; ++arm) {
                float a = f.phase + time * .18f + arm * 1.0472f, dx = std::cos(a) * r * 1.45f,
                      dy = std::sin(a) * r * 1.45f;
                c.line(f.x - dx, f.y - dy, f.x + dx, f.y + dy, 1, 0xdff3faff);
            }
        } else
            c.disc(f.x, f.y, r, f.r < 1.45f ? 0x99eaf6ff : 0xddeff9ff);
    }
}
