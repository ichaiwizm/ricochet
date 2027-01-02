// Lit actifs/decor, rangé par outils/nature/ranger.py : là est décrit le sommet serré sur 16 octets.
#include "Modeles.hpp"
#include "Json.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#else
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace sm {
// Un fichier projeté en mémoire : rien n'est copié, une page n'est lue que si l'on y touche. ranger.py le remplace d'un coup, jamais sur place.
static std::shared_ptr<const char> projeter(const std::string& f, size_t& n) {
#ifdef _WIN32
    n = 0;
    HANDLE fichier = CreateFileW(std::filesystem::u8path(f).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                 nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (fichier == INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER taille{};
    HANDLE carte = nullptr;
    if (GetFileSizeEx(fichier, &taille) && taille.QuadPart > 0 && uint64_t(taille.QuadPart) <= SIZE_MAX)
        carte = CreateFileMappingW(fichier, nullptr, PAGE_READONLY, 0, 0, nullptr);
    CloseHandle(fichier);
    if (!carte) return {};
    auto* debut = static_cast<const char*>(MapViewOfFile(carte, FILE_MAP_READ, 0, 0, 0));
    CloseHandle(carte);
    if (!debut) return {};
    n = size_t(taille.QuadPart);
    return {debut, [](const char* q) { UnmapViewOfFile(q); }};
#else
    n = 0; const int d = open(f.c_str(), O_RDONLY); if (d < 0) return {}; struct stat s; void* p = MAP_FAILED;
    if (!fstat(d, &s) && s.st_size > 0) p = mmap(nullptr, size_t(s.st_size), PROT_READ, MAP_PRIVATE, d, 0);
    close(d); if (p == MAP_FAILED) return {}; n = size_t(s.st_size); return {static_cast<const char*>(p), [n](const char* q) { munmap(const_cast<char*>(q), n); }};
#endif
}
// Les coques font presque toute la fiche, et ce ne sont que des nombres : elles se lisent ici, sans passer par `Json`. `maigre` reçoit la fiche avec, à leur place, leur rang dans `coques`.
struct Coques { const char *p, *fin; bool bon = true;
    bool a(char c) { while (p < fin && (*p == ' ' || *p == '\n')) ++p; return p < fin && *p == c ? ++p, true : false; }
    void mot(const char* m) { if (!a('"')) { bon = false; return; } const size_t n = strlen(m); if (size_t(fin - p) <= n || memcmp(p, m, n) || p[n] != '"') { bon = false; return; } p += n + 1; bon &= a(':'); }
    // Quinze chiffres au plus, donc le même nombre que `strtod` au bit près ; ranger.py en écrit quatre après la virgule.
    float nombre() { static const double DIX[] = {1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15}; const bool moins = a('-'); double x = 0; int n = 0, v = -1; while (p < fin) { if (*p == '.' && v < 0) v = 0; else if (*p >= '0' && *p <= '9') { x = x * 10 + (*p - '0'); ++n; if (v >= 0) ++v; } else break; ++p; }
        if (!n || n > 15 || (p < fin && (*p == 'e' || *p == 'E'))) { bon = false; return 0; } x /= DIX[std::max(v, 0)]; return float(moins ? -x : x); }
    std::vector<Morceau> liste() { std::vector<Morceau> r; if (!a('[')) { bon = false; return r; } if (a(']')) return r;
        do { Morceau q{}; q.plein = 1; bon &= a('{'); mot("matiere"); q.matiere = int(nombre()); bon &= a(','); mot("points"); bon &= a('['); do { V3 c; for (int k = 0; k < 3; ++k) { if (k) bon &= a(','); c[k] = nombre(); } q.coque.push_back(c); } while (bon && a(',')); bon &= a(']') && a('}'); r.push_back(std::move(q)); } while (bon && a(',')); bon &= a(']'); return r; }
};
static bool maigrir(const char* t, size_t n, std::string& maigre, std::vector<std::vector<Morceau>>& coques) {
    static const std::string CLE = "\"coques\":"; const char *p = t, *fin = t + n;
    for (;;) { const char* q = std::search(p, fin, CLE.begin(), CLE.end()); if (q == fin) { maigre.append(p, fin); return true; } q += CLE.size(); maigre.append(p, q); Coques c{q, fin}; coques.push_back(c.liste()); if (!c.bon) return false; maigre += std::to_string(coques.size() - 1); p = c.p; }
}
static void trois(const Json& j, float* r) { for (int k = 0; k < 3 && k < int(j.l.size()); ++k) r[k] = float(j.l[k].n); }
static Matiere matiere(const Json& m) {
    Matiere r; r.id = m["id"].t; r.nom = m["nom"].t; r.peinte = true;
    const struct { const char* nom; float Matiere::* ou; } champs[] = {{"densite", &Matiere::densite}, {"resistance", &Matiere::resistance}, {"rupture", &Matiere::rupture}, {"rigidite", &Matiere::rigidite}, {"elasticite", &Matiere::elasticite}, {"frottement", &Matiere::frottement}, {"moduleSon", &Matiere::moduleSon}, {"perte", &Matiere::perte}, {"fil", &Matiere::fil}, {"cisaillement", &Matiere::cisaillement}, {"referme", &Matiere::referme}};
    for (auto& c : champs) if (const Json& v = m[c.nom]; v.genre == Json::Nombre) r.*c.ou = float(v.n);
    float c[3] = {}; trois(m["interieur"], c); r.interieur = r.teinte = {c[0], c[1], c[2]}; return r;
}

bool Modeles::lire(const std::string& dossier) {
    liste.clear(); octets_.reset(); std::string fiche; Json j; std::vector<std::vector<Morceau>> coques; size_t nf = 0, no = 0; const auto texte = projeter(dossier + "/decor.json", nf); auto o = projeter(dossier + "/decor.bin", no);
    if (!texte || !o || !maigrir(texte.get(), nf, fiche, coques) || !Json::lire(fiche, j) || j["format"].n != 1 || j["octets"].n != double(no)) return false;
    souple_ = float(j["souple"].n); std::vector<Matiere> toutes; for (auto& m : j["matieres"].l) toutes.push_back(matiere(m));
    for (auto& m : j["modeles"].l) {
        ModeleDecor r; r.id = m["id"].t; r.famille = m["famille"].t; r.nom = m["nom"].t; r.genre = m["genre"].t; trois(m["taille"], r.taille); trois(m["milieu"], r.milieu); trois(m["coin"], r.coin); trois(m["pas"], r.pas);
        r.rayon = float(m["rayon"].n); r.enfoui = float(m["enfoui"].n); r.abri = int(m["abri"].n); r.casse = m["casse"].b; r.mouille = float(m["mouille"].n);
        const auto& f = m["finesses"].l; if (f.size() != 4) return false;
        for (int k = 0; k < 4; ++k) { const auto& x = f[k].l; if (x.size() != 5) return false; r.finesses[k] = {uint32_t(x[0].n), uint32_t(x[1].n), uint32_t(x[2].n), uint32_t(x[3].n), float(x[4].n)}; if (x[0].n + x[1].n * 16 > double(no) || x[2].n + x[3].n * 2 > double(no)) return false; }
        r.actif.id = r.id; r.actif.nom = r.nom;
        for (auto& n : m["matieres"].l) { auto t = std::find_if(toutes.begin(), toutes.end(), [&](auto& x) { return x.id == n.t; }); if (t == toutes.end()) return false; r.actif.matieres.push_back(*t); }
        const auto& k = m["coques"]; if (k.genre != Json::Nombre || k.n >= double(coques.size())) return false; r.actif.morceaux = std::move(coques[size_t(k.n)]); for (auto& q : r.actif.morceaux) if (q.matiere < 0 || q.matiere >= int(r.actif.matieres.size())) return false;
        liste.push_back(std::move(r));
    }
    octets_ = std::move(o); return true;
}
const ModeleDecor* Modeles::trouver(const std::string& id) const { for (auto& m : liste) if (m.id == id) return &m; return nullptr; }
std::vector<const ModeleDecor*> Modeles::famille(const std::string& f) const { std::vector<const ModeleDecor*> r; for (auto& m : liste) if (m.famille == f) r.push_back(&m); return r; }

void Modeles::sortir(const ModeleDecor& m, int finesse, std::vector<SommetModele>& S, std::vector<uint32_t>& I) const {
    const auto& f = m.finesses[std::clamp(finesse, 0, 3)]; S.resize(f.nombreSommets); I.resize(f.nombreIndices);
    for (uint32_t i = 0; i < f.nombreSommets; ++i) {
        uint8_t o[16]; memcpy(o, octets_.get() + f.sommets + size_t(i) * 16, 16); uint16_t p[3]; memcpy(p, o, 6); SommetModele& s = S[i]; float n[3], l = 0;
        for (int k = 0; k < 3; ++k) { s.p[k] = m.coin[k] + p[k] * m.pas[k]; n[k] = int8_t(o[8 + k]) / 127.f; l += n[k] * n[k]; const float c = o[12 + k] / 255.f; s.couleur[k] = c * c; }
        l = l > 1e-9f ? 1 / std::sqrt(l) : 0; for (int k = 0; k < 3; ++k) s.n[k] = n[k] * l; s.creux = o[6] / 255.f; s.souple = o[7] / 255.f * souple_; s.genre = o[11];
    }
    const char* t = octets_.get() + f.indices; for (uint32_t i = 0; i < f.nombreIndices; ++i) { uint16_t v; memcpy(&v, t + i * 2, 2); I[i] = v; }
}
}  // namespace sm
