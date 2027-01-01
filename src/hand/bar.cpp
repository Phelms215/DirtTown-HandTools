#include "bar.h"
#include "names.h"
#include <algorithm>

namespace hand {
const GameItem GAME_ITEMS[10] = {
    { "game.hands", "Empty hands", 0, 1 }, { "game.chain", "Tow chain", 3, 2 }, { "game.drill", "Drill", 4, 3 }, { "game.anchor", "Rock anchor", 7, 3 },
    { "game.dynamite", "Dynamite", 5, 4 }, { "game.detonator", "Detonator", 6, 4 }, { "game.sticks", "Grade sticks", 1, 5 }, { "game.spray", "Spray can", 8, 6 },
    { "game.flags", "Track flags", 9, 7 }, { "game.camera", "Camera", 2, 8 } };
const GameItem* GameItemOf(const std::string& id) { for (const GameItem& g : GAME_ITEMS) if (id == g.id) return &g; return nullptr; }
const GameItem* GameItemOf(int tool) { for (const GameItem& g : GAME_ITEMS) if (tool == g.tool) return &g; return nullptr; }

constexpr size_t LONGEST = 24;
static std::string Trim(std::string s) {
    for (char& c : s) if ((unsigned char)c < 32) c = ' ';
    if (s.size() > LONGEST) { size_t n = LONGEST; while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--; s.resize(n); }      // no letter is cut in two
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s.substr(std::min(s.find_first_not_of(' '), s.size()));
}
std::string Bars::Free(const std::string& name, int but) const {
    for (int n = 1;; n++) {
        const std::string tail = n > 1 ? " " + std::to_string(n) : "", s = n > 1 && name.size() + tail.size() > LONGEST ? Trim(name.substr(0, LONGEST - tail.size())) + tail : name + tail;
        bool taken = false;
        for (size_t i = 0; i < all.size(); i++) taken = taken || ((int)i != but && all[i].name == s);
        if (!taken) return s;
    }
}
void Bars::Use(int i) { active = i >= 0 && i < (int)all.size() ? i : -1; }
void Bars::Next() { Use(active + 1); }
int Bars::New() {
    Bar b;
    for (int n = (int)all.size() + 1;; n++) if (b.name = "Hotbar " + std::to_string(n); Free(b.name, -1) == b.name) break;
    for (const GameItem& g : GAME_ITEMS) if (std::string& on = b.on[(size_t)g.key - 1]; on.empty()) on = g.id;
    all.push_back(b);
    return (int)all.size() - 1;
}
void Bars::Delete(int i) {
    if (i < 0 || i >= (int)all.size()) return;
    all.erase(all.begin() + i);
    if (active == i) active = -1; else if (active > i) active--;
}
std::string Bars::Rename(int i, const std::string& name) {
    if (i < 0 || i >= (int)all.size()) return "";
    const std::string s = Trim(name);
    if (!s.empty()) all[(size_t)i].name = Free(s, i);
    return all[(size_t)i].name;
}
void Bars::Put(int i, int key, const std::string& item) { if (i >= 0 && i < (int)all.size() && key >= 0 && key < KEYS) all[(size_t)i].on[(size_t)key] = item; }

// ---- the file
std::string Bars::Print() const {
    Data d; d.top = top;
    d.top.Set("format", format).Set("in_use", active < 0 ? "" : all[(size_t)active].name);
    for (const Bar& b : all) {
        Array on(b.on.begin(), b.on.end());
        if (const Value* was = b.row.Find("keys")) if (const Array* a = std::get_if<Array>(&was->v)) for (size_t i = KEYS; i < a->size(); i++) on.push_back((*a)[i]);
        Table& t = d.Add("hotbar"); t = b.row; t.Set("name", b.name).Set("keys", on);
    }
    d.sections.insert(d.sections.end(), strange.begin(), strange.end());
    return Write(d);
}
bool Bars::Read(const std::string& text, std::string* why) {
    Data d; Bars b;
    if (!Parse(text, &d, why)) return false;
    b.format = d.top.Number("format");
    if (!(b.format >= 1 && b.format < 1e6)) { *why = "it has no version"; return false; }
    b.top = d.top;
    for (const Section& s : d.sections) {
        const Value* keys = s.table.Find("keys"); const Array* a = keys ? std::get_if<Array>(&keys->v) : nullptr;
        bool fine = s.name == "hotbar" && s.listed && a && !s.table.Text("name").empty();
        for (size_t i = 0; fine && i < a->size() && i < KEYS; i++) fine = std::holds_alternative<std::string>((*a)[i].v);
        if (!fine) { b.strange.push_back(s); continue; }          // of a newer version: it stays in the file
        Bar r; r.row = s.table; r.name = b.Free(s.table.Text("name"), -1);
        for (size_t i = 0; i < a->size() && i < KEYS; i++) r.on[i] = std::get<std::string>((*a)[i].v);
        b.all.push_back(std::move(r));
    }
    const std::string now = d.top.Text("in_use");
    for (size_t i = 0; i < b.all.size(); i++) if (!now.empty() && b.all[i].name == now) b.active = (int)i;
    *this = std::move(b);
    return true;
}

// ---- in the player's hands
int InHand(const Bar& b, int belt, const std::string& held) {
    if (!held.empty()) { for (int i = 0; i < KEYS; i++) if (b.on[(size_t)i] == KindOf(held)) return i; if (belt == 0) return -1; }
    const GameItem* now = GameItemOf(belt);
    if (!now) return -1;
    for (int i = 0; i < KEYS; i++) if (b.on[(size_t)i] == now->id) return i;
    for (int i = 0; i < KEYS; i++) if (const GameItem* g = GameItemOf(b.on[(size_t)i]); g && g->key == now->key) return i;      // the game swaps drill and anchor, and dynamite and detonator, with a key of its own
    return -1;
}
Press Pressed(const Bar& b, int key, const std::string& held, const Pocket& p) {
    if (key < 0 || key >= KEYS || b.on[(size_t)key].empty()) return Press::NOTHING;
    const std::string& it = b.on[(size_t)key];
    if (GameItemOf(it)) return Press::GAME;
    if (!p.on) return Press::OFF;
    if (!held.empty() && KindOf(held) == it) return Press::AWAY;
    if (!p.known) return Press::NOT_INSTALLED;
    return p.has ? Press::TAKE : Press::NOT_HERE;
}
}
