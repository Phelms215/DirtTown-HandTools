#include "icons.h"
#include "game/game.h"
#include "hand/bar.h"
#include "hand/icon.h"
#include "hand/names.h"
#include "../third_party/modloader/paper.h"
#include <map>

namespace icons {
void Draw(ImDrawList* dl, const std::string& kind, float x, float y, float size, uint32_t color, float line) {
    if (kind.empty()) return;
    if (const hand::GameItem* g = hand::GameItemOf(kind)) { game::ToolIcon(dl, g->tool, x, y, size, color, line); return; }
    struct Drawing { std::vector<hand::Stroke> lines; std::string letters; };
    static std::map<std::string, Drawing> known;
    auto it = known.find(kind);
    if (it == known.end()) it = known.emplace(kind, Drawing{ hand::Strokes(hand::IconOf(kind)), hand::LettersOf(hand::TitleOf(kind)) }).first;
    const float u = size / 24;
    for (const hand::Stroke& s : it->second.lines) {
        if (s.ring) { dl->AddCircle(ImVec2(x + s.at[0].first * u, y + s.at[0].second * u), s.r * u, color, 0, line); continue; }
        for (const auto& [px, py] : s.at) dl->PathLineTo(ImVec2(x + px * u, y + py * u));
        dl->PathStroke(color, s.closed ? ImDrawFlags_Closed : 0, line);
    }
    if (!it->second.lines.empty() || !paper::fBold) return;
    const char* t = it->second.letters.c_str();
    const ImVec2 is = paper::fBold->CalcTextSizeA(size * .62f, 1e6f, 0, t);
    dl->AddText(paper::fBold, size * .62f, ImVec2(x - is.x / 2, y - is.y / 2), color, t);
}
}
