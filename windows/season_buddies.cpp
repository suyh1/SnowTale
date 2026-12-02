#include "buddy_art.hpp"

namespace {
constexpr uint32_t ink = 0xff313841, paper = 0xfffff2d9, white = 0xfffff9e9;
constexpr uint32_t blueBlack = 0xff27394a, indigo = 0xff456676, jade = 0xff4b9187;
constexpr uint32_t vermilion = 0xffcf5843;

// A sliver of the underpainting remains visible on the lower contour.
void paintedOval(BuddyBrush b, float x, float y, float rx, float ry, uint32_t edge, uint32_t paint) {
    b.oval(x, y, rx, ry, edge);
    b.oval(x, y - .3f, rx - .8f, ry - .9f, paint);
}

void eye(BuddyBrush b, float x, float y, float size, const BuddyPose& p, uint32_t rim = ink) {
    float open = 1.f - p.blink;
    b.oval(x, y, size, .35f + size * open, rim);
    if (open > .45f)
        b.dot(x + size * .22f, y - size * .42f * open, size * .34f * open, white);
}

void rabbitEar(BuddyBrush b, uint32_t outside, uint32_t inside) {
    b.fill({{-2, 1}, {-3.6f, -6}, {-3.2f, -11.7f}, {-1.3f, -15}, {.7f, -15.8f},
            {2.6f, -14.2f}, {3.2f, -10}, {2.4f, -4}, {1.2f, .8f}}, outside);
    b.fill({{-1.6f, -2.8f}, {-2.2f, -8.2f}, {-1.4f, -12.8f}, {.2f, -14.3f},
            {1.7f, -12.1f}, {1.5f, -7.8f}, {.1f, -3}}, inside);
}

void rabbit(BuddyBrush b, const Theme& t, const BuddyPose& p) {
    constexpr uint32_t lavender = 0xff918796, shade = 0xffdfd7d5, rose = 0xffe69c9d;
    auto hips = b.part(-3, -9.7f, -.09f * p.step);
    paintedOval(hips, -10.7f, -2.7f + p.sway, 4, 3.5f, lavender, white);
    auto foot = b.part(-5, -2.8f - p.tuck * 2, .14f * p.step);
    paintedOval(foot, -1.6f - p.step * 2.8f, .3f, 6.1f, 2.5f, lavender, shade);
    paintedOval(b, 5 + p.step * 2, -2.5f - p.lift - 2 * p.tuck, 3.6f, 2.4f, lavender, paper);
    paintedOval(hips, 0, -1, 10.2f, 8, lavender, paper);
    hips.oval(-2, -1, 6.9f, 6.1f, white);
    hips.curve({-6, 1}, {-2, -3.8f}, {1.5f, .8f}, 1.1f, shade);
    auto chest = b.part(3, -13.2f);
    paintedOval(chest, 0, 0, 6.5f, 7.1f, lavender, paper);
    auto head = b.part(3.5f, -21.5f - .5f * p.breath, -.20f * p.look - .10f * p.cheer);
    const float backEar = -.49f + .12f * p.sway - .25f * p.tuck - .49f * p.fidget - .11f * p.beat;
    rabbitEar(head.part(-2.8f, -4.8f, backEar), lavender, shade);
    auto nearEar = head.part(1.4f, -5.4f, .13f + .18f * p.sway - .32f * p.tuck + .32f * p.fidget + .21f * p.beat);
    rabbitEar(nearEar, lavender, paper);
    nearEar.curve({-.4f, -4}, {-1.3f, -9}, {.5f, -12}, 1.4f, rose);
    paintedOval(head, 1, .4f, 8.7f, 7.4f, lavender, white);
    head.oval(6.6f, 2.5f, 4.4f, 3.4f, paper);
    head.oval(2, 2.7f, 2.4f, 1.35f, 0xffefc2b2);
    eye(head, 4.3f, -.7f, 1.42f, p);
    head.oval(10.1f, 1.8f, 1.3f, .95f, 0xffb77070);
    head.curve({9.8f, 3}, {9.5f, 4.8f}, {7.6f, 4.6f}, .7f, lavender);
    // The silk knot, ribbon, and front paw hinge separately under the chin.
    chest.part(2.8f, -1.9f, .18f * p.sway)
        .fill({{-2, 0}, {1.3f, 0}, {2.8f, 5.8f}, {.4f, 4.3f}, {-1, 6.1f}}, t.color);
    chest.line(-2.8f, -2.9f, 3, -.9f, 2.2f, t.ink);
    chest.dot(3.3f, -.9f, 1.6f, t.highlight);
    auto paw = chest.part(2, 2, -.25f - 1.28f * p.reach - .50f * p.tuck - .15f * p.step);
    paintedOval(paw, 0, 2.6f, 2.4f, 3.8f, lavender, white);
}

void birdFoot(BuddyBrush b, float step, const BuddyPose& p) {
    const float tucked = p.flight * (1 - p.alight);
    const float extension = (4 + step * 1.7f - 2 * p.tuck) * (1 - p.alight) + 5.45f * p.alight;
    const float ankle = extension * (1 - tucked) - 2.6f * tucked;
    const float heel = step * 1.6f * (1 - tucked) - 3.6f * tucked + 1.1f * p.alight;
    auto leg = b.part(0, -1.9f * tucked);
    leg.line(0, 0, heel, ankle, 1.15f, 0xff795c55);
    leg.line(heel - 1.4f, ankle + .35f, heel + 2.6f - 3 * tucked, ankle, 1.05f, 0xff966851);
}

BuddyBrush scaled(BuddyBrush part, float x, float y) {
    part.axes.xAxis.x *= x;
    part.axes.xAxis.y *= x;
    part.axes.yAxis.x *= y;
    part.axes.yAxis.y *= y;
    return part;
}

void flightFeathers(BuddyBrush shoulder, const Theme& t, const BuddyPose& p, bool magpie, bool farSide) {
    if (p.flight <= 0)
        return;
    // On the upstroke the wrist leads and folds. On the power stroke the hand opens into a fan.
    // The far wing is foreshortened and projects further forward than its near counterpart.
    const float span = p.flight * (farSide ? .80f : 1.f);
    const float stroke = p.wingbeat * (1 - .72f * p.alight) + .49f * p.alight;
    const float shoulderAngle = farSide
        ? 1.22f + stroke * (1.66f - .35f * stroke)
        : .70f + stroke * (1.50f - .23f * stroke);
    auto arm = scaled(shoulder.part(0, 0, shoulderAngle), span, span);
    const float breadth = magpie ? 1.15f : .82f;
    const float wristAngle = -.47f - .34f * stroke + .32f * p.alight;
    const auto hand = scaled(arm.part(-9.2f, -1.9f, wristAngle), 1, 1 + .37f * p.alight);
    const uint32_t edge = farSide ? indigo : blueBlack;
    if (magpie) {
        hand.fill({{1.8f, -1.6f}, {-3.5f, -2.2f}, {-11.3f, -2}, {-16.6f, -1.1f},
                   {-12.3f, .5f}, {-16.3f, 1.2f}, {-12, 2.9f}, {-14.6f, 3.8f},
                   {-9.7f, 4.8f}, {-11, 6.1f}, {-6.4f, 6}, {-3.5f, 5.5f}, {1.8f, 4.1f}}, edge);
        hand.fill({{.7f, -.7f}, {-4.2f, -.9f}, {-10.9f, .4f}, {-6.1f, 1.3f},
                   {-9.8f, 2.9f}, {-3.3f, 2.6f}, {.9f, 2.1f}}, farSide ? jade : indigo);
        hand.line(-4.9f, 3.8f, -9.1f, 4.9f, .72f, jade);
    } else {
        hand.fill({{2, -1.5f}, {-4.2f, -2}, {-11, -2.3f}, {-18, -2.7f}, {-14, .4f},
                   {-7.5f, 3.1f}, {-11, 3.1f}, {-5.9f, 5.2f}, {.2f, 5.1f}, {2, 3.5f}}, edge);
        hand.fill({{.5f, -.6f}, {-4, -1}, {-13.5f, -1.5f}, {-6.8f, .45f}, {-1.1f, 1.9f}}, farSide ? jade : indigo);
    }
    arm.fill({{2.3f, -.6f}, {-.4f, -2.9f}, {-4.5f, -4.1f}, {-8.7f, -4.3f}, {-11, -3.1f},
              {-9.9f, 1.5f}, {-7, 4.2f * breadth}, {-4.3f, 5.1f * breadth}, {-1, 4}, {1.5f, 2.4f}}, edge);
    arm.fill({{.6f, -.9f}, {-2.2f, -2.1f}, {-6.6f, -3.1f}, {-9, -2.6f}, {-8.4f, -.1f},
              {-5.8f, 1.8f}, {-2.7f, 2.6f}}, magpie ? (farSide ? 0xffc3ccc1 : white) : indigo);
    if (!farSide)
        arm.curve({-.5f, 2.6f}, {-3.6f, 3.8f}, {-7.1f, 1.4f}, .85f, t.color);
}

BuddyBrush foldedCoverts(BuddyBrush wing, float flight) {
    // The folded primaries retract underneath the shoulder coverts as the long flight feathers extend.
    return scaled(wing, 1 - .70f * flight, 1 - .22f * flight);
}

BuddyBrush flightBody(BuddyBrush body, float flight) {
    // When the bird stretches into flight its profile lengthens and the breast feathers lie flat.
    return scaled(body, 1 + .10f * flight, 1 - .18f * flight);
}

void swallow(BuddyBrush b, const Theme& t, const BuddyPose& p) {
    const float hop = p.lift * 1.5f;
    auto perch = b.part(0, -hop);
    birdFoot(perch.part(-1.5f, -5.7f), -p.step, p);
    birdFoot(perch.part(3.2f, -5.7f), p.step, p);
    auto body = perch.part(0, -12.5f, -.09f * p.look);
    auto tail = body.part(-5.3f, .2f, -.12f + .17f * p.sway + .10f * p.step + .12f * p.flight * p.wingbeat);
    tail.fill({{1, -2}, {-5, -2.8f}, {-16, -8}, {-12.6f, -3.4f}, {-6, .8f},
               {-14.2f, 5.8f}, {-16.8f, 8}, {-7.4f, 5}, {.8f, 1.8f}}, blueBlack);
    tail.line(-3, .3f, -12, 5.6f, 1, indigo);
    flightFeathers(body.part(3, -4.5f), t, p, false, true);
    auto farWing = foldedCoverts(body.part(1, -3.5f, .17f + .38f * p.reach + .3f * p.tuck), p.flight);
    farWing.fill({{1, 2}, {-5, 1}, {-12, -4}, {-16, -10}, {-8, -6}, {-2, -4}}, indigo);
    auto breast = flightBody(body, p.flight);
    paintedOval(breast, .8f, .1f, 9.4f, 7.4f, blueBlack, paper);
    breast.fill({{-8.6f, .8f}, {-7, -4}, {-2, -6.7f}, {4, -7}, {8, -4}, {6, -1.2f},
               {.4f, 1.8f}, {-5, 2.4f}}, blueBlack);
    // The head turns back over the shoulder; the beak dips into the raised coverts.
    auto head = body.part(5.9f - 2.3f * p.fidget + 2.4f * p.flight, -6.3f - p.fidget + 2.5f * p.flight,
                          -.28f * p.look - .13f * p.cheer - .55f * p.fidget + .14f * p.beat);
    paintedOval(head, 0, -.4f, 6.3f, 5.7f, blueBlack, indigo);
    auto face = head;
    face.axes.xAxis.x *= 1 - 1.94f * p.fidget;
    face.axes.xAxis.y *= 1 - 1.94f * p.fidget;
    face.fill({{-3.8f, -.3f}, {-.6f, -.3f}, {2.3f, -2.7f}, {5.8f, -2.5f},
               {5.7f, 1.8f}, {3.5f, 4.6f}, {-.5f, 5.5f}}, vermilion);
    face.fill({{4.9f, -.2f}, {10.3f, 1.2f}, {5.3f, 2.1f}}, 0xff99603d);
    eye(head, 2.f - 4.1f * p.fidget, -1.4f, 1.18f, p, blueBlack);
    // The curved leading edge stays attached as the pointed flight feathers sweep up.
    flightFeathers(body.part(1.1f, -3.7f), t, p, false, false);
    auto wing = foldedCoverts(body.part(1.1f, -3.7f, .21f + .13f * p.step + .86f * p.reach +
                                        .72f * p.tuck + .31f * p.fidget), p.flight);
    wing.fill({{2.4f, -.6f}, {.3f, -3.2f}, {-3.4f, -3.6f}, {-9, -3.2f}, {-17.4f, -6},
               {-14.1f, -2.4f}, {-8.7f, 2.2f}, {-3.8f, 4.5f}, {-.5f, 4}, {1.9f, 2.1f}}, blueBlack);
    wing.fill({{.8f, -1.7f}, {-3, -2.3f}, {-9, -2.2f}, {-14.2f, -4}, {-8.3f, -.2f},
               {-4, 1.5f}, {-1.4f, 1.8f}}, indigo);
    wing.curve({-1.5f, 1.9f}, {-5.3f, 1.7f}, {-9.5f, -.6f}, .9f, t.color);
}

void bamboo(BuddyBrush b, const Theme& t) {
    b.line(-1, 5.6f, 1, -8.2f, 1.2f, 0xff516b45);
    b.fill({{.6f, -5}, {-2.5f, -5.7f}, {-4.9f, -9.5f}, {-1.8f, -8.3f}}, 0xff64927b);
    b.fill({{.9f, -6.3f}, {2.2f, -9.2f}, {5.8f, -10.7f}, {4.5f, -8}, {2, -6.3f}}, jade);
    b.line(-.1f, .3f, 1, 0, .85f, t.highlight);
}

void panda(BuddyBrush b, const Theme& t, const BuddyPose& p) {
    constexpr uint32_t charcoal = 0xff364348, furShade = 0xffbfb9a6;
    auto body = b.part(0, -10.8f, .045f * p.step);
    paintedOval(body, -4, -.2f, 9.5f, 8.4f, charcoal, paper);
    body.oval(-7.1f, -2.6f, 4.8f, 3.6f, white);
    auto backFoot = b.part(-7.6f - 1.6f * p.step, -3.6f - p.lift - 2.4f * p.tuck, -.15f * p.step);
    paintedOval(backFoot, 0, 0, 5.1f, 3.2f, ink, charcoal);
    auto foot = b.part(1.8f + 2.3f * p.step, -3.4f - 2.3f * p.tuck, .13f * p.step);
    paintedOval(foot, 0, 0, 4.8f, 3.1f, ink, charcoal);
    foot.line(1.4f, .5f, 1.1f, 1.6f, .8f, 0xff788389);
    paintedOval(body, 1.3f, -3, 7.4f, 8.7f, blueBlack, charcoal);
    auto head = b.part(1.1f, -21.8f + .38f * p.breath + .7f * p.fidget + .4f * p.beat,
                       -.22f * p.look - .12f * p.cheer + .16f * p.fidget + .07f * p.beat);
    paintedOval(head, -6, -6.8f, 3.7f, 3.7f, ink, charcoal);
    paintedOval(head, 6.5f, -6.5f, 3.4f, 3.7f, ink, charcoal);
    paintedOval(head, 1, .4f, 10.1f, 8.3f, 0xff72776f, white);
    head.oval(5.2f, 4, 4.9f, 2.8f, paper);
    auto nearEye = head.part(0, .2f, .46f);
    nearEye.oval(0, 0, 2.9f, 3.7f, charcoal);
    auto farEye = head.part(7.1f, -.5f, -.32f);
    farEye.oval(0, 0, 1.8f, 2.6f, charcoal);
    eye(nearEye, .3f, -.6f, 1.35f, p);
    eye(farEye, .2f, -.3f, 1, p);
    head.oval(5.8f, 2.8f, 1.65f, 1.05f, charcoal);
    head.curve({5.7f, 3.8f}, {5.4f, 5.5f}, {3.5f, 4.8f}, .75f, furShade);
    const float shoulder = -.40f - .20f * p.step - 1.24f * p.reach - .19f * p.tuck - .81f * p.fidget;
    auto arm = body.part(4.8f, -1.6f, shoulder);
    const float stalk = .74f + .14f * p.sway - 1.04f * p.fidget + .14f * p.beat - .32f * p.cheer;
    auto grip = arm.part(1.9f, 5.1f, stalk - shoulder);
    bamboo(grip.part(0, 2.6f * p.fidget), t);
    paintedOval(arm, 0, 2.8f, 3.3f, 5.2f, blueBlack, charcoal);
    arm.line(.8f, 5.3f, 2.2f, 4.4f, .85f, 0xff819397);
}

void koi(BuddyBrush b, const Theme& t, const BuddyPose& p) {
    constexpr uint32_t rim = 0xff98584a, coral = 0xffe7855c, finPaper = 0xffffddac;
    const float kick = p.swim * p.stroke;
    const float trail = p.swim * p.strokeTrail;
    const float rest = 1 - p.swim;
    auto fish = b.part(0, -11.7f - rest * (1.3f * p.breath + 2.3f * p.fidget),
                       rest * (-.1f - .16f * p.look - .09f * p.cheer - .16f * p.fidget + .10f * p.beat));
    // Bend only the narrow rear of the trunk. The fan follows the earlier stroke of the peduncle.
    auto peduncle = fish.part(-4.5f, 0, .33f * kick);
    const float tailRest = .27f * p.step + .28f * p.sway + .23f * p.tuck + .29f * p.fidget - .37f * p.beat;
    auto tail = scaled(peduncle.part(-4.6f, 0, rest * tailRest + .69f * trail - .16f * kick),
                       1 - .18f * trail * trail, 1);
    tail.fill({{2, -1.8f}, {-2.5f, -2.9f}, {-5.7f, -6.3f}, {-11, -9}, {-10.3f, -5.7f},
               {-8, -.8f}, {-7.9f, 2.4f}, {-11.6f, 7.8f}, {-7.9f, 7.4f}, {-4.1f, 5.4f},
               {-.2f, 1.8f}, {2, 1.6f}}, rim);
    tail.fill({{.2f, -.6f}, {-5.3f, -3.7f}, {-9.4f, -7.1f}, {-8, -3.4f}, {-6.2f, .1f},
               {-7.1f, 3.7f}, {-9.2f, 6.3f}, {-5.3f, 4.6f}, {-1.5f, 1.1f}}, coral);
    tail.line(-2.3f, -.6f, -8.2f, -5.7f, .85f, finPaper);
    tail.line(-2.6f, .9f, -7.8f, 5.1f, .85f, finPaper);
    auto dorsal = fish.part(-2.5f, -4, .14f * trail).part(2.5f, 4);
    dorsal.fill({{-7, -3.7f}, {-8.3f, -8}, {-5.9f, -7.3f}, {-2.8f, -10.1f}, {-.8f, -8.2f},
               {3.3f, -8.8f}, {5.5f, -5.4f}}, rim);
    dorsal.fill({{-6.5f, -5.2f}, {-6.8f, -7}, {-4.7f, -6.4f}, {-3, -8.4f},
               {-.9f, -7}, {2.8f, -7.7f}, {4, -5.7f}}, coral);
    if (p.swim > 0) {
        auto farFin = fish.part(6, 3, -.65f + .52f * kick);
        farFin.fill({{.7f, -.8f}, {2.2f, 3.7f * p.swim}, {.4f, 7.4f * p.swim},
                     {-1, 7.9f * p.swim}, {-2.2f, 3.4f * p.swim}, {-1.8f, 0}}, coral);
    }
    const float bend = -2.f * kick;
    fish.fill({{-11.7f, .2f + bend}, {-8.8f, -3.2f + .65f * bend}, {-4.9f, -5.8f}, {1.1f, -7.5f},
               {7.6f, -7.1f}, {12, -4.6f}, {15.8f, -1}, {16.1f, 1.8f}, {13.2f, 3.7f},
               {7.2f, 6.6f}, {1.2f, 7}, {-4.3f, 5.5f}, {-8.8f, 2.9f + .65f * bend}}, rim);
    fish.fill({{-10.4f, .1f + .86f * bend}, {-8, -2.7f + .53f * bend}, {-4.2f, -5}, {1, -6.5f}, {7.5f, -6.1f},
               {11.6f, -3.9f}, {14.9f, -.6f}, {15.2f, 1.4f}, {12.7f, 3.1f}, {6.9f, 5.8f},
               {1.2f, 6}, {-4.1f, 4.7f}, {-8.1f, 2.3f + .55f * bend}}, paper);
    fish.fill({{-8.9f, -.8f + .66f * bend}, {-4, -4.9f}, {-.5f, -5.8f}, {1, -4.3f}, {-.2f, -2.5f},
               {-3.2f, -2.2f}, {-3.9f, .4f}, {-6.2f, 1.1f + .25f * bend}}, vermilion);
    fish.fill({{3, -5.9f}, {7.3f, -6.1f}, {11.6f, -3.9f}, {10.8f, -1.8f}, {8.3f, -.9f},
               {7.3f, 1.4f}, {4.1f, .5f}, {4.5f, -2.3f}, {2.3f, -3.9f}}, coral);
    for (int row = 0; row < 2; ++row) {
        for (int col = 0; col < 2; ++col) {
            float x = -5.f + 3.1f * col + 1.4f * row, y = .1f + 2.2f * row;
            fish.curve({x + .8f, y - 1.2f}, {x - 1.6f, y}, {x + .6f, y + 1.1f}, .65f, 0xffc6a78c);
        }
    }
    const float finRest = -.28f * p.step - .46f * p.reach - .28f * p.tuck - .61f * p.fidget + .29f * p.beat;
    auto fin = fish.part(5.1f, 3, rest * finRest + .15f * p.swim - .52f * trail);
    fin.fill({{1, -.8f}, {.3f, 2.7f}, {-2.9f, 6.7f}, {-7.1f, 7.2f}, {-6.2f, 4.6f}, {-2.6f, .7f}}, rim);
    fin.fill({{-.3f, .6f}, {-1.1f, 2.9f}, {-3.2f, 5.7f}, {-5.5f, 6}, {-4.3f, 4.2f}}, finPaper);
    fish.curve({8.2f, .5f}, {8.7f, 3.6f}, {6.9f, 4.4f}, .85f, coral);
    fish.dot(11.6f, -1.3f, 2.2f, t.highlight);
    eye(fish, 11.7f, -1.25f, 1.35f, p);
    fish.curve({15, 1.6f}, {17.4f + .5f * p.swim, 3.1f + trail}, {18 + 1.5f * p.swim, 1 + 1.9f * trail}, .8f, rim);
    if (p.swim > 0)
        fish.curve({13.9f, 2.8f}, {14, 3 + 2.6f * p.swim}, {14.4f - p.swim, 3 + 3.2f * p.swim + trail}, .7f, rim);
}

void tabby(BuddyBrush b, const Theme& t, const BuddyPose& p) {
    constexpr uint32_t seal = 0xff634a42, russet = 0xffbc7f59, ginger = 0xffdfa373;
    auto tail = b.part(-8.1f, -10, -.11f + .24f * p.sway + .14f * p.cheer);
    tail.curve({0, 1.4f}, {-9, -1.3f}, {-7, -11.4f}, 5.6f, seal);
    tail.curve({0, 1.2f}, {-8.5f, -1.4f}, {-7, -11.2f}, 3.8f, ginger);
    tail.line(-6.8f, -5.5f, -7.1f, -7.1f, 3.8f, seal);
    tail.line(-7.2f, -10.6f, -6.8f, -12.4f, 3.9f, seal);
    auto body = b.part(-1, -10.7f, -.055f * p.step);
    paintedOval(body, -2, .3f, 9.3f, 7.8f, seal, russet);
    body.oval(-2.8f, -1.1f, 7.5f, 5.9f, ginger);
    body.fill({{-9, -4.4f}, {-7, -6.1f}, {-5.1f, -5.6f}, {-5.6f, -2.1f}, {-6.7f, -.4f}}, seal);
    body.fill({{-4.8f, -6.2f}, {-2.2f, -6.7f}, {-2.1f, -4.4f}, {-3.2f, -2.5f}}, seal);
    auto rearFoot = b.part(-5.6f - p.step * 2, -4.7f - p.tuck * 2.4f, -.24f * p.step);
    paintedOval(rearFoot, -.3f, 1.3f, 3.9f, 2.9f, seal, ginger);
    auto head = b.part(4.5f, -20.2f + .38f * p.breath, -.24f * p.look - .10f * p.cheer + .23f * p.fidget);
    head.fill({{-7.5f, -.5f}, {-8.3f, -11.7f}, {-6.9f, -12.1f}, {-1, -7.2f},
               {3.2f, -7.4f}, {8, -12.7f}, {9.1f, -12.4f}, {8.6f, -.4f}}, seal);
    head.fill({{-6.9f, -9.4f}, {-2.8f, -5.9f}, {-6.4f, -4}}, 0xffe7ae94);
    head.fill({{4.8f, -6}, {7.9f, -10.2f}, {7.5f, -4.2f}}, 0xffe7ae94);
    paintedOval(head, .3f, -.3f, 8.6f, 7.6f, seal, ginger);
    head.fill({{-4.2f, -6.3f}, {-2.3f, -7}, {-.5f, -3.3f}}, seal);
    head.fill({{-.7f, -6.9f}, {1.7f, -7.1f}, {1.3f, -3}}, seal);
    head.fill({{3, -6.8f}, {5.2f, -6}, {2.6f, -3.5f}}, seal);
    head.fill({{-7.6f, .1f}, {-3.8f, 1.5f}, {-7.3f, 2.2f}}, seal);
    head.oval(3.3f, 3, 4.6f, 2.9f, paper);
    eye(head, .1f, -.8f, 1.3f, p, 0xff394c43);
    eye(head, 6.1f, -1.1f, 1, p, 0xff394c43);
    head.fill({{2.7f, 1.5f}, {5.3f, 1.5f}, {4.2f, 3.1f}}, seal);
    head.line(-3, 3.5f, -8.8f, 3, .72f, seal);
    head.line(-2.8f, 4.6f, -7.9f, 5.7f, .7f, seal);
    auto collar = b.part(3.8f, -13.2f);
    collar.curve({-4, -.4f}, {0, 1.9f}, {5.5f, .1f}, 1.9f, t.ink);
    paintedOval(collar, 2.7f + .5f * p.sway, 2.6f, 1.8f, 1.8f, seal, t.highlight);
    // Lift from the shoulder, then fold the wrist so the paw brushes the outside of the cheek.
    auto shoulder = b.part(5.5f, -11.3f, -.38f * p.step - 1.32f * p.reach - .42f * p.tuck - 2.18f * p.fidget);
    shoulder.oval(0, 3.9f, 2.6f, 5.7f, seal);
    shoulder.oval(0, 3.7f, 1.85f, 5, ginger);
    auto paw = shoulder.part(.3f, 6.5f, -.33f * p.fidget + .22f * p.beat);
    paintedOval(paw, .4f, 1.9f, 3.2f, 2.4f, seal, paper);
}

void magpie(BuddyBrush b, const Theme& t, const BuddyPose& p) {
    auto body = b.part(0, -12.3f - .7f * p.lift);
    birdFoot(body.part(-2.4f, 7), -p.step, p);
    birdFoot(body.part(2, 7), p.step, p);
    auto tail = body.part(-5.6f, 2.4f, .24f + .18f * p.sway + .10f * p.step + .17f * p.fidget - .24f * p.flight);
    auto plume = tail.part(-.4f, 0, .39f * p.fidget + .08f * p.beat);
    plume.fill({{1.2f, -1.2f}, {-14.6f, -3.2f}, {-17.6f, -3.1f}, {-16.6f, -1.4f}, {-5, .9f}, {.7f, 1}}, indigo);
    tail.fill({{1, -2.6f}, {-8, -3}, {-17.3f, -4.2f}, {-18.4f, -3.2f}, {-17.2f, -1.3f},
               {-9.1f, .9f}, {-15.7f, .5f}, {-14.7f, 2.6f}, {-4.8f, 3.5f}, {1, 1.7f}}, blueBlack);
    tail.fill({{-2, -.8f}, {-14.7f, -2.8f}, {-11.2f, -.9f}, {-3, 1}}, jade);
    flightFeathers(body.part(3.6f, -5), t, p, true, true);
    auto breast = flightBody(body, p.flight);
    paintedOval(breast, .3f, .2f, 9.1f, 8.4f, blueBlack, paper);
    breast.fill({{-7.9f, -2}, {-5.5f, -6.5f}, {.5f, -8}, {6.5f, -6}, {8.4f, -3.5f},
               {5, 1}, {.8f, 1.1f}, {-3.3f, -.2f}}, blueBlack);
    auto head = body.part(4.8f + 3.8f * p.flight, -8.4f + 3.2f * p.flight,
                          -.24f * p.look - .16f * p.cheer - .38f * p.fidget + .15f * p.beat);
    paintedOval(head, .8f, -.1f, 7, 6.8f, blueBlack, 0xff40535b);
    head.fill({{-4.5f, -.2f}, {3, -2.2f}, {7.1f, -.6f}, {7.1f, 2}, {4, 5.1f},
               {2.8f, 7.7f}, {1.5f, 6.5f}, {-.5f, 8.3f}, {-3.2f, 5.6f}}, blueBlack);
    head.fill({{6, -.6f}, {12.1f, .9f}, {8.2f, 2.4f}, {6.1f, 2.5f}}, ink);
    head.line(7, -.4f, 10.2f, .45f, .7f, 0xff89979a);
    head.oval(3.5f, -1.8f, 1.65f, 1.7f, indigo);
    eye(head, 3.6f, -1.7f, 1.3f, p);
    flightFeathers(body.part(.6f, -4.4f), t, p, true, false);
    auto wing = foldedCoverts(body.part(.6f, -4.4f, -.17f + .12f * p.step + 1.08f * p.reach + .69f * p.tuck), p.flight);
    wing.fill({{2.4f, .3f}, {.9f, -2.7f}, {-2.4f, -3}, {-6.8f, -.2f}, {-10.5f, 3.9f},
               {-15.6f, 7.5f}, {-12, 7.6f}, {-13, 9.2f}, {-8.8f, 8.6f}, {-3, 6.8f}, {.8f, 4.2f}}, blueBlack);
    wing.fill({{.9f, -.9f}, {-2.2f, -1.8f}, {-5.8f, .3f}, {-8.1f, 2.8f}, {-5.4f, 4.3f}, {-1.8f, 3.7f}}, white);
    wing.fill({{-5.4f, 4.7f}, {-8.1f, 3.3f}, {-12.7f, 6.5f}, {-9.2f, 6.3f}, {-11.3f, 7.9f}, {-7.4f, 6.5f}}, jade);
    wing.line(-7, 4.7f, -10, 6.5f, .85f, t.highlight);
}
} // namespace

void drawSeasonCharacter(BuddyBrush b, const Theme& theme, int kind, const BuddyPose& p) {
    switch (kind) {
    case 0: rabbit(b, theme, p); break;
    case 1: swallow(b, theme, p); break;
    case 2: panda(b, theme, p); break;
    case 3: koi(b, theme, p); break;
    case 4: tabby(b, theme, p); break;
    case 5: magpie(b, theme, p); break;
    }
}
