#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace {
constexpr float gravity = 560.f;
float windowCap(const Settings& cfg) { return std::clamp(cfg.depth / 3.f, 4.f, 10.f); }

// A broad, nearly full patch warrants a visit even on a much wider window.
bool needsPlow(const std::vector<float>& depth, float threshold) {
    constexpr int span = 20;
    int full = 0;
    for (int i = 0; i < int(depth.size()); ++i) {
        full += depth[i] >= threshold;
        if (i >= span)
            full -= depth[i - span] >= threshold;
        if (i + 1 >= span && full * 4 >= span * 3)
            return true;
    }
    return false;
}
} // namespace

Scene::Track Scene::trackWindow(WindowTop top, bool animateChanges) const {
    Track track{top};
    auto previous = windowTracks.find(top.id);
    if (previous == windowTracks.end())
        return track;
    const auto& old = previous->second;
    if (old.top.state != top.state) {
        if (animateChanges && top.state == WindowState::minimized)
            track.motion = Motion::minimize;
        if (animateChanges && top.state == WindowState::maximized && old.top.state == WindowState::normal)
            track.motion = Motion::maximize;
        return track;
    }
    // Measure translation on the full frame. Uncovering a span or resizing a side is not a drag.
    if (top.state != WindowState::normal ||
        std::abs((top.right - top.left) - (old.top.right - old.top.left)) > 1)
        return track;
    track.dx = top.left - old.top.left;
    track.dy = top.y - old.top.y;
    if (!animateChanges)
        return track;
    track.directionX = old.directionX;
    track.directionY = old.directionY;
    track.lastMove = old.lastMove;
    track.lastReversal = old.lastReversal;
    float distance = std::hypot(float(track.dx), float(track.dy));
    if (distance == 0)
        return track;
    track.motion = Motion::move;
    if (distance < 3)
        return track;
    float nx = track.dx / distance, ny = track.dy / distance;
    if (time - old.lastMove <= .28f && nx * old.directionX + ny * old.directionY < -.55f) {
        if (time - old.lastReversal <= .42f)
            track.motion = Motion::shake;
        track.lastReversal = time;
    }
    track.directionX = nx;
    track.directionY = ny;
    track.lastMove = time;
    return track;
}

void Scene::shed(Bank& bank, const Track& track) {
    if (track.motion == Motion::still)
        return;
    bool transition = track.motion == Motion::maximize || track.motion == Motion::minimize;
    size_t budget = transition ? looseLimit : looseLimit * 2 / 3;
    if (!transition && loose.size() >= budget)
        return;
    float fraction = 1;
    if (track.motion == Motion::move)
        fraction = std::min(.16f, .0014f * std::hypot(float(track.dx), float(track.dy)));
    else if (track.motion == Motion::shake)
        fraction = .44f;
    float mass = std::accumulate(bank.depth.begin(), bank.depth.end(), 0.f);
    int count = std::min({int(mass * fraction / 2.6f + random(0, 1)), int(budget), 96});
    if (!count && mass >= .5f && transition)
        count = 1;
    if (!transition)
        count = std::min(count, int(budget - loose.size()));
    if (!count)
        return;
    // Leave room for a one-off window transition even after several rapid shakes in battery mode.
    if (loose.size() + count > looseLimit)
        loose.erase(loose.begin(), loose.begin() + (loose.size() + count - looseLimit));
    // Stratified samples spread the burst across the actual snow, including sparse or occluded ledges.
    float step = mass / count, sample = step * random(.05f, .95f), sum = 0;
    const auto& old = windowTracks.at(bank.edge.id).top;
    for (size_t i = 0; i < bank.depth.size(); ++i) {
        float& d = bank.depth[i];
        sum += d;
        while (sample < sum && count > 0) {
            int left = bank.edge.left + int(i) * column;
            float x = random(float(left), float(std::min(left + column, bank.edge.right)));
            float y = bank.edge.y - d * random(.55f, 1.f);
            float side = 2 * (x - old.left) / std::max(1, old.right - old.left) - 1;
            float vx, vy;
            switch (track.motion) {
            case Motion::maximize: {
                float rise = std::max(30.f, float(old.y - track.top.y)) * random(.62f, 1.f) + 12;
                vx = side * random(100, 200) + random(-38, 38);
                vy = -std::sqrt(2 * gravity * std::min(rise, std::max(18.f, y + 12)));
                break;
            }
            case Motion::minimize:
                vx = -side * random(28, 85) + random(-15, 15);
                vy = random(15, 72);
                break;
            case Motion::shake:
                vx = random(-140, 140) - std::clamp(track.dx * 2.f, -65.f, 65.f);
                vy = random(-185, -85);
                break;
            default:
                vx = random(-16, 16) - std::clamp(track.dx * 1.4f, -60.f, 60.f);
                vy = random(-45, -12) + std::clamp(track.dy * .6f, -32.f, 22.f);
                break;
            }
            loose.push_back({x, y, vx, vy, random(1.3f, 2.3f) + std::min(d * .12f, 1.3f), 0, old.id});
            sample += step;
            --count;
        }
        d *= 1 - fraction;
    }
}

