#include "scene.hpp"
#include "settings_panel.hpp"
#include "media.hpp"
#include "video.hpp"
#include <dwmapi.h>
#include <objbase.h>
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
void toggleStartup(HWND owner, Settings& settings) {
    auto state = startupState();
    if (state == Startup::occupied)
        return;
    auto cmd = startupCommand();
    auto result = state == Startup::on
                      ? RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, runValue)
                      : RegSetKeyValueW(HKEY_CURRENT_USER, runKey, runValue, REG_SZ, cmd.c_str(),
                                        DWORD((cmd.size() + 1) * sizeof(wchar_t)));
    if (result == ERROR_SUCCESS)
        settings.startupTouched = 1;
    else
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
    bool companionEdges;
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
        bool collect = scan.companionEdges || (taskbar ? scan.cfg.taskbarSnow != 0 : scan.cfg.windowSnow != 0);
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

void appendControls(HMENU menu, const SettingControl& group, std::vector<std::function<void()>>& commands) {
    for (const auto& control : group.children) {
        if (!control.children.empty()) {
            HMENU sub = CreatePopupMenu();
            appendControls(sub, control, commands);
            AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), control.label.c_str());
        } else {
            commands.push_back(control.activate);
            AppendMenuW(menu, MF_STRING | (control.checked ? MF_CHECKED : 0) |
                            (control.enabled ? 0 : MF_GRAYED), commands.size(), control.label.c_str());
        }
    }
}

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
    bool needsCompanionEdges() const;
    void animate();
    void menu();
    SettingsView settingsView();
    void openSettings();
    void applySettings();
    SettingsPanel panel;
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
    panel.refresh();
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
bool App::needsCompanionEdges() const {
    return cfg.pets && scene.theme() != ThemeId::Christmas && (cfg.counts[1] || cfg.counts[3] || cfg.counts[5]);
}
void App::scanDesktop() {
    layoutDirty = false;
    DesktopScan scan{screen, scale, cfg, needsCompanionEdges(), {}, {}, {}, {}};
    if (!cabin && (cfg.windowSnow || cfg.taskbarSnow || cfg.avoidVideo || scan.companionEdges))
        EnumWindows(DesktopScan::visit, reinterpret_cast<LPARAM>(&scan));
    scene.surfaces(scan.edges, scan.windows, animating, cfg.windowSnow != 0, cfg.taskbarSnow != 0);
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
    if (layoutDirty && !cabin && (cfg.windowSnow || cfg.taskbarSnow || cfg.avoidVideo || needsCompanionEdges()))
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
    if (panel.handle() && GetForegroundWindow() == panel.handle() && !cabin) {
        RECT bounds;
        if (GetWindowRect(panel.handle(), &bounds)) {
            OffsetRect(&bounds, -screen.left, -screen.top);
            canvas.clearArea(bounds);
        }
    }
    canvas.present(window, {screen.left, screen.top});
}
SettingsView App::settingsView() {
    SettingsView view{scene.theme(), {}};
    const auto& t = themeInfo(scene.theme());
    bool classic = scene.theme() == ThemeId::Christmas;
    Landing landing = landingOf(t.drift);
    auto& themeMenu = view.page(Page::theme);
    themeMenu.label = L"桌面主题";
    auto choice = [&](SettingControl& group, ThemeId id) {
        group.item(themeInfo(id).name, [this, id] { cfg.theme = int(id); }, cfg.theme == int(id));
    };
    themeMenu.item(L"跟随本地日期", [&] { cfg.theme = automaticTheme; }, cfg.theme == automaticTheme);
    auto& festivals = themeMenu.group(L"国内节日");
    for (int i = int(ThemeId::NewYear); i <= int(ThemeId::Laba); ++i) {
        choice(festivals, ThemeId(i));
        if (i == int(ThemeId::ArborDay))
            choice(festivals, ThemeId::Qingming);
    }
    auto& terms = themeMenu.group(L"二十四节气");
    const wchar_t* seasons[] = {L"春季", L"夏季", L"秋季", L"冬季"};
    for (int s = 0; s < 4; ++s) {
        auto& group = terms.group(seasons[s]);
        for (int j = 0; j < 6; ++j)
            choice(group, ThemeId(int(ThemeId::SpringBegins) + 6 * s + j));
    }
    choice(themeMenu, ThemeId::Christmas);
    auto& weather = view.page(Page::weather);
    weather.label = classic                     ? L"天气与积雪"
                    : landing == Landing::water ? L"雨滴与水流"
                    : landing == Landing::fade  ? L"飘落与消散"
                                                : L"飘落与堆积";
    weather.choices(classic ? L"雪量" : L"飘落数量", cfg.flakes,
                    {{40, L"稀疏 · 40"},
                     {180, L"轻盈 · 180"},
                     {340, L"适中 · 340"},
                     {600, L"浓密 · 600"},
                     {950, L"满天 · 950"}});
    weather.choices(classic ? L"雪花大小" : L"飘落物大小", cfg.size,
                    {{55, L"小"}, {100, L"标准"}, {165, L"大"}});
    weather.choices(L"风向", cfg.wind, {{-100, L"向左"}, {0, L"自然"}, {100, L"向右"}});
    if (landing == Landing::pile)
        weather.choices(classic ? L"积雪厚度" : L"堆积厚度", cfg.depth,
                        {{10, L"薄"}, {24, L"标准"}, {48, L"厚"}});
    weather.toggle(classic                     ? L"窗口顶部积雪"
                   : landing == Landing::water ? L"雨滴沿窗沿滑落"
                   : landing == Landing::fade  ? L"光点在窗沿消散"
                                               : L"沿窗口堆积",
                   cfg.windowSnow);
    weather.toggle(classic                     ? L"任务栏顶部积雪"
                   : landing == Landing::water ? L"雨滴沿任务栏滑落"
                   : landing == Landing::fade  ? L"光点在任务栏消散"
                                               : L"沿任务栏堆积",
                   cfg.taskbarSnow);
    weather.item(classic ? L"漫天飞雪" : L"洒满桌面", [&] { scene.burst(); });
    auto& toys = view.page(Page::companions);
    toys.label = classic ? L"雪球与伙伴" : L"信物与伙伴";
    toys.toggle(classic ? L"雪球互动" : L"滚动与抛掷信物", cfg.balls);
    toys.item(classic ? L"堆个雪人" : (std::wstring(L"摆一个") + t.ornament).c_str(), [&] {
        cfg.balls = 1;
        scene.snowman();
    });
    toys.toggle(L"显示桌面伙伴", cfg.pets);
    const wchar_t* pets[] = {L"小狗", L"企鹅", L"麋鹿", L"姜饼人", L"北极熊", L"小精灵"};
    const wchar_t* seasonalPets[] = {L"白兔", L"春燕", L"熊猫", L"锦鲤", L"狸花猫", L"喜鹊"};
    for (int i = 0; i < 6; ++i)
        toys.choices(classic ? pets[i] : seasonalPets[i], cfg.counts[i],
                     {{0, L"无"}, {1, L"1 只"}, {2, L"2 只"}, {3, L"3 只"}});
    if (landing == Landing::pile) {
        auto& plow = view.page(Page::clearing);
        plow.label = classic ? L"铲雪车" : L"清扫花车";
        plow.item(L"立即出车", [&] { scene.sweep(); });
        plow.toggle(L"定时出车", cfg.plow);
        plow.choices(L"出车间隔", cfg.plowSeconds,
                     {{60, L"1 分钟"}, {180, L"3 分钟"}, {300, L"5 分钟"}, {600, L"10 分钟"}});
        plow.choices(L"车身涂装", cfg.plowStyle, {{0, L"经典黄"}, {1, L"朱红"}, {2, L"栗棕"}, {3, L"冰蓝"}});
        plow.choices(L"行驶速度", cfg.plowSpeed, {{50, L"慢"}, {100, L"标准"}, {220, L"快"}});
    }
    auto& holiday = view.page(Page::decorations);
    holiday.label = classic ? L"圣诞装饰" : L"时令装饰与巡游";
    holiday.toggle(classic ? L"彩灯串" : L"窗沿挂饰", cfg.lights);
    holiday.toggle(t.ornament, cfg.trees);
    holiday.choices(L"彩灯配色", cfg.palette, {{0, L"经典"}, {1, L"暖光"}, {2, L"冰晶"}, {3, L"糖果"}});
    holiday.toggle(classic ? L"定时飞过的圣诞雪橇" : L"定时巡游", cfg.santa);
    holiday.choices(classic ? L"雪橇间隔" : L"巡游间隔", cfg.flightSeconds,
                    {{60, L"1 分钟"}, {300, L"5 分钟"}, {600, L"10 分钟"}, {900, L"15 分钟"}});
    holiday.item(classic ? L"召唤圣诞老人" : (std::wstring(L"召唤") + t.procession).c_str(),
                 [&] { scene.fly(); });
    auto& media = view.page(Page::media);
    media.label = classic ? L"音乐与木屋屏保" : L"音乐与山水屏保";
    media.item(music.playing() ? L"停止播放" : (classic ? L"播放圣诞音乐" : L"播放四时小调"),
               [&] { music.toggle(window); });
    media.item(L"下一首", [&] { music.next(window); });
    media.item(L"打开本地音乐…", [&] { music.import(window, panel.handle()); });
    media.item(classic ? L"显示木屋屏保" : L"显示时令山水屏保", [&] { openCabin(); });
    media.choices(L"空闲时显示屏保", cfg.idleSeconds,
                  {{0, L"仅手动"}, {30, L"30 秒"}, {60, L"1 分钟"}, {180, L"3 分钟"}, {600, L"10 分钟"}});
    auto& system = view.page(Page::system);
    system.label = L"通用设置";
    system.item(paused ? L"继续桌面动画" : L"暂停桌面动画", [&] { paused = !paused; });
    system.toggle(L"全屏应用时隐藏", cfg.avoidFullscreen);
    system.toggle(L"避开视频画面", cfg.avoidVideo);
    system.toggle(L"省电模式", cfg.battery);
    auto startup = startupState();
    system.item(
        L"登录时启动", [&] { toggleStartup(panel.handle() ? panel.handle() : window, cfg); },
        startup == Startup::on, startup != Startup::occupied);
    system.children.back().type = ControlType::toggle;
    return view;
}

