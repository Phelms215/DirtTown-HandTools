// The wheelbarrows on the map. Standing, each is one of the game's loose pieces. Pushed, the player carries only its handles, and the
// barrow rolls along with them as far as there is room.
#pragma once
#include "hand/barrow.h"
#include "host.h"

namespace barrows {
constexpr HandHalf SIZE = { .3317f, .3293f, .7013f }, HANDLES = { .0813f, .0787f, .2987f }, LUMP = { .1213f, .1017f, .1683f };
constexpr float KG = 26;
constexpr const char* ITEM = "hand_tools_wheelbarrow";

struct Barrow {
    uint32_t id = 0;
    hand::Point at; double yaw = 0;                                // the middle of its loose piece
    hand::Load load;
    bool held = false;
    unsigned seen = 0;                                             // the last tick its loose piece was there
    double roll = 0;                                               // of its wheel
};
const std::vector<Barrow>& All();
Barrow* Get(uint32_t id);

void Join();                                                       // once
void Open(const std::vector<hand::Kept>& kept);
void Close();
void Start();                                                      // once the map stands: puts back what was in the player's hands
void Tick(bool on_foot, int carried);
void Draw(int carried);
std::vector<hand::Kept> Kept();                                    // for the file

// Into a barrow, or to a mod that has a place for it. Both return how much was taken
double Spill(int kind, double x, double z, double m3, uint32_t except = 0);
double Drop(int kind, double x, double z, double m3, uint32_t except = 0);       // the same, and the rest goes on the ground
bool Takes(double (*take)(uintptr_t, const char*, double, double, double));
bool Way(int (*way)(uintptr_t, const HandSpot*));
bool Tray(double fx, double fz, int kind, double* x, double* z, double* m3);      // one in front of the player with room for this
bool Knows(int kind);                                              // this can lie in one, on this map
const Barrow* Over(double x, double z);                            // the one that stands there
uint32_t Add(const double at[3], double yaw, const hand::Load& load);
bool Remove(uint32_t id);
enum class Stowed { NONE, LOADED, DONE };                          // the player has no handles in hand; there is something in it; it is gone
Stowed Stow();                                                     // the one that is pushed just now
}
