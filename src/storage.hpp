#pragma once
#include <windows.h>
#include <shlobj.h>
#include <string>
#include <cstdint>
#include <cstddef>
namespace paws {
struct Profile {
    wchar_t name[24]{};
    uint32_t pace{}; // zero inherits the group, other values choose relaxed, normal or energetic
    bool valid() const {
        if (pace > 3 || name[23])
            return false;
        for (int i = 0; name[i]; ++i) {
            wchar_t c = name[i];
            if (c < 32 || (c >= 127 && c <= 159) || (c >= 0x2028 && c <= 0x202e) ||
                (c >= 0x2066 && c <= 0x2069) || c == 0x200e || c == 0x200f)
                return false;
            if (IS_HIGH_SURROGATE(c)) {
                if (!IS_LOW_SURROGATE(name[i + 1]))
                    return false;
                ++i;
            } else if (IS_LOW_SURROGATE(c))
                return false;
        }
        return true;
    }
};
struct FocusRules {
    static constexpr int slots = 4, capacity = 64;
    wchar_t apps[slots][capacity]{};
    uint32_t avoid{};
    bool enabled() const {
        for (auto& name : apps)
            if (*name)
                return true;
        return false;
    }
    static bool same(const wchar_t* a, const wchar_t* b) {
        return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
    }
    int invalidSlot() const {
        for (int i = 0; i < slots; i++) {
            const auto& name = apps[i];
            if (name[capacity - 1])
                return i;
            const auto n = wcslen(name);
            for (auto j = n; j < capacity; j++)
                if (name[j])
                    return i;
            if (!n)
                continue;
            if (n < 5 || name[0] == L'.' || name[0] == L' ' || !same(name + n - 4, L".exe") ||
                wcspbrk(name, L"\\/:*?\"<>|") || same(name, L"TinyPaws.exe"))
                return i;
            for (auto c : name) {
                if (!c)
                    break;
                if (c < 32 || (c >= 127 && c <= 160) || c == 0xad || c == 0x61c || c == 0xfeff ||
                    (c >= 0x200b && c <= 0x200f) || (c >= 0x2028 && c <= 0x202f) ||
                    (c >= 0x2060 && c <= 0x206f) || IS_HIGH_SURROGATE(c) || IS_LOW_SURROGATE(c))
                    return i;
            }
            for (int j = 0; j < i; j++)
                if (same(name, apps[j]))
                    return i;
        }
        return -1;
    }
    bool matches(const wchar_t* path) const {
        auto slash = wcsrchr(path, L'\\');
        for (const auto& name : apps)
            if (*name && same(name, slash ? slash + 1 : path))
                return true;
        return false;
    }
    // Called for the foreground window only. Never save the process path or read window contents.
    bool hides(HWND w, DWORD petProcess) const {
        DWORD pid{};
        if (!w || !enabled() || !GetWindowThreadProcessId(w, &pid) || pid == petProcess)
            return false;
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!process)
            return false;
        wchar_t image[1024]{};
        DWORD n = 1024;
        bool ok = QueryFullProcessImageNameW(process, 0, image, &n) != FALSE;
        CloseHandle(process);
        return ok && matches(image);
    }
};
struct Settings {
    uint32_t magic = 0x31575054, version = 1, generation = 0, size = 64, mode = 1, arabic = 0, theme = 0;
    uint32_t pass = 0, reduce = 0, quiet = 1, pin = 0, animals = 1, activity = 1, ledges = 0, hotkey = 0;
    uint32_t social = 1, explore = 0, momentum = 1, shake = 1;
    Profile profiles[5]{};
    FocusRules focus{};
    uint32_t check = 0;
    double speed(int i) const {
        const auto v = profiles[i].pace ? profiles[i].pace - 1 : activity;
        return v == 0 ? .75 : v == 2 ? 1.23 : 1.;
    }
    uint32_t digest() const {
        uint32_t h = 2166136261u;
        auto b = reinterpret_cast<const unsigned char*>(this);
        for (size_t i = 0; i < offsetof(Settings, check); ++i)
            h = (h ^ b[i]) * 16777619u;
        return h;
    }
    bool valid() const {
        for (const auto& profile : profiles)
            if (!profile.valid())
                return false;
        return magic == 0x31575054 && version == 1 && size >= 24 && size <= 160 && mode <= 3 && arabic < 2 &&
               theme < 3 && pass < 2 && reduce < 2 && quiet < 2 && pin < 2 && animals < 32 && activity < 3 &&
               ledges < 2 && hotkey < 4 && social < 2 && explore < 2 && (!explore || ledges) &&
               momentum < 2 && shake < 4 && focus.avoid < 2 && focus.invalidSlot() < 0 && generation > 0 &&
               check == digest();
    }
};
static_assert(sizeof(Settings) == 856);
struct Store {
    std::wstring dir;
    bool blocked = false, recovered = false, portable = false;
    int current = -1;
    uint32_t generation{};
    std::wstring file(int i) const { return dir + (i ? L"\\prefs-b.bin" : L"\\prefs-a.bin"); }
    bool locate() {
        // Long paths are uncommon. Reserve a larger buffer only when the first call reports truncation.
        std::wstring path(MAX_PATH, L'\0');
        DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (n == path.size()) {
            path.resize(32768);
            n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        }
        if (!n || n >= path.size())
            return false;
        path.resize(n);
        auto split = path.find_last_of(L"\\/");
        if (split == std::wstring::npos)
            return false;
        path.resize(split);
        DWORD flag = GetFileAttributesW((path + L"\\portable.mode").c_str());
        if (flag == INVALID_FILE_ATTRIBUTES && GetLastError() != ERROR_FILE_NOT_FOUND)
            return false;
        portable = flag != INVALID_FILE_ATTRIBUTES;
        if (portable) {
            if (flag & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))
                return false;
            dir = std::move(path);
        } else {
            PWSTR base{};
            if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base)))
                return false;
            dir = base;
            CoTaskMemFree(base);
        }
        dir += L"\\TinyPaws-05a1";
        return true;
    }
    bool folder() const {
        DWORD attr = GetFileAttributesW(dir.c_str());
        return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) &&
               !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
    }
    bool read(int i, Settings& s) {
        HANDLE f = CreateFileW(file(i).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (f == INVALID_HANDLE_VALUE) {
            if (GetLastError() != ERROR_FILE_NOT_FOUND)
                blocked = true;
            return false;
        }
        BY_HANDLE_FILE_INFORMATION info{};
        DWORD bytes = 0;
        const bool safe = GetFileInformationByHandle(f, &info) && info.nNumberOfLinks == 1 &&
                          !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
        bool ok = safe && ReadFile(f, &s, sizeof s, &bytes, nullptr);
        CloseHandle(f);
        if (!ok || (bytes >= 8 && s.magic == Settings{}.magic && s.version > 1))
            blocked = true;
        bool good =
            ok && bytes == sizeof s && info.nFileSizeLow == sizeof s && !info.nFileSizeHigh && s.valid();
        if (!good)
            recovered = true;
        return good;
    }
    Settings load() {
        Settings out{};
        out.arabic = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ARABIC;
        if (dir.empty()) {
            blocked = true;
            return out;
        }
        const DWORD attributes = GetFileAttributesW(dir.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES) {
            if (GetLastError() != ERROR_FILE_NOT_FOUND)
                blocked = true;
            return out;
        }
        if (!folder()) {
            blocked = true;
            return out;
        }
        for (int i : {0, 1}) {
            Settings s;
            if (read(i, s) && s.generation > generation) {
                out = s;
                generation = s.generation;
                current = i;
            }
        }
        return out;
    }
    bool save(Settings s) {
        if (blocked || dir.empty() || generation == UINT32_MAX)
            return false;
        if (!CreateDirectoryW(dir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
        if (!folder())
            return false;
        s.generation = generation + 1;
        s.check = s.digest();
        if (!s.valid())
            return false;
        int dest = current == 0 ? 1 : 0;
        auto tmp = file(dest) + L"." + std::to_wstring(GetCurrentProcessId()) + L"." +
                   std::to_wstring(GetTickCount64()) + L".tmp";
        HANDLE f =
            CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE)
            return false;
        DWORD bytes{};
        bool ok = WriteFile(f, &s, sizeof s, &bytes, nullptr) && bytes == sizeof s && FlushFileBuffers(f);
        CloseHandle(f);
        if (!ok ||
            !MoveFileExW(tmp.c_str(), file(dest).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return false;
        Settings verify{};
        if (!read(dest, verify) || memcmp(&verify, &s, sizeof s))
            return false;
        current = dest;
        generation = s.generation;
        recovered = false;
        return true;
    }
};
} // namespace paws
