#pragma once
#include "themes.hpp"
#include <array>

struct Settings {
    int theme = automaticTheme;
    int flakes = 340, size = 100, wind = 0, depth = 24;
    int windowSnow = 1, taskbarSnow = 1, battery = 0, avoidFullscreen = 1, avoidVideo = 1;
    int balls = 1, lights = 1, palette = 0, trees = 1, pets = 1;
    int plow = 1, plowStyle = 0, plowSeconds = 180, plowSpeed = 100;
    int santa = 1, flightSeconds = 600, idleSeconds = 0;
    int startupTouched = 0;
    std::array<int, 6> counts{1, 1, 1, 1, 1, 1};
};

bool loadSettings(Settings& settings);
bool saveSettings(const Settings& settings);
