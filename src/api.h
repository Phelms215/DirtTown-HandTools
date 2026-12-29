#pragma once
#include "../sdk/hand_tools.h"
extern bool on;                                                    // the game's version is known
extern "C" __declspec(dllexport) const HandToolsApi* HandToolsGet(int version);
