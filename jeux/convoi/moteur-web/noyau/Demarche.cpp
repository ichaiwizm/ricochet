// Choisir en direct, parmi de vrais mouvements captés, celui qui va où on lui demande (« motion matching » : Clavet 2016, Holden 2020),
// raccorder sans saut de position ni de vitesse (inertialisation : Bollo 2018), et tenir chaque pied posé à sa place (Holden 2026).
#include "Demarche.hpp"
#include "Noyau.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>

namespace sm {
using namespace JPH;
namespace {
constexpr float PI = 3.14159265f;
constexpr int PERES[19] = {-1, 0, 1, 2, 3, 2, 5, 6, 7, 0, 9, 10, 2, 12, 13, 14, 0, 16, 17};
constexpr int SEG[13] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 13, 14, 15};
constexpr float RACCORD = .30f;         // s, pour résorber l'écart d'un raccord
constexpr float DEPART = .70f;          // s, pour le haut du corps qui part de sa pose réelle
constexpr float CHUTE = 100, PORTER = 8;
// CHUTE : ce que coûte un mètre de chute avant de retrouver le sol ; PORTER : l'élan vers le haut que donne une seconde d'appui, m/s
constexpr float LANCE = 1.7f, FREIN = 5;  // m/s au-delà de laquelle il a de l'élan, et m/s2 qu'il peut alors changer
constexpr float CHERCHE = .10f;         // s entre deux recherches
constexpr float POSE = .25f;            // s avant de chercher de nouveau après un raccord, si l'ordre ne change pas
constexpr float VISEE[3] = {10, 20, 30}; // images d'avance que la recherche compare
constexpr float VIF = .27f;             // s, demi-vie de l'allure et du cap voulus dans la prévision
constexpr float PART = .7f;             // s, celle de l'allure pour qui part à pied de l'arrêt : une seconde pour être lancé, comme dans les prises
constexpr float BASSIN = .45f;           // s, ce que dure le raccord des hanches
// Ce que la jambe s'accorde. Les longueurs sont des parts de la jambe tendue ; un marcheur passe au-dessus de son pied la jambe presque droite, un coureur garde du pli.
struct Jambe {
    float allonge, souple;              // jusqu'où s'ouvre la jambe qui porte avant que le bassin descende, et la douceur de cette limite (m)
    float libre, porte;                 // d'où la jambe en l'air, puis celle qui porte, commencent à s'ouvrir moins
    float cheville;                     // rad gardés avant la butée de la cheville
    float pousse, talon;                // la longueur au-delà de laquelle le talon monte, et sa douceur (m)
    float lent, tient;                  // s, demi-vie du bassin qui descend, puis de ce qu'il en garde
    float bout, net;                    // la limite de l'instant même, et sa douceur (m)
    float droite;                       // jamais plus tendue que cela
    float charge;                       // s que met un pied à prendre ou à rendre le poids
};
constexpr Jambe MARCHE = {1.006f, .0015f, .9932f, .9965f, -.03f, 1.0022f, .0043f, .04f, .3275f, 1.0104f, .0045f, .9997f, .1953f},
                COURSE = {.991f, .008f, .978f, .9965f, .035f, .994f, .004f, .08f, 1.f, 1.0015f, .0015f, .999f, .10f};
constexpr float PAS = 1.7f, TROT = 2.1f;  // m/s : en dessous il marche, au-dessus il court
constexpr float PASSE = .0853f;          // en jambes : le pied passé d'autant derrière la hanche, le talon peut monter
constexpr float ROND = .02f;            // rad : en dessous, un pied posé finit de s'aplatir au lieu de s'arrêter net
constexpr float TENDUE = 1.002f;         // de sa longueur : la jambe d'appui la plus tendue d'une prise qu'il garde
constexpr float ECART = 1.279f, LARGE = .098f;  // le bassin d'un pas agrandi : la part de l'écart des jambes qu'il suit, et sa demi-vie (s)
constexpr float RATTRAPE = 22;           // 1/s, pour rendre à l'appui ce que la chute lui a pris
constexpr float DEPLACE = .09f;          // m : ce qu'un pied posé peut coûter d'être ailleurs que dans la prise
constexpr float RECENTRE = .2f;           // s pour que le bassin se remette sur ses pieds posés comme dans la prise
constexpr float DECOLLE = .2f;           // s avant de quitter le sol où l'on évite de changer de prise
constexpr float TOUCHE = .15f;           // s avant qu'un pied touche où on l'évite aussi
constexpr float LIE = .5f;               // s : le raccord d'une boucle, ou de l'entrée dans la prise qu'il va garder
constexpr float ENTRE = .35f;            // part de l'allure de la prise à partir de laquelle il y entre
constexpr float DROIT = .12f, DEVIE = .35f;  // rad : il va droit ; il ne va plus droit
constexpr float PEND = .33f, TRAINE = .05f;  // rad : ce que le poids d'une main relâchée plie un poignet tenu à l'horizontale (.3 N.m contre .9 N.m/rad, sans un muscle) ; s, son retard
constexpr int BORD = 8;                 // images de la fin d'une prise où on n'entre pas
// Le poids de chaque trait : lieu des pieds, leur vitesse, celle des hanches, le chemin à venir, le regard à venir.
constexpr struct { int n; float poids; } GROUPES[] = {{6, .75f}, {6, 1.f}, {3, 1.f}, {6, 3.f}, {6, 2.f}};

float plie(float a) { return std::remainder(a, 2 * PI); }
Quat tour(Vec3 v) { const float a = v.Length(); return a < 1e-8f ? Quat(.5f * v.GetX(), .5f * v.GetY(), .5f * v.GetZ(), 1).Normalized() : Quat::sRotation(v / a, a); }
Vec3 angle(Quat q) {  // l'inverse de tour, par le plus court
    if (q.GetW() < 0) q = -q;
    const Vec3 v = q.GetXYZ(); const float s = v.Length();
    return s < 1e-8f ? 2 * v : v * (2 * std::atan2(s, q.GetW()) / s);
}
Quat lacet(float a) { return Quat(0, std::sin(.5f * a), 0, std::cos(.5f * a)); }
Quat penche(float a) { return Quat(0, 0, std::sin(.5f * a), std::cos(.5f * a)); }
Vec3 deLacet(float a, Vec3 v) { const float c = std::cos(a), s = std::sin(a); return Vec3(c * v.GetX() + s * v.GetZ(), v.GetY(), -s * v.GetX() + c * v.GetZ()); }
// S'approche d'une butée sans jamais y taper, sur les `g` derniers radians.
float borner(float v, float l, float h, float g) { return v > h - g ? h - g * std::exp((h - g - v) / g) : v < l + g ? l + g * std::exp((v - l - g) / g) : v; }
// L'écart se résorbe en partant de sa vitesse et finit immobile.
Vec3 reste(const Vec3& o, const Vec3& v, float t, float T) {
    if (t >= T) return Vec3::sZero();
    const float s = t / T, s3 = s * s * s;
    return o * (1 - s3 * (10 - s * (15 - 6 * s))) + v * (T * (s - s3 * (6 - s * (8 - 3 * s))));
}
// Le temps qu'un pied lancé autrement que sa prise met à la rejoindre : son élan ne l'en écarte pas de plus de quatre centimètres.
// why: étalé sur tout le vol, un talon parti vite jetait la jambe vingt centimètres trop loin et trop haut
float bref(const Vec3& v, float T, float vite) { return vite > 1.85f ? T : std::clamp(.04f / (.196f * std::max(v.Length(), .01f)), std::min(.10f, T), T); }
Quat incline(const float* g) { return Quat::sFromTo(Vec3::sAxisY(), Vec3(-g[0], 1, -g[1]).Normalized()); }  // du plat à la pente du sol
Quat repere(Vec3 y, Vec3 z) {
    y = y.Normalized(); z = (z - y * z.Dot(y)).NormalizedOr(y.GetNormalizedPerpendicular());
    return Mat44(Vec4(y.Cross(z), 0), Vec4(y, 0), Vec4(z, 0), Vec4(0, 0, 0, 1)).GetQuaternion();
}
void euler(Quat q, float& y, float& z, float& x) {
    const Vec3 a = q.RotateAxisX();
    y = std::atan2(-a.GetZ(), a.GetX()); z = std::asin(std::clamp(a.GetY(), -1.f, 1.f));
    const Quat r = (lacet(y) * penche(z)).Conjugated() * q;
    x = plie(2 * std::atan2(r.GetX(), r.GetW()));
}
// Hanche et cheville données, le genou ne plie que sur son axe Z ; épaule et poignet de même, le coude dans l'autre `sens`.
void jambe(Vec3 a, Vec3 b, Vec3 d, Vec3 axe, Quat& cuisse, Quat& tibia, float sens = -1) {
    const float la = std::hypot(a.GetX(), a.GetY()), lb = std::hypot(b.GetX(), b.GetY()), z = a.GetZ() + b.GetZ();
    const float r = std::clamp(d.LengthSq() - z * z, 1e-4f, (la + lb) * (la + lb) * .99999f);
    const float pli = sens * std::acos(std::clamp((r - la * la - lb * lb) / (2 * la * lb), -1.f, 1.f)) - (std::atan2(b.GetY(), b.GetX()) - std::atan2(a.GetY(), a.GetX()));
    const Quat g = penche(pli);
    cuisse = (repere(-d, axe) * repere(-(a + g * b), Vec3::sAxisZ()).Conjugated()).Normalized();
    tibia = cuisse * g;
}
}  // namespace

// ---- La table

