#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {
constexpr float pi = 3.14159265f;

float smooth(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
float follow(float value, float target, float rate, float dt) {
    return target + (value - target) * std::exp(-rate * dt);
}
bool perchSpan(const Ledge& e, int width, int height, float& lo, float& hi) {
    int left = std::max(0, e.left), end = std::min(width, e.right);
    int headroom = e.id > 1 ? 38 : 22;
    if (end <= left || (e.id > 1 && end - left < 24) || e.y < std::min(headroom, height) || e.y > height)
        return false;
    float pad = std::min(13.f, (end - left - 1) * .25f);
    lo = left + pad;
    hi = end - 1 - pad;
    return true;
}
bool aboveTaskbar(const std::vector<Ledge>& perches, int width, int height, float x) {
    return std::any_of(perches.begin(), perches.end(), [&](const Ledge& edge) {
        float lo, hi;
        return edge.id == 1 && perchSpan(edge, width, height, lo, hi) && x >= lo && x <= hi;
    });
}
} // namespace

float Scene::birdPerchHeight(const Ledge& edge, float x) const {
    for (const auto& bank : banks) {
        if (bank.edge.id == edge.id && bank.edge.y == edge.y && x >= bank.edge.left && x < bank.edge.right)
            return std::clamp(edge.y - bank.depth[(int(x) - bank.edge.left) / column], 0.f, float(height));
    }
    return float(edge.y);
}

bool Scene::resolveBirdPerch(const BirdFlight& f, float& x, float& y) const {
    if (f.ledge == 0) {
        x = std::clamp(f.targetX, 0.f, float(width - 1));
        if (aboveTaskbar(perches, width, height, x))
            return false;
        y = birdPerchHeight({0, 0, width, height}, x);
        return true;
    }
    auto frame = windowTracks.find(f.ledge);
    if (frame != windowTracks.end() && frame->second.top.state != WindowState::normal)
        return false;
    for (const auto& e : perches) {
        float lo, hi;
        if (e.id != f.ledge || !perchSpan(e, width, height, lo, hi))
            continue;
        x = f.targetX;
        if (f.frameRelative && frame != windowTracks.end())
            x = frame->second.top.left + f.localX;
        else if (!f.frameRelative && f.spanWidth == e.right - e.left)
            x = e.left + f.localX;
        // A clipped/split ledge may still exist under the same window ID.
        if (x < lo - .01f || x > hi + .01f)
            continue;
        y = birdPerchHeight(e, x);
        return true;
    }
    return false;
}

void Scene::chooseBirdPerch(Body& b) {
    auto& f = b.bird;
    const bool fromPerch = f.stage == BirdFlight::Stage::perched;
    Ledge dest{0, 0, width, height};
    float landingX = b.x, best = -std::numeric_limits<float>::infinity();
    struct Reservation { uintptr_t ledge; float x, y; };
    std::vector<Reservation> reserved;
    for (const auto& peer : bodies) {
        if (&peer == &b || buddyHabitat(activeTheme, peer.kind) != BuddyHabitat::sky ||
            peer.bird.stage == BirdFlight::Stage::ready)
            continue;
        float x, y;
        if (resolveBirdPerch(peer.bird, x, y))
            reserved.push_back({peer.bird.ledge, x, y});
    }
    auto consider = [&](Ledge e) {
        float lo, hi;
        if (!perchSpan(e, width, height, lo, hi))
            return;
        auto frame = windowTracks.find(e.id);
        if (e.id > 1 && frame != windowTracks.end() && frame->second.top.state != WindowState::normal)
            return;
        float preferred;
        if (e.id > 1) {
            float a = random(lo, hi), c = random(lo, hi);
            preferred = std::abs(a - b.x) > std::abs(c - b.x) ? a : c;
        } else {
            float length = width * random(.42f, .79f);
            float direction = hi - b.x > b.x - lo ? 1.f : -1.f;
            preferred = std::clamp(b.x + direction * length, lo, hi);
        }
        // A destination is reserved from takeoff until departure. Try alternate spots on the
        // same span as well as other windows, so a small flock can share a wide sill.
        bool occupied = std::any_of(reserved.begin(), reserved.end(), [&](const auto& r) { return r.ledge == e.id; });
        for (int sample = 0; sample <= 6; ++sample) {
            float x = sample == 0 ? preferred : lo + (hi - lo) * ((sample - 1) / 5.f);
            if (e.id == 0 && aboveTaskbar(perches, width, height, x))
                continue;
            float gap = 46;
            for (const auto& r : reserved) {
                if (r.ledge == e.id || std::abs(r.y - e.y) < 28)
                    gap = std::min(gap, std::abs(r.x - x));
            }
            float score = e.id > 1 ? 12.f : (e.id == 1 ? 4.f : 0.f);
            if (e.id > 1)
                score += (occupied ? 0.f : 3.f) + (fromPerch && e.id != f.ledge ? 1.4f : 0.f);
            if (gap < 42)
                score -= 12.f + (42 - gap) * .08f;
            score += std::abs(x - b.x) / width + random(0, .44f) -
                     std::abs(x - preferred) / std::max(32.f, hi - lo) * 1.8f;
            if (score > best) {
                best = score;
                dest = e;
                landingX = x;
            }
        }
    };
    consider(dest);
    for (const auto& e : perches)
        if (e.id != 0)
            consider(e);

    f.targetX = landingX;
    f.targetY = birdPerchHeight(dest, landingX);
    f.ledge = dest.id;
    f.spanWidth = dest.right - dest.left;
    auto frame = windowTracks.find(dest.id);
    f.frameRelative = dest.id > 1 && frame != windowTracks.end();
    f.localX = landingX - (f.frameRelative ? frame->second.top.left : dest.left);
}

