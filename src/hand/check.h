// What other mods hand over is looked at before it is used. Each says what is wrong, or "" when nothing is.
#pragma once
#include "../../sdk/hand_tools.h"
#include "barrow.h"
#include <string>
#include <vector>

namespace hand {
struct Known { std::string id; HandHalf half; };                   // the tools there are
bool SameSize(const HandHalf& a, const HandHalf& b);                // the game keeps sizes to about half a millimetre
std::string Wrong(const HandTool* tool, const std::vector<Known>& known);
std::string Wrong(const HandLoad* load, Load* out);                // out: the same in our own terms
void Fill(const Load& load, HandLoad* out);
}
