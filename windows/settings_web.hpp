#pragma once
#include <functional>
#include <memory>
#include <windows.h>

struct SettingsView;

// The native panel remains available on machines without the Evergreen runtime.
class SettingsWeb
{
  public:
    using Presenter = std::function<void(bool)>;
    void open(HWND window, std::function<SettingsView()> read, std::function<void()> apply, Presenter present);
    void resize();
    void refresh();
    void close();
    bool visible() const;
    bool loading() const;
    void timeout();
    void activate(unsigned revision, unsigned index);
    static constexpr UINT actionMessage = WM_APP + 27;
    static constexpr UINT_PTR startupTimer = 91;

  private:
    struct State;
    std::shared_ptr<State> state;
};
