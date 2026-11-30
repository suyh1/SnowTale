#pragma once
#include "themes.hpp"
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>

std::filesystem::path executablePath();
const std::filesystem::path& dataDir();
class Music {
public:
    void setTheme(HWND owner, ThemeId theme);
    void toggle(HWND owner);
    void next(HWND owner);
    void import(HWND owner, HWND dialogOwner);
    void finished(HWND owner, WPARAM status, LPARAM id);
    void stop();
    bool playing() const { return device != 0; }
    ~Music() { stop(); }

private:
    void play(HWND owner);
    void loadTracks();
    std::vector<std::filesystem::path> tracks;
    size_t builtIn = 0;
    ThemeId theme = ThemeId::Christmas;
    size_t current = 0;
    UINT device = 0;
};
HWND showCabin(HINSTANCE instance, RECT screen, ThemeId theme);
void refreshCabin(HWND window, ThemeId theme);
HBITMAP themeThumbnail(HDC target, ThemeId theme);
bool checkMedia();
