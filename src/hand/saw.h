// What a chainsaw does, without the game: which trunk its bar is at, and where along it; how long a cut takes; and how the engine sounds
#pragma once
#include <cstdint>
#include <vector>

namespace hand {
// A stretch of a trunk between two points of its middle line. low and high: how far up the whole tree those are, in metres
struct Stretch { double a[3], b[3]; float ra, rb, low, high; };
struct Touch {
    double away = 1e9;                                             // from the bar to the bark in metres. Below 0: inside the wood
    float up = 0, radius = 0;                                      // how far up the tree in metres, and how thick it is there
    double at[3] = {}, along[3] = {};                              // the middle of the trunk there, and which way it runs
};
Touch Nearest(const std::vector<Stretch>& trunk, const double from[3], const double to[3]);

constexpr float SHORTEST = .30f;                                   // metres: no piece gets shorter than this
constexpr float SAPLING = 4.5f;                                    // metres: a tree up to this high goes like brush does
bool CanCut(float low, float high, float up);                      // a trunk from low to high, cut at up
double CutSeconds(double thick);                                   // to get through a trunk so many metres thick
// A tree that was cut through tips over on the edge of its stump: first hardly, then faster, as a pole does that stands on its end
constexpr double LET_GO = .78;                                     // radians: from here on it falls by itself
double TipSpeed(double angle, double height);                      // radians a second
// The limbs of a tree that lies. Each comes off where the bar passes the trunk at its place
constexpr float WIDE = .55f;                                       // metres of the trunk to either side of the bar
float LimbPlace(float base, float tip, float whole);               // base, tip: how far up the tree the limb begins, and where its far end was
// The three spare bits of a ground cell's second layer are what grows on it. The saw takes the woody kinds; grass is left standing
enum { BARE = 0, UNDERGROWTH = 3, SAPLINGS = 5 };
bool Clears(int grows, double above);                              // above: how high over the ground the bar is, in metres

// A small two-stroke engine, made up sample by sample
class Engine {
public:
    static constexpr int RATE = 44100;
    static constexpr float CATCHES = 1.15f;                        // seconds from the first pull until it runs
    void Run(bool on);                                             // on: it is pulled twice, then it runs
    void Give(float rev, float load);                              // both 0 to 1: the trigger, and how hard the wood is on it
    void Make(int16_t* out, int n, float volume);
    float Rpm() const { return rpm; }
    bool Silent() const { return !on && rpm < 60 && loud < .001f; }
private:
    float Noise();
    bool on = false;
    float since = 0, rpm = 0, rev = 0, load = 0, phase = 0, beat = 1, loud = 0, body = 0, chain = 0, was = 0, dc = 0;
    double fired = 1;
    uint32_t seed = 1;
};
}
