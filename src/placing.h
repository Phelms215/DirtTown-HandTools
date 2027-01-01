// A tool is put down where one looks: hold the key for a blueprint of it, let go and it lies there. A tap drops it, as the game does
#pragma once
#include "tools.h"
namespace placing {
void Join();
void Open();                                                       // a map was opened
bool Tick(int carried, const tools::Carried* it);                  // it: null without a tool in hand. true: the blueprint is up
void Draw();
}
