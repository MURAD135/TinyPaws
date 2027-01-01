// Offline, deterministic replay. Measure the cost of capacity misses and require identical images.
#include "model.hpp"
#include "render.hpp"
#include <cstdio>
#include <vector>
#include <chrono>
bool rasterCompanions(int, int, int, DWORD*);
using namespace paws;
int main() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
        return 1;
    int failures = 0;
    for (int size : {96, 112})
        for (int k = 1; k < SpeciesCount; k++) {
            Tabby reference, limited;
            reference.species = limited.species = k;
            reference.companions = limited.companions = rasterCompanions;
            Surface a, b;
            if (!reference.load(size) || !a.create(size) || !b.create(size))
                return 1;
            std::vector<int> path;
            for (unsigned pass = 0; pass < 2; pass++) {
                Cat c;
                c.seed = 90873 + pass * 8731 + k * 7;
                c.species = Species(k);
                c.fit({0, 0, 1680, 986}, size, true);
                c.begin(Walk);
                for (int tick = 0; tick < 600 * 24; tick++) {
                    int frame = c.sprite();
                    if (path.empty() || path.back() / columns != frame / columns)
                        path.push_back(frame);
                    c.advance(1. / 24);
                }
            }
            for (int i = 0; i < first(Count); i += columns)
                path.push_back(i);
            for (int frame : path)
                if (!reference.prepare(frame))
                    return 1;
            printf("reference id=%d n=%d strips=%d requests=%zu bytes=%zu\n", k, size, rows, path.size(),
                   reference.retained);
            for (int mib : {3, 4}) {
                limited = Tabby{};
                limited.species = k;
                limited.companions = rasterCompanions;
                if (!limited.load(size))
                    return 1;
                size_t misses = 0, peak = 0;
                double sum = 0, worst = 0;
                for (int frame : path) {
                    if (!limited.bands[frame / columns].pixels)
                        misses++;
                    auto t = std::chrono::steady_clock::now();
                    if (!limited.prepare(frame))
                        return 1;
                    limited.trim(mib * 1048576u, frame);
                    auto cost =
                        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t)
                            .count();
                    sum += cost;
                    worst = std::max(worst, cost);
                    peak = std::max(peak, limited.retained);
                    if (!limited.bands[frame / columns].pixels || limited.retained > mib * 1048576u)
                        return 1;
                    limited.draw(a, frame, false);
                    reference.draw(b, frame, false);
                    if (memcmp(a.pixels, b.pixels, size * size * 4))
                        ++failures;
                }
                printf("limit_MiB=%d id=%d n=%d misses=%zu peak=%zu prepare_ms=%.3f max_ms=%.3f\n", mib, k,
                       size, misses, peak, sum, worst);
            }
        }
    CoUninitialize();
    printf("failures=%d\n", failures);
    return failures ? 1 : 0;
}