void App::openSettings() {
    panel.open(instance, [this] { return settingsView(); }, [this] { applySettings(); });
}

void App::menu() {
    if (inMenu)
        return;
    inMenu = true;
    auto view = settingsView();
    HMENU root = CreatePopupMenu();
    std::vector<std::function<void()>> commands{[this] { openSettings(); }};
    AppendMenuW(root, MF_STRING, 1, L"打开设置…");
    SetMenuDefaultItem(root, 1, FALSE);
    AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
    for (auto& page : view.pages) {
        if (page.label.empty())
            continue;
        if (&page == &view.page(Page::system)) {
            AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
            appendControls(root, page, commands);
        } else {
            HMENU sub = CreatePopupMenu();
            appendControls(sub, page, commands);
            auto label = page.label;
            if (&page == &view.page(Page::theme))
                label += std::wstring(L" · ") + themeInfo(view.theme).name;
            AppendMenuW(root, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), label.c_str());
        }
    }
    commands.push_back([this] { PostMessageW(window, WM_CLOSE, 0, 0); });
    AppendMenuW(root, MF_STRING, commands.size(), L"退出 SnowTale");
    POINT point{};
    GetCursorPos(&point);
    SetForegroundWindow(window);
    UINT id = TrackPopupMenuEx(root, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, point.x, point.y, window,
                               nullptr);
    DestroyMenu(root);
    PostMessageW(window, WM_NULL, 0, 0);
    inMenu = false;
    if (id && id <= commands.size()) {
        commands[id - 1]();
        if (id != 1 && id != commands.size())
            applySettings();
    }
}

