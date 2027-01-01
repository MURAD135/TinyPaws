#pragma once
#include "games.hpp"
#include "render.hpp"
#include "commands.hpp"
bool rasterToy(int type, int n, DWORD* pixels);
namespace paws {
struct ToyLayer {
    PlaySession game;
    Surface film;
    HWND win{};
    int lastFrame = -1, left{}, top{};
    ~ToyLayer() { close(); }
    void close() {
        if (win)
            DestroyWindow(win);
        win = nullptr;
        film.clear();
        game.type = 0;
        lastFrame = -1;
    }
    bool open(int id, Cat& c) {
        close();
        int sidePx = std::clamp(int(c.n * .38 + .5), 12, 112);
        if (!film.create(sidePx, 12) || !rasterToy(id, sidePx, film.pixels)) {
            close();
            return false;
        }
        win = CreateWindowExW(WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW |
                                  WS_EX_TOPMOST,
                              L"STATIC", L"TinyPaws.Play", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr,
                              GetModuleHandleW(nullptr), nullptr);
        if (!win) {
            close();
            return false;
        }
        game.start(id, c);
        return present();
    }
    bool present() {
        if (!win)
            return false;
        int n = film.width;
        POINT pos{LONG(std::lround(game.x - n * .5)), LONG(std::lround(game.y - n * .5))};
        int frame = game.frame();
        if (frame == lastFrame && left == pos.x && top == pos.y)
            return true;
        SIZE size{n, n};
        POINT origin{frame * n, 0};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(win, nullptr, &pos, &size, film.dc, &origin, 0, &blend, ULW_ALPHA)) {
            close();
            return false;
        }
        if (lastFrame < 0)
            ShowWindow(win, SW_SHOWNOACTIVATE);
        lastFrame = frame;
        left = pos.x;
        top = pos.y;
        return true;
    }
};
} // namespace paws
