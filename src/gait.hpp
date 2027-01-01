#pragma once
#include "poses.hpp"
#include <cmath>
#include <algorithm>
namespace paws {
// Coordinates in the artwork's 160-unit local frame. The body advances exactly one
// stride per cycle. During stance the paw cancels that translation at every phase.
constexpr double travelPerCycle(Species kind, bool run) {
    switch (kind) {
    case Corgi:
        return run ? 92. : 54.;
    case Penguin:
        return run ? 108. : 42.;
    case Bunny:
        return run ? 90. : 62.;
    default:
        return stride(run);
    }
}
struct PawStep {
    double reach{}, lift{}, flex{}, phase{}, support{};
};
inline PawStep footstep(Species species, bool run, double u, bool hind, bool distant) {
    constexpr double pi = 3.141592653589793;
    double offset =
        run ? ((hind ? 0. : .51) + (distant ? .095 : 0.)) : ((hind ? .235 : 0.) + (distant ? .5 : 0.));
    double contact = run ? .335 : .605;
    double height = run ? 16.5 : 10.5;
    if (species == Corgi) {
        offset = run ? ((hind ? .48 : 0) + (distant ? .5 : 0.)) : ((hind ? .21 : 0) + (distant ? .5 : 0.));
        contact = run ? .435 : .635;
        height = run ? 11. : 7.4;
    } else if (species == Penguin) {
        offset = distant ? .5 : 0.;
        contact = .61;
        height = 8;
    } else if (species == Bunny) {
        // The forepaws touch first, then the hind feet gather before take-off.
        offset = (hind ? .062 : .225) + (distant ? .026 : 0.);
        contact = hind ? .285 : .26;
        height = hind ? 11. : 8.;
    }
    double phase = u + offset;
    phase -= std::floor(phase);
    const auto d = travelPerCycle(species, run);
    if (phase <= contact)
        return {d * (contact * .5 - phase), 0, 0, phase, contact};
    double z = (phase - contact) / (1. - contact);
    double ease = z * z * (3 - 2 * z), lift = std::sin(pi * z);
    // Match both position and derivative where the toe leaves and returns to ground.
    double reach = d * (contact * (ease - .5) - (1 - contact) * z * (1 - z) * (1 - 2 * z));
    double toe = lift * lift * (1. + (hind ? .30 : .14) * std::cos(pi * z));
    return {reach, height * toe, toe * (hind ? 1. : -1.), phase, contact};
}
struct Spine {
    double drop{}, pitch{}, length{}, hip{}, shoulder{}, head{}, ear{}, tail{}, tip{};
};
inline Spine spine(bool run, double turns) {
    const double q = turns * 6.283185307179586;
    const double wave = std::cos(2 * q - (run ? 1.32 : .75));
    double hip = std::sin(q + .92), shoulder = std::sin(q - .64);
    return {(run ? 4.5 : 1.75) * wave + (run ? 1.3 : .42) * hip,
            (run ? 5.2 : 1.7) * std::sin(q - .7),
            1. + (run ? .077 : .019) * std::cos(q + 1.75),
            (run ? 3.3 : 1.9) * hip,
            (run ? 3.8 : 2.25) * shoulder,
            (run ? 1.65 : .78) * std::cos(2 * q - 2.35),
            (run ? 6. : 3.) * std::sin(2 * q - 2.9) + 1.6 * std::sin(q - .46),
            .84 * std::sin(q - .6) + .13 * std::sin(2 * q - 1.2),
            .78 * std::sin(q - 1.55) + .19 * std::sin(2 * q - 2.8)};
}
} // namespace paws