std::shared_ptr<const Prises> Prises::lire(std::span<const char> o) {
    struct Tete { char m[8]; uint32_t clips, points, appuis, voies; float hz, jambe; } t;
    if (o.size() < sizeof t) return {};
    std::memcpy(&t, o.data(), sizeof t);
    if (std::memcmp(t.m, "SMALLUR3", 8) || t.voies != VOIES || !t.clips || t.clips > 4096 || t.points > 4000000 || t.appuis > 1000000) return {};
    if (o.size() != sizeof t + sizeof(float) * VOIES + t.clips * sizeof(Clip) + t.appuis * sizeof(Appui) + size_t(t.points) * (12 + 2 * VOIES)) return {};
    auto p = std::make_shared<Prises>();
    const char* c = o.data() + sizeof t;
    auto prendre = [&](void* ou, size_t n) { std::memcpy(ou, c, n); c += n; };
    p->hz = t.hz; p->jambe = t.jambe;
    p->clips.resize(t.clips); p->appuis.resize(t.appuis); p->racine.resize(3 * size_t(t.points)); p->voies.resize(VOIES * size_t(t.points));
    prendre(p->echelle, sizeof p->echelle);
    prendre(p->clips.data(), t.clips * sizeof(Clip)); prendre(p->appuis.data(), t.appuis * sizeof(Appui));
    prendre(p->racine.data(), 12 * size_t(t.points)); prendre(p->voies.data(), 2 * VOIES * size_t(t.points));
    for (auto& k : p->clips) { k.nom[15] = 0; if (size_t(k.debut) + k.images + 3 > t.points || size_t(k.appui) + k.appuis > t.appuis || k.images < 12) return {}; }

    // Ce que la recherche compare se calcule une fois, au chargement.
    struct Point { Vec3 pied[2], h; float x, z, cap; };
    auto voir = [&](const Clip& k, float s, bool m) {
        const int i = std::clamp(int(s), 0, int(k.images) - 1); const float u = s - i, v = 1 - u;
        const float w[4] = {v * v * v / 6, (3 * u * u * u - 6 * u * u + 4) / 6, (-3 * u * u * u + 3 * u * u + 3 * u + 1) / 6, u * u * u / 6};
        auto voie = [&](int j) { float x = 0; for (int n = 0; n < 4; ++n) x += w[n] * p->voies[(k.debut + i + n) * size_t(VOIES) + j]; return x * p->echelle[j]; };
        auto rac = [&](int j) { float x = 0; for (int n = 0; n < 4; ++n) x += w[n] * p->racine[(k.debut + i + n) * size_t(3) + j]; return x; };
        const float f = m ? -1 : 1;
        auto pied = [&](int q) { const int j = 42 + 7 * (m ? 1 - q : q); return Vec3(voie(j), voie(j + 1), f * voie(j + 2)); };
        return Point{{pied(0), pied(1)}, Vec3(voie(0), voie(1), f * voie(2)), rac(0), f * rac(1), f * rac(2)};
    };
    std::vector<uint16_t> acteur(t.clips);
    for (uint32_t c = 0; c < t.clips; ++c) {
        auto a = [&](uint32_t i) { return std::string_view(p->clips[i].nom, std::strcspn(p->clips[i].nom, "_")); };
        acteur[c] = uint16_t(c); for (uint32_t i = 0; i < c; ++i) if (a(i) == a(c)) { acteur[c] = acteur[i]; break; }
    }
    for (uint32_t c = 0; c < t.clips; ++c) for (int m = 0; m < 2; ++m) for (uint32_t i = 0; i < p->clips[c].images; ++i) {
        const Clip& k = p->clips[c];
        const float fin = float(k.images), e = std::min(.5f, .5f * std::min(float(i) + .5f, fin - i));
        const Point a = voir(k, float(i), m), a0 = voir(k, std::max(0.f, i - e), m), a1 = voir(k, std::min(fin, i + e), m);
        const float h = (std::min(fin, i + e) - std::max(0.f, i - e)) / p->hz;
        auto monde = [](const Point& q, Vec3 v) { return deLacet(q.cap, v) + Vec3(q.x, 0, q.z); };
        auto dans = [&](Vec3 v) { return deLacet(-a.cap, v); };
        float tr[TRAITS]; int n = 0;
        auto mettre = [&](Vec3 v) { tr[n++] = v.GetX(); tr[n++] = v.GetY(); tr[n++] = v.GetZ(); };
        for (int q = 0; q < 2; ++q) mettre(a.pied[q]);
        for (int q = 0; q < 2; ++q) mettre(dans(monde(a1, a1.pied[q]) - monde(a0, a0.pied[q])) / h);
        mettre(dans(monde(a1, a1.h) - monde(a0, a0.h)) / h);
        // Au-delà de la fin de la prise, il continue comme il allait.
        const float bout = std::max(0.f, fin - 9); const Point b0 = voir(k, bout, m), b1 = voir(k, fin, m);
        const float vire = (b1.cap - b0.cap) / (fin - bout); const Vec3 va = deLacet(-b1.cap, Vec3(b1.x - b0.x, 0, b1.z - b0.z)) / (fin - bout);
        Point f[3];
        for (int q = 0; q < 3; ++q) {
            const float s = i + VISEE[q];
            if (s <= fin) { f[q] = voir(k, s, m); continue; }
            f[q] = b1;
            for (float r = s - fin; r > 0; r -= 1) { const float d = std::min(r, 1.f); f[q].cap += vire * d; const Vec3 g = deLacet(f[q].cap, va * d); f[q].x += g.GetX(); f[q].z += g.GetZ(); }
        }
        for (auto& q : f) { const Vec3 d = dans(Vec3(q.x - a.x, 0, q.z - a.z)); tr[n++] = d.GetX(); tr[n++] = d.GetZ(); }
        for (auto& q : f) { tr[n++] = std::cos(q.cap - a.cap); tr[n++] = -std::sin(q.cap - a.cap); }
        const float g0 = std::max(0.f, i - 15.f), g1 = std::min(fin, i + 15.f); const Point u0 = voir(k, g0, m), u1 = voir(k, g1, m);
        uint8_t pose = 0; bool finit = true;
        for (uint32_t s = 0; s < k.appuis; ++s) { auto& q = p->appuis[k.appui + s]; if (q.pied < 2 && q.de > i && q.de < fin) finit = false; if (q.pied < 2 && q.de <= i && float(i) < q.a) pose |= 1 << (m ? 1 - q.pied : q.pied); }
        const float vive = std::hypot(u1.x - u0.x, u1.z - u0.z) / ((g1 - g0) / p->hz);
        float porte = 0, vol = 0;  // quand aucun pied ne porte plus, et jusqu'à quand
        if (vive > 1.5f && !(k.qui & 16)) {
            float leve = float(i); bool encore = true;
            while (encore) { encore = false; for (uint32_t s = 0; s < k.appuis; ++s) { auto& q = p->appuis[k.appui + s]; if (q.pied < 2 && q.de <= leve && leve < q.a) { leve = q.a; encore = true; } } }
            float pris = fin; for (uint32_t s = 0; s < k.appuis; ++s) { auto& q = p->appuis[k.appui + s]; if (q.pied < 2 && q.de > leve) pris = std::min(pris, float(q.de)); }
            porte = (leve - i) / p->hz; vol = std::max(0.f, pris - leve) / p->hz;
        }
        p->images.push_back({c, float(i), vive, pose, acteur[c], finit && vive > 1.9f, porte, vol});
        p->traits.insert(p->traits.end(), tr, tr + TRAITS);
    }
    const size_t N = p->images.size();
    p->debout.assign(t.clips, true);
    for (auto& i : p->images) if (i.allure > .06f) p->debout[i.clip] = false;
    p->tours.assign(t.clips, {});
    for (const auto& i : p->images) p->tours[i.clip].vive = std::max(p->tours[i.clip].vive, i.allure);
    // Les prises de marche qui se rejouent sans fin : d'un instant du pas au même instant, là où le corps se retrouve le plus pareil, à toute fraction d'image.
    for (uint32_t c = 0; c < t.clips; ++c) {
        const Clip& k = p->clips[c]; if (k.qui & 16) continue;
        auto lire = [&](float u, int j, bool racine) {
            const int i = std::clamp(int(u), 0, int(k.images) - 1); u -= i; const float w = 1 - u, b[4] = {w * w * w / 6, (3 * u * u * u - 6 * u * u + 4) / 6, (-3 * u * u * u + 3 * u * u + 3 * u + 1) / 6, u * u * u / 6}; float x = 0;
            for (int n = 0; n < 4; ++n) x += b[n] * (racine ? p->racine[(k.debut + i + n) * size_t(3) + j] : p->voies[(k.debut + i + n) * size_t(VOIES) + j] * p->echelle[j]);
            return x;
        };
        auto ecart = [&](float a, float b, float max) {  // le pire angle entre les deux poses, et la place du bassin (1 cm pour 1 degré)
            float lieu = 0, x = 0; for (int n = 0; n < 3; ++n) { const float d = lire(a, n, false) - lire(b, n, false); lieu += d * d; }
            lieu = 100 * std::sqrt(lieu);
            for (int s = 0; s < 13 && lieu + x < max; ++s) { float d = 0; for (int n = 0; n < 3; ++n) { const float u = lire(a, 3 + 3 * s + n, false) - lire(b, 3 + 3 * s + n, false); d += u * u; } x = std::max(x, std::sqrt(d) * 180 / PI); }
            return lieu + x;
        };
        float pire = 9;
        for (uint32_t a = 0; a < k.appuis; ++a) for (uint32_t b = a + 1, tours = 0; b < k.appuis; ++b) {
            const Appui &A = p->appuis[k.appui + a], &B = p->appuis[k.appui + b];
            if (A.pied > 1 || A.pied != B.pied) continue;
            ++tours; if (A.de < 1) continue;
            // Du pied qui se pose au prochain contact de ce pied : tous les instants du pas y passent une fois.
            float fin = k.images - 3.f; for (uint32_t m = a + 1; m < k.appuis; ++m) if (p->appuis[k.appui + m].pied == A.pied) { fin = p->appuis[k.appui + m].de; break; }
            const float cycle = B.de - A.de;
            if (const float v = std::hypot(lire(B.de, 0, true) - lire(A.de, 0, true), lire(B.de, 1, true) - lire(A.de, 1, true)) / cycle * p->hz; v < .75f || v > 1.85f || std::fabs(lire(B.de, 2, true) - lire(A.de, 2, true)) > .2f) continue;  // une course, un virage
            for (float I = A.de; I < fin; I += .5f) {
                float pres = 9; for (uint32_t m = 0; m < k.appuis; ++m) if (const auto& q = p->appuis[k.appui + m]; q.pied < 2) pres = std::min({pres, std::fabs(q.de - I), std::fabs(q.a - I)});
                const float malus = (pres < 2.5f ? 3 : 0) - 1.f * std::min(tours, 3u);  // loin d'un pied qui se pose ou qui part ; plusieurs pas d'affilée valent mieux qu'un seul
                float J = I + cycle, x = pire - malus + 4;
                for (const float pas : {1.f, .3f, .1f}) { if (pas < 1 && x >= pire - malus + 4) break; const float m = J; for (int n = -2; n <= 2; ++n) if (const float u = m + n * pas; u > I + 10 && u < k.images - 2.5f) if (const float y = ecart(I, u, x); y < x) { x = y; J = u; } }
                if (x + malus >= pire) continue;
                const float v = std::hypot(lire(J, 0, true) - lire(I, 0, true), lire(J, 1, true) - lire(I, 1, true)) / (J - I) * p->hz, cap = std::fabs(lire(J, 2, true) - lire(I, 2, true)) * 180 / PI;
                if (v < .8f || v > 1.8f || cap > 5 || x + malus + .5f * cap >= pire) continue;
                pire = x + malus + .5f * cap; p->tours[c].de = I; p->tours[c].a = J; p->tours[c].ecart = pire; p->tours[c].allure = v;
            }
        }
    }
    int j = 0;
    for (auto& g : GROUPES) {
        double e = 0;
        for (int k = j; k < j + g.n; ++k) {
            double s = 0, s2 = 0;
            for (size_t i = 0; i < N; ++i) { const double x = p->traits[i * TRAITS + k]; s += x; s2 += x * x; }
            p->moyenne[k] = float(s / N); e += std::max(0., s2 / N - s / N * s / N);
        }
        for (int k = j; k < j + g.n; ++k) p->ecart[k] = float(std::sqrt(e / g.n)) / g.poids;
        j += g.n;
    }
    for (size_t i = 0; i < N; ++i) for (int k = 0; k < TRAITS; ++k) { float& x = p->traits[i * TRAITS + k]; x = (x - p->moyenne[k]) / p->ecart[k]; }
    // Le bassin d'une prise qui se rejoue, débarrassé du tremblement des marqueurs : un millimètre, mais un dixième de son poids à chaque pas.
    constexpr float DOUX = .33f, DOUXR = .2f;
    for (uint32_t c = 0; c < t.clips; ++c) if (const Clip& k = p->clips[c]; p->tours[c].a > 0) for (int fois = 0; fois < 2; ++fois) for (const int j : {1, 3, 4, 5}) {
        const float w = j == 1 ? DOUX : DOUXR; float avant = p->voies[k.debut * size_t(VOIES) + j];
        for (uint32_t i = 1; i + 1 < k.images + 2; ++i) { auto& v = p->voies[(k.debut + i) * size_t(VOIES) + j]; const float x = v; v = int16_t(std::lround(w * avant + (1 - 2 * w) * x + w * p->voies[(k.debut + i + 1) * size_t(VOIES) + j])); avant = x; }
    }
    return p;
}

// ---- Le corps

