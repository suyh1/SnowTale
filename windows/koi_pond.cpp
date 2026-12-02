#include "scene.hpp"
#include <algorithm>
#include <cmath>

namespace {
constexpr float tau = 6.2831853f;
constexpr int koiKind = 3;

// Local coordinates are measured from the roots so both plants stay on the bed.
void waterGrass(BuddyBrush roots, float sway, uint32_t leaves, uint32_t light) {
    auto stem = roots.part(0, 0, sway);
    stem.fill({{-1.2f, 0}, {-4, -5}, {-6.2f, -10}, {-6.6f, -15},
               {-4.2f, -10.6f}, {-2.9f, -6.8f}, {0, -3.1f}}, leaves);
    stem.fill({{-1, 0}, {-.6f, -7.5f}, {1.9f, -14}, {5.2f, -18.4f},
               {3.9f, -13.2f}, {1.7f, -6.8f}, {1, -.5f}}, leaves);
    stem.fill({{.3f, -.4f}, {2.9f, -5.2f}, {6.8f, -8.1f}, {9, -12.1f},
               {8, -6.8f}, {4.6f, -3.6f}, {2, 0}}, light);
}
} // namespace

Scene::Pond Scene::koiPond() const {
    int count = int(std::count_if(bodies.begin(), bodies.end(), [](const Body& b) { return b.kind == koiKind; }));
    int extra = std::clamp(count, 1, 3) - 1;
    float w = std::min(float(width), 202.f + extra * 42.f);
    float center = std::clamp(width * .68f, w * .5f, width - w * .5f);
    float bed = float(height);
    for (const auto& ledge : perches) {
        if (ledge.id == 1 && ledge.left <= center && center < ledge.right && ledge.y >= height * .5f) {
            bed = float(ledge.y);
            break;
        }
    }
    float h = std::min(bed, 64.f + extra * 8.f);
    // Shrink the cast only when there is too little room for its full silhouettes.
    float scale = std::min({1.f, w / 100.f, h / 58.f});
    return {center - .5f * w, bed - h, w, h, scale};
}

