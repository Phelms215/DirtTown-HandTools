#include "forks.h"
#include <algorithm>
#include <limits>

namespace forks {
constexpr double PI = 3.14159265358979;
Frame Mul(const Frame& a, const Frame& b) { return { a.Turn(b.x), a.Turn(b.y), a.Turn(b.z), a.Out(b.at) }; }
Frame Rel(const Frame& a, const Frame& b) { return { a.Back(b.x), a.Back(b.y), a.Back(b.z), a.In(b.at) }; }
Frame Mix(const Frame& a, const Frame& b, double k) {
    if (k <= 0) return a;
    if (k >= 1) return b;
    Frame f;
    f.at = a.at + (b.at - a.at) * k;
    f.y = Unit(a.y + (b.y - a.y) * k);
    const V z = a.z + (b.z - a.z) * k;
    f.x = Unit(Cross(f.y, z));
    f.z = Cross(f.x, f.y);
    return f;
}

V Spin(const Frame& a, const Frame& b) {
    const V s = (Cross(a.x, b.x) + Cross(a.y, b.y) + Cross(a.z, b.z)) * .5;      // as long as the sine of the turn
    const double c = (Dot(a.x, b.x) + Dot(a.y, b.y) + Dot(a.z, b.z) - 1) / 2, l = Long(s);
    if (l > 1e-9) return s * (std::atan2(l, c) / l);
    if (c > 0) return {};
    const V half[3] = { a.x + b.x, a.y + b.y, a.z + b.z };         // right round: about what stays
    const V* most = &half[0];
    for (const V& h : half) if (Long(h) > Long(*most)) most = &h;
    return Unit(*most) * PI;
}

// ---- forks are two long flat bars beside each other, free at one end, with a back that stands up at the other
struct Bar { int part; V mid, way; double half, wide, thick; };
static bool AsBar(const Box& b, double least, Bar* out) {
    const V axis[3] = { b.x, b.y, b.z };
    const double h[3] = { b.half.x, b.half.y, b.half.z };
    const int l = (int)(std::max_element(h, h + 3) - h), i = (l + 1) % 3, j = (l + 2) % 3;
    const int w = std::fabs(axis[i].x) > std::fabs(axis[j].x) ? i : j, t = w == i ? j : i;
    if (h[l] < least || std::fabs(axis[l].x) > .1 || std::fabs(axis[w].x) < .95 || h[w] < .03 || h[w] > .14 || h[t] < .006 || h[t] > .045 || h[t] > h[w] * 1.01) return false;
    *out = { b.part, b.at, axis[l], h[l], h[w], h[t] };
    return true;
}
static bool Pair(const Bar& a, const Bar& b, const std::vector<Box>& shape, Tines* out) {
    const double apart = std::fabs(a.mid.x - b.mid.x), turn = Dot(a.way, b.way);
    if (apart < .25 || apart > 1.7 || std::fabs(std::fabs(turn) - 1) > .01 || std::hypot(a.mid.y - b.mid.y, a.mid.z - b.mid.z) > .05 || std::fabs(a.half - b.half) > .05) return false;
    Bar pair[2] = { a, b };
    V from[2], to[2];
    const V way = Unit({ 0, a.way.y, a.way.z });
    for (int k = 0; k < 2; k++) {                                  // the pieces of a tine that is made of several, one behind the other
        from[k] = pair[k].mid - way * pair[k].half; to[k] = pair[k].mid + way * pair[k].half;
        for (bool more = true; more;) {
            more = false;
            for (const Box& b2 : shape) {
                Bar c;
                if (!AsBar(b2, .0, &c) && !(std::fabs(b2.at.x - pair[k].mid.x) < .05)) continue;
                const V axis[3] = { b2.x, b2.y, b2.z };
                const double h[3] = { b2.half.x, b2.half.y, b2.half.z };
                double reach = 0, across = 0;
                for (int i = 0; i < 3; i++) { reach += std::fabs(Dot(axis[i], way)) * h[i]; }
                const V flat = Unit(Cross({ 1, 0, 0 }, way));
                for (int i = 0; i < 3; i++) across += std::fabs(Dot(axis[i], flat)) * h[i];
                if (std::fabs(b2.at.x - pair[k].mid.x) > .05 || across > .06 || std::fabs(Dot(b2.at - pair[k].mid, flat)) > .06) continue;
                const double lo = Dot(b2.at - pair[k].mid, way) - reach, hi = Dot(b2.at - pair[k].mid, way) + reach;
                const double is_lo = Dot(from[k] - pair[k].mid, way), is_hi = Dot(to[k] - pair[k].mid, way);
                if (lo < is_lo - .01 && hi > is_lo - .06) { from[k] = pair[k].mid + way * lo; more = true; }
                if (hi > is_hi + .01 && lo < is_hi + .06) { to[k] = pair[k].mid + way * hi; more = true; }
            }
        }
    }
    const double whole = Long(to[0] - from[0]);
    if (whole < .6 || whole > 2.8 || std::fabs(whole - Long(to[1] - from[1])) > .1) return false;
    // what stands up, and at which end
    const V flat = Unit(Cross({ 1, 0, 0 }, way)), middle = (from[0] + from[1]) * .5;
    double best = 0; int sign = 0; bool heel_first = true;
    for (const int up : { 1, -1 }) for (const bool first : { true, false }) {
        double back = 0; bool open = true;
        for (const Box& b2 : shape) {
            const V axis[3] = { b2.x, b2.y, b2.z };
            const double h[3] = { b2.half.x, b2.half.y, b2.half.z };
            double high = 0, along = 0;
            for (int i = 0; i < 3; i++) { high += std::fabs(Dot(axis[i], flat)) * h[i]; along += std::fabs(Dot(axis[i], way)) * h[i]; }
            const double u = Dot(b2.at - middle, flat) * up, s0 = Dot(b2.at - middle, way), s = first ? s0 : whole - s0;
            if (s - along < whole * .3 && s + along < whole * .5) back = std::max(back, u + high);
            if (s + along > whole * .5 && u + high > .1) open = false;
            if (u - high < -.25) open = false;                    // nothing hangs under them
        }
        if (open && back > best) { best = back; sign = up; heel_first = first; }
    }
    if (best < .3 || !sign) return false;
    Tines t;
    t.ahead = heel_first ? way : way * -1;
    t.up = flat * sign;
    t.length = whole;
    t.wide = 2 * a.wide;
    // one body's space is as good as another's here: the model's, where nothing has moved
    const int l = pair[0].mid.x > pair[1].mid.x ? 0 : 1;           // + x is left
    for (int k = 0; k < 2; k++) {
        const int from_ = k ? 1 - l : l;
        t.part[k] = pair[from_].part;
        const V top = t.up * pair[from_].thick;
        t.heel[k] = (heel_first ? from[from_] : to[from_]) + top;
        t.tip[k] = (heel_first ? to[from_] : from[from_]) + top;
    }
    *out = t;
    return true;
}
bool FindTines(const std::vector<Box>& shape, Tines* out) {
    std::vector<Bar> bars;
    Bar b;
    for (const Box& s : shape) if (AsBar(s, .2, &b)) bars.push_back(b);
    if (bars.size() > 400) return false;
    bool found = false;
    for (size_t i = 0; i < bars.size(); i++) for (size_t j = i + 1; j < bars.size(); j++) {
        Tines t;
        if (Pair(bars[i], bars[j], shape, &t) && (!found || t.length > out->length)) { *out = t; found = true; }
    }
    return found;
}
Held Now(const Tines& t, const Frame& left, const Frame& right) {
    Held h;
    const Frame* const f[2] = { &left, &right };
    for (int k = 0; k < 2; k++) { h.heel[k] = f[k]->Out(t.heel[k]); h.tip[k] = f[k]->Out(t.tip[k]); }
    h.ahead = Unit(left.Turn(t.ahead) + right.Turn(t.ahead));
    const V up = left.Turn(t.up) + right.Turn(t.up);
    h.up = Unit(up - h.ahead * Dot(up, h.ahead));
    h.side = Cross(h.up, h.ahead);                                 // left
    return h;
}

// ---- a load. Its side that faces the tines is the near one, whichever way it was set down
struct Near { V way, side; double face, half, deep; };             // in its own space: into it, across it, where its near side is, half as wide as it is and how deep
static Near Facing(const Held& t, const Load& l) {
    const V a = l.at.Back(t.ahead), mid = (l.lo + l.hi) * .5;
    Near n;
    if (std::fabs(a.x) > std::fabs(a.z)) { n.way = { a.x > 0 ? 1. : -1., 0, 0 }; n.half = (l.hi.z - l.lo.z) / 2; n.deep = l.hi.x - l.lo.x; }
    else { n.way = { 0, 0, a.z > 0 ? 1. : -1. }; n.half = (l.hi.x - l.lo.x) / 2; n.deep = l.hi.z - l.lo.z; }
    n.side = Cross({ 0, 1, 0 }, n.way);
    n.face = Dot(mid, n.way) - n.deep / 2;
    return n;
}
Look Before(const Held& t, const Load& l) {
    Look k;
    const V a = l.at.Back(t.ahead), mid = (l.lo + l.hi) * .5;
    const Near n = Facing(t, l);
    const double turned = std::acos(std::clamp(Dot(Unit({ a.x, 0, a.z }), n.way), -1., 1.));
    const V heel = l.at.In((t.heel[0] + t.heel[1]) * .5), tip = l.at.In((t.tip[0] + t.tip[1]) * .5);
    const double length = Dot(tip - heel, n.way), at = Dot(tip, n.way) - n.face, side = Dot(tip - mid, n.side), high = tip.y - l.lo.y;
    k.in = at;
    k.need = std::max(.25, std::min(length * .62, n.deep * .62));
    k.off = std::fabs(side) + std::fabs(high) + turned + std::max(0., -at);
    if (Dot(t.up, l.at.y) < .8 || at < -.9 || Dot(heel, n.way) - n.face > .25 || std::fabs(side) > n.half + .6 || high < -.9 || high > std::max(.9, l.Tall() + .3)) return k;      // not about this one
    if (turned > .5) { k.wrong = "Come at it straighter"; return k; }
    if (std::fabs(side) > std::max(.15, n.half * .55)) { k.wrong = side > 0 ? "Further to the right" : "Further to the left"; return k; }
    if (high > .4) { k.wrong = "Lower the forks"; return k; }
    if (high < -.3) { k.wrong = "Raise the forks"; return k; }
    if (std::fabs(a.y) > .35) { k.wrong = "Level the forks"; return k; }
    k.before = true;
    k.under = at >= k.need;
    return k;
}
bool Clear(const Held& t, const Load& l, double room) {
    for (int k = 0; k < 2; k++) for (int i = 0; i <= 20; i++) {
        const V p = l.at.In(t.heel[k] + (t.tip[k] - t.heel[k]) * (i / 20.));
        if (p.x > l.lo.x - room && p.x < l.hi.x + room && p.y > l.lo.y - room && p.y < l.hi.y + room && p.z > l.lo.z - room && p.z < l.hi.z + room) return false;
    }
    return true;
}
bool Overlap(const Load& l, double room, const Frame& part, const Box& b) {      // two boxes are apart when a plane fits between them
    const V half = (l.hi - l.lo) * .5 + V{ room, room, room };
    if (half.x <= 0 || half.y <= 0 || half.z <= 0) return false;
    const V d = part.Out(b.at) - l.at.Out((l.lo + l.hi) * .5);
    const V a[3] = { l.at.x, l.at.y, l.at.z }, c[3] = { part.Turn(b.x), part.Turn(b.y), part.Turn(b.z) };
    const auto apart = [&](V n) {
        if (Dot(n, n) < 1e-9) return false;
        return std::fabs(Dot(d, n)) > std::fabs(Dot(a[0], n)) * half.x + std::fabs(Dot(a[1], n)) * half.y + std::fabs(Dot(a[2], n)) * half.z + std::fabs(Dot(c[0], n)) * b.half.x + std::fabs(Dot(c[1], n)) * b.half.y + std::fabs(Dot(c[2], n)) * b.half.z;
    };
    for (int i = 0; i < 3; i++) if (apart(a[i]) || apart(c[i])) return false;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) if (apart(Cross(a[i], c[j]))) return false;
    return true;
}
Frame On(const Held& t, const Load& l) {
    const Near n = Facing(t, l);
    const V heel = (t.heel[0] + t.heel[1]) * .5, mid = (l.lo + l.hi) * .5;
    Frame f;                                                       // its own way ahead, up and side go onto those of the tines
    f.y = t.up;
    const auto turn = [&](V own) { return t.ahead * Dot(own, n.way) + t.side * Dot(own, n.side) + t.up * own.y; };
    f.x = turn({ 1, 0, 0 }); f.z = turn({ 0, 0, 1 });
    const V foot = n.way * (n.face - .03) + n.side * Dot(mid, n.side) + V{ 0, l.lo.y - .004, 0 };      // the middle of its near edge comes to the heel
    f.at = heel - (f.x * foot.x + f.y * foot.y + f.z * foot.z);
    return f;
}

