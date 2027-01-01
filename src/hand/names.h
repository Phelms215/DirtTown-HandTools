// What to call a tool in a list, and which of them stay in the hands. All there is to go by is its id: "power.wire_cutters"
#pragma once
#include <string>

namespace hand {
std::string TitleOf(const std::string& id);                        // "Wire cutters". "concrete.board_60_244.2" is "Board 60 244": the last number only tells pieces of one kind apart
std::string KindOf(const std::string& id);                         // "concrete.board_60_244" of that one: all of its pieces are one thing to the player
std::string OwnerOf(const std::string& id);                        // "Power"
bool Tied(const std::string& id);                                  // the end of a line, a cable or a hose that lies out there: an id that ends in _end or _out
}
