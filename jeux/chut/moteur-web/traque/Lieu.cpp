#include "Lieu.hpp"
#include <queue>
namespace traque {
using sm::Json;
namespace {
bool point(const Json& j, P3& p) { if (j.genre != Json::Liste || j.l.size() != 3) return false; for (auto& x : j.l) if (x.genre != Json::Nombre) return false; p = {float(j.l[0].n), float(j.l[1].n), float(j.l[2].n)}; return true; }
bool boite(const Json& j, Boite& b) { if (j.l.size() != 4) return false; b = {float(j.l[0].n), float(j.l[1].n), float(j.l[2].n), float(j.l[3].n)}; return b.x1 > b.x0 && b.y1 > b.y0; }
float versSegment(float x, float y, P3 a, P3 b) {
    const float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy, t = l > 0 ? std::clamp(((x - a.x) * dx + (y - a.y) * dy) / l, 0.f, 1.f) : 0;
    return std::hypot(x - a.x - t * dx, y - a.y - t * dy);
}
}

bool Lieu::lire(const Hauteurs& sol, const std::string& texte, std::string& err) {
    Json j; if (!Json::lire(texte, j) || j.genre != Json::Objet) { err = "Le lieu n'est pas un JSON lisible."; return false; }
    if (j["version"].n != 1) { err = "Le lieu n'est pas en version 1."; return false; }
    auto non = [&](std::string s) { err = "Lieu : " + s; return false; };
    for (auto& x : j["pieces"].l) {
        const std::string id = x["id"].t; Boite b; if (id.empty()) return non("une pièce n'a pas d'identifiant."); if (!boite(x["boite"], b)) return non("la boîte de la pièce « " + id + " » doit être [x0,y0,x1,y1].");
        int i = cherche(pieces, id); if (i < 0) { i = int(pieces.size()); Piece p; p.id = id; p.sol = x["sol"].t; p.absorbe = float(x["absorbe"].n); if (x["z"].l.size() == 2) p.bas = float(x["z"].l[0].n), p.haut = float(x["z"].l[1].n); pieces.push_back(p); }
        pieces[size_t(i)].boites.push_back(b);
    }
    if (pieces.empty()) return non("aucune pièce.");
    for (auto& x : j["sols"].l) { Boite b; if (!boite(x["boite"], b)) return non("un sol n'a pas de boîte [x0,y0,x1,y1]."); sols.emplace_back(b, x["matiere"].t); }
    auto neuf = [&](const auto& v, const Json& x, const char* quoi) { if (x["id"].t.empty()) { err = std::string("Lieu : ") + quoi + " sans identifiant."; return false; } if (cherche(v, x["id"].t) >= 0) { err = std::string("Lieu : ") + quoi + " « " + x["id"].t + " » donné deux fois."; return false; } return true; };
    for (auto& x : j["mobiles"].l) {
        if (!neuf(mobiles, x, "un mobile")) return false;
        Mobile m; m.id = x["id"].t; m.cap = float(x["cap"].n) * RAD; m.rayon = float(x["rayon"].n); if (!point(x["p"], m.p)) return non("le mobile « " + m.id + " » n'a pas de point p."); mobiles.push_back(m);
    }
    marche.sol = sol;
    if (sol.n) { if (sol.h.size() != size_t(sol.n) * size_t(sol.n)) return non("la grille du sol n'a pas la bonne taille."); marche.preparer(); }
    for (auto& x : j["portes"].l) {
        if (!neuf(portes, x, "une porte")) return false;
        Porte p; p.id = x["id"].t; p.mobile = x["mobile"].t.empty() ? p.id : x["mobile"].t; p.cap = float(x["cap"].n) * RAD; p.ouvre = float(x["ouvre"].n) * RAD; if (x["largeur"].n > 0) p.largeur = float(x["largeur"].n);
        if (!point(x["p"], p.p)) return non("la porte « " + p.id + " » n'a pas de point p.");
        if (x["entre"].l.size() == 2) p.de = cherche(pieces, x["entre"].l[0].t), p.vers = cherche(pieces, x["entre"].l[1].t);
        if (p.de < 0 || p.vers < 0) return non("la porte « " + p.id + " » doit être entre deux pièces connues.");
        p.mob = cherche(mobiles, p.mobile); if (p.mob < 0) { Mobile m; m.id = p.mobile; m.p = p.p; m.cap = p.cap; p.mob = int(mobiles.size()); mobiles.push_back(m); }
        mobiles[size_t(p.mob)].porte = int(portes.size());
        if (!situer(p, err)) return false;
        portes.push_back(p);
    }
    if (sol.n) decouper();
    for (auto& x : j["places"].l) {
        if (!neuf(places, x, "une place")) return false;
        Place p; p.id = x["id"].t; p.cap = float(x["cap"].n) * RAD; p.rayon = std::max(1.3f, float(x["rayon"].n)); if (!point(x["p"], p.p)) return non("la place « " + p.id + " » n'a pas de point p.");
        p.vise = p.p + P3{0, 0, 1}; if (x["vise"].genre != Json::Rien && !point(x["vise"], p.vise)) return non("la place « " + p.id + " » vise un point mal écrit.");
        for (auto& e : x["etiquettes"].l) p.etiquettes.push_back(e.t);
        p.piece = x["piece"].t.empty() ? pieceEn(p.p) : cherche(pieces, x["piece"].t); if (p.piece < 0) return non("la place « " + p.id + " » est dans une pièce inconnue."); places.push_back(p);
    }
    for (auto& x : j["lampes"].l) { if (!neuf(lampes, x, "une lampe")) return false; Lampe a; a.id = x["id"].t; a.force = float(x["force"].n); if (!point(x["p"], a.p)) return non("la lampe « " + a.id + " » n'a pas de point p."); a.piece = x["piece"].t.empty() ? pieceEn(a.p) : cherche(pieces, x["piece"].t); lampes.push_back(a); }
    for (auto& x : j["rondes"].l) { if (!neuf(rondes, x, "une ronde")) return false; Ronde r; r.id = x["id"].t; for (auto& e : x["places"].l) { const int k = cherche(places, e.t); if (k < 0) return non("la ronde « " + r.id + " » passe par une place inconnue, « " + e.t + " »."); r.places.push_back(k); } if (r.places.empty()) return non("la ronde « " + r.id + " » est vide."); rondes.push_back(r); }
    if (!point(j["depart"]["p"], depart)) return non("il manque le départ.");
     capDepart = float(j["depart"]["cap"].n) * RAD;
    percer(); if (sol.n) border();
    return true;
}

/// La fiche donne la charnière et le sens du battant fermé ; on accepte aussi le milieu de l'ouverture, en gardant ce qui tombe vraiment entre les deux pièces.
bool Lieu::situer(Porte& p, std::string& err) {
    float mieux = -1e9f; bool vu = false;
    for (int k = 0; k < 6; ++k) {
        const float c = p.cap + (k == 1 || k == 5 ? PI / 2 : k == 2 ? PI : k == 3 ? -PI / 2 : 0); const P3 d{std::cos(c), std::sin(c), 0};
        const P3 a = k < 4 ? p.p : p.p - d * (p.largeur / 2), b = a + d * p.largeur, m = (a + b) * .5f; float note = k == 0 ? 1.5f : 0;
        bool cotes = false;
        for (int s = -1; s <= 1; s += 2) for (float e : {.35f, .6f, .85f}) {
            const P3 u{m.x - d.y * e * s, m.y + d.x * e * s, m.z}, v{m.x + d.y * e * s, m.y - d.x * e * s, m.z}; bool du = false, dv = false;
            for (auto& q : pieces[size_t(p.de)].boites) du |= q.loin(u.x, u.y) < .02f;
            for (auto& q : pieces[size_t(p.vers)].boites) dv |= q.loin(v.x, v.y) < .02f;
            cotes |= du && dv;
        }
        if (cotes) note += 6;
        if (marche.sol.n) { for (int i = 1; i < 10; ++i) { const P3 q = a + (b - a) * (i / 10.f); note += marche.sol.en(q.x, q.y) != Hauteurs::RIEN ? .4f : -.4f; } for (P3 q : {a - d * .15f, b + d * .15f}) note += marche.sol.en(q.x, q.y) == Hauteurs::RIEN ? .5f : 0; }
        if (note > mieux) mieux = note, p.a = a, p.b = b, p.milieu = m, vu = cotes;
    }
    if (!vu) { err = "Lieu : la porte « " + p.id + " » ne donne pas de « " + pieces[size_t(p.de)].id + " » vers « " + pieces[size_t(p.vers)].id + " » là où elle est posée."; return false; }
    return true;
}

int Lieu::pieceEn(P3 p) const {
    const int c = caseDe(p.x, p.y); if (c >= 0 && !pieceDe_.empty() && pieceDe_[size_t(c)] >= 0) return pieceDe_[size_t(c)];
    int r = -1; float mieux = 1e9f;
    for (size_t i = 0; i < pieces.size(); ++i) for (auto& b : pieces[i].boites) { const float d = b.loin(p.x, p.y) + (p.z < pieces[i].bas - 1 || p.z > pieces[i].haut + 1 ? .5f : 0); if (d < mieux) mieux = d, r = int(i); }
    return r;
}
const std::string& Lieu::matiere(P3 p) const {
    for (size_t i = sols.size(); i--;) if (sols[i].first.dedans(p.x, p.y)) return sols[i].second;
    static const std::string rien; const int k = pieceEn(p); return k < 0 ? rien : pieces[size_t(k)].sol;
}

/// Chaque case du sol appartient à une pièce, seuils compris. Ce qui reste sans pièce est de la maçonnerie.
void Lieu::decouper() {
    const auto& s = marche.sol; const int n = s.n; pieceDe_.assign(size_t(n) * n, -1); porteDe_.assign(size_t(n) * n, -1);
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
        const float x = s.x0 + (i + .5f) * s.pas, y = s.y0 + (j + .5f) * s.pas; float petite = 1e9f;
        for (size_t k = 0; k < pieces.size(); ++k) for (auto& b : pieces[k].boites) if (b.dedans(x, y) && (b.x1 - b.x0) * (b.y1 - b.y0) < petite) petite = (b.x1 - b.x0) * (b.y1 - b.y0), pieceDe_[size_t(j) * n + i] = int16_t(k);
    }
    std::queue<int> q; for (int c = 0; c < n * n; ++c) if (pieceDe_[size_t(c)] >= 0 && s.h[size_t(c)] != Hauteurs::RIEN) q.push(c);
    while (!q.empty()) {
        const int c = q.front(); q.pop(); const int i = c % n, j = c / n;
        for (int k = 0; k < 4; ++k) { const int u = i + (k == 0) - (k == 1), v = j + (k == 2) - (k == 3); if (s.brut(u, v) == Hauteurs::RIEN) continue; const int o = v * n + u; if (pieceDe_[size_t(o)] < 0) pieceDe_[size_t(o)] = pieceDe_[size_t(c)], q.push(o); }
    }
    // La bande de chaque porte, et de quel côté on se trouve en la franchissant.
    for (size_t k = 0; k < portes.size(); ++k) {
        const Porte& p = portes[k]; const float r = std::max(.16f, 1.5f * s.pas), dx = p.b.x - p.a.x, dy = p.b.y - p.a.y;
        const int c = caseDe(p.milieu.x, p.milieu.y), e = int(std::ceil((p.largeur / 2 + r) / s.pas)) + 1; if (c < 0) continue;
        // du côté de « de » : le signe pour lequel une case proche est dans cette pièce
        float signe = 1; for (float d : {.35f, .6f, .85f}) for (int g = -1; g <= 1; g += 2) for (auto& b : pieces[size_t(p.de)].boites) if (b.loin(p.milieu.x - dy / p.largeur * d * g, p.milieu.y + dx / p.largeur * d * g) < .02f) { signe = float(g); d = 2; }
        for (int v = -e; v <= e; ++v) for (int u = -e; u <= e; ++u) {
            const int i = c % n + u, j = c / n + v; if (s.brut(i, j) == Hauteurs::RIEN) continue;
            const float x = s.x0 + (i + .5f) * s.pas, y = s.y0 + (j + .5f) * s.pas; if (versSegment(x, y, p.a, p.b) > r) continue;
            porteDe_[size_t(j) * n + i] = int16_t(k); const float cote = (-dy * (x - p.a.x) + dx * (y - p.a.y)) * signe; pieceDe_[size_t(j) * n + i] = int16_t(cote > 0 ? p.de : p.vers);
        }
    }
}

