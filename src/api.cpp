// The table sdk/hand_tools.h describes, for other mods
#include "api.h"
#include "hand/check.h"
#include "tools.h"
#include "wheelbarrow.h"
#include <cmath>
#include <cstring>

using namespace host;
bool on = false;

static bool Here(uintptr_t s) { return on && site && s == site; }
static bool Refused(const std::string& why) {                      // true, and the log says why, when there is a why
    if (!why.empty()) ml->Log(MOD, "refused: %s", why.c_str());
    return !why.empty();
}
static bool Load(const HandLoad* load, hand::Load* out) {
    if (Refused(hand::Wrong(load, out))) return false;
    return out->kind < 0 || barrows::Knows(out->kind);
}

static int AddTool(const HandTool* tool) {
    std::string why;
    if (tools::Add(tool, &why)) return 1;
    Refused(why);
    return 0;
}
static int TakeUp(uintptr_t s, const char* tool) { return Here(s) && tools::TakeUp(tool); }
static const char* Held() { return tools::Held(); }
static void Show(const char* title, const char* state, const char* work, const char* smooth, const char* hint) {
    if (site && title && state) Card(title, state, work, smooth, hint);
}
static int LoadModel(uintptr_t s, const char* path) { return Here(s) && path ? game::LoadModel(s, path) : -1; }
static void Draw(uintptr_t s, int model, const HandPose* at) {
    if (!Here(s) || !at) return;
    Pose p;
    memcpy(&p, at, sizeof p);
    game::Draw(s, model, p);
}

static double Spill(uintptr_t s, const char* material, double x, double z, double m3) {
    return Here(s) && material && std::isfinite(x) && std::isfinite(z) ? barrows::Spill(hand::KindNamed(material), x, z, m3) : 0;
}
static int Takes(double (*take)(uintptr_t, const char*, double, double, double)) { return barrows::Takes(take); }

static void Fill(const barrows::Barrow& b, HandBarrow* o) {
    *o = {};
    o->id = b.id; o->at[0] = b.at.x; o->at[1] = b.at.y; o->at[2] = b.at.z; o->yaw = (float)b.yaw; o->held = b.held;
    hand::Fill(b.load, &o->load);
}
static double BarrowHolds() { return hand::HOLDS; }
static int Barrows(HandBarrow* out, int most) {
    const auto& all = barrows::All();
    for (int i = 0; out && i < most && i < (int)all.size(); i++) Fill(all[(size_t)i], &out[i]);
    return (int)all.size();
}
static int Barrow(uint32_t id, HandBarrow* out) {
    const barrows::Barrow* b = barrows::Get(id);
    if (b && out) Fill(*b, out);
    return b != nullptr;
}
static int SetLoad(uint32_t id, const HandLoad* load) {
    barrows::Barrow* b = barrows::Get(id);
    hand::Load l;
    if (!b || !Load(load, &l)) return 0;
    b->load = l;
    return 1;
}
static uint32_t AddBarrow(uintptr_t s, const double at[3], float yaw, const HandLoad* load) {
    hand::Load l;
    return Here(s) && at && std::isfinite(at[0] + at[1] + at[2] + yaw) && Load(load, &l) ? barrows::Add(at, yaw, l) : 0;
}
static int RemoveBarrow(uintptr_t s, uint32_t id) { return Here(s) && barrows::Remove(id); }
static int Way(int (*way)(uintptr_t, const HandSpot*)) { return barrows::Way(way); }

static const HandToolsApi API = { HAND_TOOLS_API, AddTool, TakeUp, Held, Show, LoadModel, Draw, Spill, Takes,
    BarrowHolds, Barrows, Barrow, SetLoad, AddBarrow, RemoveBarrow, Way, Rest };
extern "C" __declspec(dllexport) const HandToolsApi* HandToolsGet(int version) {
    return on && version >= 1 && version <= HAND_TOOLS_API ? &API : nullptr;
}
