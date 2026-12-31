// The chainsaw: finding the trunk, where it may be cut, what it clears, and that its engine stays a sound
#include "../src/hand/saw.h"
#include "check.h"
#include <cmath>
#include <cstdlib>
using namespace hand;
static bool Near(double a, double b, double by = 1e-3) { return std::fabs(a - b) < by; }
int main() {
    // a log along x from 0 to 8 m, its middle .2 m off the ground, .22 m thick at the butt and .10 at the top, in two stretches
    const std::vector<Stretch> log{ { { 0, .2, 0 }, { 4, .2, 0 }, .22f, .16f, 1, 5 }, { { 4, .2, 0 }, { 8, .2, 0 }, .16f, .10f, 5, 9 } };
    double a[3] = { 2, 1, -1 }, b[3] = { 2, 1, 1 };
    Touch t = Nearest(log, a, b);
    CHECK(Near(t.at[0], 2)); CHECK(Near(t.up, 3)); CHECK(Near(t.radius, .19)); CHECK(Near(t.away, .8 - .19)); CHECK(Near(t.along[0], 1));
    double c[3] = { 6, .2, -1 }, d[3] = { 6, .2, 1 };
    t = Nearest(log, c, d);
    CHECK(Near(t.up, 7)); CHECK(t.away < 0); CHECK(Near(t.radius, .13));
    double e[3] = { 11, .2, 0 }, f[3] = { 12, .2, 0 };                                  // past its end
    t = Nearest(log, e, f);
    CHECK(Near(t.up, 9)); CHECK(Near(t.away, 3 - .10));
    double g[3] = { 3, 1.2, 0 }, h[3] = { 5, 1.2, 0 };                                  // the bar runs the same way as the log
    t = Nearest(log, g, h);
    CHECK(Near(t.away, 1 - .175, .02)); CHECK(t.up >= 4 && t.up <= 6);
    CHECK(Near(Nearest(log, a, a).up, 3));                                              // a bar of no length
    CHECK(Nearest({}, a, b).away > 1e6);

    CHECK(CanCut(0, 8, 4)); CHECK(!CanCut(0, 8, .2f)); CHECK(!CanCut(0, 8, 7.8f)); CHECK(CanCut(0, .7f, .35f)); CHECK(!CanCut(0, .5f, .25f));
    CHECK(CutSeconds(.1) < CutSeconds(.4)); CHECK(CutSeconds(.44) > 2 && CutSeconds(.44) < 6); CHECK(CutSeconds(-1) > 0 && CutSeconds(99) < 20);
    CHECK(Clears(SAPLINGS, 1)); CHECK(!Clears(SAPLINGS, 2)); CHECK(Clears(UNDERGROWTH, .3)); CHECK(!Clears(UNDERGROWTH, 1.2)); CHECK(!Clears(SAPLINGS, -2));
    for (const int grass : { 0, 1, 2, 4, 6, 7 }) CHECK(!Clears(grass, .3));

    CHECK(TipSpeed(0, 14) > .03 && TipSpeed(0, 14) < .1); CHECK(TipSpeed(.3, 14) > TipSpeed(.1, 14)); CHECK(TipSpeed(.3, 5) > TipSpeed(.3, 20)); CHECK(TipSpeed(-3, 0) > 0 && TipSpeed(9, 0) < 6);
    for (const double height : { 5., 12., 18. }) {                                      // a slow start, but nobody waits long for it
        double at = 0, time = 0;
        for (; at < LET_GO && time < 60; time += 1 / 60.) at += TipSpeed(at, height) / 60;
        CHECK(time > 1.2 && time < 6);
    }
    CHECK(LimbPlace(4, 5, 12) < LimbPlace(4, 9, 12)); CHECK(LimbPlace(4, 40, 12) <= 11.2f && LimbPlace(-3, -2, 12) >= .6f); CHECK(LimbPlace(4, 5, 0) == .6f);

    Engine s;
    std::vector<int16_t> v(Engine::RATE);
    const auto second = [&](double* loud, double* push) {
        s.Make(v.data(), (int)v.size(), .8f);
        double q = 0, m = 0; int most = 0;
        for (const int16_t x : v) { q += (double)x * x; m += x; most = std::max(most, std::abs((int)x)); }
        *loud = std::sqrt(q / (double)v.size()); *push = std::fabs(m / (double)v.size());
        return most;
    };
    double loud, push;
    CHECK(s.Silent()); CHECK(second(&loud, &push) == 0);
    s.Run(true); second(&loud, &push); CHECK(loud > 100); CHECK(s.Rpm() < 1000);        // only pulled so far
    second(&loud, &push); second(&loud, &push);
    const double idle = loud;
    CHECK(Near(s.Rpm(), 2700, 60)); CHECK(idle > 500); CHECK(push < 200);
    s.Give(1, 0); second(&loud, &push);
    CHECK(second(&loud, &push) < 30000); CHECK(s.Rpm() > 10000); CHECK(loud > idle); CHECK(push < 200);
    const float free = s.Rpm();
    s.Give(1, 1); second(&loud, &push); second(&loud, &push); CHECK(s.Rpm() < free - 1500); CHECK(loud > 1000);
    s.Give(9, -4); second(&loud, &push); CHECK(s.Rpm() < 11000);
    s.Run(false); second(&loud, &push); second(&loud, &push); second(&loud, &push); CHECK(s.Silent()); CHECK(loud < 1);
    return Done();
}
