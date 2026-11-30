#include "settings_web.hpp"
#include "media.hpp"
#include "settings_panel.hpp"
#include <objbase.h>
#include <objidl.h>
#include <WebView2.h>
#include <cwchar>
#include <fstream>
#include <gdiplus.h>
#include <vector>
#include <wincrypt.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;
namespace
{
constexpr wchar_t pageUrl[] = L"https://settings.snowtale.local/index.html";
template <class I, class F, class... Args> class Handler final : public I
{
  public:
    Handler(const IID &id, F f) : iid(id), invoke(std::move(f))
    {
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **p) override
    {
        if (!p)
            return E_POINTER;
        *p = nullptr;
        if (id != IID_IUnknown && id != iid)
            return E_NOINTERFACE;
        *p = static_cast<I *>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override
    {
        return InterlockedIncrement(&refs);
    }
    ULONG STDMETHODCALLTYPE Release() override
    {
        LONG count = InterlockedDecrement(&refs);
        if (!count)
            delete this;
        return count;
    }
    HRESULT STDMETHODCALLTYPE Invoke(Args... args) override
    {
        return invoke(args...);
    }

  private:
    LONG refs = 1;
    IID iid;
    F invoke;
};
template <class I, class F, class... Args>
ComPtr<I> handler(const IID &iid, F f, HRESULT (STDMETHODCALLTYPE I::*)(Args...))
{
    ComPtr<I> result;
    result.Attach(new Handler<I, F, Args...>(iid, std::move(f)));
    return result;
}
#define EVENT(I, ...) handler(IID_##I, __VA_ARGS__, &I::Invoke)

std::wstring quote(const std::wstring &s)
{
    std::wstring out = L"\"";
    for (wchar_t c : s)
    {
        if (c == L'"' || c == L'\\')
            out += L'\\';
        if (c >= 32)
            out += c;
    }
    return out + L"\"";
}
std::wstring sceneImage(ThemeId theme)
{
    HDC dc = GetDC(nullptr);
    HBITMAP bmp = themeThumbnail(dc, theme);
    ReleaseDC(nullptr, dc);
    if (!bmp)
        return {};
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    std::wstring data;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) == Gdiplus::Ok)
    {
        {
            Gdiplus::Bitmap image(bmp, nullptr);
            ComPtr<IStream> stream;
            const CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
            if (SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
                image.Save(stream.Get(), &png, nullptr) == Gdiplus::Ok)
            {
                HGLOBAL memory{};
                STATSTG info{};
                if (SUCCEEDED(GetHGlobalFromStream(stream.Get(), &memory)) &&
                    SUCCEEDED(stream->Stat(&info, STATFLAG_NONAME)))
                {
                    auto bytes = static_cast<const BYTE *>(GlobalLock(memory));
                    DWORD n = 0, flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
                    if (bytes && CryptBinaryToStringW(bytes, info.cbSize.LowPart, flags, nullptr, &n))
                    {
                        data.resize(n);
                        if (CryptBinaryToStringW(bytes, info.cbSize.LowPart, flags, data.data(), &n))
                            data.resize(n);
                        else
                            data.clear();
                    }
                    if (bytes)
                        GlobalUnlock(memory);
                }
            }
        }
        Gdiplus::GdiplusShutdown(token);
    }
    DeleteObject(bmp);
    return data;
}
bool ownedProfile(const fs::path &folder)
{
    std::error_code ec;
    if (fs::create_directory(folder, ec))
    {
        std::ofstream marker(folder / L".snowtale");
        marker << "SnowTale settings browser\n";
        return marker.good();
    }
    return !ec && fs::is_regular_file(folder / L".snowtale", ec);
}
} // namespace

