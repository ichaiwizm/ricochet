#include "BoisMarque.hpp"
#include <algorithm>
#include <cstring>

namespace etabli::bois {
uint32_t melange(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
}
Essence essence(Matiere m) {
    switch (m) {  // bout / travers : NIBIO pour le pin ; Forests 2020 11(8) 878 pour pin et chêne ; frêne supposé d'après sa densité
        case Matiere::Chene: return {27.8e6f, 52e6f, 640e6f, .62f, 12.5e9f, 550};
        case Matiere::Frene: return {33e6f, 60e6f, 700e6f, .60f, 13e9f, 600};
        default: return {15e6f, 40e6f, 560e6f, .44f, 11e9f, 320};
    }
}

// ---------------------------------------------------------------- l'outil
void Outil::ajouter(const Sommet* s, const uint32_t* k, size_t n, const Pose& p) {
    for (size_t i = 0; i + 2 < n; i += 3) t.push_back({placer(p, s[k[i]].p), placer(p, s[k[i + 1]].p), placer(p, s[k[i + 2]].p)});
}
void Outil::ajouter(const std::vector<V3>& p, const std::vector<uint32_t>& k) {
    for (size_t i = 0; i + 2 < k.size(); i += 3) t.push_back({p[k[i]], p[k[i + 1]], p[k[i + 2]]});
}
namespace {
/// Fond les triangles d'une zone lisse : la grille est au quart de millimètre, une frappe polie n'a pas besoin de triangles plus fins qu'elle.
/// Un groupe d'un millimètre et demi ne se réduit que si toutes ses normales tiennent dans un degré et demi : écart de forme sous 0,02 mm.
void fondre(std::vector<Outil::Tri>& t, double zone, double accord) {
    struct Pt { int64_t k; uint32_t i; }; std::vector<Pt> o; o.reserve(t.size() * 3); auto at = [&](uint32_t i) -> V3& { auto& f = t[i / 3]; return i % 3 == 0 ? f.a : i % 3 == 1 ? f.b : f.c; };
    auto cle = [](V3 p, double g) { auto q = [&](float v) { return int64_t(std::floor(std::round(v * 2e5) * 5e-6 / g + .371)) & 0x1fffff; }; return q(p.x) << 42 | q(p.y) << 21 | q(p.z); };
    for (uint32_t i = 0; i < t.size() * 3; ++i) o.push_back({cle(at(i), zone), i});
    std::sort(o.begin(), o.end(), [](const Pt& a, const Pt& b) { return a.k != b.k ? a.k < b.k : a.i < b.i; });
    std::vector<W> n(t.size()); for (size_t i = 0; i < t.size(); ++i) n[i] = cross(W(t[i].b) - W(t[i].a), W(t[i].c) - W(t[i].a));
    std::vector<std::pair<uint32_t, V3>> vers;
    for (size_t a = 0; a < o.size();) { size_t b = a; W m, c; while (b < o.size() && o[b].k == o[a].k) { m = m + n[o[b].i / 3]; c = c + W(at(o[b].i)); ++b; }
        m = unite(m); c = c * (1. / double(b - a)); bool lisse = true; size_t pres = a; double d = 1e9;
        for (size_t k = a; k < b && lisse; ++k) { lisse = dot(unite(n[o[k].i / 3], m), m) > accord; double e = norme(W(at(o[k].i)) - c); if (e < d) { d = e; pres = k; } }
        if (lisse) { V3 q = at(o[pres].i); for (size_t k = a; k < b; ++k) vers.push_back({o[k].i, q}); }
        a = b; }
    for (auto& v : vers) at(v.first) = v.second;
    std::erase_if(t, [](const Outil::Tri& f) { return norme(cross(W(f.b) - W(f.a), W(f.c) - W(f.a))) < 1e-14; });
}
}  // namespace
void Outil::fermer() {
    g.clear(); if (t.empty()) return; fondre(t, .0015, .99966);
    V3 a = t[0].a, b = a;
    for (auto& f : t) for (V3 p : {f.a, f.b, f.c}) { a = {std::min(a.x, p.x), std::min(a.y, p.y), std::min(a.z, p.z)}; b = {std::max(b.x, p.x), std::max(b.y, p.y), std::max(b.z, p.z)}; }
    float e = std::max({b.x - a.x, b.y - a.y, b.z - a.z, 1e-6f});
    auto code = [&](const Tri& f) {
        uint32_t c = 0; float q[3] = {(f.a.x + f.b.x + f.c.x) / 3 - a.x, (f.a.y + f.b.y + f.c.y) / 3 - a.y, (f.a.z + f.b.z + f.c.z) / 3 - a.z};
        for (int d = 0; d < 3; ++d) { uint32_t v = uint32_t(std::min(1023.f, q[d] / e * 1023)); for (int k = 0; k < 10; ++k) c |= ((v >> k) & 1u) << (3 * k + d); }
        return c;
    };
    std::vector<std::pair<uint32_t, uint32_t>> o(t.size()); for (uint32_t i = 0; i < t.size(); ++i) o[i] = {code(t[i]), i};
    std::sort(o.begin(), o.end());
    std::vector<Tri> r; r.reserve(t.size()); for (auto& x : o) r.push_back(t[x.second]); t.swap(r);
    for (uint32_t i = 0; i < t.size(); i += 48) {
        Groupe q{{}, 0, i, uint32_t(std::min<size_t>(t.size(), i + 48))}; W c;
        for (uint32_t k = q.debut; k < q.fin; ++k) c = c + W(t[k].a) + W(t[k].b) + W(t[k].c);
        c = c * (1. / (3 * (q.fin - q.debut))); q.centre = c;
        for (uint32_t k = q.debut; k < q.fin; ++k) for (V3 p : {t[k].a, t[k].b, t[k].c}) q.rayon = std::max(q.rayon, float(norme(W(p) - c)));
        g.push_back(q);
    }
}

// ---------------------------------------------------------------- la face
void Face::preparer(float (*d)(float, float, float)) {
    ml = (r->largeur + 1) / 2; mh = (r->hauteur + 1) / 2; mou.resize(size_t(ml) * mh);
    for (int j = 0; j < mh; ++j) for (int i = 0; i < ml; ++i) {
        // trois relevés en travers du fil : une veine dure est plus étroite que la case, un seul la hacherait en marches
        W p = W(r->origine) + W(r->u) * ((2 * i + 1) * r->pas) + W(r->v) * ((2 * j + 1) * r->pas), t = W(std::fabs(fil[0]) >= std::fabs(fil[1]) ? r->v : r->u) * (r->pas * 2 / 3); float q = 0; for (int k = -1; k < 2; ++k) { const W a = p + t * k; q += d(float(a.x), float(a.y), float(a.z)); }
        mou[size_t(j) * ml + i] = float(borne(q / 3, .25, 4));
    }
}
float Face::durete() const {  // Hankinson, entre le travers et le bout
    float c = fil[2] * fil[2], s = 1 - c; return bois.travers * bois.fil / (bois.fil * s + bois.travers * c);
}
bool Face::ici(W p, int& i, int& j) const {
    W q = p - W(r->origine); i = int(std::floor(dot(q, r->u) / r->pas)); j = int(std::floor(dot(q, r->v) / r->pas));
    return i >= 0 && j >= 0 && i < r->largeur && j < r->hauteur;
}
void Face::change(int x0, int y0, int x1, int y1) {
    r->x0 = std::min(r->x0, std::max(0, x0)); r->y0 = std::min(r->y0, std::max(0, y0));
    r->x1 = std::max(r->x1, std::min(r->largeur, x1)); r->y1 = std::max(r->y1, std::min(r->hauteur, y1)); ++r->version;
}

namespace {
constexpr float LOIN = 1e9f, RAMPE = 4e-5f, FROTTE = .35f, RETOUR = .55f;
constexpr int BORD = 26;
/// L'enveloppe basse de l'outil sur la grille de la face, hauteurs le long de n.
struct Carte { int x0 = 0, y0 = 0, l = 0, h = 0; std::vector<float> bas; float mini = LOIN; };
struct Atelier { Carte c; std::vector<float> g, d, e, reste, leve, balaye; std::vector<int> ou; std::vector<float> pts; };
Atelier& atelier() { static thread_local Atelier a; return a; }

/// Rend faux si rien de l'outil n'est au-dessus de la face à portée.
bool projeter(const Face& f, const Outil& o, const Pose& p, float portee, Carte& c) {
    const Relief& r = *f.r; float ip = 1 / r.pas;
    W ex = tourner(p.q, {1, 0, 0}), ey = tourner(p.q, {0, 1, 0}), ez = tourner(p.q, {0, 0, 1}), t = W(p.p) - W(r.origine);
    float m[3][4]; W ax[3] = {W(r.u) * ip, W(r.v) * ip, W(f.n)};
    for (int k = 0; k < 3; ++k) { m[k][0] = float(dot(ax[k], ex)); m[k][1] = float(dot(ax[k], ey)); m[k][2] = float(dot(ax[k], ez)); m[k][3] = float(dot(ax[k], t)); }
    auto X = [&](V3 a, int k) { return m[k][0] * a.x + m[k][1] * a.y + m[k][2] * a.z + m[k][3]; };
    float mini = LOIN;
    // un groupe entier au-dessus de la face borne déjà le point bas : presque tous les autres se sautent
    for (auto& q : o.g) { const float R = q.rayon * ip, x = X(q.centre, 0), y = X(q.centre, 1); if (x > R && y > R && x + R < r.largeur && y + R < r.hauteur) mini = std::min(mini, X(q.centre, 2) + q.rayon + 1e-6f); }
    for (auto& q : o.g) { float x = X(q.centre, 0), y = X(q.centre, 1), R = q.rayon * ip; if (x + R < 0 || y + R < 0 || x - R > r.largeur || y - R > r.hauteur) continue;
        if (X(q.centre, 2) - q.rayon >= mini) continue;
        for (uint32_t k = q.debut; k < q.fin; ++k) for (V3 a : {o.t[k].a, o.t[k].b, o.t[k].c}) { float z = X(a, 2); if (z < mini) { float u = X(a, 0), v = X(a, 1); if (u >= -2 && v >= -2 && u <= r.largeur + 2 && v <= r.hauteur + 2) mini = z; } } }
    if (mini == LOIN) return false;
    float haut = mini + portee; auto& pts = atelier().pts; pts.clear();
    float bx0 = LOIN, by0 = LOIN, bx1 = -LOIN, by1 = -LOIN;
    for (auto& q : o.g) { if (X(q.centre, 2) - q.rayon > haut) continue;
        for (uint32_t k = q.debut; k < q.fin; ++k) { const auto& T = o.t[k];
            float az = X(T.a, 2), bz = X(T.b, 2), cz = X(T.c, 2); if (std::min({az, bz, cz}) > haut) continue;
            float a0 = X(T.a, 0), a1 = X(T.a, 1), b0 = X(T.b, 0), b1 = X(T.b, 1), c0 = X(T.c, 0), c1 = X(T.c, 1);
            float x0 = std::min({a0, b0, c0}), x1 = std::max({a0, b0, c0}), y0 = std::min({a1, b1, c1}), y1 = std::max({a1, b1, c1});
            if (x1 < 0 || y1 < 0 || x0 > r.largeur || y0 > r.hauteur) continue;
            bx0 = std::min(bx0, x0); bx1 = std::max(bx1, x1); by0 = std::min(by0, y0); by1 = std::max(by1, y1);
            for (float v : {a0, a1, az, b0, b1, bz, c0, c1, cz}) pts.push_back(v); } }
    if (pts.empty()) return false;
    c.x0 = std::max(0, int(bx0) - BORD); c.y0 = std::max(0, int(by0) - BORD);
    c.l = std::min(r.largeur, int(bx1) + BORD + 1) - c.x0; c.h = std::min(r.hauteur, int(by1) + BORD + 1) - c.y0; if (c.l <= 0 || c.h <= 0) return false;
    c.bas.assign(size_t(c.l) * c.h, LOIN); c.mini = mini;
    auto poser = [&](float x, float y, float z) { int i = int(std::floor(x)) - c.x0, j = int(std::floor(y)) - c.y0; if (i >= 0 && j >= 0 && i < c.l && j < c.h) { float& b = c.bas[size_t(j) * c.l + i]; if (z < b) b = z; } };
    for (size_t k = 0; k < pts.size(); k += 9) { const float* q = &pts[k];
        float ax_ = q[0] - c.x0 - .5f, ay = q[1] - c.y0 - .5f, bx = q[3] - c.x0 - .5f, by = q[4] - c.y0 - .5f, cx = q[6] - c.x0 - .5f, cy = q[7] - c.y0 - .5f;  // centres aux entiers
        float A = (bx - ax_) * (cy - ay) - (by - ay) * (cx - ax_); bool dedans = false;
        if (std::fabs(A) > 1e-9f) {
            float dx = ((q[5] - q[2]) * (cy - ay) - (q[8] - q[2]) * (by - ay)) / A, dy = ((q[8] - q[2]) * (bx - ax_) - (q[5] - q[2]) * (cx - ax_)) / A;
            int y0 = std::max(0, int(std::ceil(std::min({ay, by, cy})))), y1 = std::min(c.h - 1, int(std::floor(std::max({ay, by, cy}))));
            for (int j = y0; j <= y1; ++j) {  // les deux bords à cette ligne
                float g = LOIN, d = -LOIN; const float P[3][2] = {{ax_, ay}, {bx, by}, {cx, cy}};
                for (int e = 0; e < 3; ++e) { const float *s = P[e], *u = P[(e + 1) % 3]; if ((s[1] <= j) == (u[1] <= j) && s[1] != j && u[1] != j) continue; if (s[1] == u[1]) { g = std::min({g, s[0], u[0]}); d = std::max({d, s[0], u[0]}); continue; }
                    float x = s[0] + (u[0] - s[0]) * (j - s[1]) / (u[1] - s[1]); g = std::min(g, x); d = std::max(d, x); }
                int x0 = std::max(0, int(std::ceil(g))), x1 = std::min(c.l - 1, int(std::floor(d))); float* b = &c.bas[size_t(j) * c.l];
                float z = q[2] + (x0 - ax_) * dx + (j - ay) * dy;
                for (int i = x0; i <= x1; ++i) { float w = z + dx * (i - x0); b[i] = w < b[i] ? w : b[i]; dedans = true; }
            }
        }
        if (!dedans) { int m_ = q[2] < q[5] ? (q[2] < q[8] ? 0 : 6) : (q[5] < q[8] ? 3 : 6); poser(q[m_], q[m_ + 1], q[m_ + 2]); }  // plus petit qu'une case
    }
    return true;
}
/// La tête du clou, poussée devant l'outil : elle descend avec lui.
void ajouterDisque(const Face& f, const Disque& d, Carte& c) {
    if (!d.est) return; const Relief& r = *f.r; W q = d.centre - W(r.origine); double cn = dot(d.axe, f.n); if (cn < .3) return;
    float x = float(dot(q, r.u) / r.pas) - .5f - c.x0, y = float(dot(q, r.v) / r.pas) - .5f - c.y0, z = float(dot(q, f.n)); float R = d.rayon / r.pas, T = d.trou / r.pas;
    float px = float(-dot(d.axe, r.u) / cn * r.pas), py = float(-dot(d.axe, r.v) / cn * r.pas);
    for (int j = std::max(0, int(y - R - 1)); j <= std::min(c.h - 1, int(y + R + 1)); ++j) for (int i = std::max(0, int(x - R - 1)); i <= std::min(c.l - 1, int(x + R + 1)); ++i) {
        float a = i - x, b = j - y, l = a * a + b * b; if (l > R * R) continue; float& k = c.bas[size_t(j) * c.l + i];
        if (l < T * T) k = LOIN; else k = std::min(k, z + a * px + b * py); }
}

struct Pression { const float *g, *d, *e; size_t n; float H, a; };  // écart, dureté relative, écrasement déjà là (mm)
inline float P0(float e) { return e * (1 + e * (.05f + e * .002667f)); }
inline float p0(float e) { return 1 + e * (.1f + e * .008f); }  // réglé sur l'essai Janka du pin sylvestre
/// Travail plastique et force pour une descente δ : pression qui monte quand les cellules du bois se ferment.
void evaluer(const Pression& p, float delta, double& W_, double& F_, double& A_) {
    float w[8] = {}, f[8] = {}, a[8] = {}; double Ws = 0, Fs = 0, As = 0; size_t n = p.n & ~size_t(7);
    for (size_t k = 0; k < n; k += 8) {
        for (int i = 0; i < 8; ++i) { float d = delta - p.g[k + i]; d = d > 0 ? d : 0; float m = d * 1000, e = p.e[k + i], q = d < RAMPE ? d / RAMPE : 1.f, h = p.d[k + i];
            w[i] += h * ((P0(e + m) - P0(e)) * 1e-3f - (d < RAMPE ? d - .5f * d * q : .5f * RAMPE)); f[i] += h * q * p0(e + m); a[i] += d > 0 ? 1.f : 0.f; }
        if ((k & 1023) == 1016 || k + 8 >= n) for (int i = 0; i < 8; ++i) { Ws += w[i]; Fs += f[i]; As += a[i]; w[i] = f[i] = a[i] = 0; }
    }
    for (size_t k = n; k < p.n; ++k) { float d = delta - p.g[k]; if (d <= 0) continue; float m = d * 1000, e = p.e[k], q = d < RAMPE ? d / RAMPE : 1.f;
        Ws += p.d[k] * ((P0(e + m) - P0(e)) * 1e-3f - (d < RAMPE ? d - .5f * d * q : .5f * RAMPE)); Fs += p.d[k] * q * p0(e + m); As += 1; }
    double c = double(p.H) * p.a; W_ = std::max(0., Ws * c); F_ = Fs * c; A_ = As * p.a;
}

/// Bords de la marque, dans un sens : fibres tirées vers le bas, arrachées ou relevées.
struct Bordure { float garde, court, long_; bool fibre; };
void border(float* R, float* L, int n, int pas, const Bordure& b, uint32_t graine, int ligne, int depart) {
    auto voisin = [&](float y) { const int a = int(std::floor(y)); const float u = y - a; return hasard(graine + 9, uint32_t(a)) * (1 - u) + hasard(graine + 9, uint32_t(a + 1)) * u; };  // d'une fibre à l'autre, sans peigne
    for (int sens = 0; sens < 2; ++sens) {
        float s = 0, lift = 0; bool dedans = true, brut = false; int tient = -1;
        for (int k = 0; k < n; ++k) { int i = sens ? n - 1 - k : k; float& r = R[i * pas]; float D = r;
            if (D >= s * .98f) { s = D; dedans = true; tient = -1; lift = 0; continue; }
            if (dedans) { float marche = s - D;
                if (marche < 2e-5f) { s = D; continue; }
                const float fort = std::min(1.f, marche / 7e-4f);
                if (tient < 0 && b.fibre) {  // les fibres voisines cassent à peu près au même endroit, jamais tout à fait
                    float y = ligne / 5.f; int a = int(std::floor(y)); float u = y - a, large = hasard(graine + 3, uint32_t(a), uint32_t((i + depart) >> 6)) * (1 - u) + hasard(graine + 3, uint32_t(a + 1), uint32_t((i + depart) >> 6)) * u; float tire = std::min(1.f, .25f + marche / 6e-4f); tient = marche > 1e-4f ? int((large * 2.4f + voisin(ligne / 3.4f + 57.f) * 1.3f) * tire) : 0; brut = tient > 0; }  // même peu profond, le bord s'effiloche
                if (tient > 0) { --tient; s *= .84f - .2f * voisin(ligne / 2.8f + 23.f); r = std::max(D, s); continue; }
                dedans = false; if (b.fibre && marche > 8e-5f) { const float h = voisin(ligne / 2.8f + 91.f); lift = marche * .2f * h * h * std::sqrt(fort); }
                s *= b.court + (b.long_ - b.court) * (1 - fort) * (1 - fort) + (b.fibre ? .22f * (voisin(ligne / 3.f) - .4f) * fort : 0);
            } else s = std::max(0.f, s * (brut ? b.garde * b.garde : b.garde) - 3e-6f);  // s'éteint avant le bord du calcul
            r = std::max(D, s); if (lift > 1e-6f) { L[i * pas] = std::max(L[i * pas], lift); lift *= .72f; }
            if (s < 2e-6f) { s = 0; }
        }
    }
}

Marque resoudre(Face& f, const Outil& o, const Pose& pose, float energie, float force, float masse, W glisse, Aide aide, const Disque& disque, bool ecrire) {
    Marque M; Atelier& T = atelier(); Carte& c = T.c; Relief& r = *f.r; float pas = r.pas, mini = LOIN; bool choc = energie >= 0;
    float H = f.durete() * (choc ? VIVACITE : 1.f), portee = .0035f; double delta = 0, w = 0, F = 0, A = 0, de = 0; float forme = 1;
    if (choc ? energie <= 0 : force <= 0) return M;
    for (int essai = 0; essai < 3; ++essai, portee *= 3.5f) {
        if (!projeter(f, o, pose, portee, c)) return M;
        ajouterDisque(f, disque, c);
        mini = LOIN; for (int j = 0; j < c.h; ++j) { const float* b = &c.bas[size_t(j) * c.l]; const float* s = &r.creux[size_t(j + c.y0) * r.largeur + c.x0]; for (int i = 0; i < c.l; ++i) { float g = b[i] - s[i]; mini = g < mini ? g : mini; } }
        float libre = c.mini + portee - mini; if (libre < portee * .3f) continue;  // le point bas de l'outil est dans un creux ou hors du bois
        T.g.clear(); T.d.clear(); T.e.clear(); double sx = 0, sy = 0, sxx = 0, syy = 0, sn = 0;
        for (int j = 0; j < c.h; ++j) { const float* b = &c.bas[size_t(j) * c.l]; const float* s = &r.creux[size_t(j + c.y0) * r.largeur + c.x0];
            for (int i = 0; i < c.l; ++i) { float g = b[i] - s[i] - mini; if (g > libre) continue; T.g.push_back(g); T.d.push_back(f.relatif(i + c.x0, j + c.y0)); T.e.push_back(std::min(12.f, std::max(0.f, -s[i] * 2000))); } }
        auto fin = [&](double D) {  // descente élastique de toute la masse du bois sous l'empreinte
            double a = std::sqrt(A / 3.14159265); return a > 0 ? std::min(F / (2 * a * f.bois.module) * f.epaisseur / (f.epaisseur + .7 * a), .004) : 0. * D; };
        for (int tour = 0; tour < 2; ++tour) {
            Pression p{T.g.data(), T.d.data(), T.e.data(), T.g.size(), H * forme, pas * pas}; double bas = 0, haut = libre; delta = std::min(.0004, haut * .5);
            for (int k = 0; k < 24; ++k) { evaluer(p, float(delta), w, F, A); de = fin(delta); double y, dy;
                if (choc) { y = w + .5 * F * de + aide.f0 * delta + .5 * aide.f1 * delta * delta - energie; dy = F * 1.2 + aide.f0 + aide.f1 * delta; }
                else { y = F - force; dy = std::max(F / std::max(delta, 1e-6), 1.); }
                if (std::fabs(y) < 1e-3 * (choc ? energie : force) || haut - bas < 2e-8) break;
                (y > 0 ? haut : bas) = delta; double s = delta - y / std::max(dy, 1e-3); delta = s > bas && s < haut ? s : .5 * (bas + haut); }
            if (tour) break;
            // une arête en travers du fil doit couper les fibres, une arête le long du fil les écarte
            if (std::fabs(f.fil[2]) > .7f) break;
            for (int j = 0; j < c.h; ++j) { const float* b = &c.bas[size_t(j) * c.l]; const float* s = &r.creux[size_t(j + c.y0) * r.largeur + c.x0];
                for (int i = 0; i < c.l; ++i) { float g = b[i] - s[i] - mini; if (g < delta) { sn++; sx += i; sy += j; sxx += double(i) * i; syy += double(j) * j; } } }
            if (sn < 4) break; double vx = sxx / sn - sx * sx / sn / sn + .1, vy = syy / sn - sy * sy / sn / sn + .1, q = (vy - vx) / (vx + vy) * (f.fil[0] * f.fil[0] - f.fil[1] * f.fil[1]);
            forme = float(1 + .2 * q); if (std::fabs(q) < .1) break;
        }
        if (delta < libre * .97 || essai == 2) break;
    }
    if (mini == LOIN || delta <= 0) return M;
    M.profondeur = float(delta); M.force = float(F + aide.f0 + aide.f1 * delta); M.aire = float(A); M.touche = A > 0;
    double el = .5 * F * de;
    if (choc) { double v = std::sqrt(2 * energie / std::max(masse, 1e-3f)); M.rendue = float(std::min(el * RETOUR, double(energie))); M.absorbe = energie - M.rendue;
        M.duree = float(1.4 * (delta + de) / std::max(v, .05) + 1.57 * std::sqrt(masse * de / std::max(F, 1.))); }
    // surface touchée, puis glissement pendant le contact
    int l = c.l, h = c.h; T.reste.assign(size_t(l) * h, 0); double sx = 0, sy = 0, sn = 0;
    float vu = float(dot(glisse, r.u)), vv = float(dot(glisse, r.v)); int n = 0;
    if (choc) { double vt = std::sqrt(vu * vu + vv * vv), a = FROTTE * .65 * M.force / std::max(masse, 1e-3f), s = vt < a * M.duree ? vt * vt / (2 * a) : vt * M.duree - .5 * a * M.duree * M.duree; s = std::min(s, .008); if (vt > 1e-3) { vu *= float(s / vt); vv *= float(s / vt); } }
    { double s = std::sqrt(vu * vu + vv * vv); n = s > pas * .7 ? std::min(14, 1 + int(std::ceil(s / pas))) : 0; }
    const float* bas = c.bas.data(); float base = mini + float(delta);
    if (n) { T.balaye.assign(size_t(l) * h, LOIN);
        for (int k = 0; k < n; ++k) { float t = float(k) / (n - 1), d = base - float(delta) * (choc ? (t < .6f ? (1 - t / .6f) * (1 - t / .6f) : (t - .6f) * 1.2f) : 0.f), ox = vu / pas * t, oy = vv / pas * t; int ix = int(std::floor(ox)), iy = int(std::floor(oy)); float fx = ox - ix, fy = oy - iy;
            for (int j = std::max(0, iy + 1); j < std::min(h, h + iy); ++j) { const float *p = bas + size_t(j - iy) * l - ix, *q = p - l; float* z = &T.balaye[size_t(j) * l]; int x1 = std::min(l, l + ix);
                for (int i = std::max(0, ix + 1); i < x1; ++i) { float v = (p[i] * (1 - fx) + p[i - 1] * fx) * (1 - fy) + (q[i] * (1 - fx) + q[i - 1] * fx) * fy - d; z[i] = v < z[i] ? v : z[i]; } } }
        bas = T.balaye.data(); base = 0; }
    uint32_t G = melange(f.graine, 11); float creuxMax = 0;
    for (int j = 0; j < h; ++j) { const float* b = bas + size_t(j) * l; const float* s = &r.creux[size_t(j + c.y0) * r.largeur + c.x0]; float* R = &T.reste[size_t(j) * l]; int J = j + c.y0;
        for (int i = 0; i < l; ++i) { float D = s[i] - (b[i] - base); if (D <= 0) continue; float q = f.fondu(i + c.x0, J);
            // un écrasement très faible revient presque entier : le bord de la marque se fond
            float retour = std::min(.5f, .02f + .22f * q);  // le bois d'été, dur, revient plus que le bois de printemps
            R[i] = D * (1 - retour) * D / (D + 1.6e-4f * q); sx += i; sy += j; ++sn; } }
    if (sn == 0) return M;
    M.centre = W(r.origine) + W(r.u) * ((sx / sn + c.x0 + .5) * pas) + W(r.v) * ((sy / sn + c.y0 + .5) * pas);
    if (!ecrire) return M;
    T.leve.assign(size_t(l) * h, 0); float* R = T.reste.data(); float* L = T.leve.data();
    bool bout = std::fabs(f.fil[2]) > .7f, selonU = std::fabs(f.fil[0]) >= std::fabs(f.fil[1]);
    Bordure lelong{.905f, .16f, .8f, true}, travers{.74f, .3f, .8f, false}, debout{.62f, .3f, .7f, false};
    auto lignes = [&](const Bordure& b) { for (int j = 0; j < h; ++j) border(R + size_t(j) * l, L + size_t(j) * l, l, 1, b, G, j + c.y0, c.x0); };
    auto colonnes = [&](const Bordure& b) { for (int i = 0; i < l; ++i) border(R + i, L + i, h, l, b, G + 5, i + c.x0, c.y0); };
    if (bout) { lignes(debout); colonnes(debout); } else if (selonU) { lignes(lelong); colonnes(travers); } else { colonnes(lelong); lignes(travers); }
    // Le bois est tiré vers le bas autour de l'empreinte : bord arrondi sur un à deux millimètres, deux fois plus loin dans le sens du fil. Le détail des fibres se garde par-dessus.
    T.balaye.resize(size_t(l) * h); { float* B = T.balaye.data(); float fond = 0; for (size_t k = 0; k < size_t(l) * h; ++k) fond = std::max(fond, R[k]); const float ample = std::min(1.f, .3f + fond / 1.4e-3f);
        auto fondu3 = [&](const float* de, float* vers) { for (int j = 0; j < h; ++j) for (int i = 0; i < l; ++i) { const int a = std::max(0, i - 1), b = std::min(l - 1, i + 1), c_ = std::max(0, j - 1) * l, d = std::min(h - 1, j + 1) * l, m = j * l; vers[m + i] = .25f * de[m + i] + .125f * (de[m + a] + de[m + b] + de[c_ + i] + de[d + i]) + .0625f * (de[c_ + a] + de[c_ + b] + de[d + a] + de[d + b]); } };
        fondu3(R, B); std::vector<float>& fin = T.g; fin.resize(size_t(l) * h); fondu3(B, fin.data()); for (size_t k = 0; k < fin.size(); ++k) fin[k] = B[k] - fin[k];
        // le tour n'est pas le même partout : par endroits le bois se coupe net, ailleurs il descend en pente douce. Taches de cinq millimètres environ.
        constexpr int TACHE = 20, NIV = 17; float garde_[NIV]; static thread_local std::vector<uint8_t> doux; doux.resize(size_t(l) * h); const int gl = l / TACHE + 2; static thread_local std::vector<float> coin; coin.resize(size_t(gl) * (h / TACHE + 2));
        for (int j = 0; j < h / TACHE + 2; ++j) for (int i = 0; i < gl; ++i) coin[size_t(j) * gl + i] = hasard(G + 61, uint32_t(i), uint32_t(j));
        for (int j = 0; j < h; ++j) { const float y = float(j % TACHE) / TACHE; const float* c0 = &coin[size_t(j / TACHE) * gl]; const float* c1 = c0 + gl; for (int i = 0; i < l; ++i) { const int a = i / TACHE; const float x = float(i % TACHE) / TACHE, v = (c0[a] * (1 - x) + c0[a + 1] * x) * (1 - y) + (c1[a] * (1 - x) + c1[a + 1] * x) * y; doux[size_t(j) * l + i] = uint8_t((NIV - 1) * std::min(1.f, std::max(0.f, (v - .25f) * 2)) + .5f); } }
        auto etaler = [&](float* p, const uint8_t* d, int n, int saut) { for (int tour = 0; tour < 2; ++tour) { float m = 0; for (int k = 0; k < n; ++k) { float& x = p[k * saut]; m = x = x + (m - x) * garde_[d[k * saut]]; } m = 0; for (int k = n; k--;) { float& x = p[k * saut]; m = x = x + (m - x) * garde_[d[k * saut]]; } } };
        auto regler = [&](float cases) { for (int k = 0; k < NIV; ++k) garde_[k] = std::exp(-1 / std::max(.05f, cases * (.45f + 2.1f * k / (NIV - 1)))); };
        const float loin = float(.00060 / pas) * ample, pres = float(.00027 / pas) * ample, u = bout ? pres : selonU ? loin : pres, v = bout ? pres : selonU ? pres : loin;
        regler(u); for (int j = 0; j < h; ++j) etaler(B + size_t(j) * l, &doux[size_t(j) * l], l, 1); regler(v); for (int i = 0; i < l; ++i) etaler(B + i, &doux[i], h, l);
        // au bord franc, en travers du fil, quelques fibres cassent net et laissent une petite fente
        if (!bout) for (int j = 1; j + 1 < h; ++j) for (int i = 1; i + 1 < l; ++i) { const size_t k = size_t(j) * l + i, s_ = selonU ? 1 : size_t(l); const float g = std::fabs(B[k + s_] - B[k - s_]) / (2 * pas); if (g < .35f) continue; const int f_ = selonU ? j + c.y0 : i + c.x0, x_ = selonU ? i + c.x0 : j + c.y0; if (hasard(G, 77, uint32_t(f_)) < .2f) fin[k] += 3.2e-4f * std::min(1.f, (g - .35f) / .4f) * hasard(G, 78 + uint32_t(x_ >> 3), uint32_t(f_)); }
        for (int j = 0; j < h; ++j) for (int i = 0; i < l; ++i) { const size_t k = size_t(j) * l + i; const float bord = std::min(1.f, std::min({i, j, l - 1 - i, h - 1 - j}) / 8.f), x = B[k] + .8f * fin[k]; R[k] = std::max(0.f, (i + c.x0 < 8 || j + c.y0 < 8 || i + c.x0 > r.largeur - 9 || j + c.y0 > r.hauteur - 9 ? x : x * bord) - 2e-6f); } }
    for (int j = 0; j < h; ++j) { float* s = &r.creux[size_t(j + c.y0) * r.largeur + c.x0]; uint8_t* q = &r.ecrase[size_t(j + c.y0) * r.largeur + c.x0]; const float* a = R + size_t(j) * l; const float* v = L + size_t(j) * l;
        for (int i = 0; i < l; ++i) { if (a[i] <= 0 && v[i] <= 0) continue; s[i] += v[i] - a[i]; creuxMax = std::max(creuxMax, -s[i]);
            if (a[i] > 1e-5f) { float d = std::min(1.f, a[i] / 1.1e-3f), k = d * d * (3 - 2 * d) * (1.12f - .3f * f.fondu(i + c.x0, j + c.y0)), o_ = q[i] / 255.f;
                // la paroi : fibres cisaillées et tassées, plus sombres que le bois neuf, jamais plus claires
                const float gx = a[std::min(l - 1, i + 1)] - a[std::max(0, i - 1)], gy = R[size_t(std::min(h - 1, j + 1)) * l + i] - R[size_t(std::max(0, j - 1)) * l + i], pente = std::sqrt(gx * gx + gy * gy) / (2 * pas), t = std::min(1.f, std::max(0.f, (pente - .12f) / .6f));
                k = std::min(1.f, std::max({0.f, k, .95f * t * t * (3 - 2 * t)})); q[i] = uint8_t(255 * std::min(1.f, o_ + (1 - o_) * k * .7f) + .5f); } } }
    M.creuxMax = creuxMax; f.change(c.x0, c.y0, c.x0 + l, c.y0 + h); return M;
}
}  // namespace

Marque frapper(Face& f, const Outil& o, const Pose& p, float energie, float masse, W glisse, Aide a, Disque d, bool ecrire) { return resoudre(f, o, p, std::max(0.f, energie), 0, masse, glisse, a, d, ecrire); }
Marque appuyer(Face& f, const Outil& o, const Pose& p, float force, W deplacement, bool ecrire) { return resoudre(f, o, p, -1, force, 1, deplacement, {}, {}, ecrire); }

/// Le premier contact se joue dans les derniers millimètres de l'outil : on ne regarde plus haut que si un creux y oblige.
float distance(const Face& f, const Outil& o, const Pose& p, float portee) {
    Carte& c = atelier().c; constexpr float LEVRE = 1e-3f;  // une fibre relevée ne dépasse jamais d'un millimètre
    for (float vu = std::min(portee, .0025f);;) {
        if (!projeter(f, o, p, vu, c)) return LOIN; float m = LOIN;
        for (int j = 0; j < c.h; ++j) for (int i = 0; i < c.l; ++i) m = std::min(m, c.bas[size_t(j) * c.l + i] - f.r->creux[size_t(j + c.y0) * f.r->largeur + i + c.x0]);
        if (vu >= portee || m + LEVRE <= c.mini + vu) return m;
        vu = m < LOIN ? std::min(portee, std::max(vu * 1.5f, m + LEVRE - c.mini)) : portee;
    }
}
float auMoins(const Face& f, const Outil& o, const Pose& p) {
    const Relief& r = *f.r; const Q inv = conj(p.q); const W u = tourner(inv, r.u), v = tourner(inv, r.v), n = tourner(inv, f.n), d = W(p.p) - W(r.origine); const double x0 = dot(d, r.u), y0 = dot(d, r.v), z0 = dot(d, f.n), lu = r.largeur * r.pas, lv = r.hauteur * r.pas; double m = LOIN;
    for (auto& q : o.g) { const W c = q.centre; const double R = q.rayon + 1e-3, x = x0 + dot(c, u), y = y0 + dot(c, v); if (x < -R || y < -R || x > lu + R || y > lv + R || z0 + dot(c, n) - R >= m) continue;
        for (uint32_t k = q.debut; k < q.fin; ++k) for (const V3& a : {o.t[k].a, o.t[k].b, o.t[k].c}) m = std::min(m, z0 + dot(W(a), n)); }
    return float(m - 1.5e-3);  // une fibre relevée, et les arrondis
}

namespace {
template <class T> void autour(Face& f, W p, float rx, float ry, T&& faire) {  // cases dans un rectangle autour d'un point ; dx, dy en mètres
    Relief& r = *f.r; W q = p - W(r.origine); float x = float(dot(q, r.u)), y = float(dot(q, r.v)), P = r.pas;
    int x0 = std::max(0, int(std::floor((x - rx) / P))), x1 = std::min(r.largeur - 1, int(std::floor((x + rx) / P))), y0 = std::max(0, int(std::floor((y - ry) / P))), y1 = std::min(r.hauteur - 1, int(std::floor((y + ry) / P)));
    if (x0 > x1 || y0 > y1) return;
    for (int j = y0; j <= y1; ++j) for (int i = x0; i <= x1; ++i) faire(size_t(j) * r.largeur + i, i, j, (i + .5f) * P - x, (j + .5f) * P - y);
    f.change(x0, y0, x1 + 1, y1 + 1);
}
float profondeurDe(const Face& f, W p) { return float(dot(p - W(f.r->origine), f.n)); }
}  // namespace

void entrainer(Face& f, W e, float d, float L) {
    bool selonU = std::fabs(f.fil[0]) >= std::fabs(f.fil[1]); float t = std::min(3.4e-4f, .06f * L) * std::min(1.5f, d / .003f); uint32_t G = melange(f.graine, 23);
    autour(f, e, d * 2.6f, d * 2.6f, [&](size_t k, int i, int j, float x, float y) { float a = selonU ? x : y, b = selonU ? y : x; float q = std::sqrt(a * a / 3.6f + b * b) - d * .5f; if (q < 0) q = 0;
        float h = hasard(G, uint32_t(selonU ? j : i), uint32_t((selonU ? i : j) >> 4)); float v = -t * (.55f + .9f * h) * std::exp(-q / 3.6e-4f); if (v > -4e-6f) return;
        if (v < f.r->creux[k]) { f.r->creux[k] = v; f.r->ecrase[k] = std::max(f.r->ecrase[k], uint8_t(std::min(80.f, 80 * -v / 3e-4f))); } });
}

void caler(Face& f, W ou, W axe, float force) {
    W a = axe - f.n * dot(axe, f.n); a = norme(a) > .1 ? unite(a) : W(f.r->u); const float cx = float(dot(a, f.r->u)), cy = float(dot(a, f.r->v)), L = .0075f, l = .0048f, creux = 2.4e-4f * std::min(1.4f, force / 1500);  // joue bombée de la tête : taille et creux supposés
    autour(f, ou, L, L, [&](size_t k, int i, int j, float x, float y) {
        const float p = (x * cx + y * cy) / L, q = (y * cx - x * cy) / l, r = 1 - p * p - q * q; if (r <= 0) return;
        const float z = creux * r * std::sqrt(r) * (1.15f - .3f * std::min(2.f, f.fondu(i, j))); float& c = f.r->creux[k]; if (z <= 0 || c < -1.5e-3f) return; c -= std::max(0.f, z + .5f * std::min(0.f, c)); });
}

void percer(Face& f, const std::vector<W>& c, float d, bool arrache) {
    if (c.size() < 2) return; bool selonU = std::fabs(f.fil[0]) >= std::fabs(f.fil[1]); uint32_t G = melange(f.graine, 31);
    W q = c[0]; float R = d * .5f;
    if (arrache) autour(f, q, d * 4.2f, d * 4.2f, [&](size_t k, int i, int j, float x, float y) {
        float a = selonU ? x : y, b = selonU ? y : x, &z = f.r->creux[k]; uint8_t& e = f.r->ecrase[k];
        // ce que le clou avait entraîné vers le bas remonte avec lui ; la marque franche d'un coup, plus creuse ou plus tassée, reste
        if (z < 0 && z > -6.5e-4f && e <= 82) { float l = std::sqrt(a * a / 3.6f + b * b), t = std::min(1.f, std::max(0.f, (l - R - 1.2e-3f) / 1.5e-3f)), g = .12f + .88f * t; z *= g; e = uint8_t(e * g); }
        // le clou emporte des brins d'un quart à un demi-millimètre, longs de quelques millimètres dans le sens du fil ; ceux qui restent entre eux se détachent, neufs et clairs.
        const float s = std::sqrt(a * a / 14.f + b * b) - R * .9f; if (s < 0) return; const uint32_t rang = uint32_t(selonU ? j : i), cote = a > 0 ? 1u : 2u;
        if (hasard(G, rang, cote + 8) < .5f) { const float c = 5e-4f * (.4f + .6f * hasard(G, rang, cote + 12)) * std::min(1.f, d / .003f) * std::exp(-s / 4.6e-4f); if (c > 1.5e-5f) z -= c; }
        else { const float h = std::max(hasard(G, rang, cote), .85f * hasard(G, rang >> 1, cote + 4)), c = 9.5e-4f * h * h * h * std::min(1.f, d / .003f) * std::exp(-s / 4.6e-4f); if (c > 1.5e-5f) z += c; } });  // d'autres se relèvent avec la tige
    double total = 0; for (size_t i = 1; i < c.size(); ++i) total += norme(c[i] - c[i - 1]);
    double fait = 0; const float FOND = -.03f;
    for (size_t i = 1; i < c.size(); ++i) { double s = norme(c[i] - c[i - 1]); int n = std::max(1, int(s / 1.2e-4)); for (int k = 0; k <= n; ++k) { double u = double(k) / n; W p = c[i - 1] + (c[i] - c[i - 1]) * u; float z = std::max(FOND, profondeurDe(f, p)); if (z > 0) continue;
            float bout = float(std::min(1., (total - fait - s * u) / (d * 1.4) + .12));  // la pointe
            autour(f, p, R * 1.1f, R * 1.1f, [&](size_t m, int ii, int jj, float x, float y) { float a = selonU ? x : y, b = selonU ? y : x; float h = hasard(G, uint32_t(selonU ? jj : ii), a > 0 ? 3u : 4u);
                float ra = R * bout * (1.02f - .22f * h), rb = R * bout * .8f;  // les fibres coupées restent ouvertes, les voisines se referment d'un cinquième
                if (a * a / (ra * ra) + b * b / (rb * rb) > 1) return; if (z < f.r->creux[m]) { f.r->creux[m] = z; f.r->ecrase[m] = 255; } }); }
        fait += s; }
}

void gercer(Face& f, const std::vector<W>& c, float largeur, float profondeur) {
    uint32_t G = melange(f.graine, 41); double tout = 0, fait = 0; for (size_t i = 1; i < c.size(); ++i) tout += norme(c[i] - c[i - 1]);
    for (size_t i = 1; i < c.size(); ++i) { double s = norme(c[i] - c[i - 1]); int n = std::max(1, int(s / f.r->pas)); for (int k = 0; k < n; ++k) { double u = double(k) / n, t = (fait + s * u) / std::max(tout, 1e-9); W p = c[i - 1] + (c[i] - c[i - 1]) * u; float w = largeur * float(std::sqrt(std::max(0., 1 - t))) * (.7f + .6f * hasard(G, uint32_t(i), uint32_t(k / 5)));
            autour(f, p, f.r->pas * .55f, w * .5f + f.r->pas, [&](size_t m, int, int, float, float y) { float plein = std::min(1.f, std::max(0.f, (w * .5f - std::fabs(y)) / f.r->pas + .5f)); float z = -profondeur * plein * std::min(1.f, w / largeur); if (z < f.r->creux[m]) { f.r->creux[m] = z; f.r->ecrase[m] = std::max(f.r->ecrase[m], uint8_t(200 * plein)); } }); }
        fait += s; }
}
}  // namespace etabli::bois
