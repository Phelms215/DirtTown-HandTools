#include "placing.h"
#include "hand/names.h"
#include "hand/place.h"
#include "loads.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace host;
namespace placing {
constexpr double PI = 3.14159265358979;
static const char* const KEY = "place it";
static place::Press press;
static place::Way way = place::Way::HOLD;
static bool works = false;                                         // this version of the game lets us in
static bool can = false;                                           // what is in the hands just now can be placed
static unsigned since = 0, turning = 0;                            // it is in the hands; R is down
static double turn = 0;
static std::string id;
static struct { bool on = false, fits = false; forks::Frame at; } blue;

static bool Wants(uintptr_t s) { if (s != site || !can || typing) return false; press.Wants(); return true; }
void Join() { works = game::WhenPutDown(Wants); }
void Open() { press.Forget(); can = false; blue = {}; id.clear(); }

static Pose ToGame(const forks::Frame& f) {
    Pose p{};
    const forks::V* const axis[3] = { &f.x, &f.y, &f.z };
    float* const to[3] = { p.x, p.y, p.z };
    for (int i = 0; i < 3; i++) { to[i][0] = (float)axis[i]->x; to[i][1] = (float)axis[i]->y; to[i][2] = (float)axis[i]->z; to[i][3] = to[i][2]; }
    p.at[0] = f.at.x; p.at[1] = f.at.y; p.at[2] = f.at.z; p.at[3] = f.at.z;
    return p;
}
static place::Spot Where(int carried, const tools::Carried& it) {
    place::Sight w;
    double eye[3];
    float to[3], heading, yaw, look;
    if (game::Sight(site, eye, to) && std::hypot(eye[0] - me[0], eye[2] - me[2]) < 4 && std::hypot(to[0], to[2]) > .01) {
        w.eye = { eye[0], eye[1], eye[2] };
        w.yaw = std::atan2(to[0], to[2]); w.pitch = std::asin(std::clamp((double)to[1], -1., 1.));
        w.body = std::max(0., (me[0] - eye[0]) * std::sin(w.yaw) + (me[2] - eye[2]) * std::cos(w.yaw));      // the camera stands a little behind
    } else {
        place::Spot no;
        no.why = "Look where it is to go";
        if (!game::Look(site, &heading, &yaw, &look)) return no;
        w.eye = { me[0], me[1] + .6, me[2] }; w.yaw = -yaw - PI; w.pitch = look;
    }
    const loads::Around about = loads::Near({ me[0], me[1], me[2] }, 4.5, carried);
    const double floor = about.high(me[0], me[2], me[1]);
    w.feet = std::isfinite(floor) ? floor : me[1] - 1.1;
    place::Spot s = place::Find(w, turn, { it.half.x, it.half.y, it.half.z }, about.high, about.solid);
    if (s.there && !s.why && about.hits({ { -it.half.x, -it.half.y, -it.half.z }, { it.half.x, it.half.y, it.half.z }, s.at })) s.why = "Something is in the way there";
    return s;
}
static void Put(int carried, const tools::Carried& it) {
    const std::string name = it.id;
    float q[4];
    place::Turned(blue.at, q);
    if (!game::RemoveRock(site, (size_t)carried)) return;
    for (const double up : { 0., .02, .05, .1 }) {
        const double at[3] = { blue.at.at.x, blue.at.at.y + up, blue.at.at.z };
        if (game::AddPiece(site, it.half, it.kg, at, q)) return;
    }
    ml->Toast("There is no room for it there");
    if (tools::TakeUp(name.c_str())) return;
    const double at[3] = { me[0], me[1] + .2, me[2] };             // never lost: it is tried again until the game takes it
    PutLoose(it.half, it.kg, at, 0);
}
bool Tick(int carried, const tools::Carried* it) {
    const bool pressed = ml->KeyPressed(MOD, KEY) != 0, held = ml->KeyHeld(MOD, KEY) != 0;      // asked always, or one pressed long ago counts later
    if (ticks % 60 == 0 || ticks < 80) {
        char s[24] = "";
        ml->Setting(MOD, "place by", s, sizeof s);
        for (char& c : s) c = (char)tolower((unsigned char)c);
        way = strstr(s, "double") || strstr(s, "tap") || strstr(s, "twice") ? place::Way::TWICE : place::Way::HOLD;
    }
    blue.on = false;
    can = works && it && !hand::Tied(it->id);
    if (!it || id != it->id) { id = it ? it->id : ""; since = ticks; turn = 0; press.Forget(); }
    if (!can) return false;
    if (typing) { press.Forget(); return false; }
    const place::Say say = press.Tick(way, pressed && ticks - since > 10, held);      // the press that picked it up does not count
    if (say == place::Say::DROP) { game::PutDown(site); return false; }
    if (!press.Shows() && say != place::Say::PLACE) { turn = 0; return false; }

    if (!smooth_held) turning = 0;
    else if (turning++ == 0) turn += PI / 12;                      // a tap is 15 degrees
    else if (turning > 18) turn += PI / 2 / 60;
    turn = std::remainder(turn, 2 * PI);
    work_pressed = work_held = smooth_held = false;                // it is not worked with meanwhile
    const place::Spot s = Where(carried, *it);
    blue.on = s.there; blue.fits = !s.why; blue.at = s.at;
    if (say == place::Say::PLACE) {
        blue.on = false;
        if (s.why) ml->Toast(s.why); else Put(carried, *it);
        turn = 0;
        return true;
    }
    static std::string title;
    title = hand::TitleOf(it->id);
    Card(title.c_str(), s.why ? s.why : way == place::Way::HOLD ? "Let go, and it goes there" : "Tap once more, and it goes there", nullptr, "Turn it");
    return true;
}
void Draw() { if (blue.on) tools::DrawThere(id.c_str(), ToGame(blue.at), blue.fits); }
}
