#include "inside.h"
#include <algorithm>
#include <cmath>

// A record for each tree, each felled tree and each piece of one. Its first fields stand alike in every build, the later ones all a bit further in some
namespace game {
constexpr size_t KIND = 0x138;
// the later fields of a record
constexpr size_t FOOT = 0xC0, STANDS = 0xE0, BARE = 0xE1, LOW = 0xE4, HIGH = 0xE8, BODY = 0x2C4;
template <class T> static T& Late(uintptr_t r, size_t field) { return At<T>(r + field + B->tree_late); }
static uintptr_t Record(uintptr_t site, size_t i) { return At<uintptr_t>(site + B->trees) + i * B->tree_size; }
static uintptr_t KindOf(uintptr_t site, uintptr_t r) { return At<uintptr_t>(site + B->tree_kinds) + (uint64_t)At<uint32_t>(r) * KIND; }

bool KnowsTrees() {
    static int known = -1;
    if (known >= 0 || !B) return known == 1;
    known = 1;
    for (const Routine& r : { B->tree_stem, B->tree_cut, B->tree_shed, B->tree_gone, B->tree_roots, B->tree_log, B->tree_crown, B->tree_free, B->tree_key, B->body_middle, B->body_speed, B->body_hold, B->vec_free }) if (!Matches(ml->game, r)) known = 0;
    if (!known) ml->Log(mod, "the game's trees are not what was expected: the chainsaw does not cut them");
    return known == 1;
}
size_t Trees(uintptr_t site) {
    if (!B || !site || !KnowsTrees()) return 0;
    __try { return At<uintptr_t>(site + B->trees) ? (size_t)At<uint64_t>(site + B->trees + 8) : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
// The game counts from a tree's foot. root: how much of it is below that, for the kinds whose shape says so
struct Scale { float whole, root, middle; };
static Scale ScaleOf(uintptr_t site, uintptr_t r) {
    const uintptr_t k = KindOf(site, r);
    const int form = At<int>(r + 0xC);
    const float scale = At<float>(r + 4), h = scale * At<float>(k + 0x24), root = scale * At<float>(k + 0x34);
    const uintptr_t forms = At<uintptr_t>(k + 0x108);
    if (form >= 0) return { h * At<float>(forms + form * 4), 0, (h - root) / 2 };
    return { h + root, root, (h - root) / 2 };
}
static bool Place(uintptr_t site, uintptr_t r, Pose* p) {
    const int body = Late<int>(r, BODY);
    if (body < 0) return false;
    Fn<void (*)(Pose*, uintptr_t, uint32_t)>(B->body_at)(p, site + B->physics, (uint32_t)body);
    return std::isfinite(p->at[0] + p->at[1] + p->at[2] + p->y[0] + p->y[1] + p->y[2]);
}
bool TreeAt(uintptr_t site, size_t i, Tree* out) {
    *out = {};
    if (i >= Trees(site)) return false;
    __try {
        const uintptr_t r = Record(site, i);
        if (At<uint32_t>(r) >= At<uint64_t>(site + B->tree_kinds + 8)) return false;
        if (const char* name = At<const char*>(KindOf(site, r))) strncpy_s(out->kind, name, _TRUNCATE);
        const Scale s = ScaleOf(site, r);
        out->id = At<int>(r + 8); out->ground = Late<double>(r, FOOT + 8); out->foot[0] = Late<double>(r, FOOT); out->foot[1] = Late<double>(r, FOOT + 0x10);
        out->standing = Late<uint8_t>(r, STANDS) != 0; out->bare = Late<uint8_t>(r, BARE) != 0;
        out->low = Late<float>(r, LOW) * s.whole - s.root; out->high = Late<float>(r, HIGH) * s.whole - s.root; out->whole = s.whole;
        out->tall = At<float>(r + 4) * At<float>(KindOf(site, r) + 0x24);
        if (out->standing) { memcpy(out->at, &Late<double>(r, FOOT), sizeof out->at); out->up[1] = 1; }
        else {
            Pose p;
            if (!Place(site, r, &p)) return false;
            memcpy(out->at, p.at, sizeof out->at);
            for (int j = 0; j < 3; j++) out->up[j] = p.y[j];
            out->middle = s.middle;
        }
        return std::isfinite(out->low + out->high) && out->high > out->low;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static size_t Close(uintptr_t site, const double at[3], double within, size_t* out, size_t most) {
    size_t n = 0;
    __try {
        const size_t many = Trees(site);
        for (size_t i = 0; i < many && n < most; i++) {
            const uintptr_t r = Record(site, i);
            Pose p;
            const double* where = &Late<double>(r, FOOT);
            if (!Late<uint8_t>(r, STANDS)) { if (!Place(site, r, &p)) continue; where = p.at; }
            if (std::fabs(where[0] - at[0]) < within && std::fabs(where[2] - at[2]) < within) out[n++] = i;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return n;
}
void NearTrees(uintptr_t site, const double at[3], double within, std::vector<size_t>* out) {
    out->resize(256);
    out->resize(Close(site, at, within, out->data(), out->size()));
}
static int Stretches(uintptr_t site, size_t i, Trunk* out, int most) {
    struct Capsule { float a[4], b[4], ra, rb, z[2]; };
    struct List { Capsule* p; uint64_t n, room; } list{};
    int n = 0;
    __try {
        const uintptr_t r = Record(site, i);
        Pose p;
        if (!Place(site, r, &p)) return 0;
        const Scale s = ScaleOf(site, r);
        Fn<void (*)(uintptr_t, uintptr_t, float, float, List*)>(B->tree_stem)(site, r, Late<float>(r, LOW) * s.whole - s.root, Late<float>(r, HIGH) * s.whole - s.root, &list);
        for (uint64_t k = 0; k < list.n && n < most; k++) {
            const Capsule& c = list.p[k];
            Trunk& t = out[n++];
            for (int e = 0; e < 2; e++) {
                const float* v = e ? c.b : c.a;
                double* w = e ? t.b : t.a;
                for (int j = 0; j < 3; j++) w[j] = p.at[j] + p.x[j] * v[0] + p.y[j] * v[1] + p.z[j] * v[2];
            }
            t.ra = c.ra; t.rb = c.rb; t.low = c.a[1] + s.middle; t.high = c.b[1] + s.middle;
        }
        Fn<void (*)(void*)>(B->vec_free)(list.p);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    return n;
}
bool TrunkOf(uintptr_t site, size_t i, std::vector<Trunk>* out) {
    out->clear();
    if (i >= Trees(site)) return false;
    out->resize(64);
    out->resize(Stretches(site, i, out->data(), 64));
    return !out->empty();
}

bool CutTrunk(uintptr_t site, size_t i, float up) {
    if (i >= Trees(site)) return false;
    __try {
        const uintptr_t r = Record(site, i);
        const Scale s = ScaleOf(site, r);
        const float share = (up + s.root) / s.whole;
        if (Late<uint8_t>(r, STANDS) || !(share > Late<float>(r, LOW) && share < Late<float>(r, HIGH))) return false;
        const uint64_t was = Trees(site);
        Fn<void (*)(uintptr_t, uint64_t, float)>(B->tree_cut)(site, i, share);
        return Trees(site) == was + 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool ShedLimbs(uintptr_t site, size_t i) {
    if (i >= Trees(site)) return false;
    __try {
        const uintptr_t r = Record(site, i);
        if (Late<uint8_t>(r, STANDS) || Late<uint8_t>(r, BARE)) return false;
        Fn<void (*)(uintptr_t, uintptr_t)>(B->tree_shed)(site, r);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// The game's cut makes what is above a body of its own, a copy of the one below, roots and all. So the roots go first: they are for one body.
// And from then on the stump does not stand: what stands the game draws as the whole tree, cut or not. It has to be held (Hold).
// The cut also takes the limbs off first unless they are off, so they are off for as long as that takes. And as the game rounds the ends
// of its bodies, the two would stick in each other: gap keeps them apart, for the bodies alone, not for what is drawn
bool CutStanding(uintptr_t site, size_t i, float up, float gap, size_t* top) {
    if (i >= Trees(site)) return false;
    __try {
        uintptr_t r = Record(site, i);
        const Scale s = ScaleOf(site, r);
        const float low = Late<float>(r, LOW), high = Late<float>(r, HIGH), share = (up + s.root) / s.whole;
        const float over = std::min(share + gap / s.whole, (share + high) / 2), under = std::max(share - gap / s.whole, (share + low) / 2);
        if (!Late<uint8_t>(r, STANDS) || !(share > low && share < high)) return false;
        const uint8_t bare = Late<uint8_t>(r, BARE);
        const uint64_t was = Trees(site);
        Fn<void (*)(uintptr_t, uintptr_t)>(B->tree_roots)(site, r);
        Late<uint8_t>(r, STANDS) = 0; Late<uint8_t>(r, BARE) = 1;
        Fn<void (*)(uintptr_t, uint64_t, float)>(B->tree_cut)(site, i, over);
        r = Record(site, i);                                       // the list may have moved
        if (Trees(site) != was + 1) { Late<uint8_t>(r, BARE) = bare; return false; }
        Late<float>(r, HIGH) = under;
        Fn<void (*)(uintptr_t, uintptr_t)>(B->tree_log)(site, r);
        Late<float>(r, HIGH) = share;
        *top = was;
        const uintptr_t t = Record(site, was);
        Late<uint8_t>(t, BARE) = bare;
        if (!bare) Fn<void (*)(uintptr_t, uintptr_t, float)>(B->tree_crown)(site, t, 1);
        Late<float>(t, LOW) = share;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Lies(uintptr_t site, size_t i, Pose* at, double middle[3]) {
    if (i >= Trees(site)) return false;
    __try {
        const uintptr_t r = Record(site, i);
        alignas(32) double m[4]{};
        if (Late<uint8_t>(r, STANDS) || !Place(site, r, at)) return false;
        Fn<void (*)(double*, uintptr_t, uint32_t)>(B->body_middle)(m, site + B->physics, Late<uint32_t>(r, BODY));
        memcpy(middle, m, 3 * sizeof(double));
        return std::isfinite(m[0] + m[1] + m[2]);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Swing(uintptr_t site, size_t i, const double speed[3], const double spin[3]) {
    if (i >= Trees(site)) return false;
    __try {
        const uintptr_t r = Record(site, i);
        if (Late<uint8_t>(r, STANDS) || Late<int>(r, BODY) < 0) return false;
        alignas(16) const float v[4] = { (float)speed[0], (float)speed[1], (float)speed[2], 0 }, w[4] = { (float)spin[0], (float)spin[1], (float)spin[2], 0 };
        Fn<void (*)(uintptr_t, uint32_t, const float*, const float*)>(B->body_speed)(site + B->physics, Late<uint32_t>(r, BODY), v, w);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Hold(uintptr_t site, size_t i, bool on) {
    if (i >= Trees(site)) return false;
    __try {
        const int body = Late<int>(Record(site, i), BODY);
        if (body < 0) return false;
        alignas(16) const float still[4]{};
        Fn<void (*)(uintptr_t, uint32_t, const float*, const float*)>(B->body_speed)(site + B->physics, (uint32_t)body, still, still);
        Fn<void (*)(uintptr_t, uint32_t, bool)>(B->body_hold)(site + B->physics, (uint32_t)body, on);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// ---- limbs. An entry for each tree that lies in view; in it 0x140 bytes for each limb, with two marks for every stretch of it:
// that it is snapped, and how much of a snapped one is still drawn. 0x40 bytes for each limb in the shape it grew in.
// The entries hang in a chain, or stand in a list with a table of keys beside it
constexpr size_t LIMB = 0x140, SHAPE = 0x38, GROWN = 0x40, ENTRY = 0x240;
static uintptr_t Entry(uintptr_t site, const double foot[2]) {
    const uint32_t key = Fn<uint32_t (*)(float, float)>(B->tree_key)((float)foot[0], (float)foot[1]);
    const uintptr_t m = site + B->tree_limbs;
    if (B->limb_table) {
        const uint32_t many = At<uint32_t>(m + 8), size = At<uint32_t>(m + 0x18);
        const uint32_t *keys = At<const uint32_t*>(m), *table = At<const uint32_t*>(m + 0x10);
        if (!many || !size || size & (size - 1) || !keys || !table || many > At<uint64_t>(m + 0x28)) return 0;
        const uint64_t h = key * 0x9E3779B97F4A7C15ull;
        for (uint32_t n = 0, at = (uint32_t)(h >> 32 ^ h); n < size; n++, at++) {
            const uint32_t place = table[at & (size - 1)];
            if (!place || place > many) return 0;
            if (keys[place - 1] == key) return At<uintptr_t>(m + 0x20) + (place - 1) * ENTRY;
        }
        return 0;
    }
    int n = 0;
    for (uintptr_t at = At<uintptr_t>(m + 0x10); at && n < 100000; at = At<uintptr_t>(at), n++) if (At<uint32_t>(at + 0x20) == key) return at + 0x40;
    return 0;
}
static bool Gone(uintptr_t limb, uint64_t stretches) {
    const uint8_t* snapped = At<uint8_t*>(limb + 0x30);
    const float* left = At<float*>(limb + 0xF8);
    if (!snapped || !left || At<uint64_t>(limb + 0x38) < stretches || At<uint64_t>(limb + 0x100) < stretches) return true;
    for (uint64_t k = 0; k < stretches; k++) if (!snapped[k] || left[k] > 0) return false;
    return true;
}
static int ReadLimbs(uintptr_t site, const double foot[2], Limb* out, int most) {
    __try {
        const uintptr_t n = Entry(site, foot);
        if (!n) return -1;
        const uint32_t kind = At<uint32_t>(n + B->limb_kind), form = At<uint32_t>(n + B->limb_kind + 4);
        const uintptr_t of = At<uintptr_t>(site + B->tree_shapes) + kind * 0x18ull;
        if (kind >= At<uint64_t>(site + B->tree_shapes + 8) || form >= At<uint64_t>(of + 8)) return -1;
        const uintptr_t shape = At<uintptr_t>(of) + form * SHAPE, grown = At<uintptr_t>(shape + 8), limbs = At<uintptr_t>(n);
        const float scale = At<float>(n + B->limb_kind + 8);
        const int many = (int)std::min<uint64_t>({ At<uint64_t>(n + 8), At<uint64_t>(shape + 0x10), (uint64_t)most });
        for (int i = 0; i < many; i++) {
            const uint64_t points = At<uint64_t>(limbs + i * LIMB + 8);
            const float* p = At<const float*>(grown + i * GROWN + 0x10);
            if (!points || !p) { out[i] = { 0, 0, false }; continue; }
            out[i] = { p[1] * scale, p[(points - 1) * 4 + 1] * scale, !Gone(limbs + i * LIMB, points) };
        }
        return many;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
bool LimbsOf(uintptr_t site, const double foot[2], std::vector<Limb>* out) {
    out->resize(64);
    const int n = KnowsTrees() ? ReadLimbs(site, foot, out->data(), 64) : -1;
    out->resize(n < 0 ? 0 : n);
    return n >= 0;
}
int DropLimbs(uintptr_t site, const double foot[2], uint64_t which) {
    if (!which || !KnowsTrees()) return 0;
    __try {
        const uintptr_t n = Entry(site, foot);
        if (!n) return 0;
        int dropped = 0;
        for (uint64_t i = 0; i < At<uint64_t>(n + 8) && i < 64; i++) {
            const uintptr_t l = At<uintptr_t>(n) + i * LIMB;
            const uint64_t points = At<uint64_t>(l + 8);
            if (!(which >> i & 1) || Gone(l, points)) continue;
            uint8_t* snapped = At<uint8_t*>(l + 0x30);
            float *left = At<float*>(l + 0xF8), *leaves = At<float*>(l + 0x110);
            for (uint64_t k = 0; k < points; k++) { snapped[k] = 1; left[k] = 0; if (leaves && k < At<uint64_t>(l + 0x118)) leaves[k] = 0; }
            dropped++;
        }
        if (dropped) At<uint32_t>(n + 0x18)++;                     // the picture is made anew when this is another number
        return dropped;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool ClearTree(uintptr_t site, size_t i) {
    if (i >= Trees(site)) return false;
    __try {
        if (Late<uint8_t>(Record(site, i), STANDS)) Fn<void (*)(uintptr_t, uint64_t)>(B->tree_free)(site, i);
        Fn<void (*)(uintptr_t, uint64_t)>(B->tree_gone)(site, i);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
}
