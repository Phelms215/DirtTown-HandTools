// The chainsaw's engine, out of the speakers. The game has no way in for a sound of ours, so Windows plays it
#pragma once
namespace sound {
void Saw(bool on, float rev, float load, float volume);            // each tick it is in the hands. When that stops, as in a menu, it goes quiet
}
