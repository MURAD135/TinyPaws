// Offline verification and motion review. Never reads the desktop.
#include "model.hpp"
#include "together.hpp"
#include "platforms.hpp"
#include "play.hpp"
#include "render.hpp"
#include <cstdio>
#include <chrono>
#include <vector>
#include <array>
#include <string>
bool rasterCompanions(int, int, int, DWORD*);
using namespace paws;
namespace {
void ensure(bool ok, int line) {
    if (!ok) {
        printf("verification failed at %d\n", line);
        exit(1);
    }
}
#define OK(x) ensure(SUCCEEDED(x), __LINE__)
#define CHECK(x) ensure(!!(x), __LINE__)
ComPtr<IWICImagingFactory> factory;
using Buffer = std::vector<unsigned>;
void place(Buffer& scene, int w, int h, const Surface& sprite, int x, int y) {
    int n = sprite.width;
    for (int row = 0; row < n; row++)
        for (int col = 0; col < n; col++) {
            if (x + col < 0 || x + col >= w || y + row < 0 || y + row >= h)
                continue;
            auto p = sprite.pixels[row * n + col];
            auto& dest = scene[(y + row) * w + x + col];
            unsigned inv = 255 - (p >> 24), mixed = 0xff000000u;
            for (int shift : {0, 8, 16})
                mixed |=
                    std::min<DWORD>(255u, ((p >> shift) & 255) + (((dest >> shift) & 255) * inv + 127) / 255)
                    << shift;
            dest = mixed;
        }
}
struct Review {
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    bool gif;
    int w, h;
    Review(LPCWSTR filename, int width, int height, bool animated) : gif(animated), w(width), h(height) {
        OK(factory->CreateStream(&stream));
        OK(stream->InitializeFromFilename(filename, GENERIC_WRITE));
        OK(factory->CreateEncoder(gif ? GUID_ContainerFormatGif : GUID_ContainerFormatPng, nullptr,
                                  &encoder));
        OK(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
        if (gif) {
            ComPtr<IWICMetadataQueryWriter> meta;
            OK(encoder->GetMetadataQueryWriter(&meta));
            PROPVARIANT prop{};
            prop.vt = VT_VECTOR | VT_UI1;
            BYTE app[] = "NETSCAPE2.0";
            prop.caub = {11, app};
            OK(meta->SetMetadataByName(L"/appext/application", &prop));
            BYTE data[] = {3, 1, 0, 0, 0};
            prop.caub = {5, data};
            OK(meta->SetMetadataByName(L"/appext/data", &prop));
        }
    }
    void append(Buffer& buffer, USHORT delay = 5) {
        ComPtr<IWICBitmap> b;
        OK(factory->CreateBitmapFromMemory(w, h, GUID_WICPixelFormat32bppBGRA, w * 4, w * h * 4,
                                           (BYTE*)buffer.data(), &b));
        ComPtr<IWICBitmapFrameEncode> f;
        OK(encoder->CreateNewFrame(&f, nullptr));
        OK(f->Initialize(nullptr));
        OK(f->SetSize(w, h));
        auto format = gif ? GUID_WICPixelFormat8bppIndexed : GUID_WICPixelFormat32bppBGRA;
        OK(f->SetPixelFormat(&format));
        if (gif) {
            ComPtr<IWICMetadataQueryWriter> m;
            OK(f->GetMetadataQueryWriter(&m));
            PROPVARIANT v{};
            v.vt = VT_UI2;
            v.uiVal = delay;
            OK(m->SetMetadataByName(L"/grctlext/Delay", &v));
            ComPtr<IWICPalette> colors;
            OK(factory->CreatePalette(&colors));
            OK(colors->InitializeFromBitmap(b.Get(), 256, FALSE));
            OK(f->SetPalette(colors.Get()));
            ComPtr<IWICFormatConverter> indexed;
            OK(factory->CreateFormatConverter(&indexed));
            OK(indexed->Initialize(b.Get(), format, WICBitmapDitherTypeNone, colors.Get(), 0,
                                   WICBitmapPaletteTypeCustom));
            OK(f->WriteSource(indexed.Get(), nullptr));
        } else
            OK(f->WriteSource(b.Get(), nullptr));
        OK(f->Commit());
    }
    void finish() { OK(encoder->Commit()); }
};
void verifyResource(LPCWSTR path) {
    HMODULE payload =
        LoadLibraryExW(path, nullptr, LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    CHECK(payload);
    auto get = [](HMODULE m) {
        HRSRC png = FindResourceW(m, MAKEINTRESOURCEW(120), RT_RCDATA);
        CHECK(png);
        return std::pair{LockResource(LoadResource(m, png)), SizeofResource(m, png)};
    };
    auto [a, n] = get(nullptr);
    auto [b, m] = get(payload);
    CHECK(a && b && n == m && m > 0 && memcmp(a, b, n) == 0);
    CHECK(FreeLibrary(payload));
    puts("PASS atlas bytes equal to extracted executable");
}
void inspect() {
    Tabby tabby;
    tabby.companions = rasterCompanions;
    int w = 8 * 166, h = 2 * 168;
    Buffer page(w * h, 0xfffdf4e9);
    std::fill(page.begin() + w * h / 2, page.end(), 0xff172731);
    int x = 0;
    for (int size : {24, 32, 48, 64, 96, 128, 160, 240}) {
        Surface a, b;
        CHECK(tabby.load(size) && a.create(size) && b.create(size));
        for (int i = 0; i < first(Count); i++) {
            CHECK(tabby.prepare(i));
            tabby.draw(a, i, false);
            tabby.draw(b, i, true);
            int solid = 0, partial = 0, zero = 0;
            for (int y = 0; y < size; y++)
                for (int u = 0; u < size; u++) {
                    auto p = a.pixels[y * size + u];
                    auto alpha = p >> 24;
                    CHECK(b.pixels[y * size + size - 1 - u] == p);
                    CHECK((p & 255) <= alpha && ((p >> 8) & 255) <= alpha && ((p >> 16) & 255) <= alpha);
                    if (alpha == 255)
                        solid++;
                    else if (alpha == 0)
                        zero++;
                    else
                        partial++;
                }
            CHECK(solid > size * size / 12 && partial > 0 && zero > size * size / 6 && a.pixels[0] == 0);
        }
        printf("atlas %d bytes=%zu versus raw=%d\n", size, tabby.retained,
               tabby.cell * tabby.cell * 4 * columns * rows);
        if (size <= 160) {
            tabby.draw(a, first(Walk) + 2, false);
            place(page, w, h, a, x + (166 - size) / 2, 164 - size);
            tabby.draw(b, first(Sit), true);
            place(page, w, h, b, x + (166 - size) / 2, 332 - size);
            x += 166;
        }
        printf("PASS %d px, %d poses, %d frames x 2 directions, alpha and mirror\n", size, Count,
               first(Count));
    }
    Surface a;
    CHECK(a.create(160) && tabby.load(160));
    tabby.draw(a, first(Sleeping), false);
    place(page, w, h, a, x, 4);
    tabby.draw(a, first(Happy) + 3, true);
    place(page, w, h, a, x, 172);
    Review preview(L"../evidence/a50/sizes.png", w, h, false);
    preview.append(page);
    preview.finish();
}
void family() {
    constexpr int n = 112, w = 5 * 132, h = 5 * 124;
    Buffer sheet(w * h, 0xfffef1de);
    std::fill(sheet.begin() + w * 248, sheet.end(), 0xff263242);
    for (int id = 0; id < 5; id++) {
        Tabby atlas;
        atlas.species = id;
        atlas.companions = rasterCompanions;
        Surface cell;
        CHECK(cell.create(n) && atlas.load(n));
        int clipped = 0;
        double cold[rows]{}, warm[rows]{};
        if (id != Ginger)
            CHECK(!atlas.retained);
        for (int i = 0; i < first(Count); i++) {
            auto t0 = std::chrono::steady_clock::now();
            CHECK(atlas.prepare(i));
            auto t1 = std::chrono::steady_clock::now();
            const auto retained = atlas.retained;
            CHECK(atlas.prepare(i) && retained == atlas.retained);
            if (i % columns == 0) {
                auto t2 = std::chrono::steady_clock::now();
                cold[i / columns] = std::chrono::duration<double, std::milli>(t1 - t0).count();
                warm[i / columns] = std::chrono::duration<double, std::milli>(t2 - t1).count();
                if (id != Ginger) {
                    int count = 0;
                    for (const auto& band : atlas.bands)
                        count += band.pixels != nullptr;
                    CHECK(count == i / columns + 1);
                }
            }
            atlas.draw(cell, i, false);
            int solid = 0;
            bool edge = false;
            for (int j = 0; j < n * n; j++) {
                auto pixel = cell.pixels[j];
                unsigned alpha = pixel >> 24;
                if (alpha > 240)
                    ++solid;
                if (alpha > 48 && (j % n == 0 || j % n == n - 1 || j / n == 0 || j / n == n - 1)) {
                    if (!edge)
                        printf("boundary id=%d cell=%d x=%d y=%d alpha=%u\n", id, i, j % n, j / n, alpha);
                    edge = true;
                }
                CHECK((pixel & 255) <= alpha && ((pixel >> 8) & 255) <= alpha &&
                      ((pixel >> 16) & 255) <= alpha);
            }
            CHECK(solid > n * n / 10);
            if (edge) {
                ++clipped;
                printf("edge id=%d index=%d\n", id, i);
            }
        }
        printf("species=%d bytes=%zu clipped=%d\n", id, atlas.retained, clipped);
        CHECK(clipped == 0);
        std::sort(cold, cold + rows);
        std::sort(warm, warm + rows);
        printf("strip sample n=%d cold_ms median=%.4f p95=%.4f max=%.4f warm_max=%.4f\n", rows,
               cold[(rows - 1) / 2], cold[(rows * 95 + 99) / 100 - 1], cold[rows - 1], warm[rows - 1]);
        int row = 0;
        for (auto p : {Walk, Sit, Run, Sleeping, Dizzy}) {
            atlas.draw(cell, first(p) + frames[p] / 3, false);
            place(sheet, w, h, cell, id * 132 + 10, row++ * 124 + 6);
        }
    }
    Review r(L"../alpha50/family.png", w, h, false);
    r.append(sheet);
    r.finish();
}
void playReview() {
    constexpr int width = 570, height = 310, n = 96, m = 40;
    Surface pet, icon, strip;
    Tabby cat;
    cat.companions = rasterCompanions;
    CHECK(pet.create(n) && icon.create(m) && strip.create(m, 12) && cat.load(n));
    auto readIcon = [&](int k) {
        int pixels = 0;
        for (int r = 0; r < m; r++)
            for (int j = 0; j < m; j++) {
                auto v = strip.pixels[r * m * 12 + k * m + j];
                icon.pixels[r * m + j] = v;
                if ((v >> 24) > 32)
                    pixels++;
                if (!r || !j || r == m - 1 || j == m - 1)
                    CHECK((v >> 24) < 32);
            }
        CHECK(pixels > 100);
    };
    Buffer cards(660 * 286, 0xfffdf0dc);
    for (int k = 0; k < 5; k++) {
        CHECK(rasterToy(ToyBall + k, m, strip.pixels));
        for (int i = 0; i < 12; i++)
            readIcon(i);
        readIcon(k == 2 ? 3 : 0);
        place(cards, 660, 286, icon, k * 132 + 47, 37);
        CHECK(cat.prepare(first(Reach) + 3));
        cat.draw(pet, first(Reach) + 3, false);
        place(cards, 660, 286, pet, k * 132 + 17, 72);
    }
    std::fill(cards.begin() + 660 * 178, cards.end(), 0xff263242);
    int i = 0;
    for (auto p : {Wiggle, Jump, Reach, ShakeOff, Land}) {
        CHECK(cat.prepare(first(p) + frames[p] / 2));
        cat.draw(pet, first(p) + frames[p] / 2, false);
        place(cards, 660, 286, pet, i++ * 132 + 17, 181);
    }
    Review still(L"../alpha50/toys.png", 660, 286, false);
    still.append(cards);
    still.finish();
    Review gif(L"../alpha50/play.gif", width, height, true);
    Buffer frame(width * height);
    auto rect = [&](int x, int y, int w, int h, unsigned c) {
        for (int line = y; line < y + h; ++line)
            std::fill_n(&frame[line * width + x], w, c);
    };
    auto ledge = [&](int l, int y, int w, int h) {
        rect(l + 3, y, w - 6, h, 0xffd3dfeb);
        rect(l, y + 3, w, h - 6, 0xffd3dfeb);
        rect(l + 1, y + 4, w - 2, h - 8, 0xff465268);
        rect(l + 1, y + 3, w - 2, 20, 0xff66768b);
        for (int j = 0; j < 3; j++)
            rect(l + w - 16 - j * 14, y + 10, 6, 5, j ? 0xffd5dde6 : 0xffffae80);
        rect(l + 14, y + 34, w / 2, 5, 0xff687890);
        rect(l + 14, y + 46, w * 2 / 3, 4, 0xff5b697f);
    };
    Area desk{0, 0, width, height - 16};
    auto bg = [&]() {
        std::fill(frame.begin(), frame.end(), 0xff233042);
        rect(0, height - 16, width, 16, 0xff40526b);
    };
    Cat c;
    c.fit(desk, n, true);
    c.x = 58;
    c.begin(Walk);
    Flight arc;
    Platform dest{};
    for (int j = 0; j < 140; j++) {
        bg();
        ledge(22, 224, 212, 64);
        ledge(306, 148, 228, 140);
        if (j == 0) {
            c.area = {22, 0, 234, 224};
            c.begin(Walk);
        }
        if (j == 26)
            c.begin(Wiggle);
        if (j == 37) {
            dest.x = 324;
            dest.bounds.top = 148;
            arc.begin(c, desk, dest);
        }
        if (j == 77)
            c.begin(Reach);
        if (j == 100)
            c.begin(ShakeOff);
        if (j == 118) {
            c.area = desk;
            c.begin(Fall);
        }
        if (j >= 37 && c.area.bottom == desk.bottom && j < 77) {
            if (arc.step(c, .05)) {
                c.area = {306, 0, 534, 148};
                c.begin(Land);
            }
        } else
            c.advance(.05);
        CHECK(cat.prepare(c.sprite()));
        cat.draw(pet, c.sprite(), c.direction() < 0);
        place(frame, width, height, pet, int(c.x + .5), int(c.y + .5));
        gif.append(frame);
    }
    for (int id = ToyBall; id <= ToyLaser; ++id) {
        CHECK(rasterToy(id, m, strip.pixels));
        Cat player;
        player.fit(desk, n, true);
        player.x = id == ToyBall ? 42 : 195;
        PlaySession game;
        game.start(id, player);
        for (int j = 0; j < (id == ToyBall ? 94 : 58); j++) {
            bg();
            player.advance(.05);
            CHECK(game.step(player, .05, 285 + 180 * std::sin(j * .12),
                            255 - 75 * (1 + std::sin(j * .18)) * .5));
            CHECK(cat.prepare(player.sprite()));
            cat.draw(pet, player.sprite(), player.direction() < 0);
            place(frame, width, height, pet, int(player.x + .5), int(player.y + .5));
            readIcon(game.frame());
            place(frame, width, height, icon, int(game.x + .5) - m / 2, int(game.y + .5) - m / 2);
            gif.append(frame);
        }
    }
    gif.finish();
    puts("PASS 60 toy frames. Model-driven review, 466 frames");
}
void socialReview() {
    constexpr int n = 96, w = 660, h = 205;
    Surface sprite;
    CHECK(sprite.create(n));
    Tabby cat, friendArt;
    cat.companions = friendArt.companions = rasterCompanions;
    friendArt.species = Midnight;
    CHECK(cat.load(n) && friendArt.load(n));
    Cat l, r;
    Area desk{0, 0, w, 177};
    l.fit(desk, n, true);
    r.fit(desk, n, true);
    l.x = 26;
    r.x = 222;
    l.facing = 1;
    r.facing = -1;
    l.begin(Idle);
    r.begin(Sit);
    r.species = Midnight;
    Together scene;
    CHECK(scene.startPair(l, r, 0, 1, 0, w));
    Review gif(L"../alpha50/together.gif", w, h, true);
    int count = 0;
    for (int step = 0; step < 250; step++) {
        if (scene.active()) {
            if (!scene.step(l, r, .05))
                scene.finish(l, r);
        } else {
            if (step == 199) {
                l.easeTo(Sit);
                r.easeTo(Sit);
            }
            if (step == 216)
                l.begin(Nest);
            if (step == 225)
                r.begin(Nuzzle);
            l.advance(.05);
            r.advance(.05);
        }
        Buffer pixels(w * h, 0xffffefd9);
        std::fill(pixels.begin() + 177 * w, pixels.end(), 0xffdba977);
        std::fill(pixels.begin() + 180 * w, pixels.end(), 0xff684839);
        for (auto pair : {std::pair{&l, &cat}, std::pair{&r, &friendArt}}) {
            auto& [actor, art] = pair;
            CHECK(art->prepare(actor->sprite()));
            art->draw(sprite, actor->sprite(), actor->direction() < 0);
            place(pixels, w, h, sprite, int(std::round(actor->x)), int(std::round(actor->y)));
        }
        gif.append(pixels);
        ++count;
    }
    gif.finish();
    CHECK(count == 250);
    printf("duo timeline frames=%d\n", count);
    constexpr int across = 10, sheetWidth = across * 112, height = 7 * 114;
    Buffer board(sheetWidth * height, 0xff22303e);
    int row = 0;
    for (Pose pose : {Walk, Run, Settle, Bow, Peer, Nuzzle, Nest}) {
        if (!(row % 2))
            std::fill_n(board.begin() + row * 114 * sheetWidth, 114 * sheetWidth, 0xfffff1e5);
        for (int j = 0; j < across; j++) {
            int idx = first(pose) + int(std::round(j * (frames[pose] - 1) / 9.));
            CHECK(cat.prepare(idx));
            cat.draw(sprite, idx, false);
            place(board, sheetWidth, height, sprite, j * 112 + 8, row * 114 + 8);
        }
        ++row;
    }
    Review study(L"../alpha50/steps.png", sheetWidth, height, false);
    study.append(board);
    study.finish();
}
void animate() {
    // Deliberately condensed sequence for visual review, no implication of a real desktop capture.
    constexpr int w = 520, h = 252;
    Tabby tabby;
    tabby.companions = rasterCompanions;
    Surface s;
    CHECK(tabby.load(112) && s.create(112));
    Cat c;
    c.fit({0, 0, w, h - 16}, 112, true);
    c.x = 8;
    c.begin(Walk);
    c.life = 5;
    Review gif(L"../alpha50/motion.gif", w, h, true);
    int total = 0;
    for (int i = 0; i < 324; i++) {
        if (i == 84)
            c.begin(Play);
        if (i == 120)
            c.begin(Sniff);
        if (i == 153)
            c.begin(Sit);
        if (i == 162)
            c.begin(Happy);
        if (i == 187) {
            c.facing = -1;
            c.begin(Run);
            c.life = 3;
        }
        if (i == 217)
            c.begin(Bat);
        if (i >= 239 && i < 254) {
            c.carry(i > 245);
            c.x = 214 + 54 * sin((i - 239) * 1.5);
            c.y = 60;
            c.clock = (i - 239) * .05;
        }
        if (i == 254)
            c.drop(true);
        c.advance(.05);
        CHECK(tabby.prepare(c.sprite()));
        tabby.draw(s, c.sprite(), c.direction() < 0);
        Buffer frame(w * h, 0xff22303e);
        std::fill(frame.begin() + w * (h - 16), frame.end(), 0xff354556);
        place(frame, w, h, s, int(c.x + .5), int(c.y + .5));
        gif.append(frame);
        total++;
    }
    gif.finish();
    printf("motion review %d frames\n", total);
}
} // namespace
int wmain(int argc, wchar_t** argv) {
    CHECK(argc == 2);
    OK(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
    OK(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    verifyResource(argv[1]);
    inspect();
    family();
    socialReview();
    animate();
    playReview();
    ComPtr<IWICBitmapDecoder> dec;
    OK(factory->CreateDecoderFromFilename(L"../alpha50/motion.gif", nullptr, GENERIC_READ,
                                          WICDecodeMetadataCacheOnDemand, &dec));
    UINT count{};
    OK(dec->GetFrameCount(&count));
    CHECK(count == 324);
    puts("PASS decoded animation count");
    dec.Reset();
    OK(factory->CreateDecoderFromFilename(L"../alpha50/play.gif", nullptr, GENERIC_READ,
                                          WICDecodeMetadataCacheOnDemand, &dec));
    OK(dec->GetFrameCount(&count));
    CHECK(count == 466);
    dec.Reset();
    OK(factory->CreateDecoderFromFilename(L"../alpha50/together.gif", nullptr, GENERIC_READ,
                                          WICDecodeMetadataCacheOnDemand, &dec));
    OK(dec->GetFrameCount(&count));
    CHECK(count == 250);
    dec.Reset();
    puts("PASS decoded two-pet sequence");
    factory.Reset();
    CoUninitialize();
    return 0;
}
