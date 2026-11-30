#pragma once
#include <windows.h>
#include <memory>
#include <vector>

struct VideoWindow {
    HWND handle;
    DWORD pid;
    RECT frame;
};

class VideoAvoidance {
public:
    VideoAvoidance();
    ~VideoAvoidance();
    // Stack is in front-to-back order, using physical desktop pixels.
    std::vector<RECT> update(const std::vector<VideoWindow>& stack, RECT screen, bool battery);
    void reset();

private:
    struct Worker;
    std::unique_ptr<Worker> worker;
};
bool checkVideoAvoidance();