struct SettingsWeb::State : std::enable_shared_from_this<State>
{
    HWND window{};
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> browser;
    std::function<SettingsView()> read;
    std::function<void()> apply;
    Presenter present;
    bool ready = false, failed = false;
    unsigned generation = 0;
    std::vector<std::function<void()>> actions;
    std::wstring last;
    void resize()
    {
        RECT r{};
        if (window && controller && GetClientRect(window, &r))
            controller->put_Bounds(r);
    }
    void native()
    {
        if (!window)
            return;
        ready = false;
        failed = true;
        KillTimer(window, SettingsWeb::startupTimer);
        if (controller)
            controller->put_IsVisible(FALSE);
        present(false);
    }
    std::wstring node(const SettingControl &c)
    {
        std::wstring s = L"{\"name\":" + quote(c.label) + L",\"type\":" + std::to_wstring(int(c.type));
        if (c.checked)
            s += L",\"on\":true";
        if (!c.enabled)
            s += L",\"disabled\":true";
        if (c.activate && c.enabled)
        {
            s += L",\"id\":" + std::to_wstring(actions.size());
            actions.push_back(c.activate);
        }
        s += L",\"items\":[";
        for (size_t i = 0; i < c.children.size(); ++i)
        {
            if (i)
                s += L',';
            s += node(c.children[i]);
        }
        return s + L"]}";
    }
    void publish(bool force = false)
    {
        if (!ready || !window || !browser)
            return;
        auto view = read();
        actions.clear();
        std::wstring s = L"\"theme\":" + std::to_wstring(int(view.theme)) + L",\"pages\":[";
        for (size_t i = 0; i < view.pages.size(); ++i)
        {
            if (i)
                s += L',';
            s += node(view.pages[i]);
        }
        s += L"],\"catalog\":[";
        for (int i = 0; i < int(ThemeId::Count); ++i)
        {
            auto &t = themeInfo(ThemeId(i));
            if (i)
                s += L',';
            s += L"[" + quote(t.name) + L"," + quote(t.ornament) + L"," + quote(t.procession) + L"," +
                 std::to_wstring(int(t.season)) + L"]";
        }
        s += L"]}";
        if (s == last && !force)
            return;
        last = s;
        browser->PostWebMessageAsJson(
            (L"{\"kind\":\"state\",\"rev\":" + std::to_wstring(++generation) + L"," + s).c_str());
    }
    void receive(const wchar_t *msg)
    {
        if (failed)
            return;
        if (wcscmp(msg, L"ready") == 0)
        {
            KillTimer(window, SettingsWeb::startupTimer);
            ready = true;
            present(true);
            controller->put_IsVisible(TRUE);
            resize();
            controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            publish(true);
        }
        else if (wcscmp(msg, L"close") == 0)
        {
            PostMessageW(window, WM_CLOSE, 0, 0);
        }
        else
        {
            unsigned rev = 0, id = 0;
            wchar_t extra;
            if (swscanf(msg, L"art:%u%lc", &id, &extra) == 1 && id < unsigned(ThemeId::Count))
            {
                auto data = sceneImage(ThemeId(id));
                browser->PostWebMessageAsJson(
                    (L"{\"kind\":\"art\",\"id\":" + std::to_wstring(id) + L",\"data\":\"" + data + L"\"}")
                        .c_str());
            }
            else if (swscanf(msg, L"set:%u:%u%lc", &rev, &id, &extra) == 2)
            {
                // Native actions may open a modal file picker. Leave the WebView callback first.
                PostMessageW(window, SettingsWeb::actionMessage, rev, id);
            }
        }
    }
    void attach(ICoreWebView2Controller *c)
    {
        controller = c;
        controller->put_IsVisible(FALSE);
        if (FAILED(c->get_CoreWebView2(&browser)))
            return native();
        ComPtr<ICoreWebView2_3> v3;
        if (FAILED(
                browser->QueryInterface(IID_ICoreWebView2_3, reinterpret_cast<void **>(v3.GetAddressOf()))) ||
            FAILED(v3->SetVirtualHostNameToFolderMapping(L"settings.snowtale.local",
                                                         (dataDir() / L"interface").c_str(),
                                                         COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS)))
            return native();
        ComPtr<ICoreWebView2Settings> prefs;
        if (SUCCEEDED(browser->get_Settings(&prefs)))
        {
            prefs->put_AreDefaultContextMenusEnabled(FALSE);
            prefs->put_AreDevToolsEnabled(FALSE);
            prefs->put_IsStatusBarEnabled(FALSE);
            prefs->put_AreHostObjectsAllowed(FALSE);
        }
        auto weak = weak_from_this();
        EventRegistrationToken token{};
        browser->add_NavigationStarting(EVENT(ICoreWebView2NavigationStartingEventHandler,
                                              [](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *a) {
                                                  LPWSTR uri{};
                                                  a->get_Uri(&uri);
                                                  a->put_Cancel(!uri || wcscmp(uri, pageUrl) != 0);
                                                  CoTaskMemFree(uri);
                                                  return S_OK;
                                              })
                                            .Get(),
                                        &token);
        browser->add_NewWindowRequested(EVENT(ICoreWebView2NewWindowRequestedEventHandler,
                                              [](ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *a) {
                                                  a->put_Handled(TRUE);
                                                  return S_OK;
                                              })
                                            .Get(),
                                        &token);
        browser->add_WebMessageReceived(
            EVENT(ICoreWebView2WebMessageReceivedEventHandler,
                  [weak](ICoreWebView2 *, ICoreWebView2WebMessageReceivedEventArgs *a) {
                      LPWSTR source{}, message{};
                      if (auto self = weak.lock(); self && self->window && SUCCEEDED(a->get_Source(&source)) &&
                                                   source && wcscmp(source, pageUrl) == 0 &&
                                                   SUCCEEDED(a->TryGetWebMessageAsString(&message)) && message)
                          self->receive(message);
                      CoTaskMemFree(source);
                      CoTaskMemFree(message);
                      return S_OK;
                  })
                .Get(),
            &token);
        browser->add_ProcessFailed(EVENT(ICoreWebView2ProcessFailedEventHandler,
                                         [weak](ICoreWebView2 *, ICoreWebView2ProcessFailedEventArgs *) {
                                             if (auto self = weak.lock())
                                                 self->native();
                                             return S_OK;
                                         })
                                       .Get(),
                                   &token);
        resize();
        if (FAILED(browser->Navigate(pageUrl)))
            native();
    }
};

