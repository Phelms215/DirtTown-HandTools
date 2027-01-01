// What the keys 1 to 8 bring to hand, as the player has set it up. Nothing is changed until they have made a hotbar and picked it
#pragma once
#include "tools.h"
namespace hotbar {
void Join();                                                       // once
bool Works();                                                      // false: this version of the game does not let us
void Open();                                                       // a map was opened
void Close();                                                      // the menu
void Show();
bool Busy();                                                       // the menu is open, or one of our keys was pressed just now
bool Tick(int carried, const tools::Carried* it, bool aims);       // true: what is in the hands has changed. aims: the blueprint of a tool is up
void Frame(uintptr_t site);
}
