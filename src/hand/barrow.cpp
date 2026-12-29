#include "barrow.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hand {
constexpr double EMPTY = 1e-6;
constexpr double STEP = .17, AHEAD = .25;                          // the wheel gets up no rise higher than this over so short a way
constexpr double INSIDE = .05;                                     // deeper than that in something it was put there: then that thing stops nothing
constexpr double SLIP = .45, TWIST = .60;                          // m and radians between the hands and the handles
constexpr double STAYS = .5;                                       // m: one who went no further than that stands still
constexpr double TURNS = 1, GRACE = 1.5;                           // s: to turn round to the handles, and to get going with it
constexpr double REACH = 2.4;                                      // times off: about a metre. Further than that no arm goes
constexpr double AWAY = .5, CLEAR = .4, SWING = .09;               // radians, m, and radians a tick
constexpr double REACHES = GRIP_BACK + .23;                        // from the middle of the player to its axle
constexpr double PI = 3.14159265358979;

// ---- what lies in it
void Empty(Load& l) { l = {}; }
double Pour(Load& l, int kind, double m3) {
    if (kind < 0 || kind >= KIND_COUNT || !(m3 > 0) || !std::isfinite(m3)) return 0;
    if (l.m3 < EMPTY) Empty(l);
    if (l.set || (l.kind >= 0 && l.kind != kind)) return 0;
    const double in = std::min(m3, HOLDS - l.m3);
    if (in <= 0) return 0;
    l.age *= l.m3 / (l.m3 + in);                                   // a fresh batch on an old one
    l.kind = kind; l.m3 += in;
    return in;
}
Turn Age(Load& l, double seconds, double lasts) {
    if (l.kind != WET_CONCRETE || l.set || l.m3 < EMPTY || !(lasts > 0)) return Turn::none;
    const double was = l.age;
    l.age += seconds;
    if (l.age >= lasts) { l.set = true; return Turn::set; }
    return was < lasts * .75 && l.age >= lasts * .75 ? Turn::stiff : Turn::none;
}
std::string Says(const Load& l) {
    if (l.m3 < EMPTY || l.kind < 0) return "Empty";
    if (l.set) return "The concrete in it has set hard";
    char s[64];
    snprintf(s, sizeof s, "%s, %.0f%% full", KINDS[l.kind].title, l.m3 / HOLDS * 100);
    return s;
}

