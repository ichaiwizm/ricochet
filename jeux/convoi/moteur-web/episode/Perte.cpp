// Un bras en moins : le coup le tourne, il recule de quelques pas, l'autre main sur la plaie, tombe à genoux, puis verse de ce côté. À partir de là son corps est au monde ; Corps.cpp le fait encore remuer un moment.
#include "Geste.hpp"
#include <algorithm>
#include <cmath>

namespace ep {
namespace {
constexpr float PI = 3.14159265f, CHOC = .28f, GENOUX = .62f, VERSE = .42f;
float doux(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
float azimut(Vec3 d) { return std::atan2(-d.GetZ(), d.GetX()); }
Quat lacet(float a) { return Quat::sRotation(Vec3::sAxisY(), a); }
Quat avant(float a) { return Quat::sRotation(Vec3::sAxisZ(), -a); }
Quat cote(float a) { return Quat::sRotation(Vec3::sAxisX(), a); }  // vers sa droite
Quat glisse(Quat a, Quat b, float t) { if (a.Dot(b) < 0) b = -b; return a.SLERP(b, t).Normalized(); }
}

void Geste::perdre(int m, Vec3 e) {
    perte_ = {}; auto& c = perte_; c.t = 0; c.segment = m; c.cote = m >= 12; c.os = os_; c.v = Vec3(e.GetX(), 0, e.GetZ()).NormalizedOr(lacet(demarche_.cap()) * -Vec3::sAxisX());
    const bool bas = genou_ > .5f || ventre_ > 0; c.tient = bas ? .55f : 1.5f + .5f * hasard(); c.reste = .9f + .7f * hasard(); c.bas = bas;
    c.cap = demarche_.cap(); va_ = vise_ = regarde_ = false; const Vec3 l = os_[2].q.Conjugated() * c.v; secousse_[0].v = -4.5f * l.GetX(); secousse_[1].v = (c.cote ? 2.5f : -2.5f);
}

bool Geste::souffrir(float dt) {
    auto& c = perte_; if (c.t < 0) return false; c.t += dt; temps_ += dt; const auto& L = m_->corps.lien; const float s = c.cote ? 1.f : -1.f;  // le côté perdu, +1 à droite
    const float t1 = c.tient, t2 = t1 + GENOUX, t3 = t2 + c.reste, fin = t3 + VERSE; if (c.t >= fin) { c.t = -1; return false; }
    // Ses pas : poussé, il recule de travers, de moins en moins vite.
    const float recule = c.bas ? 0 : 1.05f * std::clamp((t1 - .15f - c.t) / .8f, 0.f, 1.f); const Vec3 z = lacet(c.cap) * Vec3::sAxisZ();
    demarche_.vouloir((c.v + .45f * s * std::sin(2.6f * c.t) * z).Normalized(), recule > .25f ? recule : 0, c.cap - .35f * s); demarche_.avancer(dt); demarche_.lire(base_); base_.p += Vec3(0, m_->semelle, 0);
    const float w0 = doux(c.t / CHOC), g = std::clamp((c.t - t1) / GENOUX, 0.f, 1.f), tombe = g * g, assis = doux((c.t - t2) / .9f), v = std::clamp((c.t - t3) / VERSE, 0.f, 1.f), verse = v * v;
    for (auto& x : secousse_) x.vers(0, 6, dt);

    // Son bassin et ses jambes : ceux de la marche, puis ses deux genoux à terre, ses pieds restés derrière.
    os_[0] = {base_.p, base_.q[0]}; for (int m : {9, 10, 11, 16, 17, 18}) placer(m, base_.q[m]);
    if (c.bas) { os_[0] = c.os[0]; for (int m : {9, 10, 11, 16, 17, 18}) os_[size_t(m)] = c.os[size_t(m)]; }
    if (g > 0 || c.bas) {
        if (!c.pose) { c.pose = true; for (int k = 0; k < 2; ++k) { const int m = k ? 18 : 11; c.pied[k] = os_[size_t(m)] * L[m]; c.tourne[k] = os_[size_t(m)].q; } c.face = azimut(os_[0].q * Vec3::sAxisX()); c.bassin = os_[0]; }
        const Quat A = lacet(c.face); Vec3 m = .5f * (c.pied[0] + c.pied[1]); m.SetY(0); if (c.bas) m -= A * Vec3(.10f, 0, 0);
        const Vec3 H0 = c.bassin * L[0], sol = m + A * Vec3(.40f - .14f * assis, 0, 0), H1 = sol + Vec3(0, terre(sol) + .515f - .13f * assis, 0); const float h = c.bas ? doux(g) : tombe; Vec3 H = H0 + doux(g) * (H1 - H0); H.SetY(H0.GetY() + h * (H1.GetY() - H0.GetY()));
        const Quat verser = A * cote(1.05f * s * verse) * A.Conjugated(), q0 = verser * glisse(c.bassin.q, A * avant(.12f + .20f * assis) , doux(g)); const Vec3 pivot = sol + Vec3(0, terre(sol) + .06f, 0) + A * Vec3(0, 0, .12f * s); H = pivot + verser * (H - pivot);
        os_[0] = {H - q0 * L[0], q0};
        for (int k = 0; k < 2; ++k) {
            const float x = doux(1.4f * g - (k ? .4f : 0)); Vec3 K = m + A * Vec3(-.03f, 0, k ? .13f : -.13f); K.SetY(terre(K) + .115f); K = c.pied[k] + x * (K - c.pied[k]) + Vec3(0, .05f * std::sin(PI * x), 0);
            jambe(k ? 16 : 9, K, glisse(c.tourne[k], A * avant(1.25f), x), A * Vec3(1, 0, k ? .12f : -.12f));
        }
        if (v > 0) for (int k = 0; k < 2; ++k) { const int a = k ? 16 : 9; for (int i = 0; i < 3; ++i) placer(a + i, glisse(os_[size_t(a + i)].q, verser * os_[size_t(a + i)].q, .7f)); }
    }

    // Son dos : tourné par le coup, puis plié sur la plaie ; il tangue, sa tête tombe et se relève.
    const float cap = azimut(os_[0].q * Vec3::sAxisX()), tord = -s * (.75f * std::exp(-3.2f * c.t) * w0 + .12f), plie = .30f * w0 + .30f * doux(g) + .10f * assis + .06f * std::sin(3.1f * c.t), penche = s * (.12f * w0 + .05f * std::sin(2.2f * c.t + 1) + .55f * verse);
    const Quat q2 = glisse(c.os[2].q, os_[0].q * (lacet(cap).Conjugated() * os_[0].q).Conjugated() * lacet(tord) * avant(plie) * cote(penche + (v > 0 ? 1.05f * s * verse : 0)) * Quat::sEulerAngles(Vec3(secousse_[1].x, 0, secousse_[0].x)), w0);
    placer(1, glisse(os_[0].q, q2, .45f)); placer(2, q2);
    const Quat tete = q2 * lacet(-.35f * s) * avant(.30f * w0 - .45f * std::exp(-4 * c.t) * w0 + .10f * std::sin(1.9f * c.t)); placer(3, glisse(q2, tete, .5f)); placer(4, tete);
    // L'épaule touchée remonte ; ce qui reste du bras se serre contre lui. L'autre main vient sur la plaie.
    const int e = c.cote ? 12 : 5, o = c.cote ? 5 : 12; auto dos = [&](int k) { return os_[2].q * (m_->repos.os[2].q.Conjugated() * m_->repos.os[k].q); };
    placer(5, dos(5)); placer(12, dos(12));
    const Quat haut = q2 * avant(-.45f - .15f * std::sin(5 * c.t)) * cote(.12f * s);
    placer(e + 1, glisse(q2 * (c.os[2].q.Conjugated() * c.os[size_t(e + 1)].q), haut, w0)); placer(e + 2, glisse(q2 * (c.os[2].q.Conjugated() * c.os[size_t(e + 2)].q), haut * avant(-1.5f), w0)); placer(e + 3, os_[size_t(e + 2)].q);
    // La prise : juste au-dessus de ce qui manque.
    const Vec3 a = c.segment > e + 1 ? os_[size_t(c.segment - 1)] * L[c.segment] : os_[size_t(e + 1)] * (L[e + 1] - Vec3(0, .10f, 0)), b = os_[size_t(std::max(e + 1, c.segment - 1))] * L[std::max(e + 1, c.segment - 1)], G = a + .25f * (b - a);
    const Vec3 doigts = (os_[2].q * Vec3(-.45f, -.10f, s)).Normalized(), paume0 = os_[2].q * Vec3(-1, 0, .1f * s), paume = (paume0 - doigts * paume0.Dot(doigts)).Normalized();
    // Au repos ses doigts vont vers -Y, sa paume vers le milieu du corps.
    const Vec3 d0(0, -1, 0), p0(0, 0, s); auto base = [](Vec3 x, Vec3 y) { return JPH::Mat44(JPH::Vec4(x, 0), JPH::Vec4(y, 0), JPH::Vec4(x.Cross(y), 0), JPH::Vec4(0, 0, 0, 1)); };
    Repere main; main.q = (base(doigts, paume) * base(d0, p0).Transposed3x3()).GetQuaternion().Normalized(); const Vec3 W = G - doigts * .09f - paume * .095f + os_[2].q * Vec3(.14f, 0, -.10f * s) * doux(v);  // en versant, elle quitte la plaie : serrée contre lui, le monde la chassait d'un coup
    const float x = doux((c.t - .12f) / .50f); const Repere la = os_[2] * (c.os[2].inverse() * c.os[size_t(o + 3)]); const Vec3 w = la * L[o + 3]; main.q = glisse(la.q, main.q, x); main.p = w + x * (W - w) - main.q * L[o + 3];
    bras(o, main, 0, 9 * x * dt * Vec3(.94f, -.34f, 0));  // why: en travers du buste, son coude y entrait ; rendu au monde, il en était chassé à onze mètres par seconde
    arme_ = os_[2] * (c.os[2].inverse() * arme_); arme_.p = Vec3(arme_.p); return true;
}

// À terre, ses muscles vont encore : ce que chaque articulation vise à cet instant, et de quelle part de sa force.
bool Geste::agoniser(int segment, float t, int m, Quat& vers, float& part) {
    const bool jambe = (segment >= 9 && segment <= 11) || segment >= 16; const float dure = jambe ? 7.f : 4.5f; if (t > dure) return false;
    const float vie = std::clamp(t / .35f, 0.f, 1.f) * std::min(1.f, (dure - t) / 1.6f); const int k = m >= 12 ? 1 : 0; const float s = k ? 1.f : -1.f, f = t * 2.4f + (k ? PI : 0), o = std::sin(f); vers = Quat::sIdentity(); part = 0;
    switch (m >= 12 && m < 16 ? m - 7 : m >= 16 ? m - 7 : m) {
    case 1: case 2: vers = avant(jambe ? -.10f : .16f + .10f * std::sin(1.7f * t)) * cote((jambe ? .10f : .04f) * std::sin(2.4f * t)); part = .35f; break;
    case 3: case 4: vers = avant(jambe ? -.25f : .12f + .14f * std::sin(2.1f * t)) * lacet(.25f * std::sin(1.3f * t)); part = .55f; break;
    case 6: vers = jambe ? avant(-1.9f - .55f * o) * cote(-.25f * s) : avant(-.75f - .15f * o) * cote(-.20f * s); part = jambe ? .80f : .45f; break;  // il tend un bras devant lui, tire, puis l'autre
    case 7: vers = avant(jambe ? -.95f + .60f * o : -1.6f); part = jambe ? .80f : .45f; break;
    case 9: vers = avant(-.45f - .35f * o); part = .28f; break;
    case 10: vers = avant(.85f + .55f * o); part = .28f; break;
    case 11: part = .1f; break;
    default: break;
    }
    part *= vie; return true;
}
}  // namespace ep
