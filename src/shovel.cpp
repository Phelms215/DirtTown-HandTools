// The shovel: it takes up the real ground and lays it down elsewhere
#include "shovel.h"
#include "tools.h"
#include "wheelbarrow.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace host;
namespace shovel {
constexpr double BLADE = .02;                                      // m3 on it
constexpr float LIES = .62f, CARRIES = .38f;                       // how far it is turned down: at ease, and with something on it
constexpr float ACROSS = .25f;                                     // and to the side: the back hand is at the right hip
// The left hand is on the shaft and the right one at its end. The game keeps the whole of a piece clear of the chest and brings the middle
// between the hands to where hands are, so hands further along would leave the shovel out of reach. For the same reason it is drawn NEARER
constexpr float NEARER = .13f, FRONT = -.31f - NEARER, BACK = -.67f - NEARER;

enum Stroke { REST, INTO, THROW };
static struct {
    int kind = -1; double m3 = 0;                                  // on the blade
    Stroke stroke = REST; float t = 0;                             // seconds into it
    double x = 0, z = 0; bool aimed = false, over = false;                       // where it works
    float pitch = LIES, slide = 0;                                 // how it is held now
    unsigned last = 0;                                             // smoothing
} spade;
static int body = -1, ring = -1, heap[hand::KIND_COUNT];

static void Aim(double fx, double fz, float look) {
    const double most = spade.m3 > 0 ? 2.4 : 1.15;
    const double away = std::clamp(1.5 / std::tan(std::clamp(-(double)look, .3, 1.3)), .9, most);
    spade.x = me[0] + fx * away; spade.z = me[2] + fz * away;
    const double g = Ground(spade.x, spade.z);
    spade.over = barrows::Over(spade.x, spade.z) != nullptr;                // a wheelbarrow stands there
    spade.aimed = !spade.over && std::isfinite(g) && std::fabs(g - (me[1] - .9)) < 1.6;
}
static void Unload(bool all) {                                     // what is on the blade goes where it is aimed
    if (spade.m3 <= 0) return;
    spade.m3 -= barrows::Drop(spade.kind, spade.x, spade.z, spade.m3);
    if (all || spade.m3 < 1e-6) { spade.m3 = 0; spade.kind = -1; }
}

// Each of these says how far down the shovel is to be turned, and how far it is pushed ahead
static float DigInto(float* slide) {
    spade.t += 1 / 60.f;
    const bool down = spade.t < .42f;
    if (spade.t >= .45f && spade.m3 <= 0) {
        const int k = hand::SoftAt(land, spade.x, spade.z);
        if (k >= 0) { spade.m3 = hand::Dig(land, spade.x, spade.z, k, BLADE); spade.kind = k; }
        if (spade.m3 < .001) {
            if (spade.m3 > 0) hand::Lay(land, spade.x, spade.z, spade.kind, spade.m3);
            spade.m3 = 0; spade.kind = -1; spade.stroke = REST;
            ml->Toast("It is too hard for a shovel");
        }
    }
    if (spade.t > .8f) spade.stroke = REST;
    *slide = down ? .16f : 0;
    return down ? .94f : .38f;
}
static float ThrowIt(float* slide) {
    spade.t += 1 / 60.f;
    if (spade.t >= .34f) Unload(false);
    if (spade.t > .6f) spade.stroke = REST;
    *slide = spade.t < .22f ? 0 : .12f;
    return spade.t < .22f ? .85f : .05f;
}
static float Loaded(double fx, double fz) {
    char s[96];
    double in = 0;
    const bool tray = barrows::Tray(fx, fz, spade.kind, &spade.x, &spade.z, &in);
    const barrows::Barrow* full = tray ? nullptr : barrows::Over(spade.x, spade.z);
    if (tray && in < 1e-6) snprintf(s, sizeof s, "The wheelbarrow is empty");
    else if (tray) snprintf(s, sizeof s, "The wheelbarrow is %.0f%% full", in / hand::HOLDS * 100);
    else if (full && full->load.kind != spade.kind) snprintf(s, sizeof s, "There is something else in the wheelbarrow");
    else if (full) snprintf(s, sizeof s, full->load.set ? "The concrete in the wheelbarrow is hard" : "The wheelbarrow is full");
    else snprintf(s, sizeof s, "On the blade: %s", hand::KINDS[spade.kind].title);
    const bool can = tray || spade.aimed;
    Card("Shovel", s, !can ? nullptr : tray ? "Throw it in the wheelbarrow" : "Throw it there");
    if (can && work_pressed) { spade.stroke = THROW; spade.t = 0; }
    return CARRIES;
}
static float Empty(float* slide) {
    const int under = spade.aimed ? hand::SoftAt(land, spade.x, spade.z) : -1;
    const char* state = spade.over ? "The wheelbarrow is in the way" : !spade.aimed ? "Look at the ground in front of you" : under < 0 ? "Too hard for a shovel" : hand::KINDS[under].title;
    Card("Shovel", state, under >= 0 ? "Dig" : nullptr, under >= 0 ? "Hold to smooth the ground" : nullptr);
    if (work_pressed && under >= 0) { spade.stroke = INTO; spade.t = 0; return LIES; }
    if (!smooth_held || under < 0) return LIES;
    if (ticks - spade.last >= 6) { spade.last = ticks; hand::Smooth(land, spade.x, spade.z); }
    *slide = .05f * std::sin(ticks * .15f);
    return .95f;
}

static void Turn(float* q, float pitch) {                          // down, then to the side
    const float sp = std::sin(pitch / 2), cp = std::cos(pitch / 2), sy = std::sin(ACROSS / 2), cy = std::cos(ACROSS / 2);
    q[0] = cy * sp; q[1] = sy * cp; q[2] = -sy * sp; q[3] = cy * cp;
}
static void Held(HandHeld* h) {
    double fx = h->at.at[0] - me[0], fz = h->at.at[2] - me[2];
    const double l = std::max(.05, std::hypot(fx, fz));
    fx /= l; fz /= l;
    if (spade.stroke == REST) Aim(fx, fz, h->look);
    float slide = 0;
    const float want = spade.stroke == INTO ? DigInto(&slide)
        : spade.stroke == THROW ? ThrowIt(&slide)
        : spade.m3 > 0 ? Loaded(fx, fz)
        : Empty(&slide);
    const float rate = spade.stroke == REST ? .10f : .16f;
    spade.pitch += (want - spade.pitch) * rate;
    spade.slide += (slide - spade.slide) * rate;
    Turn(h->grip->turn, spade.pitch);
    h->grip->hand[1][2] = BACK + spade.slide;                      // the back hand pushes, the shaft runs through the front one
}
static void LetGo(uintptr_t) { Unload(true); spade = {}; }

static void Draw(uintptr_t s, const HandPose* at, int held) {
    Pose p;
    memcpy(&p, at, sizeof p);
    const double up = held ? 0 : -.03, ahead = held ? spade.slide - NEARER : 0;
    for (int i = 0; i < 3; i++) p.at[i] += p.y[i] * up + p.z[i] * ahead;
    p.at[3] = p.at[2];
    game::Draw(s, body, p);
    if (!held) return;
    if (spade.m3 > 0) game::Draw(s, heap[spade.kind], p);
    if (spade.aimed && spade.stroke == REST) {
        Pose q{};
        q.x[0] = q.y[1] = q.z[2] = 1;
        q.at[0] = spade.x; q.at[1] = Ground(spade.x, spade.z) + .03; q.at[2] = q.at[3] = spade.z;
        if (std::isfinite(q.at[1])) game::Draw(s, ring, q);
    }
}

void Join() {
    HandTool t{};
    t.id = "hand_tools.shovel"; t.word = "tool"; t.item = "hand_tools_shovel";
    t.half = { .1117f, .0517f, .7093f }; t.kg = 3;
    t.grip = { {}, { { .02f, -.01f, FRONT, 0 }, { 0, .01f, BACK, 0 } }, { { -.7f, .7f, 0, 0 }, { 0, -1, 0, 0 } } };
    Turn(t.grip.turn, LIES);
    t.held = Held; t.let_go = LetGo; t.draw = Draw;
    std::string why;
    if (!tools::Add(&t, &why)) ml->Log(MOD, "%s", why.c_str());
}
void Open() {
    spade = {};
    body = Model("shovel.mesh"); ring = Model("aim.mesh");
    for (int i = 0; i < hand::KIND_COUNT; i++) {
        const std::string file = std::string("heap_") + hand::KINDS[i].name + ".mesh";
        heap[i] = land.number[i] < 0 || !hand::KINDS[i].soft ? -1 : Model(file.c_str());
    }
}
}