void Scene::restBird(Body& b) {
    auto& f = b.bird;
    f.stage = BirdFlight::Stage::perched;
    f.elapsed = 0;
    f.duration = b.kind == 1 ? random(70, 140) : random(90, 180);
    b.grounded = b.resting = true;
    b.x = f.targetX;
    b.y = f.targetY;
    b.vx = b.vy = 0;
}

void Scene::launchBird(Body& b) {
    auto& f = b.bird;
    const bool swallow = b.kind == 1;
    const bool fromPerch = f.stage == BirdFlight::Stage::perched;
    chooseBirdPerch(b);
    f.fromX = b.x;
    f.fromY = b.y;

    // A return to the same small window still makes a broad excursion before turning home.
    const float margin = std::min(15.f, (width - 1) * .5f);
    float dx = std::abs(f.targetX - b.x);
    float leftRoom = std::max(0.f, std::min(f.targetX, b.x) - margin);
    float rightRoom = std::max(0.f, width - 1 - margin - std::max(f.targetX, b.x));
    float desired = std::max(0.f, width * random(.37f, .56f) - dx);
    f.detour = rightRoom > leftRoom ? std::min(rightRoom, desired) : -std::min(leftRoom, desired);
    float rise = height * (swallow ? random(.33f, .58f) : random(.24f, .49f));
    f.apexControl = std::max(std::min(24.f, height * .33f), std::min(b.y, f.targetY) - rise * 1.33f);
    float travel = dx + 1.9f * std::abs(f.detour) + .62f * std::abs(f.targetY - b.y);
    float speed = swallow ? random(210, 285) : random(145, 195);
    f.duration = std::max(swallow ? 1.45f : 1.85f, travel / speed + .6f);
    // Retain the hand's release velocity (and tangency on replans) during the first wing strokes.
    float liftVelocity = 3 * (f.apexControl - b.y) / (.89f * f.duration);
    bool inMotion = !fromPerch && (f.stage == BirdFlight::Stage::flying || std::hypot(b.vx, b.vy) > 30);
    f.impulseX = inMotion ? std::clamp(b.vx, -350.f, 350.f) : 0.f;
    f.impulseY = inMotion ? std::clamp(b.vy - liftVelocity, -360.f, 360.f) : 0.f;
    f.elapsed = 0;
    f.stage = BirdFlight::Stage::flying;
    b.resting = b.grounded = false;
}

