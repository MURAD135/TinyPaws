#pragma once
#include <windows.h>
#include <cstdio>
// Only used by the isolated UI harness. The destination must belong to our freshly started child.
// This is an emulated display transition, never broadcast to the session or used for launch-only checks.
inline bool sendOwnedPower(HWND controller, DWORD child, const GUID& kind, DWORD data) {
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
    } event{kind, 4, data};
    DWORD_PTR reply{};
    auto ok =
        SendMessageTimeoutW(controller, WM_POWERBROADCAST, PBT_POWERSETTINGCHANGE,
                            reinterpret_cast<LPARAM>(&event), SMTO_ABORTIFHUNG | SMTO_BLOCK, 3000, &reply);
    printf("SIMULATED %s=%lu owned private child, sent=%d acknowledged=%d\n",
           kind == GUID_CONSOLE_DISPLAY_STATE ? "display" : "power", data, !!ok, reply == TRUE);
    return ok && reply == TRUE;
}
inline bool resumeTestWindow(HWND controller, DWORD child) {
    return sendOwnedPower(controller, child, GUID_CONSOLE_DISPLAY_STATE, 1);
}
