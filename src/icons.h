// A small line drawing of each tool, in the manner of the game's own on its strip
#pragma once
#include <cstdint>
#include <string>
struct ImDrawList;
namespace icons { void Draw(ImDrawList* dl, const std::string& kind, float x, float y, float size, uint32_t color, float line); }      // x, y: its middle. One of the game's things, or a hand tool
