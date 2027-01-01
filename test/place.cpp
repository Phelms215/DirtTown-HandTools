// What the key means, where a tool goes and how it lies there, and what it is called in the list
#include "../src/hand/names.h"
#include "../src/hand/place.h"
#include "check.h"
#include <cmath>
#include <limits>
using namespace place;
static const double NONE = std::numeric_limits<double>::quiet_NaN();
static bool Square(const Frame& f) { return std::fabs(Dot(f.x, f.y)) + std::fabs(Dot(f.y, f.z)) + std::fabs(Dot(f.z, f.x)) < 1e-6 && Long(Cross(f.x, f.y) - f.z) < 1e-6; }
// keys: for each tick, 'd' down, '.' up. game: the game's own key is the same one. late: our side hears of it that many ticks later
static std::string Run(Way way, const std::string& keys, bool game = true, int late = 0) {
    Press p; std::string out; bool was = false; int due = -1;
    for (size_t i = 0; i < keys.size(); i++) {
        const bool held = keys[i] == 'd', edge = held && !was; was = held;
        if (edge && game) p.Wants();
        if (edge) due = (int)i + late;
        const Say s = p.Tick(way, due == (int)i, held && (int)i >= due);
        if (s == Say::DROP) out += 'D';
        if (s == Say::PLACE) out += 'P';
    }
    if (p.Shows()) out += 's';
    return out;
}
static std::string Keys(std::initializer_list<int> n) { std::string s; bool d = true; for (int k : n) { s += std::string((size_t)k, d ? 'd' : '.'); d = !d; } return s; }