void Scene::surfaces(const std::vector<Ledge>& edges, const std::vector<WindowTop>& windows,
                     bool animateChanges, bool windowSnow, bool taskbarSnow) {
    std::unordered_map<uintptr_t, Track> nextTracks;
    for (const auto& top : windows)
        nextTracks.emplace(top.id, trackWindow(top, animateChanges));
    if (themeInfo(activeTheme).drift == Drift::Rain) {
        for (auto& f : flakes) {
            if (f.state != DropState::rolling)
                continue;
            auto it = nextTracks.find(f.ledge);
            if (it != nextTracks.end() && it->second.top.state == WindowState::normal) {
                f.x += it->second.dx;
                f.y += it->second.dy;
            }
        }
    }
    for (auto& bank : banks) {
        auto track = nextTracks.find(bank.edge.id);
        if (track == nextTracks.end())
            continue;
        shed(bank, track->second);
        auto old = windowTracks.find(bank.edge.id);
        if (old != windowTracks.end() && old->second.top.state != track->second.top.state)
            bank.depth.clear();
    }
    if (plowWindow) {
        auto track = nextTracks.find(plowWindow);
        auto old = windowTracks.find(plowWindow);
        if (old != windowTracks.end() &&
            (track == nextTracks.end() || track->second.top.state != old->second.top.state)) {
            finishSweep();
        } else if (track != nextTracks.end())
            truck = std::max(-40.f, truck + track->second.dx);
    }
    windowTracks = std::move(nextTracks);
    std::vector<Bank> next;
    next.reserve(edges.size() + 1);
    auto add = [&](Ledge edge) {
        if (edge.left >= edge.right)
            return;
        auto track = windowTracks.find(edge.id);
        int dx = track == windowTracks.end() ? 0 : track->second.dx;
        size_t count = (edge.right - edge.left + column - 1) / column;
        Bank bank{edge, {}};
        for (auto& old : banks) {
            int left = old.edge.left + dx, right = old.edge.right + dx;
            if (old.edge.id != edge.id || old.depth.empty() || left >= edge.right || right <= edge.left)
                continue;
            if (left == edge.left && right == edge.right) {
                bank.depth = std::move(old.depth);
                break;
            }
            // A window can have several visible spans. Retain their window-local columns across splits/joins.
            bank.depth.resize(count);
            for (int i = std::max(0, (left - edge.left) / column); i < int(count); ++i) {
                int x = std::min(edge.right - 1, edge.left + i * column + column / 2);
                if (x >= right)
                    break;
                if (x >= left)
                    bank.depth[i] = old.depth[(x - left) / column];
            }
        }
        bank.depth.resize(count);
        next.push_back(std::move(bank));
    };
    perches.clear();
    for (const auto& edge : edges) {
        auto track = windowTracks.find(edge.id);
        if (edge.right > edge.left && (track == windowTracks.end() || track->second.top.state == WindowState::normal))
            perches.push_back(edge);
        if (edge.id == 1 ? taskbarSnow : windowSnow)
            add(edge);
    }
    add({0, 0, width, height});
    std::stable_sort(next.begin(), next.end(),
                     [](const Bank& a, const Bank& b) { return a.edge.y < b.edge.y; });
    banks = std::move(next);
}

bool Scene::settle(float x, float from, float to, const Settings& cfg, float amount, bool fine,
                   uintptr_t ignore) {
    for (auto& b : banks) {
        if (x < b.edge.left || x >= b.edge.right || (ignore && b.edge.id == ignore) ||
            (fine && b.edge.id > 1))
            continue;
        size_t index = (int(x) - b.edge.left) / column;
        float top = b.edge.y - b.depth[index];
        if (from > top + 1 || to < top)
            continue;
        float cap = b.edge.id > 1 ? windowCap(cfg) : float(cfg.depth);
        for (size_t j = index ? index - 1 : 0; j <= std::min(index + 1, b.depth.size() - 1); ++j)
            b.depth[j] = std::min(cap, b.depth[j] + amount * (j == index ? 1.f : .49f));
        return true;
    }
    return false;
}

void Scene::updateLooseSnow(float dt, float wind, const Settings& cfg) {
    looseLimit = cfg.battery ? 64 : 240;
    if (!cfg.windowSnow)
        loose.clear();
    if (loose.size() > looseLimit)
        loose.resize(looseLimit);
    float drag = 1 - std::exp(-.75f * dt);
    auto end = std::remove_if(loose.begin(), loose.end(), [&](LooseSnow& p) {
        p.age += dt;
        p.vx += (wind - p.vx) * drag;
        p.x += p.vx * dt;
        float next = p.y + p.vy * dt + .5f * gravity * dt * dt;
        p.vy += gravity * dt;
        if (p.x < 0 || p.x >= width || p.age > 8)
            return true;
        if (next > p.y && settle(p.x, p.y, next, cfg, p.radius * .65f, false, p.age < .20f ? p.source : 0))
            return true;
        p.y = next;
        return next > height;
    });
    loose.erase(end, loose.end());
}