void Scene::stepBird(Body& b, float dt, bool selected, bool carried) {
    using Stage = BirdFlight::Stage;
    auto& f = b.bird;
    auto& m = b.motion;
    bool swallow = b.kind == 1;
    b.climbing = 0;
    m.chute = m.climb = m.walk = 0;
    if (carried) {
        f.stage = Stage::ready;
        b.grounded = b.resting = false;
    }
    if (selected) {
        m.air = follow(m.air, b.grounded || carried ? 0.f : 1.f, 12, dt);
        if (carried) {
            m.flight = follow(m.flight, 0, 10, dt);
            m.alight = follow(m.alight, 0, 12, dt);
            m.swing = follow(m.swing, std::clamp(-b.vx * m.facing / 265.f, -1.f, 1.f), 8, dt);
        }
        return;
    }
    float targetX = f.targetX, targetY = f.targetY;
    bool valid = f.stage != Stage::ready && resolveBirdPerch(f, targetX, targetY);
    // A modest window move carries its passenger. A jump, minimization or occlusion starts a new arc.
    if (!valid || std::hypot(targetX - f.targetX, targetY - f.targetY) > 82.f) {
        launchBird(b);
        targetX = f.targetX;
        targetY = f.targetY;
    } else if (f.stage == Stage::flying) {
        // Steer toward a moving sill while airborne. Its occupant follows it directly once perched.
        f.targetX = follow(f.targetX, targetX, 9, dt);
        f.targetY = follow(f.targetY, targetY, 9, dt);
    } else {
        f.targetX = targetX;
        f.targetY = targetY;
    }
    if (f.stage == Stage::perched) {
        b.x = f.targetX;
        b.y = f.targetY;
        b.vx = b.vy = 0;
        m.air = follow(m.air, 0, 13, dt);
        m.flight = follow(m.flight, 0, 9, dt);
        m.alight = follow(m.alight, 0, 8, dt);
        m.wingbeat = follow(m.wingbeat, 0, 8, dt);
        m.swing = follow(m.swing, 0, 8, dt);
        f.elapsed += dt;
        if (f.elapsed < f.duration || m.throwTime >= 0)
            return;
        if (std::any_of(bodies.begin(), bodies.end(), [](const Body& peer) {
                return peer.bird.stage == BirdFlight::Stage::flying;
            })) {
            f.duration = f.elapsed + random(12, 28);
            return;
        }
        launchBird(b);
        targetX = f.targetX;
        targetY = f.targetY;
    }

    f.elapsed = std::min(f.duration, f.elapsed + dt);
    float progress = f.elapsed / f.duration;
    // The last fifth of flight brakes to zero speed at contact, including on a steep descent.
    float brake = std::clamp((progress - .78f) / .22f, 0.f, 1.f);
    float t = (progress - .11f * brake * brake) / .89f, u = 1 - t;
    m.alight = smooth((progress - .77f) / .19f);
    float glideStart = swallow ? .26f : .36f, glideEnd = swallow ? .72f : .68f;
    float glide = smooth((progress - glideStart) / .09f) * smooth((glideEnd - progress) / .09f);
    m.phase = std::fmod(m.phase + dt * (swallow ? 30.f : 18.5f), 2 * pi);
    m.wingbeat = (1 - glide) * (1 - .85f * m.alight) * std::sin(m.phase) + .45f * m.alight;
    m.flight = follow(m.flight, 1 - .20f * m.alight, 12, dt);
    m.air = follow(m.air, 1, 11, dt);
    float sideTrip = std::sin(pi * t);
    float impulse = f.elapsed * std::exp(-6.f * f.elapsed) * u;
    float x = f.fromX + (f.targetX - f.fromX) * smooth(t) + f.detour * sideTrip * sideTrip + f.impulseX * impulse;
    float y = u * u * u * f.fromY + 3 * u * t * f.apexControl + t * t * t * f.targetY;
    y += f.impulseY * impulse + (swallow ? .85f : 1.55f) * m.wingbeat * sideTrip;
    x = std::clamp(x, 0.f, float(width - 1));
    y = std::clamp(y, 0.f, float(height));
    b.vx = (x - b.x) / dt;
    b.vy = (y - b.y) / dt;
    b.x = x;
    b.y = y;
    if (std::abs(b.vx) > 6 && m.throwTime < 0)
        m.facing = b.vx > 0 ? 1.f : -1.f;
    m.swing = follow(m.swing, std::clamp(b.vy / 160.f, -.95f, .95f), 7, dt);
    if (f.elapsed >= f.duration && std::hypot(targetX - f.targetX, targetY - f.targetY) < 1.f) {
        f.targetX = targetX;
        f.targetY = targetY;
        m.landing = std::clamp(b.vy / 155.f, .28f, .75f);
        restBird(b);
    }
}
