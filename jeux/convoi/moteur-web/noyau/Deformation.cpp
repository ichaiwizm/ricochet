#include "Deformation.hpp"
#include <algorithm>
#include <cmath>

namespace sm {
namespace {
constexpr float PI = 3.14159265f;
V3 operator+(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 operator-(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 operator*(V3 a, float k) { return {a[0] * k, a[1] * k, a[2] * k}; }
float dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 croix(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
float norme(V3 a) { return std::sqrt(dot(a, a)); }
V3 unite(V3 a) { float l = norme(a); return l > 1e-12f ? a * (1 / l) : V3{0, 1, 0}; }
float lisse(float a, float b, float x) { float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
float tirage(float g, int k) { float s = std::sin(g * 127.1f + k * 311.7f) * 43758.5453f; return s - std::floor(s); }
void repere(V3 n, V3& x, V3& y) { x = unite(croix(n, std::fabs(n[1]) < .9f ? V3{0, 1, 0} : V3{1, 0, 0})); y = croix(n, x); }
// Rang du pétale à cet angle, et écart à la fente la plus proche.
int petale(const Marque& m, float a, float& fente) {
    int n = std::max(3, m.branches), mieux = 0; fente = 9;
    for (int k = 0; k < n; ++k) {
        float f = (k + .5f * (tirage(m.graine, k) - .5f)) * 2 * PI / n, d = std::remainder(a - f, 2 * PI);
        if (std::fabs(d) < std::fabs(fente)) { fente = d; mieux = d >= 0 ? k : (k + n - 1) % n; }
    }
    return mieux;
}
// Plie autour d'une charnière : `d` au-delà d'elle, `h` hauteur dans l'épaisseur, rayon `r`, angle `t`. Rend l'avancée et la hauteur.
void plier(float d, float h, float r, float t, float& s, float& n) {
    if (d <= 0) { s = d; n = h; return; }
    float a = std::min(d / r, t), l = d - r * a;
    s = r * std::sin(a) + l * std::cos(a) - h * std::sin(a);
    n = r * (1 - std::cos(a)) + l * std::sin(a) + h * std::cos(a);
}
}  // namespace

bool dechire(const Marque& m, V3 q) {
    if (m.genre != Cede::Perce) return false;
    V3 x, y; repere(m.n, x, y);
    V3 w = q - m.p; if (std::fabs(dot(w, m.n)) > 4 * m.rayon) return false;
    float a = dot(w, x), b = dot(w, y), r = std::hypot(a, b), f;
    if (r > m.rayon * 1.12f) return false;
    if (r < m.rayon * .16f) return true;
    petale(m, std::atan2(b, a), f);
    return std::fabs(f) * r < m.rayon * .07f * (1.12f - r / m.rayon) + m.rayon * .015f;
}
float portee(const Marque& m) {
    switch (m.genre) {
        case Cede::Bosse: return m.rayon * 1.3f;
        case Cede::Perce: return m.rayon * 6;
        case Cede::Etoile: return m.creux > 0 ? m.longueur : 0;
        case Cede::Meurtri: return m.rayon * 1.3f;
        case Cede::Entaille: return m.branches == 0 && m.creux != 0 ? .07f : 0;
        default: return 1e3f;
    }
}
float finesse(const Marque& m, float d) {
    switch (m.genre) {
        case Cede::Bosse: return m.rayon * .06f;
        case Cede::Perce: return d < m.rayon * 1.7f ? m.rayon * .16f : m.rayon * .16f + (d - m.rayon * 1.7f) * .35f;
        case Cede::Etoile: return m.longueur * .15f;
        case Cede::Meurtri: return m.rayon * .14f;
        case Cede::Pli: return std::fabs(d) < m.rayon * (m.longueur + 1) ? m.rayon * .3f : 1e3f;
        case Cede::Ecrase: return 1e3f;
        case Cede::Entaille: return .004f + .3f * d;
    }
    return 1e3f;
}

Point deplacer(const std::vector<const Marque*>& l, V3 repos) {
    Point r{repos, 0};
    for (auto* pm : l) {
        auto& m = *pm;
        V3 w = repos - m.p;
        switch (m.genre) {
            case Cede::Bosse: {
                float h = dot(w, m.n); V3 q = w - m.n * h; float d = norme(q);
                if (d > m.rayon * 1.3f) break;
                V3 x, y; repere(m.n, x, y);
                float a = std::atan2(dot(q, y), dot(q, x)), g = m.graine * 2 * PI; int k = 2 + int(m.graine * 2.99f);
                // La tôle ne s'étire pas en rond : elle flambe en quelques pans, séparés par des arêtes.
                float s = d / m.rayon, pans = lisse(4, 25, m.creux / std::max(m.epaisseur, 1e-5f)) * lisse(.03f, .3f, s);
                s *= 1 + pans * (.13f * std::sin(k * a + g) + .07f * std::sin((2 * k + 1) * a + 2.3f * g));
                if (s >= 1) break;
                float c = (1 - s) * (1 - s) * (1 + 1.4f * s);
                float arete = std::fabs(std::sin((k + 1) * .5f * a + g * 1.7f)) - .64f, onde = std::fabs(std::remainder(s * 2.3f + .25f * std::sin(2 * a + g), 1.f)) - .25f;
                c += pans * 4 * s * (1 - s) * (.13f * arete + .10f * onde);
                if (m.longueur > 0) c *= lisse(m.longueur, 0, std::fabs(h));  // caisse creuse : la paroi d'en face ne bouge pas
                r.p = r.p + m.n * (m.creux * c);
                if (m.epaisseur > 0) r.etat = std::min(r.etat, -.8f * pans * lisse(.10f, .02f, s) * lisse(.012f, .03f, m.creux));
                break;
            }
            case Cede::Pli: {
                V3 s = croix(m.axe, m.n), v = r.p - m.p; float a = dot(v, m.axe), d = dot(v, s), h = dot(v, m.n), S, N;
                float t = m.longueur;
                d += .10f * m.rayon * std::sin(a / (m.rayon * 1.7f) + 9 * m.graine);  // la charnière n'est jamais bien droite
                if (d <= 0) break;
                plier(d, h, m.rayon, t, S, N);
                N += lisse(0, .5f, d / m.rayon) * std::exp(-d / (3 * m.rayon)) * m.rayon * .16f * t * std::sin(a / (m.rayon * 1.1f) + 20 * m.graine);
                r.p = m.p + m.axe * a + s * S + m.n * N;
                r.etat = std::min(r.etat, -.5f * lisse(.9f, 1.8f, t) * lisse(1.4f, .2f, std::fabs(d / (m.rayon * t) - .5f) * 2));
                break;
            }
            case Cede::Perce: {
                float h = dot(w, m.n); V3 q = w - m.n * h; float d = norme(q);
                if (d > m.rayon * 6 || std::fabs(h) > m.rayon * 4) break;
                V3 x, y; repere(m.n, x, y);
                float a = std::atan2(dot(q, y), dot(q, x)), f; int k = petale(m, a, f);
                float cuve = 1 - d / (m.rayon * 6); r.p = r.p + m.n * (m.creux * cuve * cuve * (1 + 2 * d / (m.rayon * 6)) );
                r.etat = std::min(r.etat, -lisse(1.9f, 1.25f, d / m.rayon + .22f * std::sin(5 * a + 9 * m.graine) + .12f * std::sin(11 * a)));
                float u = m.rayon * 1.12f - d;
                if (u <= 0) break;
                // Le métal poussé par la balle se retourne en pétales ; leur longueur est celle du trou qu'ils bouchaient.
                float S, N; plier(u, h, m.rayon * (.30f + .2f * tirage(m.graine, 20 + k)), 1.35f + .95f * tirage(m.graine, 40 + k), S, N);
                V3 e = unite(q);
                r.p = r.p - e * (S - u) + m.n * (N - h);
                break;
            }
            case Cede::Etoile: {
                float d = norme(w - m.n * dot(w, m.n)) / std::max(m.longueur, 1e-4f);
                if (d < 1) r.p = r.p + m.n * (m.creux * (1 - d) * (1 - d * d));
                break;
            }
            case Cede::Entaille: {
                if (m.branches || m.creux == 0) break;
                // La lame enfonce les deux lèvres de la tôle avant de les séparer.
                V3 fond = croix(m.axe, m.n); float h = std::fabs(dot(w, m.n)), a = dot(w, m.axe), z = dot(w, fond);
                if (h > .07f || z < m.pres - .01f || z > m.loin + .01f) break;
                float bout = lisse(-.03f, .01f, a) * lisse(m.longueur + .03f, m.longueur - .02f, a);
                r.p = r.p + fond * (m.creux * bout * std::exp(-h / .014f) * lisse(.07f, .04f, h));
                break;
            }
            case Cede::Meurtri: {
                float h = dot(w, m.n); V3 q = w - m.n * h; float d = norme(q) / (m.rayon * 1.15f), e = norme(w) / m.rayon;
                V3 x, y; repere(m.n, x, y); float a = std::atan2(dot(q, y), dot(q, x));
                e *= 1 + .06f * std::sin(3 * a + 6 * m.graine) + .04f * std::sin(7 * a + 11 * m.graine);
                if (d < 1) { float c = 1 - d * d * d; r.p = r.p + m.n * (m.creux * c * c * std::exp(-h * h / (m.rayon * m.rayon))); }
                r.etat = std::max(r.etat, lisse(1.05f, .80f, e));
                break;
            }
            case Cede::Ecrase: {
                float h = -dot(r.p - m.p, m.n); V3 q = r.p - m.axe; q = q - m.n * dot(q, m.n);
                float d = std::max(norme(q), 1e-5f), pres = std::exp(-std::pow(h / (3 * m.creux + 1e-5f), 2.f));
                if (h > 0) { r.p = r.p + m.n * (h * .985f); pres = 1; }
                // Ce qui descend repousse la matière sur les côtés : le volume se garde.
                r.p = r.p + q * (std::min(.35f, .55f * m.creux / std::max(m.rayon, .001f)) * pres * lisse(0, .02f, d));
                r.etat = std::max(r.etat, .85f * lisse(-1.6f * m.creux, -.2f * m.creux, h) * lisse(.0008f, .003f, m.creux));
                break;
            }
        }
    }
    return r;
}

// Le flanc d'un pneu : une bande de longueur l tenue par ses deux bords, écartés de c. Elle fait un arc, puis un pli rond quand elle n'a plus la place.
// f : où l'on est le long de la bande, 0 à la jante, 1 à l'épaule ; rendu : hauteur, et sortie vers le côté.
static std::pair<float, float> flanc(float f, float c, float l) {
    if (c < 2 * l / PI) {
        const float r = .5f * c, a = .5f * (l - PI * r), s = f * l; if (s < a) return {0, s}; if (s > l - a) return {c, l - s};
        const float t = (s - a) / std::max(r, 1e-6f); return {r * (1 - std::cos(t)), a + r * std::sin(t)};
    }
    float u = std::sqrt(std::max(6 * (1 - c / l), 1e-6f)); for (int k = 0; k < 4; ++k) u = std::max(1e-3f, u - (std::sin(u) - u * c / l) / (std::cos(u) - c / l));
    const float r = .5f * l / u, t = u * (2 * f - 1); return {.5f * c + r * std::sin(t), r * (std::cos(t) - std::cos(u))};
}
// bas : vers l'appui, perpendiculaire à l'axe ; h : du centre à l'appui.
// why: la gomme ne s'étire pas ; ce que le flanc perd en hauteur il le prend en largeur, sans jamais être plus long. Un 10R22.5 passe ainsi de 9,9 à 10,9 pouces sous sa charge (General Tire, Truck Tire Data Guide, 2019) ; à plat il se plie en deux.
V3 rouler(const Pneu& p, V3 repos, V3 bas, float h) {
    const V3 w = repos - p.centre; const float x = dot(w, p.axe), cote = std::fabs(x); const V3 q = w - p.axe * x; const float r = norme(q), c = r > 1e-5f ? dot(q, bas) / r : 0;
    const float libre = p.rayon - p.jante, pris = p.jante + .12f * libre;  // pris : le rebord de la jante, la gomme ne plie qu'après lui (28 à 38 mm sur une roue de camion)
    if (r < pris || c < .05f) return repos;
    const float sol = h / c, k = (.02f + .04f * p.mou) * libre;  // k : l'arrondi au bord de l'appui, la carcasse tire ses voisins
    // La bande est bombée, ses bords touchent après son milieu (parts relevées sur un 9.00-20).
    const float bord = std::min(cote / (.4f * p.largeur), 1.1f), haut = p.rayon - .064f * libre * bord * bord, trop = haut - sol;
    const float d = trop > 20 * k ? trop : k * std::log(1 + std::exp(trop / k));
    if (d < 5e-5f) return repos;
    const float c0 = .68f * libre, l = 1.06f * c0, mini = .13f * libre, m = .5f * (c0 - d + mini + std::sqrt((c0 - d - mini) * (c0 - d - mini) + 4e-3f * libre * libre));  // m : ce qui reste au flanc ; pincé, il garde l'épaisseur de ses deux plis
    const float reste = std::min(m, c0), f = std::min((r - pris) / c0, 1.f), semelle = std::clamp((.88f * libre - d - reste) / (.88f * libre - c0), .1f, 1.f);
    const auto [y0, b0] = flanc(f, c0, l); const auto [y1, b1] = flanc(f, reste, l);
    const float surFlanc = lisse(.3f * p.largeur, .4f * p.largeur, cote), epaule = pris + reste + (r - pris - c0) * semelle;
    float nr = f < 1 ? epaule + (r + y1 - y0 - epaule) * surFlanc : epaule;
    nr = std::min(nr, sol);
    return p.centre + p.axe * (x + (x > 0 ? 1.f : -1.f) * (b1 - b0) * surFlanc) + q * (nr / r);
}

Bosse bosseler(const Matiere& m, float E, float contact, float largeur, float bord, float deja) {
    Bosse b;
    // Énergie plastique d'un creux de profondeur w dans une plaque : étirement en w2, pli en w (cône rigide-plastique).
    float A = .5f * PI * m.limite * m.epaisseur, B = PI * m.limite * m.epaisseur * m.epaisseur;
    auto cout = [&](float w) { return A * w * w + B * w; };
    float w = (-B + std::sqrt(B * B + 4 * A * E)) / (2 * A);
    w = std::sqrt(deja * deja + w * w) - deja;  // un creux déjà fait résiste davantage
    auto rayon = [&](float w) { return std::min(contact + 1.2f * std::sqrt(w * .5f * largeur), std::max(bord, contact)); };
    // Au-delà de ce que le métal peut s'allonger, il se déchire et le reste de l'énergie passe.
    for (int i = 0; i < 6; ++i) { float maxi = .7f * rayon(w) * std::sqrt(2 * m.allongement); if (w <= maxi) break; w = maxi; b.reste = 1; }
    if (b.reste > 0) b.reste = std::max(0.f, E - cout(w + deja) + cout(deja));
    b.creux = w; b.rayon = rayon(w);
    return b;
}
float fuir(float p, float volume, float aire, float dt) {
    const float ATM = 101325, RT = 287 * 293.f;
    float abs = p + ATM, sonique = .685f * abs / std::sqrt(RT), lent = std::sqrt(2 * abs * std::max(p, 0.f) / RT);
    return std::max(0.f, p - .6f * aire * std::min(sonique, lent) * RT / volume * dt);  // .6 : la veine se resserre après le trou
}
float tenir(const Matiere& m, V3 fil, V3 n) {
    float l = norme(fil), k = norme(n);
    if (m.fil <= 0 || l < .5f || k < 1e-6f) return m.rupture;
    float c = dot(fil, n) / (l * k); c *= c;
    return m.rupture * (c + m.fil * (1 - c));  // en travers il faut couper les fibres ; dans le fil elles se décollent
}
}  // namespace sm