Demarche::Corps Demarche::Corps::lire(const Actif& a) {
    Corps c;
    for (int m = 0; m < 19; ++m) { c.lien[m] = Vec3::sZero(); for (int k = 0; k < 3; ++k) { c.bas[m][k] = -4; c.haut[m][k] = 4; } }
    for (auto& l : a.liaisons) if (l.muscle > 0 && l.b > 0 && l.b < 19 && l.a == PERES[l.b]) {
        c.lien[l.b] = Vec3(l.lieu[0], l.lieu[1], l.lieu[2]);
        for (int k = 0; k < 3; ++k) { c.bas[l.b][k] = l.minimum[k]; c.haut[l.b][k] = l.maximum[k]; }
    }
    c.lien[0] = .5f * (c.lien[9] + c.lien[16]);
    for (int m = 0; m < 19; ++m) { c.masse[m] = float(a.morceaux[m].masse); c.centre[m] = Vec3(float(a.morceaux[m].centre[0]), float(a.morceaux[m].centre[1]), float(a.morceaux[m].centre[2])); }
    c.qui = a.id == "mecanicienne" ? 2 : a.id == "tireuse" ? 4 : a.id == "villageois" ? 8 : 1;
    // Un bâton tenu dans la main droite : son bout, vu du poignet.
    for (size_t i = 19; i < a.morceaux.size(); ++i) if (a.morceaux[i].porteur == 15) for (auto& q : a.morceaux[i].coque)
        if (const Vec3 v = Vec3(q[0], q[1], q[2]) - c.lien[15]; v.Length() > std::max(.5f, c.baton.Length())) c.baton = v;
    c.jambe = (c.lien[17] - c.lien[16]).Length() + (c.lien[18] - c.lien[17]).Length();
    // Le bas de l'enveloppe du pied, vu de côté : la semelle y roule de sommet en sommet.
    std::vector<std::array<float, 2>> p, b;
    float sol = 1e9f;
    for (auto& q : a.morceaux[18].coque) sol = std::min(sol, q[1]);
    for (auto& q : a.morceaux[18].coque) if (q[1] < sol + .03f) p.push_back({std::round(q[0] * 1e4f) * 1e-4f, std::round(q[1] * 1e4f) * 1e-4f});
    std::sort(p.begin(), p.end());
    for (auto& q : p) {
        while (b.size() > 1) { auto &u = b[b.size() - 2], &v = b.back(); if ((v[0] - u[0]) * (q[1] - u[1]) - (v[1] - u[1]) * (q[0] - u[0]) > 1e-9f) break; b.pop_back(); }
        if (!b.empty() && b.back()[0] == q[0]) continue;
        b.push_back(q);
    }
    while (b.size() > 8) b.erase(b[1][1] > b[b.size() - 2][1] ? b.begin() : b.end() - 1);
    c.sommets = int(b.size());
    float plus = 0;
    for (int i = 0; i < c.sommets; ++i) {
        c.semelle[i][0] = b[i][0] - c.lien[18].GetX(); c.semelle[i][1] = b[i][1] - c.lien[18].GetY();
        if (i && b[i][0] - b[i - 1][0] > plus) { plus = b[i][0] - b[i - 1][0]; c.plat = i - 1; }
    }
    c.roule[c.plat] = c.semelle[c.plat][0];
    auto pas = [&](int i) { return std::hypot(c.semelle[i + 1][0] - c.semelle[i][0], c.semelle[i + 1][1] - c.semelle[i][1]); };
    for (int i = c.plat; i + 1 < c.sommets; ++i) c.roule[i + 1] = c.roule[i] + pas(i);
    for (int i = c.plat; i > 0; --i) c.roule[i - 1] = c.roule[i] - pas(i - 1);
    return c;
}

// Son centre de masse, dans cette pose.
Vec3 Demarche::centre(const PoseAllure& s) const {
    Vec3 p[19], g = Vec3::sZero(); float kg = 0;
    for (int m = 0; m < 19; ++m) {
        p[m] = m ? p[PERES[m]] + s.q[PERES[m]] * (corps_.lien[m] - corps_.lien[PERES[m]]) : s.p + s.q[0] * corps_.lien[0];
        g += corps_.masse[m] * (p[m] + s.q[m] * (corps_.centre[m] - corps_.lien[m])); kg += corps_.masse[m];
    }
    return g / kg;
}

// Où est la cheville quand le pied posé penche : avance et hauteur, depuis sa place à plat.
Vec3 Demarche::rouler(float th, int* sommet) const {
    const float c = std::cos(th), s = std::sin(th);
    int k = 0; float bas = 1e9f;
    for (int i = 0; i < corps_.sommets; ++i) if (const float y = s * corps_.semelle[i][0] + c * corps_.semelle[i][1]; y < bas) { bas = y; k = i; }
    if (sommet) *sommet = k;
    return Vec3(corps_.roule[k] - (c * corps_.semelle[k][0] - s * corps_.semelle[k][1]), -bas, 0);
}

// ---- Lire une prise

void Demarche::voir(uint32_t clip, bool miroir, float t, Vue& v) const {
    const Prises& P = *prises_; const auto& k = P.clips[clip];
    const int i = std::clamp(int(t), 0, int(k.images) - 1); const float u = std::clamp(t - i, 0.f, 1.f), w = 1 - u;
    const float b[4] = {w * w * w / 6, (3 * u * u * u - 6 * u * u + 4) / 6, (-3 * u * u * u + 3 * u * u + 3 * u + 1) / 6, u * u * u / 6};
    const float d[4] = {-.5f * w * w * P.hz, (1.5f * u * u - 2 * u) * P.hz, (-1.5f * u * u + u + .5f) * P.hz, .5f * u * u * P.hz};
    float c[Prises::VOIES] = {}, e[Prises::VOIES] = {};
    for (int j = 0; j < 3; ++j) v.r[j] = v.dr[j] = 0;
    for (int n = 0; n < 4; ++n) {
        const int16_t* s = &P.voies[(k.debut + i + n) * size_t(Prises::VOIES)]; const float* r = &P.racine[(k.debut + i + n) * size_t(3)];
        for (int j = 0; j < Prises::VOIES; ++j) { const float x = s[j]; c[j] += b[n] * x; e[j] += d[n] * x; }
        for (int j = 0; j < 3; ++j) { v.r[j] += b[n] * r[j]; v.dr[j] += d[n] * r[j]; }
    }
    for (int j = 0; j < Prises::VOIES; ++j) { c[j] *= P.echelle[j]; e[j] *= P.echelle[j]; }
    const float m = corps_.jambe / P.jambe;  // les longueurs suivent celle de la jambe
    auto ranger = [&](const float* x, float* y, float* r) {
        std::memcpy(y, x, sizeof c);
        if (miroir) {
            y[58] = -y[58];
            y[2] = -y[2]; y[3] = -y[3]; y[4] = -y[4]; r[1] = -r[1]; r[2] = -r[2];
            for (int q = 1; q < 5; ++q) { y[3 + 3 * q] = -x[3 + 3 * q]; y[4 + 3 * q] = -x[4 + 3 * q]; }
            for (int q = 5; q < 13; ++q) { const int a = 3 + 3 * q, o = q < 9 ? a + 12 : a - 12; y[a] = -x[o]; y[a + 1] = -x[o + 1]; y[a + 2] = x[o + 2]; }
            for (int q = 0; q < 2; ++q) { const int a = 42 + 7 * q, o = 42 + 7 * (1 - q); y[a] = x[o]; y[a + 1] = x[o + 1]; y[a + 2] = -x[o + 2]; y[a + 3] = -x[o + 3]; y[a + 4] = x[o + 4]; y[a + 5] = -x[o + 5]; y[a + 6] = -x[o + 6]; }
        }
        for (int j : {0, 1, 2, 42, 43, 44, 49, 50, 51, 56, 57, 58}) y[j] *= m;
        r[0] *= m; r[1] *= m;
    };
    ranger(c, v.c, v.r); ranger(e, v.d, v.dr);
}

// Ce pied porte-t-il à cette image ? `reste` : images jusqu'à ce que ça change.
bool Demarche::appui(uint32_t clip, bool miroir, int pied, float t, float& reste) const {
    const auto& k = prises_->clips[clip]; const uint32_t q = miroir && pied < 2 ? 1 - pied : pied;
    reste = 1e6f;
    for (uint32_t s = 0; s < k.appuis; ++s) {
        const auto& a = prises_->appuis[k.appui + s];
        if (a.pied != q) continue;
        if (a.de <= t && t < a.a) { reste = a.a - t; return true; }
        if (a.de > t) reste = std::min(reste, a.de - t);
    }
    return false;
}

// ---- Aller

void Demarche::vouloir(Vec3 vers, float vite, float face) {
    const float n = std::hypot(vers.GetX(), vers.GetZ()), v = n > 1e-6f ? std::max(0.f, vite) : 0;
    const float a[2] = {v > 0 ? vers.GetX() / n : e_.voulu[0], v > 0 ? vers.GetZ() / n : e_.voulu[1]};
    const bool libre = std::fabs(face) > 1e6f;
    // Un ordre qui change vraiment fait chercher tout de suite ; un ordre qui glisse attend la prochaine recherche.
    const float w = std::hypot(e_.ordre[0], e_.ordre[1]);
    if (std::fabs(v - w) > .25f || (v > 0 && a[0] * e_.ordre[0] + a[1] * e_.ordre[1] < .95f * w) || libre != e_.faceLibre || (!libre && std::fabs(plie(face - e_.face)) > .3f)) e_.attente = std::min(e_.attente, 0.f), e_.neuf = true;
    e_.ordre[0] = a[0] * v; e_.ordre[1] = a[1] * v; e_.faceLibre = libre;
    if (v > 0 ? std::max(e_.vite, std::hypot(e_.vit[0], e_.vit[1])) < LANCE : e_.vite < LANCE) { e_.voulu[0] = a[0]; e_.voulu[1] = a[1]; e_.vite = v; }
    if (!libre) e_.face = face;
}

void Demarche::commencer(std::shared_ptr<const Prises> p, const Corps& c, const PoseAllure& m, float cap) {
    prises_ = std::move(p); corps_ = c; e_ = Etat{};
    // Son pas à lui : l'allure de ses propres prises de marche. Prié de marcher, il va à ce pas-là et n'en étire pas un autre.
    float n = 0; pas_ = 0;
    for (const auto& i : prises_->images) if (const float v = i.allure * c.jambe / prises_->jambe; (prises_->clips[i.clip].qui & 31) == c.qui && v > 1.05f && v < 1.8f) { pas_ += v; ++n; }
    if (n > 60) pas_ /= n; else pas_ = 0;
    // Son bassin se porte à la hauteur où sa jambe d'appui à lui est tendue comme celle de la personne : sans cela il plongerait à chaque appui.
    auto trop = std::make_shared<std::vector<float>>(prises_->clips.size(), -1.f);
    for (uint32_t k = 0; k < prises_->clips.size(); ++k) if (const auto& b = prises_->tours[k]; b.a > 0 && prises_->clips[k].qui & c.qui) {
        for (float t = b.de; t < b.a; t += 1) {
            Vue v; voir(k, false, t, v); const Quat q = tour(Vec3(v.c[3], v.c[4], v.c[5]));
            for (int j = 0; j < 2; ++j) if (float r; appui(k, false, j, t, r) && r > 3) {
                const float* a = v.c + 42 + 7 * j; const Vec3 d = Vec3(a[0], a[1], a[2]) - Vec3(v.c[0], v.c[1], v.c[2]) - q * (c.lien[9 + 7 * j] - c.lien[0]);
                (*trop)[k] = std::max((*trop)[k], -d.GetY() - std::sqrt(std::max(c.jambe * c.jambe * TENDUE * TENDUE - d.GetX() * d.GetX() - d.GetZ() * d.GetZ(), .04f)));
            }
        }
        (*trop)[k] = std::min((*trop)[k], .03f);
    }
    trop_ = std::move(trop);
    e_.cap = cap; e_.voulu[0] = std::cos(cap); e_.voulu[1] = -std::sin(cap);
    recaler(m);
}

void Demarche::recaler(const PoseAllure& m) {
    // La pose réelle devient celle de départ : l'écart avec la prise choisie se résorbe comme tout raccord.
    const Quat base = lacet(-e_.cap);
    const Vec3 h = m.p + m.q[0] * corps_.lien[0], v = m.v + m.w[0].Cross(m.q[0] * corps_.lien[0]);
    e_.x = h.GetX(); e_.z = h.GetZ(); e_.vit[0] = v.GetX(); e_.vit[1] = v.GetZ(); e_.tourne = 0;
    e_.assiette = terrain(e_.x, e_.z); e_.vAssiette = 0;
    e_.h = Vec3(0, h.GetY() - e_.assiette, 0); e_.hv = Vec3(0, v.GetY(), 0);
    e_.q[0] = base * m.q[0]; e_.qw[0] = base * m.w[0];
    for (int i = 1; i < ROT; ++i) {
        const int s = SEG[i], pere = PERES[s];
        e_.q[i] = (m.q[pere].Conjugated() * m.q[s]).Normalized(); e_.qw[i] = m.q[pere].Conjugated() * (m.w[s] - m.w[pere]);
    }
    for (int k = 0; k < 2; ++k) {
        auto& f = e_.pied[k]; const int s = 9 + 7 * k;
        const Vec3 ha = h + m.q[0] * (corps_.lien[s] - corps_.lien[0]), g = ha + m.q[s] * (corps_.lien[s + 1] - corps_.lien[s]);
        f = {};
        f.vu.p = g + m.q[s + 1] * (corps_.lien[s + 2] - corps_.lien[s + 1]);
        pencher(f.vu.p.GetX(), f.vu.p.GetZ(), f.pente);
        euler(incline(f.pente).Conjugated() * m.q[s + 2], f.vu.lacet, f.vu.tangage, f.vu.roulis);
        f.vv = {Vec3::sZero(), 0, 0, 0};
        const Vec3 z = m.q[s].RotateAxisZ();
        f.charniere = plie(std::atan2(z.GetX(), z.GetZ()) - e_.cap);
        f.pose = m.pose[k];
        const Vec3 r = rouler(f.vu.tangage);
        f.lacet = f.vu.lacet; f.x = f.vu.p.GetX() - r.GetX() * std::cos(f.lacet); f.z = f.vu.p.GetZ() + r.GetX() * std::sin(f.lacet); f.sol = terrain(f.x, f.z);
    }
    e_.canne = {}; e_.canne.vu = m.p + m.q[0] * corps_.lien[1];
    for (int i : {1, 2, 12, 13, 14, 15}) e_.canne.vu += m.q[i] * ((i == 15 ? corps_.baton + corps_.lien[15] : corps_.lien[i == 2 ? 12 : i == 1 ? 2 : i + 1]) - corps_.lien[i]);
    e_.reveil = DEPART;
    chercher(true);
    e_.attente = CHERCHE;
    sortie_ = m;
    poser(0, true);
}

