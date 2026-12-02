#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

bool checkSeasonalRoster() {
    Scene s;
    s.rng.seed(321);
    s.resize(480, 240);
    Settings cfg;
    cfg.flakes = cfg.balls = cfg.trees = cfg.lights = cfg.santa = cfg.plow = 0;
    // Version 1.6.1 saved the seasonal fish and Christmas gingerbread in the same slot.
    cfg.counts = {0, 0, 0, 3, 0, 0};
    const Pointer away{-1000, -1000, false};
    auto step = [&] { s.update(1.f / 30, cfg, away); };
    s.setTheme(ThemeId::Qingming);
    step();
    Canvas overlay;
    if (!s.bodies.empty() || !overlay.resize(480, 240, 1))
        return false;
    s.draw(overlay, cfg);
    if (overlay.hasVisiblePixels())
        return false;

    cfg.counts[4] = 2;
    cfg.counts[5] = 1;
    auto matchesCounts = [&](int gingerbread) {
        std::array<int, 6> actual{};
        for (const auto& b : s.bodies) {
            if (b.kind < 0 || b.kind >= int(actual.size()))
                return false;
            ++actual[b.kind];
        }
        return actual == std::array<int, 6>{0, 0, 0, gingerbread, 2, 1};
    };
    s.setTheme(ThemeId::Christmas);
    step();
    if (!matchesCounts(3))
        return false;
    // Keep the chosen cookie clear of randomly spawned companions during the grab.
    auto& cookie = s.bodies.front();
    cookie.y = 90;
    s.update(1.f / 30, cfg, {cookie.x, cookie.y - 12, true});
    if (s.held < 0 || s.bodies[s.held].kind != 3)
        return false;
    s.setTheme(ThemeId::MidAutumn);
    step();
    if (s.held >= 0 || !matchesCounts(0))
        return false;
    s.setTheme(ThemeId::Christmas);
    step();
    return matchesCounts(3);
}

bool checkBuddyInteractions() {
    for (int fps : {15, 30}) {
        Scene s;
        s.rng.seed(529);
        s.resize(400, 260);
        s.setTheme(ThemeId::MinorSnow);
        s.surfaces({{1, 0, 400, 240}});
        Settings cfg;
        cfg.counts = {1, 0, 0, 0, 1, 0};
        cfg.flakes = cfg.balls = cfg.santa = cfg.plow = 0;
        float dt = 1.f / fps;
        auto step = [&](Pointer p) { s.update(dt, cfg, p); };
        Pointer away{-1000, -1000, false};
        step(away);
        for (auto& b : s.bodies) {
            b.x = 140; b.y = 240; b.vx = b.vy = 0;
            b.grounded = b.resting = true;
            b.paceChangeAt = s.time + 20;
        }
        // The rabbit's ears extend above the overlapping tabby. A small tap jitter isn't a drag.
        Pointer tap{140, 201, true};
        step(tap);
        tap.x += 2;
        step(tap);
        if (s.held != 0 || s.bodies.front().x != 140 || s.dragging)
            return false;
        tap.down = false;
        for (int i = 1; i <= fps / 2; ++i) {
            step(tap);
            size_t expected = i * dt < .26f ? 0 : 1;
            if (s.shots.size() != expected)
                return false;
            if (expected && (i - 1) * dt < .26f) {
                const auto& b = s.bodies.front();
                float launchX = b.x + b.motion.facing * 18 + s.shots.front().vx * (i * dt - .26f);
                if (std::abs(s.shots.front().x - launchX) > .1f)
                    return false;
            }
        }
        Pointer grip{148, 229, true};
        step(grip);
        if (s.held != 1)
            return false;
        cfg.counts[0] = 0; // Compaction must keep the grip on the cat, 8 DIP right and 11 DIP up.
        for (int i = 0; i < fps / 3; ++i) {
            grip.x += 160 * dt;
            grip.y -= 285 * dt;
            step(grip);
        }
        const auto& cat = s.bodies.front();
        if (s.held != 0 || !s.dragging || std::abs(cat.x - grip.x + 8) > .1f ||
            std::abs(cat.y - grip.y - 11) > .1f || cat.motion.held < .9f)
            return false;
        grip.down = false;
        step(grip);
        if (s.held >= 0 || cat.vx <= 45 || cat.vy >= -90 || cat.motion.throwTime >= 0)
            return false;
        bool deployed = false, landed = false;
        for (int i = 0; i < fps * 5; ++i) {
            step(away);
            deployed |= cat.motion.chute > .6f;
            landed |= cat.grounded && cat.motion.landing > .3f;
        }
        if (!deployed || !landed || !cat.grounded || cat.motion.chute > .01f)
            return false;
    }
    return true;
}

