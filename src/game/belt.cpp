#include "inside.h"

// The strip at the foot of the screen shows what the game keeps in a little table: a number, the key's id, and which is in hand. We change that list after
// the game has made it. Where a place is not one of the game's tools it gets an id the game has no word and no drawing for, and we give it both.
namespace game {
struct Entry { int32_t number; uint8_t key, shown, in_hand, pad; };
static_assert(sizeof(Entry) == 8);
struct List { Entry* p; uint64_t n, room; };
constexpr int FIRST = 5, TOOLS = 10, OURS = 0xE0;                  // the game's id of a tool is its number and 5. It has none above 0x3C
constexpr uint8_t ON[TOOLS][2] = { { 1, 0 }, { 2, 3 }, { 3, 4 }, { 3, 7 }, { 4, 5 }, { 4, 6 }, { 5, 1 }, { 6, 8 }, { 7, 9 }, { 8, 2 } };      // key and tool, as the game has them in its table

static StripUse use{};
static bool ready = false;                                         // all of it is in
static Strip now;
static bool shows = false;                                         // now is what the strip has just now

static void (*orig_set)(uintptr_t, int, uint8_t);
static List* (*orig_list)(List*, int);
static const char* (*orig_name[2])(uint32_t);
static uint8_t (*orig_icon[3])(void*, uint32_t, uint64_t, float, uint32_t, float, int, int);

static void Broken() { ready = false; ml->Log(mod, "the hotbar failed. The keys are the game's own until it is started again"); }
static int KeyOf(int tool) { for (const auto& o : ON) if (o[1] == tool) return o[0]; return 0; }
static int Ask(uintptr_t site, int tool) {
    __try { const int key = KeyOf(tool); return ready && key ? use.key(site, tool, key) : tool; } __except (EXCEPTION_EXECUTE_HANDLER) { Broken(); return tool; }
}
static void Key(uintptr_t site, int tool, uint8_t flag) { if (const int t = Ask(site, tool); t >= 0) orig_set(site, t, flag); }

static void Fill(List* l) {
    __try {
        shows = ready && l && l->p && l->n <= 16 && use.show(&now);
        if (!shows) return;
        for (uint64_t i = 0; i < l->n; i++) {
            Entry& e = l->p[i]; const int k = e.number - 1;
            if (k < 0 || k >= STRIP) continue;
            const int tool = now.at[k].tool;
            e.key = e.shown = (uint8_t)(tool >= 0 && tool < TOOLS ? tool + FIRST : OURS + k);
            e.in_hand = k == now.in_hand;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { shows = false; Broken(); }
}
static List* Listed(List* out, int tool) { List* r = orig_list(out, tool); Fill(out); return r; }
static bool Mine(uint32_t id, int* place) { *place = (int)(id & 0xFF) - OURS; return shows && *place >= 0 && *place < STRIP; }
template <int I> static const char* Name(uint32_t id) {
    int k;
    if (!Mine(id, &k)) return orig_name[I](id);
    return now.at[k].name ? now.at[k].name : "";
}
static bool Drawn(void* list, uint32_t id, uint64_t at, float size, uint32_t color, float line) {
    int k; float p[2];
    if (!Mine(id, &k)) return false;
    memcpy(p, &at, sizeof p);
    __try { if (ready) use.icon(list, k, p[0], p[1], size, color, line); } __except (EXCEPTION_EXECUTE_HANDLER) { Broken(); }
    return true;
}
template <int I> static uint8_t Icon(void* list, uint32_t id, uint64_t at, float size, uint32_t color, float line, int a, int b) {
    return Drawn(list, id, at, size, color, line) ? 1 : orig_icon[I](list, id, at, size, color, line, a, b);
}

static bool SameKeys() {                                           // the numbers of the tools are the ones we know
    __try {
        const Entry* t = (const Entry*)(ml->game + B->belt_keys);
        for (int i = 0; i < TOOLS; i++) if (t[i].number != ON[i][0] || t[i].key != ON[i][1] + FIRST) return false;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static bool hooked = false;
bool HookStrip() {
    for (const Routine* r : { &B->belt_set, &B->belt_list, &B->belt_name, &B->belt_icon }) if (!Matches(ml->game, *r)) return false;
    if (!SameKeys()) return false;
    using NameFn = const char* (*)(uint32_t); using IconFn = uint8_t (*)(void*, uint32_t, uint64_t, float, uint32_t, float, int, int);
    static const NameFn names[] = { Name<0>, Name<1> }; static const IconFn icons[] = { Icon<0>, Icon<1>, Icon<2> };
    bool all = true;                                               // the drawing first: without it the list stays as it is
    for (int i = 0; i < 3; i++) all = all && ml->HookCall(mod, B->belt_icon_at[i], B->belt_icon.rva, (void*)icons[i], (void**)&orig_icon[i]);
    for (int i = 0; i < 2; i++) all = all && ml->HookCall(mod, B->belt_name_at[i], B->belt_name.rva, (void*)names[i], (void**)&orig_name[i]);
    all = all && ml->HookCall(mod, B->belt_list_at, B->belt_list.rva, (void*)&Listed, (void**)&orig_list);
    all = all && ml->HookCall(mod, B->belt_key.site, B->belt_key.target, (void*)&Key, (void**)&orig_set);
    return hooked = all;
}
bool UseStrip(const StripUse& u) { use = u; return ready = hooked; }

int ToolOf(uintptr_t site) { __try { return B ? At<int>(site + B->belt) : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
void TakeTool(uintptr_t site, int tool) {
    __try { if (ready && tool >= 0 && tool < TOOLS) Fn<void (*)(uintptr_t, int, uint8_t)>(B->belt_set)(site, tool, 0); } __except (EXCEPTION_EXECUTE_HANDLER) { ml->Log(mod, "the game's tool %d could not be taken", tool); }
}
void ToolIcon(void* list, int tool, float x, float y, float size, uint32_t color, float line) {
    uint64_t at; const float p[2] = { x, y };
    memcpy(&at, p, sizeof at);
    __try { if (ready && tool >= 0 && tool < TOOLS) Fn<uint8_t (*)(void*, uint32_t, uint64_t, float, uint32_t, float, int, int)>(B->belt_icon)(list, (uint32_t)(tool + FIRST), at, size, color, line, 1, 0); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
}
