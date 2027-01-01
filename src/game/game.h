// The few things we ask of the game itself. All of it runs on the game's main thread and guards what it reads.
//   site.cpp      switching on, the open map and its save, where the player looks
//   draw.cpp      loading models and drawing them in the world
//   ground.cpp    reading and changing the ground
//   loose.cpp     things one lifts, drops and hauls
//   trees.cpp     trees and logs
//   machines.cpp  what stands on the site
//   belt.cpp      the strip at the foot of the screen, and the keys 1 to 8
#pragma once
#include "../../third_party/modloader/modloader.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct Pose { float x[4], y[4], z[4], pad[4]; double at[4]; };     // the game's own layout: left, up, forward, place
static_assert(sizeof(Pose) == 0x60);

namespace game {
// false: this version of the game is not known, and nothing here does anything. The log says so
bool Init(const MLApi* api, const char* mod, void (*on_draw)(uintptr_t site));

// ---- the site
bool SiteFiles(uintptr_t site, std::string* file, std::string* save, std::string* title);      // false on the main menu
bool Look(uintptr_t site, float* heading, float* yaw, float* pitch);                           // false when seated
void Face(uintptr_t site, float heading);                          // turns the figure on foot

// ---- models
int LoadModel(uintptr_t site, const char* path);                   // -1: it did not load. The game keeps one for each path
void Draw(uintptr_t site, int model, const Pose& at);              // only from on_draw
size_t Drawn(uintptr_t site);                                      // how much is in the picture so far
void Ghostly(uintptr_t site, size_t from, const float color[3]);   // all that came in since then shines in this color, and one sees through it
void Wear(uintptr_t site, size_t rock, int model);                 // only from on_draw: a rock looks like this 1 x 1 x 1 model, stretched to its size

// ---- the ground: cells with four layers each, from the bottom up
struct Layer { int material, extra; float thick; };                // extra: three bits of the game's own. They stay with the cell
float CellSize(uintptr_t site);                                    // 0: there is no ground
float Ground(uintptr_t site, double x, double z);                  // height in metres; not a number off the map
bool Cell(uintptr_t site, double x, double z, Layer out[4], float* base);
bool SetCell(uintptr_t site, double x, double z, const Layer in[4]);      // the game shows it a tick later
int Material(uintptr_t site, const char* name);                    // its number on this map, or -1

// ---- loose pieces. To the game each is a rock with corners of ours, so it carries, stacks, rides in a bed and is saved with
// no code of ours. Its half size tells one kind from another, and from real rocks.
struct Half { float x, y, z; };
struct Grip { float turn[4], hand[2][4], palm[2][4]; };            // how the piece in the arms is held, in its own frame
bool AddPiece(uintptr_t site, const Half& half, float kg, const double at[3], float yaw);
bool AddPiece(uintptr_t site, const Half& half, float kg, const double at[3], const float turn[4]);      // turn: x, y, z, w
bool IsPiece(uintptr_t site, size_t i, const Half& half);
void Pieces(uintptr_t site, std::vector<size_t>* out);              // all that are ours or another tool's: a handful among ten thousand rocks
void CallPiece(const Half& half, const char* four_letters);        // what the game's prompt says in place of "rock"
size_t Rocks(uintptr_t site);
bool RockAt(uintptr_t site, size_t i, Pose* out);
bool RockHalf(uintptr_t site, size_t i, Half* out);                // of any rock
bool RemoveRock(uintptr_t site, size_t i);                         // let go of first, when it is carried
int Carried(uintptr_t site);                                       // the one in the player's arms, or -1
bool LiftThis(uintptr_t site, size_t i, const double me[3]);                           // that one and no other, if it is in reach
const char* WhyNoLift(uintptr_t site);                             // why nothing can be lifted now
void Stands(const double me[3]);                                   // where the player is, every tick: a tool within an arm's length and a bow is in reach
Grip& HeldBy(uintptr_t site);
void HandsOnIt(uintptr_t site);                                    // the hands go to the points of the grip, not to the outside of the piece's box
bool WhenPutDown(bool (*wait)(uintptr_t site));                    // asked when the game is about to drop what is carried. true: not now. false: this version does not ask
void PutDown(uintptr_t site);                                      // what the game does then
bool Sight(uintptr_t site, double at[3], float way[3]);            // where the eyes are, and where they look. false: the game does not know yet
void HoldOn(uintptr_t site, bool on);                              // on: the piece just lifted stays in the hands when one walks off at once, or when something keeps it off them

// ---- trees and logs. A felled tree without its limbs is a log, and each piece of it is one of its own: the game weighs, moves and saves them
struct Tree {
    char kind[24];                                                 // the game's name: "pine"
    int id;                                                        // pieces of one tree have the same
    bool standing, bare;                                           // on its roots; without its limbs
    float low, high, whole;                                        // which part of the trunk it is, and how long that was up to where it forks, in metres from the foot
    float tall, middle;                                            // the tree with its crown; how far up it `at` is
    double up[3];                                                  // which way it points
    double at[3];                                                  // its foot while it stands, the middle of the whole tree when it does not
    double foot[2], ground;                                        // where it stood: all pieces of one tree have the same
};
struct Trunk { double a[3], b[3]; float ra, rb, low, high; };      // a stretch of it. low and high: how far up the tree
bool KnowsTrees();
size_t Trees(uintptr_t site);
bool TreeAt(uintptr_t site, size_t i, Tree* out);
void NearTrees(uintptr_t site, const double at[3], double within, std::vector<size_t>* out);
bool TrunkOf(uintptr_t site, size_t i, std::vector<Trunk>* out);
bool CutTrunk(uintptr_t site, size_t i, float up);                 // in two, so far up the tree
bool ShedLimbs(uintptr_t site, size_t i);                          // of one that lies
bool CutStanding(uintptr_t site, size_t i, float up, float gap, size_t* top);      // the stump has to be held. top: what was above, with its limbs on, loose on the stump
struct Limb { float base, tip; bool on; };                         // how far up the tree it begins, and where its far end was before anything bent it
bool LimbsOf(uintptr_t site, const double foot[2], std::vector<Limb>* out);      // of a tree that lies, as they are drawn. false: it is out of view
int DropLimbs(uintptr_t site, const double foot[2], uint64_t which);             // a bit for each. The number that was still on
bool Lies(uintptr_t site, size_t i, Pose* at, double middle[3]);   // middle: of its weight
bool Hold(uintptr_t site, size_t i, bool on);                      // on: nothing moves it, until this is off again
bool Swing(uintptr_t site, size_t i, const double speed[3], const double spin[3]);
bool ClearTree(uintptr_t site, size_t i);                          // it goes to splinters. The others may get other numbers

// ---- the strip at the foot of the screen. The game's tools have its own numbers, 0 for empty hands up to 9
constexpr int STRIP = 8;
struct Strip { struct Place { int tool = -1; const char* name = nullptr; } at[STRIP]; int in_hand = -1; };      // tool: -1 is none of the game's. name: what is written beside it while it is in hand
struct StripUse {
    int (*key)(uintptr_t site, int tool, int key);                 // one was pressed on foot, 1 to 8, which has this tool in the game. What comes: a tool, or -1 for nothing
    bool (*show)(Strip* out);                                      // false: as the game has it
    void (*icon)(void* list, int place, float x, float y, float size, uint32_t color, float line);      // for what is none of the game's. Its middle. list: an ImDrawList
};
bool UseStrip(const StripUse& use);                                // false: this version of the game does not let us
int ToolOf(uintptr_t site);                                        // the game's tool in hand
void TakeTool(uintptr_t site, int tool);                           // as its key does it
void ToolIcon(void* list, int tool, float x, float y, float size, uint32_t color, float line);      // the game's drawing of one

// ---- machines
size_t Machines(uintptr_t site);
uintptr_t Machine(uintptr_t site, size_t i);
bool Name(uintptr_t machine, char* out, int n);
bool Where(uintptr_t machine, double xyz[3]);
bool Yaw(uintptr_t site, size_t i, float* yaw);
bool Footprint(uintptr_t site, size_t i, float out[4]);            // what it covers, in its own frame: across from, to, along from, to
bool SendBack(uintptr_t site, size_t i);                           // to the station, at no cost
}
