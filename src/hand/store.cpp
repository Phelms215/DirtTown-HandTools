#include "store.h"
#include "data.h"
#include "file.h"
#include "kept.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <utility>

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
static std::vector<Stripped> AllTrees(const Data& d, Rest* rest) {
    std::vector<Stripped> v;
    for (const Table* t : d.All("stripped")) {
        const std::vector<double> at = t->Numbers("foot");
        const uint64_t gone = strtoull(t->Text("limbs").c_str(), nullptr, 16);
        if (at.size() == 2 && std::isfinite(at[0] + at[1]) && (gone || t->Flag("stump"))) v.push_back({ { at[0], at[1] }, gone, t->Flag("stump") });
        else rest->Hold({ "stripped", true, *t });
    }
    return v;
}
static void Add(Data& d, const char* section, const std::vector<Stored>& all) { for (const Stored& s : all) d.Add(section).Set("tool", s.tool).Set("count", (double)s.count); }
static std::vector<Stored> AllStored(const Data& d, Rest* rest) {
    std::vector<Stored> v;
    for (const Table* t : d.All("stored")) {
        const std::string tool = t->Text("tool");
        const double n = t->Number("count");
        const bool had = std::any_of(v.begin(), v.end(), [&](const Stored& s) { return s.tool == tool; });
        if (!tool.empty() && !had && n >= 1 && n <= 10000) v.push_back({ tool, (int)n }); else rest->Hold({ "stored", true, *t });
    }
    return v;
}
static const std::vector<RowKind>& Rows() {                        // all we know. The rest stays in the file as it is
    static const std::string barrow = [] { std::string s = "at yaw held m3 age set load="; for (int i = 0; i < KIND_COUNT; i++) s += (i ? "|" : "") + std::string(KINDS[i].name); return s; }();
    static const std::vector<RowKind> all = { { "barrow", "", "", barrow.c_str(), "" }, { "stripped", "foot", "", "foot limbs stump", "" }, { "stored", "tool", "", "tool count", "" } };
    return all;
}
std::string Print(const Book& b) {                                 // the state at the last save has other names
    Data d, old;
    d.top = b.top;
    d.top.Set("format", b.format).Set("stamp", b.stamp);
    Add(d, "barrow", b.now); Add(d, "stripped", b.trees); Add(d, "stored", b.stored); b.rest.Add(&d);
    Add(old, "barrow", b.saved); Add(old, "stripped", b.trees_saved); Add(old, "stored", b.stored_saved); b.rest_saved.Add(&old);
    for (Section& s : old.sections) { s.name = s.name == "barrow" ? "saved" : s.name + "_saved"; d.sections.push_back(std::move(s)); }
    return Write(d);
}
static std::vector<Kept> All(const Data& d, Rest* rest) {
    std::vector<Kept> v;
    for (const Table* t : d.All("barrow")) {
        Kept k;
        const std::vector<double> at = t->Numbers("at");
        if (at.size() != 3 || !std::isfinite(at[0] + at[1] + at[2])) { rest->Hold({ "barrow", true, *t }); continue; }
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
    Data d, old; Book b;
    if (!Parse(text, &d, why)) return false;
    b.format = d.top.Number("format");
    if (!(b.format >= 1 && b.format < 1e6)) { *why = "it has no version"; return false; }
    b.stamp = d.top.Text("stamp"); b.top = d.top;
    const std::string tail = "_saved";
    std::erase_if(d.sections, [&](Section& s) {
        const bool is = s.name == "saved", to = is || (s.name.size() > tail.size() && s.name.ends_with(tail));
        if (to) { s.name = is ? "barrow" : s.name.substr(0, s.name.size() - tail.size()); old.sections.push_back(std::move(s)); }
        return to;
    });
    b.rest.Open(&d, Rows(), nullptr); b.rest_saved.Open(&old, Rows(), nullptr);
    b.now = All(d, &b.rest); b.trees = AllTrees(d, &b.rest); b.stored = AllStored(d, &b.rest); b.stored_saved = AllStored(old, &b.rest_saved); b.saved = All(old, &b.rest_saved); b.trees_saved = AllTrees(old, &b.rest_saved);
    *out = std::move(b);
    return true;
}

// ---- the files
std::string Store::NewFile() const { return home + "/loads/new-" + Safe(map) + ".toml"; }      // of a map that was not saved yet
std::string Store::File() const {
    if (save.empty()) return NewFile();
    const auto u = P(save).stem().u8string();
    return home + "/loads/" + std::string(u.begin(), u.end()) + ".toml";
}
static std::mutex lock;
static std::string said;
void Store::Hear() { const std::lock_guard<std::mutex> l(lock); if (!said.empty()) { trouble = said; said.clear(); } }
void Store::Write() {
    if (!open || home.empty()) return;
    book.stamp = stamp; written = book.now; waited = 0;
    later([file = File(), left = left, failed = failed, all = std::make_shared<const Book>(book)] {
        std::string why;
        const bool ok = Keep(file, left, Print(*all), &why);
        if (!failed->exchange(!ok) && !ok) { const std::lock_guard<std::mutex> l(lock); said = "what lies in the wheelbarrows was not saved: " + why; }      // once, not each time it tries
    });
    Hear();
}
std::string Store::Newest() const {
    std::error_code e;
    long long last = LLONG_MIN;
    for (const auto& f : fs::directory_iterator(P(home).parent_path() / "saves", e)) {
        std::error_code no;
        if (f.path().extension() != ".save") continue;
        const auto t = fs::last_write_time(f.path(), no);
        if (!no) last = std::max(last, (long long)t.time_since_epoch().count());
    }
    return std::to_string(last);
}
void Store::WritePocket() {
    if (!open || home.empty()) return;
    later([file = home + "/on_you.toml", failed = pocket_failed, all = std::make_shared<const Book>(pocket)] {
        std::string why;
        const bool ok = SaveSafely(file, Print(*all), &why);
        if (!failed->exchange(!ok) && !ok) { const std::lock_guard<std::mutex> l(lock); said = "what you put away was not saved: " + why; }
    });
    Hear();
}
void Store::OpenPocket() {
    const std::string file = home + "/on_you.toml", last = Newest();
    std::string text, from, why;
    if (LoadSafely(file, &text, &from)) {
        if (!Read(text, &pocket, &why)) { pocket = {}; trouble = "what you put away could not be read: " + why; Aside(file); }
        else if (pocket.stamp == last) pocket.stored = pocket.stored_saved;      // the game was not saved since
    } else if (There(file)) { trouble = "the file of what you put away is damaged, and so are its copies"; Aside(file); }
    pocket.stored_saved = pocket.stored; pocket.stamp = last;
    WritePocket();
}
void Store::TakeOver() {                                           // for a while each save had a list of its own
    for (const Stored& s : book.stored) {
        const auto it = std::find_if(pocket.stored.begin(), pocket.stored.end(), [&](const Stored& o) { return o.tool == s.tool; });
        if (it == pocket.stored.end()) pocket.stored.push_back(s); else it->count += s.count;
    }
    if (!book.stored.empty()) { pocket.stored_saved = pocket.stored; WritePocket(); }
    book.stored.clear(); book.stored_saved.clear();
}
void Store::Older() {                                              // what goes with this save of the game stays, also when the next one is made. See kept.h
    if (!due.book || home.empty()) return;
    later([home = home, d = due] {
        std::string why;
        if (Stamp(d.save) == d.stamp && !KeepFor(home, d.save, Print(*d.book), d.fresh, &why)) { const std::lock_guard<std::mutex> l(lock); said = "what lies in the wheelbarrows could not be kept for this save: " + why; }
    });
    due = {};
    Hear();
}
void Store::Now(bool fresh) {
    auto b = std::make_shared<Book>(book);
    b->stamp = stamp; b->saved.clear(); b->trees_saved.clear(); b->stored_saved.clear(); b->rest_saved = {};
    due = { save, stamp, b, fresh };
}
std::vector<Kept> Store::Open(const std::string& h, const std::string& m, const std::string& s) {
    wait(); Hear();
    home = h; map = m; save = s; stamp = Stamp(s); book = {}; trouble.clear(); note.clear(); left.clear(); *failed = false; *pocket_failed = false; due = {}; pocket = {}; open = true;
    if (home.empty()) return {};
    OpenPocket();
    if (save.empty()) { SetBack(NewFile()); Write(); return {}; }  // a new game starts with nothing, and says so: else its first save would find what a deleted one of that name left

    const std::string pockets = std::exchange(trouble, "");          // that is no trouble with this file
    // The first save of a new map may be the one the game makes while it closes. What we had then lies in the new game's file, and is
    // older than that save, but younger than anything an earlier game left under the same name
    const std::string fresh = NewFile(), file = Latest(File(), fresh, save);
    const bool first = file.rfind(fresh, 0) == 0;
    std::string text, from, why;
    Book read;
    bool same = false;
    const auto Take = [&](bool as_saved) {
        book = read;
        if (as_saved) { book.now = read.saved; book.trees = read.trees_saved; book.stored = read.stored_saved; book.rest = read.rest_saved; }
    };
    if (LoadSafely(file, &text, &from)) {
        if (Read(text, &read, &why)) Take(same = !first && read.stamp == stamp);
        else trouble = "what lay in the wheelbarrows could not be read: " + why;
    } else if (There(file)) trouble = "the file of what lies in the wheelbarrows is damaged, and so are its copies";
    if (!trouble.empty()) Aside(file);
    if (first) left = file;
    if (!same && KeptFor(home, save, &text) && Read(text, &read, &why)) { Take(false); note = "this is an older save, or one from elsewhere: the wheelbarrows are as they were in it"; }
    TakeOver();
    book.saved = book.now; book.trees_saved = book.trees; book.rest_saved = book.rest;
    const std::string was = trouble;
    Write();
    if (!was.empty()) trouble = was;
    if (trouble.empty()) trouble = pockets;
    Now(false);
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
void Store::PutAway(const std::vector<Stored>& now) {
    if (!open || now == pocket.stored) return;
    pocket.stored = now;
    WritePocket();
}
void Store::Look(const std::string& s) {
    if (!open || s.empty()) return;
    const std::string t = Stamp(s);
    if (s == save && t == stamp) return;
    if (save.empty()) left = NewFile();
    if (due.save != s) Older();
    save = s; stamp = t; book.saved = book.now; book.trees_saved = book.trees; book.rest_saved = book.rest;
    pocket.stored_saved = pocket.stored; pocket.stamp = Newest();
    Write(); WritePocket();
    Now(true);
}
void Store::Again() {
    if (*failed) Write();
    if (*pocket_failed) WritePocket();
    if (due.book && (quiet <= 0 || Settled(due.save, quiet))) Older();
    Hear();
}
void Store::Close() {
    if (open && waited > 0) Write();
    Older();
    wait(); Hear();
    if (open && *failed) { Write(); wait(); Hear(); }
    if (open && *pocket_failed) { WritePocket(); wait(); Hear(); }
    open = false; *failed = false; *pocket_failed = false; book = {}; pocket = {}; written.clear(); waited = 0;
}
}
