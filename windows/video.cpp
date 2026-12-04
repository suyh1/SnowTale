#include "video.hpp"
#include <ole2.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <servprov.h>
#include "ia2.hpp"
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cwctype>
#include <mutex>
#include <map>
#include <optional>
#include <string>
#include <thread>

namespace {
using Microsoft::WRL::ComPtr;
struct Surface {
    VideoWindow owner;
    RECT area;
};
using Stack = std::vector<VideoWindow>;

std::vector<RECT> visibleParts(RECT area, const Stack& stack, size_t index, RECT screen) {
    RECT clipped{};
    if (!IntersectRect(&clipped, &area, &stack[index].frame) || !IntersectRect(&area, &clipped, &screen))
        return {};
    std::vector<RECT> parts{area};
    for (size_t i = 0; i < index && !parts.empty(); ++i) {
        std::vector<RECT> next;
        for (auto p : parts) {
            RECT cut{};
            if (!IntersectRect(&cut, &p, &stack[i].frame)) {
                next.push_back(p);
                continue;
            }
            for (RECT strip :
                 {RECT{p.left, p.top, p.right, cut.top}, RECT{p.left, cut.bottom, p.right, p.bottom},
                  RECT{p.left, cut.top, cut.left, cut.bottom}, RECT{cut.right, cut.top, p.right, cut.bottom}})
                if (!IsRectEmpty(&strip))
                    next.push_back(strip);
        }
        parts.swap(next);
    }
    return parts;
}

RECT clientPixels(HWND w) {
    RECT r{};
    if (GetClientRect(w, &r))
        MapWindowPoints(w, nullptr, reinterpret_cast<POINT*>(&r), 2);
    return r;
}
std::wstring windowClassOf(HWND w) {
    wchar_t name[160]{};
    GetClassNameW(w, name, 160);
    return name;
}
bool browserProcess(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process)
        return false;
    wchar_t path[32768];
    DWORD size = DWORD(std::size(path));
    BOOL ok = QueryFullProcessImageNameW(process, 0, path, &size);
    CloseHandle(process);
    if (!ok)
        return false;
    const wchar_t* last = wcsrchr(path, L'\\');
    const wchar_t* name = last ? last + 1 : path;
    for (const wchar_t* exe :
         {L"chrome.exe", L"msedge.exe", L"brave.exe", L"firefox.exe", L"opera.exe", L"vivaldi.exe",
          L"chromium.exe", L"360se.exe", L"360chrome.exe", L"QQBrowser.exe"})
        if (_wcsicmp(name, exe) == 0)
            return true;
    return false;
}
bool renderer(const std::wstring& cls) {
    return cls == L"mpv" || cls == L"WMPVideoWindow" || cls == L"VideoRenderer" ||
           cls == L"ActiveMovie Window" || cls.rfind(L"VLC video output", 0) == 0 ||
           cls.rfind(L"VLC videowindow", 0) == 0;
}
BOOL CALLBACK renderedChild(HWND w, LPARAM data) {
    if (IsWindowVisible(w) && renderer(windowClassOf(w)))
        reinterpret_cast<std::vector<RECT>*>(data)->push_back(clientPixels(w));
    return TRUE;
}
std::wstring takeText(BSTR text) {
    std::wstring value = text ? text : L"";
    SysFreeString(text);
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t c) { return wchar_t(std::towlower(c)); });
    return value;
}
bool playerClass(const std::wstring& classes) {
    size_t pos = 0;
    while (pos < classes.size()) {
        size_t end = classes.find(L' ', pos);
        auto word = classes.substr(pos, end - pos);
        if (word == L"html5-main-video" || word == L"html5-video-container" || word == L"vjs-tech" ||
            word == L"jw-video" || word == L"dplayer-video" || word == L"bpx-player-video-wrap" ||
            word == L"bpx-player-video-area" || word == L"bpx-player-video-perch" ||
            word == L"live-player-mounter" ||
            word == L"mediaplayerelement" || word == L"mediaplayerpresenter" || word == L"mediaelement" ||
            word == L"videooverlaywindowviews")
            return true;
        if (end == std::wstring::npos)
            break;
        pos = end + 1;
    }
    return false;
}

// Chromium assigns the same accessibility node ID to a UIA element and its IAccessible2
// counterpart. Resolve the actual HTML tag so a muted or completely still video works too.
PROPERTYID browserNodeId() {
    ComPtr<IUIAutomationRegistrar> registrar;
    if (FAILED(CoCreateInstance(__uuidof(CUIAutomationRegistrar), nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&registrar))))
        return 0;
    UIAutomationPropertyInfo info{
        {0xcc7eeb32, 0x4b62, 0x4f4c, {0xaf, 0xf6, 0x1c, 0x2e, 0x57, 0x52, 0xad, 0x8e}},
        L"UniqueId",
        UIAutomationType_String};
    PROPERTYID id = 0;
    registrar->RegisterProperty(&info, &id);
    return id;
}

