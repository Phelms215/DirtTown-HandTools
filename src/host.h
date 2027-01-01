// Hand Tools in the game: which map and save are open, the player and their keys, the ground, and the loose things we put down
#pragma once
#include "../sdk/hand_tools.h"
#include "../third_party/modloader/modloader.h"
#include "game/game.h"
#include "hand/soil.h"
#include "hand/store.h"
#include <string>

namespace host {
extern const char* const MOD;
extern const MLApi* ml;
extern std::string folder;                                         // the mod's own, with a slash at its end
extern std::string home;                                           // where our files are in the player's profile. "": not found
extern uintptr_t site;                                             // 0 while no map is open
extern unsigned ticks;                                             // since the map was opened, 60 a second
extern double me[3];
extern bool work_pressed, work_held, smooth_held;                  // the keys, asked once a tick
extern bool typing;                                                // a window of ours has the keyboard
extern hand::Land& land;                                           // the ground of the open map
extern hand::Store store;

std::vector<hand::Kept> Open(uintptr_t site, const std::string& map, const std::string& save);      // what lay in the barrows of that save
void Keys();
void Rest();                                                       // a window of another mod has the keyboard just now
double Number(const char* setting, double least, double most, double otherwise);
double Ground(double x, double z);
int Model(const char* file);                                       // one of ours
void Card(const char* title, const char* state, const char* work, const char* smooth = nullptr, const char* hint = nullptr);

// Puts a loose piece on the map. When the game has no room for it there it is tried again a little higher until it has
void PutLoose(const game::Half& half, float kg, const double at[3], double yaw);
void PutWaiting();                                                 // now and then
// A new piece straight into the player's empty arms. toward: the way to try first
bool TakeUp(const game::Half& half, float kg, const float* toward);
int Find(const game::Half& half, const double at[3], double within);      // the nearest such piece, or -1
}