void Scene::updatePlow(float dt, const Settings& cfg) {
    sinceSweep += dt;
    if (cfg.plow && sinceSweep >= cfg.plowSeconds && truck < -50)
        sweep();
    if (truck < -50 && time >= nextDepthCheck) {
        nextDepthCheck = time + .5f;
        for (const auto& b : banks) {
            if (b.edge.id > 1 && cfg.windowSnow && b.edge.right - b.edge.left >= 80 &&
                needsPlow(b.depth, windowCap(cfg) * .85f)) {
                plowWindow = b.edge.id;
                int start = b.edge.left;
                for (const auto& span : banks)
                    if (span.edge.id == plowWindow)
                        start = std::min(start, span.edge.left);
                truck = float(start - 20);
                break;
            }
            if (b.edge.id <= 1 && cfg.plow && sinceSweep > 8) {
                auto full = std::count_if(b.depth.begin(), b.depth.end(),
                                          [&](float d) { return d >= cfg.depth * .85f; });
                if (size_t(full) * 5 >= b.depth.size() * 3) {
                    sweep();
                    break;
                }
            }
        }
    }
    if (truck < -50)
        return;
    int left = 0, right = width;
    if (plowWindow) {
        left = width;
        right = 0;
        for (const auto& b : banks)
            if (b.edge.id == plowWindow) {
                left = std::min(left, b.edge.left);
                right = std::max(right, b.edge.right);
            }
        if (left >= right) {
            finishSweep();
            return;
        }
    }
    float prev = truck;
    float speed = plowWindow ? std::max(90.f, (right - left + 40) / 3.f) : (width + 90) / 7.f;
    truck += speed * cfg.plowSpeed / 100 * dt;
    for (auto& b : banks) {
        if (plowWindow && b.edge.id != plowWindow)
            continue;
        for (int x = std::max(b.edge.left, int(prev)); x < std::min(b.edge.right, int(truck + 18)); ++x) {
            float& d = b.depth[(x - b.edge.left) / column];
            if (d > 2)
                scatter(float(x), float(b.edge.y), 1);
            d = 0;
        }
    }
    if (truck > right + 26)
        finishSweep();
}

void Scene::finishSweep() {
    truck = -100;
    plowWindow = 0;
    sinceSweep = 0;
    nextDepthCheck = time + 25.f;
}

void Scene::updateTransient(Flake& f, Landing landing, float dt, float gust, float fall) {
    f.age += dt;
    if (f.state == DropState::impact) {
        if (f.age >= .32f)
            f = flake(false);
        return;
    }
    if (f.state == DropState::rolling) {
        f.x += f.vx * dt;
        bool supported = std::any_of(banks.begin(), banks.end(), [&](const Bank& b) {
            return b.edge.id == f.ledge && b.edge.y == f.y && f.x >= b.edge.left && f.x < b.edge.right;
        });
        if (!supported || f.age >= .45f + f.r * .24f) {
            f.state = DropState::dripping;
            f.y += 2;
            f.speed = 28;
            f.vx *= .22f;
        }
        return;
    }
    if (f.state == DropState::dripping) {
        f.speed = std::min(440.f, f.speed + gravity * dt);
        f.x += f.vx * dt;
    } else {
        f.x += (gust + std::sin(time + f.phase) * (landing == Landing::water ? 2.f : 12.f)) * dt;
        if (f.x < 0) f.x += width;
        if (f.x >= width) f.x -= width;
    }
    float next = f.y + f.speed * (f.state == DropState::dripping ? 1.f : fall) * dt;
    for (const auto& b : banks) {
        auto e = b.edge;
        if (f.x < e.left || f.x >= e.right || f.y > e.y || next < e.y)
            continue;
        f.y = float(e.y);
        f.age = 0;
        if (landing == Landing::fade || e.id == 0) {
            f.state = DropState::impact;
            return;
        }
        // Drops arriving at the same stretch of sill join the bead already moving along it.
        for (auto& bead : flakes) {
            if (bead.state == DropState::rolling && bead.ledge == e.id && bead.y == f.y && std::abs(bead.x - f.x) < 8) {
                bead.r = std::min(4.f, std::hypot(bead.r, f.r));
                f = flake(false);
                return;
            }
        }
        f.state = DropState::rolling;
        f.ledge = e.id;
        float dir = f.x - e.left < e.right - f.x ? -1.f : 1.f;
        f.vx = dir * (48 + f.r * 13) + gust * .2f;
        return;
    }
    f.y = next;
    if (f.y > height || f.x < 0 || f.x >= width)
        f = flake(false);
}
