#include "check.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace hand {
static bool Fine(const float* v, int n) {
    for (int i = 0; i < n; i++) if (!std::isfinite(v[i])) return false;
    return true;
}
bool SameSize(const HandHalf& a, const HandHalf& b) {
    constexpr float NEAR_TO = .0015f;
    return std::fabs(a.x - b.x) < NEAR_TO && std::fabs(a.y - b.y) < NEAR_TO && std::fabs(a.z - b.z) < NEAR_TO;
}
std::string Wrong(const HandTool* t, const std::vector<Known>& known) {
    if (!t || !t->id || !*t->id) return "a tool needs an id";
    const std::string id = t->id;
    if (id.size() > 47) return id + ": its id is too long";
    if (!t->word || strlen(t->word) != 4) return id + ": its word must have four letters";
    if (!t->model && !t->draw) return id + ": it has neither a model nor a draw of its own";
    const float h[3] = { t->half.x, t->half.y, t->half.z };
    if (!Fine(h, 3) || h[0] < .02f || h[1] < .02f || h[2] < .02f || h[0] > 3 || h[1] > 3 || h[2] > 3) return id + ": that size cannot be";
    if (!(t->kg > 0 && t->kg < 500)) return id + ": that weight cannot be";
    const float* q = t->grip.turn;
    if (!Fine(q, 4) || !Fine(t->grip.hand[0], 8) || !Fine(t->grip.palm[0], 8)) return id + ": its grip is not made of numbers";
    if (std::fabs(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] - 1) > .01f) return id + ": its grip's turn is no quaternion of length 1";
    for (const Known& k : known) {
        if (k.id == id) return id + ": there is one with that id";
        if (SameSize(k.half, t->half)) return id + ": it has the size of " + k.id + ", so the two could not be told apart";
    }
    return "";
}
std::string Wrong(const HandLoad* l, Load* out) {
    *out = {};
    if (!l) return "";
    if (!memchr(l->material, 0, sizeof l->material)) return "the material's name does not end";
    if (!*l->material || l->m3 == 0) return "";
    const int kind = KindNamed(l->material);
    if (kind < 0) return std::string("a wheelbarrow does not take ") + l->material;
    if (!(l->m3 > 0 && l->m3 <= HOLDS + 1e-9)) return "that much does not go into a wheelbarrow";
    if (!(l->age >= 0) || !std::isfinite(l->age)) return "that age cannot be";
    if (l->set && kind != WET_CONCRETE) return "only concrete sets";
    *out = { kind, l->m3 > HOLDS ? HOLDS : l->m3, l->age, l->set != 0 };
    return "";
}
void Fill(const Load& l, HandLoad* out) {
    *out = {};
    if (l.kind < 0 || l.m3 <= 0) return;
    snprintf(out->material, sizeof out->material, "%s", KINDS[l.kind].name);
    out->m3 = l.m3; out->age = l.age; out->set = l.set;
}
}
