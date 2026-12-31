#include "store.h"
#include "data.h"
#include "file.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

namespace hand {
namespace fs = std::filesystem;
static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static bool There(const std::string& f) { std::error_code e; return fs::exists(P(f), e); }
static fs::file_time_type Time(const std::string& f) {
    std::error_code e;
    const auto t = fs::last_write_time(P(f), e);
    return e ? fs::file_time_type{} : t;
}
static std::string Stamp(const std::string& f) { return f.empty() ? "" : std::to_string((long long)Time(f).time_since_epoch().count()); }
static std::string Safe(std::string s) {
    for (char& c : s) if (strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32) c = '_';
    return s;
}

// ---- the text
static void Add(Data& d, const char* section, const std::vector<Kept>& all) {
    for (const Kept& k : all) {
        Table& t = d.Add(section);
        t.Set("at", Array{ k.at[0], k.at[1], k.at[2] }).Set("yaw", k.yaw);
        if (k.held) t.Set("held", true);
        if (k.load.kind < 0) continue;
        t.Set("load", KINDS[k.load.kind].name).Set("m3", k.load.m3);
        if (k.load.age > 0) t.Set("age", k.load.age);
        if (k.load.set) t.Set("set", true);
    }
}
static void Add(Data& d, const char* section, const std::vector<Stripped>& all) {
    char s[20];
    for (const Stripped& t : all) {
        snprintf(s, sizeof s, "%llx", (unsigned long long)t.gone);
        Table& e = d.Add(section).Set("foot", Array{ t.foot[0], t.foot[1] }).Set("limbs", std::string(s));
        if (t.stump) e.Set("stump", true);
    }
}
static std::vector<Stripped> AllTrees(const Data& d, const char* section) {
    std::vector<Stripped> v;
    for (const Table* t : d.All(section)) {
        const std::vector<double> at = t->Numbers("foot");
        const uint64_t gone = strtoull(t->Text("limbs").c_str(), nullptr, 16);
        if (at.size() == 2 && std::isfinite(at[0] + at[1]) && (gone || t->Flag("stump"))) v.push_back({ { at[0], at[1] }, gone, t->Flag("stump") });
    }
    return v;
}
std::string Print(const Book& b) {
    Data d;
    d.top.Set("format", 1).Set("stamp", b.stamp);
    Add(d, "barrow", b.now);
    Add(d, "saved", b.saved);
    Add(d, "stripped", b.trees);
    Add(d, "stripped_saved", b.trees_saved);
    return Write(d);
}
static std::vector<Kept> All(const Data& d, const char* section) {      // one that makes no sense is left out
    std::vector<Kept> v;
    for (const Table* t : d.All(section)) {
        Kept k;
        const std::vector<double> at = t->Numbers("at");
        if (at.size() != 3 || !std::isfinite(at[0] + at[1] + at[2])) continue;
        std::copy(at.begin(), at.end(), k.at);
        k.yaw = t->Number("yaw"); k.held = t->Flag("held");
        if (!std::isfinite(k.yaw)) k.yaw = 0;
        k.load.kind = KindNamed(t->Text("load"));
        const double m3 = t->Number("m3"), age = t->Number("age");
        if (k.load.kind >= 0 && m3 > 0 && std::isfinite(m3)) {
            k.load.m3 = std::min(m3, HOLDS);
            k.load.age = std::isfinite(age) ? std::max(age, 0.) : 0;
            k.load.set = t->Flag("set") && k.load.kind == WET_CONCRETE;
        } else k.load = {};
        v.push_back(k);
    }
    return v;
}
bool Read(const std::string& text, Book* out, std::string* why) {
    Data d;
    if (!Parse(text, &d, why)) return false;
    if (d.top.Number("format") != 1) { *why = "it is of a newer version"; return false; }
    out->stamp = d.top.Text("stamp"); out->now = All(d, "barrow"); out->saved = All(d, "saved");
    out->trees = AllTrees(d, "stripped"); out->trees_saved = AllTrees(d, "stripped_saved");
    return true;
}

// ---- the files
std::string Store::NewFile() const { return home + "/loads/new-" + Safe(map) + ".toml"; }      // of a map that was not saved yet
std::string Store::File() const {
    if (save.empty()) return NewFile();
    const auto u = P(save).stem().u8string();
    return home + "/loads/" + std::string(u.begin(), u.end()) + ".toml";
}
void Store::Write() {
    std::string why;
    if (!open || home.empty()) return;
    book.stamp = stamp; written = book.now; waited = 0;
    const bool ok = Keep(File(), left, Print(book), &why);
    if (!ok && !failed) trouble = "what lies in the wheelbarrows was not saved: " + why;      // once, not each time it tries
    failed = !ok;
}
std::vector<Kept> Store::Open(const std::string& h, const std::string& m, const std::string& s) {
    home = h; map = m; save = s; stamp = Stamp(s); book = {}; trouble.clear(); left.clear(); failed = false; open = true;
    if (home.empty()) return {};
    if (save.empty()) { Remove(NewFile()); Write(); return {}; }   // a new game starts with nothing, and says so: else its first save would find what a deleted one of that name left

    // The first save of a new map may be the one the game makes while it closes. What we had then lies in the new game's file, and is
    // older than that save, but younger than anything an earlier game left under the same name
    const std::string fresh = NewFile(), file = Latest(File(), fresh, save);
    const bool first = file == fresh;
    std::string text, from, why;
    Book read;
    if (LoadSafely(file, &text, &from)) {
        if (Read(text, &read, &why)) {
            const bool as_saved = !first && read.stamp == stamp;
            book.now = as_saved ? read.saved : read.now; book.trees = as_saved ? read.trees_saved : read.trees;
        }
        else trouble = "what lay in the wheelbarrows could not be read: " + why;
    } else if (There(file)) trouble = "the file of what lies in the wheelbarrows is damaged, and so are its copies";
    if (!trouble.empty()) Aside(file);
    if (first) left = fresh;
    book.saved = book.now; book.trees_saved = book.trees;
    const std::string said = trouble;
    Write();
    if (!said.empty()) trouble = said;
    return book.now;
}
static bool Holds(const Kept& a, const Kept& b) {                  // the same
    return a.held == b.held && a.load.kind == b.load.kind && std::fabs(a.load.m3 - b.load.m3) < 1e-5
        && std::fabs(a.load.age - b.load.age) < 20 && a.load.set == b.load.set;
}
static bool Stands(const Kept& a, const Kept& b) {                 // in the same place
    return std::hypot(a.at[0] - b.at[0], a.at[1] - b.at[1], a.at[2] - b.at[2]) < .25 && std::fabs(a.yaw - b.yaw) < .2;
}
static bool All(const std::vector<Kept>& a, const std::vector<Kept>& b, bool (*same)(const Kept&, const Kept&)) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), same);
}
void Store::Put(const std::vector<Kept>& now) {
    if (!open) return;
    book.now = now;
    const bool holds = All(now, written, Holds);
    if (holds && All(now, written, Stands)) return;
    if (holds && ++waited < 20) return;                            // it is being pushed along
    Write();
}
void Store::PutTrees(const std::vector<Stripped>& now) {
    if (!open || now == book.trees) return;
    book.trees = now;
    Write();
}
void Store::Look(const std::string& s) {
    if (!open || s.empty()) return;
    const std::string t = Stamp(s);
    if (s == save && t == stamp) return;
    if (save.empty()) left = NewFile();
    save = s; stamp = t; book.saved = book.now; book.trees_saved = book.trees;
    Write();
}
void Store::Again() { if (failed) Write(); }
void Store::Close() {
    if (open && (waited > 0 || failed)) Write();
    open = failed = false; book = {}; written.clear(); waited = 0;
}
}
