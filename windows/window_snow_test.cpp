#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

bool checkBuddyInteractions() {
    for (int fps : {15, 30}) {
        Scene s;
        s.rng.seed(529);
        s.resize(400, 260);
        s.setTheme(ThemeId::MinorSnow);
        s.surfaces({{1, 0, 400, 240}});
        Settings cfg;
        cfg.counts = {1, 0, 0, 1, 0, 0};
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
        // The rabbit's ears extend above the overlapping koi. Small tap jitter must not pick it up.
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
        cfg.counts[0] = 0; // Compaction must keep the grip on the fish, 8 DIP right and 11 DIP up.
        for (int i = 0; i < fps / 3; ++i) {
            grip.x += 160 * dt;
            grip.y -= 285 * dt;
            step(grip);
        }
        const auto& fish = s.bodies.front();
        if (s.held != 0 || !s.dragging || std::abs(fish.x - grip.x + 8) > .1f ||
            std::abs(fish.y - grip.y - 11) > .1f || fish.motion.held < .9f)
            return false;
        grip.down = false;
        step(grip);
        if (s.held >= 0 || fish.vx <= 45 || fish.vy >= -90 || fish.motion.throwTime >= 0)
            return false;
        bool deployed = false, landed = false;
        for (int i = 0; i < fps * 5; ++i) {
            step(away);
            deployed |= fish.motion.chute > .6f;
            landed |= fish.grounded && fish.motion.landing > .3f;
        }
        if (!deployed || !landed || !fish.grounded || fish.motion.chute > .01f)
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
           s.settle(150, 120, 161, cfg, 1.f, false, 0) && s.hasSettledSnow() && checkBuddyInteractions();
}
