#include "Siege.hpp"
#include <algorithm>
#include <cmath>

namespace ep {
namespace {
constexpr float PI = 3.14159265f;
Quat lacet(float a) { return Quat::sRotation(Vec3::sAxisY(), a); }
float doux(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
struct Boite { Vec3 a = Vec3::sReplicate(1e9f), b = Vec3::sReplicate(-1e9f); int morceau = -1; };
Boite piece(const sm::Actif& v, const std::string& id) {
    Boite r; for (size_t i = 0; i < v.morceaux.size(); ++i) if (v.pieces[size_t(v.morceaux[i].piece)].id == id) { if (r.morceau < 0) r.morceau = int(i); for (auto& q : v.morceaux[i].coque) { const Vec3 p(q[0], q[1], q[2]); r.a = Vec3::sMin(r.a, p); r.b = Vec3::sMax(r.b, p); } }
    return r;
}
int ouvre(const sm::Actif& v, const std::string& id) { for (size_t i = 0; i < v.ouvertures.size(); ++i) if (v.ouvertures[i].id == id) return int(i); return -1; }
// Les sièges de la cabine du camion, d'où viennent ses deux postures : milieu du devant de l'assise, et le plancher.
constexpr float ASSISE = 1.52f, PLANCHER = 1.13f;
}  // namespace

bool Siege::lire(const Moule& m, const sm::Actif& v, Place place, int rang, Siege& s) {
    if (!m.assis) return false;
    const auto& L = m.corps.lien; const Boite sol = piece(v, "cabine-plancher"); if (sol.morceau < 0) return false;
    const bool chauffeur = place == Place::Conducteur; s = {}; s.volant = chauffeur;
    const auto& P = chauffeur ? m.volant : m.passager; Repere T; float plancher = sol.b.GetY(), assise = 0;
    if (place == Place::Banc) {
        s.cote = rang % 2 ? -1.f : 1.f; const Boite b = piece(v, s.cote > 0 ? "benne-banc-droit" : "benne-banc-gauche"), f = piece(v, "benne-fond-6"); if (b.morceau < 0 || f.morceau < 0) return false;
        s.banc = true; s.assise = b.morceau; plancher = f.b.GetY(); assise = b.b.GetY(); s.ouverture = ouvre(v, "benne-abaisser-hayon");
        const float x = b.a.GetX() + .55f + .75f * float(rang / 2); T.q = lacet(s.cote * PI / 2);  // dos à la ridelle
        T.p = Vec3(x, assise, s.cote * (b.a.GetZ() + b.b.GetZ() > 0 ? 1.f : 1.f) * .84f) - T.q * Vec3(-1.70f, ASSISE, .43f);
    } else {
        const Boite b = piece(v, chauffeur ? "interieur-assise-conducteur-toile" : "interieur-assise-passagers-toile"); if (b.morceau < 0) return false;
        s.assise = b.morceau; s.cote = b.a.GetZ() + b.b.GetZ() < 0 ? -1.f : 1.f; assise = b.b.GetY(); s.ouverture = ouvre(v, s.cote < 0 ? "cabine-porte-gauche" : "cabine-porte-droit");
        T.p = Vec3(b.b.GetX() + 1.42f, assise - ASSISE, .5f * (b.a.GetZ() + b.b.GetZ()) - (chauffeur ? -.54f : .435f));
        const Boite w = piece(v, "commandes-volant"); if (chauffeur && w.morceau >= 0) T.p = Vec3(.5f * (w.a.GetX() + w.b.GetX()) + 1.38f, .5f * (w.a.GetY() + w.b.GetY()) - 1.81f, .5f * (w.a.GetZ() + w.b.GetZ()) + .517f);
    }
    for (int i = 0; i < 19; ++i) s.os[size_t(i)] = T * P[size_t(i)];
    // Il regarde la route, ou ceux d'en face, pas ses genoux.
    { const Vec3 x = s.os[4].q * Vec3::sAxisX(); const Quat leve = Quat::sIdentity().SLERP(Quat::sFromTo(x, Vec3(x.GetX(), 0, x.GetZ()).Normalized()), chauffeur ? .60f : .50f); auto tourne = [&](int i, Quat q) { s.os[size_t(i)].q = q.Normalized(); s.os[size_t(i)].p = s.os[size_t(i - 1)] * L[i] - s.os[size_t(i)].q * L[i]; }; tourne(3, Quat::sIdentity().SLERP(leve, .45f) * s.os[3].q); tourne(4, leve * s.os[4].q); }
    // Ses pieds sont à plat sur le plancher d'ici.
    Attitude a; a.hanches = s.os[0] * L[0]; a.bassin = s.os[0].q; a.buste = s.os[2].q; a.tete = s.os[4].q;
    for (int k = 0; k < 2; ++k) { const int f = k ? 18 : 11; a.cheville[k] = s.os[size_t(f)] * L[f]; a.pied[k] = s.os[size_t(f)].q; a.cheville[k] += Vec3(0, (plancher - PLANCHER) - T.p.GetY(), 0); }
    const auto pose = dresser(m, a); for (int i : {9, 10, 11, 16, 17, 18}) s.os[size_t(i)] = pose[size_t(i)];
    // L'arme du conducteur : debout entre les deux sièges, crosse au plancher.
    s.arme.q = lacet(PI / 2) * Quat::sRotation(Vec3::sAxisZ(), PI / 2 - .10f); s.arme.p = Vec3(sol.a.GetX() * .4f + sol.b.GetX() * .6f - .30f, plancher + .02f, -.10f) - s.arme.q * m.crosse;

    // La descente.
    const Vec3 h0 = a.hanches; const float c = s.cote, cheville = .082f + m.semelle, bord = sol.b.GetZ(); const auto capDe = [](Quat q) { const Vec3 d = q * Vec3::sAxisX(); return std::atan2(-d.GetZ(), d.GetX()); };
    const float cap0 = capDe(a.bassin); std::vector<Moment>& D = s.descente; D.push_back({0, h0, cap0, s.ouverture >= 0 && !s.banc ? .85f : .55f, {a.cheville[0], a.cheville[1]}, {0, 0}});
    // Deux pieds côte à côte devant `p`, tourné vers `cap`.
    auto pieds = [&](Moment& k, Vec3 p, float ecart) { const Vec3 g = lacet(k.cap) * Vec3(0, 0, -ecart); k.pied[0] = p + g; k.pied[1] = p - g; };
    if (!s.banc) {
        const float cap = -c * PI / 2; const Boite marche = piece(v, c > 0 ? "capot-marche-droit" : "capot-marche-gauche"); const bool haut = marche.morceau >= 0, toit = s.ouverture >= 0;  // sous un toit, il baisse la tête
        const float x = h0.GetX() + .22f; Moment k;
        k = {.45f, {x - .06f, h0.GetY() + (toit ? -.03f : .08f), c * (bord - (toit ? .42f : .38f))}, cap0 + .75f * (cap - cap0), toit ? 1.35f : .75f, {}, {.10f, .10f}}; pieds(k, {x, plancher + cheville + .03f, c * (bord - .02f)}, .10f); D.push_back(k);
        const float y1 = haut ? marche.b.GetY() : plancher, z1 = haut ? .5f * (std::fabs(marche.a.GetZ()) + std::fabs(marche.b.GetZ())) : bord - .02f;
        k = {.90f, {x, y1 + (toit ? .60f : .66f), c * (z1 - .16f)}, cap, toit ? .95f : .70f, {}, {.08f, .08f}}; pieds(k, {x, y1 + cheville, c * z1}, .11f); D.push_back(k);
        k = {1.12f, {x, y1 + (toit ? .74f : .80f), c * (z1 + .18f)}, cap, .45f, {}, {0, 0}}; pieds(k, {x, y1 + cheville + .05f, c * (z1 + .06f)}, .11f); D.push_back(k); s.vide = 1.12f;
        const float z2 = z1 + .72f, chute = std::sqrt(2 * std::max(.05f, y1 + .02f) / 9.81f); const float t = 1.12f + chute;
        k = {t, {x, .78f, c * (z2 - .06f)}, cap, .35f, {}, {0, 0}}; pieds(k, {x, cheville, c * z2}, .13f); D.push_back(k);
        k.t = t + .15f; k.hanches = {x, .60f, c * z2}; k.penche = .55f; D.push_back(k);
        k.t = t + .75f; k.hanches = {x, L[0].GetY() + m.semelle - .02f, c * z2}; k.penche = .02f; D.push_back(k);
    } else {
        // Il se lève courbé sous la bâche, va au bout du hayon, s'y assied une main posée, sort ses jambes et se laisse tomber.
        const Boite hayon = piece(v, "benne-hayon"), coiffe = piece(v, "benne-coiffe-hayon"); const float cap = c * PI, bout = hayon.morceau >= 0 ? hayon.b.GetX() : -5.68f, large = hayon.morceau < 0 ? 0 : (coiffe.morceau >= 0 ? coiffe.b.GetY() : hayon.b.GetY()) - hayon.a.GetY();
        const float bord = bout - .03f - large, sur = plancher + (large > 0 ? .035f : 0), z = c * .42f, vite = 1 + (rang % 3 == 1 ? .14f : rang % 3 == 2 ? -.07f : 0), fin = bord + .17f; float x = h0.GetX(), t = .60f * vite; Moment k;
        const auto pas = [&](float x_) { return (x_ < bout + .06f ? sur : plancher) + cheville; };
        k = {t, {x, plancher + .60f, z}, cap0 + .8f * (cap - cap0), 1.20f, {}, {.06f, .06f}}; pieds(k, {x, plancher + cheville, z}, .10f); D.push_back(k);
        for (int n = rang; x - fin > .02f; ++n) {
            const float va = std::min(.46f, x - fin); x -= va; t += .36f * vite; const int p = n & 1; const float sort = doux((bout + .15f - x) / .45f);  // le rideau roulé, au bout, est bas ; passé dessous, il se redresse
            k.t = t; k.cap = cap; k.penche = 1.22f - .50f * sort; k.hanches = {x + .16f, plancher + .60f + .12f * sort, z};
            const Vec3 g = lacet(cap) * Vec3(0, 0, p ? .10f : -.10f); k.pied[p] = Vec3(x, pas(x), z) + g; k.leve[p] = .08f; k.leve[1 - p] = 0; D.push_back(k);
        }
        const Vec3 cuir = lacet(cap) * Vec3(0, 0, -.31f); const int p = 1;  // sa main gauche est au bord, son pied droit sort le premier
        const auto sorti = [&](int e, float av, float bas) { return Vec3(bord - av, sur - bas, z) + lacet(cap) * Vec3(0, 0, e ? .12f : -.12f); };
        k.main = Vec3(bord + .10f, sur, z) + cuir; k.tient = 1; k.leve[0] = k.leve[1] = 0;
        t += .44f * vite; k.t = t; k.hanches = {bord + .20f, sur + .24f, z}; k.penche = .72f; k.pied[p] = sorti(p, .24f, .04f); k.leve[p] = .10f; D.push_back(k);
        t += .30f * vite; k.t = t; k.hanches = {bord + .13f, sur + .13f, z}; k.penche = .50f; k.pied[p] = sorti(p, .30f, .30f); k.leve[p] = 0; k.pied[1 - p] = sorti(1 - p, .27f, .08f); k.leve[1 - p] = .12f; D.push_back(k);
        t += .22f * vite; k.t = t; k.hanches = {bord - .02f, sur + .13f, z}; k.penche = .62f; k.pied[1 - p] = sorti(1 - p, .32f, .34f); k.pied[p] = sorti(p, .36f, .37f); k.leve[1 - p] = 0; D.push_back(k);
        t += .12f; k.t = t; k.hanches = {bord - .16f, sur + .12f, z}; k.penche = .52f; k.pied[1 - p] = sorti(1 - p, .40f, .42f); k.pied[p] = sorti(p, .44f, .44f); k.tient = .5f; D.push_back(k); s.vide = t;
        const float h = sur + .12f, bas = .80f; t += std::sqrt(2 * (h - bas) / 9.81f); k = {t, {bord - .62f, bas, z}, cap, .30f, {}, {0, 0}}; pieds(k, {bord - .62f, cheville, z}, .14f); k.pied[p] += Vec3(-.12f, 0, 0); D.push_back(k);
        k.t = t + .17f; k.hanches = {bord - .70f, .52f, z}; k.penche = .70f; D.push_back(k);
        k.t = t + .36f; k.hanches = {bord - .70f, .56f, z}; k.penche = .58f; D.push_back(k);
        k.t = t + .85f; k.hanches = {bord - .68f, L[0].GetY() + m.semelle - .03f, z}; k.penche = .04f; D.push_back(k);
    }
    return true;
}

std::array<Repere, 19> Siege::descendre(const Moule& m, float t, Vec3* main, float* tient) const {
    const auto& D = descente; size_t i = 0; while (i + 2 < D.size() && t > D[i + 1].t) ++i;
    const Moment &a = D[i], &b = D[i + 1]; const float T = b.t - a.t, u = std::clamp((t - a.t) / T, 0.f, 1.f), w = doux(u);
    // Ses hanches passent par chaque moment sans à-coup ; ses pieds vont de l'un à l'autre.
    auto pente = [&](size_t k) { return k == 0 || k + 1 >= D.size() ? Vec3::sZero() : Vec3((D[k + 1].hanches - D[k - 1].hanches) / (D[k + 1].t - D[k - 1].t)); };
    const float u2 = u * u, u3 = u2 * u; Vec3 h = (2 * u3 - 3 * u2 + 1) * a.hanches + (u3 - 2 * u2 + u) * T * pente(i) + (3 * u2 - 2 * u3) * b.hanches + (u3 - u2) * T * pente(i + 1);
    const bool vole = a.t >= vide - 1e-4f && a.t < vide + .01f; const float cap = a.cap + w * (b.cap - a.cap), penche = a.penche + w * (b.penche - a.penche);
    if (vole) h.SetY(a.hanches.GetY() + u * u * (b.hanches.GetY() - a.hanches.GetY()));  // il tombe, rien d'autre
    if (main) *main = (a.tient > 0 ? a.main : b.main), *tient = a.tient + w * (b.tient - a.tient);
    Attitude o; o.hanches = h; o.bassin = lacet(cap) * Quat::sRotation(Vec3::sAxisZ(), -.45f * penche); o.buste = lacet(cap) * Quat::sRotation(Vec3::sAxisZ(), -penche); o.tete = lacet(cap) * Quat::sRotation(Vec3::sAxisZ(), -.35f * penche - 1.2f * std::max(0.f, penche - .7f));
    for (int k = 0; k < 2; ++k) {
        Vec3 p = a.pied[k] + (vole ? u : w) * (b.pied[k] - a.pied[k]); if (vole) p.SetY(a.pied[k].GetY() + u * u * (b.pied[k].GetY() - a.pied[k].GetY()));
        o.cheville[k] = p + Vec3(0, b.leve[k] * std::sin(PI * u), 0); o.pied[k] = lacet(cap + (k ? -.12f : .12f)) * Quat::sRotation(Vec3::sAxisZ(), vole ? -.45f * std::sin(PI * u) : 0);
    }
    auto r = dresser(m, o);
    if (i == 0) {  // il quitte sa posture d'assis
        std::array<Repere, 19> q; const auto& L = m.corps.lien; static constexpr int PERES[19] = {-1, 0, 1, 2, 3, 2, 5, 6, 7, 0, 9, 10, 2, 12, 13, 14, 0, 16, 17};
        for (int k = 0; k < 19; ++k) { q[size_t(k)] = mele(os[size_t(k)], r[size_t(k)], w); if (k) q[size_t(k)].p = q[size_t(PERES[k])] * L[k] - q[size_t(k)].q * L[k]; else q[0].p = (1 - w) * (os[0] * L[0]) + w * (r[0] * L[0]) - q[0].q * L[0]; }
        return q;
    }
    return r;
}
}  // namespace ep