void Demarche::chercher(bool force) {
    const Prises& P = *prises_;
    float q[Prises::TRAITS];
    const float m = P.jambe / corps_.jambe;  // la table est à la taille de sa jambe
    size_t debut = 0; for (uint32_t c = 0; c < e_.clip; ++c) debut += 2 * P.clips[c].images;
    const uint32_t im = P.clips[e_.clip].images;
    const size_t ici = debut + (e_.miroir ? im : 0) + std::min<uint32_t>(uint32_t(e_.t + .5f), im - 1);
    int n = 0;
    const bool neuf = e_.depuis >= 9 && force;
    if (neuf) {  // il ne sort d'aucune prise : ses pieds disent où en est le pas
        for (int k = 0; k < 2; ++k) { const Vec3 l = deLacet(-e_.cap, e_.pied[k].vu.p - Vec3(e_.x, e_.assiette, e_.z)) * m; q[n++] = l.GetX(); q[n++] = l.GetY(); q[n++] = l.GetZ(); }
        for (int k = 0; k < 6; ++k) q[n++] = 0;
        const Vec3 v = deLacet(-e_.cap, Vec3(e_.vit[0], e_.hv.GetY(), e_.vit[1])) * m; q[n++] = v.GetX(); q[n++] = v.GetY(); q[n++] = v.GetZ();
        for (int k = 0; k < n; ++k) q[k] = (q[k] - P.moyenne[k]) / P.ecart[k];
    } else { std::memcpy(q, &P.traits[ici * Prises::TRAITS], 15 * sizeof(float)); n = 15; }
    // Où il sera s'il obéit à l'ordre, comme un corps qui a de l'élan.
    const float y = 2 * .69314718f / VIF, but = !e_.faceLibre ? e_.face : e_.vite > .15f ? std::atan2(-e_.voulu[1], e_.voulu[0]) : e_.cap;
    const float ecart = plie(e_.cap - but);
    float dir[6]; const float va = allure(), v0 = std::hypot(e_.vit[0], e_.vit[1]), demi = e_.faceLibre && va > .3f && va < course() ? VIF + (PART - VIF) * std::clamp((va - v0) / va * 4 - .8f, 0.f, 1.f) : VIF;
    for (int k = 0; k < 3; ++k) {
        const float t = VISEE[k] / P.hz, E = std::exp(-y * t); float d[2];
        { const float y = 2 * .69314718f / demi, E = std::exp(-y * t); for (int j = 0; j < 2; ++j) { const float g = e_.voulu[j] * va, j0 = e_.vit[j] - g, j1 = j0 * y; d[j] = E * (-j1 / (y * y) + (-j0 - j1 * t) / y) + j1 / (y * y) + j0 / y + g * t; } }
        const Vec3 l = deLacet(-e_.cap, Vec3(d[0], 0, d[1])) * m; q[n++] = l.GetX(); q[n++] = l.GetZ();
        const float c = but + E * (ecart + (e_.tourne + ecart * y) * t) - e_.cap; dir[2 * k] = std::cos(c); dir[2 * k + 1] = -std::sin(c);
    }
    for (float d : dir) q[n++] = d;
    for (int k = 15; k < n; ++k) q[k] = (q[k] - P.moyenne[k]) / P.ecart[k];

    const uint16_t acteur = P.images[ici].acteur;
    const uint8_t pose = uint8_t(e_.pied[0].pose | e_.pied[1].pose << 1);
    const bool tenir = e_.vite <= .15f && e_.faceLibre && e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1] < .3f * .3f;  // arrêté, il reste debout au lieu de rejouer la fin d'un arrêt
    // Prié de marcher, il ne se met pas à courir pour prendre un virage ; s'il court déjà, il peut ralentir.
    const float grand = corps_.jambe / P.jambe; const bool marche = e_.vite < 1.85f && e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1] < 1.75f * 1.75f, droit = marche && e_.faceLibre && e_.vite < course();  // `droit` : il marche devant lui ; à reculons ou de côté, les prises sont peu nombreuses et se prennent telles quelles
    // Un pied posé ne bouge pas : une prise qui le voudrait ailleurs décalerait toute la jambe jusqu'au pas suivant.
    float la[2][2]; for (int k = 0; k < 2; ++k) { const Vec3 l = deLacet(-e_.cap, e_.pied[k].vu.p - Vec3(e_.x, 0, e_.z)) * m; la[k][0] = l.GetX(); la[k][1] = l.GetZ(); }
    const bool part = e_.faceLibre && e_.vite > .3f && v0 < .3f, lance = droit && va > 1.1f && v0 > .6f * va;
    auto prix = [&](size_t i, float max, bool envers) {
        float s = (tenir && !P.debout[P.images[i].clip] ? 4 : 0) + (marche && P.images[i].allure * grand > 1.9f ? 8 : 0) + (P.images[i].finit ? 4 : 0) + ((P.clips[P.images[i].clip].qui & 15) == corps_.qui ? 0 : .6f) + (envers == e_.miroir ? 0 : .6f) +  // sa démarche à lui d'abord, sans se retourner à chaque pas
            (droit && i != ici && P.images[i].clip == e_.clip ? .6f : 0) + (P.images[i].pose == pose ? 0 : 3) + (P.images[i].acteur == acteur ? 0 : .5f);  // un pied posé reste posé ; on ne change pas d'homme pour rien
        if (part && P.images[std::min(i + 30, i + size_t(P.clips[P.images[i].clip].images - 1 - P.images[i].t))].allure < .5f) s += 12;  // qui part ne prend pas la fin d'un arrêt
        if (part && (pose & ~P.images[std::min(i + 3, i + size_t(P.clips[P.images[i].clip].images - 1 - P.images[i].t))].pose)) s += 8;  // ni un pied déjà en train de quitter le sol : le sien est à plat, il l'arracherait d'un coup
        if (!marche && P.tours[P.images[i].clip].vive < 2.7f && !(P.clips[P.images[i].clip].qui & 16) && (P.clips[P.images[i].clip].qui & 31) == corps_.qui) s += 3;  // sa marche à lui n'est ni un élan ni un freinage de course
        if (lance && P.images[i].allure * grand < .72f * va) s += 4;  // ni, lancé, le pas de quelqu'un de lent
        if (const auto& a = P.images[i]; a.vol > 0) { const float T = std::max(a.vol, .12f); s += CHUTE * T * std::max(0.f, 4.9f * T - e_.vG.GetY() - PORTER * a.porte); }  // on ne quitte le sol qu'avec l'élan de le retrouver à temps
        if (const float r = (P.clips[P.images[i].clip].images - P.images[i].t) / P.hz; marche && e_.vite < course() && r < 1) s += i == ici && droit ? 14 * (1 - r) * (1 - r) : .8f * (1 - r);  // une prise qui finit aussitôt demanderait un raccord de plus ; celle qui finit se quitte au meilleur moment, jamais à sa dernière image
        const float* f = &P.traits[i * Prises::TRAITS];
        if (droit) for (int k = 0; k < 2; ++k) if (e_.pied[k].pose) for (int j = 0; j < 2; ++j) { const int t = 3 * k + 2 * j; const float d = (P.moyenne[t] + f[t] * P.ecart[t] - la[k][j]) / DEPLACE; s += d * d; }
        for (int k = 0; k < Prises::TRAITS && s < max; ++k) { const float d = q[k] - f[k]; s += d * d; }
        if (droit && i != ici && s < max) for (int k = 0; k < 2; ++k) { float r; const bool la = appui(P.images[i].clip, envers, k, P.images[i].t, r); if (e_.pied[k].pose ? !la || r < DECOLLE * P.hz : la || r < TOUCHE * P.hz) s += 1.5f; }  // un pied qui part emporte l'écart avec lui, un pied qui arrive n'a plus le temps de le perdre : on change de prise bien avant, ou après
        return s;
    };
    float mieux = force ? 1e30f : (droit ? .85f * prix(ici, 1e30f, e_.miroir) - .8f : .92f * prix(ici, 1e30f, e_.miroir) - .25f); size_t choix = ici; bool trouve = false;
    for (size_t i = 0, d = 0; d < P.clips.size(); ++d) for (int s = 0; s < 2; ++s, i += P.clips[d].images)
        if ((P.clips[d].qui & corps_.qui) && !(s && P.clips[d].qui & 16)) for (size_t k = 0; k + BORD < P.clips[d].images; ++k) if (const float x = prix(i + k, mieux, s == 1); x < mieux) { mieux = x; choix = i + k; trouve = true; }
    if (!trouve) return;
    const auto& c = P.images[choix];
    size_t d0 = 0; for (uint32_t k = 0; k < c.clip; ++k) d0 += 2 * P.clips[k].images;
    raccorder(c.clip, choix - d0 >= P.clips[c.clip].images, neuf ? c.t : std::max(0.f, c.t + e_.t - std::floor(e_.t + .5f)));
}

int Demarche::fidele() const {
    const Prises& P = *prises_; int m = -1; float mieux = 1e30f;
    for (size_t c = 0; c < P.clips.size(); ++c) if (P.tours[c].a > 0 && P.clips[c].qui & corps_.qui)
        if (const float d = std::fabs(P.tours[c].allure * corps_.jambe / P.jambe - e_.vite); d < .35f) if (const float x = P.tours[c].ecart + 8 * d + ((P.clips[c].qui & 15) == corps_.qui ? 0 : 6); x < mieux) { mieux = x; m = int(c); }
    return m;
}

// Tout droit et à la même allure, il est une seule personne : la même prise, reprise au même appui. Il n'en change qu'à un pied qui se pose, et seulement si on lui demande autre chose.
bool Demarche::tenir() {
    const Prises& P = *prises_; const float v0 = std::hypot(e_.vit[0], e_.vit[1]);
    if (!e_.faceLibre || e_.presse > 1.02f || e_.vite >= 1.85f || v0 >= 1.85f || v0 < .3f) { e_.tenue = -1; return false; }
    int touche = -1; for (int k = 0; k < 2; ++k) if (const auto& f = e_.pied[k]; f.pose && f.touche < .06f && f.touche > .015f) touche = k;
    const bool bout = e_.t + 1.5f >= P.clips[e_.clip].images;
    if (e_.vite > .3f) {
        const float ecart = std::fabs(plie(e_.cap - std::atan2(-e_.voulu[1], e_.voulu[0])));
        if (e_.tenue >= 0 && !e_.neuf && ecart < DEVIE) {
            if (const auto& b = P.tours[e_.tenue]; e_.t >= b.a) raccorder(e_.clip, false, e_.t - (b.a - b.de), LIE);
            return true;
        }
        if (ecart < DROIT) if (const int c = fidele(); c >= 0) {
            const auto& b = P.tours[c]; const auto& k = P.clips[c];
            if (e_.tenue == c) { e_.neuf = false; return true; }
            if (!bout && (touche < 0 || v0 < ENTRE * b.allure)) return true;
            // Le même pied, à l'instant où il vient de se poser ; à défaut de contact, là où en est le pas.
            float t = b.de;
            for (uint32_t s = 0; s < k.appuis; ++s) if (const auto& a = P.appuis[k.appui + s]; int(a.pied) == (touche < 0 ? int(e_.pied[1].touche < e_.pied[0].touche) : touche) && a.de >= 2 && a.de < b.a - 1) { t = a.de; break; }
            t += std::min(e_.pied[touche < 0 ? e_.pied[1].touche < e_.pied[0].touche : touche].touche, .5f) * P.hz;
            e_.bras = -1; raccorder(uint32_t(c), false, t, LIE); e_.tenue = c; e_.neuf = false; return true;
        }
    }
    if (touche < 0 && !bout) return true;
    if (e_.tenue >= 0 && e_.vite > .3f && int(e_.clip) == e_.tenue) { e_.bras = e_.tenue; e_.tBras = e_.t; e_.pasBras = 1; e_.retardBras = 0; }  // il tourne : ses bras continuent
    e_.tenue = -1; e_.neuf = false; return false;
}