BOOL CALLBACK collectWebRoots(HWND child, LPARAM args) {
    if (IsWindowVisible(child) && windowClassOf(child) == L"Chrome_RenderWidgetHostHWND")
        reinterpret_cast<std::vector<HWND>*>(args)->push_back(child);
    return TRUE;
}

template <class T> ComPtr<T> accessibleService(IUnknown* object, REFIID iid) {
    ComPtr<IServiceProvider> provider;
    ComPtr<T> node;
    if (object && SUCCEEDED(object->QueryInterface(IID_PPV_ARGS(&provider))))
        provider->QueryService(IID_IAccessible, iid, reinterpret_cast<void**>(node.GetAddressOf()));
    return node;
}

struct WebTags {
    explicit WebTags(HWND window) {
        std::vector<HWND> hosts;
        EnumChildWindows(window, collectWebRoots, reinterpret_cast<LPARAM>(&hosts));
        if (hosts.empty())
            hosts.push_back(window);
        for (HWND h : hosts) {
            ComPtr<IAccessible> object;
            if (FAILED(AccessibleObjectFromWindow(h, OBJID_CLIENT, IID_PPV_ARGS(&object))))
                continue;
            auto root = accessibleService<ia2::Accessible>(object.Get(), ia2::accessibleId);
            if (root)
                roots.push_back(root);
        }
    }
    ~WebTags() { SysFreeString(tag); }
    static long elementId(IUIAutomationElement* element, PROPERTYID id) {
        VARIANT key{};
        if (FAILED(element->GetCachedPropertyValue(id, &key)))
            return 0;
        long value = 0;
        if (key.vt == VT_BSTR && key.bstrVal)
            value = wcstol(key.bstrVal, nullptr, 10);
        VariantClear(&key);
        return value;
    }
    std::optional<bool> isVideo(long elementId) const {
        if (!tag || roots.empty())
            return {};
        VARIANT child{};
        child.vt = VT_I4;
        child.lVal = elementId;
        for (auto& root : roots) {
            ComPtr<IDispatch> dispatch;
            if (FAILED(root->get_accChild(child, &dispatch)) || !dispatch)
                continue;
            auto node = accessibleService<ia2::Accessible2>(dispatch.Get(), ia2::accessible2Id);
            if (!node)
                continue;
            VARIANT value{};
            HRESULT status = node->get_attribute(tag, &value);
            std::optional<bool> video;
            if (status == S_OK && value.vt == VT_BSTR && value.bstrVal)
                video = _wcsicmp(value.bstrVal, L"video") == 0;
            VariantClear(&value);
            if (video.has_value())
                return video;
        }
        return {};
    }
    std::vector<ComPtr<ia2::Accessible>> roots;
    BSTR tag = SysAllocString(L"tag");
};

class Detector {
    using Tags = std::map<std::pair<DWORD, long>, bool>;

public:
    Detector() {
        if (FAILED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PPV_ARGS(&uia))))
            return;
        ComPtr<IUIAutomation2> timed;
        if (SUCCEEDED(uia.As(&timed))) {
            timed->put_ConnectionTimeout(650);
            timed->put_TransactionTimeout(850);
        }
        nodeId = browserNodeId();
        uia->CreateTrueCondition(&any);
        doc = type(UIA_DocumentControlTypeId);
        auto group = type(UIA_GroupControlTypeId), pane = type(UIA_PaneControlTypeId),
             custom = type(UIA_CustomControlTypeId);
        ComPtr<IUIAutomationCondition> groups;
        if (group && pane && custom && SUCCEEDED(uia->CreateOrCondition(group.Get(), pane.Get(), &groups)))
            uia->CreateOrCondition(groups.Get(), custom.Get(), &candidates);
        if (SUCCEEDED(uia->CreateCacheRequest(&cache))) {
            if (nodeId)
                cache->AddProperty(nodeId);
            for (auto property :
                 {UIA_BoundingRectanglePropertyId, UIA_IsOffscreenPropertyId, UIA_ClassNamePropertyId,
                  UIA_LocalizedControlTypePropertyId, UIA_ControlTypePropertyId})
                cache->AddProperty(property);
        }
    }
    std::vector<Surface> scan(const Stack& stack, RECT screen, const std::atomic_uint& generation,
                              unsigned pass) {
        std::vector<Surface> surfaces;
        Tags visibleTags;
        for (size_t i = 0; i < stack.size(); ++i) {
            if (generation.load() != pass)
                break;
            const auto& window = stack[i];
            if (visibleParts(window.frame, stack, i, screen).empty())
                continue;
            auto cls = windowClassOf(window.handle);
            std::vector<RECT> native;
            if (renderer(cls))
                native.push_back(clientPixels(window.handle));
            EnumChildWindows(window.handle, renderedChild, reinterpret_cast<LPARAM>(&native));
            for (auto rect : native)
                if (!IsRectEmpty(&rect))
                    surfaces.push_back({window, rect});
            if (!native.empty())
                continue;
            bool browser =
                (cls == L"Chrome_WidgetWin_1" || cls == L"MozillaWindowClass") && browserProcess(window.pid);
            if (browser || cls == L"ApplicationFrameWindow" || cls == L"WinUIDesktopWin32WindowClass")
                probeElements(window, browser, surfaces, visibleTags, generation, pass);
        }
        knownTags.swap(visibleTags);
        return surfaces;
    }

