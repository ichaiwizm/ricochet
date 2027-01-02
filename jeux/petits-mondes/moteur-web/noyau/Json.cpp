#include "Json.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sm {
const Json& Json::operator[](const std::string& k) const {
    static const Json rien;
    for (auto& x : o) if (x.first == k) return x.second;
    return rien;
}
static std::string nombre(double x) {
    if (!std::isfinite(x)) return "0";
    char c[32];
    std::snprintf(c, sizeof c, std::fabs(x) < 1e6 && x == std::floor(x) ? "%.0f" : "%.5g", x);
    return c;
}
std::string Json::texte() const { return genre == Texte ? t : genre == Nombre ? nombre(n) : genre == Vrai ? (b ? "vrai" : "faux") : ""; }
std::string Json::ecrire() const {
    switch (genre) {
    case Rien: return "null";
    case Vrai: return b ? "true" : "false";
    case Nombre: return nombre(n);
    case Texte: {
        std::string s = "\"";
        for (unsigned char c : t) {
            if (c == '"' || c == '\\') { s += '\\'; s += char(c); }
            else if (c == '\n') s += "\\n";
            else if (c < 32) { char u[8]; std::snprintf(u, sizeof u, "\\u%04x", c); s += u; }
            else s += char(c);
        }
        return s + "\"";
    }
    case Liste: { std::string s = "["; for (auto& x : l) { if (s.size() > 1) s += ","; s += x.ecrire(); } return s + "]"; }
    case Objet: { std::string s = "{"; for (auto& x : o) { if (s.size() > 1) s += ","; s += Json(x.first).ecrire() + ":" + x.second.ecrire(); } return s + "}"; }
    }
    return "";
}
namespace {
struct Lecteur {
    const char *p, *fin;
    int fond = 0;
    void blanc() { while (p < fin && (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')) ++p; }
    bool mot(const char* m) { const char* q = p; while (*m) if (q >= fin || *q++ != *m++) return false; p = q; return true; }
    bool chaine(std::string& s) {
        if (p >= fin || *p != '"') return false;
        for (++p; p < fin && *p != '"'; ++p) {
            if (*p != '\\') { s += *p; continue; }
            if (++p >= fin) return false;
            switch (*p) {
            case 'n': s += '\n'; break;
            case 't': s += '\t'; break;
            case 'r': case 'b': case 'f': break;
            case 'u': {
                auto quatre = [&](unsigned& u) { if (fin - p < 5) return false; u = unsigned(std::strtoul(std::string(p + 1, 4).c_str(), nullptr, 16)); p += 4; return true; };
                unsigned u, w;
                if (!quatre(u)) return false;
                if (u >= 0xD800 && u < 0xDC00 && fin - p > 6 && p[1] == '\\' && p[2] == 'u') { p += 2; if (!quatre(w)) return false; u = 0x10000 + ((u - 0xD800) << 10) + (w - 0xDC00); }
                if (u < 0x80) s += char(u);
                else if (u < 0x800) { s += char(0xC0 | u >> 6); s += char(0x80 | (u & 63)); }
                else if (u < 0x10000) { s += char(0xE0 | u >> 12); s += char(0x80 | (u >> 6 & 63)); s += char(0x80 | (u & 63)); }
                else { s += char(0xF0 | u >> 18); s += char(0x80 | (u >> 12 & 63)); s += char(0x80 | (u >> 6 & 63)); s += char(0x80 | (u & 63)); }
                break;
            }
            default: s += *p;
            }
        }
        if (p >= fin) return false;
        ++p;
        return true;
    }
    bool valeur(Json& j) {
        blanc();
        if (p >= fin || fond > 40) return false;
        if (*p == '"') { j.genre = Json::Texte; return chaine(j.t); }
        if (*p == '{' || *p == '[') {
            bool objet = *p == '{'; char f = objet ? '}' : ']';
            j.genre = objet ? Json::Objet : Json::Liste; ++p; ++fond; blanc();
            if (p < fin && *p == f) { ++p; --fond; return true; }
            for (;;) {
                Json x; std::string k;
                blanc();
                if (objet) { if (!chaine(k)) return false; blanc(); if (p >= fin || *p++ != ':') return false; }
                if (!valeur(x)) return false;
                if (objet) j.o.emplace_back(k, std::move(x)); else j.l.push_back(std::move(x));
                blanc();
                if (p >= fin) return false;
                if (*p == ',') { ++p; continue; }
                if (*p++ == f) { --fond; return true; }
                return false;
            }
        }
        if (mot("true")) { j = Json(true); return true; }
        if (mot("false")) { j = Json(false); return true; }
        if (mot("null")) { j = Json(); return true; }
        std::string s;
        while (p < fin && ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E')) s += *p++;
        if (s.empty()) return false;
        j = Json(std::strtod(s.c_str(), nullptr));
        return true;
    }
};
}  // namespace
bool Json::lire(const std::string& s, Json& j) {
    Lecteur l{s.data(), s.data() + s.size()};
    j = Json();
    if (!l.valeur(j)) return false;
    l.blanc();
    return l.p == l.fin;
}
}  // namespace sm
