// Au-dessus des hanches, chaque muscle porte le poids de ce qui est après lui, et la part de l'arme que ses mains tiennent :
// sans cela les bras plient et la visée tombe. Le bassin et les jambes sont à Equilibre.cpp, qui lit `cible` et `charge`.
// Ce n'est qu'un ordre donné aux muscles, dans leurs limites : un coup, une chute ou une balle garde tout son effet.
#include "Articulations.hpp"
#include "Butees.hpp"
#include "Mecanique.hpp"

namespace sm {
using namespace JPH;
namespace {
Vec3 point(const V3& a) { return Vec3(a[0], a[1], a[2]); }
Quat tour(const Pose& a) { return Quat(a.q[0], a.q[1], a.q[2], a.q[3]); }
constexpr int BASSIN = 0, CUISSE_G = 9, EPAULE_D = 12, CUISSE_D = 16, SEGMENTS = 19, MAIN_G = 8, MAIN_D = 15, THORAX = 2, COU = 3, TETE = 4;
bool jambe(int m) { return m == BASSIN || (m >= CUISSE_G && m < EPAULE_D) || m >= CUISSE_D; }
}  // namespace

// L'ordre donné à un muscle : la posture, plus ce que le poids lui ferait perdre.
Quat Mecanique::cible(const Vive& x) const {
    const auto& e = m_.exemplaires[x.ex];
    return x.tenue * tour(posture(e, x.l.a)).Conjugated() * tour(posture(e, x.l.b));
}
void Mecanique::viser(Vive& x) {
    if (x.c) static_cast<Rotule*>(x.c.GetPtr())->pivot.SetTargetOrientationBS(cible(x));
}

// Ce que les mains de ce corps soulèvent. Un volant, une arme sur son pied : ce qu'elles ne sauraient lever repose ailleurs.
Mecanique::Charge Mecanique::charge(int ex) const {
    const int r = m_.exemplaires[ex].premierGrain;
    const Saisie* main = nullptr;
    float force = 0;
    for (auto& p : prises_) if (p.c && !p.leger && p.main >= r && p.main < r+SEGMENTS) { main = &p; force += p.force; }
    Charge c;
    if (!main) return c;
    for (int i : ensemble(m_.corpsDe[main->objet])) if (auto* b = corps(m_.membres[i].front())) {
        const float m = 1/b->GetMotionProperties()->GetInverseMass();
        c.masse += m; c.centre += m*Vec3(b->GetCenterOfMassPosition()); c.vitesse += m*b->GetLinearVelocity();
    }
    if (c.masse <= 0 || c.masse*m_.monde.GetGravity().Length() > force) return {};
    c.centre /= c.masse;
    c.vitesse /= c.masse;
    return c;
}

// Les corps sont encore dans leur posture. Le couple de chaque articulation est celui qui l'y laisserait immobile.
void Mecanique::porter(int ex) {
    const auto& e = m_.exemplaires[ex];
    const int r = e.premierGrain;
    if (e.actif->morceaux.size() < size_t(SEGMENTS)) return;
    std::vector<Saisie*> mains;
    for (auto& p : prises_) if (p.c && !p.leger && p.main >= r && p.main < r+SEGMENTS) mains.push_back(&p);
    // D'une seule main, la crosse serrée sous le bras fait l'autre appui : elle retient l'arrière, et la main porte plus que le poids.
    const bool calee = mains.size() == 1;
    if (calee) for (auto& p : prises_) if (p.c && p.cale && p.main == r+THORAX) { mains.push_back(&p); break; }
    if (mains.size() > 2) return;
    const Body* dos = corps(r+THORAX);
    if (!dos) return;
    // Couché, c'est le sol qui porte, sauf la tête qu'il relève pour viser.
    const bool couche = dos->GetRotation().RotateAxisY().GetY() < .5f;
    const Vec3 g = m_.monde.GetGravity();
    auto masse = [](const Body& b) { return 1/b.GetMotionProperties()->GetInverseMass(); };
    const Charge arme = charge(ex);
    const float m = arme.masse;
    const Vec3 c = arme.centre;
    // Deux mains se partagent l'arme comme deux tréteaux ; ce qui reste la fait basculer, et les poignets le retiennent.
    Vec3 lieu[2]; float part[2] = {1, 0};
    for (size_t i = 0; i < mains.size(); ++i) lieu[i] = Vec3(corps(mains[i]->objet)->GetWorldTransform()*mains[i]->manche);
    if (mains.size() == 2) {
        const Vec3 d = lieu[1]-lieu[0];
        part[1] = std::clamp((c-lieu[0]).Dot(d)/std::max(d.LengthSq(), 1e-6f), calee ? -1.f : 0.f, 1.f);
        part[0] = 1-part[1];
    }
    const Vec3 bascule = (c-part[0]*lieu[0]-part[1]*lieu[1]).Cross(m*g);
    for (size_t i = 0; i < mains.size() && !couche; ++i) if (!mains[i]->cale) {
        auto* c = static_cast<SixDOFConstraint*>(mains[i]->c.GetPtr());
        auto raideur = [&](SixDOFConstraintSettings::EAxis k) { return c->GetMotorSettings(k).mSpringSettings.mStiffness; };
        const Vec3 veut = -part[i]*bascule, roule = c->GetBody1()->GetRotation()*mains[i]->axe;
        const Vec3 t = veut/raideur(SixDOFConstraintSettings::RotationY)
                     + roule*veut.Dot(roule)*(1/raideur(SixDOFConstraintSettings::RotationX)-1/raideur(SixDOFConstraintSettings::RotationY));
        if (const float n = t.Length(); n > 1e-6f)
            c->SetTargetOrientationBS(c->GetBody1()->GetRotation().Conjugated()*Quat::sRotation(t/n, std::min(n, .1f))*(geste(ex) ? c->GetBody1()->GetRotation()*mains[i]->orientation.Conjugated() : c->GetBody2()->GetRotation()));  // refermée de travers, elle s'aligne pendant qu'il la ramène
    }
    std::vector<int> parent(SEGMENTS, -1);
    for (auto& x : liaisons_) if (x.ex == ex && x.l.muscle > 0) parent[x.b-r] = x.a-r;
    auto porteePar = [&](int k, int j) { while (k >= 0 && k != j) k = parent[k]; return k == j; };
    for (auto& x : liaisons_) if (x.ex == ex && x.l.muscle > 0 && x.c && !jambe(x.b-r)) {
        const int j = x.b-r;
        if (couche && j != COU && j != TETE) continue;
        const Body &a = *corps(x.a), &b = *corps(x.b);
        const Vec3 pivot = Vec3(b.GetWorldTransform()*point(x.l.lieu));
        Vec3 seul = Vec3::sZero(), tenu = Vec3::sZero();
        for (int k = 0; k < SEGMENTS; ++k) if (!jambe(k) && porteePar(k, j)) if (auto* s = corps(r+k))
            seul -= (Vec3(s->GetCenterOfMassPosition())-pivot).Cross(masse(*s)*g);
        for (size_t i = 0; i < mains.size(); ++i) if (porteePar(mains[i]->main-r, j))
            tenu -= (lieu[i]-pivot).Cross(part[i]*m*g)+part[i]*bascule;
        auto ordre = [&](Vec3 couple) {
            // Un axe sans jeu porte tout seul. Le pli tourne autour des axes du parent, la torsion autour du membre.
            const Vec3 y = b.GetRotation().RotateAxisY(), z = (a.GetRotation().RotateAxisZ()-y*y.Dot(a.GetRotation().RotateAxisZ())).Normalized();
            const Vec3 axes[] = {y.Cross(z), y, z};
            Vec3 q = Vec3::sZero();
            for (int i = 0; i < 3; ++i) if (x.l.minimum[i] < x.l.maximum[i])
                q += axes[i]*std::clamp(axes[i].Dot(couple), -x.l.muscle, x.l.muscle);
            q = a.GetRotation().InverseRotate(q)/x.l.raideur;
            const float n = q.Length();
            return n > 1e-6f ? Quat::sRotation(q/n, n) : Quat::sIdentity();
        };
        x.seul = ordre(seul);
        x.tenue = ordre(seul+tenu);
        viser(x);
    }
}

// L'arme est partie : les bras n'ont plus qu'eux-mêmes à porter.
void Mecanique::alleger(int main) {
    const int ex = m_.grains[main].exemplaire;
    for (auto& x : liaisons_) if (x.ex == ex && x.l.muscle > 0) { x.tenue = x.seul; viser(x); }
}

// Une balle dans un bras lui ouvre la main, et ce bras ne se tend plus.
void Mecanique::desarmer(int g, float energie) {
    if (energie < 5) return;
    int main = -1;
    std::erase_if(prises_, [&](Saisie& p) {
        const int k = p.main-m_.exemplaires[m_.grains[p.main].exemplaire].premierGrain;
        if ((k != MAIN_G && k != MAIN_D) || g > p.main || g < p.main-2) return false;
        if (p.c) ouvrir(p);
        main = p.main;
        return true;
    });
    if (main < 0) return;
    alleger(main);
    for (auto& x : liaisons_) if (x.b <= main && x.b >= main-2 && x.l.muscle > 0) {
        x.mou = true;
        if (x.c) for (auto t : {SixDOFConstraintSettings::RotationX, SixDOFConstraintSettings::RotationY, SixDOFConstraintSettings::RotationZ})
            static_cast<Rotule*>(x.c.GetPtr())->pivot.SetMotorState(t, EMotorState::Off);
    }
}
}  // namespace sm