void Scene::stepKoi(Body& b, float dt, bool selected, bool carried, Pointer mouse) {
    auto pond = koiPond();
    float s = pond.scale;
    int slot = 0, count = 0;
    for (const auto& peer : bodies) {
        if (peer.kind != koiKind)
            continue;
        if (&peer == &b)
            slot = count;
        ++count;
    }
    float lane = (slot + .5f) / std::max(1, count);
    // b.y is the art's foot anchor. The koi's dorsal fin rises about 25 units
    // above that anchor and the long caudal fin sweeps about 22 units sideways.
    float left = pond.left + .105f * pond.width + 24.f * s;
    float right = pond.left + .895f * pond.width - 24.f * s;
    float shallow = pond.top + .16f * pond.height + 26.f * s;
    float deep = pond.top + .86f * pond.height - 4.f * s;
    auto& m = b.motion;
    if (m.swim <= 0) {
        b.x = left + (right - left) * (lane + .08f * std::sin(m.clock));
        b.y = shallow + (deep - shallow) * lane;
        b.pace = std::max(15.f, std::abs(b.pace)) * (slot % 2 ? -1.f : 1.f);
        b.vx = b.pace * s;
        b.vy = 0;
        m.facing = std::copysign(1.f, b.pace);
        b.wakeTravel = 0;
        b.wakeTime = -10;
    }
    b.x = std::clamp(b.x, left, right);
    b.y = std::clamp(b.y, shallow, deep);
    float oldX = b.x, oldY = b.y;
    b.climbing = 0;
    b.grounded = false;
    m.walk = m.climb = m.chute = m.air = m.held = m.landing = m.idleTime = 0;

    if (carried) {
        b.x = std::clamp(mouse.x + grabOffsetX, left, right);
        b.y = std::clamp(mouse.y + grabOffsetY, shallow, deep);
        b.vx = std::clamp((b.x - oldX) / dt, -75.f * s, 75.f * s);
        b.vy = std::clamp((b.y - oldY) / dt, -40.f * s, 40.f * s);
        m.throwTime = -1;
        b.greetStart = -10;
        m.greeting = 0;
    } else if (selected) {
        b.vx = b.vy = 0;
    } else {
        float ease = 1.f - std::exp(-3.4f * dt);
        if (b.x <= left + 5.f * s)
            b.pace = std::abs(b.pace);
        else if (b.x >= right - 5.f * s)
            b.pace = -std::abs(b.pace);
        float cruise = .96f + .14f * std::sin(m.clock * .83f);
        float vx = b.pace * s * cruise;
        float depth = lane + .20f * std::sin(m.clock * .73f + slot);
        float targetY = shallow + (deep - shallow) * std::clamp(depth, .05f, .95f);
        bool watching = m.attention > .18f && mouse.x >= 0 && mouse.x < width && mouse.y >= 0 && mouse.y <= height;
        if (watching && !mouse.down) {
            float interest = m.attention;
            // When several fish inspect the pointer, leave room for their neighbours.
            float spacing = std::min(21.f * s, (right - left) / std::max(1, count));
            float halfSchool = .5f * spacing * (count - 1);
            float aimX = std::clamp(mouse.x, left + halfSchool, right - halfSchool) - halfSchool + slot * spacing;
            float toward = std::clamp((aimX - b.x) * 1.8f, -28.f * s, 28.f * s);
            vx += (toward - vx) * interest;
            targetY += (std::clamp(mouse.y + 12.f * s, shallow, deep) - targetY) * interest;
        }
        b.vx += (vx - b.vx) * ease;
        b.vy += ((targetY - b.y) * 1.9f - b.vy) * ease;
        b.x = std::clamp(b.x + b.vx * dt, left, right);
        b.y = std::clamp(b.y + b.vy * dt, shallow, deep);
    }

    if (std::abs(b.vx) > 3.f * s && m.throwTime < 0)
        m.facing = std::copysign(1.f, b.vx);
    float travel = std::hypot(b.x - oldX, b.y - oldY) / s;
    float activity = std::clamp(.20f + travel / (dt * 33.f), .20f, 1.f);
    m.swim += (activity - m.swim) * (1.f - std::exp(-6.f * dt));
    m.phase = std::fmod(m.phase + dt * (2.4f + 4.2f * activity), tau);
    float pitch = std::clamp(b.vy / (12.f * s), -1.f, 1.f);
    m.swing += (pitch - m.swing) * (1.f - std::exp(-6.f * dt));
    b.wakeTravel += travel;
    if (b.wakeTravel >= 29.f && time - b.wakeTime > .64f) {
        // Keep the wake in pond coordinates when the taskbar changes position.
        b.wakeX = (b.x - m.facing * 16.f * s - pond.left) / pond.width;
        b.wakeY = (b.y - 12.f * s - pond.top) / pond.height;
        b.wakeTime = time;
        b.wakeTravel = 0;
    }
}

