#include "place.h"
#include <algorithm>
#include <cmath>

namespace place {
using namespace forks;
constexpr int SAME = 3, SHORT = 12, SECOND = 20;                   // ticks: one press seen from both sides; a tap is shorter than this; and how soon the second one comes
constexpr double REACH = 2.4, NEAR = .35, STEP = .04, PI = 3.14159265358979;

Say Press::Tick(Way way, bool pressed, bool held) {
    ticks++;
    switch (phase) {
    case NONE:
        if (pressed || owed) { phase = MAYBE; ticks = 0; seen = held; }
        return Say::NOTHING;
    case MAYBE: {
        seen |= held;                                              // the game may hear of a key a tick or two before we do
        const bool over = !held && (seen || ticks > SAME), again = pressed && ticks > SAME;
        if (way == Way::HOLD ? held && ticks >= SHORT : again) { phase = SHOWS; owed = false; ticks = 0; return Say::NOTHING; }
        if (way == Way::HOLD ? over : ticks > SECOND) { const bool drop = owed; Forget(); return drop ? Say::DROP : Say::NOTHING; }
        return Say::NOTHING;
    }
    default:
        if (pressed && ticks > SAME) ends = true;                  // put down when that tap is over: the game would pick it up again with the same press
        if (!held && (way == Way::HOLD || ends)) { Forget(); return Say::PLACE; }
        return Say::NOTHING;
    }
}
bool Press::Forget() { const bool had = owed; phase = NONE; owed = seen = ends = false; ticks = 0; return had; }

static Frame Level(double yaw, V up = { 0, 1, 0 }) {               // ahead is as near to that as it can be when it stands that way up
    const V ahead{ std::sin(yaw), 0, std::cos(yaw) };
    Frame f;
    f.y = Unit(up);
    f.x = Unit(Cross(f.y, ahead));
    f.z = Cross(f.x, f.y);
    return f;
}
enum Up { LEFT, TOP, FRONT };                                      // which of its sides is up
static Up Lies(const Size& s) {                                    // something thin does not stand on its edge: it is laid flat
    const double thin = std::min(s.x, s.z);
    return thin >= .05 || s.y <= 2 * thin ? TOP : s.x <= s.z ? LEFT : FRONT;
}
// The first thing one sees from above, and how far off it is. What one sees from the side is a wall: it goes before that
static double Look(const Sight& w, const V& ahead, const High& high, const Solid& solid, double* top) {
    const double c = std::cos(w.pitch), down = std::sin(w.pitch), far_ = w.body + REACH;
    const auto at = [&](double t) { return w.eye + ahead * (t * c) + V{ 0, t * down, 0 }; };
    bool out = false;                                              // the eye may be in something itself
    *top = w.eye.y;
    for (double t = .1; t * c < far_ && t < 8; t += STEP) {
        const V p = at(t);
        const double y = high(p.x, p.z, p.y + STEP);
        if (std::isfinite(y) && p.y <= y) {
            *top = y;
            return std::clamp(down < -1e-3 ? (y - w.eye.y) / down : t, t - STEP, t) * c;
        }
        const bool in = solid(p);
        if (in && out) {
            double a = t - STEP, b = t;
            for (int i = 0; i < 6; i++) { const double m = (a + b) / 2; (solid(at(m)) ? b : a) = m; }
            *top = at(a).y;
            return -a * c;
        }
        out |= !in;
    }
    return far_;
}

Spot Find(const Sight& w, double turn, const Size& size, const High& high, const Solid& solid) {
    Spot s;
    const V ahead{ std::sin(w.yaw), 0, std::cos(w.yaw) };
    const Up up = Lies(size);
    const Size h = up == LEFT ? Size{ size.y, size.x, size.z } : up == FRONT ? Size{ size.x, size.z, size.y } : size;      // left, up, forward as it lies there
    // what is long lies across, so it does not end in the player, and is no nearer than it has room
    const double own = w.yaw + turn + (h.z > .5 && h.z > h.x ? PI / 2 : 0);
    const double toward = std::fabs(std::sin(own - w.yaw)) * h.x + std::fabs(std::cos(own - w.yaw)) * h.z;
    double top, away = Look(w, ahead, high, solid, &top);
    if (away < 0) away = -away - toward - .02;
    away = std::max(away, w.body + NEAR + toward);
    const V at = w.eye + ahead * away;
    const double from = std::min(top + .35, w.eye.y + .1);         // over what one looks at, and not over one's head

    const Frame flat = Level(own);
    double y[9], most = -1e9, mid = 0, gx = 0, gz = 0;
    for (int i = 0; i < 9; i++) {
        const int a = i % 3 - 1, b = i / 3 - 1;
        const V p = at + flat.x * (a * h.x * .95) + flat.z * (b * h.z * .95);
        y[i] = high(p.x, p.z, from);
        if (!std::isfinite(y[i])) { s.why = "There is nothing under it"; return s; }
        most = std::max(most, y[i]); mid += y[i] / 9; gx += a * y[i] / 6; gz += b * y[i] / 6;
    }
    double off = 0;                                                // how far the ground is from even
    for (int i = 0; i < 9; i++) off = std::max(off, std::fabs(y[i] - mid - (i % 3 - 1) * gx - (i / 3 - 1) * gz));
    const double sx = gx / (h.x * .95), sz = gz / (h.z * .95);     // how steep, each way
    const bool even = off < .04 && std::hypot(sx, sz) < .45;       // 24 degrees
    Frame f = even ? Level(own, V{ 0, 1, 0 } - flat.x * sx - flat.z * sz) : flat;
    f.at = { at.x, even ? mid : most, at.z };
    f.at = f.at + f.y * (h.y + .01 + (even ? off : 0));
    const Frame g = f;
    if (up == LEFT) { f.x = g.y; f.y = g.x * -1; }
    if (up == FRONT) { f.z = g.y; f.y = g.z * -1; }
    s.at = f; s.there = true;
    if (f.at.y - h.y < w.feet - 1.2) s.why = "That is too far down";
    return s;
}

void Turned(const Frame& f, float q[4]) {
    const double m[3][3] = { { f.x.x, f.y.x, f.z.x }, { f.x.y, f.y.y, f.z.y }, { f.x.z, f.y.z, f.z.z } }, t = m[0][0] + m[1][1] + m[2][2];
    double v[4];
    if (t > 0) { const double s = std::sqrt(t + 1) * 2; v[3] = s / 4; v[0] = (m[2][1] - m[1][2]) / s; v[1] = (m[0][2] - m[2][0]) / s; v[2] = (m[1][0] - m[0][1]) / s; }
    else {
        const int i = m[0][0] > m[1][1] ? (m[0][0] > m[2][2] ? 0 : 2) : (m[1][1] > m[2][2] ? 1 : 2), j = (i + 1) % 3, k = (i + 2) % 3;
        const double s = std::sqrt(std::max(1e-12, 1 + m[i][i] - m[j][j] - m[k][k])) * 2;
        v[i] = s / 4; v[j] = (m[j][i] + m[i][j]) / s; v[k] = (m[k][i] + m[i][k]) / s; v[3] = (m[k][j] - m[j][k]) / s;
    }
    for (int i = 0; i < 4; i++) q[i] = (float)v[i];
}
}
