// What a wheelbarrow holds, when concrete sets in it, and what stops it
#include "../src/hand/barrow.h"
#include "check.h"
#include <cmath>
#include <cstdlib>
using namespace hand;
static double Flat(double, double) { return 10; }
static double Step(double, double z) { return z > 5 ? 10.4 : 10; }
static double Slope(double, double z) { return 10 + z * .5; }      // 27 degrees
static double Edge(double, double z) { return z > 5 ? NAN : 10; }
static bool Hits(const Place& p, const std::vector<Rect>& things) {
    for (const Rect& r : things) if (Depth(Covers(p), r) > 1e-5) return true;
    return false;
}

int main() {
    const int dirt = KindNamed("dirt"), sand = KindNamed("sand");
    {   // the tray
        Load l; CHECK(Says(l) == "Empty" && std::fabs(Pour(l, dirt, .06) - .06) < 1e-9 && Says(l) == "Dirt, 50% full");
        CHECK(Pour(l, sand, .02) == 0 && Pour(l, -1, .02) == 0 && Pour(l, dirt, NAN) == 0 && Pour(l, dirt, -1) == 0);
        CHECK(std::fabs(Pour(l, dirt, 1) - .06) < 1e-9 && Pour(l, dirt, .01) == 0 && std::fabs(l.m3 - HOLDS) < 1e-9);
        CHECK(Age(l, 1e6, 600) == Turn::none);
    }
    {   // concrete
        Load l; Pour(l, WET_CONCRETE, .06); int stiff = 0, set = 0; double at = 0;
        for (int i = 0; i < 60 * 700; i++) {
            const Turn t = Age(l, 1 / 60., 600);
            if (t == Turn::stiff) { stiff++; at = i / 60.; }
            if (t == Turn::set) set++;
        }
        CHECK(stiff == 1 && set == 1 && std::fabs(at - 450) < 1 && l.set && Says(l) == "The concrete in it has set hard");
        CHECK(Pour(l, WET_CONCRETE, .01) == 0);
        Load m;
        Pour(m, WET_CONCRETE, .06);
        Age(m, 400, 600);
        Pour(m, WET_CONCRETE, .06);
        CHECK(std::fabs(m.age - 200) < 1e-6);      // half of it is fresh
        Empty(l); CHECK(Pour(l, dirt, .01) > 0 && !l.set && l.age == 0);
    }
    {   // rectangles
        const Rect a{ 0, 0, 0, 1, 2 };
        CHECK(std::fabs(Depth(a, { 2.5, 0, 0, 1, 1 }) + .5) < 1e-9 && std::fabs(Depth(a, { 1.5, 0, 0, 1, 1 }) - .5) < 1e-9);
        CHECK(Depth(a, { 0, 3.3, .785398, 1, 1 }) > 0 && Depth(a, { 0, 3.5, .785398, 1, 1 }) < 0);
    }
    {   // a wall ahead
        Around w; w.ground = Flat; w.things = { { 0, 3, 0, 2, .1 } }; Place p; CHECK(!Roll(p, { 0, 6, 0 }, w));
        CHECK(p.z > 2.55 && p.z < 2.7 && !Hits(p, w.things) && Slips(p, { 0, 6, 0 }) && !Slips(p, { 0, p.z + .3, 0 }));
        const double z = p.z; CHECK(Roll(p, { 0, z - 1, 0 }, w) && std::fabs(p.z - z + 1) < 1e-9);      // and back out
        CHECK(Roll(p, { 4, 1, 1.5707963 }, w));                    // and past it
        Place q; CHECK(!Roll(q, { 0, 50, 0 }, w) && q.z < 3);      // not even in one leap of 50 m
        Place s{ 0, 1, 1.2 };
        w.things = { { 1.0, 1.9, 0, .05, .05 } };
        CHECK(!Roll(s, { 0, 1, -.6 }, w) || !Hits(s, w.things));      // a post in the swing of its wheel
    }
    {   // inside something already: pulled out every way, never kept
        for (int i = 0; i < 16; i++) {
            Around w;
            w.ground = Flat;
            w.things = { { 0, 0, .3, 3, 3 } };
            Place p{ .2, .1, 0 };
            const double a = i * .3926991;
            CHECK(Roll(p, { 6 * std::sin(a), 6 * std::cos(a), a }, w));
        }
        Around w;
        w.ground = Flat;
        w.things = { { 0, .5, 0, 2, .3 } };
        Place p{ 0, 0, 0 };
        CHECK(Depth(Covers(p), w.things[0]) < .05 || Roll(p, { 0, -2, 0 }, w));
        CHECK(Roll(p, { 0, -2, 0 }, w) && std::fabs(p.z + 2) < 1e-9);
    }
    {   // creeping: a thousand small pushes get no further than one
        Around w;
        w.ground = Flat;
        w.things = { { 0, 3, 0, 2, 1 } };
        Place p;
        for (int i = 0; i < 2000; i++) Roll(p, { 0, p.z + .02, 0 }, w);
        CHECK(!Hits(p, w.things));
    }
    {   // the ground
        Around w;
        w.ground = Step;
        Place p;
        CHECK(!Roll(p, { 0, 8, 0 }, w) && p.z < 5 && Roll(p, { 0, 1, 0 }, w));
        w.ground = Slope;
        p = {};
        CHECK(Roll(p, { 0, 8, 0 }, w));
        w.ground = Edge;
        p = {};
        CHECK(!Roll(p, { 0, 8, 0 }, w) && p.z < 5 && Roll(p, { 0, -1, 0 }, w));
        w.ground = Step;
        p = { 0, 8, 3.14159265 };
        CHECK(Roll(p, { 0, 1, 3.14159265 }, w));      // down a step is fine
    }
    {   // what other mods say
        Around w;
        w.ground = Flat;
        w.things = { { 0, 3, 0, 2, .5 } };
        w.say = [](const Rect& r) { return r.z > 1 ? OPEN : NO_SAY; };
        Place p;
        CHECK(Roll(p, { 0, 6, 0 }, w));      // under a chute
        w.things.clear();
        w.say = [](const Rect& r) { return r.z > 2 ? BLOCKED : NO_SAY; };
        p = {};
        CHECK(!Roll(p, { 0, 6, 0 }, w) && Covers(p).z <= 2);
        w.say = [](const Rect&) { return BLOCKED; };
        CHECK(Roll(p, { 0, 6, 0 }, w));      // closed all round it: it is let go
    }
    {   // a wild walk among many things: never through one, and home is never closed for good
        srand(7); const auto rnd = [](double a, double b) { return a + (b - a) * rand() / RAND_MAX; };
        Around w;
        w.ground = Flat;
        for (int i = 0; i < 25; i++) w.things.push_back({ rnd(-8, 8), rnd(3, 16), rnd(-3, 3), rnd(.1, 1), rnd(.1, 1) });
        Place p, hands;
        bool hit = false;
        for (int i = 0; i < 20000; i++) {
            hands.x = p.x + rnd(-.2, .2); hands.z = p.z + rnd(-.2, .25); hands.yaw = p.yaw + rnd(-.2, .2);
            Roll(p, hands, w);
            hit |= Hits(p, w.things);
        }
        CHECK(!hit);
    }
    {   // in the hands: the wheel is on the ground, and the handles are where the hands are
        const Reach r = Follow({ 0, 10.75, .5 }, 0, 0, 10, Flat);
        CHECK(r.ok && std::fabs(r.place.yaw) < 1e-9 && r.place.z > 2 && r.place.z < 2.3);
        const Frame f = Body(r.place, 10 + WHEEL, r.pitch);
        double grip[3];
        for (int i = 0; i < 3; i++) grip[i] = f.at[i] + f.y[i] * (GRIP_UP + WHEEL) - f.z[i] * GRIP_BACK;
        CHECK(std::fabs(grip[0]) < 1e-6 && std::fabs(grip[1] - 10.75) < 1e-6 && std::fabs(grip[2] - .5) < 1e-6);
        CHECK(!Follow({ 0, 10, 0 }, 0, 0, 10, Flat).ok);
        CHECK(Follow({ 0, 10.75, .5 }, 0, 0, 10, Edge).ok);
        CHECK(!Follow({ 0, 10.75, .5 }, 0, 0, NAN, [](double, double) { return NAN; }).ok);
    }
    {   // a save is loaded: each barrow finds its own piece again, though it settled a little, whatever order they come in
        const std::vector<Point> known = { { 10, 0, 5 }, { 11, 0, 5 }, { 30, 0, 5 } };
        std::vector<int> m = Match({ { 11.02, 0, 5 }, { 10.02, .1, 5.01 }, { 50, 0, 5 } }, known, 1.5);
        CHECK(m.size() == 3 && m[0] == 1 && m[1] == 0 && m[2] == -1);
        m = Match({ { 10.6, 0, 5 }, { 10.9, 0, 5 } }, known, 1.5);  // the nearer pair goes first, and the other takes what is left
        CHECK(m[0] == 0 && m[1] == 1);
        m = Match({ { 10, 0, 5 }, { 10.1, 0, 5 } }, { { 10, 0, 5 } }, 1.5);      // one barrow is never two pieces
        CHECK(m[0] == 0 && m[1] == -1);
        CHECK(Match({}, known, 1.5).empty() && Match({ { 10, 0, 5 } }, {}, 1.5)[0] == -1);
    }
    return Done();
}