int main() {
    for (const int late : { 0, 1, 2 }) {
        CHECK(Run(Way::HOLD, Keys({ 5, 40 }), true, late) == "D");         // a tap drops it, as ever, and once
        CHECK(Run(Way::HOLD, Keys({ 50, 40 }), true, late) == "P");
        CHECK(Run(Way::HOLD, Keys({ 50 }), true, late) == "s");
        CHECK(Run(Way::HOLD, Keys({ 5, 30, 50, 5 }), true, late) == "DP");
        CHECK(Run(Way::TWICE, Keys({ 5, 60 }), true, late) == "D");
        CHECK(Run(Way::TWICE, Keys({ 5, 5, 5, 200 }), true, late) == "s"); // it stays up with the key let go
        CHECK(Run(Way::TWICE, Keys({ 5, 5, 5, 90, 5, 40 }), true, late) == "P");
        CHECK(Run(Way::TWICE, Keys({ 200, 40 }), true, late) == "D");
    }
    CHECK(Run(Way::HOLD, Keys({ 5, 40 }), false) == "" && Run(Way::HOLD, Keys({ 50, 40 }), false) == "P");      // a key of its own: a tap does nothing
    for (const Way w : { Way::HOLD, Way::TWICE }) {                // dropped with the game's key, when ours is another: a moment later
        Press p; CHECK(p.Tick(w, false, false) == Say::NOTHING); p.Wants();
        int n = 0; while (p.Tick(w, false, false) == Say::NOTHING && n < 100) n++;
        CHECK(n < (w == Way::HOLD ? 6 : 24) && !p.Shows());
    }
    { Press p; p.Wants(); p.Tick(Way::HOLD, true, true); CHECK(p.Forget() && !p.Forget()); }

    const V eye{ 10, 6.5, 20 };
    const auto Look = [&](double yaw, double pitch, double turn, const Size& half, const High& high, V from = { 10, 6.5, 20 }, double body = 0, const Solid& solid = [](const V&) { return false; }) { return Find({ from, yaw, pitch, body, 5 }, turn, half, high, solid); };
    const Size drill{ .12, .12, .13 }, ladder{ .30, .07, 1.22 }, sign{ .4563, .7763, .2113 }, board{ .025, .30, 1.2 };
    const High floor = [](double, double, double) { return 5.; };
    for (const double yaw : { 0., 1., -2.4 }) {
        const Spot s = Look(yaw, -.9, 0, drill, floor);
        const double away = std::hypot(s.at.at.x - eye.x, s.at.at.z - eye.z);
        CHECK(s.there && !s.why && Square(s.at) && std::fabs(s.at.at.y - 5.13) < .001 && std::fabs(away - 1.5 / std::tan(.9)) < .04);
        CHECK(std::fabs(std::atan2(s.at.at.x - eye.x, s.at.at.z - eye.z) - yaw) < .01 && std::fabs(s.at.z.x - std::sin(yaw)) < 1e-6);
        CHECK(std::hypot(Look(yaw, .2, 0, drill, floor).at.at.x - eye.x, Look(yaw, .2, 0, drill, floor).at.at.z - eye.z) < 2.45);      // looking up: at arm's length and a step
        const Spot l = Look(yaw, -1.4, 0, ladder, floor);      // across, and not in one's feet
        CHECK(l.there && std::fabs(l.at.z.x * std::sin(yaw) + l.at.z.z * std::cos(yaw)) < 1e-6 && std::hypot(l.at.at.x - eye.x, l.at.at.z - eye.z) >= .35 + .30 - 1e-9);
        const Spot g = Look(yaw, -.9, 0, sign, floor); CHECK(g.at.y.y > .999 && std::fabs(g.at.at.y - 5.7863) < .001);      // it stands
        const Spot b = Look(yaw, -.9, 0, board, floor); CHECK(Square(b.at) && b.at.x.y > .999 && std::fabs(b.at.at.y - 5.035) < .001);      // it lies flat
        const Spot r = Look(yaw, -.9, .5, drill, floor); CHECK(std::fabs(r.at.z.x - std::sin(yaw + .5)) < 1e-6);
    }
    {   // thin the other way, a wall in the way, and an eye that is behind the player
        const Spot p = Look(.4, -.9, 0, { .6, 1.2, .02 }, floor); CHECK(Square(p.at) && p.at.z.y > .999 && std::fabs(p.at.at.y - 5.03) < .001);
        const Solid wall = [](const V& q) { return q.z > 21.5 && q.z < 21.6; };
        const Spot w = Look(0, -.3, 0, drill, floor, eye, 0, wall); CHECK(w.there && std::fabs(w.at.at.z - (21.5 - .13 - .02)) < .01 && std::fabs(w.at.at.y - 5.13) < .001);
        const Solid head = [](const V& q) { return q.z < 20.3; }; CHECK(Look(0, -.9, 0, drill, floor, eye, 0, head).at.at.z > 21);
        const Spot b = Look(0, -1.4, 0, drill, floor, eye, .8); CHECK(std::fabs(b.at.at.z - (20 + .8 + .35 + .13)) < 1e-6);
    }
    // on a bench, under it, and on the edge of it
    const High bench = [](double, double z, double from) { return z > 21 && z < 22 && from > 5.9 ? 5.9 : 5.; };
    { const Spot s = Look(0, -.42, 0, drill, bench); CHECK(s.there && std::fabs(s.at.at.y - 6.03) < .001 && s.at.at.z > 21 && s.at.at.z < 22); }
    { const Spot s = Look(0, -.3, 0, drill, bench, { 10, 5.7, 20 }); CHECK(s.there && std::fabs(s.at.at.y - 5.13) < .001); }      // one who kneels looks below it
    { const High step = [](double, double z, double) { return z > 21.3 ? 5.3 : 5.; }; const Spot s = Look(0, -.80, 0, { .2, .2, .2 }, step); CHECK(s.there && s.at.y.y > .999 && s.at.at.y > 5.5); }
    // a slope: it lies along it, and no corner is in the ground. A wall of earth: level
    const High slope = [](double x, double z, double) { return 5 + .2 * (x - 10) + .1 * (z - 20); };
    { const Spot s = Look(.7, -.9, .3, drill, slope); CHECK(s.there && Square(s.at) && s.at.y.y < .99 && s.at.y.y > .95);
      for (int i = 0; i < 4; i++) { const V p = s.at.Out({ i & 1 ? .12 : -.12, -.12, i & 2 ? .13 : -.13 }); const double d = p.y - slope(p.x, p.z, 0); CHECK(d > .005 && d < .02); } }
    { const Spot s = Look(0, -.9, 0, drill, [](double, double z, double) { return 5 + 1.5 * (z - 21); }); CHECK(s.there && s.at.y.y > .9999); }
    CHECK(!Look(0, -.9, 0, drill, [](double, double, double) { return NONE; }).there);
    { const Spot s = Look(0, -.9, 0, drill, [](double, double, double) { return 1.; }); CHECK(s.there && s.why); }

    for (const double yaw : { 0., .5, 3.1, -1.7 }) for (const Size& z : { drill, board }) {      // the quaternion turns the axes to where the frame has them
        const Frame f = Look(yaw, -.9, .2, z, slope).at; float q[4]; Turned(f, q);
        const double x = q[0], y = q[1], k = q[2], w = q[3];
        CHECK(std::fabs(x * x + y * y + k * k + w * w - 1) < 1e-5);
        CHECK(Long(V{ 1 - 2 * (y * y + k * k), 2 * (x * y + k * w), 2 * (x * k - y * w) } - f.x) < 1e-5 && Long(V{ 2 * (x * y - k * w), 1 - 2 * (x * x + k * k), 2 * (y * k + x * w) } - f.y) < 1e-5);
    }
    CHECK(hand::TitleOf("power.wire_cutters") == "Wire cutters" && hand::OwnerOf("power.wire_cutters") == "Power" && hand::OwnerOf("hand_tools.shovel") == "Hand tools");
    CHECK(hand::TitleOf("concrete.board_60_244.2") == "Board 60 244" && hand::TitleOf("concrete.float") == "Float" && hand::TitleOf("odd") == "Odd" && hand::OwnerOf("odd").empty() && hand::TitleOf("").empty());
    CHECK(hand::Tied("power.wire_end") && hand::Tied("power.cable_out") && hand::Tied("builder.hose_end") && !hand::Tied("power.guide_reel") && !hand::Tied("concrete.screed.2"));
    return Done();
}
