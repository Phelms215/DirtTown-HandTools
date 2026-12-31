// The file beside the player's saves
#include "../src/hand/store.h"
#include "../src/hand/file.h"
#include "check.h"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
using namespace hand;
namespace fs = std::filesystem;
static const fs::path ROOT = fs::temp_directory_path() / "hand_tools_test";
static int minute = 0;
static void Saved(const std::string& f) {                          // the game writes its save, each later than the one before
    std::ofstream(f) << "game";
    fs::last_write_time(f, fs::file_time_type::clock::now() + std::chrono::minutes(++minute));
}
static Kept One(double x, const char* kind, double m3) {
    Kept k;
    k.at[0] = x; k.at[1] = 10; k.at[2] = 3; k.yaw = 1;
    k.load.kind = KindNamed(kind); k.load.m3 = m3;
    return k;
}
static int Holds(const std::vector<Kept>& v) { return v.empty() ? -1 : (int)std::lround(v[0].load.m3 * 100); }

int main() {
    fs::remove_all(ROOT);
    fs::create_directories(ROOT / "saves");
    const std::string home = (ROOT / "hand_tools").string(), a = (ROOT / "saves/valley.save").string(), b = (ROOT / "saves/valley 2.save").string();
    {   // the text
        Book k;
        k.stamp = "123";
        k.now = { One(1, "dirt", .05), One(2, "wet_concrete", .12) };
        k.now[1].load.age = 33;
        k.now[1].load.set = true;
        k.now[0].held = true;
        k.saved = { One(5, "sand", .01) };
        Kept empty;
        empty.held = true;
        k.now.push_back(empty);
        Book r;
        std::string why;
        CHECK(Read(Print(k), &r, &why) && r.stamp == "123" && r.now.size() == 3 && r.saved.size() == 1 && Print(r) == Print(k));
        CHECK(r.now[0].held && r.now[0].load.kind == KindNamed("dirt") && std::fabs(r.now[0].load.m3 - .05) < 1e-9);
        CHECK(r.now[1].load.set && r.now[1].load.age == 33);
        CHECK(r.now[2].held && r.now[2].load.kind == -1);
        CHECK(!Read("format = 2\n", &r, &why) && !Read("[[barrow", &r, &why));
        const char* odd = "format = 1\n"
            "[[barrow]]\nat = [1, 2]\n"
            "[[barrow]]\nat = [1, 2, 3]\nload = \"cheese\"\nm3 = 1\n"
            "[[barrow]]\nat = [1, 2, 3]\nload = \"dirt\"\nm3 = 99\nset = true\n";
        CHECK(Read(odd, &r, &why) && r.now.size() == 2 && r.now[0].load.kind == -1);
        CHECK(r.now.size() == 2 && r.now[1].load.m3 == HOLDS && !r.now[1].load.set);
    }
    {   // a new game, saved, played on, and left without saving
        Store s; CHECK(s.Open(home, "valley.toml", "").empty()); s.Put({ One(1, "dirt", .05) }); s.Look(""); Saved(a); s.Look(a);
        s.Put({ One(1, "dirt", .09) }); s.Close();
        Store t;
        const auto v = t.Open(home, "valley.toml", a);
        CHECK(v.size() == 1 && std::fabs(v[0].load.m3 - .05) < 1e-9);      // as that save has it
        t.Put({ One(1, "dirt", .07) }); Saved(a); t.Close();       // the game saves while it closes: we never saw it
        Store u; const auto w = u.Open(home, "valley.toml", a); CHECK(w.size() == 1 && std::fabs(w[0].load.m3 - .07) < 1e-9);
        u.Put({ One(1, "dirt", .02) }); Saved(b); u.Look(b); u.Close();      // into another slot: both are kept
        Store x;
        CHECK(std::fabs(x.Open(home, "valley.toml", a)[0].load.m3 - .07) < 1e-9);
        CHECK(std::fabs(x.Open(home, "valley.toml", b)[0].load.m3 - .02) < 1e-9);
        CHECK(x.trouble.empty());
    }
    {   // which limbs were taken off which tree goes the same way
        const std::string c = (ROOT / "saves/wood.save").string();
        Saved(c);
        Store s; s.Open(home, "wood.toml", c); CHECK(s.Trees().empty());
        s.PutTrees({ { { 12.5, -7 }, 5 } }); Saved(c); s.Look(c);
        s.PutTrees({ { { 12.5, -7 }, 0xFFFFFFFFFFFFFFFFull }, { { 1, 2 }, 3 } }); CHECK(s.Trees().size() == 2); s.Close();
        Store t; t.Open(home, "wood.toml", c);                     // it was left without saving
        CHECK(t.Trees().size() == 1 && t.Trees()[0].gone == 5 && t.Trees()[0].foot[0] == 12.5 && t.Trees()[0].foot[1] == -7);
        t.PutTrees({ { { 12.5, -7 }, 0xFFFFFFFFFFFFFFFFull }, { { 3, 4 }, 0, true }, { { 5, 6 }, 0 } }); Saved(c); t.Close();
        Store u; u.Open(home, "wood.toml", c); CHECK(u.Trees().size() == 2 && u.Trees()[0].gone == 0xFFFFFFFFFFFFFFFFull && !u.Trees()[0].stump && u.Trees()[1].stump && u.Trees()[1].foot[1] == 4);
    }
    {   // the first save of a new map is made while it closes, under the name of a game that is gone
        Store s;
        s.Open(home, "valley.toml", "");
        s.Put({ One(1, "sand", .03) });
        s.Close();
        fs::last_write_time(home + "/loads/new-valley.toml.toml", fs::file_time_type::clock::now() + std::chrono::minutes(++minute));
        Saved(a);
        Store t;
        const auto v = t.Open(home, "valley.toml", a);
        CHECK(v.size() == 1 && v[0].load.kind == KindNamed("sand"));
        CHECK(!fs::exists(home + "/loads/new-valley.toml.toml"));
    }
    {   // a new game does not find what an earlier one left
        Store s;
        s.Open(home, "valley.toml", "");
        s.Put({ One(1, "clay", .03) });
        s.Close();
        Store t;
        CHECK(t.Open(home, "valley.toml", "").empty());
    }
    {   // nor does its first save, made while the game closes, find what a deleted one of that name left. Nothing was ever loaded in it
        Saved(a);
        Store s;
        s.Open(home, "valley.toml", a);
        s.Put({ One(1, "clay", .03) });
        s.Close();
        Store t;
        t.Open(home, "valley.toml", "");
        t.Close();
        fs::last_write_time(home + "/loads/new-valley.toml.toml", fs::last_write_time(home + "/loads/valley.toml") + std::chrono::minutes(1));
        fs::last_write_time(a, fs::last_write_time(home + "/loads/valley.toml") + std::chrono::minutes(2));
        Store u;
        CHECK(u.Open(home, "valley.toml", a).empty());
    }
    {   // damaged files: the copy before it is used. When all are damaged it says so, puts them aside and goes on
        const std::string f = home + "/loads/valley.toml";
        Store s;
        s.Open(home, "valley.toml", a);
        s.Put({ One(1, "dirt", .04) });
        s.Put({ One(1, "dirt", .08) });
        s.Close();
        Saved(a);
        std::ofstream(f, std::ios::trunc) << "half a fi";
        Store t;
        auto v = t.Open(home, "valley.toml", a);
        CHECK(v.size() == 1 && std::fabs(v[0].load.m3 - .04) < 1e-9 && t.trouble.empty());
        t.Close();
        for (const char* tail : { "", ".1", ".2", ".3" }) std::ofstream(f + tail, std::ios::trunc) << "rubbish";
        Store u;
        v = u.Open(home, "valley.toml", a);
        CHECK(v.empty() && !u.trouble.empty() && fs::exists(f + ".broken"));
        u.trouble.clear();
        u.Put({ One(1, "dirt", .06) });
        CHECK(u.trouble.empty());
        std::string text, from;
        CHECK(LoadSafely(f, &text, &from) && from == f);
    }
    {   // nothing changed: nothing is written
        Store s;
        s.Open(home, "valley.toml", a);
        s.Put({ One(1, "dirt", .06) });
        const std::string f = home + "/loads/valley.toml";
        const auto t = fs::file_time_type::clock::now() - std::chrono::hours(5);
        fs::last_write_time(f, t);
        s.Put({ One(1.1, "dirt", .06) });
        s.Look(a);
        CHECK(fs::last_write_time(f) == t);
        s.Put({ One(1.5, "dirt", .06) });
        CHECK(fs::last_write_time(f) == t);
        s.Close();
        CHECK(fs::last_write_time(f) != t);
        Store u;
        const auto v = u.Open(home, "valley.toml", a);
        CHECK(v.empty());
        u.Put({ One(4, "dirt", .06) });
        Saved(a);
        u.Look(a);
        u.Close();
        Store x;
        CHECK(x.Open(home, "valley.toml", a)[0].at[0] == 4);
    }
    {   // no folder to write in: it says so, and does not stop anything
        std::ofstream(ROOT / "file") << "x";
        Store s;
        s.Open((ROOT / "file").string(), "valley.toml", a);
        s.Put({ One(1, "dirt", .06) });
        CHECK(!s.trouble.empty());
        Store t;
        CHECK(t.Open("", "valley.toml", a).empty());
        t.Put({ One(1, "dirt", .06) });
        CHECK(t.trouble.empty());
    }
    {   // the disk refuses the first save of a new map: nothing is lost, and no other game gets it
        const std::string f = home + "/loads/valley.toml", fresh = home + "/loads/new-valley.toml.toml"; const fs::path wall = f + ".new";
        fs::remove_all(home); Store s; s.Open(home, "valley.toml", ""); s.Put({ One(1, "dirt", .03) }); fs::create_directories(wall); std::ofstream(a) << "game"; s.Look(a); s.Close();
        CHECK(!fs::exists(f));
        { Store n; CHECK(Holds(n.Open(home, "valley.toml", "")) == -1); n.Put({ One(1, "dirt", .09) }); n.Close(); }      // another game on that map, never saved
        { Store o; Saved(b); fs::last_write_time(b, fs::last_write_time(fresh) - std::chrono::hours(1)); CHECK(Holds(o.Open(home, "valley.toml", b)) == -1); o.Close(); }
        { Store t; CHECK(Holds(t.Open(home, "valley.toml", a)) == 3); t.Close(); }      // the disk still refuses
        fs::remove(wall); { Store u; CHECK(Holds(u.Open(home, "valley.toml", a)) == 3); u.Close(); }
        CHECK(fs::exists(f)); { Store v; CHECK(Holds(v.Open(home, "valley.toml", a)) == 3); }
    }
    {   // the same when the game saved while it closed, so that the next start has to move it
        const std::string f = home + "/loads/valley.toml", fresh = home + "/loads/new-valley.toml.toml"; const fs::path wall = f + ".new";
        fs::remove_all(home); Store s; s.Open(home, "valley.toml", ""); s.Put({ One(1, "dirt", .04) }); s.Close(); fs::last_write_time(fresh, fs::file_time_type::clock::now() - std::chrono::minutes(9)); std::ofstream(a) << "game"; fs::last_write_time(a, fs::file_time_type::clock::now() - std::chrono::minutes(5));
        fs::create_directories(wall); { Store t; CHECK(Holds(t.Open(home, "valley.toml", a)) == 4); } CHECK(!fs::exists(f));
        { Store n; n.Open(home, "valley.toml", ""); n.Close(); } fs::remove(wall);
        Store u; CHECK(Holds(u.Open(home, "valley.toml", a)) == 4); u.Close(); CHECK(fs::exists(f));
    }
    {   // what cannot be read stays, with its copies, to be looked at
        const std::string f = home + "/loads/valley.toml"; fs::remove_all(home); Store s; s.Open(home, "valley.toml", a); s.Put({ One(1, "dirt", .01) }); s.Put({ One(1, "dirt", .02) }); s.Close(); std::string why;
        SaveSafely(f, "format = 2\n", &why); Store t; CHECK(Holds(t.Open(home, "valley.toml", a)) == -1); t.Close(); std::string text, from;
        CHECK(LoadSafely(f + ".broken", &text, &from) && text == "format = 2\n" && fs::exists(f + ".broken.1"));
    }
    {   // it tries again although nothing changes, says it once, and what the game's save has stays apart from what came after
        const std::string f = home + "/loads/valley.toml"; const fs::path wall = f + ".new"; fs::remove_all(home); Saved(a); Store s; s.Open(home, "valley.toml", a); s.Put({ One(1, "dirt", .02) });
        fs::create_directories(wall); Saved(a); s.Look(a); s.Put({ One(1, "dirt", .05) }); CHECK(!s.trouble.empty()); s.trouble.clear(); s.Again(); s.Again(); CHECK(s.trouble.empty());
        fs::remove(wall); s.Again(); s.Close(); CHECK(!fs::exists(f + ".spare"));
        Store t; CHECK(Holds(t.Open(home, "valley.toml", a)) == 2); t.Put({ One(1, "dirt", .05) }); fs::create_directories(wall); Saved(b); t.Look(b); t.Close(); fs::remove(wall);      // and into another slot
        Store u; CHECK(Holds(u.Open(home, "valley.toml", a)) == 2); u.Close(); Store v; CHECK(Holds(v.Open(home, "valley.toml", b)) == 5);
    }
    fs::remove_all(ROOT); return Done();
}
