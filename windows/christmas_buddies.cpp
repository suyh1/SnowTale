#include "buddy_art.hpp"
#include <algorithm>

namespace {
constexpr uint32_t ink = 0xff3c3338, cream = 0xffffefcc, icing = 0xfffff5df;
constexpr uint32_t cranberry = 0xffad3941, scarlet = 0xffe6614d, brass = 0xffffbe58;
constexpr uint32_t pine = 0xff295857, spruce = 0xff428371, mint = 0xff9cc8a5;

void eye(BuddyBrush b, float x, float y, float r, float blink) {
    b.oval(x, y, r, std::max(.46f, r * 1.18f * (1 - blink)), ink);
    if (r >= 1.2f && blink < .5f)
        b.dot(x + r * .23f, y - r * .37f, r * .31f, icing);
}

void dogLeg(BuddyBrush leg, uint32_t coat, uint32_t toes) {
    leg.fill(
        {{-2, -1}, {2, -1}, {2.1f, 3}, {1.1f, 5.3f}, {3.2f, 6.1f}, {3.4f, 7.2f}, {-1.7f, 7.2f}, {-2.2f, 6}},
        coat);
    leg.oval(.7f, 6.7f, 2.8f, 1.35f, toes);
}

// A little spaniel. The pennant on its collar and long ear trail different joints.
void puppy(BuddyBrush b, const BuddyPose &p) {
    constexpr uint32_t copper = 0xffad643a, honey = 0xffd9914d, ginger = 0xffeeb36d, cocoa = 0xff754636;
    auto tail = b.part(-9, -13, .19f * p.sway + .24f * p.cheer - .2f * p.tuck + .27f * p.beat);
    tail.curve({0, 1}, {-7, 0}, {-8, -8}, 4.2f, copper);
    tail.curve({-7, -4}, {-8, -7}, {-7.6f, -9}, 3.4f, cream);

    dogLeg(b.part(-6, -8, -.35f * p.step - .35f * p.tuck), copper, cocoa);
    dogLeg(b.part(4, -8, .35f * p.step + .5f * p.tuck), copper, cocoa);
    b.oval(-1.9f, -12, 11.7f, 7.9f, cocoa);
    b.oval(-1.6f, -12.7f, 11.4f, 7.5f, ginger);
    b.oval(-5.4f, -15.2f, 6.8f, 4.5f, honey);
    b.fill({{4, -19}, {10, -19}, {10, -10}, {8, -6.3f}, {6, -7.5f}, {5, -5}, {3, -9}}, cream);
    dogLeg(b.part(-8, -7.8f, .38f * p.step - .45f * p.tuck), honey, cream);
    dogLeg(b.part(5, -7.6f, -.38f * p.step - 1.23f * p.reach + .35f * p.tuck), ginger, cream);

    float sniff = .61f * p.fidget + .10f * p.beat;
    auto neck = b.part(7, -18 + 2.6f * p.fidget, -.13f * p.look - .08f * p.cheer + .055f * p.step + sniff);
    neck.fill({{-5, -1}, {3, -3}, {5, 0}, {0, 5}, {-3, 4}}, cranberry);
    neck.fill({{-5, -1}, {4, -3}, {4, -1}, {-1, 2}}, scarlet);
    neck.dot(.5f, 2.4f, 1.25f, brass);
    auto pennant = neck.part(-4, -.5f, .18f * p.sway);
    pennant.fill({{0, -1}, {-7, 2}, {-8, 6}, {-4, 4}, {-4, 6}, {1, 1}}, cranberry);

    auto head = neck.part(.5f, -7.2f);
    head.oval(0, 0, 9.1f, 8.8f, cocoa);
    head.oval(.1f, -.4f, 8.8f, 8.45f, ginger);
    head.fill({{1, -8.6f}, {4, -8}, {3.5f, -3.5f}, {5.4f, 1.8f}, {2, 3}, {.2f, .3f}}, cream);
    head.oval(6.1f, 2.5f, 6, 3.8f, cream);
    head.curve({6.8f, 3.1f}, {8, 5}, {10.4f, 3.4f}, .82f, cocoa);
    head.oval(10.6f, .7f, 2.1f, 1.4f, ink);
    eye(head, 1.2f, -2.2f, 1.35f, p.blink);
    eye(head, 7, -2.5f, 1, p.blink);
    auto ear = head.part(-5.2f, -5.4f, .2f * p.sway + .26f * p.tuck - .25f * p.cheer - .65f * sniff);
    ear.fill(
        {{1, -1.2f}, {3, 1.2f}, {1.2f, 7.5f}, {-1, 11}, {-4, 12}, {-6.2f, 9.4f}, {-5.7f, 5}, {-3.4f, .8f}},
        cocoa);
    ear.curve({-2.1f, 2}, {-5, 5}, {-4.3f, 8}, 1.25f, copper);
}

void penguinFoot(BuddyBrush foot, uint32_t color) {
    foot.fill({{-3, -2}, {.4f, -2.4f}, {4, -2}, {6, -.4f}, {5.6f, .5f}, {2.2f, 1}, {-2.5f, .6f}}, color);
}

void penguin(BuddyBrush b, const BuddyPose &p) {
    constexpr uint32_t navy = 0xff263747, slate = 0xff3b5565, mist = 0xffd1dbce, apricot = 0xffe79951;
    penguinFoot(b.part(-4, -1.5f - std::max(0.f, p.step) * 2.4f - p.tuck * 2, -.15f * p.step), apricot);
    penguinFoot(b.part(4, -1.4f - std::max(0.f, -p.step) * 2.4f - p.tuck * 2, .16f * p.step), brass);
    auto body = b.part(0, -3, .07f * p.step);
    body.fill({{-6, -12}, {-13, -6}, {-12, -3.5f}, {-5, -3}}, navy);
    body.oval(-.2f, -10.6f, 10.8f, 12.7f, navy);
    body.oval(2.3f, -9.4f, 7.7f, 10.2f, mist);
    body.oval(3.1f, -10.3f, 7.15f, 9.6f, icing);
    auto head = body.part(1, -22 + .8f * p.fidget, -.14f * p.look - .06f * p.cheer - .16f * p.fidget);
    head.oval(0, 0, 9.45f, 8.8f, navy);
    head.oval(3.4f, 1.2f, 6.25f, 5.7f, cream);
    head.fill({{7.6f, -.6f}, {13.2f, 1.1f}, {8.1f, 3.2f}}, apricot);
    head.fill({{7.8f, -.9f}, {13.2f, 1.1f}, {8, 1}}, brass);
    eye(head, 5.2f, -.9f, 1.3f, p.blink);
    head.curve({-8, -.6f}, {-9.2f, -10.8f}, {2, -9.3f}, 2.3f, pine);
    head.oval(-7.4f, -.5f, 3.55f, 4.55f, pine);
    head.oval(-7.9f, -.7f, 2.7f, 3.6f, spruce);
    head.line(-8.7f, -2.1f, -7.4f, .9f, 1, mint);

    auto scarf = body.part(-5, -15, .19f * p.sway);
    scarf.fill({{0, -1}, {-3, 0}, {-5, 4}, {-11, 6}, {-9, 8.9f}, {-6, 8.3f}, {-1, 5.8f}, {1, 2.1f}},
               cranberry);
    scarf.line(-8.4f, 5.9f, -7.2f, 7.9f, 1.45f, cream);
    body.curve({-6.4f, -16.1f}, {1, -13.3f}, {8.1f, -17.3f}, 3.8f, scarlet);
    body.line(1.1f, -16, 1.8f, -13.7f, 1.6f, cream);
    float adjustEarmuff = 2.90f * p.fidget + .11f * p.beat;
    auto wing = body.part(-4.8f, -14, -.35f * p.step - 1.48f * p.reach - .39f * p.tuck + adjustEarmuff);
    wing.fill({{-.8f, -1.6f},
               {2, -.5f},
               {3.2f, 3.6f},
               {1.8f, 9.5f},
               {-.6f, 12},
               {-2.5f, 11},
               {-3.1f, 6.5f},
               {-3, 2.1f}},
              navy);
    wing.curve({-1.5f, 1}, {-2.2f, 4}, {-1.7f, 6.5f}, 1.2f, slate);
}

void hoof(BuddyBrush leg, uint32_t hair, float bend) {
    leg.line(0, 0, -1.2f, 4.7f, 3.2f, hair);
    auto shin = leg.part(-1.2f, 4.7f, bend);
    shin.line(0, 0, .1f, 4.2f, 2.25f, hair);
    shin.fill({{-.95f, 3.5f}, {1.2f, 3.5f}, {3.3f, 5.6f}, {2.4f, 6.2f}, {-1.4f, 5.9f}}, ink);
}

void antler(BuddyBrush branch, uint32_t color) {
    branch.curve({0, 0}, {-.9f, -3.6f}, {-4.1f, -7.8f}, 1.9f, color);
    branch.curve({-1.5f, -3.7f}, {-4.5f, -4}, {-6.1f, -6.2f}, 1.4f, color);
    branch.line(-3.1f, -6.5f, -2.6f, -9.1f, 1.4f, color);
}

void reindeer(BuddyBrush b, const BuddyPose &p) {
    constexpr uint32_t chestnut = 0xff895236, fawn = 0xffbc7948, tan = 0xffdc9b59;
    auto tail = b.part(-10, -16, .22f * p.sway - .23f * p.cheer);
    tail.fill({{1, 2}, {-4, 0}, {-7, -5}, {-2, -4}, {2, -1}}, cream);
    tail.fill({{1, 2}, {-4, 0}, {-6.3f, -4}, {-2, -2}, {1, -1}}, fawn);
    hoof(b.part(-5.5f, -11.2f, -.47f * p.step + .3f * p.tuck), chestnut, .21f * p.step);
    hoof(b.part(5, -11.2f, .47f * p.step + .3f * p.tuck), chestnut, -.21f * p.step);
    b.oval(-2.2f, -15.2f, 10.7f, 6.65f, chestnut);
    b.oval(-2.3f, -16, 10.5f, 6.3f, fawn);
    b.fill({{1, -16}, {4.8f, -24}, {8.6f, -23}, {9.5f, -17.4f}, {7.8f, -12}, {4, -10.1f}, {2, -12}}, tan);
    hoof(b.part(-8.6f, -11.2f, .48f * p.step + .67f * p.tuck), fawn, -.25f * p.step);
    hoof(b.part(4, -11.2f, -.48f * p.step - .86f * p.reach + .32f * p.tuck), tan, .55f * p.reach);
    for (int i = 0; i < 3; ++i)
        b.oval(-9.f + i * 3, -17.8f - (i % 2) * 1.4f, .85f, .65f, cream);
    b.curve({4, -21.7f}, {6, -19}, {9.7f, -19.2f}, 2.5f, pine);
    b.dot(7.7f, -17.8f, 1.65f, brass);

    auto head =
        b.part(7.7f, -24.7f - p.fidget, -.14f * p.look + .07f * p.step - .07f * p.cheer - .24f * p.fidget);
    antler(head.part(2.2f, -4.4f, .38f), chestnut);
    antler(head.part(-1, -4.5f, -.12f), 0xff9b6e46);
    head.fill({{2, -3.2f}, {4.6f, -8.2f}, {7.2f, -9}, {6.8f, -5}, {4, -2.5f}}, fawn);
    head.oval(.4f, -.1f, 6.6f, 6.8f, tan);
    auto ear = head.part(-3, -2, .70f * p.fidget + .28f * p.beat);
    ear.fill({{-1, 2}, {-5, 1}, {-8, -3.7f}, {-3.5f, -3}, {0, -1}}, chestnut);
    ear.line(-5.5f, -2.2f, -2, -.1f, 1.3f, 0xffe3a887);
    head.oval(5.6f, 1.8f, 5.2f, 3.2f, cream);
    head.oval(9.8f, .7f, 2.4f, 1.8f, cranberry);
    head.dot(10.4f, .1f, .58f, 0xffffb18c);
    eye(head, 3.3f, -1.8f, 1.28f, p.blink);
}

void biscuitLimb(BuddyBrush limb, float length, uint32_t toast) {
    limb.line(0, 0, .6f, length, 6.4f, 0xff905237);
    limb.line(0, -.3f, .6f, length - .3f, 5.7f, toast);
    limb.curve({-2.1f, length - 2.3f}, {-.7f, length - .5f}, {2.8f, length - 2.4f}, 1.1f, icing);
}

void gingerbread(BuddyBrush feet, const BuddyPose &p) {
    constexpr uint32_t edge = 0xff905237, toast = 0xffd59554, crumb = 0xffe3a962;
    biscuitLimb(feet.part(-3.8f, -9, .23f + .37f * p.step + .43f * p.tuck), 6, toast);
    biscuitLimb(feet.part(4, -9, -.15f - .37f * p.step - .51f * p.tuck), 6, crumb);
    auto b = feet.part(0, -8, .38f * p.fidget).part(0, 8);
    biscuitLimb(b.part(4.6f, -16.8f, -.76f - .28f * p.step - 1.12f * p.reach - .35f * p.tuck), 6, toast);
    b.oval(0, -13.4f, 7.35f, 7.9f, edge);
    b.oval(0, -13.9f, 6.95f, 7.5f, crumb);
    auto head = b.part(.7f, -25.1f, -.14f * p.look + .07f * p.step - .14f * p.cheer);
    head.oval(0, 0, 9.1f, 8.2f, edge);
    head.oval(0, -.6f, 8.8f, 7.7f, crumb);
    head.curve({-6.3f, -4}, {-5, -7}, {-2.6f, -6.15f}, 1.1f, icing);
    head.oval(-4.5f, 1.9f, 1.6f, .95f, scarlet);
    head.oval(6.7f, 1, 1.1f, .7f, scarlet);
    eye(head, -2.6f, -1.8f, 1.25f, p.blink);
    eye(head, 4.8f, -2.3f, 1.18f, p.blink);
    head.curve({-1.8f, 1.9f}, {1.2f, 5.1f + p.cheer}, {4.5f, 1.5f}, 1.4f, icing);
    b.fill({{-5, -19.4f},
            {-.8f, -18.4f},
            {2.7f, -20.2f},
            {4.1f, -17.7f},
            {3.4f, -16},
            {.1f, -17.1f},
            {-4, -15.2f}},
           spruce);
    b.dot(-.1f, -17.7f, 1.5f, pine);
    b.dot(.2f, -13.3f, 1.75f, cranberry);
    b.dot(.55f, -13.85f, .5f, scarlet);
    b.dot(.4f, -8.9f, 1.6f, pine);
    b.dot(.7f, -9.3f, .48f, mint);
    auto arm = b.part(-4.8f, -17, .68f + .24f * p.step + 1.64f * p.reach + .5f * p.tuck - 1.95f * p.fidget);
    biscuitLimb(arm, 6.7f, crumb);
}

void polarBear(BuddyBrush b, const BuddyPose &p) {
    constexpr uint32_t rim = 0xff82999a, drift = 0xffcad8d2, blue = 0xff376677, sky = 0xff60929a;
    auto rear = b.part(-3.9f, -8, .24f * p.step - .25f * p.tuck);
    rear.oval(-1, 2.6f, 4.8f, 4.9f, rim);
    rear.oval(.1f, 5.7f, 4.8f, 2.2f, drift);
    auto fore = b.part(4.7f, -8, -.25f * p.step - .5f * p.tuck);
    fore.oval(0, 2.5f, 4.3f, 4.7f, drift);
    fore.oval(1.5f, 5.8f, 4.9f, 2.2f, icing);
    b.oval(-10.7f, -9.7f, 3.2f, 3.15f, drift);
    b.oval(-1.3f, -13.7f, 11.35f, 11.3f, rim);
    b.oval(-1.4f, -14.3f, 10.9f, 10.9f, drift);
    b.oval(.3f, -15, 9.55f, 10.3f, icing);
    auto farPaw = b.part(7.5f, -16.5f, -.15f * p.step + 2.65f * p.fidget - .24f * p.beat);
    farPaw.oval(0, 3.7f, 3.05f, 5.3f, drift);
    auto neck = b.part(.7f, -22, -.12f * p.look - .07f * p.cheer + .04f * p.step + .20f * p.fidget);
    neck.oval(.9f, -3, 9.65f, 8.1f, rim);
    neck.oval(6.5f, -9.6f, 2.65f, 2.8f, drift);
    neck.oval(1, -3.4f, 9.4f, 7.8f, icing);
    neck.dot(-4.4f, -9.1f, 3.35f, rim);
    neck.dot(-4.4f, -9.5f, 2.95f, cream);
    neck.dot(-4.3f, -9.4f, 1.58f, 0xffdcb9a3);
    neck.oval(7.9f, -1.3f, 5.3f, 3.55f, cream);
    neck.oval(10.9f, -2.45f, 2.35f, 1.45f, ink);
    neck.curve({9, -.6f}, {9.2f, 1.5f}, {6.6f, 1}, .85f, rim);
    eye(neck, 3.5f, -4.9f, 1.3f, p.blink);
    eye(neck, 8.8f, -5.3f, .85f, p.blink);
    auto muffler = neck.part(-6, 3, .12f * p.sway);
    muffler.fill({{-1, -1}, {4, -.4f}, {3, 5}, {-.6f, 10}, {-4, 9}, {-4.2f, 6.8f}}, blue);
    muffler.line(-3, 7.1f, .6f, 8.25f, 1.5f, scarlet);
    neck.curve({-6.3f, 1.9f}, {-.2f, 6.8f}, {8.1f, 2.3f}, 4, blue);
    neck.curve({-1.8f, 4}, {0, 4.7f}, {1.4f, 4.3f}, 1.4f, sky);
    float warmPaws = -1.86f * p.fidget - .27f * p.beat;
    auto paw = b.part(-4.8f, -16, -.23f * p.step - 1.5f * p.reach - .48f * p.tuck + warmPaws);
    paw.oval(0, 4.2f, 3.7f, 6.6f, drift);
    paw.oval(.3f, 4, 3.2f, 6.25f, icing);
    paw.line(.6f, 7.9f, .85f, 9.2f, .83f, rim);
    paw.line(2, 7.5f, 2.2f, 8.65f, .75f, rim);
}

void elfBoot(BuddyBrush leg, uint32_t shoe) {
    leg.line(0, 0, 0, 5.6f, 3, cream);
    leg.line(-1.15f, 2.55f, 1.2f, 2.05f, 1.4f, scarlet);
    leg.fill({{-2.1f, 4.6f},
              {1.4f, 4.2f},
              {2, 6.2f},
              {4.7f, 6.5f},
              {6.1f, 5.1f},
              {5.8f, 7.4f},
              {4, 8.3f},
              {-2.1f, 8}},
             shoe);
}

void elf(BuddyBrush b, const BuddyPose &p) {
    constexpr uint32_t russet = 0xff894c3a, skin = 0xfff0bc8f, peach = 0xffce8b70;
    elfBoot(b.part(-3.9f, -8.6f, .41f * p.step + .47f * p.tuck), russet);
    elfBoot(b.part(2.6f, -8.6f, -.41f * p.step - .42f * p.tuck), ink);
    auto farArm = b.part(3.8f, -17.7f, -.38f - .38f * p.step - 1.36f * p.reach - .35f * p.tuck);
    farArm.line(0, 0, .7f, 5, 3.7f, pine);
    farArm.oval(.9f, 6.4f, 2.1f, 2.65f, cranberry);
    b.fill({{-4.4f, -21},
            {3.5f, -21},
            {7.4f, -9.6f},
            {5.5f, -7.1f},
            {3, -8.2f},
            {.2f, -6.8f},
            {-3.8f, -8.2f},
            {-8.1f, -7.5f}},
           pine);
    b.fill({{-1, -20}, {3, -20.8f}, {6.1f, -10.1f}, {1.9f, -9}, {-.2f, -10.4f}}, spruce);
    b.line(-4.5f, -12.3f, 4.5f, -13.5f, 2.2f, russet);
    b.fill({{.3f, -14.1f}, {3, -14.4f}, {3.4f, -12.3f}, {.6f, -11.9f}}, brass);
    auto head = b.part(1.1f, -25.1f + 1.3f * p.fidget,
                       -.14f * p.look + .07f * p.step - .1f * p.cheer - .12f * p.fidget);
    head.oval(-.7f, .3f, 7.9f, 6.8f, russet);
    head.oval(1.5f, .4f, 6.8f, 6.6f, skin);
    head.fill({{-4.7f, -.9f}, {-11, -3.6f}, {-9.8f, -.4f}, {-7.8f, 2.3f}, {-4.2f, 3.3f}}, skin);
    head.line(-8.6f, -1.4f, -6, .6f, 1.2f, peach);
    head.oval(5.8f, 1.6f, 3.65f, 1.95f, peach);
    head.oval(7.8f, 1.15f, 2.05f, 1.6f, skin);
    eye(head, 3.8f, -1.05f, 1.28f, p.blink);
    head.curve({3.25f, 3.3f}, {4.1f, 4.5f}, {5.65f, 3.4f}, .8f, russet);
    head.fill({{-7, -2}, {-2.7f, -4.7f}, {.5f, -4.2f}, {-2, -.1f}, {-2.5f, -1.7f}, {-5.1f, .8f}}, russet);
    auto cap = head.part(-.3f, -4.1f, .06f * p.sway - .25f * p.fidget + .08f * p.beat);
    cap.fill({{-7, 2},
              {-9, -2},
              {-9.7f, -6.1f},
              {-14.8f, -6.6f},
              {-12, -9},
              {-6.6f, -10},
              {-.5f, -8.6f},
              {3.1f, -5},
              {6.3f, -.8f}},
             pine);
    cap.fill({{-12.6f, -7.5f}, {-7.2f, -8.8f}, {-3.7f, -7.8f}, {-2.4f, -4.2f}, {-6, -2.3f}, {-7.3f, -5.5f}},
             spruce);
    cap.curve({-7.3f, 1.6f}, {-.7f, -2.1f}, {6.6f, -.1f}, 3.05f, cranberry);
    cap.dot(-14.2f, -6.8f, 2.03f, brass);
    cap.dot(-14.6f, -7.35f, .63f, cream);
    b.fill({{-4.5f, -20.2f}, {.2f, -18.5f}, {4.6f, -20.4f}, {3.2f, -17.3f}, {1.1f, -17.8f}, {-.7f, -15.8f}},
           scarlet);
    float tipCap = 2.71f * p.fidget + .08f * p.beat;
    auto sleeve = b.part(-4.4f, -17.6f - .65f * p.fidget,
                         .15f + .42f * p.step - 1.72f * p.reach - .45f * p.tuck + tipCap);
    sleeve.line(0, 0, -.6f, 4.2f, 4.1f, spruce);
    sleeve.line(-2.3f, 4.25f, 1.1f, 4.55f, 1.55f, cream);
    sleeve.oval(-.25f, 6.3f, 2.4f, 2.7f, cranberry);
    sleeve.dot(1.75f, 5.9f, 1.15f, scarlet);
}
} // namespace

void drawChristmasCharacter(BuddyBrush b, int kind, const BuddyPose &p) {
    switch (kind) {
    case 0:
        puppy(b, p);
        break;
    case 1:
        penguin(b, p);
        break;
    case 2:
        reindeer(b, p);
        break;
    case 3:
        gingerbread(b, p);
        break;
    case 4:
        polarBear(b, p);
        break;
    case 5:
        elf(b, p);
        break;
    }
}
