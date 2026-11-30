#pragma once
#include "canvas.hpp"
#include <array>
#include <random>
#include <vector>

struct Settings {
    int flakes = 340, size = 100, wind = 0, depth = 24;
    int windowSnow = 1, taskbarSnow = 1, battery = 0, avoidFullscreen = 1;
    int balls = 1, lights = 1, palette = 0, trees = 1, pets = 1;
    int plow = 1, plowStyle = 0, plowSeconds = 180, plowSpeed = 100;
    int santa = 1, flightSeconds = 600, idleSeconds = 0;
    std::array<int, 6> counts{1, 1, 1, 1, 1, 1};
};
struct Ledge {
    uintptr_t id;
    int left, right, y;
};
struct Pointer {
    float x, y;
    bool down;
};
class Scene {
public:
    void resize(int w, int h);
    void surfaces(const std::vector<Ledge>& edges);
    void update(float dt, const Settings& cfg, Pointer mouse);
    void draw(Canvas& canvas, const Settings& cfg) const;
    void sweep();
    void fly();
    void snowman();
    void burst();
    bool hasSettledSnow() const;

private:
    struct Flake {
        float x, y, r, speed, phase;
    };
    struct Bank {
        Ledge edge{};
        std::vector<float> depth;
    };
    struct Body {
        float x, y, vx, vy, r;
        int kind; // -2 snowman, -1 snowball, 0..5 holiday companions
        bool grounded = false;
        uintptr_t climbing = 0;
        float climbBase = 0, actionAfter = 0, cannonUntil = 0;
    };
    struct Gift {
        float x, y, speed;
        bool ornament = true;
    };
    struct Shot {
        float x, y, vx, vy;
    };
    float random(float low, float high);
    Flake flake(bool anywhere);
    float floorAt(float x, float from, float to) const;
    int stageAt(int x) const;
    void animateBodies(float dt, const Settings& cfg, Pointer mouse);
    void syncBuddies(const Settings& cfg);
    void mergeBalls();
    void fire(Body& buddy);
    bool climb(Body& buddy, float dt);
    void scatter(float x, float y, int count);
    int width = 1, height = 1, held = -1;
    float time = 0, sinceSweep = 0, sinceFlight = 0, truck = -100, sleigh = -200, lastGift = 0;
    Pointer previous{-1000, -1000, false};
    Pointer grabbed{};
    std::array<int, 2> ornaments{};
    std::mt19937 rng{std::random_device{}()};
    std::vector<Flake> flakes;
    std::vector<Bank> banks;
    std::vector<Body> bodies;
    std::vector<Gift> gifts;
    std::vector<Shot> shots;
};
