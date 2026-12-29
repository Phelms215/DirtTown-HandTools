// All hand tools, ours and those of other mods: they come in the same way, through the SDK's HandTool
#pragma once
#include "host.h"

namespace tools {
bool Add(const HandTool* tool, std::string* why);
void Open();                                                       // a map was opened: their models
const char* Held();                                                // "" for none
bool TakeUp(const char* id);
void Tick(int carried);                                            // carried: the loose piece in the player's arms, or -1
void Draw(int carried);
void Unpack();                                                     // what the station delivered turns into the tool

// Calls into another mod's code. When that fails it is not called again, and we go on
template <class F> bool Guard(F& f) { __try { f(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
}