bool checkBirdHabitat() {
    for (int fps : {15, 30}) {
        for (int kind : {1, 5}) {
            Scene s;
            s.rng.seed(41);
            s.resize(560, 320);
            s.setTheme(ThemeId::SpringBegins);
            Settings cfg;
            cfg.counts = {};
            cfg.counts[kind] = 1;
            cfg.flakes = cfg.plow = cfg.santa = cfg.balls = cfg.windowSnow = cfg.taskbarSnow = 0;
            constexpr uintptr_t id = 7;
            auto window = [&](int left, int y) {
                s.surfaces({{id, left, left + 150, y}, {8, 2, 5, 70}, {1, 0, 560, 300}},
                           {{id, left, left + 150, y, WindowState::normal}}, true, false, false);
            };
            window(72, 110);
            Pointer away{-1000, -1000, false};
            auto step = [&](Pointer p) { s.update(1.f / fps, cfg, p); };
            step(away);
            const auto& b = s.bodies.front();
            float firstX = b.x;
            for (int i = 0; i < 60 * fps; ++i) {
                if (!b.grounded || b.x != firstX || b.y != 110 || b.motion.flight != 0)
                    return false;
                step(away);
            }
            for (int i = 0; i < 121 * fps && b.grounded; ++i)
                step(away);
            if (b.grounded)
                return false;
            bool stroked = false, glided = false, flared = false;
            for (int frame = 0; frame < 12 * fps && !b.grounded; ++frame) {
                step(away);
                stroked |= b.motion.flight > .8f && std::abs(b.motion.wingbeat) > .65f;
                glided |= b.motion.flight > .98f && std::abs(b.motion.wingbeat) < .001f;
                flared |= !b.grounded && b.motion.alight > .85f && b.y < 110 && b.vy > 0;
                if (b.climbing || b.motion.chute > .01f)
                    return false;
            }
            if (!stroked || !glided || !flared || !b.grounded || b.y != 110 || b.x < 72 || b.x > 222)
                return false;
            float oldX = b.x;
            window(90, 116);
            for (int i = 0; i < 60 * fps; ++i) {
                step({oldX + 18, 98, false});
                if (!b.grounded || std::abs(b.x - oldX - 18) > .1f || b.y != 116)
                    return false;
            }
            s.surfaces({}, {{id, 0, 0, 0, WindowState::minimized}}, true, false, false);
            step(away);
            if (b.grounded)
                return false;
            float minX = b.x, maxX = b.x;
            for (int i = 0; i < 12 * fps && !b.grounded; ++i) {
                step(away);
                minX = std::min(minX, b.x);
                maxX = std::max(maxX, b.x);
            }
            if (!b.grounded || b.y != 320 || maxX - minX < 150)
                return false;
            step({b.x, b.y - 12, true});
            step({300, 180, true});
            step({300, 180, false});
            step(away);
            if (s.held >= 0 || b.grounded || b.bird.stage != Scene::BirdFlight::Stage::flying ||
                std::hypot(b.x - 300, b.y - 192) > 26 || b.motion.chute != 0)
                return false;
        }
    }
    Scene flock;
    flock.rng.seed(82);
    flock.resize(680, 320);
    flock.setTheme(ThemeId::MinorSnow);
    flock.surfaces({{9, 50, 240, 80}, {10, 340, 630, 125}}, {}, true, false, false);
    Settings cfg;
    cfg.counts = {0, 2, 0, 0, 0, 1};
    cfg.flakes = 0;
    for (int i = 0; i < 15; ++i)
        flock.update(1.f / 30, cfg, {-1, -1, false});
    bool firstWindow = false, secondWindow = false;
    for (size_t i = 0; i < flock.bodies.size(); ++i) {
        const auto& spot = flock.bodies[i].bird;
        if (!flock.bodies[i].grounded)
            return false;
        firstWindow |= spot.ledge == 9;
        secondWindow |= spot.ledge == 10;
        for (size_t j = 0; j < i; ++j) {
            const auto& other = flock.bodies[j].bird;
            if (spot.ledge == other.ledge && std::abs(spot.targetX - other.targetX) < 42)
                return false;
        }
    }
    if (!firstWindow || !secondWindow)
        return false;
    int departures = 0, previousAirborne = 0;
    for (int i = 0; i < 4 * 60 * 30; ++i) {
        flock.update(1.f / 30, cfg, {-1, -1, false});
        int airborne = int(std::count_if(flock.bodies.begin(), flock.bodies.end(),
                                         [](const auto& bird) { return !bird.grounded; }));
        if (airborne > 1)
            return false;
        if (airborne > previousAirborne)
            ++departures;
        previousAirborne = airborne;
    }
    if (departures < 2)
        return false;
    // Even a crowded taskbar is a valid perch. Choosing the hidden floor would force an immediate reflight.
    flock.resize(80, 200);
    flock.surfaces({{1, 0, 80, 150}}, {}, true, false, false);
    cfg.counts[1] = cfg.counts[5] = 3;
    for (int i = 0; i < 30; ++i) {
        flock.update(1.f / 30, cfg, {-1, -1, false});
        if (std::any_of(flock.bodies.begin(), flock.bodies.end(), [](const auto& b) {
                return !b.grounded || b.y != 150;
            }))
            return false;
    }
    return true;
}

