#pragma once
#include <windowsx.h>
#include <dwmapi.h>
#include <string>
#include "commands.hpp"
#include "storage.hpp"
#include "render.hpp"
namespace paws {
inline const wchar_t* tr(bool ar, const wchar_t* en, const wchar_t* arabic) {
    return ar ? arabic : en;
}
inline const wchar_t* performance(int i, bool ar) {
    const wchar_t* en[] = {L"Ultra Light", L"Balanced", L"Smooth", L"Smooth · 60 fps"};
    const wchar_t* names[] = {L"فائق الخفة", L"متوازن", L"سلس", L"سلس · 60 إطارًا"};
    return ar ? names[i] : en[i];
}
struct Panel {
    HWND hwnd{}, controller{};
    Settings* cfg{};
    Renderer* renderer{};
    int dpi = 96;
    int fontDpi{};
    bool about{}, dark{}, error{}, recovery{};
    HFONT title{}, normal{}, bold{};
    HBRUSH bg{};
    COLORREF base{}, tile{}, fg{}, muted{}, accent{}, hover{}, banner{};
    int px(int u) const { return MulDiv(u, dpi, 96); }
    int mirror(int x, int w) const { return cfg->arabic ? 400 - x - w : x; }
    Tabby::Rasterize previewSource{};
    Surface portraits[SpeciesCount];
    Settings draft{};
    int pick{}, previewFrame{};
    bool gallery{}, invalidName{}, stopped{};
    HBRUSH field{};
    bool focusPage{}, behaviorPage{};
    void behaviorCommand(int id) {
        if (id == Behavior && !gallery && !about && !focusPage && !behaviorPage) {
            draft = *cfg;
            behaviorPage = true;
            layout();
            SetFocus(GetDlgItem(hwnd, SocialOption));
            return;
        }
        if (!behaviorPage)
            return;
        switch (id) {
        case SocialOption:
            draft.social ^= 1;
            break;
        case ExploreOption:
            draft.explore ^= 1;
            if (draft.explore)
                draft.ledges = 1;
            break;
        case SurfaceOption:
            draft.ledges ^= 1;
            if (!draft.ledges)
                draft.explore = 0;
            break;
        case MomentumOption:
            draft.momentum ^= 1;
            break;
        case ShakeOption:
            draft.shake = (draft.shake + 1) % 4;
            break;
        case CancelBehavior:
        case SaveBehavior:
            behaviorPage = false;
            for (int k = SocialOption; k <= SaveBehavior; k++)
                if (auto b = GetDlgItem(hwnd, k))
                    DestroyWindow(b);
            if (id == SaveBehavior) {
                cfg->social = draft.social;
                cfg->ledges = draft.ledges;
                cfg->explore = draft.explore;
                cfg->momentum = draft.momentum;
                cfg->shake = draft.shake;
                SendMessageW(controller, WM_COMMAND, SaveBehavior, 0);
            } else
                layout();
            if (hwnd)
                SetFocus(GetDlgItem(hwnd, Behavior));
            return;
        default:
            return;
        }
        layout();
        SetFocus(GetDlgItem(hwnd, id));
    }
    void paintBehavior(HDC dc, bool ar) {
        auto t = [&](auto a, auto b) { return tr(ar, a, b); };
        text(dc, bold, fg, t(L"Movement and play", L"الحركة واللعب"), 22, 118, 356, 29);
        const auto hint =
            cfg->reduce
                ? t(L"Turn off Reduce motion for full animation.", L"ألغِ تقليل الحركة لتفعيل جميع الحركات.")
            : cfg->pin      ? t(L"Unpin pets to let them move.", L"ألغِ التثبيت للسماح بالحركة.")
            : draft.explore ? t(L"Pets can jump to nearby visible edges.",
                                L"تستطيع الحيوانات القفز إلى الحواف الظاهرة القريبة.")
            : draft.ledges
                ? t(L"Drop a pet above a window to perch.", L"أفلت الحيوان فوق نافذة ليقف على حافتها.")
                : t(L"Pets stay on the taskbar until edges are on.",
                    L"تبقى الحيوانات على الشريط حتى تفعّل الحواف.");
        text(dc, normal, muted, hint, 18, 387, 364, 40, true);
    }
    int badApp = -1;
    static bool appField(int id) { return id >= AppInput0 && id < AppInput0 + FocusRules::slots; }
    void releaseFocus() {
        focusPage = false;
        badApp = -1;
        for (int id : {AppLabel0, AppInput0, AvoidPointer, CancelFocus, SaveFocus})
            for (int i = 0; i < ((id == AppLabel0 || id == AppInput0) ? FocusRules::slots : 1); i++)
                if (auto w = GetDlgItem(hwnd, id + i))
                    DestroyWindow(w);
    }
    void focusCommand(int id) {
        if (id == FocusPage && !focusPage && !about && !gallery && !behaviorPage) {
            draft = *cfg;
            focusPage = true;
            layout();
            SetFocus(GetDlgItem(hwnd, AppInput0));
        } else if (focusPage && id == AvoidPointer) {
            draft.focus.avoid ^= 1;
            layout();
        } else if (focusPage && (id == SaveFocus || id == CancelFocus)) {
            if (id == SaveFocus) {
                FocusRules next{};
                next.avoid = draft.focus.avoid;
                for (int i = 0; i < FocusRules::slots; i++) {
                    auto entry = GetDlgItem(hwnd, AppInput0 + i);
                    if (!entry)
                        return;
                    int n = GetWindowTextLengthW(entry);
                    if (n >= FocusRules::capacity ||
                        GetWindowTextW(entry, next.apps[i], FocusRules::capacity) != n) {
                        badApp = i;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        SetFocus(entry);
                        return;
                    }
                }
                badApp = next.invalidSlot();
                if (badApp >= 0) {
                    InvalidateRect(hwnd, nullptr, FALSE);
                    SetFocus(GetDlgItem(hwnd, AppInput0 + badApp));
                    return;
                }
                cfg->focus = next;
            }
            releaseFocus();
            if (id == SaveFocus)
                SendMessageW(controller, WM_COMMAND, SaveFocus, 0);
            else
                layout();
            if (hwnd)
                SetFocus(GetDlgItem(hwnd, FocusPage));
        }
    }
    void paintFocus(HDC dc, bool ar) {
        auto t = [&](auto a, auto b) { return tr(ar, a, b); };
        text(dc, bold, fg,
             t(L"Hide pets while these apps are in front", L"إخفاء الحيوانات عند استخدام هذه التطبيقات"), 20,
             118, 360, 28, true);
        text(dc, normal, muted,
             t(L"Enter a file name like Editor.exe. Clear to remove.",
               L"اكتب اسمًا مثل Editor.exe وامسحه لإلغاء الاستثناء."),
             18, 146, 364, 25, true);
        for (int i = 0; i < FocusRules::slots; i++) {
            int top = 180 + i * 44;
            RECT frame{px(mirror(124, 256)), px(top), px(mirror(124, 256) + 256), px(top + 36)};
            box(dc, frame, (badApp == i || GetFocus() == GetDlgItem(hwnd, AppInput0 + i)) ? accent : tile);
            InflateRect(&frame, -px(2), -px(2));
            box(dc, frame, tile);
        }
        text(dc, normal, badApp >= 0 ? accent : muted,
             badApp >= 0 ? t(L"Enter a unique .exe name, up to 63 characters.",
                             L"اكتب اسم exe بلا مسار أو تكرار، حتى 63 حرفًا.")
                         : t(L"Only file names are saved, on this device.",
                             L"تُحفظ أسماء الملفات فقط على هذا الجهاز."),
             18, 399, 364, 34, true);
    }
    static const wchar_t* species(int i, bool ar) {
        constexpr const wchar_t* en[] = {L"Orange cat", L"Black cat", L"Corgi", L"Penguin", L"White rabbit"};
        constexpr const wchar_t* arabic[] = {L"القط البرتقالي", L"القط الأسود", L"كورغي", L"البطريق",
                                             L"الأرنب الأبيض"};
        return ar ? arabic[i] : en[i];
    }
    void animate(bool suspend) {
        stopped = suspend;
        if (!hwnd)
            return;
        if (gallery && !suspend && !cfg->reduce && !IsIconic(hwnd) && IsWindowVisible(hwnd))
            SetTimer(hwnd, 9, cfg->mode == 0 ? 500 : 310, nullptr);
        else
            KillTimer(hwnd, 9);
    }
    void releaseGallery() {
        gallery = false;
        animate(stopped);
        for (auto& strip : portraits)
            strip.clear();
        if (hwnd) {
            if (auto edit = GetDlgItem(hwnd, Nickname))
                DestroyWindow(edit);
            if (auto label = GetDlgItem(hwnd, NameLabel))
                DestroyWindow(label);
        }
        invalidName = false;
    }
    void renderGallery() {
        constexpr int n = 72;
        static_assert(first(Sit) % columns == 0 && frames[Sit] >= columns);
        for (int k = 0; k < SpeciesCount; ++k) {
            auto& strip = portraits[k];
            if (!strip.dc && (!previewSource || !strip.create(n, columns) ||
                              !previewSource(k, n, first(Sit) / columns, strip.pixels)))
                strip.clear();
        }
    }
    void portrait(HDC dc, int i, int x, int y, int size) {
        auto& strip = portraits[i];
        if (!strip.dc)
            return;
        int phase = cfg->reduce ? 0 : (previewFrame + i * 3) % (columns * 2 - 2);
        int index = phase < columns ? phase : columns * 2 - 2 - phase;
        AlphaBlend(dc, x, y, size, size, strip.dc, index * strip.width, 0, strip.width, strip.width,
                   {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA});
    }
    void paintGallery(HDC dc, bool ar) {
        auto t = [&](auto a, auto b) { return tr(ar, a, b); };
        int count = 0;
        for (int i = 0; i < SpeciesCount; i++)
            count += (draft.animals >> i) & 1;
        auto caption = std::wstring(t(L"On desktop   ", L"على المكتب   ")) + std::to_wstring(count) +
                       t(L" / 5", L" من 5");
        text(dc, bold, fg, t(L"My pets", L"حيواناتي"), 22, 119, 154, 30);
        text(dc, normal, muted, caption.c_str(), 207, 119, 171, 30, true);
        text(dc, bold, fg, species(pick, ar), 22, 235, 167, 38);
        text(dc, bold, fg, t(L"Activity", L"النشاط"), 22, 343, 142, 38);
        RECT frame{px(mirror(166, 214)), px(288), px(mirror(166, 214) + 214), px(328)};
        box(dc, frame, GetFocus() == GetDlgItem(hwnd, Nickname) ? accent : tile);
        InflateRect(&frame, -px(2), -px(2));
        box(dc, frame, tile);
        auto message = invalidName ? t(L"Check the name and try again.", L"راجع الاسم ثم حاول مجددًا.")
                                   : t(L"Leave the name blank to use the species.",
                                       L"اترك الاسم فارغًا لاستخدام اسم النوع.");
        text(dc, normal, invalidName ? accent : muted, message, 18, 392, 364, 36, true);
    }
    bool readName() {
        HWND input = GetDlgItem(hwnd, Nickname);
        if (!input)
            return false;
        auto value = draft.profiles[pick];
        std::fill_n(value.name, 24, L'\0');
        int len = GetWindowTextLengthW(input);
        if (len <= 23 && GetWindowTextW(input, value.name, 24) == len && value.valid()) {
            while (len && value.name[len - 1] == L' ')
                value.name[--len] = 0;
            int start = 0;
            while (value.name[start] == L' ')
                ++start;
            if (start) {
                std::move(value.name + start, value.name + 24, value.name);
                std::fill_n(value.name + 24 - start, start, L'\0');
            }
            draft.profiles[pick] = value;
            invalidName = false;
            return true;
        }
        invalidName = true;
        InvalidateRect(hwnd, nullptr, FALSE);
        SetFocus(input);
        return false;
    }
    void galleryCommand(int id) {
        if (id == Gallery && !gallery && !about && !focusPage && !behaviorPage) {
            gallery = true;
            draft = *cfg;
            pick = 0;
            while (pick < 4 && !(draft.animals & (1u << pick)))
                ++pick;
            if (!draft.animals)
                pick = 0;
            renderGallery();
            layout();
            SetFocus(GetDlgItem(hwnd, Pick0 + pick));
            animate(stopped);
        } else if (gallery && id == CancelPets) {
            releaseGallery();
            layout();
            SetFocus(GetDlgItem(hwnd, Gallery));
        } else if (gallery && id == SavePets && readName()) {
            cfg->animals = draft.animals;
            std::copy_n(draft.profiles, SpeciesCount, cfg->profiles);
            releaseGallery();
            SendMessageW(controller, WM_COMMAND, SavePets, 0);
            if (hwnd)
                SetFocus(GetDlgItem(hwnd, Gallery));
        } else if (gallery && id >= Pick0 && id <= Pick4 && readName()) {
            pick = id - Pick0;
            SetDlgItemTextW(hwnd, Nickname, draft.profiles[pick].name);
            layout();
            SetFocus(GetDlgItem(hwnd, id));
        } else if (gallery && id == TogglePet) {
            draft.animals ^= 1u << pick;
            layout();
        } else if (gallery && id == Pace) {
            auto& pace = draft.profiles[pick].pace;
            pace = (pace + 1) % 4;
            layout();
        }
    }
    void release() {
        for (auto v : {title, normal, bold})
            if (v)
                DeleteObject(v);
        title = normal = bold = nullptr;
        fontDpi = 0;
        if (bg)
            DeleteObject(bg);
        bg = nullptr;
        if (field)
            DeleteObject(field);
        field = nullptr;
    }
    void style() {
        DWORD d = 1, len = sizeof d;
        if (cfg->theme == 0)
            RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                         L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &d, &len);
        const bool requested = cfg->theme == 2 || (cfg->theme == 0 && d == 0);
        const bool paletteChange = !bg || !field || requested != dark;
        dark = requested;
        BOOL value = dark;
        if (paletteChange)
            DwmSetWindowAttribute(hwnd, 20, &value, sizeof value);
        base = dark ? RGB(28, 30, 36) : RGB(248, 248, 250);
        tile = dark ? RGB(46, 50, 60) : RGB(233, 235, 241);
        fg = dark ? RGB(250, 249, 246) : RGB(32, 36, 47);
        muted = dark ? RGB(200, 203, 213) : RGB(76, 82, 95);
        accent = dark ? RGB(255, 181, 110) : RGB(150, 59, 13);
        hover = dark ? RGB(66, 68, 79) : RGB(220, 222, 232);
        banner = dark ? RGB(65, 47, 40) : RGB(255, 233, 208);
        if (paletteChange) {
            if (bg)
                DeleteObject(bg);
            if (field)
                DeleteObject(field);
            bg = CreateSolidBrush(base);
            field = CreateSolidBrush(tile);
        }
        if (fontDpi == dpi && title && normal && bold)
            return;
        auto font = [&](int n, int weight) {
            return CreateFontW(-px(n), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        };
        auto heading = font(25, 650);
        auto body = font(14, 400);
        auto buttonFont = font(15, 600);
        if (!heading || !body || !buttonFont) {
            for (auto h : {heading, body, buttonFont})
                if (h)
                    DeleteObject(h);
            return;
        }
        // Controls borrow the button font, including hidden controls on other pages.
        // Give each borrower its replacement before retiring the old DPI resources.
        if (bold) {
            for (HWND child = GetWindow(hwnd, GW_CHILD); child; child = GetWindow(child, GW_HWNDNEXT)) {
                if (SendMessageW(child, WM_GETFONT, 0, 0) == LRESULT(bold))
                    SendMessageW(child, WM_SETFONT, WPARAM(buttonFont), FALSE);
            }
        }
        for (auto old : {title, normal, bold})
            if (old)
                DeleteObject(old);
        title = heading;
        normal = body;
        bold = buttonFont;
        fontDpi = dpi;
    }
#ifdef TINYPAWS_UI_AUDIT
    int overflowLine = -1;
    int needed{}, available{};
#endif
    void text(HDC dc, HFONT f, COLORREF color, const wchar_t* str, int x, int y, int w, int h,
              bool center = false, bool latin = false) {
        int l = mirror(x, w);
        RECT r{px(l), px(y), px(l + w), px(y + h)};
        SetTextColor(dc, color);
        SetBkMode(dc, TRANSPARENT);
        auto old = SelectObject(dc, f);
#ifdef TINYPAWS_UI_AUDIT
        RECT measure{};
        DrawTextW(dc, str, -1, &measure,
                  DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT | (cfg->arabic && !latin ? DT_RTLREADING : 0));
        if (measure.right > r.right - r.left || measure.bottom > r.bottom - r.top) {
            overflowLine = y;
            needed = measure.right;
            available = r.right - r.left;
        }
#endif
        DrawTextW(dc, str, -1, &r,
                  DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (cfg->arabic && !latin ? DT_RTLREADING : 0) |
                      (center        ? DT_CENTER
                       : cfg->arabic ? DT_RIGHT
                                     : DT_LEFT));
        SelectObject(dc, old);
    }
    void box(HDC dc, RECT r, COLORREF c) {
        auto prev = SelectObject(dc, GetStockObject(DC_BRUSH));
        auto color = SetDCBrushColor(dc, c);
        auto pen = SelectObject(dc, GetStockObject(NULL_PEN));
        RoundRect(dc, r.left, r.top, r.right, r.bottom, px(16), px(16));
        SelectObject(dc, pen);
        SetDCBrushColor(dc, color);
        SelectObject(dc, prev);
    }
    void paint(HDC dc) {
        bool ar = cfg->arabic != 0;
        auto t = [&](auto en, auto arabic) { return tr(ar, en, arabic); };
        RECT r{};
        GetClientRect(hwnd, &r);
        FillRect(dc, &r, bg);
        box(dc, {px(18), px(16), px(382), px(111)}, banner);
        text(dc, title, fg, L"TinyPaws", 32, 28, 260, 36, false, true);
        text(dc, normal, fg, t(L"Developed by Murad Adnan Khayoon", L"تطوير: مراد عدنان خيون"), 32, 65, 257,
             27);
        auto& img = renderer->image;
        if (gallery)
            portrait(dc, pick, px(mirror(292, 78)), px(23), px(78));
        else if (img.dc)
            AlphaBlend(dc, px(mirror(292, 78)), px(23), px(78), px(78), img.dc, 0, 0, img.width, img.width,
                       {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA});
        if (behaviorPage) {
            paintBehavior(dc, ar);
            return;
        }
        if (focusPage) {
            paintFocus(dc, ar);
            return;
        }
        if (gallery) {
            paintGallery(dc, ar);
            return;
        }
        if (about) {
            text(dc, title, fg, t(L"About TinyPaws", L"حول TinyPaws"), 24, 132, 352, 42, true);
            text(dc, bold, accent, L"v0.5.0-alpha.1   /   Windows x64", 24, 176, 352, 30, true, true);
            text(dc, bold, fg, t(L"Created & Developed by", L"إنشاء وتطوير"), 24, 226, 352, 25, true);
            text(dc, title, fg, t(L"Murad Adnan Khayoon", L"مراد عدنان خيون"), 24, 255, 352, 40, true);
            text(dc, normal, muted,
                 t(L"Copyright © 2026 Murad Adnan Khayoon.", L"حقوق النشر © 2026 مراد عدنان خيون"), 24, 302,
                 352, 26, true);
            text(dc, normal, muted, L"github.com/MURAD135", 24, 330, 352, 26, true, true);
            text(dc, normal, fg,
                 t(L"Works offline. No account or tracking.", L"يعمل دون اتصال أو حساب أو تتبّع."), 24, 385,
                 352, 28, true);
        } else {
            text(dc, bold, fg, t(L"Size", L"الحجم"), 22, 127, 140, 36);
            text(dc, bold, fg, t(L"Performance", L"الأداء"), 22, 177, 145, 36);
            text(dc, bold, fg, t(L"Appearance", L"المظهر"), 22, 227, 145, 36);

            auto message =
                error ? t(L"Could not save. Changes are temporary.", L"تعذّر الحفظ. التغييرات مؤقتة.")
                : recovery
                    ? t(L"Settings recovered. Check your choices.", L"استُعيدت الإعدادات. راجع اختياراتك.")
                    : t(L"Click to pet. Double-click to play. Drag to move.",
                        L"انقر للمداعبة، وانقر مرتين للعب، واسحب للنقل.");
            text(dc, normal, error || recovery ? accent : muted, message, 18, 401, 364, 30, true);
        }
    }
    void button(const DRAWITEMSTRUCT& b) {
        RECT r = b.rcItem;
        HDC dc = b.hDC;
        FillRect(dc, &r, bg);
        bool main = b.CtlID == ClosePanel || b.CtlID == Back || b.CtlID == SavePets || b.CtlID == SaveFocus ||
                    b.CtlID == SaveBehavior;
        bool hot = GetPropW(b.hwndItem, L"Hover") != nullptr;
        if (b.CtlID >= Pick0 && b.CtlID <= Pick4) {
            int i = int(b.CtlID) - Pick0;
            box(dc, r, (b.itemState & ODS_SELECTED) ? hover : i == pick ? accent : hot ? hover : tile);
            if (i == pick) {
                InflateRect(&r, -px(2), -px(2));
                box(dc, r, banner);
            }
            portrait(dc, i, px(6), px(5), px(56));
            if (draft.animals & (1u << i))
                box(dc, {px(23), px(60), px(45), px(64)}, dark ? RGB(101, 222, 187) : RGB(14, 112, 85));
            if (b.itemState & ODS_FOCUS) {
                InflateRect(&r, -px(3), -px(3));
                DrawFocusRect(dc, &r);
            }
            return;
        }
        box(dc, r, b.itemState & ODS_SELECTED ? muted : hot ? hover : main ? accent : tile);
        wchar_t name[100]{};
        GetWindowTextW(b.hwndItem, name, 100);
        if (b.CtlID >= SocialOption && b.CtlID <= SurfaceOption) {
            if (auto sep = wcsstr(name, L"  ·  ")) {
                *sep = 0;
                const auto label = sep + 5;
                const bool on = (b.CtlID == SocialOption     ? draft.social
                                 : b.CtlID == ExploreOption  ? draft.explore
                                 : b.CtlID == SurfaceOption  ? draft.ledges
                                 : b.CtlID == MomentumOption ? draft.momentum
                                                             : draft.shake) != 0;
                auto written = [&](const wchar_t* str, RECT inside, COLORREF color, UINT flags) {
                    auto prev = SelectObject(dc, bold);
                    SetTextColor(dc, color);
                    SetBkMode(dc, TRANSPARENT);
                    DrawTextW(dc, str, -1, &inside,
                              flags | DT_SINGLELINE | DT_NOPREFIX | DT_VCENTER |
                                  (cfg->arabic ? DT_RTLREADING : 0));
#ifdef TINYPAWS_UI_AUDIT
                    SIZE size{};
                    GetTextExtentPoint32W(dc, str, int(wcslen(str)), &size);
                    if (size.cx > inside.right - inside.left) {
                        overflowLine = int(b.CtlID);
                        needed = size.cx;
                        available = inside.right - inside.left;
                    }
#endif
                    SelectObject(dc, prev);
                };
                RECT titleRect{px(cfg->arabic ? 117 : 16), 0, px(cfg->arabic ? 344 : 243), r.bottom};
                written(name, titleRect, b.itemState & ODS_SELECTED ? base : fg,
                        cfg->arabic ? DT_RIGHT : DT_LEFT);
                RECT badge{px(cfg->arabic ? 8 : 253), px(5), px(cfg->arabic ? 107 : 352), r.bottom - px(5)};
                box(dc, badge, on ? banner : base);
                written(label, badge, on ? accent : muted, DT_CENTER);
                if (b.itemState & ODS_FOCUS) {
                    InflateRect(&r, -px(3), -px(3));
                    DrawFocusRect(dc, &r);
                }
                return;
            }
        }
        COLORREF color = b.itemState & ODS_SELECTED ? base : !hot && main ? base : fg;
        SetTextColor(dc, color);
        SetBkMode(dc, TRANSPARENT);
        auto prev = SelectObject(dc, b.CtlID == Quiet && cfg->arabic ? normal : bold);
        DrawTextW(dc, name, -1, &r,
                  DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX |
                      (cfg->arabic && b.CtlID != SizeCycle ? DT_RTLREADING : 0));
        SelectObject(dc, prev);
        if (b.itemState & ODS_FOCUS) {
            InflateRect(&r, -px(4), -px(4));
            DrawFocusRect(dc, &r);
        }
    }
    static LRESULT CALLBACK hotProc(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
        if (msg == WM_MOUSEMOVE && !GetPropW(w, L"Hover")) {
            SetPropW(w, L"Hover", HANDLE(1));
            TRACKMOUSEEVENT e{sizeof e, TME_LEAVE, w, 0};
            TrackMouseEvent(&e);
            InvalidateRect(w, nullptr, FALSE);
        } else if (msg == WM_MOUSELEAVE) {
            RemovePropW(w, L"Hover");
            InvalidateRect(w, nullptr, FALSE);
        }
        return DefSubclassProc(w, msg, wp, lp);
    }
    static int fitDpi(int requested, int width, int height) {
        return std::max(72, std::min({requested, width * 96 / 400, height * 96 / 500}));
    }
    void layout(bool center = false) {
        bool ar = cfg->arabic != 0;
        auto t = [&](auto en, auto arabic) { return tr(ar, en, arabic); };
        int prev = GetDlgCtrlID(GetFocus());
        RECT r{}, actual{};
        GetWindowRect(hwnd, &actual);
        int scale = GetDpiForWindow(hwnd);
        AdjustWindowRectExForDpi(&r, GetWindowLongW(hwnd, GWL_STYLE), FALSE,
                                 GetWindowLongW(hwnd, GWL_EXSTYLE), scale);
        MONITORINFO mi{sizeof mi};
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        auto a = mi.rcWork;
        int borderW = r.right - r.left, borderH = r.bottom - r.top;
        dpi = fitDpi(scale, a.right - a.left - borderW - 8, a.bottom - a.top - borderH - 8);
        style();
        int w = px(400) + borderW, h = px(500) + borderH;
        int x = center ? (a.left + a.right - w) / 2 : actual.left,
            y = center ? (a.top + a.bottom - h) / 2 : actual.top;
        SetWindowPos(hwnd, nullptr, std::max(int(a.left), std::min(x, int(a.right) - w)),
                     std::max(int(a.top), std::min(y, int(a.bottom) - h)), w, h,
                     SWP_NOACTIVATE | SWP_NOZORDER);
        SetWindowTextW(hwnd, behaviorPage ? t(L"TinyPaws · Behavior", L"TinyPaws · السلوك")
                             : focusPage  ? t(L"TinyPaws · Focus", L"TinyPaws · التركيز")
                             : gallery    ? t(L"TinyPaws · My pets", L"TinyPaws · حيواناتي")
                             : about      ? t(L"About TinyPaws", L"حول TinyPaws")
                                          : t(L"TinyPaws settings", L"إعدادات TinyPaws"));
        auto add = [&](int id, std::wstring label, int u, int v, int width, bool show = true) {
            HWND b = GetDlgItem(hwnd, id);
            if (!b) {
                b = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 1, 1, hwnd,
                                    HMENU(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr);
                SetWindowSubclass(b, hotProc, 1, 0);
            }
            SetWindowTextW(b, label.c_str());
            SendMessageW(b, WM_SETFONT, WPARAM(bold), FALSE);
            bool visible = behaviorPage ? id >= SocialOption
                           : focusPage  ? (id >= AvoidPointer && id <= CancelFocus)
                           : gallery    ? (id >= Pick0 && id <= CancelPets)
                                        : (show != about);
            int height = id >= Pick0 && id <= Pick4                             ? 68
                         : (id == Gallery || id == FocusPage || id == Behavior) ? 32
                                                                                : 38;
            SetWindowPos(b, nullptr, px(mirror(u, width)), px(v), px(width), px(height),
                         SWP_NOZORDER | SWP_NOACTIVATE | (visible ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
        };
        add(SizeDown, L"−", 168, 126, 42);
        add(SizeCycle, std::to_wstring(cfg->size) + L" px", 216, 126, 116);
        add(SizeUp, L"+", 338, 126, 42);
        add(ModeCycle, performance(cfg->mode, ar), 168, 176, 212);
        add(Theme,
            cfg->theme == 0   ? t(L"System", L"النظام")
            : cfg->theme == 1 ? t(L"Light", L"فاتح")
                              : t(L"Dark", L"داكن"),
            168, 226, 100);
        add(Language, ar ? L"English" : L"العربية", 276, 226, 104);
        add(Gallery, t(L"My pets", L"حيواناتي"), 20, 268, 116);
        add(Behavior, t(L"Behavior", L"السلوك"), 142, 268, 116);
        add(FocusPage, t(L"Focus", L"التركيز"), 264, 268, 116);
        auto state = [&](int v) { return v ? t(L"On", L"نعم") : t(L"Off", L"لا"); };
        add(Motion, std::wstring(t(L"Reduce motion · ", L"تقليل الحركة · ")) + state(cfg->reduce), 20, 306,
            176);
        add(Pin, std::wstring(t(L"Pin · ", L"تثبيت · ")) + state(cfg->pin), 204, 306, 176);
        add(Quiet, std::wstring(t(L"Full-screen hide · ", L"إخفاء بملء الشاشة · ")) + state(cfg->quiet), 20,
            354, 176);
        add(Pass, std::wstring(t(L"Click through · ", L"تمرير النقر · ")) + state(cfg->pass), 204, 354, 176);
        add(AboutPage, t(L"About", L"حول"), 20, 444, 176);
        add(ClosePanel, t(L"Done", L"تم"), 204, 444, 176);
        add(Back, t(L"Back to settings", L"العودة إلى الإعدادات"), 84, 444, 232, false);
        if (gallery) {
            for (int i = 0; i < SpeciesCount; ++i) {
                std::wstring name = species(i, ar);
                if (*draft.profiles[i].name)
                    name += std::wstring(L" · ") + draft.profiles[i].name;
                name += (draft.animals & (1u << i)) ? t(L" · On", L" · مفعّل") : t(L" · Off", L" · متوقف");
                add(Pick0 + i, name, 20 + 73 * i, 155, 68);
            }
            add(TogglePet,
                (draft.animals & (1u << pick)) ? t(L"Remove from desktop", L"إزالة من المكتب")
                                               : t(L"Add to desktop", L"إضافة إلى المكتب"),
                196, 235, 184);
            HWND input = GetDlgItem(hwnd, Nickname);
            HWND label = GetDlgItem(hwnd, NameLabel);
            if (!input) {
                label = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 1, 1,
                                        hwnd, HMENU(INT_PTR(NameLabel)), GetModuleHandleW(nullptr), nullptr);
                input = CreateWindowExW(0, L"EDIT", draft.profiles[pick].name,
                                        WS_VISIBLE | WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 1, 1, hwnd,
                                        HMENU(INT_PTR(Nickname)), GetModuleHandleW(nullptr), nullptr);
                SendMessageW(input, EM_SETLIMITTEXT, 23, 0);
            }
            SetWindowLongW(label, GWL_STYLE,
                           WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | (ar ? SS_RIGHT : SS_LEFT));
            SetWindowTextW(label, t(L"Pet name", L"اسم الحيوان"));
            SetWindowLongW(input, GWL_EXSTYLE, ar ? WS_EX_RTLREADING : 0);
            SetWindowLongW(input, GWL_STYLE,
                           WS_VISIBLE | WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL | (ar ? ES_RIGHT : ES_LEFT));
            for (HWND control : {input, label})
                SendMessageW(control, WM_SETFONT, WPARAM(bold), TRUE);
            SetWindowPos(label, nullptr, px(mirror(22, 132)), px(289), px(132), px(38),
                         SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowPos(input, nullptr, px(mirror(176, 194)), px(298), px(194), px(22),
                         SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            const wchar_t* paces[] = {t(L"Use group setting", L"حسب المجموعة"), t(L"Relaxed", L"هادئ"),
                                      t(L"Normal", L"عادي"), t(L"Energetic", L"نشيط")};
            add(Pace, paces[draft.profiles[pick].pace], 166, 343, 214);
            add(CancelPets, t(L"Cancel", L"إلغاء"), 20, 444, 176);
            add(SavePets, t(L"Save changes", L"حفظ التغييرات"), 204, 444, 176);
        } else {
            for (int i = Pick0; i <= CancelPets; ++i)
                if (auto control = GetDlgItem(hwnd, i))
                    ShowWindow(control, SW_HIDE);
        }
        if (focusPage) {
            for (int i = 0; i < FocusRules::slots; i++) {
                auto input = GetDlgItem(hwnd, AppInput0 + i);
                auto label = GetDlgItem(hwnd, AppLabel0 + i);
                if (!input) {
                    label = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0,
                                            1, 1, hwnd, HMENU(INT_PTR(AppLabel0 + i)),
                                            GetModuleHandleW(nullptr), nullptr);
                    input = CreateWindowExW(
                        0, L"EDIT", draft.focus.apps[i], WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                        0, 0, 1, 1, hwnd, HMENU(INT_PTR(AppInput0 + i)), GetModuleHandleW(nullptr), nullptr);
                    // Allow at least one excess character so a long paste cannot silently match a prefix.
                    SendMessageW(input, EM_SETLIMITTEXT, FocusRules::capacity, 0);
                }
                auto caption = std::wstring(t(L"App ", L"التطبيق ")) + std::to_wstring(i + 1);
                SetWindowLongW(label, GWL_STYLE,
                               WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | (ar ? SS_RIGHT : SS_LEFT));
                SetWindowTextW(label, caption.c_str());
                for (HWND control : {label, input})
                    SendMessageW(control, WM_SETFONT, WPARAM(bold), TRUE);
                SetWindowPos(label, nullptr, px(mirror(22, 92)), px(180 + i * 44), px(92), px(36),
                             SWP_NOZORDER | SWP_NOACTIVATE);
                SetWindowPos(input, nullptr, px(mirror(135, 234)), px(187 + i * 44), px(234), px(22),
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            add(AvoidPointer,
                std::wstring(t(L"Keep away from pointer · ", L"الابتعاد عن المؤشر · ")) +
                    state(draft.focus.avoid),
                20, 357, 360);
            add(CancelFocus, t(L"Cancel", L"إلغاء"), 20, 444, 176);
            add(SaveFocus, t(L"Save changes", L"حفظ التغييرات"), 204, 444, 176);
        }
        if (behaviorPage) {
            const auto row = [&](int id, const wchar_t* label, const wchar_t* value, int position) {
                add(id, std::wstring(label) + L"  ·  " + value, 20, 151 + position * 47, 360);
            };
            const wchar_t* shakeLevel[] = {t(L"Off", L"متوقّف"), t(L"Normal", L"عادية"),
                                           t(L"Sensitive", L"مرتفعة"), t(L"Firm", L"منخفضة")};
            row(SocialOption, t(L"Automatic play together", L"اللعب التلقائي مع رفيق"), state(draft.social),
                0);
            row(SurfaceOption, t(L"Use window edges", L"استخدام حواف النوافذ"), state(draft.ledges), 1);
            row(ExploreOption, t(L"Explore windows", L"استكشاف النوافذ تلقائيًا"), state(draft.explore), 2);
            row(MomentumOption, t(L"Glide on release", L"الاندفاع عند الإفلات"), state(draft.momentum), 3);
            row(ShakeOption, t(L"Shake sensitivity", L"حساسية الرجّ"), shakeLevel[draft.shake], 4);
            add(CancelBehavior, t(L"Cancel", L"إلغاء"), 20, 444, 176);
            add(SaveBehavior, t(L"Save changes", L"حفظ التغييرات"), 204, 444, 176);
        }
        int target =
            behaviorPage ? (prev >= SocialOption && prev <= SaveBehavior ? prev : SocialOption)
            : prev == Behavior && !about && !gallery && !focusPage ? Behavior
            : focusPage ? (appField(prev) || (prev >= AvoidPointer && prev <= CancelFocus) ? prev : AppInput0)
            : prev == FocusPage && !gallery && !about ? FocusPage
            : gallery                            ? (prev >= Pick0 && prev <= CancelPets ? prev : Pick0 + pick)
            : prev >= Pick0 && !about            ? Gallery
            : about                              ? Back
            : prev == Back                       ? AboutPage
            : prev > 0 && GetDlgItem(hwnd, prev) ? prev
                                                 : SizeCycle;
        SetFocus(GetDlgItem(hwnd, target));
        RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
    static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        auto p = reinterpret_cast<Panel*>(GetWindowLongPtrW(w, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            p = static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(w, GWLP_USERDATA, LONG_PTR(p));
            p->hwnd = w;
        }
        if (!p)
            return DefWindowProcW(w, msg, wp, lp);
        switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps);
            p->paint(dc);
            EndPaint(w, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            p->paint(HDC(wp));
            return 0;
        case WM_DRAWITEM:
            p->button(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));
            // Complete the last button before returning a cross-process print DC.
            if (wp == ClosePanel || wp == SaveBehavior || wp == SaveFocus || wp == SavePets || wp == Back)
                GdiFlush();
            return TRUE;
        case WM_ERASEBKGND:
            return TRUE;
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORSTATIC: {
            bool input = GetDlgCtrlID(HWND(lp)) == Nickname || appField(GetDlgCtrlID(HWND(lp)));
            SetTextColor(HDC(wp), p->fg);
            SetBkColor(HDC(wp), input ? p->tile : p->base);
            return LRESULT(input ? p->field : p->bg);
        }
        case WM_SIZE:
            p->animate(p->stopped);
            break;
        case WM_TIMER:
            if (wp == 9 && p->gallery && !p->stopped && !p->cfg->reduce && !IsIconic(w)) {
                p->previewFrame = (p->previewFrame + 1) % (columns * 2 - 2);
                for (int i = 0; i < SpeciesCount; i++)
                    if (auto b = GetDlgItem(w, Pick0 + i))
                        InvalidateRect(b, nullptr, FALSE);
                RECT h{p->px(p->mirror(292, 78)), p->px(23), p->px(p->mirror(292, 78) + 78), p->px(101)};
                InvalidateRect(w, &h, FALSE);
            }
            return 0;
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (appField(id) || id == Nickname) {
                if (appField(id) && HIWORD(wp) == EN_CHANGE && p->badApp >= 0) {
                    p->badApp = -1;
                    InvalidateRect(w, nullptr, FALSE);
                }
                if (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS)
                    InvalidateRect(w, nullptr, FALSE);
                return 0;
            }
            if (id == IDCANCEL && p->behaviorPage)
                id = CancelBehavior;
            if (id >= Behavior && id <= SaveBehavior) {
                p->behaviorCommand(id);
                return 0;
            }
            if (id == IDCANCEL && p->focusPage)
                id = CancelFocus;
            if (id >= FocusPage && id <= CancelFocus) {
                p->focusCommand(id);
                return 0;
            }
            if (id == IDCANCEL && p->gallery)
                id = CancelPets;
            if (id >= Gallery && id <= CancelPets) {
                p->galleryCommand(id);
                return 0;
            }
            if (id == IDCANCEL || id == ClosePanel) {
                DestroyWindow(w);
                return 0;
            }
            if (id == IDOK) {
                HWND b = GetFocus();
                if (p->focusPage && appField(GetDlgCtrlID(b)))
                    p->focusCommand(SaveFocus);
                else if (p->gallery && b == GetDlgItem(w, Nickname))
                    p->galleryCommand(SavePets);
                else if (IsChild(w, b))
                    SendMessageW(b, BM_CLICK, 0, 0);
                return 0;
            }
            SendMessageW(p->controller, WM_COMMAND, id, 0);
            return 0;
        }
        case WM_SETTINGCHANGE:
        case WM_DISPLAYCHANGE:
        case WM_THEMECHANGED:
            if (p->bg)
                p->layout();
            return 0;
        case WM_DPICHANGED: {
            auto r = reinterpret_cast<RECT*>(lp);
            p->dpi = HIWORD(wp);
            SetWindowPos(w, nullptr, r->left, r->top, 0, 0, SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER);
            p->layout();
            return 0;
        }
        case WM_DESTROY:
            p->behaviorPage = false;
            p->releaseFocus();
            p->releaseGallery();
            return 0;
        case WM_NCDESTROY:
            // WM_DESTROY runs while buttons may still reference our font.
            p->release();
            p->hwnd = nullptr;
            SetWindowLongPtrW(w, GWLP_USERDATA, 0);
            break;
        }
        return DefWindowProcW(w, msg, wp, lp);
    }
    void open(bool info) {
        if ((gallery || focusPage || behaviorPage) && hwnd) {
            ShowWindow(hwnd, SW_RESTORE);
            SetForegroundWindow(hwnd);
            return;
        }
        about = info;
        bool fresh = !hwnd;
        if (fresh)
            hwnd =
                CreateWindowExW(WS_EX_CONTROLPARENT, panelClass, L"TinyPaws",
                                WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, CW_USEDEFAULT,
                                CW_USEDEFAULT, 400, 500, nullptr, nullptr, GetModuleHandleW(nullptr), this);
        if (!hwnd)
            return;
        dpi = GetDpiForWindow(hwnd);
        layout(fresh);
        ShowWindow(hwnd, SW_RESTORE);
        SetForegroundWindow(hwnd);
        SetFocus(GetDlgItem(hwnd, info ? Back : SizeCycle));
    }
};
} // namespace paws
