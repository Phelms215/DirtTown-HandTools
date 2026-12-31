#include "saw.h"
#include <algorithm>
#include <cmath>

namespace hand {
static double Dot(const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// The shortest way between two straight lines that end
static double Between(const double* p, const double* q, const double* a, const double* b, double* s, double* t) {
    double d1[3], d2[3], r[3], gap[3];
    for (int i = 0; i < 3; i++) { d1[i] = q[i] - p[i]; d2[i] = b[i] - a[i]; r[i] = p[i] - a[i]; }
    const double A = Dot(d1, d1), E = Dot(d2, d2), F = Dot(d2, r), C = Dot(d1, r), M = Dot(d1, d2), N = A * E - M * M;
    *s = N > 1e-9 ? std::clamp((M * F - C * E) / N, 0., 1.) : 0;
    *t = E > 1e-12 ? (M * *s + F) / E : 0;
    if (*t < 0 || *t > 1) { *t = std::clamp(*t, 0., 1.); *s = A > 1e-12 ? std::clamp((M * *t - C) / A, 0., 1.) : 0; }
    for (int i = 0; i < 3; i++) gap[i] = r[i] + d1[i] * *s - d2[i] * *t;
    return std::sqrt(Dot(gap, gap));
}
Touch Nearest(const std::vector<Stretch>& trunk, const double from[3], const double to[3]) {
    Touch best;
    for (const Stretch& p : trunk) {
        double s, t;
        const double d = Between(from, to, p.a, p.b, &s, &t);
        const float r = (float)(p.ra + (p.rb - p.ra) * t);
        if (d - r >= best.away) continue;
        best.away = d - r; best.radius = r; best.up = (float)(p.low + (p.high - p.low) * t);
        double l = 0;
        for (int i = 0; i < 3; i++) { best.at[i] = p.a[i] + (p.b[i] - p.a[i]) * t; best.along[i] = p.b[i] - p.a[i]; l += best.along[i] * best.along[i]; }
        l = std::max(1e-9, std::sqrt(l));
        for (double& v : best.along) v /= l;
    }
    return best;
}
bool CanCut(float low, float high, float up) { return up - low >= SHORTEST && high - up >= SHORTEST; }
double TipSpeed(double angle, double height) { return std::sqrt(.0036 + 3 * 9.81 / std::max(height, 2.) * (1 - std::cos(std::clamp(angle, 0., 1.5)))); }
float LimbPlace(float base, float tip, float whole) {              // they all begin low down on the trunk, so where the leaves are counts
    return std::clamp(base + .8f * (tip - base), .6f, std::max(.6f, whole - .8f));
}
double CutSeconds(double thick) { return .7 + 7.5 * std::clamp(thick, 0., 2.); }
bool Clears(int grows, double above) { return above > -.6 && ((grows == SAPLINGS && above < 1.7) || (grows == UNDERGROWTH && above < .9)); }

// ---- the engine: a thump of the exhaust each time it fires, the chain's hiss over it, and the rasp of wood
constexpr float IDLE = 2700, FULL = 10800, LOADED = 8200;
float Engine::Noise() {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (float)(seed >> 8) / 8388608.f - 1;
}
void Engine::Run(bool to) { if (to && !on) since = 0; on = to; }
void Engine::Give(float r, float l) { rev = std::clamp(r, 0.f, 1.f); load = std::clamp(l, 0.f, 1.f); }
void Engine::Make(int16_t* out, int n, float volume) {
    constexpr float DT = 1.f / RATE, TURN = 6.2831853f;
    for (int i = 0; i < n; i++) {
        since += DT;
        const bool runs = on && since >= CATCHES;
        const float pull = on && !runs ? std::fmod(since, .55f) : 1;      // twice, then it catches
        const bool pulled = pull < .30f && since < 1.1f;
        const float want = runs ? IDLE + rev * ((FULL - IDLE) * (1 - load) + (LOADED - IDLE) * load) : pulled ? 900.f : 0;
        rpm += (want - rpm) * DT / (want > rpm ? .11f : runs ? .22f : .16f);
        const float heard = runs ? .75f + .25f * rev : pulled ? .45f : 0;
        loud += (heard - loud) * DT / .03f;

        phase += rpm / 60 * DT;
        fired += DT;
        if (phase >= 1) { phase -= std::floor(phase); fired = 0; beat = 1 + Noise() * (.22f - .14f * rev); }      // it idles unevenly
        const float t = (float)fired, hiss = Noise();
        const float thump = beat * (std::exp(-t * 230) * std::sin(TURN * 190 * t) + .55f * std::exp(-t * 480) * std::sin(TURN * 520 * t) + .30f * std::exp(-t * 900) * hiss);
        body += (thump - body) * .42f;
        chain += (hiss - chain) * .55f;
        const float whir = (hiss - chain) * (.02f + .10f * rev), rasp = chain * load * .22f * (.6f + .4f * std::sin(TURN * phase));
        float v = body * 1.25f + whir + rasp;
        v = std::tanh(v * 1.3f) * loud * std::clamp(volume, 0.f, 1.f);
        dc += (v - dc) * .004f; v -= dc;                           // no push to one side
        was += (v - was) * .85f;
        out[i] = (int16_t)std::lround(std::clamp(was, -1.f, 1.f) * 30000);
    }
}
}
