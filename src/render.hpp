#pragma once
#include "poses.hpp"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <memory>
#include <algorithm>
namespace paws {
using Microsoft::WRL::ComPtr;
struct Surface {
    HDC dc{};
    HBITMAP bitmap{};
    HGDIOBJ old{};
    DWORD* pixels{};
    int width{};
    Surface() = default;
    Surface(const Surface&) = delete;
    ~Surface() { clear(); }
    void clear() {
        if (dc && old)
            SelectObject(dc, old);
        if (bitmap)
            DeleteObject(bitmap);
        if (dc)
            DeleteDC(dc);
        dc = nullptr;
        bitmap = nullptr;
        pixels = nullptr;
        old = nullptr;
        width = 0;
    }
    bool create(int n, int wide = 1) {
        clear();
        BITMAPINFO bi{};
        bi.bmiHeader = {sizeof(BITMAPINFOHEADER), n * wide, -n, 1, 32, BI_RGB};
        dc = CreateCompatibleDC(nullptr);
        bitmap = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, reinterpret_cast<void**>(&pixels), nullptr, 0);
        if (!dc || !bitmap || !pixels) {
            clear();
            return false;
        }
        old = SelectObject(dc, bitmap);
        if (!old || old == HGDI_ERROR) {
            old = nullptr;
            clear();
            return false;
        }
        width = n;
        return true;
    }
};
struct Tabby {
    struct Span {
        unsigned offset;
        unsigned short begin, end;
    };
    struct Strip {
        std::unique_ptr<Span[]> lines;
        std::unique_ptr<DWORD[]> pixels;
    };
    std::array<Strip, rows> bands{};
    using Rasterize = bool (*)(int, int, int, DWORD*);
    Rasterize companions{};
    int species{};
    size_t retained{};
    static bool pack(Strip& band, const DWORD* pixels, int n, size_t& used) {
        band.lines.reset(new (std::nothrow) Span[n * columns]);
        if (!band.lines)
            return false;
        unsigned count = 0;
        for (int i = 0; i < n * columns; i++) {
            const auto* row = pixels + i * n;
            int left = 0, right = n;
            while (left < right && !row[left])
                ++left;
            while (right > left && !row[right - 1])
                --right;
            band.lines[i] = {count, (unsigned short)left, (unsigned short)right};
            count += right - left;
        }
        band.pixels.reset(new (std::nothrow) DWORD[std::max(1u, count)]);
        if (!band.pixels)
            return false;
        for (int i = 0; i < n * columns; i++) {
            auto l = band.lines[i];
            memcpy(band.pixels.get() + l.offset, pixels + i * n + l.begin, (l.end - l.begin) * 4);
        }
        used += sizeof(Span) * n * columns + count * 4;
        return true;
    }
    // The optional vector companions have 22 strips. Prepare a strip once on its first use.
    // The main cat still uses a single sequential decode of the embedded image.
    bool prepare(int idx) {
        if (idx < 0 || idx >= first(Count) || !cell)
            return false;
        int b = idx / columns;
        if (bands[b].pixels)
            return true;
        if (!companions || species == Ginger)
            return false;
        std::unique_ptr<DWORD[]> strip(new (std::nothrow) DWORD[cell * cell * columns]);
        Strip next;
        size_t cost = 0;
        if (!strip || !companions(species, cell, b, strip.get()) || !pack(next, strip.get(), cell, cost))
            return false;
        bands[b] = std::move(next);
        retained += cost;
        return true;
    }
    int cell{};
    bool load(int size) {
        const int n = std::min(size, species == Ginger ? side : 112);
        if (cell == n && (species != Ginger || bands[0].pixels))
            return true;
        if (species != Ginger) {
            if (!companions)
                return false;
            bands = {};
            cell = n;
            retained = 0;
            return true;
        }
        std::array<Strip, rows> tmp{};
        std::unique_ptr<DWORD[]> strip(new (std::nothrow) DWORD[n * n * columns]);
        if (!strip)
            return false;
        size_t used = 0;
        HRSRC asset = FindResourceW(nullptr, MAKEINTRESOURCE(120), RT_RCDATA);
        if (!asset)
            return false;
        HGLOBAL resource = LoadResource(nullptr, asset);
        if (!resource)
            return false;
        auto p = static_cast<BYTE*>(LockResource(resource));
        ComPtr<IWICImagingFactory> f;
        ComPtr<IWICStream> stream;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICFormatConverter> rgba;
        ComPtr<IWICBitmapScaler> scaled;
        UINT w{}, h{};
        if (!p ||
            FAILED(
                CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f))) ||
            FAILED(f->CreateStream(&stream)) ||
            FAILED(stream->InitializeFromMemory(p, SizeofResource(nullptr, asset))) ||
            FAILED(f->CreateDecoder(GUID_ContainerFormatPng, nullptr, &decoder)) ||
            FAILED(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand)) ||
            FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || w != columns * side ||
            h != rows * side || FAILED(f->CreateFormatConverter(&rgba)) ||
            FAILED(rgba->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                    nullptr, 0, WICBitmapPaletteTypeCustom)) ||
            FAILED(f->CreateBitmapScaler(&scaled)) ||
            FAILED(scaled->Initialize(rgba.Get(), n * columns, n * rows, WICBitmapInterpolationModeFant)))
            return false;
        for (int b = 0; b < rows; b++) {
            WICRect rect{0, b * n, columns * n, n};
            if (FAILED(scaled->CopyPixels(&rect, n * columns * 4, n * n * columns * 4,
                                          reinterpret_cast<BYTE*>(strip.get()))) ||
                !pack(tmp[b], strip.get(), n, used))
                return false;
        }
        bands = std::move(tmp);
        cell = n;
        retained = used;
        return true;
    }
    void draw(Surface& dest, int idx, bool flip) const {
        auto& band = bands[idx / columns];
        int n = dest.width;
        memset(dest.pixels, 0, n * n * 4);
        for (int y = 0; y < n; y++) {
            auto span = band.lines[(y * cell / n) * columns + idx % columns];
            if (span.begin == span.end)
                continue;
            auto from = band.pixels.get() + span.offset;
            auto to = dest.pixels + y * n;
            if (cell == n) {
                if (flip)
                    std::reverse_copy(from, from + span.end - span.begin, to + n - span.end);
                else
                    memcpy(to + span.begin, from, 4 * (span.end - span.begin));
            } else {
                int start = (span.begin * n + cell - 1) / cell, end = (span.end * n + cell - 1) / cell;
                for (int x = start; x < end; x++)
                    to[flip ? n - x - 1 : x] = from[x * cell / n - span.begin];
            }
        }
    }
};
struct Renderer {
    Tabby atlas;
    Surface image;
    int last = -1, dir{}, left{}, top{};
    bool paint(HWND pet, int x, int y, int n, int idx, int facing, bool force = false) {
        bool changed = force || idx != last || dir != facing || n != image.width;
        if (!changed && left == x && top == y)
            return true;
        if (image.width != n && (!atlas.load(n) || !image.create(n)))
            return false;
        if (!atlas.prepare(idx))
            return false;
        if (changed)
            atlas.draw(image, idx, facing < 0);
        POINT pos{x, y}, origin{};
        SIZE size{n, n};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(pet, nullptr, &pos, &size, image.dc, &origin, 0, &blend, ULW_ALPHA)) {
            image.clear();
            last = -1;
            return false;
        }
        last = idx;
        dir = facing;
        left = x;
        top = y;
        return true;
    }
};
} // namespace paws