/// Les passages : un par porte, et un tous les 80 cm là où deux pièces communiquent sans porte.
void Lieu::percer() {
    for (size_t k = 0; k < portes.size(); ++k) seuils.push_back({portes[k].milieu, portes[k].de, portes[k].vers, int(k)});
    const auto& s = marche.sol; const int n = s.n;
    if (!n) {   // sans grille : deux pièces qui se touchent sans porte communiquent
        for (size_t a = 0; a < pieces.size(); ++a) for (size_t b = a + 1; b < pieces.size(); ++b) {
            bool porte = false, touche = false; for (auto& p : portes) porte |= (p.de == int(a) && p.vers == int(b)) || (p.de == int(b) && p.vers == int(a));
            P3 m; for (auto& u : pieces[a].boites) for (auto& v : pieces[b].boites) { const float x0 = std::max(u.x0, v.x0), x1 = std::min(u.x1, v.x1), y0 = std::max(u.y0, v.y0), y1 = std::min(u.y1, v.y1); if (x1 - x0 > -.35f && y1 - y0 > -.35f && std::max(x1 - x0, y1 - y0) > .6f) touche = true, m = {(x0 + x1) / 2, (y0 + y1) / 2, 0}; }
            if (touche && !porte) seuils.push_back({m, int(a), int(b), -1});
        }
        return;
    }
    std::map<std::pair<int, int>, std::vector<P3>> bords;
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) for (int k = 0; k < 2; ++k) {
        const int u = i + (k == 0), v = j + (k == 1); if (u >= n || v >= n) continue; const float h = s.brut(i, j), g = s.brut(u, v); if (h == Hauteurs::RIEN || g == Hauteurs::RIEN || std::abs(h - g) > Promenade::MARCHE) continue;
        const size_t c = size_t(j) * n + i, o = size_t(v) * n + u; const int a = pieceDe_[c], b = pieceDe_[o]; if (a == b || a < 0 || b < 0 || porteDe_[c] >= 0 || porteDe_[o] >= 0 || !(marche.libre[c] || marche.libre[o])) continue;
        bords[{std::min(a, b), std::max(a, b)}].push_back({s.x0 + (i + .5f + .5f * (k == 0)) * s.pas, s.y0 + (j + .5f + .5f * (k == 1)) * s.pas, (h + g) / 2});
    }
    for (auto& [ab, v] : bords) {   // regroupés par poignées de 80 cm, chacune représentée par son point le plus central
        std::vector<P3> reste = v;
        while (!reste.empty()) {
            const P3 o = reste.front(); std::vector<P3> ici, autre; for (P3 p : reste) (plat(p, o) <= .8f ? ici : autre).push_back(p);
            P3 m; for (P3 p : ici) m = m + p * (1.f / float(ici.size())); const P3 r = *std::min_element(ici.begin(), ici.end(), [&](P3 a, P3 b) { return plat(a, m) < plat(b, m); });
            seuils.push_back({r, ab.first, ab.second, -1}); reste.swap(autre);
        }
    }
}

