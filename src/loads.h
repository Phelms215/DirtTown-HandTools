// Forks that hold what they are driven under: a loader's, a telehandler's or an excavator's, of the game or of any mod
#pragma once
#include "hand/forks.h"
#include "hand/place.h"
namespace loads {
void Open();                                                       // a map was opened
void Tick();

// What is about a place: the ground, machines with what they carry, and loose pieces. Good for this tick
struct Around {
    forks::High high;                                              // as Under wants it
    place::Solid solid;                                            // is something there. Not the ground
    std::function<bool(const forks::Load&)> hits;                  // is something in that box
};
Around Near(const forks::V& at, double within, int but);           // but: that piece not
}
