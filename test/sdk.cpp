// What other mods hand over
#include "../src/hand/check.h"
#include "check.h"
#include <cmath>
#include <cstring>
using namespace hand;
static void Draw(uintptr_t, const HandPose*, int) {}
int main() {
    HandTool t{}; t.id = "zork.broom"; t.word = "tool"; t.model = "c:/zork.mesh"; t.half = { .1f, .1f, .7f }; t.kg = 2; t.grip.turn[3] = 1;
    const std::vector<Known> known{ { "the wheelbarrow", { .33f, .33f, .86f } }, { "hand_tools.shovel", { .1117f, .0517f, .7093f } } };
    CHECK(Wrong(&t, known).empty()); CHECK(!Wrong((const HandTool*)nullptr, known).empty());
    const auto refused = [&](auto change) { HandTool b = t; change(b); return !Wrong(&b, known).empty(); };
    CHECK(refused([](HandTool& b) { b.id = nullptr; }));
    CHECK(refused([](HandTool& b) { b.id = ""; }));
    CHECK(refused([](HandTool& b) { b.id = "hand_tools.shovel"; }));
    CHECK(refused([](HandTool& b) { b.id = "0123456789012345678901234567890123456789012345678"; }));
    CHECK(refused([](HandTool& b) { b.word = "broom"; }));
    CHECK(refused([](HandTool& b) { b.word = nullptr; }));
    CHECK(refused([](HandTool& b) { b.model = nullptr; }));
    CHECK(refused([](HandTool& b) { b.half.x = NAN; }));
    CHECK(refused([](HandTool& b) { b.half.y = 0; }));
    CHECK(refused([](HandTool& b) { b.half.z = 9; }));
    CHECK(refused([](HandTool& b) { b.half = { .3305f, .3301f, .8602f }; }));      // too like the wheelbarrow
    CHECK(refused([](HandTool& b) { b.kg = 0; }));
    CHECK(refused([](HandTool& b) { b.kg = INFINITY; }));
    CHECK(refused([](HandTool& b) { b.grip.turn[3] = 0; }));
    CHECK(refused([](HandTool& b) { b.grip.hand[1][2] = NAN; }));
    HandTool own = t; own.model = nullptr; own.draw = Draw; CHECK(Wrong(&own, known).empty());

    Load out;
    HandLoad l{};
    CHECK(Wrong((const HandLoad*)nullptr, &out).empty() && out.kind == -1);
    CHECK(Wrong(&l, &out).empty() && out.kind == -1);
    strcpy(l.material, "wet_concrete");
    l.m3 = .1;
    l.age = 50;
    l.set = 1;
    CHECK(Wrong(&l, &out).empty() && out.kind == WET_CONCRETE && out.set && out.age == 50);
    HandLoad back; Fill(out, &back); CHECK(!strcmp(back.material, "wet_concrete") && back.m3 == .1 && back.set == 1 && back.age == 50);
    HandLoad m = l;
    m.m3 = .2;
    CHECK(!Wrong(&m, &out).empty() && out.kind == -1);
    m.m3 = NAN;
    CHECK(!Wrong(&m, &out).empty());
    m.m3 = -1;
    CHECK(!Wrong(&m, &out).empty());
    m = l;
    m.age = -1;
    CHECK(!Wrong(&m, &out).empty());
    m = l;
    strcpy(m.material, "dirt");
    CHECK(!Wrong(&m, &out).empty());
    m.set = 0;
    CHECK(Wrong(&m, &out).empty());
    strcpy(m.material, "cheese");
    CHECK(!Wrong(&m, &out).empty());
    memset(m.material, 'x', sizeof m.material); CHECK(!Wrong(&m, &out).empty());
    Fill({}, &back); CHECK(!*back.material && back.m3 == 0);
    CHECK(sizeof(HandPose) == 0x60 && sizeof(HandGrip) == 80);
    return Done();
}
