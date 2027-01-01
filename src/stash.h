// Tools the player has put away on themselves, and the list to take them out of. Off unless the setting is on
#pragma once
#include "tools.h"
namespace stash {
void Open();                                                       // a map was opened
void Close();                                                      // the list
bool IsOpen();
void Tick(int carried, const tools::Carried* it);                  // it: null without a tool in hand
void Frame(uintptr_t site);

// For the hotbar. kind: as hand::KindOf has it
bool On();                                                         // the setting
std::string Holds(const tools::Carried* it);                       // the id of what is in the hands, also of a wheelbarrow that is pushed. "": no tool of ours
int Has(const std::string& kind);                                  // so many are put away
bool Installed(const std::string& kind);
bool Take(const std::string& kind, int carried, const tools::Carried* it);      // what is in the hands goes away first. false: the player has been told why not
bool PutAway(int carried, const tools::Carried* it, bool quiet = false);        // false: it stays in the hands, and the player knows why
}
