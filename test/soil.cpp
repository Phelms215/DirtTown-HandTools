// Digging, laying and smoothing: nothing appears, nothing vanishes
#include "../src/hand/soil.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <map>
using namespace hand;

struct Field : Land {                                              // 10 x 10 m, one material below and one on top
    struct Cell { float base; Layer in[4]; };
    std::map<std::pair<int, int>, Cell> cells;
    Field(double top = .5) {
        for (int i = 0; i < KIND_COUNT; i++) number[i] = i + 1;    // number 0 is a rock of the map's own
        for (int a = -20; a < 20; a++) for (int b = -20; b < 20; b++) {
            Cell c{ 100 + .02f * a, {} };
            c.in[0] = { 0, 0, 3 }; c.in[1] = { number[Dirt()], 5, (float)top };
            cells[{ a, b }] = c;
        }
    }
    static int Dirt() { return KindNamed("dirt"); }
    Cell* Find(double x, double z) {
        const auto i = cells.find({ (int)std::floor(x / cell), (int)std::floor(z / cell) });
        return i == cells.end() ? nullptr : &i->second;
    }
    bool Get(double x, double z, Layer out[4], float* base) override {
        const Cell* c = Find(x, z);
        if (c) { std::copy(c->in, c->in + 4, out); *base = c->base; }
        return c != nullptr;
    }
    bool Set(double x, double z, const Layer in[4]) override {
        Cell* c = Find(x, z);
        if (c) std::copy(in, in + 4, c->in);
        return c != nullptr;
    }
    double Volume(int material = -1) const {
        double v = 0;
        for (const auto& [k, c] : cells) for (const Layer& l : c.in) if (material < 0 || l.material == material) v += l.thick;
        return v * cell * cell;
    }
    double Height(double x, double z) { Cell* c = Find(x, z); double h = c->base; for (const Layer& l : c->in) h += l.thick; return h; }
    bool Sound() const {
        for (const auto& [k, c] : cells) for (const Layer& l : c.in) if (!(l.thick >= 0) || l.material < 0) return false;
        return true;
    }
};
static bool Near(double a, double b, double by = 1e-6) { return std::fabs(a - b) <= by; }

int main() {
    const int dirt = KindNamed("dirt"), gravel = KindNamed("gravel");
    CHECK(dirt >= 0 && KindNamed("cheese") == -1 && KindNamed("wet_concrete") == WET_CONCRETE);
    {
        Field f; const double was = f.Volume();
        CHECK(SoftAt(f, 1, 1) == dirt && SoftAt(f, 50, 50) == -1);
        const double got = Dig(f, 1, 1, dirt, .02);
        CHECK(Near(got, .02) && Near(f.Volume(), was - got) && f.Sound());
        CHECK(f.Height(1, 1) < Field().Height(1, 1) - .03);
        CHECK((f.Find(1, 1)->in[1].extra & 1) == 0 && (f.Find(1, 1)->in[1].extra & 4) == 4);      // the grass is gone, the rest of the cell's own bits is not
        const double laid = Lay(f, -2, -2, dirt, got);
        CHECK(Near(laid, got) && Near(f.Volume(), was) && f.Sound());
        CHECK(Dig(f, 1, 1, gravel, .02) == 0 && Dig(f, 1, 1, -1, .02) == 0 && Dig(f, 1, 1, dirt, NAN) == 0 && Dig(f, 50, 50, dirt, .02) == 0);
    }
    {   // down to the rock: it stops there, and the ground says so
        Field f(.15); const double was = f.Volume(); double sum = 0; int digs = 0;
        while (SoftAt(f, 1, 1) >= 0 && digs++ < 200) sum += Dig(f, 1, 1, dirt, .02);
        CHECK(digs >= 2 && digs < 200 && Near(f.Volume(), was - sum, 1e-5) && Near(f.Volume(0), Field(.15).Volume(0), 1e-5) && f.Sound());
    }
    {   // a heap of something else on top, taken up again
        Field f; const double was = f.Volume();
        CHECK(Near(Lay(f, 0, 0, gravel, .3), .3) && Near(f.Volume(f.number[gravel]), .3) && Near(f.Volume(), was + .3));
        CHECK(SoftAt(f, 0, 0) == gravel);
        double back = 0; for (int i = 0; i < 60 && SoftAt(f, 0, 0) == gravel; i++) back += Dig(f, 0, 0, gravel, .02);
        CHECK(back > .05 && Near(f.Volume(), was + .3 - back, 1e-5) && f.Sound());
        Lay(f, 0, 0, dirt, .1);
        Lay(f, 0, 0, KindNamed("sand"), .1);
        Lay(f, 0, 0, KindNamed("clay"), .1);      // more kinds than there are layers
        CHECK(Near(f.Volume(), was + .6 - back, 1e-5) && f.Sound());
    }
    {   // a shovel at a time: small amounts are not lost either
        Field f; const double was = f.Volume(); for (int i = 0; i < 100; i++) Lay(f, .3, .3, dirt, .0005);
        CHECK(Near(f.Volume(), was + .05, 2e-5));
    }
    {   // smoothing
        Field f; Lay(f, 0, 0, dirt, .08); const double was = f.Volume(); const double first = Smooth(f, 0, 0); double last = first;
        for (int i = 0; i < 80; i++) last = Smooth(f, 0, 0);
        CHECK(first > .1 && last < first / 3 && Near(f.Volume(), was, 1e-4) && f.Sound());
        Field g; Lay(g, 0, 0, gravel, .05); const double had = g.Volume(g.number[gravel]); for (int i = 0; i < 40; i++) Smooth(g, 0, 0);
        CHECK(Near(g.Volume(g.number[gravel]), had, 1e-4));        // gravel stays gravel
        CHECK(Smooth(f, 50, 50) == -1);
    }
    {   // the edge of the map, and a kind this map does not have
        Field f;
        const double was = f.Volume();
        const double laid = Lay(f, 4.9, 4.9, dirt, .2);
        CHECK(Near(f.Volume(), was + laid, 1e-5) && Near(laid, .2));
        CHECK(Lay(f, 60, 60, dirt, .2) == 0); f.number[gravel] = -1; CHECK(Lay(f, 0, 0, gravel, .1) == 0);
    }
    {   // hard ground
        Field f; for (auto& [k, c] : f.cells) c.in[1].material = f.number[KindNamed("asphalt")];
        CHECK(SoftAt(f, 0, 0) == -1 && Smooth(f, 0, 0) == -1);
    }
    return Done();
}
