// The wheelbarrow: what lies in it, how it follows the hands on its handles, and what stops it.
#pragma once
#include "soil.h"
#include <functional>
#include <string>
#include <vector>

namespace hand {
constexpr double HOLDS = .12;                                      // m3 in the tray
constexpr double WHEEL = .20;                                      // the wheel's radius
constexpr double GRIP_X = .28, GRIP_UP = .4257, GRIP_BACK = 1.6735;      // its handles, from the axle

// ---- what lies in it. Wet concrete gets older until it sets
struct Load { int kind = -1; double m3 = 0, age = 0; bool set = false; };
double Pour(Load& load, int kind, double m3);                      // how much of it goes in
enum class Turn { none, stiff, set };                              // what has just happened to the concrete
Turn Age(Load& load, double seconds, double lasts);
void Empty(Load& load);
std::string Says(const Load& load);                                // for the card: "Gravel, 60% full"

// ---- where it stands and what is in its way, all on the map: x and z, and a yaw whose 0 looks along z
struct Rect { double x = 0, z = 0; double yaw = 0, half_w = 0, half_l = 0; };
double Depth(const Rect& a, const Rect& b);                        // how far they reach into each other. 0 or less: there is room between them
struct Place { double x = 0, z = 0, yaw = 0; };                    // of its axle, and which way it points
Rect Covers(const Place& p);
enum { NO_SAY, BLOCKED, OPEN };
struct Around {
    std::vector<Rect> things;
    std::function<int(const Rect&)> say;                           // other mods: one of the three above
    std::function<double(double, double)> ground;                  // not a number off the map
};
// Rolls it as far towards `to` as there is room. false: something is in the way, and it only slid along that. It can always be pulled out of what it is in already
bool Roll(Place& at, const Place& to, const Around& around);
double Toward(double yaw, double to, double most);                 // turned that way by no more than that
// Which way it points from the player on: where they face. But one who turns away while something stops it draws it along behind them, until
// there is room to swing it round to the front
struct Way { double aim = 0; bool behind = false; double x = 0, z = 0; };
void Steer(Way& way, const Place& at, double me_x, double me_z, double facing, bool stopped, const Around& around);      // each tick
double Off(const Place& at, const Place& hands);                   // how far the hands are off its handles: from 1 on they do not hold on
// Whoever stands still keeps hold: they may stand too near, or still have to turn round to the handles. Whoever walks must not get
// further off than they were
struct Hold { double held = 0, walks = 0, least = 1e9; };          // seconds since taking hold, seconds since walking off, and the least it was off
bool LetsGo(Hold& hold, const Place& at, const Place& hands, double walked, bool stopped, double seconds);      // each tick. walked: metres since taking hold

// ---- how it hangs in the hands
struct Point { double x = 0, y = 0, z = 0; };
struct Frame { double x[3], y[3], z[3], at[3]; };                  // left, up, forward and place: at is the foot of its wheel
struct Reach { Place place; double pitch = 0; bool ok = false; };  // where it would be if nothing were in the way
Reach Follow(const Point& hold, double me_x, double me_z, double feet, const std::function<double(double, double)>& ground);
Frame Body(const Place& p, double axle_y, double pitch);

// ---- which of the game's loose pieces is which barrow: for each piece the number of the one known nearest to it, or -1. Those that
// lie closest together find each other first, and none is taken twice
std::vector<int> Match(const std::vector<Point>& pieces, const std::vector<Point>& known, double within);
}
