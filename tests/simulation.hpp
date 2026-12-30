#pragma once
#include <windows.h>
#include <cstdio>
// Only used by the isolated UI harness. The destination must belong to our freshly started child.
// This is an emulated display transition, never broadcast to the session or used for launch-only checks.
inline bool resumeTestWindow(HWND controller, DWORD child) {
    wchar_t desktop[128]{};
    DWORD bytes = 0, id = 0;
    if (!GetUserObjectInformationW(GetThreadDesktop(GetCurrentThreadId()), UOI_NAME, desktop, sizeof desktop,
                                   &bytes) ||
        (wcsncmp(desktop, L"TinyPawsTest", 12) && wcsncmp(desktop, L"TinyPawsScenario", 16)))
        return false;
    if (!controller || !GetWindowThreadProcessId(controller, &id) || id != child)
        return false;
    struct Event {
        GUID guid;
        DWORD length, value;
    } event{GUID_CONSOLE_DISPLAY_STATE, 4, 1};
    DWORD_PTR reply{};
    auto ok =
        SendMessageTimeoutW(controller, WM_POWERBROADCAST, PBT_POWERSETTINGCHANGE,
                            reinterpret_cast<LPARAM>(&event), SMTO_ABORTIFHUNG | SMTO_BLOCK, 3000, &reply);
    printf("SIMULATED display on, owned private child, sent=%d acknowledged=%d\n", !!ok, reply == TRUE);
    return ok && reply == TRUE;
}