void SettingsWeb::open(HWND w, std::function<SettingsView()> read, std::function<void()> apply,
                       Presenter present)
{
    close();
    auto folder = dataDir() / L"settings-browser";
    static HMODULE loader = LoadLibraryExW((dataDir() / L"WebView2Loader.dll").c_str(), nullptr,
                                           LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto create = loader ? reinterpret_cast<decltype(&CreateCoreWebView2EnvironmentWithOptions)>(
                               GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions"))
                         : nullptr;
    if (!create || !ownedProfile(folder))
        return;
    state = std::make_shared<State>();
    state->window = w;
    state->read = std::move(read);
    state->apply = std::move(apply);
    state->present = std::move(present);
    auto weak = std::weak_ptr<State>(state);
    state->present(true);
    SetTimer(w, startupTimer, 12000, nullptr);
    HRESULT start = create(
        nullptr, folder.c_str(), nullptr,
        EVENT(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, [weak](
                                                                              HRESULT hr,
                                                                              ICoreWebView2Environment *env) {
            auto s = weak.lock();
            if (!s || !s->window || s->failed)
                return S_OK;
            if (FAILED(hr) || !env)
            {
                s->native();
                return S_OK;
            }
            HRESULT creating = env->CreateCoreWebView2Controller(
                s->window, EVENT(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                                 [weak](HRESULT result, ICoreWebView2Controller *c) {
                                     auto current = weak.lock();
                                     if (current && current->window && !current->failed)
                                     {
                                         if (SUCCEEDED(result) && c)
                                             current->attach(c);
                                         else
                                             current->native();
                                     }
                                     else if (c)
                                         c->Close();
                                     return S_OK;
                                 })
                               .Get());
            if (FAILED(creating))
                s->native();
            return S_OK;
        }).Get());
    if (FAILED(start))
        state->native();
}
bool SettingsWeb::loading() const
{
    return state && !state->ready && !state->failed;
}
void SettingsWeb::activate(unsigned revision, unsigned index)
{
    auto current = state;
    if (!current || !current->ready)
        return;
    if (revision != current->generation || index >= current->actions.size())
    {
        current->publish(true);
        return;
    }
    auto action = current->actions[index];
    action();
    if (current->window)
        current->apply();
}
void SettingsWeb::timeout()
{
    if (loading())
        state->native();
}
void SettingsWeb::resize()
{
    if (state)
        state->resize();
}
void SettingsWeb::refresh()
{
    if (state)
        state->publish();
}
bool SettingsWeb::visible() const
{
    return state && state->ready;
}
void SettingsWeb::close()
{
    if (!state)
        return;
    KillTimer(state->window, startupTimer);
    state->window = nullptr;
    if (state->controller)
        state->controller->Close();
    state.reset();
}
