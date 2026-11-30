#include "scene.hpp"
#include "media.hpp"
#include "video.hpp"
#include <dwmapi.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cwchar>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#if !defined(_M_X64) && !defined(__x86_64__)
#error SnowTale Windows requires an x86-64 target
#endif

namespace {
constexpr wchar_t windowClass[] = L"SnowTale.Win64.Desktop";
constexpr wchar_t mutexName[] = L"Local\\SnowTale.Win64.Instance";
constexpr wchar_t keyName[] = L"Software\\SnowTale.Win64";
constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t runValue[] = L"SnowTale.Win64";
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT_PTR animationTimer = 1, monitorTimer = 2;
using Clock = std::chrono::steady_clock;
// Out-of-context WinEvents are delivered on the thread that installed the hooks.
thread_local bool layoutDirty = false;
void CALLBACK windowChanged(HWINEVENTHOOK, DWORD, HWND w, LONG object, LONG child, DWORD, DWORD) {
    if (w && object == OBJID_WINDOW && child == CHILDID_SELF && GetAncestor(w, GA_ROOT) == w)
        layoutDirty = true;
}

struct Field {
    const wchar_t* key;
    int Settings::* value;
    int min, max;
};
constexpr Field fields[] = {{L"Theme", &Settings::theme, automaticTheme, int(ThemeId::Count) - 1},
                            {L"Flakes", &Settings::flakes, 40, 950},
                            {L"Size", &Settings::size, 55, 165},
                            {L"Wind", &Settings::wind, -100, 100},
                            {L"Depth", &Settings::depth, 10, 48},
                            {L"Windows", &Settings::windowSnow, 0, 1},
                            {L"Taskbar", &Settings::taskbarSnow, 0, 1},
                            {L"Battery", &Settings::battery, 0, 1},
                            {L"Fullscreen", &Settings::avoidFullscreen, 0, 1},
                            {L"AvoidVideo", &Settings::avoidVideo, 0, 1},
                            {L"Balls", &Settings::balls, 0, 1},
                            {L"Lights", &Settings::lights, 0, 1},
                            {L"Palette", &Settings::palette, 0, 3},
                            {L"Trees", &Settings::trees, 0, 1},
                            {L"Pets", &Settings::pets, 0, 1},
                            {L"Plow", &Settings::plow, 0, 1},
                            {L"PlowStyle", &Settings::plowStyle, 0, 3},
                            {L"PlowSeconds", &Settings::plowSeconds, 60, 600},
                            {L"PlowSpeed", &Settings::plowSpeed, 50, 220},
                            {L"Santa", &Settings::santa, 0, 1},
                            {L"FlightSeconds", &Settings::flightSeconds, 60, 900},
                            {L"Idle", &Settings::idleSeconds, 0, 600}};
void settingsIO(Settings& s, bool write) {
    HKEY key = nullptr;
    if (write) {
        if (RegCreateKeyExW(HKEY_CURRENT_USER, keyName, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key,
                            nullptr) != ERROR_SUCCESS)
            return;
    } else if (RegOpenKeyExW(HKEY_CURRENT_USER, keyName, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return;
    auto field = [&](const wchar_t* name, int& value, int low, int high) {
        DWORD bytes = sizeof(int);
        if (write)
            RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), bytes);
        else {
            int saved = 0;
            if (RegGetValueW(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &saved, &bytes) == ERROR_SUCCESS)
                value = std::clamp(saved, low, high);
        }
    };
    if (!write &&
        RegGetValueW(key, nullptr, L"Flakes", RRF_RT_REG_DWORD, nullptr, nullptr, nullptr) == ERROR_SUCCESS)
        s.theme = int(ThemeId::Christmas); // Users upgrading from the snow-only version.
    for (auto f : fields)
        field(f.key, s.*f.value, f.min, f.max);
    for (size_t i = 0; i < s.counts.size(); ++i)
        field((L"Buddy" + std::to_wstring(i)).c_str(), s.counts[i], 0, 3);
    RegCloseKey(key);
}
std::wstring startupCommand() { return L"\"" + executablePath().wstring() + L"\""; }
enum class Startup { off, on, occupied };
Startup startupState() {
    wchar_t command[32768]{};
    DWORD bytes = sizeof(command);
    LSTATUS result =
        RegGetValueW(HKEY_CURRENT_USER, runKey, runValue, RRF_RT_REG_SZ, nullptr, command, &bytes);
    if (result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND)
        return Startup::off;
    return result == ERROR_SUCCESS && _wcsicmp(command, startupCommand().c_str()) == 0 ? Startup::on
                                                                                       : Startup::occupied;
}
void toggleStartup(HWND owner) {
    auto state = startupState();
    if (state == Startup::occupied)
        return;
    auto cmd = startupCommand();
    auto result = state == Startup::on
                      ? RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, runValue)
                      : RegSetKeyValueW(HKEY_CURRENT_USER, runKey, runValue, REG_SZ, cmd.c_str(),
                                        DWORD((cmd.size() + 1) * sizeof(wchar_t)));
    if (result == ERROR_SUCCESS) {
        DWORD touched = 1;
        RegSetKeyValueW(HKEY_CURRENT_USER, keyName, L"StartupTouched", REG_DWORD, &touched, sizeof(touched));
    } else
        MessageBoxW(owner, L"无法更改当前用户的登录启动项。", L"SnowTale", MB_OK | MB_ICONWARNING);
}
bool isDesktop(HWND w) {
    wchar_t name[64]{};
    GetClassNameW(w, name, 64);
    return wcscmp(name, L"Progman") == 0 || wcscmp(name, L"WorkerW") == 0 || w == GetShellWindow();
}
bool fullscreen(RECT screen) {
    HWND w = GetForegroundWindow();
    if (!w || isDesktop(w) || w == FindWindowW(L"Shell_TrayWnd", nullptr))
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid == GetCurrentProcessId())
        return false;
    if (IsZoomed(w) && (GetWindowLongPtrW(w, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
        return false;
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r))))
        GetWindowRect(w, &r);
    return r.left <= screen.left && r.top <= screen.top && r.right >= screen.right &&
           r.bottom >= screen.bottom;
}
struct DesktopScan {
    RECT screen;
    float scale;
    const Settings& cfg;
    std::vector<RECT> above;
    std::vector<Ledge> edges;
    std::vector<WindowTop> windows;
    std::vector<VideoWindow> stack;
    static BOOL CALLBACK visit(HWND w, LPARAM param) {
        auto& scan = *reinterpret_cast<DesktopScan*>(param);
        if (!IsWindowVisible(w) || isDesktop(w))
            return TRUE;
        DWORD pid = 0, cloaked = 0;
        GetWindowThreadProcessId(w, &pid);
        if (pid == GetCurrentProcessId())
            return TRUE;
        uintptr_t id = reinterpret_cast<uintptr_t>(w);
        if (IsIconic(w)) {
            if (scan.cfg.windowSnow)
                scan.windows.push_back({id, 0, 0, 0, WindowState::minimized});
            return TRUE;
        }
        DwmGetWindowAttribute(w, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
        if (cloaked)
            return TRUE;
        wchar_t name[64]{};
        GetClassNameW(w, name, 64);
        bool taskbar = wcscmp(name, L"Shell_TrayWnd") == 0 || wcscmp(name, L"Shell_SecondaryTrayWnd") == 0;
        auto style = GetWindowLongPtrW(w, GWL_EXSTYLE);
        RECT r{}, visible{};
        if (FAILED(DwmGetWindowAttribute(w, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r))) && !GetWindowRect(w, &r))
            return TRUE;
        if (!IntersectRect(&visible, &r, &scan.screen))
            return TRUE;
        if (scan.cfg.avoidVideo && !(style & WS_EX_TRANSPARENT))
            scan.stack.push_back({w, pid, r});
        if (!taskbar && (style & (WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT)))
            return TRUE;
        bool collect = taskbar ? scan.cfg.taskbarSnow != 0 : scan.cfg.windowSnow != 0;
        int top = int((r.top - scan.screen.top) / scan.scale);
        if (collect && !taskbar)
            scan.windows.push_back({id, int((r.left - scan.screen.left) / scan.scale),
                                    int((r.right - scan.screen.left) / scan.scale), top,
                                    IsZoomed(w) ? WindowState::maximized : WindowState::normal});
        if (collect && r.top > scan.screen.top + 2 && r.top < scan.screen.bottom - 2 &&
            visible.right - visible.left > 32) {
            std::vector<RECT> spans{{visible.left, r.top, visible.right, r.top + 1}};
            for (const RECT& cover : scan.above) {
                if (r.top < cover.top || r.top >= cover.bottom)
                    continue;
                std::vector<RECT> remaining;
                for (auto span : spans) {
                    if (cover.left >= span.right || cover.right <= span.left) {
                        remaining.push_back(span);
                        continue;
                    }
                    if (span.left < cover.left)
                        remaining.push_back({span.left, r.top, cover.left, r.top + 1});
                    if (span.right > cover.right)
                        remaining.push_back({cover.right, r.top, span.right, r.top + 1});
                }
                spans = std::move(remaining);
                if (spans.empty())
                    break;
            }
            for (auto span : spans)
                scan.edges.push_back({taskbar ? 1 : id,
                                      int((span.left - scan.screen.left) / scan.scale),
                                      int((span.right - scan.screen.left) / scan.scale),
                                      top});
        }
        scan.above.push_back(visible);
        return TRUE;
    }
};