void App::applySettings() {
    panel.refresh();
    if (!saveSettings(cfg))
        MessageBoxW(panel.handle() ? panel.handle() : window,
                    L"无法保存 data\\settings.ini。请检查安装目录的写入权限和磁盘空间。", L"SnowTale",
                    MB_OK | MB_ICONWARNING);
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
        if (LOWORD(lp) == WM_CONTEXTMENU)
            menu();
        else if (LOWORD(lp) == NIN_SELECT || LOWORD(lp) == NIN_KEYSELECT)
            openSettings();
        return 0;
    case MM_MCINOTIFY: {
        bool playing = music.playing();
        music.finished(window, wp, lp);
        if (playing != music.playing())
            panel.refresh();
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (panel.handle())
            DestroyWindow(panel.handle());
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
    if (!loadSettings(cfg)) {
        MessageBoxW(nullptr, L"无法读取或创建 data\\settings.ini。请检查程序目录的读写权限。",
                    L"SnowTale", MB_OK | MB_ICONERROR);
        return 1;
    }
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
        if (panel.navigate(msg))
            continue;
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
    if (wcscmp(command, L"--init-settings") == 0) {
        Settings settings;
        return loadSettings(settings) ? 0 : 1;
    }
    if (wcscmp(command, L"--self-test") == 0)
        return selfTest();
    HANDLE lock = CreateMutexW(nullptr, FALSE, mutexName);
    if (!lock)
        return 1;
    bool existing = GetLastError() == ERROR_ALREADY_EXISTS;
    int result = 0;
    if (!existing) {
        const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        {
            App app;
            result = app.run(instance);
        }
        if (SUCCEEDED(apartment)) CoUninitialize();
    }
    CloseHandle(lock);
    return result;
}
