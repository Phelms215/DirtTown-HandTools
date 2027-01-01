#include "icon.h"
#include "names.h"
#include <cctype>
#include <cstdlib>
#include <locale>
#include <sstream>

namespace hand {
// The first word that is in the id counts
static const struct { const char *word, *drawing; } ICONS[] = {
    { "shovel", "M 8.5 -8.5 0 0 M 6 -11 11 -6 M -3.5 -3.5 3.5 3.5 1 7.5 -3 10 -9 11 -11 9 -10 3 -7.5 -1 Z" },
    { "wheelbarrow", "M -11 -6 -7.5 -6 -4 3 5 3 10 -5 -7.5 -5 M -4 3 -5 9 M 5 3 7 5 O 7 7 3" },
    { "chainsaw", "M -11 -2 -2 -2 -2 7 -11 7 Z M -10 -2 -9 -7 -4 -7 -2 -2 M -2 0 9 0 11.5 2.5 9 5 -2 5 M 2 7.5 2 7 M 5 7.5 5 7 M 8 7.5 8 7 M 2 -2.5 2 -2 M 5 -2.5 5 -2 M 8 -2.5 8 -2" },
    { "table_saw", "M -10 0 10 0 M -8 0 -8 9 M 8 0 8 9 M -5 0 -3.5 -4 0 -6 3.5 -4 5 0" },
    { "circular_saw", "O 2 2 7 O 2 2 1.5 M -10 -3 -7 -8 1 -8 5 -4.5" },
    { "saw", "M -10 -4 -10 3 -5 3 -4 -3 Z M -4 -3 10 3 10 6 8 4.8 6.5 6 5 4 3.5 5 2 3 .5 4 -1 2 -2.5 3 -5 1" },
    { "sledge", "M -8 9 3 -2 M -2 -6 3 -11 10 -4 5 1 Z" },
    { "hammer", "M -8 9 2 -3 M -3 -5 3 -10 8 -6 10 -2 6 -3 4 0 Z" },
    { "nail_gun", "M -9 -8 6 -8 6 -2 1 -2 -1 7 -6 7 -5 -2 -9 -2 Z M 6 -6 10 -6 M -5 7 -5 10" },
    { "drill", "M -9 -7 3 -7 3 -1 -2 -1 -3 6 -8 6 -7 -1 -9 -1 Z M 3 -5.5 6 -5.5 6 -2.5 3 -2.5 M 6 -4 11 -4" },
    { "screwdriver", "M -9 9 -3 3 M -10 7 -7 10 -2 5 -5 2 Z M -3 3 8 -8" },
    { "wrench", "M -9 6 1 -4 0 -8 4 -11 5 -6 8 -5 11 -4 8 0 4 -1 -6 9 Z" },
    { "cutter", "M -7 10 3 -4 6 -10 M 7 10 -3 -4 -6 -10 O 0 0 1.5" },
    { "plier", "M -7 10 3 -4 2 -10 M 7 10 -3 -4 -2 -10 O 0 0 1.5" },
    { "level", "M -11 -3 11 -3 11 3 -11 3 Z M -3 -3 -3 3 M 3 -3 3 3" },
    { "tape", "M -8 -7 5 -7 5 7 -8 7 Z O -1.5 0 3.5 M 5 7 11 7 11 4" },
    { "rake", "M 8 -10 -4 4 M -9 0 1 8 M -9 0 -11 3 M -5.5 2.7 -7.5 6 M -2 5.5 -4 8.5 M 1 8 -1 11" },
    { "broom", "M 9 -10 -1 1 M -5 -1 3 5 -2 11 -10 5 Z M -3 2 -7 7 M 0 4 -4 9" },
    { "trowel", "M -10 1 -10 5 11 5 M -6 1 -6 -5 5 -5 M -10 1 5 1 11 5 M -1 -5 -1 1" },
    { "float", "M -11 5 11 5 11 8 -11 8 Z M 0 5 0 2 8 -10" },
    { "screed", "M -11 4 11 4 11 8 -11 8 Z M -7 4 -5 -7 M 7 4 5 -7 M -8 -7 -2 -7 M 2 -7 8 -7" },
    { "striper", "M -9 -3 3 -3 3 4 -9 4 Z M 3 -2 9 -9 11 -9 O -6 7 2.5 O 1 7 2.5" },
    { "paddle", "M -3 -11 3 -11 7 -7 7 -2 3 2 -3 2 -7 -2 -7 -7 Z M 0 2 0 11" },
    { "barrel", "M -6 -10 6 -10 7 8 -7 8 Z M -6.3 -5 6.3 -5 M -6.6 1 6.6 1 M -9 10 9 10" },
    { "cone", "M -2 -10 2 -10 7 7 -7 7 Z M -4 -3 4 -3 M -5.5 2 5.5 2 M -10 8 10 8" },
    { "street_light", "M -5 11 -5 -8 -2 -10 5 -10 M 3 -10 10 -10 8 -7 5 -7 Z" },
    { "lamp", "O 0 -3 6 M -3 3 -3 7 3 7 3 3 M -2 10 2 10" }, { "light", "O 0 -3 6 M -3 3 -3 7 3 7 3 3 M -2 10 2 10" },
    { "signal", "M -4 -11 4 -11 4 8 -4 8 Z O 0 -7 2 O 0 -1.5 2 O 0 4 2 M 0 8 0 11" },
    { "sign", "M 0 -11 9 -2 0 7 -9 -2 Z M 0 7 0 11" },
    { "scaffold", "M -8 -10 -8 10 M 8 -10 8 10 M -8 -6 8 -6 M -8 5 8 5 M -8 5 8 -6" },
    { "insulator", "M 0 -11 0 11 M -4 -8 4 -8 M -7 -3 7 -3 M -7 2 7 2 M -4 7 4 7" },
    { "hydrant", "M -5 -4 -5 9 5 9 5 -4 M -7 -4 7 -4 M -4 -4 -3 -9 3 -9 4 -4 M -8 9 8 9 O 0 2 2.5" },
    { "valve", "M -11 2 -4 2 M 4 2 11 2 O 0 2 4 M 0 -2 0 -8 M -5 -8 5 -8" },
    { "reel", "O 0 0 9 O 0 0 3 O 0 0 6 M 9 0 9 10 11 10" }, { "roll", "O 0 0 9 O 0 0 3 O 0 0 6 M 9 0 9 10 11 10" },
    { "hose", "M -10 8 -10 -4 -6 -8 -2 -4 -2 4 2 8 6 4 6 -8 M 4 -8 8 -8 8 -11 4 -11 Z" },
    { "wire", "O 0 -1 7 O 0 -1 4.5 M 5 4 8 10 11 10" }, { "cable", "O 0 -1 7 O 0 -1 4.5 M 5 4 8 10 11 10" }, { "line", "O 0 -1 7 O 0 -1 4.5 M 5 4 8 10 11 10" }, { "rope", "O 0 -1 7 O 0 -1 4.5 M 5 4 8 10 11 10" },
    { "paint", "M -7 -5 -6 9 6 9 7 -5 Z M -7 -5 -4 -10 4 -10 7 -5" }, { "pail", "M -7 -5 -6 9 6 9 7 -5 Z M -7 -5 -4 -10 4 -10 7 -5" }, { "bucket", "M -7 -5 -6 9 6 9 7 -5 Z M -7 -5 -4 -10 4 -10 7 -5" },
    { "bag", "M -6 -9 6 -9 8 9 -8 9 Z M -5 -5 5 -5" }, { "sack", "M -6 -9 6 -9 8 9 -8 9 Z M -5 -5 5 -5" }, { "mortar", "M -6 -9 6 -9 8 9 -8 9 Z M -5 -5 5 -5" },
    { "rebar", "M -11 4 7 -6 M -9 8 9 -2 M -6 -1 -4 3 M -1 -4 1 0 M 4 -7 6 -3" },
    { "board", "M -11 3 7 -7 11 -4 -7 7 Z M -7 7 -7 10 11 -1 11 -4 M -11 3 -11 6 -7 10" },
    { "pipe", "O -6 4 4 M -8.5 .8 6 -9 M -3 7.2 10 -3 M 6 -9 9.5 -7.5 10 -3" }, { "duct", "O -6 4 4 M -8.5 .8 6 -9 M -3 7.2 10 -3 M 6 -9 9.5 -7.5 10 -3" }, { "conduit", "O -6 4 4 M -8.5 .8 6 -9 M -3 7.2 10 -3 M 6 -9 9.5 -7.5 10 -3" },
    { "box", "M -9 -5 0 -9 9 -5 9 6 0 10 -9 6 Z M -9 -5 0 -1 9 -5 M 0 -1 0 10" }, { "cabinet", "M -7 -10 7 -10 7 10 -7 10 Z M 3 -1 3 2" }, { "meter", "O 0 -2 7 M 0 -2 4 -5 M -5 10 -5 4 M 5 10 5 4" },
};
std::string IconOf(const std::string& id) {
    const std::string k = KindOf(id), s = k.substr(k.find('.') + 1);
    for (const auto& i : ICONS) if (s.find(i.word) != std::string::npos) return i.drawing;
    return "";
}
std::vector<Stroke> Strokes(const std::string& drawing) {
    std::vector<Stroke> all; std::istringstream in(drawing); in.imbue(std::locale::classic());
    std::vector<float> n;
    const auto end = [&] {                                         // the numbers since the last letter belong to it
        if (all.empty()) { n.clear(); return; }
        Stroke& s = all.back();
        if (s.ring && n.size() == 3) { s.at = { { n[0], n[1] } }; s.r = n[2]; }
        else if (!s.ring) for (size_t i = 0; i + 1 < n.size(); i += 2) s.at.push_back({ n[i], n[i + 1] });
        n.clear();
    };
    for (std::string w; in >> w;) {
        if (w == "M" || w == "O") { end(); all.push_back({}); all.back().ring = w == "O"; }
        else if (w == "Z") { end(); if (!all.empty()) all.back().closed = true; }
        else n.push_back(strtof(w.c_str(), nullptr));
    }
    end();
    std::erase_if(all, [](const Stroke& s) { return s.ring ? s.at.size() != 1 || !(s.r > 0) : s.at.size() < 2; });
    return all;
}
std::string LettersOf(const std::string& title) {
    std::string s; bool start = true;
    for (const char c : title) { if (std::isalpha((unsigned char)c) && start && s.size() < 2) s += c; start = c == ' '; }
    if (s.size() < 2) for (size_t i = 0, n = 0; i < title.size() && s.size() < 2; i++) if (std::isalnum((unsigned char)title[i]) && n++) s += title[i];
    for (char& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}
}