class Menu {
public:
    HMENU root = CreatePopupMenu();
    ~Menu() { DestroyMenu(root); }
    HMENU submenu(HMENU parent, const wchar_t* title) {
        auto child = CreatePopupMenu();
        AppendMenuW(parent, MF_POPUP, reinterpret_cast<UINT_PTR>(child), title);
        return child;
    }
    void item(HMENU parent, const wchar_t* label, std::function<void()> action, bool checked = false,
              bool enabled = true) {
        commands.push_back(std::move(action));
        AppendMenuW(parent, MF_STRING | (checked ? MF_CHECKED : 0) | (enabled ? 0 : MF_GRAYED),
                    commands.size(), label);
    }
    void choices(HMENU parent, const wchar_t* title, int& field,
                 std::initializer_list<std::pair<int, const wchar_t*>> values) {
        HMENU sub = submenu(parent, title);
        for (auto choice : values)
            item(
                sub, choice.second, [&field, value = choice.first] { field = value; }, field == choice.first);
    }
    void toggle(HMENU parent, const wchar_t* label, int& field) {
        item(parent, label, [&field] { field = !field; }, field != 0);
    }
    void show(HWND w, POINT p) {
        SetForegroundWindow(w);
        UINT id =
            TrackPopupMenuEx(root, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, p.x, p.y, w, nullptr);
        PostMessageW(w, WM_NULL, 0, 0);
        if (id && id <= commands.size())
            commands[id - 1]();
    }

private:
    std::vector<std::function<void()>> commands;
};

