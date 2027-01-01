// What a machine is made of, as the game has it: its parts, the boxes of their shape and the body each is in the physics. And a body that is taken out of
// the physics for a while: nothing pushes it, it pushes nothing, and it goes where it is told
#pragma once
#include "../hand/forks.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace game {
bool KnowsLoads();                                                 // false: this version keeps them in another way than expected. Nothing below does anything then
uintptr_t SpecOf(uintptr_t machine);                               // what its item's file says: the same for all of one kind. 0: cannot be read
int Parts(uintptr_t machine);
bool PartAt(uintptr_t machine, int part, forks::Frame* at, uint32_t* body);
bool Shape(uintptr_t machine, std::vector<forks::Box>* out);       // false: a part of it has a shape that is no box. out has the others then

bool HasLevers(uintptr_t machine);                                 // something one drives or works, not a thing that just lies there
bool Chained(uintptr_t site, uint32_t body);                       // a chain of the game's is on it

struct BodyNow { forks::Frame at; float kg = 0; bool free = false, ghost = false; };      // at: the middle of its weight, turned as its part is. free: things can push it
bool BodyAt(uintptr_t site, uint32_t body, BodyNow* out);
bool Ghost(uintptr_t site, uint32_t body, bool on);                // off: it weighs, falls and knocks against things again
bool Glide(uintptr_t site, uint32_t body, const forks::Frame& to, double dt);      // a ghost: it is there after the next step. to: as BodyNow's at
}
