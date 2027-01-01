#include "hotbar.h"
#include "escape.h"
#include "hand/bar.h"
#include "hand/file.h"
#include "hand/names.h"
#include "icons.h"
#include "stash.h"
#include "../third_party/modloader/paper.h"
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <mutex>

using namespace host;
namespace hotbar {
static const char* const MENU = "hotbar menu", * const NEXT = "next hotbar";
constexpr unsigned SETTLED = 75;
static hand::Bars bars;
static std::string from;                                           // the file they came out of
static bool works = false, open = false, fresh = false, busy = false, ready = false;      // ready: what we draw with is known
static int asked = 0;                                              // the key, 1 to 8. It is done in the next tick, not while the game reads its keys
static std::string held;                                           // the tool of ours in the hands. "": none
static game::Strip strip; static std::string names[hand::KEYS]; static bool away[hand::KEYS] = {};      // away: not on the player just now

// ---- the file
static std::atomic<bool> failed{ false }; static std::mutex lock; static std::string said;
static void Save() {
    if (from.empty()) return;
    store.later([file = from, text = bars.Print()] {
        std::string why; const bool ok = hand::SaveSafely(file, text, &why);
        if (!failed.exchange(!ok) && !ok) { const std::lock_guard<std::mutex> l(lock); said = "the hotbars were not saved: " + why; }
    });
}
static void Hear() {
    std::string s; { const std::lock_guard<std::mutex> l(lock); s.swap(said); }
    if (!s.empty()) { ml->Log(MOD, "%s", s.c_str()); ml->Toast("Your hotbars could not be saved"); }
}
void Open() {
    Close(); asked = 0; held.clear();
    const std::string file = home.empty() ? "" : home + "/hotbars.toml";
    if (file == from && !file.empty()) return;                     // the same player: what we have is the latest
    bars = {}; from = file; failed = false;
    std::string text, which, why;
    if (file.empty()) return;
    if (hand::LoadSafely(file, &text, &which)) { if (bars.Read(text, &why)) return; ml->Log(MOD, "the hotbars could not be read: %s", why.c_str()); }
    else if (std::error_code e; !std::filesystem::exists(std::filesystem::path(std::u8string(file.begin(), file.end())), e)) return;
    else ml->Log(MOD, "the file of the hotbars is damaged, and so are its copies");
    hand::Aside(file);
}

// ---- what the game asks us
static std::string KeyName(const char* setting) { char s[32] = ""; ml->KeyName(MOD, setting, s, sizeof s); return s; }
static bool OnFoot() { float h, y, l; return game::Look(site, &h, &y, &l); }
static int Key(uintptr_t s, int tool, int key) {
    if (!site || s != site) return tool;
    if (open) return -1;
    const hand::Bar* b = bars.Now();
    if (!b || ticks < SETTLED || typing || !OnFoot()) return tool;
    if (const hand::GameItem* g = hand::GameItemOf(b->on[(size_t)key - 1]); g && (held.empty() || !stash::On())) return g->tool;
    asked = key;
    return -1;
}
static bool Fill(game::Strip* out) { if (!site || !bars.Now() || ticks < SETTLED) return false; *out = strip; return true; }
static uint32_t Pale(uint32_t color, bool pale) { return pale ? (color & 0xFFFFFF) | (color >> 24) * 2 / 5 << 24 : color; }
static void Icon(void* dl, int place, float x, float y, float size, uint32_t color, float line) {
    if (const hand::Bar* b = bars.Now(); b && ready) icons::Draw((ImDrawList*)dl, b->on[(size_t)place], x, y, size, Pale(color, away[place]), line);
}
void Join() { works = game::UseStrip({ Key, Fill, Icon }); }
bool Works() { return works; }

static void Refresh() {                                            // what the strip shows until the next tick
    const hand::Bar* b = bars.Now(); if (!b) return;
    const int belt = game::ToolOf(site);
    strip.in_hand = hand::InHand(*b, belt, held);
    for (int i = 0; i < hand::KEYS; i++) {
        const std::string& on = b->on[(size_t)i]; const hand::GameItem* g = hand::GameItemOf(on);
        names[i] = g || on.empty() ? "" : hand::TitleOf(on);
        strip.at[i] = { g ? g->tool : -1, names[i].c_str() };
        away[i] = !g && !on.empty() && hand::KindOf(held) != on && !(stash::On() && stash::Installed(on) && stash::Has(on) > 0);
        if (g && i == strip.in_hand && held.empty()) strip.at[i].tool = belt;      // the other one of a pair, by the game's own key for that
    }
}

// ---- a key
static bool Do(int key, int carried, const tools::Carried* it) {
    const std::string on = bars.Now()->on[(size_t)key];
    const hand::Pocket p{ stash::On(), stash::Has(on) > 0, stash::Installed(on) };
    switch (hand::Pressed(*bars.Now(), key, held, p)) {
    case hand::Press::NOTHING: return false;
    case hand::Press::GAME:
        if (!held.empty() && p.on && !stash::PutAway(carried, it, true)) return false;
        game::TakeTool(site, hand::GameItemOf(on)->tool);
        return true;
    case hand::Press::AWAY: return stash::PutAway(carried, it, true);
    case hand::Press::TAKE: {
        if (carried >= 0 && !stash::PutAway(carried, it, true)) return false;
        const int was = game::ToolOf(site);
        if (was) game::TakeTool(site, 0);
        if (!stash::Take(on, -1, nullptr) && was) game::TakeTool(site, was);
        return true;
    }
    case hand::Press::NOT_HERE: ml->Toast((hand::TitleOf(on) + ": you have none on you").c_str()); return false;
    case hand::Press::NOT_INSTALLED: ml->Toast((hand::TitleOf(on) + ": its mod is not installed").c_str()); return false;
    case hand::Press::OFF: ml->Toast("Hand tools on a hotbar need \"store tools\" switched on"); return false;
    }
    return false;
}
static void Say() { ml->Toast(bars.Now() ? ("Hotbar: " + bars.Now()->name).c_str() : "Keys 1 to 8 are the game's own"); }
bool Busy() { return open || busy; }
bool Tick(int carried, const tools::Carried* it, bool aims) {
    const bool menu = ml->KeyPressed(MOD, MENU) != 0, next = ml->KeyPressed(MOD, NEXT) != 0;      // asked always, or one pressed long ago counts later
    busy = menu || next;
    const int key = std::exchange(asked, 0);
    Hear();
    if (ticks % 300 == 0 && failed) Save();
    if (!works) { if (busy && OnFoot() && !typing) ml->Toast("There are no hotbars in this version of the game"); return false; }
    held = stash::Holds(it);
    const bool foot = OnFoot();
    if (open) { Rest(); if (menu || !foot) Close(); Refresh(); return false; }
    bool changed = false;
    if (foot && !typing) {
        if (menu) { stash::Close(); Show(); }
        else if (next && !stash::IsOpen()) {
            if (bars.All().empty()) ml->Toast(("No hotbar yet. " + KeyName(MENU) + " makes one").c_str());
            else { bars.Next(); Save(); Say(); }
        } else if (key && bars.Now() && !aims) changed = Do(key - 1, carried, it);
    }
    if (changed) held = "";                                        // looked at again in the next tick
    Refresh();
    return changed;
}

// ---- the menu
static int picked = 0, naming = -1; static char name[64] = ""; static bool sure = false;
void Show() {
    if (open || !works) return;
    escape::Hold(true); ml->FreeMouse(MOD, 1);
    open = fresh = true; naming = -1; sure = false; picked = 0;
}
static void Changed() { Save(); Refresh(); sure = false; }
static void Named() {                                              // what stands in the box is its name now
    if (naming < 0 || naming != bars.Active()) return;
    const std::string was = bars.Now()->name, is = bars.Rename(naming, name);
    snprintf(name, sizeof name, "%s", is.c_str());
    if (is != was) Changed();
}
void Close() {
    if (!open) return;
    Named();
    escape::Hold(false); ml->FreeMouse(MOD, 0);
    open = false;
}
static bool Keep(char* text, size_t n) {                           // the game takes the keyboard away from a box while one types. It gets it back, with the letter that was lost
    ImGuiContext& g = *ImGui::GetCurrentContext(); static ImGuiID at = 0; static int when = 0; static bool back = false; const ImGuiID id = ImGui::GetItemID();
    if (ImGui::IsItemActive()) { if (back) if (ImGuiInputTextState* s = ImGui::GetInputTextState(id)) s->ReloadUserBufAndMoveToEnd(); back = false; at = id; when = g.FrameCount; return false; }
    if (at != id || when != g.FrameCount - 1) return false;
    at = 0; ImGuiWindow* ours = ImGui::GetCurrentWindow()->RootWindow;
    if (!g.NavWindow || g.NavWindow->RootWindow == ours || ImGui::IsMouseClicked(0) || ImGui::IsMouseClicked(1)) return false;
    for (const ImWchar c : g.IO.InputQueueCharacters) if (const size_t k = strlen(text); c >= 32 && c < 127 && k + 1 < n) { text[k] = (char)c; text[k + 1] = 0; }
    ImGui::FocusWindow(ours); ImGui::ActivateItemByID(id); g.NavNextActivateFlags = ImGuiActivateFlags_PreferInput | ImGuiActivateFlags_TryToPreserveState; return back = true;
}
static std::string Fit(std::string s, float w) {                   // in the font that is on
    if (ImGui::CalcTextSize(s.c_str()).x <= w) return s;
    while (!s.empty() && ImGui::CalcTextSize((s + "..").c_str()).x > w) { do s.pop_back(); while (!s.empty() && ((unsigned char)s.back() & 0xC0) == 0x80); }
    return s + "..";
}
static void Tabs() {
    const float k = paper::S(), gap = 6 * k, right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    int use = -2; bool first = true;
    const auto tab = [&](const char* text, bool on) {
        if (!first) { ImGui::SameLine(0, gap); if (ImGui::GetCursorScreenPos().x + paper::ButtonW(text) > right) ImGui::NewLine(); }
        first = false; return paper::Button(text, ImVec2(0, 0), on);
    };
    ImGui::PushID("tabs");
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(gap, gap));
    if (tab("The game's own", bars.Active() < 0)) use = -1;
    for (int i = 0; i < (int)bars.All().size(); i++) { ImGui::PushID(i); if (tab(bars.All()[(size_t)i].name.c_str(), bars.Active() == i)) use = i; ImGui::PopID(); }
    if (tab("+ New", false)) use = bars.New();
    ImGui::PopStyleVar(); ImGui::PopID();
    if (use > -2 && use != bars.Active()) { bars.Use(use); picked = 0; naming = -1; Changed(); }
}
static void Places() {                                             // the eight of them, as they will stand at the foot of the screen
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, gap = 5 * k, pad = 7 * k, w = (full - 2 * pad - 7 * gap) / 8, h = 78 * k;
    ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 at = ImGui::GetCursorScreenPos(); const hand::Bar* b = bars.Now();
    dl->AddRectFilled(at, ImVec2(at.x + full, at.y + h + 2 * pad), IM_COL32(34, 30, 24, 235), 4 * k);
    for (int i = 0; i < hand::KEYS; i++) {
        const ImVec2 p(at.x + pad + (float)i * (w + gap), at.y + pad), q(p.x + w, p.y + h);
        std::string on, title; bool pale = false;
        if (b) { on = b->on[(size_t)i]; const hand::GameItem* g = hand::GameItemOf(on); title = g ? g->title : on.empty() ? "" : hand::TitleOf(on); pale = away[i]; }
        else for (const hand::GameItem& g : hand::GAME_ITEMS) if (g.key == i + 1) { if (on.empty()) on = g.id; title += (title.empty() ? "" : ", ") + std::string(g.title); }
        ImGui::SetCursorScreenPos(p); ImGui::PushID(i);
        const bool click = ImGui::InvisibleButton("##place", ImVec2(w, h)) && b, over = ImGui::IsItemHovered(), now = b && picked == i; ImGui::PopID();
        if (click) picked = i;
        if (over && !title.empty()) { paper::Font f(paper::fLabel, paper::kSmall); const char* more = !pale ? "" : !stash::On() ? "\nNeeds \"store tools\" switched on" : stash::Installed(on) ? "\nYou have none on you" : "\nIts mod is not installed"; ImGui::SetTooltip("%s%s", title.c_str(), more); }
        if (now) dl->AddRectFilled(p, q, paper::kPaperTop, 3 * k); else dl->AddRectFilled(p, q, IM_COL32(255, 255, 255, over && b ? 34 : 14), 3 * k);
        const ImU32 ink = now ? paper::kInk : IM_COL32(245, 240, 225, 255);
        { paper::Font f(paper::fMonoBold, paper::kSmall); dl->AddText(ImVec2(p.x + 5 * k, p.y + 3 * k), now ? paper::kRed : IM_COL32(200, 190, 165, 255), std::to_string(i + 1).c_str()); }
        icons::Draw(dl, on, p.x + w / 2, p.y + 34 * k, 30 * k, Pale(ink, pale), 2.1f * k);
        paper::Font f(paper::fLabel, 11.5f); const std::string t = Fit(title, w - 6 * k); const ImVec2 is = ImGui::CalcTextSize(t.c_str());
        dl->AddText(ImVec2(p.x + (w - is.x) / 2, q.y - is.y - 5 * k), Pale(ink, pale), t.c_str());
    }
    ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + h + 2 * pad)); ImGui::Dummy(ImVec2(full, 4 * k));
}
static bool Row(const std::string& kind, const std::string& title, const std::string& note, bool on) {
    const float k = paper::S(), h = 27 * k, w = ImGui::GetContentRegionAvail().x; ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + w, a.y + h);
    const bool click = ImGui::InvisibleButton(("##" + kind).c_str(), ImVec2(w, h)), over = ImGui::IsItemHovered();
    if (on) dl->AddRectFilled(a, b, paper::Col(paper::kInk, .12f)); else if (over) dl->AddRectFilled(a, b, paper::Col(paper::kRed, .14f));
    dl->AddLine(ImVec2(a.x, b.y - 1), ImVec2(b.x, b.y - 1), paper::Col(paper::kRule, .6f));
    icons::Draw(dl, kind, a.x + 15 * k, a.y + h / 2, 18 * k, paper::kInk, 1.5f * k);
    float room = w - 42 * k;
    { paper::Font f(paper::fLabel, paper::kSmall); const ImVec2 is = ImGui::CalcTextSize(note.c_str()); dl->AddText(ImVec2(b.x - is.x - 7 * k, a.y + (h - is.y) / 2), paper::kMuted, note.c_str()); room -= is.x; }
    paper::Font f(paper::fBold, paper::kLabel * .9f); const std::string t = Fit(title, room); dl->AddText(ImVec2(a.x + 32 * k, a.y + (h - ImGui::CalcTextSize(t.c_str()).y) / 2), paper::kInk, t.c_str());
    return click;
}
struct Choice { std::string kind; int count; bool in_hands; };
static std::vector<Choice> OnYou() {                               // each kind once, and what is in the hands first
    std::vector<Choice> v;
    if (!held.empty() && !hand::Tied(held)) v.push_back({ hand::KindOf(held), 1, true });
    for (const hand::Stored& s : store.Away()) {
        const std::string kind = hand::KindOf(s.tool); const auto it = std::find_if(v.begin(), v.end(), [&](const Choice& c) { return c.kind == kind; });
        if (it == v.end()) v.push_back({ kind, s.count, false }); else it->count += s.count;
    }
    return v;
}
static void Choices() {
    const float k = paper::S(), full = ImGui::GetContentRegionAvail().x, gap = 16 * k, w = (full - gap) / 2, h = 27 * k * 11 + 2;
    const int bar = bars.Active(); const std::string now = bars.Now()->on[(size_t)picked]; std::string put; bool click = false;
    const auto row = [&](const std::string& kind, const std::string& title, const std::string& note) { if (Row(kind, title, note, now == kind)) { put = kind; click = true; } };
    const ImVec2 at = ImGui::GetCursorScreenPos(); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::BeginChild("##game", ImVec2(w, h));
    for (const hand::GameItem& g : hand::GAME_ITEMS) row(g.id, g.title, "");
    row("", "Nothing", "");
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(at.x + w + gap, at.y));
    ImGui::BeginChild("##on_you", ImVec2(w, h));
    const std::vector<Choice> all = stash::On() ? OnYou() : std::vector<Choice>{};
    for (const Choice& c : all) row(c.kind, hand::TitleOf(c.kind), c.in_hands ? "in your hands" : c.count > 1 ? "x" + std::to_string(c.count) : hand::OwnerOf(c.kind));
    ImGui::PopStyleVar();
    if (!stash::On()) {
        paper::Note("Hand tools can go here as well: the ones you carry on you. For that, putting tools away has to be switched on.");
        ImGui::Dummy(ImVec2(0, 4 * k));
        if (paper::Button("Switch it on", ImVec2(0, 0), false)) { ml->SetSetting(MOD, "store tools", "yes"); ml->Toast("Tools can be put away on you now"); }
    } else if (all.empty()) paper::Note(("No tool on you yet. Take one in your hands, and it is listed here. " + KeyName("tool list") + " puts it away.").c_str());
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(at.x, at.y + h)); ImGui::Dummy(ImVec2(full, 2 * k));
    if (click && put != now) { bars.Put(bar, picked, put); Changed(); }
}
static void Name() {
    const float k = paper::S(); const int i = bars.Active();
    if (naming != i) { naming = i; snprintf(name, sizeof name, "%s", bars.Now()->name.c_str()); }
    { paper::Font f(paper::fBold, paper::kLabel); ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Name"); }
    ImGui::SameLine(0, 10 * k);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, paper::Col(paper::kInk, .08f)); ImGui::SetNextItemWidth(250 * k);
    bool done; { paper::Font f(paper::fMonoBold, 16); ImGui::InputText("##name", name, 25); done = ImGui::IsItemDeactivated(); if (Keep(name, 25)) done = false; }
    ImGui::PopStyleColor();
    if (done) Named();
    const char* text = sure ? "Really delete it" : "Delete";
    ImGui::SameLine(); ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - paper::ButtonW(text));
    if (paper::Button(text, ImVec2(0, 0), sure)) { if (sure) { bars.Delete(i); naming = -1; Changed(); } else sure = true; }
}
static bool Sheet() {
    const float k = paper::S();
    paper::Sheet();
    const bool close = paper::Title("Hotbars", "Close it");
    ImGui::Dummy(ImVec2(0, 2 * k)); Tabs(); ImGui::Dummy(ImVec2(0, 4 * k)); Places();
    if (!ImGui::GetIO().WantTextInput) for (int i = 0; i < hand::KEYS; i++) if (ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_1 + i), false)) picked = i;
    if (!bars.Now()) paper::Note("These are the keys 1 to 8 as the game has them, and nothing changes them. Press New for a hotbar of your own: put the game's things and your hand tools on it as you like, and come back here whenever you want.");
    else {
        Name(); if (!bars.Now()) return close;
        paper::Sub(("On key " + std::to_string(picked + 1)).c_str()); Choices();
        paper::Dim("Click a place above, then what goes on it");
    }
    if (const std::string key = KeyName(NEXT); !key.empty()) paper::Dim((key + " goes to the next hotbar while you walk").c_str());
    ImGui::Dummy(ImVec2(0, 4 * k));
    return close;
}
void Frame(uintptr_t s) {
    MLImGui g;
    if (!site || s != site || (!open && !bars.Now()) || !ml->ImGui(&g)) return;
    paper::Begin(g); ready = true;                                 // the strip is drawn with it too
    if (!open) return;
    ImGui::SetNextFrameWantCaptureKeyboard(true);                  // or a letter works the game as well
    const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(std::min(680 * k, all.x - 40 * k), 0), ImGuiCond_Always);
    if (fresh) { ImGui::SetNextWindowPos(ImVec2(all.x * .5f, all.y * .12f), ImGuiCond_Always, ImVec2(.5f, 0)); ImGui::SetNextWindowFocus(); fresh = false; }
    bool close = false;
    if (ImGui::Begin("##hand_tools_hotbars", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) { close = Sheet(); paper::KeepOnScreen(); }
    ImGui::End();
    if (escape::Pressed() || close) Close();
}
}
