// Les segments restent libres dans le monde. Seuls les couples entre deux segments peuvent les redresser.
#include "Articulations.hpp"
#include "Equilibre.hpp"
#include "Mecanique.hpp"
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include "Butees.hpp"
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <numeric>

namespace sm {
using namespace JPH;
namespace {
Vec3 point(const V3& a) { return Vec3(a[0], a[1], a[2]); }
Quat rotation(const Pose& a) { return Quat(a.q[0], a.q[1], a.q[2], a.q[3]); }
using E = SixDOFConstraintSettings;
// Le premier axe de Jolt est celui de la torsion, ici la longueur du membre.
constexpr float CONTRE = 2;  // morceaux de pas, au plus, pour un corps pris contre une machine
constexpr int axes[] = {1, 2, 0};
constexpr E::EAxis tours[] = {E::RotationX, E::RotationY, E::RotationZ};
void tendre(SixDOFConstraint& c, bool actif) {
    for (auto k : tours) c.SetMotorState(k, actif ? EMotorState::Position : EMotorState::Off);
}
}  // namespace

Pose posture(const Exemplaire& x, int m) {
    if (!x.posture || size_t(m) >= x.posture->segments.size()) return {};
    return x.posture->segments[m];
}

MassProperties peserSegment(ShapeRefC& forme, const Grain& g, const Shape& coque, Vec3 origine) {
    MassProperties total = forme->GetMassProperties(), ancien = coque.GetMassProperties(), segment;
    const Vec3 centre = point(g.centre);
    Vec3 ecart = (centre - origine) * (g.masse / total.mMass);
    forme = new OffsetCenterOfMassShape(forme, ecart);
    Vec3 autour = forme->GetCenterOfMass();
    // Huygens dans un seul repère. Seule la masse de la coque est remplacée par celle mesurée.
    total.Translate(ecart);
    ancien.Translate(origine - autour);
    segment.mMass = g.masse;
    segment.mInertia = Mat44::sIdentity();
    segment.mInertia.SetDiagonal3(point(g.inertie));
    segment.Translate(centre - autour);
    total.mInertia = total.mInertia - ancien.mInertia + segment.mInertia;
    return total;
}

void Mecanique::musculature(int ex) {
    const auto& x = m_.exemplaires[ex];
    auto& a = *x.actif;
    Maintien r{ex, x.premierGrain, true, new GroupFilterTable(uint(a.morceaux.size()))};
    for (auto& l : a.liaisons) if (l.muscle) r.contacts->DisableCollision(l.a, l.b);
    muscles_.push_back(r);
}

// Le bras touche la poitrine et les jambes se heurtent. Seuls deux voisins directs partagent un pli.
bool Mecanique::contacts(int ex, int c) {
    for (auto& r : muscles_) if (r.ex == ex) for (int g : m_.membres[c]) if (m_.grains[g].segment()) {
        m_.monde.GetBodyInterfaceNoLock().SetCollisionGroup(m_.corps[c],
            CollisionGroup(r.contacts, CollisionGroup::GroupID(r.racine), CollisionGroup::SubGroupID(m_.grains[g].morceau)));
        return true;
    }
    return false;
}

void Mecanique::rotule(Vive& x, Body& a, Body& b) {
    const Liaison& l = x.l;
    E s;
    s.mSpace = EConstraintSpace::LocalToBodyCOM;
    s.mPosition1 = RVec3(point(l.lieu) - a.GetShape()->GetCenterOfMass());
    s.mPosition2 = RVec3(point(l.lieu) - b.GetShape()->GetCenterOfMass());
    s.mAxisX1 = s.mAxisX2 = Vec3::sAxisY();
    s.mAxisY1 = s.mAxisY2 = Vec3::sAxisZ();
    s.mSwingType = ESwingType::Pyramid;
    for (auto k : {E::TranslationX, E::TranslationY, E::TranslationZ}) s.MakeFixedAxis(k);
    for (int i = 0; i < 3; ++i) {
        auto k = tours[i];
        float bas = l.minimum[axes[i]], haut = l.maximum[axes[i]];
        s.MakeFreeAxis(k);
        if (bas < haut) s.mMaxFriction[k] = l.frottement;
        // why: Jolt tire autour des axes du membre déjà tourné ; l'avant-bras à demi retourné, le pli du coude passe par un axe que la butée ferme, et le bras tombait
        s.mMotorSettings[k] = MotorSettings(ESpringMode::StiffnessAndDamping, l.raideur, l.amorti, 0, l.muscle);
    }
    auto* rotule = new Rotule(a,b,s,l);
    x.c = rotule;
    auto& c = rotule->pivot;
    rotule->SetNumVelocityStepsOverride(36);
    rotule->SetNumPositionStepsOverride(22);
    viser(x);
    for (auto& r : muscles_) if (r.ex == x.ex) tendre(c, r.tient && !x.mou);
}

std::vector<int> Mecanique::aLacher(int c) const {
    auto groupe = ensemble(c);
    // Le geste replace l'ensemble une seule fois. Un objet déjà sorti de sa poche
    // ou un fragment qui s'est détaché ne doit pas remonter avec le porteur.
    for (auto& r : muscles_) {
        if (std::find(groupe.begin(), groupe.end(), m_.corpsDe[r.racine]) == groupe.end()) continue;
        const size_t attaches = groupe.size();
        for (size_t j = 0; j < m_.membres.size(); ++j) {
            if (m_.membres[j].empty()) continue;
            const int g = m_.membres[j].front();
            const auto& grain = m_.grains[g];
            if (grain.exemplaire != r.ex || grain.bout == m_.grains[r.racine].bout) continue;
            const auto* libre = corps(g);
            if (!libre) continue;
            // Une main ouverte ne suffit pas. Comme pour un creux devant une
            // explosion, mesurer la part réellement entourée de parois.
            int fermes = 0;
            const float portee = 3*libre->GetWorldSpaceBounds().GetSize().ReduceMax();
            for (int i = 0; i < 32; ++i) {
                float y = (2*i+1)/32.f-1, h = std::sqrt(1-y*y), a = 2.399963f*i;
                Vec3 d = Vec3(h*std::cos(a), y, h*std::sin(a))*portee;
                for (size_t k = 0; k < attaches; ++k) {
                    auto* b = corps(m_.membres[groupe[k]].front());
                    auto inv = b->GetInverseCenterOfMassTransform();
                    RayCastResult hit;
                    RayCast rayon{Vec3(inv*libre->GetCenterOfMassPosition()), inv.Multiply3x3(d)};
                    if (b->GetShape()->CastRay(rayon, SubShapeIDCreator(), hit)) { ++fermes; break; }
                }
            }
            if (fermes >= 20) groupe.push_back(int(j));
        }
        break;
    }
    // Ce que ses mains tiennent et ce qui pend à sa ceinture montent avec lui.
    for (auto& p : prises_) {
        const int a = m_.corpsDe[p.main], b = m_.corpsDe[p.objet];
        if (!p.c || a < 0 || b < 0 || std::find(groupe.begin(), groupe.end(), a) == groupe.end()) continue;
        for (int k : ensemble(b)) if (std::find(groupe.begin(), groupe.end(), k) == groupe.end()) groupe.push_back(k);
    }
    return groupe;
}

// Le travail d'une poussée est elle-même fois l'allure moyenne du pas : compté ainsi, il est exact.
// why: un corps qui se ramasse avant de toucher gagne de l'énergie sans rien heurter ; sans la mesurer, on ne le distingue pas d'un choc qui en crée
void Mecanique::peser(bool fini) {
    if (muscles_.empty()) return;
    for (auto& x : liaisons_) if (x.l.muscle && x.c && !x.ca.IsInvalid() && !mene(x.ex)) {
        const Body &A = *corps(x.a), &B = *corps(x.b); const Vec3 w = B.GetAngularVelocity() - A.GetAngularVelocity();
        if (!fini) { x.tour = w; x.axes = B.GetRotation() * x.c->GetConstraintToBody2Matrix().GetQuaternion(); }
        else { x.donne = A.IsActive() || B.IsActive() ? (x.axes * static_cast<const Rotule*>(x.c.GetPtr())->pivot.GetTotalLambdaMotorRotation()).Dot(.5f * (x.tour + w)) : 0; travail += x.donne; }
    }
}

// why: pris sous un camion, un genou forcé donnait ses deux cents reprises aux trois cents liaisons du camion : écraser quelqu'un figeait le jeu. Contre une machine, il résout son corps à part, comme à bord.
bool Mecanique::contreMachine(int ex) const {
    AABox boite;
    for (auto& x : liaisons_) if (x.ex == ex && x.l.muscle && x.c) for (int g : {x.a, x.b}) boite.Encapsulate(corps(g)->GetWorldSpaceBounds());
    if (!boite.IsValid()) return false;
    boite.ExpandBy(Vec3::sReplicate(.02f));
    struct Machines final : CollideShapeBodyCollector {
        const Monde* m; bool une = false;
        void AddHit(const BodyID& id) override {
            const Body* b = m->monde.GetBodyLockInterfaceNoLock().TryGetBody(id);
            if (b && b->IsDynamic() && b->GetUserData() < m->exemplaires.size() && m->exemplaires[b->GetUserData()].actif->machine.presente) { une = true; ForceEarlyOut(); }
        }
    } k; k.m = &m_;
    m_.monde.GetBroadPhaseQuery().CollideAABox(boite, k);
    return k.une;
}

// Les passes de calcul des liaisons d'un corps, pour ce morceau de pas.
// why: un pas coupé en douze rapproche déjà les corps douze fois ; toutes les passes d'un pas entier à chaque morceau faisaient la moitié du calcul d'une chute. Dès qu'une articulation est forcée, elles reviennent toutes, trois fois plus, et neuf fois plus pour la remettre en place : c'est rare, et une passe qui ne trouve plus rien à bouger arrête Jolt.
// why: un bras tombé sous le corps, l'épaule, le coude et le poignet à fond ensemble, porte le tronc entre le sol et la dernière butée ; avec moins de passes, l'appui du sol n'arrivait pas jusqu'au tronc et la butée cédait de près de 2°, une chute sur cinq. Plus de vitesse ou plus de place seule ne suffit pas : il faut les deux.
// Jolt donne à tout ce qui se touche le plus grand nombre demandé : l'équipement compte donc aussi.
// why: qui tient encore sur ses jambes gardait toutes ses passes, et les donnait à tous ceux qu'il touchait : un tas coûtait le double pour un seul. Au pas entier, rien ne change : c'est là que se joue son équilibre.
// why: dans une bataille trop lourde, un seul genou forcé donnait ses deux cents reprises aux six cents morceaux du tas où il était pris. Là, chacun prend le compte ordinaire d'un corps qui tombe dans un jeu.
void Mecanique::passes(double dt) {
    const double k = std::max(1., Simulation::PAS / dt);
    std::vector<char> la(m_.exemplaires.size(), 0); for (auto& x : liaisons_) if (x.c) la[size_t(x.ex)] = 1;  // celui qu'on a retiré de la scène ne demande plus rien
    for (auto& r : muscles_) if (la[size_t(r.ex)] && !mene(r.ex)) {
        const bool force = std::any_of(liaisons_.begin(), liaisons_.end(), [&](auto& x) { return x.ex == r.ex && x.l.muscle && x.c && static_cast<const Rotule*>(x.c.GetPtr())->forcee(); });
        auto part = [&](int plein, int moins) { return uint(std::max(int(std::ceil(plein / k - 1e-6)), moins)); };
        // why: ses passes étaient refaites pour chaque liaison du véhicule : le conducteur coûtait trois fois le camion. À bord, il prend le réglage de la machine et résout son propre corps d'un bloc.
        const Body *m = monture(r), *b = corps(r.racine);
        const bool abord = m ? m_.exemplaires[m_.grains[r.monture].exemplaire].actif->machine.presente : b && b->IsActive() && (porteur(*b, Vec3(b->GetCenterOfMassPosition()), 1.2f).la || (force && contreMachine(r.ex)));
        const bool assis = abord && r.tient && !(r.equilibre && r.equilibre->actif);
        std::vector<Rotule*> siens;
        for (auto& x : liaisons_) if (x.ex == r.ex && x.c && x.l.genre != Genre::Cable) {
            const int plein = x.l.muscle ? 36 : 80;
            x.c->SetNumVelocityStepsOverride(allegee ? (force ? 20 : 10) : abord ? 14 : force ? 100 : part(plein, 8));
            if (!x.l.muscle) continue;
            x.c->SetNumPositionStepsOverride(allegee ? (force ? 6 : 2) : abord ? 2 : force ? 200 : part(22, 4));
            auto& q = *static_cast<Rotule*>(x.c.GetPtr());
            q.bloc.clear(); q.menee = false;
            if (!abord || (assis && !force)) continue;
            siens.push_back(&q);
        }
        // why: démembré, le bras arraché suivait encore la première articulation du corps ; Jolt, qui ne les voit plus liés, les calculait sur deux cœurs à la fois, et la même explosion ne donnait pas deux fois la même scène.
        // Un bloc par morceau encore attaché : deux articulations y sont ensemble si elles partagent un corps qui bouge.
        std::vector<size_t> lot(siens.size()); std::iota(lot.begin(), lot.end(), size_t(0));
        const auto partagent = [](const Rotule& p, const Rotule& q) { for (const Body* u : {p.GetBody1(), p.GetBody2()}) if (u->IsDynamic() && (u == q.GetBody1() || u == q.GetBody2())) return true; return false; };
        for (size_t i = 1; i < siens.size(); ++i) for (size_t j = 0; j < i; ++j) if (lot[i] != lot[j] && partagent(*siens[i], *siens[j])) { const auto [x, y] = std::minmax({lot[i], lot[j]}); for (auto& k : lot) if (k == y) k = x; }
        for (size_t i = 0; i < siens.size(); ++i) {
            auto& q = *siens[i];
            if (lot[i] == i) { q.tours[0] = allegee ? (force ? 4 : 2) : force ? 8 : 3; q.tours[1] = allegee ? (force ? 8 : 3) : force ? 100 : 11; } else q.menee = true;
            siens[lot[i]]->bloc.push_back(&q);
        }
    }
    // why: Jolt donne à tout ce qui se touche le plus grand nombre demandé : la culasse d'un seul fusil tombé dans l'épave d'un camion faisait refaire quatre-vingts fois ses deux cent soixante-quinze liaisons, trois secondes durant. Tant qu'elle bouge, tout prend son réglage.
    const bool leger = epave || allegee;
    if (leger || allege_) {
        const uint n = leger ? 14 : 80; const auto suit = [&](int ex) { return !m_.exemplaires[ex].actif->machine.presente && std::none_of(muscles_.begin(), muscles_.end(), [&](auto& r) { return r.ex == ex; }); };
        for (auto& x : liaisons_) if (x.c && x.l.genre != Genre::Cable && !x.l.muscle && x.c->GetNumVelocityStepsOverride() != n && suit(x.ex)) x.c->SetNumVelocityStepsOverride(n);
        for (auto& l : loquets_) if (l.c && l.c->GetNumVelocityStepsOverride() != n && suit(l.ex)) l.c->SetNumVelocityStepsOverride(n);
        allege_ = leger;
    }
}

bool Mecanique::tombe() const { return std::any_of(muscles_.begin(), muscles_.end(), [&](auto& r) { auto* b = corps(r.racine); return !r.tient && b && b->IsActive(); }); }

int Mecanique::finesse(double dt) const {
    if (muscles_.empty()) return 1;
    // À l'approche du sol, suivre le bord du membre. À une butée, c'est la
    // rotation relative des deux voisins qui décide de la finesse nécessaire.
    float tous = 1;
    for (auto& r : muscles_) if (!mene(r.ex)) {
        float n = 1;
        for (auto& x : liaisons_) if (x.ex == r.ex && x.l.muscle && x.c) {
            const Body &a = *corps(x.a), &b = *corps(x.b);
            if (!a.IsActive() && !b.IsActive()) continue;
            n = std::max(n, (b.GetAngularVelocity()-a.GetAngularVelocity()).Length()*float(dt)/.008f);
            for (auto* p : {&a, &b}) {
                auto boite = p->GetWorldSpaceBounds();
                float v = std::max(0.f, -p->GetLinearVelocity().GetY()) + p->GetAngularVelocity().Length()*boite.GetExtent().Length();
                if (boite.mMin.GetY() < .008f+v*float(dt)) n = std::max(n, v*float(dt)/.003f);
            }
        }
        // why: chaque morceau de pas refait aussi la machine entière ; un corps roulé sous un camion le faisait calculer douze fois, et l'image prenait un quart de seconde.
        if (n > CONTRE && contreMachine(r.ex)) n = CONTRE;
        tous = std::max(tous, n);
    }
    return int(std::ceil(std::min(tous, 12.f)));
}

SixDOFConstraint& Mecanique::pivot(Vive& x) { return static_cast<Rotule*>(x.c.GetPtr())->pivot; }

// Ce qu'il a pris en main et qui l'emmène, tant qu'il est encore à sa place.
const Body* Mecanique::monture(const Maintien& r) const {
    const Body *b = corps(r.racine), *m = r.monture < 0 ? nullptr : corps(r.monture);
    return b && m && Vec3(b->GetCenterOfMassPosition()-m->GetCenterOfMassPosition()).Length() < r.loin ? m : nullptr;
}

// La vitesse de ce qui le transporte, sa monture ou le véhicule sous lui : au volant à cinquante à l'heure, il ne tombe pas.
Vec3 Mecanique::emporte(const Maintien& r) const {
    const Body* b = corps(r.racine);
    if (!b) return Vec3::sZero();
    if (const Body* m = monture(r)) return m->GetPointVelocity(b->GetCenterOfMassPosition());
    return porteur(*b, Vec3(b->GetCenterOfMassPosition()), 1.2f).allure;
}

// Ses muscles lâchent ; il ne lui reste que ses butées et ce qui frotte.
void Mecanique::abandonner(int ex) {
    for (auto& r : muscles_) if (r.ex == ex) {
        r.tient = false;
        for (auto& x : liaisons_) if (x.ex == r.ex && x.l.muscle && x.c)
            tendre(pivot(x), false);
        // À terre, ses doigts se relâchent comme le reste : l'arme lui échappe. Ce qu'il ne saurait soulever, un rebord, un volant, le retient encore.
        if (charge(r.ex).masse <= 0) continue;
        desserrer(r.ex);
    }
}
void Mecanique::desserrer(int ex) {
    const int racine = m_.exemplaires[ex].premierGrain;
    auto sienne = [&](const Saisie& p) { return p.main >= racine && p.main < racine + 19; };
    for (auto& p : prises_) if (p.c && sienne(p)) ouvrir(p);
    std::erase_if(prises_, sienne);
    alleger(racine);
}

void Mecanique::equilibre(float dt) {
    for (auto& r : muscles_) if (r.tient && !mene(r.ex)) {
        auto* b = corps(r.racine);
        if (!b || !b->IsActive()) continue;
        const bool debout = equilibrer(r, dt);
        if (debout) continue;
        auto& e = m_.exemplaires[r.ex];
        Vec3 haut = b->GetRotation() * Vec3::sAxisY();
        // why: assis dans ce qui roule, on se penche avec lui ; jugé contre le monde, il se croyait renversé dès que la caisse prenait un virage et s'abandonnait.
        const Body* m = monture(r);
        Vec3 but = (m ? m->GetRotation() * r.assis : rotation(posture(e, 0))) * Vec3::sAxisY();
        // Une fois renversé, les butées et le frottement passif prennent le relais.
        if (!(r.equilibre && r.equilibre->actif) && haut.Dot(but) > .78f && (b->GetLinearVelocity()-emporte(r)).LengthSq() < 9.f) continue;
        abandonner(r.ex);
    }
}
}  // namespace sm