// La pose de la prise jouée ; en virage, ses bras gardent le balancement de sa marche à lui.
void Demarche::figure(Vue& c) const {
    voir(e_.clip, e_.miroir, e_.t, c);
    if (e_.bras < 0) return;
    Vue b; voir(uint32_t(e_.bras), false, e_.tBras, b); const float g = e_.pasBras;
    for (int j = 3 + 3 * BRAS; j < 3 + 3 * ROT; ++j) { c.c[j] = b.c[j]; c.d[j] = b.d[j] * g; }
}

// Ce qui sépare les membres du haut, à partir du `i`-ème, de ceux de la prise.
void Demarche::separer(const Vue& c, int i) {
    const float R = e_.rythme;
    for (; i < ROT; ++i) {
        const Vec3 a(c.c[3 + 3 * i], c.c[4 + 3 * i], c.c[5 + 3 * i]), d(c.d[3 + 3 * i], c.d[4 + 3 * i], c.d[5 + 3 * i]); const Quat q = tour(a);
        e_.rot[i] = {angle(e_.q[i] * q.Conjugated()), e_.qw[i] - angle(tour(a + d * .001f) * q.Conjugated()) * (1000 * R)};
    }
    e_.depuisBras = 0;
}

// Ses bras en virage : au même temps du pas que ses pieds, le bras opposé avec la jambe.
void Demarche::balancer(float dt) {
    if (e_.bras < 0) return;
    const Prises& P = *prises_; const auto& b = P.tours[size_t(e_.bras)]; const auto& k = P.clips[size_t(e_.bras)];
    if (e_.vite < .3f || std::hypot(e_.vit[0], e_.vit[1]) < .7f || e_.vite >= 1.85f) { e_.bras = -1; Vue c; figure(c); e_.hautBras = LIE; separer(c, BRAS); return; }
    float pas = b.a - b.de; for (uint32_t i = 0; i < k.appuis; ++i) for (uint32_t j = i + 1; j < k.appuis; ++j) if (P.appuis[k.appui + i].pied == P.appuis[k.appui + j].pied) pas = std::min(pas, P.appuis[k.appui + j].de - P.appuis[k.appui + i].de);
    for (int p = 0; p < 2; ++p) if (e_.pied[p].pose && e_.pied[p].touche < .5f * dt) for (uint32_t i = 0; i < k.appuis; ++i) if (const auto& a = P.appuis[k.appui + i]; int(a.pied) == p && a.de >= 2) { e_.retardBras = std::remainder(a.de - e_.tBras, pas); break; }
    e_.pasBras = std::clamp(1 + e_.retardBras / 10, .75f, 1.35f);
    const float d = dt * P.hz * e_.rythme; e_.tBras += d * e_.pasBras; e_.retardBras -= d * (e_.pasBras - 1); e_.depuisBras += dt;
    if (e_.tBras >= b.a) { e_.tBras -= b.a - b.de; Vue c; figure(c); e_.hautBras = LIE; separer(c, BRAS); }
}

void Demarche::raccorder(uint32_t clip, bool miroir, float t, float duree) {
    e_.clip = clip; e_.miroir = miroir; e_.t = t; e_.depuis = 0; e_.bassin = std::max(duree, RACCORD); e_.haut = std::max(e_.bassin, e_.reveil);
    Vue c; figure(c); e_.hautBras = e_.haut; separer(c, 0);
    const float R = e_.rythme;
    e_.hanche = {e_.h - Vec3(c.c[0], c.c[1], c.c[2]), e_.hv - Vec3(c.d[0], c.d[1], c.d[2]) * R};
    const Vec3 v = deLacet(-c.r[2], Vec3(c.dr[0], 0, c.dr[1])) * R, w = deLacet(-e_.cap, Vec3(e_.vit[0], 0, e_.vit[1])) / e_.foulee;
    e_.racine = {Vec3(w.GetX() - v.GetX(), e_.tourne - e_.vire - c.dr[2] * R, w.GetZ() - v.GetZ()), Vec3::sZero()};
    e_.canne.raccord = true;
    for (int k = 0; k < 2; ++k) {
        auto& f = e_.pied[k]; float r; const bool porte = appui(clip, miroir, k, t, r); const float* a = c.c + 42 + 7 * k; const float* d = c.d + 42 + 7 * k;
        // La prise vue d'ici : la racine n'a pas bougé, elle change seulement d'allure.
        const Vec3 l(a[0] * e_.foulee, a[1], a[2] * e_.foulee), dl = Vec3(d[0] * e_.foulee, d[1], d[2] * e_.foulee) * R, l1 = deLacet(e_.cap, l) + Vec3(e_.x, 0, e_.z), p = l1 + Vec3(0, terrain(l1.GetX(), l1.GetZ()), 0);
        Vec3 vp = deLacet(e_.cap, dl) + Vec3(e_.vit[0], 0, e_.vit[1]) + Vec3(0, e_.tourne, 0).Cross(deLacet(e_.cap, l));
        const Vec3 u = vp * .002f; vp += Vec3(0, (terrain(l1.GetX() + u.GetX(), l1.GetZ() + u.GetZ()) - terrain(l1.GetX() - u.GetX(), l1.GetZ() - u.GetZ())) / .004f, 0);  // il monte avec le sol
        f.axe = {Vec3(plie(f.charniere - a[6]), 0, 0), Vec3(f.vCharniere - d[6] * R, 0, 0)};
        f.angle = {Vec3(plie(f.vu.lacet - e_.cap - a[3]), plie(f.vu.tangage - f.leve + f.plie - a[4]), plie(f.vu.roulis - a[5])), Vec3(f.vv.lacet - e_.tourne - d[3] * R, f.vv.tangage - f.vLeve + f.vPlie - d[4] * R, f.vv.roulis - d[5] * R)};
        if (f.pose) { f.duree = .18f; f.angle.o.SetZ(f.vu.roulis); f.angle.v.SetZ(f.vv.roulis); }  // sa place est prise : seuls ses angles se raccordent, et posé il ne roule pas de côté
        else { f.vise = Vec3::sZero(); f.lieu = {f.vu.p - p, f.vv.p - vp}; f.duree = porte ? .12f : std::clamp(r / (prises_->hz * R), .12f, .5f); f.vif = bref(f.lieu.v, f.duree, std::hypot(e_.vit[0], e_.vit[1])); }
        f.depuis = 0;
    }
}

void Demarche::avancer(float dt) {
    if (!prises_ || dt <= 0) return;
    e_.attente -= dt; e_.reveil = std::max(0.f, e_.reveil - dt);
    {  // lancé, il ne se retourne ni ne s'arrête d'un coup : ce qu'il vise change aussi vite que des jambes le permettent
        float w[2] = {e_.voulu[0] * e_.vite, e_.voulu[1] * e_.vite}; const float d[2] = {e_.ordre[0] - w[0], e_.ordre[1] - w[1]}, n = std::hypot(d[0], d[1]), g = n > FREIN * dt ? FREIN * dt / n : 1;
        for (int j = 0; j < 2; ++j) w[j] += g * d[j];
        if (e_.vite = std::hypot(w[0], w[1]); e_.vite > .001f) { e_.voulu[0] = w[0] / e_.vite; e_.voulu[1] = w[1] / e_.vite; }
    }
    const bool bout = e_.t + 1.5f >= prises_->clips[e_.clip].images;
    const bool air = !e_.pied[0].pose && !e_.pied[1].pose && (e_.vole || e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1] > 2.25f);  // en plein vol, rien à quoi se tenir pour changer d'allure : il attend de toucher
    if (tenir()) e_.attente = 0; else if ((e_.attente <= 0 && !air) || bout) { const float d = e_.depuis; chercher(bout); e_.attente = e_.depuis < d ? POSE : CHERCHE; }
    e_.t += dt * prises_->hz * e_.rythme; e_.depuis += dt; if (e_.bras < 0) e_.depuisBras += dt; else balancer(dt);
    poser(dt, false);
}

