#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>

std::filesystem::path executablePath();
const std::filesystem::path& assetDir();
class Music {
public:
    void toggle(HWND owner);
    void next(HWND owner);
    void import(HWND owner);
    void finished(HWND owner, WPARAM status, LPARAM id);
    void stop();
    bool playing() const { return device != 0; }
    ~Music() { stop(); }

private:
    void play(HWND owner);
    void loadTracks();
    std::vector<std::filesystem::path> tracks;
    size_t current = 0;
    UINT device = 0;
};
HWND showCabin(HINSTANCE instance, RECT screen);
bool checkMedia();