private:
    ComPtr<IUIAutomationCondition> type(int id) {
        ComPtr<IUIAutomationCondition> condition;
        VARIANT v{};
        v.vt = VT_I4;
        v.lVal = id;
        uia->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &condition);
        return condition;
    }
    void probeElements(const VideoWindow& window, bool browser, std::vector<Surface>& surfaces,
                       Tags& visibleTags, const std::atomic_uint& generation, unsigned pass) {
        if (!cache || !doc || !any || !candidates)
            return;
        ComPtr<IUIAutomationElement> root;
        if (FAILED(uia->ElementFromHandle(window.handle, &root)) || !root)
            return;
        ComPtr<IUIAutomationElement> document;
        if (browser)
            root->FindFirst(TreeScope_Descendants, doc.Get(), &document);
        ComPtr<IUIAutomationElementArray> found;
        auto scope = document ? document.Get() : root.Get();
        if (FAILED(scope->FindAllBuildCache(TreeScope_Descendants, candidates.Get(), cache.Get(), &found)) ||
            !found)
            return;
        std::unique_ptr<WebTags> webTags;
        int count = 0;
        found->get_Length(&count);
        RECT viewport = clientPixels(window.handle), documentBounds{};
        if (document && SUCCEEDED(document->get_CurrentBoundingRectangle(&documentBounds)) &&
            !IntersectRect(&viewport, &viewport, &documentBounds))
            return;
        for (int i = 0; i < count && generation.load() == pass; ++i) {
            ComPtr<IUIAutomationElement> e;
            if (FAILED(found->GetElement(i, &e)) || !e)
                continue;
            RECT bounds{}, area{};
            BOOL off = FALSE;
            e->get_CachedIsOffscreen(&off);
            if (off || FAILED(e->get_CachedBoundingRectangle(&bounds)) ||
                !IntersectRect(&area, &bounds, &viewport))
                continue;
            BSTR className = nullptr;
            e->get_CachedClassName(&className);
            if (playerClass(takeText(className))) {
                surfaces.push_back({window, area});
                continue;
            }
            CONTROLTYPEID control = 0;
            e->get_CachedControlType(&control);
            if (document && nodeId && control == UIA_GroupControlTypeId) {
                long id = WebTags::elementId(e.Get(), nodeId);
                if (id < 0) {
                    auto key = std::make_pair(window.pid, id);
                    auto foundTag = knownTags.find(key);
                    std::optional<bool> video;
                    if (foundTag != knownTags.end())
                        video = foundTag->second;
                    else {
                        if (!webTags)
                            webTags = std::make_unique<WebTags>(window.handle);
                        video = webTags->isVideo(id);
                    }
                    if (video.has_value()) {
                        visibleTags.emplace(key, *video);
                        if (*video)
                            surfaces.push_back({window, area});
                        continue;
                    }
                }
            }
            BSTR local = nullptr;
            e->get_CachedLocalizedControlType(&local);
            auto role = takeText(local);
            if (role == L"video" || role == L"video playback" || role == L"视频" || role == L"影片") {
                surfaces.push_back({window, area});
                continue;
            }
            if (!document || control != UIA_GroupControlTypeId)
                continue;
            // Some providers only expose the video group's native playback controls.
            ComPtr<IUIAutomationElement> child;
            if (FAILED(e->FindFirstBuildCache(TreeScope_Children, any.Get(), cache.Get(), &child)) || !child)
                continue;
            BSTR childClass = nullptr;
            CONTROLTYPEID childType = 0;
            child->get_CachedClassName(&childClass);
            child->get_CachedControlType(&childType);
            auto controlClass = takeText(childClass);
            if (childType == UIA_ButtonControlTypeId && (controlClass == L"play" || controlClass == L"pause"))
                surfaces.push_back({window, area});
        }
    }
    ComPtr<IUIAutomation> uia;
    ComPtr<IUIAutomationCondition> any, doc, candidates;
    ComPtr<IUIAutomationCacheRequest> cache;
    PROPERTYID nodeId = 0;
    Tags knownTags;
};
} // namespace