/// Distance exacte à l'obstacle le plus proche, portes comptées comme des murs (Felzenszwalb, deux passes).
void Lieu::border() {
    const auto& s = marche.sol; const int n = s.n; bord_.assign(size_t(n) * n, 1e9f);
    for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
        const float h = s.brut(i, j); bool plein = h == Hauteurs::RIEN || porteDe_[size_t(j) * n + i] >= 0;
        for (int k = 0; k < 4 && !plein; ++k) { const float v = s.brut(i + (k == 0) - (k == 1), j + (k == 2) - (k == 3)); plein = v != Hauteurs::RIEN && std::abs(v - h) > Promenade::MARCHE; }
        if (plein) bord_[size_t(j) * n + i] = 0;
    }
    std::vector<float> f(size_t(n), 0.f), z(size_t(n) + 1); std::vector<int> v(size_t(n), 0);
    auto passe = [&](auto en) {
        for (int i = 0; i < n; ++i) f[size_t(i)] = en(i);
        int k = 0; v[0] = 0; z[0] = -1e20f; z[1] = 1e20f;
        for (int q = 1; q < n; ++q) { float t; for (;;) { const int p = v[size_t(k)]; t = ((f[size_t(q)] + float(q) * q) - (f[size_t(p)] + float(p) * p)) / float(2 * q - 2 * p); if (t > z[size_t(k)] || k == 0) break; --k; } if (t <= z[size_t(k)]) v[size_t(k)] = q; else ++k, v[size_t(k)] = q, z[size_t(k)] = t; z[size_t(k) + 1] = 1e20f; }
        k = 0; for (int q = 0; q < n; ++q) { while (z[size_t(k) + 1] < float(q)) ++k; const int p = v[size_t(k)]; en(q) = float(q - p) * float(q - p) + f[size_t(p)]; }
    };
    for (int i = 0; i < n; ++i) passe([&](int j) -> float& { return bord_[size_t(j) * n + i]; });
    for (int j = 0; j < n; ++j) passe([&](int i) -> float& { return bord_[size_t(j) * n + i]; });
    for (auto& d : bord_) d = std::max(0.f, (std::sqrt(d) - .5f) * s.pas);
}
float Lieu::bord(float x, float y) const {
    const auto& s = marche.sol; const float u = (x - s.x0) / s.pas - .5f, v = (y - s.y0) / s.pas - .5f; const int i = int(std::floor(u)), j = int(std::floor(v)); if (i < 0 || j < 0 || i + 1 >= s.n || j + 1 >= s.n || bord_.empty()) return 0;
    const float a = u - i, b = v - j; const size_t c = size_t(j) * s.n + i; return (bord_[c] * (1 - a) + bord_[c + 1] * a) * (1 - b) + (bord_[c + s.n] * (1 - a) + bord_[c + s.n + 1] * a) * b;
}

