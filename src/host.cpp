#include "hand/writer.h"
#include "host.h"
#include "../third_party/planner/planner.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <vector>
#include <windows.h>

namespace fs = std::filesystem;
namespace host {
const char* const MOD = "dirttown_hand_tools";
static const char* const DATA = "hand_tools";                     // the saves keep the name they always had
const MLApi* ml = nullptr;
std::string folder, home;
uintptr_t site = 0;
unsigned ticks = 0;
double me[3] = {};
bool work_pressed = false, work_held = false, smooth_held = false, typing = false;
hand::Store store;
static hand::Writer& writer = *new hand::Writer;                   // files are written on a thread of their own

struct GameLand : hand::Land {
    bool Get(double x, double z, hand::Layer out[4], float* base) override {
        game::Layer l[4];
        if (!game::Cell(site, x, z, l, base)) return false;
        for (int i = 0; i < 4; i++) out[i] = { l[i].material, l[i].extra, l[i].thick };
        return true;
    }
    bool Set(double x, double z, const hand::Layer in[4]) override {
        game::Layer l[4];
        for (int i = 0; i < 4; i++) l[i] = { in[i].material, in[i].extra, in[i].thick };
        return game::SetCell(site, x, z, l);
    }
};
static GameLand ground;
hand::Land& land = ground;

struct Waiting { game::Half half; float kg; double at[3]; float yaw; int tries; };
static std::vector<Waiting> waiting;

// ---- where our files are: <the player's folder>/hand_tools
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
static std::string Profile() {                                     // while no save names it: the one played in last
    std::error_code e;
    wchar_t roaming[MAX_PATH] = L"";
    GetEnvironmentVariableW(L"APPDATA", roaming, MAX_PATH);
    std::string best;
    fs::file_time_type last{};
    if (!*roaming) return best;
    for (const auto& d : fs::directory_iterator(fs::path(roaming) / "Dirt Town", e)) {
        const std::string n = S(d.path().filename());
        if (!d.is_directory(e) || n.empty() || n.find_first_not_of("0123456789") != std::string::npos) continue;
        const auto t = fs::last_write_time(d.path(), e);
        if (best.empty() || t > last) { last = t; best = S(d.path() / DATA); }
    }
    return best;
}

std::vector<hand::Kept> Open(uintptr_t s, const std::string& map, const std::string& save) {
    site = s; ticks = 0; waiting.clear();
    ground.cell = game::CellSize(site);
    if (!(ground.cell > 0)) ground.cell = .25f;
    for (int i = 0; i < hand::KIND_COUNT; i++) ground.number[i] = game::Material(site, hand::KINDS[i].name);
    home = save.empty() ? Profile() : S(P(save).parent_path().parent_path() / DATA);
    store.later = [](hand::Store::Job job) { writer.Add(std::move(job)); }; store.wait = [] { writer.Wait(); };
    store.Close();
    if (home.empty()) ml->Log(MOD, "the player's folder was not found: what lies in the wheelbarrows is not saved");
    return store.Open(home, map, save);
}
static uint64_t rests = 0;                                         // when a mod last said that its window has the keyboard
void Rest() { rests = GetTickCount64(); }
void Keys() {                                                      // always, so that a key pressed a minute ago does not count now
    work_pressed = ml->KeyPressed(MOD, "work") != 0;
    work_held = ml->KeyHeld(MOD, "work") != 0;
    smooth_held = ml->KeyHeld(MOD, "smooth") != 0;
    const PlannerApi* planner = PlannerBind();                     // its drawing board takes the same keys. Null when it is not installed
    typing = (planner && planner->IsOpen()) || GetTickCount64() - rests < 150;
    if (typing) work_pressed = work_held = smooth_held = false;
}
double Number(const char* setting, double least, double most, double otherwise) {
    char s[64] = "";
    if (!ml->Setting(MOD, setting, s, sizeof s)) return otherwise;
    char* end = s;
    const double v = strtod(s, &end);
    return end == s || !std::isfinite(v) ? otherwise : std::clamp(v, least, most);
}
double Ground(double x, double z) { return game::Ground(site, x, z); }
int Model(const char* file) {
    const int m = game::LoadModel(site, (folder + "hand_tools_models/" + file).c_str());
    if (m < 0) ml->Log(MOD, "the model %s did not load", file);
    return m;
}
void Card(const char* title, const char* state, const char* work, const char* smooth, const char* hint) {
    char key[2][24] = {};
    ml->KeyName(MOD, "work", key[0], sizeof key[0]);
    ml->KeyName(MOD, "smooth", key[1], sizeof key[1]);
    MLCard c{};
    c.title = title; c.state = state; c.hint = hint;
    if (work) { c.key[c.keys] = key[0]; c.what[c.keys++] = work; }
    if (smooth) { c.key[c.keys] = key[1]; c.what[c.keys++] = smooth; }
    ml->Card(&c);
}

// ---- loose things
static bool Try(Waiting& w) {
    const double at[3] = { w.at[0], w.at[1] + .05 * w.tries, w.at[2] };
    w.tries = std::min(w.tries + 1, 40);
    return game::AddPiece(site, w.half, w.kg, at, w.yaw);
}
void PutLoose(const game::Half& half, float kg, const double at[3], double yaw) {
    Waiting w{ half, kg, { at[0], at[1], at[2] }, (float)yaw, 0 };
    if (!Try(w)) waiting.push_back(w);
}
void PutWaiting() { std::erase_if(waiting, Try); }
int Find(const game::Half& half, const double at[3], double within) {
    int best = -1;
    std::vector<size_t> pieces;
    game::Pieces(site, &pieces);
    for (const size_t i : pieces) {
        Pose p;
        if (!game::IsPiece(site, i, half) || !game::RockAt(site, i, &p)) continue;
        const double d = std::hypot(p.at[0] - at[0], p.at[2] - at[2]);
        if (d < within) { within = d; best = (int)i; }
    }
    return best;
}
// The game lifts only what is before one's chest, and does not say which way that is. So all ways round are tried, at two heights
bool TakeUp(const game::Half& half, float kg, const float* toward) {
    constexpr double PI = 3.14159265358979;
    float heading, yaw, pitch;
    if (!site || !game::Look(site, &heading, &yaw, &pitch) || game::Carried(site) >= 0) return false;
    for (int k = 0; k < 24; k++) {
        const int side = (k % 12 + 1) / 2 * (k % 2 ? 1 : -1);
        const double t = (toward ? *toward : -yaw - PI) + side * PI / 6;
        const double at[3] = { me[0] + std::sin(t) * .6, me[1] + (k < 12 ? .1 : -.4), me[2] + std::cos(t) * .6 };
        if (!game::AddPiece(site, half, kg, at, 0.f)) continue;
        const size_t last = game::Rocks(site) - 1;
        if (game::LiftThis(site, last, me)) return true;
        game::RemoveRock(site, last);
    }
    ml->Log(MOD, "nothing taken up at %.2f %.2f %.2f, looking %.2f %.2f: %s", me[0], me[1], me[2], yaw, pitch, game::WhyNoLift(site));
    return false;
}
}