struct VideoAvoidance::Worker {
    std::mutex mutex;
    std::condition_variable wake;
    Stack pending;
    RECT screen{};
    std::vector<Surface> result;
    ULONGLONG next = 0, measured = 0;
    std::atomic_uint generation{0};
    bool ready = false, busy = false, stop = false;
    std::thread thread;
    Worker() : thread([this] { run(); }) {}
    ~Worker() {
        {
            std::lock_guard lock(mutex);
            stop = true;
            ++generation;
        }
        wake.notify_one();
        thread.join();
    }
    void run() {
        auto hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        {
            Detector detector;
            std::unique_lock lock(mutex);
            unsigned seen = generation;
            for (;;) {
                wake.wait(lock, [&] { return stop || ready || generation != seen; });
                if (stop)
                    break;
                seen = generation;
                if (!ready)
                    continue;
                auto stack = std::move(pending);
                auto monitor = screen;
                ready = false;
                busy = true;
                lock.unlock();
                auto rects = detector.scan(stack, monitor, generation, seen);
                lock.lock();
                busy = false;
                if (seen == generation) {
                    result = std::move(rects);
                    measured = GetTickCount64();
                }
            }
        }
        if (SUCCEEDED(hr))
            CoUninitialize();
    }
};
VideoAvoidance::VideoAvoidance() = default;
VideoAvoidance::~VideoAvoidance() = default;
void VideoAvoidance::reset() {
    if (!worker)
        return;
    std::lock_guard lock(worker->mutex);
    if (!worker->next)
        return;
    ++worker->generation;
    worker->next = 0;
    worker->measured = 0;
    worker->ready = false;
    worker->pending.clear();
    worker->result.clear();
    worker->wake.notify_one();
}
std::vector<RECT> VideoAvoidance::update(const Stack& stack, RECT screen, bool battery) {
    if (!worker)
        worker = std::make_unique<Worker>();
    std::vector<Surface> result;
    auto now = GetTickCount64();
    {
        std::lock_guard lock(worker->mutex);
        if (now >= worker->next && !worker->busy && !worker->ready) {
            worker->pending = stack;
            worker->screen = screen;
            worker->ready = true;
            worker->next = now + (battery ? 1100 : 500);
            worker->wake.notify_one();
        }
        if (now - worker->measured < 4000)
            result = worker->result;
    }
    std::vector<RECT> masks;
    for (const auto& s : result) {
        auto owner = std::find_if(stack.begin(), stack.end(), [&](const auto& w) {
            return w.handle == s.owner.handle && w.pid == s.owner.pid;
        });
        if (owner == stack.end())
            continue;
        RECT area = s.area, old = s.owner.frame, cur = owner->frame;
        if (cur.right - cur.left != old.right - old.left || cur.bottom - cur.top != old.bottom - old.top)
            continue;
        OffsetRect(&area, cur.left - old.left, cur.top - old.top);
        for (auto part : visibleParts(area, stack, owner - stack.begin(), screen)) {
            OffsetRect(&part, -screen.left, -screen.top);
            // A player can expose both the video node and an interaction layer at the same bounds.
            if (std::none_of(masks.begin(), masks.end(), [&](const RECT& mask) { return EqualRect(&mask, &part); }))
                masks.push_back(part);
        }
    }
    return masks;
}

bool checkVideoAvoidance() {
    // Chrome can expose only Bilibili's interaction surface while its custom controls hide the video node.
    if (!playerClass(L"bpx-player-video-perch") || !playerClass(L"bpx-player-video-area active") ||
        playerClass(L"bpx-player-primary-area") || playerClass(L"bpx-player-dm-wrap"))
        return false;
    // Bilibili Live exposes the video-sized mount inside a larger column with room info and controls.
    if (!playerClass(L"live-player-mounter h-100") || playerClass(L"player-ctnr left-container") ||
        playerClass(L"web-player-icon-feedback") || playerClass(L"live-player-mounter-placeholder"))
        return false;
    Stack stack{{nullptr, 1, {50, 20, 100, 70}}, {nullptr, 2, {0, 0, 150, 100}}};
    auto parts = visibleParts({10, 10, 125, 90}, stack, 1, {0, 0, 150, 100});
    int visible = 0;
    for (auto p : parts) {
        RECT hit{};
        if (IntersectRect(&hit, &p, &stack[0].frame))
            return false;
        visible += (p.right - p.left) * (p.bottom - p.top);
    }
    return visible == 115 * 80 - 50 * 50 && visibleParts(stack[0].frame, stack, 1, stack[0].frame).empty();
}
