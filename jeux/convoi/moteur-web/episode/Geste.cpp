#include "Geste.hpp"
#include "Decor.hpp"
#include "Soldats.hpp"
#include <algorithm>
#include <cmath>

namespace ep {
namespace {
constexpr int PERES[19] = {-1, 0, 1, 2, 3, 2, 5, 6, 7, 0, 9, 10, 2, 12, 13, 14, 0, 16, 17};
constexpr float PI = 3.14159265f;
float plie(float a) { return std::remainder(a, 2 * PI); }
float doux(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
Quat lacet(float a) { return Quat::sRotation(Vec3::sAxisY(), a); }
Quat tangage(float a) { return Quat::sRotation(Vec3::sAxisZ(), a); }  // positif : le nez se lève
float azimut(Vec3 d) { return std::atan2(-d.GetZ(), d.GetX()); }
float hauteur(Vec3 d) { return std::atan2(d.GetY(), std::hypot(d.GetX(), d.GetZ())); }
// La rotation qui mène le plan (d, n) sur le plan (e, m).
Quat porter(Vec3 d, Vec3 n, Vec3 e, Vec3 m) {
    auto base = [](Vec3 x, Vec3 z) { x = x.Normalized(); const Vec3 y = z.Cross(x).NormalizedOr(x.GetNormalizedPerpendicular()); return JPH::Mat44(JPH::Vec4(x, 0), JPH::Vec4(y, 0), JPH::Vec4(x.Cross(y), 0), JPH::Vec4(0, 0, 0, 1)).GetQuaternion(); };
    return (base(e, m) * base(d, n).Conjugated()).Normalized();
}
Quat porter2(Vec3 os, Vec3 vers, Vec3 axe) { return porter(os, Vec3::sAxisZ(), vers, axe); }  // l'os au repos, dont le genou plie autour de Z
Quat glisse(Quat a, Quat b, float w) { return a.SLERP(a.Dot(b) < 0 ? -b : b, w).Normalized(); }
}  // namespace

Repere repere(const sm::Pose& p) { return {Vec3(p.p[0], p.p[1], p.p[2]), Quat(p.q[0], p.q[1], p.q[2], p.q[3]).Normalized()}; }
sm::Pose pose(const Repere& r) { return {{r.p.GetX(), r.p.GetY(), r.p.GetZ()}, {r.q.GetX(), r.q.GetY(), r.q.GetZ(), r.q.GetW()}}; }
Repere mele(const Repere& a, const Repere& b, float w) { return {a.p + w * (b.p - a.p), glisse(a.q, b.q, w)}; }

void Ressort::vers(float but, float w, float dt, float vmax) {  // critique, exact quel que soit le pas
    const float e = x - but, c = v + w * e, k = std::exp(-w * dt); const float x0 = x; x = but + (e + c * dt) * k; v = (v - w * c * dt) * k;
    if (std::fabs(x - x0) > vmax * dt) { v = std::copysign(vmax, x - x0); x = x0 + v * dt; }
}
void Ressort::angle(float but, float w, float dt, float vmax) { vers(x + plie(but - x), w, dt, vmax); }

std::shared_ptr<Moule> Moule::lire(const sm::Actif& s, const sm::Actif& a, std::shared_ptr<const sm::Prises> P) {
    auto m = std::make_shared<Moule>(); m->prises = std::move(P); m->corps = sm::Demarche::Corps::lire(s);
    int vus = 0;
    for (auto& [nom, l] : {std::pair<std::string, Prise*>{a.id + "-repos", &m->repos}, {a.id + "-joue", &m->joue}})
        for (auto& p : s.postures) if (p.nom == nom && p.segments.size() >= 19) { for (int i = 0; i < 19; ++i) l->os[i] = repere(p.segments[i]); l->arme = repere(p.place); ++vus; }
    if (vus != 2 || !m->prises) return nullptr;
    int cabine = 0;
    for (auto& p : s.postures) if (p.segments.size() >= 19) {
        auto prendre = [&](std::array<Repere, 19>& l) { for (int i = 0; i < 19; ++i) l[size_t(i)] = repere(p.segments[size_t(i)]); };
        if (p.appui == "fusil-sniper" && (p.nom == "couche" || p.nom == "fusil-sniper-couche")) prendre(m->couche), m->armeCouche = repere(p.place), m->allonge = true;
        if (p.nom == "volant") prendre(m->volant), ++cabine;
        if (p.nom == "passager") prendre(m->passager), ++cabine;
    }
    m->assis = cabine == 2;
    float x = 1e9f, haut = 0; int n = 0;
    for (auto& k : a.morceaux) for (auto& q : k.coque) x = std::min(x, q[0]);
    for (auto& k : a.morceaux) for (auto& q : k.coque) if (q[0] < x + .02f) haut += q[1], ++n;
    { Vec3 c = Vec3::sZero(); int k = 0; for (auto& x : a.morceaux) if (a.pieces[size_t(x.piece)].id.find("chargeur") != std::string::npos) for (auto& q : x.coque) c += Vec3(q[0], q[1], q[2]), ++k; m->chargeur = k ? c / float(k) : m->repos.arme.inverse() * (m->repos.os[8] * m->corps.lien[8]); }
    { float b = 1e9f; for (int i : {11, 18}) for (auto& q : s.morceaux[size_t(i)].coque) b = std::min(b, (m->repos.os[size_t(i)] * Vec3(q[0], q[1], q[2])).GetY()); m->semelle = std::clamp(b, 0.f, .06f); }
    m->crosse = Vec3(x, n ? haut / n : 0, 0);
    return m;
}

void Geste::commencer(std::shared_ptr<const Moule> m, const std::array<Repere, 19>& la, float cap, const Relief* sol) {
    m_ = std::move(m); os_ = la; relief_ = sol && *sol ? sol : nullptr; if (relief_) demarche_.sol([](const void* f, float x, float z) { return (*static_cast<const Relief*>(f))(x, z); }, relief_);
    base_.p = la[0].p - Vec3(0, m_->semelle, 0); base_.v = Vec3::sZero(); for (int i = 0; i < 19; ++i) base_.q[i] = la[i].q, base_.w[i] = Vec3::sZero();
    base_.appui[0] = base_.appui[1] = Vec3::sZero();
    demarche_.commencer(m_->prises, m_->corps, base_, cap); demarche_.decoller(true);
    { const Vec3 g = la[0].p; alea_ = uint32_t(int(g.GetX() * 97)) * 73856093u ^ uint32_t(int(g.GetZ() * 89)) * 19349663u ^ uint32_t(int(cap * 1000) + 7919); for (int i = 0; i < 4; ++i) hasard(); }
    az_.x = cap; face_ = cap; avant_ = la[0] * m_->corps.lien[0]; arme_ = la[2] * (m_->repos.os[2].inverse() * m_->repos.arme);
}

void Geste::placer(int m, Quat q) {
    const int p = PERES[m]; const Vec3 l = m_->corps.lien[m];
    if (q.Dot(os_[p].q) < 0) q = -q;  // même signe que son père : la peau mêle les deux
    os_[m].q = q.Normalized(); os_[m].p = os_[p] * l - os_[m].q * l;
}

constexpr float TOURNE = .07f;  // rad par pas : ce que son coude tourne au plus autour de la ligne de l'épaule à la main, à plat ventre
// L'épaule est placée, la main sait où elle doit être : le coude tombe où la posture de sa fiche le met.
void Geste::bras(int e, const Repere& main, float w, Vec3 coude) {
    const auto& L = m_->corps.lien; const int b = e + 1, c = e + 2, h = e + 3;
    const Vec3 S = os_[e] * L[b]; Vec3 W = main * L[h]; const float u = (L[c] - L[b]).Length(), v = (L[h] - L[c]).Length();
    Vec3 d = W - S; float r = d.Length(); const float R = std::min(r, .998f * (u + v)); if (r > R) { etire_ = std::max(etire_, r - R); W = S + d * (R / r); } d = d.NormalizedOr(Vec3::sAxisX());
    auto creux = [&](const Moule::Prise& P, Vec3& D, Vec3& C) { D = (P.os[h] * L[h] - P.os[b] * L[b]); const Vec3 x = P.os[c] * L[c] - P.os[b] * L[b]; const Vec3 k = x - D * (x.Dot(D) / D.LengthSq()); const Quat i = P.os[2].q.Conjugated(); D = i * D; C = (i * k).Normalized(); };
    Vec3 D0, C0, D1, C1; creux(m_->repos, D0, C0); creux(m_->joue, D1, C1);
    // Le coude reste du même côté quand la ligne de l'épaule à la main tourne.
    const Vec3 dT = os_[2].q.Conjugated() * d; auto suit = [&](Vec3 D, Vec3 C) { return Quat::sFromTo(D.Normalized(), dT) * C; };
    const Vec3 terre = (-Vec3::sAxisY() + (e == 5 ? -.35f : .55f) * (os_[4].q * Vec3::sAxisZ()));  // à plat ventre, ses coudes sont au sol
    Vec3 cote = os_[2].q * ((1 - w) * suit(D0, C0) + w * suit(D1, C1)); cote = cote + doux(ventre_) * (terre - cote); cote = (cote - d * cote.Dot(d)).NormalizedOr(-Vec3::sAxisY());
    if (const float part = coude.Length(); part > 0) {  // depuis où il était au pas d'avant : par le plus court, il changeait de côté d'un coup
        auto plan = [&](Vec3 k) { k = os_[2].q * k; return (k - d * k.Dot(d)).NormalizedOr(cote); }; const Vec3 a = plan(tournait_[e == 12]), o = plan(coude);
        cote = Quat::sRotation(d, std::clamp(std::atan2(d.Dot(a.Cross(o)), a.Dot(o)), -part, part)) * a;
    }
    const float x = (R * R + u * u - v * v) / (2 * R), y = std::sqrt(std::max(0.f, u * u - x * x)); Vec3 K = S + d * x + cote * y;
    // Ses coudes reposent sur la terre, écartés, pas dedans. why: le droit y entrait de quinze centimètres ; tué, tout son corps sautait d'autant pour en sortir
    if (float& part = coude_[e == 12]; ventre_ > 0 || part > 0) {  // il s'écarte et revient en un tiers de seconde
        const Vec3 c0 = cote; Vec3 o = (e == 5 ? -1.f : 1.f) * (os_[2].q * Vec3::sAxisZ()); o.SetY(0); o = o.NormalizedOr(Vec3::sAxisZ()) + .5f * Vec3::sAxisY(); o = (o - d * o.Dot(d)).NormalizedOr(c0);
        auto dedans = [&](float m) { cote = ((1 - m) * c0 + m * o).NormalizedOr(o); K = S + d * x + cote * y; return K.GetY() < this->terre(K) + .055f; };
        float bas = 0, haut = 1; if (ventre_ <= 0 || !dedans(0)) haut = 0; else for (int k = 0; k < 10; ++k) { const float m = .5f * (bas + haut); (dedans(m) ? bas : haut) = m; }
        part += std::clamp(haut - part, -.05f, .05f); dedans(part);
        // why: quand sa main passe de l'arme à sa poche, son coude change de côté ; d'un coup, le bras tournait de cinquante degrés en une image
        const Vec3 a0 = os_[2].q * tournait_[e == 12]; const Vec3 a = (a0 - d * a0.Dot(d)).NormalizedOr(cote); const float t = std::atan2(d.Dot(a.Cross(cote)), a.Dot(cote));
        if (std::abs(t) > TOURNE) { cote = Quat::sRotation(d, std::copysign(TOURNE, t)) * a; K = S + d * x + cote * y; }
    }
    tournait_[e == 12] = os_[2].q.Conjugated() * cote;
    const Vec3 n = d.Cross(cote);
    auto q = [&](const Moule::Prise& P, int m, int bout, Vec3 vers) { const Vec3 ks = P.os[b] * L[b], kk = P.os[c] * L[c], kw = P.os[h] * L[h]; const Vec3 l = (kw - ks), k = kk - ks, nn = l.Cross(k - l * (k.Dot(l) / l.LengthSq())); return porter(P.os[bout] * L[bout] - P.os[m] * L[m], nn, vers, n) * P.os[m].q; };
    placer(b, glisse(q(m_->repos, b, c, K - S), q(m_->joue, b, c, K - S), w));
    placer(c, glisse(q(m_->repos, c, h, W - K), q(m_->joue, c, h, W - K), w));
    placer(h, main.q);
}

void Geste::sursauter(Vec3 e, int m) { mal_ = 0; ouMal_ = m; const Vec3 l = os_[2].q.Conjugated() * e;
    // why: chaque éclat ajoutait son coup ; une gerbe lui tordait le buste de quarante degrés en une image
    const float d[2] = {-l.GetX(), -l.GetZ()}; for (int k = 0; k < 2; ++k) secousse_[k].v = std::clamp(secousse_[k].v + .6f * d[k], -5.f, 5.f);
}

void Geste::viser(const Vec3* ou) {
    if (ou) {
        const float t = temps_ - tCible_; const Vec3 d = *ou - cible0_;
        if (!vise_ || t > .25f || d.Length() > .6f + 40 * t) suit_ = Vec3::sZero(); else if (t > 0) suit_ += .5f * (d / t - suit_);
        if (!vise_ || t > 0) tCible_ = temps_; cible0_ = cible_ = *ou;
    }
    vise_ = ou;
}

// Ce sol le laisse-t-il aller par là ? Trop raide, il prend de côté, toujours du même ; il renonce s'il ne s'approche plus.
bool Geste::passer(Vec3 ici, Vec3& vers, float& v) {
    const float fort = guide_ ? 1.3f : 1, MONTE = .78f * fort, DESCEND = .85f * fort, FLANC = .87f * fort;  // 38, 40 et 41 degrés ; en travers aussi ; pris dans un talus trop raide, il ne peut qu'en descendre
    // why: guidé, il grimpe ce que le relevé du lieu dit franchissable, 45 degrés ; il restait sinon au pied du talus
    const float loin = vers.Length(); if (!relief_ || loin < .05f) return true; const Vec3 d = vers / loin; ici.SetY(0);
    auto incline = [&](Vec3 p) { return std::hypot(monte(p, Vec3::sAxisX(), .25f), monte(p, Vec3::sAxisZ(), .25f)); }; const bool deja = incline(ici) > FLANC;
    auto raide = [&](Vec3 e) { float pire = -9; for (float l : {.35f, .8f, 1.3f, 1.3f + .45f * allure_}) if (l < loin + .4f) { const Vec3 p = ici + l * e; const float m = monte(p, e, .25f); pire = std::max({pire, m > 0 ? m / MONTE : -m / DESCEND, deja ? 0.f : incline(p) / FLANC}); if (deja && l < 1) return m < -.35f ? .5f : 2.f; } return pire; };
    if (loin < mieux_ - .3f) mieux_ = loin, depuis_ = temps_;
    Vec3 e = d; bool libre = raide(d) < 1; if (libre) { if (temps_ - depuis_ < .1f) detour_ = 0; }
    else { if (detour_ == 0) detour_ = raide(lacet(.9f) * d) <= raide(lacet(-.9f) * d) ? 1.f : -1.f; for (float a = .3f; a < 1.9f && !libre; a += .3f) { e = lacet(detour_ * a) * d; libre = raide(e) < .92f; } if (!libre) { detour_ = -detour_; for (float a = .3f; a < 1.9f && !libre; a += .3f) { e = lacet(detour_ * a) * d; libre = raide(e) < .92f; } } }
    if (!libre || temps_ - depuis_ > 9) return false;
    // En montée il raccourcit et ralentit, en descente il se retient.
    const float m = monte(ici + .3f * e, e, .5f); v *= std::clamp(1 - .9f * std::max(0.f, m) - .35f * std::max(0.f, -m), .4f, 1.f); vers = e * loin; return true;
}

constexpr float LARGE = .40f;  // m, de ses hanches à une tôle
Vec3 Geste::dehors(Vec3 p, float marge) const {
    if (caisses_) for (auto& c : *caisses_) {
        const Vec3 z = c.long_.Cross(Vec3::sAxisY()), d = p - c.centre; const float x = d.Dot(c.long_), y = d.Dot(z), a = c.a + marge - std::fabs(x), b = c.b + marge - std::fabs(y);
        if (a > 0 && b > 0) p += a < b ? std::copysign(a, x) * c.long_ : std::copysign(b, y) * z;
    }
    return p;
}
// Une caisse sur son chemin : il la longe, par le côté le plus court.
void Geste::longer(Vec3 ici, Vec3 but, Vec3& vers) {
    const float loin = vers.Length(); if (!caisses_ || loin < .05f) return; ici.SetY(0); but.SetY(0);
    for (auto& c : *caisses_) {
        const Vec3 z = c.long_.Cross(Vec3::sAxisY()), d = ici - c.centre, e = but - c.centre; const float A = c.a + LARGE, B = c.b + LARGE, x0 = d.Dot(c.long_), y0 = d.Dot(z), x1 = e.Dot(c.long_), y1 = e.Dot(z);
        // Le trajet droit traverse-t-il la caisse ?
        float t0 = 0, t1 = 1; auto coupe = [&](float o, float v, float m) { m -= .06f; if (std::fabs(v) < 1e-5f) { if (std::fabs(o) >= m) t0 = 2; return; } float p = (-m - o) / v, q = (m - o) / v; if (p > q) std::swap(p, q); t0 = std::max(t0, p); t1 = std::min(t1, q); };
        coupe(x0, x1 - x0, A); coupe(y0, y1 - y0, B); if (t0 >= t1 || t0 * loin > 2.5f + 1.2f * allure_) continue;
        const Vec3 h = dehors(ici, LARGE) - c.centre; const float hx = h.Dot(c.long_), hy = h.Dot(z);
        // Les quatre coins, dans un sens ou dans l'autre : le premier coin du plus court tour.
        const float X[4] = {A, A, -A, -A}, Y[4] = {B, -B, -B, B}; auto libre = [&](float ax, float ay, float bx, float by) { float s0 = 0, s1 = 1; for (auto [o, v, m] : {std::tuple{ax, bx - ax, A - .05f}, {ay, by - ay, B - .05f}}) { if (std::fabs(v) < 1e-5f) { if (std::fabs(o) >= m) return true; continue; } float p = (-m - o) / v, q = (m - o) / v; if (p > q) std::swap(p, q); s0 = std::max(s0, p); s1 = std::min(s1, q); } return s0 >= s1; };
        float mieux = 1e9f; int premier = -1; for (int i = 0; i < 4; ++i) if (libre(hx, hy, X[i], Y[i])) for (int sens : {1, 3}) { float l = std::hypot(X[i] - hx, Y[i] - hy) + (tour_ * float(sens - 2) > 0 ? -.3f : 0); int k = i, n = 0; while (!libre(X[k], Y[k], x1, y1) && n < 3) { const int m = (k + sens) % 4; l += std::hypot(X[m] - X[k], Y[m] - Y[k]); k = m; ++n; } l += std::hypot(x1 - X[k], y1 - Y[k]); if (n < 3 && l < mieux) mieux = l, premier = i, tour_ = float(sens - 2); }
        if (premier < 0) continue; const float ex = X[premier] * (1 + .12f / A) - x0, ey = Y[premier] * (1 + .12f / B) - y0, n = std::hypot(ex, ey); if (n > .05f) vers = (c.long_ * ex + z * ey) * (std::max(mieux, .8f) / n); return;
    }
}

static sm::V3 v3(Vec3 p) { return {p.GetX(), p.GetY(), p.GetZ()}; }
static Vec3 vec(const sm::V3& p) { return {p[0], p[1], p[2]}; }
float Geste::suivre(Vec3 ici, Vec3& vers) {
    Vec3 d = par_ - ici; d.SetY(0);
    if (temps_ - tGuide_ > .15f || (pour_ - but_).LengthSq() > .01f || d.Length() < .35f) { sm::V3 p{}; resteA_ = guide_->mener(v3(ici), v3(but_), p); tGuide_ = temps_; pour_ = but_; if (resteA_ < 0) return -1; par_ = vec(p); d = par_ - ici; d.SetY(0); }
    vers = d.NormalizedOr(Vec3::sAxisX()) * std::max(resteA_, .06f); return resteA_;
}

// Où ses yeux se posent : un moment ici, un moment là, jamais au même rythme que son voisin.
void Geste::balayer(float dt) {
    const bool calme = humeur_ == Humeur::Calme, oui = humeur_ != Humeur::Combat && !vise_;
    if (oui && temps_ > coupOeil_) {
        const float a = hasard(), b = hasard(), c = hasard(), d = hasard();
        if (calme) oeilAz_ = a < .45f ? .4f * (b - .5f) : (b < .5f ? -1.f : 1.f) * (.45f + .65f * c), oeilSi_ = .16f * (c - .6f), coupOeil_ = temps_ + 1.1f + 3 * d;
        else oeilAz_ = (oeilAz_ > 0 ? -1.f : 1.f) * (a < .25f ? -.6f : 1.f) * (.25f + .60f * b), oeilSi_ = .14f * (c - .5f), coupOeil_ = temps_ + .6f + 1.1f * d;
    }
    const float w = calme ? 3.4f : 4.5f; balaie_[0].vers(oui ? oeilAz_ : 0, oui ? w : 9, dt, 2.6f); balaie_[1].vers(oui ? oeilSi_ : 0, oui ? w : 9, dt, 1.5f);
    baisse_.vers(oui && !calme ? .50f : 0, vise_ ? 13 : 6, dt); pend_.vers(oui && calme ? 1 : 0, 4, dt);
}

void Geste::avancer(float dt) {
    if (!m_) return;
    temps_ += dt;
    const Vec3 la = pieds();
    if (vise_) { const float t = temps_ - tCible_; if (t > .25f) suit_ = Vec3::sZero(); cible_ = cible0_ + suit_ * t; }
    // Où il va, et à quelle allure : il ralentit pour s'arrêter dessus.
    const Vec3 but = guide_ ? but_ : dehors(but_, LARGE + .02f); Vec3 vers = but - la; vers.SetY(0); float loin = vers.Length(), v = 0;
    const Vec3 droit = vers; if (va_ && loin >= .05f) { if (!guide_) longer(la, but, vers); else if ((loin = suivre(la, vers)) < 0) loin = 0; }
    if (va_) { v = std::min(vite_, .55f + 1.15f * loin); if (loin < .30f + .12f * allure_) va_ = false, v = 0; else if (v > 0 && !passer(la, vers, v)) va_ = false, v = 0; }
    if (v > 1.6f && (vers - droit).LengthSq() > .01f && elan_.LengthSq() > 1 && loin > .3f) { const float c = elan_.Normalized().Dot(vers.NormalizedOr(Vec3::sAxisX())); if (c < .8f) v = std::max(1.2f, v * std::max(0.f, c)); }  // il ralentit pour tourner au coin
    if (humeur_ != Humeur::Combat && v <= 2) v *= humeur_ == Humeur::Calme ? .86f : .80f;
    if (boite_ >= 0) v = std::min(v, 1.05f);
    balayer(dt);
    if (genou_ > 0 || ventre_ > 0 || garde_ > .6f) v = std::min(v, genou_ > 0 || ventre_ > 0 ? 0.f : .3f);  // il se relève d'abord
    const bool court = v > 2;
    // Vers quoi il se tourne.
    const Vec3 tete = yeux(), dr = oeil_ - tete;
    const bool couche = bas_ == Bas::Ventre && !va_ && m_->allonge, fouille = humeur_ == Humeur::Recherche && !vise_ && !court, epaule = (vise_ && !court) || fouille || (couche && genou_ >= 1) || ventre_ > 0;  // couché, l'arme reste devant lui
    const float danger = vise_ ? azimut(cible_ - tete) : regarde_ ? azimut(dr) : couche && biais_ != 0 ? vuAz_ : fouille ? va_ ? azimut(vers) : demarche_.cap() : az_.x;  // même s'il s'allonge de travers
    if (!vise_ && epaule) cible_ = tete + lacet(danger + (fouille ? balaie_[0].x : 0) + (couche ? biais_ : 0)) * Vec3(30, fouille ? 30 * balaie_[1].x : 0, 0);
    const Vec3 dv = cible_ - tete; const float azVise = azimut(dv) - (fouille ? balaie_[0].x : 0), devant = epaule ? azVise : regarde_ ? azimut(dr) : va_ ? azimut(vers) : face_;
    const float biais = epaule ? (v > 0 ? -.38f : -.62f) : 0;  // qui épaule se met de profil, un peu moins en marchant
    if (epaule) face_ = azVise + biais;
    else if (!va_) { const float e = plie(devant - demarche_.cap()); if (std::fabs(e) > .7f) tourne_ = true; if (tourne_) { face_ = devant; if (std::fabs(e) < .12f) tourne_ = false; } }
    // Il vise en marchant : droit devant, son buste seul se tourne ; de côté ou à reculons, il va à petits pas.
    const float ecarte = v > 0 && epaule ? plie(azVise - .50f - azimut(vers)) : 0; if (std::fabs(ecarte) > (devant_ ? .95f : .75f)) devant_ = false; else devant_ = true;
    const Vec3 sens = vers.NormalizedOr(Vec3::sAxisX()), sort = guide_ ? [&]() -> Vec3 { sm::V3 o{}; const bool oui = guide_->sortir(v3(la), o); const Vec3 d = vec(o) - la; return oui && d.LengthSq() > .04f ? d : Vec3::sZero(); }() * Vec3(1, 0, 1) : dehors(la, LARGE - .06f) - la;
    if (sort.LengthSq() > .0016f && genou_ <= 0 && ventre_ <= 0) demarche_.vouloir(sort.Normalized(), std::min(.9f, .35f + 2 * sort.Length()), face_);  // une tôle est trop près : il s'en écarte sans se retourner
    else if (v > 0) { if (epaule && !devant_) demarche_.vouloir(sens, std::min(v, std::fabs(ecarte) > 2.4f ? .95f : .75f), face_); else if (epaule) demarche_.vouloir(sens, std::min(v, 1.2f)); else { demarche_.vouloir(sens, v); face_ = azimut(vers); tourne_ = false; } }
    else demarche_.vouloir(vers.NormalizedOr(Vec3::sAxisX()), 0, face_);
    // Il boite : il quitte vite le pied qui fait mal, s'attarde sur l'autre, et se penche du côté blessé quand il doit porter dessus.
    float cadence = 1; if (boite_ >= 0) { const bool sur = base_.pose[boite_] && !base_.pose[1 - boite_], autre = base_.pose[1 - boite_] && !base_.pose[boite_], marche = allure_ > .25f; if (marche) cadence = sur ? 1.45f : autre ? .80f : 1; penche_.vers(!marche ? 0 : (boite_ ? 1.f : -1.f) * (sur ? .36f : .05f), 15, dt); }
    { const int n = court || allure_ > 1.7f ? 8 : 1; for (int k = 0; k < n; ++k) demarche_.avancer(cadence * dt / float(n)); }  // en courant il vole : ses envols se calculent finement
    demarche_.lire(base_); base_.p += Vec3(0, m_->semelle, 0);
    { Vec3 q = pieds() - la; q.SetY(0); const float n = q.Length() / dt; elan_ += (q / dt - elan_) * (1 - std::exp(-10 * dt)); allure_ += (n - allure_) * (1 - std::exp(-8 * dt)); }

    if (relief_) {  // il se penche à peine dans la montée, se redresse dans la descente
        const Vec3 x = lacet(demarche_.cap()) * Vec3::sAxisX(); courbe_.vers(std::clamp(.32f * std::atan(monte(la, x, .5f)), -.07f, .16f), 5, dt);
        const Quat c = Quat::sRotation(x.Cross(Vec3::sAxisY()), -courbe_.x); for (int i : {1, 2, 3}) base_.q[i] = glisse(base_.q[i], c * base_.q[i], i == 2 ? 1.f : .5f);
    }
    abaisser(dt, epaule, azVise, danger);
    // Le bassin et les jambes, tels que captés.
    os_[0] = {base_.p, base_.q[0]};
    for (int m : {9, 10, 11, 16, 17, 18}) placer(m, base_.q[m]);
    if (boite_ >= 0 && genou_ <= 0 && garde_ <= 0) {  // il s'affaisse sur sa mauvaise jambe : ses hanches descendent, ses pieds restent où ils sont
        Vec3 K[2]; Quat P[2]; for (int k = 0; k < 2; ++k) K[k] = os_[k ? 18 : 11] * m_->corps.lien[k ? 18 : 11], P[k] = os_[k ? 18 : 11].q;
        os_[0].p -= Vec3(0, .17f * std::fabs(penche_.x), 0); for (int k = 0; k < 2; ++k) jambe(k ? 16 : 9, K[k], P[k], P[k] * Vec3::sAxisX() + os_[0].q * Vec3::sAxisX());
    }
    if (relief_ || (ventre_ > 0 && ventre_ < 1)) for (int k = 0; k < 2; ++k) semelle(k);
    haut(dt, epaule, dv, dr);
}

// Rien de sa semelle n'entre dans la terre : son genou plie un peu plus.
void Geste::semelle(int k) {
    const int a = k ? 16 : 9; const auto& C = m_->corps; const Vec3 K = os_[size_t(a + 2)] * C.lien[a + 2]; const Quat q = os_[size_t(a + 2)].q; float bas = 0;
    for (int i = 0; i < C.sommets; ++i) { const Vec3 p = K + q * Vec3(C.semelle[i][0], C.semelle[i][1], 0); bas = std::min(bas, p.GetY() - terre(p)); }
    if (bas > -.001f) return;
    const Vec3 H = os_[0] * C.lien[a], G = os_[size_t(a + 1)] * C.lien[a + 1]; jambe(a, K - Vec3(0, bas, 0), q, G - .5f * (H + K) + .02f * (q * Vec3::sAxisX()));
}

void Geste::haut(float dt, bool epaule, Vec3 dv, Vec3 dr) {
    // Touché : son arme descend, son dos se plie du côté atteint, puis tout revient.
    mal_ += dt; if (mal_ < .75f) epaule = false; const float mal = ouMal_ < 19 ? doux(mal_ / .17f) * (1 - doux((mal_ - .50f) / .55f)) : 0, vers = ouMal_ >= 12 ? 1.f : ouMal_ >= 5 && ouMal_ < 9 ? -1.f : 0;
    // L'arme monte à l'épaule, ou redescend.
    leve_ = std::clamp(leve_ + (epaule ? dt / .42f : -dt / .55f), 0.f, 1.f); const float w = doux(leve_);
    const float capB = azimut(base_.q[2] * Vec3::sAxisX());

    // Regarder : la tête d'abord, le buste ensuite.
    const float az0 = !epaule ? std::clamp((regarde_ ? plie(azimut(dr) - capB) : 0) + balaie_[0].x, -1.75f, 1.75f) : 0, si0 = !epaule ? std::clamp((regarde_ ? hauteur(dr) : 0) + balaie_[1].x, -.7f, .6f) : 0;
    tete_.vers(az0, 7, dt, 5); nez_.vers(si0, 7, dt, 4); buste_.vers(.38f * az0, 4, dt, 2.5f);
    recul_.vers(0, 17, dt); for (auto& s : secousse_) s.vers(0, 9, dt);

    // Viser : la ligne part de la bouche, la balle retombe d'autant qu'il lève le canon.
    Vec3 ligne = cible_ - arme_ * m_->bouche; if (ligne.LengthSq() < 1) ligne = dv;
    const float azBut = epaule ? azimut(ligne) - cote_ : capB, siBut = epaule ? std::clamp(hauteur(ligne) + haut_, -1.f, 1.f) : 0;
    if (leve_ <= dt / .42f) { az_ = {epaule ? azBut : capB, 0}; site_ = {siBut, 0}; }
    else {  // le ressort est en retard de 2/11 de seconde sur ce qui tourne : il vise d'autant devant
        const Vec3 l = cible_ - os_[2] * m_->corps.lien[3], u = suit_ - elan_; const float h2 = std::max(.25f, l.GetX() * l.GetX() + l.GetZ() * l.GetZ()), h = std::sqrt(h2), vh = (l.GetX() * u.GetX() + l.GetZ() * u.GetZ()) / h; const bool bouge = epaule && vise_;
        const float ta = bouge ? std::clamp((l.GetZ() * u.GetX() - l.GetX() * u.GetZ()) / h2, -2.f, 2.f) : 0, ts = bouge ? std::clamp((u.GetY() * h - l.GetY() * vh) / l.LengthSq(), -1.f, 1.f) : 0;
        az_.angle(azBut + 2 / 11.f * ta, 11, dt, 4); site_.vers(siBut + 2 / 11.f * ts, 11, dt, 3);
    }
    ecart_ = epaule ? std::hypot(plie(azBut - az_.x), siBut - site_.x) : 9;

    // Le buste : celui de la marche, puis celui du tireur, tourné vers la cible ; il donne deux tiers de la hauteur.
    const float R = recul_.x; const Quat choc = Quat::sEulerAngles(Vec3(secousse_[1].x, 0, secousse_[0].x));
    const Quat visee = lacet(az_.x) * tangage(site_.x), corps = lacet(az_.x) * tangage(.65f * site_.x + .035f * R);
    const float c = doux(ventre_); const float couchee = c > 0 ? hauteur(incl_ * (lacet(az_.x) * Vec3::sAxisX())) : 0; const Quat plat = incl_ * lacet(az_.x) * tangage(.35f * (site_.x - couchee));  // à plat ventre, c'est tout le corps qui est tourné vers ce qu'il vise
    const Quat q2 = glisse(lacet(buste_.x) * base_.q[2], glisse(corps * m_->joue.os[2].q, plat * m_->couche[2].q, c), w) * choc * Quat::sRotation(Vec3::sAxisX(), penche_.x) * tangage(-.5f * std::fabs(penche_.x) - .34f * mal) * lacet(-.42f * vers * mal) * Quat::sRotation(Vec3::sAxisX(), .16f * vers * mal);
    placer(1, glisse(glisse(os_[0].q, q2, .45f), lacet(.5f * buste_.x) * base_.q[1], donne_ ? 1 : (1 - w) * (1 - c)));
    placer(2, q2);
    const Quat tour = lacet(tete_.x) * lacet(capB) * tangage(nez_.x) * lacet(-capB);
    placer(3, glisse(glisse(base_.q[2], tour * base_.q[3], .6f), glisse(visee * m_->joue.os[3].q, plat * m_->couche[3].q, c), w) * choc);
    placer(4, glisse(tour * base_.q[4], glisse(visee * tangage(.02f * R) * m_->joue.os[4].q, visee * m_->couche[4].q, c), w));
    for (int e : {5, 12}) { auto rel = [&](const Moule::Prise& P) { return P.os[2].q.Conjugated() * P.os[e].q; }; placer(e, os_[2].q * glisse(rel(m_->repos), rel(m_->joue), w)); }

    // L'arme : portée contre lui, elle suit son buste avec un temps de retard ; épaulée, sa crosse est au creux de l'épaule.
    Repere porte = os_[2] * (m_->repos.os[2].inverse() * m_->repos.arme);
    if (pend_.x > .001f) { const Vec3 a = porte * m_->crosse, z = (os_[2].q * Vec3::sAxisZ()).Normalized(); porte.q = (Quat::sRotation(z, -.20f * pend_.x) * porte.q).Normalized(); porte.p = a - Vec3(0, .045f * pend_.x, 0) - porte.q * m_->crosse; }
    { const Vec3 b = os_[0] * m_->corps.lien[0]; const float vy = (b.GetY() - avant_.GetY()) / dt; avant_ = b; mou_[0].vers(-.022f * std::clamp(vy, -1.f, 1.f), 14, dt); }
    const Quat droit = Quat::sFromTo(m_->axe, Vec3::sAxisX());
    // À plat ventre, l'épaule remonte à l'oreille : la crosse garde sa place contre la joue.
    const Vec3 joue = m_->joue.arme * m_->crosse - m_->joue.os[4] * Vec3(.10f, 1.655f, 0), creux = (1 - c) * (os_[2] * (m_->joue.os[2].inverse() * (m_->joue.arme * m_->crosse))) + c * (yeux() + visee * joue);
    Repere tenue; tenue.q = visee * tangage(.022f * R - baisse_.x) * droit; tenue.p = creux - tenue.q * (m_->crosse + m_->axe * (.028f * R));
    if (donne_ && prise_ <= 0) return;  // ses mains sont ailleurs
    arme_ = mele(porte, tenue, w); arme_.p += Vec3(0, (1 - w) * mou_[0].x, 0);
    if (donne_ && prise_ < 1) arme_ = mele(cale_, arme_, doux(prise_));
    if (donne_ && prise_ > 1) {  // assis, il la tient droite devant lui, canon en l'air
        const Quat C = lacet(capB); Repere r; r.q = (C * Quat::sFromTo(m_->axe, Vec3(.34f, .93f, -.12f).Normalized())).Normalized(); r.p = os_[0] * m_->corps.lien[0] + C * Vec3(.40f, -.27f, .05f) - r.q * m_->crosse;
        arme_ = mele(arme_, r, doux(prise_ - 1));
    }
    // Recharger : l'arme se couche un peu, la main gauche ôte le chargeur, en prend un autre à la ceinture et l'enclenche.
    charge_ = std::min(1.f, charge_ + dt / 2.6f); const float r = charge_, couche = doux(r / .12f) * doux((1 - r) / .12f);
    if (couche > 0) { const Vec3 a = arme_ * m_->crosse; arme_.q = (arme_.q * Quat::sRotation(m_->axe, -.55f * couche) * tangage(.10f * couche)).Normalized(); arme_.p = a - arme_.q * m_->crosse; }
    // Ses mains sont dessus.
    const float lache = doux(mal_ / .22f) * (1 - doux((mal_ - .55f) / .50f));
    for (int e : {5, 12}) {
        const int h = e + 3; Repere main = arme_ * mele(m_->repos.arme.inverse() * m_->repos.os[h], m_->joue.arme.inverse() * m_->joue.os[h], w);
        if (e == 5 && couche > 0) {
            const Vec3 L = m_->corps.lien[8], P = Vec3(.03f, -.09f, 0);  // la paume, depuis le poignet
            const Quat q = main.q * tangage(.5f); const Vec3 au = arme_ * m_->chargeur - q * P, poche = os_[0] * Vec3(.13f, 1.02f, -.15f) - q * P, la = main * L;
            const float t = r * 6; const Vec3 W = t < 1.2f ? la + doux(t / 1.2f) * (au - la) : t < 2.f ? au - arme_.q * Vec3(0, .05f * doux((t - 1.2f) / .8f), 0) : t < 3.f ? au - arme_.q * Vec3(0, .05f, 0) + doux(t - 2) * (poche - au) : t < 3.3f ? poche : t < 4.4f ? poche + doux((t - 3.3f) / 1.1f) * (au - arme_.q * Vec3(0, .04f, 0) - poche) : t < 4.8f ? au - arme_.q * Vec3(0, .04f * (1 - doux((t - 4.4f) / .4f)), 0) : au + doux((t - 4.8f) / 1.2f) * (la - au);
            main.q = glisse(main.q, q, couche); main.p = W - main.q * L;
        }
        if (e == 5 && tient_ > 0) {  // sa main quitte l'arme et s'appuie, paume à plat
            const Vec3 L = m_->corps.lien[8], f = os_[2].q * Vec3(.62f, 0, -.55f), y = (-Vec3(f.GetX(), -.25f, f.GetZ())).Normalized(), z = (-Vec3::sAxisY() + y * y.GetY()).Normalized();  // ses doigts sont vers -Y, sa paume vers +Z
            const Quat q = JPH::Mat44(JPH::Vec4(y.Cross(z), 0), JPH::Vec4(y, 0), JPH::Vec4(z, 0), JPH::Vec4(0, 0, 0, 1)).GetQuaternion().Normalized(); const Vec3 W = main * L; const float a = doux(tient_);
            main.q = glisse(main.q, q, a); main.p = W + a * (appui_ + Vec3(0, .075f, 0) - W) - main.q * L;
        }
        if (lache > 0 && ouMal_ > e && ouMal_ <= e + 3) {  // la main de ce bras-là lâche l'arme et se serre contre son ventre
            const Vec3 L = m_->corps.lien[e + 3], W = main * L; const float s = e == 5 ? -1.f : 1.f; const Quat q = os_[2].q * lacet(s * .9f) * tangage(1.35f); main.q = glisse(main.q, q, lache); main.p = W + lache * (os_[2] * Vec3(.21f, 1.12f, .07f * s) - W) - main.q * L;
        }
        bras(e, main, w);
    }
}

void Geste::jambe(int a, Vec3 K, Quat pied, Vec3 devant) {
    const auto& L = m_->corps.lien; const Vec3 H = os_[0] * L[a]; const float u = (L[a + 1] - L[a]).Length(), v = (L[a + 2] - L[a + 1]).Length();
    Vec3 d = K - H; float r = d.Length(); const float R = std::clamp(r, .25f, .997f * (u + v)); d = d.NormalizedOr(-Vec3::sAxisY()); K = H + d * R;
    const Vec3 cote = (devant - d * devant.Dot(d)).NormalizedOr(Vec3::sAxisX()); const float x = (R * R + u * u - v * v) / (2 * R), y = std::sqrt(std::max(0.f, u * u - x * x)); const Vec3 G = H + d * x + cote * y;
    const Vec3 n = d.Cross(cote);  // l'axe du genou, comme Z au repos
    placer(a, porter2(L[a + 1] - L[a], G - H, n)); placer(a + 1, porter2(L[a + 2] - L[a + 1], K - G, n)); placer(a + 2, pied);
}

std::array<Repere, 19> dresser(const Moule& m, const Attitude& t) {
    std::array<Repere, 19> o; const auto& L = m.corps.lien;
    auto placer = [&](int i, Quat q) { o[size_t(i)].q = q; o[size_t(i)].p = o[size_t(PERES[i])] * L[i] - q * L[i]; };
    o[0] = {t.hanches - t.bassin * L[0], t.bassin}; placer(1, glisse(t.bassin, t.buste, .5f)); placer(2, t.buste); placer(3, glisse(t.buste, t.tete, .5f)); placer(4, t.tete);
    for (int i : {5, 6, 7, 8, 12, 13, 14, 15}) placer(i, t.buste);
    for (int k = 0; k < 2; ++k) {
        const int a = k ? 16 : 9; const Vec3 H = o[0] * L[a]; Vec3 K = t.cheville[k]; const float u = (L[a + 1] - L[a]).Length(), v = (L[a + 2] - L[a + 1]).Length();
        Vec3 d = K - H; const float R = std::clamp(d.Length(), .25f, .997f * (u + v)); d = d.NormalizedOr(-Vec3::sAxisY()); K = H + d * R;
        const Vec3 f = (t.pied[k] * Vec3::sAxisX() + .5f * (t.bassin * Vec3::sAxisX())), c = (f - d * f.Dot(d)).NormalizedOr(Vec3::sAxisX()); const float x = (R * R + u * u - v * v) / (2 * R), y = std::sqrt(std::max(0.f, u * u - x * x)); const Vec3 G = H + d * x + c * y, n = d.Cross(c);
        placer(a, porter2(L[a + 1] - L[a], G - H, n)); placer(a + 1, porter2(L[a + 2] - L[a + 1], K - G, n)); placer(a + 2, t.pied[k]);
    }
    return o;
}

// Son bas du corps quand il ne marche pas : les pieds écartés du tireur, puis un genou à terre, puis à plat ventre. Chaque pied va à sa place l'un après l'autre.
// Un pied se lève d'abord, puis il va, puis il se pose.
static float avance(float u) { return doux((u - .15f) / .70f); }
float Geste::retrait(Vec3 milieu, Quat A) const {
    if (!murs_) return 0;
    struct Boite { float x0, x1, z, y0, y1; }; constexpr Boite CORPS[] = {{0, 1.12f, .24f, .08f, .42f}, {-.90f, 0, .22f, .08f, .25f}};  // le buste, la tête et les bras ; les jambes
    for (float r = 0; r < 1.45f; r += .1f) {
        const bool libre = std::all_of(std::begin(CORPS), std::end(CORPS), [&](const Boite& b) {
            std::array<sm::V3, 8> l; size_t i = 0; for (float x : {b.x0 - r, b.x1 - r}) for (float z : {-b.z, b.z}) { const Vec3 p = milieu + A * Vec3(x, 0, z); const float y = terre(p); for (float h : {b.y0, b.y1}) l[i++] = {p.GetX(), y + h, p.GetZ()}; }
            return murs_->libre(l); });
        if (libre) return r;
    }
    return -1;
}

void Geste::abaisser(float dt, bool epaule, float azVise, float danger) {
    const bool bouge = va_ || allure_ > .35f; auto vers = [&](float& x, bool oui, float monte, float tombe) { x = std::clamp(x + (oui ? dt / monte : -dt / tombe), 0.f, 1.f); };
    // why: il s'étend à plus d'un mètre devant ses pieds ; derrière un muret, son buste passait à travers, et tué là il y restait pris. Il s'allonge en arrière d'autant, sinon de travers, le long de la pierre ; sans place, il garde le genou à terre.
    const bool couche = bas_ == Bas::Ventre && m_->allonge && !va_, genou = !va_ && bas_ != Bas::Debout;
    if (couche && genou_ >= 1 && temps_ - vuT_ > .5f && (ventre_ <= 0 || std::fabs(plie(danger - vuAz_)) > .15f)) {
        place_ = false; vuAz_ = danger; vuT_ = temps_;
        for (float b : {0.f, .5f, -.5f, 1.f, -1.f, 1.5f, -1.5f}) {
            const Quat A = lacet(danger + b); Vec3 m = pieds() + A * (Vec3(-.48f, 0, .13f) - m_->couche[18] * m_->corps.lien[18] + m_->couche[0] * m_->corps.lien[0]); m.SetY(0);
            if (const float r = retrait(m, A); r >= 0) { place_ = true; recule_ = r; biais_ = b; break; }
            if (vise_) break;
        }
        if (!place_) biais_ = 0;
    }
    // Là il se cache ou recharge ; pour tirer il remonte sur le genou, et passe par-dessus.
    if (!couche) place_ = true, biais_ = 0;
    const bool serre = !place_ || (vise_ && (recule_ > 0 || biais_ != 0));
    if (ventre_ <= 0) retrait_ = recule_; else retrait_ += std::clamp(recule_ - retrait_, -.8f * dt, .8f * dt);
    const bool ventre = couche && !serre;
    vers(ventre_, ventre && genou_ >= 1 && (ventre_ > 0 || biais_ == 0 || std::fabs(plie(danger + biais_ - garde0_)) < .15f), .95f, .85f); vers(genou_, (genou && !bouge) || ventre_ > 0, .55f, .50f); vers(garde_, epaule && !bouge && std::fabs(plie(azVise - demarche_.cap())) < 1.2f, .45f, .28f);
    const float W = std::max(garde_, genou_); if (W <= 0) return;
    const float g = doux(genou_), s = m_->semelle, but = epaule ? azVise : demarche_.cap(); if (W < .15f) garde0_ = but; else garde0_ += std::clamp(plie(but - garde0_), -1.5f * dt, 1.5f * dt);
    const Quat A = lacet(garde0_); Vec3 F = pieds(); F.SetY(s);  // comme si le sol était plat ; ses pieds, son genou et son ventre vont ensuite chercher le vrai
    os_[0] = {base_.p, base_.q[0]}; for (int m : {9, 10, 11, 16, 17, 18}) placer(m, base_.q[m]);
    const auto& L = m_->corps.lien;
    // La garde, puis le genou droit à terre, son pied sur la pointe derrière lui.
    const Vec3 garde[2] = {{.23f, L[11].GetY(), -.13f}, {-.20f, L[18].GetY(), .13f}}, bas[2] = {{.33f, L[11].GetY(), -.13f}, {-.48f, .155f, .13f}}, bas_droit = bas[1];
    const float ouvre[2] = {.08f, epaule ? -.75f : -.35f}; Vec3 K[2]; Quat P[2]; Vec3 devant[2];
    const Vec3 Hg{.01f, L[0].GetY() - .035f, 0}, Hb{-.08f, .50f, .02f}, Hp = F + A * (Hg + g * (Hb - Hg)); const Quat qb = A * lacet(epaule ? -.45f : -.15f) * tangage(-.06f - .10f * g);
    float dy = 0, bas_y[2] = {0, 0}, porte = 1e9f; Vec3 genouP = Vec3::sZero(), axe = Vec3::sAxisZ();
    if (relief_ && g > 0) {  // où son genou droit toucherait un sol plat
        const auto garde_os = os_; os_[0] = {Hp - qb * L[0], qb}; jambe(16, F + A * bas_droit, A * tangage(-1.05f), A * Vec3::sAxisX()); genouP = os_[17] * L[17]; axe = os_[17].q * Vec3::sAxisZ(); os_ = garde_os;
    }
    for (int k = 0; k < 2; ++k) {
        const int m = k ? 18 : 11; const float u = std::clamp(2 * W - float(k), 0.f, 1.f), x = avance(u), ug = std::clamp(1.7f * genou_ - (k ? .7f : 0), 0.f, 1.f), gk = avance(ug), pli = k ? gk : 0; const Vec3 la = os_[m] * L[m]; Vec3 ici = F + A * (garde[k] + gk * (bas[k] - garde[k])); const Quat T = plan(ici); ici = poser(ici, T);
        if (relief_) { bas_y[k] = terre(ici); const Vec3 h = Hp + qb * (L[k ? 16 : 9] - L[0]), e = ici - h; const float R = .985f * ((L[m - 1] - L[m - 2]).Length() + (L[m] - L[m - 1]).Length()), q2 = e.GetX() * e.GetX() + e.GetZ() * e.GetZ(); porte = std::min(porte, std::sqrt(std::max(.01f, R * R - q2)) + e.GetY()); }
        // Posé, il reste où il est ; quand son corps a trop tourné ou s'est éloigné, il refait un pas, l'un après l'autre.
        auto& Q = pas_[k]; const float az = garde0_ + ouvre[k] * (1 - pli); if (x < 1 || (gk > 0 && gk < 1)) Q = {ici, az, ici, az, 1};
        else {
            const Vec3 e = ici - Q.p; const float tord = plie(az - Q.az), n = std::fabs(tord) / .42f + std::hypot(e.GetX(), e.GetZ()) / .13f, autre = pas_[1 - k].t < 1 ? 9.f : k ? pas_[0].du : 0.f; Q.du = n;
            if (Q.t >= 1 && n > 1 && n >= autre) Q.p0 = Q.p, Q.az0 = Q.az, Q.t = 0;
            if (Q.t < 1) { Q.t = std::min(1.f, Q.t + dt / .30f); const float u = avance(Q.t); Q.p = Q.p0 + u * (ici - Q.p0); Q.az = Q.az0 + u * plie(az - Q.az0); }
        }
        const float leve = .05f * std::sin(PI * u) + (k ? .05f : .035f) * std::sin(PI * ug) + .045f * std::sin(PI * Q.t);  // un pied puis l'autre, levés, jamais traînés
        K[k] = la + x * (Q.p - la) + Vec3(0, leve, 0);
        P[k] = glisse(base_.q[m], plan(Q.p) * lacet(Q.az) * tangage(-1.05f * pli), x);
        devant[k] = A * lacet(ouvre[k] * .6f) * Vec3::sAxisX();
    }
    if (relief_) { dy = std::min(.5f * (bas_y[0] + bas_y[1]), porte); if (g > 0) dy += g * (terre(genouP) - dy); }
    const Vec3 H0 = os_[0] * L[0]; const float x = doux(W); const Vec3 H = H0 + x * (Hp + Vec3(0, dy, 0) - H0); const Quat q0 = glisse(base_.q[0], qb, x);
    os_[0] = {H - q0 * L[0], q0}; jambe(9, K[0], P[0], devant[0]); jambe(16, K[1], P[1], devant[1]);
    if (relief_ && g > 0) {  // son genou est sur la terre, son tibia la suit
        const Vec3 h = os_[0] * L[16], G = genouP + Vec3(0, terre(genouP), 0); const Quat a = glisse(os_[16].q, porter2(L[17] - L[16], G - h, axe), g), b = glisse(os_[17].q, porter2(L[18] - L[17], K[1] - G, axe), g); placer(16, a); placer(17, b); placer(18, P[1]);
    }
    std::array<Quat, 19> q; for (int i = 0; i < 19; ++i) q[size_t(i)] = i >= 9 && i <= 11 ? os_[size_t(i)].q : i >= 16 ? os_[size_t(i)].q : glisse(base_.q[i], A * lacet(-.12f) * tangage(i == 3 || i == 4 ? -.05f : -.20f), g); q[0] = q0;
    Vec3 p = os_[0].p;
    if (const float c = doux(ventre_); c > 0) {  // il part de l'avant, ses pieds restent où ils sont
        const Vec3 pied = K[1]; Vec3 o = pied - A * (m_->couche[18] * L[18] + Vec3(retrait_, 0, 0)); o.SetY(0);
        const Vec3 fin = o + A * m_->couche[0].p, h0 = p + q0 * L[0], plat = fin + A * (m_->couche[0].q * L[0]); Vec3 h1 = plat;
        if (relief_) {  // il s'étend sur la pente, dans sa longueur et dans sa largeur
            const Vec3 x = A * Vec3::sAxisX(), z = A * Vec3::sAxisZ(), m(plat.GetX(), 0, plat.GetZ()); const float a = terre(m + .75f * x), b = terre(m - .80f * x), t = terre(m + .28f * z), u = terre(m - .28f * z), y = std::max({terre(m), .52f * a + .48f * b, .5f * (t + u)});
            incl_ = Quat::sFromTo(Vec3::sAxisY(), (x * 1.55f + Vec3(0, a - b, 0)).Cross(Vec3::sAxisY()).Cross(x * 1.55f + Vec3(0, a - b, 0)).Normalized()); incl_ = (Quat::sRotation((x * 1.55f + Vec3(0, a - b, 0)).Normalized(), -std::atan((t - u) / .56f)) * incl_).Normalized();
            h1 = m + Vec3(0, y, 0) + incl_ * (plat - m);
        }
        q[0] = glisse(q0, incl_ * A * m_->couche[0].q, c);
        for (int i = 1; i < 19; ++i) q[size_t(i)] = glisse(q[size_t(i)], incl_ * A * m_->couche[size_t(i)].q, c);
        p = h0 + c * (h1 - h0) - q[0] * L[0];
        // Entre les deux, rien n'entre dans le sol : ses genoux et ses pieds le portent.
        os_[0] = {p, q[0]}; for (int m : {9, 10, 11, 16, 17, 18}) placer(m, q[size_t(m)]);
        float y = 1; for (int m : {10, 11, 17, 18}) { const Vec3 e = os_[size_t(m)] * L[m]; y = std::min(y, e.GetY() - terre(e) - (m % 7 == 3 ? .070f : .080f)); } if (y < 0) p += Vec3(0, -y, 0);
    }
    base_.p = p; for (int i = 0; i < 19; ++i) base_.q[i] = q[size_t(i)];
}

void Geste::incarner(const std::array<Repere, 19>& os, const Repere& cale, float prise, float dt, Vec3 appui, float tient) {
    if (!m_) return;
    temps_ += dt; const Vec3 la = os_[0].p; donne_ = true; appui_ = appui; tient_ = tient; prise_ = prise; cale_ = cale; va_ = false; vise_ = false; leve_ = garde_ = genou_ = ventre_ = 0; ecart_ = 9;
    base_.p = os[0].p; base_.v = (os[0].p - la) / dt; for (int i = 0; i < 19; ++i) { const Quat d = os[size_t(i)].q * base_.q[i].Conjugated(); base_.w[i] = 2 / dt * (d.GetW() < 0 ? -d : d).GetXYZ(); base_.q[i] = os[size_t(i)].q; }
    os_[0] = os[0]; for (int m : {9, 10, 11, 16, 17, 18}) placer(m, base_.q[m]);
    const Vec3 d = oeil_ - yeux(); haut(dt, false, d, d);
    if (prise <= 0) { arme_ = cale; for (int m : {5, 6, 7, 8, 12, 13, 14, 15}) placer(m, os[size_t(m)].q); }
    allure_ = 0;
}
void Geste::debarquer() {  // il a les deux pieds au sol : la suite est à lui
    donne_ = false; tient_ = 0; base_.p -= Vec3(0, m_->semelle, 0); const float cap = azimut(os_[0].q * Vec3::sAxisX());
    base_.pose[0] = base_.pose[1] = true; for (int k = 0; k < 2; ++k) { Vec3 a = os_[k ? 18 : 11] * m_->corps.lien[k ? 18 : 11]; a.SetY(terre(a)); base_.appui[k] = a; }
    demarche_.commencer(m_->prises, m_->corps, base_, cap); face_ = cap; az_.x = cap;
}

// Plus rien ne le tient debout : son bassin tombe, ses genoux partent devant, son dos suit. Deux à trois dixièmes de seconde, puis son corps est au monde, avec l'allure qu'il a prise.
void Geste::lacher(int m, Vec3 e) {
    chute_ = {}; auto& c = chute_; c.os = os_; c.arme = arme_; if (allure_ > 1.6f || ventre_ > 0 || donne_) return;  // en pleine course, ses jambes sont déjà pliées et son élan l'emporte
    const Vec3 x = lacet(azimut(os_[2].q * Vec3::sAxisX())) * Vec3::sAxisX(), z = x.Cross(Vec3::sAxisY()), d = Vec3(e.GetX(), 0, e.GetZ()).NormalizedOr(Vec3::sZero());
    const bool tete = m == 3 || m == 4, gauche = m >= 9 && m <= 11, jambe = gauche || (m >= 16 && m <= 18);
    c.faible = gauche ? 0 : jambe ? 1 : d.Dot(z) < 0 ? 0 : 1; c.duree = genou_ > .5f ? .22f : tete ? .30f : .28f;
    c.cede = tete ? 7.5f : jambe ? 6 : 6.5f; c.penche = (tete ? .30f : jambe ? .35f : .55f) + .15f * d.Dot(x); c.roule = (c.faible ? 1.f : -1.f) * (jambe ? .40f : .32f);  // toujours d'un côté : droit sur ses genoux et ses mains, un corps y resterait
    const bool agenou = genou_ > .5f; if (agenou) c.faible = 1, c.roule = .60f;  // un genou à terre, son pied de devant l'étaie : il verse de l'autre côté
    if (agenou && relief_) { const float haut = monte(pieds(), z, .35f); c.roule = std::clamp(.75f + .9f * haut, .6f, 1.15f); c.duree = .28f; }  // et plus loin quand la terre remonte de ce côté-là
    c.v = base_.v; c.v.SetY(0); if (c.v.Length() > 1.5f) c.v *= 1.5f / c.v.Length(); c.v += .25f * d + z * ((c.faible ? .25f : -.25f) * (agenou ? 4.4f : jambe ? 2.2f : 1.8f));
}
bool Geste::flancher(float dt) {
    auto& c = chute_; if (c.t >= c.duree - 1e-4f) return false;
    c.t = std::min(c.duree, c.t + dt); const float w = c.t * c.t / (c.duree * c.duree); const auto& L = m_->corps.lien;
    const Quat A = lacet(azimut(c.os[2].q * Vec3::sAxisX())), i = A.Conjugated(); auto verse = [&](float p, float r) { return A * tangage(-p) * Quat::sRotation(Vec3::sAxisX(), r) * i; };
    Vec3 cheville[2]; Quat pied[2]; for (int k = 0; k < 2; ++k) { const int m = k ? 18 : 11; cheville[k] = c.os[size_t(m)] * L[m]; pied[k] = c.os[size_t(m)].q; }
    // Ses talons décollent quand ses genoux dépassent ses orteils ; la jambe la plus faible part la première.
    Vec3 H = c.os[0] * L[0] + c.v * c.t - Vec3(0, .5f * c.cede * c.t * c.t, 0); H.SetY(std::max(H.GetY(), terre(H) + .30f));
    const Quat q0 = verse(.35f * c.penche * w, c.roule * w) * c.os[0].q; os_[0] = {H - q0 * L[0], q0};
    for (int k = 0; k < 2; ++k) { const float leve = (k == c.faible ? .55f : .35f) * w; const Quat q = pied[k]; pied[k] = q * tangage(-leve); cheville[k] += q * (Vec3(.15f, 0, 0) - tangage(-leve) * Vec3(.15f, 0, 0)); const float s = k ? 1.f : -1.f; jambe(k ? 16 : 9, cheville[k], pied[k], A * lacet(-s * (k == c.faible ? .50f : .22f) * w) * Vec3::sAxisX()); }
    const Quat q2 = verse(c.penche * w, .8f * c.roule * w) * c.os[2].q; placer(1, glisse(q0, q2, .5f)); placer(2, q2); placer(3, verse(1.5f * c.penche * w, c.roule * w) * c.os[3].q); placer(4, verse((1.6f * c.penche + .35f) * w, 1.3f * c.roule * w) * c.os[4].q);
    // Ses bras et l'arme suivent son dos et tombent.
    const Repere dos = os_[2] * c.os[2].inverse(); const Vec3 E = os_[2] * (.5f * (L[6] + L[13])); const Quat baisse = Quat::sRotation((os_[2].q * Vec3::sAxisZ()).Normalized(), -.45f * w); const Repere bas{E - baisse * E, baisse};
    for (int m : {5, 12}) os_[size_t(m)] = dos * c.os[size_t(m)];
    for (int m : {6, 7, 8, 13, 14, 15}) os_[size_t(m)] = bas * (dos * c.os[size_t(m)]); arme_ = bas * (dos * c.arme);
    // Ses mains s'ouvrent et s'écartent de son ventre avec l'arme.
    // why: à l'arme basse, main et avant-bras sont dix centimètres dans les volumes qui se cognent, plus gros que le dessin ; donnés tels quels au monde, ils en étaient chassés d'un coup et le bras faisait un demi-tour en une image
    // why: l'arme à l'épaule, elles ne s'écartent pas, mais ses bras tournaient autour du milieu de son dos : chaque épaule s'ouvrait de deux à trois centimètres. Le bras se replace donc toujours de l'épaule à la main.
    const float u = doux(c.t / c.duree) * (1 - doux(leve_));
    for (int e : {5, 12}) { Repere main = os_[size_t(e + 3)]; main.p += os_[2].q * Vec3(.12f, .05f, e == 5 ? -.05f : .05f) * u; bras(e, main, 0); }
    arme_.p += os_[2].q * Vec3(.12f, .05f, 0) * u;
    arme_.p += w * (A * Vec3(.12f, 0, c.faible ? -.16f : .16f));  // elle lui échappe devant, du côté où il ne tombe pas. why: prise sous lui, elle étayait une jambe en l'air
    return true;
}

sm::Simulation::Mene Geste::mene() const { sm::Simulation::Mene m; for (int i = 0; i < 19; ++i) m.os[i] = pose(os_[i]); m.arme = pose(arme_); return m; }
}  // namespace ep