// Exercised by the installed application's --self-test, without moving the user's windows.
bool checkWindowSnow() {
    Scene s;
    s.rng.seed(27);
    s.resize(800, 450);
    constexpr uintptr_t id = 2;
    auto show = [&](int x, int y) {
        s.surfaces({{id, x, x + 240, y}}, {{id, x, x + 240, y, WindowState::normal}});
    };
    auto total = [](const Scene::Bank& b) { return std::accumulate(b.depth.begin(), b.depth.end(), 0.f); };
    Settings cfg;
    cfg.plow = 0;
    show(48, 140);
    auto& depth = s.banks.front().depth;
    for (size_t i = 0; i < depth.size(); ++i)
        depth[i] = 3.f + float(i % 4);
    auto original = depth;
    WindowTop still{id, 48, 288, 140, WindowState::normal};
    s.surfaces({{id, 48, 112, 140}, {id, 192, 288, 140}}, {still});
    if (!s.loose.empty() || s.banks[0].depth[5] != original[5] || s.banks[1].depth[2] != original[38])
        return false;
    show(48, 140);
    if (s.banks[0].depth[22] != 0 || !s.loose.empty())
        return false;
    show(352, 150); // No overlap between the old and new frame.
    if (s.loose.empty() || s.banks[0].depth[5] <= 0 || s.banks[0].depth[22] != 0)
        return false;
    s.time += .08f;
    show(324, 150);
    s.time += .08f;
    float beforeShake = total(s.banks[0]);
    show(352, 150);
    if (s.windowTracks.at(id).motion != Scene::Motion::shake || total(s.banks[0]) > beforeShake * .65f)
        return false;
    s.loose.clear();
    s.surfaces({}, {{id, 0, 800, 0, WindowState::maximized}});
    if (s.loose.empty() || std::any_of(s.loose.begin(), s.loose.end(), [](const auto& p) {
            return p.x < 352 || p.x >= 592 || p.y > 150 || p.vy >= -200;
        }))
        return false;
    auto count = s.loose.size();
    s.surfaces({}, {{id, 0, 800, 0, WindowState::maximized}});
    if (s.loose.size() != count)
        return false;
    bool falling = false;
    for (int i = 0; i < 180; ++i) {
        s.updateLooseSnow(1.f / 30, 0, cfg);
        falling |= std::any_of(s.loose.begin(), s.loose.end(), [](const auto& p) { return p.vy > 0; });
    }
    if (!falling || !s.loose.empty() || total(s.banks.back()) == 0)
        return false;
    show(100, 120);
    if (total(s.banks.front()) != 0)
        return false;
    std::fill(s.banks.front().depth.begin(), s.banks.front().depth.end(), 5.f);
    s.surfaces({}, {{id, 0, 0, 0, WindowState::minimized}});
    if (s.loose.empty() ||
        std::any_of(s.loose.begin(), s.loose.end(), [](const auto& p) { return p.vy <= 0; }))
        return false;
    cfg.windowSnow = 0;
    s.updateLooseSnow(.03f, 0, cfg);
    if (!s.loose.empty())
        return false;
    cfg.windowSnow = 1;
    // Two exposed pieces of one window. Only the second contains a deep patch.
    s.surfaces({{id, 40, 120, 140}, {id, 180, 520, 140}, {3, 40, 320, 250}, {1, 0, 800, 420}});
    for (auto& b : s.banks)
        std::fill(b.depth.begin(), b.depth.end(), 2.f);
    for (int i = 0; i < 40; ++i)
        for (int x = 228; x < 276; x += 4)
            s.settle(float(x), 100, 140, cfg, 1.f, false, 0);
    if (*std::max_element(s.banks[1].depth.begin(), s.banks[1].depth.end()) != 8)
        return false;
    s.updatePlow(.03f, cfg);
    if (s.plowWindow || s.truck >= -50)
        return false;
    for (int i = 0; i < 40; ++i)
        for (int x = 276; x < 308; x += 4)
            s.settle(float(x), 100, 140, cfg, 1.f, false, 0);
    s.time += .51f;
    s.updatePlow(.03f, cfg);
    if (s.plowWindow != id || s.truck > 40)
        return false;
    for (int i = 0; i < 150; ++i) {
        s.time += .03f;
        s.updatePlow(.03f, cfg);
    }
    if (s.plowWindow || s.truck >= -50 || total(s.banks[0]) != 0 || total(s.banks[1]) != 0)
        return false;
    for (const auto& b : s.banks)
        if (b.edge.id != id && std::any_of(b.depth.begin(), b.depth.end(), [](float d) { return d != 2; }))
            return false;
    std::fill(s.banks[1].depth.begin(), s.banks[1].depth.end(), 8.f);
    s.time = s.nextDepthCheck - .1f;
    s.updatePlow(.03f, cfg);
    if (s.truck >= -50)
        return false;
    s.time += .2f;
    s.updatePlow(.03f, cfg);
    if (s.plowWindow != id)
        return false;
    cfg.battery = 1;
    s.updateLooseSnow(.03f, 0, cfg);
    show(120, 180);
    std::fill(s.banks.front().depth.begin(), s.banks.front().depth.end(), 8.f);
    s.loose.assign(64, {40, 60, 0, 90, 2, .2f, 3});
    s.surfaces({}, {{id, 0, 800, 0, WindowState::maximized}});
    if (s.loose.size() > 64 ||
        !std::any_of(s.loose.begin(), s.loose.end(), [](const auto& p) { return p.vy < 0; }))
        return false;
    s.setTheme(ThemeId::Qingming);
    show(100, 140);
    if (s.hasSettledSnow() || s.truck >= -50 || !s.loose.empty())
        return false;
    s.flakes = {{130, 139, 1, 60, 0}, {132, 139, 1, 60, 0}};
    auto& bead = s.flakes[0];
    s.updateTransient(bead, Landing::water, .03f, 0, 1);
    s.updateTransient(s.flakes[1], Landing::water, .03f, 0, 1);
    if (bead.state != Scene::DropState::rolling || bead.ledge != id || bead.r <= 1 ||
        bead.vx >= 0 || s.flakes[1].y >= 0)
        return false;
    float oldX = bead.x;
    show(120, 160);
    if (bead.x != oldX + 20 || bead.y != 160)
        return false;
    bool dripped = false, splashed = false;
    for (int i = 0; i < 150; ++i) {
        s.updateTransient(bead, Landing::water, .03f, 0, 1);
        dripped |= bead.state == Scene::DropState::dripping && bead.y > 160;
        splashed |= bead.state == Scene::DropState::impact && bead.y == 450;
        if (bead.y < 0)
            break;
    }
    if (!dripped || !splashed || bead.y >= 0)
        return false;
    cfg.flakes = 40;
    cfg.plow = 1;
    cfg.plowSeconds = 1;
    for (auto id : {ThemeId::Qingming, ThemeId::NewYear}) {
        s.setTheme(id);
        s.sweep();
        for (int i = 0; i < 400; ++i) {
            s.update(.03f, cfg, {-1, -1, false});
            if (s.hasSettledSnow() || s.truck >= -50)
                return false;
        }
    }
    Scene::Flake light{160, 159, 1, 60, 0};
    s.updateTransient(light, Landing::fade, .03f, 0, 1);
    if (light.state != Scene::DropState::impact || light.y != 160)
        return false;
    s.updateTransient(light, Landing::fade, .33f, 0, 1);
    s.setTheme(ThemeId::NationalDay);
    s.sweep();
    return light.y < 0 && s.flakes.empty() && s.truck >= -50 &&
           s.settle(150, 120, 161, cfg, 1.f, false, 0) && s.hasSettledSnow() &&
           checkBuddyInteractions() && checkBirdHabitat() && checkSeasonalRoster();
}
