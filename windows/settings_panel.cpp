#include "settings_panel.hpp"
#include "media.hpp"
#include <commctrl.h>
#include <algorithm>
#include <iterator>

SettingControl& SettingControl::group(std::wstring name) {
    children.push_back({std::move(name)});
    return children.back();
}
void SettingControl::item(std::wstring name, std::function<void()> action, bool selected, bool available) {
    children.push_back({std::move(name), ControlType::action, std::move(action), selected, available});
}
void SettingControl::toggle(const wchar_t* name, int& field) {
    children.push_back({name, ControlType::toggle, [&field] { field = !field; }, field != 0});
}
void SettingControl::choices(const wchar_t* name, int& field,
                             std::initializer_list<std::pair<int, const wchar_t*>> values) {
    auto& control = group(name);
    control.type = ControlType::choice;
    for (const auto& option : values)
        control.item(option.second, [&field, value = option.first] { field = value; }, field == option.first);
    if (std::none_of(control.children.begin(), control.children.end(),
                     [](const auto& c) { return c.checked; }))
        control.item(L"自定义 · " + std::to_wstring(field), [] {}, true);
}

namespace {
constexpr wchar_t panelClass[] = L"SnowTale.SettingsPanel";
constexpr UINT updateView = WM_APP + 8;
constexpr int navigationId = 100, firstRowId = 400;
constexpr COLORREF mist = RGB(231, 241, 240), ink = RGB(32, 57, 61), accent = RGB(21, 104, 97);
constexpr COLORREF selection = RGB(203, 227, 222), paper = RGB(255, 255, 255);
constexpr const wchar_t* navNames[] = {L"桌面主题",   L"天气",       L"桌面伙伴", L"清扫车",
                                       L"装饰与巡游", L"音乐与屏保", L"通用设置"};

int px(int value, int dpi) {
    return MulDiv(value, dpi, 96);
}
void fill(HDC dc, const RECT& rect, COLORREF color) {
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}
HWND child(HWND parent, const wchar_t* cls, const wchar_t* label, DWORD style, int id = 0) {
    return CreateWindowExW(0, cls, label, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr),
                           nullptr);
}
void setFont(HWND w, HFONT font) {
    SendMessageW(w, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}
HFONT makeFont(int size, int dpi, int weight, const wchar_t* face) {
    return CreateFontW(-px(size, dpi), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
}
LRESULT CALLBACK bodyProc(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    switch (msg) {
    case WM_COMMAND:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_DRAWITEM:
    case WM_VSCROLL:
    case WM_MOUSEWHEEL:
        return SendMessageW(GetParent(w), msg, wp, lp);
    }
    return DefSubclassProc(w, msg, wp, lp);
}
struct ThemeGroup {
    std::wstring name;
    std::vector<const SettingControl*> options;
};
// Retain the menu's festival and seasonal grouping, including Qingming in both lists.
void themeGroups(const SettingControl& node, std::vector<ThemeGroup>& groups) {
    for (const auto& entry : node.children) {
        if (entry.children.empty())
            groups.push_back({entry.label, {&entry}});
        else if (!entry.children.front().children.empty())
            themeGroups(entry, groups);
        else {
            ThemeGroup group{entry.label};
            for (const auto& choice : entry.children)
                group.options.push_back(&choice);
            groups.push_back(std::move(group));
        }
    }
}
} // namespace

void SettingsPanel::open(HINSTANCE instance, std::function<SettingsView()> getView,
                         std::function<void()> onApply) {
    if (window) {
        ShowWindow(window, IsIconic(window) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(window);
        refresh();
        return;
    }
    read = std::move(getView);
    apply = std::move(onApply);
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&common);
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpszClassName = panelClass;
    wc.lpfnWndProc = dispatch;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    POINT point{};
    GetCursorPos(&point);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const RECT area = monitor.rcWork;
    const DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    if (!CreateWindowExW(WS_EX_CONTROLPARENT, panelClass, L"SnowTale 设置", style, area.left, area.top, 1, 1,
                         nullptr, nullptr, instance, this)) {
        MessageBoxW(nullptr, L"无法打开设置窗口。", L"SnowTale", MB_ICONERROR);
        return;
    }
    int width = std::min<int>(px(1016, dpi), area.right - area.left);
    int height = std::min<int>(px(776, dpi), area.bottom - area.top);
    SetWindowPos(window, nullptr, (area.left + area.right - width) / 2, (area.top + area.bottom - height) / 2,
                 width, height, SWP_NOZORDER);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(nav);
    web.open(window, read, apply, [this](bool show) {
        for (HWND control : {nav, body, heading, brand})
            ShowWindow(control, show ? SW_HIDE : SW_SHOWNA);
        if (!show) { rebuild(); SetFocus(nav); }
        InvalidateRect(window, nullptr, TRUE);
    });
}
void SettingsPanel::refresh() {
    if (window && !pending)
        pending = PostMessageW(window, updateView, 0, 0) != FALSE;
}
bool SettingsPanel::navigate(MSG& msg) {
    if (web.visible()) return false;
    if (!window || (msg.hwnd != window && !IsChild(window, msg.hwnd)))
        return false;
    if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE &&
        !SendMessageW(msg.hwnd, CB_GETDROPPEDSTATE, 0, 0)) {
        PostMessageW(window, WM_CLOSE, 0, 0);
        return true;
    }
    return IsDialogMessageW(window, &msg) != FALSE;
}
LRESULT CALLBACK SettingsPanel::dispatch(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<SettingsPanel*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        self = static_cast<SettingsPanel*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        self->window = w;
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    return self ? self->message(msg, wp, lp) : DefWindowProcW(w, msg, wp, lp);
}
void SettingsPanel::fonts() {
    for (auto f : {regular, title, wordmark})
        if (f)
            DeleteObject(f);
    regular = makeFont(15, dpi, FW_NORMAL, L"Microsoft YaHei UI");
    title = makeFont(25, dpi, FW_SEMIBOLD, L"Microsoft YaHei UI");
    wordmark = makeFont(23, dpi, FW_SEMIBOLD, L"Segoe UI");
    setFont(heading, title);
    setFont(brand, wordmark);
    setFont(nav, regular);
    SendMessageW(nav, LB_SETITEMHEIGHT, 0, px(40, dpi));
}
void SettingsPanel::rebuild() {
    pending = false;
    if (web.visible()) { web.refresh(); return; }
    if (web.loading()) return;
    view = read();
    if (view.page(selected).label.empty())
        selected = Page::theme;
    SendMessageW(nav, WM_SETREDRAW, FALSE, 0);
    SendMessageW(nav, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < view.pages.size(); ++i) {
        if (view.pages[i].label.empty())
            continue;
        LRESULT n = SendMessageW(nav, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(navNames[i]));
        SendMessageW(nav, LB_SETITEMDATA, n, i);
        if (i == static_cast<size_t>(selected))
            SendMessageW(nav, LB_SETCURSEL, n, 0);
    }
    SendMessageW(nav, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(nav, nullptr, TRUE);
    selectPage();
}
void SettingsPanel::selectPage() {
    SetWindowTextW(heading, view.page(selected).label.c_str());
    const HWND focus = GetFocus();
    int focusId = focus && GetParent(focus) == body ? GetDlgCtrlID(focus) : -1;
    SendMessageW(body, WM_SETREDRAW, FALSE, 0);
    for (auto& row : rows) {
        if (row.label)
            DestroyWindow(row.label);
        DestroyWindow(row.input);
    }
    rows.clear();
    controls();
    layout();
    SendMessageW(body, WM_SETREDRAW, TRUE, 0);
    RedrawWindow(body, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
    if (focusId >= firstRowId) {
        HWND replacement = GetDlgItem(body, focusId);
        SetFocus(replacement && IsWindowEnabled(replacement) ? replacement : nav);
    }
}
void SettingsPanel::controls() {
    int top = 0;
    auto combo = [&](const std::wstring& label, const std::vector<SettingControl>& options) {
        Row row;
        row.label = child(body, L"STATIC", label.c_str(), SS_CENTERIMAGE);
        row.input = child(body, L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                          firstRowId + static_cast<int>(rows.size()));
        setFont(row.label, regular);
        setFont(row.input, regular);
        for (const auto& option : options) {
            LRESULT index =
                SendMessageW(row.input, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(option.label.c_str()));
            if (option.checked)
                SendMessageW(row.input, CB_SETCURSEL, index, 0);
            row.actions.push_back(option.activate);
        }
        row.top = top;
        row.height = 34;
        top += 47;
        rows.push_back(std::move(row));
    };
    const auto& page = view.page(selected);
    if (selected == Page::theme) {
        Row preview;
        preview.input = child(body, L"STATIC", themeInfo(view.theme).name, SS_OWNERDRAW, firstRowId);
        preview.height = 142;
        rows.push_back(std::move(preview));
        top = 166;
        std::vector<ThemeGroup> groups;
        themeGroups(page, groups);
        const auto& automatic = *groups.front().options.front();
        auto isCurrent = [&](const SettingControl* option) {
            return automatic.checked ? option->label == themeInfo(view.theme).name : option->checked;
        };
        int active = 1;
        const SettingControl* current = nullptr;
        for (int i = 1; i < static_cast<int>(groups.size()); ++i) {
            auto match = std::find_if(groups[i].options.begin(), groups[i].options.end(), isCurrent);
            if (match != groups[i].options.end()) {
                active = i;
                current = *match;
                if (i == preferredThemeGroup)
                    break;
            }
        }
        Row follow;
        follow.input =
            child(body, L"BUTTON", automatic.label.c_str(), WS_TABSTOP | BS_AUTOCHECKBOX | BS_NOTIFY,
                  firstRowId + static_cast<int>(rows.size()));
        setFont(follow.input, regular);
        SendMessageW(follow.input, BM_SETCHECK, automatic.checked ? BST_CHECKED : BST_UNCHECKED, 0);
        follow.actions.push_back(automatic.checked && current ? current->activate : automatic.activate);
        follow.top = top;
        follow.height = 32;
        top += 48;
        rows.push_back(std::move(follow));

        std::vector<SettingControl> categories;
        for (int i = 1; i < static_cast<int>(groups.size()); ++i) {
            auto name = groups[i].name;
            if (name == L"春季" || name == L"夏季" || name == L"秋季" || name == L"冬季")
                name += L"节气";
            categories.push_back({name, ControlType::action,
                                  [this, i, choose = groups[i].options.front()->activate] {
                                      preferredThemeGroup = i;
                                      choose();
                                  },
                                  i == active});
        }
        combo(L"主题分类", categories);
        if (groups[active].options.size() > 1) {
            std::vector<SettingControl> choices;
            for (const auto* option : groups[active].options) {
                choices.push_back(*option);
                choices.back().checked = isCurrent(option);
            }
            combo(L"节日或节气", choices);
        }
    } else {
        for (const auto& control : page.children) {
            if (control.type == ControlType::choice) {
                combo(control.label, control.children);
                continue;
            }
            Row row;
            bool toggle = control.type == ControlType::toggle;
            row.input = child(body, L"BUTTON", control.label.c_str(),
                              WS_TABSTOP | BS_NOTIFY | (toggle ? BS_AUTOCHECKBOX : BS_PUSHBUTTON),
                              firstRowId + static_cast<int>(rows.size()));
            setFont(row.input, regular);
            if (toggle)
                SendMessageW(row.input, BM_SETCHECK, control.checked ? BST_CHECKED : BST_UNCHECKED, 0);
            EnableWindow(row.input, control.enabled);
            row.actions.push_back(control.activate);
            row.top = top;
            row.height = 32;
            top += 43;
            rows.push_back(std::move(row));
        }
    }
    contentHeight = px(top + 8, dpi);
}
void SettingsPanel::layout() {
    if (!body)
        return;
    RECT r;
    GetClientRect(window, &r);
    int rail = px(r.right >= px(590, dpi) ? 154 : 118, dpi);
    int pad = px(r.right >= px(590, dpi) ? 26 : 14, dpi);
    int start = rail + pad;
    int width = std::max(1, int(r.right) - start - pad);
    int top = px(76, dpi);
    MoveWindow(brand, px(16, dpi), px(15, dpi), rail - px(20, dpi), px(40, dpi), TRUE);
    MoveWindow(nav, px(5, dpi), top, rail - px(10, dpi), std::max(1, int(r.bottom) - top), TRUE);
    MoveWindow(heading, start, px(14, dpi), width, px(48, dpi), TRUE);
    MoveWindow(body, start, top, width, std::max(1, int(r.bottom) - top - px(12, dpi)), TRUE);
    scroll(offset);
}
void SettingsPanel::scroll(int position) {
    RECT r;
    GetClientRect(body, &r);
    SCROLLINFO si{sizeof(si), SIF_RANGE | SIF_PAGE | SIF_POS};
    si.nMax = std::max(0, contentHeight - 1);
    si.nPage = std::max(1L, r.bottom);
    si.nPos = position;
    offset = SetScrollInfo(body, SB_VERT, &si, TRUE);
    GetClientRect(body, &r);
    int width = std::max(1L, r.right - px(2, dpi));
    for (auto& row : rows) {
        int y = px(row.top, dpi) - offset, h = px(row.height, dpi);
        if (row.label) {
            int inputWidth = std::min(px(224, dpi), width / 2);
            MoveWindow(row.label, 0, y, width - inputWidth - px(6, dpi), h, TRUE);
            MoveWindow(row.input, width - inputWidth, y + px(4, dpi), inputWidth, px(250, dpi), TRUE);
        } else {
            bool button = (GetWindowLongPtrW(row.input, GWL_STYLE) & BS_TYPEMASK) == BS_PUSHBUTTON;
            int w = !row.actions.empty() && button ? std::min(width, px(228, dpi)) : width;
            MoveWindow(row.input, 0, y, w, h, TRUE);
        }
    }
}
void SettingsPanel::drawPreview(const DRAWITEMSTRUCT& draw) {
    HDC dc = draw.hDC;
    RECT r = draw.rcItem;
    const auto& theme = themeInfo(view.theme);
    auto tint = [](uint32_t color, int shift) { return BYTE((5 * 255 + ((color >> shift) & 255)) / 6); };
    fill(dc, r, RGB(tint(theme.color, 16), tint(theme.color, 8), tint(theme.color, 0)));
    int imageWidth = (r.right - r.left) * 57 / 100;
    int height = r.bottom - r.top;
    if (thumbnailTheme != view.theme) {
        if (thumbnail)
            DeleteObject(thumbnail);
        thumbnail = themeThumbnail(dc, view.theme);
        thumbnailTheme = view.theme;
    }
    if (thumbnail && imageWidth > 0 && height > 0) {
        HDC source = CreateCompatibleDC(dc);
        auto previous = SelectObject(source, thumbnail);
        BITMAP image{};
        GetObjectW(thumbnail, sizeof(image), &image);
        int sw = std::min<int>(image.bmWidth, MulDiv(image.bmHeight, imageWidth, height));
        int sh = std::min<int>(image.bmHeight, MulDiv(image.bmWidth, height, imageWidth));
        int saved = SaveDC(dc);
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, nullptr);
        StretchBlt(dc, r.right - imageWidth, r.top, imageWidth, height, source, (image.bmWidth - sw) / 2,
                   (image.bmHeight - sh) / 2, sw, sh, SRCCOPY);
        RestoreDC(dc, saved);
        SelectObject(source, previous);
        DeleteDC(source);
    }
    int saved = SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink);
    r.left += px(18, dpi);
    r.top += px(22, dpi);
    r.right -= imageWidth;
    SelectObject(dc, regular);
    DrawTextW(dc, L"当前桌面", -1, &r, DT_SINGLELINE | DT_NOPREFIX);
    r.top += px(24, dpi);
    SelectObject(dc, title);
    DrawTextW(dc, theme.name, -1, &r, DT_SINGLELINE | DT_NOPREFIX);
    r.top += px(40, dpi);
    SelectObject(dc, regular);
    DrawTextW(dc, theme.procession, -1, &r, DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    RestoreDC(dc, saved);
}
LRESULT SettingsPanel::message(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case SettingsWeb::actionMessage:
        web.activate(static_cast<unsigned>(wp), static_cast<unsigned>(lp));
        return 0;
    case WM_CREATE:
        dpi = GetDpiForWindow(window);
        brand = child(window, L"STATIC", L"SnowTale", SS_CENTERIMAGE);
        nav = child(window, L"LISTBOX", L"设置分类",
                    WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_HASSTRINGS | LBS_OWNERDRAWFIXED |
                        LBS_NOINTEGRALHEIGHT,
                    navigationId);
        heading = child(window, L"STATIC", L"", SS_CENTERIMAGE);
        body = CreateWindowExW(WS_EX_CONTROLPARENT, L"STATIC", L"",
                               WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_VSCROLL, 0, 0, 0, 0, window,
                               nullptr, GetModuleHandleW(nullptr), nullptr);
        SetWindowSubclass(body, bodyProc, 1, 0);
        fonts();
        rebuild();
        return 0;
    case WM_TIMER:
        if (wp == SettingsWeb::startupTimer) { web.timeout(); return 0; }
        break;
    case WM_SIZE:
        web.resize();
        layout();
        InvalidateRect(window, nullptr, TRUE);
        return 0;
    case WM_GETMINMAXINFO: {
        auto* size = reinterpret_cast<MINMAXINFO*>(lp);
        size->ptMinTrackSize = {px(452, dpi), px(300, dpi)};
        return 0;
    }
    case WM_DPICHANGED: {
        dpi = HIWORD(wp);
        RECT r = *reinterpret_cast<RECT*>(lp);
        fonts();
        SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER);
        if (!web.loading() && !web.visible()) selectPage();
        return 0;
    }
    case WM_ERASEBKGND: {
        HDC dc = reinterpret_cast<HDC>(wp);
        RECT r;
        GetClientRect(window, &r);
        if (web.loading()) {
            fill(dc, r, RGB(245,246,242));
            const int pad = px(28, dpi);
            RECT blocks[] = {{pad,pad,r.right-pad,pad+px(36,dpi)},
                             {pad,pad+px(70,dpi),r.right-pad,pad+px(244,dpi)}};
            for (const auto& block : blocks) fill(dc, block, RGB(225,233,227));
            return 1;
        }
        fill(dc, r, paper);
        r.right = px(r.right >= px(590, dpi) ? 154 : 118, dpi);
        fill(dc, r, mist);
        return 1;
    }
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wp);
        HWND ctl = reinterpret_cast<HWND>(lp);
        COLORREF bg = ctl == nav || ctl == brand ? mist : paper;
        SetBkColor(dc, bg);
        SetTextColor(dc, ink);
        SetDCBrushColor(dc, bg);
        return reinterpret_cast<LRESULT>(GetStockObject(DC_BRUSH));
    }
    case WM_DRAWITEM: {
        const auto& d = *reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (d.hwndItem != nav) {
            drawPreview(d);
        } else if (d.itemID != UINT(-1) && d.itemData < std::size(navNames)) {
            bool active = (d.itemState & ODS_SELECTED) != 0;
            RECT r = d.rcItem;
            fill(d.hDC, r, active ? selection : mist);
            if (active) {
                RECT mark{r.left, r.top + px(9, dpi), r.left + px(3, dpi), r.bottom - px(9, dpi)};
                fill(d.hDC, mark, accent);
            }
            SetBkMode(d.hDC, TRANSPARENT);
            SetTextColor(d.hDC, active ? accent : ink);
            r.left += px(12, dpi);
            DrawTextW(d.hDC, navNames[d.itemData], -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
            if ((d.itemState & ODS_FOCUS) && !(d.itemState & ODS_NOFOCUSRECT))
                DrawFocusRect(d.hDC, &d.rcItem);
        }
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), event = HIWORD(wp);
        if (id == navigationId && event == LBN_SELCHANGE) {
            int i = static_cast<int>(SendMessageW(nav, LB_GETCURSEL, 0, 0));
            selected = static_cast<Page>(SendMessageW(nav, LB_GETITEMDATA, i, 0));
            offset = 0;
            selectPage();
        } else if (id >= firstRowId && size_t(id - firstRowId) < rows.size()) {
            const auto& row = rows[id - firstRowId];
            if (event == CBN_SETFOCUS || event == BN_SETFOCUS) {
                RECT r;
                GetClientRect(body, &r);
                int y = px(row.top, dpi), end = y + px(row.height, dpi);
                if (y < offset)
                    scroll(y);
                else if (end > offset + r.bottom)
                    scroll(end - r.bottom);
            }
            if ((!row.label && event == BN_CLICKED) || (row.label && event == CBN_SELCHANGE)) {
                int i = row.label ? static_cast<int>(SendMessageW(row.input, CB_GETCURSEL, 0, 0)) : 0;
                if (i >= 0 && size_t(i) < row.actions.size()) {
                    auto invoke = row.actions[i];
                    invoke();
                    apply();
                }
            }
        } else if (id == IDCANCEL)
            DestroyWindow(window);
        return 0;
    }
    case WM_MOUSEWHEEL:
        scroll(offset - GET_WHEEL_DELTA_WPARAM(wp) * px(52, dpi) / WHEEL_DELTA);
        return 0;
    case WM_VSCROLL: {
        SCROLLINFO si{sizeof(si), SIF_ALL};
        GetScrollInfo(body, SB_VERT, &si);
        int to = offset;
        switch (LOWORD(wp)) {
        case SB_LINEUP:
            to -= px(28, dpi);
            break;
        case SB_LINEDOWN:
            to += px(28, dpi);
            break;
        case SB_PAGEUP:
            to -= si.nPage;
            break;
        case SB_PAGEDOWN:
            to += si.nPage;
            break;
        case SB_THUMBPOSITION:
        case SB_THUMBTRACK:
            to = si.nTrackPos;
            break;
        case SB_TOP:
            to = 0;
            break;
        case SB_BOTTOM:
            to = si.nMax;
            break;
        }
        scroll(to);
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && body)
            refresh();
        break;
    case updateView:
        rebuild();
        return 0;
    case WM_DESTROY:
        web.close();
        break;
    case WM_NCDESTROY: {
        auto result = DefWindowProcW(window, msg, wp, lp);
        window = nav = body = heading = brand = nullptr;
        rows.clear();
        pending = false;
        for (auto f : {regular, title, wordmark})
            DeleteObject(f);
        regular = title = wordmark = nullptr;
        if (thumbnail)
            DeleteObject(thumbnail);
        thumbnail = nullptr;
        thumbnailTheme = ThemeId::Count;
        return result;
    }
    }
    return DefWindowProcW(window, msg, wp, lp);
}
