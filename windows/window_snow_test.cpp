#include "scene.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

bool checkKoiHabitat() {
    const Pointer away{-1000, -1000, false};
    for (int fps : {15, 30}) {
        for (int w : {48, 480}) {
            Scene scene;
            scene.rng.seed(321);
            int h = w / 2, shelf = h - h / 10;
            scene.resize(w, h);
            scene.setTheme(fps == 15 ? ThemeId::Qingming : ThemeId::MidAutumn);
            scene.surfaces({{1, 0, w, shelf}}, {}, false, false, false);
            Settings cfg;
            cfg.counts = {0, 0, 0, 3, 0, 0};
            cfg.flakes = cfg.balls = cfg.trees = cfg.lights = cfg.santa = cfg.plow = 0;
            auto step = [&](Pointer p) { scene.update(1.f / fps, cfg, p); };
            step(away);
            const auto pond = scene.koiPond();
            if (pond.top + pond.height != shelf || scene.bodies.size() != 3)
                return false;
            auto contained = [&](const Scene::Body& b) {
                return !b.grounded && b.motion.air == 0 && b.motion.chute == 0 && b.motion.swim > 0 &&
                       b.x - 20 * pond.scale >= pond.left && b.x + 20 * pond.scale <= pond.left + pond.width &&
                       b.y - 25 * pond.scale >= pond.top && b.y <= shelf;
            };
            // Different lanes, headings and phases in the same water volume.
            const auto& first = scene.bodies.front();
            const auto& last = scene.bodies.back();
            if (first.y >= last.y || first.motion.phase == last.motion.phase || first.vx * scene.bodies[1].vx >= 0)
                return false;
            step({last.x, last.y - 12 * pond.scale, true});
            if (scene.held != 2)
                return false;
            for (Pointer p : {Pointer{-400, -400, true}, Pointer{800, 800, true}, Pointer{800, 800, false}}) {
                step(p);
                if (!std::all_of(scene.bodies.begin(), scene.bodies.end(), contained))
                    return false;
            }
            float releasedAt = last.x;
            for (int i = 0; i < fps; ++i)
                step(away);
            if (scene.held >= 0 || std::abs(last.x - releasedAt) < pond.scale ||
                !std::all_of(scene.bodies.begin(), scene.bodies.end(), contained))
                return false;
            Canvas overlay;
            if (!overlay.resize(w, h, 1))
                return false;
            scene.draw(overlay, cfg);
            if (!overlay.hasVisiblePixels())
                return false;
            cfg.counts[3] = 0;
            step(away);
            overlay.clear();
            scene.draw(overlay, cfg);
            if (!scene.bodies.empty() || overlay.hasVisiblePixels())
                return false;
            cfg.counts[3] = 1;
            step(away);
            const auto& koi = scene.bodies.front();
            step({koi.x, koi.y - 12 * scene.koiPond().scale, true});
            if (scene.held != 0)
                return false;
            scene.setTheme(ThemeId::Christmas);
            step(away);
            if (scene.held >= 0 || scene.bodies.size() != 1 || scene.bodies[0].motion.swim != 0)
                return false;
        }
    }
    return true;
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
            for (int i = 0; i < 2 * fps; ++i) {
                step({oldX + 18, 98, false});
                if (!b.grounded || std::abs(b.x - oldX - 18) > .1f || b.y != 116)
                    return false;
            }
            for (int i = 0; i < 6 * fps && b.grounded; ++i)
                step({b.x + 2, b.y - 16, false});
            if (b.grounded)
                return false;
            s.surfaces({}, {{id, 0, 0, 0, WindowState::minimized}}, true, false, false);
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
        firstWindow |= spot.ledge == 9;
        secondWindow |= spot.ledge == 10;
        for (size_t j = 0; j < i; ++j) {
            const auto& other = flock.bodies[j].bird;
            if (spot.ledge == other.ledge && std::abs(spot.targetX - other.targetX) < 42)
                return false;
        }
    }
    return firstWindow && secondWindow;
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
           checkBuddyInteractions() && checkBirdHabitat() && checkKoiHabitat();
}
