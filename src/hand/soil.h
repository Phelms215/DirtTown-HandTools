// What a shovel does to the ground. The ground is cells of a quarter metre, each with four layers from the bottom up. No soil appears
// or vanishes here: what is dug is what is missing from the ground, and what is laid is all there.
// Nothing in src/hand knows of the game or of Windows, so test/run.sh can try all of it alone.
#pragma once
#include <string>
#include <vector>

namespace hand {
// What a shovel or a barrow can have in it, by the game's own names
struct Kind { const char *name, *title; bool soft; };             // soft: a shovel gets into it
constexpr Kind KINDS[] = {
    { "sand", "Sand", true }, { "gravel", "Gravel", true }, { "clay", "Clay", true }, { "snow", "Snow", true },
    { "duff", "Forest floor", true }, { "topsoil", "Topsoil", true }, { "moraine", "Moraine", true }, { "dirt", "Dirt", true },
    { "quartz_gravel", "Quartz gravel", true }, { "rusty_ore", "Ore", true }, { "rusty_ore_2", "Ore", true }, { "blue_ore_2", "Blue ore", true }, { "gold_ore", "Gold ore", true },
    { "asphalt", "Asphalt", false }, { "wet_concrete", "Wet concrete", false } };
constexpr int KIND_COUNT = sizeof KINDS / sizeof *KINDS, WET_CONCRETE = KIND_COUNT - 1;
int KindNamed(const std::string& name);                            // -1: none of these

struct Layer { int material = 0, extra = 0; float thick = 0; };
struct Land {
    float cell = .25f;
    int number[KIND_COUNT] = {};                                   // each kind's number on this map, or -1
    virtual ~Land() = default;
    virtual bool Get(double x, double z, Layer out[4], float* base) = 0;      // false off the map
    virtual bool Set(double x, double z, const Layer in[4]) = 0;
    int KindOf(int material) const;                                // -1: none of ours
};

int SoftAt(Land& land, double x, double z);                        // the kind a shovel would get into here, or -1
double Dig(Land& land, double x, double z, int kind, double m3);   // takes up to m3 out of a little hollow. How much it was
double Lay(Land& land, double x, double z, int kind, double m3);   // a heap with sides as steep as earth lies. How much was laid
double Smooth(Land& land, double x, double z);                     // a stroke that evens out what lies there. The worst difference before it in metres, or -1
}
