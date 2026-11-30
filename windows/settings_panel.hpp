#pragma once
#include "themes.hpp"
#include "settings_web.hpp"
#include <windows.h>
#include <array>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

enum class Page { theme, weather, companions, clearing, decorations, media, system, count };
enum class ControlType { group, choice, toggle, action };

struct SettingControl {
    std::wstring label;
    ControlType type = ControlType::group;
    std::function<void()> activate;
    bool checked = false, enabled = true;
    std::vector<SettingControl> children;

    SettingControl& group(std::wstring name);
    void item(std::wstring name, std::function<void()> action, bool selected = false, bool available = true);
    void toggle(const wchar_t* name, int& field);
    void choices(const wchar_t* name, int& field,
                 std::initializer_list<std::pair<int, const wchar_t*>> values);
};

struct SettingsView {
    ThemeId theme;
    std::array<SettingControl, static_cast<size_t>(Page::count)> pages;
    SettingControl& page(Page id) { return pages[static_cast<size_t>(id)]; }
};

class SettingsPanel {
  public:
    void open(HINSTANCE instance, std::function<SettingsView()> read, std::function<void()> apply);
    void refresh();
    HWND handle() const { return window; }
    bool navigate(MSG& message);

  private:
    static LRESULT CALLBACK dispatch(HWND, UINT, WPARAM, LPARAM);
    LRESULT message(UINT, WPARAM, LPARAM);
    void rebuild();
    void layout();
    void fonts();
    void selectPage();
    void controls();
    void scroll(int position);
    void drawPreview(const DRAWITEMSTRUCT& draw);

    HWND window = nullptr, nav = nullptr, heading = nullptr, brand = nullptr, body = nullptr;
    HFONT regular = nullptr, title = nullptr, wordmark = nullptr;
    int dpi = 96, offset = 0, contentHeight = 0, preferredThemeGroup = -1;
    Page selected = Page::theme;
    std::function<SettingsView()> read;
    std::function<void()> apply;
    SettingsView view{};
    struct Row {
        HWND label = nullptr, input = nullptr;
        int top = 0, height = 0;
        std::vector<std::function<void()>> actions;
    };
    std::vector<Row> rows;
    SettingsWeb web;
    HBITMAP thumbnail = nullptr;
    ThemeId thumbnailTheme = ThemeId::Count;
    bool pending = false;
};