void Demarche::poser(float dt, bool neuf) {
    Vue c; figure(c);
    const Prises& P = *prises_; bool courue = false;  // une prise de course : il y a des instants sans pied au sol
    // Tant qu'il n'est pas lancé, son premier pas est celui de la prise : l'allonger lui jetterait la jambe loin devant.
    // La prise la plus proche ne va pas exactement à l'allure voulue : le pas s'allonge et se presse un peu, moitié-moitié, comme chez quelqu'un qui accélère.
    {
        size_t i = 0; for (uint32_t k = 0; k < e_.clip; ++k) i += 2 * P.clips[k].images;
        const float va = P.images[i + (e_.miroir ? P.clips[e_.clip].images : 0) + std::min<uint32_t>(uint32_t(e_.t), P.clips[e_.clip].images - 1)].allure * corps_.jambe / P.jambe;
        courue = va > 1.8f;
        const bool libre = !e_.faceLibre || e_.vite >= course();
        const float brut = libre && e_.vite > .3f && va > .3f ? std::clamp(e_.vite / va, .72f, 1.35f) : e_.vite > .3f && va > .3f ? 1 + (std::clamp(allure() / va, .72f, 1.35f) - 1) * std::clamp((std::hypot(e_.vit[0], e_.vit[1]) / va - .7f) / .2f, 0.f, 1.f) : 1, veut = !libre && va < 1.9f && brut > .8f ? 1 : brut, g = 1 - std::exp(-dt / (e_.presse > 1.01f ? .05f : .25f));
        const float presse = e_.presse * std::pow(veut, va > 1.9f ? .15f : .5f);  // en courant, on va plus vite d'une plus grande foulée, au même rythme
        e_.rythme += (presse - e_.rythme) * g; e_.foulee += (veut / presse - e_.foulee) * g;
    }
    const float R = e_.rythme, S = e_.foulee;
    // La racine : l'allure de la prise, plus ce qu'il faut pour finir dans la bonne direction.
    const Vec3 r = reste(e_.racine.o, e_.racine.v, e_.depuis, e_.bassin);
    Vec3 v = deLacet(-c.r[2], Vec3(c.dr[0], 0, c.dr[1])) * R + Vec3(r.GetX(), 0, r.GetZ());
    {
        Vue f; const float T = std::min(e_.t + 20, float(P.clips[e_.clip].images)); float ecart = 0;
        if (e_.vite > .3f || !e_.faceLibre) {
            voir(e_.clip, e_.miroir, T, f);
            const float but = e_.faceLibre ? std::atan2(-e_.voulu[1], e_.voulu[0]) : e_.face;
            ecart = plie(but - e_.cap - (f.r[2] - c.r[2]));
        }
        const float marche = std::min(1.f, std::hypot(v.GetX(), v.GetZ()) / .6f), vise = std::clamp(1.6f * ecart, -.7f, .7f) * marche;
        e_.vire += (vise - e_.vire) * (1 - std::exp(-dt / .15f));
    }
    const float tourne = c.dr[2] * R + r.GetY() + e_.vire;
    // Ses pieds posés ne bougent pas : c'est son bassin qui vient peu à peu se mettre sur eux comme dans la prise, sinon la jambe d'appui reste pliée tout le pas.
    {
        const float n = std::hypot(e_.loin[0], e_.loin[1]), w = e_.vite > .3f && !courue && n > 1e-5f ? std::min(n / RECENTRE, .3f) / n : 0, g = 1 - std::exp(-dt / .08f);
        for (int j = 0; j < 2; ++j) e_.tire[j] += (w * e_.loin[j] - e_.tire[j]) * g;
    }
    const Vec3 vm = deLacet(e_.cap + .5f * tourne * dt, v * S) + Vec3(e_.tire[0], 0, e_.tire[1]);
    e_.cap += tourne * dt; e_.x += vm.GetX() * dt; e_.z += vm.GetZ() * dt; e_.vit[0] = vm.GetX(); e_.vit[1] = vm.GetZ(); e_.tourne = tourne;
    // De la marche à la course, ses jambes changent de manière peu à peu ; celui qui s'aide d'un bâton garde du pli.
    const float cx = std::clamp((std::max(e_.vite, std::hypot(e_.vit[0], e_.vit[1])) - PAS) / (TROT - PAS), 0.f, 1.f), cv = P.clips[e_.clip].qui & 16 ? 1 : cx * cx * (3 - 2 * cx), cu = e_.courant = neuf ? cv : e_.courant + (cv - e_.courant) * (1 - std::exp(-dt / .06f));
    e_.sien = neuf ? 0 : e_.sien + (float(e_.tenue >= 0) - e_.sien) * (1 - std::exp(-dt / .08f)); const float sien = (1 - cu) * e_.sien;  // il va à son pas, tout droit : la prise lui va, son corps n'a rien à y reprendre
    auto mel = [&](float Jambe::*m) { return MARCHE.*m + (COURSE.*m - MARCHE.*m) * cu; };
    const float ALLONGE = mel(&Jambe::allonge), SOUPLE = mel(&Jambe::souple), LIBRE = mel(&Jambe::libre), PORTE = mel(&Jambe::porte), CHEVILLE = mel(&Jambe::cheville), POUSSE = mel(&Jambe::pousse), TALON = mel(&Jambe::talon), LENT = mel(&Jambe::lent), TIENT = mel(&Jambe::tient), BOUT = mel(&Jambe::bout), NET = mel(&Jambe::net) + sien * -.003f, DROITE = mel(&Jambe::droite);
    // Le sol sous lui, suivi en douceur.
    {
        const float y = 2 * .69314718f / .09f, sol = terrain(e_.x, e_.z), j0 = e_.assiette - sol, j1 = e_.vAssiette + j0 * y, E = std::exp(-y * dt);
        e_.assiette = sol + E * (j0 + j1 * dt); e_.vAssiette = E * (e_.vAssiette - j1 * y * dt);
    }
    for (int i = 0; i < ROT; ++i) {
        Quat q = (tour(reste(e_.rot[i].o, e_.rot[i].v, i < BRAS ? e_.depuis : e_.depuisBras, !i ? e_.bassin : i < BRAS ? e_.haut : e_.hautBras)) * tour(Vec3(c.c[3 + 3 * i], c.c[4 + 3 * i], c.c[5 + 3 * i]))).Normalized();
        if (SEG[i] == 7 || SEG[i] == 14) {  // un coude plie et tourne sur sa longueur, rien d'autre, même pendant un raccord
            const float s = q.GetW() < 0 ? -1.f : 1.f, y = std::atan2(s * q.GetY(), s * q.GetW()), z = std::atan2(s * q.GetZ(), s * q.GetW());
            q = Quat(0, 0, std::sin(z), std::cos(z)) * Quat(0, std::sin(y), 0, std::cos(y));
        }
        if (!neuf) e_.qw[i] = angle(q * e_.q[i].Conjugated()) / dt;
        e_.q[i] = q;
    }
    const Vec3 h = Vec3(c.c[0], c.c[1], c.c[2]) + reste(e_.hanche.o, e_.hanche.v, e_.depuis, BASSIN);
    if (!neuf) e_.hv = (h - e_.h) / dt;
    e_.h = h;
    PoseAllure s; Vec3 ecarts = Vec3::sZero(); int posent = 0;
    const Quat cap = lacet(e_.cap);
    // Un pas plus grand que celui de la prise écarte davantage les jambes : la même longueur de jambe porte le bassin un peu plus bas.
    {
        const float demi = ECART * (.13f + .17f * e_.vite), trop = e_.tenue >= 0 ? (*trop_)[size_t(e_.tenue)] : -1, ouvre = (1 - cu) * demi * demi * (S * S - 1) / (2 * corps_.jambe), but = trop > 0 ? trop + std::max(ouvre, 0.f) : std::max(ouvre, trop), y = 2 * .69314718f / LARGE, j0 = e_.large - but, j1 = e_.vLarge + j0 * y, E = std::exp(-y * dt);
        e_.large = neuf ? but : but + E * (j0 + j1 * dt); e_.vLarge = neuf ? 0 : E * (e_.vLarge - j1 * y * dt);
    }
    Vec3 H = deLacet(e_.cap, h) + Vec3(e_.x, e_.assiette - e_.large, e_.z);
    s.q[0] = cap * e_.q[0];
    for (int i = 1; i < ROT; ++i) s.q[SEG[i]] = s.q[PERES[SEG[i]]] * e_.q[i];

    // Les pieds : en l'air ils suivent la prise et l'écart se résorbe avant qu'ils touchent ; posés ils ne bougent plus que pour rouler.
    const bool lance = e_.ordre[0] * e_.ordre[0] + e_.ordre[1] * e_.ordre[1] > 3;  // on lui demande de courir
    e_.elan = neuf ? float(lance) : e_.elan + (float(lance) - e_.elan) * (1 - std::exp(-dt / .05f));
    float charge[2];  // ce que chaque pied porte, ou va porter
    for (int k = 0; k < 2; ++k) {
        auto& f = e_.pied[k]; const float* a = c.c + 42 + 7 * k; float rst; const bool porte = appui(e_.clip, e_.miroir, k, e_.t, rst); s.reste[k] = e_.pied[k].pose ? 0 : std::max(porte ? 0 : std::min(rst / (P.hz * R), .6f), (f.duree - f.depuis) / e_.presse);
        auto anime = [&](const Vue& u, float x, float z, float cp) { const float* b = u.c + 42 + 7 * k; const Vec3 l = deLacet(cp, Vec3(b[0] * S, b[1], b[2] * S)) + Vec3(x, 0, z); return Pied{l + Vec3(0, terrain(l.GetX(), l.GetZ()), 0), cp + b[3], b[4], b[5]}; };
        const Pied A = anime(c, e_.x, e_.z, e_.cap);
        f.depuis += dt * (f.pose ? 1 : e_.presse); f.touche += dt; { const float but = f.pose ? 1 : 1 - e_.elan; f.tenu = neuf ? but : f.tenu + (but - f.tenu) * (1 - std::exp(-dt / (f.pose ? .03f : .08f))); }
        const bool court = e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1] > 4, tendu = [&] {  // la jambe arrive au bout : ce pied part. Qui se lance sent venir le bout, son corps va plus vite que sa prise.
            const float v2 = e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1]; const bool vif = cu > .5f && v2 > 1.7f;
            if (f.touche < .06f || !(vif || (v2 > .3f && lance))) return false;
            const Vec3 d = f.vu.p - (H - Vec3(0, e_.bas, 0) + e_.vol + s.q[0] * (corps_.lien[9 + 7 * k] - corps_.lien[0])); const float L = d.Length();
            return L + (vif ? 0 : std::max(0.f, d.Dot(f.vv.p - Vec3(e_.vit[0], e_.hv.GetY(), e_.vit[1])) / L * .03f)) > corps_.jambe * 1.005f;
        }(), bout = tendu || court ? tendu || (f.leve < -.02f && f.vu.tangage < -.88f) : f.leve < -.05f && f.vu.tangage < -.96f;  // sur la pointe et la jambe au bout : le pied part un peu avant celui de la prise
        // Un pied posé trop loin de sa place, ou trop tourné, refait un pas dès que l'autre porte.
        const Vec3 loin = A.p - f.vu.p; auto& g_ = e_.pied[1 - k];
        if (f.pose && porte) { ecarts -= Vec3(loin.GetX(), 0, loin.GetZ()); ++posent; }
        float r1 = 0; const bool attend = !porte && !g_.pose && !bout && (e_.presse > 1.02f || e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1] > 1.7f) && g_.depuis < g_.duree + .1f && (appui(e_.clip, e_.miroir, 1 - k, e_.t, r1) || r1 < .02f * P.hz);  // l'autre pied devait déjà porter et arrive à peine : celui-ci l'attend
        const bool arrive = !porte && e_.depuis < .1f && rst < 1.6f;  // la prise qui commence va le poser dans un instant : il y est déjà
        const bool refaire = f.touche > .15f && g_.pose && g_.touche > .06f && rst > .3f * P.hz && (std::fabs(plie(A.lacet - f.lacet)) > .5f || loin.GetX() * loin.GetX() + loin.GetZ() * loin.GetZ() > .16f * .16f);
        if (!neuf && f.pose && ((!porte && !attend && !arrive) || bout || refaire)) {  // il quitte le sol
            Vue u; voir(e_.clip, e_.miroir, std::max(0.f, e_.t - dt * P.hz * R), u);
            const Pied B = anime(u, e_.x - vm.GetX() * dt, e_.z - vm.GetZ() * dt, e_.cap - tourne * dt);
            f.pose = false; f.depuis = 0; f.duree = porte ? .30f : std::clamp(rst / (P.hz * R), .12f, .6f); f.saut = porte ? refaire ? .05f : .03f : net_ && std::hypot(e_.vit[0], e_.vit[1]) < .5f ? .035f : 0;
            f.vise = Vec3::sZero(); f.lieu = {f.vu.p + f.vv.p * dt - A.p, f.vv.p - (A.p - B.p) / dt}; f.vif = bref(f.lieu.v, f.duree, std::hypot(e_.vit[0], e_.vit[1]));
            f.angle = {Vec3(plie(f.vu.lacet + f.vv.lacet * dt - A.lacet), plie(f.vu.tangage + f.vv.tangage * dt - A.tangage), plie(f.vu.roulis + f.vv.roulis * dt - A.roulis)),
                       Vec3(f.vv.lacet - plie(A.lacet - B.lacet) / dt, f.vv.tangage - (A.tangage - B.tangage) / dt, f.vv.roulis - (A.roulis - B.roulis) / dt)};
        }
        if (!f.pose && !neuf) {  // la semelle se présente comme le sol où elle va
            float g[2]; pencher(A.p.GetX(), A.p.GetZ(), g);
            for (int i = 0; i < 2; ++i) { const float y = 2 * .69314718f / .05f, j0 = f.pente[i] - g[i], j1 = f.vPente[i] + j0 * y, E = std::exp(-y * dt); f.pente[i] = g[i] + E * (j0 + j1 * dt); f.vPente[i] = E * (f.vPente[i] - j1 * y * dt); }
        }
        const Quat plan = incline(f.pente);
        const Vec3 l = reste(f.lieu.o, f.lieu.v, f.depuis, f.vif), g = reste(f.angle.o, f.angle.v, f.depuis, f.pose ? f.duree : std::min(f.duree, .10f));
        // Près de toucher, il vise un point du sol : ce que le corps avance ou tourne autrement que dans la prise ne l'entraîne plus.
        if (!f.pose && !neuf) {
            const float x = std::clamp(1 - (porte ? 0 : rst / (P.hz * R)) / .12f, 0.f, 1.f), w = x * x * (3 - 2 * x);
            const Vec3 ecart = deLacet(e_.cap, Vec3(r.GetX(), 0, r.GetZ())) * S + Vec3(0, r.GetY() + e_.vire, 0).Cross(Vec3(A.p.GetX() - e_.x, 0, A.p.GetZ() - e_.z));
            f.vise -= Vec3(ecart.GetX(), 0, ecart.GetZ()) * (w * dt);
        }
        Pied T{A.p + l + f.vise, A.lacet + g.GetX(), A.tangage + g.GetY(), A.roulis + g.GetZ()};
        if (const float x = f.depuis / f.duree; !f.pose && f.saut > 0 && x < 1) T.p += Vec3(0, f.saut * 16 * x * x * (1 - x) * (1 - x), 0);
        if (const float plat = sien * std::clamp(2 - std::fabs(terrain(T.p.GetX(), T.p.GetZ()) - e_.assiette) / .015f, 0.f, 1.f); !f.pose && !neuf && plat > 0) {  // une jambe en l'air ne va pas plus loin que sa longueur : c'est le pied qui reste un peu en deçà, jamais le bassin qui plonge vers lui
            const Vec3 h = H - Vec3(0, e_.bas, 0) + e_.vol + s.q[0] * (corps_.lien[9 + 7 * k] - corps_.lien[0]), d = T.p - h; const float n = d.Length(), a = corps_.jambe * .99f, g = .015f * a;
            if (n > a) T.p -= d * (plat * (n - a - g * (1 - std::exp((a - n) / g))) / n);
        }
        if (!f.pose) {  // la semelle frôle le sol sans y entrer
            const float bas = T.p.GetY() - rouler(T.tangage).GetY() - terrain(T.p.GetX(), T.p.GetZ());
            const float x = -bas / .002f;
            const float w = std::min(f.depuis / .10f, 1.f), dur = std::max(x, 0.f), doux = x > 20 ? x : std::log1p(std::exp(x));
            T.p += Vec3(0, .002f * (dur + w * w * (3 - 2 * w) * (doux - dur)), 0);
        }
        const Pied avant = f.vu;
        if (f.pose && porte && !neuf) {  // il pivote sur la plante, comme celui de la prise
            const float e = plie(A.lacet - f.lacet), w = (c.dr[2] + c.d[45 + 7 * k]) * R + 8 * (e - std::clamp(e, -.25f, .25f)), t = w * w * w / (w * w + .16f) * dt, b = corps_.roule[corps_.plat + 1];
            f.x += b * (std::cos(f.lacet) - std::cos(f.lacet + t)); f.z -= b * (std::sin(f.lacet) - std::sin(f.lacet + t)); f.lacet += t; f.sol = terrain(f.x, f.z);
        }
        auto ancre = [&](float th, int* sommet) { const Vec3 q = rouler(th, sommet); return Vec3(f.x, f.sol, f.z) + plan * Vec3(q.GetX() * std::cos(f.lacet), q.GetY(), -q.GetX() * std::sin(f.lacet)); };
        // En courant, il ne touche qu'une fois la semelle au sol et à portée de sa jambe.
        const Vec3 bassin = H - Vec3(0, e_.bas, 0) + e_.vol + s.q[0] * (corps_.lien[9 + 7 * k] - corps_.lien[0]);
        const bool haut = (lance && (T.p - bassin).LengthSq() > corps_.jambe * corps_.jambe * .99f) || (f.depuis < f.duree + .05f && ((court && T.p.GetY() - rouler(T.tangage).GetY() - terrain(T.p.GetX(), T.p.GetZ()) > .003f) || (e_.vole && (T.p - bassin).LengthSq() > corps_.jambe * corps_.jambe * .99f)));
        if (!f.pose && porte && f.depuis >= f.duree && !haut) {  // il touche : sa place est là où il est
            const Vec3 q = rouler(T.tangage);
            f.pose = true; f.lacet = T.lacet; const Vec3 k0 = plan * Vec3(q.GetX() * std::cos(f.lacet), q.GetY(), -q.GetX() * std::sin(f.lacet)); f.x = T.p.GetX() - k0.GetX(); f.z = T.p.GetZ() - k0.GetZ(); f.vPente[0] = f.vPente[1] = 0; f.sol = terrain(f.x, f.z);
            const Vec3 ou = ancre(T.tangage, nullptr), v0 = (ou - ancre(T.tangage - f.vv.tangage * dt, nullptr)) / dt;
            f.lieu = {T.p - ou, f.vv.p - v0}; f.angle = {Vec3(0, 0, T.roulis), Vec3(0, 0, f.vv.roulis)}; f.depuis = f.touche = 0; f.duree = .035f; f.arret = std::clamp(.02f / (.01f + (f.vv.p - v0).Length()), .012f, .035f);
        }
        if (f.pose) {
            const Vec3 g1 = reste(f.angle.o, f.angle.v, f.depuis, f.duree), l1 = reste(f.lieu.o, f.lieu.v, f.touche, f.arret);
            // Une cheville a une butée : le tibia penche encore, c'est le talon qui se lève. On part toujours du pied à plat : un talon levé plie la jambe et se tiendrait levé tout seul.
            if (!neuf) {
                const Vec3 hanche = H - Vec3(0, e_.bas, 0) + e_.vol + s.q[0] * (corps_.lien[9 + 7 * k] - corps_.lien[0]), av(std::cos(f.lacet), 0, -std::sin(f.lacet));
                const float l1 = (corps_.lien[10 + 7 * k] - corps_.lien[9 + 7 * k]).Length(), l2 = (corps_.lien[11 + 7 * k] - corps_.lien[10 + 7 * k]).Length(), th = A.tangage + g1.GetY();
                float but = 0;
                for (int i = 0; i < 4; ++i) {
                    const Vec3 d = hanche - ancre(th - but, nullptr); const float L = std::min(d.Length(), .999f * (l1 + l2));
                    const float tibia = std::atan2(d.Dot(av), d.GetY()) + std::acos(std::clamp((L * L + l2 * l2 - l1 * l1) / (2 * L * l2), -1.f, 1.f));
                    const float x = (tibia + th - (corps_.haut[11 + 7 * k][2] - CHEVILLE)) / .02f; but = std::min(.02f * (x > 20 ? x : std::log1p(std::exp(x))), .9f);
                }
                const float y = 2 * .69314718f / .015f, j0 = f.plie - but, j1 = f.vPlie + j0 * y, E = std::exp(-y * dt);
                f.plie = but + E * (j0 + j1 * dt); f.vPlie = E * (f.vPlie - j1 * y * dt);
            }
            int q; T.tangage = A.tangage + g1.GetY() - f.plie; { const float R = ROND * std::min(f.touche / .05f, 1.f), x = T.tangage * T.tangage; T.tangage *= neuf ? 1 : 1 - R * R / (R * R + x + 1e-9f); }  // du talon à la plante sans un angle vif
            T.lacet = f.lacet; T.roulis = g1.GetZ();
            T.p = ancre(T.tangage, &q) + l1;
            // En fin d'appui, le talon monte de ce qui manque à la jambe ; ce n'est pas au bassin de descendre.
            const float derriere = (H - T.p).Dot(Vec3(std::cos(f.lacet), 0, -std::sin(f.lacet))) / corps_.jambe;  // de combien le pied est passé derrière la hanche
            if (const float but = porte ? std::max(std::clamp((.26f - rst / (P.hz * R)) / .10f, 0.f, 1.f), (1 - cu) * std::clamp((derriere - PASSE) / .06f, 0.f, 1.f)) : 1; !neuf) {
                const float y = 2 * .69314718f / .025f, j0 = f.fin - but, j1 = f.vFin + j0 * y, E = std::exp(-y * dt);
                f.fin = but + E * (j0 + j1 * dt); f.vFin = E * (f.vFin - j1 * y * dt);
            }
            const float sans = f.leve;
            f.leve = 0;
            if (const float fin = std::clamp(f.fin, 0.f, 1.f); fin > 1e-5f) {
                const Vec3 d = T.p - (H + s.q[0] * (corps_.lien[9 + 7 * k] - corps_.lien[0])); const float M = corps_.jambe * POUSSE, doux = TALON + .008f * std::clamp((std::hypot(e_.vit[0], e_.vit[1]) - 1.4f) / 1.2f, 0.f, 1.f);
                const float m = (-d.GetY() - std::sqrt(std::max(M * M - d.GetX() * d.GetX() - d.GetZ() * d.GetZ(), .04f))) / doux;
                const float leve = .10f * std::tanh(doux * (m > 20 ? m : std::log1p(std::exp(m))) * fin / .10f), de = std::min(T.tangage, 0.f), but = rouler(de).GetY() + leve;
                float th = de;
                for (int i = 0; i < 6; ++i) { const float y = rouler(th).GetY(), p = (rouler(th - .01f).GetY() - y) / .01f; th -= std::clamp((but - y) / std::max(p, .03f), -.1f, .1f); }
                f.leve = th - de; T.tangage += f.leve; T.p = ancre(T.tangage, &q) + l1;
            }
            f.vLeve = neuf ? 0 : (f.leve - sans) / dt;
            const float av = std::fabs(T.tangage) < .01f ? .5f * (corps_.roule[corps_.plat] + corps_.roule[corps_.plat + 1]) : corps_.roule[q];
            s.appui[k] = Vec3(f.x, f.sol, f.z) + plan * Vec3(av * std::cos(f.lacet), 0, -av * std::sin(f.lacet));
        } else {
            s.appui[k] = T.p; f.fin = f.vFin = f.leve = f.vLeve = f.plie = f.vPlie = 0;
        }
        if (!neuf) f.vv = {(T.p - avant.p) / dt, plie(T.lacet - avant.lacet) / dt, (T.tangage - avant.tangage) / dt, plie(T.roulis - avant.roulis) / dt};
        f.vu = T; s.pose[k] = f.pose;
        charge[k] = f.pose ? 1 : std::clamp(1 - (porte ? f.duree - f.depuis : rst / (P.hz * R)) / (court ? .02f : mel(&Jambe::charge)), 0.f, 1.f);  // un coureur en l'air ne s'appuie sur rien
        const float ch = a[6] + reste(f.axe.o, f.axe.v, e_.depuis, e_.bassin).GetX();
        if (!neuf) f.vCharniere = (ch - f.charniere) / dt;
        f.charniere = ch;
    }
    // Le bassin descend, sans à-coup, plutôt qu'un pied posé ne se décolle.
    for (int k = 0; k < 2; ++k) {
        auto& f = e_.pied[k];
        const float y = 2 * .69314718f / .025f, j0 = f.poids - charge[k], j1 = f.vPoids + j0 * y, E = std::exp(-y * dt);
        f.poids = neuf ? charge[k] : charge[k] + E * (j0 + j1 * dt); f.vPoids = neuf ? 0 : E * (f.vPoids - j1 * y * dt);
    }
    auto demande = [&](float L, float doux, bool poses = false) {  // ce que les jambes qui portent demandent, à la mesure de ce qu'elles portent
        float presse = 1;
        for (int k = 0; k < 2; ++k) {
            const auto& f = e_.pied[k];
            const Vec3 d = f.vu.p - (H + e_.vol + s.q[0] * (corps_.lien[9 + 7 * k] - corps_.lien[0])); const float p2 = d.GetX() * d.GetX() + d.GetZ() * d.GetZ();
            const float m = -d.GetY() - std::sqrt(std::max(L * L - p2, .04f)), faut = m > 40 * doux ? m : doux * std::log1p(std::exp(m / doux));
            presse += std::expm1(std::min(std::clamp(f.poids, 0.f, 1.f) * (poses ? f.tenu : 1.f) * faut / doux, 80.f));
        }
        return doux * std::log(presse);
    };
    {  // il descend et remonte comme un corps qui pèse
        const float va = std::min(1.f, (e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1]) / .16f), droit = 1 - va * va * (3 - 2 * va);  // debout, ses jambes se tendent
        const float faut = demande(corps_.jambe * std::min(ALLONGE + .007f * droit, std::max(ALLONGE, .998f)), SOUPLE - std::max(SOUPLE - .0025f, 0.f) * droit);
        e_.tient = neuf ? faut : std::max(faut, faut + (e_.tient - faut) * std::exp(-dt * .69314718f / TIENT));  // il ne se relève pas entre deux appuis pour redescendre aussitôt
        const float but = e_.tient, y = 2 * .69314718f / LENT, j0 = e_.bas - but, j1 = e_.vBas + j0 * y, E = std::exp(-y * dt);
        if (neuf) { e_.bas = but; e_.vBas = 0; } else { e_.bas = but + E * (j0 + j1 * dt); e_.vBas = E * (e_.vBas - j1 * y * dt); }
        H -= Vec3(0, e_.bas, 0);
        H -= Vec3(0, demande(corps_.jambe * BOUT, NET, true), 0);  // ce qui manque encore à la jambe, à l'instant même
    }
    auto poserJambes = [&] { s.p = H - s.q[0] * corps_.lien[0];
    for (int k = 0; k < 2; ++k) {
        const int m = 9 + 7 * k; const auto& f = e_.pied[k];
        // La cheville ne tourne presque pas sur elle-même : le genou regarde du côté de la pointe du pied.
        const float libre = .8f * std::min(corps_.haut[m + 2][1], -corps_.bas[m + 2][1]), tord = plie(e_.cap + f.charniere - f.vu.lacet), porte = std::clamp(f.poids, 0.f, 1.f);
        const float x = e_.cap + f.charniere + porte * (libre * std::tanh(tord / libre) - tord);
        // Une jambe s'ouvre en douceur, jamais d'un coup sec jusqu'au bout ; celle qui porte va plus loin, le bassin s'y plie déjà.
        Vec3 d = f.vu.p - (H + s.q[0] * (corps_.lien[m] - corps_.lien[0]));
        const float n = d.Length(), a = corps_.jambe * (LIBRE + (PORTE - LIBRE) * porte * f.tenu), g = corps_.jambe * DROITE - a;
        if (n > a) d *= (a + g * (1 - std::exp((a - n) / g))) / n;
        jambe(corps_.lien[m + 1] - corps_.lien[m], corps_.lien[m + 2] - corps_.lien[m + 1], d, Vec3(std::sin(x), 0, std::cos(x)), s.q[m], s.q[m + 1]);
        s.q[m + 2] = incline(f.pente) * lacet(f.vu.lacet) * penche(f.vu.tangage) * Quat(std::sin(.5f * f.vu.roulis), 0, 0, std::cos(.5f * f.vu.roulis));
        // En l'air, une cheville reste dans ses butées : elle s'en approche sans jamais y taper.
        const Quat t = s.q[m + 1].Conjugated() * s.q[m + 2];
        const float dedans = std::max(t.GetW() * t.GetW() + t.GetY() * t.GetY(), 1e-6f);
        const float av[3] = {2 * std::atan2(t.GetX() * t.GetW() + t.GetY() * t.GetZ(), dedans), 2 * std::atan2(t.GetY(), t.GetW()), 2 * std::atan2(t.GetZ() * t.GetW() - t.GetX() * t.GetY(), dedans)};
        float ap[3]; const float butee = (1 - porte) * (1 - porte) * (1 - porte) * (1 - porte);  // dès qu'il touche, c'est le sol qui tient son angle
        for (int i = 0; i < 3; ++i) {
            const float v = plie(av[i]), l = corps_.bas[m + 2][i], h = corps_.haut[m + 2][i];
            ap[i] = v + butee * (borner(v, l, h, .4f * std::min(h, -l)) - v);
        }
        const float bx = std::tan(.5f * std::clamp(ap[0], -1.5f, 1.5f)), bz = std::tan(.5f * std::clamp(ap[2], -1.5f, 1.5f));
        s.q[m + 2] = s.q[m + 1] * Quat(bx, 0, bz, 1).Normalized() * Quat(0, std::sin(.5f * ap[1]), 0, std::cos(.5f * ap[1]));
    } };
    // Quand aucun pied ne porte, il tombe et rien d'autre : c'est le corps qui suit sa chute, et l'écart se résorbe dès qu'un pied porte.
    const float dans = std::max(0.f, std::min(e_.pied[0].duree - e_.pied[0].depuis, e_.pied[1].duree - e_.pied[1].depuis));  // l'autre pied touche dans ce temps ; pris en marchant, il ne s'envole que s'il en a l'élan
    const bool vole = e_.vole = !neuf && !(P.clips[e_.clip].qui & 16) && !e_.pied[0].pose && !e_.pied[1].pose && (e_.vole || ((courue || e_.vG.GetY() * dans - 4.9f * dans * dans > -.03f) && e_.vit[0] * e_.vit[0] + e_.vit[1] * e_.vit[1] > 2.25f));
    if (neuf) e_.vol = e_.vVol = e_.aVol = Vec3::sZero();
    else if (!vole) {  // la jambe qui reçoit se charge peu à peu : la force part de ce qu'elle était en l'air
        const float y = RATTRAPE, E = std::exp(-y * dt); const Vec3 x = e_.vol, v = e_.vVol + y * x, a = .5f * (e_.aVol + 2 * y * e_.vVol + y * y * x);
        e_.vol = E * (x + dt * (v + dt * a)); e_.vVol = E * (v + 2 * dt * a) - y * e_.vol; e_.aVol = E * 2 * a - 2 * y * e_.vVol - y * y * e_.vol;
    }
    H += e_.vol;
    poserJambes();
    Vec3 G = centre(s);
    if (vole) {
        const float n = e_.vol.Length(); Vec3 a(0, -9.81f, 0); if (n > .04f) a -= e_.vol * ((n - .04f) / n * 400);
        const Vec3 v = e_.vG + a * dt, but = e_.G + v * dt, d0 = e_.vol;
        for (int i = 0; i < 2; ++i) { const Vec3 d = (but - G) * 1.2f; H += d; e_.vol += d; poserJambes(); G = centre(s); }
        const Vec3 w = (e_.vol - d0) / dt; Vec3 c = (w - e_.vVol) / dt; if (const float n = c.Length(); n > 20) c *= 20 / n;
        e_.aVol += (c - e_.aVol) * .2f; e_.vVol = w; e_.vG = v;
    } else e_.vG = neuf ? Vec3::sZero() : (G - e_.G) / dt;
    e_.G = G;
    if (corps_.baton.LengthSq() > 0 && P.clips[e_.clip].qui & 16) appuyer(dt, neuf, c, s);
    // Une main qui ne tient rien ne se tient pas : elle pend au poignet de ce que son poids tire, et suit l'avant-bras avec un léger retard.
    for (int k = 0; k < 2; ++k) if (const int m = 8 + 7 * k; !(k && corps_.baton.LengthSq() > 0 && P.clips[e_.clip].qui & 16)) {
        const Vec3 d = s.q[m - 1] * (corps_.lien[m] - corps_.lien[m - 1]).Normalized(); auto& w = e_.mou[k];
        const Quat but = tour(d.Cross(-Vec3::sAxisY()) * PEND) * s.q[m - 1];
        if (neuf) { s.q[m] = sortie_.q[m]; w = sortie_.w[m]; continue; }
        const float y = 2 / TRAINE, E = std::exp(-y * dt); const Vec3 j0 = angle(sortie_.q[m] * but.Conjugated()), j1 = w + j0 * y;
        s.q[m] = tour(E * (j0 + j1 * dt)) * but; w = E * (w - j1 * y * dt);
    }
    for (int m = 0; m < 19; ++m) { s.q[m] = s.q[m].Normalized(); s.w[m] = neuf ? Vec3::sZero() : angle(s.q[m] * sortie_.q[m].Conjugated()) / dt; }
    s.v = neuf ? sortie_.v : (s.p - sortie_.p) / dt;
    sortie_ = s;
    for (int j = 0; j < 2; ++j) e_.loin[j] = posent ? ecarts[2 * j] / posent : 0;
}

