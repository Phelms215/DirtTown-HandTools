// Hand Tools: a shovel that takes up and lays down the real ground, and a wheelbarrow to move it in
#include "api.h"
#include "host.h"
#include "shovel.h"
#include "tools.h"
#include "wheelbarrow.h"
#include "off.h"
#include "game/build.h"
#include <cstring>
#include <windows.h>

using namespace host;
constexpr unsigned SETTLED = 75;                                   // ticks after which everything on a map lies where it lies

static void OpenMap(uintptr_t s, const std::string& file, const std::string& save) {
    const std::vector<hand::Kept> kept = Open(s, file.substr(file.find_last_of("/\\") + 1), save);
    tools::Open();
    shovel::Open();
    barrows::Open(kept);
    if (!store.trouble.empty()) { ml->Log(MOD, "%s", store.trouble.c_str()); store.trouble.clear(); }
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
    barrows::Tick(foot, foot ? game::Carried(site) : -1);          // asked again: a tool may have changed it
    if (ticks % 15 == 0) { tools::Unpack(); PutWaiting(); store.Put(barrows::Kept()); }
    if (ticks % 60 == 0 && game::SiteFiles(s, &f, &save, &title)) store.Look(save);
    if (ticks % 300 == 0) store.Again();
    if (!store.trouble.empty()) {
        ml->Log(MOD, "%s", store.trouble.c_str());
        store.trouble.clear();
        ml->Toast("What lies in the wheelbarrows could not be saved");
    }
}
static void Draw(uintptr_t s) {
    if (!on || !site || s != site || ticks < SETTLED) return;
    const int carried = game::Carried(site);
    tools::Draw(carried);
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
    if (!game::Init(api, MOD, Draw)) { off::Say(api, MOD, "Hand Tools", FindBuild(api->game_id)); return TRUE; }
    shovel::Join();
    barrows::Join();
    if (!ml->Subscribe(MOD, ML_TICK, (void*)&Tick)) { ml->Log(MOD, "off: the loader does not call it"); return TRUE; }
    on = true;
    ml->Log(MOD, "ready");
    return TRUE;
}
