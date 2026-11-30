#include "settings.hpp"
#include "media.hpp"
#include <algorithm>
#include <cwchar>

namespace {
constexpr wchar_t section[] = L"SnowTale";
constexpr wchar_t legacyKey[] = L"Software\\SnowTale.Win64";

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
                            {L"StartupTouched", &Settings::startupTouched, 0, 1},
                            {L"Idle", &Settings::idleSeconds, 0, 600}};

template <typename State, typename Visitor>
void visitSettings(State& s, Visitor visit) {
    for (const auto& f : fields)
        visit(f.key, s.*f.value, f.min, f.max);
    for (size_t i = 0; i < s.counts.size(); ++i)
        visit((L"Buddy" + std::to_wstring(i)).c_str(), s.counts[i], 0, 3);
}

const std::filesystem::path& settingsPath() {
    static const auto file = dataDir() / L"settings.ini";
    return file;
}

bool importLegacySettings(Settings& s) {
    HKEY key;
    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, legacyKey, 0, KEY_QUERY_VALUE, &key);
    if (status != ERROR_SUCCESS)
        return status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
    if (RegGetValueW(key, nullptr, L"Flakes", RRF_RT_REG_DWORD, nullptr, nullptr, nullptr) == ERROR_SUCCESS)
        s.theme = int(ThemeId::Christmas); // Snow-only releases had no Theme value.
    visitSettings(s, [&](const wchar_t* name, int& value, int low, int high) {
        int saved;
        DWORD bytes = sizeof(saved);
        if (RegGetValueW(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &saved, &bytes) == ERROR_SUCCESS)
            value = std::clamp(saved, low, high);
    });
    RegCloseKey(key);
    return true;
}

bool writeSettings(const Settings& s, DWORD moveFlags) {
    std::wstring entries;
    visitSettings(s, [&](const wchar_t* name, int value, int, int) {
        entries += name;
        entries += L'=';
        entries += std::to_wstring(value);
        entries += L'\0';
    });

    // Publish a complete INI on the same volume. A failed save leaves the previous file intact.
    wchar_t temp[MAX_PATH];
    if (!GetTempFileNameW(dataDir().c_str(), L"snt", 0, temp))
        return false;
    if (WritePrivateProfileSectionW(section, entries.c_str(), temp) &&
        MoveFileExW(temp, settingsPath().c_str(), moveFlags | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(temp);
    return false;
}

} // namespace

bool saveSettings(const Settings& s) {
    return writeSettings(s, MOVEFILE_REPLACE_EXISTING);
}

bool loadSettings(Settings& s) {
    std::error_code error;
    std::filesystem::create_directories(dataDir(), error);
    if (error)
        return false;
    auto openFile = [] {
        return CreateFileW(settingsPath().c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    };
    HANDLE file = openFile();
    if (file == INVALID_HANDLE_VALUE) {
        if (GetLastError() != ERROR_FILE_NOT_FOUND)
            return false;
        Settings initial;
        if (!importLegacySettings(initial))
            return false;
        if (writeSettings(initial, 0)) {
            s = initial;
            return true;
        }
        // Another initializer may have published the file first.
        file = openFile();
        if (file == INVALID_HANDLE_VALUE)
            return false;
    }
    visitSettings(s, [&](const wchar_t* name, int& value, int low, int high) {
        wchar_t text[32];
        if (GetPrivateProfileStringW(section, name, L"", text, static_cast<DWORD>(std::size(text)),
                                     settingsPath().c_str())) {
            wchar_t* end;
            long saved = std::wcstol(text, &end, 10);
            if (end != text && !*end)
                value = static_cast<int>(std::clamp(saved, long(low), long(high)));
        }
    });
    CloseHandle(file);
    return true;
}
