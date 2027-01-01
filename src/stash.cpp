#include "stash.h"
#include "escape.h"
#include "hotbar.h"
#include "hand/names.h"
#include "wheelbarrow.h"
#include "../third_party/modloader/paper.h"
#include <algorithm>
#include <cmath>

using namespace host;
namespace stash {
static const char* const KEY = "tool list", * const BARROW = "hand_tools.wheelbarrow";
constexpr unsigned LONG = 15;                                      // ticks the key is held to see the list with something in hand
static bool on = false, open = false, fresh = false, armed = false;
static unsigned since = 0;
static std::string wanted;                                         // was clicked. It is taken in the next tick, not while the picture is made

bool IsOpen() { return open; }
bool On() { return on; }
static void Show(bool yes) {
    if (yes == open) return;
    escape::Hold(yes, true); ml->FreeMouse(MOD, yes);
    open = fresh = yes; wanted.clear();
}
void Close() { Show(false); }
void Open() { Show(false); armed = false; }

static void Count(const std::string& tool, int by) {
    std::vector<hand::Stored> v = store.Away();
    const auto it = std::find_if(v.begin(), v.end(), [&](const hand::Stored& s) { return s.tool == tool; });
    if (it == v.end()) { if (by > 0) v.push_back({ tool, by }); }
    else if ((it->count += by) <= 0) v.erase(it);
    store.PutAway(v);
}
std::string Holds(const tools::Carried* it) {
    if (it) return it->id;
    return std::any_of(barrows::All().begin(), barrows::All().end(), [](const barrows::Barrow& b) { return b.held; }) ? BARROW : "";
}
int Has(const std::string& kind) { int n = 0; for (const hand::Stored& s : store.Away()) if (hand::KindOf(s.tool) == kind) n += s.count; return n; }
bool Installed(const std::string& kind) { return kind == BARROW || tools::KnowsKind(kind); }
bool PutAway(int carried, const tools::Carried* it, bool quiet) {
    if (!it) {
        const barrows::Stowed s = barrows::Stow();
        if (s == barrows::Stowed::DONE) { Count(BARROW, 1); if (!quiet) ml->Toast("Wheelbarrow put away"); return true; }
        ml->Toast(s == barrows::Stowed::LOADED ? "Empty the wheelbarrow first" : "That is no tool, it can't be put away");
        return false;
    }
    if (hand::Tied(it->id)) { ml->Toast("There is a line on it. Set it down instead"); return false; }
    const std::string id = it->id;
    if (!game::RemoveRock(site, (size_t)carried)) return false;
    Count(id, 1);
    if (!quiet) ml->Toast((hand::TitleOf(id) + " put away").c_str());
    return true;
}
static bool Wheel() {                                              // stands before the player, where there is room
    float heading, yaw, look;
    if (!game::Look(site, &heading, &yaw, &look)) return false;
    for (const double side : { 0., .6, -.6, 1.2, -1.2, 2., -2., 3.1 }) {
        const double t = -yaw - 3.14159265 + side, x = me[0] + std::sin(t) * 1.5, z = me[2] + std::cos(t) * 1.5, g = Ground(x, z);
        const double at[3] = { x, g + barrows::SIZE.y + .015, z };
        if (std::isfinite(g) && std::fabs(g - me[1]) < 2 && barrows::Add(at, t, {})) return true;
    }
    return false;
}
static bool TakeOut(const std::string& id, int carried, const tools::Carried* it, bool quiet = false) {
    if (carried >= 0 && !PutAway(carried, it, quiet)) return false;
    if (id == BARROW ? Wheel() : tools::TakeUp(id.c_str())) { Count(id, -1); return true; }
    ml->Toast("There is no room to take it out here");
    return false;
}
bool Take(const std::string& kind, int carried, const tools::Carried* it) {
    for (const hand::Stored& s : store.Away()) if (s.count > 0 && hand::KindOf(s.tool) == kind && (s.tool == BARROW || tools::Knows(s.tool))) return TakeOut(s.tool, carried, it, true);
    return false;
}
void Tick(int carried, const tools::Carried* it) {
    const bool pressed = ml->KeyPressed(MOD, KEY) != 0, held = ml->KeyHeld(MOD, KEY) != 0;
    if (ticks % 60 == 0 || ticks < 80) { char s[16] = ""; on = ml->Setting(MOD, "store tools", s, sizeof s) && (!_stricmp(s, "yes") || !_stricmp(s, "on") || !_stricmp(s, "true") || !strcmp(s, "1")); }
    if (hotbar::Busy()) { armed = false; Show(false); return; }      // its keys may hold ours
    float heading, yaw, look;
    if (!on || !game::Look(site, &heading, &yaw, &look)) { Show(false); armed = false; return; }
    if (open) {
        Rest();                                                    // what is typed or clicked in the list works no tool
        if (pressed) { Show(false); return; }
        if (wanted.empty()) return;
        const std::string id = wanted;
        Show(false);
        TakeOut(id, carried, it);
        return;
    }
    if (typing) { armed = false; return; }
    if (pressed) { armed = true; since = ticks; }
    if (!armed) return;
    if (held && ticks - since < LONG) return;                      // a tap or more
    armed = false;
    if (held || carried < 0) Show(true); else PutAway(carried, it);
}

// ---- the list
static void Hotbars() {                                            // the way to them for who does not know their key
    const float k = paper::S();
    ImGui::Dummy(ImVec2(0, 4 * k));
    if (hotbar::Works() && paper::Button("Hotbars", ImVec2(0, 0), false)) { Show(false); hotbar::Show(); }
    ImGui::Dummy(ImVec2(0, 4 * k));
}
static bool Sheet() {
    const std::vector<hand::Stored> all = store.Away();
    const float k = paper::S();
    paper::Sheet();
    bool close = paper::Title("Tools on you", "Close it");
    if (all.empty()) {
        char key[24] = "";
        ml->KeyName(MOD, KEY, key, sizeof key);
        paper::Note((std::string("Nothing put away yet. Take a tool in your hands and press ") + key + ".").c_str());
        Hotbars();
        return close;
    }
    const int number = escape::Number();
    const float row = 34 * k, high = row * (float)std::min<size_t>(all.size(), 14);
    ImGui::BeginChild("##list", ImVec2(0, high + 2 * k));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (size_t i = 0; i < all.size(); i++) {
        const hand::Stored& s = all[i];
        const bool there = s.tool == BARROW || tools::Knows(s.tool);
        const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + ImGui::GetContentRegionAvail().x, a.y + row);
        ImGui::PushID((int)i);
        const bool click = ImGui::InvisibleButton("##tool", ImVec2(b.x - a.x, row)) && there;
        const bool over = there && ImGui::IsItemHovered();
        ImGui::PopID();
        if (over) dl->AddRectFilled(a, b, paper::Col(paper::kRed, .14f));
        dl->AddLine(ImVec2(a.x, b.y - 1), ImVec2(b.x, b.y - 1), paper::Col(paper::kRule, .6f));
        const auto text = [&](ImFont* font, float size, float x, ImU32 color, const std::string& t, bool right = false) {
            paper::Font f(font, size);
            const ImVec2 is = ImGui::CalcTextSize(t.c_str());
            dl->AddText(ImVec2(right ? x - is.x : x, a.y + (row - is.y) / 2), color, t.c_str());
            return is.x;
        };
        const ImU32 ink = there ? paper::kInk : paper::kMuted;
        if (i < 9) text(paper::fMonoBold, paper::kMono, a.x + 8 * k, over ? paper::kRed : paper::kMuted, std::to_string(i + 1));
        const float wide = text(paper::fBold, paper::kLabel, a.x + 34 * k, ink, hand::TitleOf(s.tool));
        text(paper::fLabel, paper::kSmall, a.x + 46 * k + wide, paper::kMuted, there ? hand::OwnerOf(s.tool) : hand::OwnerOf(s.tool) + ", not installed");
        if (s.count > 1) text(paper::fMonoBold, paper::kMono, b.x - 10 * k, ink, "x" + std::to_string(s.count), true);
        if (click || (there && number == (int)i + 1)) wanted = s.tool;
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::Dummy(ImVec2(0, 4 * k));
    paper::Dim("Click one or press its number, and it is in your hands");
    Hotbars();
    return close;
}
void Frame(uintptr_t s) {
    MLImGui g;
    if (!open || !site || s != site || !ml->ImGui(&g)) return;
    paper::Begin(g);
    ImGui::SetNextFrameWantCaptureKeyboard(true);                  // or a letter works the game as well
    const float k = paper::S();
    const ImVec2 all = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(std::min(460 * k, all.x - 40 * k), 0), ImGuiCond_Always);
    if (fresh) { ImGui::SetNextWindowPos(ImVec2(all.x * .5f, all.y * .16f), ImGuiCond_Always, ImVec2(.5f, 0)); ImGui::SetNextWindowFocus(); fresh = false; }
    bool close = false;
    if (ImGui::Begin("##hand_tools_list", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        close = Sheet();
        paper::KeepOnScreen();
    }
    ImGui::End();
    if (escape::Pressed() || close) Show(false);
}
}
