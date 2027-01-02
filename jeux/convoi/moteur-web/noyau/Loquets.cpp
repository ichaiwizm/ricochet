// Un pêne dans sa gâche. Battant et bâti sont articulés : ils ne se cognent jamais entre eux, tout ce que le pêne sent se calcule donc ici, d'après sa place et sa vitesse.
// Il ne fait rien de plus que des poussées égales et contraires sur les deux corps ; rien n'est tiré au sort, rien n'est compté en pas.
#include "Mecanique.hpp"
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <algorithm>
#include <cmath>

namespace sm {
using namespace JPH;
namespace {
constexpr float JEU = .15f;  // part de la course que le pêne garde de libre dans sa gâche (estimation)
Vec3 vec(const V3& a) { return Vec3(a[0], a[1], a[2]); }
V3 vec(Vec3Arg a) { return {a.GetX(), a.GetY(), a.GetZ()}; }
RVec3 point(const Body& c, const V3& p) { return c.GetCenterOfMassTransform() * (vec(p) - c.GetShape()->GetCenterOfMass()); }
// Ce que pèsent ensemble les deux corps, poussés l'un contre l'autre en ce point.
float masse(const Body& a, const Body& b, RVec3 p, Vec3 n) {
    float inv = 0;
    for (auto* c : {&a, &b}) if (c->IsDynamic()) { const Vec3 r = Vec3(p - c->GetCenterOfMassPosition()).Cross(n); inv += c->GetMotionProperties()->GetInverseMass() + r.Dot(c->GetInverseInertia().Multiply3x3(r)); }
    return inv > 0 ? 1 / inv : 0;
}
// La part de vitesse que rendent deux matières qui se heurtent, comme au contact (Simulation.cpp, `regler`).
float rebond(const Matiere& x, const Matiere& y, float v) {
    return std::sqrt(std::min(.9f, (x.elasticite / x.rigidite + y.elasticite / y.rigidite) / (1 / x.rigidite + 1 / y.rigidite) * std::pow(std::max(v, .5f) / 1.5f, -.5f)));
}
}  // namespace

void Mecanique::poserLoquets(int ex) {
    auto& x = m_.exemplaires[ex];
    const Actif& a = *x.actif;
    const float e = x.echelle;
    for (size_t k = 0; k < a.ouvertures.size(); ++k) for (Loquet l : a.ouvertures[k].loquets) {
        const int n = int(a.morceaux.size());
        if (l.a < 0 || l.b < 0 || l.a >= n || l.b >= n || l.a == l.b || l.course <= 0) continue;
        Verrou v; v.ex = ex; v.a = l.a + x.premierGrain; v.b = l.b + x.premierGrain;
        v.lie = std::any_of(a.liens.begin(), a.liens.end(), [&](auto& q) { return (q.a == l.a && q.b == l.b) || (q.a == l.b && q.b == l.a); });
        v.lie &= !a.ouvertures[k].neeOuverte();
        if (v.lie) v.etat = Pene::Clos;
        for (size_t j = 0; j < a.ouvertures.size(); ++j) if (auto& q = a.ouvertures[j].verrous; j == k || std::any_of(q.begin(), q.end(), [&](auto& w) { return (w.first == l.a && w.second == l.b) || (w.first == l.b && w.second == l.a); })) v.ouvertures.push_back(int(j));
        l.lieu = vec(vec(l.lieu) * e); l.lieu2 = vec(vec(l.lieu2) * e);
        l.axe = vec(vec(l.axe).NormalizedOr(Vec3::sAxisZ())); l.axe2 = vec(vec(l.axe2).NormalizedOr(Vec3::sAxisZ()));
        l.course *= e; l.travers *= e; l.charge *= e * e * e; l.force *= e * e;
        v.l = l; loquets_.push_back(v);
    }
}
void Mecanique::lacherLoquet(Verrou& l) {
    if (l.c) m_.monde.RemoveConstraint(l.c);
    l.c = nullptr; l.ca = l.cb = BodyID(); l.appui = Appui::Aucun; l.effort = 0;
}
// Les corps ont changé : un pêne pris retrouve les siens, un verrou rompu sans la main emporte son loquet.
void Mecanique::reprendreLoquets() {
    for (auto& l : loquets_) {
        if (l.rompu) continue;
        const Body *A = corps(l.a), *B = corps(l.b);
        if (l.c && (!A || !B || l.ca != A->GetID() || l.cb != B->GetID())) lacherLoquet(l);
        if (!A || !B) { if (l.etat == Pene::Pris) l.etat = Pene::Libre; continue; }
        if (l.etat == Pene::Clos && A != B) l.rompu = true;
        if (l.etat == Pene::Pris && !l.c) { if (A == B) l.etat = Pene::Libre; else appuyer(l, Appui::Tient); }
    }
}
// Une balle dans la serrure : comme un boulon sur son chemin (Simulation::frapper), pêne et gâche perdent ce qu'elle y laisse, et ne tiennent plus que ce qui reste. Ouverte, la porte ne prendra plus.
void Mecanique::percerLoquets(int g, float energie, Vec3 entree, Vec3 sortie, double t) {
    const Vec3 l = sortie - entree;
    for (auto& k : loquets_) if (!k.rompu && (k.a == g || k.b == g)) {
        const Vec3 c = vec(k.a == g ? k.l.lieu : k.l.lieu2) - entree;
        if ((c - l * std::clamp(c.Dot(l) / std::max(l.LengthSq(), 1e-12f), 0.f, 1.f)).Length() >= BOULON) continue;
        const float tenait = k.l.force * CEDE_M;
        k.l.force -= energie / CEDE_M;
        if (k.l.force > 0) continue;
        k.rompu = true;
        if (k.etat == Pene::Clos) continue;  // le lien du départ le tient encore, ou cède du même coup avec son propre bruit
        auto& bi = m_.monde.GetBodyInterfaceNoLock();
        for (int x : {k.a, k.b}) if (int q = m_.corpsDe[x]; q >= 0) bi.ActivateBody(m_.corps[q]);
        if (k.etat == Pene::Pris) if (const Body* B = corps(k.b)) bruits_.push_back({true, t, k.a, k.b, Vec3(point(*B, k.l.lieu2)), tenait});
        lacherLoquet(k); k.etat = Pene::Libre;
    }
}
void Mecanique::liberer(int ex, int k, const std::function<bool(int, int)>& tient) {
    auto& bi = m_.monde.GetBodyInterfaceNoLock(); const auto& a = *m_.exemplaires[ex].actif;
    for (int r : a.ouvertures[k].liaisons) for (auto& l : liaisons_) if (l.ex == ex && l.cran && l.l.id == a.liaisons[r].id) { delier(l); l.cran = false; }
    for (auto& l : loquets_) if (l.ex == ex && !l.rompu && std::find(l.ouvertures.begin(), l.ouvertures.end(), k) != l.ouvertures.end()) {
        if (l.etat == Pene::Clos && !tient(l.l.a, l.l.b)) { l.rompu = true; continue; }  // un choc l'avait déjà cassé, un autre verrou tenait encore
        if (l.etat == Pene::Pris) for (int g : {l.a, l.b}) if (int c = m_.corpsDe[g]; c >= 0) bi.ActivateBody(m_.corps[c]);
        lacherLoquet(l);
        l.etat = Pene::Tire; l.tenu = false;
    }
}
bool Mecanique::pris(int ex, int k) const { return std::any_of(loquets_.begin(), loquets_.end(), [&](auto& l) { return l.ex == ex && l.etat == Pene::Pris && std::find(l.ouvertures.begin(), l.ouvertures.end(), k) != l.ouvertures.end(); }); }
bool Mecanique::loquet(int ex, int k) const { return std::any_of(loquets_.begin(), loquets_.end(), [&](auto& l) { return l.ex == ex && !l.rompu && std::find(l.ouvertures.begin(), l.ouvertures.end(), k) != l.ouvertures.end(); }); }

// Où est le pêne, vu de la gâche : x, ce qu'il a dépassé (négatif avant d'arriver) ; y et z, de côté.
Vec3 Mecanique::penetre(const Verrou& l, float* vite) const {
    const Body &A = *corps(l.a), &B = *corps(l.b);
    const RVec3 pa = point(A, l.l.lieu), pb = point(B, l.l.lieu2);
    const Vec3 n = vec(l.l.axe), t = n.GetNormalizedPerpendicular(), d = A.GetRotation().InverseRotate(Vec3(pb - pa));
    if (vite) *vite = (B.GetPointVelocity(pb) - A.GetPointVelocity(pb)).Dot(A.GetRotation() * n);
    return Vec3(d.Dot(n), d.Dot(t), d.Dot(n.Cross(t)));
}
// Assez droit pour entrer : l'écart de côté, et le bout d'un pêne long de sa course que son biais écarte.
bool Mecanique::enFace(const Verrou& l, Vec3 d) const {
    const Vec3 n = corps(l.a)->GetRotation() * vec(l.l.axe), m = corps(l.b)->GetRotation() * vec(l.l.axe2);
    return std::hypot(d.GetY(), d.GetZ()) <= l.l.travers && n.Dot(m) > 0 && n.Cross(m).Length() * l.l.course <= l.l.travers;
}
void Mecanique::appuyer(Verrou& l, Appui que) {
    if (l.appui == que) return;
    const float effort = l.effort;
    lacherLoquet(l);
    if (que == Appui::Aucun) return;
    Body &A = *corps(l.a), &B = *corps(l.b);
    using E = SixDOFConstraintSettings;
    E s;
    s.mSpace = EConstraintSpace::LocalToBodyCOM;
    s.mPosition1 = RVec3(vec(l.l.lieu) - A.GetShape()->GetCenterOfMass()); s.mPosition2 = RVec3(vec(l.l.lieu2) - B.GetShape()->GetCenterOfMass());
    s.mAxisX1 = vec(l.l.axe); s.mAxisY1 = s.mAxisX1.GetNormalizedPerpendicular(); s.mAxisX2 = vec(l.l.axe2); s.mAxisY2 = s.mAxisX2.GetNormalizedPerpendicular();
    switch (que) {
        case Appui::Passe: s.mMaxFriction[E::TranslationX] = l.l.charge; break;  // il rentre contre son ressort : cette force, tout au long de la course
        case Appui::Bute: s.SetLimitedAxis(E::TranslationX, -FLT_MAX, -l.l.course); break;
        default:
            s.SetLimitedAxis(E::TranslationX, -JEU * l.l.course, JEU * l.l.course);
            for (auto a : {E::TranslationY, E::TranslationZ}) s.SetLimitedAxis(a, -l.l.travers, l.l.travers);
    }
    l.c = s.Create(A, B); l.ca = A.GetID(); l.cb = B.GetID(); l.appui = que; l.effort = effort;
    l.c->SetNumVelocityStepsOverride(m_.exemplaires[l.ex].actif->machine.presente || epave || allegee ? 14 : 80);
    m_.monde.AddConstraint(l.c);
}

void Mecanique::loquetsAvant(float h) {
    for (auto& l : loquets_) {
        l.vu = false; l.mene = std::max(0.f, l.mene - h);
        if (l.rompu || l.etat == Pene::Clos || l.etat == Pene::Pris) continue;
        Body *A = corps(l.a), *B = corps(l.b);
        if (!A || !B || A == B || (!A->IsActive() && !B->IsActive())) continue;
        const bool main = main_ >= 0 && (main_ == m_.corpsDe[l.b] || main_ == m_.corpsDe[l.a]);
        const Vec3 d = penetre(l, &l.vite);
        l.avant = d; l.vu = true;
        const float jeu = JEU * l.l.course, bout = d.GetX() + l.vite * h;  // là où ce pas l'amène
        if (l.etat == Pene::Tire) {
            // Lâchée, la poignée laisse le pêne ressortir : resté en place, il se reprend.
            if (main) l.tenu = true;
            else if (std::exchange(l.tenu, false)) { l.etat = Pene::Libre; if (std::fabs(d.GetX()) <= jeu && enFace(l, d)) l.mene = 2 * h; }
        }
        if (main && l.etat == Pene::Libre) l.mene = 2 * h;
        Appui que = Appui::Aucun;
        // Il vient de devant, et ce pas le mène dans la course du pêne. La main qui le referme appuie ce qu'il faut pour le rentrer ; lancé, il le paie de son élan.
        if (l.etat == Pene::Libre && l.l.charge > 0 && d.GetX() < -jeu && bout > -l.l.course && std::hypot(d.GetY(), d.GetZ()) < l.l.travers + l.l.course && l.vite > -.01f) {
            que = enFace(l, d) ? l.mene > 0 ? Appui::Aucun : Appui::Passe : d.GetX() < -.9f * l.l.course ? Appui::Bute : l.appui;
            if (que == Appui::Bute && l.vite > 0) {  // de travers, il frappe le bord de la gâche et repart ; il en rend ce que rendent leurs deux matières
                auto& f = *m_.exemplaires[l.ex].actif;
                const RVec3 p = point(*B, l.l.lieu2); const Vec3 n = A->GetRotation() * vec(l.l.axe), q = n * (masse(*A, *B, p, n) * l.vite * (1 + rebond(f.matieres[m_.grains[l.a].matiere], f.matieres[m_.grains[l.b].matiere], l.vite)));
                if (l.vite > .05f) { if (B->IsDynamic()) B->AddImpulse(-q, p); if (A->IsDynamic()) A->AddImpulse(q, p); }
            }
        }
        appuyer(l, que);
    }
}
// Il est entré : la gâche le tient. Le battant arrêté par sa butée en repart un peu, et c'est le pêne qui le retient ; claquée trop fort, la porte le casse.
void Mecanique::prendre(Verrou& l, double t) {
    Body &A = *corps(l.a), &B = *corps(l.b);
    appuyer(l, Appui::Aucun); appuyer(l, Appui::Tient);
    l.etat = Pene::Pris;
    const RVec3 p = point(B, l.l.lieu2); const Vec3 n = A.GetRotation() * vec(l.l.axe);
    const float m = masse(A, B, p, n); float reste = 0; (void)penetre(l, &reste);
    if (l.vite > .05f && reste < .5f * l.vite) {
        auto& f = *m_.exemplaires[l.ex].actif;
        const Vec3 q = n * (m * (std::max(0.f, reste) + rebond(f.matieres[m_.grains[l.a].matiere], f.matieres[m_.grains[l.b].matiere], l.vite) * l.vite));
        if (B.IsDynamic()) B.AddImpulse(-q, p);
        if (A.IsDynamic()) A.AddImpulse(q, p);
    }
    bruits_.push_back({false, t, l.a, l.b, Vec3(p), std::max(.02f, l.l.charge * l.l.course), std::max(.1f, std::fabs(l.vite)), std::min(m, m_.grains[l.b].masse)});  // le claquement du pêne ; celui du battant est à la butée
    for (auto id : {l.ca, l.cb}) m_.monde.GetBodyInterfaceNoLock().ActivateBody(id);
}
void Mecanique::loquetsApres(float h, double t) {
    bool change = false;
    for (auto& l : loquets_) {
        if (l.rompu || !corps(l.a) || !corps(l.b)) continue;
        if (l.etat == Pene::Pris && l.c) {
            const Vec3 q = static_cast<SixDOFConstraint*>(l.c.GetPtr())->GetTotalLambdaPosition();
            l.effort += (q.Length() / h - l.effort) * std::min(1.f, h / LISSAGE);
            if (l.effort > l.l.force) {
                bruits_.push_back({true, t, l.a, l.b, Vec3(point(*corps(l.b), l.l.lieu2)), l.effort * CEDE_M});
                lacherLoquet(l); l.etat = Pene::Libre; l.rompu = change = true;
            }
            continue;
        }
        if (!l.vu) continue;
        const float jeu = JEU * l.l.course;
        const Vec3 d = penetre(l), u = l.avant;
        if (l.etat == Pene::Tire) { if (d.GetX() < -l.l.course || d.Length() > 2 * (l.l.course + l.l.travers)) l.etat = Pene::Libre; continue; }
        // Le pas l'a-t-il fait arriver en place, jugé sur tout son trajet : lancé fort, il la traverserait entre deux pas.
        if (d.GetX() < -jeu || u.GetX() > jeu || (l.l.charge <= 0 && l.mene <= 0)) continue;
        const float k = u.GetX() >= -jeu || d.GetX() <= u.GetX() ? 1 : std::clamp((-u.GetX()) / (d.GetX() - u.GetX()), 0.f, 1.f);
        if (l.appui == Appui::Bute || !enFace(l, u + (d - u) * k)) continue;
        prendre(l, t); change = true;
    }
    if (change) articuler();
}
}  // namespace sm
