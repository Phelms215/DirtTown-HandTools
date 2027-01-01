#include "load.h"
#include "inside.h"
#include <cmath>

// The physics is Jolt, in doubles. A ghost is a kinematic body (the game's own call makes it one, as for the stump of a tree) with the mark of a sensor
namespace game {
using forks::Frame; using forks::V;
constexpr size_t SPEC = 0x1D70, PARTS = 0x1D80, PART = 0x100;      // of a machine; the same in both versions
constexpr size_t LEVERS = 0xD00, BODIES = 0x20, ROW = 0x1D0, SHAPES = 0x50, SHAPE = 0x80;      // of what the file says
constexpr size_t TURNED = 0x20, MOTION = 0x58, ID = 0x80, KIND = 0x88, MARKS = 0x89;      // of a body
constexpr size_t FORCES = 0x40, HEAVY = 0x58;                      // of its motion
constexpr uint8_t SENSOR = 1, DYNAMIC = 2;
struct Seen { const char* id; Routine part, shape, lever, chain, chain_body; uint32_t chains, chains_in; };      // chains: of the site, where their list is, or where it points to what has it              // the code these were read from
static const Seen SEEN[] = {
    { "8bc760ee0dcf", { 0x1DC303, "48c1e6084903b3801d0000c5fe6f4660" }, { 0x284B25, "48c1e20748035350c684243005000000" },
      { 0x1D3EF3, "488b80701d0000488bb8080d00004885ff7424488b98000d0000" }, { 0xE43B61, "4c69a3780f010020040000488bb3700f0100" }, { 0xE42F51, "4183bd90000000ff" }, 0x10F70, 0 },
    { "d92831bb5c11", { 0x1BBE73, "48c1e6084903b3801d0000c5fe6f4660" }, { 0x29587D, "48c1e00749034650c684247003000000" },
      { 0x1B1483, "488b80701d0000488bb8080d00004885ff7424488b98000d0000" }, { 0xD373F9, "488b8660df00004c69600820040000488b18" }, { 0xD3633D, "83bf90000000ff" }, 0, 0xDF60 } };
static const Seen* seen = nullptr;

bool KnowsLoads() {
    static int known = -1;
    if (known >= 0 || !B) return known == 1;
    known = 0;
    for (const Seen& s : SEEN) if (!strcmp(s.id, B->id)) { seen = &s; known = Matches(ml->game, s.part) && Matches(ml->game, s.shape) && Matches(ml->game, s.lever) && Matches(ml->game, s.chain) && Matches(ml->game, s.chain_body) && Matches(ml->game, B->body_speed) && Matches(ml->game, B->body_hold); }
    if (!known) ml->Log(mod, "forks: this version of the game keeps its machines in another way than expected. They do not hold loads");
    return known == 1;
}
uintptr_t SpecOf(uintptr_t m) {
    if (!m || !KnowsLoads()) return 0;
    __try { return At<uintptr_t>(m + SPEC); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
int Parts(uintptr_t m) {
    if (!m || !KnowsLoads()) return 0;
    __try { const uint64_t n = At<uint64_t>(m + PARTS + 8); return n < 256 ? (int)n : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool HasLevers(uintptr_t m) {
    const uintptr_t s = SpecOf(m);
    if (!s) return true;
    __try { return At<uint64_t>(s + LEVERS + 8) != 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return true; }
}
bool Chained(uintptr_t site, uint32_t body) {
    if (!site || !KnowsLoads()) return false;
    __try {
        const uintptr_t has = seen->chains_in ? At<uintptr_t>(site + seen->chains_in) : site;
        if (!has) return false;
        const uintptr_t list = At<uintptr_t>(has + seen->chains);
        const uint64_t n = At<uint64_t>(has + seen->chains + 8);
        if (!list || n > 1000) return false;
        for (uint64_t i = 0; i < n; i++) for (int e = 0; e < 2; e++) {      // 2: that end is on a body
            const uintptr_t end = list + i * 0x420 + (size_t)e * 0x60;
            if (At<uint8_t>(end) == 2 && At<uint32_t>(end + 0x30) == body) return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
struct Raw { float x[3], y[3], z[3]; double at[3]; uint32_t body; };
static bool ReadPart(uintptr_t m, int i, Raw* r) {
    __try {
        if (i < 0 || (uint64_t)i >= At<uint64_t>(m + PARTS + 8)) return false;
        const uintptr_t p = At<uintptr_t>(m + PARTS) + (size_t)i * PART;
        r->body = At<uint32_t>(p);
        memcpy(r->x, (void*)(p + 0x20), 12); memcpy(r->y, (void*)(p + 0x30), 12); memcpy(r->z, (void*)(p + 0x40), 12); memcpy(r->at, (void*)(p + 0x60), 24);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool Good(const Frame& f) { return std::fabs(Long(f.x) - 1) < .01 && std::fabs(Long(f.y) - 1) < .01 && std::fabs(Long(f.z) - 1) < .01 && std::isfinite(f.at.x + f.at.y + f.at.z); }
bool PartAt(uintptr_t m, int i, Frame* at, uint32_t* body) {
    Raw r;
    if (!m || !KnowsLoads() || !ReadPart(m, i, &r)) return false;
    *at = { { r.x[0], r.x[1], r.x[2] }, { r.y[0], r.y[1], r.y[2] }, { r.z[0], r.z[1], r.z[2] }, { r.at[0], r.at[1], r.at[2] } };
    if (body) *body = r.body;
    return Good(*at);
}
struct RawBox { int part; float at[3], half[3], turn[4]; };
static int ReadShape(uintptr_t m, RawBox* out, int most) {         // how many, or -1
    __try {
        const uintptr_t s = At<uintptr_t>(m + SPEC), rows = At<uintptr_t>(s + BODIES);
        const uint64_t n = At<uint64_t>(s + BODIES + 8);
        if (n > 256) return -1;
        int k = 0;
        for (uint64_t i = 0; i < n; i++) {
            const uintptr_t list = At<uintptr_t>(rows + i * ROW + SHAPES);
            const uint64_t c = At<uint64_t>(rows + i * ROW + SHAPES + 8);
            if (c > 4096) return -1;
            for (uint64_t j = 0; j < c && k < most; j++, k++) {
                const uintptr_t b = list + j * SHAPE;
                out[k].part = (int)i;
                memcpy(out[k].at, (void*)b, 12); memcpy(out[k].half, (void*)(b + 0x10), 12); memcpy(out[k].turn, (void*)(b + 0x30), 16);
            }
        }
        return k;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static Frame Turned(const float q[4]) {
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    return { { 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w) }, { 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w) }, { 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) }, {} };
}
bool Shape(uintptr_t m, std::vector<forks::Box>* out) {
    out->clear();
    if (!m || !KnowsLoads()) return false;
    static std::vector<RawBox> raw(2048);
    const int n = ReadShape(m, raw.data(), (int)raw.size());
    bool all = n > 0;
    for (int i = 0; i < n; i++) {
        const RawBox& r = raw[(size_t)i];
        const float* q = r.turn;
        if (!(r.half[0] > 0 && r.half[1] > 0 && r.half[2] > 0 && r.half[0] < 200 && r.half[1] < 200 && r.half[2] < 200) || !(std::fabs(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] - 1) < .01f) || !std::isfinite(r.at[0] + r.at[1] + r.at[2])) { all = false; continue; }
        const Frame f = Turned(q);
        out->push_back({ r.part, { r.at[0], r.at[1], r.at[2] }, f.x, f.y, f.z, { r.half[0], r.half[1], r.half[2] } });
    }
    return all;
}

// ---- the physics
static uintptr_t Body(uintptr_t site, uint32_t id) {               // guarded by who calls. 0: that body is gone
    const uintptr_t sys = At<uintptr_t>(At<uintptr_t>(site + B->physics + 0x28) + 0x38);
    const uint64_t i = id & 0x7FFFFF, n = At<uint64_t>(sys + 0x10);
    if (i >= n || n > 1000000) return 0;
    const uintptr_t b = At<uintptr_t*>(sys + 0x20)[i];
    return b && !(b & 1) && At<uint32_t>(b + ID) == id ? b : 0;
}
struct RawBody { double at[3]; float turn[4], heavy; uint8_t kind, marks; };
static bool ReadBody(uintptr_t site, uint32_t id, RawBody* r) {
    __try {
        const uintptr_t b = Body(site, id);
        const uintptr_t motion = b ? At<uintptr_t>(b + MOTION) : 0;
        if (!motion) return false;
        memcpy(r->at, (void*)b, sizeof r->at); memcpy(r->turn, (void*)(b + TURNED), sizeof r->turn);
        r->heavy = At<float>(motion + HEAVY); r->kind = At<uint8_t>(b + KIND); r->marks = At<uint8_t>(b + MARKS);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool BodyAt(uintptr_t site, uint32_t id, BodyNow* out) {
    RawBody r;
    if (!site || !KnowsLoads() || !ReadBody(site, id, &r)) return false;
    const float* q = r.turn;
    if (std::fabs(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] - 1) > .01f || r.kind > DYNAMIC) return false;
    out->at = Turned(q);
    out->at.at = { r.at[0], r.at[1], r.at[2] };
    out->kg = r.heavy > 1e-9f ? 1 / r.heavy : 0;
    out->free = r.kind == DYNAMIC && r.heavy > 1e-9f;
    out->ghost = (r.marks & SENSOR) != 0;
    return Good(out->at);
}
bool Ghost(uintptr_t site, uint32_t id, bool on) {
    if (!site || !KnowsLoads()) return false;
    __try {
        const uintptr_t b = Body(site, id);
        const uintptr_t motion = b ? At<uintptr_t>(b + MOTION) : 0;
        if (!motion) return false;
        alignas(16) const float still[4]{};
        if (on) {
            Fn<void (*)(uintptr_t, uint32_t, const float*, const float*)>(B->body_speed)(site + B->physics, id, still, still);
            Fn<void (*)(uintptr_t, uint32_t, bool)>(B->body_hold)(site + B->physics, id, true);
            InterlockedOr8((volatile char*)(b + MARKS), (char)SENSOR);
            return At<uint8_t>(b + KIND) != DYNAMIC;
        }
        InterlockedAnd8((volatile char*)(b + MARKS), (char)~SENSOR);
        memset((void*)(motion + FORCES), 0, 6 * sizeof(float));    // what the game pushed it with in the meantime would all come at once
        Fn<void (*)(uintptr_t, uint32_t, bool)>(B->body_hold)(site + B->physics, id, false);
        Fn<void (*)(uintptr_t, uint32_t, const float*, const float*)>(B->body_speed)(site + B->physics, id, still, still);
        return At<uint8_t>(b + KIND) == DYNAMIC;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool Speed(uintptr_t site, uint32_t id, const float v[4], const float w[4]) {
    __try {
        const uintptr_t b = Body(site, id);
        if (!b || At<uint8_t>(b + KIND) == DYNAMIC) return false;
        Fn<void (*)(uintptr_t, uint32_t, const float*, const float*)>(B->body_speed)(site + B->physics, id, v, w);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Glide(uintptr_t site, uint32_t id, const Frame& to, double dt) {
    BodyNow is;
    if (!BodyAt(site, id, &is) || !Good(to) || !(dt > 0)) return false;
    const V d = (to.at - is.at.at) * (1 / dt), w = forks::Spin(is.at, to) * (1 / dt);
    alignas(16) const float v4[4] = { (float)d.x, (float)d.y, (float)d.z, 0 }, w4[4] = { (float)w.x, (float)w.y, (float)w.z, 0 };
    return Speed(site, id, v4, w4);
}
}
