#include "tools.h"
#include "hand/check.h"
#include "hand/names.h"
#include "hotbar.h"
#include "placing.h"
#include "stash.h"
#include "wheelbarrow.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>

using namespace host;
namespace tools {
static_assert(sizeof(HandPose) == sizeof(Pose) && sizeof(HandGrip) == sizeof(game::Grip) && sizeof(HandHalf) == sizeof(game::Half));
static HandPose ToSdk(const Pose& p) { HandPose q; memcpy(&q, &p, sizeof q); return q; }
static game::Half Size(const HandHalf& h) { return { h.x, h.y, h.z }; }

struct Tool { std::string id, item, file; HandTool t; int model = -1, nothing = -1; bool off = false; };
static std::deque<Tool> all;                                       // a deque: what points into it stays where it is
static Tool* in_hands = nullptr;
static int nothing = -1;                                           // a model one does not see, for what draws itself

static void Off(Tool& t, const char* where) {
    t.off = true;
    ml->Log(MOD, "%s: its mod failed in %s. It is not asked again until the game is started again", t.id.c_str(), where);
}
bool Add(const HandTool* tool, std::string* why) {
    std::vector<hand::Known> known{
        { "the wheelbarrow", barrows::SIZE }, { "the wheelbarrow's handles", barrows::HANDLES }, { "a lump of concrete", barrows::LUMP } };
    for (const Tool& t : all) known.push_back({ t.id, t.t.half });
    *why = hand::Wrong(tool, known);
    if (!why->empty()) return false;
    all.push_back({ tool->id, tool->item ? tool->item : "", tool->model ? tool->model : "", *tool });
    Tool& t = all.back();
    t.t.id = t.id.c_str(); t.t.item = t.item.c_str(); t.t.model = t.file.c_str();
    game::CallPiece(Size(t.t.half), tool->word);
    if (site && !t.file.empty()) t.model = game::LoadModel(site, t.file.c_str());
    return true;
}
void Open() {
    in_hands = nullptr;
    nothing = Model("nothing.mesh");
    for (Tool& t : all) {
        if (t.file.empty()) continue;
        t.model = game::LoadModel(site, t.file.c_str());
        if (t.model < 0) ml->Log(MOD, "%s: its model did not load", t.id.c_str());
    }
}
const char* Held() { return in_hands ? in_hands->id.c_str() : ""; }
bool Knows(const std::string& id) { return std::any_of(all.begin(), all.end(), [&](const Tool& t) { return t.id == id; }); }
bool KnowsKind(const std::string& kind) { return std::any_of(all.begin(), all.end(), [&](const Tool& t) { return hand::KindOf(t.id) == kind; }); }
bool TakeUp(const char* id) {
    for (const Tool& t : all) if (id && t.id == id) return host::TakeUp(Size(t.t.half), t.t.kg, nullptr);
    return false;
}

// Whoever stands still works where they look: the body comes round to it, which otherwise only walking does. Not with a long
// board in the arms, that would sweep things over. While E or R is held the body stays that way with any tool, also walking: so one
// can step back and draw a screed along, or a float
static void Turn(const HandTool& t, float heading, float yaw) {
    static double was[2];
    static float kept;
    static bool working;
    const bool still = std::hypot(me[0] - was[0], me[2] - was[1]) < .004, work = host::work_held || host::smooth_held;
    was[0] = me[0]; was[1] = me[2];
    if (!working || !work) kept = heading;
    working = work;
    if (!work && (!still || std::max(t.half.x, t.half.z) > .8f)) return;
    const float off = std::remainder(-yaw - 3.14159265f - kept, 6.2831853f);
    if (work || std::fabs(off) > .05f) game::Face(site, kept = std::remainder(kept + std::clamp(off, -.07f, .07f), 6.2831853f));
}
void Tick(int carried) {
    Tool* now = nullptr;
    Pose p;
    if (carried >= 0 && game::RockAt(site, (size_t)carried, &p))
        for (Tool& t : all) if (game::IsPiece(site, (size_t)carried, Size(t.t.half))) { now = &t; break; }
    if (in_hands && in_hands != now) {
        Tool& t = *in_hands;
        auto f = [&] { t.t.let_go(site); };
        if (t.t.let_go && !t.off && !Guard(f)) Off(t, "let_go");
    }
    in_hands = now;
    const Carried it = now ? Carried{ now->id.c_str(), Size(now->t.half), now->t.kg } : Carried{};
    const bool aims = placing::Tick(carried, now ? &it : nullptr);
    if (!hotbar::Tick(carried, now ? &it : nullptr, aims) && !aims) stash::Tick(carried, now ? &it : nullptr);
    if (!now || game::Carried(site) != carried) return;            // it was put down or away just now
    game::Grip& grip = game::HeldBy(site);
    memcpy(&grip, &now->t.grip, sizeof grip);
    game::HandsOnIt(site);
    if (!now->t.held || now->off || aims) return;                  // where it goes is all there is to say just now
    float heading, yaw, look = 0;
    if (game::Look(site, &heading, &yaw, &look)) Turn(now->t, heading, yaw);
    HandGrip mine = now->t.grip;
    HandHeld h{};
    h.site = site; h.at = ToSdk(p); h.look = look; h.grip = &mine;
    h.work_pressed = work_pressed; h.work_held = work_held; h.smooth_held = smooth_held;
    memcpy(h.me, me, sizeof h.me);
    auto f = [&] { now->t.held(&h); };
    if (!Guard(f)) { Off(*now, "held"); return; }
    // the tool may have been put away meanwhile
    if (game::Carried(site) >= 0) memcpy(&grip, &mine, sizeof grip);
}
void Draw(int carried) {
    static std::vector<size_t> pieces;                             // looked for once a frame, not once for each tool there is
    game::Pieces(site, &pieces);
    for (const size_t i : pieces)
        for (Tool& t : all) {
            Pose p;
            if (!game::IsPiece(site, i, Size(t.t.half))) continue;
            if (!game::RockAt(site, i, &p)) break;
            game::Wear(site, i, nothing);
            const HandPose at = ToSdk(p);
            auto f = [&] { t.t.draw(site, &at, (int)i == carried); };
            if (t.t.draw && !t.off) { if (!Guard(f)) Off(t, "draw"); }
            else game::Draw(site, t.model, p);
            break;
        }
}

void DrawThere(const char* id, const Pose& p, bool fits) {
    static const float BLUE[3] = { .5f, 1.6f, 3.6f }, RED[3] = { 3.6f, .5f, .4f };
    for (Tool& t : all) {
        if (t.id != id) continue;
        const size_t from = game::Drawn(site);
        const HandPose at = ToSdk(p);
        auto f = [&] { t.t.draw(site, &at, 0); };
        if (t.t.draw && !t.off) { if (!Guard(f)) Off(t, "draw"); }
        else game::Draw(site, t.model, p);
        game::Ghostly(site, from, fits ? BLUE : RED);
        return;
    }
}
void Unpack() {
    static uintptr_t was = 0;                                      // the one that is watched, and where it was the last time
    static double p0[3];
    static int still = 0;
    char name[96];
    for (size_t i = 0; i < game::Machines(site); i++) {
        const uintptr_t m = game::Machine(site, i);
        double at[3];
        if (!m || !game::Name(m, name, sizeof name) || !game::Where(m, at)) continue;
        const bool barrow = strstr(name, barrows::ITEM) != nullptr;
        const Tool* tool = nullptr;
        for (const Tool& t : all) if (!t.item.empty() && strstr(name, t.item.c_str())) tool = &t;
        if (!barrow && !tool) continue;

        const double moved = std::fabs(at[0] - p0[0]) + std::fabs(at[1] - p0[1]) + std::fabs(at[2] - p0[2]);
        if (m != was || !(moved <= .02)) { was = m; memcpy(p0, at, sizeof p0); still = 0; return; }
        if (++still < 4) return;
        was = 0;
        if (!game::SendBack(site, i)) return;
        const game::Half h = Size(barrow ? barrows::SIZE : tool->t.half);
        const double g = Ground(at[0], at[2]), stands = std::isfinite(g) ? std::max(g, at[1]) : at[1];      // it may lie on a truck
        const double put[3] = { at[0], stands + h.y + .01, at[2] };
        PutLoose(h, barrow ? barrows::KG : tool->t.kg, put, 0);
        return;
    }
    was = 0;
}
}
