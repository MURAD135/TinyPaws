// Isolated control rendering. WM_PRINT is sent only to this test process.
#include <windows.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <cstdio>
#include <string>
#define TINYPAWS_UI_AUDIT
#include "panel.hpp"
using namespace paws;
bool rasterCompanions(int, int, int, DWORD*);
static void require(bool ok, const char* step) {
    if (!ok) {
        printf("FAIL %s\n", step);
        exit(1);
    }
}
static void capture(Panel& p, const std::wstring& name) {
    RECT r{};
    GetClientRect(p.hwnd, &r);
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), r.right, -r.bottom, 1, 32, BI_RGB};
    void* px{};
    HBITMAP b = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &px, nullptr, 0);
    require(dc && b, "target");
    auto old = SelectObject(dc, b);
    require(PrintWindow(p.hwnd, dc, PW_CLIENTONLY) != FALSE, "print");
    GdiFlush();
    {
        Gdiplus::Bitmap img(r.right, r.bottom, r.right * 4, PixelFormat32bppRGB, static_cast<BYTE*>(px));
        CLSID encoder{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
        require(img.Save(name.c_str(), &encoder) == Gdiplus::Ok, "PNG");
    }
    SelectObject(dc, old);
    DeleteObject(b);
    DeleteDC(dc);
    if (p.overflowLine >= 0)
        printf("overflow at y=%d required=%d available=%d rtl=%u dpi=%d\n", p.overflowLine, p.needed,
               p.available, p.cfg->arabic, p.dpi);
    require(p.overflowLine < 0, "clipped drawn line");
    int count = 0;
    for (HWND w = GetWindow(p.hwnd, GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT)) {
        if (!IsWindowVisible(w))
            continue;
        count++;
        RECT q{};
        GetWindowRect(w, &q);
        MapWindowPoints(nullptr, p.hwnd, (POINT*)&q, 2);
        require(q.left >= 0 && q.top >= 0 && q.right <= r.right && q.bottom <= r.bottom, "clipped control");
        wchar_t label[100]{};
        int n = GetWindowTextW(w, label, 100);
        int id = GetDlgCtrlID(w);
        if (id >= Pick0 && id <= Pick4) {
            // A portrait displays artwork only. Its native accessible name is deliberately longer.
            auto& strip = p.portraits[id - Pick0];
            require(n > 0 && strip.dc && q.right - q.left >= p.px(62) && q.bottom - q.top >= p.px(64),
                    "portrait bounds and accessible name");
            for (int frame = 0; frame < columns; ++frame) {
                int solid = 0;
                for (int y = 0; y < strip.width; y++)
                    for (int x = 0; x < strip.width; x++)
                        solid += (strip.pixels[(y * columns + frame) * strip.width + x] >> 24) > 80;
                require(solid > strip.width * strip.width / 10, "empty gallery image");
            }
            continue;
        }
        HDC text = GetDC(w);
        auto prev = SelectObject(text, GetDlgCtrlID(w) == Quiet && p.cfg->arabic ? p.normal : p.bold);
        SIZE size{};
        GetTextExtentPoint32W(text, label, n, &size);
        SelectObject(text, prev);
        ReleaseDC(w, text);
        if (size.cx > q.right - q.left)
            printf("overflow id=%d text=%ld button=%ld\n", GetDlgCtrlID(w), size.cx, q.right - q.left);
        require(n > 0 && size.cx <= q.right - q.left, "clipped label");
    }
    require(count == (p.about          ? 1
                      : p.gallery      ? 11
                      : p.focusPage    ? 11
                      : p.behaviorPage ? 7
                                       : 15),
            "control count");
    printf("PASS client=%ldx%ld simulated_dpi=%d rtl=%u dark=%d about=%d buttons=%d\n", r.right, r.bottom,
           p.dpi, p.cfg->arabic, p.dark, p.about, count);
}
int main() {
    std::wstring desk = L"TinyPawsControlReview" + std::to_wstring(GetCurrentProcessId());
    HDESK d = CreateDesktopW(desk.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    require(d && SetThreadDesktop(d), "desktop");
    require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM");
    Gdiplus::GdiplusStartupInput init;
    ULONG_PTR token{};
    require(Gdiplus::GdiplusStartup(&token, &init, nullptr) == Gdiplus::Ok, "graphics");
    INITCOMMONCONTROLSEX ctrls{sizeof ctrls, ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&ctrls);
    WNDCLASSEXW cls{sizeof cls};
    cls.hInstance = GetModuleHandleW(nullptr);
    cls.lpszClassName = panelClass;
    cls.lpfnWndProc = Panel::proc;
    require(RegisterClassExW(&cls) != 0, "register");
    Renderer renderer;
    require(renderer.atlas.load(96) && renderer.image.create(96), "art");
    renderer.atlas.draw(renderer.image, first(Walk) + 2, false);
    for (auto context : {DPI_AWARENESS_CONTEXT_UNAWARE, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2}) {
        auto saved = SetThreadDpiAwarenessContext(context);
        require(saved, "DPI context");
        for (int k = 0; k < 28; k++) {
            const int i = (k + 20) % 28;
            Settings s{};
            s.arabic = i & 1;
            s.theme = 1 + ((i >> 1) & 1);
            s.mode = 3;
            s.size = 160;
            Panel p;
            p.cfg = &s;
            p.renderer = &renderer;
            p.previewSource = rasterCompanions;
            p.open(i >= 4 && i < 8);
            if (i >= 20) {
                p.behaviorCommand(Behavior);
                require(p.behaviorPage && !p.draft.explore && !p.draft.ledges && p.draft.momentum &&
                            p.draft.social,
                        "default behavior");
                if (i >= 24) {
                    p.behaviorCommand(ExploreOption);
                    p.behaviorCommand(ShakeOption);
                    p.behaviorCommand(MomentumOption);
                    require(p.draft.explore && p.draft.ledges && !p.draft.momentum && p.draft.shake == 2,
                            "linked options");
                }
            } else if (i >= 12) {
                p.focusCommand(FocusPage);
                for (int j = 0; j < 4; j++)
                    SetDlgItemTextW(p.hwnd, AppInput0 + j,
                                    (L"Example" + std::to_wstring(j) + L".exe").c_str());
                p.focusCommand(AvoidPointer);
                require(p.focusPage && p.draft.focus.avoid, "focus draft");
                if (i >= 16) {
                    SetDlgItemTextW(p.hwnd, AppInput0 + 2, L"Path/App.exe");
                    p.focusCommand(SaveFocus);
                    require(p.badApp == 2 && p.focusPage, "error feedback");
                }
            } else if (i >= 8) {
                p.galleryCommand(Gallery);
                SetDlgItemTextW(p.hwnd, Nickname, s.arabic ? L"مشمش" : L"Marmalade");
                require(p.gallery && p.portraits[4].dc, "gallery preview");
            }
            require(p.hwnd, "open");
            auto name = L"../evidence/a50/panel-review/" + std::to_wstring(p.dpi) + L"-" +
                        std::to_wstring(i) + L".png";
            capture(p, name);
            DestroyWindow(p.hwnd);
        }
        SetThreadDpiAwarenessContext(saved);
    }
    Gdiplus::GdiplusShutdown(token);
    CoUninitialize();
    return 0;
}
