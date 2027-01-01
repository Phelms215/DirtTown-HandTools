// Hand Tools: a shovel that takes up and lays down the real ground, a wheelbarrow to move it in, and a chainsaw
#include "api.h"
#include "chainsaw.h"
#include "host.h"
#include "hotbar.h"
#include "loads.h"
#include "placing.h"
#include "shovel.h"
#include "stash.h"
#include "tools.h"
#include "wheelbarrow.h"
#include "off.h"
#include "game/build.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <windows.h>

using namespace host;
constexpr unsigned SETTLED = 75;                                   // ticks after which everything on a map lies where it lies

static void OpenMap(uintptr_t s, const std::string& file, const std::string& save) {
    const std::vector<hand::Kept> kept = Open(s, file.substr(file.find_last_of("/\\") + 1), save);
    tools::Open();
    shovel::Open();
    chainsaw::Open();
    loads::Open();
    placing::Open();
    stash::Open();
    hotbar::Open();
    barrows::Open(kept);
    if (!store.trouble.empty()) { ml->Log(MOD, "%s", store.trouble.c_str()); store.trouble.clear(); }
    if (!store.note.empty()) { ml->Log(MOD, "%s", store.note.c_str()); store.note.clear(); }
}
// Up to 0.1.3 our folder was mods/hand_tools. With both in, every key would work twice
static bool OldOne(const std::filesystem::path& in) {
    std::error_code e;
    if (!std::filesystem::exists(in / "hand_tools" / "hand_tools.dll", e)) return false;
    std::ifstream f(in / "hand_tools" / "mod.toml");
    for (std::string line; std::getline(f, line);) if (line.starts_with("author") && line.find("\"Phelms215\"") != std::string::npos) return true;
    return false;
}
static bool OldOneIsIn() {
    std::error_code e;
    std::filesystem::path mods = std::filesystem::path(std::u8string(folder.begin(), folder.end())).parent_path().parent_path();
    if (mods.parent_path().filename() == ".unpacked") mods = mods.parent_path().parent_path();         // we came as a zip
    if (OldOne(mods)) return true;
    for (const auto& d : std::filesystem::directory_iterator(mods / ".unpacked", e))
        if (std::filesystem::exists(mods / (d.path().filename().native() + L".zip"), e) && OldOne(d.path())) return true;
    return false;
}
static void Tick(uintptr_t s) {
    static uintptr_t was = 0;
    static std::string file;
    static unsigned n = 0;
    if (!on) return;
    if (ml->Session(nullptr)) {                                    // the players' maps would drift apart
        static bool said = false;
        if (!said) { ml->Log(MOD, "it does nothing in multiplayer"); ml->Toast("Hand Tools does nothing in multiplayer"); }
        said = true; site = 0; was = 0;
        stash::Close(); hotbar::Close();
        store.Close();
        return;
    }
    std::string f, save, title;
    if (s != was || n++ % 30 == 0) {
        if (!game::SiteFiles(s, &f, &save, &title)) f.clear();
        if (s != was || f != file) {
            was = s; file = f; site = 0;
            store.Close();
            barrows::Close();
            stash::Close(); hotbar::Close();
            if (!f.empty()) OpenMap(s, f, save);
        }
    }
    if (!site) return;
    ticks++;
    ml->PlayerPos(site, me); game::Stands(me);
    Keys();
    if (ticks < SETTLED) return;
    if (ticks == SETTLED) barrows::Start();

    float heading, yaw, look;
    const bool foot = game::Look(site, &heading, &yaw, &look);
    const int carried = foot ? game::Carried(site) : -1;
    tools::Tick(carried);
    chainsaw::Tick();
    loads::Tick();
    barrows::Tick(foot, foot ? game::Carried(site) : -1);          // asked again: a tool may have changed it
    if (ticks % 15 == 0) { tools::Unpack(); PutWaiting(); store.Put(barrows::Kept()); }
    if (ticks % 60 == 0 && game::SiteFiles(s, &f, &save, &title)) store.Look(save);
    if (ticks % 60 == 30) store.Again();
    if (!store.trouble.empty()) {
        ml->Log(MOD, "%s", store.trouble.c_str());
        store.trouble.clear();
        ml->Toast("What lies in the wheelbarrows and what you put away could not be saved");
    }
}
static void Frame(uintptr_t s) { stash::Frame(s); hotbar::Frame(s); }
static void Draw(uintptr_t s) {
    if (!on || !site || s != site || ticks < SETTLED) return;
    const int carried = game::Carried(site);
    tools::Draw(carried);
    placing::Draw();
    barrows::Draw(carried);
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    const MLApi* api = MLBind();
    if (!api) return TRUE;
    if (api->version < 5) { api->Log(MOD, "off: it needs Dirt Town Mod Loader 4.0 or newer"); return TRUE; }
    wchar_t at[MAX_PATH] = L"";
    GetModuleFileNameW(h, at, MAX_PATH);
    if (wchar_t* cut = wcsrchr(at, L'\\')) cut[1] = 0;
    char u[MAX_PATH * 3] = "";
    WideCharToMultiByte(CP_UTF8, 0, at, -1, u, sizeof u, nullptr, nullptr);
    folder = u;
    for (char& c : folder) if (c == '\\') c = '/';
    ml = api;
    if (OldOneIsIn()) {
        api->Log(MOD, "off: the older Hand Tools is still in the mods folder: HandTools-0.1.x.zip or hand_tools. Take it out and start the game again");
        off::Say(api, MOD, "Hand Tools", true);
        return TRUE;
    }
    if (!game::Init(api, MOD, Draw)) { off::Say(api, MOD, "Hand Tools", FindBuild(api->game_id)); return TRUE; }
    shovel::Join();
    chainsaw::Join();
    barrows::Join();
    placing::Join();
    hotbar::Join();
    if (!ml->Subscribe(MOD, ML_TICK, (void*)&Tick) || !ml->Subscribe(MOD, ML_FRAME, (void*)&Frame)) { ml->Log(MOD, "off: the loader does not call it"); return TRUE; }
    on = true;
    ml->Log(MOD, "ready");
    return TRUE;
}
