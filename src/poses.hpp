#pragma once
#include <array>
namespace paws {
enum Pose {
    Walk,
    Run,
    Idle,
    Sit,
    Sleeping,
    Wake,
    Jump,
    Land,
    Fall,
    Carry,
    Happy,
    Play,
    Yawn,
    Stretch,
    Groom,
    Sniff,
    Bat,
    Pivot,
    Crouch,
    Dizzy,
    Shaken,
    Settle,
    Bow,
    Peer,
    Nuzzle,
    Nest,
    Listen,
    Eat,
    Tuck,
    Hop,
    Wiggle,
    Reach,
    ShakeOff,
    Count
};
constexpr std::array<int, Count> frames = {28, 24, 8,  12, 4, 6,  8,  6,  4,  6, 8, 8, 6, 8, 8, 8, 8,
                                           6,  6,  14, 6,  8, 10, 10, 10, 10, 6, 8, 6, 8, 6, 7, 6};
constexpr int first(int p) {
    int i = 0;
    while (p)
        i += frames[--p];
    return i;
}
constexpr int columns = 10, rows = (first(Count) + columns - 1) / columns, side = 160;
constexpr int coreRows = first(Peer) / columns;
static_assert(coreRows == 21 && first(Peer) % columns == 0);
constexpr double stride(bool running) {
    return running ? 112. : 66.;
}
enum Species {
    Ginger,
    Midnight,
    Corgi,
    Penguin,
    Bunny,
    SpeciesCount
};
constexpr int nearestStep(double turns, int count) {
    return static_cast<int>(turns * count + .5) % count;
}
} // namespace paws
