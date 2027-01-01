#include "loads.h"
#include "host.h"
#include "game/load.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <unordered_map>

// A load lets the forks in when they come at it, sits on them once they are far enough under, and weighs nothing and touches nothing until it
// was set down and they are out of it again. In between it is moved by us, a tick at a time
using namespace host;
using namespace forks;
namespace loads {
constexpr double STEP = 1. / 60, REACH = 15, HEAVIEST = 8000, LIGHTEST = 40, SNAP = .4, HIGHEST = 1.5;      // s, m, kg, kg, s, m
static const char* const KEY = "set the load down";

struct Kind { bool forks = false, load = false, worked = false; Tines tines; std::vector<Box> shape; V lo, hi; };      // worked: one drives it or works it with levers
static std::unordered_map<uintptr_t, Kind> kinds;                  // by what its item's file says

enum State { OPEN, CARRIED, DOWN, LEFT };                          // the forks may go in; it is on them; on its way down; down, and they are still in it
struct Job {
    uintptr_t forks = 0, load = 0, spec = 0, carrier = 0;          // carrier: what the forks are on, when that is another machine
    uint32_t body = 0;
    State state = OPEN;
    unsigned since = 0, seen = 0;                                  // it is so; the forks were last right before it
    Frame off, from, to;                                           // from its part to its body; where it was when that began, and where it goes
    double lasts = 0;                                              // s, of the way down
};
static std::vector<Job> jobs;
struct Moves { Frame was[2]; bool known = false; double ahead = 0; unsigned moved = 0; };      // of forks. ahead: m/s towards their tips; moved: when they last did
static std::unordered_map<uintptr_t, Moves> moves;
static uintptr_t chosen = 0;                                       // the forks of the machine the player drives

static const Kind& Of(uintptr_t m) {
    static const Kind none;
    const uintptr_t spec = game::SpecOf(m);
    if (!spec) return none;
    const auto was = kinds.find(spec);
    if (was != kinds.end()) return was->second;
    Kind k;
    game::Shape(m, &k.shape);
    k.forks = FindTines(k.shape, &k.tines);
    k.worked = game::HasLevers(m);
    if (!k.shape.empty() && game::Parts(m) == 1 && !k.forks && !k.worked) {
        k.lo = { 1e9, 1e9, 1e9 }; k.hi = { -1e9, -1e9, -1e9 };
        for (const Box& b : k.shape) {
            const V h{ std::fabs(b.x.x) * b.half.x + std::fabs(b.y.x) * b.half.y + std::fabs(b.z.x) * b.half.z, std::fabs(b.x.y) * b.half.x + std::fabs(b.y.y) * b.half.y + std::fabs(b.z.y) * b.half.z, std::fabs(b.x.z) * b.half.x + std::fabs(b.y.z) * b.half.y + std::fabs(b.z.z) * b.half.z };
            k.lo = { std::min(k.lo.x, b.at.x - h.x), std::min(k.lo.y, b.at.y - h.y), std::min(k.lo.z, b.at.z - h.z) };
            k.hi = { std::max(k.hi.x, b.at.x + h.x), std::max(k.hi.y, b.at.y + h.y), std::max(k.hi.z, b.at.z + h.z) };
        }
        const V is = k.hi - k.lo;
        k.load = std::min(is.x, is.z) > .3 && std::max(is.x, is.z) < 14 && is.y > .05;
    }
    if (k.forks) { char n[128] = ""; game::Name(m, n, sizeof n); ml->Log(MOD, "forks: %s has tines of %.2f m", n, k.tines.length); }
    return kinds.emplace(spec, std::move(k)).first->second;
}
static bool There(uintptr_t m) { for (size_t i = 0, n = game::Machines(site); i < n; i++) if (game::Machine(site, i) == m) return true; return false; }
static const char* Name(uintptr_t m) { static char n[128]; n[0] = 0; game::Name(m, n, sizeof n); return n; }
static double Far(uintptr_t m, V from) { double at[3]; return game::Where(m, at) ? std::hypot(at[0] - from.x, at[1] - from.y, at[2] - from.z) : 1e9; }
static uintptr_t Driven() {
    const uintptr_t m = ml->Controlled(site);
    return m && There(m) && strncmp(Name(m), "walker", 6) ? m : 0;
}
static bool LoadNow(uintptr_t m, Load* l, uint32_t* body = nullptr) { const Kind& k = Of(m); l->lo = k.lo; l->hi = k.hi; return k.load && game::PartAt(m, 0, &l->at, body); }

// Where the tines are, or will be after the next step: they go on as they went in the last one
static bool Tined(uintptr_t m, bool next, Held* h) {
    const Kind& k = Of(m);
    Frame f[2];
    if (!k.forks) return false;
    for (int i = 0; i < 2; i++) if (!game::PartAt(m, k.tines.part[i], &f[i], nullptr)) return false;
    const auto was = moves.find(m);
    if (next && was != moves.end() && was->second.known) for (int i = 0; i < 2; i++) f[i] = Mul(f[i], Rel(was->second.was[i], f[i]));
    *h = Now(k.tines, f[0], f[1]);
    return true;
}
static void Follow(uintptr_t m) {                                  // once a tick, after all that asks for it
    const Kind& k = Of(m);
    Moves& v = moves[m];
    Frame f[2];
    bool ok = k.forks;
    for (int i = 0; i < 2 && ok; i++) ok = game::PartAt(m, k.tines.part[i], &f[i], nullptr);
    if (!ok) { v.known = false; return; }
    if (v.known) {
        const Held a = Now(k.tines, v.was[0], v.was[1]), b = Now(k.tines, f[0], f[1]);
        const V d = ((b.tip[0] + b.tip[1]) - (a.tip[0] + a.tip[1])) * (.5 / STEP);
        v.ahead += .2 * (Dot(d, b.ahead) - v.ahead);
        if (Long(d) > .03) v.moved = ticks;
    }
    for (int i = 0; i < 2; i++) v.was[i] = f[i];
    v.known = true;
}
// A machine of its own that is coupled on moves when its loader does, and one that lies about does not
static void Choose(uintptr_t driven) {
    if (!driven) { chosen = 0; return; }
    if (Of(driven).forks) { chosen = driven; return; }
    double at[3];
    if (!game::Where(driven, at)) return;
    const V me_at{ at[0], at[1], at[2] };
    double least = REACH;
    uintptr_t best = 0;
    for (size_t i = 0, n = game::Machines(site); i < n; i++) {
        const uintptr_t m = game::Machine(site, i);
        const double d = m ? Far(m, me_at) : 1e9;
        if (d > REACH || !Of(m).forks) continue;
        moves.try_emplace(m);
        if (moves[m].moved && ticks - moves[m].moved < 180 && d < least) { least = d; best = m; }
    }
    if (best) chosen = best; else if (chosen && (!There(chosen) || Far(chosen, me_at) > REACH)) chosen = 0;
}

// ---- what is about a load
template <class F> static bool Any(const Load& l, uintptr_t but, uintptr_t nor, F f) {      // f: of a machine near it, a part of it and a box of that part
    const V mid = l.at.Out((l.lo + l.hi) * .5);
    const double big = Long(l.hi - l.lo) / 2;
    for (size_t i = 0, n = game::Machines(site); i < n; i++) {
        const uintptr_t m = game::Machine(site, i);
        if (!m || m == but || m == nor || Far(m, mid) > big + 35) continue;
        const Kind& k = Of(m);
        int part = -1;
        bool ok = false;
        Frame f_at;
        for (const Box& b : k.shape) {
            if (b.part != part) { part = b.part; ok = game::PartAt(m, part, &f_at, nullptr); }
            if (ok && Long(f_at.Out(b.at) - mid) < big + Long(b.half) + 2 && f(m, k, f_at, b)) return true;
        }
    }
    return false;
}
static const char* WhyNot(uintptr_t load, uint32_t body, const Load& l, uintptr_t by) {
    if (game::Chained(site, body)) return "Take the chain off first";
    if (Any(l, load, by, [&](uintptr_t, const Kind& k, const Frame& f, const Box& b) { return k.worked && Overlap(l, -.08, f, b); })) return "It is on a machine";
    Load top = l;
    top.lo.y = l.hi.y; top.hi.y = l.hi.y + .08;
    top.lo.x += .05; top.hi.x -= .05; top.lo.z += .05; top.hi.z -= .05;
    bool on = Any(l, load, by, [&](uintptr_t, const Kind& k, const Frame& f, const Box& b) { return k.load && Overlap(top, 0, f, b); });
    std::vector<size_t> pieces;
    game::Pieces(site, &pieces);
    for (const size_t i : pieces) {
        Pose p;
        game::Half h;
        if (on || !game::RockAt(site, i, &p) || !game::RockHalf(site, i, &h)) continue;
        Box b;
        b.half = { h.x, h.y, h.z };
        on = Overlap(top, 0, { { p.x[0], p.x[1], p.x[2] }, { p.y[0], p.y[1], p.y[2] }, { p.z[0], p.z[1], p.z[2] }, { p.at[0], p.at[1], p.at[2] } }, b);
    }
    return on ? "Something stands on it. Take that off first" : nullptr;
}
struct Thing { Frame part; Box b; };
static Thing Loose(const Pose& p, const game::Half& h) {
    Thing u{ { { p.x[0], p.x[1], p.x[2] }, { p.y[0], p.y[1], p.y[2] }, { p.z[0], p.z[1], p.z[2] }, { p.at[0], p.at[1], p.at[2] } }, {} };
    u.b.half = { h.x, h.y, h.z };
    return u;
}
static double Top(const std::vector<Thing>& near_it, double x, double z, double from) {
    double y = game::Ground(site, x, z);
    for (const Thing& u : near_it) if (const double t = TopOf(u.part, u.b, x, z); std::isfinite(t) && t < from && !(t < y)) y = t;
    return y;
}
static Down Floor(const Job& j, const Load& l) {                   // the ground, a deck or another load
    std::vector<Thing> near_it;
    Any(l, j.load, j.forks, [&](uintptr_t m, const Kind&, const Frame& f, const Box& b) { if (m != j.carrier) near_it.push_back({ f, b }); return false; });
    std::vector<size_t> pieces;
    game::Pieces(site, &pieces);
    for (const size_t i : pieces) {
        Pose p;
        game::Half h;
        if (game::RockAt(site, i, &p) && game::RockHalf(site, i, &h) && Long(V{ p.at[0], p.at[1], p.at[2] } - l.at.at) <= 20) near_it.push_back(Loose(p, h));
    }
    return Under(l, [&](double x, double z, double from) { return Top(near_it, x, z, from); });
}
Around Near(const V& at, double within, int but) {
    static std::vector<Thing> near_it;                             // one at a time
    near_it.clear();
    if (game::KnowsLoads()) {
        const Load l{ { -within, -within, -within }, { within, within, within }, { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, at } };
        Any(l, ml->Controlled(site), 0, [&](uintptr_t, const Kind&, const Frame& f, const Box& b) { if (Long(f.Out(b.at) - at) < within + Long(b.half)) near_it.push_back({ f, b }); return false; });
    }
    std::vector<size_t> pieces;
    game::Pieces(site, &pieces);
    for (const size_t i : pieces) {
        Pose p;
        game::Half h;
        if ((int)i != but && game::RockAt(site, i, &p) && game::RockHalf(site, i, &h) && Long(V{ p.at[0], p.at[1], p.at[2] } - at) < within + Long({ h.x, h.y, h.z })) near_it.push_back(Loose(p, h));
    }
    return {
        [](double x, double z, double from) { return Top(near_it, x, z, from); },
        [](const V& p) {
            return std::any_of(near_it.begin(), near_it.end(), [&](const Thing& u) {
                const V q = u.part.In(p) - u.b.at;
                return std::fabs(Dot(q, u.b.x)) < u.b.half.x && std::fabs(Dot(q, u.b.y)) < u.b.half.y && std::fabs(Dot(q, u.b.z)) < u.b.half.z;
            });
        },
        [](const Load& l) { return std::any_of(near_it.begin(), near_it.end(), [&](const Thing& u) { return Overlap(l, -.015, u.part, u.b); }); } };
}

// ---- one load after the other
static void Solid(const Job& j, const char* why) {
    const bool ok = game::Ghost(site, j.body, false);
    ml->Log(MOD, "forks: %s is an ordinary thing again, %s%s", Name(j.load), why, ok ? "" : ". The game did not take that");
}
static void Becomes(Job& j, State s, const Frame& is) { j.state = s; j.since = ticks; j.from = is; }
static bool Out(const Job& j, const Load& l) {                     // nothing of the forks, or of what carries them, is in it
    Held h;
    if (Tined(j.forks, false, &h) && !Clear(h, l, .03)) return false;
    return !Any(l, j.load, 0, [&](uintptr_t m, const Kind& k, const Frame& f, const Box& b) { (void)k; return (m == j.forks || m == j.carrier) && Overlap(l, m == j.forks ? .02 : -.03, f, b); });
}
static bool Run(Job& j, bool key) {                                // false: it is done with
    Load l;
    uint32_t body = 0;
    if (!There(j.load) || game::SpecOf(j.load) != j.spec || !LoadNow(j.load, &l, &body) || body != j.body) { ml->Log(MOD, "forks: a load is gone from the site"); return false; }
    Held t;
    const bool forks = There(j.forks) && Tined(j.forks, false, &t);
    if (!forks && j.state != DOWN) { Solid(j, "the forks are gone"); return false; }
    const double now = (ticks - j.since) * STEP;
    Frame to = l.at;
    switch (j.state) {
    case OPEN: {
        const Look k = Before(t, l);
        if (k.before) j.seen = ticks;
        if (k.under) {
            Becomes(j, CARRIED, l.at);
            ml->Log(MOD, "forks: %s sits on them, %.2f m in", Name(j.load), k.in);
        } else if (ticks - j.seen > 30 && ticks % 3 == 0 && Out(j, l)) { Solid(j, "the forks went away"); return false; }
        to = j.from;
        break;
    }
    case CARRIED: {
        Held next;
        if (!Tined(j.forks, true, &next)) next = t;
        to = Mix(j.from, On(next, l), std::min(1., now / SNAP));
        if (now < SNAP) { const double k = now / SNAP; to = Mix(j.from, On(next, l), k * k * (3 - 2 * k)); }
        if (!key) break;
        const Down d = Floor(j, l);
        if (!d.there || d.drop > HIGHEST) { ml->Toast(d.there ? "Too high up. Lower it first" : "There is nothing under it to set it on"); break; }
        Load there = l;
        there.at = d.at;
        if (Any(there, j.load, j.forks, [&](uintptr_t m, const Kind& k, const Frame& f, const Box& b) { return m != j.carrier && (k.worked || k.load) && Overlap(there, -.05, f, b); })) { ml->Toast("It does not fit there: something is in the way"); break; }
        Becomes(j, DOWN, l.at);
        j.to = d.at;
        j.lasts = std::clamp(std::fabs(d.drop) / .9, .25, 1.6);
        ml->Log(MOD, "forks: %s goes down %.2f m", Name(j.load), d.drop);
        to = l.at;
        break;
    }
    case DOWN: {
        const double k = std::min(1., now / j.lasts);
        to = Mix(j.from, j.to, k * k * (3 - 2 * k));
        if (k >= 1 && Long(l.at.at - j.to.at) < .01) { Becomes(j, LEFT, j.to); ml->Toast("It is down. Back the forks out"); }
        break;
    }
    case LEFT:
        to = j.from;
        if (ticks % 3 == 0 && Out(j, l)) { Solid(j, "the forks are out of it"); return false; }
        break;
    }
    if (!game::Glide(site, j.body, Mul(to, j.off), STEP)) {
        game::BodyNow b;
        ml->Log(MOD, "forks: %s cannot be moved any more", Name(j.load));
        if (game::BodyAt(site, j.body, &b) && b.ghost) Solid(j, "let go");
        return false;
    }
    return true;
}
static Job* On(uintptr_t m) { for (Job& j : jobs) if (j.forks == m && j.state != LEFT) return &j; return nullptr; }

static std::string state, hint, key_name;                          // the loader reads them after we are gone
static void Say(const char* title, const char* what) {
    MLCard c{};
    c.title = title; c.state = state.c_str(); c.hint = hint.empty() ? nullptr : hint.c_str();
    if (what) { c.keys = 1; c.key[0] = key_name.c_str(); c.what[0] = what; }
    ml->Card(&c);
}
static void Approach(uintptr_t forks, uintptr_t driven) {         // nothing is on them: is there something before them
    static unsigned looked = 0;
    static bool show = false;
    Held t;
    if (!Tined(forks, false, &t)) return;
    if (ticks - looked >= 4 || looked > ticks) {
        looked = ticks; show = false; hint.clear();
        const V tip = (t.tip[0] + t.tip[1]) * .5;
        uintptr_t best = 0;
        uint32_t its = 0;
        bool heavy = false;
        Look look;
        Load at;
        for (size_t i = 0, n = game::Machines(site); i < n; i++) {
            const uintptr_t m = game::Machine(site, i);
            if (!m || m == forks || Far(m, tip) > 12 || !Of(m).load || std::any_of(jobs.begin(), jobs.end(), [&](const Job& j) { return j.load == m; })) continue;
            Load l;
            uint32_t body;
            if (!LoadNow(m, &l, &body)) continue;
            const Look k = Before(t, l);
            if ((!k.before && !k.wrong) || (best && (k.before != look.before ? look.before : k.off >= look.off))) continue;
            game::BodyNow b;
            if (!game::BodyAt(site, body, &b) || !b.free || b.ghost || b.kg < LIGHTEST) continue;      // what something holds fast stays: a column, a pole
            best = m; its = body; look = k; at = l; heavy = b.kg > HEAVIEST;
        }
        if (!best) return;
        show = true;
        const char* no = heavy ? "Too heavy for forks" : look.before ? WhyNot(best, its, at, forks) : look.wrong;
        state = no ? no : "Drive on, it sits on them by itself";
        if (!no && moves[forks].ahead > .03) {
            game::BodyNow b;
            Job j;
            if (game::BodyAt(site, its, &b) && game::Ghost(site, its, true)) {
                j.forks = forks; j.carrier = driven; j.load = best; j.spec = game::SpecOf(best); j.body = its; j.off = Rel(at.at, b.at); j.seen = ticks;
                Becomes(j, OPEN, at.at);
                jobs.push_back(j);
                ml->Log(MOD, "forks: %s lets them in, %.0f kg, at %.2f %.2f %.2f", Name(best), b.kg, at.at.at.x, at.at.at.y, at.at.at.z);
            } else { game::Ghost(site, its, false); ml->Log(MOD, "forks: the game does not let go of %s", Name(best)); }
        }
    }
    if (show) Say("Forks", nullptr);
}
void Open() { jobs.clear(); kinds.clear(); moves.clear(); chosen = 0; }
void Tick() {
    if (!game::KnowsLoads()) return;
    static bool on = true;
    if (ticks % 60 == 0 || ticks < 80) { char s[16] = ""; on = !ml->Setting(MOD, "forks hold their load", s, sizeof s) || (_stricmp(s, "no") && _stricmp(s, "off") && strcmp(s, "0")); }
    const bool pressed = ml->KeyPressed(MOD, KEY) != 0 && !typing;      // asked always, or one pressed long ago counts later
    const uintptr_t driven = on ? Driven() : 0;
    if (ticks % 15 == 0 || !driven) Choose(driven);
    if (chosen && !There(chosen)) chosen = 0;
    if (!on) { for (const Job& j : jobs) if (There(j.load)) Solid(j, "it is switched off"); jobs.clear(); }
    for (size_t i = jobs.size(); i-- > 0;) if (!Run(jobs[i], pressed && jobs[i].forks == chosen)) jobs.erase(jobs.begin() + (ptrdiff_t)i);
    if (chosen) {
        char k[32] = "";
        ml->KeyName(MOD, KEY, k, sizeof k);
        key_name = k;
        if (const Job* j = On(chosen)) {
            hint.clear();
            if (j->state == OPEN) state = "Drive on, it sits on them by itself";
            else if (j->state == CARRIED) { state = "It holds fast"; static unsigned looked = 0; static std::string high; Load l; if ((ticks - looked >= 10 || looked > ticks) && LoadNow(j->load, &l)) { looked = ticks; const Down d = Floor(*j, l); char s[80]; snprintf(s, sizeof s, d.there && d.drop <= HIGHEST ? "%.1f m above what is under it" : d.there ? "%.1f m up. Lower it first" : "Nothing under it", std::max(0., d.drop)); high = s; } hint = high; }
            else state = "On its way down";
            Say("Forks", j->state == CARRIED ? "Set it down" : nullptr);
        } else if (std::any_of(jobs.begin(), jobs.end(), [](const Job& j) { return j.forks == chosen; })) { state = "It is down. Back the forks out"; hint.clear(); Say("Forks", nullptr); }
        else Approach(chosen, driven);
    }
    std::erase_if(moves, [](const auto& m) { return !There(m.first); });
    for (auto& m : moves) Follow(m.first);
}
}
