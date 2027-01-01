#include "wheelbarrow.h"
#include "tools.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace host;
using hand::Point;
namespace barrows {
constexpr double MIDDLE = .64;                                     // its loose piece's middle, behind the axle. The ends of the handles stick out of it: one stands there
constexpr double TRAY = .15;                                       // its tray's, ahead of the piece's
constexpr double TIP = .50, POURS = .09;                           // radians beyond how it is held, and m3 a second
constexpr double KNOCK = .7;                                       // seconds between lumps
constexpr double LUMP_M3 = 8. * .1213 * .1017 * .1683, LUMP_KG = 2300;      // the second for each m3
constexpr unsigned GONE = 120;                                     // ticks
constexpr double HANDS_AHEAD = .23, HANDS_UP = .07, ARM = .45;                    // where the hands are, from the middle of the player

static std::vector<Barrow> all;
static uint32_t next_id = 1;
static int body = -1, wheel = -1, lump = -1, nothing = -1, fill[hand::KIND_COUNT], hard = -1;
static std::vector<double (*)(uintptr_t, const char*, double, double, double)> takers;
static std::vector<int (*)(uintptr_t, const HandSpot*)> ways;
static double sets_after = 600;

// the one in the hands
static struct {
    uint32_t id = 0;
    hand::Place at; double pitch = 0, axle_y = 0;                  // where it is
    bool stopped = false;
    hand::Hold hold; double from[2] = {};                          // where the player stood when they took it
    hand::Way way; bool off = false;                               // off: they have walked off with it
    bool let_go = false;                                           // of the key that took the handles: only then does it tip
    float tipping = 0; double tipped = 0; float knock = 0; int failed = 0;
    hand::Around around; unsigned looked = 0;
} push;

static game::Half Size(const HandHalf& h) { return { h.x, h.y, h.z }; }
static Point Of(const double v[3]) { return { v[0], v[1], v[2] }; }
const std::vector<Barrow>& All() { return all; }
Barrow* Get(uint32_t id) {
    for (Barrow& b : all) if (id && b.id == id) return &b;
    return nullptr;
}
static Barrow& New(const Point& at, double yaw) {
    Barrow b;
    b.id = next_id++; b.at = at; b.yaw = yaw; b.seen = ticks;
    all.push_back(b);
    return all.back();
}
static hand::Place Axle(const Barrow& b) { return { b.at.x + std::sin(b.yaw) * MIDDLE, b.at.z + std::cos(b.yaw) * MIDDLE, b.yaw }; }

// ---- stuff
bool Takes(double (*take)(uintptr_t, const char*, double, double, double)) {
    if (!take || takers.size() >= 32) return false;
    takers.push_back(take);
    return true;
}
bool Way(int (*way)(uintptr_t, const HandSpot*)) {
    if (!way || ways.size() >= 32) return false;
    ways.push_back(way);
    return true;
}
// Wet concrete always: where the map has none, other mods' forms still take it, and on the ground it goes to lumps
bool Knows(int kind) { return kind >= 0 && (land.number[kind] >= 0 || kind == hand::WET_CONCRETE); }
double Spill(int kind, double x, double z, double m3, uint32_t except) {
    if (!Knows(kind) || !(m3 > 0) || !std::isfinite(m3)) return 0;
    double left = m3;
    for (Barrow& b : all) {
        if (b.id == except) continue;
        const double tx = b.at.x + std::sin(b.yaw) * TRAY, tz = b.at.z + std::cos(b.yaw) * TRAY;
        if (std::hypot(tx - x, tz - z) < .62) left -= hand::Pour(b.load, kind, left);
    }
    for (size_t i = 0; i < takers.size() && left > 1e-9; i++) {
        double took = 0;
        auto f = [&] { took = takers[i](site, hand::KINDS[kind].name, x, z, left); };
        if (!tools::Guard(f)) {
            ml->Log(MOD, "a mod failed while something was poured. It is not asked again");
            takers.erase(takers.begin() + (ptrdiff_t)i--);
            continue;
        }
        if (std::isfinite(took)) left -= std::clamp(took, 0., left);
    }
    return m3 - std::max(left, 0.);
}
double Drop(int kind, double x, double z, double m3, uint32_t except) {
    const double taken = Spill(kind, x, z, m3, except);
    return taken + hand::Lay(land, x, z, kind, m3 - taken);
}
bool Tray(double fx, double fz, int kind, double* x, double* z, double* m3) {
    bool found = false;
    for (const Barrow& b : all) {
        const double tx = b.at.x + std::sin(b.yaw) * TRAY, tz = b.at.z + std::cos(b.yaw) * TRAY;
        const bool fits = b.load.m3 < 1e-6 || (b.load.kind == kind && !b.load.set && b.load.m3 < hand::HOLDS - .002);
        if (b.held || !fits || std::hypot(tx - me[0], tz - me[2]) > 2.6 || (tx - me[0]) * fx + (tz - me[2]) * fz < .2) continue;
        *x = tx; *z = tz; *m3 = b.load.m3;
        found = true;
    }
    return found;
}

const Barrow* Over(double x, double z) {
    for (const Barrow& b : all) {
        const double dx = x - b.at.x, dz = z - b.at.z, s = std::sin(b.yaw), c = std::cos(b.yaw);
        if (!b.held && std::fabs(dx * c - dz * s) < SIZE.x && std::fabs(dx * s + dz * c) < SIZE.z) return &b;
    }
    return nullptr;
}

// ---- standing about
static void See() {                                                // which loose piece is which barrow
    std::vector<Pose> pieces;
    std::vector<Point> there, known;
    std::vector<size_t> which, ours;                               // of all: those that stand about
    game::Pieces(site, &ours);
    for (const size_t i : ours)
        if (Pose p; game::IsPiece(site, i, Size(SIZE)) && game::RockAt(site, i, &p)) { pieces.push_back(p); there.push_back(Of(p.at)); }
    for (size_t i = 0; i < all.size(); i++) if (!all[i].held) { known.push_back(all[i].at); which.push_back(i); }
    const std::vector<int> found = hand::Match(there, known, 1.5);
    for (size_t i = 0; i < pieces.size(); i++) {
        Barrow& b = found[i] >= 0 ? all[which[found[i]]] : New(there[i], 0);
        b.at = there[i]; b.yaw = std::atan2(pieces[i].z[0], pieces[i].z[2]); b.seen = ticks;
    }
    std::erase_if(all, [](const Barrow& b) { return !b.held && ticks - b.seen > GONE && (ticks - b.seen) < 0x80000000u; });
}
static void Stand(Barrow& b) {                                     // on its legs, where it is
    const double g = Ground(b.at.x, b.at.z), y = std::isfinite(g) ? g : me[1] - .9;
    const double at[3] = { b.at.x, y + SIZE.y + .015, b.at.z };
    b.held = false; b.at.y = at[1];
    b.seen = ticks + 600;                                          // the game may find no room for it at once
    PutLoose(Size(SIZE), (float)(KG + 19 + b.load.m3 * 900), at, b.yaw);
}
static void NoHandles() {
    for (size_t i = game::Rocks(site); i-- > 0;) if (game::IsPiece(site, i, Size(HANDLES))) game::RemoveRock(site, i);
}
uint32_t Add(const double at[3], double yaw, const hand::Load& load) {
    if (!game::AddPiece(site, Size(SIZE), (float)(KG + 19 + load.m3 * 900), at, (float)yaw)) return 0;
    Barrow& b = New(Of(at), yaw);
    b.load = load;
    return b.id;
}
bool Remove(uint32_t id) {
    Barrow* b = Get(id);
    if (!b || b->held) return false;
    const double at[3] = { b->at.x, b->at.y, b->at.z };
    const int rock = Find(Size(SIZE), at, 1.5);
    if (rock >= 0 && !game::RemoveRock(site, (size_t)rock)) return false;
    std::erase_if(all, [&](const Barrow& o) { return o.id == id; });
    return true;
}

// ---- what is in its way
static void LookAround(const hand::Place& at, int carried) {
    push.looked = ticks;
    std::vector<hand::Rect>& things = push.around.things;
    things.clear();
    const double floor = push.axle_y - hand::WHEEL;
    for (size_t i = 0; i < game::Rocks(site); i++) {
        Pose p; game::Half h;
        if ((int)i == carried || !game::RockAt(site, i, &p) || !game::RockHalf(site, i, &h)) continue;
        if (std::hypot(p.at[0] - at.x, p.at[2] - at.z) > 8) continue;
        const float* axis[3] = { p.x, p.y, p.z };
        const float half[3] = { h.x, h.y, h.z };
        int longest = 0; double most = 0, tall = 0;
        for (int k = 0; k < 3; k++) {
            const double flat = std::hypot(axis[k][0], axis[k][2]) * half[k];
            tall += std::fabs(axis[k][1]) * half[k];
            if (flat > most) { most = flat; longest = k; }
        }
        // a wheel gets over what is low, and rolls below what is up on a truck
        if (p.at[1] + tall < floor + .12 || p.at[1] - tall > floor + .70) continue;
        hand::Rect r{ p.at[0], p.at[2], std::atan2(axis[longest][0], axis[longest][2]), 0, 0 };
        for (int k = 0; k < 3; k++) {
            r.half_l += std::fabs(axis[k][0] * std::sin(r.yaw) + axis[k][2] * std::cos(r.yaw)) * half[k];
            r.half_w += std::fabs(axis[k][0] * std::cos(r.yaw) - axis[k][2] * std::sin(r.yaw)) * half[k];
        }
        things.push_back(r);
    }
    for (size_t i = 0; i < game::Machines(site); i++) {
        double p[3]; float yaw, e[4];
        const uintptr_t m = game::Machine(site, i);
        if (!game::Where(m, p) || std::hypot(p[0] - at.x, p[2] - at.z) > 30) continue;
        if (p[1] < floor - .6 || p[1] > floor + 2) continue;       // buried, or high above
        if (!game::Yaw(site, i, &yaw) || !game::Footprint(site, i, e)) continue;
        if (!std::isfinite(e[0] + e[1] + e[2] + e[3]) || e[1] <= e[0] || e[3] <= e[2]) continue;
        const double mx = (e[0] + e[1]) / 2., mz = (e[2] + e[3]) / 2., s = std::sin(yaw), c = std::cos(yaw);
        const hand::Rect r{ p[0] + mx * c + mz * s, p[2] - mx * s + mz * c, yaw, (e[1] - e[0]) / 2., (e[3] - e[2]) / 2. };
        if (hand::Depth(r, { me[0], me[2], 0, .05, .05 }) > 0) continue;      // the player stands in there, so there is room under or in it
        things.push_back(r);
    }
}
static int AskWay(const hand::Rect& r) {
    int says = hand::NO_SAY;
    const HandSpot spot = { r.x, r.z, (float)r.yaw, (float)r.half_w, (float)r.half_l, push.axle_y - hand::WHEEL, push.axle_y - hand::WHEEL + .7 };
    for (size_t i = 0; i < ways.size(); i++) {
        int v = 0;
        auto f = [&] { v = ways[i](site, &spot); };
        if (!tools::Guard(f)) {
            ml->Log(MOD, "a mod failed when it was asked about a wheelbarrow's way. It is not asked again");
            ways.erase(ways.begin() + (ptrdiff_t)i--);
            continue;
        }
        if (v == HAND_BLOCKED) return hand::BLOCKED;
        if (v == HAND_OPEN) says = hand::OPEN;
    }
    return says;
}

// ---- pushing it
static void PutDown() {
    game::HoldOn(site, false);
    NoHandles();
    if (Barrow* b = Get(push.id)) {
        if (push.tipped > 0) { hand::Pour(b->load, b->load.kind, push.tipped); push.tipped = 0; }
        Stand(*b);
    }
    push = {};
}
Stowed Stow() {
    const Barrow* b = push.id ? Get(push.id) : nullptr;
    if (!b) return Stowed::NONE;
    if (b->load.m3 > 1e-6) return Stowed::LOADED;
    const uint32_t id = b->id;
    game::HoldOn(site, false);
    NoHandles();
    std::erase_if(all, [&](const Barrow& o) { return o.id == id; });
    push = {};
    return Stowed::DONE;
}
static bool Behind(const Barrow& b) {                              // the player stands between its handles or behind them
    const double dx = me[0] - b.at.x, dz = me[2] - b.at.z, s = std::sin(b.yaw), c = std::cos(b.yaw);
    const double along = dx * s + dz * c, across = dx * c - dz * s;
    return along < -.50 && along > -2.7 && std::fabs(across) < .8 && std::fabs(me[1] - b.at.y) < 1.4;
}
static void Take(Barrow& b, int rock) {                            // rock: its loose piece, which goes. The player has the handles then
    if (rock < 0 || !game::RemoveRock(site, (size_t)rock)) return;
    const float toward = (float)b.yaw;
    if (!TakeUp(Size(HANDLES), (float)(8 + b.load.m3 * 250), &toward)) { Stand(b); return; }
    push = {};
    push.id = b.id; push.at = Axle(b); push.from[0] = me[0]; push.from[1] = me[2]; push.way.aim = b.yaw;
    push.axle_y = b.at.y - SIZE.y + hand::WHEEL;
    push.around.ground = Ground; push.around.say = AskWay;
    b.held = true;
    game::HoldOn(site, true);
}
static void Lifted(int carried) {                                  // with the game's own key, whole. One takes a barrow by its handles
    Pose p;
    if (!game::RockAt(site, (size_t)carried, &p)) return;
    Barrow* b = nullptr;
    double best = 1.5;
    for (Barrow& k : all) {
        const double d = std::hypot(k.at.x - p.at[0], k.at.z - p.at[2]);
        if (!k.held && d < best) { best = d; b = &k; }
    }
    if (!b) return;
    if (Behind(*b)) { Take(*b, carried); return; }
    if (!game::RemoveRock(site, (size_t)carried)) return;
    Stand(*b);
    ml->Toast("Go round to the handles to take it");
}
static bool TakeHold() {                                           // with empty hands
    for (Barrow& b : all) {
        if (b.held || ticks - b.seen > 30 || !Behind(b)) continue;
        Card("Wheelbarrow", hand::Says(b.load).c_str(), "Take the handles");
        if (!work_pressed) return true;
        const double at[3] = { b.at.x, b.at.y, b.at.z };
        Take(b, Find(Size(SIZE), at, .8));
        return true;
    }
    return false;
}
static void Hands(const Pose& p, const hand::Frame& f) {           // on the handles, wherever those are
    game::Grip& g = game::HeldBy(site);
    const float h = std::sqrt(.5f);                                // the loose piece lies across the body
    g.turn[0] = g.turn[2] = 0; g.turn[1] = g.turn[3] = h;
    const float* axis[3] = { p.x, p.y, p.z };
    for (int k = 0; k < 2; k++) {
        const double side = k ? -hand::GRIP_X : hand::GRIP_X, up = hand::GRIP_UP + hand::WHEEL;
        double d[3];
        for (int i = 0; i < 3; i++) d[i] = f.at[i] + f.x[i] * side + f.y[i] * up - f.z[i] * hand::GRIP_BACK - p.at[i];
        // the game brings the piece to the hands and the hands to these: too far apart, and the one chases the other across the map
        const double far_off = std::hypot(d[0], d[1], d[2]);
        if (far_off > ARM) for (double& v : d) v *= ARM / far_off;
        for (int i = 0; i < 3; i++) g.hand[k][i] = (float)(d[0] * axis[i][0] + d[1] * axis[i][1] + d[2] * axis[i][2]);
        g.hand[k][3] = 0;
        g.palm[k][0] = g.palm[k][2] = g.palm[k][3] = 0; g.palm[k][1] = -1;
    }
}
static void PourOut(Barrow& b, double fx, double fz) {
    const double d = std::min(b.load.m3, POURS / 60);
    const int kind = b.load.kind;
    b.load.m3 -= d; push.tipped += d;
    if (push.tipped < .008 && b.load.m3 > 1e-6) return;            // 1e-6 is empty everywhere
    const double out = Drop(kind, push.at.x + fx * .35, push.at.z + fz * .35, push.tipped, b.id);
    b.load.m3 += std::max(0., push.tipped - out);                  // what found no place stays in
    push.tipped = 0;
    if (b.load.m3 < 1e-6) hand::Empty(b.load);
}
static void KnockOut(Barrow& b, double fx, double fz) {            // a lump at a time. They lie about as loose pieces one can carry off
    push.knock += 1 / 60.f;
    if (push.knock < KNOCK) return;
    push.knock = 0;
    const double m3 = b.load.m3 < LUMP_M3 * 1.5 ? b.load.m3 : LUMP_M3, side = ((int)(b.load.m3 / LUMP_M3) % 3 - 1) * .22;
    const double at[3] = { push.at.x + fx * .55 + fz * side, push.axle_y + .15, push.at.z + fz * .55 - fx * side };
    if (!game::AddPiece(site, Size(LUMP), (float)(m3 * LUMP_KG), at, (float)(push.at.yaw + side * 4))) {
        if (++push.failed < 3) return;                             // the game makes no lump here: it comes out as rubble
        hand::Lay(land, at[0], at[2], hand::KindNamed("gravel"), m3);
    }
    push.failed = 0;
    b.load.m3 -= m3;
    if (b.load.m3 < 1e-6) hand::Empty(b.load);
}
static void Push(const Pose& p, int carried) {
    Barrow* b = Get(push.id);
    if (!b) { game::HoldOn(site, false); NoHandles(); push = {}; return; }
    // It follows the player, not the piece in their arms: that one gets caught on things. Who has not walked yet still turns round to it
    const double walked = std::hypot(me[0] - push.from[0], me[2] - push.from[1]);
    float facing = 0, yaw = 0, look = 0;
    if (walked > .08) push.off = true;
    if (push.off && game::Look(site, &facing, &yaw, &look)) hand::Steer(push.way, push.at, me[0], me[2], facing, push.stopped, push.around);
    const double hx = std::sin(push.way.aim) * HANDS_AHEAD, hz = std::cos(push.way.aim) * HANDS_AHEAD;
    const hand::Reach want = hand::Follow({ me[0] + hx, me[1] + HANDS_UP, me[2] + hz }, me[0], me[2], Ground(me[0], me[2]), Ground);
    if (want.ok) {
        if (push.looked == 0 || ticks - push.looked >= 6) LookAround(push.at, carried);
        const hand::Place was = push.at;
        push.stopped = !hand::Roll(push.at, want.place, push.around);
        push.pitch = want.pitch;
        const double g = Ground(push.at.x, push.at.z);
        if (std::isfinite(g)) push.axle_y = g + hand::WHEEL;
        const double fx = std::sin(push.at.yaw), fz = std::cos(push.at.yaw);
        b->roll += ((push.at.x - was.x) * fx + (push.at.z - was.z) * fz) / hand::WHEEL;
        b->yaw = push.at.yaw;
        b->at = { push.at.x - fx * MIDDLE, push.axle_y - hand::WHEEL + SIZE.y, push.at.z - fz * MIDDLE };
        if (hand::LetsGo(push.hold, push.at, want.place, walked, push.stopped, 1 / 60.)) {
            ml->Toast(push.hold.least <= 1 || push.hold.walks > 0 ? "The wheelbarrow is up against something. The handles slipped out of your hands"
                                    : "You cannot get to the handles from here. Something is in the way");
            PutDown();
            return;
        }
    }
    if (!work_held) push.let_go = true;
    const bool full = b->load.m3 > 1e-6, tip = full && work_held && push.let_go;
    push.tipping += ((tip ? 1.f : 0.f) - push.tipping) * .05f;
    if (!tip) push.knock = 0;
    const double fx = std::sin(push.at.yaw), fz = std::cos(push.at.yaw);
    const double shake = b->load.set && tip && push.tipping > .55f ? .06 * std::sin(push.knock / KNOCK * 6.283) : 0;
    push.pitch += push.tipping * TIP + shake;
    Hands(p, hand::Body(push.at, push.axle_y, push.pitch));
    bool lumps = false;                                            // wet, and nothing here takes it as it is
    if (tip && push.tipping > .55f && !b->load.set && land.number[b->load.kind] < 0) {
        const double took = Spill(b->load.kind, push.at.x + fx * .35, push.at.z + fz * .35, std::min(b->load.m3, POURS / 60), b->id);
        b->load.m3 -= took; lumps = took <= 0;
        if (b->load.m3 < 1e-6) hand::Empty(b->load);
    }
    if (tip && push.tipping > .55f && b->load.kind >= 0 && (b->load.set || lumps || land.number[b->load.kind] >= 0)) {
        if (b->load.set || lumps) KnockOut(*b, fx, fz); else PourOut(*b, fx, fz);
    }

    const std::string says = push.stopped ? "Something is in the way" : hand::Says(b->load);
    const char* work = !full ? nullptr : b->load.set ? "Hold to tip it up and knock the concrete out" : "Hold to tip it out";
    Card("Wheelbarrow", says.c_str(), work, nullptr, full ? nullptr : "Put it down and fill it with a shovel");
}

// ---- the map
void Join() {
    game::CallPiece(Size(SIZE), "cart");
    game::CallPiece(Size(HANDLES), "cart");
    game::CallPiece(Size(LUMP), "lump");
}
void Close() { all.clear(); push = {}; }
void Open(const std::vector<hand::Kept>& kept) {
    Close();
    sets_after = Number("minutes until concrete sets", .1, 1000, 10) * 60;
    body = Model("barrow.mesh"); wheel = Model("barrow_wheel.mesh"); lump = Model("lump.mesh");
    nothing = Model("nothing.mesh"); hard = Model("load_concrete.mesh");
    for (int i = 0; i < hand::KIND_COUNT; i++) {
        const std::string file = std::string("load_") + hand::KINDS[i].name + ".mesh";
        fill[i] = Knows(i) ? Model(file.c_str()) : -1;
    }
    for (const hand::Kept& k : kept) {
        Barrow& b = New(Of(k.at), k.yaw);
        b.load = k.load; b.held = k.held;
        if (b.load.kind >= 0 && !Knows(b.load.kind)) hand::Empty(b.load);      // this map does not have it, so it could never be put down
    }
}
void Start() {
    game::HoldOn(site, false);
    // The game saves the handles as well, when they were in the player's hands. The barrow they belong to stands there again
    std::vector<Pose> handles;
    for (size_t i = 0; i < game::Rocks(site); i++)
        if (Pose p; game::IsPiece(site, i, Size(HANDLES)) && game::RockAt(site, i, &p)) handles.push_back(p);
    NoHandles();
    bool any = false;
    for (Barrow& b : all) {
        b.seen = ticks;
        if (!b.held) continue;
        b.held = false;
        if (handles.empty()) { b.seen = ticks - GONE; continue; }  // that save has it standing: See finds it
        Stand(b); any = true;
    }
    if (handles.empty() || any) return;
    // it was taken up just before the game saved: then it is the one that is nowhere to be seen
    for (Barrow& b : all) {
        const double at[3] = { b.at.x, b.at.y, b.at.z };
        if (Find(Size(SIZE), at, 1.5) < 0) { Stand(b); return; }
    }
    const Pose& p = handles[0];
    Stand(New(Of(p.at), std::atan2(p.z[0], p.z[2])));
}
std::vector<hand::Kept> Kept() {
    std::vector<hand::Kept> v;
    for (const Barrow& b : all) if (b.held || b.load.m3 > 1e-6) {
        hand::Kept k;
        k.at[0] = b.at.x; k.at[1] = b.at.y; k.at[2] = b.at.z; k.yaw = b.yaw; k.held = b.held; k.load = b.load;
        v.push_back(k);
    }
    return v;
}
void Tick(bool on_foot, int carried) {
    if (ticks % 60 == 0) sets_after = Number("minutes until concrete sets", .1, 1000, 10) * 60;
    for (Barrow& b : all) {
        const hand::Turn t = hand::Age(b.load, 1 / 60., sets_after);
        if (t == hand::Turn::stiff) ml->Toast("The concrete in a wheelbarrow is getting stiff. Tip it out soon");
        if (t == hand::Turn::set) ml->Toast("The concrete in a wheelbarrow has set hard");
    }
    Pose p;
    const bool handles = carried >= 0 && game::IsPiece(site, (size_t)carried, Size(HANDLES)) && game::RockAt(site, (size_t)carried, &p);
    if (handles) Push(p, carried);
    else if (push.id) PutDown();
    else if (carried >= 0 && game::IsPiece(site, (size_t)carried, Size(SIZE))) Lifted(carried);
    else if (on_foot && carried < 0) TakeHold();
    if (ticks % 5 == 0) See();
}

// ---- drawing
static Pose ToGame(const hand::Frame& f) {
    Pose p{};
    for (int i = 0; i < 3; i++) { p.x[i] = (float)f.x[i]; p.y[i] = (float)f.y[i]; p.z[i] = (float)f.z[i]; p.at[i] = f.at[i]; }
    p.at[3] = p.at[2];
    return p;
}
static Pose Moved(Pose p, double x, double y, double z) {
    for (int i = 0; i < 3; i++) p.at[i] += p.x[i] * x + p.y[i] * y + p.z[i] * z;
    p.at[3] = p.at[2];
    return p;
}
static void DrawOne(const Pose& at, const hand::Load& load, double roll) {
    game::Draw(site, body, at);
    Pose w = Moved(at, 0, hand::WHEEL, 0);
    const float c = (float)std::cos(roll), s = (float)std::sin(roll);
    for (int i = 0; i < 3; i++) { const float y = w.y[i], z = w.z[i]; w.y[i] = y * c + z * s; w.z[i] = z * c - y * s; }
    game::Draw(site, wheel, w);
    if (load.m3 < .001 || load.kind < 0) return;
    // the tray is narrower lower down, so a small load is narrower too
    const float up = .10f + .90f * (float)(load.m3 / hand::HOLDS), wide = (.20f + .14f * up) / .345f, deep = (.60f + .46f * up) / 1.07f;
    Pose q = Moved(at, 0, .368, -.49 + .11 * up - .11 * deep);
    for (int i = 0; i < 3; i++) { q.x[i] *= wide; q.y[i] *= up; q.z[i] *= deep; }
    game::Draw(site, load.set ? hard : fill[load.kind], q);
}
void Draw(int carried) {
    const Barrow* pushed = Get(push.id);
    static std::vector<size_t> pieces;
    game::Pieces(site, &pieces);
    for (const size_t i : pieces) {
        Pose p;
        if (game::IsPiece(site, i, Size(SIZE)) && game::RockAt(site, i, &p)) {
            const Barrow* b = nullptr;
            double best = 1;
            for (const Barrow& k : all) {
                const double d = std::hypot(k.at.x - p.at[0], k.at.z - p.at[2]);
                if (!k.held && d < best) { best = d; b = &k; }
            }
            game::Wear(site, i, nothing);
            DrawOne(Moved(p, 0, -SIZE.y, MIDDLE), b ? b->load : hand::Load{}, b ? b->roll : 0);
        } else if (game::IsPiece(site, i, Size(LUMP)) && game::RockAt(site, i, &p)) {
            game::Wear(site, i, nothing);
            game::Draw(site, lump, p);
        } else if ((int)i == carried && pushed && game::IsPiece(site, i, Size(HANDLES))) {
            game::Wear(site, i, nothing);
            DrawOne(ToGame(hand::Body(push.at, push.axle_y, push.pitch)), pushed->load, pushed->roll);
        }
    }
}
}