// ---- room
static double Turned(double a) { return std::remainder(a, 2 * PI); }
double Depth(const Rect& a, const Rect& b) {
    struct Axis { double x, z; };
    const Axis axes[4] = { { std::cos(a.yaw), -std::sin(a.yaw) }, { std::sin(a.yaw), std::cos(a.yaw) },
                           { std::cos(b.yaw), -std::sin(b.yaw) }, { std::sin(b.yaw), std::cos(b.yaw) } };
    double least = 1e18;
    for (const Axis& n : axes) {
        const auto half = [&](const Axis& left, const Axis& ahead, const Rect& r) {
            return r.half_w * std::fabs(left.x * n.x + left.z * n.z) + r.half_l * std::fabs(ahead.x * n.x + ahead.z * n.z);
        };
        const double apart = std::fabs((b.x - a.x) * n.x + (b.z - a.z) * n.z);
        least = std::min(least, half(axes[0], axes[1], a) + half(axes[2], axes[3], b) - apart);
    }
    return least;
}
Rect Covers(const Place& p) {                                      // from the front of its wheel to behind its legs. The handles reach over things
    constexpr double FRONT = .22, BACK = 1.06;
    const double mid = (FRONT - BACK) / 2;
    return { p.x + std::sin(p.yaw) * mid, p.z + std::cos(p.yaw) * mid, p.yaw, .33, (FRONT + BACK) / 2 };
}
static double Rise(const Place& p, const Around& a) {
    return a.ground(p.x + std::sin(p.yaw) * AHEAD, p.z + std::cos(p.yaw) * AHEAD) - a.ground(p.x, p.z);
}
static bool Room(const Place& from, const Place& to, const Around& a) {
    const Rect was = Covers(from), now = Covers(to);
    const int say = a.say ? a.say(now) : NO_SAY;
    if (say == BLOCKED && a.say(was) != BLOCKED) return false;
    if (say != OPEN) for (const Rect& t : a.things) {
        const double deep = Depth(now, t), before = Depth(was, t);
        if (deep > 0 && before < INSIDE && deep > before + 1e-6) return false;
    }
    const bool ahead = (to.x - from.x) * std::sin(to.yaw) + (to.z - from.z) * std::cos(to.yaw) > 1e-5;
    if (ahead && a.ground) {
        const double rise = Rise(to, a), before = Rise(from, a);
        if (!std::isfinite(rise) && std::isfinite(before)) return false;      // the edge of the map
        if (rise > STEP && !(rise <= before + 1e-6)) return false;
    }
    return true;
}
bool Roll(Place& at, const Place& to, const Around& around) {
    const Place from = at;
    const double dx = to.x - from.x, dz = to.z - from.z, turn = Turned(to.yaw - from.yaw);
    const double way = std::max(std::hypot(dx, dz), std::fabs(turn) * GRIP_BACK);
    const int n = std::clamp((int)std::ceil(way / .05), 1, 80);    // in small steps, so that it does not jump over anything
    bool free = true;
    for (int i = 1; i <= n; i++) {
        const double s = (double)i / n, x = from.x + dx * s, z = from.z + dz * s, yaw = from.yaw + turn * s;
        if (free && Room(at, { x, z, yaw }, around)) { at = { x, z, yaw }; continue; }
        free = false;                                              // it slides along what it touches: some part of the step may still do
        const double sx = dx / n, sz = dz / n, st = turn / n;
        const Place part[] = { { at.x + sx, at.z + sz, at.yaw }, { at.x + sx, at.z, at.yaw + st }, { at.x, at.z + sz, at.yaw + st },
                               { at.x, at.z, at.yaw + st }, { at.x + sx, at.z, at.yaw }, { at.x, at.z + sz, at.yaw } };
        const Place* found = nullptr;
        const auto off = [&](const Place& p) { return std::hypot(p.x - to.x, p.z - to.z) + std::fabs(Turned(p.yaw - to.yaw)) * GRIP_BACK; };
        for (const Place& p : part)
            if (off(p) < off(found ? *found : at) - 1e-9 && Room(at, p, around)) found = &p;
        if (!found) return false;
        at = *found;
    }
    return free;
}
double Toward(double yaw, double to, double most) { return Turned(yaw + std::clamp(Turned(to - yaw), -most, most)); }
static Place Ahead(double x, double z, double aim) { return { x + std::sin(aim) * REACHES, z + std::cos(aim) * REACHES, aim }; }
static bool Swings(double x, double z, double aim, double facing, const Around& a) {      // all the way round, for one who stands and for one who walks on
    for (const double walks : { 0., .05 }) {
        double px = x, pz = z, to = aim;
        Place at = Ahead(px, pz, to);
        while (std::fabs(Turned(facing - to)) > 1e-6) {
            to = Toward(to, facing, SWING); px += std::sin(facing) * walks; pz += std::cos(facing) * walks;
            const Place next = Ahead(px, pz, to);
            if (!Room(at, next, a)) return false;
            at = next;
        }
    }
    return true;
}
void Steer(Way& w, const Place& at, double me_x, double me_z, double facing, bool stopped, const Around& around) {
    const double away = std::fabs(Turned(facing - at.yaw)), trail = std::atan2(at.x - me_x, at.z - me_z);
    if (stopped && away > AWAY) { w.behind = true; w.x = at.x; w.z = at.z; w.aim = trail; return; }
    if (w.behind && away < AWAY) w.behind = false;
    if (w.behind && std::hypot(at.x - w.x, at.z - w.z) > CLEAR) {
        w.behind = !Swings(me_x, me_z, trail, facing, around);
        w.x = at.x; w.z = at.z;                                    // if not here, then a little further on
    }
    w.aim = Toward(w.aim, w.behind ? trail : facing, SWING);
}
double Off(const Place& at, const Place& hands) {
    const auto x = [](const Place& p) { return p.x - std::sin(p.yaw) * GRIP_BACK; };
    const auto z = [](const Place& p) { return p.z - std::cos(p.yaw) * GRIP_BACK; };
    return std::max(std::hypot(x(at) - x(hands), z(at) - z(hands)) / SLIP, std::fabs(Turned(at.yaw - hands.yaw)) / TWIST);
}
bool LetsGo(Hold& hold, const Place& at, const Place& hands, double walked, bool stopped, double seconds) {
    const double off = Off(at, hands);
    hold.least = std::min(hold.least, off);
    hold.held += seconds;
    if (hold.walks > 0 || walked > STAYS) hold.walks += seconds;
    if (!stopped) return false;
    if (hold.least > REACH) return hold.walks > 0 || hold.held > TURNS;
    if (hold.walks <= 0) return false;
    return off > std::max(1., hold.least) + (hold.walks < GRACE ? 1 : 0);
}

