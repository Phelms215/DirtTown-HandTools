// Loads on the forks of a loader, a telehandler or an excavator: where the tines of a machine are, when they are far enough under a load, how it then lies on
// them, and how it is set down. Nothing here asks the game, and no machine is known by its name: forks are told by their shape
#pragma once
#include <cmath>
#include <functional>
#include <vector>

namespace forks {
struct V { double x = 0, y = 0, z = 0; };
inline V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V operator*(V a, double k) { return { a.x * k, a.y * k, a.z * k }; }
inline double Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V Cross(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline double Long(V a) { return std::sqrt(Dot(a, a)); }
inline V Unit(V a) { const double l = Long(a); return l > 1e-12 ? a * (1 / l) : V{ 0, 1, 0 }; }

struct Frame {                                                     // how a part stands: its left, up and ahead, and its place
    V x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 }, at;
    V Out(V p) const { return at + x * p.x + y * p.y + z * p.z; }
    V In(V p) const { const V d = p - at; return { Dot(d, x), Dot(d, y), Dot(d, z) }; }
    V Turn(V d) const { return x * d.x + y * d.y + z * d.z; }
    V Back(V d) const { return { Dot(d, x), Dot(d, y), Dot(d, z) }; }
};
Frame Mul(const Frame& a, const Frame& b);                         // b, which is given in a's own space, in the world
Frame Rel(const Frame& a, const Frame& b);                         // the other way round
Frame Mix(const Frame& a, const Frame& b, double k);               // k: 0 is a, 1 is b
V Spin(const Frame& a, const Frame& b);                            // the turn from a to b: about this way, by so many radians as it is long

struct Box { int part = 0; V at; V x{ 1, 0, 0 }, y{ 0, 1, 0 }, z{ 0, 0, 1 }; V half; };      // of the shape of a machine, in its model's space
struct Tines { int part[2] = { 0, 0 }; V heel[2], tip[2]; V ahead, up; double length = 0, wide = 0; };      // in the model's space, heel and tip on top of the tine. wide: of one
bool FindTines(const std::vector<Box>& shape, Tines* out);         // false: these are no forks

struct Held { V heel[2], tip[2], ahead, up, side; };               // the tines in the world
Held Now(const Tines& t, const Frame& left, const Frame& right);

struct Load { V lo, hi; Frame at; double Tall() const { return hi.y - lo.y; } };      // the box it fills, in its own space
struct Look {
    bool before = false;                                           // the tines point at it, at the right height: it lets them in
    bool under = false;                                            // they are far enough in
    double in = 0, need = 0;                                       // m
    double off = 1e9;                                              // how far from straight, to choose the better of two
    const char* wrong = nullptr;                                   // what to do otherwise, when one is right before it
};
Look Before(const Held& t, const Load& l);
bool Clear(const Held& t, const Load& l, double room);             // nothing of the tines is in it or that near
bool Overlap(const Load& l, double room, const Frame& part, const Box& b);      // is some of that box in it. room: how much bigger it is taken, less than 0: smaller
Frame On(const Held& t, const Load& l);                            // how it lies on them: straight, in the middle, its near side at their back

double TopOf(const Frame& part, const Box& b, double x, double z);      // how high the top of that box is there. Not a number beside it

// What is under it where it is, and how it lies there. high: how high it is at a place, looking down from below `from`; not a number when there is nothing
using High = std::function<double(double x, double z, double from)>;
struct Down { bool there = false; double drop = 0; Frame at; };
Down Under(const Load& l, const High& high);
}
