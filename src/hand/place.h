// Putting a tool down where one looks, in place of dropping it: what the key means, where the tool goes, and how it lies there. Nothing here asks the game
#pragma once
#include "forks.h"

namespace place {
using forks::Frame; using forks::High; using forks::V;

// The game drops a thing the moment its key goes down. We hold that back until it is clear what was meant
enum class Way { HOLD, TWICE };                                    // hold the key and let go; or two taps to begin and one to end
enum class Say { NOTHING, DROP, PLACE };                           // DROP: what the game wanted to do in the first place
class Press {
public:
    void Wants() { if (phase != SHOWS) owed = true; }              // the game was about to drop it, and was told to wait
    Say Tick(Way way, bool pressed, bool held);                    // once a tick, 60 a second. pressed: our key went down since the last one
    bool Shows() const { return phase == SHOWS; }                  // the picture of where it goes is up
    bool Forget();                                                 // the tool is gone, or a window is open. true: the game still has to drop it
private:
    enum { NONE, MAYBE, SHOWS } phase = NONE;
    bool owed = false;                                             // it still has to
    bool seen = false;                                             // our key was down since
    bool ends = false;                                             // TWICE: the last tap has begun
    int ticks = 0;
};

struct Size { double x, y, z; };                                   // half of it, as the game has it: left, up, forward
struct Spot { bool there = false; Frame at; const char* why = nullptr; };      // why: it does not go there

struct Sight { V eye; double yaw = 0, pitch = 0, body = 0, feet = 0; };      // yaw: 0 along +z. pitch: below 0 is down. body: how far ahead of the eye the player stands. feet: how high
using Solid = std::function<bool(const V&)>;                       // is something there
// turn: by how much the player has turned it. high: as in forks.h, how high it is at a place, looking down from below `from`
Spot Find(const Sight& who, double turn, const Size& half, const High& high, const Solid& solid);
void Turned(const Frame& f, float q[4]);                           // as a quaternion x, y, z, w
}
