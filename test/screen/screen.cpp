// The hotbar without the game. The made-up game keeps one tool in hand and one thing in the arms, and its strip is asked for and drawn the way the real one does
// it: the list, the words, the drawings. How the real one looks is its own matter: here it only stands in the same place with the same things on it.
#include "windows.h"
#include "../../third_party/modloader/paper.h"
#include "../../src/escape.h"
#include "../../src/game/inside.h"
#include "../../src/hand/bar.h"
#include "../../src/hand/file.h"
#include "../../src/hand/icon.h"
#include "../../src/hand/names.h"
#include "../../src/hotbar.h"
#include "../../src/icons.h"
#include "../../src/stash.h"
#include "../../src/wheelbarrow.h"
#include "../check.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <sys/mman.h>
constexpr int W = 1280, H = 800;
static ImFont* font[5]; static std::string toast; static std::set<std::string> pressed; static std::map<std::string, std::string> settings;

// ---- the made-up game: its memory has the bytes and the table where the real one has them
constexpr size_t SIZE = 0x2000000; static uint8_t* memory = nullptr; static std::vector<uint8_t> world(0x40000, 0); static int set_calls = 0; static bool foot = true;
static std::map<uint32_t, void*> hooks; static const GameBuild* build = nullptr;
static int& Belt() { return *(int*)(world.data() + build->belt); }
static uintptr_t Site() { return (uintptr_t)world.data(); }
static void Set(uintptr_t, int tool, uint8_t) { set_calls++; Belt() = tool; }
struct Row { int number; uint8_t key, shown, in_hand, pad; }; struct Rows { Row* p; uint64_t n, room; };
static Row row_memory[16];
static const int KEYS_OF[10][2] = { { 1, 0 }, { 2, 3 }, { 3, 4 }, { 3, 7 }, { 4, 5 }, { 4, 6 }, { 5, 1 }, { 6, 8 }, { 7, 9 }, { 8, 2 } };
static Rows* List(Rows* out, int tool) { int n = 0, of = 0; for (auto& k : KEYS_OF) if (k[1] == tool) of = k[0]; for (auto& k : KEYS_OF) if (!n || row_memory[n - 1].number != k[0]) row_memory[n++] = { k[0], (uint8_t)(k[1] + 5), (uint8_t)((of == k[0] ? tool : k[1]) + 5), of == k[0], 0 }; *out = { row_memory, (uint64_t)n, 16 }; return out; }
static const char* Word(uint32_t id) { const hand::GameItem* g = hand::GameItemOf((int)(id & 0xFF) - 5); return g ? g->title : "?"; }
static std::vector<int> drawn;
static uint8_t Drawing(void* dl, uint32_t id, uint64_t at, float size, uint32_t color, float, int, int) {
    drawn.push_back((int)(id & 0xFF) - 5); float p[2]; memcpy(p, &at, 8); const std::string t = hand::LettersOf(Word(id));
    if (dl) { auto* d = (ImDrawList*)dl; const ImVec2 is = font[1]->CalcTextSizeA(size * .6f, 1e6f, 0, t.c_str()); d->AddRect(ImVec2(p[0] - size * .45f, p[1] - size * .45f), ImVec2(p[0] + size * .45f, p[1] + size * .45f), color, 3); d->AddText(font[1], size * .6f, ImVec2(p[0] - is.x / 2, p[1] - is.y / 2), color, t.c_str()); }
    return 1;
}
static void Code(uint32_t rva, void* to) { uint8_t c[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; memcpy(c + 2, &to, 8); memcpy(memory + rva, c, 12); }
static void Bytes(const Routine& r) { for (int i = 0; r.bytes[i * 2]; i++) memory[r.rva + (uint32_t)i] = (uint8_t)std::stoi(std::string(r.bytes + i * 2, 2), nullptr, 16); }
static void Lay(const GameBuild& b) {
    build = &b; game::B = &b; hooks.clear();
    for (const Routine* r : { &b.belt_set, &b.belt_list, &b.belt_name, &b.belt_icon }) Bytes(*r);
    for (int i = 0; i < 10; i++) { Row r{ KEYS_OF[i][0], (uint8_t)(KEYS_OF[i][1] + 5), 1, 0, 0 }; memcpy(memory + b.belt_keys + 8 * i, &r, 8); }
}
static void Run(const GameBuild& b) { Code(b.belt_set.rva, (void*)Set); Code(b.belt_icon.rva, (void*)Drawing); }      // once it has been checked
static void Press(int key) {                                       // as the game does it: the key's first tool, or the other of the two when that was in hand last
    int tool = -1; for (auto& k : KEYS_OF) if (k[0] == key) { if (tool < 0) tool = k[1]; }
    ((void (*)(uintptr_t, int, uint8_t))hooks.at(build->belt_key.site))(Site(), tool, 0);
}
static std::vector<Row> Strip() { Rows r{}; ((Rows * (*)(Rows*, int))hooks.at(build->belt_list_at))(&r, Belt()); return { r.p, r.p + r.n }; }
static const char* Name(uint8_t id, int which) { return ((const char* (*)(uint32_t))hooks.at(build->belt_name_at[which]))(id); }
static void Icon(ImDrawList* dl, uint8_t id, int which, ImVec2 at, float size, ImU32 color) { uint64_t p; memcpy(&p, &at, 8); ((uint8_t (*)(void*, uint32_t, uint64_t, float, uint32_t, float, int, int))hooks.at(build->belt_icon_at[which]))(dl, id, p, size, color, size * .0729f, 1, 0); }

// ---- what stands for the rest of the mod
struct Arms { std::string id; } static arms; static bool room = true; static std::vector<barrows::Barrow> all_barrows; static double load = 0; static std::set<std::string> installed{ "hand_tools.shovel", "hand_tools.chainsaw", "concrete.board_60_244", "concrete.board_60_244.2", "concrete.screed", "power.wire_end", "x.whatsit" };
static int dropped = 0;                                            // pieces that came out of the pocket or went in
namespace game {
const MLApi* ml = nullptr; const char* mod = ""; const GameBuild* B = nullptr;
bool Look(uintptr_t, float* a, float* b, float* c) { *a = *b = *c = 0; return foot; }
bool RemoveRock(uintptr_t, size_t) { if (arms.id.empty()) return false; arms.id.clear(); return true; }
}
namespace tools { bool Knows(const std::string& id) { return installed.count(id) != 0; } bool KnowsKind(const std::string& k) { for (const auto& i : installed) if (hand::KindOf(i) == k) return true; return false; } bool TakeUp(const char* id) { if (!room || !arms.id.empty() || !Knows(id)) return false; arms.id = id; dropped++; return true; } }
namespace barrows {
const std::vector<Barrow>& All() { return all_barrows; }
Stowed Stow() { for (size_t i = 0; i < all_barrows.size(); i++) if (all_barrows[i].held) { if (load > 0) return Stowed::LOADED; all_barrows.erase(all_barrows.begin() + (long)i); return Stowed::DONE; } return Stowed::NONE; }
uint32_t Add(const double at[3], double yaw, const hand::Load&) { if (!room) return 0; Barrow b; b.id = 1; b.at = { at[0], at[2] }; b.yaw = yaw; all_barrows.push_back(b); return 1; }
}
namespace host {
const char* const MOD = "dirttown_hand_tools"; const MLApi* ml = nullptr; std::string folder, home; uintptr_t site = 0; unsigned ticks = 0; double me[3] = {}; bool work_pressed = false, work_held = false, smooth_held = false, typing = false; hand::Store store;
void Rest() {} double Ground(double, double) { return 0; }
}
namespace escape { void Hold(bool, bool) {} bool Pressed() { return pressed.erase("Escape") != 0; } int Number() { return -1; } }
static void Log(const char*, const char* f, ...) { char s[600]; va_list v; va_start(v, f); vsnprintf(s, sizeof s, f, v); va_end(v); printf("  log: %s\n", s); }
static MLApi loader{}; static int refuse = -1;
static void Loader() {
    loader.version = 6; loader.Log = Log; loader.game = memory; loader.Toast = [](const char* s) { toast = s; }; loader.FreeMouse = [](const char*, int) {};
    loader.KeyPressed = [](const char*, const char* k) -> int { return (int)pressed.erase(k); }; loader.KeyHeld = [](const char*, const char*) { return 0; };
    loader.KeyName = [](const char*, const char* k, char* o, int n) { snprintf(o, (size_t)n, "%s", !strcmp(k, "hotbar menu") ? "Ctrl+`" : !strcmp(k, "next hotbar") ? "Shift+`" : "`"); return 1; };
    loader.Setting = [](const char*, const char* k, char* o, int n) { snprintf(o, (size_t)n, "%s", settings[k].c_str()); return 1; }; loader.SetSetting = [](const char*, const char* k, const char* v) { settings[k] = v; return 1; };
    loader.HookCall = [](const char*, uint32_t at, uint32_t to, void* fn, void** orig) -> int {
        if (refuse == 0) return 0;
        if (refuse > 0) refuse--;
        hooks[at] = fn; *orig = to == build->belt_set.rva ? (void*)Set : to == build->belt_list.rva ? (void*)List : to == build->belt_name.rva ? (void*)Word : (void*)Drawing; return 1;
    };
    loader.ImGui = [](MLImGui* g) { *g = {}; g->context = ImGui::GetCurrentContext(); g->scale = 1; g->alloc = [](size_t n, void*) { return malloc(n); }; g->free = [](void* p, void*) { free(p); }; g->font_black = font[0]; g->font_bold = font[1]; g->font_regular = font[2]; g->font_mono = font[3]; g->font_mono_bold = font[4]; return 1; };
    game::ml = host::ml = &loader;
}

// ---- a picture
static void Draw(const std::function<void()>& f) { ImGui::GetIO().DisplaySize = ImVec2(W, H); ImGui::GetIO().DeltaTime = 1 / 60.f; ImGui::NewFrame(); f(); ImGui::Render(); for (ImTextureData* t : ImGui::GetPlatformIO().Textures) if (t->Status != ImTextureStatus_OK) { if (t->Status == ImTextureStatus_WantDestroy) t->SetStatus(ImTextureStatus_Destroyed); else { t->SetTexID((ImTextureID)(intptr_t)t); t->SetStatus(ImTextureStatus_OK); } } }
static void Shot(const char* name, const std::function<void()>& f) {
    for (int i = 0; i < 4; i++) Draw(f); std::vector<float> px((size_t)W * H * 3, .45f);
    for (const ImDrawList* l : ImGui::GetDrawData()->CmdLists) for (const ImDrawCmd& m : l->CmdBuffer) {
        const auto* t = (const ImTextureData*)(intptr_t)m.GetTexID();
        for (unsigned i = 0; i + 2 < m.ElemCount; i += 3) {
            const ImDrawVert* v[3]; for (unsigned k = 0; k < 3; k++) v[k] = &l->VtxBuffer[(int)(l->IdxBuffer[(int)(m.IdxOffset + i + k)] + m.VtxOffset)];
            const auto cross = [](ImVec2 a, ImVec2 b, float x, float y) { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); }; const float area = cross(v[0]->pos, v[1]->pos, v[2]->pos.x, v[2]->pos.y); if (std::fabs(area) < 1e-6f) continue;
            const int x0 = std::max({ 0, (int)m.ClipRect.x, (int)std::floor(std::min({ v[0]->pos.x, v[1]->pos.x, v[2]->pos.x })) }), x1 = std::min({ W - 1, (int)m.ClipRect.z - 1, (int)std::ceil(std::max({ v[0]->pos.x, v[1]->pos.x, v[2]->pos.x })) }), y0 = std::max({ 0, (int)m.ClipRect.y, (int)std::floor(std::min({ v[0]->pos.y, v[1]->pos.y, v[2]->pos.y })) }), y1 = std::min({ H - 1, (int)m.ClipRect.w - 1, (int)std::ceil(std::max({ v[0]->pos.y, v[1]->pos.y, v[2]->pos.y })) });
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                float w[3]; for (int k = 0; k < 3; k++) w[k] = cross(v[(k + 1) % 3]->pos, v[(k + 2) % 3]->pos, (float)x + .5f, (float)y + .5f) / area; if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue;
                float c[4] = {}, u = 0, s = 0; for (int k = 0; k < 3; k++) { for (int q = 0; q < 4; q++) c[q] += w[k] * (float)(v[k]->col >> (8 * q) & 255) / 255; u += w[k] * v[k]->uv.x; s += w[k] * v[k]->uv.y; }
                if (t && t->Pixels) { const unsigned char* p = t->Pixels + ((size_t)std::clamp((int)(s * (float)t->Height), 0, t->Height - 1) * (size_t)t->Width + (size_t)std::clamp((int)(u * (float)t->Width), 0, t->Width - 1)) * (size_t)t->BytesPerPixel; c[3] *= (float)p[t->BytesPerPixel - 1] / 255; }
                float* o = &px[((size_t)y * W + (size_t)x) * 3]; for (int q = 0; q < 3; q++) o[q] = o[q] * (1 - c[3]) + c[q] * c[3];
            }
        }
    }
    FILE* out = fopen((std::string("build-test/screen/") + name + ".ppm").c_str(), "wb"); fprintf(out, "P6 %d %d 255\n", W, H); for (float p : px) fputc((int)(std::clamp(p, 0.f, 1.f) * 255), out); fclose(out);
}
static void GameStrip() {                                          // at the foot of the screen
    ImDrawList* dl = ImGui::GetBackgroundDrawList(); const std::vector<Row> rows = Strip(); const float w = 52; float x = W / 2.f - w * (float)rows.size() / 2 - 40, y = H - 70;
    dl->AddRectFilled(ImVec2(x - 8, y - 4), ImVec2(x + w * (float)rows.size() + 90, y + 54), 0x73100e0c, 6);
    for (const Row& r : rows) {
        float wide = w; const char* word = r.in_hand ? Name(r.shown, 0) : nullptr; if (word) wide += font[1]->CalcTextSizeA(16, 1e6f, 0, word).x;
        if (r.in_hand) dl->AddRectFilled(ImVec2(x, y - 8), ImVec2(x + wide, y + 46), 0xf5ffffff, 4);
        if (!r.in_hand) Icon(dl, r.shown, 1, ImVec2(x + w / 2, y + 26), 30, 0x96000000);
        Icon(dl, r.shown, r.in_hand ? 0 : 2, ImVec2(x + w / 2, y + 25), 30, r.in_hand ? 0xff111111 : 0xf5ffffff);
        if (word) dl->AddText(font[1], 16, ImVec2(x + w - 2, y + 14), 0xff111111, Name(r.shown, 1));
        const std::string n = std::to_string(r.number); dl->AddText(font[2], 12, ImVec2(x + 3, y - 4), r.in_hand ? 0xff111111 : 0xffcccccc, n.c_str());
        x += wide;
    }
}
static ImVec2 mouse(-1, -1); static bool down = false;
static void All() {
    ImGui::PushStyleColor(ImGuiCol_WindowBg, 0); ImGui::PushStyleColor(ImGuiCol_Border, 0); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18, 14)); ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    stash::Frame(host::site); hotbar::Frame(host::site); ImGui::PopStyleVar(2); ImGui::PopStyleColor(3); if (foot) GameStrip();
}
static void Click(float x, float y) { ImGuiIO& io = ImGui::GetIO(); io.AddMousePosEvent(x, y); Draw(All); io.AddMouseButtonEvent(0, true); Draw(All); io.AddMouseButtonEvent(0, false); Draw(All); Draw(All); }

