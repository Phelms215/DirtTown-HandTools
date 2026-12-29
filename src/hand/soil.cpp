#include "soil.h"
#include <algorithm>
#include <cmath>

namespace hand {
constexpr double THIN = .01;                                       // a skin like that is no layer to a shovel: it comes along with what is below
constexpr double FLOOR = .02;                                      // the bottom layer never goes altogether
constexpr double HOLLOW = .30, HEAP = .95, STROKE = .62;           // how far each of these reaches, m
constexpr double DEEPEST = .12;                                    // one dig, m
constexpr double STEEP = .55;                                      // rise by run of a heap's sides

int KindNamed(const std::string& name) {
    for (int i = 0; i < KIND_COUNT; i++) if (name == KINDS[i].name) return i;
    return -1;
}
int Land::KindOf(int material) const {
    for (int i = 0; i < KIND_COUNT; i++) if (material >= 0 && number[i] == material) return i;
    return -1;
}

struct Column { double x, z, high; Layer in[4]; };
static bool Get(Land& land, double x, double z, Column* c) {
    float base = 0;
    c->x = x; c->z = z;
    if (!land.Get(x, z, c->in, &base)) return false;
    c->high = base;
    for (const Layer& l : c->in) c->high += l.thick;
    return std::isfinite(c->high);
}
static double Far(const Column& c, double x, double z) { return std::hypot(c.x - x, c.z - z); }
static std::vector<Column> Round(Land& land, double x, double z, double r) {      // the cells whose middles lie within r
    std::vector<Column> all;
    const double s = land.cell;
    for (double a = std::floor((x - r) / s); a * s < x + r; a++)
        for (double b = std::floor((z - r) / s); b * s < z + r; b++) {
            Column c;
            const double px = (a + .5) * s, pz = (b + .5) * s;
            if (std::hypot(px - x, pz - z) <= r && Get(land, px, pz, &c)) all.push_back(c);
        }
    return all;
}
static int Top(const Column& c) { int t = 3; while (t > 0 && c.in[t].thick <= 0) t--; return t; }
static bool SoftKind(int k) { return k >= 0 && KINDS[k].soft; }
static int KindOn(const Land& land, const Column& c) {             // what a shovel meets on top, under a thin skin of something else
    for (int t = Top(c); t >= 0; t--) {
        if (c.in[t].thick <= 0) continue;
        const int k = land.KindOf(c.in[t].material);
        if (c.in[t].thick > THIN || !SoftKind(k)) return c.in[t].thick > THIN ? k : -1;
    }
    return -1;
}

// Both of these write the cell and say by how much its height changed. The extra bits stay with the cell, not with the layer beside
// them; one of them is grass, and that does not grow where one has just dug.
static double Cut(Land& land, Column& c, int kind, double by) {
    Column n = c;
    double got = 0;
    for (int t = Top(n); t >= 0 && got < by - 1e-9; t--) {
        Layer& l = n.in[t];
        if (l.thick <= 0) continue;
        const int k = land.KindOf(l.material);
        if (k != kind && !(l.thick <= THIN && SoftKind(k))) break;
        const double most = std::max(0., l.thick - (t ? 0 : FLOOR)), d = std::min(by - got, most);
        const float was = l.thick;
        l.thick = d >= most && t ? 0 : (float)(l.thick - d);
        got += (double)was - l.thick;
    }
    if (got <= 0) return 0;
    n.in[1].extra &= ~1; n.high -= got;
    if (!land.Set(n.x, n.z, n.in)) return 0;
    c = n;
    return got;
}
static double Add(Land& land, Column& c, int material, double by) {
    if (by <= 0 || material < 0) return 0;
    Column n = c;
    int flags[4];
    for (int i = 0; i < 4; i++) flags[i] = n.in[i].extra;
    flags[1] &= ~1;
    int t = Top(n);
    if (n.in[t].thick > 0 && n.in[t].material != material) {
        if (t == 3) {                                              // no layer is free: the two lowest become one
            n.in[1].thick += n.in[0].thick;
            for (int i = 0; i < 3; i++) n.in[i] = n.in[i + 1];
        } else t++;
        n.in[t].thick = 0;
    }
    n.in[t].material = material;
    const float was = n.in[t].thick;
    n.in[t].thick = (float)(was + by);
    const double got = (double)n.in[t].thick - was;
    for (int i = 0; i < 4; i++) n.in[i].extra = flags[i];
    n.high += got;
    if (!land.Set(n.x, n.z, n.in)) return 0;
    c = n;
    return got;
}

int SoftAt(Land& land, double x, double z) {
    Column c;
    if (!Get(land, x, z, &c)) return -1;
    const int k = KindOn(land, c);
    return SoftKind(k) ? k : -1;
}
double Dig(Land& land, double x, double z, int kind, double m3) {
    if (kind < 0 || kind >= KIND_COUNT || !(m3 > 0)) return 0;
    std::vector<Column> all = Round(land, x, z, HOLLOW);
    std::erase_if(all, [&](const Column& c) { return KindOn(land, c) != kind; });
    const auto share = [&](const Column& c) { return 1.2 - Far(c, x, z) / HOLLOW; };      // deepest in the middle
    const double area = (double)land.cell * land.cell;
    double sum = 0, got = 0;
    for (const Column& c : all) sum += share(c);
    for (Column& c : all) got += Cut(land, c, kind, std::min(DEEPEST, m3 / area * share(c) / sum)) * area;
    return got;
}
double Lay(Land& land, double x, double z, int kind, double m3) {
    if (kind < 0 || kind >= KIND_COUNT || land.number[kind] < 0 || !(m3 > 0)) return 0;
    std::vector<Column> all = Round(land, x, z, HEAP);
    if (all.empty()) return 0;
    const double area = (double)land.cell * land.cell;
    const auto over = [&](const Column& c, double level) { return std::max(0., level - STEEP * Far(c, x, z) - c.high); };
    double lo = 1e18, hi = -1e18;                                  // the level its point comes to
    for (const Column& c : all) { const double at = c.high + STEEP * Far(c, x, z); lo = std::min(lo, at); hi = std::max(hi, at); }
    hi += m3 / area;
    for (int i = 0; i < 60; i++) {
        const double mid = (lo + hi) / 2;
        double takes = 0;
        for (const Column& c : all) takes += over(c, mid) * area;
        if (takes > m3) hi = mid; else lo = mid;
    }
    double laid = 0;
    for (Column& c : all) laid += Add(land, c, land.number[kind], over(c, lo)) * area;
    return std::min(laid, m3);
}
double Smooth(Land& land, double x, double z) {
    const int kind = SoftAt(land, x, z);
    if (kind < 0) return -1;
    std::vector<Column> all = Round(land, x, z, STROKE);           // only what is of one kind: a stroke does not turn gravel into sand
    std::erase_if(all, [&](const Column& c) { return KindOn(land, c) != kind; });
    if (all.size() < 3) return -1;
    double mean = 0, lo = 1e18, hi = -1e18;
    for (const Column& c : all) { mean += c.high / (double)all.size(); lo = std::min(lo, c.high); hi = std::max(hi, c.high); }
    if (hi - lo < .004) return hi - lo;
    double got = 0, want = 0;
    for (const Column& c : all) want += std::max(0., mean - c.high);
    for (Column& c : all) if (c.high > mean) got += Cut(land, c, kind, std::min((c.high - mean) * .35, .02));
    for (Column& c : all) if (c.high < mean && want > 0) Add(land, c, land.number[kind], (mean - c.high) * got / want);
    return hi - lo;
}
}
