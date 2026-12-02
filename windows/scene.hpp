#pragma once
#include "buddy_art.hpp"
#include "canvas.hpp"
#include "settings.hpp"
#include <array>
#include <random>
#include <unordered_map>
#include <vector>

struct Ledge {
    uintptr_t id;
    int left, right, y;
};
enum class WindowState { normal, minimized, maximized };
struct WindowTop {
    uintptr_t id;
    int left, right, y; // full frame in scene coordinates, before occlusion
    WindowState state;
};
bool checkWindowSnow();
struct Pointer {
    float x, y;
    bool down;
};
class Scene {
public:
    void setTheme(ThemeId next);
    ThemeId theme() const { return activeTheme; }
    void resize(int w, int h);
    void surfaces(const std::vector<Ledge>& edges, const std::vector<WindowTop>& windows = {},
                  bool animateChanges = true, bool windowSnow = true, bool taskbarSnow = true);
    void update(float dt, const Settings& cfg, Pointer mouse);
    void draw(Canvas& canvas, const Settings& cfg) const;
    void sweep();
    void fly();
    void snowman();
    void burst();
    bool hasSettledSnow() const;

private:
    friend bool checkWindowSnow();
    friend bool checkBuddyInteractions();
    friend bool checkBirdHabitat();
    friend bool checkKoiHabitat();
    static constexpr int column = 4;
    enum class DropState { falling, rolling, dripping, impact };
    struct Flake {
        float x, y, r, speed, phase;
        DropState state = DropState::falling;
        uintptr_t ledge = 0;
        float vx = 0, age = 0;
    };
    struct Bank {
        Ledge edge{};
        std::vector<float> depth;
    };
    enum class Motion { still, move, shake, minimize, maximize };
    struct Track {
        WindowTop top{};
        int dx = 0, dy = 0;
        float directionX = 0, directionY = 0, lastMove = -1, lastReversal = -1;
        Motion motion = Motion::still;
    };
    struct LooseSnow {
        float x, y, vx, vy, radius, age;
        uintptr_t source;
    };
    Track trackWindow(WindowTop top, bool animateChanges) const;
    void shed(Bank& bank, const Track& track);
    bool settle(float x, float from, float to, const Settings& cfg, float amount, bool fine, uintptr_t ignore);
    void updateLooseSnow(float dt, float wind, const Settings& cfg);
    void updateTransient(Flake& f, Landing landing, float dt, float gust, float fall);
    void updatePlow(float dt, const Settings& cfg);
    void finishSweep();
    struct BirdFlight {
        enum class Stage { ready, flying, perched };
        Stage stage = Stage::ready;
        uintptr_t ledge = 0;
        int spanWidth = 0;
        bool frameRelative = false;
        float localX = 0, targetX = 0, targetY = 0;
        float fromX = 0, fromY = 0, apexControl = 0, detour = 0;
        float impulseX = 0, impulseY = 0, elapsed = 0, duration = 0;
    };
    struct Body {
        float x, y, vx, vy, r;
        int kind; // -2 snowman, -1 snowball, 0..5 holiday companions
        bool grounded = false;
        uintptr_t climbing = 0;
        float climbBase = 0, climbTop = 0, actionAfter = 0;
        BuddyMotion motion{};
        float pace = 0, paceChangeAt = 0, hoverTime = 0, greetAfter = 0, greetStart = -10;
        bool resting = false;
        BirdFlight bird{};
        // A tail beat leaves a wake at a point in the pond as the fish swims on.
        float wakeX = 0, wakeY = 0, wakeTime = -10, wakeTravel = 0;
    };
    struct Gift {
        float x, y, speed;
        bool ornament = true;
    };
    struct Pond {
        float left, top, width, height, scale;
    };
    Pond koiPond() const;
    void stepKoi(Body& buddy, float dt, bool selected, bool carried, Pointer mouse);
    void drawPond(Canvas& canvas, bool foreground) const;
    struct Shot {
        float x, y, vx, vy;
        float launchDelay = 0; // Time before release within the first simulation frame.
    };
    float random(float low, float high);
    ThemeId activeTheme = ThemeId::Christmas;
    Flake flake(bool anywhere);
    float floorAt(float x, float from, float to) const;
    int stageAt(int x) const;
    void animateBodies(float dt, const Settings& cfg, Pointer mouse);
    void syncBuddies(const Settings& cfg);
    void removeExpiredBodies();
    void mergeBalls();
    void beginThrow(Body& buddy);
    void noticePointer(Body& buddy, float dt, Pointer mouse, bool visible);
    void carryBuddy(Body& buddy, float dt, Pointer mouse);
    void moveBuddy(Body& buddy, float dt, bool pause);
    void stepGroundBuddy(Body& buddy, float dt, bool selected, bool carried, Pointer mouse);
    void stepBuddy(Body& buddy, float dt, Pointer mouse, bool onScreen, bool selected);
    void stepBird(Body& bird, float dt, bool selected, bool carried);
    void launchBird(Body& bird);
    bool resolveBirdPerch(const BirdFlight& flight, float& x, float& y) const;
    float birdPerchHeight(const Ledge& edge, float x) const;
    bool climb(Body& buddy, float dt);
    void scatter(float x, float y, int count);
    int width = 1, height = 1, held = -1;
    float time = 0, sinceSweep = 0, sinceFlight = 0, truck = -100, sleigh = -200, lastGift = 0;
    Pointer previous{-1000, -1000, false};
    Pointer grabbed{};
    float grabOffsetX = 0, grabOffsetY = 0;
    bool dragging = false;
    std::array<int, 2> ornaments{};
    std::mt19937 rng{std::random_device{}()};
    std::vector<Flake> flakes;
    std::vector<Bank> banks;
    std::vector<Ledge> perches; // Exposed window and taskbar tops, including surfaces with no snow.
    std::unordered_map<uintptr_t, Track> windowTracks;
    std::vector<LooseSnow> loose;
    size_t looseLimit = 240;
    uintptr_t plowWindow = 0;
    float nextDepthCheck = 0;
    std::vector<Body> bodies;
    std::vector<Gift> gifts;
    std::vector<Shot> shots;
};