double TopOf(const Frame& part, const Box& b, double x, double z) {      // a line straight down through it
    const V mid = part.Out(b.at), axis[3] = { part.Turn(b.x), part.Turn(b.y), part.Turn(b.z) };
    const double h[3] = { b.half.x, b.half.y, b.half.z };
    double lo = -1e9, hi = 1e9;
    for (int i = 0; i < 3; i++) {
        const double o = Dot(V{ x, mid.y, z } - mid, axis[i]), d = axis[i].y;
        if (std::fabs(d) < 1e-9) { if (std::fabs(o) > h[i]) return std::numeric_limits<double>::quiet_NaN(); continue; }
        const double a = (-h[i] - o) / d, c = (h[i] - o) / d;
        lo = std::max(lo, std::min(a, c)); hi = std::min(hi, std::max(a, c));
    }
    return lo > hi ? std::numeric_limits<double>::quiet_NaN() : mid.y + hi;
}

// ---- down. Nine places under it tell how the ground or the deck lies there
Down Under(const Load& l, const High& high) {
    Down d;
    const V ahead = l.at.z, flat = Unit({ ahead.x, 0, ahead.z }), left = Cross({ 0, 1, 0 }, flat);
    const V mid = (l.lo + l.hi) * .5, half = (l.hi - l.lo) * .5;
    const V foot = l.at.Out({ mid.x, l.lo.y, mid.z });
    const double in = .85;
    double y[3][3], most = -1e9, sum = 0, sa = 0, sl = 0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
        const V p = foot + flat * ((i - 1) * half.z * in) + left * ((j - 1) * half.x * in);
        y[i][j] = high(p.x, p.z, foot.y + .25);
        if (!std::isfinite(y[i][j])) return d;
        most = std::max(most, y[i][j]); sum += y[i][j]; sa += (i - 1) * y[i][j]; sl += (j - 1) * y[i][j];
    }
    double ka = half.z > .05 ? sa / 6 / (half.z * in) : 0, kl = half.x > .05 ? sl / 6 / (half.x * in) : 0, base = sum / 9, worst = 0;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) worst = std::max(worst, std::fabs(y[i][j] - (base + ka * (i - 1) * half.z * in + kl * (j - 1) * half.x * in)));
    if (worst > .12 || std::hypot(ka, kl) > .45) { ka = kl = 0; base = most; }      // on the edge of something: level, on the highest of it
    else { double over = 0; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) over = std::max(over, y[i][j] - (base + ka * (i - 1) * half.z * in + kl * (j - 1) * half.x * in)); base += over; }
    d.there = true;
    d.drop = foot.y - base;
    d.at.z = Unit(flat + V{ 0, ka, 0 });
    const V side = Unit(left + V{ 0, kl, 0 });
    d.at.y = Unit(Cross(d.at.z, side));
    d.at.x = Unit(Cross(d.at.y, d.at.z));
    const V own{ mid.x, l.lo.y - .006, mid.z };
    d.at.at = V{ foot.x, base, foot.z } - d.at.Turn(own);
    return d;
}
}