// ---- in the hands
Reach Follow(const Point& h, double me_x, double me_z, double feet, const std::function<double(double, double)>& ground) {
    Reach r;
    double fx = h.x - me_x, fz = h.z - me_z;
    const double l = std::hypot(fx, fz);
    if (!(l >= .05)) return r;
    fx /= l; fz /= l;
    // its wheel is on the ground, so far ahead of the hands as its length lets it
    const double L = std::hypot(GRIP_UP, GRIP_BACK), least = -L * .5, most = L * .95;
    double y = feet + WHEEL, D = GRIP_BACK;
    for (int i = 0; i < 4; i++) {
        const double up = std::clamp(h.y - y, least, most);
        D = std::sqrt(L * L - up * up);
        const double g = ground(h.x + fx * D, h.z + fz * D);
        if (std::isfinite(g)) y = g + WHEEL;
    }
    r.place = { h.x + fx * D, h.z + fz * D, std::atan2(fx, fz) };
    r.pitch = std::asin(std::clamp((h.y - y) / L, -.5, .95)) - std::atan2(GRIP_UP, GRIP_BACK);
    r.ok = std::isfinite(r.place.x + r.place.z + r.pitch);
    return r;
}
Frame Body(const Place& p, double axle_y, double pitch) {
    const double fx = std::sin(p.yaw), fz = std::cos(p.yaw), c = std::cos(pitch), s = std::sin(pitch);
    Frame f{ { fz, 0, -fx }, { fx * s, c, fz * s }, { fx * c, -s, fz * c }, {} };
    f.at[0] = p.x - f.y[0] * WHEEL; f.at[1] = axle_y - f.y[1] * WHEEL; f.at[2] = p.z - f.y[2] * WHEEL;
    return f;
}
std::vector<int> Match(const std::vector<Point>& pieces, const std::vector<Point>& known, double within) {
    struct Pair { double d; int piece, known; };
    std::vector<Pair> near;
    for (int i = 0; i < (int)pieces.size(); i++)
        for (int k = 0; k < (int)known.size(); k++) {
            const double d = std::hypot(pieces[i].x - known[k].x, pieces[i].z - known[k].z);
            if (d < within) near.push_back({ d, i, k });
        }
    std::stable_sort(near.begin(), near.end(), [](const Pair& a, const Pair& b) { return a.d < b.d; });
    std::vector<int> found(pieces.size(), -1);
    std::vector<bool> taken(known.size());
    for (const Pair& p : near)
        if (found[p.piece] < 0 && !taken[p.known]) { found[p.piece] = p.known; taken[p.known] = true; }
    return found;
}
}
