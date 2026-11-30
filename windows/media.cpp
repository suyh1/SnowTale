#include "media.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <memory>

namespace fs = std::filesystem;
namespace {
constexpr const wchar_t* songs[] = {L"We Wish You.mp3", L"Jingle Bells.mp3", L"Deck the Halls B.mp3",
                                    L"Silent Night.mp3", L"Dance Of The Sugar Plum Fairies.mp3"};
class Cabin {
public:
    bool open() {
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
            return false;
        photo = std::make_unique<Gdiplus::Image>((assetDir() / L"screensaver_bg.jpg").c_str());
        return photo->GetLastStatus() == Gdiplus::Ok && photo->GetWidth() > 0 && photo->GetHeight() > 0;
    }
    void paint(HDC dc, RECT r) {
        Gdiplus::Graphics graphics(dc);
        float width = float(r.right - r.left), height = float(r.bottom - r.top);
        float zoom = std::max(width / photo->GetWidth(), height / photo->GetHeight());
        float w = photo->GetWidth() * zoom, h = photo->GetHeight() * zoom;
        graphics.DrawImage(photo.get(), (width - w) / 2, (height - h) / 2, w, h);
    }
    ~Cabin() {
        photo.reset();
        if (token)
            Gdiplus::GdiplusShutdown(token);
    }

private:
    ULONG_PTR token = 0;
    std::unique_ptr<Gdiplus::Image> photo;
};
LRESULT CALLBACK cabinProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto* cabin = reinterpret_cast<Cabin*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* args = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(args->lpCreateParams));
    } else if (msg == WM_PAINT && cabin) {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(w, &ps);
        RECT r{};
        GetClientRect(w, &r);
        cabin->paint(dc, r);
        EndPaint(w, &ps);
        return 0;
    } else if (msg == WM_NCDESTROY) {
        delete cabin;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
} // namespace
fs::path executablePath() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path;
}
const fs::path& assetDir() {
    static const fs::path dir = executablePath().parent_path() / L"assets";
    return dir;
}
void Music::loadTracks() {
    if (tracks.empty())
        for (auto song : songs)
            tracks.push_back(assetDir() / L"music" / song);
}
void Music::stop() {
    if (device)
        mciSendCommandW(device, MCI_CLOSE, MCI_WAIT, 0);
    device = 0;
}
void Music::play(HWND owner) {
    stop();
    loadTracks();
    MCI_OPEN_PARMSW open{};
    open.lpstrElementName = tracks[current].c_str();
    auto err = mciSendCommandW(0, MCI_OPEN, MCI_WAIT | MCI_OPEN_ELEMENT, reinterpret_cast<DWORD_PTR>(&open));
    if (!err) {
        device = open.wDeviceID;
        MCI_PLAY_PARMS playArgs{};
        playArgs.dwCallback = reinterpret_cast<DWORD_PTR>(owner);
        err = mciSendCommandW(device, MCI_PLAY, MCI_NOTIFY, reinterpret_cast<DWORD_PTR>(&playArgs));
    }
    if (err) {
        stop();
        wchar_t description[256]{};
        mciGetErrorStringW(err, description, 256);
        MessageBoxW(owner, (tracks[current].filename().wstring() + L"\n" + description).c_str(),
                    L"SnowTale · 音乐", MB_OK | MB_ICONINFORMATION);
    }
}
void Music::toggle(HWND owner) {
    if (playing())
        stop();
    else
        play(owner);
}
void Music::next(HWND owner) {
    loadTracks();
    current = (current + 1) % tracks.size();
    play(owner);
}
void Music::finished(HWND owner, WPARAM status, LPARAM id) {
    if (status == MCI_NOTIFY_SUCCESSFUL && device && device == UINT(id))
        next(owner);
}
void Music::import(HWND owner) {
    std::array<wchar_t, 32768> path{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = L"音乐 (*.mp3;*.wav)\0*.mp3;*.wav\0\0";
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = DWORD(path.size());
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (GetOpenFileNameW(&dialog)) {
        loadTracks();
        tracks.emplace_back(path.data());
        current = tracks.size() - 1;
        play(owner);
    }
}
HWND showCabin(HINSTANCE instance, RECT r) {
    auto cabin = std::make_unique<Cabin>();
    if (!cabin->open())
        return nullptr;
    WNDCLASSW wc{};
    wc.lpfnWndProc = cabinProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"SnowTale.Win64.Cabin";
    RegisterClassW(&wc);
    HWND window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName,
                                  L"SnowTale", WS_POPUP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                                  nullptr, nullptr, instance, cabin.get());
    if (window) {
        cabin.release();
        ShowWindow(window, SW_SHOWNOACTIVATE);
        UpdateWindow(window);
    }
    return window;
}
bool checkMedia() {
    for (auto song : songs) {
        std::error_code error;
        if (!fs::is_regular_file(assetDir() / L"music" / song, error))
            return false;
    }
    Cabin cabin;
    return cabin.open();
}
