// Hotbars: what the keys 1 to 8 bring to hand. Each has a name and eight places, for the game's own things and for hand tools the player has on them.
// The game's own 1 to 8 is none of them: it is what there is while no hotbar is picked.
#pragma once
#include "data.h"
#include <array>
#include <string>
#include <vector>

namespace hand {
constexpr int KEYS = 8;
struct GameItem { const char* id; const char* title; int tool, key; };                // tool: the game's own number for it. key: where the game has it
extern const GameItem GAME_ITEMS[10];                              // in the order of the game's keys
const GameItem* GameItemOf(const std::string& id);                 // null: it is none of the game's
const GameItem* GameItemOf(int tool);

struct Bar { std::string name; std::array<std::string, KEYS> on; Table row; };          // on: an id each, "" for nothing. row: as it was read, with what a newer version put in
class Bars {
public:
    const std::vector<Bar>& All() const { return all; }
    int Active() const { return active; }                          // -1: the game's own
    const Bar* Now() const { return active < 0 ? nullptr : &all[(size_t)active]; }
    void Use(int i);                                               // one that is not there: the game's own
    void Next();                                                   // after the last one comes the game's own
    int New();                                                     // it begins with what the game has on the keys
    void Delete(int i);
    std::string Rename(int i, const std::string& name);            // what it is called now: names are short, and no two are the same
    void Put(int i, int key, const std::string& item);             // key: 0 to 7
    std::string Print() const;
    bool Read(const std::string& text, std::string* why);          // false: nothing has changed
private:
    std::string Free(const std::string& name, int but) const;
    std::vector<Bar> all; int active = -1;
    double format = 1; Table top; std::vector<Section> strange;
};

// Which place is in hand, or -1. belt: the game's tool, 0 for none. held: the hand tool in the arms, "" for none
int InHand(const Bar& b, int belt, const std::string& held);

enum class Press { NOTHING, GAME, TAKE, AWAY, NOT_HERE, NOT_INSTALLED, OFF };          // OFF: putting tools away is switched off
struct Pocket { bool on = false, has = false, known = false; };   // switched on; that tool is in it; its mod is installed
Press Pressed(const Bar& b, int key, const std::string& held, const Pocket& p);
}
