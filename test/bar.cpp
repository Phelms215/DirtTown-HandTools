// Hotbars: what is on them, their file, what a key does, and the drawings
#include "../src/hand/bar.h"
#include "../src/hand/icon.h"
#include "../src/hand/names.h"
#include "check.h"
#include <cmath>
#include <set>
using namespace hand;

int main() {
    {   // the game's own things: all ten, on eight keys
        std::set<int> tools, keys;
        for (const GameItem& g : GAME_ITEMS) { tools.insert(g.tool); keys.insert(g.key); CHECK(GameItemOf(g.id) == &g && GameItemOf(g.tool) == &g); }
        CHECK(tools.size() == 10 && *tools.begin() == 0 && *tools.rbegin() == 9 && keys.size() == 8 && *keys.begin() == 1 && *keys.rbegin() == 8);
        CHECK(!GameItemOf("") && !GameItemOf("hand_tools.shovel") && !GameItemOf(10) && !GameItemOf(-1));
    }
    {   // nothing is changed until the player makes one
        Bars b; std::string why;
        CHECK(b.Active() == -1 && !b.Now() && b.All().empty());
        b.Next(); CHECK(b.Active() == -1);
        b.Use(3); CHECK(b.Active() == -1);
        const int i = b.New();
        CHECK(i == 0 && b.Active() == -1 && b.All()[0].name == "Hotbar 1");
        for (int k = 0; k < KEYS; k++) { const GameItem* g = GameItemOf(b.All()[0].on[(size_t)k]); CHECK(g && g->key == k + 1); }      // it begins as the game has it
        CHECK(b.All()[0].on[2] == "game.drill" && b.All()[0].on[3] == "game.dynamite");
        b.New(); b.Next(); CHECK(b.Active() == 0); b.Next(); CHECK(b.Active() == 1 && b.Now()->name == "Hotbar 2"); b.Next(); CHECK(b.Active() == -1);

        CHECK(b.Rename(0, "  Digging ") == "Digging" && b.Rename(1, "Digging") == "Digging 2" && b.Rename(1, "") == "Digging 2" && b.Rename(1, "Digging 2") == "Digging 2");
        CHECK(b.Rename(1, std::string(60, 'x')).size() == 24 && b.Rename(1, "ab\ncd") == "ab cd" && b.Rename(7, "x").empty());
        CHECK(b.Rename(1, std::string(23, 'x') + "\xC3\xBC") == std::string(23, 'x'));                     // a letter of two bytes that does not fit whole
        b.Rename(1, std::string(24, 'x')); b.New(); CHECK(b.Rename(2, std::string(24, 'x')) == std::string(22, 'x') + " 2");

        b.Use(1); b.Delete(0); CHECK(b.Active() == 0 && b.Now()->name == std::string(24, 'x')); b.Delete(0); CHECK(b.Active() == -1 && b.All().size() == 1); b.Delete(5); CHECK(b.All().size() == 1);
    }
    {   // the file, there and back
        Bars b, r; std::string why;
        b.New(); b.New(); b.Rename(0, "Digging \"deep\""); b.Put(0, 0, "hand_tools.shovel"); b.Put(0, 1, ""); b.Put(0, 7, "concrete.screed"); b.Put(0, 8, "x"); b.Put(0, -1, "x"); b.Put(4, 1, "x"); b.Use(0);
        CHECK(r.Read(b.Print(), &why) && r.Active() == 0 && r.All().size() == 2 && r.Now()->name == "Digging \"deep\"" && r.Now()->on == b.Now()->on && r.Now()->on[1].empty());
        CHECK(r.Print() == b.Print());
        b.Use(-1); CHECK(r.Read(b.Print(), &why) && r.Active() == -1);
        Bars none; CHECK(r.Read(none.Print(), &why) && r.All().empty());
    }
    {   // what does not belong there is refused as a whole, and nothing changes
        Bars b; std::string why; b.New();
        for (const char* bad_one : { "", "format = 0\n", "in_use = \"x\"\n", "format = ", "[[hotbar]]\nname = \"x\"\n" }) { why.clear(); CHECK(!b.Read(bad_one, &why) && !why.empty() && b.All().size() == 1); }
    }
    {   // a newer version wrote it: all it put in comes back out
        const std::string text = "format = 3\nin_use = \"A\"\nwheel = true\n\n[[hotbar]]\nname = \"A\"\nkeys = [\"game.drill\", \"\", \"\", \"\", \"\", \"\", \"\", \"\", \"hand_tools.shovel\", \"ninth\"]\ncolor = \"#ff0000\"\n\n"
                                 "[[hotbar]]\nname = \"B\"\nkeys = [1, 2]\n\n[[hotbar]]\nname = \"C\"\nkeys = [\"game.hands\"]\n\n[[hotbar]]\nname = \"A\"\nkeys = []\n\n[gamepad]\nbutton = 4\n";
        Bars b; std::string why;
        CHECK(b.Read(text, &why) && b.All().size() == 3 && b.Active() == 0 && b.All()[1].name == "C" && b.All()[1].on[0] == "game.hands" && b.All()[1].on[1].empty() && b.All()[2].name == "A 2");
        b.Put(0, 1, "hand_tools.chainsaw"); b.Rename(0, "Renamed");
        const std::string out = b.Print(); Data d;
        CHECK(Parse(out, &d, &why) && d.top.Number("format") == 3 && d.top.Flag("wheel") && d.top.Text("in_use") == "Renamed" && d.One("gamepad") && d.One("gamepad")->Number("button") == 4);
        const auto all = d.All("hotbar"); CHECK(all.size() == 4 && all[0]->Text("color") == "#ff0000" && all[0]->Texts("keys").size() == 10 && all[0]->Texts("keys")[9] == "ninth" && all[0]->Texts("keys")[1] == "hand_tools.chainsaw");
        bool kept = false; for (const Table* t : all) if (t->Text("name") == "B") kept = t->Numbers("keys").size() == 2; CHECK(kept);
    }
    {   // what is in hand
        Bars b; b.New(); b.Put(0, 1, "hand_tools.shovel"); b.Put(0, 4, "concrete.board_60_244"); const Bar& x = b.All()[0];
        CHECK(InHand(x, 0, "") == 0 && InHand(x, 4, "") == 2 && InHand(x, 5, "") == 3 && InHand(x, 2, "") == 7);
        CHECK(InHand(x, 7, "") == 2 && InHand(x, 6, "") == 3);           // swapped with the game's own key
        CHECK(InHand(x, 3, "") == -1 && InHand(x, 1, "") == -1);         // a tool from the game's wheel that is not on it
        CHECK(InHand(x, 0, "hand_tools.shovel") == 1 && InHand(x, 8, "hand_tools.shovel") == 1 && InHand(x, 0, "concrete.board_60_244.3") == 4);
        CHECK(InHand(x, 0, "hand_tools.chainsaw") == -1 && InHand(x, 4, "hand_tools.chainsaw") == 2 && InHand(x, 12, "") == -1);
        b.Put(0, 6, "game.anchor"); CHECK(InHand(b.All()[0], 7, "") == 6 && InHand(b.All()[0], 4, "") == 2);      // both on it: each has its own place
    }
    {   // a key
        Bars b; b.New(); b.Put(0, 1, "hand_tools.shovel"); b.Put(0, 2, ""); const Bar& x = b.All()[0];
        const Pocket all{ true, true, true };
        CHECK(Pressed(x, 0, "", all) == Press::GAME && Pressed(x, 0, "hand_tools.shovel", {}) == Press::GAME && Pressed(x, 2, "", all) == Press::NOTHING && Pressed(x, 8, "", all) == Press::NOTHING && Pressed(x, -1, "", all) == Press::NOTHING);
        CHECK(Pressed(x, 1, "", all) == Press::TAKE && Pressed(x, 1, "hand_tools.chainsaw", all) == Press::TAKE && Pressed(x, 1, "hand_tools.shovel", all) == Press::AWAY && Pressed(x, 1, "hand_tools.shovel", { true, false, true }) == Press::AWAY);
        CHECK(Pressed(x, 1, "", { true, false, true }) == Press::NOT_HERE && Pressed(x, 1, "", { true, true, false }) == Press::NOT_INSTALLED && Pressed(x, 1, "", { false, true, true }) == Press::OFF);
    }
    {   // names
        CHECK(KindOf("concrete.board_60_244.2") == "concrete.board_60_244" && KindOf("hand_tools.shovel") == "hand_tools.shovel" && KindOf("a.2") == "a.2" && KindOf("") == "" && KindOf("2") == "2" && KindOf("x.y.") == "x.y.");
        CHECK(LettersOf("Jersey barrier") == "JB" && LettersOf("Shovel") == "SH" && LettersOf("Board 60 244") == "BO" && LettersOf("").empty() && LettersOf("X") == "X");
    }
    {   // the drawings: each can be read and stays on its sheet
        for (const char* id : { "hand_tools.shovel", "hand_tools.wheelbarrow", "hand_tools.chainsaw", "concrete.screed", "concrete.float", "concrete.board_60_244.2", "builder.hammer", "builder.nail_gun", "builder.drill", "builder.circular_saw", "builder.hand_saw", "builder.table_saw", "builder.trowel", "builder.wrench", "builder.scaffold",
                                "power.wire_cutters", "power.insulator", "power.reel", "power.hose", "power.lamp", "traffic.cone", "traffic.barrel", "traffic.sign_stop", "traffic.paddle", "traffic.signal", "utilities.valve", "utilities.hydrant", "utilities.water_meter", "x.sledge", "x.screwdriver", "x.pliers", "x.level", "x.tape", "x.rake", "x.broom",
                                "x.striper", "x.street_light", "x.light", "x.sign", "x.roll", "x.wire", "x.cable", "x.line", "x.rope", "x.paint", "x.pail", "x.bucket", "x.bag", "x.sack", "x.mortar", "x.rebar", "x.pipe", "x.duct", "x.conduit", "x.box", "x.cabinet" }) {
            const std::vector<Stroke> s = Strokes(IconOf(id)); bool inside = !s.empty();
            for (const Stroke& l : s) for (const auto& [px, py] : l.at) inside = inside && std::fabs(px) + l.r <= 12 && std::fabs(py) + l.r <= 12;
            if (!inside) printf("  %s\n", id);
            CHECK(inside);
        }
        CHECK(IconOf("x.whatever").empty() && IconOf("wire.thing").empty() && IconOf("") == "");      // the mod's name does not count
        CHECK(Strokes("").empty() && Strokes("1 2 3").empty() && Strokes("M 1").empty() && Strokes("O 1 2").empty() && Strokes("M 0 0 1 1 Z").size() == 1 && Strokes("M 0 0 1 1 Z")[0].closed && Strokes("Z").empty());
    }
    return Done();
}