void Scene::drawPond(Canvas& c, bool foreground) const {
    auto pond = koiPond();
    float w = pond.width, h = pond.height, s = pond.scale;
    CanvasTransform water{{pond.left, pond.top}, {w, 0}, {0, h}};
    auto at = [&](float x, float y) { return water.map(x, y); };
    auto brushAt = [&](float x, float y) { return BuddyBrush{c, {at(x, y), {s, 0}, {0, s}}}; };
    const float sway = .055f * std::sin(time * 1.3f);
    auto shore = [](float depth, bool right) -> CanvasPoint {
        float d3 = depth * depth * depth;
        float inset = .006f + .018f * depth + .161f * d3 + .027f * d3 * d3;
        return {right ? 1.f - inset : inset, .14f + .79f * depth};
    };
    if (!foreground) {
        // A shallow inlet in cross-section: the water table, the submerged bank,
        // and the silt line all belong to the desktop, independently of the fish.
        c.contour(water, {{.005f,.117f},{.009f,.097f},{.019f,.079f},{.038f,.063f},{.068f,.050f},
                          {.12f,.035f},{.23f,.020f},{.39f,.025f},{.48f,.014f},{.58f,.010f},
                          {.75f,.023f},{.87f,.037f},{.938f,.052f},{.974f,.072f},{.989f,.093f},{.995f,.117f},
                          shore(0,true),shore(.25f,true),shore(.50f,true),shore(.68f,true),shore(.82f,true),
                          shore(.92f,true),shore(1,true),{.754f,.951f},{.71f,.968f},{.64f,.983f},
                          {.59f,.988f},{.49f,.981f},{.42f,.977f},{.34f,.985f},{.28f,.976f},{.24f,.955f},
                          shore(1,false),shore(.92f,false),shore(.82f,false),shore(.68f,false),
                          shore(.50f,false),shore(.25f,false),shore(0,false)}, 0x9959aaa6);
        // Over the continuous base wash each depth receives a progressively bluer tint.
        constexpr int depthSteps = 20;
        for (int i = 0; i < depthSteps; ++i) {
            float a = float(i) / depthSteps, b = float(i + 1) / depthSteps;
            uint32_t tint = (uint32_t(81.f * (a + b) * .5f) << 24) | 0x326e78;
            c.contour(water, {shore(a,false),shore(a,true),shore(b,true),shore(b,false)}, tint);
        }
        c.contour(water, {{.010f,.115f},{.021f,.089f},{.045f,.071f},{.10f,.050f},{.21f,.032f},
                          {.40f,.041f},{.55f,.024f},{.74f,.037f},{.89f,.052f},{.962f,.077f},
                          {.987f,.107f},{.989f,.122f},{.978f,.133f},{.94f,.145f},{.85f,.151f},
                          {.76f,.149f},{.64f,.135f},{.56f,.138f},{.46f,.157f},{.36f,.160f},
                          {.27f,.152f},{.16f,.163f},{.083f,.155f},{.037f,.142f},{.017f,.131f}}, 0xa894d7c7);
        auto grass = brushAt(.117f, .773f);
        waterGrass(grass, -.23f + sway, 0xba3b7b70, 0xc17dad91);
        auto glint = brushAt(.13f, .081f);
        glint.curve({0,0}, {6,-1}, {14,.1f}, 1.f, 0xccd5edda);
        float drift = std::sin(time * .85f);
        auto reflection = brushAt(.72f + .006f * drift, .091f);
        reflection.curve({-11,0}, {-6,-1.3f}, {-.8f,-.5f}, .95f, 0xc6ddf3e2);
        reflection.curve({1,-.3f}, {5,.9f + .4f * drift}, {9,.3f}, .8f, 0x91d4ede1);
        return;
    }

    for (const auto& b : bodies) {
        float age = time - b.wakeTime;
        if (b.kind != koiKind || age >= 1.25f || age < 0)
            continue;
        auto trail = brushAt(b.wakeX, b.wakeY);
        uint32_t alpha = uint32_t(155.f * (1.f - age / 1.25f)) << 24;
        trail.oval(0, -4.5f * age, 1.f + .6f * age, 1.2f + .6f * age, alpha | 0xade3d6);
        trail.dot(-2.9f, 1.8f - 3.8f * age, .7f, alpha | 0xe5f6df);
        auto surface = brushAt(b.wakeX, .132f);
        float radius = 2.f + 7.5f * age;
        surface.curve({-radius,0}, {0,2.f + age}, {radius,0}, .8f, alpha | 0xe5f4de);
    }
    c.contour(water, {shore(.78f,false),{.136f,.819f},{.185f,.866f},{.25f,.904f},{.32f,.915f},
                      {.40f,.907f},{.48f,.912f},{.56f,.929f},{.64f,.925f},{.72f,.905f},{.79f,.873f},
                      {.84f,.838f},shore(.78f,true),shore(.86f,true),shore(.94f,true),shore(1,true),
                      {.754f,.951f},{.71f,.968f},{.64f,.983f},{.59f,.988f},{.49f,.981f},
                      {.42f,.977f},{.34f,.985f},{.28f,.976f},{.24f,.955f},shore(1,false),
                      shore(.94f,false),shore(.86f,false)}, 0x8f536e67);
    auto bank = brushAt(.206f, .913f);
    bank.oval(0, -1.1f, 6.3f, 2.1f, 0xfb7b8271);
    bank.oval(-.8f, -1.9f, 4.3f, 1.1f, 0xffa6ad93);
    bank.oval(8.4f, -.5f, 2.8f, 1.5f, 0xe86f7e74);
    waterGrass(brushAt(.836f, .851f), .36f - sway, 0xe6447969, 0xda7ba383);
    auto lip = brushAt(.30f, .143f);
    lip.curve({0,0}, {7,1}, {14,-.15f}, .95f, 0xc6d7eddb);
}
