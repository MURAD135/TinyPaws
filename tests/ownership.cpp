// Test-only accounting for GDI objects created directly by Panel and Surface.
// No external hooks. The normal app never links this translation unit.
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <string>
#include <algorithm>
#include <memory>
#include "commands.hpp"
#include "storage.hpp"

namespace ownership {
struct Item {
    HANDLE value{};
    int kind{};
};
enum Kind {
    Font,
    Brush,
    Bitmap,
    Context,
    Count
};
static Item items[96]{};
static int added[Count]{}, removed[Count]{}, mistakes{}, referenced{}, controls{};
static HWND* current{};
template <typename H> H acquire(H h, Kind kind) {
    if (h) {
        for (auto& i : items) {
            if (!i.value) {
                i = {h, kind};
                ++added[kind];
                return h;
            }
        }
    }
    ++mistakes;
    return h;
}
static int held() {
    return int(std::count_if(std::begin(items), std::end(items), [](const auto& v) { return !!v.value; }));
}
static BOOL discard(HANDLE h, bool dc = false) {
    for (auto& i : items) {
        if (i.value != h || !h)
            continue;
        if (i.kind == Font && current && *current) {
            // A live control must never retain a font after its owner discards the handle.
            for (HWND child = GetWindow(*current, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
                if (SendMessageW(child, WM_GETFONT, 0, 0) == reinterpret_cast<LRESULT>(h)) {
                    ++referenced;
                    break;
                }
            }
        }
        BOOL ok = dc ? DeleteDC(static_cast<HDC>(h)) : DeleteObject(h);
        if (ok && dc == (i.kind == Context)) {
            ++removed[i.kind];
            i = {};
        } else
            ++mistakes;
        return ok;
    }
    ++mistakes;
    return FALSE;
}
} // namespace ownership
#define CreateFontW(...) ownership::acquire(::CreateFontW(__VA_ARGS__), ownership::Font)
#define CreateSolidBrush(...) ownership::acquire(::CreateSolidBrush(__VA_ARGS__), ownership::Brush)
#define CreateDIBSection(...) ownership::acquire(::CreateDIBSection(__VA_ARGS__), ownership::Bitmap)
#define CreateCompatibleDC(...) ownership::acquire(::CreateCompatibleDC(__VA_ARGS__), ownership::Context)
#define DeleteObject(h) ownership::discard(h)
#define DeleteDC(h) ownership::discard(h, true)
#include "panel.hpp"
#undef CreateFontW
#undef CreateSolidBrush
#undef CreateDIBSection
#undef CreateCompatibleDC
#undef DeleteObject
#undef DeleteDC

using namespace paws;
bool rasterCompanions(int, int, int, DWORD*);
static bool run() {
    using namespace ownership;
    WNDCLASSEXW cls{sizeof cls};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = panelClass;
    cls.lpfnWndProc = Panel::proc;
    if (!RegisterClassExW(&cls))
        return false;
    Renderer renderer;
    if (!renderer.atlas.load(96) || !renderer.image.create(96))
        return false;
    renderer.atlas.draw(renderer.image, first(Walk) + 2, false);
    const int baseline = held();
    for (int i = 0; i < 100; ++i) {
        Settings cfg{};
        cfg.arabic = i & 1;
        cfg.theme = 1 + ((i >> 1) & 1);
        Panel panel;
        panel.cfg = &cfg;
        panel.renderer = &renderer;
        panel.previewSource = rasterCompanions;
        current = &panel.hwnd;
        panel.open(i % 5 == 4);
        if (!panel.hwnd)
            return false;
        switch (i % 5) {
        case 1:
            panel.galleryCommand(Gallery);
            break;
        case 2:
            panel.focusCommand(FocusPage);
            break;
        case 3:
            panel.behaviorCommand(Behavior);
            break;
        default:
            break;
        }
        if (i % 5 == 1 && !panel.portraits[4].dc)
            return false;
        // Exercise reuse, then a style change and text reconfiguration before teardown.
        panel.layout();
        cfg.theme = 3 - cfg.theme;
        cfg.arabic = !cfg.arabic;
        panel.layout();
        // Alter only the test panel's logical scale, never the host display.
        if (i < 10) {
            const auto dpi = panel.dpi;
            const auto oldFont = panel.bold;
            panel.dpi = dpi == 96 ? 144 : 96;
            panel.style();
            if (!panel.bold || panel.bold == oldFont)
                ++mistakes;
            for (HWND w = GetWindow(panel.hwnd, GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT))
                if (SendMessageW(w, WM_GETFONT, 0, 0) != reinterpret_cast<LRESULT>(panel.bold))
                    ++mistakes;
            panel.dpi = dpi;
            panel.style();
        }
        RedrawWindow(panel.hwnd, nullptr, nullptr,
                     RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        for (HWND child = GetWindow(panel.hwnd, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
            if (!IsWindowVisible(child))
                continue;
            ++controls;
            if (!panel.bold || SendMessageW(child, WM_GETFONT, 0, 0) != reinterpret_cast<LRESULT>(panel.bold))
                ++mistakes;
        }
        if (!DestroyWindow(panel.hwnd) || panel.hwnd || held() != baseline)
            return false;
        current = nullptr;
        // Service notifications from the window manager between complete lifetimes.
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (i % 10 == 9) {
            printf("closed=%d owned=%d stale=%d\n", i + 1, held(), referenced);
            fflush(stdout);
        }
    }
    return UnregisterClassW(panelClass, cls.hInstance) != FALSE;
}
static bool onPrivateDesktop() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return false;
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token{};
    INITCOMMONCONTROLSEX controls{sizeof controls, ICC_STANDARD_CLASSES};
    if (!InitCommonControlsEx(&controls) || Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        CoUninitialize();
        return false;
    }
    const bool complete = run();
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
    return complete;
}
// Keep the creating process free of UI threads. A system text service can keep the
// GUI process attached even after all our own windows and drawing objects are gone.
int wmain(int argc, wchar_t** argv) {
    if (argc == 1) {
        std::wstring name = L"TinyPawsOwnedHandles" + std::to_wstring(GetCurrentProcessId());
        wchar_t path[32768]{};
        const DWORD len = GetModuleFileNameW(nullptr, path, 32768);
        if (!len || len >= 32768)
            return 2;
        HDESK desk = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
        if (!desk)
            return 2;
        STARTUPINFOW info{sizeof info};
        info.lpDesktop = name.data();
        info.dwFlags = STARTF_USESTDHANDLES;
        info.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        info.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        info.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        PROCESS_INFORMATION child{};
        auto args = L"ownership.exe --measure " + name;
        DWORD status = 3;
        if (CreateProcessW(path, args.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &info, &child)) {
            if (WaitForSingleObject(child.hProcess, INFINITE) == WAIT_OBJECT_0)
                GetExitCodeProcess(child.hProcess, &status);
            CloseHandle(child.hThread);
            CloseHandle(child.hProcess);
        }
        if (!CloseDesktop(desk)) {
            printf("CloseDesktop error %lu\n", GetLastError());
            return 4;
        }
        printf("private desktop released child=%lu\n", status);
        return int(status);
    }
    wchar_t actual[96]{};
    DWORD size{};
    const auto desk = GetThreadDesktop(GetCurrentThreadId());
    if (argc != 3 || wcscmp(argv[1], L"--measure") || !desk ||
        !GetUserObjectInformationW(desk, UOI_NAME, actual, sizeof actual, &size) ||
        wcsncmp(actual, L"TinyPawsOwnedHandles", 20) || wcscmp(argv[2], actual))
        return 2;
    const bool complete = onPrivateDesktop();
    using namespace ownership;
    for (int k = 0; k < ownership::Count; k++)
        printf("kind=%d acquired=%d released=%d\n", k, added[k], removed[k]);
    printf("complete=%d live=%d faults=%d controls=%d stale=%d\n", int(complete), held(), mistakes,
           ownership::controls, referenced);
    if (!complete || held() || mistakes || referenced || ownership::controls != 900 || added[Font] != 360 ||
        added[Brush] != 400 || added[Bitmap] != 101 || added[Context] != 101)
        return 1;
    puts("PASS 100 settings windows, 900 visible controls, balanced owned GDI resources");
    return 0;
}
