// An example of a mod that works with Hand Tools. It brings a tool of its own, a bucket of wet concrete that never runs out, which is
// poured into whatever takes it: a wheelbarrow, or another mod's form. And it can close a spot to wheelbarrows.
// Without Hand Tools the mod still loads, and says so.
#include "../hand_tools.h"
#include "modloader.h"
#include <cmath>
#include <cstdio>
#include <cstring>

static const char* const MOD = "hand_tools_example";
static const char* const BUCKET = "example.bucket";
static const MLApi* ml;
static const HandToolsApi* hands;
static char model[MAX_PATH * 3];
static bool blocked = false;
static double block[2];

// Each tick while the player holds the bucket
static void Held(HandHeld* h) {
    hands->Card("Bucket", "Wet concrete", "Pour it", nullptr, "It goes into a wheelbarrow in front of you");
    if (!h->work_pressed) return;
    const double dx = h->at.at[0] - h->me[0], dz = h->at.at[2] - h->me[2], l = std::hypot(dx, dz);
    if (l < .05) return;
    double poured = 0;                                             // at arm's length first, then further off
    for (double away = .8; away < 2.3 && poured <= 0; away += .4)
        poured = hands->Spill(h->site, "wet_concrete", h->me[0] + dx / l * away, h->me[2] + dz / l * away, .014);
    ml->Toast(poured > 0 ? "Poured" : "Nothing here takes it");
}

// A wheelbarrow is about to go to this spot
static int Way(uintptr_t, const HandSpot* s) {
    if (!blocked) return HAND_NO_SAY;
    const double dx = block[0] - s->x, dz = block[1] - s->z, c = std::cos(s->yaw), n = std::sin(s->yaw);
    const double across = dx * c - dz * n, along = dx * n + dz * c;
    return std::fabs(across) < s->half_w + .1 && std::fabs(along) < s->half_l + .1 ? HAND_BLOCKED : HAND_NO_SAY;
}

static void Join() {                                               // from the first tick, so it does not matter which mod loads first
    hands = HandToolsBind();
    if (!hands) { ml->Log(MOD, "Hand Tools is not installed: nothing to do"); return; }
    HandTool t{};
    t.id = BUCKET; t.word = "pail"; t.model = model;
    t.half = { .152f, .171f, .149f }; t.kg = 14;
    t.grip = { { 0, 0, 0, 1 }, { { .13f, .10f, 0, 0 }, { -.13f, .10f, 0, 0 } }, { { -1, 0, 0, 0 }, { 1, 0, 0, 0 } } };
    t.held = Held;
    hands->AddTool(&t);
    hands->Way(Way);
}
static void Tick(uintptr_t site) {
    static bool joined = false;
    if (!joined) { joined = true; Join(); }
    double me[3];
    if (!hands || !ml->PlayerPos(site, me)) return;
    if (ml->KeyPressed(MOD, "bucket") && !hands->TakeUp(site, BUCKET)) ml->Toast("Your hands are not free");
    if (ml->KeyPressed(MOD, "block")) {
        blocked = !blocked; block[0] = me[0]; block[1] = me[2];
        ml->Toast(blocked ? "No wheelbarrow gets past here" : "The way is clear again");
    }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH || (ml = MLBind()) == nullptr) return TRUE;
    DisableThreadLibraryCalls(h);
    wchar_t at[MAX_PATH] = L"";
    GetModuleFileNameW(h, at, MAX_PATH);
    if (wchar_t* cut = wcsrchr(at, L'\\')) wcscpy_s(cut + 1, (size_t)(at + MAX_PATH - cut - 1), L"bucket.mesh");
    WideCharToMultiByte(CP_UTF8, 0, at, -1, model, sizeof model, nullptr, nullptr);
    for (char* c = model; *c; c++) if (*c == '\\') *c = '/';
    ml->Subscribe(MOD, ML_TICK, (void*)&Tick);
    return TRUE;
}
