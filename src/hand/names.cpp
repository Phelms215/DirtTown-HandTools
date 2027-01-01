#include "names.h"
#include <cctype>

namespace hand {
static std::string Words(std::string s) {
    for (char& c : s) if (c == '_') c = ' ';
    if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]);
    return s;
}
std::string KindOf(const std::string& id) {
    const size_t dot = id.find('.'), last = id.rfind('.');
    return dot != std::string::npos && last > dot + 1 && last + 1 < id.size() && id.find_first_not_of("0123456789", last + 1) == std::string::npos ? id.substr(0, last) : id;
}
static std::string Bare(const std::string& id) {                   // without its mod, and without a number at its end
    const std::string s = KindOf(id); const size_t dot = s.find('.');
    return dot == std::string::npos ? s : s.substr(dot + 1);
}
std::string TitleOf(const std::string& id) { return Words(Bare(id)); }
std::string OwnerOf(const std::string& id) { const size_t dot = id.find('.'); return dot == std::string::npos ? "" : Words(id.substr(0, dot)); }
bool Tied(const std::string& id) { const std::string s = Bare(id); return s.ends_with("_end") || s.ends_with("_out"); }
}
