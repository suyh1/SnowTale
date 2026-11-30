#include "media.hpp"
#include "season_art.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <memory>
#include <cmath>

namespace fs = std::filesystem;
namespace {
constexpr const wchar_t* songs[] = {L"We Wish You.mp3", L"Jingle Bells.mp3", L"Deck the Halls B.mp3",
                                    L"Silent Night.mp3", L"Dance Of The Sugar Plum Fairies.mp3"};
constexpr const wchar_t* seasonalSongs[] = {L"winter.mid", L"spring.mid", L"summer.mid", L"autumn.mid"};

Gdiplus::Color wash(uint32_t ink, uint32_t paper, float amount) {
    auto channel = [&](int shift) {
        return BYTE(((ink >> shift) & 255) * amount + ((paper >> shift) & 255) * (1 - amount));
    };
    return Gdiplus::Color(255, channel(16), channel(8), channel(0));
}
void landscape(HDC dc, RECT r, ThemeId id, bool thumbnail) {
    using namespace Gdiplus;
    float w = float(r.right), h = float(r.bottom);
    if (w < 1 || h < 1)
        return;
    const auto& t = themeInfo(id);
    bool night = id == ThemeId::MidAutumn || id == ThemeId::Qixi || id == ThemeId::LanternFestival ||
                 id == ThemeId::NewYearsEve;
    uint32_t paper = night ? 0xff263449 : 0xfff3eddc;
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        LinearGradientBrush sky(PointF(0, 0), PointF(0, h), wash(t.color, paper, night ? .025f : .25f),
                                wash(t.highlight, paper, night ? .23f : .12f));
        g.FillRectangle(&sky, 0.f, 0.f, w, h);
        SolidBrush sun(wash(t.highlight, night ? 0xfffff1cf : 0xffefac79, .52f));
        float radius = h * .073f;
        g.FillEllipse(&sun, w * .72f - radius, h * .33f - radius, radius * 2, radius * 2);
        if (night) {
            SolidBrush stars(Color(175, 246, 227, 188));
            for (int i = 1; i <= 32; ++i) {
                float x = ((i * 73) % 137) / 137.f * w, y = ((i * i * 19) % 103) / 103.f * h * .46f;
                float d = std::max(1.f, h * (i % 3 + 1) * .0008f);
                g.FillEllipse(&stars, x, y, d, d);
            }
        }
        // Overlapping washes blend into a quiet stretch of water at the foot of the peaks.
        for (int ridge = 0; ridge < 3; ++ridge) {
            std::array<PointF, 100> points{};
            for (int i = 0; i < 98; ++i) {
                float x = i / 97.f, phase = ridge * 2.3f + static_cast<int>(t.season) * .55f;
                float peaks = std::sin(x * 9 + phase) * .064f + std::sin(x * 23 + phase) * .022f +
                              std::sin(x * 49 + phase) * .009f;
                points[i] = PointF(x * w, h * (.51f + ridge * .088f + peaks));
            }
            points[98] = PointF(w, h);
            points[99] = PointF(0, h);
            SolidBrush hill(wash(t.ink, paper, .17f + ridge * .15f));
            g.FillPolygon(&hill, points.data(), int(points.size()));
        }
        float bank = h * .78f;
        LinearGradientBrush lake(PointF(0, bank), PointF(0, h), wash(t.ink, paper, .25f),
                                 wash(t.color, paper, .13f));
        g.FillRectangle(&lake, 0.f, bank, w, h - bank);
        Pen ripple(wash(t.highlight, paper, .50f), std::max(1.f, h * .0014f));
        for (int i = 0; i < 19; ++i) {
            float y = bank + h * (.009f + i * .009f), x = w * (.70f + .038f * std::sin(i * 2.4f));
            g.DrawLine(&ripple, x - i * w * .0015f, y, x + w * .012f + i * w * .002f, y);
        }
        SolidBrush shore(wash(t.ink, paper, .69f));
        g.FillEllipse(&shore, w * .23f, h * .825f, w * .16f, h * .009f);
        if (!thumbnail) {
            FontFamily kai(L"KaiTi");
            Font heading(kai.GetLastStatus() == Ok ? &kai : FontFamily::GenericSerif(), h * .062f,
                         FontStyleRegular, UnitPixel);
            SolidBrush letters(wash(night ? t.highlight : t.ink, paper, .92f));
            for (size_t i = 0; t.name[i]; ++i)
                g.DrawString(t.name + i, 1, &heading, PointF(w * .092f, h * (.16f + i * .069f)), &letters);
        }
    }
    Canvas emblem;
    int side = std::max(1, int(h * (thumbnail ? .41f : .145f)));
    if (emblem.resize(side, side, 1)) {
        drawMotif(emblem, t, t.motif, side * .5f, side * .50f, side * .42f);
        emblem.composite(dc, int(w * .31f) - side / 2, int(h * .832f) - side);
    }
}
class Cabin {
public:
    ThemeId theme = ThemeId::Christmas;
    bool open() {
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok)
            return false;
        return theme != ThemeId::Christmas || loadPhoto();
    }
    void paint(HDC dc, RECT r, bool thumbnail = false) {
        if (theme != ThemeId::Christmas) {
            landscape(dc, r, theme, thumbnail);
            return;
        }
        if (!photo && !loadPhoto())
            return;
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
    bool loadPhoto() {
        auto image = std::make_unique<Gdiplus::Image>((dataDir() / L"screensaver_bg.jpg").c_str());
        if (image->GetLastStatus() != Gdiplus::Ok || !image->GetWidth() || !image->GetHeight())
            return false;
        photo = std::move(image);
        return true;
    }
    ULONG_PTR token = 0;
    std::unique_ptr<Gdiplus::Image> photo;
};
LRESULT CALLBACK cabinProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto* cabin = reinterpret_cast<Cabin*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_PAINT && cabin) {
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
HBITMAP themeThumbnail(HDC target, ThemeId theme) {
    Cabin scene;
    scene.theme = theme;
    if (!scene.open())
        return nullptr;
    HDC dc = CreateCompatibleDC(target);
    if (!dc)
        return nullptr;
    HBITMAP bitmap = CreateCompatibleBitmap(target, 640, 320);
    if (bitmap) {
        auto previous = SelectObject(dc, bitmap);
        scene.paint(dc, {0, 0, 640, 320}, true);
        SelectObject(dc, previous);
    }
    DeleteDC(dc);
    return bitmap;
}

fs::path executablePath() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path;
}
const fs::path& dataDir() {
    static const fs::path dir = executablePath().parent_path() / L"data";
    return dir;
}
void Music::loadTracks() {
    if (builtIn)
        return;
    std::vector<fs::path> playlist;
    if (theme == ThemeId::Christmas) {
        for (auto song : songs)
            playlist.push_back(dataDir() / L"music" / song);
    } else {
        auto season = static_cast<size_t>(themeInfo(theme).season);
        for (size_t i = 0; i < std::size(seasonalSongs); ++i)
            playlist.push_back(dataDir() / L"music" /
                               seasonalSongs[(season + i) % std::size(seasonalSongs)]);
    }
    builtIn = playlist.size();
    tracks.insert(tracks.begin(), playlist.begin(), playlist.end());
}
void Music::setTheme(HWND owner, ThemeId next) {
    bool sameList = theme == next || (next != ThemeId::Christmas && theme != ThemeId::Christmas &&
                                      themeInfo(theme).season == themeInfo(next).season);
    theme = next;
    if (sameList || !builtIn)
        return;
    bool local = current >= builtIn;
    bool restart = playing() && !local;
    size_t index = local ? current - builtIn : 0;
    tracks.erase(tracks.begin(), tracks.begin() + builtIn);
    builtIn = 0;
    loadTracks();
    current = local ? builtIn + index : 0;
    if (restart)
        play(owner);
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
void Music::import(HWND owner, HWND dialogOwner) {
    std::array<wchar_t, 32768> path{};
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = dialogOwner ? dialogOwner : owner;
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
void refreshCabin(HWND window, ThemeId theme) {
    auto* cabin = reinterpret_cast<Cabin*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (cabin) {
        cabin->theme = theme;
        InvalidateRect(window, nullptr, FALSE);
    }
}
HWND showCabin(HINSTANCE instance, RECT r, ThemeId theme) {
    auto cabin = std::make_unique<Cabin>();
    cabin->theme = theme;
    if (!cabin->open())
        return nullptr;
    WNDCLASSW wc{};
    wc.lpfnWndProc = cabinProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"SnowTale.Win64.Cabin";
    RegisterClassW(&wc);
    HWND window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName,
                                  L"SnowTale", WS_POPUP, r.left, r.top, r.right - r.left, r.bottom - r.top,
                                  nullptr, nullptr, instance, nullptr);
    if (window) {
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cabin.release()));
        ShowWindow(window, SW_SHOWNOACTIVATE);
        UpdateWindow(window);
    }
    return window;
}
bool checkMedia() {
    for (auto song : seasonalSongs) {
        std::error_code error;
        if (!fs::is_regular_file(dataDir() / L"music" / song, error))
            return false;
    }
    for (auto song : songs) {
        std::error_code error;
        if (!fs::is_regular_file(dataDir() / L"music" / song, error))
            return false;
    }
    Cabin cabin;
    return cabin.open();
}