/// Un meuble ne cache pas (on voit par-dessus), un mur cache : c'est un vide sans pièce, ou un vide au bout duquel la pièce a changé.
bool Lieu::droit(P3 a, P3 b, const std::vector<EtatPorte>& portesEtat, float* ouvert) const {
    if (ouvert) *ouvert = 1;
    if (!marche.sol.n) return true;
    const float l = plat(a, b); const int n = std::max(1, int(l / (marche.sol.pas * .7f))); bool vide = false, sans = false; int avant = pieceEn(a), derniere = -1; float debut = 0;
    for (int i = 0; i <= n; ++i) {
        const float t = float(i) / n; const P3 p = a + (b - a) * t; const int c = caseDe(p.x, p.y);
        if (c < 0) continue;
        const int d = porteDe_[size_t(c)];
        if (d >= 0 && d != derniere) {   // franchir l'ouverture, pas seulement la frôler
            const Porte& q = portes[size_t(d)]; auto cote = [&](P3 o) { return (q.b.x - q.a.x) * (o.y - q.a.y) - (q.b.y - q.a.y) * (o.x - q.a.x); };
            if (cote(a) * cote(b) < 0) { derniere = d; const float part = portesEtat[size_t(d)].part; if (ouvert) *ouvert = std::min(*ouvert, part); else if (part < .15f) return false; }
        }
        const int k = pieceDe_[size_t(c)];
        if (marche.sol.h[size_t(c)] == Hauteurs::RIEN) { if (!vide) vide = true, sans = false, debut = t * l; sans |= k < 0; if (k >= 0 && k != avant && !sans) return false; }
        else { if (vide && (sans || k != avant)) return false; vide = false; avant = k; }
    }
    if (!vide) return true;
    const int fin = caseDe(b.x, b.y), k = fin < 0 ? -1 : pieceDe_[size_t(fin)];   // le but est pris dans un meuble, un mur ou une masse
    return k >= 0 ? !sans && k == avant : l - debut <= 1.2f;
}
bool Lieu::libre(P3 a, P3 b) const {
    const float l = plat(a, b); const int n = std::max(1, int(std::ceil(l / (marche.sol.pas * .5f)))); float z = a.z;
    for (int i = 1; i <= n; ++i) { const P3 p = a + (b - a) * (float(i) / n); if (!marche.tient(p.x, p.y, z)) return false; z = marche.sol.en(p.x, p.y); }
    return true;
}
}  // namespace traque
