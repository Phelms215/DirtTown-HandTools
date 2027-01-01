// Line drawings of tools for the hotbar: on a sheet of 24 by 24 with its middle at 0, x to the right and y down
#pragma once
#include <string>
#include <utility>
#include <vector>
namespace hand {
struct Stroke { bool ring = false, closed = false; float r = 0; std::vector<std::pair<float, float>> at; };      // ring: a circle about the one point
std::string IconOf(const std::string& id);                         // its drawing, by the words in its id. "": there is none, and two letters stand for it
std::vector<Stroke> Strokes(const std::string& drawing);           // "M x y x y ..." a line, "Z" closes it, "O x y r" a circle
std::string LettersOf(const std::string& title);                   // "Jersey barrier" is "JB", "Shovel" is "SH"
}