// ---- the player
static void Step(int n = 1) {
    for (int i = 0; i < n; i++) {
        host::ticks++; bool pushes = false; for (const auto& b : all_barrows) pushes = pushes || b.held;
        const int carried = !arms.id.empty() || pushes ? 7 : -1; const tools::Carried it{ arms.id.c_str(), {}, 1 }; const tools::Carried* p = arms.id.empty() || arms.id == "rock" ? nullptr : &it;
        if (!hotbar::Tick(carried, p, false)) stash::Tick(carried, p);
    }
}
static void Key(int k) { toast.clear(); Press(k); Step(); Step(); }
static void Tap(const char* setting) { toast.clear(); pressed.insert(setting); Step(); Step(); }
static int Total(const std::string& kind) { int n = stash::Has(kind) + (hand::KindOf(arms.id) == kind); if (kind == "hand_tools.wheelbarrow") n += (int)all_barrows.size(); return n; }
static void Map(unsigned s = 1) { host::store.Close(); hotbar::Close(); host::home = "build-test/screen/profile" + std::to_string(s); host::site = Site(); host::ticks = 100; host::store.Open(host::home, "valley", ""); stash::Open(); hotbar::Open(); Step(70); }

static void Play(const GameBuild& b) {
    namespace fs = std::filesystem; const bool first = &b == &kBuilds[0]; const unsigned me = first ? 1 : 3; for (unsigned i : { me, me + 1 }) fs::remove_all("build-test/screen/profile" + std::to_string(i)); host::site = 0; Lay(b);
    settings = { { "store tools", "yes" } }; arms.id.clear(); all_barrows.clear(); load = 0; room = foot = true; refuse = -1; Belt() = 0;
    {   // what does not match leaves the game alone
        uint8_t& byte = memory[b.belt_icon.rva + 3]; byte ^= 1; CHECK(!game::HookStrip() && hooks.empty()); byte ^= 1;
        uint8_t& key = memory[b.belt_keys + 8 * 4 + 4]; key++; CHECK(!game::HookStrip() && hooks.empty()); key--;
        refuse = 6; CHECK(!game::HookStrip()); hotbar::Join(); CHECK(!hotbar::Works()); refuse = -1;
        if (hooks.count(b.belt_list_at)) { const auto s = Strip(); CHECK(s.size() == 8 && s[0].in_hand && s[1].shown == 8); }
        CHECK(game::HookStrip() && hooks.size() == 7); Run(b); hotbar::Join(); CHECK(hotbar::Works());
    }
    Map(me);
    {   // no hotbar: everything as the game has it
        Key(3); CHECK(Belt() == 4 && toast.empty()); const auto s = Strip(); CHECK(s.size() == 8 && s[2].in_hand && s[2].shown == 9 && !s[0].in_hand && !strcmp(Name(9, 0), "Drill"));
        Tap("next hotbar"); CHECK(toast == "No hotbar yet. Ctrl+` makes one" && Belt() == 4);
        Key(1); CHECK(Belt() == 0);
    }
    arms.id = "hand_tools.shovel"; Step(); Tap("tool list"); pressed.clear(); arms.id = "hand_tools.chainsaw"; Step(); Tap("tool list"); CHECK(arms.id.empty() && stash::Has("hand_tools.shovel") == 1 && stash::Has("hand_tools.chainsaw") == 1);
    arms.id = "concrete.board_60_244.2"; Step(); Tap("tool list"); arms.id = "x.whatsit"; Step(); Tap("tool list"); { barrows::Barrow w; w.held = true; all_barrows.push_back(w); } Tap("tool list"); CHECK(all_barrows.empty() && stash::Has("hand_tools.wheelbarrow") == 1);

    // ---- the menu, by mouse
    Tap("hotbar menu"); CHECK(hotbar::Busy()); Draw(All); if (first) Shot("1-the-games-own", All);
    { const int was = set_calls; Press(3); Step(2); CHECK(set_calls == was); }                                    // a number in the menu works no tool
    Click(495, 180); Step();                                       // + New
    if (first) Shot("2-new", All);
    const auto slots = [] { const auto s = Strip(); std::string t; for (const Row& r : s) t += r.shown < 0xE0 ? (char)('0' + r.shown - 5) : Name(r.shown, 0)[0] ? Name(r.shown, 0)[0] : '-'; return t; };
    const auto place = [](int i) { Click(362 + 79.4f * (float)i, 255); }; const auto game_row = [](int i) { Click(470, 383 + 27.f * (float)i); }; const auto tool_row = [](int i) { Click(800, 383 + 27.f * (float)i); };
    CHECK(slots() == "03451892");
    place(1); tool_row(0); place(4); tool_row(1); place(5); tool_row(4); place(6); game_row(10); place(7); tool_row(3); place(3); game_row(3); Step();
    CHECK(slots() == "0S47CW-W");
    Click(450, 320); for (int i = 0; i < 12; i++) { ImGui::GetIO().AddKeyEvent(ImGuiKey_Backspace, true); Draw(All); ImGui::GetIO().AddKeyEvent(ImGuiKey_Backspace, false); Draw(All); } ImGui::GetIO().AddInputCharactersUTF8("Digging 2 day"); Draw(All); Draw(All); Click(600, 700); Step();
    if (first) Shot("3-digging", All);
    Tap("hotbar menu"); CHECK(!hotbar::Busy());
    { std::string text, from; host::store.wait(); CHECK(hotbar::Works()); CHECK(hand::LoadSafely(host::home + "/hotbars.toml", &text, &from) && text.find("\"Digging 2 day\"") != std::string::npos && text.find("\"hand_tools.shovel\"") != std::string::npos && text.find("\"concrete") == std::string::npos); }

    // ---- and out in the field
    const char* const mine[] = { "hand_tools.shovel", "hand_tools.chainsaw", "concrete.board_60_244", "x.whatsit", "hand_tools.wheelbarrow" };
    const auto none_lost = [&] { for (const char* m : mine) if (Total(m) != 1) { printf("  %s: %d\n", m, Total(m)); return false; } return true; };
    const auto in_hand = [] { const auto s = Strip(); int k = 0; for (const Row& r : s) if (r.in_hand) k = k ? -1 : r.number; return k; };
    Key(3); CHECK(Belt() == 4 && arms.id.empty() && in_hand() == 3);
    Key(2); CHECK(Belt() == 0 && arms.id == "hand_tools.shovel" && in_hand() == 2 && none_lost()); if (first) Shot("4-shovel-in-hand", All);
    Key(5); CHECK(arms.id == "hand_tools.chainsaw" && in_hand() == 5 && none_lost());
    Key(4); CHECK(Belt() == 7 && arms.id.empty() && in_hand() == 4 && none_lost());
    Key(2); Key(2); CHECK(arms.id.empty() && Belt() == 0 && in_hand() == 1 && none_lost());      // once more puts it away
    Key(2); Key(1); CHECK(arms.id.empty() && Belt() == 0 && none_lost());
    { Key(3); const int was = set_calls; Key(3); CHECK(set_calls == was + 1 && Belt() == 4); }   // the game's own second press goes to the game: that is how the can changes its color
    Belt() = 5; Step(); CHECK(in_hand() == 0); Belt() = 7; Step(); CHECK(in_hand() == 4);        // from the game's wheel
    Key(7); CHECK(Belt() == 7 && toast.empty());                   // nothing is on it
    Key(6); CHECK(all_barrows.size() == 1 && none_lost()); all_barrows[0].held = true; Step(); CHECK(in_hand() == 6);
    load = .05; Key(2); CHECK(toast == "Empty the wheelbarrow first" && all_barrows.size() == 1 && arms.id.empty() && none_lost()); Key(3); CHECK(toast == "Empty the wheelbarrow first" && none_lost()); load = 0;
    Key(2); CHECK(all_barrows.empty() && arms.id == "hand_tools.shovel" && none_lost());
    arms.id.clear(); Step(); Key(2); CHECK(toast == "Shovel: you have none on you" && arms.id.empty() && Strip()[1].shown == 0xE1); if (first) Shot("5-shovel-left-behind", All);
    arms.id = "rock"; Step(); Key(5); CHECK(arms.id == "rock" && toast == "That is no tool, it can't be put away"); Key(3); CHECK(Belt() == 4 && arms.id == "rock"); arms.id.clear(); Step();
    Key(3); room = false; Key(5); CHECK(arms.id.empty() && Belt() == 4 && toast == "There is no room to take it out here" && Total("hand_tools.chainsaw") == 1); room = true;
    installed.erase("x.whatsit"); Step(); Key(8); CHECK(toast == "Whatsit: its mod is not installed" && Total("x.whatsit") == 1); installed.insert("x.whatsit"); Step(); Key(8); CHECK(arms.id == "x.whatsit");
    arms.id = "power.wire_end"; Step(); Key(3); CHECK(arms.id == "power.wire_end" && toast == "There is a line on it. Set it down instead"); arms.id.clear(); Step();
    settings["store tools"] = "no"; Step(61); Key(5); CHECK(toast == "Hand tools on a hotbar need \"store tools\" switched on" && arms.id.empty()); arms.id = "hand_tools.shovel"; Step(); Key(3); CHECK(Belt() == 4 && arms.id == "hand_tools.shovel"); arms.id.clear(); settings["store tools"] = "yes"; Step(61);
    foot = false; Press(5); CHECK(Belt() == 1); foot = true; Step(); CHECK(arms.id.empty());      // seated: whatever the game makes of it
    host::typing = true; Press(5); host::typing = false; Step(); CHECK(arms.id.empty());
    { const uintptr_t was = host::site; host::site = 0; Press(6); CHECK(Belt() == 8 && Strip()[1].shown == 8); host::site = was; Step(); }      // in multiplayer we are not there
    Tap("next hotbar"); CHECK(toast == "Keys 1 to 8 are the game's own"); Key(5); CHECK(Belt() == 1 && arms.id.empty() && slots() == "03451892");
    Tap("next hotbar"); CHECK(toast == "Hotbar: Digging 2 day" && slots() == "0S47CW-W");
    Map(me + 1); CHECK(slots() == "03451892"); Map(me); CHECK(slots() == "0S47CW-W");      // another player has their own, and ours come back from the file
    Tap("tool list"); Draw(All); if (first) Shot("6-tool-list", All); Tap("tool list"); CHECK(!stash::IsOpen());
    Tap("tool list"); Tap("hotbar menu"); CHECK(hotbar::Busy() && !stash::IsOpen()); Click(925, 325); if (first) Shot("7-delete", All); Click(880, 325); Step(); Tap("hotbar menu"); CHECK(slots() == "03451892");
    settings["store tools"] = "no"; Step(61); Tap("hotbar menu"); Click(495, 180); { const auto v = Strip(); CHECK(v.size() == 8 && v[3].shown == 10 && v[0].shown == 5); } if (first) Shot("8-switched-off", All); Tap("hotbar menu");
}
int main() {
    memory = (uint8_t*)mmap(nullptr, SIZE, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); Loader();
    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures; const char* FONTS[5] = { "/mnt/c/Windows/Fonts/ariblk.ttf", "/mnt/c/Windows/Fonts/arialbd.ttf", "/mnt/c/Windows/Fonts/arial.ttf", "/mnt/c/Windows/Fonts/cour.ttf", "/mnt/c/Windows/Fonts/courbd.ttf" };
    for (int i = 0; i < 5; i++) for (const char* f : { FONTS[i], "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" }) if (!font[i] && std::filesystem::exists(f)) font[i] = io.Fonts->AddFontFromFileTTF(f, 18); for (ImFont*& f : font) if (!f) f = io.Fonts->AddFontDefault();
    Shot("9-drawings", [] { MLImGui g; loader.ImGui(&g); paper::Begin(g); ImDrawList* dl = ImGui::GetBackgroundDrawList(); int n = 0;
        for (const char* id : { "shovel", "wheelbarrow", "chainsaw", "table_saw", "circular_saw", "hand_saw", "sledge", "hammer", "nail_gun", "drill", "screwdriver", "wrench", "cutter", "plier", "level", "tape", "rake", "broom", "trowel", "float", "screed", "striper", "paddle", "barrel", "cone", "street_light", "lamp", "signal", "sign", "scaffold", "insulator", "hydrant", "valve", "reel", "hose", "wire", "paint", "bag", "rebar", "board", "pipe", "box", "cabinet", "meter", "odd_thing" }) {
            const float x = 70 + 125.f * (float)(n % 10), y = 80 + 130.f * (float)(n / 10); n++; icons::Draw(dl, std::string("x.") + id, x, y, 60, 0xffffffff, 4.4f); icons::Draw(dl, std::string("x.") + id, x + 42, y + 20, 24, 0xffffffff, 1.75f); dl->AddText(font[2], 13, ImVec2(x - 30, y + 42), 0xffdddddd, id); } });
    for (const GameBuild& b : kBuilds) { printf("== %s\n", b.id); Play(b); }
    return Done();
}
