// Forks that are made up: which shapes are some, when a load opens and sits, how it lies on them and how it is set down
#include "../src/hand/forks.h"
#include "check.h"
#include <limits>
using namespace forks;
static Box B(double x, double y, double z, double hx, double hy, double hz, int part = 0) { Box b; b.part = part; b.at = { x, y, z }; b.half = { hx, hy, hz }; return b; }
static Frame Yaw(double a, V at = {}) { Frame f; f.x = { std::cos(a), 0, -std::sin(a) }; f.z = { std::sin(a), 0, std::cos(a) }; f.at = at; return f; }
static Frame Nose(double a, Frame f) { Frame g; g.y = { 0, std::cos(a), -std::sin(a) }; g.z = { 0, std::sin(a), std::cos(a) }; return Mul(f, g); }
static bool Square(const Frame& f) { return std::fabs(Dot(f.x, f.y)) + std::fabs(Dot(f.y, f.z)) + std::fabs(Dot(f.z, f.x)) < 1e-6 && Long(Cross(f.x, f.y) - f.z) < 1e-6; }
static std::vector<Box> Forks() { return { B(0, .5, -.05, .6, .05, .04), B(.4, .45, 0, .06, .45, .03), B(-.4, .45, 0, .06, .45, .03), B(.4, .03, .5, .06, .025, .5), B(-.4, .03, .5, .06, .025, .5), B(.4, .02, 1.1, .05, .01, .12), B(-.4, .02, 1.1, .05, .01, .12) }; }
int main() {
    Tines t, no;
    CHECK(FindTines(Forks(), &t) && std::fabs(t.length - 1.22) < .02 && t.ahead.z > .999 && t.up.y > .999 && t.heel[0].x > 0 && t.heel[1].x < 0 && t.tip[0].z > 1.2 && std::fabs(t.heel[0].y - .055) < .01);
    {   // the same on an excavator: they hang down in the model, each is a part of its own, and made of three pieces
        std::vector<Box> v{ B(0, 1.34, 0, .6, .04, .2) };
        for (const int s : { 1, -1 }) { const int p = s > 0 ? 2 : 1; v.push_back(B(.35 * s, 1.2, .06, .06, .03, .28, p)); v.push_back(B(.35 * s, .9, .33, .06, .3, .02, p)); v.push_back(B(.35 * s, .45, .33, .06, .18, .02, p)); v.push_back(B(.35 * s, .15, .33, .06, .14, .018, p)); }
        CHECK(FindTines(v, &t) && t.ahead.y < -.999 && t.up.z < -.999 && t.length > 1.1 && t.part[0] == 2 && t.part[1] == 1);
    }
    CHECK(!FindTines({ B(0, .5, 0, 1, .02, .4), B(1, .5, 0, .02, .5, .4), B(-1, .5, 0, .02, .5, .4) }, &no));      // a bucket
    CHECK(!FindTines({ B(.4, .03, .5, .06, .03, .6), B(-.4, .03, .5, .06, .03, .6), B(0, .5, .5, .5, .4, .6) }, &no));      // a pack on two skids
    { auto v = Forks(); v.push_back(B(0, 1.6, .5, .05, .08, .6)); CHECK(!FindTines(v, &no)); }      // for a hook: a beam over the free end
    CHECK(!FindTines({}, &no));

    FindTines(Forks(), &t);
    for (const double yaw : { 0., 1.1, -2.5 }) for (const double turned : { 0., 1.5708, 3.1416, .2 }) {
        Load l{ { -.5, 0, -.6 }, { .5, 1, .6 }, Yaw(yaw + turned, { 20, 3, -7 }) };
        const auto at = [&](double gap, double side, double up, double nose = 0) { Frame f = Yaw(yaw); const V mid = l.at.Out({ 0, 0, 0 }); f.at = mid - f.z * (1.22 + (std::fabs(std::sin(turned)) > .7 ? .5 : .6) + gap) + f.x * side + V{ 0, up, 0 }; f = Nose(nose, f); return Now(t, f, f); };
        CHECK(!Before(at(2, 0, 0), l).before); CHECK(Before(at(.4, 0, 0), l).before && !Before(at(.4, 0, 0), l).under);
        CHECK(Before(at(-.3, .1, 0), l).before && !Before(at(-.3, .1, 0), l).under); CHECK(Before(at(-.9, .1, 0), l).under);
        CHECK(!Before(at(.3, .5, 0), l).before && Before(at(.3, .5, 0), l).wrong); CHECK(Before(at(.3, 0, .6), l).wrong && !Before(at(.3, 0, .6), l).before); CHECK(Before(at(.3, 0, -.5), l).wrong);
        CHECK(!Before(at(.3, 0, 3), l).before && !Before(at(.3, 0, 3), l).wrong);
        CHECK(Clear(at(.3, 0, 0), l, .1) && !Clear(at(-.3, 0, 0), l, .1) && !Clear(at(.05, 0, 0), l, .1));
        const Held h = at(-.9, .1, 0, .1);
        Load on = l; on.at = On(h, l);
        CHECK(Square(on.at)); CHECK(Long(on.at.y - h.up) < 1e-6);
        const V heel = (h.heel[0] + h.heel[1]) * .5, c = on.at.Out({ 0, 0, 0 });      // the middle of its foot: over the tines, half its depth ahead of the heel
        const double deep = std::fabs(std::sin(turned)) > .7 ? .5 : .6;
        CHECK(std::fabs(Dot(c - heel, h.side)) < 1e-6 && std::fabs(Dot(c - heel, h.ahead) - deep - .03) < 1e-6 && std::fabs(Dot(c - heel, h.up) - .004) < 1e-6);
        CHECK(Dot(on.at.z, l.at.z) > .9);                          // not turned round on the way
        const Frame r = Rel(Yaw(1), on.at); CHECK(Long(Mul(Yaw(1), r).at - on.at.at) < 1e-9); CHECK(Square(Mix(l.at, on.at, .4)));
    }
    { const V w = Spin(Yaw(.3), Yaw(1.1)); CHECK(std::fabs(w.y - .8) < 1e-9 && std::fabs(w.x) + std::fabs(w.z) < 1e-9); CHECK(Long(Spin(Yaw(.3), Yaw(.3))) < 1e-9); CHECK(std::fabs(Long(Spin(Yaw(0), Yaw(3.14159265358979))) - 3.14159265) < 1e-5); }
    // ---- down: flat, on a slope, over an edge, over nothing
    Load l{ { -.5, .1, -.6 }, { .5, 1, .6 }, Nose(.2, Yaw(.7, { 5, 4, 5 })) };
    Down d = Under(l, [](double, double, double) { return 3.5; });
    CHECK(d.there && Square(d.at) && d.at.y.y > .9999 && std::fabs(d.at.Out({ 0, .1, 0 }).y - 3.506) < .001 && d.drop > .4 && d.drop < .8);
    CHECK(std::fabs(std::atan2(d.at.z.x, d.at.z.z) - .7) < .01);
    const auto slope = [](double x, double z, double) { return 3 + .1 * x - .05 * z; };
    d = Under(l, slope); CHECK(d.there && Square(d.at));
    for (const V own : { V{ .5, .1, .6 }, V{ -.5, .1, .6 }, V{ .5, .1, -.6 }, V{ -.5, .1, -.6 } }) { const V w = d.at.Out(own); CHECK(std::fabs(w.y - slope(w.x, w.z, 0)) < .02); }
    d = Under(l, [](double x, double, double) { return x > 5 ? 3.5 : 2.; }); CHECK(d.there && d.at.y.y > .9999 && std::fabs(d.at.Out({ 0, .1, 0 }).y - 3.506) < .001);
    CHECK(!Under(l, [](double, double, double) { return std::numeric_limits<double>::quiet_NaN(); }).there);
    { const Box b = B(1, 1, 0, .5, .1, 2); CHECK(std::fabs(TopOf(Yaw(0), b, 1.3, 1) - 1.1) < 1e-9 && std::isnan(TopOf(Yaw(0), b, 1.6, 1)) && std::fabs(TopOf(Nose(.1, Yaw(0)), b, 1, 0) - (1 * std::cos(.1) + .1 / std::cos(.1) - std::sin(.1) * std::tan(.1) * 1 * -1)) < .03); }
    {   // one box in another, beside it, and turned so that only its corner comes near
        const Load at{ { -.5, 0, -.5 }, { .5, 1, .5 }, Yaw(.4, { 9, 2, 9 }) };
        const Box b = B(0, 0, 0, .1, .1, .1);
        CHECK(Overlap(at, 0, Yaw(1, at.at.Out({ .55, .5, 0 })), b) && !Overlap(at, 0, Yaw(1, at.at.Out({ .7, .5, 0 })), b) && Overlap(at, .1, Yaw(1, at.at.Out({ .7, .5, 0 })), b));
        CHECK(!Overlap(at, 0, Yaw(.4, at.at.Out({ 0, -.11, 0 })), b) && Overlap(at, 0, Yaw(.4, at.at.Out({ 0, -.09, 0 })), b) && !Overlap(at, -.05, Yaw(.4, at.at.Out({ 0, -.09, 0 })), b));
        CHECK(!Overlap(at, 0, Yaw(.4 + .785398, at.at.Out({ .62, .5, .62 })), B(0, 0, 0, .2, .2, .05)) && Overlap(at, 0, Yaw(2, at.at.at), B(0, 0, 0, 5, 5, 5)));
    }
    return Done();
}
