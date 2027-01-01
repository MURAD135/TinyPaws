// Stock Win32 controls. No TinyPaws code or animal, no fonts, DCs, brushes or bitmaps created by the fixture.
// Descriptive control, not a substitute for any failed GUI-object gate on the application.
// Standalone Windows control. Each run needs an empty, writable directory.
// 0 buttons only, 1 unfocused edit controls, 2 focus then leave before paint,
// 3 focus through close, 4 move focus away just before close.
// Exit status reports fixture validity. Evaluate GDI deltas separately.
#include <windows.h>
#include <commctrl.h>
#pragma comment(                                                                                             \
    linker,                                                                                                  \
    "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include <cstdio>
#include <string>
#include <algorithm>

static void dispatchFor(DWORD ms) {
    const auto end = GetTickCount64() + ms;
    while (true) {
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        const auto now = GetTickCount64();
        if (now >= end)
            return;
        MsgWaitForMultipleObjectsEx(0, nullptr, DWORD(end - now), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }
}
struct Counts {
    int indicator{}, other{};
};
static BOOL CALLBACK owned(HWND w, LPARAM tag) {
    DWORD pid = 0;
    if (GetWindowThreadProcessId(w, &pid) && pid == GetCurrentProcessId()) {
        auto& counts = *reinterpret_cast<Counts*>(tag);
        wchar_t c[128]{};
        GetClassNameW(w, c, 128);
        if (!wcscmp(c, L"UAC Input Indicator") || !wcscmp(c, L"UAC_InputIndicatorOverlayWnd"))
            ++counts.indicator;
        else
            ++counts.other;
    }
    return TRUE;
}
static int method{};
static bool releaseBeforeClose{};
static int editCycles{};
static ULONGLONG epoch{};
static int activeEdits{}, caretBefore{}, caretAfter{}, missedFocus{}, activeAfter{};
static void noteCaret(HWND edit, bool closed) {
    GUITHREADINFO gui{sizeof gui};
    if (!GetGUIThreadInfo(GetCurrentThreadId(), &gui))
        ++missedFocus;
    else if (closed) {
        if (gui.hwndCaret)
            ++caretAfter;
        if (gui.hwndFocus == edit)
            ++activeAfter;
    } else {
        if (gui.hwndFocus == edit)
            ++activeEdits;
        else
            ++missedFocus;
        if (gui.hwndCaret == edit)
            ++caretBefore;
    }
}
static bool cycle(int i, bool form) {
    HWND first{};
    HWND root = CreateWindowExW(WS_EX_CONTROLPARENT, L"BasicWindowResourceTest", L"Basic Windows input test",
                                WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, 80, 80, 600, 750,
                                nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!root)
        return false;
    auto button = CreateWindowExW(0, L"BUTTON", L"Sample", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 10, 10, 145,
                                  48, root, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!button)
        return false;
    ShowWindow(root, SW_RESTORE);
    SetActiveWindow(root);
    SendMessageW(button, WM_SETFONT, WPARAM(GetStockObject(DEFAULT_GUI_FONT)), FALSE);
    SetFocus(button);
    if (form && (i % 5 == 1 || i % 5 == 2)) {
        for (int j = 0; j < (i % 5 == 1 ? 4 : 1); ++j) {
            HWND edit =
                CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 10,
                                80 + 50 * j, 300, 35, root, nullptr, GetModuleHandleW(nullptr), nullptr);
            if (!edit)
                return false;
            auto label =
                CreateWindowExW(0, L"STATIC", L"Input", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 330,
                                80 + 50 * j, 100, 35, root, nullptr, GetModuleHandleW(nullptr), nullptr);
            if (!label)
                return false;
            for (auto control : {edit, label})
                SendMessageW(control, WM_SETFONT, WPARAM(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            SendMessageW(edit, EM_SETLIMITTEXT, 64, 0);
            if (!j) {
                ++editCycles;
                if (method != 1) {
                    SetFocus(edit);
                    first = edit;
                    if (method == 2) {
                        noteCaret(edit, false);
                        SetFocus(button);
                        if (GetFocus() != button)
                            return false;
                    }
                } else if (GetFocus() != button)
                    return false;
            }
        }
    }
    dispatchFor(i < 0 ? 420 : 25);
    if (first && method != 2) {
        noteCaret(first, false);
        if (releaseBeforeClose) {
            SetFocus(button);
            if (GetFocus() != button)
                return false;
        }
    }
    const bool destroyed = DestroyWindow(root) != FALSE;
    if (first)
        noteCaret(first, true);
    return destroyed;
}
static int sample(bool form, HDESK desk) {
    FILE* f{};
    if (fopen_s(&f, "stock.csv", "wx") || !f)
        return 2;
    fputs("phase,completed,since_close_ms,gdi,user,handles,indicators,other_top_level,elapsed_ms\n", f);
    epoch = GetTickCount64();
    auto log = [&](const char* phase, int mark, ULONGLONG elapsed) {
        Counts counts{};
        EnumDesktopWindows(desk, owned, reinterpret_cast<LPARAM>(&counts));
        auto self = GetCurrentProcess();
        DWORD handles{};
        GetProcessHandleCount(self, &handles);
        auto gdi = GetGuiResources(self, GR_GDIOBJECTS);
        auto user = GetGuiResources(self, GR_USEROBJECTS);
        fprintf(f, "%s,%d,%llu,%lu,%lu,%lu,%d,%d,%llu\n", phase, mark, elapsed, gdi, user, handles,
                counts.indicator, counts.other, GetTickCount64() - epoch);
        fflush(f);
        return gdi;
    };
    auto rest = [&](int n) {
        auto start = GetTickCount64();
        DWORD gdi = 0;
        for (int j = 0; j <= 50; ++j) {
            auto now = GetTickCount64();
            auto next = start + 200ull * j;
            if (next > now)
                dispatchFor(DWORD(next - now));
            gdi = log("rest", n, GetTickCount64() - start);
        }
        printf("controls=%s windows=%d settledGDI=%lu\n", form ? "button_and_edit" : "button_only", n, gdi);
        fflush(stdout);
        return gdi;
    };
    log("cold", 0, 0);
    if (!cycle(-1, form))
        return 3;
    dispatchFor(500);
    for (int i = 0; i < 40; ++i)
        if (!cycle(i, form))
            return 4;
    const auto warm = rest(0);
    for (int b = 1; b <= 3; ++b) {
        for (int i = 0; i < 200; ++i) {
            if (!cycle(i, form))
                return 5;
            if ((i + 1) % 20 == 0) {
                dispatchFor(400);
                log("closed", (b - 1) * 200 + i + 1, 400);
            }
        }
        const auto observed = rest(200 * b);
        printf("control GDI delta %+d\n", int(observed) - int(warm));
    }
    // Extra quiet period is a distinct observation. Never shift a required 10 s reading.
    for (int j = 0; j < 4; ++j) {
        dispatchFor(5000);
        log("extra", 600, (j + 3) * 5000);
    }
    fclose(f);
    printf("edits=%d caretBefore=%d caretAfter=%d otherFocus=%d activeAfter=%d release=%d\n", activeEdits,
           caretBefore, caretAfter, missedFocus, activeAfter, int(releaseBeforeClose));
    printf("method=%d editCycles=%d elapsed=%llu\n", method, editCycles, GetTickCount64() - epoch);
    return (activeEdits == (method > 1 ? 256 : 0) && editCycles == (method > 0 ? 256 : 0) && !missedFocus &&
            !activeAfter && !caretAfter)
               ? 0
               : 10;
}
int wmain(int argc, wchar_t** argv) {
    if (argc == 2 && (wcslen(argv[1]) == 1 && argv[1][0] >= L'0' && argv[1][0] <= L'4')) {
        std::wstring name = L"TPStandardWidgetTest" + std::to_wstring(GetCurrentProcessId());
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
        auto args = L"reference.exe --measure " + name + L" " + argv[1];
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
    if (argc != 4 || wcscmp(argv[1], L"--measure") || !desk ||
        !GetUserObjectInformationW(desk, UOI_NAME, actual, sizeof actual, &size) ||
        wcsncmp(actual, L"TPStandardWidgetTest", 20) || wcscmp(argv[2], actual))
        return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX controls{sizeof controls, ICC_STANDARD_CLASSES};
    if (!InitCommonControlsEx(&controls) || FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 8;
    WNDCLASSEXW cls{sizeof cls};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = L"BasicWindowResourceTest";
    cls.lpfnWndProc = DefWindowProcW;
    cls.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    if (!RegisterClassExW(&cls))
        return 9;
    HWND marker =
        CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"Isolated setup",
                        WS_POPUP | WS_VISIBLE, 22, 22, 8, 8, nullptr, nullptr, cls.hInstance, nullptr);
    if (!marker)
        return 11;
    method = argv[3][0] - L'0';
    if (method < 0 || method > 4)
        return 16;
    releaseBeforeClose = method == 4;
    int result = sample(method > 0, desk);
    if (!DestroyWindow(marker))
        return 12;
    CoUninitialize();
    return result;
}
