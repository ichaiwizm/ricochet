#include "Decor.hpp"
#include "Eclats.hpp"
#include "Chacune.hpp"
#include "Chaine.hpp"
#include "Plante.hpp"
#include "Rafales.h"
#include "Coque.hpp"
#include "Enveloppe.hpp"
#include "Freins.hpp"
#include "Tirs.hpp"
#include "Mecanique.hpp"
#include "Solidite.hpp"
#include "Gomme.hpp"
#include "Envers.hpp"
#include "Articulations.hpp"
#include "Peau.hpp"
#include "Tissu.hpp"
#include "Toile.hpp"
#include "Deformation.hpp"
#include "Feu.hpp"

#include <Jolt/Jolt.h>
#include "JoltCommun.hpp"
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Geometry/RayAABox.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/CollisionDispatch.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/SimShapeFilter.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/PlaneShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/ScaledShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Geometry/RayAABox.h>
#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <map>
#include <set>
#include <tuple>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <mutex>
#ifdef __APPLE__
#include <pthread.h>
#endif
#include <numeric>
#include <set>
#include <shared_mutex>
#include <unordered_map>

using namespace JPH;

namespace sm {
namespace {
constexpr ObjectLayer FIXE = 0, MOBILE = 1, EPARS = 2;  // EPARS + 2 × exemplaire : les morceaux d'un objet qu'un souffle vient de défaire (`disperser`) ; + 1 : les membres d'un corps, qui se cognent toujours entre eux
constexpr double ADIEU = .25;  // s : ce qu'on suit encore d'une balle qui ne touchera plus rien
constexpr float PART_CINETIQUE = .12f;   // part de l'énergie laissée qui met la matière en mouvement ; le reste chauffe et déchire
constexpr float PART_CHOC = .35f;        // un choc lent chauffe moins qu'une balle : une plus grande part fend la matière
constexpr float ARRACHE_BALLE = 3;      // une balle rompt les fibres du bois autour d'elle sur trois fois son passage (estimation)
constexpr float ECRASE = .5f;             // ce qu'un grain s'aplatit avant de ne plus tenir à rien (estimation) ; la chair de pomme rompt à 0,4 MPa dès 0,15 (Stropek et Golacki 2022)
constexpr float RAYON_CAVITE = .012f;     // plus large quand les morceaux de la matière sont plus gros
constexpr float CHOC_MINI = 3;            // m/s, aucun objet n'encaisse plus sans qu'on regarde ce qui casse
constexpr float FRAGILE = 1.6f;           // part de la matière dans la vitesse qu'elle supporte (estimation)
constexpr float GRAND = .5f;              // m, en dessous un objet s'arrête tout entier et garde CHOC_MINI (estimation)
constexpr float COGNE = 15, COGNE_FOULE = 2000, SOUFFLE_BLOC = .5f;  // J, m/s : ce qui, touchant un véhicule mené d'un bloc, le rend vrai (Rouler.inc)
constexpr int REVEILLE = 1;  // morceaux de pas, au plus, pour les corps qui tombent tant qu'un véhicule rendu vrai bouge encore : à deux, les hommes projetés le faisaient calculer deux fois pendant deux secondes, sans qu'aucune articulation s'ouvre moins
constexpr float REPREND_BLOC = 1.5f;  // s : après un coup, le temps que tout ce qui casse ait cassé
constexpr float POUSSEE = .1f;             // m/s, en dessous deux corps s'appuient seulement (estimation)
constexpr double DUREE_CHOC = .05;          // s, un choc se juge sur tout ce temps, pas pas à pas (estimation)
constexpr float ECART_APPUIS = .25f;     // m
constexpr float REBOND = .3f;
constexpr float SOL = 100000;           // le sol porte jusque-là, m ; il s'arrêtait à 2 km, et ce qui roulait plus loin tombait dessous
constexpr float BRAS = 2000;            // la plus grande force d'une main, N
constexpr float DOIGTS = 60;            // N, ce que le bout des doigts pousse sans y mettre le bras (estimation)
constexpr float PULPE = 2000;           // N/m : la pulpe d'un doigt s'écrase d'un millimètre sous 2 N (estimation)
constexpr float SENTIR = .0003f;         // m : l'écart où la main compense tout le frottement (estimation)
constexpr float LESTE = 2;               // m/s : la main qui mène une pièce, sans l'élan d'un coup (estimation)
constexpr float ELAN_ECLATS = .35f;
constexpr float PART_BROIE = .10f;      // de l'énergie qui passe par une silhouette, ce que la chair en garde à se rompre (estimation : l'onde s'y réfléchit presque toute ; les gaz et les éclats de la charge font le reste)
constexpr float PART_SOUFFLE = .35f;     // part d'une explosion contenue qui pousse la matière ; le reste part en chaleur et en bruit
constexpr float ECART_LAME = .22f;       // m/s, vitesse à laquelle l'épaisseur de la lame écarte les deux côtés
constexpr float ALLONGE = .005f;         // m, ce que le métal d'une attache s'allonge avant de céder
constexpr float ENFONCE = .005f;         // m, course sur laquelle la matière freine un poids
constexpr float GRAIN_MINI = 1.2e-7f;    // m3, en dessous un grain ne se refend plus
constexpr size_t GRAINS_MAX = 3600;
// Jolt fixe d'avance le nombre de corps et n'en rend plus au-delà ; un morceau fait au plus un corps, aucun ne naît donc passé ce compte.
constexpr size_t MORCEAUX_MAX = 48000;
constexpr uint DECOR_MAX = 8192;         // corps immobiles d'un décor
constexpr double EPARS_S = .15;          // s : le temps, au moins, que mettent les morceaux d'un objet soufflé à s'écarter (`disperser`)
constexpr float CASSANT = 100;           // taille d'un bout rapportée à la zone qui se déchire devant une fissure ; au-delà il éclate au lieu de se percer : brique 900, mortier 300, bois 60, pomme et acier sous 10 (seuil estimé)
constexpr size_t ECLATS_MAX = 12;        // éclats d'un seul bout touché

struct Couches final : BroadPhaseLayerInterface {
    uint GetNumBroadPhaseLayers() const override { return 2; }
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer l) const override { return BroadPhaseLayer(BroadPhaseLayer::Type(l != FIXE)); }
};
struct FiltreLarge final : ObjectVsBroadPhaseLayerFilter {
    bool ShouldCollide(ObjectLayer a, BroadPhaseLayer b) const override { return a != FIXE || b != BroadPhaseLayer(FIXE); }
};
struct FiltrePaire final : ObjectLayerPairFilter {
    bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override { return (a != FIXE || b != FIXE) && (a < EPARS || b < EPARS || a / 2 != b / 2 || (a & b & 1)); }
};

// Ceux du même objet que ce morceau ou ce membre ne voit pas encore.
struct Freres final : ObjectLayerFilter { ObjectLayer c; explicit Freres(ObjectLayer x) : c(x) {} bool ShouldCollide(ObjectLayer l) const override { return l >= EPARS && l / 2 == c / 2 && !(l & c & 1); } };
struct Mobiles final : ObjectLayerFilter { bool ShouldCollide(ObjectLayer l) const override { return l != FIXE; } };

// L'énergie de mouvement d'un corps, rotation comprise, J.
static float mouvement(const MotionProperties* p, Quat q, Vec3 v, Vec3 tour) {
    Vec3 w = (q * p->GetInertiaRotation()).InverseRotate(tour), k = p->GetInverseInertiaDiagonal();
    float e = .5f * v.LengthSq() / p->GetInverseMass();
    for (int i = 0; i < 3; ++i) if (k[i] > 0) e += .5f * w[i] * w[i] / k[i];
    return e;
}
static float mouvement(const Body& c) { return mouvement(c.GetMotionProperties(), c.GetRotation(), c.GetLinearVelocity(), c.GetAngularVelocity()); }
constexpr float MIETTE = .06f;         // m : plus petit que ça, un éclat posé dort dès qu'un dixième de seconde ne le déplace plus et se calcule en moins de passes
constexpr float CALME = .03f;          // m/s : au-dessus, il bouge encore à l'œil
constexpr uint32 FOULE = 96;          // corps éveillés à partir desquels d'autres cœurs aident
constexpr float CHOC_FRERES = 2;  // m/s, entre deux débris du même assemblage
constexpr float FLANC = .5f;     // au-delà de 30° de la bande, un pneu touche par le flanc
constexpr float SECOUE = .1f;     // m/s : ce qu'un choc doit changer à un corps articulé pour que ses liaisons repartent de zéro
constexpr float ENFOUI = .005f;    // m : ce qui est plus bas a été poussé sous le sol, pas posé dessus
constexpr float AFFLEURE = .0005f; // m : ce qui vient de toucher le sol y est juste assez entré pour que le choc se voie
constexpr float CEDE_CALE = .05f;  // part de l'enfoncement de trop qu'un morceau coincé cède à chaque pas
constexpr float FRAPPE = 3;       // m/s : une arme menée plus vite sur quelqu'un le frappe ; plus lentement, on la lui tend (estimation, deux fois l'allure d'un pas)
constexpr float CHOC_VIF = .1f;   // m/s : ce qui se touche moins vite ne peut rien rendre qui se voie
constexpr float PUISSANCE = 5;  // W/kg : ce qu'un homme donne sans peine un instant, le quart de ce qu'il met à sauter. Estimation.
constexpr float CHOC_LOURD = .002f;  // J : sauf s'il est lourd ; un éclat pris sous le pied d'un mur le soulevait
struct Choc { BodyID a, b; SubShapeID sa, sb; Vec3 point; float vitesse; Vec3 normale; bool pousse = false, air = false; Vec3 vite = Vec3::sZero(); };  // b invalide : le sol ; air : un pneu entre les deux ; pousse : trop lent pour abîmer seul, compte dans la poussée ; vite : le rapprochement entier, dont vitesse est la part de face
struct Appui { BodyID a, b; SubShapeID sa, sb; };
struct Heurt { BodyID a, b; SubShapeID sa, sb; Vec3 p; float vn, vt, roule, m, energie, mu, perte; int exemplaire; bool neuf; };  // pour le son
// Note les chocs et les appuis pendant un pas ; la casse se décide après, monde déverrouillé.
struct Avant { float energie; Vec3 v, w; };
struct Entendu { std::vector<Choc> chocs; std::vector<Appui> appuis; std::vector<Heurt> heurts; std::vector<Touche> touches; std::vector<std::pair<BodyID, float>> enfouis; std::vector<std::pair<BodyID, Avant>> avant; std::vector<std::pair<BodyID, BodyID>> vifs, lents; };  // vifs : qui se heurte (`borner`) ; lents : qui se touche sans bouger encore
struct Ecoute final : ContactListener, Entendu {
    // why: Jolt appelle depuis plusieurs fils ; chacun écrit dans son seau, `reunir` les verse ensuite dans un ordre qui ne dépend que des corps
    struct alignas(128) Seau : Entendu { std::mutex verrou; };
    std::array<Seau, 8> seaux;
    std::unique_lock<std::mutex> mien(Seau*& s) { static std::atomic<unsigned> suivant{0}; thread_local const unsigned moi = suivant++; s = &seaux[moi % seaux.size()]; return std::unique_lock(s->verrou); }
    void reunir() {
        auto verser = [](auto& de, auto& vers) { vers.insert(vers.end(), de.begin(), de.end()); de.clear(); };
        for (auto& s : seaux) { verser(s.chocs, chocs); verser(s.appuis, appuis); verser(s.heurts, heurts); verser(s.touches, touches); verser(s.enfouis, enfouis); for (auto& a : s.avant) avant.emplace(a); s.avant.clear(); verser(s.vifs, vifs); verser(s.lents, lents); }
        auto rang = [](auto& x) { return std::tuple(x.a.GetIndexAndSequenceNumber(), x.b.GetIndexAndSequenceNumber(), x.sa.GetValue(), x.sb.GetValue()); };
        auto ranger = [&](auto& l) { std::sort(l.begin(), l.end(), [&](auto& x, auto& y) { return rang(x) < rang(y); }); };
        ranger(chocs); ranger(appuis); ranger(heurts);
    }
    static const Matiere& matiere(const Body& c, const SubShapeID& s) { return *reinterpret_cast<const Matiere*>(c.GetShape()->GetSubShapeUserData(s)); }
    void entendre(Entendu& s_, const Body& a, const Body& b, const ContactManifold& m, const ContactSettings& r, float perte, bool neuf) {
        RVec3 p = m.GetWorldSpaceContactPointOn1(0);
        Vec3 n = m.mWorldSpaceNormal, dv = a.GetPointVelocity(p) - b.GetPointVelocity(p);
        float vn = n.Dot(dv), vt = (dv - n * vn).Length(), im = 0, tour = 0;
        for (auto* c : {&a, &b}) if (!c->IsStatic()) {
            Vec3 k = Vec3(p - c->GetCenterOfMassPosition()).Cross(n);
            im += c->GetMotionProperties()->GetInverseMass() + k.Dot(c->GetInverseInertia().Multiply3x3(k));
            // why: ce qui roule avance sur ce qui le porte ; une cartouche dans une jeep lancée ne roule pas à la vitesse de la jeep
            const Body& sous = c == &a ? b : a; const bool pose = sous.IsStatic(); const Vec3 u = c->GetLinearVelocity() - (pose ? Vec3::sZero() : sous.GetPointVelocity(c->GetCenterOfMassPosition())), w = c->GetAngularVelocity() - (pose ? Vec3::sZero() : sous.GetAngularVelocity());
            tour = std::max(tour, (u - n * n.Dot(u)).Length() * (w.LengthSq() > .01f));
        }
        if (im <= 0 || (neuf ? vn < .03f : vt < .02f && tour < .02f)) return;
        // Le corps mobile d'abord ; le sol n'a pas de corps.
        bool s = a.IsStatic(); const Body &x = s ? b : a, &y = s ? a : b;
        s_.heurts.push_back({x.GetID(), y.IsStatic() ? BodyID() : y.GetID(), s ? m.mSubShapeID2 : m.mSubShapeID1, s ? m.mSubShapeID1 : m.mSubShapeID2, Vec3(p), vn, vt, tour, 1 / im,
                          .5f * vn * vn / im * perte, r.mCombinedFriction, perte, !y.IsStatic() && x.GetUserData() == y.GetUserData() ? int(x.GetUserData()) : -1, neuf});
    }
    // Au contact, les deux matières touchées décident du rebond, du frottement et de ce qui est perdu.
    void regler(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& r, bool neuf = false, bool air = false) {
        const Matiere &x = matiere(a, m.mSubShapeID1), &y = matiere(b, m.mSubShapeID2);
        RVec3 p = m.GetWorldSpaceContactPointOn1(0);
        float vn = std::fabs(m.mWorldSpaceNormal.Dot(a.GetPointVelocity(p) - b.GetPointVelocity(p)));
        // La plus souple des deux s'écrase et prend l'énergie ; au-delà de l'élastique elle en rend de moins en moins (rebond en v^-1/4).
        float mou = 1 / x.rigidite + 1 / y.rigidite, rendu = (x.elasticite / x.rigidite + y.elasticite / y.rigidite) / mou;
        rendu = std::min(.9f, rendu * std::pow(std::max(vn, .5f) / 1.5f, -.5f));
        r.mCombinedRestitution = std::sqrt(rendu);
        r.mCombinedFriction = std::sqrt(x.frottement * y.frottement);
        // why: Jolt frotte chaque corps à son propre point de contact, écartés de l'enfoncement ; sur un éclat coincé cet écart fait tourner seul tout ce qui le serre
        if (!a.IsStatic() && !b.IsStatic() && m.mPenetrationDepth > 0) {
            auto mince = [](const Body& c) { return c.GetShape()->GetLocalBounds().GetExtent().ReduceMin(); };
            r.mCombinedFriction *= std::max(0.f, 1 - 2 * m.mPenetrationDepth / std::min(mince(a), mince(b)));
        }
        Seau* s; auto tient = mien(s);
        entendre(*s, a, b, m, r, 1 - rendu, neuf);
        // Se frotter compte autant que se cogner, et tourner ensemble aussi : deux pièces emmêlées se relançaient l'une l'autre sans glisser.
        float vif = 0; for (uint i = 0; i < m.mRelativeContactPointsOn1.size(); ++i) { const RVec3 q = m.GetWorldSpaceContactPointOn1(i); vif = std::max({vif, a.GetPointVelocity(q).LengthSq(), b.GetPointVelocity(q).LengthSq()}); }
        const auto masse = [](const Body& c) { return c.IsDynamic() ? 1 / c.GetMotionProperties()->GetInverseMass() : 0.f; };
        (vif > CHOC_VIF * CHOC_VIF || .5f * std::max(masse(a), masse(b)) * vif > CHOC_LOURD ? s->vifs : s->lents).push_back({a.IsStatic() ? b.GetID() : a.GetID(), b.IsStatic() ? a.GetID() : b.GetID()});
        if (air) return;
        if (m.mPenetrationDepth > ENFOUI && a.IsStatic() != b.IsStatic() && std::fabs(m.mWorldSpaceNormal.GetY()) > .9f) s->enfouis.push_back({a.IsStatic() ? b.GetID() : a.GetID(), m.mPenetrationDepth});
        if (m.mPenetrationDepth >= 0) for (auto* c : {&a, &b}) if (!c->IsStatic()) s->touches.push_back({c->GetID(), m.mWorldSpaceNormal, mou, 1 - rendu, r.mCombinedFriction});
    }
    std::map<BodyID, Avant> avant;  // le mouvement de ce qui se cogne, juste avant
    std::vector<char> assemble;     // par exemplaire : fait de pièces boulonnées, dont les débris se cognent entre eux
    bool pese = false, feuillu = false;  // un poids, un feuillage est dans le monde
    void appui(const Body& a, const Body& b, const ContactManifold& m) {
        if (!pese && !plante(a) && !plante(b)) return;
        Seau* s; auto tient = mien(s);
        s->appuis.push_back({a.IsStatic() ? BodyID() : a.GetID(), b.IsStatic() ? BodyID() : b.GetID(), m.mSubShapeID1, m.mSubShapeID2});
    }
    std::vector<std::pair<BodyID, Vec3>> roulent;  // portés par l'air de leurs pneus, et l'axe de la roue
    // Ce contact est-il tenu par l'air d'un pneu ? Il compte alors pour les bruits et les poids, mais `Gomme` seule le résout.
    bool air(const Body& a, const Body& b, const ContactManifold& m) const {
        for (auto [c, s] : {std::pair{&a, m.mSubShapeID1}, std::pair{&b, m.mSubShapeID2}}) if (!c->IsStatic() && matiere(*c, s).gaz > 0)
            for (auto& [id, axe] : roulent) if (id == c->GetID() && std::fabs(m.mWorldSpaceNormal.Dot(axe)) <= FLANC) return true;
        return false;
    }
    // Mener.inc : ce corps et cette pierre du décor, où l'animation l'avait mis : ils se traversent tant qu'il n'en est pas sorti.
    std::vector<std::pair<BodyID, BodyID>> dedans;
    std::vector<BodyID> plantes;  // tenus par leurs racines : le sol ne les pousse pas, il les porte
    bool plante(const Body& c) const { return !plantes.empty() && std::find(plantes.begin(), plantes.end(), c.GetID()) != plantes.end(); }
    std::function<float(const Body&, SubShapeID, const Body&, SubShapeID, float)> emboite;  // de combien deux morceaux du même objet, enfoncés d'autant, tiennent l'un dans l'autre sans se gêner
    const Mecanique* mecanique = nullptr;
    // Les personnages menés (Mener.inc) : par exemplaire, le leur, arme comprise, plus un ; et ce qui transporte chacun.
    std::vector<int> menes, transports;
    struct Heurte { int qui; BodyID quoi, moi; Vec3 v; float masse; };
    std::vector<Heurte> heurtes; std::mutex verrouHeurtes;
    bool foule = false; std::vector<char> blocs; std::vector<int> cognes;  // Rouler.inc : par exemplaire, un véhicule mené d'un bloc ; et ceux que quelque chose vient de heurter
    // why: d'un bloc, il donne à ce qu'il porte sans rien perdre ; compté comme les autres, le compte des énergies reprenait tout à ses passagers, qui restaient sur place et le heurtaient.
    bool emporte(const Body& c) const { const uint64 e = c.GetUserData(); return c.IsKinematic() && e < blocs.size() && blocs[e] && c.GetLinearVelocity().LengthSq() > 0; }
    // Une feuille ou un gravier ne le réveillent pas ; un corps, un éclat ou un autre véhicule le rendent vrai avant de le toucher.
    bool cogne(const Body& a, const Body& b, RVec3 p) {
        if (blocs.empty() || a.IsKinematic() == b.IsKinematic()) return false;
        const Body &moi = a.IsKinematic() ? a : b, &quoi = a.IsKinematic() ? b : a; const uint64 e = moi.GetUserData(); if (!quoi.IsDynamic() || e >= blocs.size() || !blocs[e]) return false;
        const float m = 1 / quoi.GetMotionProperties()->GetInverseMass(), v2 = (quoi.GetPointVelocity(p) - moi.GetPointVelocity(p)).LengthSq();
        // why: chaque homme tué à bord ou contre lui rendait le camion vrai, et les cent cinquante morceaux du camion ne se rendormaient plus sous les morts. Dans un niveau dit, il faut bien plus lourd qu'un homme.
        if (foule ? .5f * m * v2 < COGNE_FOULE : .5f * m * v2 < COGNE && !(m > 15 && v2 > .25f)) return false;
        std::lock_guard l(verrouHeurtes); cognes.push_back(int(e)); return true;
    }
    int mene(const Body& c) const { const uint64 e = c.GetUserData(); return !c.IsKinematic() || e >= menes.size() ? -1 : menes[e] - 1; }
    // why: mené, un corps pousse sans rien céder ; une jeep s'y arrêterait net. Ce qui lui arrive dessus le rend à la physique avant de le toucher ; ce qui est lourd et lent, il passe à travers.
    bool passeAuTravers(const Body& a, const Body& b) {
        if (menes.empty() || a.IsStatic() || b.IsStatic()) return false;
        const int x = mene(a), y = mene(b); if (x < 0 && y < 0) return false;
        const Body &moi = x >= 0 ? a : b, &quoi = x >= 0 ? b : a; const int qui = x >= 0 ? x : y;
        if (!quoi.IsDynamic() || int(quoi.GetUserData()) == (size_t(qui) < transports.size() ? transports[qui] : -1)) return true;
        const float masse = 1 / quoi.GetMotionProperties()->GetInverseMass(); const Vec3 v = quoi.GetLinearVelocity();
        if (masse > .4f && v.LengthSq() > 1.5f * 1.5f && (v - moi.GetLinearVelocity()).LengthSq() > 1.5f * 1.5f) { std::lock_guard l(verrouHeurtes); heurtes.push_back({qui, quoi.GetID(), moi.GetID(), v, masse}); return true; }
        return masse > 3;
    }
    // why: deux coques qui se frôlent, Jolt rend parfois l'axe à l'envers : un tiers de millimètre d'enfoncement, mais les faces opposées des deux objets, à un demi-mètre l'une de l'autre.
    // Il voulait les séparer de tout ce demi-mètre : la tête d'un homme à terre tournait d'un tiers de tour en un pas. À l'endroit, les deux faces se croisent d'autant que l'enfoncement annoncé ; sinon ce contact attend le pas suivant.
    static bool envers(const CollideShapeResult& r) {
        if (r.mShape1Face.empty() || r.mShape2Face.empty()) return false;
        const Vec3 n = r.mPenetrationAxis.NormalizedOr(Vec3::sZero());
        float haut = -FLT_MAX, bas = FLT_MAX;
        for (auto& p : r.mShape1Face) haut = std::max(haut, p.Dot(n));
        for (auto& p : r.mShape2Face) bas = std::min(bas, p.Dot(n));
        return haut - bas > 2 * std::max(0.f, r.mPenetrationDepth) + .005f;
    }
    // L'arme qu'une main tend à quelqu'un ne le repousse pas, même si son bout se balance. Menée plus vite que FRAPPE, c'est un coup : elle le touche. Entrée doucement, elle ressort de même.
    struct { int qui = -1, arme = -1; bool dedans = false, vive = false, rendue = false; } tendue;  // rendue : on la lui reprend des mains
    struct Donnee { int qui, arme; std::vector<BodyID> etui; };
    std::vector<Donnee> donnees;  // celles qu'on vient de lui donner, le temps qu'il les ramène à lui ; l'étui passé à sa ceinture ne les retient pas
    std::atomic<bool> traverse{false};
    struct Lachee { int qui, arme; float depuis = 0; bool sortie = false; };
    std::vector<Lachee> lachees;  // celles qu'on vient de lâcher debout ; `croisees` : lesquelles sont encore dans les bras ou les jambes
    std::atomic<uint32_t> croisees{0};
    // Deux corps qui se traversent, sans que personne ait besoin de savoir s'ils se croisent.
    // why: refusés un par un, leurs contacts étaient quand même calculés ; pendant qu'il prend une arme, c'était un quart du pas.
    bool traversent(const Body& a, const Body& b) const {
        if (mecanique && mecanique->traversent(a, b)) return true;
        if (a.IsStatic() || b.IsStatic()) return false;
        const int x = int(a.GetUserData()), y = int(b.GetUserData());
        for (auto& d : donnees) {
            if ((x == d.qui && y == d.arme) || (x == d.arme && y == d.qui)) return true;
            if (x == d.arme && y == d.arme) for (auto& e : d.etui) if (e == a.GetID() || e == b.GetID()) return true;
        }
        return false;
    }
    bool tendu(const Body& a, const Body& b) {
        const int x = int(a.GetUserData()), y = int(b.GetUserData());
        for (size_t i = 0; i < lachees.size(); ++i) if (const auto& l = lachees[i]; (x == l.qui && y == l.arme) || (x == l.arme && y == l.qui)) { croisees.fetch_or(1u << i, std::memory_order_relaxed); return true; }
        if (tendue.qui < 0 || (tendue.vive && !tendue.dedans)) return false;
        if (!((x == tendue.qui && y == tendue.arme) || (x == tendue.arme && y == tendue.qui))) return false;
        traverse.store(true, std::memory_order_relaxed);
        return true;
    }
    ValidateResult OnContactValidate(const Body& a, const Body& b, RVec3Arg, const CollideShapeResult& r) override {
        if (passeAuTravers(a, b) || cogne(a, b, a.GetCenterOfMassPosition() + r.mContactPointOn1)) return ValidateResult::RejectAllContactsForThisBodyPair;
        if (feuillu && (matiere(a, r.mSubShapeID1).feuille > 0 || matiere(b, r.mSubShapeID2).feuille > 0)) return ValidateResult::RejectContact;  // il se tasse : `Simulation::ecraser`
        const Body &c = a.IsStatic() ? b : a, &o = a.IsStatic() ? a : b;
        if (o.IsStatic() && plante(c)) return ValidateResult::RejectContact;
        if (o.IsStatic() && !dedans.empty() && std::find(dedans.begin(), dedans.end(), std::pair(c.GetID(), o.GetID())) != dedans.end()) return ValidateResult::RejectAllContactsForThisBodyPair;
        // why: une enveloppe bouche les creux ; une chemise dans son bloc y paraît enfoncée de treize centimètres, le choc la chassait à travers les autres et rien ne s'endormait plus.
        // Tant qu'elle n'en est pas sortie, elle ne touche qu'au-delà de l'enfoncement qu'elle avait montée : l'autre surface recule d'autant.
        const float doigts = mecanique ? mecanique->etale(a, r.mSubShapeID1, b, r.mSubShapeID2, r.mPenetrationDepth) : 0;
        if (doigts > 0 && r.mPenetrationDepth < doigts) return ValidateResult::RejectContact;
        if ((a.IsStatic() || b.IsStatic()) && doigts <= 0) return ValidateResult::AcceptContact;
        if (envers(r)) return ValidateResult::RejectContact;
        if (tendu(a, b)) return ValidateResult::RejectAllContactsForThisBodyPair;  // un seul suffit pour savoir qu'ils se croisent
        float e = doigts; if (!a.IsStatic() && !b.IsStatic()) e = std::max(e, a.GetUserData() == b.GetUserData() ? emboite(a, r.mSubShapeID1, b, r.mSubShapeID2, r.mPenetrationDepth) : 0);
        if (mecanique && !a.IsStatic() && !b.IsStatic()) e = std::max(e, mecanique->calage(a, r.mSubShapeID1, b, r.mSubShapeID2, r.mPenetrationDepth));
        if (e > 0) {
            if (r.mPenetrationDepth < e) return ValidateResult::RejectContact;
            auto& x = const_cast<CollideShapeResult&>(r); const Vec3 d = r.mPenetrationAxis.Normalized() * e;  // Jolt relit ce résultat juste après, et ne le garde pas
            x.mContactPointOn2 += d; for (auto& p : x.mShape2Face) p += d; x.mPenetrationDepth -= e;
        }
        return ValidateResult::AcceptContact;
    }
    // La vitesse qu'un objet encaisse sans se fendre : l'énergie de son mouvement contre celle qu'il faut pour ouvrir une fissure en travers de lui.
    // why: elle baisse avec la taille (Griffith) ; un muret d'un mètre se fend à 1 m/s, une pomme non
    static float supporte(const Body& c, const SubShapeID& s) {
        const Matiere& x = matiere(c, s); const float taille = 2 * c.GetShape()->GetLocalBounds().GetExtent().ReduceMax();
        return taille < GRAND ? CHOC_MINI : std::min(CHOC_MINI, FRAGILE * std::sqrt(x.rupture / (x.densite * taille)));
    }
    void OnContactAdded(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& r) override {
        appui(a, b, m);
        const bool mou = r.mIsSensor = air(a, b, m);
        regler(a, b, m, r, true, mou);
        if (!mou || !(a.IsStatic() || b.IsStatic())) heurter(a, b, m, false, mou);  // le sol n'arrête pas net un pneu
    }
    void heurter(const Body& a, const Body& b, const ContactManifold& m, bool colles, bool mou = false) {
        // why: les éclats d'un même objet se touchent en naissant ; seul un grand pan qui retombe sur les siens se brise encore
        const bool freres = !a.IsStatic() && !b.IsStatic() && a.GetUserData() == b.GetUserData(), pieces = freres && a.GetUserData() < assemble.size() && assemble[a.GetUserData()];
        auto encaisse = [&](const Body& c, const SubShapeID& s) { const auto e = c.GetUserData(); return c.IsStatic() || (e < assemble.size() && assemble[e]) ? CHOC_MINI : supporte(c, s); };  // un assemblage garde la règle de ses attaches
        const float tient = pieces ? CHOC_FRERES : std::min(encaisse(a, m.mSubShapeID1), encaisse(b, m.mSubShapeID2));
        if ((colles || (freres && !pieces)) && (pieces || tient >= CHOC_MINI)) return;
        RVec3 p = m.GetWorldSpaceContactPointOn1(0);
        Vec3 va = a.IsStatic() ? Vec3::sZero() : a.GetPointVelocity(p), vb = b.IsStatic() ? Vec3::sZero() : b.GetPointVelocity(p);
        float vn = m.mWorldSpaceNormal.Dot(va - vb);  // positif : ils se rapprochent
        if (vn < (colles ? std::min(tient, POUSSEE) : tient)) return;
        Seau* s; auto cle = mien(s);
        for (auto* c : {&a, &b}) if (!c->IsStatic()) s->avant.emplace_back(c->GetID(), Avant{mouvement(*c), c->GetLinearVelocity(), c->GetAngularVelocity()});
        if (a.IsStatic()) s->chocs.push_back({b.GetID(), BodyID(), m.mSubShapeID2, {}, Vec3(p), vn, m.mWorldSpaceNormal, false, false, va - vb});
        else s->chocs.push_back({a.GetID(), b.IsStatic() ? BodyID() : b.GetID(), m.mSubShapeID1, m.mSubShapeID2, Vec3(p), vn, -m.mWorldSpaceNormal, vn < tient, mou, vb - va});
    }
    void OnContactPersisted(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& r) override {
        appui(a, b, m); const bool mou = r.mIsSensor = air(a, b, m); regler(a, b, m, r, false, mou);
        // why: une voiture lancée alors qu'elle touche déjà le mur le heurte sans que le contact soit neuf ; deux corps qui s'appuient, eux, ne se rapprochent pas
        if (!mou && !a.IsStatic() && !b.IsStatic()) heurter(a, b, m, true);
    }
};

Vec3 v(const V3& a) { return Vec3(a[0], a[1], a[2]); }
V3 v(Vec3Arg a) { return {a.GetX(), a.GetY(), a.GetZ()}; }
double ms(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }

// why: une onde interne écarte les morceaux sans déplacer ni faire tourner l'ensemble ; sans ce retrait, un mur touché s'envole, et touché en haut il bascule
void sansRecul(std::vector<Vec3>& e, const std::vector<Vec3>& pos, const std::vector<int>& corpsDe, const std::vector<Grain>& fs, size_t corps) {
    struct Tout { Vec3 q = Vec3::sZero(), c = Vec3::sZero(), l = Vec3::sZero(), w = Vec3::sZero(); float m = 0; Mat44 i = Mat44::sZero(); };
    std::vector<Tout> t(corps);
    auto chacun = [&](auto f) { for (size_t i = 0; i < e.size(); ++i) if (corpsDe[i] >= 0 && e[i].LengthSq() > 0) f(t[corpsDe[i]], i, fs[i].masse); };
    chacun([&](Tout& x, size_t i, float m) { x.q += e[i] * m; x.c += pos[i] * m; x.m += m; });
    for (auto& x : t) if (x.m > 0) { x.q /= x.m; x.c /= x.m; }
    chacun([&](Tout& x, size_t i, float m) {
        Vec3 r = pos[i] - x.c;
        x.l += r.Cross(e[i]) * m;
        for (int k = 0; k < 3; ++k) { Vec3 u = Vec3::sZero(); u.SetComponent(k, 1); x.i.SetColumn3(k, x.i.GetColumn3(k) + (u * r.LengthSq() - r * r[k]) * m); }
    });
    for (auto& x : t) {
        // why: deux grains, ou des grains alignés, n'ont pas d'inertie autour de leur axe
        float k = (x.i(0, 0) + x.i(1, 1) + x.i(2, 2)) / 3;
        if (k <= 0) continue;
        Mat44 j = Mat44::sIdentity();
        for (int c = 0; c < 3; ++c) { Vec3 u = x.i.GetColumn3(c) / k; u.SetComponent(c, u[c] + 1e-4f); j.SetColumn3(c, u); }
        if (j.GetDeterminant3x3() > 1e-6f) x.w = j.Inversed3x3().Multiply3x3(x.l / k);
    }
    chacun([&](Tout& x, size_t i, float) { e[i] -= x.q + x.w.Cross(pos[i] - x.c); });
}

}  // namespace

uint32_t Maillage::triangles() const {
    uint32_t n = 0;
    for (auto& g : groupes) n += g.nombreIndices / 3;
    return n;
}

struct Type {
    const Actif* actif;
    struct Bout { Ref<Shape> coque; Vec3 centre; std::vector<Vec3> points; float masse, volume; Rond rond{}; std::vector<Vec3> repos{}; };  // repos : les points avant toute déformation
    std::vector<Bout> bouts;
    float cavite = RAYON_CAVITE;  // jusqu'où un choc se répand d'un coup
    AABox boite;
};

// La coque calculée en grand ne manque jamais que si les points n'ont pas d'épaisseur ; les tolérances larges restent pour ce cas.
// why: sans second essai, un joint de mortier d'un centimètre refusé par Jolt devenait un cube de quatre, enfoncé dans ses voisines
static Ref<ConvexHullShape> envelopper(const Array<Vec3>& l) {
    const float k = agrandir(l);
    for (float tolerance : {1e-5f, 3e-5f, 1e-4f, 3e-4f, 1e-3f}) if (auto c = enveloppe(l, tolerance, k)) return c;
    return nullptr;
}
// Une coque autour de ces points ; faux si elle est trop mince pour exister.
static bool former(const std::vector<Vec3>& pts, float densite, float masse, Type::Bout& b) {
    if (pts.size() < 4 || std::any_of(pts.begin(), pts.end(), [](Vec3 p) { return !std::isfinite(p.LengthSq()); })) return false;
    Vec3 m = Vec3::sZero();
    for (auto& p : pts) m += p;
    m /= float(pts.size());
    Array<Vec3> l;
    for (auto& p : pts) l.push_back(p - m);
    Ref<ConvexHullShape> c = envelopper(l);
    if (!c) return false;
    b.volume = c->GetVolume();
    if (b.volume < 1e-10f) return false;
    b.masse = masse > 0 ? masse : densite * b.volume;
    c->SetDensity(b.masse / b.volume);
    b.centre = m + c->GetCenterOfMass();
    b.points.clear();
    for (uint i = 0; i < c->GetNumPoints(); ++i) b.points.push_back(b.centre + c->GetPoint(i));
    // why: la coque se range autour de son centre de masse, pour que rayons et corps parlent du même repère
    l.clear();
    for (auto& p : b.points) l.push_back(p - b.centre);
    if (auto q = envelopper(l)) { c = q; c->SetDensity(b.masse / b.volume); }
    b.coque = new Coque(c);
    return true;
}
constexpr float SOUPLE = 1e9f;   // Pa, en dessous c'est du caoutchouc
constexpr float BOMBE = .7f;     // m, rayon du bombé d'une bande de roulement en travers (estimation, ordre des pneus de tourisme)
constexpr float BANDE = .005f;   // m, demi-largeur qui porte vraiment en travers quand la roue tourne (estimation : le couple qui en vient reste de quelques N.m)
// Un cylindre vrai, couché sur son axe.
static void arrondir(Type::Bout& b, uint64_t matiere) {
    const Rond& r = b.rond;
    float demi = .5f * r.largeur, creux = std::min({r.arrondi, .9f * demi, .5f * r.rayon});
    auto* c = new CylinderShape(demi, r.rayon, creux);
    c->SetDensity(b.masse / (JPH_PI * r.rayon * r.rayon * r.largeur)); c->SetUserData(matiere);
    Ref<Shape> forme = c;
    // why: un cylindre rigide et plat roule comme un cône dès qu'il penche de deux dixièmes de degré, et tire la voiture de ce côté ; un vrai pneu est bombé et porte par son milieu
    if (demi > 2 * BANDE && reinterpret_cast<const Matiere*>(matiere)->rigidite < SOUPLE) {
        const float fleche = demi * demi / (2 * BOMBE), densite = b.masse / (JPH_PI * r.rayon * r.rayon * r.largeur);
        Ref<CylinderShape> flancs = new CylinderShape(demi, r.rayon - fleche, creux), bande = new CylinderShape(BANDE, r.rayon, .5f * BANDE);
        StaticCompoundShapeSettings deux;
        for (auto& [x, d] : {std::pair{flancs, densite}, std::pair{bande, .01f * densite}}) { x->SetDensity(d); x->SetUserData(matiere); deux.AddShape(Vec3::sZero(), Quat::sIdentity(), x); }
        forme = deux.Create().Get(); forme->SetUserData(matiere);
    }
    b.coque = new RotatedTranslatedShape(Vec3::sZero(), Quat::sFromTo(Vec3::sAxisY(), v(r.axe).Normalized()), forme);
    b.coque->SetUserData(matiere);
}
// Partage des points par un plan : la coque de chaque côté, le plan compris.
static void partager(const std::vector<Vec3>& pts, Vec3Arg n, float d, std::vector<Vec3> cotes[2]) {
    std::vector<float> s;
    for (auto& p : pts) s.push_back(p.Dot(n) - d);
    for (size_t i = 0; i < s.size(); ++i) {
        cotes[s[i] < 0].push_back(pts[i]);
        for (size_t j = i + 1; j < s.size(); ++j) if ((s[i] < 0) != (s[j] < 0)) {
            Vec3 x = pts[i] + (pts[j] - pts[i]) * (s[i] / (s[i] - s[j]));
            cotes[0].push_back(x); cotes[1].push_back(x);
        }
    }
}
// Deux morceaux collés ne tiennent pas la même place : là où leurs coques se croisent, un plan les départage.
// why: une coque convexe déborde du vrai morceau, de plusieurs millimètres dans la brique ; une fois détachés, le moteur les chassait l'un de l'autre et ils sortaient seuls du mur
static void departager(std::vector<Type::Bout>& l) {
    std::vector<AABox> b;
    for (auto& x : l) b.push_back(x.coque->GetWorldSpaceBounds(Mat44::sTranslation(x.centre), Vec3::sReplicate(1)));
    // why: des milliers de paires, deux coques à refaire pour chacune. Chacune part dès que ses deux morceaux ont fini avec les paires d'avant, et ses deux côtés se refont ensemble : le même résultat que l'une après l'autre
    std::vector<Maillon> paires; std::vector<std::pair<int, int>> dernier(l.size(), {-1, 0});  // par morceau : sa dernière paire, et de quel côté il y est
    for (size_t i = 0; i < l.size(); ++i) for (size_t j = i + 1; j < l.size(); ++j) if (b[i].Overlaps(b[j])) {
        Maillon m; m.qui = {i, j};
        for (int c = 0; c < 2; ++c) { auto& a = dernier[m.qui[c]]; if (a.first >= 0) { paires[a.first].suite[a.second] = int(paires.size()); ++m.attend; } a = {int(paires.size()), c}; }
        paires.push_back(m);
    }
    struct Plan { Vec3 n; float d; };
    std::vector<Plan> plans(paires.size());
    enchainer(paires, [&](size_t k) {
        const size_t i = paires[k].qui[0], j = paires[k].qui[1];
        // Le plan qui les sépare au moindre prix : une de leurs faces, ou la direction que propose Jolt. Il pointe de i vers j.
        float mieux = 1e9f, d = 0; Vec3 n = Vec3::sZero();
        auto essayer = [&](Vec3 u) {
            float haut = -1e9f, bas = 1e9f;
            for (auto& p : l[i].points) haut = std::max(haut, p.Dot(u));
            for (auto& p : l[j].points) bas = std::min(bas, p.Dot(u));
            if (haut - bas < mieux) { mieux = haut - bas; n = u; d = .5f * (haut + bas); }
        };
        for (int c = 0; c < 2; ++c) {
            auto* f = Coque::de(l[c ? j : i].coque);
            if (!f) continue;
            for (auto& q : f->GetPlanes()) essayer(c ? -q.GetNormal() : q.GetNormal());
        }
        if (mieux < 1e-4f) return false;
        ClosestHitCollisionCollector<CollideShapeCollector> touche;
        CollisionDispatch::sCollideShapeVsShape(l[i].coque, l[j].coque, Vec3::sReplicate(1), Vec3::sReplicate(1), Mat44::sTranslation(l[i].centre), Mat44::sTranslation(l[j].centre), SubShapeIDCreator(), SubShapeIDCreator(), {}, touche);
        if (touche.HadHit()) essayer(touche.mHit.mPenetrationAxis.NormalizedOr(Vec3::sAxisY()));
        if (mieux < 1e-4f || mieux > 1e8f) return false;
        plans[k] = {n, d};
        return true;
    }, [&](size_t k, int c) {
        Type::Bout& x = l[paires[k].qui[c]];
        std::vector<Vec3> cotes[2];
        Type::Bout f;
        partager(x.points, plans[k].n, plans[k].d, cotes);
        if (former(cotes[1 - c], 0, x.masse, f)) { f.coque->SetUserData(x.coque->GetUserData()); f.volume = x.volume; x = std::move(f); }
    });
}
#include "Appuis.inc"
static std::shared_ptr<Type> fabriquer(const Actif& a, float e) {
    preparerJolt();
    auto t = std::make_shared<Type>();
    t->actif = &a;
    t->bouts.resize(a.morceaux.size());
    chacune<4>(a.morceaux.size(), [&](size_t i) {
        auto& f = a.morceaux[i];
        Type::Bout b;
        std::vector<Vec3> p;
        for (auto& c : f.coque) p.push_back(v(c) * e);
        float masse = f.masse * e * e * e;
        const auto matiere = reinterpret_cast<uint64_t>(&a.matieres[f.matiere]);
        if ((f.appuis.empty() || !formerAppuis(f, e, masse, matiere, b)) && !former(p, 0, masse, b)) {
            float c = std::max(.0015f, .5f * std::cbrt(masse / a.matieres[f.matiere].densite));
            auto* bo = new BoxShape(Vec3::sReplicate(c), .0002f);
            b = {bo, v(f.centre) * e, {}, masse, 8 * c * c * c};
            bo->SetDensity(masse / b.volume);
            for (int k = 0; k < 8; ++k) b.points.push_back(b.centre + Vec3(k & 1 ? c : -c, k & 2 ? c : -c, k & 4 ? c : -c));
        }
        b.coque->SetUserData(reinterpret_cast<uint64_t>(&a.matieres[f.matiere]));
        if (f.rond.rayon > 0) { b.rond = f.rond; b.rond.rayon *= e; b.rond.largeur *= e; b.rond.arrondi *= e; b.centre = v(f.centre) * e; arrondir(b, reinterpret_cast<uint64_t>(&a.matieres[f.matiere])); }
        // why: le volume vrai est celui de la matière, la coque convexe le dépasse un peu
        b.volume = masse / a.matieres[f.matiere].densite;
        t->bouts[i] = std::move(b);
    });
    double somme = 0;
    for (auto& b : t->bouts) { for (auto& q : b.points) t->boite.Encapsulate(q); somme += b.volume; }
    // why: les pièces d'un assemblage se logent l'une dans l'autre et ne se cognent pas tant qu'elles tiennent ; les rogner les mutilerait
    // Une articulation partage sa chair avec ses deux appuis. Une coupe au repos
    // laisserait le bassin sans appui au sol dès que le genou se plie.
    if (std::none_of(a.liens.begin(), a.liens.end(), [](auto& l) { return l.energie > 0; }) &&
        std::none_of(a.liaisons.begin(), a.liaisons.end(), [](auto& l) { return l.muscle > 0; })) departager(t->bouts);
    t->cavite = std::max(RAYON_CAVITE, .9f * float(std::cbrt(somme / std::max<size_t>(1, t->bouts.size()))));
    return t;
}
std::shared_ptr<const Type> Simulation::preparer(const Actif& a) { return fabriquer(a, 1); }
#include "Rangement.inc"

// Ce que chaque grain recevrait seul (`choc`, qui décide de la casse) et ce qu'il reçoit vraiment (`elan`), en m/s.
struct Simulation::Elans { std::vector<Vec3> pos, choc, elan; std::vector<char> broye = {}; };  // broye : les grains que le choc a écrasés
struct Simulation::Pliage {
    struct Plaque { int ex, piece, corps; float E; int proche; float d; };
    enum { Neuf, EnCours, Fini } etape = Neuf;
    std::vector<Plaque> l; size_t k = 0; std::vector<char> refaits;  // k : la prochaine à plier ; refaits : par corps
};
// why: la première onde qui touche un camion tient l'image trente millisecondes ; elle s'arrête entre deux tôles et reprend à l'image suivante. Ses calculs sont les mêmes, dans le même ordre, où qu'on la coupe
struct Simulation::Onde {
    struct Vetu { int segment; std::vector<int> grains; Vec3 v; float masse; float broie = 0; };  // broie : J laissés dans la chair
    struct Atteint { int i; float larg; int vetu; };
    enum { Neuve, Rayons, Plie, Dechire } etape = Neuve;
    Elans e; float donne = 0; std::vector<int> loin; std::vector<Vetu> vetus; std::vector<Atteint> atteints; std::vector<float> vite; size_t k = 0;  // vite : la vitesse donnée à chacun des atteints ; k : le prochain à éclairer
    std::set<int> pris; std::vector<int> bois; Pliage tole; std::map<int, std::vector<std::pair<int, float>>> recus;  // recus : par corps, J reçus par chaque segment
};
bool Simulation::tard() const { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count() > arret_; }

// Se faire aider coûte cher quand d'autres programmes tiennent les cœurs : le pas attend un aide que la machine a mis de côté. On garde donc le plus rapide des deux, mesuré en route.
// why: comparé à la moyenne des pas d'avant, l'aide perdait dès que la scène devenait plus dure, et dix personnes qui tombent se calculaient sur un seul cœur. Un pas fait de l'autre façon se compare donc à ses deux voisins.
class Aide {
    static constexpr int ESSAI = 48, RECUL_MAX = 1920;  // en pas : d'un essai de l'autre façon au suivant ; sans aide, doublé à chaque essai perdu
    double avant_ = 0, autre_ = 0; int compte_ = 0, attente_ = 2; bool prend_ = false;
public:
    bool demander() { return prend_ != (++compte_ == attente_); }
    // `cout` : durée du pas par corps éveillé.
    void noter(double cout) {
        if (compte_ < attente_) { avant_ = cout; return; }
        if (compte_ == attente_) { autre_ = cout; return; }
        const bool change = autre_ < (prend_ ? .5 : .45) * (avant_ + cout);
        attente_ = change || prend_ ? ESSAI : std::min(std::max(attente_, ESSAI) * 2, RECUL_MAX);
        prend_ = prend_ != change; compte_ = 0;
    }
};

// Un segment du corps porte son centre mesuré par-dessus la forme composée.
static const StaticCompoundShape* compose(const Shape* f) {
    if (f->GetSubType() == EShapeSubType::OffsetCenterOfMass) f = static_cast<const OffsetCenterOfMassShape*>(f)->GetInnerShape();
    return static_cast<const StaticCompoundShape*>(f);
}

// La toile portée par un corps ne le soulève pas : ses points se posent d'eux-mêmes.
struct FiltreToile final : SimShapeFilter {
    const Ecoute& ecoute;
    explicit FiltreToile(const Ecoute& e) : ecoute(e) {}
    bool ShouldCollide(const Body& A, const Shape* a, const SubShapeID&, const Body& B, const Shape* b, const SubShapeID&) const override {
        if (a == A.GetShape() && b == B.GetShape() && ecoute.traversent(A, B)) return false;
        return !Coque::traversee(a) && !Coque::traversee(b);
    }
};

struct Simulation::Interne {
    std::vector<Vec3> canon(const Simulation&, int grain) const;  // les points de toute la pièce, dans le repère de ce morceau
    FiltreToile toile{ecoute};
    explicit Interne(const std::vector<Grain>& g) : grains(g) {}
    const std::vector<Grain>& grains;
    Ecoute ecoute;
    std::map<int, Peau::Pli> plisDe;  // par bout de toile tranché
    // why: une balle relisait les os et la toile de chaque homme à chaque morceau de sa route, trois cents fois par coup ; tant qu'elle file, rien ne bouge
    struct Tenue { bool vue = false, pliee = false; AABox boite; std::vector<int> porte; std::vector<Pose> os; };
    std::vector<Tenue> tenues; AABox partout; int fige = 0; std::vector<AABox> autour;  // autour : la boîte de chaque corps et de chaque habit, aussi large que `partout`
    // why: un camion a deux mille coques, et la balle qui le longe les relisait toutes à chaque pas ; leurs boîtes se rangent une fois, seize par seize
    struct Coque_ { int grain; const Shape* coque; Vec3 centre; AABox autour; };
    struct Fixe { bool vue = false; std::vector<Coque_> coques; std::vector<AABox> rangs; };
    std::vector<Fixe> rangees; std::vector<std::pair<const Body*, AABox>> fermes;  // par corps
    std::vector<Peau::Pli> plis;  // par exemplaire : sa peau déjà pliée, tant que ses os ne bougent pas
    // Pendant un souffle : les coques dont les points sont connus et la forme pas encore calculée (Ceder.inc, `durcir`).
    struct Attente { size_t i; std::vector<Vec3> points, repos; bool ok = false; };
    std::vector<Attente> attente; std::vector<char> attend;
    bool enAttente(size_t i) const { return i < attend.size() && attend[i]; }
    // La boîte de chaque grain et les grains de chaque pièce ; valables entre `indexer` et `desindexer`, gardées ensuite pour le souffle suivant.
    // why: une explosion plie des tôles à chaque morceau de pas ; tout relire à chacun coûtait plus que plier. Une boîte ne se refait que si sa coque a changé, d'où que vienne le changement
    std::vector<AABox> boites; std::map<std::pair<int, int>, std::vector<int>> dePiece; bool indexe = false;
    struct Vue { RefConst<Shape> coque; Vec3 centre; }; std::vector<Vue> vues;  // ce que valait chaque grain quand sa boîte a été lue
    AABox boite(size_t i) const { if (indexe) return boites[i]; AABox b = bouts[i].coque->GetLocalBounds(); b.Translate(bouts[i].centre); return b; }
    void indexer() {
        std::pair<int, int> k{-1, -1}; std::vector<int>* siens = nullptr;
        for (size_t i = vues.size(); i < bouts.size(); ++i) { if (std::pair n{grains[i].exemplaire, grains[i].piece}; !siens || n != k) siens = &dePiece[k = n]; siens->push_back(int(i)); }
        boites.resize(bouts.size()); vues.resize(bouts.size());
        for (size_t i = 0; i < bouts.size(); ++i) if (auto& b = bouts[i]; vues[i].coque.GetPtr() != b.coque.GetPtr() || vues[i].centre != b.centre) { boites[i] = boite(i); vues[i] = {b.coque, b.centre}; }
        attend.assign(bouts.size(), 0); indexe = true;
    }
    void desindexer() { attend.clear(); indexe = false; }
    void oublierIndex() { boites.clear(); vues.clear(); dePiece.clear(); desindexer(); }
    void attendre(size_t i, const std::vector<Vec3>& repos, auto&& plier) {
        Attente x{i, {}, repos}; auto& b = bouts[i]; float ecart = 0; AABox autour;
        for (auto& q : repos) { x.points.push_back(plier(q)); autour.Encapsulate(x.points.back()); }
        for (size_t k = 0; k < x.points.size() && k < b.points.size(); ++k) ecart = std::max(ecart, (x.points[k] - b.points[k]).Length());
        if (ecart < 2e-4f && !b.repos.empty()) return;
        autour.ExpandBy(Vec3::sReplicate(.003f));  // plus que ce que la tolérance d'une coque peut lui ajouter
        boites[i] = autour; attend[i] = 1; attente.push_back(std::move(x));
    }
    struct Elan { Vec3 v, w; RVec3 centre; };
    std::vector<Elan> elans;  // le mouvement de chaque corps au début du pas
    std::vector<std::pair<BodyID, BodyID>> vifs;  // ceux qui se sont heurtés ou frottés à ce pas
    std::vector<std::pair<Vec3, Vec3>> partis;  // le même, avant que les ressorts ne poussent
    std::vector<std::pair<RVec3, Quat>> poses;  // et où il était
    std::vector<char> ressort; std::vector<std::pair<int, int>> tendus;  // par corps, si un ressort le pousse ; et ceux que chacun relie
    std::map<BodyID, double> montee;  // ce que chacun a pris peu à peu au contact de plus lent que `CHOC_VIF`, J
    std::map<BodyID, double> dettes;  // why: remettre un ressort en place peut le tendre quand plus rien ne bouge ; ce qu'il a pris ainsi, J, se rend dès qu'il se détend
    std::vector<double> avait;  // et son énergie, avec celle des ressorts qui partent de lui, J
    // Son énergie, J : mouvement, et hauteur lue un demi-pas en arrière, comme sa vitesse.
    double porte(const Body& c, double dt) const { return mouvement(c) - monde.GetGravity().GetY() * (c.GetCenterOfMassPosition().GetY() - .5 * dt * c.GetLinearVelocity().GetY()) / c.GetMotionProperties()->GetInverseMass(); }
    double porte(const Body& c, RVec3 p, Quat q, Vec3 v, Vec3 w, double dt) const { return mouvement(c.GetMotionProperties(), q, v, w) - monde.GetGravity().GetY() * ((p + q * c.GetShape()->GetCenterOfMass()).GetY() - .5 * dt * v.GetY()) / c.GetMotionProperties()->GetInverseMass(); }  // s'il était là, à cette allure
    // Ce qu'il faut y ajouter pour qui est poussé vers le haut moins fort que son poids en un pas, J : ce qui le porte l'arrête sans rien lui donner.
    // why: l'herbe portait un huitième d'un portique posé ; lue un demi-pas en arrière, cette poussée le disait un peu plus bas, et l'arrêt sur le sol passait à chaque pas pour un millijoule volé. Il en devait mille au bout de deux secondes, et le drap de trente grammes tombé dessus, remis en place avec lui à chaque pas, y restait debout.
    double soutenu(const Body& c, double dt) const { const double v = c.GetLinearVelocity().GetY(), p = -monde.GetGravity().GetY() * dt; return v > 0 && v < p ? .5 * v * (p - v) / c.GetMotionProperties()->GetInverseMass() : 0; }
    // Ce que gardent les ressorts et l'air des pneus, J, entre deux corps ; contre le sol, deux fois le même.
    void reserves(const Mecanique& meca, double dt, const std::function<void(int a, int b, double J)>& f) const {
        meca.reserves(dt, f);
        for (auto& t : taches) if (const int a = rang(t.roue), b = rang(t.autre); a >= 0) f(a, b < 0 ? a : b, t.c->reserve(float(dt)));
    }
    // Ce qu'ils ont ensemble de plus que `permis` s'en va : tous reviennent, dans la même proportion, vers la vitesse `v`, `w` d'où ils partent.
    // why: un ressort travaille sur le chemin fait ; tout ce qu'il donnait à un moyeu que le reste retient aussitôt était de l'énergie en trop. Ses ressorts comptent donc avec chaque corps.
    struct Parti { int i; Body* c; Vec3 v, w; };
    // Ils repartent du mouvement qu'ils ont ensemble.
    // why: un ressort tendu par le chemin du pas peut coûter plus que tout ce que ce retour enlève. Le reste se prend sur ce que chacun a de propre dans le mouvement d'ensemble : l'élan et la rotation du tout ne changent pas.
    static void ensemble(std::vector<Parti>& l, std::vector<std::pair<Vec3, Vec3>>& la) {
        float m = 0; Vec3 V = Vec3::sZero(), L = Vec3::sZero(); RVec3 centre = RVec3::sZero(); Mat44 I = Mat44::sZero();
        for (auto& x : l) { const float k = 1 / x.c->GetMotionProperties()->GetInverseMass(); m += k; V += x.c->GetLinearVelocity() * k; centre += x.c->GetCenterOfMassPosition() * k; }
        V /= m; centre /= m;
        for (auto& x : l) {
            const float k = 1 / x.c->GetMotionProperties()->GetInverseMass(); const Vec3 r = Vec3(x.c->GetCenterOfMassPosition() - centre); const Mat44 J = x.c->GetInverseInertia().Inversed3x3();
            L += r.Cross(x.c->GetLinearVelocity()) * k + J.Multiply3x3(x.c->GetAngularVelocity());
            for (int c = 0; c < 3; ++c) { Vec3 u = Vec3::sZero(); u.SetComponent(c, 1); I.SetColumn3(c, I.GetColumn3(c) + J.GetColumn3(c) + (u * r.LengthSq() - r * r[c]) * k); }
        }
        I.SetColumn4(3, Vec4(0, 0, 0, 1)); const Vec3 w = I.Inversed3x3().Multiply3x3(L); if (!std::isfinite(w.LengthSq())) return;
        for (size_t k = 0; k < l.size(); ++k) { auto& x = l[k]; la[k] = {x.c->GetLinearVelocity(), x.c->GetAngularVelocity()}; x.v = V + w.Cross(Vec3(x.c->GetCenterOfMassPosition() - centre)); x.w = w; }
    }
    // Ce qu'ils peuvent devoir avant qu'on les freine, J : de quoi se soulever d'un cinquième de millimètre. Il reste dû (`dettes`) et se rend dès que le total baisse.
    // why: d'un pas à l'autre le total tremble ; en ôter chaque hausse sans compter chaque baisse freinait tout, et la portière lancée d'un camion posé s'arrêtait en route. Sans rien compter, une épave en équilibre montait de trois joules par seconde.
    // Ce que des ressorts portent y a droit en entier ; le reste, à ce que son poids travaille en un pas. why: un socle immobile prêtait deux joules et demi à l'arme légère qui tournait dessus ; sans rien, un éclat pris sous un mur l'enfonçait
    double jeu(const std::vector<Parti>& l, double dt) const {
        double m = 0; for (auto& x : l) m += (size_t(x.i) >= ressort.size() || ressort[x.i] ? .002 : std::min(.002, 9.81 * x.c->GetLinearVelocity().Length() * dt)) / x.c->GetMotionProperties()->GetInverseMass();
        return m;
    }
    double energie(const Mecanique& meca, const std::vector<Parti>& l, double dt) const {
        std::vector<char> dedans(corps.size(), 0); double e = 0; for (auto& x : l) dedans[x.i] = 1, e += porte(*x.c, dt);
        reserves(meca, dt, [&](int a, int, double u) { if (dedans[a]) e += u; }); return e;
    }
    double ramener(const Mecanique& meca, std::vector<Parti>& l, double permis, double dt) const {
        std::vector<std::pair<Vec3, Vec3>> la; la.reserve(l.size()); for (auto& x : l) la.push_back({x.c->GetLinearVelocity(), x.c->GetAngularVelocity()});
        std::vector<char> dedans; if (std::any_of(l.begin(), l.end(), [&](auto& x) { return size_t(x.i) >= ressort.size() || ressort[x.i]; })) dedans.assign(corps.size(), 0);
        if (!dedans.empty()) for (auto& x : l) dedans[x.i] = 1;
        auto total = [&](float part) {
            // why: qui vient de s'endormir n'avance plus ; la vitesse qu'on lui rendait lui restait sans fin, et rien ne se disait au repos
            double e = 0; for (size_t k = 0; k < l.size(); ++k) { auto& x = l[k]; if (part < 1 && x.c->IsActive()) { x.c->SetLinearVelocity(x.v + (la[k].first - x.v) * part); x.c->SetAngularVelocity(x.w + (la[k].second - x.w) * part); } e += porte(*x.c, dt); }
            if (!dedans.empty()) reserves(meca, dt, [&](int a, int, double u) { if (dedans[a]) e += u; });
            return e;
        };
        const double du = jeu(l, dt), juste = permis + du; double e1 = total(1), vise = permis;
        // L'énergie selon la part gardée est une parabole, connue en 0, 1/2 et 1 : là où elle passe par ce qui est permis, ou au plus bas.
        const auto vers = [&] {
            const double e0 = total(0), demi = total(.5f), q = 2 * (e0 + e1 - 2 * demi), pente = e1 - e0 - q, d = pente * pente - 4 * q * (e0 - vise);
            e1 = total(q <= 0 ? (e0 < e1 ? 0 : .9999999f) : float(std::clamp((-pente + std::sqrt(std::max(0., d))) / (2 * q), 0., .9999999)));
        };
        if (e1 <= juste) return std::max(0., e1 - permis);
        vers(); if (e1 <= juste) return std::max(0., e1 - permis);
        if (l.size() > 1) {
            // Ceux que des ressorts relient paient d'abord. why: un camion qui se tasse sur ses lames freinait sa portière lancée, elle n'atteignait plus son loquet
            std::vector<Parti> s; std::vector<std::pair<Vec3, Vec3>> sa; for (auto& x : l) if (size_t(x.i) < ressort.size() && ressort[x.i]) s.push_back(x);
            if (s.size() > 1 && s.size() < l.size()) {
                sa.resize(s.size()); ensemble(s, sa);
                for (size_t k = 0, j = 0; k < l.size(); ++k) { auto& x = l[k]; la[k] = {x.c->GetLinearVelocity(), x.c->GetAngularVelocity()}; x.v = la[k].first; x.w = la[k].second; if (j < s.size() && s[j].i == x.i) { x.v = s[j].v; x.w = s[j].w; ++j; } }
                vers(); if (e1 <= juste) return std::max(0., e1 - permis);
            }
            // Ce que des ressorts doivent encore leur est permis : le mouvement de tous ne paie que ce qui dépasse.
            // why: huit joules dus par les lames d'un camion posé, trois millièmes au-dessus de ce qui leur est permis, se reprenaient d'un coup sur la boîte à gants qu'on claquait ; elle s'arrêtait net et retombait ouverte
            if (!dedans.empty()) vise = permis + .999 * du;
            ensemble(l, la); vers(); if (e1 <= juste) return std::max(0., e1 - permis);
        }
        // S'ils n'ont plus rien de propre, c'est leur course qui le paie : presque toujours au sol, qui le prend.
        { for (size_t k = 0; k < l.size(); ++k) { auto& x = l[k]; la[k] = {x.c->GetLinearVelocity(), x.c->GetAngularVelocity()}; x.v = x.w = Vec3::sZero(); } vers(); }
        return std::max(0., e1 - permis);  // ce qu'ils n'ont pas pu rendre
    }
    // Quand ils n'ont plus de mouvement pour payer : la part du chemin de ce pas qu'ils n'avaient pas de quoi faire est défaite.
    // why: remettre à sa place une pièce coincée retend le ressort qui l'y pousse, cinq joules par pas sans que rien ne bouge
    // Le chemin défait emporte son allure. why: une tour posée sur trois pieds, remise en place à chaque pas, y gardait vingt centimètres par seconde sans avancer, ne tombait pas et ne se posait jamais.
    double defaire(const Mecanique& meca, std::vector<Parti>& l, double permis, double dt) {
        std::vector<char> dedans(corps.size(), 0); std::vector<std::pair<RVec3, Quat>> la; std::vector<std::pair<Vec3, Vec3>> va;
        const bool ressorts = std::any_of(l.begin(), l.end(), [&](auto& x) { return size_t(x.i) >= ressort.size() || ressort[x.i]; });
        for (auto& x : l) { if (size_t(x.i) >= poses.size()) return 0; dedans[x.i] = 1; la.push_back({x.c->GetPosition(), x.c->GetRotation()}); va.push_back({x.c->GetLinearVelocity(), x.c->GetAngularVelocity()}); }
        // why: poser les deux cents pièces d'une épave onze fois par pas refaisait autant de fois leurs boîtes ; un essai ne pose que ce qu'un ressort relie, sa réserve se lit sur place, et calcule le reste sans y toucher.
        auto total = [&](float part, bool pour) {
            double e = 0;
            for (size_t k = 0; k < l.size(); ++k) {
                auto& x = l[k]; const auto& a = poses[x.i]; const bool vif = x.c->IsActive();
                const RVec3 p = a.first + (la[k].first - a.first) * part; const Quat q = a.second.SLERP(la[k].second, part).Normalized(); const Vec3 v = vif ? va[k].first * part : va[k].first, w = vif ? va[k].second * part : va[k].second;
                if (pour || size_t(x.i) >= ressort.size() || ressort[x.i]) { x.c->SetPositionAndRotationInternal(p, q, false); if (vif) { x.c->SetLinearVelocity(v); x.c->SetAngularVelocity(w); } e += porte(*x.c, dt); }
                else e += porte(*x.c, p, q, v, w, dt);
            }
            if (ressorts) reserves(meca, dt, [&](int a, int, double u) { if (dedans[a]) e += u; });
            return e;
        };
        const double juste = std::max(permis + jeu(l, dt), total(0, false));  // ce qu'ils doivent encore ne leur interdit pas un chemin qui n'ajoute rien
        float bas = 0, haut = 1; for (int k = 0; k < 10; ++k) { const float m = .5f * (bas + haut); (total(m, false) > juste ? haut : bas) = m; }
        const double e = total(bas, true);
        // Sans passer par le monde. why: il fait repartir l'attente du sommeil ; une cible posée dans l'herbe ne s'endormait jamais, ni une épave de camion. Sa recherche n'y perd rien : ses boîtes ne font que s'élargir dans le pas, elles contiennent le départ, l'arrivée et ce qui est entre les deux.
        return std::max(0., e - permis);
    }
    // Un pneu rend ce que sa tache vient de gagner sans course, jamais ce que les autres doivent.
    // why: il payait à chaque pas le tremblement de toute l'épave. Sa roue entrait dans le sol d'un centimètre par seconde, pneu gonflé, et rien ne s'endormait dessus.
    std::vector<double> gagne;  // par pneu, J, depuis le dernier `gonfler`
    double degonfler(const std::vector<Parti>& l, double reste, float dt) {
        for (auto& t : taches) if (double& g = gagne[t.pneu]; reste > 0 && g > 0) if (const int a = rang(t.roue); std::any_of(l.begin(), l.end(), [&](auto& x) { return x.i == a; })) {
            const float r = t.c->reserve(dt); t.creux += t.c->baisser(float(std::min(reste, g)), dt); const double paye = r - t.c->reserve(dt); reste -= paye; g -= paye;
        }
        return std::max(0., reste);
    }
    struct Poussee { double depuis = -1e9; Vec3 v = Vec3::sZero(); };
    std::vector<Poussee> pousses;  // par grain : depuis quand son grand pan est poussé, et l'allure d'alors ; le pan qui se fend la garde
    Couches couches;
    FiltreLarge large;
    FiltrePaire paire;
    TempAllocatorImpl temp{64 * 1024 * 1024};
    // Un fil pour un objet, plusieurs pour une foule d'éclats : le résultat d'un geste est identique dans les deux cas (`Ecoute::reunir`).
    JobSystemThreadPool seul{cMaxPhysicsJobs, cMaxPhysicsBarriers, 0};
    std::unique_ptr<JobSystemThreadPool> equipe;
    std::unique_ptr<Envers> envers;
    Aide aide;
    double maille = PAS;  // s : le pas de la grille en cours
    int casses = 1, calmeCasse = 0;  // comme `decoupes_` et `calme_`, pour les seuls chocs
    bool partent(double t) const { return std::any_of(epars.begin(), epars.end(), [&](auto& e) { return t < e.second.fin; }); }
    bool vole() const { return std::any_of(epars.begin(), epars.end(), [](auto& e) { return e.second.parti && e.second.vif; }); }
    void bouger(float dt) {
        for (auto& t : taches) t.c->relever(monde.GetGravity(), dt);
        for (auto& t : matelas) t.c->relever(monde.GetGravity(), dt);
        if (Simulation::renforts < 0) { if (!envers) envers = std::make_unique<Envers>(); monde.Update(dt, 1, &temp, envers.get()); return; }
        const uint32 n = monde.GetNumActiveBodies(EBodyType::RigidBody);
        if (Simulation::renforts <= 0 || n < FOULE) { monde.Update(dt, 1, &temp, &seul); return; }
        const bool a = aide.demander(); auto t = std::chrono::steady_clock::now();
        monde.Update(dt, 1, &temp, a ? static_cast<JobSystem*>(&equipiers()) : &seul);
        aide.noter(ms(t) / n);
    }
    // why: le sol est un demi-espace, on ne le traverse pas ; mais ce qui tombe vite s'y enfonce de tout un pas avant que Jolt ne le voie. Son point le plus bas revient à la surface, et le choc se fait là au pas suivant.
    // Couper le pas de tout le monde pour lui coûtait trois fois plus cher, tant qu'un seul débris retombait.
    // Seule sa chute compte. why: un éclat qui filait au ras du sol y était remonté à chaque pas avant de toucher ; rien ne le frottait, il glissait encore à dix-huit kilomètres-heure huit secondes après le tir
    void toucherLeSol(float dt) {
        for (size_t c = 0; c < corps.size(); ++c) {
            const Body* k = monde.GetBodyLockInterfaceNoLock().TryGetBody(corps[c]); if (!k || !k->IsActive() || !k->IsDynamic()) continue;
            const Vec3 v = k->GetLinearVelocity(); if (-v.GetY() * dt <= .5f * taille(*k).ReduceMin() || k->GetWorldSpaceBounds().mMin.GetY() >= -AFFLEURE) continue;
            const RMat44 m = k->GetWorldTransform(); float bas = 0;
            for (int g : membres[c]) for (auto& p : bouts[g].points) bas = std::min(bas, float((m * RVec3(p)).GetY()));
            if (bas >= -AFFLEURE) continue;
            // Remonté, il n'a pas pris l'élan de ce qu'il n'est pas descendu.
            const float haut = std::min(-bas - AFFLEURE, -v.GetY() * dt); auto& bi = monde.GetBodyInterfaceNoLock();
            bi.SetPosition(corps[c], k->GetPosition() + RVec3(0, haut, 0), EActivation::DontActivate);
            bi.SetLinearVelocity(corps[c], Vec3(v.GetX(), -std::sqrt(std::max(0.f, v.GetY() * v.GetY() + 2 * monde.GetGravity().GetY() * haut)), v.GetZ()));
        }
    }
    // why: la remise en place des contacts, douce pour qu'un éclat coincé se cale, laissait une toile de siège treize centimètres sous terre vingt secondes après l'explosion ; du sol, on ressort à dix centimètres par seconde.
    void deterrer(float dt) {
        auto& l = ecoute.enfouis;
        std::sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });  // le plus profond de chacun d'abord
        for (size_t i = 0; i < l.size(); ++i) {
            if (i && l[i].first == l[i - 1].first) continue;
            Body* k = monde.GetBodyLockInterfaceNoLock().TryGetBody(l[i].first); if (!k || !k->IsActive() || k->GetLinearVelocity().LengthSq() > .01f) continue;  // en plein choc, c'est le contact qui le rend : l'aider lancerait un pan de mur
            k->SetPositionAndRotationInternal(k->GetPosition() + RVec3(0, std::min(l[i].second - ENFOUI, .1f * dt), 0), k->GetRotation(), false);  // passer par le monde ferait repartir l'attente du sommeil
        }
        l.clear();
    }
    JobSystem& equipiers() {
        if (!equipe) {
            equipe = std::make_unique<JobSystemThreadPool>();
#ifdef __APPLE__
            equipe->SetThreadInitFunction([](int) { pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0); });
#endif
            equipe->Init(cMaxPhysicsJobs, cMaxPhysicsBarriers, Simulation::renforts);
        }
        return *equipe;
    }
    // why: Jolt rend les numéros libérés dans l'ordre inverse et range les contacts par numéro ; la même explosion, refaite après une remise à neuf, donnait une autre scène.
    // Une fois tout retiré, on lui fait oublier les contacts d'avant, puis on prend et on rend tous les numéros : le prochain corps a le premier, comme dans un monde neuf.
    void renumeroter() {
        monde.Update(float(PAS), 1, &temp, &seul); tailles.clear();
        auto& b = bi(); const BodyCreationSettings rien(new SphereShape(1), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, FIXE);
        std::vector<BodyID> l; uint32 haut = 0;
        do { l.push_back(b.CreateBody(rien)->GetID()); haut = std::max(haut, l.back().GetIndex()); } while (haut + 1 > monde.GetNumBodies());
        auto rendre = [&] { std::sort(l.begin(), l.end(), [](auto& x, auto& y) { return x.GetIndex() > y.GetIndex(); }); for (auto id : l) b.DestroyBody(id); };
        rendre(); std::reverse(l.begin(), l.end());
        for (auto& id : l) { id = BodyID(id.GetIndex(), 0); b.CreateBodyWithID(id, rien); }
        rendre();
    }
    // La taille d'un corps au repos, relue seulement si sa forme change.
    struct Taille { BodyID id; ShapeRefC forme; Vec3 t; Vec3 p; Quat q; float pose; };  // où il était il y a `pose` secondes d'appui (`assoupir`)
    std::vector<Taille> tailles;
    // Ce qui se fige quand la scène pèse trop (`Simulation::figer`) : où était chaque corps au dernier relevé, par rang de Jolt ; depuis quand chacun est tombé ; et ce qui s'endort à la fin de ce pas.
    std::vector<std::pair<BodyID, Vec3>> ancres; double ancrees = 0; std::map<int, double> chutes; std::vector<BodyID> aFiger; std::vector<std::pair<int, BodyID>> aEmbarquer;
    std::mutex verrouGros; std::map<int, std::pair<size_t, int>> gros;  // par segment ouvert : combien de morceaux avait la scène, et le plus gros des siens
    Vec3 taille(const Body& c) {
        size_t i = c.GetID().GetIndex(); if (tailles.size() <= i) tailles.resize(i + 1);
        auto& x = tailles[i]; if (x.id != c.GetID() || x.forme.GetPtr() != c.GetShape()) x = {c.GetID(), c.GetShape(), c.GetShape()->GetLocalBounds().GetSize(), Vec3::sReplicate(1e9f), Quat::sIdentity(), 0};
        return x.t;
    }
    struct Retenue { BodyID id; Vec3 force, bras, couple; };  // ce que l'herbe retient, jusqu'à sa prochaine lecture ; le bras tourne avec le corps
    std::vector<Retenue> retenues;
    std::map<BodyID, std::pair<Vec3, float>> tenus;  // ce que le vent a réveillé : où, et la part de son poids qu'il poussait
    PhysicsSystem monde;
    std::vector<Type::Bout> bouts;            // par grain
    Matiere sol = solDur();
    std::vector<int> corpsDe;                 // grain -> corps, -1 absent
    std::vector<BodyID> corps;
    std::vector<std::vector<int>> membres;    // par corps, dans l'ordre de sa forme
    // Une époque : qui tient avec qui, jusqu'au prochain changement.
    struct Epoque { std::vector<int> corpsDe; std::vector<char> entiere; std::vector<std::shared_ptr<const Plante>> charpentes; uint64_t numero = 0; };
    std::vector<std::shared_ptr<Plante>> charpentes;  // ce qui est planté en ce moment
    std::vector<char> arraches;                          // par grain : sorti de terre
    std::vector<float> entames;                          // par grain, m² : ce que la lame y a déjà ouvert
    // Abattre.inc : ce que les balles et les éclats ont mangé de la section d'un tronc, case par case, dans le repère de l'objet.
    struct Rongee { static constexpr int N = 32; Vec3 axe, u, w, vide = Vec3::sZero(), chemin = Vec3::sZero(); float bas = 0, haut = 0, x0 = 0, y0 = 0, pas = 0, plein = 0, garde = 0, ou = 0, fois = 1e9f; bool souffle = false; std::array<float, N * N> reste{}; Vec3 milieu = Vec3::sZero(); std::vector<int> membres; };
    std::map<int, Rongee> rongees;                       // par tronc : la section qu'on y mange, sous le numéro du premier morceau touché
    std::map<int, int> sections;                         // par morceau : la section dont il est
    std::map<int, Vec3> penchent;                        // par exemplaire : de quel côté son tronc a été ouvert ou poussé
    struct Chancelant { BodyID id; double depuis; Vec3 pied; std::vector<Vec3> points; float large; Vec3 couple = Vec3::sZero(); }; std::vector<Chancelant> chancelants;  // debout sans racines ; points : sous son pied, dans le repère de l'objet
    Vec3 milieu(int g) const { return bouts[g].centre; }
    struct Charge { int grain; Vec3 force, ou; }; std::vector<Charge> charges;  // N, dans le monde : ce qui tire sur une branche pendant ce pas
    bool feuillu = false, fibreux = false;  // fibreux : il y a du bois d'arbre dans la scène
    BodyID solId; std::vector<BodyID> fixes;  // fixes : les corps du décor
    std::vector<Epoque> epoques;
    struct Image { double t; int epoque; size_t debut, pneus; };
    struct Pied { V3 bas; float e; };  // vers ce qui l'écrase, dans le monde, et de combien
    std::vector<Pied> pieds;                  // par image, un par pneu
    std::vector<Image> images;
    std::deque<Pose> film;                    // par image, un par corps
    double prochainPas = 0;
    // Mener.inc
    struct Suivant { int grain, chef; Mat44 ou; Vec3 v = Vec3::sZero(), w = Vec3::sZero(); };  // chef : le segment qu'il suit, 19 l'arme ; ou : sa place dans son repère
    struct Joue { int ex, arme; double fin; std::array<Mat44, 20> vers; std::vector<Suivant> tous; };
    std::vector<Joue> menes;
    std::map<int, double> rendus;  // par exemplaire, J : ce qu'il lui reste pour dégager ses membres de la pose où l'animation les croisait
    // Rouler.inc : un véhicule intact qui va d'un bloc. `ou`, `cap` : le milieu de ses roues fixes, au sol, et vers où il va, rad autour de Y ; tout le reste se dit dans ce repère.
    struct Bloc {
        struct Suit { int grain, roue; Mat44 ou; bool palpe = false; };  // palpe : éveillé, il sent ce qu'il rencontre
        struct Tourne { int grain; Vec3 axe, lieu; float rayon, angle; bool dirige; };
        int ex; bool pris = false, pose = false, gele = false; int calme = 0; float attend = 0,  // gele : abîmé, il ne tient d'un bloc qu'arrêté
             v = 0, tour = 0, cap = 0, empattement = 1, masse = 0; Vec3 ou = Vec3::sZero();
        std::vector<Suit> tous; std::vector<Tourne> roues; AABox boite;
        bool crible = false;  // abîmé, et pourtant d'un bloc en roulant : seulement quand la scène pèse trop
        bool gonfle = false, affaisse = false;  // figé alors qu'un pneu se vidait encore ; et rendu vrai pour s'y poser
    };
    std::vector<Bloc> blocs;
    std::map<std::pair<int, int>, Vibrant> vibrants;  // corps et pièce -> ce qui vibre, jusqu'à la prochaine époque
    std::vector<char> alleges;  // par grain : a perdu du sable
    std::vector<float> liquide; std::vector<int> porteur; std::vector<V3> fond;  // par exemplaire : kg contenus, le corps qui les porte, leur centre dans l'objet
    std::vector<float> solidite;              // par grain, 1 intact, 0 consumé
    bool ronge = false;
    struct Rabot { int g; V3 n; float d; }; std::vector<Rabot> rabots; struct Creux { std::vector<int> toile; V3 p, n; float rayon, creux, epais; }; std::vector<Creux> creux;  // le sable parti des sacs, à ôter après ce pas, et leur toile qui le suit
    float solide(int a, int b) const { auto un = [&](int g) { return size_t(g) < solidite.size() ? solidite[g] : 1.f; }; return std::min(un(a), un(b)); }  // ce que le feu laisse de force à l'attache de deux morceaux
    struct Dechirure { int g; V3 n; float d; }; std::vector<Dechirure> dechirures;
    double fuite = 0;                         // s depuis la dernière goutte tombée des machines
    double carte = -1; V3 coin{}; std::vector<uint8_t> roux;  // le sol brûlé déjà rendu à l'herbe
    std::map<int64_t, std::pair<uint64_t, std::vector<uint8_t>>> brule;  // par dalle de brûlis, le même

    struct Tache { int pneu; BodyID roue, autre; SubShapeID s; Ref<Gomme> c; float creux; };  // où un pneu porte ; creux : m de son écrasement que rien n'a payé, un pneu apparu déjà enfoncé dans ce qu'il touche ; il ne pousse pas tant qu'il n'en est pas ressorti
    std::vector<Tache> taches;
    struct Matelas { int grain; BodyID moi, autre; SubShapeID s; Ref<Gomme> c; Vec3 ou = Vec3::sZero(); float raide = 0, travail = 0, vite = 0, depuis = 0; bool dit = false; };  // où un feuillage se tasse, et sur quoi ; travail : J pris à se tasser et pas encore entendus, depuis tant de secondes, au plus vite à cette allure
    std::vector<Matelas> matelas; std::vector<float> tassees;  // par grain : la part de son épaisseur déjà perdue
    void lacher(BodyID id) { std::erase_if(taches, [&](auto& t) { if (t.roue != id && t.autre != id) return false; monde.RemoveConstraint(t.c); return true; }); std::erase_if(matelas, [&](auto& t) { if (t.moi != id && t.autre != id) return false; monde.RemoveConstraint(t.c); return true; }); }  // ce corps va disparaître
    struct Envol { double debut, fin; bool parti = false, vif = true; };  // vif : un de ses morceaux bouge encore dans ses frères
    std::map<int, Envol> epars;  // par exemplaire soufflé : quand ses morceaux ne se cognent pas entre eux

    BodyInterface& bi() { return monde.GetBodyInterfaceNoLock(); }  // une image se calcule d'un seul fil hors de Jolt : prendre le verrou de chaque corps, vingt mille fois par image pour un camion, ne protégeait de rien
    double heurte = -1;  // dernier choc d'un assemblage
    void elanGarde(bool b) { auto s = monde.GetPhysicsSettings(); if (s.mConstraintWarmStart != b) { s.mConstraintWarmStart = b; monde.SetPhysicsSettings(s); } }
    int rang(BodyID id) const { if (const size_t k = id.GetIndex(); k < rangs.size() && size_t(rangs[k]) < corps.size() && corps[rangs[k]] == id) return rangs[k]; for (size_t i = 0; i < corps.size(); ++i) if (corps[i] == id) return int(i); return -1; }
    int grain(int c, SubShapeID s) const {
        auto& m = membres[c];
        if (m.size() == 1) return m[0];
        SubShapeID reste;
        auto* f = compose(monde.GetBodyInterfaceNoLock().GetShape(corps[c]).GetPtr());
        return m[std::min<size_t>(f->GetSubShapeIndexFromID(s, reste), m.size() - 1)];
    }
    // Deux morceaux montés l'un dans l'autre : l'enfoncement de leurs enveloppes ; passé sa taille de sa place, un morceau ne rentre plus là d'où il est sorti.
    struct Emboite { ShapeRefC a, b; float e, large, cale = 0; };
    std::shared_mutex verrouEmboites; std::unordered_map<uint64, Emboite> emboites; std::vector<int> rangs;  // rangs : par numéro de corps
    std::vector<char> demonte;  // par grain : détaché à la main
    void ranger() { for (size_t i = 0; i < corps.size(); ++i) { const size_t k = corps[i].GetIndex(); if (rangs.size() <= k) rangs.resize(k + 1, -1); rangs[k] = int(i); } }
    float emboite(const Body& a, SubShapeID sa, const Body& b, SubShapeID sb, float d) {
        auto morceau = [&](const Body& c, SubShapeID s) {
            auto& m = membres[rangs[c.GetID().GetIndex()]]; if (m.size() == 1) return m[0];
            SubShapeID reste; return m[std::min<size_t>(compose(c.GetShape())->GetSubShapeIndexFromID(s, reste), m.size() - 1)];
        };
        const int i = morceau(a, sa), j = morceau(b, sb);
        // Les membres d'un corps ne sont pas emboîtés : les voisins sont déjà écartés par leur articulation, les autres se heurtent pour de bon.
        if (grains[i].segment() && grains[j].segment()) return 0;
        const Type::Bout &A = bouts[i], &B = bouts[j]; const uint64 cle = uint64(std::min(i, j)) << 32 | uint32(std::max(i, j));
        const Type::Bout &P = i < j ? A : B, &Q = i < j ? B : A; Emboite* x = nullptr;
        { std::shared_lock l(verrouEmboites); if (auto k = emboites.find(cle); k != emboites.end()) x = &k->second; }  // une paire n'est lue que par un fil à la fois, et sa place ne bouge pas
        if (!x || x->a != P.coque || x->b != Q.coque) {
            CollideShapeSettings c; ClosestHitCollisionCollector<CollideShapeCollector> r;
            CollisionDispatch::sCollideShapeVsShape(P.coque, Q.coque, Vec3::sOne(), Vec3::sOne(), Mat44::sTranslation(P.centre), Mat44::sTranslation(Q.centre), {}, {}, c, r);
            const Emboite neuf{P.coque, Q.coque, r.HadHit() ? std::max(0.f, r.mHit.mPenetrationDepth) : 0, std::min(P.coque->GetLocalBounds().GetSize().Length(), Q.coque->GetLocalBounds().GetSize().Length())};
            std::unique_lock l(verrouEmboites); x = &(emboites[cle] = neuf);
        }
        const float parti = (Vec3(a.GetWorldTransform().InversedRotationTranslation() * (b.GetWorldTransform() * RVec3(B.centre))) - B.centre).Length();
        // why: une roue détachée est encore enfilée sur son moyeu : la pousser ne la bougeait pas. Ce qu'on démonte à la main sort librement de ce qui le portait, le temps de s'en éloigner de sa taille.
        const auto main = [&](int g) { return size_t(g) < demonte.size() && demonte[g]; };
        if (main(i) != main(j) && parti < (main(i) ? a : b).GetShape()->GetLocalBounds().GetSize().Length()) return 1e3f;
        // why: effacé avec la distance, l'enfoncement permis poussait lui-même le morceau dehors, et un embrayage montait de quinze millimètres par seconde à travers l'épave endormie. Il suit le morceau qui sort, sans jamais le presser.
        if (parti > x->large) x->e = std::min(x->e, std::max(0.f, d));
        const float e = x->e;
        // why: un morceau pris entre deux autres ne peut sortir ni de l'un ni de l'autre ; repoussé sans fin il secouait toute l'épave. Il se cale : ce qui dépasse le millimètre cède en un vingtième de seconde, et se referme dès qu'il s'écarte.
        const float trop = d - e; x->cale = trop < x->cale ? std::max(0.f, trop) : x->cale + CEDE_CALE * std::max(0.f, trop - x->cale - .001f);
        return e + x->cale;
    }
    float ombre(int g, Vec3 d) const { return ombre(std::vector<int>{g}, d); }
    float ombre(const std::vector<int>& l, Vec3 d) const {  // aire vue de face depuis cette direction : une tôle de chant n'offre presque rien
        d = monde.GetBodyInterfaceNoLock().GetRotation(corps[corpsDe[l[0]]]).Conjugated() * d; const Vec3 x = d.GetNormalizedPerpendicular(), y = d.Cross(x);
        std::vector<std::pair<float, float>> p, h; for (int g : l) for (auto& q : bouts[g].points) p.push_back({q.Dot(x), q.Dot(y)});
        std::sort(p.begin(), p.end()); float a = 0;
        for (int s = 0; s < 2; ++s, std::reverse(p.begin(), p.end())) {
            h.clear();
            for (auto& q : p) { while (h.size() > 1 && (h.back().first - h[h.size() - 2].first) * (q.second - h[h.size() - 2].second) <= (h.back().second - h[h.size() - 2].second) * (q.first - h[h.size() - 2].first)) h.pop_back(); h.push_back(q); }
            for (size_t i = 1; i < h.size(); ++i) a += h[i - 1].first * h[i].second - h[i].first * h[i - 1].second;
        }
        return .5f * std::fabs(a);
    }
    // Ce membre vu depuis `p`, rayon par rayon, m2 : tout ce qu'il montre seul, puis ce que l'onde en atteint. Un autre membre du même corps prend sa part à sa place ; un autre objet en laisse passer trois dixièmes.
    std::pair<float, float> silhouette(int c, const std::vector<int>& l, Vec3 p, Vec3 centre, int dedans) const {
        constexpr int N = 10;
        auto& bi = monde.GetBodyInterfaceNoLock(); const RMat44 m = bi.GetWorldTransform(corps[c]); const Vec3 d = centre - p, vers = d.NormalizedOr(Vec3::sAxisY()), x = vers.GetNormalizedPerpendicular(), y = vers.Cross(x);
        const float loin = d.Length(); float bas[2] = {FLT_MAX, FLT_MAX}, haut[2] = {-FLT_MAX, -FLT_MAX};
        for (int g : l) for (auto& q : bouts[g].points) {
            const Vec3 e = Vec3(m * RVec3(q)) - p; const float z = e.Dot(vers); if (z < .3f * loin || loin < .05f) { const float S = ombre(l, vers); return {S, S}; }  // la charge est contre lui : rien ne s'interpose
            const float t[2] = {e.Dot(x) * loin / z, e.Dot(y) * loin / z}; for (int k = 0; k < 2; ++k) { bas[k] = std::min(bas[k], t[k]); haut[k] = std::max(haut[k], t[k]); }
        }
        const TransformedShape lui = bi.GetTransformedShape(corps[c]); const int ex = grains[l[0]].exemplaire; const float pas[2] = {(haut[0] - bas[0]) / N, (haut[1] - bas[1]) / N};
        float seul = 0, vu = 0;
        for (int i = 0; i < N; ++i) for (int j = 0; j < N; ++j) {
            const RRayCast rayon{RVec3(p), (d + x * (bas[0] + (i + .5f) * pas[0]) + y * (bas[1] + (j + .5f) * pas[1])) * 2};
            RayCastResult a, b; if (!lui.CastRay(rayon, a)) continue;
            ++seul; b.mFraction = a.mFraction;
            const bool devant = monde.GetNarrowPhaseQuery().CastRay(rayon, b, {}, Mobiles()) && b.mBodyID != corps[c]; const int q = devant ? rang(b.mBodyID) : -1;
            vu += q < 0 ? 1 : grains[membres[q][0]].exemplaire == dedans ? 1 : grains[membres[q][0]].exemplaire == ex ? 0 : .3f;
        }
        return {seul * pas[0] * pas[1], vu * pas[0] * pas[1]};
    }
    Vec3 position(int g) const { return position(g, monde.GetBodyInterfaceNoLock().GetWorldTransform(corps[corpsDe[g]])); }
    Vec3 position(int g, const RMat44& corps) const {
        // Un segment transmet l'élan par son centre mesuré. La coque garde
        // sa propre origine pour les contacts et les rayons.
        Vec3 centre = grains[g].segment() ? v(grains[g].centre) : bouts[g].centre;
        return Vec3(corps * RVec3(centre));
    }
};

}  // namespace sm
#include "Bruits.hpp"
#include "Charpente.hpp"
namespace sm {
#include "Porter.inc"
// Le monde solide vu par le feu.
struct Simulation::PourLeFeu final : Solide {
    Simulation& s;
    explicit PourLeFeu(Simulation& s) : s(s) {}
    bool grain(int g, Pose& repos, V3& centre, V3& vitesse, int& corps) const override {
        auto& in = *s.in_; if (g < 0 || size_t(g) >= in.corpsDe.size() || in.corpsDe[g] < 0) return false;
        corps = in.corpsDe[g]; auto& bi = in.monde.GetBodyInterfaceNoLock(); RMat44 m = bi.GetWorldTransform(in.corps[corps]); Quat q = m.GetQuaternion();
        repos = {v(Vec3(m.GetTranslation())), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}}; centre = v(Vec3(m * RVec3(in.bouts[g].centre))); vitesse = v(bi.GetLinearVelocity(in.corps[corps]));
        // Un morceau de toile est là où elle pend : la flamme le cherche là, pas où la fiche l'a dessiné.
        if (V3 l; s.grains_[g].molle && s.tissu_->milieu(g, l)) { const V3 ici = v(Vec3(m * RVec3(v(l)))); for (int k = 0; k < 3; ++k) repos.p[k] += ici[k] - centre[k]; centre = ici; }
        return true;
    }
    float rayon(V3 o, V3 d, float portee, int sauf) const override {
        struct F final : BodyFilter { uint64 sauf; bool ShouldCollideLocked(const Body& b) const override { return b.GetUserData() != sauf; } } f; f.sauf = uint64(int64_t(sauf));
        RayCastResult x; return s.in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(v(o)), v(d) * portee}, x, {}, Mobiles(), f) ? x.mFraction * portee : -1;
    }
    int plusGros(int ex) const { std::vector<int> n(s.in_->corps.size(), 0); int k = -1; for (size_t i = 0; i < s.grains_.size(); ++i) if (s.grains_[i].exemplaire == ex && s.in_->corpsDe[i] >= 0) { int c = s.in_->corpsDe[i]; if (++n[c] > (k < 0 ? 0 : n[k])) k = c; } return k; }
    void eclater(int ex, V3 p, float e, bool soudure) override { int c = plusGros(ex); if (c < 0) return; if (soudure) { Bruit b{Bruit::Explose}; b.t = s.tete_; b.p = p; b.energie = e; s.noter(b); s.herbe_.souffler(p, e, s.tete_); } s.eclater(c, p, e, soudure); }
    bool souffler(const Souffle& o, double t0, double t1, float& donne) override { return s.souffler(o, t0, t1, donne); }
    void peser(int ex, float kg, V3 fond) override { auto& in = *s.in_; if (int(in.liquide.size()) <= ex) { in.liquide.resize(ex + 1, 0); in.porteur.resize(ex + 1, -1); in.fond.resize(ex + 1); } in.fond[ex] = fond; lester(ex, 0); in.liquide[ex] = kg; in.porteur[ex] = plusGros(ex); lester(ex, kg); }
    std::vector<double> travail;  // ce que ce poids a donné à l'objet depuis le début, J
    // Son poids tire là où il est : au fond, et du côté où l'objet penche. Son ballottement : `Feu::Interne::ballotter`.
    void tirer(double dt) {
        auto& in = *s.in_; auto& bi = in.monde.GetBodyInterfaceNoLock(); Vec3 g = in.monde.GetGravity();
        travail.resize(in.liquide.size(), 0);
        for (size_t e = 0; e < in.liquide.size(); ++e) if (in.liquide[e] > 0 && in.porteur[e] >= 0 && bi.IsActive(in.corps[in.porteur[e]])) {
            const BodyID b = in.corps[in.porteur[e]]; const Vec3 J = Vec3(bi.GetWorldTransform(b) * RVec3(v(in.fond[e])) - bi.GetCenterOfMassPosition(b)).Cross(g * in.liquide[e] * float(dt)), w = bi.GetAngularVelocity(b);
            bi.AddAngularImpulse(b, J); travail[e] += .5 * J.Dot(w + bi.GetAngularVelocity(b));
        }
    }
    const Body* porte(int ex) const { auto& in = *s.in_; if (size_t(ex) >= in.porteur.size() || in.porteur[ex] < 0) return nullptr; const Body* b = in.monde.GetBodyLockInterfaceNoLock().TryGetBody(in.corps[in.porteur[ex]]); return b && b->IsDynamic() ? b : nullptr; }
    bool cuve(int ex, Cuve& c) const override {
        const Body* b = porte(ex); if (!b) return false;
        const RMat44 m = b->GetWorldTransform(); const Quat q = m.GetQuaternion(); const double h = s.dtAvant_, y = b->GetCenterOfMassPosition().GetY() - .5 * h * b->GetLinearVelocity().GetY();
        c = {{v(Vec3(m.GetTranslation())), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}}, v(Vec3(b->GetCenterOfMassPosition())), v(b->GetLinearVelocity()), v(b->GetAngularVelocity()), 1 / b->GetMotionProperties()->GetInverseMass(), mouvement(*b), y, h, s.tete_, size_t(ex) < travail.size() ? travail[ex] : 0}; return true;
    }
    V3 tourne(int ex, V3 couple) const override { const Body* b = porte(ex); return b ? v(b->GetInverseInertia().Multiply3x3(v(couple))) : V3{}; }
    float freiner(int ex, double J) override {
        const Body* b = porte(ex); const double e = b ? mouvement(*b) : 0; if (e <= 0) return 1;
        const float k = float(std::sqrt(std::max(.25, 1 - J / e))); auto& bi = s.in_->monde.GetBodyInterfaceNoLock(); const BodyID id = b->GetID(); if (!bi.IsActive(id)) return 1;
        bi.SetLinearAndAngularVelocity(id, bi.GetLinearVelocity(id) * k, bi.GetAngularVelocity(id) * k); return k;
    }
    void pousser(int ex, V3 J, V3 p) override { auto& in = *s.in_; if (int(in.porteur.size()) <= ex || in.porteur[ex] < 0) return; BodyID b = in.corps[in.porteur[ex]]; auto& bi = in.monde.GetBodyInterfaceNoLock(); if (bi.IsActive(b)) bi.AddImpulse(b, v(J), RVec3(v(p))); }
    // Pour les chocs, sa masse s'ajoute à celle de l'objet.
    void lester(int ex, float kg) {
        auto& in = *s.in_; int c = in.porteur[ex]; if (c < 0) return; float m = 0; for (int i : in.membres[c]) m += s.grains_[i].masse;
        auto* p = in.monde.GetBodyLockInterfaceNoLock().TryGetBody(in.corps[c])->GetMotionProperties(); float neuf = 1 / (m + kg), k = neuf / p->GetInverseMass(); p->SetInverseMass(neuf); p->SetInverseInertia(p->GetInverseInertiaDiagonal() * k, p->GetInertiaRotation());
    }
    void relester() { auto& in = *s.in_; for (size_t e = 0; e < in.liquide.size(); ++e) if (in.porteur[e] >= 0 || in.liquide[e] > 0) { in.porteur[e] = plusGros(int(e)); if (in.liquide[e] > 0) lester(int(e), in.liquide[e]); } for (size_t g = 0; g < in.alleges.size(); ++g) if (in.alleges[g] && in.corpsDe[g] >= 0) rendreMasse(in.corpsDe[g]); }  // vide aussi : son rang d'avant la casse désignerait un autre corps
    // Le sable parti d'un morceau : sa masse baisse, son poids et son élan avec. Son centre, lui, ne bouge qu'à la prochaine casse : quelques millimètres.
    void semer(int g, float pas, std::vector<V3>& l) const override {
        auto& b = s.in_->bouts[g]; auto* c = Coque::de(b.coque.GetPtr()); if (!c) { l.push_back(v(b.centre)); return; }
        const AABox k = c->GetLocalBounds(); const Vec3 o = b.centre + c->GetCenterOfMass(); const auto& plans = c->GetPlanes(); const size_t avant = l.size();
        for (float x = k.mMin.GetX() + .5f * pas; x < k.mMax.GetX(); x += pas) for (float y = k.mMin.GetY() + .5f * pas; y < k.mMax.GetY(); y += pas) for (float z = k.mMin.GetZ() + .5f * pas; z < k.mMax.GetZ(); z += pas)
            if (std::all_of(plans.begin(), plans.end(), [&](auto& q) { return q.SignedDistance(Vec3(x, y, z)) <= 0; })) l.push_back(v(o + Vec3(x, y, z)));
        if (l.size() == avant) l.push_back(v(o));
    }
    float kilos(int g) const override { return s.grains_[g].masse; }
    void alleger(int g, float kg) override {
        auto& in = *s.in_; if (g < 0 || size_t(g) >= in.corpsDe.size() || in.corpsDe[g] < 0) return;
        s.grains_[g].masse = in.bouts[g].masse = std::max(1e-5f, s.grains_[g].masse - kg);
        if (in.alleges.size() < s.grains_.size()) in.alleges.resize(s.grains_.size(), 0); in.alleges[g] = 1; rendreMasse(in.corpsDe[g]);
    }
    void rendreMasse(int c) {
        auto& in = *s.in_; const float neuf = 1 / s.masseCorps(c); auto* p = in.monde.GetBodyLockInterfaceNoLock().TryGetBody(in.corps[c])->GetMotionProperties();
        if (!p || p->GetInverseMass() <= 0) return; const float k = neuf / p->GetInverseMass(); p->SetInverseMass(neuf); p->SetInverseInertia(p->GetInverseInertiaDiagonal() * k, p->GetInertiaRotation());
    }
    void raboter(int g, V3 n, float d) override { s.in_->rabots.push_back({g, n, d}); }
    void affaisser(const std::vector<int>& toile, V3 p, V3 n, float rayon, float creux, float epais) override { s.in_->creux.push_back({toile, p, n, rayon, creux, epais}); }
    void dechirer(int g, V3 n, float d) override { if (!s.grains_[g].molle && !s.exemplaires_[s.grains_[g].exemplaire].actif->peau) { s.in_->dechirures.push_back({g, n, d}); s.in_->ronge = true; } }  // un drap se déchire maille par maille, dans `Tissu`
    void ronger(int g, float reste) override { auto& l = s.in_->solidite; if (l.size() < s.grains_.size()) l.resize(s.grains_.size(), 1); l[g] = reste;
        const Matiere& m = s.exemplaires_[s.grains_[g].exemplaire].actif->matieres[s.grains_[g].matiere];
        if (m.gaz > 0) {  // un pneu qui brûle crève quand sa gomme s'est amincie, bien avant de tomber de sa jante
            l[g] = std::max(reste, .5f); if (reste < .95f) { for (auto& q : s.pneus_) if (q.exemplaire == s.grains_[g].exemplaire && q.piece == s.grains_[g].piece && q.fuite <= 0) q.fuite = 4e-4f; }
        } else if (reste < .45f) s.in_->ronge = true;
    }
};

Simulation::Simulation() {
    debris_ = std::make_unique<Debris>(); milieu_.vent = [this](V3 p, double t) { return vent(p, t); };
    preparerJolt();
    in_ = std::make_unique<Interne>(grains_);
    solide_ = std::make_unique<PourLeFeu>(*this); feu_ = std::make_unique<Feu>(*solide_); feu_->vent = [this](V3 p, double t) { return vent(p, t); };
    auto& m = in_->monde;
    m.Init(uint(MORCEAUX_MAX) + 1 + DECOR_MAX, 0, 65536, 32768, in_->couches, in_->large, in_->paire);
    in_->ecoute.emboite = [in = in_.get()](const Body& a, SubShapeID sa, const Body& b, SubShapeID sb, float d) { return in->emboite(a, sa, b, sb, d); };
    m.SetContactListener(&in_->ecoute); m.SetSimShapeFilter(&in_->toile);
    m.SetGravity(Vec3(0, -g_, 0));
    // why: les valeurs par défaut de Jolt visent des caisses d'un mètre ; ici un pépin fait 8 mm
    PhysicsSettings s = m.GetPhysicsSettings();
    s.mPenetrationSlop = .0002f;
    s.mSpeculativeContactDistance = .001f;
    s.mPointVelocitySleepThreshold = .03f;
    s.mMinVelocityForRestitution = .25f;
    s.mMaxPenetrationDistance = .0005f;  // why: Jolt repousse deux corps enfoncés en les déplaçant, sans vitesse : c'est de la hauteur donnée pour rien. À 10 mm, jusqu'à 1 m/s, un éclat coincé dans un trou de mur était soulevé puis retombait dix secondes durant ; à 0,5 mm, 5 cm/s, il se cale (384 tirs : aucun ne reste agité, contre 5)
    m.SetPhysicsSettings(s);
    Ref<Shape> plan = new PlaneShape(Plane(Vec3::sAxisY(), 0), nullptr, SOL); plan->SetUserData(reinterpret_cast<uint64_t>(&in_->sol));
    BodyCreationSettings sol(plan, RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, FIXE);
    in_->solId = in_->bi().CreateAndAddBody(sol, EActivation::DontActivate);
    meca_ = std::make_unique<Mecanique>(Monde{m, in_->corpsDe, in_->corps, in_->membres, grains_, exemplaires_,
        [this](int g, Vec3 d, float& bas, float& haut) { bas = 1e9f; haut = -1e9f; for (auto& p : in_->bouts[g].points) { bas = std::min(bas, p.Dot(d)); haut = std::max(haut, p.Dot(d)); } }});
    in_->ecoute.mecanique = meca_.get();
    tissu_ = std::make_unique<Tissu>(Monde{m, in_->corpsDe, in_->corps, in_->membres, grains_, exemplaires_, {}},
        [this](int g, Vec3& centre) { centre = in_->bouts[g].centre; return in_->bouts[g].coque.GetPtr(); },
        // why: chaque toile relisait les liens de toute la scène à chaque changement ; à cent soldats, en poser un de plus prenait 70 ms. Rangés par objet, ils se lisent une fois.
        [this, rang = std::map<int, std::vector<int>>{}, su = std::pair<uint64_t, size_t>{}](int e) mutable {
            std::set<std::pair<int, int>> r;
            if (const std::pair<uint64_t, size_t> la{in_->epoques.empty() ? 0 : in_->epoques.back().numero, liens_.size()}; !la.first || la != su) { su = la; rang.clear(); for (size_t k = 0; k < liens_.size(); ++k) if (const int x = grains_[liens_[k].a].exemplaire; x == grains_[liens_[k].b].exemplaire) rang[x].push_back(int(k)); }
            if (auto q = rang.find(e); q != rang.end()) for (int k : q->second) if (auto& l = liens_[size_t(k)]; !l.rompu && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.a] == in_->corpsDe[l.b]) r.insert({std::min(l.a, l.b), std::max(l.a, l.b)});
            return r;
        }, [this](V3 p, double t) { return vent_.tourbillonnant(p, tempsAir(t)); });
    vider();
}
Simulation::~Simulation() = default;

// Le décor : des corps immobiles, que tout le reste du calcul prend pour du sol.
void Simulation::decor(std::shared_ptr<const Decor> d) {
    auto& bi = in_->bi(); while (!in_->fixes.empty()) { auto id = in_->fixes.back(); in_->fixes.pop_back(); bi.RemoveBody(id); bi.DestroyBody(id); }  // à l'envers : leurs places se rendent dans l'ordre où elles ont été prises
    decor_ = std::move(d); milieu_.relief = nullptr; feu_->terre(nullptr); if (!decor_) return;
    milieu_.relief = [q = decor_](float x, float z) { return q->hauteur(x, z); }; feu_->terre(milieu_.relief);
    auto poser = [&](const Shape* f, RVec3Arg p, QuatArg q) { if (in_->fixes.size() < DECOR_MAX) in_->fixes.push_back(bi.CreateAndAddBody(BodyCreationSettings(f, p, q, EMotionType::Static, FIXE), EActivation::DontActivate)); };
    for (auto* r : {&decor_->pres, &decor_->loin}) if (r->n) {
        // why: là où la terre est plate, le plan y = 0 porte déjà ; une case de plus au même endroit y mettrait deux sols
        // Par dalles de seize cases : une seule grille couvrirait toute la vallée, et chaque pièce d'un camion s'y comparerait à chaque pas, même loin de toute pente.
        constexpr int D = 16, N = D + 4; const float milieu = .5f * r->n;
        auto sert = [&](int a, int b) { return a >= 0 && b >= 0 && a < r->n && b < r->n && r->plein(a, b) && !(r->trou > 0 && std::fabs((a + .5f - milieu) * r->pas) < r->trou && std::fabs((b + .5f - milieu) * r->pas) < r->trou); };
        for (int J = 0; J < r->n; J += D) for (int I = 0; I < r->n; I += D) {
            float h[N * N]; std::fill(h, h + N * N, HeightFieldShapeConstants::cNoCollisionValue); bool vide = true;
            for (int j = 0; j <= D && J + j <= r->n; ++j) for (int i = 0; i <= D && I + i <= r->n; ++i) {
                bool ici = false; for (int b : {j - 1, j}) for (int a : {i - 1, i}) ici |= a >= 0 && b >= 0 && a < D && b < D && sert(I + a, J + b);
                if (ici) { h[j * N + i] = r->en(I + i, J + j); vide = false; }
            }
            if (vide) continue;
            HeightFieldShapeSettings s(h, Vec3(r->x0 + I * r->pas, 0, r->z0 + J * r->pas), Vec3(r->pas, 1, r->pas), uint32(N)); s.mBitsPerSample = 8; s.mBlockSize = 2;
            auto f = s.Create(); if (f.HasError()) continue;
            f.Get()->SetUserData(reinterpret_cast<uint64_t>(&in_->sol)); poser(f.Get(), RVec3::sZero(), Quat::sIdentity());
        }
        // Les carrés fins : une dalle chacun.
        constexpr int F = SM_FIN_N, M = F + 4; for (size_t q = 0; q < r->rang.size(); ++q) if (r->rang[q] >= 0) {
            const Relief k = r->carre(r->rang[q], int(q) % r->carres(), int(q) / r->carres()); float h[M * M]; std::fill(h, h + M * M, HeightFieldShapeConstants::cNoCollisionValue);
            for (int j = 0; j <= F; ++j) for (int i = 0; i <= F; ++i) h[j * M + i] = k.en(i, j);
            HeightFieldShapeSettings s(h, Vec3(k.x0, 0, k.z0), Vec3(k.pas, 1, k.pas), uint32(M)); s.mBitsPerSample = 8; s.mBlockSize = 2;
            auto f = s.Create(); if (f.HasError()) continue;
            f.Get()->SetUserData(reinterpret_cast<uint64_t>(&in_->sol)); poser(f.Get(), RVec3::sZero(), Quat::sIdentity());
        }
    }
    std::vector<ShapeRefC> formes;
    for (auto& m : decor_->modeles) {
        StaticCompoundShapeSettings c; int k = 0;
        for (auto& q : m.coques) if (!q.feuillage) {
            Array<Vec3> l; for (auto& p : q.points) l.push_back(v(p));
            if (Ref<ConvexHullShape> e = envelopper(l)) { e->SetUserData(reinterpret_cast<uint64_t>(&decor_->matieres[q.matiere])); c.AddShape(Vec3::sZero(), Quat::sIdentity(), e); ++k; }
        }
        formes.push_back(k ? ShapeRefC(c.Create().Get()) : ShapeRefC());
    }
    for (auto& o : decor_->objets) if (auto& f = formes[o.modele]) poser(o.echelle == 1 ? f.GetPtr() : new ScaledShape(f, Vec3::sReplicate(o.echelle)), RVec3(v(o.pose.p)), Quat(o.pose.q[0], o.pose.q[1], o.pose.q[2], o.pose.q[3]));
    in_->monde.OptimizeBroadPhase();
}

// Crée le corps qui réunit ces grains, à la pose d'où ils viennent.
static BodyID creer(BodyInterface& bi, const std::vector<Grain>& grains, const std::vector<Type::Bout>& bouts, const std::vector<int>& ids, int exemplaire, RVec3Arg p, QuatArg q, bool actif, ObjectLayer couche = MOBILE) {
    ShapeRefC forme;
    if (ids.size() > 1) {
        StaticCompoundShapeSettings c;
        // why: un bout de sangle tombé avec son rivet ne posait que sur le rivet ; ses dix-neuf centimètres passaient au travers du plancher, s'y balançaient sans fin et tenaient tout le camion éveillé
        float toile = 0, raide = 0; for (int i : ids) (grains[i].molle ? toile : raide) += grains[i].masse;
        const bool pend = raide > toile;  // ce qui l'emporte est ce qui pèse ; un rivet au bout d'une sangle ne la porte pas, elle se pose elle-même
        for (int i : ids) c.AddShape(bouts[i].centre, Quat::sIdentity(), pend && grains[i].molle && Coque::de(bouts[i].coque) ? new Coque(*static_cast<const Coque*>(bouts[i].coque.GetPtr()), true) : bouts[i].coque.GetPtr());
        forme = c.Create().Get();
    } else forme = RotatedTranslatedShapeSettings(bouts[ids[0]].centre, Quat::sIdentity(), bouts[ids[0]].coque).Create().Get();
    MassProperties mp = forme->GetMassProperties();
    for (int i : ids) if (grains[i].segment()) {
        mp = peserSegment(forme, grains[i], *bouts[i].coque, bouts[i].centre);
        break;
    }
    BodyCreationSettings b(forme, p, q, EMotionType::Dynamic, couche);
    b.mLinearDamping = b.mAngularDamping = 0;  // rien ne freine sans cause : l'air et les contacts, dans freiner
    // why: pas de balayage continu (LinearCast) : il rend au choc plus d'énergie qu'il n'en arrive ; à 480 pas par seconde le sol, un demi-espace, arrête tout
    b.mMaxLinearVelocity = 2000; b.mMaxAngularVelocity = 400;
    b.mUserData = uint64(exemplaire);
    // Jolt prend le plus grand nombre de passes de tout ce qui se touche : une miette n'en retire jamais à un gros morceau.
    if (forme->GetLocalBounds().GetSize().ReduceMax() < MIETTE) { b.mNumVelocityStepsOverride = 4; b.mNumPositionStepsOverride = 1; }
    Body* c0 = bi.CreateBody(b);
    // why: sous un millionième de kg.m2, Jolt remplace l'inertie par celle d'une boule d'un mètre de rayon, et un éclat tourne comme un volant sans jamais s'arrêter
    float k = 1 / std::max(mp.mInertia.GetDiagonal3().ReduceMax(), 1e-20f);
    for (uint i = 0; i < 3; ++i) mp.mInertia.SetColumn3(i, mp.mInertia.GetColumn3(i) * k);
    Mat44 axes; Vec3 diag;
    if (mp.DecomposePrincipalMomentsOfInertia(axes, diag)) c0->GetMotionProperties()->SetInverseInertia(Vec3::sReplicate(k) / Vec3::sMax(diag, Vec3::sReplicate(.02f)), axes.GetQuaternion());
    bi.AddBody(c0->GetID(), actif ? EActivation::Activate : EActivation::DontActivate);
    return c0->GetID();
}

// MARK: la scène
void Simulation::vider() {
    auto& bi = in_->bi();
    in_->ecoute.reunir();  // why: remise à neuf au milieu d'un pas, la scène neuve entendait les chocs de l'ancienne
    in_->menes.clear(); in_->ecoute.dedans.clear(); in_->rendus.clear(); in_->ecoute.menes.clear(); in_->ecoute.transports.clear(); in_->ecoute.heurtes.clear(); in_->blocs.clear(); in_->ecoute.blocs.clear(); in_->ecoute.cognes.clear();
    meca_->vider(); tissu_->vider(); while (!in_->charpentes.empty()) desamarrer(in_->charpentes.back()->corps);
    in_->arraches.clear(); in_->entames.clear(); in_->rongees.clear(); in_->sections.clear(); in_->penchent.clear(); in_->chancelants.clear(); in_->charges.clear(); in_->tassees.clear(); in_->feuillu = in_->ecoute.feuillu = in_->fibreux = false;
    for (auto id : in_->corps) { in_->lacher(id); bi.RemoveBody(id); bi.DestroyBody(id); }
    in_->renumeroter();
    in_->corps.clear(); in_->membres.clear(); in_->corpsDe.clear(); in_->bouts.clear(); in_->oublierIndex(); in_->emboites.clear(); in_->rangs.clear(); in_->demonte.clear();
    in_->epoques.clear(); in_->images.clear(); in_->film.clear(); in_->pieds.clear();
    in_->ecoute.chocs.clear(); in_->ecoute.appuis.clear(); in_->ecoute.touches.clear(); in_->ecoute.enfouis.clear(); in_->ecoute.avant.clear(); in_->ecoute.vifs.clear(); in_->ecoute.lents.clear(); in_->ancres.clear(); in_->ancrees = 0; in_->chutes.clear(); in_->aFiger.clear(); in_->gros.clear(); in_->dettes.clear(); in_->montee.clear(); in_->ecoute.assemble.clear(); in_->ecoute.pese = false;
    exemplaires_.clear(); grains_.clear(); liens_.clear(); absents_.clear(); dechirures_.clear(); blessures_.clear(); plaies_.clear(); taches_.clear();
    bruits_.clear(); cassures_.clear(); oublies_ = 0; pasBruit_ = 0; ++monde_; in_->ecoute.heurts.clear();
    herbe_.vider(); vent_.oublier(); pauses_.clear(); calmes_.clear(); debouts_.clear(); resteHerbe_ = 0; in_->retenues.clear(); in_->pousses.clear(); in_->tenus.clear();
    creve = 1; marques_.clear(); pneus_.clear(); eclatent_.clear(); fentes_.clear(); in_->ecoute.roulent.clear(); in_->ecoute.tendue = {}; in_->ecoute.donnees.clear(); in_->ecoute.traverse = false;
    tirs_.clear(); vols_.clear(); trous_.clear(); impacts_.clear(); debris_->vider(); tenu_.grain = -1; pieces_ = 0;
    vue_ = tete_ = geste_ = dtAvant_ = 0; decoupes_ = in_->casses = 1; calme_ = in_->calmeCasse = 0; reste_ = {}; moitie_.dt = 0; moitie_.charge = moitie_.onde = false; moitie_.retenus.clear(); onde_.reset(); refaits_ = nullptr; in_->attente.clear(); in_->heurte = -1; in_->elanGarde(true); in_->epars.clear();
    in_->prochainPas = PAS; oublierCharges();
    in_->liquide.clear(); in_->porteur.clear(); in_->alleges.clear(); in_->solidite.clear(); in_->ronge = false; in_->dechirures.clear(); in_->rabots.clear(); in_->creux.clear(); in_->fuite = 0; in_->carte = -1; in_->roux.clear(); feu_->vider(); amorces_.clear(); ouverts_.clear();
    epoque(); enregistrer();
}
void Simulation::remettre() {
    auto l = exemplaires_;
    vider();
    for (auto& x : l) if (x.scene) ajouter(x.type, x.depart, x.echelle, true, false, x.posture ? x.posture->nom : "");
    in_->images.clear(); in_->film.clear(); in_->pieds.clear();
    vue_ = tete_ = geste_ = dtAvant_ = 0; reste_ = {}; in_->prochainPas = PAS;
    enregistrer();
}
static Pneu chausser(const Actif&, int piece, int exemplaire, float echelle);
// D'une arme que les mains tiennent seule, ce qui n'est ni collé ni articulé à ce qu'elles serrent : son étui. De toute autre, son chargeur de rechange.
std::vector<char> Simulation::enTrop(const Actif& a, const Posture& t) const {
    std::vector<char> l(a.morceaux.size(), 0);
    if (t.appui != a.id) return l;
    if (!t.seul) { for (size_t i = 0; i < l.size(); ++i) l[i] = a.pieces[a.morceaux[i].piece].id.starts_with("rechange-"); return l; }
    std::vector<int> pere(a.morceaux.size());
    std::iota(pere.begin(), pere.end(), 0);
    auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
    for (auto& l : a.liens) pere[racine(l.a)] = racine(l.b);
    for (auto& l : a.liaisons) pere[racine(l.a)] = racine(l.b);
    std::set<int> tenus;
    for (auto& p : t.prises) for (size_t i = 0; i < a.morceaux.size(); ++i)
        if (int(i) == p.morceau || (p.morceau < 0 && a.pieces[a.morceaux[i].piece].id == p.piece)) tenus.insert(racine(int(i)));
    if (!tenus.empty()) for (size_t i = 0; i < l.size(); ++i) l[i] = !tenus.count(racine(int(i)));
    return l;
}

int Simulation::ajouter(std::shared_ptr<const Type> t, Pose p, float ech, bool scene, bool poids, const std::string& nom) {
    if (grains_.size() + t->bouts.size() > MORCEAUX_MAX) return -1;
    commencer();
    auto type = ech == 1 ? t : fabriquer(*t->actif, ech);
    const Actif& a = *t->actif;
    Exemplaire x{t, &a, p, ech, type->boite.GetExtent().Length(), int(grains_.size()), pieces_, scene, poids};
    for (auto& r : a.postures) if (r.nom == (nom.empty() ? a.posture : nom)) x.posture = &r;
    int ex = int(exemplaires_.size()), c = int(in_->corps.size());
    pieces_ += int(a.pieces.size());
    in_->ecoute.assemble.push_back(std::any_of(a.liens.begin(), a.liens.end(), [](auto& l) { return l.energie > 0; }));
    std::vector<int> ids;
    for (size_t i = 0; i < a.morceaux.size(); ++i) {
        auto& b = type->bouts[i];
        ids.push_back(int(grains_.size()));
        Grain g{ex, int(i), a.morceaux[i].piece, a.morceaux[i].matiere};
        g.masse = b.masse; g.volume = b.volume; g.centre = v(b.centre); g.molle = a.nappe && a.nappe->molle(int(i));
        auto& m = a.morceaux[i];
        if (size_t(m.porteur) < a.morceaux.size()) g.porteur = x.premierGrain + m.porteur;
        if (m.inertie[0] > 0) {
            g.centre = v(v(m.centre) * ech);
            g.inertie = v(v(m.inertie) * (ech * ech * ech * ech * ech));
        }
        grains_.push_back(g); in_->bouts.push_back(b); in_->corpsDe.push_back(c);
    }
    for (auto& l : a.liens) liens_.push_back({l.a + x.premierGrain, l.b + x.premierGrain, l.aire * ech * ech, v(v(l.centre) * ech), false, l.energie * ech * ech, l.normale});
    // Un corps par groupe collé ; un objet sans liaison n'en fait qu'un.
    std::vector<std::vector<int>> blocs;
    // Un objet posé à côté n'est plus tenu : ses attaches au personnage sont défaites, les siennes restent.
    std::vector<int> pose(a.morceaux.size(), -1);
    if (x.posture) for (size_t k = 0; k < x.posture->deposes.size(); ++k) for (size_t i = 0; i < pose.size(); ++i) if (a.pieces[a.morceaux[i].piece].id == x.posture->deposes[k].piece) pose[i] = int(std::find_if(x.posture->deposes.begin(), x.posture->deposes.begin() + k, [&](auto& d) { return d.p.p == x.posture->deposes[k].p.p && d.p.q == x.posture->deposes[k].p.q; }) - x.posture->deposes.begin());  // posées ensemble, elles restent attachées entre elles
    for (size_t k = liens_.size() - a.liens.size(); k < liens_.size(); ++k) if (auto& l = liens_[k]; pose[l.a - x.premierGrain] != pose[l.b - x.premierGrain]) l.rompu = true;
    // why: une sangle est coupée en tronçons pour suivre le corps qui la porte, sans rien entre eux ; retirée, elle redevient d'une seule pièce, sinon ses bouts s'envolent chacun de leur côté.
    std::vector<Lien> refaits;
    for (auto& p : a.pieces) if (p.morceaux.size() > 1 && pose[p.morceaux[0]] >= 0) for (int i : p.morceaux) for (int j : p.morceaux) if (i < j && std::none_of(a.liens.begin(), a.liens.end(), [&](auto& l) { return std::minmax(l.a, l.b) == std::minmax(i, j); })) {
        std::vector<Vec3> face; Vec3 c = Vec3::sZero();
        for (auto& u : a.morceaux[i].coque) if (std::any_of(a.morceaux[j].coque.begin(), a.morceaux[j].coque.end(), [&](auto& w) { return (v(u) - v(w)).LengthSq() < 1e-8f; })) face.push_back(v(u)), c += v(u);
        if (face.size() < 3) continue;
        Vec3 d = Vec3::sZero(); float haut = 0;
        for (auto& u : face) for (auto& w : face) if ((u - w).LengthSq() > d.LengthSq()) d = u - w;
        for (auto& u : face) for (auto& w : face) haut = std::max(haut, (u - w).Cross(d).Length());  // la diagonale par sa hauteur : l'aire d'une coupe rectangulaire
        refaits.push_back({i, j, haut, v(c / float(face.size())), 0, v((v(a.morceaux[j].centre) - v(a.morceaux[i].centre)).NormalizedOr(Vec3::sAxisY()))});
    }
    for (auto& l : refaits) liens_.push_back({l.a + x.premierGrain, l.b + x.premierGrain, l.aire * ech * ech, v(v(l.centre) * ech), false, 0, l.normale});
    if (a.liaisons.empty()) blocs.push_back(ids);
    else {
        std::vector<int> pere(ids.size()), de(ids.size(), -1);
        std::iota(pere.begin(), pere.end(), 0);
        auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
        for (auto& l : a.liens) if (pose[l.a] == pose[l.b]) pere[racine(l.a)] = racine(l.b);
        for (auto& l : refaits) pere[racine(l.a)] = racine(l.b);
        for (size_t i = 0; i < ids.size(); ++i) { int r = racine(int(i)); if (de[r] < 0) { de[r] = int(blocs.size()); blocs.emplace_back(); } blocs[de[r]].push_back(ids[i]); }
    }
    for (auto& b : blocs) {
        for (int i : b) in_->corpsDe[i] = int(in_->corps.size());
        RVec3 lieu(v(p.p));
        Quat q(p.q[0], p.q[1], p.q[2], p.q[3]);
        if (x.posture) {
            // Le chargement peut également placer une pièce libre, sans l'attacher au personnage.
            int m = grains_[b.front()].morceau;
            for (int i : b) if (grains_[i].segment()) { m = grains_[i].morceau; break; }
            const int k = pose[grains_[b.front()].morceau];
            Pose r = k < 0 ? posture(x, m) : x.posture->deposes[k].p;
            lieu += q * (v(r.p) * ech);
            q = q * Quat(r.q[0], r.q[1], r.q[2], r.q[3]);
        }
        in_->corps.push_back(creer(in_->bi(), grains_, in_->bouts, b, ex, lieu, q, !scene || p.p[1] > 0 || !a.liaisons.empty()));  // ce qui est articulé cherche lui-même son équilibre
        in_->membres.push_back(b);
    }
    exemplaires_.push_back(x);
    in_->fibreux |= std::any_of(a.matieres.begin(), a.matieres.end(), [](auto& m) { return m.flexion > 0; });
    amarrer(); in_->ecoute.feuillu = in_->feuillu |= std::any_of(a.matieres.begin(), a.matieres.end(), [](auto& m) { return m.feuille > 0; });
    meca_->ajouter(ex);
    { auto t = ensembles(); for (int i : ids) grains_[i].bout = t[i]; }
    for (size_t k = 0; k < a.pieces.size(); ++k) if (a.matieres[a.pieces[k].matiere].gaz > 0 && !a.pieces[k].morceaux.empty()) {
        pneus_.push_back(chausser(a, int(k), ex, ech)); pneus_.back().monte = meca_->tientLAir(x.premierGrain + a.pieces[k].morceaux[0]);
    }
    if (poids) in_->ecoute.pese = true;
    for (int g : ids) feu_->matiere(g, grains_[g], a.matieres[grains_[g].matiere], &a.morceaux[grains_[g].morceau].coque, ech, a.peau || std::any_of(a.foyers.begin(), a.foyers.end(), [&](auto& f) { return f.piece == grains_[g].piece; }));  // une mèche trempée ne se consume pas : c'est son liquide qui brûle
    for (auto& r : a.reservoirs) feu_->reservoir(ex, grains_, r, ech);
    for (auto& c : a.conduits) feu_->conduit(ex, grains_, a, c, ech);
    for (auto& f : a.foyers) feu_->meche(ex, x.premierGrain, a, f, ech);
    for (size_t k = 0; k < a.explosifs.size(); ++k) amorces_.push_back({ex, int(k)});
    in_->indexer(); in_->desindexer();  // why: la première explosion n'a plus à lire tout l'objet dans l'image du clic
    installer(); epoque(); tissu_->ajouter(ex, tete_); enregistrer();
    for (int q = 0; q <= ex; ++q) if (int o = exemplaires_[q].posture ? meca_->tenu(q) : -1; o >= 0 && std::max(o, q) == ex) sortirEtui(q, o, *exemplaires_[q].posture);
    return ex;
}
// Prise en main, une arme sort de son étui, qu'elle soit venue avant ou après celui qui la tient.
void Simulation::sortirEtui(int qui, int quoi, const Posture& t) {
    const auto trop = enTrop(*exemplaires_[quoi].actif, t);
    std::vector<int> l;
    for (size_t i = 0; i < trop.size(); ++i) if (trop[i] && in_->corpsDe[exemplaires_[quoi].premierGrain+i] >= 0) l.push_back(exemplaires_[quoi].premierGrain+int(i));
    if (!l.empty()) l = ceindre(qui, quoi, l);
    if (!l.empty()) effacer(l);
}
static std::vector<int> distincts(const std::vector<int>& grains, const std::vector<int>& corpsDe);
// L'étui de l'arme qu'il tient et son chargeur de rechange se portent à sa ceinture, chacun à sa place ; rend ce qui n'en a pas.
std::vector<int> Simulation::ceindre(int qui, int quoi, const std::vector<int>& etui) {
    const auto& h = exemplaires_[qui]; const auto& o = exemplaires_[quoi];
    std::vector<int> reste = etui;
    auto miennes = [&](const Place& p) { return p.gaine && p.objet == o.actif->id; };
    // Ce qui tient à cette pièce ; vide si elle n'est pas de ce qu'on range : la place est alors celle de l'étui.
    auto autour = [&](const Place& p) {
        std::vector<int> l;
        for (int k : etui) if (o.actif->pieces[grains_[k].piece].id == p.piece) { const auto t = meca_->ensemble(in_->corpsDe[k]); for (int i : etui) if (std::find(t.begin(), t.end(), in_->corpsDe[i]) != t.end()) l.push_back(i); break; }
        return l;
    };
    for (auto& p : h.actif->places) if (miennes(p)) {
        const int g = vivant(qui, p.porteur); if (g < 0) continue;
        auto siens = autour(p);
        if (siens.empty()) { siens = etui; for (auto& q : h.actif->places) if (miennes(q)) for (int k : autour(q)) std::erase(siens, k); std::erase_if(siens, [&](int k) { return o.actif->pieces[grains_[k].piece].id.starts_with("rechange-"); }); }  // qui n'a pas de place pour un chargeur n'en porte pas
        if (siens.empty()) continue;
        auto& bi = in_->bi();
        auto repere = [](const Pose& p, float e) { return RMat44::sRotationTranslation(Quat(p.q[0], p.q[1], p.q[2], p.q[3]).Normalized(), v(p.p)*e); };
        const auto l = distincts(siens, in_->corpsDe);
        const int gros = *std::max_element(l.begin(), l.end(), [&](int a, int b) { return masseCorps(a) < masseCorps(b); });
        const RMat44 va = bi.GetWorldTransform(in_->corps[in_->corpsDe[g]])*repere(p.etui, h.echelle)*bi.GetWorldTransform(in_->corps[gros]).InversedRotationTranslation();
        for (int c : l) {
            const RMat44 m = va*bi.GetWorldTransform(in_->corps[c]);
            bi.SetPositionAndRotation(in_->corps[c], m.GetTranslation(), m.GetQuaternion().Normalized(), EActivation::Activate);
            bi.SetLinearAndAngularVelocity(in_->corps[c], Vec3::sZero(), Vec3::sZero());
        }
        int k = in_->membres[gros].front();
        meca_->pendre(g, k, v(grains_[k].centre));
        for (int k : siens) std::erase(reste, k);
    }
    if (reste.size() < etui.size()) enregistrer();
    return reste;
}
// Où se met un personnage pour que l'objet de sa posture, tel qu'il est maintenant, tombe sous ses mains.
bool Simulation::rejoindre(const Posture& t, Pose& p, float ech) const {
    for (size_t o = exemplaires_.size(); o-- > 0;) {
        auto& x = exemplaires_[o];
        if (t.appui.empty() || x.actif->id != t.appui) continue;
        int g = x.premierGrain;
        if (!t.prises.empty()) for (size_t i = 0; i < x.actif->morceaux.size(); ++i)
            if (int(i) == t.prises[0].morceau || x.actif->pieces[x.actif->morceaux[i].piece].id == t.prises[0].piece) { g = x.premierGrain+int(i); break; }
        const Pose m = pose(g);
        const Quat q = Quat(m.q[0], m.q[1], m.q[2], m.q[3])*Quat(t.place.q[0], t.place.q[1], t.place.q[2], t.place.q[3]).Conjugated();
        const Vec3 l = v(m.p)-q*(v(t.place.p)*ech);
        p = {v(l), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}};
        return true;
    }
    return false;
}
Pose Simulation::placeLibre(const Type& t, V3 p, float ech) const {
    AABox b(t.boite.mMin * ech, t.boite.mMax * ech);
    Vec3 ici = v(p) - Vec3(b.GetCenter().GetX(), b.mMin.GetY(), b.GetCenter().GetZ());
    for (int k = 0; k < 400; ++k) {
        AABox w = b; w.Translate(ici); w.ExpandBy(Vec3::sReplicate(-.0005f));
        AllHitCollisionCollector<CollideShapeBodyCollector> l;
        in_->monde.GetBroadPhaseQuery().CollideAABox(w, l, {}, Mobiles());
        if (l.mHits.empty()) break;
        // why: la boîte d'un camion couvre aussi le vide de sa benne ; seul ce qui s'y trouve vraiment prend la place
        BoxShape boite(Vec3::sMax(w.GetExtent(), Vec3::sReplicate(.0005f)), 0); boite.SetEmbedded();
        AnyHitCollisionCollector<CollideShapeCollector> touche; CollideShapeSettings reglage;
        in_->monde.GetNarrowPhaseQuery().CollideShape(&boite, Vec3::sOne(), RMat44::sTranslation(RVec3(w.GetCenter())), reglage, RVec3(w.GetCenter()), touche, {}, Mobiles());
        if (!touche.HadHit()) break;
        ici += Vec3(0, .01f, 0);
    }
    return {v(ici), {0, 0, 0, 1}};
}

Pose Simulation::placePres(const Type& t, V3 p, V3 oeil, V3 regard, float marge) const {
    const AABox b = t.boite;
    const Vec3 o = v(oeil), c = v(regard), ici = v(p) - Vec3(b.GetCenter().GetX(), b.mMin.GetY(), b.GetCenter().GetZ());
    auto libre = [&](Vec3 q) {
        AABox w = b; w.Translate(q); w.mMin += Vec3(0, .002f, 0);
        AABox large = w; large.ExpandBy(Vec3::sReplicate(marge));
        if (large.Contains(o)) return false;
        AABox vu = w; vu.ExpandBy(Vec3::sReplicate(.02f));
        if (!vu.Contains(c) && RayAABox(o, RayInvDirection(c - o), w.mMin, w.mMax) < 1) return false;
        AnyHitCollisionCollector<CollideShapeBodyCollector> l;
        in_->monde.GetBroadPhaseQuery().CollideAABox(w, l, {}, Mobiles());
        return !l.HadHit();
    };
    // En s'écartant peu à peu, d'abord du côté où l'on a cliqué.
    Vec3 s = b.GetSize(), loin = v(p) - c; loin.SetY(0);
    if (loin.Length() < .004f) loin = Vec3(c.GetZ() - o.GetZ(), 0, o.GetX() - c.GetX());
    const float a0 = std::atan2(loin.GetZ(), loin.GetX()), r = std::max(.004f, .06f * std::max(s.GetX(), s.GetZ()));
    for (int n = 0; n < 60; ++n)
        for (int k = 0; k < (n ? 24 : 1); ++k) {
            float a = a0 + float((k + 1) / 2 * (k & 1 ? 1 : -1)) * JPH_PI / 12;
            Vec3 q = ici + n * r * Vec3(std::cos(a), 0, std::sin(a));
            if (libre(q)) return {v(q), {0, 0, 0, 1}};
        }
    return placeLibre(t, p);
}

// Avant un geste : on revient à la tête du temps, et on laisse une image de l'instant d'avant pour pouvoir y revenir.
void Simulation::commencer() {
    if (moitie_.dt > 0) suite();
    allerA(tete_);
    if (!exemplaires_.empty() && auRepos()) {
        double t = in_->prochainPas - tete_;
        pas(t);
        in_->prochainPas += PAS;
        vue_ = tete_;
    }
    geste_ = tete_; reste_ = {};
}

void Simulation::epoque() {
    Interne::Epoque e{in_->corpsDe, std::vector<char>(pieces_, 0), {in_->charpentes.begin(), in_->charpentes.end()}};
    for (auto& x : exemplaires_)
        for (size_t p = 0; p < x.actif->pieces.size(); ++p) {
            auto& ms = x.actif->pieces[p].morceaux;
            bool ok = !ms.empty();
            for (int m : ms) {
                int g = x.premierGrain + m, c = e.corpsDe[g], lie = grains_[g].porteur;
                if (c < 0 || c != e.corpsDe[lie < 0 ? x.premierGrain + ms[0] : lie]) { ok = false; break; }
            }
            e.entiere[x.premierePiece + p] = ok;
        }
    static std::atomic<uint64_t> numeros{0}; e.numero = ++numeros;
    in_->epoques.push_back(std::move(e));
    in_->vibrants.clear();
}
// why: d'un seul tenant, le film se recopiait en entier quand il grandissait ou qu'on oubliait son début : jusqu'à 26 ms d'un coup.
void Simulation::enregistrer() {
    herbe_.enregistrer(tete_);
    meca_->enregistrer(tete_);
    tissu_->foule = menage_.large; tissu_->serre = serre_; tissu_->oeil = v(menage_.oeil); tissu_->lent = menage_.large || (meca_->epave && in_->vole()); tissu_->avancer(tete_, in_->epoques.size(), vent_.souffle());
    in_->images.push_back({tete_, int(in_->epoques.size()) - 1, in_->film.size(), in_->pieds.size()});
    for (auto& q : pneus_) in_->pieds.push_back({q.bas, q.tasse});
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
    for (auto id : in_->corps) {
        const Body& c = *verrou.TryGetBody(id); Quat q = c.GetRotation();
        in_->film.push_back({v(Vec3(c.GetPosition())), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}});
    }
    if (in_->images.size() > size_t(MEMOIRE_S / PAS) || in_->film.size() > 5000000) {
        size_t n = in_->images.size() / 4, d = in_->images[n].debut, e = in_->images[n].pneus;
        in_->images.erase(in_->images.begin(), in_->images.begin() + n);
        in_->film.erase(in_->film.begin(), in_->film.begin() + d); in_->pieds.erase(in_->pieds.begin(), in_->pieds.begin() + e);
        herbe_.oublierAvant(in_->images.front().t);
        for (auto& i : in_->images) { i.debut -= d; i.pneus -= e; }
        oublierBruits(in_->images.front().t);
        meca_->oublier(in_->images.front().t); tissu_->oublier(in_->images.front().t);
    }
}

float Simulation::masseCorps(int c) const {
    float m = 0;
    for (int i : in_->membres[c]) m += grains_[i].masse;
    for (size_t e = 0; e < in_->liquide.size(); ++e) if (in_->porteur[e] == c) m += in_->liquide[e];
    return m;
}
void Simulation::trouerSacs(const Tir& t, size_t premiere) {
    for (size_t k = premiere; k < t.traversees.size(); ++k) {
        auto& q = t.traversees[k]; const int c = in_->corpsDe[q.grain]; if (c < 0) continue;
        const RMat44 inv = in_->bi().GetWorldTransform(in_->corps[c]).InversedRotationTranslation(); auto lieu = [&](V3 p) { return v(Vec3(inv * RVec3(v(p)))); };
        feu_->trouer(q.grain, lieu(q.p0), lieu(q.p1), q.rayon * (1 - exemplaires_[grains_[q.grain].exemplaire].actif->matieres[grains_[q.grain].matiere].referme));
    }
}
int Simulation::groupes() const { return int(in_->corps.size()); }
int Simulation::groupes(int ex) const { int n = 0; for (auto& m : in_->membres) n += grains_[m[0]].exemplaire == ex; return n; }

// MARK: tirer
static size_t rangImage(const auto&, double);
// Même pli à la tête du temps pour les balles et à l'image affichée pour la main.
void Simulation::palper(int ex, V3 o, V3 d, float L, std::vector<Coupe>& r, bool film,
                        const std::vector<Pose>* decalage, const std::vector<bool>* visible) const {
    if (film ? demembre(ex) : std::any_of(dechirures_.begin(), dechirures_.end(), [&](auto& d) { return d.exemplaire == ex; })) return;  // en morceaux, chacun se lit par sa coque
    const auto& x = exemplaires_[ex];
    const auto& a = *x.actif;
    const auto& bi = in_->monde.GetBodyInterfaceNoLock();
    const float e = x.echelle;
    const int g0 = x.premierGrain;
    auto& t = film ? in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].corpsDe : in_->corpsDe;
    if (t.size() < g0+a.morceaux.size()) return;
    Interne::Tenue ici, &T = !film && in_->fige ? in_->tenues[ex] : ici; auto &porte = T.porte; auto& os = T.os; auto& boite = T.boite;
    auto passe = [&] { return film || RayAABox(v(o), RayInvDirection(v(d)*L), boite.mMin, boite.mMax) <= 1; };
    if (T.vue && !passe()) return;
    if (!T.vue) {
    T.vue = true; porte.assign(a.morceaux.size(), -1);
    for (size_t i = 0; i < a.morceaux.size(); ++i) {
        int g = g0+int(i), c = t[g], lie = grains_[g].porteur;
        if (c >= 0 && ((lie >= 0 && c == t[lie]) || (a.nappe && a.nappe->genre[i]))) porte[i] = c;
        if (!grains_[g].segment()) continue;
        Pose p;
        if (c >= 0) {
            if (film) p = pose(g);
            else {
                auto k = in_->corps[c];
                auto q = bi.GetRotation(k);
                p = {v(Vec3(bi.GetPosition(k))), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}};
                boite.Encapsulate(in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(k)->GetWorldSpaceBounds());
            }
        }
        for (auto& f : p.p) f /= e;
        os.push_back(p);
    }
    if (!film) {  // loin de lui, on s'arrête là : ses doigts et sa toile coûtent cher, et une balle en vol passe ici à chaque pas
        if (!a.morceaux.empty() && a.morceaux[0].inertie[0] > 0) boite.ExpandBy(Vec3::sReplicate(.12f*e));
        if (V3 bas, haut; tissu_->boite(ex, bas, haut)) boite.Encapsulate(AABox(v(bas), v(haut)));
        if (!passe()) return;
    }
    }
    const bool memes = std::exchange(T.pliee, true);  // ses os n'ont pas bougé depuis la droite d'avant
    if (!memes) {
    meca_->mains.os(ex, a, film ? vue_ : tete_, os);
    if (a.nappe) tissu_->os(ex, film ? vue_ : tete_, [&](int g) {
        if (film) return present(g) ? pose(g) : Pose{};
        if (in_->corpsDe[g] < 0) return Pose{};
        const auto k = in_->corps[in_->corpsDe[g]]; const auto q = bi.GetRotation(k);
        return Pose{v(Vec3(bi.GetPosition(k))), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}};
    }, [&](int g) { const int b = grains_[g].porteur; return film ? this->porte(g) : b >= 0 && in_->corpsDe[g] >= 0 && in_->corpsDe[g] == in_->corpsDe[b]; }, os);
    }
    std::vector<Peau::Passage> l;
    if (in_->plis.size() <= size_t(ex)) in_->plis.resize(ex+1);
    a.peau->sonder(a, os, porte, v(v(o)/e), d, L/e, decalage, visible, l, in_->plis[ex], memes);
    for (auto& h : l) if (porte[h.morceau] >= 0)
        r.push_back({g0+h.morceau, porte[h.morceau], h.a*e, h.b*e, h.n, v(v(h.lieu)*e), h.sens});
    // Un bout tranché dans la toile se plie encore : les rayons lisent sa moitié du morceau.
    if (a.nappe) for (size_t g = g0+a.morceaux.size(); g < grains_.size(); ++g) {
        auto& G = grains_[g]; if (G.exemplaire != ex || G.parent < 0 || !a.nappe->genre[G.morceau] || g >= t.size() || t[g] < 0) continue;
        const int b = tissu_->bloc(int(g), film ? vue_ : tete_); if (b < 0) continue;
        auto siens = os; std::vector<int> porte(a.morceaux.size(), -1); porte[G.morceau] = t[g];
        for (size_t i = 0, k = 0; i < a.nappe->prises.size(); ++i) if (a.nappe->prises[i].morceau == G.morceau) siens[a.nappe->premier+i] = os[b+k++];
        l.clear(); a.peau->sonder(a, siens, porte, v(v(o)/e), d, L/e, decalage, visible, l, in_->plisDe[int(g)]);
        for (auto& h : l) if (tissu_->duCote(int(g), v(h.lieu)*e)) r.push_back({int(g), t[g], h.a*e, h.b*e, h.n, v(v(h.lieu)*e), h.sens});
    }
}
// Le temps d'une balle, ce que ses droites lisent ne se lit qu'une fois ; loin de tout ce qui bouge, elles ne lisent rien.
Simulation::Fige::Fige(const Simulation& x) : s(x) {
    auto& i = *s.in_; if (i.fige++) return;
    i.tenues.assign(s.exemplaires_.size(), {}); i.partout = AABox(); i.autour.clear();
    auto& verrou = i.monde.GetBodyLockInterfaceNoLock();
    i.rangees.assign(i.corps.size(), {}); i.fermes.clear();
    for (auto id : i.corps) { const Body* c = verrou.TryGetBody(id); i.fermes.push_back({c, c ? c->GetWorldSpaceBounds() : AABox()}); if (c) i.partout.Encapsulate(i.fermes.back().second); }
    float e = 1; for (size_t k = 0; k < s.exemplaires_.size(); ++k) { e = std::max(e, s.exemplaires_[k].echelle); if (V3 bas, haut; s.exemplaires_[k].actif->nappe && s.tissu_->boite(int(k), bas, haut)) i.autour.push_back(AABox(v(bas), v(haut))), i.partout.Encapsulate(i.autour.back()); }
    for (auto& f : i.fermes) if (f.first) i.autour.push_back(f.second);
    for (auto& b : i.autour) b.ExpandBy(Vec3::sReplicate(.65f * e));
    if (i.partout.IsValid()) i.partout.ExpandBy(Vec3::sReplicate(.65f * e));  // plus large que ce que le vent plie et que les doigts qui dépassent
}
// Rien de ce qui bouge n'est à moins de `large` de cette droite.
bool Simulation::degage(const std::array<double, 3>& a, const std::array<double, 3>& b, double large) const {
    auto court = [](const std::array<double, 3>& x) { return Vec3(float(x[0]), float(x[1]), float(x[2])); };
    const Vec3 o = court(a), d = court(b) - o, m = Vec3::sReplicate(float(large) + .002f); const RayInvDirection inv(d);
    if (!in_->fige) return false;
    if (RayAABox(o, inv, in_->partout.mMin - m, in_->partout.mMax + m) > 1) return true;
    return std::none_of(in_->autour.begin(), in_->autour.end(), [&](auto& q) { return RayAABox(o, inv, q.mMin - m, q.mMax + m) <= 1; });
}
Simulation::Fige::~Fige() { --s.in_->fige; }

// Tout ce que cette droite traverse, dans l'ordre. Le vol et la traversée sont dans Tirs.cpp.
std::vector<Simulation::Coupe> Simulation::coupes(const std::array<double, 3>& oo, const std::array<double, 3>& dd, double longueur, int sauf) const {
    std::vector<Coupe> r;
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
    auto court = [](const std::array<double, 3>& a) { return Vec3(float(a[0]), float(a[1]), float(a[2])); };
    const Vec3 o = court(oo), d = court(dd);
    const float L = float(longueur);
    const RayInvDirection inv0(d * L);
    if (in_->fige && RayAABox(o, inv0, in_->partout.mMin, in_->partout.mMax) > 1) return r;
    const AirGPU ici = in_->charpentes.empty() ? AirGPU{} : vent_.air(tempsAir(tete_)); const bool souffle = ici.ux != 0 || ici.uz != 0;
    std::vector<std::shared_ptr<const Plante>> plies; if (souffle) plies.assign(in_->charpentes.begin(), in_->charpentes.end());
    for (size_t i = 0; i < exemplaires_.size(); ++i)
        if (int(i) != sauf && exemplaires_[i].actif->peau) palper(int(i), v(o), v(d), L, r);
    std::vector<char> ouverts; if (!dechirures_.empty()) { ouverts.assign(exemplaires_.size(), 0); for (auto& x : dechirures_) ouverts[x.exemplaire] = 1; }
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        const bool ferme = in_->fige && c < in_->fermes.size();
        const Body* corps = ferme ? in_->fermes[c].first : verrou.TryGetBody(in_->corps[c]);
        if (!corps) continue;
        AABox boite = ferme ? in_->fermes[c].second : corps->GetWorldSpaceBounds();
        if (ferme) { AABox b = boite; b.ExpandBy(Vec3::sReplicate(souffle ? .6f : .001f)); if (RayAABox(o, inv0, b.mMin, b.mMax) > 1) continue; }
        if (sauf >= 0 && int(corps->GetUserData()) == sauf) continue;
        const bool plie = souffle && in_->ecoute.plante(*corps);
        boite.ExpandBy(Vec3::sReplicate(plie ? .6f : .001f));
        if (RayAABox(o, inv0, boite.mMin, boite.mMax) > 1) continue;
        RMat44 M = corps->GetWorldTransform(), inv = M.InversedRotationTranslation();
        const Vec3 lo0 = Vec3(inv * RVec3(o)), ld0 = inv.Multiply3x3(d);
        const RayInvDirection dedans(ld0 * L);
        auto cousu = [&](int i) {  // sa peau répond pour lui
            auto& g = grains_[i]; auto& a = *exemplaires_[g.exemplaire].actif;
            return a.peau && !(g.exemplaire < int(ouverts.size()) && ouverts[g.exemplaire]) && (g.parent < 0 ? (g.porteur >= 0 && in_->corpsDe[g.porteur] == int(c)) || (a.nappe && a.nappe->genre[g.morceau]) : a.nappe && a.nappe->genre[g.morceau] && tissu_->bloc(i, tete_) >= 0) && a.peau->souple(a.morceaux[g.morceau].maillage);
        };
        auto percer = [&](int i, const Shape* coque, Vec3 lo, Vec3 ld, Vec3 li, Vec3 si) {
            RayCastResult aller, retour;
            if (!coque->CastRay(RayCast{lo, ld}, SubShapeIDCreator(), aller) || !coque->CastRay(RayCast{lo + ld, -ld}, SubShapeIDCreator(), retour)) return;
            float a = aller.mFraction * L, b = (1 - retour.mFraction) * L;
            if (b <= a + 1e-5f) return;
            Vec3 n = M.Multiply3x3(coque->GetSurfaceNormal(aller.mSubShapeID2, lo + ld * aller.mFraction));
            r.push_back({i, int(c), a, b, v(n), v(li), v(si)});
        };
        if (ferme && !plie) {
            auto& F = in_->rangees[c];
            if (!F.vue) {
                F.vue = true; F.coques.reserve(in_->membres[c].size());
                for (int i : in_->membres[c]) if (!cousu(i)) { auto& bout = in_->bouts[i]; AABox b = bout.coque->GetLocalBounds(); b.ExpandBy(Vec3::sReplicate(.003f)); F.coques.push_back({i, bout.coque.GetPtr(), bout.centre, b}); }
                for (size_t k = 0; k < F.coques.size(); ++k) { if (k % 16 == 0) F.rangs.push_back(AABox()); AABox b = F.coques[k].autour; b.Translate(F.coques[k].centre); b.ExpandBy(Vec3::sReplicate(.001f)); F.rangs.back().Encapsulate(b); }
            }
            const Vec3 ld = ld0 * L;
            for (size_t k = 0; k < F.coques.size(); ++k) {
                if (k % 16 == 0 && F.coques.size() > 16 && RayAABox(lo0, dedans, F.rangs[k / 16].mMin, F.rangs[k / 16].mMax) > 1) { k += 15; continue; }
                auto& q = F.coques[k]; const Vec3 lo = lo0 - q.centre;
                if (RayAABox(lo, dedans, q.autour.mMin, q.autour.mMax) <= 1) percer(q.grain, q.coque, lo, ld, lo0, ld0);
            }
            continue;
        }
        for (int i : in_->membres[c]) {
            if (cousu(i)) continue;
            auto& bout = in_->bouts[i];
            Vec3 li = lo0, si = ld0;
            if (plie) if (auto* x = pli(plies, i, tempsAir(tete_))) { const Pose y = inverse(*x); const Quat q(y.q[0], y.q[1], y.q[2], y.q[3]); li = q * lo0 + v(y.p); si = q * ld0; }  // là où le vent l'a poussé, comme on le voit
            Vec3 lo = li - bout.centre, ld = si * L;
            // why: une balle dans un camion interrogeait six fois ses deux mille coques ; leur boîte, plus large que la tolérance d'une coque, en écarte presque toutes
            AABox autour = bout.coque->GetLocalBounds(); autour.ExpandBy(Vec3::sReplicate(.003f));
            if (RayAABox(lo, plie ? RayInvDirection(ld) : dedans, autour.mMin, autour.mMax) > 1) continue;
            percer(i, bout.coque.GetPtr(), lo, ld, li, si);
        }
    }
    std::sort(r.begin(), r.end(), [](auto& x, auto& y) { return x.a != y.a ? x.a < y.a : x.grain < y.grain; });
    return r;
}

// L'énergie laissée le long du trajet pousse la matière vers l'extérieur ; les liens trop faibles cèdent.
void Simulation::frapper(Tir& t) {
    auto debut = std::chrono::steady_clock::now();
    if (!in_->menes.empty()) { std::vector<Atteinte> l; for (auto& x : t.traversees) l.push_back({x.grain, 0, x.energie, x.elan, x.p0, Atteinte::Balle}); atteindreMenes(l); }
    if (!in_->blocs.empty()) { std::vector<int> l; for (auto& x : t.traversees) l.push_back(x.grain); reprendreBlocs(l); }
    std::vector<int> brises = dechirer(t);
    if (!amorces_.empty()) reveiller(t);
    for (auto& x : t.traversees) if (int g = briser(x.grain, x.p0, x.p1, PART_CINETIQUE * x.energie); g >= 0) brises.push_back(x.grain = g);
    const auto& fs = grains_;
    const size_t n = fs.size();
    std::vector<Vec3> dv(n, Vec3::sZero()), balle(n, Vec3::sZero()), pos(n);
    bruitsDeBalle(t);
    const auto entiere = t.traversees;  // ce qui part en déformation ne casse plus rien, mais un boulon ou un organe reçoit tout
    for (auto& x : t.traversees) if (in_->corpsDe[x.grain] >= 0) abimer(x);
    auto vivant = [&](const Traversee& x) { return in_->corpsDe[x.grain] >= 0; };  // il a pu être effacé pendant le vol
    for (size_t i = 0; i < n; ++i) if (in_->corpsDe[i] >= 0) pos[i] = in_->position(int(i));
    for (auto& x : t.traversees) {
        if (!vivant(x)) continue;
        const Vec3 o = v(x.p0), dl = v(x.p1) - o, d = dl.NormalizedOr(v(x.elan).NormalizedOr(Vec3(0, 0, 1)));
        const float l = dl.Length();
        const float cavite = exemplaires_[fs[x.grain].exemplaire].type->cavite;
        std::vector<float> w(n, 0);
        float somme = 0;
        for (size_t i = 0; i < n; ++i) {
            if (in_->corpsDe[i] < 0 || in_->corpsDe[i] != in_->corpsDe[x.grain]) continue;
            float s = std::clamp((pos[i] - o).Dot(d), 0.f, l), r = (pos[i] - (o + d * s)).Length() / cavite;
            w[i] = fs[i].masse / (1 + r * r * r);
            somme += w[i];
        }
        if (somme <= 0) continue;
        for (size_t i = 0; i < n; ++i) {
            if (w[i] <= 0) continue;
            float part = w[i] / somme;
            float s = std::clamp((pos[i] - o).Dot(d), 0.f, l);
            Vec3 r = pos[i] - (o + d * s);
            r = r.LengthSq() > 1e-10f ? r.Normalized() : d.GetNormalizedPerpendicular();
            // why: les énergies s'ajoutent, pas les vitesses ; les directions se composent
            dv[i] += (r + d * .25f).Normalized() * std::sqrt(2 * PART_CINETIQUE * x.energie * part / fs[i].masse);
            balle[i] += v(x.elan) * (part / fs[i].masse);
        }
    }
    Elans e{pos, dv, dv};
    sansRecul(e.elan, e.pos, in_->corpsDe, fs, in_->corps.size());
    for (size_t i = 0; i < n; ++i) e.choc[i] += balle[i];
    for (auto& x : entiere) if (vivant(x)) {
        RMat44 M = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[x.grain]]), inv = M.InversedRotationTranslation();
        const Vec3 o = v(x.p0), l = v(x.p1) - o;
        meca_->percer(x.grain, x.energie, Vec3(inv * RVec3(o)), Vec3(inv * RVec3(o + l)), x.vApres > 0, trous_.empty() ? .004f : trous_.back().rayon, tete_);
        // Un boulon ou une soudure sur le chemin de la balle est coupé.
        for (auto& a : liens_) if (a.energie > 0 && !a.rompu && (a.a == x.grain || a.b == x.grain)) {
            Vec3 c = Vec3(M * RVec3(v(a.centre))) - o;
            if ((c - l * std::clamp(c.Dot(l) / std::max(l.LengthSq(), 1e-12f), 0.f, 1.f)).Length() < BOULON) a.energie = std::max(1e-6f, a.energie - x.energie);
        }
    }
    const auto avant = in_->corpsDe;
    t.liensRompus += rompre(e, brises);
    fermer(e, avant, t);
    for (size_t i = 0; i < n; ++i) e.elan[i] += balle[i];
    pousser(e);
    bool mange = false;
    for (auto& x : entiere) if (vivant(x)) if (const Matiere& m = exemplaires_[grains_[x.grain].exemplaire].actif->matieres[grains_[x.grain].matiere]; m.flexion > 0 && m.feuille <= 0) {
        const RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[x.grain]]).InversedRotationTranslation();
        rongerBalle(x.grain, v(Vec3(inv * RVec3(v(x.p0)))), v(Vec3(inv * RVec3(v(x.p1)))), 2 * ARRACHE_BALLE * x.rayon, x.energie); mange = true;
    }
    if (mange) separer(false);
    for (auto& x : entiere) if (grains_[x.grain].molle) tissu_->frapper(x.grain, x.p0, x.elan);
    t.groupes = groupes();
    t.calculMs += ms(debut);
}

// MARK: casser
void Simulation::pousser(const Elans& e) {
    auto& bi = in_->bi();
    for (size_t i = 0; i < e.elan.size(); ++i)
        if (in_->corpsDe[i] >= 0 && e.elan[i].LengthSq() > 0) bi.AddImpulse(in_->corps[in_->corpsDe[i]], e.elan[i] * grains_[i].masse, RVec3(e.pos[i]));
}

float Simulation::tenue(const LienVif& l, float creux) const {
    if (creux > 0) {  // tirée à fond pendant que le sol s'enfonce ; à l'étirement, une matière tient le tiers de ce qui la perce
        auto pression = [&](const Grain& g) { return exemplaires_[g.exemplaire].actif->matieres[g.matiere].resistance; };
        return tenue(l) + std::min(pression(grains_[l.a]), pression(grains_[l.b])) / 3 * l.aire * creux;
    }
    if (l.energie > 0) return l.energie;
    auto &A = grains_[l.a], &B = grains_[l.b];
    auto &a = *exemplaires_[A.exemplaire].actif, &b = *exemplaires_[B.exemplaire].actif;
    return std::min(::sm::tenir(a.matieres[A.matiere], a.pieces[A.piece].fil, l.normale), ::sm::tenir(b.matieres[B.matiere], b.pieces[B.piece].fil, l.normale)) * l.aire;
}
// Casse ce qui doit casser ; rend le nombre de liens rompus.
int Simulation::rompre(const Elans& e, const std::vector<int>& brises) {
    effeuiller(e);
    int rompus = 0;
    std::vector<char> touche(in_->corps.size(), 0);
    for (int g : brises) touche[in_->corpsDe[g]] = 2;
    std::vector<float> recu(e.choc.size());
    for (size_t i = 0; i < recu.size(); ++i) recu[i] = .5f * grains_[i].masse * e.choc[i].LengthSq();
    meca_->encaisser(e.choc, recu);
    // Un assemblage : ses attaches retiennent de proche en proche.
    std::vector<char> tenu(in_->corps.size(), 0);
    std::vector<float> inv(grains_.size());
    for (size_t i = 0; i < inv.size(); ++i) inv[i] = 1 / grains_[i].masse;
    // why: une onde pousse cent débris à chaque morceau de pas ; chacun relisait toutes les attaches du camion pour y trouver les siennes. Un corps ne touche qu'aux élans de ses morceaux : ils partagent la même copie.
    Elans u; std::vector<std::vector<LienVif*>> siens;
    for (size_t i = 0; i < e.choc.size(); ++i) if (int c = in_->corpsDe[i]; c >= 0 && !tenu[c] && e.choc[i].LengthSq() > 0 && in_->ecoute.assemble[grains_[i].exemplaire]) {
        tenu[c] = 1;
        if (siens.empty()) { u.choc = e.choc; siens.resize(in_->corps.size()); for (auto& l : liens_) if (const int a = in_->corpsDe[l.a]; !l.rompu && a >= 0 && a == in_->corpsDe[l.b]) siens[a].push_back(&l); }
        if (int k = retenir(siens[c], u, inv, recu)) { rompus += k; touche[c] = 1; }
    }
    // Énergie de séparation de chaque paire comparée à ce que la matière supporte.
    for (auto& l : liens_) {
        if (l.rompu || in_->corpsDe[l.a] < 0 || in_->corpsDe[l.b] < 0 || tenu[in_->corpsDe[l.a]]) continue;
        float dv2 = (e.choc[l.a] - e.choc[l.b]).LengthSq();
        const bool broye = !e.broye.empty() && e.broye[l.a] && e.broye[l.b];
        if (dv2 <= 0 && !broye) continue;
        auto &A = grains_[l.a], &B = grains_[l.b];
        const float recue = .5f * A.masse * B.masse / (A.masse + B.masse) * dv2;
        if (broye || recue > tenue(l) * in_->solide(l.a, l.b)) { l.rompu = true; ++rompus; cedes_.push_back(int(&l - liens_.data())); touche[in_->corpsDe[l.a]] = 1; if (l.energie <= 0 && A.piece == B.piece && exemplaires_[A.exemplaire].actif->matieres[A.matiere].fil > 0) fentes_.push_back({int(&l - liens_.data()), recue}); }
    }
    rompus += fendre(touche);
    rompus += eclater(touche);
    if (rompus || !brises.empty()) regrouper(touche); else meca_->articuler();
    bruitDeCasse(std::exchange(cedes_, {}));
    return rompus;
}

// Un corps par groupe qui tient encore. `touche` par corps : 1 à vérifier, 2 à refaire.
void Simulation::regrouper(std::vector<char>& touche) {
    if (!in_->blocs.empty()) { std::vector<int> l; for (size_t c = 0; c < touche.size(); ++c) if (touche[c]) l.push_back(in_->membres[c][0]); reprendreBlocs(l); }
    auto& bi = in_->bi();
    const size_t n = grains_.size();
    std::vector<int> pere(n);
    std::iota(pere.begin(), pere.end(), 0);
    auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
    for (auto& l : liens_)
        if (!l.rompu && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.a] == in_->corpsDe[l.b] && touche[in_->corpsDe[l.a]]) pere[racine(l.a)] = racine(l.b);
    // Un pneu écrasé garde son air quand ce qui le porte se casse : sa tache passe au morceau qui le tient.
    struct Passe { int pneu, autre; BodyID id; Ref<Gomme> c; float creux; RVec3 p[2]; }; std::vector<Passe> passent;
    for (auto& t : in_->taches) {
        const int r = in_->rang(t.roue), a = in_->rang(t.autre); if ((r < 0 || !touche[r]) && (a < 0 || !touche[a])) continue;
        passent.push_back({t.pneu, a < 0 ? -1 : in_->grain(a, t.s), t.autre, t.c, t.creux, {t.c->point(0), t.c->point(1)}});
    }
    std::vector<BodyID> neufs;
    std::vector<std::vector<int>> membres(in_->corps.size()), gardes;
    for (size_t i = 0; i < n; ++i) if (in_->corpsDe[i] >= 0) membres[in_->corpsDe[i]].push_back(int(i));
    auto garder = [&](BodyID id, std::vector<int> m) { for (int i : m) in_->corpsDe[i] = int(neufs.size()); neufs.push_back(id); gardes.push_back(std::move(m)); };
    std::vector<int> de(n, -1);
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        BodyID ancien = in_->corps[c];
        if (touche[c]) desamarrer(ancien);
        if (!touche[c]) { garder(ancien, std::move(in_->membres[c])); continue; }
        std::vector<std::vector<int>> groupes;
        for (int i : membres[c]) {
            int r = racine(i);
            if (de[r] < 0) { de[r] = int(groupes.size()); groupes.emplace_back(); }
            groupes[de[r]].push_back(i);
        }
        if (groupes.size() == 1 && touche[c] < 2) { garder(ancien, std::move(in_->membres[c])); continue; }
        RVec3 p = bi.GetPosition(ancien); Quat q = bi.GetRotation(ancien);
        Vec3 l, w; bi.GetLinearAndAngularVelocity(ancien, l, w);
        RVec3 com = bi.GetCenterOfMassPosition(ancien);
        int ex = int(bi.GetUserData(ancien)); const ObjectLayer couche = bi.GetObjectLayer(ancien);  // un morceau encore dans ses frères y naît sans les heurter
        meca_->detacher(ancien); in_->lacher(ancien);
        bi.RemoveBody(ancien); bi.DestroyBody(ancien);
        for (auto& g : groupes) {
            BodyID id = creer(bi, grains_, in_->bouts, g, ex, p, q, true, couche);
            bi.SetLinearAndAngularVelocity(id, l + w.Cross(Vec3(bi.GetCenterOfMassPosition(id) - com)), w);
            garder(id, std::move(g));
        }
    }
    in_->corps = std::move(neufs); in_->membres = std::move(gardes);
    for (auto& t : passent) {
        if (std::any_of(in_->taches.begin(), in_->taches.end(), [&](auto& x) { return x.c == t.c; })) continue;  // ses deux corps sont restés
        const auto& q = pneus_[t.pneu]; const auto& X = exemplaires_[q.exemplaire]; const auto& ms = X.actif->pieces[q.piece].morceaux;
        const int r = ms.empty() ? -1 : in_->corpsDe[X.premierGrain + ms[0]], a = t.autre < 0 ? -1 : in_->corpsDe[t.autre];
        if (r < 0 || r == a || std::any_of(ms.begin(), ms.end(), [&](int k) { return in_->corpsDe[X.premierGrain + k] != r; })) continue;  // ouvert, il ne tient plus d'air
        auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); const BodyID roue = in_->corps[r], autre = a < 0 ? t.id : in_->corps[a];
        in_->taches.push_back({t.pneu, roue, autre, SubShapeID(), t.c->passer(*verrou.TryGetBody(roue), *verrou.TryGetBody(autre), t.p), t.creux}); in_->monde.AddConstraint(in_->taches.back().c);
    }
    if (tenu_.grain >= 0 && in_->corpsDe[tenu_.grain] < 0) tenu_.grain = -1;
    amarrer();
    meca_->articuler();
    solide_->relester();
    epoque();
}

// L'énergie d'un choc, répandue autour du point touché comme celle d'une balle autour de son trajet.
Simulation::Elans Simulation::onde(int corps, V3 point, float energie) const {
    const size_t n = grains_.size();
    Elans e{std::vector<Vec3>(n), std::vector<Vec3>(n, Vec3::sZero()), {}};
    float cavite = exemplaires_[grains_[in_->membres[corps][0]].exemplaire].type->cavite, somme = 0;
    std::vector<float> w(n, 0);
    for (int i : in_->membres[corps]) {
        e.pos[i] = in_->position(i);
        float r = (e.pos[i] - v(point)).Length() / cavite;
        w[i] = 1 / (1 + r * r * r); somme += w[i] * grains_[i].masse;
    }
    for (int i : in_->membres[corps]) e.choc[i] = (e.pos[i] - v(point)).NormalizedOr(Vec3::sAxisY()) * std::sqrt(2 * PART_CHOC * energie * w[i] / somme);
    // Ce qui ne fend pas écrase : de proche en proche depuis le point touché, chaque grain prend sa résistance fois le volume qu'il perd, et ne tient plus à ses voisins écrasés.
    // why: sans cela une pomme à 27 m/s, qui a de quoi s'écraser à moitié, ne perdait que des miettes à l'endroit du choc
    std::vector<int> pres(in_->membres[corps]); std::vector<float> loin(n, 0); for (int i : pres) loin[i] = (e.pos[i] - v(point)).LengthSq();
    std::stable_sort(pres.begin(), pres.end(), [&](int a, int b) { return loin[a] < loin[b]; });
    e.broye.assign(n, 0); float reste = (1 - PART_CHOC) * energie, tendre = 1e30f;
    for (int i : pres) {
        const float r = exemplaires_[grains_[i].exemplaire].actif->matieres[grains_[i].matiere].resistance, cout = ECRASE * r * grains_[i].volume;
        if (cout > reste) { if (r > tendre) continue; break; }  // un pépin plus dur que la chair reste entier au milieu d'elle
        reste -= cout; tendre = std::min(tendre, r); e.broye[i] = 1;
    }
    // why: une fois fendue, la matière a dépensé le gros du choc ; les éclats s'écartent, ils ne rebondissent pas plus haut que la chute
    e.elan = e.choc;
    for (auto& x : e.elan) x *= ELAN_ECLATS;
    sansRecul(e.elan, e.pos, in_->corpsDe, grains_, in_->corps.size());
    return e;
}

// Les grains de ce corps que l'autre (le sol si négatif) touche, ou atteint à moins de cette distance.
std::vector<int> Simulation::front(int c, int autre, float distance) const {
    if (autre < 0) {  // le sol
        std::vector<int> l; for (int g : in_->membres[c]) { V3 bas, haut; bornes(g, bas, haut); if (bas[1] < distance && !feuillage(g)) l.push_back(g); }
        return l;
    }
    auto& bi = in_->bi(); const BodyID a = in_->corps[c], b = in_->corps[autre];
    CollideShapeSettings r; r.mMaxSeparationDistance = distance;
    AllHitCollisionCollector<CollideShapeCollector> k;
    const RMat44 ma = bi.GetCenterOfMassTransform(a), mb = bi.GetCenterOfMassTransform(b);
    CollisionDispatch::sCollideShapeVsShape(bi.GetShape(a), bi.GetShape(b), Vec3::sReplicate(1), Vec3::sReplicate(1), ma.ToMat44(), mb.ToMat44(), {}, {}, r, k);
    std::vector<int> l; for (auto& h : k.mHits) l.push_back(in_->grain(c, h.mSubShapeID1));
    std::sort(l.begin(), l.end()); l.erase(std::unique(l.begin(), l.end()), l.end());
    return l;
}

// Un choc casse comme un coup : l'élan de l'objet entier s'écrase sur le point touché. Entre deux objets, le plus tendre encaisse le plus.
void Simulation::chocs() {
    auto l = std::move(in_->ecoute.chocs);
    in_->ecoute.chocs.clear();
    if (l.empty()) return;
    std::stable_sort(l.begin(), l.end(), [](auto& x, auto& y) { return x.vitesse > y.vitesse; });
    // Tout se lit avant de casser : la casse refait les corps.
    struct Coup { BodyID corps; V3 point; float energie; V3 sens; int grain; float masse; BodyID autre; };
    std::vector<Coup> coups;
    std::set<std::pair<BodyID, BodyID>> faits;
    auto avant = std::move(in_->ecoute.avant);
    in_->ecoute.avant.clear();
    // La vitesse que toutes les faces touchées par la paire arrêtent ensemble ; avec une seule face, celle du choc.
    // why: une pastèque calée entre deux briques à 8 m/s ne touchait chacune que de biais, à 2,5 m/s : neuf dixièmes de son énergie n'abîmaient rien
    std::map<std::pair<BodyID, BodyID>, std::vector<const Choc*>> faces;
    for (auto& y : l) if (!y.pousse && !y.air) faces[{y.a, y.b}].push_back(&y);
    auto approche = [&](const Choc& x) {
        auto k = faces.find({x.a, x.b}); if (k == faces.end() || k->second.size() < 2) return x.vitesse;
        std::vector<float> f(k->second.size(), 0); Vec3 reste = x.vite, pris = Vec3::sZero();
        for (int tour = 0; tour < 16; ++tour) for (size_t i = 0; i < f.size(); ++i) { const Vec3 n = k->second[i]->normale; const float g = std::max(0.f, f[i] + reste.Dot(n)); reste -= n * (g - f[i]); pris += n * (g - f[i]); f[i] = g; }
        return std::clamp(pris.Length(), x.vitesse, std::max(x.vitesse, x.vite.Length()));
    };
    auto reduite = [&](const Choc& x) { const int a = in_->rang(x.a), b = x.b.IsInvalid() ? -1 : in_->rang(x.b); const float m = a < 0 ? 0 : masseCorps(a); return b < 0 ? m : m * masseCorps(b) / (m + masseCorps(b)); };
    std::map<BodyID, float> tout;  // par corps, ce que ses chocs peuvent lui prendre, un par paire
    { std::set<std::pair<BodyID, BodyID>> vus; for (auto& y : l) if (!y.pousse && !y.air && vus.insert({y.a, y.b}).second) { const float u = approche(y), w = reduite(y) * u * u; for (auto id : {y.a, y.b}) tout[id] += w; } }
    auto perdue = [&](BodyID c, const Choc& x) {  // sa part dans ce choc-là, s'il en a eu plusieurs à la fois
        BodyLockRead k(in_->monde.GetBodyLockInterfaceNoLock(), c);
        if (!k.Succeeded()) return 0.f;
        const float u = approche(x), t = tout.at(c);
        return t > 0 ? (avant.at(c).energie - mouvement(k.GetBody())) * reduite(x) * u * u / t : 0.f;
    };
    auto resistance = [&](int c, SubShapeID s) { auto& g = grains_[in_->grain(c, s)]; return exemplaires_[g.exemplaire].actif->matieres[g.matiere].resistance; };
    for (auto& x : l) {
        if (x.pousse || !faits.insert({x.a, x.b}).second) continue;
        int a = in_->rang(x.a), b = x.b.IsInvalid() ? -1 : in_->rang(x.b);
        if (a < 0 || (b < 0 && !x.b.IsInvalid())) continue;
        // Un seul bilan : l'énergie de mouvement disparue dans le choc est celle qui abîme. Le frottement en chauffe une part, d'où la borne.
        float m = masseCorps(a), e = x.air ? 0 : perdue(x.a, x);
        if (b >= 0) { float mb = masseCorps(b); m = m * mb / (m + mb); if (!x.air) e += perdue(x.b, x); }
        const float u = x.air ? x.vitesse : approche(x); e = std::clamp(e, 0.f, .5f * m * u * u);
        if (x.air) e = .5f * m * x.vitesse * x.vitesse;  // un pneu met plusieurs pas à donner son choc : ce qu'il va prendre se lit au premier
        if (b < 0) { coups.push_back({x.a, v(x.point), e, v(x.normale), in_->grain(a, x.sa), masseCorps(a), x.b}); bilan_ = {avant.at(x.a).energie, avant.at(x.a).energie - e, e}; continue; }
        float ra = resistance(a, x.sa), rb = resistance(b, x.sb);
        coups.push_back({x.a, v(x.point), e * rb / (ra + rb), v(x.normale), in_->grain(a, x.sa), masseCorps(a), x.b}); coups.push_back({x.b, v(x.point), e * ra / (ra + rb), v(-x.normale), in_->grain(b, x.sb), masseCorps(b), x.a});
    }
    // Seul compte ce qu'une liaison tient encore, et que ce choc a fait changer de vitesse : un boulon qui retombe sur une épave ne la relance pas.
    // why: sans les poussées du pas d'avant, un tas de débris tremble ; au milieu de quatre cents qui se cognent, il n'en repartait jamais et rien ne s'endormait.
    for (auto& x : l) if (!x.air && x.vitesse > CHOC_FRERES) for (bool b : {false, true}) {
        const BodyID id = b ? x.b : x.a, autre = b ? x.a : x.b; const int c = id.IsInvalid() ? -1 : in_->rang(id), d = autre.IsInvalid() ? -1 : in_->rang(autre);
        if (c < 0 || !meca_->articule(id)) continue;
        const float m = masseCorps(c), part = d < 0 ? 1 : masseCorps(d) / (m + masseCorps(d));
        if (x.vitesse * part > SECOUE) in_->heurte = tete_;
    }
    // Les grains touchés, tant que les corps sont les mêmes ; l est trié, le premier choc de chacun est le plus fort.
    struct Butee { std::vector<int> grains, autres, freres; float supporte = CHOC_MINI; bool sol = false; };  // autres : les objets qui l'ont touché ; freres : les corps du même objet
    std::map<BodyID, Butee> butees; std::set<std::pair<int, int>> fronts;
    for (auto& x : l) if (!x.air) for (int cote : {0, 1}) {
        BodyID id = cote ? x.b : x.a; int c = id.IsInvalid() ? -1 : in_->rang(id);
        if (c < 0) continue;
        const BodyID autre = cote ? x.a : x.b; const int o = autre.IsInvalid() ? -1 : in_->rang(autre); const bool pieces = in_->ecoute.assemble[grains_[in_->membres[c][0]].exemplaire];
        if (!pieces && in_->membres[c].size() < 2) continue;
        float supporte = CHOC_MINI;
        if (!pieces) if (BodyLockRead k(in_->monde.GetBodyLockInterfaceNoLock(), id); k.Succeeded()) supporte = Ecoute::supporte(k.GetBody(), cote ? x.sb : x.sa);
        const int touche = in_->grain(c, cote ? x.sb : x.sa);
        // why: Jolt résume un choc à plat en un seul contact ; sans tout le front, une voiture épluchait le mur brique par brique et poussait le reste d'un bloc
        std::vector<int> devant, appuis;  // les endroits du choc, à plus d'un empan l'un de l'autre
        if (!pieces && fronts.insert({c, o}).second) for (int g : devant = front(c, o, x.vitesse * float(dtAvant_)))
            if (std::none_of(appuis.begin(), appuis.end(), [&](int h) { return (in_->position(g) - in_->position(h)).LengthSq() < ECART_APPUIS * ECART_APPUIS; })) appuis.push_back(g);
        if (!pieces && supporte >= CHOC_MINI) continue;  // assez petit ou tenace pour ralentir tout entier : l'onde du choc suffit
        auto& y = butees[id]; y.supporte = std::min(y.supporte, supporte);
        if (o >= 0) { const int e = grains_[in_->membres[o][0]].exemplaire; if (e != grains_[in_->membres[c][0]].exemplaire) y.autres.push_back(e); else if (!pieces) y.freres.push_back(o); }
        y.sol |= autre.IsInvalid() && pieces;
        y.grains.push_back(touche); y.grains.insert(y.grains.end(), devant.begin(), devant.end());
        // why: un mur qui tombe à plat porte partout ; tout l'écrasement mis en un seul point n'en détachait qu'une brique
        if (appuis.size() < 2) continue;
        for (size_t k = 0, n = coups.size(); k < n; ++k) if (coups[k].corps == id && coups[k].autre == autre) {
            Coup un = coups[k]; un.energie /= appuis.size();
            for (size_t j = 0; j < appuis.size(); ++j) { un.grain = appuis[j]; un.point = v(in_->position(appuis[j])); if (j) coups.push_back(un); else coups[k] = un; }
            break;
        }
    }
    // why: Jolt a arrêté les deux objets comme s'ils étaient d'un bloc ; ce que les morceaux restés en arrière n'ont pas pris revient à celui qui frappe
    // et à tout ce qui poussait derrière lui, en ramenant chacun vers sa vitesse d'avant, jamais au-delà.
    // why: la voiture qui pousse le mur à travers une brique coincée n'est pas celle qui le touche ; l'élan rendu à la brique seule se perdait
    for (auto& [id, y] : butees) for (int o : y.freres) for (size_t k = 0; k < in_->corps.size(); ++k) if (!in_->membres[k].empty()) {
        const int e = grains_[in_->membres[k][0]].exemplaire;
        if (e != grains_[in_->membres[o][0]].exemplaire && std::find(y.autres.begin(), y.autres.end(), e) == y.autres.end() && in_->monde.WereBodiesInContact(in_->corps[k], in_->corps[o])) y.autres.push_back(e);
    }
    const auto corpsAvant = in_->corpsDe;
    std::map<BodyID, float> revenu;  // la part de son mouvement perdu que chacun a retrouvée : elle n'abîme plus rien
    auto rendre = [&](V3 elan, const Butee& y) {
        const Vec3 q = v(elan); const float n = q.Length();
        if (n < 1e-6f) return;
        auto& bi = in_->bi();
        struct Perte { BodyID id; Vec3 v, w, dv, dw; }; std::vector<Perte> l;
        // why: une part de ce qu'il a perdu est allée au sol, à travers l'objet cru d'un bloc ; elle revient dans la même proportion que le reste
        float tout = n;
        for (size_t c = 0; c < in_->corps.size(); ++c) {
            if (in_->membres[c].empty()) continue;
            const int g = in_->membres[c][0], k = corpsAvant[g];
            if (k < 0 || size_t(k) >= in_->elans.size()) continue;
            auto& e = in_->elans[k]; const BodyID id = in_->corps[c];
            const Vec3 u = bi.GetLinearVelocity(id), w = bi.GetAngularVelocity(id), d = e.v + e.w.Cross(Vec3(bi.GetCenterOfMassPosition(id) - e.centre)) - u;
            const float p = masseCorps(int(c)) * d.Dot(q) / n;
            auto dans = [](const std::vector<int>& l, int x) { return std::find(l.begin(), l.end(), x) != l.end(); };
            if (!dans(y.autres, grains_[g].exemplaire) && !dans(y.freres, k)) tout += std::max(0.f, -p);  // ce que l'objet touché a gardé
            else if (p > 0) l.push_back({id, u, w, d, e.w - w});
        }
        const float part = n / tout;
        for (auto& x : l) { bi.SetLinearAndAngularVelocity(x.id, x.v + x.dv * part, x.w + x.dw * part); revenu[x.id] = 1 - (1 - revenu[x.id]) * (1 - part); }
    };
    for (auto& [id, y] : butees) if (int c = in_->rang(id); c >= 0) {
        // why: des briques coincées entre la voiture et le mur le poussaient par petits coups, chacun trop faible pour rompre un joint : il partait entier
        Vec3 calme = avant.at(id).v;
        if (y.supporte < CHOC_MINI && (!y.autres.empty() || !y.freres.empty())) {
            auto& p = in_->pousses; p.resize(grains_.size());
            const auto& ici = in_->membres[c];
            if (tete_ - p[ici[0]].depuis > DUREE_CHOC) for (int g : ici) p[g] = {tete_, calme};
            calme = p[ici[0]].v;
        }
        if (V3 q; plier(c, y.grains, v(avant.at(id).v), v(avant.at(id).w), avant.at(id).energie, y.supporte, q)) { rendre(q, y); std::erase_if(coups, [&](auto& x) { return x.corps == id; }); continue; }
        float creux = 0;
        if (y.sol && y.autres.empty()) if (auto k = std::find_if(coups.begin(), coups.end(), [&](auto& x) { return x.corps == id && x.autre.IsInvalid(); }); k != coups.end()) creux = creuser(c, k->energie, y.grains);
        const V3 q = arreterNet(c, y.grains, v(avant.at(id).v), v(avant.at(id).w), y.supporte, v(calme), creux);
        rendre(q, y);
    }
    // why: une aile légère touchée en même temps que la caisse fendait la pastèque la première ; le gros du choc ne tombait plus que sur un éclat
    std::stable_sort(coups.begin(), coups.end(), [](auto& x, auto& y) { return x.energie > y.energie; });
    for (auto& x : coups) {
        int c = in_->rang(x.corps);
        if (c < 0) {  // fendu à l'instant : le morceau touché encaisse la part de l'écrasement qui revient à sa masse
            c = in_->corpsDe[x.grain];
            if (c < 0 || in_->ecoute.assemble[grains_[x.grain].exemplaire]) continue;
            x.corps = in_->corps[c]; x.energie *= masseCorps(c) / x.masse;
        }
        if (auto k = revenu.find(x.corps); k != revenu.end()) x.energie *= 1 - k->second;
        float reste = ceder(c, x.point, x.sens, x.energie, .015f);
        c = in_->corpsDe[x.grain];  // why: une chair meurtrie refait sa coque, donc son corps ; cherchée par l'ancien, la pomme perdait tout le reste du choc
        if (c < 0 || in_->membres[c].size() < 2 || in_->ecoute.assemble[grains_[in_->membres[c][0]].exemplaire]) continue;
        Elans e = onde(c, x.point, reste);
        size_t avant = in_->corps.size();
        rompre(e);
        if (in_->corps.size() > avant) pousser(e);
    }
}

// Les pièces d'un assemblage ont chacune leur vitesse (`choc`) ; chaque attache les ramène ensemble jusqu'à ce qu'elle ait absorbé tout ce qu'elle peut.
// `inv` : 1 / masse, 0 pour ce qui ne bouge plus ; `recu` : ce que chaque pièce a encaissé, J.
int Simulation::retenir(int c, Elans& vitesses, const std::vector<float>& inv, std::vector<float>& recu, int tours, float creux, const std::vector<const LienVif*>& seuls) {
    std::vector<LienVif*> siens; for (auto& x : liens_) if (!x.rompu && in_->corpsDe[x.a] == c && in_->corpsDe[x.b] == c) siens.push_back(&x);
    return retenir(siens, vitesses, inv, recu, tours, creux, seuls);
}
int Simulation::retenir(const std::vector<LienVif*>& siens, Elans& vitesses, const std::vector<float>& inv, std::vector<float>& recu, int tours, float creux, const std::vector<const LienVif*>& seuls) {
    auto& u = vitesses.choc;
    // why: chacune prenait à son tour tout l'écart entre ses deux pièces ; un verre collé sur tout son tour lâchait point par point sous un choc que l'ensemble tenait six fois
    struct Attache { LienVif* l; float tient, reste; float* ensemble; };  // ensemble : ce que tiennent ses voisines entières et elle, entre les deux mêmes pièces
    std::vector<Attache> at; std::map<std::pair<int, int>, float> ensembles;
    at.reserve(siens.size()); for (auto* x : siens) {
        const int p = grains_[x->a].piece, q = grains_[x->b].piece; const float t = tenue(*x, creux) * in_->solide(x->a, x->b);  // ce que le feu a mangé retient d'autant moins
        float& e = ensembles[p == q ? std::pair(-1 - x->a, -1 - x->b) : std::pair(std::min(p, q), std::max(p, q))]; e += t; at.push_back({x, t, seuls.empty() || std::find(seuls.begin(), seuls.end(), x) != seuls.end() ? t : FLT_MAX, &e});
    }
    int rompus = 0;
    for (int k = 0; k < tours; ++k) {
        float reste = 0;
        for (auto& x : at) {
            if (x.l->rompu) continue;
            int a = x.l->a, b = x.l->b;
            float s = inv[a] + inv[b];
            if (s <= 0) continue;
            Vec3 d = u[a] - u[b];
            const float tout = .5f * d.LengthSq() / s; float part = creux > 0 && *x.ensemble > x.tient ? x.tient / *x.ensemble : 1, e = tout * part * (2 - part);
            if (e > x.reste) { part = 1 - std::sqrt(1 - x.reste / tout); e = x.reste; x.l->rompu = true; *x.ensemble -= x.tient; ++rompus; cedes_.push_back(int(x.l - liens_.data())); }
            x.reste -= e; recu[a] += e / 2; recu[b] += e / 2;
            u[a] -= d * (part * inv[a] / s); u[b] += d * (part * inv[b] / s);
            reste = std::max(reste, d.LengthSq());
        }
        if (reste < .01f) break;
    }
    return rompus;
}

// Freinées sur une distance, les attaches portent toutes à la fois : chacune tient si l'élan qui passe par elle, rendu pendant ce freinage, reste sous ce qu'elle tient. Rend celles qui lâchent.
// `u` : ce que chaque pièce a encore de vitesse à perdre, `inv` nul pour celles que le sol retient. `vite` : la plus grande de ces vitesses.
// why: compté en énergie, le jeu de va-et-vient du calcul usait les petites attaches ; un verre de lunette lâchait sous deux millièmes de ce qu'il tient
std::vector<const Simulation::LienVif*> Simulation::cedent(int c, const Elans& e, const std::vector<float>& inv, float vite, float creux) const {
    auto u = e.choc;
    struct Attache { const LienVif* l; float part; Vec3 passe; }; std::vector<Attache> at; std::vector<int> degre(grains_.size(), 0);
    for (auto& x : liens_) if (!x.rompu && in_->corpsDe[x.a] == c && in_->corpsDe[x.b] == c && inv[x.a] + inv[x.b] > 0) { at.push_back({&x, 0, Vec3::sZero()}); ++degre[x.a]; ++degre[x.b]; }
    for (auto& x : at) x.part = 1.f / std::max(1, std::min(degre[x.l->a], degre[x.l->b]));
    for (int k = 0; k < 600; ++k) {
        float reste = 0;
        for (auto& x : at) {
            const int a = x.l->a, b = x.l->b; const Vec3 d = u[a] - u[b], p = d * (x.part / (inv[a] + inv[b]));
            u[a] -= p * inv[a]; u[b] += p * inv[b]; x.passe += p; reste = std::max(reste, d.LengthSq());
        }
        if (reste < 1e-4f * vite * vite) break;
    }
    float pied = FLT_MAX; for (int g : in_->membres[c]) if (!feuillage(g)) { V3 b, h; bornes(g, b, h); pied = std::min(pied, b[1]); }
    // why: compté comme posé sur un sol sans fin, un patin de sept grammes arrêtait à lui seul un fusil de six kilos ; le sol cède sous lui avant
    auto pousse = [&](int g) { V3 b, h; bornes(g, b, h); return in_->sol.limite * in_->bouts[g].volume * std::clamp((pied + creux - b[1]) / std::max(h[1] - b[1], 1e-4f), 0.f, 1.f); };
    std::vector<const LienVif*> l;
    for (auto& x : at) if (const float n = x.passe.Length(); n > 0) {
        // why: le patin sous un pied de bipied est serré entre le pied et le sol ; compté comme s'il était arraché, il partait à chaque chute
        const float serre = std::max(0.f, x.passe.Dot((in_->position(x.l->b) - in_->position(x.l->a)).NormalizedOr(Vec3::sZero())) / n), sain = in_->solide(x.l->a, x.l->b), seul = tenue(*x.l) * sain;  // sain : ce que le feu a laissé
        const float tient = seul + (tenue(*x.l, creux) * sain - seul) * (1 + 2 * serre);  // pressée, elle porte tout ce qui la percerait
        float porte = .5f * n * vite; for (int g : {x.l->a, x.l->b}) if (inv[g] == 0) porte = std::min(porte, pousse(g));
        if (porte > tient) l.push_back(x.l);
    }
    return l;
}

// Un sol qui s'enfonce arrête l'objet sur une distance, et prend sa part de l'énergie : creuser coûte la pression qu'il porte fois le volume enfoncé.
// Rend de combien il s'est enfoncé, m ; `touches` reçoit tout ce que le sol atteint pendant ce temps-là.
// why: une arme lâchée debout dans l'herbe s'arrêtait comme sur une enclume, et le pied de son bipied devait à lui seul retenir six kilos
float Simulation::creuser(int c, float energie, std::vector<int>& touches) const {
    const float porte = in_->sol.limite;
    if (porte <= 0 || energie <= 0) return 0;
    struct Bas { int g; float bas, haut, volume; }; std::vector<Bas> l; float pied = FLT_MAX, creux = 0;
    for (int g : in_->membres[c]) if (!feuillage(g)) { V3 b, h; bornes(g, b, h); l.push_back({g, b[1], std::max(h[1], b[1] + 1e-4f), in_->bouts[g].volume}); pied = std::min(pied, b[1]); }
    float haut = 1;  // m
    for (int k = 0; k < 20; ++k) {
        const float d = .5f * (creux + haut); float volume = 0;
        for (auto& x : l) volume += x.volume * std::clamp((pied + d - x.bas) / (x.haut - x.bas), 0.f, 1.f);
        (porte * volume < energie ? creux : haut) = d;
    }
    for (auto& x : l) if (x.bas < pied + creux) touches.push_back(x.g);
    return creux;
}

// Un assemblage arrêté net : la pièce touchée s'arrête, les autres continuent sur leur lancée, et chaque attache retient ce qui est derrière elle
// jusqu'à ce qu'elle ait absorbé tout ce qu'elle peut. Ce qui a lâché garde son élan et arrive à son tour.
V3 Simulation::arreterNet(int c, const std::vector<int>& touches, V3 v0, V3 w0, float supporte, V3 calme, float creux) {
    auto& bi = in_->bi();
    const BodyID id = in_->corps[c];
    const auto membres = in_->membres[c];
    const RVec3 com = bi.GetCenterOfMassPosition(id);
    const Vec3 l1 = bi.GetLinearVelocity(id), w1 = bi.GetAngularVelocity(id);
    const size_t n = grains_.size();
    std::vector<Vec3> u(n, Vec3::sZero()), u0;
    std::vector<float> inv(n, 0), recu(n, 0);
    float pire = 0; Vec3 donne = Vec3::sZero();  // l'élan reçu dans le choc
    for (int i : membres) {
        Vec3 r = Vec3(RVec3(in_->position(i)) - com);
        u[i] = v(calme) + v(w0).Cross(r); inv[i] = 1 / grains_[i].masse;
        pire = std::max(pire, (u[i] - l1 - w1.Cross(r)).Length()); donne += (l1 + w1.Cross(r) - u[i]) * grains_[i].masse;
    }
    if (pire < supporte) return {};
    u0 = u;
    const bool pieces = in_->ecoute.assemble[grains_[membres[0]].exemplaire];
    for (int i : touches) if (in_->corpsDe[i] == c && (pieces || inv[i] > 0)) { u[i] = l1 + w1.Cross(Vec3(RVec3(in_->position(i)) - com)); recu[i] += .5f * grains_[i].masse * (u[i] - u0[i]).LengthSq(); inv[i] = 0; }
    // why: le bout d'habit qui touche le sol s'arrêtait, et sa couture devait retenir toute la jambe : une chute ouvrait le pantalon et brisait la ceinture.
    // La chair n'est pas pendue à ses habits, elle appuie dessus : le membre s'arrête avec ce qui touche, l'habit pressé contre lui aussi ; ce qui est sur ses côtés tire sur ses attaches du seul poids qu'il a.
    const auto g = std::find_if(membres.begin(), membres.end(), [&](int i) { return grains_[i].segment(); }); const bool vetu = g != membres.end();
    // why: tombé de haut, il perdait la moitié avant de sa ceinture et sa veste, pendues à une seule couture. Ce qui fait le tour du membre ne peut pas en glisser : la chair le retient partout à la fois, et une couture n'a plus que ce qui y est accroché.
    const Vec3 axe = bi.GetRotation(id).RotateAxisY();
    auto cote = [&](int i) { const Vec3 r = in_->position(i) - in_->position(*g); return (r - axe * r.Dot(axe)).NormalizedOr(Vec3::sZero()); };
    auto ceint = [&](int i) { return grains_[i].piece != grains_[*g].piece && std::any_of(membres.begin(), membres.end(), [&](int j) { return grains_[j].piece == grains_[i].piece && cote(i).Dot(cote(j)) < -.7f; }); };
    if (vetu) for (int i : membres) if (inv[i] > 0) {
            const Vec3 r = Vec3(RVec3(in_->position(i)) - com), fin = l1 + w1.Cross(r), perdu = u[i] - fin;
            if (i == *g || ceint(i)) { u[i] = fin; inv[i] = 0; continue; }
            u[i] = fin + perdu * (1 - std::fabs((in_->position(i) - in_->position(*g)).NormalizedOr(Vec3::sZero()).Dot(perdu.NormalizedOr(Vec3::sZero()))));
        }
    // why: tourner ensemble n'étire aucun joint ; sans ce retrait, ils usaient la rotation de l'objet au lieu de retenir ses morceaux.
    const Vec3 pivote = vetu ? w1 : v(w0);  // un membre vêtu s'arrête d'un bloc : c'est son allure d'après qui n'étire rien
    auto tourne = [&](float sens) { for (int i : membres) u[i] += pivote.Cross(Vec3(RVec3(in_->position(i)) - com)) * sens; };
    tourne(-1);
    Elans vitesses{{}, std::move(u), {}};
    std::vector<const LienVif*> faibles; if (creux > 0 && pieces) faibles = cedent(c, vitesses, inv, pire, creux);
    const bool tout = creux > 0 && pieces && faibles.empty();
    // why: arrêté avant que le choc ait traversé tout l'objet, le calcul ne rompait rien et le mur entier partait à la vitesse de la voiture sans que ses joints l'aient payé
    int rompus = tout ? 0 : retenir(c, vitesses, inv, recu, pieces ? 60 : 600, creux, faibles);
    u = std::move(vitesses.choc);
    if (const Vec3 deja = v(v0) - v(calme); deja.LengthSq() > 0) {  // l'allure prise depuis le début du choc reste acquise
        const Vec3 sens = deja.Normalized(); const float d = deja.Length();
        for (int i : membres) if (inv[i] > 0) u[i] += sens * std::max(0.f, d - std::max(0.f, (u[i] - v(calme)).Dot(sens)));
    }
    if (!pieces) {
        // why: des morceaux voisins lancés à la même vitesse, rien ne les séparait : une voiture à 50 km/h poussait devant elle un pan de mur entier.
        // Ce que chacun encaisse ouvre ses joints, qu'il soit touché ou lancé par ses voisins (Grady : plus le choc est vif, plus les éclats sont petits).
        std::vector<int> joints(n, 0); std::vector<float> saut(n, 0);
        auto joint = [&](const LienVif& l) { return !l.rompu && in_->corpsDe[l.a] == c && in_->corpsDe[l.b] == c; };
        for (int i : membres) saut[i] = .5f * grains_[i].masse * (u[i] + pivote.Cross(Vec3(RVec3(in_->position(i)) - com)) - u0[i]).LengthSq();
        for (auto& l : liens_) if (in_->corpsDe[l.a] == c && in_->corpsDe[l.b] == c) { ++joints[l.a]; ++joints[l.b]; }
        for (auto& l : liens_) if (joint(l) && PART_CHOC * (saut[l.a] / joints[l.a] + saut[l.b] / joints[l.b]) > tenue(l) * in_->solide(l.a, l.b)) { l.rompu = true; ++rompus; cedes_.push_back(int(&l - liens_.data())); }
    }
    tourne(1);
    std::vector<Vec3> perdu(n, Vec3::sZero());
    for (int i : membres) perdu[i] = tout ? u0[i] - l1 - w1.Cross(Vec3(RVec3(in_->position(i)) - com)) : u0[i] - u[i];
    if (creux > 0) for (int i : membres) { perdu[i] *= std::sqrt(ALLONGE / (ALLONGE + creux)); recu[i] *= ALLONGE / (ALLONGE + creux); }
    meca_->encaisser(perdu, recu);
    if (!rompus) { meca_->articuler(); return {}; }
    std::vector<char> refaire(in_->corps.size(), 0);
    refaire[c] = 1;
    regrouper(refaire);
    bruitDeCasse(std::exchange(cedes_, {}));
    std::vector<char> vu(in_->corps.size(), 0); std::vector<BodyID> butes; Vec3 rendu = Vec3::sZero(); float lourd = 0;
    if (in_->rang(id) >= 0) return {};  // il tient encore par ailleurs
    for (int i : membres) if (int k = in_->corpsDe[i]; k >= 0 && !vu[k]) {
        vu[k] = 1;
        Vec3 q = Vec3::sZero(); float m = 0; bool bute = false;
        for (int j : in_->membres[k]) { q += u[j] * grains_[j].masse; m += grains_[j].masse; bute |= inv[j] == 0; }
        if (!bute) {
            // why: sa rotation aussi est celle qu'il avait, plus ce que ses attaches lui ont donné ; celle de l'objet arrêté d'un bloc serait de l'énergie venue de nulle part
            const RVec3 centre = bi.GetCenterOfMassPosition(in_->corps[k]); Vec3 tour = Vec3::sZero(), w = bi.GetAngularVelocity(in_->corps[k]);
            for (int j : in_->membres[k]) { Vec3 b = Vec3(RVec3(in_->position(j)) - centre); tour += b.Cross(u[j] - q / m - v(w0).Cross(b)) * grains_[j].masse; }
            rendu += bi.GetLinearVelocity(in_->corps[k]) * m - q;
            w = v(w0) + bi.GetInverseInertia(in_->corps[k]).Multiply3x3(tour);
            bi.SetLinearAndAngularVelocity(in_->corps[k], q / m, w);
        }
        else { butes.push_back(in_->corps[k]); lourd += m; }
    }
    // why: touché loin de son centre, un objet tourne ; seul, le morceau touché emporterait alors plus que ce qui lui a été donné
    const Vec3 sens = donne.NormalizedOr(Vec3::sZero()); const float trop = -rendu.Dot(sens);
    if (trop > 0 && !pieces) for (auto b : butes) {
        const Vec3 x = bi.GetLinearVelocity(b);  // au plus jusqu'à la vitesse qu'il avait
        const float gagne = std::clamp((x - v(v0) - v(w0).Cross(Vec3(bi.GetCenterOfMassPosition(b) - com))).Dot(sens), 0.f, trop / lourd);
        bi.SetLinearVelocity(b, x - sens * gagne); rendu += sens * gagne * masseCorps(in_->rang(b));
    }
    return v(rendu);
}

// Les deux coques qu'un plan taille dans un grain, une par côté. Rien n'est changé : tous les côtés de tous les grains se taillent à la fois.
// `plans` : la scie emporte de la matière, chaque côté a alors sa propre face.
// Un bout de chair se contente des points les plus avancés dans quelques directions : une coque de deux cents points coûtait dix fois sa coupe.
static void alleger(std::vector<Vec3>& l) {
    constexpr int N = 26; if (l.size() <= size_t(N)) return;
    std::vector<char> pris(l.size(), 0); for (int i = 0; i < N; ++i) { const float y = 1 - (2 * i + 1.f) / N, a = i * 2.39996f, q = std::sqrt(1 - y * y); const Vec3 u(q * std::cos(a), y, q * std::sin(a)); size_t m = 0; float loin = -1e9f; for (size_t j = 0; j < l.size(); ++j) if (const float t = l[j].Dot(u); t > loin) loin = t, m = j; pris[m] = 1; }
    size_t w = 0; for (size_t j = 0; j < l.size(); ++j) if (pris[j]) l[w++] = l[j]; l.resize(w);
}
// Un côté d'une coque, lu sur ses arêtes : le même volume que toutes les paires de `partager`, sans les compter.
static void trancher(const ConvexHullShape& c, Vec3Arg centre, Vec3Arg n, float d, int cote, std::vector<Vec3>& l) {
    std::vector<Vec3> p; std::vector<float> s; for (uint i = 0; i < c.GetNumPoints(); ++i) { p.push_back(centre + c.GetCenterOfMass() + c.GetPoint(i)); s.push_back(p.back().Dot(n) - d); if ((s.back() < 0) == (cote == 1)) l.push_back(p.back()); }
    uint f[256]; for (uint i = 0; i < c.GetNumFaces(); ++i) for (uint k = 0, m = c.GetFaceVertices(i, 256, f); k < m; ++k) { const uint a = f[k], b = f[(k + 1) % m]; if (a < b && (s[a] < 0) != (s[b] < 0)) l.push_back(p[a] + (p[b] - p[a]) * (s[a] / (s[a] - s[b]))); }
    alleger(l);
}
struct Simulation::Moities { Type::Bout h[2]; float vol[2]; bool vraie[2] = {false, false}; std::optional<sm::Coupe> plans[2]; };
void Simulation::tailler(int g, V3 nn, float d, int k, Moities& m) const {
    auto& b = in_->bouts[g]; auto& h = m.h[k];
    std::vector<Vec3> cotes[2], repos;
    // Le plan coupe la matière au repos ; ce qui a cédé cède pareil dans chaque moitié.
    const bool cede = !b.repos.empty();
    if (m.plans[k]) { nn = m.plans[k]->n; d = m.plans[k]->d; }
    const bool chair = gore > 0 && !cede && exemplaires_[grains_[g].exemplaire].actif->peau; const ConvexHullShape* coque = chair ? Coque::de(b.coque) : nullptr;
    if (coque) trancher(*coque, b.centre, v(nn), d, k, cotes[k]);
    else if (chair) { auto p = b.points; alleger(p); partager(p, v(nn), d, cotes); }  // une main, faite de plusieurs coques
    else partager(cede ? b.repos : b.points, v(nn), d, cotes);
    auto& l = cotes[k];
    // why: `partager` ajoute un point par paire que le plan sépare ; sans revenir à la coque au repos, chaque coupe en portait jusqu'à un quart du carré, et une pomme refendue sous un poids figeait tout
    if (cede) {
        if (!former(l, 1, 0, h)) return;
        const auto formes = marques(grains_[g].exemplaire, grains_[g].piece);
        repos = l = h.points; for (auto& q : l) q = v(::sm::deplacer(formes, v(q)).p);
    }
    if (!former(l, 1, 0, h)) return;
    m.vol[k] = h.volume; h.repos = std::move(repos); m.vraie[k] = true;
}

// Tranche un grain selon un plan de son repère au repos. Les deux moitiés prennent sa place ; rend la première, ou -1 si trop mince.
int Simulation::scinder(int g, V3 nn, float d, Moities* pretes, bool chair) {
    if ((grains_[g].segment() && !chair) || grains_.size() >= MORCEAUX_MAX) return -1;
    if (!in_->bouts[g].repos.empty()) vue_ = tete_;
    Moities ici; if (!pretes) { pretes = &ici; chacune<1, 2>(2, [&](size_t k) { tailler(g, nn, d, int(k), ici); }); }
    if (!pretes->vraie[0] || !pretes->vraie[1]) return -1;
    const Vec3 n = v(nn); auto& h = pretes->h; auto& vol = pretes->vol;
    const Grain pere = grains_[g];
    const uint64 matiere = in_->bouts[g].coque->GetUserData();
    int premier = int(grains_.size());
    for (int k = 0; k < 2; ++k) {
        float f = vol[k] / (vol[0] + vol[1]);
        Grain x = pere;
        x.parent = g; x.coupe = pretes->plans[k].value_or(sm::Coupe{nn, d, k ? -1 : 1}); x.masse = pere.masse * f; x.volume = pere.volume * f; x.centre = v(h[k].centre);
        h[k].masse = x.masse; h[k].volume = x.volume;
        static_cast<Coque*>(h[k].coque.GetPtr())->SetDensity(x.masse / vol[k]);
        h[k].coque->SetUserData(matiere);
        grains_.push_back(x); in_->bouts.push_back(h[k]); in_->corpsDe.push_back(in_->corpsDe[g]);
        std::vector<V3> points; for (auto& q : h[k].points) points.push_back(v(q));
        feu_->matiere(int(grains_.size()) - 1, x, *reinterpret_cast<const Matiere*>(matiere), points.size() > 3 ? &points : nullptr);
    }
    in_->corpsDe[g] = -1;
    meca_->suivre(g, premier, n, d);
    if (tenu_.grain == g) tenu_.grain = v(tenu_.local).Dot(n) > d ? premier : premier + 1;
    // Chaque lien suit la moitié qui le porte ; à cheval sur le plan, il se partage.
    size_t nl = liens_.size();
    for (size_t k = 0; k < nl; ++k) {
        LienVif l = liens_[k];
        if (l.rompu || (l.a != g && l.b != g)) continue;
        liens_[k].rompu = true;
        float r = std::sqrt(l.aire / JPH_PI), t = std::clamp((v(l.centre).Dot(n) - d) / r, -1.f, 1.f), f = .5f + .5f * t;
        for (int c = 0; c < 2; ++c) {
            float aire = l.aire * (c ? 1 - f : f);
            if (aire < l.aire * .02f) continue;
            LienVif x = l;
            (x.a == g ? x.a : x.b) = premier + c; x.aire = aire; x.energie = l.energie * (c ? 1 - f : f);
            liens_.push_back(x);
        }
    }
    return premier;
}

// Un bout déjà détaché, d'une matière cassante, éclate autour de la balle au lieu de s'envoler entier. Rend l'éclat que la balle traverse, ou -1.
int Simulation::briser(int g, V3 p0, V3 p1, float energie) {
    if (grains_[g].segment()) return -1;
    if (in_->corpsDe[g] < 0 || in_->membres[in_->corpsDe[g]].size() > 1) return -1;
    const Matiere& m = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere];
    if (std::cbrt(grains_[g].volume) * m.resistance * m.resistance < CASSANT * m.rigidite * m.rupture) return -1;
    RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]).InversedRotationTranslation();
    const Vec3 o = Vec3(inv * RVec3(v(p0))), d = inv.Multiply3x3(v(p1) - v(p0)).NormalizedOr(Vec3::sAxisZ());
    std::vector<int> l{g};
    while (l.size() < ECLATS_MAX && grains_.size() < GRAINS_MAX) {
        auto gros = std::max_element(l.begin(), l.end(), [&](int a, int b) { return grains_[a].volume < grains_[b].volume; });
        const int k = *gros;
        if (grains_[k].volume < 8 * GRAIN_MINI) break;
        // En travers de sa longueur, un peu de biais ; la première fente passe par le trou.
        AABox b;
        for (auto& p : in_->bouts[k].points) b.Encapsulate(p);
        Vec3 t = b.GetSize(), n = Vec3::sZero(), c = in_->bouts[k].centre;
        if (l.size() == 1) { t *= Vec3::sReplicate(1) - d.Abs(); c = o + d * (c - o).Dot(d); }
        n.SetComponent(t.GetHighestComponentIndex(), 1);
        float a = float((k * 137) % 360) * JPH_PI / 180, cout = m.rupture * grains_[k].volume / t.ReduceMax();
        n = (n + .3f * Vec3(std::cos(a), std::sin(a), std::cos(2 * a))).Normalized();
        if (cout > energie) break;
        int h = scinder(k, v(n), n.Dot(c));
        if (h < 0) break;
        energie -= cout; *gros = h; l.push_back(h + 1);
    }
    if (l.size() < 2) return -1;
    auto& ms = in_->membres[in_->corpsDe[l[0]]];
    ms = l;
    return *std::min_element(l.begin(), l.end(), [&](int a, int b) { auto loin = [&](int i) { return (in_->bouts[i].centre - o).Cross(d).LengthSq(); }; return loin(a) < loin(b); });
}

// MARK: gestes
void Simulation::attraper(int m, V3 p) {
    commencer();
    if (in_->corpsDe[m] < 0) return;
    reprendre(m);
    RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[m]]).InversedRotationTranslation();
    tenu_ = {m, v(Vec3(inv * RVec3(v(p)))), p, p, {}, {}};
}

// La vitesse de la main sur ses derniers 60 ms : un seul relevé de souris tremble trop.
V3 Simulation::vitesseMain() const {
    auto& l = tenu_.passe;
    if (l.size() < 2 || l.back().first - l.front().first < 1e-6) return {};
    return v((v(l.back().second) - v(l.front().second)) / float(l.back().first - l.front().first));
}

void Simulation::lacher() {
    if (moitie_.dt > 0) suite();
    if (tenu_.grain < 0) return;
    auto& bi = in_->monde.GetBodyInterfaceNoLock();
    int c = in_->corpsDe[tenu_.grain];
    float masse = masseCorps(c);
    // Le dernier geste du bras : l'objet prend la vitesse de la main, dans la limite de ce qu'un bras peut donner.
    Vec3 dv = v(vitesseMain()) - bi.GetLinearVelocity(in_->corps[c]);
    float l = dv.Length(), plafond = BRAS * .05f / masse;
    if (l > plafond) dv *= plafond / l;
    if (tenu_.mene) dv = Vec3::sZero();  // menée sur sa voie, elle a déjà l'allure de la main
    if (tenu_.guide > 0) dv *= 1 - tenu_.guide;  // rangé ou presque, il tombe : la main ne le lance pas
    bi.AddLinearVelocity(in_->corps[c], dv);
    tenu_.grain = -1;
}

double Simulation::muscles() const { return meca_->travail; }
double Simulation::energie() const {
    // why: une position a un demi-pas d'avance sur sa vitesse ; sans ce retour, tout ce qui remonte paraît gagner.
    double e = 0; in_->reserves(*meca_, dtAvant_, [&](int, int, double u) { e += u; });
    for (auto id : in_->corps) e += in_->porte(*in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id), dtAvant_);
    for (size_t x = 0; x < in_->liquide.size(); ++x) if (in_->liquide[x] > 0) e += feu_->ballottement(int(x));  // un liquide pèse là où il est, et sa vague a son propre élan
    return e;
}

// Un choc ne rend jamais plus qu'il n'a reçu. why: une planche qui frappe une écharde par ses deux bouts demande à chacun son rebond, et l'écharde partait avec plus d'énergie que les deux n'en avaient.
// why: un objet articulé frappe comme un seul : le choc d'un bout passe par ses liaisons, et chacune, trop peu convergée, pouvait en rendre plus que reçu.
// La poussée du choc est réduite pour tous ceux qui se touchent ou se tiennent, dans la même proportion : leur élan, lui, ne change pas.
void Simulation::borner(float dt) {
    auto& vifs = in_->vifs; vifs = std::move(in_->ecoute.vifs); in_->ecoute.vifs.clear();
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); const int n = int(in_->corps.size());
    // why: des lames serrées par un ressort ne bougeaient pas encore ; il a cassé, et le contact les a lancées à deux mètres par seconde sans passer pour un choc. Qui était lent et repart plus vite, avec plus d'énergie, s'est heurté.
    // Seulement s'il repart : deux bardeaux coincés que Jolt écarte sans vitesse passaient pour heurtés à chaque pas, remis en place à chaque pas, et ne dormaient plus.
    if (auto& l = in_->ecoute.lents; !l.empty()) {
        const auto lance = [&](int i) {
            const auto* c = verrou.TryGetBody(in_->corps[i]); if (!c || !c->IsDynamic() || !c->IsActive()) return false;
            const float masse = 1 / c->GetMotionProperties()->GetInverseMass(), v2 = c->GetLinearVelocity().LengthSq();
            const auto du = in_->dettes.find(in_->corps[i]);  // déjà ôté de `avait`
            // why: jugée pas par pas, une hausse trop petite ou sans vitesse ne comptait jamais ; un fusil posé sur son levier se relevait ainsi de deux millimètres en quinze pas
            // Et le seuil suit le poids : deux millijoules, rien pour un mur, soulevaient d'un millimètre et demi une demi-pomme qui se berce.
            const double pris = in_->porte(*c, dt) - in_->avait[i] - (du == in_->dettes.end() ? 0 : du->second), seuil = std::min(CHOC_LOURD, .002f * masse) + .002f * masse; double& m = in_->montee[in_->corps[i]]; m = std::max(0., m + pris);
            if (m <= (v2 < CHOC_VIF * CHOC_VIF && .5f * masse * v2 < CHOC_LOURD ? 2 * seuil : seuil)) return false;
            m -= std::max(0., pris); return true;  // celle-ci va être reprise
        };
        std::vector<BodyID> lances; for (int i = 0; i < n; ++i) if (lance(i)) lances.push_back(in_->corps[i]);
        std::sort(lances.begin(), lances.end()); const auto lancee = [&](BodyID id) { return std::binary_search(lances.begin(), lances.end(), id); };
        if (!lances.empty()) for (auto& x : l) if (lancee(x.first) || lancee(x.second)) vifs.push_back(x);
        std::erase_if(in_->montee, [&](auto& x) { return !in_->bi().IsActive(x.first); });
        l.clear();
    }
    std::vector<int> chef(n); std::vector<char> choque(n, 0); bool un = !vifs.empty();
    for (int i = 0; i < n; ++i) if ((chef[i] = meca_->groupe(i)) != i && in_->bi().IsActive(in_->corps[i])) choque[chef[i]] = 1, un = true;  // et sans choc : des liaisons ne donnent rien
    const std::vector<int> bloc = meca_->epave ? chef : std::vector<int>{};
    for (auto [a, b] : in_->tendus) if (in_->bi().IsActive(in_->corps[a]) || in_->bi().IsActive(in_->corps[b])) choque[chef[a]] = 1, un = true;
    if (!un) return;
    std::sort(vifs.begin(), vifs.end());
    auto tete = [&](int i) { while (chef[i] != i) i = chef[i] = chef[chef[i]]; return i; };
    for (auto [a, b] : in_->tendus) if (const int x = tete(a), y = tete(b); x != y) { chef[y] = x; choque[x] |= choque[y]; }
    // why: une arme articulée, comptée sans les bras qui la lèvent, n'avait droit à rien de plus : ses pièces déclenchées, elle restait figée en l'air. Ce que donnent les muscles vaut pour ce qu'ils portent.
    meca_->portes([&](int qui, int quoi) { const int x = tete(qui), y = tete(quoi); if (x != y && choque[y]) chef[y] = x, choque[x] = 1; });
    for (auto& [a, b] : vifs) if (const int x = in_->rang(a), y = in_->rang(b); x >= 0 && y >= 0) { const int k = tete(y); chef[k] = tete(x); choque[chef[k]] |= choque[k]; }
    for (auto& [a, b] : vifs) if (const int x = in_->rang(a); x >= 0) choque[tete(x)] = 1;
    std::vector<std::vector<int>> groupes(n); for (int i = 0; i < n; ++i) if (choque[tete(i)]) groupes[tete(i)].push_back(i);
    // why: un véhicule en marche échappait à ce compte, et repartait d'un mur avec plus qu'il n'y avait mis. Son moteur ne donne que ce qu'il donne : cela, et rien d'autre, s'ajoute à ce qui est permis.
    std::vector<double> donne(n, 0); meca_->donne(dt, [&](int i, double J) { donne[i] += J; });
    // why: un arbre sans racines se soulève d'un rien sur le bord de sa coupe avant de partir ; ce rien lui était repris à chaque pas, et un bouleau déraciné restait debout. Tant que `chanceler` le pousse il ne compte pas ; une fois parti, il compte comme les autres.
    std::vector<char> penche(n, 0); for (auto& x : in_->chancelants) if (const int i = in_->rang(x.id); i >= 0 && !x.couple.IsNearZero()) penche[i] = 1;
    for (auto& l : groupes) {
        if (l.empty() || std::any_of(l.begin(), l.end(), [&](int i) { const Body& c = *verrou.TryGetBody(in_->corps[i]); return penche[i] || in_->ecoute.plante(c) || in_->ecoute.emporte(c); })) continue;  // des racines, un véhicule d'un bloc donnent le leur
        double recu = 0; for (int i : l) recu += donne[i]; std::vector<Interne::Parti> p;
        for (int i : l) if (Body* c = verrou.TryGetBody(in_->corps[i]); c && c->IsDynamic()) { recu += in_->avait[i]; p.push_back({i, c, in_->partis[i].first, in_->partis[i].second}); }
        if (p.empty()) continue;
        // Qui tient sur ses jambes paie de ses muscles ce que ses articulations demandent pour se remettre en place.
        // why: trois dixièmes de joule au départ d'un geste passaient pour volés ; son élan ôté et son pas défait, ils revenaient au pas suivant, et il poussait des talons une demi-seconde sans avancer
        if (const float m = meca_->debout(l); m > 0) { const double aide = std::clamp(in_->energie(*meca_, p, dt) - recu, 0., double(PUISSANCE * m * dt)); recu += aide; meca_->travail += aide; }
        // Un mort à peine rendu au monde se dégage de sa pose sans le devoir. why: à l'arrêt, une chute ne rend rien de ce qu'on doit ; pour quelques dixièmes de joule dus à ses membres croisés, tout son élan lui était repris à chaque pas, et il restait debout, en joue, figé
        if (!in_->rendus.empty()) for (int i : l) if (auto x = in_->rendus.find(int(grains_[in_->membres[i][0]].exemplaire)); x != in_->rendus.end() && x->second > 0) { const double aide = std::clamp(in_->energie(*meca_, p, dt) - recu, 0., std::min(.5, x->second)); x->second -= aide; recu += aide; meca_->travail += aide; break; }
        std::vector<std::pair<Vec3, Vec3>> allaient; if (!bloc.empty()) for (auto& x : p) allaient.push_back({x.c->GetLinearVelocity(), x.c->GetAngularVelocity()});
        double reste = in_->ramener(*meca_, p, recu, dt), jeu = in_->jeu(p, dt);
        // why: sans ressort, un éclat pris sous un autre doit pouvoir se dégager : on lui laisse de quoi se soulever d'un cinquième de millimètre, pas davantage. Les lames d'une suspension cassée, coincées ensemble, en devaient vingt-deux joules que rien ne reprenait.
        double leve = jeu; if (std::none_of(l.begin(), l.end(), [&](int i) { return in_->ressort[i]; })) { leve = 0; for (auto& x : p) leve += .002 / x.c->GetMotionProperties()->GetInverseMass(); }
        // why: les deux cents pièces d'une épave de camion, qui tremblent sur leurs liaisons, dépassent sans fin de deux joules ce qui leur est permis. Tout ce qui les touchait était remis en place avec elles à chaque pas : le rideau de la bâche restait pendu à deux mètres du sol, et s'y endormait.
        // L'assemblage paie donc seul, tant qu'il le peut ; ce qui n'y tient pas garde sa chute.
        if (reste > leve && !bloc.empty()) {
            std::map<int, int> tailles; for (auto& x : p) ++tailles[bloc[x.i]];
            const auto grand = std::max_element(tailles.begin(), tailles.end(), [](auto& a, auto& b) { return a.second < b.second; });
            if (grand->second > 1 && size_t(grand->second) < p.size()) {
                std::vector<Interne::Parti> e; for (size_t k = 0; k < p.size(); ++k) { auto& x = p[k]; if (x.c->IsActive()) x.c->SetLinearVelocity(allaient[k].first), x.c->SetAngularVelocity(allaient[k].second); if (bloc[x.i] == grand->first) e.push_back({x.i, x.c, in_->partis[x.i].first, in_->partis[x.i].second}); }
                const double permis = recu - (in_->energie(*meca_, p, dt) - in_->energie(*meca_, e, dt));
                if (in_->ramener(*meca_, e, permis, dt) > in_->jeu(e, dt)) in_->defaire(*meca_, e, permis, dt);
                for (auto& x : p) x.v = in_->partis[x.i].first, x.w = in_->partis[x.i].second;  // `ramener` les a changés
                leve = std::max(leve, jeu = std::max(jeu, in_->jeu(p, dt))); reste = in_->ramener(*meca_, p, recu, dt);
            }
        }
        if (reste > leve) reste = in_->defaire(*meca_, p, recu, dt);
        if (reste > jeu) reste = jeu + in_->degonfler(p, reste - jeu, dt);
        if (!in_->dettes.empty()) for (int i : l) in_->dettes.erase(in_->corps[i]);
        if (reste > 0) in_->dettes[in_->corps[l[0]]] = reste;
    }
}

// why: chaque règle de casse rend à qui a frappé, ou aux morceaux, l'élan que Jolt leur a ôté, sans savoir ce que les autres ont déjà gardé ; additionnées, elles en rendaient trop.
// Tous ceux qui se touchent ont ensemble, après, au plus ce qu'ils avaient avant : sinon chacun se rapproche, dans la même proportion, de ce que le choc seul en avait fait.
void Simulation::solder(double dt) {
    if (in_->ecoute.chocs.empty() || in_->elans.size() != in_->corps.size()) { chocs(); return; }
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); const int n = int(in_->corps.size());
    std::vector<int> chef(n); for (int i = 0; i < n; ++i) chef[i] = meca_->groupe(i);
    auto tete = [&](int i) { while (chef[i] != i) i = chef[i] = chef[chef[i]]; return i; };
    for (auto [a, b] : in_->tendus) chef[tete(b)] = tete(a);
    auto unir = [&](const auto& l) { for (auto& x : l) if (const int a = in_->rang(x.a), b = in_->rang(x.b); a >= 0 && b >= 0) chef[tete(std::max(a, b))] = tete(std::min(a, b)); };
    unir(in_->ecoute.chocs); unir(in_->ecoute.appuis);
    for (auto& [x, y] : in_->vifs) if (const int a = in_->rang(x), b = in_->rang(y); a >= 0 && b >= 0) chef[tete(b)] = tete(a);
    std::vector<Interne::Elan> la(n); std::vector<double> avant(n, 0), recu(n, 0); std::vector<char> force(n, 0); const auto de = in_->corpsDe;
    for (int i = 0; i < n; ++i) if (Body* c = verrou.TryGetBody(in_->corps[i]); c && c->IsDynamic()) {
        const int k = tete(i); la[i] = {c->GetLinearVelocity(), c->GetAngularVelocity(), c->GetCenterOfMassPosition()};
        avant[k] += in_->avait[i]; recu[k] += in_->porte(*c, dt);
        if (meca_->force(grains_[in_->membres[i][0]].exemplaire) || in_->ecoute.plante(*c)) force[k] = 1;
    }
    if (!in_->blocs.empty()) for (int i = 0; i < n; ++i) if (const Body* c = verrou.TryGetBody(in_->corps[i]); c && in_->ecoute.emporte(*c)) force[tete(i)] = 1;
    in_->reserves(*meca_, dt, [&](int a, int, double u) { recu[tete(a)] += u; });
    chocs();
    in_->ressort.assign(in_->corps.size(), 0); in_->reserves(*meca_, dt, [&](int a, int b, double) { in_->ressort[a] = in_->ressort[b] = 1; });
    std::map<int, std::vector<Interne::Parti>> groupes;
    for (size_t i = 0; i < in_->corps.size(); ++i) if (Body* c = verrou.TryGetBody(in_->corps[i]); c && c->IsDynamic() && !in_->membres[i].empty()) {
        const int k = de[in_->membres[i][0]]; if (k < 0 || force[tete(k)]) continue;
        groupes[tete(k)].push_back({int(i), c, la[k].v + la[k].w.Cross(Vec3(c->GetCenterOfMassPosition() - la[k].centre)), la[k].w});
    }
    for (auto& [k, p] : groupes) if (const double reste = in_->ramener(*meca_, p, std::max(avant[k], recu[k]), dt); reste > 0) in_->dettes[in_->corps[p[0].i]] += reste;
}

// Un tas ne dort que quand tout y dort ; un éclat posé qui ne bouge plus à l'œil n'a pas besoin d'une demi-seconde pour le prouver.
void Simulation::assoupir(double dt) {
    auto& l = in_->ecoute.touches; auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
    garderUn(l);
    auto calmer = [&](BodyID id) {
        Body* c = verrou.TryGetBody(id); if (!c || !c->IsActive()) return;
        const float t = in_->taille(*c).ReduceMax(); auto& x = in_->tailles[id.GetIndex()];
        if ((t >= MIETTE && !serre_) || (x.pose += float(dt)) < .1f) return;
        const Vec3 p(c->GetCenterOfMassPosition()); const Quat q = c->GetRotation();
        const float chemin = (p - x.p).Length() + t * (q * x.q.Conjugated()).GetXYZ().Length();
        // why: Jolt compte le chemin depuis le dernier réveil ; à quelques millimètres par seconde, sur trois cents éclats il y en a toujours un qui repart à zéro et tient les autres éveillés
        if (chemin < (serre_ ? 5 : 1) * CALME * x.pose) { c->ResetSleepTimer(); c->GetMotionProperties()->AccumulateSleepTime(1, 1); }
        x.p = p; x.q = q; x.pose = 0;
    };
    for (auto& x : l) calmer(x.corps);
    for (auto& x : in_->retenues) if (!std::binary_search(l.begin(), l.end(), Touche{x.id}, [](auto& a, auto& b) { return a.corps < b.corps; })) calmer(x.id);  // couché dans l'herbe, rien d'autre ne le touche
}

// Ce qu'un corps de cette taille montre au vent, m2.
static float face(QuatArg q, Vec3Arg t, Vec3Arg vent) {
    const Vec3 d = (q.Conjugated() * vent).Abs();
    return JPH_PI / 4 * (d.GetX() * t.GetY() * t.GetZ() + d.GetY() * t.GetZ() * t.GetX() + d.GetZ() * t.GetX() * t.GetY()) / std::max(d.GetX() + d.GetY() + d.GetZ(), 1.f);
}
// L'air freine selon la surface, la forme et le poids ; ce qui tourne freine dans l'air et sur son appui (Freins.hpp).
void Simulation::freiner(double dt) {
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
    auto& l = in_->ecoute.touches;  // une seule par corps, dans l'ordre : `assoupir`
    const float g = in_->monde.GetGravity().Length();
    const AirGPU air = vent_.air(tempsAir(tete_));
    // why: chaque bielle, chaque soupape recevait en face tout le vent de la route, et une jeep plafonnait à 84 km/h. L'air qui entoure ce qu'un véhicule porte roule avec lui ; sa carrosserie, vue en entier, freine pour tous.
    const std::vector<int> porte = meca_->abrites([&](int c) { const Body* b = verrou.TryGetBody(in_->corps[c]); const Vec3 t = b ? in_->taille(*b) : Vec3::sZero(); return t.GetX() * t.GetY() * t.GetZ(); });
    for (size_t k = 0; k < in_->corps.size(); ++k) {
        const BodyID id = in_->corps[k];
        Body* c = verrou.TryGetBody(id);
        if (!c || !c->IsActive() || !c->IsDynamic()) continue;
        auto& m = *c->GetMotionProperties();
        Vec3 t = in_->taille(*c), v = c->GetLinearVelocity(), w = c->GetAngularVelocity();
        const Body* h = k < porte.size() && porte[k] >= 0 ? verrou.TryGetBody(in_->corps[porte[k]]) : nullptr;
        const RVec3 p = c->GetCenterOfMassPosition(); Vec3 souffle = Vec3::sZero();
        if (h) souffle = h->GetPointVelocity(p); else { float x, z; smVent(air, float(p.GetX()), float(p.GetY()), float(p.GetZ()), x, z); souffle = Vec3(x, 0, z); }
        v -= souffle;  // l'air pousse autant qu'il freine : seule compte la vitesse par rapport à lui
        float im = m.GetInverseMass(), n = v.Length(), tour = w.Length();
        if (n > .01f) {
            // Surface vue dans le vent, celle d'un œuf de ces dimensions ; 0,47 pour une boule, vers 1,1 pour une plaque.
            const float vue = face(c->GetRotation(), t, v / n);
            float cx = .47f + .65f * (1 - t.ReduceMin() / std::max(t.ReduceMax(), 1e-6f));
            c->SetLinearVelocityClamped(souffle + v / (1 + .5f * 1.2f * cx * vue * n * im * float(dt)));
        }
        if (tour < 1e-4f) continue;
        const Mat44 axes = Mat44::sRotation(c->GetRotation() * m.GetInertiaRotation());
        w = tournerDansLAir(axes, m.GetInverseInertiaDiagonal(), im, w, float(dt));
        auto a = std::lower_bound(l.begin(), l.end(), id, [](auto& x, BodyID y) { return x.corps < y; });
        // why: un arbre debout sur sa coupe bascule sur un bord, il ne roule pas ; ce frein, compté sur sa taille entière, tenait debout un bouleau déraciné
        if (a != l.end() && a->corps == id && !meca_->roule(id) && !(in_->fibreux && std::any_of(in_->chancelants.begin(), in_->chancelants.end(), [&](auto& x) { return x.id == id; }))) w = tournerSurAppui(*a, c->GetInverseInertia(), im, (t.GetX() + t.GetY() + t.GetZ()) / 6, g, w, float(dt));
        c->SetAngularVelocityClamped(w);
    }
    l.clear();
}

void Simulation::sol(const Matiere& m) { in_->sol = m; feu_->sol(m.id == "herbe"); hauteurHerbe(m.id == "herbe" ? .03f : 0); }
void Simulation::hauteurHerbe(float h) { herbe_.hauteur(h); vent_.herbe(h); resteHerbe_ = 0; in_->retenues.clear(); installer(); }
void Simulation::pleuvoir(float sol, float pluie) { feu_->pleuvoir(.62f * sol, .4f * pluie); }
void Simulation::souffler(float force, float cap, float rafales) { vent_.regler(tempsAir(tete_), force, cap, rafales); }
double Simulation::tempsAir(double t) const {
    for (size_t i = pauses_.size(); i-- > 0;) if (pauses_[i].t < t || (pauses_[i].t == t && t >= tete_)) return t + pauses_[i].cumul;
    return t;
}
// Ce qui dort se réveille quand le vent pousse plus fort que ce qui le retient.
void Simulation::prendreLeVent() {
    auto& bi = in_->bi(); double t = tempsAir(tete_);
    // why: une bielle, un rétroviseur, pesés seuls, réveillaient tout le camion au premier souffle ; l'air qui entoure ce qu'un véhicule porte ne le pousse pas (`freiner`)
    const std::vector<int> porte = meca_->abrites([&](int c) { auto* b = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(in_->corps[c]); const Vec3 l = b ? in_->taille(*b) : Vec3::sZero(); return l.GetX() * l.GetY() * l.GetZ(); });
    // Une manche, un doigt tiennent au corps : le vent n'éveille quelqu'un que s'il pousse tout le corps.
    std::map<int, std::pair<float, float>> gens; std::vector<std::array<float, 2>> pris(in_->corps.size(), {0, 1}); std::vector<char> quelquun(in_->corps.size(), 0);  // N et kg
    for (size_t k = 0; k < in_->corps.size(); ++k) {
        const BodyID id = in_->corps[k]; if (k < porte.size() && porte[k] >= 0) continue;
        const int c = int(k), e = int(bi.GetUserData(id)); quelquun[k] = size_t(e) < exemplaires_.size() && grains_[exemplaires_[e].premierGrain].segment();
        if (!quelquun[k] && bi.IsActive(id)) continue;
        // why: la boîte droite d'un bâton posé en biais lui donnait la prise d'une porte ; sa vraie face vers le vent, comme dans `freiner`
        const Body* b = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id); if (!b || !b->IsDynamic()) continue;
        const Vec3 w = v(vent_(v(Vec3(b->GetCenterOfMassPosition())), t)); const float u = w.Length(); if (u < .01f) continue;
        pris[k] = {.5f * 1.2f * .8f * face(b->GetRotation(), in_->taille(*b), w / u) * u * u, 1 / b->GetMotionProperties()->GetInverseMass()};
        if (quelquun[k]) { auto& q = gens[meca_->groupe(c)]; q.first += pris[k][0]; q.second += pris[k][1]; }
    }
    for (size_t k = 0; k < in_->corps.size(); ++k) {
        const BodyID id = in_->corps[k];
        if (pris[k][0] <= 0 || bi.IsActive(id) || std::find(in_->ecoute.plantes.begin(), in_->ecoute.plantes.end(), id) != in_->ecoute.plantes.end()) continue;
        if (quelquun[k]) { auto& q = gens[meca_->groupe(int(k))]; pris[k] = {q.first, q.second}; }
        const float part = pris[k][0] / (std::fabs(g_) * pris[k][1]); if (!(part > .15f)) continue;
        // why: un brin d'herbe calé contre le siège résiste au vent, se rendort, et la même brise le réveillait sans fin, le camion avec lui. Resté sur place, seul un vent plus fort le réveille
        auto& q = in_->tenus.try_emplace(id, Vec3::sZero(), 0.f).first->second; const Vec3 ici(bi.GetCenterOfMassPosition(id));
        if (q.second > 0 && part < 1.1f * q.second && (ici - q.first).LengthSq() < 1e-4f) continue;
        q = {ici, part}; bi.ActivateBody(id);
    }
}
// Ce qui passe dans l'herbe la couche, et l'herbe le retient.
void Simulation::installer() { if (herbe_.pousse()) { dansLHerbe(0); herbe_.enregistrer(tete_); } }
// L'herbe se lit un pas sur deux mais retient à chaque pas : une secousse sur deux empêchait un tas d'éclats de s'endormir.
void Simulation::appuyerSurHerbe(double dt) {
    auto& bi = in_->monde.GetBodyInterfaceNoLock();
    for (auto& x : in_->retenues) {
        const Body* c = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(x.id);
        if (!c || !c->IsActive()) continue;
        if (float l = x.couple.Length(); l > 1e-12f) {
            Vec3 d = x.couple / l; float w = -c->GetAngularVelocity().Dot(d), k = d.Dot(c->GetInverseInertia().Multiply3x3(d));
            if (w > 0) bi.AddAngularImpulse(x.id, d * std::min(l * float(dt), w / k));
        }
        Vec3 J = x.force * float(dt); float l = J.Length();
        if (l < 1e-9f) continue;
        // why: l'herbe retient, elle ne renvoie jamais. Elle juge la vitesse que la pesanteur va donner pendant ce pas : sans quoi un éclat posé dessus coule d'un demi-pas de chute, 10 mm/s sans fin, et remue tout le tas
        Vec3 bras = c->GetRotation() * x.bras, k = bras.Cross(J / l);
        RVec3 p = c->GetCenterOfMassPosition() + bras;
        float m = 1 / (c->GetMotionProperties()->GetInverseMass() + k.Dot(c->GetInverseInertia().Multiply3x3(k))), u = -(c->GetPointVelocity(p) + in_->monde.GetGravity() * float(dt)).Dot(J / l);
        if (u <= 0) continue;
        bi.AddImpulse(x.id, J * std::min(1.f, m * u / l), p);
    }
}
void Simulation::dansLHerbe(double dt) {
    if (vent_.souffle() && int(tete_ / PAS) % 24 * PAS < in_->maille - 1e-9) prendreLeVent();
    if (!herbe_.pousse()) return;
    for (auto& x : tirs_) if (x.fin > tete_) for (auto& q : x.trajet) {
        if (q.t1 <= tete_ || q.t0 >= tete_ + dt || q.t1 <= q.t0) continue;
        auto lieu = [&](double t) { float f = float(std::clamp((t - q.t0) / (q.t1 - q.t0), 0., 1.)); V3 r; for (int i = 0; i < 3; ++i) r[i] = q.p0[i] + (q.p1[i] - q.p0[i]) * f; return r; };
        herbe_.fremir(lieu(tete_), lieu(tete_ + dt), q.v, x.balle.calibre);
    }
    // Un pas sur deux suffit à des brins qui balancent douze fois par seconde ; soixante fois par seconde quand un objet éclate : l'herbe y coûtait plus que ses six cents morceaux.
    resteHerbe_ += dt;
    const double pas = dt > 0 ? dt : PAS;
    if (dt > 0 && resteHerbe_ < (menage_.large || in_->vole() ? 7.9 : 1.9) * PAS) { appuyerSurHerbe(pas); return; }
    const double debut = tete_ + dt - resteHerbe_; dt = resteHerbe_; resteHerbe_ = 0;
    auto& bi = in_->bi(); const float h = herbe_.hauteur(); in_->retenues.clear();
    std::vector<uint32_t> tiennent, repassent;  // repassent : l'herbe déjà couchée sous eux ne change que là où ils ont bougé
    for (auto id : in_->corps) if (!bi.IsActive(id)) tiennent.push_back(id.GetIndexAndSequenceNumber());
    // why: une tôle d'un mètre couvre dix mille brins ; soixante fois par seconde lui suffisent, elle avance de moins que sa longueur entre deux
    const int tour = int((tete_ + .5 * PAS) / PAS) / 2;
    auto houppier = [&](BodyID id) { if (!in_->feuillu) return false; const int m = in_->rang(id); return m >= 0 && std::any_of(in_->membres[m].begin(), in_->membres[m].end(), [&](int g) { return exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].feuille > 0; }); };
    auto attend = [&](BodyID id) { if ((tour + int(id.GetIndex())) % (houppier(id) ? 8 : 4) == 0 || !herbe_.tient(id.GetIndexAndSequenceNumber())) return false; Vec3 t = bi.GetShape(id)->GetWorldSpaceBounds(bi.GetCenterOfMassTransform(id), Vec3::sOne()).GetSize(); return t.GetX() * t.GetZ() > .25f; };
    auto bas = [&](const Body* c) { return c->GetWorldSpaceBounds().mMin.GetY() < h; };
    for (auto id : in_->corps) if (bi.IsActive(id)) { const uint32_t k = id.GetIndexAndSequenceNumber(); if (attend(id)) tiennent.push_back(k); else if (herbe_.tient(k) && bas(in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id))) { tiennent.push_back(k); repassent.push_back(k); } }
    std::sort(tiennent.begin(), tiennent.end()); std::sort(repassent.begin(), repassent.end());
    herbe_.liberer([&](uint32_t k) { return std::binary_search(tiennent.begin(), tiennent.end(), k); });
    // Ce qui est dans l'herbe, puis la forme de chaque dessous, sur plusieurs cœurs : une foule d'éclats y lance des milliers de rayons.
    struct Pose_ { BodyID id; const Body* c; Dessous s; Poussee p; Herbe::Plis plis; };
    std::vector<Pose_> dedans;
    for (auto id : in_->corps) {
        const Body* c = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id);
        if ((c->IsActive() || !herbe_.tient(id.GetIndexAndSequenceNumber())) && bas(c)) dedans.push_back({id, c, {}, {}, {}});
    }
    chacune<8>(dedans.size(), [&](size_t k) {
        auto& [id, c, s, p, plis] = dedans[k]; auto T = c->GetTransformedShape(); AABox b = T.GetWorldSpaceBounds();
        Vec3 t = b.GetSize(); const uint32_t k_ = id.GetIndexAndSequenceNumber(); s.coucher = !herbe_.tient(k_) || std::binary_search(repassent.begin(), repassent.end(), k_);
        s.n = std::clamp(int(t.GetX() / .01f) + 1, 3, Dessous::MAX); s.m = std::clamp(int(t.GetZ() / .01f) + 1, 3, Dessous::MAX);
        s.x0 = b.mMin.GetX(); s.z0 = b.mMin.GetZ(); s.dx = t.GetX() / s.n; s.dz = t.GetZ() / s.m; s.sommet = b.mMax.GetY();
        s.centre = v(Vec3(c->GetCenterOfMassPosition())); s.vitesse = v(c->GetLinearVelocity() + in_->monde.GetGravity() * float(pas)); s.tour = v(c->GetAngularVelocity()); s.masse = 1 / c->GetMotionProperties()->GetInverseMass(); s.chute = g_;
        const RMat44 dedans = T.GetInverseCenterOfMassTransform();  // `T.CastRay` le recalcule à chaque rayon
        // why: le sol porte déjà un feuillage qui se tasse (`ecraser`) ; l'herbe l'y retenait une seconde fois sur toute sa largeur, et une branche basculait au ralenti pendant huit secondes. Il la couche, elle ne le porte pas.
        s.feuillage = houppier(id);
        bool feuillu = false; Dessous porte = s;
        for (int j = 0; j < s.m; ++j) for (int i = 0; i < s.n; ++i) {
            RayCastResult r; const RRayCast rayon{RVec3(s.x0 + (i + .5f) * s.dx, -.02f, s.z0 + (j + .5f) * s.dz), Vec3(0, h + .02f, 0)};
            s.y[j * s.n + i] = T.mShape->CastRay(RayCast(rayon.Transformed(dedans)), SubShapeIDCreator(), r) ? r.mFraction * (h + .02f) - .02f : 1e9f;
            const bool feuille = s.y[j * s.n + i] < 1e8f && reinterpret_cast<const Matiere*>(T.mShape->GetSubShapeUserData(r.mSubShapeID2))->feuille > 0;
            porte.y[j * s.n + i] = feuille ? 1e9f : s.y[j * s.n + i]; feuillu |= feuille;
        }
        // why: un houppier de six mètres couche trois cent mille brins ; tous à chaque lecture, l'image attendait vingt millisecondes. Il les couche par bandes, tous en moins d'une demi-seconde, sous lui.
        if (s.feuillage) s.bandes = std::clamp(int(t.GetX() * t.GetZ() / 1.2f), 1, 12), s.bande = tour / (t.GetX() * t.GetZ() > .25f ? 8 : 1);
        p = herbe_.sentir(feuillu ? porte : s, pas); if (s.coucher) plis = herbe_.plier(k_, s, pas);
    });
    std::vector<std::pair<uint32_t, const Herbe::Plis*>> couches; for (auto& x : dedans) if (x.s.coucher) couches.push_back({x.id.GetIndexAndSequenceNumber(), &x.plis});
    herbe_.coucher(couches);
    for (auto& [id, corps, s, p, plis] : dedans) {
        if (bi.IsActive(id)) in_->retenues.push_back({id, v(p.force), corps->GetRotation().Conjugated() * (v(p.point) - v(s.centre)), v(p.couple)});
    }
    appuyerSurHerbe(pas);
    herbe_.avancer(debut, dt, renforts > 0);
}
const Matiere& Simulation::matiereSol() const { return in_->sol; }
Matiere solDur() { Matiere m; m.id = "sol"; m.rigidite = 3e10f; m.elasticite = .25f; m.frottement = .6f; m.densite = 2300; m.perte = .02f; m.resistance = 4e8f; m.interieur = {.46f, .45f, .43f}; return m; }   // béton
Matiere herbe() { Matiere m; m.id = "herbe"; m.rigidite = 5e6f; m.elasticite = .09f; m.frottement = .55f; m.densite = 1500; m.perte = .3f; m.resistance = 9e6f; m.limite = 1.1e6f; m.interieur = {.30f, .21f, .13f}; return m; }  // terre meuble enherbée : rebond 0,30 (chutes de blocs), gazon 0,5 à 0,6 ; elle porte 1,1 MPa : 100 g sous le marteau de Clegg, 2,25 kg sur 5 cm

// La main tient le point saisi par un ressort souple qui suit son allure : l'objet pend, traîne un peu et balance.
void Simulation::tirerSurLaMain(double dt) {
    tendre(dt);
    if (tenu_.grain < 0) return;
    auto& bi = in_->bi();
    int c = in_->corpsDe[tenu_.grain];
    BodyID id = in_->corps[c];
    float masse = masseCorps(c);
    RVec3 p = bi.GetWorldTransform(id) * RVec3(v(tenu_.local));
    bi.ActivateBody(id);
    // La souris n'arrive qu'à chaque image : entre deux, la main avance à allure constante.
    tenu_.main = v(v(tenu_.main) + v(tenu_.allure) * float(dt));
    tenu_.passe.push_back({tete_ + dt, tenu_.main});
    while (tenu_.passe.front().first < tete_ + dt - .06) tenu_.passe.erase(tenu_.passe.begin());
    if (grains_[tenu_.grain].porteur >= 0 && in_->corpsDe[grains_[tenu_.grain].porteur] == c) {
        // La paume, légère, transmet la traction à tout le bras. Ressort implicite en son point de prise.
        Vec3 ecart = v(tenu_.main) - Vec3(p), vitesse = v(vitesseMain()) - bi.GetPointVelocity(id, p);
        Vec3 force = 18500.f * ecart + 340.f * vitesse;
        Vec3 k = Vec3(p - bi.GetCenterOfMassPosition(id)).Cross(force.NormalizedOr(Vec3::sAxisY()));
        float inv = 1.f / masse + k.Dot(bi.GetInverseInertia(id).Multiply3x3(k));
        float h = float(dt);
        force /= 1 + h * (340.f + 18500.f * h) * inv;
        bi.AddImpulse(id, force * (h * BRAS / std::max(BRAS, force.Length())), p);
        return;
    }
    const Vec3 allure = v(vitesseMain());
    // why: tirer selon la masse laissait une molette de vingt grammes plus faible que son frottement, et porter son poids, que sa charnière porte déjà, la ramenait toujours vers le haut
    tenu_.mene = false; Vec3 hors = Vec3::sZero();  // la direction que la voie a prise à sa charge
    if (Mecanique::Voie q; meca_->voie(id, q)) {
        const Vec3 bras = Vec3(p) - q.lieu, travers = bras - q.axe * q.axe.Dot(bras), la = v(tenu_.main) - q.lieu, vers = la - q.axe * q.axe.Dot(la);
        const float r = travers.Length();
        // Trop près de l'axe, une main ne fait pas tourner.
        if (!q.tourne || (r > .002f && vers.LengthSq() > 1e-8f)) {
            const Vec3 t = q.tourne ? q.axe.Cross(travers / r) : q.axe;
            float ecart = q.axe.Dot(v(tenu_.main) - Vec3(p)), outre = 0;  // outre : ce que la main dépasse du bout d'une glissière
            if (q.tourne) {
                float a = std::atan2(q.axe.Dot(travers.Cross(vers)), travers.Dot(vers));
                if (!q.libre) {  // la main dépasse la butée, la pièce s'y arrête ; par l'autre côté si c'est le seul chemin
                    if (float b = a > 0 ? a - 2 * JPH_PI : a + 2 * JPH_PI; (q.ici + a < q.bas || q.ici + a > q.haut) && q.ici + b >= q.bas && q.ici + b <= q.haut) a = b;
                    a = std::clamp(q.ici + a, q.bas, q.haut) - q.ici;
                }
                ecart = a * r;
            } else { outre = ecart; ecart = std::clamp(q.ici + ecart, std::min(q.bas, q.ici), std::max(q.haut, q.ici)) - q.ici; outre -= ecart; }
            // La masse vue au bout du doigt, sur ce seul mouvement.
            float m = masse;
            if (q.tourne) { const Vec3 s = q.lieu - Vec3(bi.GetCenterOfMassPosition(id)); const Mat44 I = bi.GetInverseInertia(id).Inversed3x3(); m = (q.axe.Dot(I.Multiply3x3(q.axe)) + masse * q.axe.Cross(s).LengthSq()) / (r * r); }
            const float w = 18, z = .6f, h = float(dt), raide = std::max(PULPE, m * w * w), frein = 2 * z * std::sqrt(raide * m);
            const float poids = q.tourne ? masse * g_ * q.axe.Dot((Vec3(bi.GetCenterOfMassPosition(id)) - q.lieu).Cross(Vec3::sAxisY())) / r : masse * g_ * q.axe.GetY();
            // Visée de loin, la pièce est menée à l'allure d'un bras, pas projetée : d'un bout à l'autre de son arc, la souris saute en une image.
            const float va = t.Dot(bi.GetPointVelocity(id, p)), suit = outre ? 0 : t.Dot(allure), vise = raide * ecart / frein + suit;
            float f = std::fabs(vise) > LESTE ? frein * (std::copysign(LESTE, vise) - va) / (1 + h * frein / m) : (raide * ecart + frein * (suit - va)) / (1 + h * (frein + h * raide) / m);
            // Au bout de sa course elle n'appuie plus que de quoi tirer la pièce elle-même : une grenade sort de sa mousse, un fusil posé ne part pas avec sa pompe.
            f += poids + m * w * w * outre;
            // Elle sent ce qui freine et le compense, jamais plus : seule, cette part ne fait rien bouger.
            f += q.frotte / (q.tourne ? r : 1) * std::clamp(ecart / SENTIR, -1.f, 1.f);
            const float plus = std::min(BRAS, std::max(DOIGTS, masse * (w * w * std::fabs(ecart) + std::fabs(g_))));  // la vraie masse : près de l'axe, le levier est court et la main n'en est pas plus forte
            bi.AddImpulse(id, t * (std::clamp(f, -plus, plus) * h), p);
            tenu_.mene = q.ouvre; tenu_.guide = 0; hors = t;
            // Ce qui coulisse garde sa faible poussée de travers : à l'écran, on tire souvent à côté de son axe, et une grenade sort quand même de sa mousse.
            if (q.ouvre && q.tourne) return;
        }
    }
    float redresse; tenu_.guide = guider(dt, redresse);  // tout près d'une place vide, la main redresse et range
    const float w = 18, z = .6f, libre = 1 - tenu_.guide;
    Vec3 a = w * w * (v(tenu_.main) + v(tenu_.voie.retrait) - Vec3(p)) + 2 * z * w * (allure - bi.GetPointVelocity(id, p)) + Vec3(0, g_, 0);
    a -= hors * hors.Dot(a);
    float l = a.Length();
    if (l < 1e-6f) return;
    // why: masse vue au point saisi, dans la direction tirée ; sans elle un petit éclat tenu par le bord s'emballe
    Vec3 r = Vec3(p - bi.GetCenterOfMassPosition(id)), k = r.Cross(a / l);
    float m = 1 / (1 / masse + k.Dot(bi.GetInverseInertia(id).Multiply3x3(k)));
    // why: tirée selon sa seule masse, une clé de deux cents grammes ne sortait jamais de son étui. À quinze centimètres, la main donne moitié plus que la bride ne retient.
    if (const float f = meca_->pression(id); f > 0) m = std::max(m, std::min(10 * masse, 1.5f * f / (w * w * .15f)));
    bi.AddImpulse(id, a * std::min(m, BRAS / l) * (float(dt) * libre), p);
    if (in_->ecoute.plantes.size()) in_->charges.push_back({tenu_.grain, a * std::min(m, BRAS / l) * libre, Vec3(p)});
    bi.SetAngularVelocity(id, bi.GetAngularVelocity(id) * std::exp(-1.2f * float(dt) * (1 - redresse)));
}

constexpr float COUVRE = .3f;  // m : d'un membre frappé au corps qu'il couvre
void Simulation::cogner(int touche, V3 point, V3 direction, float mMasse, float vit) {
    commencer();
    int c = in_->corpsDe[touche];
    if (c < 0) return;
    BodyID entier = in_->corps[c];
    std::vector<int> membres = in_->membres[c];
    float masse = masseCorps(c), mu = masse * mMasse / (masse + mMasse);
    Vec3 qte = v(direction).Normalized() * ((1 + REBOND) * mu * vit);
    bruitDeCoup(touche, point, mMasse, mu, vit);
    // Rayon de la tête : une masse de fer de ce poids.
    float reste = ceder(c, point, direction, .5f * mu * vit * vit, .5f * std::cbrt(mMasse / 7800));
    c = in_->corpsDe[touche]; entier = in_->corps[c];
    Elans e = onde(c, point, reste);
    size_t avant = in_->corps.size();
    rompre(e);
    if (in_->feuillu) {  // le coup court dans le bois et secoue tout ce qu'il porte
        std::vector<int> f; for (int i : membres) if (exemplaires_[grains_[i].exemplaire].actif->matieres[grains_[i].matiere].feuille > 0 && in_->corpsDe[i] >= 0) f.push_back(i);
        if (const float n = std::min(40.f, .5f * mu * vit * vit / 12); !f.empty()) for (int k = 0; k < int(n); ++k) effeuiller(f[size_t(k) * 37 % f.size()], 1, {0, 0, 0});
    }
    if (in_->corps.size() == avant) in_->bi().AddImpulse(entier, qte, RVec3(v(point)));
    else { for (int i : membres) e.elan[i] += qte / masse; pousser(e); }
    // why: un bras pèse sept cents grammes ; frappé là par vingt kilos, le corps ne bougeait pas. Ce que la masse garde de vitesse va donc à ce que le membre couvrait, s'il est plus lourd.
    if (std::none_of(membres.begin(), membres.end(), [&](int i) { return grains_[i].segment(); })) return;
    std::vector<int> derriere;
    for (int g = 0; g < int(grains_.size()); ++g) if (const int k = in_->corpsDe[g]; k >= 0 && k != in_->corpsDe[touche] && grains_[g].exemplaire == grains_[touche].exemplaire && porte(g) && masseCorps(k) > masse) derriere.push_back(g);
    float d; const V3 sens = v(v(direction).Normalized()); const int g = toucher(derriere, point, sens, d);
    if (const float garde = vit - qte.Length() / mMasse; g >= 0 && d < COUVRE && garde > 0) cogner(g, v(v(point) + d * v(sens)), direction, mMasse, garde);
}
float Simulation::marteau(int g) const {
    const auto& x = exemplaires_[grains_[g].exemplaire]; if (!grains_[x.premierGrain].segment()) return .3f;
    float m = 0; for (auto& k : x.actif->morceaux) m += k.masse;
    return sm::marteau(m * x.echelle * x.echelle * x.echelle);
}

void Simulation::jeter(int g, float h) {
    commencer();
    if (in_->corpsDe[g] < 0) return;
    deraciner(in_->corpsDe[g]);
    BodyID id = in_->corps[in_->corpsDe[g]];
    // Un tour et demi environ pendant le vol, autour d'un axe qui change à chaque lancer.
    float vit = std::sqrt(2 * 9.81f * h), a = float(in_->images.size() % 628) * .01f;
    Vec3 w = Vec3(std::cos(a), .25f, std::sin(a)).Normalized() * std::min(14.f, 9.4f * 9.81f / (2 * std::max(vit, 1e-3f)));
    RVec3 c0 = in_->bi().GetCenterOfMassPosition(id);
    // why: lancé du sol, un objet long qui tourne aussi vite qu'une pomme y plante son bout : la voiture cassait ses roues au départ et montait au double de la hauteur demandée
    float bas = 0;
    for (int c : meca_->ensemble(in_->corpsDe[g])) {
        const RMat44 m = in_->bi().GetWorldTransform(in_->corps[c]);
        for (int i : in_->membres[c]) for (auto& p : in_->bouts[i].points) bas = std::min(bas, w.Cross(Vec3(m * p - c0)).GetY());
    }
    // Son bout le plus bas doit s'élever malgré la rotation, la pesanteur le rattrape sinon : il descend au plus à 60 % de la montée.
    if (-bas > .6f * vit) w *= .6f * vit / -bas;
    for (int c : meca_->ensemble(in_->corpsDe[g])) {
        BodyID k = in_->corps[c];
        in_->bi().SetLinearAndAngularVelocity(k, Vec3(0, vit, 0) + w.Cross(Vec3(in_->bi().GetCenterOfMassPosition(k) - c0)), w);
        in_->bi().ActivateBody(k);
    }
}

void Simulation::lacherDe(int g, float h) {
    commencer();
    if (const int qui = grains_[g].segment() ? -1 : porteur(grains_[g].exemplaire); qui >= 0) { lacherArme(qui); return; }
    if (in_->corpsDe[g] < 0) return;
    auto& bi = in_->bi();
    deraciner(in_->corpsDe[g]);
    BodyID id = in_->corps[in_->corpsDe[g]];
    // Un peu penché, comme lâché à la main, et tourné autour de son centre.
    Quat q = Quat::sRotation(Vec3(.6f, 0, .8f), .45f);
    RVec3 com = bi.GetCenterOfMassPosition(id);
    for (int c : meca_->aLacher(in_->corpsDe[g])) {
        BodyID k = in_->corps[c]; RVec3 p = bi.GetPosition(k); Quat q0 = bi.GetRotation(k);
        bi.SetPositionAndRotation(k, com + q * Vec3(p - com) + Vec3(0, h, 0), (q * q0).Normalized(), EActivation::Activate);
        bi.SetLinearAndAngularVelocity(k, Vec3::sZero(), Vec3::sZero()); tissu_->emporter(c, Vec3(com) + Vec3(0, h, 0) - q * Vec3(com), q);
    }
    enregistrer();
}

// Dans un objet, l'énergie l'ouvre d'abord ; dehors, une onde part et arrive partout à son heure.
void Simulation::exploser(V3 pt, float energie) {
    commencer();
    Vec3 p = v(pt);
    { Bruit b{Bruit::Explose}; b.t = tete_; b.p = pt; b.energie = energie; noter(b); }
    crevaisons(pt, energie);
    int dedans = -1;
    for (size_t i = 0; i < grains_.size() && dedans < 0; ++i) {
        if (in_->corpsDe[i] < 0) continue;
        Vec3 lo = Vec3(in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[i]]).InversedRotationTranslation() * RVec3(p)) - in_->bouts[i].centre;
        if ((lo.Length() < 2 * std::cbrt(grains_[i].volume))) { RayCastResult r; if (in_->bouts[i].coque->CastRay(RayCast{lo, Vec3(0, .001f, 0)}, SubShapeIDCreator(), r) && r.mFraction <= 0) dedans = in_->corpsDe[i]; }
    }
    if (dedans < 0) {  // un creux fermé (le cœur d'un fruit, une boîte) est dedans aussi : l'onde n'en sort qu'en ouvrant ce qui l'entoure ; fermé aux trois quarts (estimation)
        const int N = 64; std::map<int, int> vu;
        for (int i = 0; i < N; ++i) {
            float y = 1 - (2 * i + 1.f) / N, a = i * 2.39996f, q = std::sqrt(1 - y * y); RayCastResult r;
            if (in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(p), Vec3(q * std::cos(a), y, q * std::sin(a)) * 3}, r, {}, Mobiles()))
                for (size_t c = 0; c < in_->corps.size(); ++c) if (in_->corps[c] == r.mBodyID) { ++vu[int(c)]; break; }
        }
        for (auto& [c, k] : vu) { if (k >= .75f * N) dedans = c; }
    }
    // why: une roquette qui éclatait contre la poitrine d'un personnage mené passait pour enfermée en lui ; son onde l'épargnait, et il restait debout sans une égratignure
    if (dedans >= 0) if (const size_t e = grains_[in_->membres[dedans][0]].exemplaire; e < in_->ecoute.menes.size() && in_->ecoute.menes[e]) dedans = -1;
    int ex = dedans >= 0 ? grains_[in_->membres[dedans][0]].exemplaire : -1;
    if (dedans >= 0) eclater(dedans, pt, energie);
    herbe_.souffler(pt, energie, tete_);
    feu_->exploser(pt, energie, ex);
}
void Simulation::allumer(V3 p) {
    commencer(); int g = -1; float pres = .04f;  // ce que la flamme lèche : la vraie surface la plus proche, pas la boîte d'un voisin
    for (int i = 0; i < 26; ++i) { const float y = 1 - (i + .5f) / 13, r = std::sqrt(1 - y * y), a = i * 2.39996f; float d = 0; if (const int k = viser(p, {r * std::cos(a), y, r * std::sin(a)}, d); k >= 0 && d < pres) pres = d, g = k; }
    feu_->flamme(p, 0, g);
}
bool Simulation::regler(int ex, float rad) { commencer(); return feu_->regler(ex, rad); }
// Un filet lancé d'un peu plus haut et d'un peu plus loin, qui retombe sur le point voulu ; il coule une demi-seconde.
void Simulation::verser(V3 ou, float kg, const char* l) {
    commencer(); const float t = .22f, g = std::max(.5f, std::fabs(g_)); const V3 de{ou[0], ou[1] + .16f, ou[2] + .30f}; const int n = 24;
    for (int i = 0; i < n; ++i) { float a = i * 2.39996f, r = .004f * std::sqrt(i / float(n)); V3 d{de[0] + r * std::cos(a), de[1] + r * std::sin(a), de[2] + .012f * i}, but{ou[0] + r * std::cos(a), ou[1] + r * std::sin(a), ou[2]}; feu_->verser(d, {(but[0] - d[0]) / t, (but[1] - d[1]) / t + .5f * g * t, (but[2] - d[2]) / t}, kg / n, l); }
}

// De l'intérieur, l'objet s'ouvre sans partir. Chaque grain reçoit la part de l'énergie que sa taille intercepte ; ce qui est derrière un autre est à l'abri.
void Simulation::eclater(int corps, V3 pt, float energie, bool soudure) {
    const size_t n = grains_.size();
    Vec3 p = v(pt);
    Elans e{std::vector<Vec3>(n), std::vector<Vec3>(n, Vec3::sZero()), {}};
    std::vector<float> f(n, 0);
    float somme = 0;
    for (int i : in_->membres[corps]) {
        e.pos[i] = in_->position(i);
        float t = std::cbrt(grains_[i].volume), r = std::max((e.pos[i] - p).Length(), .5f * t);
        f[i] = std::min(.5f, t * t / (4 * JPH_PI * r * r));
        somme += f[i];
    }
    // why: une coque mince ferme tout l'angle autour du point ; ce que ses grains minces n'interceptent pas seuls leur revient quand même
    auto& cuves = exemplaires_[grains_[in_->membres[corps][0]].exemplaire].actif->reservoirs; bool creux = !cuves.empty() && cuves[0].eclatement > 0;  // une cuve qui respire ne se gonfle pas
    float k = somme > 1 || creux ? 1 / std::max(somme, 1e-6f) : 1;
    for (int i : in_->membres[corps])
        if (f[i] > 0) e.choc[i] = (e.pos[i] - p).NormalizedOr(Vec3::sAxisY()) * std::min(1500.f, std::sqrt(2 * PART_SOUFFLE * energie * f[i] * k / grains_[i].masse));
    e.elan = e.choc;
    const int temoin = in_->membres[corps][0];
    souffler(e, pt);
    corps = in_->corpsDe[temoin];  // une tôle qui plie refait les corps, et leurs rangs
    sansRecul(e.elan, e.pos, in_->corpsDe, grains_, in_->corps.size());
    if (soudure && creux) {
        // La pression ouvre l'objet par sa soudure, de proche en proche, tant qu'il reste de quoi la déchirer : le milieu d'une boîte, un fond d'un cylindre.
        auto& X = exemplaires_[grains_[in_->membres[corps][0]].exemplaire]; auto& r = X.actif->reservoirs[0]; int ax = r.cylindre ? 0 : 2;
        float plan = (r.centre[ax] + (r.cylindre ? r.demi[0] * .96f : 0)) * X.echelle, reste = .5f * energie;
        std::vector<std::pair<float, int>> l;
        for (size_t i = 0; i < liens_.size(); ++i) if (!liens_[i].rompu && in_->corpsDe[liens_[i].a] == corps && in_->corpsDe[liens_[i].b] == corps) {
            float a = grains_[liens_[i].a].centre[ax] - plan, b = grains_[liens_[i].b].centre[ax] - plan; l.push_back({(a > 0) != (b > 0) ? std::fabs(a + b) * .01f : 10 + std::min(std::fabs(a), std::fabs(b)), int(i)}); }
        std::sort(l.begin(), l.end()); std::vector<char> touche(in_->corps.size(), 0);
        // La soudure est droite, la limite des panneaux non : ce qu'elle coûte est sa vraie longueur fois l'épaisseur, réparti sur les panneaux qu'elle sépare.
        float aire = 1e-9f, vraie = (r.cylindre ? 2 * JPH_PI * r.demi[1] : 4 * (r.demi[0] + r.demi[1])) * r.paroi * X.echelle * X.echelle; for (auto& [d, i] : l) if (d < 10) aire += liens_[i].aire;
        for (auto& [d, i] : l) { if (d >= 10) break; auto& q = liens_[i]; auto& ms = X.actif->matieres; reste -= std::min(ms[grains_[q.a].matiere].rupture, ms[grains_[q.b].matiere].rupture) * q.aire * std::min(1.f, vraie / aire); if (reste < 0) break; q.rompu = true; touche[corps] = 1; }
        if (touche[corps]) regrouper(touche);
    }
    disperser({exemplaires_.empty() ? 0 : grains_[temoin].exemplaire});
    rompre(e);
    pousser(e);
    if (in_->fibreux) { std::vector<int> l; for (size_t i = 0; i < f.size(); ++i) if (f[i] > 0) l.push_back(int(i)); rongerSouffle(pt, energie, l, false); }
}
// why: au départ d'une explosion, des centaines de morceaux encore emboîtés se cognaient tous entre eux, douze fois plus finement que le reste, pour être de toute façon chassés du même point.
// Le premier pas se joue en entier : c'est là qu'ils se partagent l'élan, sans quoi les gros partent deux fois trop loin. Ensuite ils ne se voient plus, sauf le sol et les autres objets ;
// chacun redevient solide pour ses frères dès qu'il n'en touche plus aucun.
void Simulation::disperser(const std::set<int>& l) { for (int ex : l) in_->epars[ex] = {tete_ + PAS, tete_ + PAS + EPARS_S}; ecarter(); }
void Simulation::ecarter() {
    // why: un membre touche toujours ceux auxquels il s'articule ; mis avec les éclats, il ne redevenait jamais solide, et un corps soufflé retombait en travers de ses propres bras
    // Ce qui ne tient plus à rien est un éclat comme un autre.
    std::set<int> joints; if (gore > 0) for (auto& [ex, e] : in_->epars) if (!e.parti && tete_ >= e.debut - 1e-9 && exemplaires_[ex].actif->peau) meca_->muscles(ex, [&](int a, int b) { if (in_->corpsDe[a] >= 0 && in_->corpsDe[b] >= 0) joints.insert(in_->corpsDe[a]), joints.insert(in_->corpsDe[b]); });
    auto membre = [&](BodyID id) { const int c = in_->rang(id); return c >= 0 && (gore > 0 ? joints.count(c) > 0 : std::any_of(in_->membres[c].begin(), in_->membres[c].end(), [&](int g) { return grains_[g].segment(); })); };
    for (auto& [ex, e] : in_->epars) if (!e.parti && tete_ >= e.debut - 1e-9) { e.parti = true; decoupes_ = in_->casses = 1; calme_ = in_->calmeCasse = 0;  // la finesse du premier pas n'a plus d'objet : gardée 1/60 s, elle coûtait cent pas
        for (auto id : in_->corps) if (int(in_->bi().GetUserData(id)) == ex) in_->bi().SetObjectLayer(id, ObjectLayer(EPARS + 2 * ex + membre(id))); }
}
void Simulation::resserrer(double dt) {
    if (in_->epars.empty()) return;
    ecarter();
    const double rythme = meca_->epave ? 20 : 60; if (int(tete_ * rythme) == int((tete_ + dt) * rythme)) return;  // l'épave d'un camion a quatre cents débris à revoir chaque fois
    auto& bi = in_->bi(); std::set<int> reste, vifs; for (auto& [ex, e] : in_->epars) if (!e.parti) { reste.insert(ex); vifs.insert(ex); }
    for (auto id : in_->corps) {
        const ObjectLayer c = bi.GetObjectLayer(id); if (c < EPARS) continue;
        const int ex = (c - EPARS) / 2; const bool vif = bi.IsActive(id);
        if (auto e = in_->epars.find(ex); e != in_->epars.end() && (tete_ < e->second.fin || (!vif && !e->second.vif))) { reste.insert(ex); if (vif || tete_ < e->second.fin) vifs.insert(ex); continue; }
        AnyHitCollisionCollector<CollideShapeCollector> touche; CollideShapeSettings reglage; const RMat44 m = bi.GetCenterOfMassTransform(id); IgnoreSingleBodyFilter moi(id);
        in_->monde.GetNarrowPhaseQuery().CollideShape(bi.GetShape(id), Vec3::sOne(), m, reglage, m.GetTranslation(), touche, {}, Freres(c), moi);
        if (!touche.HadHit()) bi.SetObjectLayer(id, MOBILE); else { reste.insert(ex); if (vif) vifs.insert(ex); }  // endormi dans ses frères, il y reste sans tenir la scène à la finesse d'une explosion
    }
    std::erase_if(in_->epars, [&](auto& x) { return !reste.count(x.first); });
    for (auto& [ex, e] : in_->epars) e.vif = vifs.count(ex);
}

// L'onde vient de passer de front(t0) à front(t1) : ce qu'elle atteint reçoit d'un coup sa poussée, selon la distance, la surface et ce qui est devant.
// En tranches : elle rend faux dès qu'il est l'heure, et reprend au même endroit. Rien ne casse ni ne bouge avant la dernière.
bool Simulation::souffler(const Souffle& o, double t0, double t1, float& rendu) {
    const size_t n = grains_.size();
    float r0 = o.front(t0), r1 = o.front(t1);
    Vec3 p = v(o.p);
    if (!onde_) { tissu_->souffler(o.p, r0, r1, [&](float r) { return o.poussee(r, .5f); }); if (!amorces_.empty()) reveiller(o, r0, r1); onde_ = std::make_unique<Onde>(); onde_->e = {std::vector<Vec3>(n), std::vector<Vec3>(n, Vec3::sZero()), {}}; }
    auto& w = *onde_; auto& e = w.e; auto& loin = w.loin; auto& vetus = w.vetus; auto& atteints = w.atteints; auto& vite = w.vite;
    if (w.etape != Onde::Dechire) {
    if (w.etape == Onde::Neuve) {
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        auto& X = exemplaires_[grains_[in_->membres[c][0]].exemplaire];
        if (grains_[in_->membres[c][0]].exemplaire == o.dedans) continue;
        if (!ouverts_.empty() && ouvertPar(int(c), o.t0)) { loin.push_back(int(c)); continue; }
        {   // sa boîte dit déjà, sans regarder ses morceaux, que l'onde n'y est pas encore ou l'a dépassé : presque tous, à chaque pas
            const auto forme = in_->bi().GetShape(in_->corps[c]); const AABox b = forme->GetLocalBounds();
            const Vec3 q = Vec3(in_->bi().GetCenterOfMassTransform(in_->corps[c]).InversedRotationTranslation() * RVec3(p));
            const float marge = 1e-3f * (1 + r1);
            if ((q - b.GetClosestPoint(q)).Length() > r1 + marge || Vec3::sMax((q - b.mMin).Abs(), (q - b.mMax).Abs()).Length() < r0 - marge) { loin.push_back(int(c)); continue; }
        }
        // Une longue tôle est touchée dès que son bord l'est, même si son centre est loin.
        float pres = 1e9f; const RMat44 M = in_->bi().GetWorldTransform(in_->corps[c]); const Vec3 ici = Vec3(M.InversedRotationTranslation() * RVec3(p));
        for (int i : in_->membres[c]) { e.pos[i] = in_->position(i, M); const Vec3 q = ici - in_->bouts[i].centre; pres = std::min(pres, (q - in_->bouts[i].coque->GetLocalBounds().GetClosestPoint(q)).Length()); }
        if (pres < r0 || pres >= r1) continue;
        // why: l'habit recevait toute l'onde et s'envolait avec, son porteur « à l'abri » derrière lui restait debout. Plaqué contre un membre, l'habit lui passe la poussée :
        // l'onde pousse le membre vêtu d'un seul tenant, comptée une fois sur leur silhouette commune.
        if (int g0 = -1; [&] { for (int i : in_->membres[c]) if (grains_[i].segment()) { g0 = i; break; } return g0 >= 0; }()) {
            atteints.push_back({g0, 0, int(vetus.size())}); vetus.push_back({g0, in_->membres[c], Vec3::sZero(), 0}); continue;
        }
        float larg = in_->membres[c].size() > 1 ? X.rayon * 1.2f : std::cbrt(grains_[in_->membres[c][0]].volume);
        for (int i : in_->membres[c]) atteints.push_back({i, larg, -1});
    }
    vite.assign(atteints.size(), 0); w.etape = Onde::Rayons;
    }
    auto vetir = [&](Onde::Vetu& u) {
        Vec3 centre = Vec3::sZero(); const int g0 = u.segment;
        for (int i : u.grains) { u.masse += grains_[i].masse; centre += grains_[i].masse * e.pos[i]; }
        centre /= u.masse;
        const Vec3 vers = (centre - p).NormalizedOr(Vec3::sAxisY());
        // why: chaque membre comptait l'ombre de son enveloppe, bâton et panier compris, même derrière un autre : à un mètre, le corps entier recevait 1,4 fois ce que porte sa silhouette.
        const auto [large, S] = in_->silhouette(in_->corpsDe[g0], u.grains, p, centre, o.dedans); if (S <= 0) return 0.f;
        const float larg = std::sqrt(large), r = std::max((centre - p).Length(), .5f * larg), J = o.poussee(r, larg);
        const float V = std::min(J * S / u.masse, std::sqrt(2 * o.energie * std::min(.5f, S / (4 * JPH_PI * r * r)) / u.masse)); if (V < 1e-3f) return 0.f;
        u.v = vers * V; u.broie = PART_BROIE * o.energie * std::min(.5f, S / (4 * JPH_PI * r * r)) * (o.dedans < 0 ? 1 : PART_SOUFFLE);
        for (int i : u.grains) {
            e.choc[i] = u.v; if (grains_[i].segment()) continue;
            // Du côté opposé, rien ne plaque l'habit : le vent qui contourne le corps le tire, et c'est là qu'il s'arrache.
            const Vec3 de = (e.pos[i] - p).NormalizedOr(vers); const float dos = (e.pos[i] - e.pos[g0]).NormalizedOr(Vec3::sZero()).Dot(vers); if (dos <= 0) continue;
            e.choc[i] += de * std::min(1500.f, .3f * dos * o.poussee(std::max((e.pos[i] - p).Length(), .05f), larg) * in_->ombre(i, de) / grains_[i].masse);
        }
        return V;
    };
    // why: deux mille morceaux cherchent chacun ce qui les abrite et l'aire qu'ils offrent ; ils ne font que lire la scène, et chacun n'écrit que l'élan de ses grains
    while (w.etape == Onde::Rayons && w.k < atteints.size()) { const size_t debut = w.k; size_t lot = 0; for (int cout = 0; cout < 512 && debut + lot < atteints.size(); ++lot) cout += atteints[debut + lot].vetu < 0 ? 1 : 100;  // un membre vêtu lance cent rayons
    chacune<4>(lot, [&](size_t j) {
        const size_t k = debut + j; const auto [i, larg, vetu] = atteints[k];
        if (vetu >= 0) { vite[k] = vetir(vetus[vetu]); return; }
        float t = std::cbrt(grains_[i].volume), r = std::max((e.pos[i] - p).Length(), .5f * t), J = o.poussee(r, larg), passe = 1;
        RayCastResult x;
        if (in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(p), e.pos[i] - p}, x, {}, Mobiles()) && x.mFraction * r < r - .8f * t) passe = .3f;  // ce qui contourne l'obstacle
        const Vec3 vers = (e.pos[i] - p).NormalizedOr(Vec3::sAxisY()); const float S = in_->ombre(i, vers), m = grains_[i].masse;
        // why: au contact, la poussée mesurée au loin donnait à un éclat plus que l'explosion entière ; il n'emporte que la part partie vers lui
        const float V = std::min({1500.f, passe * J * S / m, passe * std::sqrt(2 * o.energie * std::min(.5f, S / (4 * JPH_PI * r * r)) / m)}); if (V >= 1e-3f) { e.choc[i] = vers * V; vite[k] = V; }
    }); w.k += lot; if (tard()) return false; }
    if (w.etape == Onde::Rayons) {
    float donne = 0;
    // Dans l'ordre des corps : la somme est la même sur un cœur ou dix.
    for (size_t k = 0; k < atteints.size(); ++k) if (const float V = vite[k]; V > 0) { const float m = atteints[k].vetu < 0 ? grains_[atteints[k].i].masse : vetus[atteints[k].vetu].masse; donne += .5f * m * V * V; }
    std::erase_if(vetus, [](auto& u) { return u.v == Vec3::sZero(); });
    if (donne <= 0) { onde_.reset(); return true; }
    if (const float reste = std::max(0.f, (o.dedans < 0 ? 1 : 1 - PART_SOUFFLE) * o.energie - o.donne); donne > reste) { const float k = std::sqrt(reste / donne); for (auto& x : e.choc) x *= k; for (auto& u : vetus) u.v *= k; donne = reste; }  // jamais plus que la charge, moins ce que son contenant a déjà pris
    for (int c : loin) { const RMat44 M = in_->bi().GetWorldTransform(in_->corps[c]); for (int i : in_->membres[c]) e.pos[i] = in_->position(i, M); }
    if (!in_->menes.empty()) { std::vector<Atteinte> l; for (auto& u : vetus) l.push_back({u.segment, 0, .5f * u.masse * u.v.LengthSq(), v(u.masse * u.v), v(e.pos[u.segment]), Atteinte::Souffle}); atteindreMenes(l); }
    if (!in_->blocs.empty()) { std::vector<int> l; for (size_t i = 0; i < n; ++i) if (e.choc[i].LengthSq() > SOUFFLE_BLOC * SOUFFLE_BLOC) l.push_back(int(i)); reprendreBlocs(l); }
    e.elan = e.choc;
    // why: l'onde met plusieurs pas à traverser des débris ; un nouveau départ à chaque pas les gardait tous à douze morceaux de pas tant qu'elle courait. L'envol fini, c'est un vrai départ : un bout endormi dans ses frères garde l'objet dans la liste sans fin
    // why: un obus à l'autre bout de la vallée poussait un camion d'un millimètre par seconde et le mettait pourtant en éclats, toutes ses pièces cherchant sans fin à ne plus se toucher
    const float part = menage_.large ? SOUFFLE_BLOC * SOUFFLE_BLOC : 0;
    for (size_t i = 0; i < n; ++i) if (in_->corpsDe[i] >= 0 && e.choc[i].LengthSq() > part) {
        if (auto x = in_->epars.find(grains_[i].exemplaire); x != in_->epars.end() && tete_ < x->second.fin) x->second.fin = tete_ + PAS + EPARS_S; else w.pris.insert(grains_[i].exemplaire);
    }
    if (in_->fibreux) for (auto& x : atteints) if (x.vetu < 0) w.bois.push_back(x.i);
    w.donne = donne; w.etape = Onde::Plie;
    }
    if (!plier(e, o.p, w.tole)) return false;
    redresser(w.tole);
    disperser(w.pris);
    rompre(e);
    for (auto& u : vetus) {  // ce qui s'est arraché part à sa vitesse et l'ôte aux autres ; ce qui tient suit le membre
        float reste = u.masse; Vec3 pris_ = Vec3::sZero(); const int c = in_->corpsDe[u.segment];
        for (int i : u.grains) if (in_->corpsDe[i] != c) { reste -= grains_[i].masse; pris_ += grains_[i].masse * (e.choc[i] - u.v); }
        for (int i : u.grains) e.elan[i] = in_->corpsDe[i] != c ? e.choc[i] : u.v - pris_ / std::max(reste, .5f * u.masse);
    }
    pousser(e);
    if (!w.bois.empty()) rongerSouffle(o.p, o.energie, w.bois, true);
    if (gore > 0) for (auto& u : vetus) w.recus[grains_[u.segment].exemplaire].push_back({u.segment, u.broie + .5f * u.masse * u.v.LengthSq()});
    w.etape = Onde::Dechire;
    }
    for (; !w.recus.empty(); ) { dechirer(w.recus.begin()->second, o.p); w.recus.erase(w.recus.begin()); if (!w.recus.empty() && tard()) return false; }  // un homme à la fois
    rendu = w.donne; onde_.reset(); return true;
}

static std::pair<int, int> paire(int a, int b) { return {std::min(a, b), std::max(a, b)}; }
// Ce qui bouge d'un seul tenant avec ce grain une fois les verrous lâchés.
int Simulation::battant(int g, bool fermee) const {
    auto& x = exemplaires_[grains_[g].exemplaire];
    const int n = int(x.actif->morceaux.size()), p = x.premierGrain;
    if (x.actif->ouvertures.empty() || in_->corpsDe[g] < 0) return -1;
    std::set<std::pair<int, int>> verrous;
    for (auto& o : x.actif->ouvertures) for (auto [a, b] : o.verrous) verrous.insert(paire(a, b));
    auto verrou = [&](const LienVif& l) { return verrous.count(paire(l.a - p, l.b - p)) > 0; };
    std::vector<int> pere(grains_.size()); std::iota(pere.begin(), pere.end(), 0);
    auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
    for (auto& l : liens_) if (!l.rompu && grains_[l.a].exemplaire == grains_[g].exemplaire && !verrou(l)) pere[racine(l.a)] = racine(l.b);
    for (size_t k = 0; k < x.actif->ouvertures.size(); ++k) {
        auto& o = x.actif->ouvertures[k];
        auto& l = x.actif->liaisons[o.liaisons[0]];
        if (racine(l.b + p) != racine(g) || racine(l.a + p) == racine(g)) continue;
        if (!fermee) return int(k);
        for (auto& v : liens_) if (!v.rompu && in_->corpsDe[v.a] >= 0 && grains_[v.a].exemplaire == grains_[g].exemplaire) for (auto [a, b] : o.verrous) if (paire(v.a - p, v.b - p) == paire(a, b)) return int(k);
        if (meca_->pris(grains_[g].exemplaire, int(k))) return int(k);
    }
    return -1;
}
bool Simulation::serre(int main) const { return meca_->serre(main); }
void Simulation::doigts(int ex, int cote, int f, float part) { meca_->mains.garder(ex, cote, Mains::Forme(f), part); }
bool Simulation::gond(Gond& q) const {
    int g = tenu_.grain, k = g < 0 ? -1 : battant(g, false);
    if (k < 0) return false;
    auto& x = exemplaires_[grains_[g].exemplaire];
    if (!meca_->gond(grains_[g].exemplaire, x.actif->liaisons[x.actif->ouvertures[k].liaisons[0]].id, q)) return false;
    q.main = v(Vec3(in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]) * RVec3(v(tenu_.local))));
    return true;
}
bool Simulation::pris(int ex, int k) const { return meca_->pris(ex, k); }
bool Simulation::loquet(int ex, int k) const { return meca_->loquet(ex, k); }
int Simulation::fermee(int g) const { return battant(g, true); }
void Simulation::caler(int ex, int k, bool tient) { auto& a = *exemplaires_[ex].actif; meca_->caler(ex, a.liaisons[a.ouvertures[k].liaisons[0]], tient); }
const Pneu* Simulation::ecrase(int ex, int piece, V3& bas, float& e) const {
    const size_t i = rangImage(in_->images, vue_), fin = i + 1 < in_->images.size() ? in_->images[i + 1].pneus : in_->pieds.size();
    for (size_t k = 0; k < pneus_.size(); ++k) if (auto& q = pneus_[k]; q.exemplaire == ex && q.piece == piece) {
        const size_t j = in_->images[i].pneus + k; if (j >= fin || in_->pieds[j].e <= 0) return nullptr;
        bas = in_->pieds[j].bas; e = in_->pieds[j].e; return &q;
    }
    return nullptr;
}
std::vector<Roue> Simulation::roues() const {
    std::vector<Roue> r; meca_->roues(r); const size_t montees = r.size();
    for (size_t k = 0; k < pneus_.size(); ++k) {
        auto& q = pneus_[k]; const int g = exemplaires_[q.exemplaire].premierGrain + exemplaires_[q.exemplaire].actif->pieces[q.piece].morceaux[0]; if (in_->corpsDe[g] < 0) continue;
        auto t = std::find_if(r.begin(), r.begin() + montees, [&](auto& x) { return x.exemplaire == q.exemplaire && x.piece == q.piece; });
        if (t == r.begin() + montees) { r.push_back({q.exemplaire, q.piece, g, q.rayon, q.jante, false}); t = r.end() - 1; }
        t->crevee = q.fuite > 0; t->tasse = q.tasse; for (auto& x : in_->taches) if (x.pneu == int(k)) t->appui += x.c->appui();
    }
    return r;
}
bool Simulation::battre(int ex, int k, float w, float& part) { if (dUnBloc(ex)) reprendreBloc(ex); auto& a = *exemplaires_[ex].actif; return meca_->battre(ex, a.liaisons[a.ouvertures[k].liaisons[0]], w, part, a.ouvertures[k].neeOuverte()); }

void Simulation::deverrouiller(int ex, int k) {
    commencer(); if (dUnBloc(ex)) reprendreBloc(ex);
    auto& x = exemplaires_[ex];
    std::vector<char> touche(in_->corps.size(), 0);
    meca_->liberer(ex, k, [&](int a, int b) { return std::any_of(liens_.begin(), liens_.end(), [&](auto& l) { return !l.rompu && paire(l.a - x.premierGrain, l.b - x.premierGrain) == paire(a, b); }); });
    for (auto& l : liens_) if (!l.rompu && grains_[l.a].exemplaire == ex && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.b] >= 0)
        for (auto [a, b] : x.actif->ouvertures[k].verrous) if (paire(l.a - x.premierGrain, l.b - x.premierGrain) == paire(a, b)) { l.rompu = true; touche[in_->corpsDe[l.a]] = touche[in_->corpsDe[l.b]] = 1; }
    regrouper(touche);
    enregistrer();
}

void Simulation::ouvrir(int ex, int piece, float vitesse) {
    commencer(); if (dUnBloc(ex)) reprendreBloc(ex);
    auto& x = exemplaires_[ex];
    if (int k = battant(x.premierGrain + x.actif->pieces[piece].morceaux[0], false); k >= 0) {
        deverrouiller(ex, k);
        meca_->pousser(ex, x.actif->liaisons[x.actif->ouvertures[k].liaisons[0]], vitesse);
        enregistrer();
        return;
    }
    std::vector<char> touche(in_->corps.size(), 0);
    int g0 = x.premierGrain + x.actif->pieces[piece].morceaux[0];
    if (in_->corpsDe[g0] < 0) return;
    for (auto& l : liens_) if (!l.rompu && grains_[l.a].exemplaire == ex && (grains_[l.a].piece == piece) != (grains_[l.b].piece == piece) && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.b] >= 0) { l.rompu = true; touche[in_->corpsDe[l.a]] = 1; }
    regrouper(touche);
    // On la pousse vers l'extérieur : le côté où elle est par rapport au centre de l'objet.
    int c = in_->corpsDe[g0], porte = meca_->porteur(g0);
    if (porte >= 0) {
        auto& bi = in_->bi();
        Vec3 d = Vec3(bi.GetCenterOfMassPosition(in_->corps[c]) - bi.GetCenterOfMassPosition(in_->corps[porte])), axe = meca_->axe(g0);
        d = bi.GetRotation(in_->corps[porte]).Conjugated() * d;
        Vec3 n = axe.Cross(meca_->bras(g0)).NormalizedOr(Vec3::sAxisY());  // le sens où la charnière la laisse aller
        if (n.Dot(d) < 0) n = -n;
        bi.AddLinearVelocity(in_->corps[c], bi.GetRotation(in_->corps[porte]) * n * vitesse);
        bi.ActivateBody(in_->corps[porte]);
    }
    enregistrer();
}

int Simulation::ecraser(int g, V3 p, std::shared_ptr<const Type> t, float masse) {
    if (in_->corpsDe[g] < 0) return -1;
    float m0 = 0;
    for (auto& b : t->bouts) m0 += b.masse;
    float ech = std::cbrt(masse / m0);
    AABox b = in_->bi().GetTransformedShape(in_->corps[in_->corpsDe[g]]).GetWorldSpaceBounds();
    Vec3 c = (Vec3(b.GetCenter()) + v(p)) * .5f;
    return ajouter(t, {{c.GetX(), b.mMax.GetY() + .02f - t->boite.mMin.GetY() * ech, c.GetZ()}, {0, 0, 0, 1}}, ech, false, true);
}

// La force d'un poids sur ce qu'il touche est celle qui le freine. Un grain qui reçoit plus que sa matière ne supporte cède.
void Simulation::pression(const std::vector<float>& avant, double dt) {
    auto l = std::move(in_->ecoute.appuis);
    in_->ecoute.appuis.clear();
    if (!in_->ecoute.pese) return;
    auto& bi = in_->bi();
    std::vector<char> touche;
    std::vector<int> fendre;
    struct Tasse { int poids; std::vector<int> sous; float force; };
    std::vector<Tasse> tasse;
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        if (!exemplaires_[grains_[in_->membres[c][0]].exemplaire].poids) continue;
        std::vector<int> sous;
        bool sol = false;
        for (auto& x : l) {
            bool premier = x.a == in_->corps[c];
            if (!premier && x.b != in_->corps[c]) continue;
            BodyID autre = premier ? x.b : x.a;
            if (autre.IsInvalid()) { sol = true; break; }
            int k = in_->rang(autre);
            if (k < 0 || exemplaires_[grains_[in_->membres[k][0]].exemplaire].poids) continue;
            int g = in_->grain(k, premier ? x.sb : x.sa);
            if (std::find(sous.begin(), sous.end(), g) == sous.end()) sous.push_back(g);
        }
        if (sol || sous.empty()) continue;
        // why: la matière s'enfonce avant de céder ; sans cette course le moindre choc donnerait une force infinie
        float dv = std::max(0.f, bi.GetLinearVelocity(in_->corps[c]).GetY() - avant[c]);
        float force = masseCorps(int(c)) * (std::min(float(dv / dt), dv * dv / (2 * ENFONCE)) + g_);
        tasse.push_back({grains_[in_->membres[c][0]].exemplaire, sous, force});
        float f = masseCorps(int(c)) * (std::min(float(dv / dt), dv * dv / (2 * ENFONCE)) + g_) / float(sous.size());
        for (int g : sous) {
            auto& G = grains_[g];
            if (f > exemplaires_[G.exemplaire].actif->matieres[G.matiere].resistance * std::pow(G.volume, 2 / 3.f)) fendre.push_back(g);
        }
    }
    for (auto& x : tasse) tasser(x.poids, x.sous, x.force);
    if (fendre.empty()) return;
    bruitDePression(fendre);
    touche.assign(in_->corps.size(), 0);
    if (fendre.size() > 24) fendre.resize(24);
    for (int g : fendre) {
        int c = in_->corpsDe[g];
        if (c < 0) continue;
        if (in_->membres[c].size() > 1) {
            for (auto& x : liens_) if (!x.rompu && (x.a == g || x.b == g)) x.rompu = true;
            touche[c] = std::max<char>(touche[c], 1);
        } else if (grains_[g].volume > GRAIN_MINI && grains_.size() < GRAINS_MAX) {
            // Déjà seul : il se fend en deux, debout, par son milieu.
            float a = float((g * 137) % 360) * JPH_PI / 180;
            Vec3 n = bi.GetRotation(in_->corps[c]).Conjugated() * Vec3(std::cos(a), 0, std::sin(a));
            if (scinder(g, v(n), n.Dot(in_->bouts[g].centre)) >= 0) touche[c] = 2;
        }
    }
    if (std::any_of(touche.begin(), touche.end(), [](char c) { return c; })) regrouper(touche);
}

// Le sable parti d'un sac quitte la forme de ses morceaux ; ce qui reste garde tout son poids.
constexpr int AFFAISSEE = 1;  // une bosse que la toile prend en suivant son sable, refaite plus creuse à mesure
void Simulation::raboter() {
    if (in_->rabots.empty() && in_->creux.empty()) return;
    AABox autour; std::set<uint64> lesquels; auto toucher = [&](int g) { lesquels.insert(uint64(grains_[g].exemplaire)); if (const int c = in_->corpsDe[g]; c >= 0) autour.Encapsulate(in_->bi().GetTransformedShape(in_->corps[c]).GetWorldSpaceBounds()); };
    for (auto& x : in_->creux) for (int g : x.toile) toucher(g);
    for (auto& x : in_->rabots) toucher(x.g);
    for (auto& x : std::exchange(in_->creux, {})) {
        std::set<int> pieces; for (int g : x.toile) if (in_->corpsDe[g] >= 0) pieces.insert(grains_[g].piece);
        for (int p : pieces) {
            const int ex = grains_[x.toile.front()].exemplaire; Marque m{0, ex, p, Cede::Bosse, x.p, x.n}; m.rayon = x.rayon; m.creux = x.creux; m.longueur = x.epais; m.branches = AFFAISSEE;
            for (size_t i = 0; i < marques_.size(); ++i) if (auto& a = marques_[i]; a.genre == Cede::Bosse && a.branches == AFFAISSEE && a.exemplaire == ex && a.piece == p) m.remplace = int(i);
            marquer(m); if (m.remplace >= 0) marques_.back().graine = marques_[m.remplace].graine;  // le même pli s'approfondit
            reformer(ex, p, x.p, 1.3f * x.rayon);
        }
    }
    std::vector<char> touche(in_->corps.size(), 0);
    for (auto& x : std::exchange(in_->rabots, {})) {
        const int c = in_->corpsDe[x.g]; if (c < 0) { feu_->rabote(x.g, x.g, -1); continue; }
        int parti = x.g, reste = -1; const float kg = grains_[x.g].masse;
        if (v(x.n).LengthSq() > 0) {
            parti = scinder(x.g, x.n, x.d); if (parti < 0) { feu_->rabote(x.g, -1, x.g); continue; }
            reste = parti + 1; grains_[reste].masse = in_->bouts[reste].masse = kg; in_->alleges.resize(grains_.size(), 0); in_->alleges[reste] = 1;
        }
        in_->corpsDe[parti] = -1; touche[c] = 2; feu_->rabote(x.g, parti, reste);
    }
    if (std::any_of(touche.begin(), touche.end(), [](char c) { return c; })) regrouper(touche);
    // why: Jolt laisse dormir ce qui reposait sur une forme qui change ; les sacs du dessus restaient en l'air
    if (autour.IsValid()) { autour.ExpandBy(Vec3::sReplicate(.02f)); in_->bi().ActivateBodiesInAABox(autour, {}, {}); }
    // why: un joule dû par tout le mur (`dettes`) se prenait sur le seul sac qui pouvait encore tomber, un pas après l'autre : réveillé, plus rien sous lui, il restait en l'air. Ce qu'ils devaient tenait aux appuis qui viennent de partir.
    std::erase_if(in_->dettes, [&](auto& x) { return in_->rang(x.first) < 0 || lesquels.count(in_->bi().GetUserData(x.first)); });
}

void Simulation::effacer(int g, Part part, bool tous) {
    if (grains_[g].segment()) part = Part::Objet;
    if (in_->corpsDe[g] < 0) return;
    int ex = grains_[g].exemplaire, piece = grains_[g].piece;
    std::vector<int> l;
    for (size_t i = 0; i < grains_.size(); ++i)
        if (in_->corpsDe[i] >= 0 && grains_[i].exemplaire == ex && (part != Part::Piece || grains_[i].piece == piece) && (part != Part::Morceau || int(i) == g)) l.push_back(int(i));
    effacer(l, tous);
    if (part == Part::Objet && ex) exemplaires_[ex].scene = false;  // le premier objet revient toujours avec « Remettre »
}
void Simulation::effacer(const std::vector<int>& grains, bool tous) {
    commencer();
    std::vector<char> touche(in_->corps.size(), 0);
    std::set<int> personnages;
    for (int i : grains) if (grains_[i].segment()) personnages.insert(grains_[i].exemplaire);
    auto enlever = [&](int i) {
        int c = in_->corpsDe[i];
        if (c < 0) return;
        RMat44 m = in_->bi().GetWorldTransform(in_->corps[c]);
        Quat q = m.GetQuaternion();
        absents_.push_back({i, {v(Vec3(m.GetTranslation())), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}}});
        touche[c] = 2;
        in_->corpsDe[i] = -1;
    };
    for (int i : grains) enlever(i);
    // Une sélection du champ peut ne contenir qu'un segment.
    if (!personnages.empty()) for (size_t i = 0; i < grains_.size(); ++i)
        if (personnages.count(grains_[i].exemplaire)) enlever(int(i));
    // why: ce qui reposait dessus doit retomber
    AABox zone(Vec3::sReplicate(-1000), Vec3::sReplicate(1000));
    if (tous) in_->bi().ActivateBodiesInAABox(zone, {}, {});
    regrouper(touche);
    feu_->denuder(grains);
    installer(); enregistrer();
}

void Simulation::chasser(const std::vector<int>& grains) {
    effacer(grains);
    std::set<int> l; for (int g : grains) l.insert(grains_[g].exemplaire);
    std::erase_if(absents_, [&](auto& x) { return l.count(grains_[x.grain].exemplaire); });
}
void Simulation::revenir() {
    if (absents_.empty()) return;
    commencer();
    auto l = std::move(absents_);
    absents_.clear();
    std::vector<char> touche(in_->corps.size(), 0);
    std::vector<char> attend(grains_.size(), 0);
    for (auto& x : l) attend[x.grain] = 1;
    size_t reste = l.size();
    auto& bi = in_->bi();
    while (reste) {
        bool avance = false;
        for (auto& x : l) {
            if (!attend[x.grain]) continue;
            // Il se recolle au bout d'objet auquel il tenait le plus.
            std::vector<std::pair<int, float>> voisins;
            for (auto& k : liens_) {
                if (k.rompu || (k.a != x.grain && k.b != x.grain)) continue;
                int c = in_->corpsDe[k.a == x.grain ? k.b : k.a];
                if (c < 0) continue;
                auto it = std::find_if(voisins.begin(), voisins.end(), [&](auto& v) { return v.first == c; });
                if (it == voisins.end()) voisins.push_back({c, k.aire}); else it->second += k.aire;
            }
            if (voisins.empty()) continue;
            int c = std::max_element(voisins.begin(), voisins.end(), [](auto& a, auto& b) { return a.second < b.second; })->first;
            in_->corpsDe[x.grain] = c; touche[c] = 2; attend[x.grain] = 0; --reste; avance = true;
        }
        if (avance) continue;
        // Plus personne à qui se recoller : il réapparaît là où il était, et les suivants s'y accrochent.
        for (auto& x : l) if (attend[x.grain]) {
            in_->corpsDe[x.grain] = int(in_->corps.size()); attend[x.grain] = 0; --reste;
            RVec3 p(v(x.pose.p)); Quat q(x.pose.q[0], x.pose.q[1], x.pose.q[2], x.pose.q[3]);
            // Ce qui tient par une charnière ou un moyeu revient contre ce qui le porte, où que ce soit allé.
            if (int k = meca_->porteur(x.grain); k >= 0) { p = bi.GetPosition(in_->corps[k]); q = bi.GetRotation(in_->corps[k]); }
            in_->corps.push_back(creer(bi, grains_, in_->bouts, {x.grain}, grains_[x.grain].exemplaire, p, q, true));
            in_->membres.push_back({x.grain}); touche.push_back(2);
            break;
        }
    }
    for (auto& k : liens_) if (!k.rompu && in_->corpsDe[k.a] >= 0 && in_->corpsDe[k.b] >= 0 && in_->corpsDe[k.a] != in_->corpsDe[k.b]) k.rompu = true;
    for (auto& x : l) exemplaires_[grains_[x.grain].exemplaire].scene = !exemplaires_[grains_[x.grain].exemplaire].poids;
    regrouper(touche);
    enregistrer();
}

void Simulation::gravite(float g) {
    feu_->gravite(g);
    if (g == g_) return;
    commencer();
    g_ = milieu_.pesanteur = g;
    in_->monde.SetGravity(Vec3(0, -g, 0));
    for (auto id : in_->corps) in_->bi().ActivateBody(id);
}

V3 Simulation::centre(int g) const {
    int mieux = -1; float m = -1;
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        if (grains_[in_->membres[c][0]].exemplaire != grains_[g].exemplaire) continue;
        float x = masseCorps(int(c));
        if (x > m) { m = x; mieux = int(c); }
    }
    return mieux < 0 ? grains_[g].centre : v(Vec3(in_->monde.GetBodyInterfaceNoLock().GetCenterOfMassPosition(in_->corps[mieux])));
}
V3 Simulation::milieu(int g, V3 oo, V3 dd) const {
    Vec3 o = v(oo), d = v(dd).Normalized();
    float lo = 1e9f, hi = -1e9f;
    int c = in_->corpsDe[g];
    if (c < 0) return oo;
    RMat44 inv = in_->monde.GetBodyInterfaceNoLock().GetWorldTransform(in_->corps[c]).InversedRotationTranslation();
    for (int i : in_->membres[c]) {
        Vec3 a = Vec3(inv * RVec3(o)) - in_->bouts[i].centre, l = inv.Multiply3x3(d) * 100;
        RayCastResult x, y;
        if (!in_->bouts[i].coque->CastRay(RayCast{a, l}, SubShapeIDCreator(), x) || !in_->bouts[i].coque->CastRay(RayCast{a + l, -l}, SubShapeIDCreator(), y)) continue;
        lo = std::min(lo, x.mFraction * 100); hi = std::max(hi, (1 - y.mFraction) * 100);
    }
    return v(o + d * (.5f * (lo + hi)));
}

// MARK: pour un script
int Simulation::corps(int g) const { return in_->corpsDe[g]; }
std::vector<int> Simulation::ensembles() const {
    std::vector<int> de(in_->corps.size(), -1), t(grains_.size(), -1);
    for (size_t i = 0; i < t.size(); ++i) if (int c = in_->corpsDe[i]; c >= 0) {
        if (de[c] < 0) { de[c] = c; for (int x : meca_->ensemble(c)) if (size_t(x) < de.size()) de[x] = c; }
        t[i] = de[c];
    }
    return t;
}
const std::vector<int>& Simulation::membres(int c) const { return in_->membres[c]; }
constexpr float REGARD = 2000;  // m : jusqu'où un regard porte ; dans une lunette, une cible est à des centaines de mètres
int Simulation::toucher(const std::vector<int>& grains, V3 o, V3 d, float& dist) const {
    int mieux = -1;
    dist = 1e9f;
    for (int g : grains) {
        if (in_->corpsDe[g] < 0) continue;
        RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]).InversedRotationTranslation();
        RayCastResult r;
        if (in_->bouts[g].coque->CastRay(RayCast{Vec3(inv * RVec3(v(o))) - in_->bouts[g].centre, inv.Multiply3x3(v(d)) * REGARD}, SubShapeIDCreator(), r) && r.mFraction * REGARD < dist) { dist = r.mFraction * REGARD; mieux = g; }
    }
    return mieux;
}
V3 Simulation::positionTete(int g) const {
    if (in_->corpsDe[g] < 0 && grains_[g].segment()) {  // un segment ouvert est là où est son plus gros morceau
        // why: un mort ouvert en morceaux se relisait en entier à chaque regard porté sur sa tête, pour chaque balle en l'air : un huitième du calcul d'une fusillade.
        std::lock_guard tient(in_->verrouGros); auto& su = in_->gros[g];
        if (su.first == grains_.size() && su.second >= 0 && in_->corpsDe[su.second] >= 0) return v(in_->position(su.second));
        std::vector<char> sien(grains_.size(), 0); sien[g] = 1; int gros = -1;
        for (int h = g + 1; h < int(grains_.size()); ++h) if (grains_[h].parent >= 0 && sien[grains_[h].parent]) { sien[h] = 1; if (in_->corpsDe[h] >= 0 && (gros < 0 || grains_[h].masse > grains_[gros].masse)) gros = h; }
        su = {grains_.size(), gros}; if (gros >= 0) g = gros;
    }
    return in_->corpsDe[g] < 0 ? grains_[g].centre : v(in_->position(g));
}
V3 Simulation::vitesseTete(int g) const { return in_->corpsDe[g] < 0 ? V3{} : v(in_->bi().GetPointVelocity(in_->corps[in_->corpsDe[g]], RVec3(in_->position(g)))); }
void Simulation::bornes(int g, V3& bas, V3& haut) const {
    if (in_->corpsDe[g] < 0) return;
    RMat44 m = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]);
    AABox b;
    for (auto& p : in_->bouts[g].points) b.Encapsulate(Vec3(m * RVec3(p)));
    bas = v(b.mMin); haut = v(b.mMax);
}
static std::vector<int> distincts(const std::vector<int>& grains, const std::vector<int>& corpsDe) {
    std::vector<int> l;
    for (int g : grains) if (corpsDe[g] >= 0) l.push_back(corpsDe[g]);
    std::sort(l.begin(), l.end()); l.erase(std::unique(l.begin(), l.end()), l.end());
    return l;
}
void Simulation::elan(const std::vector<int>& grains, V3 vit, V3 tours, bool remplace) {
    commencer(); reprendreBlocs(grains);
    auto& bi = in_->bi();
    for (int c : distincts(grains, in_->corpsDe)) {
        BodyID id = in_->corps[c];
        Vec3 a = remplace ? Vec3::sZero() : bi.GetLinearVelocity(id), w = remplace ? Vec3::sZero() : bi.GetAngularVelocity(id);
        bi.ActivateBody(id);
        bi.SetLinearAndAngularVelocity(id, a + v(vit), w + v(tours));
    }
}
// Une lunette d'arme. L'axe est celui où coulisse le verrou, donc celui du canon ; le centre des verres est celui de leur matière.
bool Simulation::visee(int ex, Visee& q) const {
    if (ex < 0 || size_t(ex) >= exemplaires_.size()) return false;
    const auto& E = exemplaires_[ex]; const Actif& a = *E.actif;
    int verre = -1; q.canon = -1;
    Vec3 c = Vec3::sZero(), k = Vec3::sZero(), u = Vec3::sZero(); float mc = 0, mk = 0, loin = -1e9f, bout = -1e9f;
    for (auto& l : a.liaisons) if (l.id == "recul") u = v(l.axe).NormalizedOr(u);
    if (u.IsNearZero()) return false;
    auto est = [&](size_t i, const char* n) { return a.pieces[a.morceaux[i].piece].id == n; };
    for (size_t i = 0; i < a.morceaux.size(); ++i) {
        const auto& m = a.morceaux[i];
        if (est(i, "oculaire")) { c += v(m.centre) * m.masse; mc += m.masse; }
        if (est(i, "canon")) { k += v(m.centre) * m.masse; mk += m.masse; }
    }
    if (mc <= 0 || mk <= 0) return false;
    const float e = E.echelle; c *= e / mc; k *= e / mk; if (u.Dot(k - c) < 0) u = -u;
    float grand = 0;
    for (size_t i = 0; i < a.morceaux.size(); ++i) {
        const int g = E.premierGrain + int(i); const bool tube = est(i, "tube") || est(i, "objectif"), canon = est(i, "canon");
        if ((!tube && !canon) || in_->corpsDe[g] < 0) continue;
        for (auto& p : in_->bouts[g].points) (tube ? loin : bout) = std::max(tube ? loin : bout, u.Dot(p - (tube ? c : k)));
        if (tube) verre = g;
        if (canon && a.morceaux[i].masse > grand) { grand = a.morceaux[i].masse; q.canon = g; }
    }
    if (verre < 0 || q.canon < 0) return false;
    const Pose V = pose(verre), C = pose(q.canon); const Vec3 h = c - k - u * u.Dot(c - k);
    q.oeil = placer(V, v(c + u * loin)); q.avant = tourner(C, v(u)); q.bouche = placer(C, v(k + u * bout));
    q.haut = tourner(C, v(h.NormalizedOr(Vec3::sAxisY()))); q.sousLunette = h.Length();
    return true;
}
// L'élan que la balle et les gaz emportent, rendu au canon d'où ils partent.
// why: la poussée dure une milliseconde, moins qu'un pas : elle est rendue d'un coup
void Simulation::reculer(int canon, V3 bouche, V3 vers, float elan) {
    const int c = in_->corpsDe[canon];
    if (c < 0) return;
    const Vec3 p = v(vers).NormalizedOr(Vec3::sZero()) * -elan;
    in_->bi().AddImpulse(in_->corps[c], p, RVec3(v(bouche)));
    meca_->reculer(canon, v(bouche), p);
}
// Le feu à la bouche. Tout se lit dans l'arme : l'axe et la longueur de son canon, la pièce vissée au bout ; et dans sa cartouche : ce que ses gaz emportent.
// L'âme d'un canon : son vrai axe, d'un bout du tube à l'autre, et le milieu de son bout avant, dans le repère du morceau. Une arme peut être posée de travers dans sa fiche.
static bool lireAme(const std::vector<Vec3>& points, Vec3& u, Vec3& b) {
    if (points.size() < 4) return false;
    for (int tour = 0; tour < 3; ++tour) {
        float x0 = 1e9f, x1 = -1e9f; for (auto& q : points) { x0 = std::min(x0, u.Dot(q)); x1 = std::max(x1, u.Dot(q)); }
        AABox A, B; const float part = .12f * (x1 - x0); for (auto& q : points) { if (u.Dot(q) < x0 + part) A.Encapsulate(q); if (u.Dot(q) > x1 - part) B.Encapsulate(q); }
        b = B.GetCenter(); u = (b - A.GetCenter()).NormalizedOr(u);
    }
    return true;
}
std::vector<Vec3> Simulation::Interne::canon(const Simulation& s, int canon) const {  // un long canon est fait de plusieurs morceaux
    std::vector<Vec3> l; const auto& E = s.exemplaires_[s.grains_[canon].exemplaire];
    for (size_t i = 0; i < E.actif->morceaux.size(); ++i) if (const int g = E.premierGrain + int(i); E.actif->morceaux[i].piece == s.grains_[canon].piece && corpsDe[g] == corpsDe[canon]) l.insert(l.end(), bouts[g].points.begin(), bouts[g].points.end());
    return l;
}
bool Simulation::ame(int canon, V3 vers, V3& bout, V3& axe) const {
    if (canon < 0 || in_->corpsDe[canon] < 0) return false;
    const Pose P = pose(canon); Vec3 b, u = Quat(P.q[0], P.q[1], P.q[2], P.q[3]).Conjugated() * v(vers).NormalizedOr(Vec3::sAxisX());
    if (!lireAme(in_->canon(*this, canon), u, b)) return false;
    bout = placer(P, v(b)); axe = tourner(P, v(u)); return true;
}
float Simulation::flamber(int canon, V3 vers, const Projectile& pr, int plombs) {
    if (canon < 0 || in_->corpsDe[canon] < 0) return 0;
    const auto& E = exemplaires_[grains_[canon].exemplaire]; const Pose P = pose(canon); const std::vector<Vec3> points = in_->canon(*this, canon);
    Vec3 b, u = Quat(P.q[0], P.q[1], P.q[2], P.q[3]).Conjugated() * v(vers).NormalizedOr(Vec3::sAxisX()); if (!lireAme(points, u, b)) return 0;
    float x0, x1;
    x0 = x1 = 0; for (auto& q : points) { x0 = std::min(x0, u.Dot(q - b)); x1 = std::max(x1, u.Dot(q - b)); }
    const float L = x1 - x0, ame = .5f * pr.calibre * (plombs > 1 ? .75f * std::sqrt(float(plombs)) : 1); float bout = x1, embout = 0;
    const bool tube = pr.charge > 0;  // un tube ouvert derrière : le moteur y a brûlé, ses gaz sortent à l'opposé
    // Ce que porte la bouche : des pièces rondes, sur le même axe, l'une au bout de l'autre. Ce qui en dépasse le canon est un cache-flamme.
    struct Rond { float m = 1e9f, M = -1e9f, r = 0; AABox boite; }; std::map<int, Rond> ronds;
    if (!tube) for (size_t i = 0; i < E.actif->morceaux.size(); ++i) if (const int g = E.premierGrain + int(i), p = E.actif->morceaux[i].piece; p != grains_[canon].piece && in_->corpsDe[g] >= 0)
        for (auto& q : in_->bouts[g].points) { auto& R = ronds[p]; const Vec3 e = q - b; const float x = u.Dot(e); R.m = std::min(R.m, x); R.M = std::max(R.M, x); R.r = std::max(R.r, (e - u * x).Length()); R.boite.Encapsulate(e - u * x); }
    std::erase_if(ronds, [](auto& x) { return x.second.r > .035f || x.second.boite.GetCenter().Length() > .006f; });
    for (bool encore = true; encore;) { encore = false; for (auto& [_, R] : ronds) if (R.M > bout + 1e-4f && R.m < bout + .025f) { if (R.m < bout + .006f && bout - x1 - embout < 1e-4f) embout = R.M - x1; bout = R.M; encore = true; } }
    if (embout < 1.5f * pr.calibre) embout = 0;
    auto naitre = [&](Vec3 lieu, Vec3 sens, float J, float force, float rayon, int jets, uint32_t rang) {
        Depart d{}; d.t0 = tete_; d.p = placer(P, v(lieu)); d.axe = tourner(P, v(sens)); d.energie = J; d.ame = rayon; d.jets = jets; d.graine = uint32_t(tirs_.size()) * 7919u + uint32_t(canon) * 31u + rang * 104729u + 17u;
        // La flamme grandit comme la racine cubique de l'énergie. Un canon court lâche des gaz qui brûlaient encore ; un cache-flamme les disperse. Coefficients : estimations, sur photos.
        d.longueur = .034f * std::cbrt(J) * force * (jets ? .8f : 1); d.large = d.longueur * (jets ? .15f : .18f); debris_->flamber(d, milieu_);
    };
    if (tube) {
        const float J = .5f * pr.masse * pr.vitesse * 1000;  // l'élan de la roquette, rendu en gaz à un kilomètre par seconde
        naitre(b + u * x0, -u, J, 1.1f, .5f * pr.calibre, 0, 1); naitre(b + u * x1, u, J / 60, 1, .5f * pr.calibre, 0, 0); return J;
    }
    const float J = std::max(1.f, plombs * (pr.elanGaz > 0 ? .85f * pr.elanGaz * pr.vitesse : .5f * pr.energie()));  // les gaz sortent 1,7 fois plus vite que la balle
    naitre(b + u * bout, u, J, std::clamp(.045f * std::cbrt(J) / std::max(L, .01f), .8f, 1.35f), ame, embout > 0 ? std::clamp(int(std::lround(embout / .013f)), 3, 5) : 0, 0);
    return J;
}
void Simulation::detacher(const std::vector<int>& grains) {
    commencer(); reprendreBlocs(grains);
    std::vector<char> dedans(grains_.size(), 0), touche(in_->corps.size(), 0);
    in_->demonte.resize(grains_.size(), 0);
    for (int g : grains) dedans[g] = in_->demonte[g] = 1;
    std::vector<int> cedes;
    for (auto& l : liens_) {
        if (l.rompu || dedans[l.a] == dedans[l.b] || in_->corpsDe[l.a] < 0 || in_->corpsDe[l.b] < 0) continue;
        l.rompu = true; touche[in_->corpsDe[l.a]] = 1; cedes.push_back(int(&l - liens_.data()));
    }
    meca_->detacher(dedans);
    regrouper(touche);
    bruitDeCasse(cedes);
    enregistrer();
}
void Simulation::reposer(int ex) {
    auto& bi = in_->bi(); for (size_t g = size_t(exemplaires_[size_t(ex)].premierGrain); g < grains_.size(); ++g) if (grains_[g].exemplaire == ex && in_->corpsDe[g] >= 0)
        if (const BodyID id = in_->corps[size_t(in_->corpsDe[g])]; bi.IsActive(id)) bi.SetLinearAndAngularVelocity(id, Vec3::sZero(), Vec3::sZero()), bi.DeactivateBody(id);
}
void Simulation::deplacer(const std::vector<int>& grains, V3 d, const Pose& tour, bool tous) {
    commencer(); reprendreBlocs(grains);
    auto& bi = in_->bi();
    for (int c : distincts(grains, in_->corpsDe)) {
        deraciner(c);
        BodyID id = in_->corps[c];
        const Quat q(tour.q[0], tour.q[1], tour.q[2], tour.q[3]); const RVec3 pivot(v(tour.p));
        if (q != Quat::sIdentity()) bi.SetPositionAndRotation(id, pivot + q * Vec3(bi.GetPosition(id) - pivot) + v(d), (q * bi.GetRotation(id)).Normalized(), EActivation::Activate);
        else bi.SetPosition(id, bi.GetPosition(id) + v(d), EActivation::Activate);
        tissu_->emporter(c, Vec3(pivot) + v(d) - q * Vec3(pivot), q);
        bi.SetLinearAndAngularVelocity(id, Vec3::sZero(), Vec3::sZero());
    }
    // why: ce qui reposait dessus doit retomber
    if (tous) bi.ActivateBodiesInAABox(AABox(Vec3::sReplicate(-1000), Vec3::sReplicate(1000)), {}, {});
    enregistrer();
}

// MARK: le temps
// why: sans balayage continu, un corps qui avance de plus que sa demi-épaisseur en un pas passe à travers le sol ou un autre objet sans choc.
// Les éclats de moins de 3 cm n'y comptent pas : ils ne cassent plus rien et coûteraient cher.
// why: un culbuteur de cent soixante grammes qui bat sur son axe entre ses butées faisait calculer quatre fois plus de pas à six cents morceaux, une seconde durant. Dans un objet qui éclate, ce qu'une attache retient
// ne bat pas plus vite qu'un pas ne peut le suivre : l'excès part en frottement dans l'attache, l'élan passe à ce qui le porte.
void Simulation::brider(double dt) {
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
    static thread_local Mecanique::Portes portes; meca_->portes(portes);
    for (auto id : in_->corps) {
        Body* c = verrou.TryGetBody(id); if (!c || !c->IsActive() || c->GetObjectLayer() < EPARS) continue;
        const BodyID* porteur = Mecanique::porteur(portes, id); if (!porteur) continue;
        Body* k = verrou.TryGetBody(*porteur); if (!k || !k->IsDynamic()) continue;
        const Vec3 t = in_->taille(*c), v = k->GetPointVelocity(c->GetCenterOfMassPosition()), w = k->GetAngularVelocity(), dv = c->GetLinearVelocity() - v, dw = c->GetAngularVelocity() - w;
        const float n = (dv.Length() + .5f * t.ReduceMax() * dw.Length()) * float(dt) / std::max(.5f * t.ReduceMin(), .015f); if (n <= 1) continue;
        // why: la pièce suivait la rotation de ce qui la porte sans que lui la paie ; dans une boîte de vitesses qui culbute, chaque pas donnait de l'élan, et une jeep soufflée gagnait cent trente mille joules en deux centièmes de seconde.
        // Les deux échanges sont donc deux chocs mous, au même point et de même couple des deux côtés : ils ne font que perdre.
        const bool vif = k->IsActive(); const float part = 1 - 1 / n; const RVec3 p = c->GetCenterOfMassPosition();
        if (const float d = dv.Length(); d > 0) {
            const Vec3 u = dv / d, r = Vec3(p - k->GetCenterOfMassPosition()).Cross(u); const Vec3 J = u * (part * d / (c->GetMotionProperties()->GetInverseMass() + (vif ? k->GetMotionProperties()->GetInverseMass() + r.Dot(k->GetInverseInertia().Multiply3x3(r)) : 0)));
            c->AddImpulse(-J); if (vif) k->AddImpulse(J, p);
        }
        const Vec3 ecart = c->GetAngularVelocity() - k->GetAngularVelocity();
        if (const float d = ecart.Length(); d > 0) {
            const Vec3 u = ecart / d, L = u * (part * d / (u.Dot(c->GetInverseInertia().Multiply3x3(u)) + (vif ? u.Dot(k->GetInverseInertia().Multiply3x3(u)) : 0)));
            c->AddAngularImpulse(-L); if (vif) k->AddAngularImpulse(L);
        }
    }
}
int Simulation::decoupe(double dt) const {
    const double borne = menage_.recoupes; const bool plein = borne >= RECOUPES;
    bool part = false; for (auto& [_, e] : in_->epars) part |= !e.parti;  // le seul pas où un objet soufflé se partage l'élan
    if (part && plein) return RECOUPES;
    // why: ce qui traverse, c'est l'écart de vitesse entre deux corps, pas leur vitesse : quatre cents débris qui s'envolent ensemble ne se traversent pas, et pourtant ils faisaient calculer seize pas au lieu de huit.
    // Le sol n'y compte pas : c'est un demi-espace, toucherLeSol y ramène ce qui s'y enfonce.
    struct Paires final : CollideShapeBodyCollector {
        const PhysicsSystem* monde; const Body* moi; AABox boite; float e, dt; bool vole, lourd = false; double n = 1, tous = RECOUPES; const std::vector<int>* menes = nullptr;  // tous : au plus, sauf contre un vivant
        void AddHit(const BodyID& id) override {
            const Body* k = id == moi->GetID() ? nullptr : monde->GetBodyLockInterfaceNoLock().TryGetBody(id); if (!k || k->IsStatic()) return;
            if ((vole || lourd) && k->GetUserData() == moi->GetUserData()) return;  // deux débris du même objet se croisent en plein vol sans que l'œil le voie
            const Vec3 d = (moi->GetLinearVelocity() - k->GetLinearVelocity()) * dt; double x = d.Length() / e; if (x <= n) return;
            if (const uint64 o = k->GetUserData(); x > tous && !(menes && o < menes->size() && (*menes)[o])) { x = tous; if (x <= n) return; }
            AABox b = k->GetWorldSpaceBounds(); b.ExpandBy(boite.GetExtent() + Vec3::sReplicate(.01f));  // l'autre grossi de moi : mon centre l'atteint-il pendant ce pas ?
            if (b.Contains(boite.GetCenter()) || RayAABox(boite.GetCenter(), RayInvDirection(d), b.mMin, b.mMax) <= 1) n = x;
        }
    } l;
    std::vector<AABox> objets;  // en plein vol, la place de chaque objet, tous ses morceaux compris
    if (!plein) { l.tous = borne; l.menes = &in_->ecoute.menes; if (part) l.n = borne; }
    // why: les mains d'un mort contre ses jambes, ou ses pieds contre un banc, coupaient chaque pas en deux tant qu'il ballottait. Trop lourde, la scène ne se recoupe que pour ce qui est assez gros pour qu'on le voie traverser.
    l.lourd = serre_ > 1; const float mince = l.lourd ? .05f : .015f;
    l.monde = &in_->monde; l.dt = float(dt); l.vole = in_->vole(); float vite = 0; std::vector<std::pair<const Body*, float>> vifs;
    static thread_local Mecanique::Portes portes; meca_->portes(portes);  // why: demandé corps par corps, chacun relisait les trois cents liaisons d'un camion
    for (auto id : in_->corps) {
        const Body* c = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id); if (!c) continue;
        if (l.vole) { const uint64 o = c->GetUserData(); if (objets.size() <= o) objets.resize(o + 1); objets[o].Encapsulate(c->GetWorldSpaceBounds()); }
        if (!c->IsActive() || !c->IsDynamic()) continue;
        const float v = c->GetLinearVelocity().Length(), e = .5f * in_->taille(*c).ReduceMin(); vite = std::max(vite, v);
        if (e >= mince && !Mecanique::porteur(portes, id)) vifs.push_back({c, e});  // un arbre ou une portière suit ce qui le porte, qui est épais
    }
    for (auto [c, e] : vifs) {
        const float v = c->GetLinearVelocity().Length(); if ((v + vite) * l.dt <= e * l.n) continue;  // même face au plus vif, rien de plus à craindre
        l.moi = c; l.e = e; l.boite = c->GetWorldSpaceBounds();
        AABox b = l.boite, f = b; f.Translate(c->GetLinearVelocity() * l.dt); b.Encapsulate(f); b.ExpandBy(Vec3::sReplicate(vite * l.dt + .01f));
        // why: chaque débris d'un camion soufflé relisait tous ses frères pour n'en retenir aucun ; seul compte un autre objet à sa portée
        if (l.vole) { bool seul = true; for (size_t o = 0; o < objets.size() && seul; ++o) seul = o == c->GetUserData() || !objets[o].Overlaps(b); if (seul) continue; }
        in_->monde.GetBroadPhaseQuery().CollideAABox(b, l, {}, in_->monde.GetDefaultLayerFilter(c->GetObjectLayer()));
    }
    return int(std::ceil(std::min(l.n, double(RECOUPES)) - 1e-6));
}
// L'essence et l'eau d'une machine percée tombent au sol comme celles d'un bidon.
void Simulation::couler(double dt) {
    if ((in_->fuite += dt) < 1 / 60. - 1e-9) return;
    if (auto* i = meca_->image(tete_)) for (auto& [ex, f] : i->fuites) if (!f.vapeur && in_->corpsDe[f.grain] >= 0) {
        RMat44 m = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[f.grain]]);
        feu_->verser(v(Vec3(m * RVec3(f.lieu))), v(m.Multiply3x3(f.sens * f.vitesse)), f.debit * float(in_->fuite), f.eau ? "eau" : "essence");
    }
    in_->fuite = 0;
}
// Le feu au sol brûle l'herbe : seules les cases plus brûlées qu'avant lui sont rendues. L'essence roussit la sienne, le front du brûlis laisse la sienne derrière lui.
void Simulation::roussir() {
    if (!herbe_.pousse()) return;
    { std::vector<DalleBrulis> l; if (feu_->brulis().vivant()) feu_->brulis().herbe(tete_, l); constexpr int C = DalleBrulis::COTE; constexpr float P = DalleBrulis::PAS;
      for (auto& d : l) { auto& [numero, vu] = in_->brule[int64_t(d.x) << 32 | uint32_t(d.z)]; if (numero == d.numero) continue; numero = d.numero; if (vu.empty()) vu.assign(size_t(C) * C, 0);
        for (int i = 0; i < C * C; ++i) { const uint8_t r = d.cases[i].charbon; if (r < vu[i] + 40 && !(r == 255 && vu[i] < 255)) continue; vu[i] = r; herbe_.roussir({(d.x * C + i % C + .5f) * P, 0, (d.z * C + i / C + .5f) * P}, .9f * P, r / 255.f); } } }
    auto* k = feu_->flaque(tete_); if (!k || k->t == in_->carte) return;
    constexpr int N = Flaque::N; in_->carte = k->t;
    if (in_->roux.empty() || in_->coin != k->coin) { in_->roux.assign(size_t(N) * N, 0); in_->coin = k->coin; }
    for (int y = 0; y < k->h; ++y) for (int x = 0; x < k->l; ++x) {
        uint8_t r = k->cases[(size_t(y) * k->l + x) * 4 + 2]; auto& a = in_->roux[size_t(y + k->y0) * N + x + k->x0];
        if (r < a + 12) continue;
        a = r; herbe_.roussir({k->coin[0] + (x + k->x0 + .5f) * Flaque::pas, 0, k->coin[2] + (y + k->y0 + .5f) * Flaque::pas}, .9f * Flaque::pas, r / 255.f);
    }
}
void Simulation::pas(double dt) { pousser(dt); suite(); }
// Première moitié d'un pas : les forces, puis Jolt. `suite` fait la seconde, tout de suite ou à l'image d'après ; un geste la finit d'abord.
void Simulation::pousser(double dt) {
    auto t = std::chrono::steady_clock::now();
    if (!in_->ecoute.heurtes.empty()) heurterMenes();
    if (!in_->ecoute.cognes.empty()) { auto l = std::exchange(in_->ecoute.cognes, {}); std::sort(l.begin(), l.end()); l.erase(std::unique(l.begin(), l.end()), l.end()); for (int ex : l) reprendreBloc(ex); }
    if (!in_->blocs.empty() && tenu_.grain >= 0) reprendreBlocs({tenu_.grain});
    tirerSurLaMain(dt);
    in_->avait.assign(in_->corps.size(), 0);  // avant qu'un pneu ne touche : l'air qu'il écrase est pris sur sa course
    for (size_t i = 0; i < in_->corps.size(); ++i) if (auto* c = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(in_->corps[i]); c && c->IsDynamic()) in_->avait[i] = in_->porte(*c, dtAvant_) + in_->soutenu(*c, dtAvant_);
    if (!in_->dettes.empty()) for (size_t i = 0; i < in_->corps.size(); ++i) if (auto x = in_->dettes.find(in_->corps[i]); x != in_->dettes.end()) in_->avait[i] -= x->second;
    in_->reserves(*meca_, dtAvant_, [&](int a, int, double u) { in_->avait[a] += u; });
    gonfler(dt);
    ecraser(dt);
    auto& vitesses = moitie_.vitesses; vitesses.clear();
    in_->ecoute.appuis.clear();
    if (in_->ecoute.pese) for (auto id : in_->corps) vitesses.push_back(in_->bi().GetLinearVelocity(id).GetY());
    // why: Jolt repart des poussées du pas d'avant, multipliées par le rapport des durées ; après un choc découpé fin, le mur recevait quatre fois une poussée déjà rendue.
    // Même à durée égale, la poussée d'un choc rejouée à travers des pièces articulées relance un assemblage plus vite qu'il n'est arrivé.
    // Un corps qui tombe sans muscles de même : la tête qui frappe le sol en repartait avec trente joules de trop.
    in_->elanGarde(dt <= dtAvant_ * 1.001 && tete_ >= in_->heurte + 1 / 60. && !(dt < .99 * PAS && meca_->tombe()));
    in_->ressort.assign(in_->corps.size(), 0); in_->tendus.clear(); in_->reserves(*meca_, dtAvant_, [&](int a, int b, double) { in_->ressort[a] = in_->ressort[b] = 1; in_->tendus.push_back({a, b}); });
    // why: une vitesse est au milieu de deux positions ; quand un choc raccourcit le pas puis le rallonge, le poids agit de l'un à l'autre milieu, sinon tout ce qui tombe y gagne.
    const Vec3 poids = in_->monde.GetGravity() * float(dt);  // celui du pas n'est pas du choc
    if (const Vec3 ecart = in_->monde.GetGravity() * float(.5 * (dtAvant_ - dt)); dtAvant_ != dt && dtAvant_ > 0) for (auto id : in_->corps) if (in_->bi().IsActive(id)) in_->bi().AddLinearVelocity(id, ecart);
    dtAvant_ = dt;
    in_->partis.clear(); in_->poses.clear(); for (auto id : in_->corps) in_->poses.push_back({in_->bi().GetPosition(id), in_->bi().GetRotation(id)});
    for (auto id : in_->corps) in_->partis.push_back({in_->bi().GetLinearVelocity(id) + (in_->bi().IsActive(id) ? poids : Vec3::sZero()), in_->bi().GetAngularVelocity(id)});
    meca_->main(tenu_.grain < 0 ? -1 : in_->corpsDe[tenu_.grain]);
    meca_->epave = vehiculeReveille(); meca_->allegee = serre_; meca_->avant(dt);
    in_->elans.clear();
    for (auto id : in_->corps) {
        in_->elans.push_back({in_->bi().GetLinearVelocity(id), in_->bi().GetAngularVelocity(id), in_->bi().GetCenterOfMassPosition(id)});
        if (const Body* c = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id); c && c->IsDynamic() && c->IsActive()) { auto& e = in_->elans.back(); e.v += poids + c->GetAccumulatedForce() * (c->GetMotionProperties()->GetInverseMass() * float(dt)); e.w += c->GetInverseInertia().Multiply3x3(c->GetAccumulatedTorque()) * float(dt); }  // les ressorts poussent pendant le pas, comme le poids
    }
    in_->ecoute.foule = menage_.large; in_->ranger(); if (!in_->ecoute.dedans.empty()) sortir(); if (!in_->menes.empty()) avancerMenes(dt);
    if (!in_->blocs.empty()) avancerBlocs(dt);
    meca_->peser(false); meca_->relever(float(dt)); in_->bouger(float(dt)); meca_->peser(true); in_->toucherLeSol(float(dt));
    moitie_.dt = dt; moitie_.ms = ms(t);
}
bool Simulation::suite(double arret) {
    const double dt = std::exchange(moitie_.dt, 0), vue = vue_; arret_ = arret; bool souffle = true, attendre = false;
    auto t = std::chrono::steady_clock::now();
    // L'heure est passée : pour qui regarde ou agit, ce pas n'est pas encore là.
    auto remettre = [&](bool& ou, double fin) {
        auto retenir = [&](double& t) { if (t < fin) { moitie_.retenus.push_back({&t, t}); t = fin; } };
        for (size_t i = moitie_.marques; i < marques_.size(); ++i) retenir(marques_[i].t);
        for (size_t i = moitie_.bruits; i < bruits_.size(); ++i) retenir(bruits_[i].t);
        moitie_.dt = dt; ou = true; moitie_.tete = tete_; moitie_.vue = vue_; tete_ = moitie_.avant; vue_ = vue; return false;
    };
    const bool onde = std::exchange(moitie_.onde, false), charge = std::exchange(moitie_.charge, false);
    if (onde || charge) { tete_ = moitie_.tete; vue_ = moitie_.vue; for (auto& [t, h] : moitie_.retenus) *t = h; moitie_.retenus.clear(); }
    if (!onde) {
    if (!charge) {
    moitie_.avant = tete_; moitie_.marques = marques_.size(); moitie_.bruits = bruits_.size();
    in_->ecoute.reunir();
    if (serre_) figer();
    borner(float(dt));
    in_->deterrer(float(dt));  // après le compte de `borner` : dégager ce que le pas a enfoncé n'est pas un élan rendu
    assoupir(dt);
    bruitsDuPas(dt);
    meca_->apres(dt, tete_ + dt);
    bruitsDeLiaison();
    freiner(dt);
    dansLHerbe(dt);
    solide_->tirer(dt);
    planter(dt);
    if (!in_->chancelants.empty()) chanceler(dt);
    pression(moitie_.vitesses, dt);
    solder(dt);
    }
    if (!porter()) return remettre(moitie_.charge, tete_ + dt);
    in_->charges.clear();
    msDernier_ = (moitie_.ms + ms(t)) * PAS / std::max(dt, 1e-6); msPas_ += ((moitie_.ms + ms(t)) - msPas_ * std::min(1., dt / PAS)) / 24;  // sur vingt-quatre pas ; un pas recoupé en douze compte ses douze calculs
    tete_ += dt;
    couler(dt);
    resserrer(dt);
    souffle = feu_->avancer(tete_); attendre = souffle && feu_->ondeEnRoute() && tard();
    }
    if (souffle && !feu_->souffler(tete_, attendre)) return remettre(moitie_.onde, tete_);
    arret_ = 1e300;
    roussir();
    if (in_->ronge) {  // une pièce mangée par le feu ne tient plus rien
        in_->ronge = false; std::vector<char> touche(in_->corps.size(), 0); bool un = false;
        for (auto& l : liens_) if (!l.rompu && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.b] >= 0 && in_->solide(l.a, l.b) < .45f) { l.rompu = true; touche[in_->corpsDe[l.a]] = 1; un = true; }
        auto lambeaux = std::move(in_->dechirures); in_->dechirures.clear();
        for (auto& x : lambeaux) if (const int c = in_->corpsDe[x.g]; c >= 0) if (const int k = scinder(x.g, x.n, x.d); k >= 0) {
            touche[c] = 2; un = true; auto& f = in_->solidite; const float tient = size_t(x.g) < f.size() ? f[x.g] : 1; f.resize(grains_.size(), 1); f[k] = f[k + 1] = tient;
        }
        if (un) regrouper(touche);
    }
    raboter();
    veiller(dt);
    veillerDebout();
    embarquerMorts();
    if (!in_->aFiger.empty()) {
        auto& bi = in_->bi(); auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); std::vector<BodyID> l;
        for (auto id : in_->aFiger) if (Body* c = verrou.TryGetBody(id); c && c->IsInBroadPhase() && c->IsDynamic() && c->IsActive()) { c->SetLinearVelocity(Vec3::sZero()); c->SetAngularVelocity(Vec3::sZero()); l.push_back(id); }
        if (!l.empty()) bi.DeactivateBodies(l.data(), int(l.size())); in_->aFiger.clear();
    }
    enregistrer();
    return true;
}

bool Simulation::vole() const { return in_->vole(); }
int Simulation::eveilles() const { return int(in_->monde.GetNumActiveBodies(EBodyType::RigidBody)); }
bool Simulation::auRepos() const {
    if (moitie_.dt > 0 || tenu() || suivi_ || couve() || calcule() || feu_->actif()) return false;
    for (auto& t : tirs_) if (tete_ < std::min(t.fin, t.dernier + ADIEU)) return false;
    if (tete_ < debris_->fin || !plaies_.empty()) return false;
    if (!in_->charpentes.empty()) {  // une branche que le vent peut casser, ou qui revient de son dernier souffle
        if (const_cast<Simulation*>(this)->ventMenace()) return false;
        if (const AirGPU a = vent_.air(tempsAir(tete_)); !vent_.souffle() && (a.ux != 0 || a.uz != 0)) return false;
    }
    for (auto& q : pneus_) if (q.fuite > 0 && q.pression > 1500) return false;  // il se vide encore
    return in_->monde.GetNumActiveBodies(EBodyType::RigidBody) == 0 && meca_->repos() && meca_->mains.calme(tete_) && tissu_->calme(vent_.souffle()) && herbe_.calme();  // l'herbe en dernier : la lire attend celui qui la calcule
}

// Ce que la foule coûte, en part du temps vrai, décide de ce qu'on lui calcule : de 0, tout, à 3. 1 : plus de recoupe pour une chute, et ce qui bouge à peine s'endort ; 2 et 3 : des pas de 1/120 puis 1/60 s.
// why: le temps du jeu passait au ralenti dès qu'un homme tombait, un pas prenant dix fois sa durée. Un mort ou un débris moins juste se voit moins qu'une partie qui se fige.
void Simulation::serrer() {
    const double part = msPas_ / (1000 * PAS), depuis = tete_ - serreDepuis_;
    // why: un camion qu'un choc rendait vrai dans une scène redevenue calme se calculait encore quatre fois par image, le temps que la moyenne s'en aperçoive : trois images de suite, dont une de sept dixièmes de seconde. Deux calculs trop lourds de suite suffisent ; un seul n'est qu'une balle qui touche.
    lourds_ = msDuDernier() > 3 * 1000 * PAS ? lourds_ + 1 : 0;
    if (lourds_ > 1 && serre_ < 3) serre_ = 3, serreDepuis_ = tete_;
    else if (part > .45 && serre_ < 3 && (depuis > (part > 1.5 ? .03 : .1) || depuis < 0)) ++serre_, serreDepuis_ = tete_;
    else if (part < .22 && serre_ > 0 && (depuis > 1 || depuis < 0)) --serre_, serreDepuis_ = tete_;
}

// Rien ne tombe ni ne roule pour de vrai : que des hommes et des camions qu'on mène, et une branche ou deux.
// why: douze hommes qui marchent demandaient quatre calculs par image, sans qu'aucun corps ne soit à calculer si finement.
bool Simulation::paisible() const {
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); const BodyID* l = in_->monde.GetActiveBodiesUnsafe(EBodyType::RigidBody); int n = 0;
    for (uint32 i = 0; i < in_->monde.GetNumActiveBodies(EBodyType::RigidBody); ++i) if (const Body* c = verrou.TryGetBody(l[i]); c && c->IsDynamic() && ++n > 8) return false;
    return true;
}

// Dans une scène trop lourde, ce qui est mort ou brisé et ne va plus nulle part s'arrête là où il est, avec tout ce qu'il touche. Plus la scène reste lourde, plus tôt.
// why: des morts tombés dans un camion se poussaient sans fin sur les bancs, une tête qui ballotte tenait éveillés huit cents morceaux, et rien n'y bougeait plus à l'œil. Jolt n'endort un tas que si tout y est immobile à la fois.
static Mat44 blocEnPlace(const auto& b) { return Mat44::sRotationTranslation(Quat::sRotation(Vec3::sAxisY(), b.cap), b.ou); }
void Simulation::figer() {
    const double depuis = tete_ - in_->ancrees; if (depuis < 0) in_->ancrees = tete_;
    if (depuis < (serre_ < 3 ? .5 : .25)) return;
    in_->ancrees = tete_;
    const float recul = serre_ == 1 ? .03f : serre_ == 2 ? .06f : std::min(.2f, .06f + .04f * float(tete_ - serreDepuis_));  // m, ce qu'un tas peut encore bouger entre deux relevés
    constexpr double TOMBE = 1.2;  // s : le temps d'être à terre
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); const int n = int(in_->corps.size());
    std::vector<int> chef(n); for (int i = 0; i < n; ++i) chef[i] = meca_->groupe(i);
    auto tete = [&](int i) { while (chef[i] != i) i = chef[i] = chef[chef[i]]; return i; };
    for (auto [a, b] : in_->tendus) if (a < n && b < n) chef[tete(b)] = tete(a);
    std::vector<char> pose(n, 0), bouge(n, 0); std::vector<const Body*> k(n); for (int i = 0; i < n; ++i) k[i] = verrou.TryGetBody(in_->corps[i]);
    for (auto* l : {&in_->ecoute.vifs, &in_->ecoute.lents}) for (auto& [x, y] : *l) {
        const int a = in_->rang(x), b = in_->rang(y); if (a < 0 || b < 0 || !k[a] || !k[b]) continue;
        const bool da = k[a]->IsDynamic(), db = k[b]->IsDynamic(); if (a != b && da && db) chef[tete(b)] = tete(a); else if (da) pose[a] = 1; else if (db) pose[b] = 1;  // le même deux fois : posé sur le sol
    }
    for (auto& x : in_->retenues) if (const int i = in_->rang(x.id); i >= 0) pose[i] = 1;
    // Dans un véhicule qui roule d'un bloc, on est immobile quand on l'est par rapport à lui.
    struct Cadre { int ex; Mat44 vers; AABox boite; }; std::vector<Cadre> cadres; for (auto& b : in_->blocs) if (b.pris && b.v != 0) { AABox boite = b.boite; boite.ExpandBy(Vec3::sReplicate(.3f)); cadres.push_back({b.ex, blocEnPlace(b).InversedRotationTranslation(), boite}); }
    std::vector<int> bord(n, -1);  // par tas : son véhicule, -1 le sol, -2 à cheval
    std::vector<char> vu(n, 0);
    std::map<int, char> refuse;  // par exemplaire : un vivant debout, un homme qui tombe encore, un véhicule qu'on conduit
    auto non = [&](int ex) {
        if (auto x = refuse.find(ex); x != refuse.end()) return bool(x->second);
        bool r = tenu_.grain >= 0 && grains_[size_t(tenu_.grain)].exemplaire == ex;
        if (grains_[size_t(exemplaires_[size_t(ex)].premierGrain)].segment()) { if (meca_->marche(ex) != Marche::Tombe) r = true, in_->chutes.erase(ex); else r |= tete_ - in_->chutes.try_emplace(ex, tete_).first->second < TOMBE; }
        else if (const auto* m = meca_->de(ex)) r |= m->demarreur > 0 || (m->e.tourne && m->ordre.gaz > .05f);
        refuse[ex] = r; return r;
    };
    for (int i = 0; i < n; ++i) {
        if (!k[i] || !k[i]->IsDynamic() || !k[i]->IsActive() || in_->membres[size_t(i)].empty()) continue;
        const size_t r = in_->corps[size_t(i)].GetIndex(); if (in_->ancres.size() <= r) in_->ancres.resize(r + 1);
        auto& a = in_->ancres[r]; Vec3 p(k[i]->GetCenterOfMassPosition()); int la = -1;
        for (auto& q : cadres) if (const Vec3 u = q.vers * p; q.boite.Contains(u)) { p = u; la = q.ex; break; }
        if (const int c = tete(i); !vu[c]) vu[c] = 1, bord[c] = la; else if (bord[c] != la) bord[c] = -2;
        const bool connu = a.first == in_->corps[size_t(i)];
        if (!connu || (p - a.second).LengthSq() > recul * recul || non(grains_[size_t(in_->membres[size_t(i)][0])].exemplaire)) bouge[tete(i)] = 1;
        a = {in_->corps[size_t(i)], p};
    }
    std::vector<char> assis(n, 0); for (int i = 0; i < n; ++i) if (pose[i]) assis[tete(i)] = 1;
    for (int i = 0; i < n; ++i) if (k[i] && k[i]->IsDynamic() && k[i]->IsActive()) if (const int c = tete(i); assis[c] && !bouge[c] && bord[c] != -2) {
        if (bord[c] >= 0) { if (!in_->membres[size_t(i)].empty() && !exemplaires_[size_t(grains_[size_t(in_->membres[size_t(i)][0])].exemplaire)].actif->machine.presente) in_->aEmbarquer.push_back({bord[c], in_->corps[size_t(i)]}); continue; }
        in_->aFiger.push_back(in_->corps[size_t(i)]);
        if (!in_->membres[size_t(i)].empty()) if (auto* m = meca_->de(grains_[size_t(in_->membres[size_t(i)][0])].exemplaire)) m->contact = false;  // un moteur qui tourne encore réveillerait l'épave à chaque pas
    }
}

void Simulation::avancer(double dt, double budgetMs) {
    double cible = vue_ + dt;
    if (tenu() && dt > 0) tenu_.allure = v((v(tenu_.cible) - v(tenu_.main)) / float(std::max(dt, PAS)));
    auto debut = std::chrono::steady_clock::now(); const double arret = std::chrono::duration<double, std::milli>(debut.time_since_epoch()).count() + budgetMs;
    auto plusTard = [&] { cible = std::min(cible, std::max(vue_, tete_)); };  // qui regarde le passé y reste pendant que la suite se calcule
    while (tete_ < cible || reste_.pas) {
        if (ms(debut) > budgetMs) { plusTard(); break; }
        if (!reste_.pas) {
            if (auRepos()) {
                veillerDebout();
                if (respire() && cible > tete_) { const double deja = calmes_.empty() ? 0 : calmes_.back().cumul; if (!calmes_.empty() && calmes_.back().t == tete_) calmes_.back().cumul += cible - tete_; else calmes_.push_back({tete_, deja + cible - tete_}); }
                if (vent_.souffle() && cible > tete_) { pauses_.push_back({tete_, (pauses_.empty() ? 0 : pauses_.back().cumul) + cible - tete_}); if (pauses_.size() > 1 && pauses_[pauses_.size() - 2].t == tete_) pauses_.erase(pauses_.end() - 2); prendreLeVent(); }
                cible = std::min(cible, tete_); break;
            }
            // why: l'impact tombe pile à son heure, même entre deux pas ; le reste suit une grille fixe
            // why: quatre cents morceaux qui volent ne se touchent guère ; tant qu'un objet soufflé s'écarte, un pas deux fois plus long rend la même scène, et decoupe le recoupe dès qu'un choc arrive
            // why: un obus met deux dixièmes de seconde à traverser la vallée ; ce temps se calculait en quarante-huit fois, même quand chaque calcul prenait cent millisecondes, et la partie restait arrêtée cinq secondes. Trop lourde, la scène reçoit l'onde au pas qu'elle a déjà.
            in_->maille = menage_.large ? (feu_->ondeEnRoute() ? (serre_ < 2 ? 1 + serre_ : serre_ < 3 || in_->partent(tete_) ? 4 : 8) : serre_ < 2 && !paisible() ? 2 : serre_ < 3 ? 4 : 8) * PAS : in_->vole() && !feu_->ondeEnRoute() ? 2 * PAS : PAS; const double grille = in_->prochainPas + in_->maille - PAS;
            reste_ = {0, 0, grille, -1};
            // why: chaque balle qui touche coupait le pas en deux ; douze fusils en faisaient quarante calculs du champ de bataille à la seconde. Dans un niveau dit, elles frappent toutes au début de la grille, de quelques millièmes de seconde en avance.
            for (int garde = 0; garde < 64; ++garde) {
                std::optional<Fige> fige; if (std::any_of(vols_.begin(), vols_.end(), [](auto& x) { return !x.finie; })) fige.emplace(*this);  // toutes les balles lisent le même monde, relevé une fois
                for (size_t i = 0; i < vols_.size(); ++i) {
                    double h = rencontre(vols_[i], tete_, reste_.fin);
                    if (h >= 0 && h <= reste_.fin) { reste_.fin = std::max(h, tete_); reste_.frappe = int(i); }
                }
                fige.reset();
                if (!menage_.large || reste_.frappe < 0 || garde == 63) break;
                arriver(size_t(std::exchange(reste_.frappe, -1)), std::exchange(reste_.fin, grille));
            }
            if (double d = reste_.fin - tete_; d > 1e-9) {
                if (in_->vole()) brider(in_->maille);
                int fin = meca_->finesse(in_->maille);
                // why: chaque morceau de pas refait aussi le véhicule ; un homme abattu près d'un camion qu'une balle venait de rendre vrai le faisait calculer douze fois, et une seconde de jeu en prenait quatre.
                const bool reveille = vehiculeReveille(); if (fin > REVEILLE && reveille) fin = REVEILLE;
                // why: chaque homme abattu faisait recalculer douze fois tout le champ de bataille tant qu'il tombait ; à vingt-quatre qui se battent, il y en a toujours un. Dans une foule, une chute se suit au pas du champ de bataille.
                if (menage_.large) fin = 1;
                // why: un assemblage s'écrase en plusieurs pas ; changer de découpe au milieu lui ferait perdre un tiers de sa casse. Il garde la plus fine jusqu'à 1/60 s de calme.
                const bool assemble = std::any_of(in_->ecoute.assemble.begin(), in_->ecoute.assemble.end(), [](char c) { return c; });
                const auto garder = [&](int n, int& avant, int& calme) {
                    if (assemble) {
                        if (n >= avant) calme = 0;
                        else if (calme + 1 < 8) { n = avant; if (reste_.fin >= grille - 1e-9) ++calme; }
                    }
                    return avant = n;
                };
                const int coups = std::min(decoupe(in_->maille), serre_ == 1 ? 1 : serre_ ? 2 : RECOUPES), casse = garder(coups, in_->casses, in_->calmeCasse);
                int n = garder(std::max(coups, fin), decoupes_, calme_);
                // why: l'homme touché juste avant le camion demandait douze morceaux pour lui seul ; gardés 1/60 s, ils refaisaient quatre-vingts fois le camion à peine réveillé. Seule la découpe que demandent les chocs se garde alors.
                if (reveille) decoupes_ = n = std::max(casse, fin);
                reste_.pas = std::max(1, int(std::ceil(n * d / in_->maille - 1e-6)));  // un pas coupé par une arrivée garde la même finesse, pas le même nombre
                reste_.duree = d / reste_.pas;
            }
        }
        if (reste_.pas) { if (moitie_.dt <= 0) { pousser(reste_.duree); continue; } if (!suite(arret)) { plusTard(); break; } if (--reste_.pas) continue; }  // why: un seul pas fin d'un camion soufflé prend dix millisecondes ; l'image n'attend pas les onze autres, ils reprennent où ils en étaient
        const double suivant = reste_.fin; const int frappe = reste_.frappe;
        // why: les morceaux de pas s'additionnent à un arrondi près ; resté juste avant l'impact, le même tir frapperait sans fin, et une image demanderait un pas de trop
        tete_ = std::max(tete_, suivant);
        if (frappe >= 0) arriver(size_t(frappe), suivant);
        couler();
        for (size_t i = 0; i < vols_.size(); ++i) if (vols_[i].prevu >= 0 && vols_[i].prevu < tete_ - 1e-4) prevoir(vols_[i], tirs_[i]);  // ce qu'elle devait toucher n'est plus là
        if (suivant >= in_->prochainPas + in_->maille - PAS - 1e-9) {
            in_->prochainPas += in_->maille;
            if (menage_.large) serrer();
            if (suivi_) {
                double t = tete_;
                // why: la suite peut remettre la scène à neuf, donc le temps à zéro
                if (!suivi_()) suivi_ = nullptr, menage_ = {}, serre_ = 0;
                if (tete_ < t) { cible = tete_; break; }
            }
        }
    }
    vue_ = std::max(cible, in_->images.front().t);
}

void Simulation::allerA(double t) { vue_ = std::clamp(t, in_->images.front().t, tete_); }

// L'image juste avant l'heure affichée.
static size_t rangImage(const auto& l, double t) {
    size_t k = std::upper_bound(l.begin(), l.end(), t, [](double x, auto& i) { return x < i.t; }) - l.begin();
    return k ? k - 1 : 0;
}
bool Simulation::present(int i) const { return present(i, vue_); }
bool Simulation::present(int i, double t) const {
    auto& e = in_->epoques[in_->images[rangImage(in_->images, t)].epoque].corpsDe;
    return size_t(i) < e.size() && e[i] >= 0;
}
bool Simulation::porte(int g) const {
    int b = grains_[g].porteur;
    if (b < 0) return false;
    auto& t = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].corpsDe;
    if (size_t(g) >= t.size() || size_t(b) >= t.size() || t[g] < 0) return false;
    if (t[b] >= 0 || !grains_[b].segment() || dechirures_.empty()) return t[g] == t[b];
    // La chair qui le portait est en morceaux : un seul des siens suffit.
    for (size_t i = exemplaires_[grains_[g].exemplaire].premierGrain; i < t.size(); ++i) if (t[i] == t[g] && grains_[i].segment() && grains_[i].exemplaire == grains_[g].exemplaire && grains_[i].morceau == grains_[b].morceau) return true;
    return false;
}
bool Simulation::habille(int g) const {
    auto& a = *exemplaires_[grains_[g].exemplaire].actif;
    return a.peau && (a.nappe && a.nappe->genre[grains_[g].morceau] ? present(g) : porte(g));
}
void Simulation::toile(int ex, std::vector<Pose>& os) const {
    meca_->mains.os(ex, *exemplaires_[ex].actif, vue_, os);
    if (exemplaires_[ex].actif->nappe) tissu_->os(ex, vue_, [this](int g) { return present(g) ? poseVue(g) : Pose{}; }, [this](int g) { return porte(g); }, os);
}
int Simulation::toile(int g) const { return exemplaires_[grains_[g].exemplaire].actif->nappe ? tissu_->bloc(g, vue_) : -1; }
const std::vector<int>& Simulation::corpsVus(uint64_t& n) const { auto& e = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque]; n = e.numero; return e.corpsDe; }
bool Simulation::ploye(int ex) const {
    auto& c = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].charpentes; if (c.empty()) return false;
    const AirGPU a = vent_.air(tempsAir(vue_)); if (a.ux == 0 && a.uz == 0) return false;
    for (auto& p : c) if (p->exemplaire == ex) return true;
    return false;
}
bool Simulation::entiere(int ex, int p) const {
    auto& e = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].entiere;
    size_t k = exemplaires_[ex].premierePiece + p;
    if (k >= e.size() || !e[k]) return false;
    auto& c = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].charpentes;  // pliée par le vent, une pièce se dessine morceau par morceau
    return c.empty() || !pli(c, exemplaires_[ex].premierGrain + exemplaires_[ex].actif->pieces[p].morceaux[0], tempsAir(vue_));
}
// Un morceau chassé par une explosion sort du feu en traînant un peu de fumée, le temps de refroidir (dessin : rien ne revient au mouvement).
void Simulation::trainees(std::vector<Volute>& l) const {
    const Souffle* s = nullptr; for (auto& x : feu_->souffles()) if (x.t0 <= vue_ && vue_ - x.t0 < 1.6 && x.energie > 1e5f && (!s || x.energie > s->energie)) s = &x;
    if (!s || in_->images.size() < 2) return;
    const auto& corpsDe = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].corpsDe;
    struct M { int grain; float masse; }; std::map<int, M> ms; for (size_t i = 0; i < corpsDe.size() && i < grains_.size(); ++i) if (corpsDe[i] >= 0) { auto [it, neuf] = ms.try_emplace(corpsDe[i], M{int(i), 0}); it->second.masse += grains_[i].masse; }
    auto ou = [&](int g, double t, V3& p) { auto& I = in_->images[rangImage(in_->images, t)]; auto& C = in_->epoques[I.epoque].corpsDe; if (size_t(g) >= C.size() || C[g] < 0 || t < in_->images.front().t) return false; const Pose& a = in_->film[I.debut + C[g]]; Quat q(a.q[0], a.q[1], a.q[2], a.q[3]);
        auto& J = in_->images[std::min(size_t(&I - in_->images.data()) + 1, in_->images.size() - 1)]; auto& D = in_->epoques[J.epoque].corpsDe; Vec3 c = v(a.p) + q * v(grains_[g].centre); if (J.t > I.t && size_t(g) < D.size() && D[g] >= 0) { const Pose& b = in_->film[J.debut + D[g]]; Quat r(b.q[0], b.q[1], b.q[2], b.q[3]); c += (v(b.p) + r * v(grains_[g].centre) - c) * float(std::clamp((t - I.t) / (J.t - I.t), 0., 1.)); } p = v(c); return true; };
    struct T { int grain; float masse; V3 p; float va; }; std::vector<T> ts;
    for (auto& [c, m] : ms) { if (m.masse < .15f) continue; V3 p, a, d; if (!ou(m.grain, vue_, p) || !ou(m.grain, std::max(s->t0, vue_ - .02), a) || !ou(m.grain, s->t0, d)) continue; float va = (v(p) - v(a)).Length() / float(std::max(.001, std::min(.02, vue_ - s->t0))); if (va > 3 && (v(p) - v(d)).Length() > .25f) ts.push_back({m.grain, m.masse, p, va}); }
    std::sort(ts.begin(), ts.end(), [](auto& a, auto& b) { return a.masse != b.masse ? a.masse > b.masse : a.grain < b.grain; }); if (ts.size() > 26) ts.resize(26);
    const float age = float(vue_ - s->t0);
    for (auto& t : ts) { float r = std::clamp(.055f * std::cbrt(t.masse), .045f, .30f), pas = std::clamp(r * 1.2f / t.va, .0006f, .035f); const int n = pas < .003f ? 32 : pas < .008f ? 20 : 12;  // les bouffées se touchent : une traînée, jamais un chapelet
        for (int i = 1; i < n; ++i) { double q = vue_ - i * pas; V3 p; if (q < s->t0 || !ou(t.grain, q, p)) break; float u = i / float(n); Volute o{}; o.p = p; o.r = r * (.75f + 1.1f * u) * (1 - .5f * u * u); o.chaud = std::max(300.f, 1500 - 900 * u - 700 * age); o.suie = 1.f / (8700 * o.r) * (1 - .55f * u); o.age = .2f + float(i) * pas; o.coeur = 1; o.id = 0x40000000u | uint32_t(t.grain * 32 + i); o.souffle = true; l.push_back(o); } }
}
Pose Simulation::pose(int i) const { return pose(i, vue_); }
Pose Simulation::pose(int i, double t) const {
    size_t k = rangImage(in_->images, t);
    auto& A = in_->images[k];
    if (auto& l = in_->epoques[A.epoque].charpentes; !l.empty()) if (auto* x = pli(l, i, tempsAir(t))) return composer(in_->film[A.debut + in_->epoques[A.epoque].corpsDe[i]], *x);
    const Pose& a = in_->film[A.debut + in_->epoques[A.epoque].corpsDe[i]];
    if (k + 1 >= in_->images.size()) return a;
    auto& B = in_->images[k + 1];
    int c = in_->epoques[B.epoque].corpsDe[i];
    if (c < 0 || B.t <= A.t) return a;
    const Pose& b = in_->film[B.debut + c];
    float f = float(std::clamp((t - A.t) / (B.t - A.t), 0., 1.));
    Pose r;
    Quat qa(a.q[0], a.q[1], a.q[2], a.q[3]), qb(b.q[0], b.q[1], b.q[2], b.q[3]), q = qa.SLERP(qb, f).Normalized();
    // why: la pose est celle de l'origine de l'objet ; interpoler le centre du grain évite qu'il décrive un faux arc
    Vec3 c0 = v(grains_[i].centre), ca = v(a.p) + qa * c0, cb = v(b.p) + qb * c0;
    r.p = v(ca + (cb - ca) * f - q * c0);
    r.q = {q.GetX(), q.GetY(), q.GetZ(), q.GetW()};
    return r;
}

bool Simulation::balle(V3& p, V3& d, float& vit, Trajet* etat) const {
    for (auto& t : tirs_) {
        if (t.balle.charge > 0) continue;  // une roquette n'a pas encore de dessin
        if (vue_ < t.depart || vue_ > t.dernier + ADIEU - 1e-6 || t.trajet.empty()) continue;
        for (auto& s : t.trajet) {
            if (vue_ >= s.t0 && vue_ < s.t1) {
                Vec3 a = v(s.p0), b = v(s.p1);
                p = v(a + (b - a) * float((vue_ - s.t0) / (s.t1 - s.t0)));
                d = v((b - a).NormalizedOr(Vec3(0, 0, 1)));
                vit = s.v; if (etat) *etat = s;
                return true;
            }
        }
    }
    return false;
}

int Simulation::viser(V3 o, V3 d, float& dist, const std::vector<Pose>* dec, const std::vector<bool>* visible, bool peau) const {
    int mieux = -1;
    dist = 1e9f;
    std::vector<Coupe> l;
    for (size_t i = 0; peau && i < exemplaires_.size(); ++i)
        if ((!visible || !i) && exemplaires_[i].actif->peau) palper(int(i), o, d, REGARD, l, true, i ? nullptr : dec, visible);
    for (auto& u : l) if (u.a < dist) { dist = float(u.a); mieux = u.grain; }
    for (size_t i = 0; i < grains_.size(); ++i) {
        auto& g = grains_[i];
        if (!present(int(i)) || (visible && (g.exemplaire || !(*visible)[g.piece]))) continue;
        if (auto& a = *exemplaires_[g.exemplaire].actif; peau && a.peau && (g.parent < 0 ? habille(int(i)) : a.nappe && a.nappe->genre[g.morceau] && tissu_->bloc(int(i), vue_) >= 0) && a.peau->souple(a.morceaux[g.morceau].maillage)) continue;
        Pose q = pose(int(i));
        Quat inv = Quat(q.q[0], q.q[1], q.q[2], q.q[3]).Conjugated();
        Vec3 oo = v(o), dd = v(d);
        if (dec && g.exemplaire == 0) { auto& D = (*dec)[g.piece]; Quat dq = Quat(D.q[0], D.q[1], D.q[2], D.q[3]).Conjugated(); oo = dq * (oo - v(D.p)); dd = dq * dd; }
        RayCastResult r;
        if (in_->bouts[i].coque->CastRay(RayCast{inv * (oo - v(q.p)) - in_->bouts[i].centre, inv * dd * REGARD}, SubShapeIDCreator(), r) && r.mFraction * REGARD < dist) { dist = r.mFraction * REGARD; mieux = int(i); }
    }
    return mieux;
}

float Simulation::ecart(V3 pp, float portee, const std::vector<Pose>* dec, const std::vector<bool>* visible, std::vector<int>* eclats) const {
    const float r = 1e-3f, ECLAT = .02f;
    SphereShape bille(r); bille.SetEmbedded();
    const Vec3 p = v(pp);
    auto& corpsDe = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].corpsDe;
    struct Lieu { Vec3 c; Quat q; float r; };
    auto lieu = [&](int i) {
        Pose a = pose(i); Quat q(a.q[0], a.q[1], a.q[2], a.q[3]); Vec3 c = v(a.p) + q * in_->bouts[i].centre;
        if (dec && grains_[i].exemplaire == 0) { auto& D = (*dec)[grains_[i].piece]; Quat d(D.q[0], D.q[1], D.q[2], D.q[3]); c = d * c + v(D.p); q = d * q; }
        return Lieu{c, q, in_->bouts[i].coque->GetLocalBounds().GetExtent().Length()};
    };
    float mieux = portee;
    std::map<int, bool> petit;  // par corps
    CollideShapeSettings reg;
    for (size_t i = 0; i < grains_.size(); ++i) {
        auto& g = grains_[i];
        if (!present(int(i)) || (visible && (g.exemplaire || !(*visible)[g.piece]))) continue;
        Lieu l = lieu(int(i));
        if ((l.c - p).Length() - l.r > mieux) continue;
        if (!dec) {
            int c = corpsDe[i]; auto it = petit.find(c);
            if (it == petit.end()) {
                AABox b; for (size_t k = 0; k < corpsDe.size(); ++k) if (corpsDe[k] == c) { Lieu x = lieu(int(k)); b.Encapsulate(AABox(x.c - Vec3::sReplicate(x.r), x.c + Vec3::sReplicate(x.r))); if (b.GetExtent().ReduceMax() > ECLAT) break; }
                it = petit.emplace(c, b.GetExtent().ReduceMax() <= ECLAT).first;
            }
            if (it->second) { if (eclats) eclats->push_back(int(i)); continue; }
        }
        reg.mMaxSeparationDistance = std::max(mieux, 0.f);
        ClosestHitCollisionCollector<CollideShapeCollector> k;
        CollisionDispatch::sCollideShapeVsShape(&bille, in_->bouts[i].coque, Vec3::sOne(), Vec3::sOne(), Mat44::sTranslation(l.q.Conjugated() * (p - l.c)), Mat44::sIdentity(), SubShapeIDCreator(), SubShapeIDCreator(), reg, k);
        if (k.HadHit()) mieux = std::min(mieux, r - k.mHit.mPenetrationDepth);
    }
    return mieux;
}

float Simulation::degager(V3 cible, V3 direction, float dist, float marge, V3 avant, const std::vector<Pose>* dec, const std::vector<bool>* visible) const {
    const Vec3 c = v(cible), d = v(direction);
    auto manque = [&](float x) { return marge - ecart(v(c + d * x), marge, dec, visible); };
    float m = manque(dist);
    if (m <= 1e-5f) return dist;
    // De proche en proche : à chaque pas on avance d'au moins ce qui manque, sans pouvoir sauter la surface libre.
    float loin = dist, pres = dist; bool devant = false;
    for (int i = 0; i < 400; ++i) { float x = manque(loin); if (x <= 1e-5f) break; loin += std::max(x, marge * .02f); }
    for (float x = m; pres > marge;) { pres -= std::max(x, marge * .02f); if (pres <= marge) break; x = manque(pres); if (x <= 1e-5f) { devant = true; break; } }
    return devant && (c + d * pres - v(avant)).LengthSq() < (c + d * loin - v(avant)).LengthSq() ? pres : loin;
}
#include "Planter.inc"
#include "Feuillages.inc"
#include "Feuillage.inc"
#include "Recul.inc"
#include "Ceder.inc"
#include "Crever.inc"
#include "Lame.inc"
#include "Abattre.inc"
#include "Explosifs.inc"
#include "Places.inc"
#include "Donner.inc"
#include "Mener.inc"
#include "Dechirer.inc"
#include "Sang.inc"
#include "Rouler.inc"
#include "Froler.inc"

size_t Simulation::octetsEnregistres() const { return in_->film.size() * sizeof(Pose) + in_->images.capacity() * sizeof(Interne::Image); }

}  // namespace sm