class App {
public:
    int run(HINSTANCE instance);

private:
    static LRESULT CALLBACK dispatch(HWND w, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    bool display();
    void tray(bool add);
    void monitor();
    void scanDesktop();
    void animate();
    void menu();
    void openCabin();
    void refreshTheme();
    HWND window = nullptr, cabin = nullptr;
    HINSTANCE instance = nullptr;
    UINT taskbarCreated = 0;
    RECT screen{};
    float scale = 1;
    bool paused = false, animating = false, hasTray = false, inMenu = false;
    DWORD saverInput = 0;
    Settings cfg;
    Canvas canvas;
    Scene scene;
    VideoAvoidance video;
    std::vector<RECT> videoMasks;
    Music music;
    Clock::time_point last;
};
bool App::display() {
    HMONITOR primary = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(primary, &info))
        return false;
    screen = info.rcMonitor;
    int w = screen.right - screen.left, h = screen.bottom - screen.top;
    scale = GetDpiForWindow(window) / 96.f;
    if (!canvas.resize(w, h, scale))
        return false;
    scene.resize(int(std::ceil(w / scale)), int(std::ceil(h / scale)));
    if (cabin) {
        DestroyWindow(cabin);
        cabin = nullptr;
    }
    return true;
}
void App::tray(bool add) {
    NOTIFYICONDATAW data{sizeof(data)};
    data.hWnd = window;
    data.uID = 1;
    if (!add) {
        Shell_NotifyIconW(NIM_DELETE, &data);
        hasTray = false;
        return;
    }
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = trayMessage;
    data.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wcscpy_s(data.szTip, (std::wstring(L"SnowTale · ") + themeInfo(scene.theme()).name).c_str());
    hasTray = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
    if (hasTray) {
        data.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
    }
}
void App::openCabin() {
    if (cabin)
        return;
    cabin = showCabin(instance, screen, scene.theme());
    if (!cabin)
        return;
    LASTINPUTINFO input{sizeof(input)};
    GetLastInputInfo(&input);
    saverInput = input.dwTime;
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
}
void App::refreshTheme() {
    ThemeId next;
    if (cfg.theme == automaticTheme) {
        SYSTEMTIME date{};
        GetLocalTime(&date);
        next = calendarTheme(date.wYear, date.wMonth, date.wDay);
    } else
        next = static_cast<ThemeId>(cfg.theme);
    if (scene.theme() == next)
        return;
    scene.setTheme(next);
    music.setTheme(window, next);
    if (cabin)
        refreshCabin(cabin, next);
    if (hasTray) {
        NOTIFYICONDATAW data{sizeof(data)};
        data.hWnd = window;
        data.uID = 1;
        data.uFlags = NIF_TIP | NIF_SHOWTIP;
        wcscpy_s(data.szTip, (std::wstring(L"SnowTale · ") + themeInfo(next).name).c_str());
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }
}
void App::scanDesktop() {
    layoutDirty = false;
    DesktopScan scan{screen, scale, cfg, {}, {}, {}, {}};
    if (!cabin && (cfg.windowSnow || cfg.taskbarSnow || cfg.avoidVideo))
        EnumWindows(DesktopScan::visit, reinterpret_cast<LPARAM>(&scan));
    scene.surfaces(scan.edges, scan.windows, animating);
    if (cfg.avoidVideo && !cabin)
        videoMasks = video.update(scan.stack, screen, cfg.battery != 0);
    else {
        video.reset();
        videoMasks.clear();
    }
}
void App::monitor() {
    if (!inMenu)
        refreshTheme();
    if (!hasTray)
        tray(true);
    LASTINPUTINFO input{sizeof(input)};
    if (GetLastInputInfo(&input)) {
        if (cabin && input.dwTime != saverInput) {
            DestroyWindow(cabin);
            cabin = nullptr;
        } else if (!paused && !cabin && !inMenu && cfg.idleSeconds &&
                   GetTickCount() - input.dwTime >= DWORD(cfg.idleSeconds) * 1000 && !fullscreen(screen))
            openCabin();
    }
    bool visible = cabin || (!paused && (!cfg.avoidFullscreen || !fullscreen(screen)));
    if (visible)
        scanDesktop();
    else {
        video.reset();
        videoMasks.clear();
    }
    if (visible == animating)
        return;
    animating = visible;
    if (visible) {
        last = Clock::now();
        animate();
        ShowWindow(window, SW_SHOWNOACTIVATE);
        SetTimer(window, animationTimer, cfg.battery ? 66 : 33, nullptr);
    } else {
        KillTimer(window, animationTimer);
        ShowWindow(window, SW_HIDE);
    }
}
void App::animate() {
    if (layoutDirty && !cabin && (cfg.windowSnow || cfg.taskbarSnow || cfg.avoidVideo))
        scanDesktop();
    auto now = Clock::now();
    float dt = std::chrono::duration<float>(now - last).count();
    last = now;
    POINT p{};
    GetCursorPos(&p);
    scene.update(dt, cfg,
                 {(p.x - screen.left) / scale, (p.y - screen.top) / scale,
                  !inMenu && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0});
    canvas.clear();
    scene.draw(canvas, cfg);
    for (RECT mask : videoMasks)
        canvas.clearArea(mask);
    canvas.present(window, {screen.left, screen.top});
}
void App::menu() {
    if (inMenu)
        return;
    inMenu = true;
    Menu m;
    auto root = m.root;
    const auto& t = themeInfo(scene.theme());
    bool classic = scene.theme() == ThemeId::Christmas;
    Landing landing = landingOf(t.drift);
    auto themeMenu = m.submenu(root, (std::wstring(L"桌面主题 · ") + t.name).c_str());
    auto choice = [&](HMENU group, ThemeId id) {
        m.item(group, themeInfo(id).name, [this, id] { cfg.theme = int(id); }, cfg.theme == int(id));
    };
    m.item(themeMenu, L"跟随本地日期", [&] { cfg.theme = automaticTheme; }, cfg.theme == automaticTheme);
    auto festivals = m.submenu(themeMenu, L"国内节日");
    for (int i = int(ThemeId::NewYear); i <= int(ThemeId::Laba); ++i) {
        choice(festivals, ThemeId(i));
        if (i == int(ThemeId::ArborDay))
            choice(festivals, ThemeId::Qingming);
    }
    auto terms = m.submenu(themeMenu, L"二十四节气");
    const wchar_t* seasons[] = {L"春季", L"夏季", L"秋季", L"冬季"};
    for (int s = 0; s < 4; ++s) {
        auto group = m.submenu(terms, seasons[s]);
        for (int j = 0; j < 6; ++j)
            choice(group, ThemeId(int(ThemeId::SpringBegins) + 6 * s + j));
    }
    choice(themeMenu, ThemeId::Christmas);
    m.item(root, paused ? L"继续桌面动画" : L"暂停桌面动画", [&] { paused = !paused; });
    auto weather = m.submenu(root, classic ? L"天气与积雪" : landing == Landing::water ? L"雨滴与水流" :
                                 landing == Landing::fade ? L"飘落与消散" : L"飘落与堆积");
    m.choices(weather, classic ? L"雪量" : L"飘落数量", cfg.flakes,
              {{40, L"稀疏 · 40"},
               {180, L"轻盈 · 180"},
               {340, L"适中 · 340"},
               {600, L"浓密 · 600"},
               {950, L"满天 · 950"}});
    m.choices(weather, classic ? L"雪花大小" : L"飘落物大小", cfg.size,
              {{55, L"小"}, {100, L"标准"}, {165, L"大"}});
    m.choices(weather, L"风向", cfg.wind, {{-100, L"向左"}, {0, L"自然"}, {100, L"向右"}});
    if (landing == Landing::pile)
        m.choices(weather, classic ? L"积雪厚度" : L"堆积厚度", cfg.depth,
                  {{10, L"薄"}, {24, L"标准"}, {48, L"厚"}});
    m.toggle(weather, classic ? L"窗口顶部积雪" : landing == Landing::water ? L"雨滴沿窗沿滑落" :
                          landing == Landing::fade ? L"光点在窗沿消散" : L"沿窗口堆积", cfg.windowSnow);
    m.toggle(weather, classic ? L"任务栏顶部积雪" : landing == Landing::water ? L"雨滴沿任务栏滑落" :
                          landing == Landing::fade ? L"光点在任务栏消散" : L"沿任务栏堆积", cfg.taskbarSnow);
    m.item(weather, classic ? L"漫天飞雪" : L"洒满桌面", [&] { scene.burst(); });
    auto toys = m.submenu(root, classic ? L"雪球与伙伴" : L"信物与伙伴");
    m.toggle(toys, classic ? L"雪球互动" : L"滚动与抛掷信物", cfg.balls);
    m.item(toys, classic ? L"堆个雪人" : (std::wstring(L"摆一个") + t.ornament).c_str(), [&] {
        cfg.balls = 1;
        scene.snowman();
    });
    m.toggle(toys, L"显示桌面伙伴", cfg.pets);
    const wchar_t* pets[] = {L"小狗", L"企鹅", L"麋鹿", L"姜饼人", L"北极熊", L"小精灵"};
    const wchar_t* seasonalPets[] = {L"白兔", L"春燕", L"熊猫", L"锦鲤", L"狸花猫", L"喜鹊"};
    for (int i = 0; i < 6; ++i)
        m.choices(toys, classic ? pets[i] : seasonalPets[i], cfg.counts[i],
                  {{0, L"无"}, {1, L"1 只"}, {2, L"2 只"}, {3, L"3 只"}});
    if (landing == Landing::pile) {
        auto plow = m.submenu(root, classic ? L"铲雪车" : L"清扫花车");
        m.item(plow, L"立即出车", [&] { scene.sweep(); });
        m.toggle(plow, L"定时出车", cfg.plow);
        m.choices(plow, L"出车间隔", cfg.plowSeconds,
                  {{60, L"1 分钟"}, {180, L"3 分钟"}, {300, L"5 分钟"}, {600, L"10 分钟"}});
        m.choices(plow, L"车身涂装", cfg.plowStyle, {{0, L"经典黄"}, {1, L"朱红"}, {2, L"栗棕"}, {3, L"冰蓝"}});
        m.choices(plow, L"行驶速度", cfg.plowSpeed, {{50, L"慢"}, {100, L"标准"}, {220, L"快"}});
    }
    auto holiday = m.submenu(root, classic ? L"圣诞装饰" : L"时令装饰与巡游");
    m.toggle(holiday, classic ? L"彩灯串" : L"窗沿挂饰", cfg.lights);
    m.toggle(holiday, t.ornament, cfg.trees);
    m.choices(holiday, L"彩灯配色", cfg.palette, {{0, L"经典"}, {1, L"暖光"}, {2, L"冰晶"}, {3, L"糖果"}});
    m.toggle(holiday, classic ? L"定时飞过的圣诞雪橇" : L"定时巡游", cfg.santa);
    m.choices(holiday, classic ? L"雪橇间隔" : L"巡游间隔", cfg.flightSeconds,
              {{60, L"1 分钟"}, {300, L"5 分钟"}, {600, L"10 分钟"}, {900, L"15 分钟"}});
    m.item(holiday, classic ? L"召唤圣诞老人" : (std::wstring(L"召唤") + t.procession).c_str(),
           [&] { scene.fly(); });
    auto media = m.submenu(root, classic ? L"音乐与木屋屏保" : L"音乐与山水屏保");
    m.item(media, music.playing() ? L"停止播放" : (classic ? L"播放圣诞音乐" : L"播放四时小调"),
           [&] { music.toggle(window); });
    m.item(media, L"下一首", [&] { music.next(window); });
    m.item(media, L"打开本地音乐…", [&] { music.import(window); });
    m.item(media, classic ? L"显示木屋屏保" : L"显示时令山水屏保", [&] { openCabin(); });
    m.choices(media, L"空闲时显示屏保", cfg.idleSeconds,
              {{0, L"仅手动"}, {30, L"30 秒"}, {60, L"1 分钟"}, {180, L"3 分钟"}, {600, L"10 分钟"}});
    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    m.toggle(root, L"全屏应用时隐藏", cfg.avoidFullscreen);
    m.toggle(root, L"避开视频画面", cfg.avoidVideo);
    m.toggle(root, L"省电模式", cfg.battery);
    auto startup = startupState();
    m.item(
        root, L"登录时启动", [&] { toggleStartup(window); }, startup == Startup::on,
        startup != Startup::occupied);
    m.item(root, L"退出 SnowTale", [&] { PostMessageW(window, WM_CLOSE, 0, 0); });
    POINT point{};
    GetCursorPos(&point);
    m.show(window, point);
    inMenu = false;
    settingsIO(cfg, true);
    monitor();
    if (animating)
        SetTimer(window, animationTimer, cfg.battery ? 66 : 33, nullptr);
}
LRESULT App::handle(UINT msg, WPARAM wp, LPARAM lp) {
    if (taskbarCreated && msg == taskbarCreated) {
        tray(true);
        return 0;
    }
    switch (msg) {
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_ERASEBKGND:
        return 1;
    case WM_DPICHANGED:
    case WM_DISPLAYCHANGE:
        if (!display())
            PostMessageW(window, WM_CLOSE, 0, 0);
        else
            monitor();
        return 0;
    case WM_TIMER:
        if (wp == monitorTimer)
            monitor();
        else if (wp == animationTimer && animating)
            animate();
        return 0;
    case trayMessage:
        if (LOWORD(lp) == WM_CONTEXTMENU || LOWORD(lp) == NIN_SELECT || LOWORD(lp) == NIN_KEYSELECT)
            menu();
        return 0;
    case MM_MCINOTIFY:
        music.finished(window, wp, lp);
        return 0;
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        KillTimer(window, animationTimer);
        KillTimer(window, monitorTimer);
        if (cabin) {
            DestroyWindow(cabin);
            cabin = nullptr;
        }
        music.stop();
        tray(false);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, wp, lp);
}
LRESULT CALLBACK App::dispatch(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        app = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        app->window = w;
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
    }
    return app ? app->handle(msg, wp, lp) : DefWindowProcW(w, msg, wp, lp);
}
int App::run(HINSTANCE module) {
    instance = module;
    settingsIO(cfg, false);
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = dispatch;
    wc.lpszClassName = windowClass;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    if (!RegisterClassW(&wc))
        return 1;
    window = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, windowClass,
        L"SnowTale", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, this);
    if (!window || !display())
        return 2;
    DWORD flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
    auto locationHook = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE,
                                        nullptr, windowChanged, 0, 0, flags);
    auto minimizeHook = SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND,
                                        nullptr, windowChanged, 0, 0, flags);
    monitor();
    SetTimer(window, monitorTimer, 500, nullptr);
    MSG msg{};
    int result;
    while ((result = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (minimizeHook)
        UnhookWinEvent(minimizeHook);
    if (locationHook)
        UnhookWinEvent(locationHook);
    return result < 0 ? 3 : 0;
}
int closeInstalledCopy() {
    HWND w = FindWindowW(windowClass, nullptr);
    if (!w)
        return 0;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    HANDLE process = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return 1;
    wchar_t path[32768]{};
    DWORD length = 32768;
    int status = 0;
    if (!QueryFullProcessImageNameW(process, 0, path, &length))
        status = 1;
    else if (_wcsicmp(path, executablePath().c_str()) == 0) {
        PostMessageW(w, WM_CANCELMODE, 0, 0);
        if (!PostMessageW(w, WM_CLOSE, 0, 0) || WaitForSingleObject(process, 10000) != WAIT_OBJECT_0)
            status = 1;
    }
    CloseHandle(process);
    return status;
}
int selfTest() {
    if (!checkWindowSnow())
        return 17;
    if (!checkVideoAvoidance())
        return 18;
    if (!checkMedia())
        return 10;
    Canvas buffer;
    if (!buffer.resize(150, 90, 1.5f))
        return 11;
    buffer.clear();
    buffer.rect(8, 8, 8, 8, 0xffffffff);
    buffer.rect(40, 8, 8, 8, 0xffffffff);
    buffer.clearArea({-10, 0, 26, 26});
    if (!buffer.hasVisiblePixels())
        return 19;
    buffer.clearArea({59, 10, 74, 26});
    if (buffer.hasVisiblePixels())
        return 19;
    if (!buffer.resize(320, 200, 1))
        return 11;
    Settings cfg;
    cfg.pets = 0;
    cfg.flakes = 40;
    Scene scene;
    scene.resize(320, 200);
    scene.surfaces({{2, 40, 190, 80}, {1, 0, 320, 180}});
    for (int frame = 0; frame < 900; ++frame)
        scene.update(1.f / 30, cfg, {-1, -1, false});
    if (!scene.hasSettledSnow())
        return 12;
    scene.draw(buffer, cfg);
    if (!buffer.hasVisiblePixels())
        return 13;
    buffer.clear();
    if (buffer.hasVisiblePixels())
        return 14;
    using T = ThemeId;
    struct Example {
        int year, month, day;
        T expected;
    };
    constexpr Example examples[] = {
        {2026, 1, 2, T::WinterSolstice}, {2026, 1, 5, T::MinorCold},       {2026, 2, 4, T::SpringBegins},
        {2026, 2, 16, T::NewYearsEve},   {2026, 2, 17, T::SpringFestival}, {2026, 3, 3, T::LanternFestival},
        {2026, 4, 5, T::Qingming},       {2026, 6, 19, T::DragonBoat},     {2026, 9, 25, T::MidAutumn},
        {2026, 11, 30, T::MinorSnow},    {2026, 12, 25, T::Christmas},     {2026, 12, 26, T::WinterSolstice},
        {2025, 8, 29, T::Qixi},          {2025, 7, 31, T::MajorHeat}, // leap sixth lunar month
        {2020, 10, 1, T::MidAutumn},     {2022, 1, 10, T::Laba},           {2022, 12, 30, T::Laba},
        {2051, 1, 1, T::NewYear},        {2051, 1, 2, T::Christmas}};
    for (auto example : examples)
        if (calendarTheme(example.year, example.month, example.day) != example.expected)
            return 15;
    Settings preview;
    preview.flakes = 40;
    preview.battery = 1;
    for (int i = 0; i < int(T::Count); ++i) {
        scene.setTheme(T(i));
        scene.fly();
        scene.sweep();
        scene.snowman();
        for (int frame = 0; frame < 90; ++frame)
            scene.update(1.f / 30, preview, {-1, -1, false});
        buffer.clear();
        scene.draw(buffer, preview);
        if (scene.theme() != T(i) || !buffer.hasVisiblePixels())
            return 16;
    }
    return 0;
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR command, int) {
    if (wcscmp(command, L"--quit") == 0)
        return closeInstalledCopy();
    if (wcscmp(command, L"--self-test") == 0)
        return selfTest();
    HANDLE lock = CreateMutexW(nullptr, FALSE, mutexName);
    if (!lock)
        return 1;
    bool existing = GetLastError() == ERROR_ALREADY_EXISTS;
    int result = 0;
    if (!existing) {
        App app;
        result = app.run(instance);
    }
    CloseHandle(lock);
    return result;
}