// Le bâton : son bout va où le menait celui de l'acteur et ne bouge plus une fois posé ; la main, l'avant-bras et le bras s'y plient.
void Demarche::appuyer(float dt, bool neuf, const Vue& c, PoseAllure& s) {
    auto& b = e_.canne;
    const float R = e_.rythme, S = e_.foulee; float rst; const bool porte = appui(e_.clip, false, 2, e_.t, rst);
    const Vec3 l = deLacet(e_.cap, Vec3(c.c[56] * S, 0, c.c[58] * S));
    Vec3 A = l + Vec3(e_.x, c.c[57], e_.z); A += Vec3(0, terrain(A.GetX(), A.GetZ()), 0);
    const Vec3 vA = deLacet(e_.cap, Vec3(c.d[56] * S, c.d[57], c.d[58] * S) * R) + Vec3(e_.vit[0], 0, e_.vit[1]) + Vec3(0, e_.tourne, 0).Cross(l);
    const float file = b.vv.GetX() * b.vv.GetX() + b.vv.GetZ() * b.vv.GetZ();
    A += Vec3(0, .025f * file / (file + 1), 0);  // il ne racle pas
    b.depuis += dt;
    if (b.pose ? !porte : b.raccord) { b.pose = false; b.lieu = {b.vu + b.vv * dt - A, b.vv - vA}; b.depuis = 0; b.duree = porte ? .2f : std::clamp(rst / (prises_->hz * R), .15f, .5f); }
    else if (!b.pose && porte && b.depuis >= b.duree) {
        b.pose = true; b.x = b.vu.GetX() + .02f * b.vv.GetX(); b.z = b.vu.GetZ() + .02f * b.vv.GetZ();
        b.lieu = {b.vu + b.vv * dt - Vec3(b.x, terrain(b.x, b.z), b.z), b.vv}; b.depuis = 0; b.duree = .06f;
    }
    b.raccord = false;
    Vec3 T = (b.pose ? Vec3(b.x, terrain(b.x, b.z), b.z) : A) + reste(b.lieu.o, b.lieu.v, b.depuis, b.duree);
    if (const float sol = terrain(T.GetX(), T.GetZ()), x = (T.GetY() - sol) / .004f; x < 200) T.SetY(sol + .004f * ((x > 20 ? x : std::log1p(std::exp(x))) - .69314718f / (1 + .06f * std::max(x, 0.f) * std::max(x, 0.f))));
    b.vv = neuf ? Vec3::sZero() : (T - b.vu) / dt; b.vu = T;

    const Vec3* L = corps_.lien; const float long_ = corps_.baton.Length();
    const Vec3 epaule = s.p + s.q[0] * L[1] + s.q[1] * (L[2] - L[1]) + s.q[2] * (L[12] - L[2]) + s.q[12] * (L[13] - L[12]);
    const Vec3 main = epaule + s.q[13] * (L[14] - L[13]) + s.q[14] * (L[15] - L[14]);
    const float bras = (L[14] - L[13]).Length() + (L[15] - L[14]).Length(), a = .96f * bras, g = .035f * bras;
    const Vec3 u = corps_.baton / long_, axe = s.q[13].RotateAxisZ();
    // Plus loin que le bras et le bâton n'atteignent, le bout quitte le sol et suit.
    {
        const Vec3 av = (L[15] - L[14]).Normalized(); const float droit = plie(std::atan2(av.GetY(), av.GetX()) - std::atan2(u.GetY(), u.GetX()));
        const float portee = (av * bras + penche(std::clamp(droit, corps_.bas[15][2] + .05f, corps_.haut[15][2] - .05f)) * corps_.baton).Length(), g1 = .035f * portee, a1 = .955f * portee;
        const Vec3 l1 = T - epaule; if (const float n = l1.Length(); n > a1) T = epaule + l1 * ((a1 + g1 * (1 - std::exp((a1 - n) / g1))) / n);
    }
    Vec3 d = T + (main - T).Normalized() * long_ - epaule + Vec3(0, b.monte, 0);
    if (const float n = d.Length(); n > a) d *= (a + g * (1 - std::exp((a - n) / g))) / n;
    const Quat libre[3] = {s.q[13], s.q[14], s.q[15]};
    jambe(L[14] - L[13], L[15] - L[14], d, axe, s.q[13], s.q[14], 1);
    // L'avant-bras tourne et le poignet plie : à eux deux ils pointent le bâton où il faut.
    const Vec3 e = s.q[14].Conjugated() * (T - epaule - d).Normalized();
    const float r = std::hypot(u.GetX(), u.GetY()), z0 = -PI - std::asin(std::clamp(e.GetY() / r, -1.f, 1.f)) - std::atan2(u.GetY(), u.GetX());
    auto suivre = [&](float& x, float& w, float but, float demi) { const float k = 2 * .69314718f / demi, j0 = x - but, j1 = w + j0 * k, E = std::exp(-k * dt); x = but + E * (j0 + j1 * dt); w = E * (w - j1 * k * dt); };
    const float zv = borner(plie(z0), corps_.bas[15][2], corps_.haut[15][2], .1f);
    if (neuf) { b.pli = zv; b.vPli = 0; } else suivre(b.pli, b.vPli, zv, .012f);
    const float z = b.pli; const Vec3 v = penche(z) * u;
    const float y0 = std::atan2(-e.GetZ(), e.GetX()) - std::atan2(-v.GetZ(), v.GetX());
    // Hors de ses butées, l'avant-bras revient vers le milieu à mesure que la cible passe derrière : il ne saute pas de l'une à l'autre.
    const float mi = .5f * (corps_.bas[14][1] + corps_.haut[14][1]), demi = .5f * (corps_.haut[14][1] - corps_.bas[14][1]), ec = plie(y0 - mi), hors = std::max(0.f, std::fabs(ec) - demi) / (PI - demi);
    const float y = mi + borner(std::clamp(ec, -demi, demi) * (1 - hors * hors * (3 - 2 * hors)), -demi, demi, .2f);
    if (neuf) { b.tord = y; b.vTord = 0; } else suivre(b.tord, b.vTord, b.tord + (y - b.tord) * std::min(1.f, (e.GetX() * e.GetX() + e.GetZ() * e.GetZ()) / .16f), .035f);  // bâton dans l'axe du bras : tourner n'y change rien
    s.q[14] = s.q[14] * lacet(b.tord); s.q[15] = s.q[14] * penche(z);
    // Un poignet au bout de sa course : c'est la main qui monte ou descend, le bout garde sa hauteur.
    if (!neuf) suivre(b.monte, b.vMonte, std::clamp(b.monte + (T - epaule - d - s.q[15] * corps_.baton).GetY(), -.12f, .12f), .05f);
    // Au départ, le bras rejoint son bâton sans à-coup.
    if (e_.reveil > 0) {
        const float x = 1 - e_.reveil / DEPART, p = x * x * x * (10 - x * (15 - 6 * x));
        const Quat a1 = libre[0].SLERP(s.q[13], p), b0 = libre[0].Conjugated() * libre[1], b1 = s.q[13].Conjugated() * s.q[14], c0 = libre[1].Conjugated() * libre[2], c1 = s.q[14].Conjugated() * s.q[15];
        s.q[13] = a1; s.q[14] = a1 * b0.SLERP(b1, p); s.q[15] = s.q[14] * c0.SLERP(c1, p);
    }
}
}  // namespace sm
