// The chainsaw: cuts logs into pieces and trees down, takes the limbs off, and clears brush
#include "chainsaw.h"
#include "hand/saw.h"
#include "hand/store.h"
#include "sound.h"
#include "tools.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace host;
namespace chainsaw {
constexpr float ACROSS = .10f;                                     // turned a little to the side
constexpr float FRONT = -.13f, BACK = -.40f;                          // the hands: on the bow, and on the handle behind
constexpr double REACH = 1.45;                                     // how far ahead of the player it cuts
constexpr double SMALL = .7;                                       // seconds for a sapling
constexpr double LIMBED = 1.9;                                     // how near the bar comes to the middle of a tree that lies to take the limbs off it

struct Bit { double at[3], v[3]; float turn, spin; int life, model; };
static struct {
    bool on = false, was_r = false;
    float running = 0;                                             // seconds since it was pulled
    float rev = 0, load = 0, pitch = .3f, roll = 0, across = ACROSS;
    // the cut under way
    int id = -1; float low = 0, high = 0, up = 0; double done = 0;
    bool aimed = false; hand::Touch touch;                         // the trunk at the bar
    int sapling = -1; double sapling_done = 0;
    unsigned cleared = 0, limbed = 0;                              // when it last took brush, and a limb
} saw;
static struct { bool on = false; int id; float low; double height, edge[3], within[3], way[2], start; unsigned since; } fall;
static std::vector<hand::Stripped> stripped;
static std::vector<Bit> bits;
static std::vector<size_t> near_by;
static int body = -1, mark = -1, chip = -1, leaf = -1;
static float loud = 1;

static float Any(float least, float most) { return least + (most - least) * (float)rand() / RAND_MAX; }
static void Throw(int model, const double at[3], double x, double z, int many, float hard) {
    for (int i = 0; i < many && bits.size() < 90; i++)
        bits.push_back({ { at[0] + Any(-.06f, .06f), at[1] + Any(-.05f, .05f), at[2] + Any(-.06f, .06f) },
            { x * hard + Any(-.5f, .5f), Any(.1f, 1.2f), z * hard + Any(-.5f, .5f) }, Any(0, 6), Any(-9, 9), model == leaf ? 90 : 50, model });
}
static void Fly() {
    for (Bit& b : bits) {
        b.v[1] -= (b.model == leaf ? 2.5 : 9.8) / 60;
        for (int i = 0; i < 3; i++) { if (b.model == leaf) b.v[i] *= .96; b.at[i] += b.v[i] / 60; }
        b.turn += b.spin / 60;
        const double g = Ground(b.at[0], b.at[2]);
        if (--b.life <= 0 || !(b.at[1] > g)) b.life = 0;
    }
    std::erase_if(bits, [](const Bit& b) { return b.life <= 0; });
}
static void Volume() {                                             // the game's own, from its settings, times ours
    std::string file, save, title, line;
    loud = (float)Number("chainsaw volume", 0, 100, 60) / 100;
    if (!game::SiteFiles(site, &file, &save, &title)) return;
    const size_t cut = save.find("/saves/") != std::string::npos ? save.find("/saves/") : save.find("\\saves\\");
    if (cut == std::string::npos) return;
    const std::string at = save.substr(0, cut) + "/settings.machine.toml";
    std::ifstream f(std::filesystem::path(std::u8string(at.begin(), at.end())));
    while (std::getline(f, line)) if (line.rfind("volume", 0) == 0) if (const size_t e = line.find('='); e != std::string::npos) loud *= std::clamp(strtof(line.c_str() + e + 1, nullptr), 0.f, 1.f);
}

// Which trunk the bar is at. Those further off than a few steps are not asked for their shape
static int Aim(const double from[3], const double to[3]) {
    static std::vector<game::Trunk> trunk;
    static std::vector<hand::Stretch> shape;
    static size_t many = 0;
    if (const size_t n = game::Trees(site); ticks % 15 == 0 || n != many) { many = n; game::NearTrees(site, me, 30, &near_by); }
    int best = -1;
    saw.touch = {};
    for (const size_t i : near_by) {
        game::Tree t;
        if (!game::TreeAt(site, i, &t)) continue;
        if (std::hypot(t.at[0] - me[0], t.at[2] - me[2]) > (t.standing ? 4 : t.tall / 2 + 3) || !game::TrunkOf(site, i, &trunk)) continue;
        shape.clear();
        for (const game::Trunk& p : trunk) shape.push_back({ { p.a[0], p.a[1], p.a[2] }, { p.b[0], p.b[1], p.b[2] }, p.ra, p.rb, p.low, p.high });
        const hand::Touch now = hand::Nearest(shape, from, to);
        if (now.away < saw.touch.away) { saw.touch = now; best = (int)i; }
    }
    return best;
}
static std::string Name(const game::Tree& t) {
    std::string s = t.kind;
    if (!s.empty()) s[0] = (char)toupper((unsigned char)s[0]);
    return s;
}

// The ground under the bar, a few cells a tick, so brush goes as the saw is drawn through it
static bool Brush(double fx, double fz, double high) {
    static unsigned turn = 0;
    int taken = 0;
    for (int n = 0; n < 24 && taken < 3; n++, turn++) {
        const double away = .55 + (turn % 5) * .22, side = ((int)(turn / 5 % 5) - 2) * .2;
        const double x = me[0] + fx * away + fz * side, z = me[2] + fz * away - fx * side, g = Ground(x, z);
        game::Layer l[4];
        if (!std::isfinite(g) || !game::Cell(site, x, z, l, nullptr) || !hand::Clears(l[1].extra, high - g)) continue;
        l[1].extra = hand::BARE;
        if (!game::SetCell(site, x, z, l)) continue;
        const double at[3] = { x, g + .35, z };
        Throw(leaf, at, fx, fz, 2, .5f);
        taken++;
    }
    return taken > 0;
}

// ---- the limbs of a tree that lies: each goes as the bar comes past its place on the trunk
static hand::Stripped* Known(const double foot[2]) {               // a save may round the spot
    for (hand::Stripped& t : stripped) if (std::fabs(t.foot[0] - foot[0]) < .01 && std::fabs(t.foot[1] - foot[1]) < .01) return &t;
    return nullptr;
}
static hand::Stripped& Remember(const double foot[2]) {
    if (hand::Stripped* t = Known(foot)) return *t;
    stripped.push_back({ { foot[0], foot[1] } });
    return stripped.back();
}
struct Branches { int left = 0; char kind[24] = ""; };
static Branches Limbs(const double from[3], const double to[3], bool runs) {      // of the trees that lie within reach. The crown goes on far past the end of the trunk
    static std::vector<game::Limb> all;
    Branches found;
    double nearest = LIMBED;
    for (const size_t i : near_by) {
        game::Tree t;
        if (!game::TreeAt(site, i, &t) || t.standing || (fall.on && fall.id == t.id)) continue;
        double bar[3], along = 0, off = 0;
        for (int j = 0; j < 3; j++) { bar[j] = (from[j] + to[j]) / 2 - t.at[j]; along += bar[j] * t.up[j]; }
        for (int j = 0; j < 3; j++) { const double d = bar[j] - along * t.up[j]; off += d * d; }
        const float up = (float)along + t.middle;
        off = std::sqrt(off);
        if (off > LIMBED || up < t.low - 1 || up > t.tall + 1) continue;
        if (!game::LimbsOf(site, t.foot, &all)) continue;
        int left = 0, here = 0;
        for (size_t k = 0; k < all.size(); k++) {
            if (all[k].base < t.low - .1f || all[k].base > t.high + .1f) continue;      // on another piece
            here++;
            if (!all[k].on) continue;
            if (runs && ticks - saw.limbed >= 3 && std::fabs(hand::LimbPlace(all[k].base, all[k].tip, t.tall) - up) < hand::WIDE && game::DropLimbs(site, t.foot, 1ull << k)) {
                Remember(t.foot).gone |= 1ull << k; saw.limbed = ticks;
                for (int n = 0; n < 7; n++) {
                    const double p[3] = { t.at[0] + along * t.up[0] + bar[0] * .5 + Any(-.9f, .9f), me[1] + Any(-.6f, .8f), t.at[2] + along * t.up[2] + bar[2] * .5 + Any(-.9f, .9f) };
                    Throw(n < 5 ? leaf : chip, p, 0, 0, 3, 0);
                }
                continue;
            }
            left++;
        }
        if (here && !left && !t.bare && !game::ShedLimbs(site, i)) ml->Log(MOD, "the log did not come down off its limbs");
        if (left && off < nearest) { nearest = off; found.left = left; strcpy_s(found.kind, t.kind); }
    }
    return found;
}
// ---- a stump is a short log to the game, so it is held where the tree stood, and let go once the ground is dug away under it.
// While a save loads it is loose for a moment and leans, so it is also set upright again
static bool IsButt(const game::Tree& t) { return !t.standing && t.low < .01f && t.high < t.whole / 2; }
static unsigned felled = 0;                                        // when the last tree was cut off
static bool Upright(size_t i, const game::Tree& t) {               // true: it is
    Pose p;
    double m[3], v[3];
    if (!game::Lies(site, i, &p, m)) return true;
    const double off[3] = { t.foot[0] - p.at[0], t.ground + t.middle - p.at[1], t.foot[1] - p.at[2] }, lean = std::hypot(p.y[0], p.y[2]), away = std::sqrt(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
    if ((lean < .004 && away < .01) || !(away < 5) || p.y[1] < .5) return true;
    const double spin[3] = { -p.y[2] * 12, 0, p.y[0] * 12 }, arm[3] = { m[0] - p.at[0], m[1] - p.at[1], m[2] - p.at[2] };
    v[0] = off[0] * 12 + spin[1] * arm[2] - spin[2] * arm[1]; v[1] = off[1] * 12 + spin[2] * arm[0] - spin[0] * arm[2]; v[2] = off[2] * 12 + spin[0] * arm[1] - spin[1] * arm[0];
    return !game::Swing(site, i, v, spin);
}
static void Stumps() {
    if (stripped.empty()) return;
    for (size_t i = 0, n = game::Trees(site); i < n; i++) {
        game::Tree t;
        if (!game::TreeAt(site, i, &t) || !IsButt(t)) continue;
        hand::Stripped* k = Known(t.foot);
        if (!k || !k->stump) continue;
        const double g = Ground(t.foot[0], t.foot[1]);
        if (std::isfinite(g) && g < t.ground - .7) k->stump = false;
        game::Hold(site, i, k->stump);
        if (k->stump && !Upright(i, t)) felled = ticks;            // so again next tick
    }
}
static void Stay() {                                               // the game grows them again each time the tree comes back into view
    static size_t turn = 0;
    for (size_t n = std::min<size_t>(stripped.size(), 30); n; n--) { const hand::Stripped& t = stripped[turn++ % stripped.size()]; if (t.gone) game::DropLimbs(site, t.foot, t.gone); }
}

// ---- a tree cut off its stump is tipped over the far edge of the cut. Once it is well over it falls by itself
static void Fell(size_t top, const game::Tree& was, double x, double z) {
    game::Tree t;
    Pose p;
    double middle[3];
    if (!game::TreeAt(site, top, &t) || !game::Lies(site, top, &p, middle)) return;
    fall = {};
    fall.on = true; fall.id = t.id; fall.low = t.low; fall.height = was.tall - t.low; fall.way[0] = x; fall.way[1] = z; fall.since = ticks;
    const double r = saw.touch.radius, edge[3] = { saw.touch.at[0] + x * r, saw.touch.at[1], saw.touch.at[2] + z * r };
    for (int i = 0; i < 3; i++) { fall.edge[i] = edge[i] + (i == 1 ? .02 : 0); fall.within[i] = 0; }
    for (int j = 0; j < 3; j++) { const double d = edge[j] - p.at[j]; fall.within[0] += p.x[j] * d; fall.within[1] += p.y[j] * d; fall.within[2] += p.z[j] * d; }
    fall.start = std::atan2(p.y[0] * x + p.y[2] * z, (double)p.y[1]);
}
static void Falling() {
    if (!fall.on) return;
    fall.on = false;
    for (size_t i = game::Trees(site); i-- > 0;) {
        game::Tree t;
        Pose p;
        double m[3], v[3];
        if (!game::TreeAt(site, i, &t) || t.id != fall.id || t.low != fall.low || t.standing || !game::Lies(site, i, &p, m)) continue;
        const double angle = std::atan2(p.y[0] * fall.way[0] + p.y[2] * fall.way[1], (double)p.y[1]), gone = angle - fall.start;
        const unsigned time = ticks - fall.since;
        const double w = hand::TipSpeed(gone, fall.height), spin[3] = { fall.way[1] * w, 0, -fall.way[0] * w };
        double at[3], arm[3];
        for (int j = 0; j < 3; j++) { at[j] = p.at[j] + p.x[j] * fall.within[0] + p.y[j] * fall.within[1] + p.z[j] * fall.within[2]; arm[j] = m[j] - at[j]; }
        v[0] = spin[1] * arm[2] - spin[2] * arm[1]; v[1] = spin[2] * arm[0] - spin[0] * arm[2]; v[2] = spin[0] * arm[1] - spin[1] * arm[0];
        for (int j = 0; j < 3; j++) v[j] += (fall.edge[j] - at[j]) * 8;      // stays on its edge
        const bool over = gone > hand::LET_GO || time > 60 * 10;
        if (over || !time) game::Hold(site, i, !over);             // till then nothing stops it: it would stand on its stump for good
        fall.on = game::Swing(site, i, v, spin) && !over;
        return;
    }
}
void Tick() {
    Falling();
    Stay();
    if (ticks % 30 == 0 || ticks - felled < 120) Stumps();         // each tick at first: the game gives a new stump another body once
    if (ticks % 60 == 0) store.PutTrees(stripped);
}

static bool IsStump(const game::Tree& t) { const hand::Stripped* k = Known(t.foot); return IsButt(t) && (t.high < 1.2f || (k && k->stump)); }
static void Cut(int i, const game::Tree& t, double fx, double fz) {
    if (saw.id != t.id || saw.low != t.low || saw.high != t.high || std::fabs(saw.up - saw.touch.up) > .15f) { saw.id = t.id; saw.low = t.low; saw.high = t.high; saw.up = saw.touch.up; saw.done = 0; }
    saw.done += 1 / 60. / hand::CutSeconds(saw.touch.radius * 2) * Number("chainsaw speed", 25, 1000, 100) / 100;
    saw.load = 1;
    if (ticks % 2 == 0) Throw(chip, saw.touch.at, -fx, -fz, 2, 1.6f);
    if (saw.done < 1) return;
    saw.id = -1; saw.done = 0;
    if (IsStump(t)) { if (hand::Stripped* k = Known(t.foot)) k->stump = false; game::ClearTree(site, (size_t)i); near_by.clear(); return; }
    size_t top = 0;
    const bool went = t.standing ? game::CutStanding(site, (size_t)i, saw.up, saw.touch.radius * 1.3f, &top) : game::CutTrunk(site, (size_t)i, saw.up);
    if (!went) { ml->Log(MOD, "the %s was not cut at %.2f m of %.2f to %.2f", t.kind, saw.up, t.low, t.high); return; }
    if (t.standing) { Remember(t.foot).stump = true; felled = ticks; Stumps(); }
    const double x = saw.touch.at[0] - me[0], z = saw.touch.at[2] - me[2], l = std::max(.01, std::hypot(x, z));
    if (t.standing && t.high - saw.up > 2) Fell(top, t, x / l, z / l);
}

static void Turn(float* q, float pitch, float across = ACROSS, float roll = 0) {
    const float sp = std::sin(pitch / 2), cp = std::cos(pitch / 2), sy = std::sin(across / 2), cy = std::cos(across / 2), sr = std::sin(roll / 2), cr = std::cos(roll / 2);
    const float x = cy * sp, y = sy * cp, z = -sy * sp, w = cy * cp;
    q[0] = x * cr + y * sr; q[1] = y * cr - x * sr; q[2] = z * cr + w * sr; q[3] = w * cr - z * sr;
}
static void Switch() {
    const bool pressed = smooth_held && !saw.was_r;
    saw.was_r = smooth_held;
    if (!pressed) return;
    saw.on = !saw.on; saw.running = 0; saw.id = -1; saw.done = 0;
    if (saw.on) Volume();
}
static void Held(HandHeld* h) {
    double fx = h->at.at[0] - me[0], fz = h->at.at[2] - me[2];
    const double l = std::max(.05, std::hypot(fx, fz));
    fx /= l; fz /= l;
    Switch();
    if (saw.on) saw.running += 1 / 60.f;
    const bool runs = saw.on && saw.running >= hand::Engine::CATCHES;

    // the bar goes where one looks: from about the hips out ahead, between the ground and the chest
    const double g = Ground(me[0] + fx, me[2] + fz), floor = std::isfinite(g) ? std::max(g, me[1] - 1.6) + .06 : me[1] - .85;
    const double high = std::clamp(me[1] + .55 + std::tan(std::clamp((double)h->look, -1.3, .6)) * 1.05, floor, std::max(floor, me[1] + .55));
    const double from[3] = { me[0] + fx * .45, high, me[2] + fz * .45 }, to[3] = { me[0] + fx * REACH, high, me[2] + fz * REACH };
    const int i = Aim(from, to);
    game::Tree t{};
    const bool is = i >= 0 && game::TreeAt(site, (size_t)i, &t);
    saw.aimed = false;
    saw.load *= .85f;
    float rev = 0;
    char s[128] = "It is off";
    const char *work = nullptr, *hint = nullptr;

    if (runs && Brush(fx, fz, high)) saw.cleared = ticks;
    if (runs && ticks - saw.cleared < 12) { rev = .8f; saw.load = std::max(saw.load, .25f); }
    snprintf(s, sizeof s, !saw.on ? "It is off" : !runs ? "Starting it" : ticks - saw.cleared < 40 ? "Clearing brush" : "It runs. Draw it through brush to clear it");

    const bool sapling = is && t.tall <= hand::SAPLING && saw.touch.away < .5;
    if (!sapling || saw.sapling != t.id) { saw.sapling = sapling ? t.id : -1; saw.sapling_done = 0; }
    const Branches limbs = Limbs(from, to, runs);
    const bool limbing = ticks - saw.limbed < 25 && saw.limbed;
    if (limbing) { rev = 1; saw.load = std::max(saw.load, .4f); }
    if (sapling) {
        snprintf(s, sizeof s, "A small %s", t.kind);
        if (runs) {
            rev = 1; saw.load = std::max(saw.load, .5f);
            if (ticks % 3 == 0) Throw(leaf, saw.touch.at, fx, fz, 3, .8f);
            if ((saw.sapling_done += 1 / 60.) >= SMALL) { saw.sapling = -1; game::ClearTree(site, (size_t)i); near_by.clear(); }
        }
    } else if (is && saw.touch.away < .3) {
        const float up = saw.id == t.id && saw.done > 0 && std::fabs(saw.up - saw.touch.up) <= .15f ? saw.up : saw.touch.up;
        const bool stump = IsStump(t);
        const bool can = stump ? true : t.standing ? up > .08f && up < 2.f : hand::CanCut(t.low, t.high, up);
        saw.aimed = can;
        if (stump) snprintf(s, sizeof s, "%s stump, %.1f m high", Name(t).c_str(), t.high);
        else if (t.standing) snprintf(s, sizeof s, "%s, %.0f m high. It falls away from you", Name(t).c_str(), t.tall);
        else if (can) snprintf(s, sizeof s, "%s log, %.1f m. Cut here: %.1f m and %.1f m", Name(t).c_str(), t.high - t.low, up - t.low, t.high - up);
        else snprintf(s, sizeof s, "%s log, %.1f m. %s", Name(t).c_str(), t.high - t.low, t.high - t.low < 2 * hand::SHORTEST ? "Too short to cut" : "Too close to its end");
        if (can && runs) work = stump ? "Hold to delete the stump" : t.standing ? "Hold to fell it" : "Hold to cut";
        if (can && runs && h->work_held) {
            rev = 1;
            Cut(i, t, fx, fz);
            if (saw.done > 0) snprintf(s, sizeof s, stump ? "Taking the stump out, %.0f%%" : "Cutting, %.0f%%", saw.done * 100);
        }
        if (can && !saw.on) hint = "Start it to cut";
    }
    if (limbs.left && !(saw.id >= 0 && saw.done > 0)) {
        if (limbing) snprintf(s, sizeof s, "Taking the limbs off, %d left", limbs.left);
        else if (runs) snprintf(s, sizeof s, "A %s with %d limbs on. Walk the saw along it", limbs.kind, limbs.left);
        else if (!is || saw.touch.away >= .3) snprintf(s, sizeof s, "A %s with its limbs on", limbs.kind);
    } else if (limbing && !limbs.left) snprintf(s, sizeof s, "The limbs are off");
    if (runs && h->work_held) rev = std::max(rev, .9f);            // the trigger
    saw.rev += (rev - saw.rev) * .2f;
    Card("Chainsaw", s, work, saw.on ? "Switch it off" : "Start it", hint);
    if (ticks % 300 == 0 && saw.on) Volume();
    sound::Saw(saw.on, saw.rev, saw.load, loud);

    // the bar rests on the trunk's bark, and goes down through it as the cut gets deeper
    double want = high;
    if (saw.aimed) {
        const double thick = saw.touch.radius, deep = saw.id >= 0 ? saw.done : 0;
        want = t.standing ? std::clamp(saw.touch.at[1], floor, me[1] + .3) : saw.touch.at[1] + thick * (1 - 2 * deep) + .04;
    }
    const float turn = (float)std::clamp(std::atan2(h->at.at[1] - want, .75), -.35, 1.1);
    const bool flat = saw.aimed && t.standing;                     // on its side for a tree that stands, and round through it
    saw.pitch += (turn - saw.pitch) * .14f;
    saw.roll += ((flat ? 1.35f : 0) - saw.roll) * .1f;
    saw.across += ((flat ? .42f - .75f * (saw.id >= 0 ? (float)saw.done : 0) : ACROSS) - saw.across) * .12f;
    float shake = 0;
    if (saw.on) shake = (.004f + .006f * saw.load) * std::sin(ticks * 2.1f);
    Turn(h->grip->turn, saw.pitch + shake, saw.across, saw.roll);
}
static void LetGo(uintptr_t) {
    saw = {};
    sound::Saw(false, 0, 0, loud);
}

static void Draw(uintptr_t s, const HandPose* at, int held) {
    Pose p;
    memcpy(&p, at, sizeof p);
    p.at[3] = p.at[2];
    game::Draw(s, body, p);
    if (!held) return;
    static unsigned flown = 0;
    if (flown != ticks) { flown = ticks; Fly(); }
    for (const Bit& b : bits) {
        const float c = std::cos(b.turn), n = std::sin(b.turn);
        Pose q{};
        q.x[0] = c; q.x[1] = n; q.y[0] = -n; q.y[1] = c; q.z[2] = 1;
        for (int i = 0; i < 3; i++) q.at[i] = b.at[i];
        q.at[3] = q.at[2];
        game::Draw(s, b.model, q);
    }
    if (saw.aimed && !(saw.id >= 0 && saw.done > 0)) {             // a ring round the trunk where the cut will be
        const hand::Touch& t = saw.touch;
        const double *y = t.along, side[3] = { std::fabs(y[1]) > .9 ? 1. : 0., std::fabs(y[1]) > .9 ? 0. : 1., 0 };
        double x[3] = { y[1] * side[2] - y[2] * side[1], y[2] * side[0] - y[0] * side[2], y[0] * side[1] - y[1] * side[0] };
        const double l = std::sqrt(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
        for (double& v : x) v /= l;
        const double z[3] = { x[1] * y[2] - x[2] * y[1], x[2] * y[0] - x[0] * y[2], x[0] * y[1] - x[1] * y[0] };
        Pose q{};
        for (int i = 0; i < 3; i++) { q.x[i] = (float)(x[i] * t.radius); q.y[i] = (float)y[i]; q.z[i] = (float)(z[i] * t.radius); q.at[i] = t.at[i]; }
        q.at[3] = q.at[2];
        game::Draw(s, mark, q);
    }
}

void Join() {
    HandTool t{};
    t.id = "hand_tools.chainsaw"; t.word = "tool"; t.item = "hand_tools_chainsaw";
    t.half = { .1217f, .1317f, .4393f }; t.kg = 6;
    t.grip = { {}, { { 0, .115f, FRONT, 0 }, { 0, .03f, BACK, 0 } }, { { 0, -1, 0, 0 }, { .7f, -.7f, 0, 0 } } };
    Turn(t.grip.turn, .3f);
    t.held = Held; t.let_go = LetGo; t.draw = Draw;
    std::string why;
    if (!tools::Add(&t, &why)) ml->Log(MOD, "%s", why.c_str());
}
void Open() {
    LetGo(0);
    bits.clear(); near_by.clear(); fall = {};
    stripped = store.Trees();
    felled = ticks;                                                // the stumps are loose until they are held
    game::KnowsTrees();                                            // says so in the log when it does not
    body = Model("chainsaw.mesh"); mark = Model("cut.mesh"); chip = Model("chip.mesh"); leaf = Model("leaf.mesh");
}
}
