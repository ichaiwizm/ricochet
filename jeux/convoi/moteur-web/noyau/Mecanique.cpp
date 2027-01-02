#include "Mecanique.hpp"
#include "Came.hpp"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/GearConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include <numeric>

using namespace JPH;

namespace sm {
namespace {
constexpr float TOUR = 9.5493f;            // rad/s -> tr/min
constexpr float AMBIANTE = 20;             // °C
constexpr float POUVOIR = 4.27e7f;         // J par kg d'essence
constexpr float RENDEMENT = .34f;          // travail sur les pistons / chaleur de l'essence ; donne vers 300 g/kWh à pleine charge
constexpr float PART_EAU = .30f;           // part de la chaleur de l'essence qui passe dans l'eau
constexpr float PRESSION_FROTTEMENT = 1.5e5f;  // Pa, pistons, paliers et pompage
// Entraîné sans feu : le mélange chasse l'air de la tubulure, puis remplit les cylindres ; un diesel, lui, y chauffe ses chambres à force de comprimer. L'un comme l'autre se compte en tours, et le temps vient de l'allure du démarreur.
constexpr float PRESSION_COMPRESSION = 1.2e5f;  // Pa, perdus en fuites et en chaleur par des compressions que rien n'enflamme, à l'arrêt ; d'autant moins qu'il tourne vite (estimation)
constexpr float HUILE_FROIDE = 1;            // ce que l'huile à 20 °C ajoute au frottement d'un moteur chaud (estimation)
constexpr float TOURS_TUBULURE = 2;          // une tubulure d'une cylindrée, renouvelée en deux tours
constexpr float TOURS_CYLINDRE = .75f;       // de l'admission à l'étincelle
constexpr float PAUVRE = .6f;                // richesse au-dessous de laquelle rien ne brûle
constexpr float SECHE = 30;                  // s, moteur arrêté, pour que la tubulure perde son mélange (estimation)
constexpr float PREND = 100;                 // tr/min, l'allure la plus lente où il prend
constexpr float TOURNE_VOLANT = 7;            // rad/s : l'allure d'un volant braqué en hâte, main après main (estimation) ; en manœuvre d'urgence on relève 963 °/s tenus une seconde (NHTSA, 2005), plus du double
constexpr float BRAS_VOLANT = 60;             // N.m : deux mains de 125 N sur une jante de 24 cm de rayon
constexpr float RETARD_VOLANT = .04f;         // s : le jeu de la direction, que le volant rattrape
constexpr double ASSISTANCE = 2000;           // W : ce que la pompe de direction et des bras donnent au plus aux roues qui tournent (estimation)
constexpr float CUVE = .03f;               // kg, ce que garde la cuve d'un carburateur (estimation)
constexpr float ALLONGE = .005f;           // m ; ce que le métal d'une attache s'allonge avant de céder
constexpr float RATTRAPE = .2f;            // la part d'un écart que Jolt rattrape à chaque pas (mBaumgarte)
constexpr float DEHORS = .5f;              // s ; après un souffle, une attache secouée hors de sa place y revient en moins de 0,3 s ; passé 0,5 s elle y reste des secondes, de 5 à 75 mm (mesuré sur le camion)
constexpr float CHOC = 2;                  // m/s pris en un pas : un souffle ou un choc, que ni la route ni un trottoir ne donnent (SEUIL)
constexpr float REMISE = .5f;              // s passées à sa place après un choc : elle a tenu (estimation)
constexpr float BOUT = .02f;                // m ; au-delà de sa course, la tige d'un amortisseur a quitté son corps (estimation)
constexpr float LISSAGE_BUTEE = .012f;     // s ; une suspension à fond de course écrase sa butée de caoutchouc, qui étale le choc sur une dizaine de millièmes de seconde (estimation)
constexpr float CRAN = 10;                  // un cran d'acier tient bien plus que les lèvres qui guident un chargeur (estimation)
constexpr float LISSAGE_CUIR = .02f;      // s ; une bride de cuir ou de toile s'étire d'un centimètre ou deux avant que sa pression ne s'ouvre : elle étale de même la secousse d'un pas de course (estimation)
constexpr float PRESSION = 100;             // N ; jusque-là une bride se défait à la main, au-delà c'est une couture (estimation)
constexpr float INERTIE_MOYEU = .6f;       // kg.m2, celle de la roue qu'il porte
// Ce qu'une glissière grasse retient, par newton qui l'appuie de côté : acier contre acier tant qu'elle est lente (tables : .1 à .2), presque rien quand sa vitesse la porte sur son film d'huile (courbe de Stribeck ; vitesse : estimation).
constexpr float GLISSIERE = .15f, FILM = .02f, FILM_VITE = .1f;  // la dernière en m/s
constexpr float ATTACHE_RAYON = .005f, ATTACHE = .3f * ATTACHE_RAYON;  // m ; l'œil d'un câble autour de son axe, acier sur acier à sec : N.m de frottement par newton tiré (estimation)
constexpr float BUTE_MINI = .3f;            // rad/s, en dessous une charnière arrive sans bruit à sa butée
constexpr float PLAT_PNEU = .17f;  // ce qu'un pneu à plat retient en plus : un camion vrai, un pneu à plat sur six, perd ainsi 0,49 m/s² comme mesuré
constexpr float ROULE_PNEU = .02f, ADHERE_PNEU = .7f, FACE_VEHICULE = 3;  // Rouler.inc : ce qu'un pneu retient et ce qu'il tient, par newton porté ; m2, sa face dans le vent fois son coefficient (estimations)
constexpr float REGIME_OBJET = 380;        // rad/s, ce que Jolt laisse tourner
// L'énergie qui met un organe hors d'usage, J (estimations). Une balle de 7,62 mm en porte 3 000.
constexpr float SEUIL[ORGANES] = {7000, 400, 6000, 60, 400, 250, 30, 4000, 2500, 80, 900, 120};
constexpr float FATAL = 15;                 // m/s perdus d'un coup par un conducteur ceinturé (estimation)
constexpr float D_UN_COUP = .05f;           // s : ce qui se perd dans ce temps est un seul choc (estimation ; l'avant d'une voiture s'écrase en .05 à .1 s)
constexpr float PART_COUP = .3f;           // un choc réparti abîme moins que la même énergie dans un trou

Vec3 v(const V3& a) { return Vec3(a[0], a[1], a[2]); }
V3 v(Vec3Arg a) { return {a.GetX(), a.GetY(), a.GetZ()}; }
float vers(float x, float but, float pas) { return x + std::clamp(but - x, -pas, pas); }
bool calme(const Body& c) { return c.IsStatic() || (c.GetLinearVelocity().LengthSq() < 1 && c.GetAngularVelocity().LengthSq() < 25); }  // 1 m/s, 5 rad/s : au-dessus, la pièce est encore emportée (estimation)
}  // namespace

// MARK: les liaisons
Body* Mecanique::corps(int g) const {
    int c = m_.corpsDe[g];
    return c < 0 ? nullptr : m_.monde.GetBodyLockInterfaceNoLock().TryGetBody(m_.corps[c]);
}
void Mecanique::vider() {
    ouvrirLesMains();
    for (auto& l : liaisons_) delier(l);
    for (auto& l : loquets_) lacherLoquet(l);
    loquets_.clear(); main_ = -1; menes.clear();
    oublie_ = 0; pendus_.clear();  // why: gardé d'un monde à l'autre, il faisait oublier l'effort d'une autre articulation : la même explosion, refaite, donnait une autre scène
    liaisons_.clear(); machines_.clear(); images_.clear(); groupe_.clear(); releve_.clear(); bruits_.clear(); muscles_.clear(); gestes_.clear(); travail = 0;
    mains.vider(); plates_.clear(); etales_.clear();
}
void Mecanique::delier(Vive& l) {
    // why: Jolt endort ce qui pend immobile et n'éveille rien quand son attache s'ôte ; l'étui arraché, la pince restait en l'air à la hauteur de la hanche.
    if (l.c && l.rompu) { auto& bi = m_.monde.GetBodyInterfaceNoLock(); for (BodyID id : {l.ca, l.cb}) if (bi.IsAdded(id)) bi.ActivateBody(id); }
    if (l.c) m_.monde.RemoveConstraint(l.c);
    if (l.came) m_.monde.RemoveConstraint(l.came);
    l.c = l.came = nullptr; l.ca = l.cb = l.cc = BodyID(); l.effort = l.dehors = l.cote = 0; l.tire = Vec3::sZero();
}
void Mecanique::ajouter(int ex) {
    auto& x = m_.exemplaires[ex];
    const Actif& a = *x.actif;
    const float e = x.echelle, e2 = e * e, e3 = e2 * e;
    size_t premiere = liaisons_.size();
    // Un outil posé à côté est sorti de sa bride ; deux pièces posées charnière contre charnière restent articulées.
    auto posee = [&](int m) { const Pose* p = nullptr; if (x.posture) for (auto& d : x.posture->deposes) if (d.piece == a.pieces[a.morceaux[m].piece].id) p = &d.p; return p; };
    for (Liaison l : a.liaisons) {
        l.lieu = v(v(l.lieu) * e); l.lieu2 = v(v(l.lieu2) * e);
        l.axe = v(v(l.axe).NormalizedOr(Vec3::sAxisY())); l.axe2 = v(v(l.axe2).NormalizedOr(Vec3::sAxisY()));
        l.rayon *= e; l.aplati *= e; l.longueur *= e; l.force *= e2; l.couple *= e3; l.frein *= e3; l.frottement *= l.genre == Genre::Suspension ? e2 : e3; l.charge *= e3; l.raideur *= e2; l.amorti *= e2 * std::sqrt(e);
        if (l.genre == Genre::Suspension || (l.genre == Genre::Ressort && l.max < 4)) { l.min *= e; l.max *= e; }
        if (l.muscle > 0) { l.muscle *= e3; l.raideur *= e; l.amorti *= e; }
        Vive n; n.l = l; n.ex = ex; n.a = l.a + x.premierGrain; n.b = l.b + x.premierGrain;
        for (int* m : {&n.l.came.a, &n.l.came.b}) if (*m >= 0) *m += x.premierGrain;
        const Pose *pa = posee(l.a), *pb = posee(l.b);
        if (pa != pb) {
            auto la = [&](const Pose& p) { return v(p.p) + Quat(p.q[0], p.q[1], p.q[2], p.q[3]) * v(l.lieu) / e; };
            n.rompu = !pa || !pb || (la(*pa) - la(*pb)).Length() > .01f;
        }
        for (int m : {l.a, l.b}) if (m >= 0 && !l.muscle && (l.genre == Genre::Charniere || l.genre == Genre::Rotule)) { auto& q = a.matieres[a.morceaux[m].matiere]; n.souple |= q.rigidite < 3e8f && q.densite < 1000; }
        liaisons_.push_back(n);
    }
    if (std::any_of(a.liaisons.begin(), a.liaisons.end(), [](auto& l) { return l.muscle > 0; })) musculature(ex);
    if (a.machine.presente) {
        Machine m;
        m.f = a.machine; m.e.exemplaire = ex; m.e.essence = m.f.essence; m.e.eau = m.f.eau; m.e.cuve = CUVE;
        m.etat.fill(1);
        for (int o = 0; o < ORGANES; ++o) if (int p = m.f.pieces[o]; p >= 0) for (int k : a.pieces[p].morceaux) m.grains[o].push_back(k + x.premierGrain);
        for (size_t i = premiere; i < liaisons_.size(); ++i) if (liaisons_[i].l.genre == Genre::Roue) m.roues.push_back(i);
        // L'arbre du volant tourne dans le boîtier de direction, et y mène un secteur denté.
        const auto& boitier = m.grains[int(Organe::Direction)];
        for (size_t i = premiere; i < liaisons_.size(); ++i) if (auto& p = liaisons_[i]; p.l.genre == Genre::Arbre && std::find(boitier.begin(), boitier.end(), p.a) != boitier.end())
            for (size_t k = premiere; k < liaisons_.size(); ++k) if (auto& e = liaisons_[k]; e.l.genre == Genre::Engrenage && e.a == p.b && e.l.rapport != 0) m.palier = int(i), m.reduction = int(k), m.demultiplie = 1 / std::fabs(e.l.rapport);
        machines_.push_back(std::move(m));
    }
    poserLoquets(ex);
    articuler();
    if (!muscles_.empty() && muscles_.back().ex == ex) porter(ex);
    if (ex && !muscles_.empty()) saisir(ex);
}
void Mecanique::detacher(BodyID id) {
    if (!prises_.empty()) ouvrirLesMains(id);
    for (auto& l : liaisons_) if (l.c && (l.ca == id || l.cb == id || l.cc == id || (l.came && static_cast<Came*>(l.came.GetPtr())->autre() == id))) delier(l);
    for (auto& l : loquets_) if (l.c && (l.ca == id || l.cb == id)) lacherLoquet(l);
}
void Mecanique::detacher(const std::vector<char>& dedans) { for (auto& l : liaisons_) if (!l.l.muscle && dedans[l.a] != dedans[l.b]) l.rompu = true; for (auto& l : loquets_) if (dedans[l.a] != dedans[l.b]) { lacherLoquet(l); l.rompu = true; } }

void Mecanique::lier(Vive& x) {
    Body &A = *corps(x.a), &B = *corps(x.b);
    const Liaison& l = x.l;
    Vec3 ca = A.GetShape()->GetCenterOfMass(), cb = B.GetShape()->GetCenterOfMass(), p = v(l.lieu), axe = v(l.axe);
    auto charniere = [&](float min, float max) {
        HingeConstraintSettings s;
        s.mSpace = EConstraintSpace::LocalToBodyCOM;
        s.mPoint1 = RVec3(p - ca); s.mPoint2 = RVec3(x.chez() - cb); s.mHingeAxis1 = s.mHingeAxis2 = axe;
        s.mNormalAxis1 = s.mNormalAxis2 = axe.GetNormalizedPerpendicular();
        if (max - min < 2 * JPH_PI) { s.mLimitsMin = std::max(min, -JPH_PI); s.mLimitsMax = std::min(max, JPH_PI); }
        s.mMaxFrictionTorque = l.genre == Genre::Arbre ? std::max(l.frottement, .3f) : l.frottement + x.cale;  // les paliers d'un arbre
        if (l.genre == Genre::Arbre) s.mMotorSettings = MotorSettings(2, 1, 0, std::min(l.couple, 1e6f));
        x.c = s.Create(A, B);
    };
    switch (l.genre) {
        case Genre::Charniere: if (x.cran) charniere(0, 0); else charniere(l.min, l.max); break;
        case Genre::Roue: case Genre::Arbre: charniere(-9, 9); break;
        case Genre::Suspension: {
            using E = SixDOFConstraintSettings;
            E s;
            s.mSpace = EConstraintSpace::LocalToBodyCOM;
            s.mPosition1 = RVec3(p - ca); s.mPosition2 = RVec3(x.chez() - cb);
            s.mAxisY1 = axe; s.mAxisX1 = axe.GetNormalizedPerpendicular(); s.mAxisY2 = x.vire*s.mAxisY1; s.mAxisX2 = x.vire*s.mAxisX1;
            s.mSwingType = ESwingType::Pyramid;
            for (auto a : {E::TranslationX, E::TranslationZ, E::RotationX, E::RotationZ}) s.MakeFixedAxis(a);
            if (x.cran) s.MakeFixedAxis(E::TranslationY); else s.SetLimitedAxis(E::TranslationY, l.min, l.max);
            if (l.braque > 0) { s.SetLimitedAxis(E::RotationY, -l.braque - .02f, l.braque + .02f); s.mMaxFriction[E::RotationY] = 4; s.mMotorSettings[E::RotationY] = MotorSettings(ESpringMode::StiffnessAndDamping, 6000, 120, 0, 700); }
            else s.MakeFixedAxis(E::RotationY);
            if (x.rentre > 0) s.mMotorSettings[E::TranslationY] = MotorSettings(ESpringMode::FrequencyAndDamping, 5, 1, x.rentre, 0);
            x.c = s.Create(A, B);
            if (x.rentre > 0) { auto* c = static_cast<SixDOFConstraint*>(x.c.GetPtr()); c->SetTargetPositionCS(Vec3(0, -.01f, 0)); c->SetMotorState(E::TranslationY, EMotorState::Position); }  // menée au-delà de sa butée : son poids la retenait à quelques millimètres
            // why: un moyeu bien plus léger que ce qu'il porte tremble dans le calcul, et tout l'objet avec lui ; il pèse son poids mais tourne moins volontiers
            // Une soupape ou une pédale qui coulisse n'est pas un moyeu.
            bool moyeu = l.braque > 0 || std::any_of(liaisons_.begin(), liaisons_.end(), [&](auto& r) { return r.l.genre == Genre::Roue && m_.corpsDe[r.a] == m_.corpsDe[x.b]; });
            Vec3 i = B.GetMotionProperties()->GetInverseInertiaDiagonal();
            if (moyeu) B.GetMotionProperties()->SetInverseInertia(Vec3::sMin(i, Vec3::sReplicate(1 / INERTIE_MOYEU)), B.GetMotionProperties()->GetInertiaRotation());
            break;
        }
        case Genre::Rotule: {  // une bille dans sa coupelle : le centre tient, tout le reste tourne
            if (l.muscle > 0) { rotule(x, A, B); break; }
            using E = SixDOFConstraintSettings;
            E s;
            s.mSpace = EConstraintSpace::LocalToBodyCOM;
            s.mPosition1 = RVec3(p - ca); s.mPosition2 = RVec3(p - cb);
            for (auto a : {E::TranslationX, E::TranslationY, E::TranslationZ}) s.MakeFixedAxis(a);
            for (auto a : {E::RotationX, E::RotationY, E::RotationZ}) s.mMaxFriction[a] = l.frottement;
            x.c = s.Create(A, B);
            break;
        }
        case Genre::Cable: {
            DistanceConstraintSettings s;
            s.mSpace = EConstraintSpace::LocalToBodyCOM;
            s.mPoint1 = RVec3(p - ca); s.mPoint2 = RVec3(v(l.lieu2) - cb);
            s.mMinDistance = 0; s.mMaxDistance = l.longueur > 0 ? l.longueur : (v(l.lieu2) - p).Length();
            x.c = s.Create(A, B);
            break;
        }
        case Genre::Engrenage: {
            GearConstraintSettings s;
            s.mSpace = EConstraintSpace::LocalToBodyCOM;
            s.mHingeAxis1 = axe; s.mHingeAxis2 = v(l.axe2); s.mRatio = -1 / l.rapport;  // chez Jolt, un rapport positif inverse le sens
            x.c = s.Create(A, B);
            // Une fraction p/q simple donne le pas : les deux roues se retrouvent dent pour dent tous les 2 pi / p.
            x.dent = 0;
            for (int q = 1; q <= 200 && x.dent == 0; ++q) { float n = std::round(l.rapport * q); if (n != 0 && std::fabs(n / q - l.rapport) < 1e-6f * std::fabs(l.rapport)) x.dent = 2 * JPH_PI / std::fabs(n); }
            break;
        }
        case Genre::Ressort: case Genre::Courroie: break;  // des forces, calculées dans avant()
        case Genre::Differentiel: break;                   // trois corps : lié dans articuler(), quand les deux moitiés le sont
    }
    x.ca = A.GetID(); x.cb = B.GetID();
    // why: lourd sur des pieds légers, 14 tours ne suffisaient pas à défaire les poussées gardées du pas d'avant : la tour posée repartait avec 360 J de trop. Un véhicule garde son réglage.
    if (x.c && l.genre != Genre::Cable && !l.muscle) x.c->SetNumVelocityStepsOverride(m_.exemplaires[x.ex].actif->machine.presente ? 14 : 80);
    if (x.c) m_.monde.AddConstraint(x.c);
}

// Tout ce dont `articuler` dépend, et tout ce qu'il change.
void Mecanique::releve(std::vector<uint32_t>& r) const {
    r.clear(); r.reserve(4 * liaisons_.size() + 2 * m_.corps.size() + m_.corpsDe.size());
    for (auto& l : liaisons_) { r.push_back(l.rompu | (l.c != nullptr) << 1); for (auto id : {l.ca, l.cb, l.cc}) r.push_back(id.GetIndexAndSequenceNumber()); }
    for (size_t c = 0; c < m_.corps.size(); ++c) { r.push_back(m_.corps[c].GetIndexAndSequenceNumber()); r.push_back(uint32_t(m_.membres[c][0])); }
    for (int c : m_.corpsDe) r.push_back(uint32_t(c));
    for (auto& l : loquets_) r.push_back(uint32_t(l.etat) | l.rompu << 4);
}
void Mecanique::articuler() {
    if (liaisons_.empty()) return;
    // why: une explosion le demande à chaque pièce heurtée, presque toujours sans que rien n'ait cédé
    static thread_local std::vector<uint32_t> ici; releve(ici); if (ici == releve_) return;
    reprendreLoquets();
    // Un corps qui a perdu ce qui le tenait n'est plus à sa place : il se cogne aux autres, et les dents qui l'entraînaient n'engrènent plus.
    std::vector<char> perdu(m_.corps.size(), 0);
    for (auto& l : liaisons_) if (l.rompu && retient(l.l.genre) && m_.corpsDe[l.b] >= 0) perdu[m_.corpsDe[l.b]] = 1;
    for (auto& l : liaisons_) if (!l.rompu && retient(l.l.genre) && m_.corpsDe[l.b] >= 0) perdu[m_.corpsDe[l.b]] = 0;
    auto libre = [&](int g) { return m_.corpsDe[g] >= 0 && perdu[m_.corpsDe[g]]; };
    for (auto& l : liaisons_) if (!l.rompu && (l.l.genre == Genre::Engrenage || l.l.genre == Genre::Differentiel || l.l.genre == Genre::Courroie) && (libre(l.a) || libre(l.b))) l.rompu = true;  // un embrayage sorti de sa cloche n'entraîne plus rien non plus
    for (auto& l : liaisons_) {
        Body *A = l.rompu ? nullptr : corps(l.a), *B = l.rompu ? nullptr : corps(l.b);
        bool va = A && B && A != B;
        if (va && l.ca == A->GetID() && l.cb == B->GetID()) continue;
        delier(l);
        if (va) lier(l);
    }
    // Les deux moitiés d'un différentiel ; la première porte la liaison. L'une perdue, l'autre n'est plus entraînée.
    for (size_t i = 0; i < liaisons_.size(); ++i) {
        auto& d = liaisons_[i];
        if (d.l.genre != Genre::Differentiel) continue;
        d.jumelle = -1;
        for (size_t j = 0; j < liaisons_.size() && d.jumelle < 0; ++j) if (auto& r = liaisons_[j]; j != i && r.l.genre == Genre::Differentiel && r.ex == d.ex && !d.ca.IsInvalid() && r.ca == d.ca && r.cb != d.cb) d.jumelle = int(j);
        const BodyID droite = d.jumelle > int(i) ? liaisons_[d.jumelle].cb : BodyID();
        if (d.c && d.cc == droite) continue;
        if (d.c) m_.monde.RemoveConstraint(d.c);
        d.c = nullptr; d.cc = droite;
        if (droite.IsInvalid()) continue;
        d.c = new Differentiel(*corps(d.b), *corps(liaisons_[d.jumelle].b), *corps(d.a), v(d.l.axe).Normalized());
        d.c->SetNumVelocityStepsOverride(14); m_.monde.AddConstraint(d.c);
    }
    for (auto& l : liaisons_) if (!l.l.came.points.empty()) {
        if (l.guide < 0) for (size_t j = 0; j < liaisons_.size(); ++j) if (liaisons_[j].ex == l.ex && liaisons_[j].l.id == l.l.came.liaison) l.guide = int(j);
        const Vive* g = l.guide < 0 ? nullptr : &liaisons_[l.guide]; const auto en = [&](int m, BodyID c) { return m < 0 || (m_.corpsDe[m] >= 0 && m_.corps[m_.corpsDe[m]] == c); };
        const bool sens = g && g->cb == l.ca; const BodyID autre = !g || !g->c || !l.c || (!sens && g->ca != l.ca) ? BodyID() : sens ? g->ca : g->cb;
        const bool va = !autre.IsInvalid() && g->l.genre == Genre::Charniere && l.l.genre == Genre::Charniere && ((en(l.l.came.a, autre) && en(l.l.came.b, l.cb)) || (en(l.l.came.b, autre) && en(l.l.came.a, l.cb)));
        if (l.came && va && static_cast<Came*>(l.came.GetPtr())->mene == l.c && static_cast<Came*>(l.came.GetPtr())->guide == g->c) continue;
        if (l.came) m_.monde.RemoveConstraint(l.came);
        l.came = nullptr; if (!va) continue;
        l.came = new Came(*corps(l.a), *corps(l.b), *corps(sens ? g->a : g->b), static_cast<HingeConstraint*>(l.c.GetPtr()), static_cast<HingeConstraint*>(g->c.GetPtr()), sens ? 1.f : -1.f, v(l.l.axe).Normalized(), v(g->l.axe).Normalized(), l.l.came.points);
        l.came->SetNumVelocityStepsOverride(14); m_.monde.AddConstraint(l.came);
    }
    // Chaque roue dentée se cale sur le pivot qui la porte.
    auto pivot = [&](BodyID roue, const V3& a) {
        for (size_t i = 0; i < liaisons_.size(); ++i) {
            auto& h = liaisons_[i];
            if (h.c && h.cb == roue && (h.l.genre == Genre::Charniere || h.l.genre == Genre::Arbre || h.l.genre == Genre::Roue) && std::fabs(v(h.l.axe).Normalized().Dot(v(a).Normalized())) > .99f) return int(i);
        }
        return -1;
    };
    for (auto& e : liaisons_) if (e.c) {
        if (e.l.genre == Genre::Engrenage) { e.pivot[0] = pivot(e.ca, e.l.axe); e.pivot[1] = pivot(e.cb, e.l.axe2); }
        if (e.l.genre == Genre::Differentiel) { e.pivot[0] = pivot(e.cb, e.l.axe); e.pivot[1] = pivot(e.cc, e.l.axe); e.pivot[2] = pivot(e.ca, e.l.axe); e.dent = 2 * JPH_PI; }
    }
    // Ce qui est articulé ensemble ne se cogne pas : les butées font ce travail.
    std::vector<int> p(m_.corps.size());
    std::iota(p.begin(), p.end(), 0);
    auto racine = [&](int i) { while (p[i] != i) i = p[i] = p[p[i]]; return i; };
    std::vector<char> pris(p.size(), 0);
    for (auto& l : liaisons_) if (!l.ca.IsInvalid() && (retient(l.l.genre) || (!libre(l.a) && !libre(l.b)))) { int a = m_.corpsDe[l.a], b = m_.corpsDe[l.b]; p[racine(a)] = racine(b); pris[a] = pris[b] = 1; }
    for (auto& l : loquets_) if (l.etat == Pene::Pris && l.c) { int a = m_.corpsDe[l.a], b = m_.corpsDe[l.b]; p[racine(a)] = racine(b); pris[a] = pris[b] = 1; }  // sorti de ses gonds, un battant pris par son pêne garde sa place dans le cadre
    groupe_.assign(p.size(), -1);
    auto& bi = m_.monde.GetBodyInterfaceNoLock();
    for (size_t c = 0; c < p.size(); ++c) {
        groupe_[c] = racine(int(c));
        int ex = m_.grains[m_.membres[c][0]].exemplaire;
        if (m_.exemplaires[ex].actif->liaisons.empty()) continue;
        if (!muscles_.empty() && contacts(ex, int(c))) continue;
        // why: un identifiant neuf à chaque casse garderait des contacts oubliés ; le premier grain de l'ensemble suffit
        bi.SetCollisionGroup(m_.corps[c], pris[c] ? CollisionGroup(filtre_, CollisionGroup::GroupID(m_.membres[groupe_[c]][0]), 0) : CollisionGroup());
    }
    releve(releve_);
}
void Mecanique::suivre(int g, int premier, Vec3 n, float d) {
    auto moitie = [&](const V3& p) { return premier + (v(p).Dot(n) < d ? 1 : 0); };
    for (auto& l : liaisons_) {
        if (l.a == g) l.a = moitie(l.l.lieu);
        if (l.b == g) l.b = moitie(l.l.genre == Genre::Ressort || l.l.genre == Genre::Cable ? l.l.lieu2 : v(l.chez()));
    }
    for (auto& l : loquets_) { if (l.a == g) l.a = moitie(l.l.lieu); if (l.b == g) l.b = moitie(l.l.lieu2); }
    for (auto& m : machines_) for (auto& o : m.grains) if (auto it = std::find(o.begin(), o.end(), g); it != o.end()) { *it = premier; o.push_back(premier + 1); }
}
std::vector<int> Mecanique::ensemble(int c) const {
    std::vector<int> r;
    if (size_t(c) >= groupe_.size()) return {c};
    for (size_t i = 0; i < groupe_.size(); ++i) if (groupe_[i] == groupe_[c]) r.push_back(int(i));
    return r;
}
int Mecanique::porteur(int g) const {
    for (auto& l : liaisons_) if (!l.rompu && (l.a == g || l.b == g)) if (int c = m_.corpsDe[l.a == g ? l.b : l.a]; c >= 0) return c;
    return -1;
}
Vec3 Mecanique::axe(int g) const { for (auto& l : liaisons_) if (!l.rompu && l.b == g) return v(l.l.axe); return Vec3::sAxisY(); }
Vec3 Mecanique::bras(int g) const { for (auto& l : liaisons_) if (!l.rompu && l.b == g) return v(m_.grains[g].centre) - v(l.l.lieu); return Vec3::sAxisX(); }
void Mecanique::pousser(int ex, const Liaison& q, float vitesse) {
    for (auto& l : liaisons_) if (l.ex == ex && l.l.id == q.id && l.c && l.l.genre == Genre::Charniere) {
        Body &A = *corps(l.a), &B = *corps(l.b);
        Vec3 axe = A.GetRotation() * v(l.l.axe) * (l.l.max >= -l.l.min ? 1.f : -1.f), r = Vec3(B.GetCenterOfMassPosition() - A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass()));
        r -= axe * axe.Dot(r);
        Vec3 w = axe * (vitesse / std::max(r.Length(), .05f));
        auto& bi = m_.monde.GetBodyInterfaceNoLock();
        bi.ActivateBody(l.ca); bi.ActivateBody(l.cb);
        bi.AddLinearAndAngularVelocity(l.cb, w.Cross(r), w);
        return;
    }
}
bool Mecanique::battre(int ex, const Liaison& q, float vitesse, float& part, bool envers) {
    // Verrouillé, il ne fait qu'un avec ce qui le porte : pas de charnière à faire tourner, et pourtant elle est là.
    for (auto& l : liaisons_) if (l.ex == ex && l.l.id == q.id && !l.rompu && !l.c && m_.corpsDe[l.a] >= 0 && m_.corpsDe[l.a] == m_.corpsDe[l.b]) { part = envers; return true; }
    for (auto& l : liaisons_) if (l.ex == ex && l.l.id == q.id && l.c && l.l.genre == Genre::Charniere) {
        const Body &A = *corps(l.a), &B = *corps(l.b);
        const float loin = l.l.max >= -l.l.min ? 1.f : -1.f, bout = loin > 0 ? l.l.max : l.l.min, sens = envers ? -loin : loin;
        part = std::fabs(bout) > 1e-3f ? static_cast<const HingeConstraint*>(l.c.GetPtr())->GetCurrentAngle() / bout : 1;
        if (envers) part = 1 - part;
        if (vitesse == 0) return true;
        if (vitesse < 0) for (auto& k : loquets_) if (k.ex == ex) for (int o : k.ouvertures) if (auto& a = *m_.exemplaires[ex].actif; a.liaisons[a.ouvertures[o].liaisons[0]].id == q.id) k.mene = 1 / 60.f;
        Vec3 axe = A.GetRotation() * v(l.l.axe) * sens, r = Vec3(B.GetCenterOfMassPosition() - A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass()));
        Vec3 w = axe * (vitesse - (B.GetAngularVelocity() - A.GetAngularVelocity()).Dot(axe));
        auto& bi = m_.monde.GetBodyInterfaceNoLock();
        bi.ActivateBody(l.ca); bi.ActivateBody(l.cb);
        bi.AddLinearAndAngularVelocity(l.cb, w.Cross(r - axe * axe.Dot(r)), w);
        return true;
    }
    return false;
}
void Mecanique::caler(int ex, const Liaison& q, bool tient) {
    for (auto& l : liaisons_) if (l.ex == ex && l.l.id == q.id && l.c && l.l.genre == Genre::Charniere) {
        const Body &A = *corps(l.a), &B = *corps(l.b);
        // Le poids du battant et de ce qui pend après, au bout de son bras ; une fois et demie, pour qu'une secousse ne le fasse pas tomber.
        float poids = 1 / B.GetMotionProperties()->GetInverseMass(), bras = float((B.GetCenterOfMassPosition() - A.GetCenterOfMassTransform() * RVec3(v(l.l.lieu) - A.GetShape()->GetCenterOfMass())).Length());
        std::vector<int> vus{m_.corpsDe[l.b]};
        for (auto& s : liaisons_) if (s.c && s.ca == l.cb && std::find(vus.begin(), vus.end(), m_.corpsDe[s.b]) == vus.end()) { vus.push_back(m_.corpsDe[s.b]); poids += 1 / corps(s.b)->GetMotionProperties()->GetInverseMass(); }
        l.cale = tient ? 1.5f * poids * 9.81f * bras : 0;
        static_cast<HingeConstraint*>(l.c.GetPtr())->SetMaxFrictionTorque(l.l.frottement + l.cale);
        return;
    }
}
void Mecanique::roues(std::vector<Roue>& r) const {
    for (auto& l : liaisons_) if (l.l.genre == Genre::Roue && l.l.aplati > 0 && m_.corpsDe[l.b] >= 0) {
        int gomme = -1; float haut = 0;
        for (int g : m_.membres[m_.corpsDe[l.b]]) if (g != l.b && m_.grains[g].exemplaire == l.ex) { float bas, h; m_.etendue(g, v(l.l.axe).GetNormalizedPerpendicular(), bas, h); if (h - bas > haut + 1e-4f) { haut = h - bas; gomme = g; } }
        if (gomme >= 0) r.push_back({l.ex, m_.grains[gomme].piece, gomme, l.l.rayon, l.l.aplati, false, bool(l.c), l.effort});
    }
}
bool Mecanique::gond(int ex, const std::string& id, Gond& g) const {
    for (auto& l : liaisons_) if (l.ex == ex && l.l.id == id && l.c && l.l.genre == Genre::Charniere) {
        const Body& A = *corps(l.a);
        g.lieu = v(Vec3(A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass()))); g.axe = v(A.GetRotation() * v(l.l.axe));
        g.angle = static_cast<const HingeConstraint*>(l.c.GetPtr())->GetCurrentAngle(); g.min = l.l.min; g.max = l.l.max;
        if (float x[2], p[2]; l.came) if (const float t = static_cast<Came*>(l.came.GetPtr())->guide->GetCurrentAngle(); Came::limites(l.l.came.points, t, t, x, p)) { g.min = std::max(g.min, x[0]); g.max = std::min(g.max, x[1]); }
        return true;
    }
    return false;
}
float Mecanique::pression(BodyID id) const {
    float f = 0;
    for (auto& l : liaisons_) if (l.c && l.souple && l.cb == id && l.l.force <= PRESSION) f += l.l.force;
    return f;
}
bool Mecanique::voie(BodyID id, Voie& q) const {
    const Vive* une = nullptr; bool ouvre = false, seule = true;
    for (auto& l : liaisons_) if (l.c && !l.l.muscle && retient(l.l.genre) && (l.ca == id || l.cb == id)) {
        const bool mobile = l.cb == id && (l.l.genre == Genre::Charniere || (l.l.genre == Genre::Suspension && l.l.braque <= 0));
        bool o = false;
        if (mobile) { auto& a = *m_.exemplaires[l.ex].actif; for (auto& x : a.ouvertures) o |= a.liaisons[x.liaisons[0]].id == l.l.id; }
        if (une || !mobile) seule = false;
        if (mobile && (!une || (o && !ouvre))) { une = &l; ouvre = o; }
    }
    // Une pièce tenue par deux bouts, un maillon, une bielle, n'a pas de mouvement à elle.
    if (!une || (!ouvre && !seule)) return false;
    // Un pêne l'arrête : elle ne fait plus qu'un avec ce qui la porte, et tirer dessus tire tout.
    if (auto& a = *m_.exemplaires[une->ex].actif; ouvre) for (size_t k = 0; k < a.ouvertures.size(); ++k) if (a.liaisons[a.ouvertures[k].liaisons[0]].id == une->l.id && pris(une->ex, int(k))) return false;
    if (une->cran) return false;
    const Body &A = *corps(une->a), &B = *corps(une->b);
    const Vec3 p = v(une->l.lieu); const RVec3 la = A.GetCenterOfMassTransform() * RVec3(p - A.GetShape()->GetCenterOfMass());
    q.lieu = Vec3(la); q.axe = A.GetRotation() * v(une->l.axe); q.tourne = une->l.genre == Genre::Charniere; q.ouvre = ouvre;
    q.bas = une->l.min; q.haut = une->l.max; q.libre = q.tourne && q.haut - q.bas >= 2 * JPH_PI;
    q.ici = q.tourne ? static_cast<const HingeConstraint*>(une->c.GetPtr())->GetCurrentAngle() : q.axe.Dot(Vec3(B.GetCenterOfMassTransform() * RVec3(une->chez() - B.GetShape()->GetCenterOfMass()) - la));
    q.frotte = q.tourne ? static_cast<const HingeConstraint*>(une->c.GetPtr())->GetMaxFrictionTorque() : static_cast<const SixDOFConstraint*>(une->c.GetPtr())->GetMaxFriction(SixDOFConstraint::EAxis::TranslationY);
    return true;
}
std::vector<int> Mecanique::abrites(const std::function<float(int)>& gros) const {
    std::vector<int> r;
    for (auto& m : machines_) {
        const int bloc = m.grains[0].empty() ? -1 : m_.corpsDe[m.grains[0][0]];
        if (bloc < 0 || size_t(bloc) >= groupe_.size()) continue;
        int hote = -1; float x = 0; r.resize(groupe_.size(), -1);
        for (size_t c = 0; c < groupe_.size(); ++c) if (groupe_[c] == groupe_[bloc]) if (float y = gros(int(c)); hote < 0 || y > x) { hote = int(c); x = y; }
        for (size_t c = 0; c < groupe_.size(); ++c) if (groupe_[c] == groupe_[bloc] && int(c) != hote) r[c] = hote;
    }
    return r;
}
bool Mecanique::roule(BodyID id) const {
    for (auto& l : liaisons_) if (l.l.genre == Genre::Roue && l.c && l.cb == id) return true;
    return false;
}
void Mecanique::reserves(double dt, const std::function<void(int, int, double)>& f) const {
    for (auto& l : liaisons_) if (!l.ca.IsInvalid() && l.l.raideur > 0 && (l.l.genre == Genre::Suspension || l.l.genre == Genre::Ressort)) {
        const Bouts p = bouts(l); float a = p.f - .5f * l.l.raideur * p.vit * float(dt);  // why: les positions ont un demi-pas d'avance ; sans ce retour, un choc paraît tendre le ressort sans rien coûter
        if (l.l.genre == Genre::Suspension) a = p.f > 0 ? std::max(0.f, a) : 0;
        if (const int i = m_.corpsDe[l.a], j = m_.corpsDe[l.b]; i >= 0 && j >= 0) f(i, j, .5 * a * a / l.l.raideur);
    }
}
Mecanique::Bouts Mecanique::bouts(const Vive& l) const {
    const Body &A = *corps(l.a), &B = *corps(l.b); const bool s = l.l.genre == Genre::Suspension;
    const RVec3 pa = A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass()), pb = B.GetCenterOfMassTransform() * ((s ? l.chez() : v(l.l.lieu2)) - B.GetShape()->GetCenterOfMass());
    // why: coulissée de travers, faussée ou arrachée, elle poussait ses deux bouts sur deux lignes : la paire faisait tourner le tout sans que rien ne la paie. Une suspension pousse donc les deux au même point.
    const Vec3 d = Vec3(pb - pa), axe = s ? A.GetRotation() * v(l.l.axe) : d.NormalizedOr(Vec3::sAxisY());
    const float x = s ? d.Dot(axe) : (v(l.l.lieu2) - v(l.l.lieu)).Length() - d.Length(), f = l.l.charge + l.l.raideur * x;  // positif : comprimé
    const RVec3 qa = s ? pb : pa; return {qa, pb, axe, s ? std::max(0.f, f) : f, (B.GetPointVelocity(pb) - A.GetPointVelocity(qa)).Dot(axe) * (s ? 1 : -1)};
}
bool Mecanique::repos() const {
    for (auto& m : machines_) if (m.e.tourne || m.demarreur > 0 || m.e.regime > 1 || std::any_of(m.trous.begin(), m.trous.end(), [](auto& t) { return t.debit > 0; })) return false;
    return true;
}
bool Mecanique::force(int ex) const {
    for (auto& m : muscles_) if (m.ex == ex) return true;
    return false;
}
// Moteur arrêté, rien. En marche : ce que les roues reçoivent, de quoi lancer les pièces qu'il fait tourner, et l'effort du volant.
// why: le camion lâché de cinq mètres, moteur éteint, repartait du sol avec quatre cents joules : ce qui tient un arbre ou une roue sur son axe pendant le choc passait pour du travail du moteur.
void Mecanique::donne(double dt, const std::function<void(int, double)>& f) const {
    for (auto& l : liaisons_) if (l.c && !l.ca.IsInvalid() && !mene(l.ex)) {
        if (l.l.muscle) { if (const int i = m_.corpsDe[l.b]; l.donne != 0 && i >= 0) f(i, l.donne); continue; }  // ce qu'il retient ne revient pas au choc
        double J = l.donne; const bool arbre = l.l.genre == Genre::Arbre && (l.l.suit || std::any_of(machines_.begin(), machines_.end(), [&](auto& m) { return m.palier >= 0 && &liaisons_[m.palier] == &l; })), volant = l.l.genre == Genre::Suspension && l.l.braque > 0;
        if (arbre || volant) if (auto m = std::find_if(machines_.begin(), machines_.end(), [&](auto& m) { return m.e.exemplaire == l.ex; }); m != machines_.end() && (m->e.tourne || m->demarreur > 0)) {
            const Body &A = *corps(l.a), &B = *corps(l.b); const Vec3 w = B.GetAngularVelocity() - A.GetAngularVelocity();
            if (arbre) if (auto* c = static_cast<const HingeConstraint*>(l.c.GetPtr()); c->GetMotorState() != EMotorState::Off) {
                const Vec3 u = A.GetRotation() * v(l.l.axe); const float vise = c->GetTargetAngularVelocity(), k = B.IsDynamic() ? u.Dot(B.GetInverseInertia().Multiply3x3(u)) : 0;
                if (k > 0) J += std::clamp(c->GetTotalLambdaMotor() * w.Dot(u), 0.f, .5f * vise * vise / k);
            }
            if (volant && m->e.conducteur) J += std::clamp(double(static_cast<const SixDOFConstraint*>(l.c.GetPtr())->GetTotalLambdaMotorRotation().GetY() * w.Dot(A.GetRotation() * Vec3::sAxisY())), 0., ASSISTANCE * dt);
        }
        if (const int i = m_.corpsDe[l.b]; J > 0 && i >= 0) f(i, J);
    }
}
void Mecanique::portes(const std::function<void(int, int)>& f) const {
    for (auto& p : prises_) if (p.c && m_.corpsDe[p.main] >= 0 && m_.corpsDe[p.objet] >= 0) {
        const int ex = m_.grains[p.main].exemplaire, quoi = m_.grains[p.objet].exemplaire;
        if (std::none_of(muscles_.begin(), muscles_.end(), [&](auto& r) { return r.ex == ex && r.monture >= 0 && m_.grains[r.monture].exemplaire == quoi; })) f(m_.corpsDe[p.main], m_.corpsDe[p.objet]);  // un volant ne se porte pas
    }
}
Mecanique::Machine* Mecanique::de(int ex) { for (auto& m : machines_) if (m.e.exemplaire == ex) return &m; return nullptr; }

// MARK: un pas
void Mecanique::relever(float dt) { for (auto& l : liaisons_) if (l.came) static_cast<Came*>(l.came.GetPtr())->relever(m_.monde.GetGravity(), dt); }
void Mecanique::avant(double dt) {
    if (liaisons_.empty()) return;
    if (!muscles_.empty()) { gestes(float(dt)); equilibre(float(dt)); passes(dt); }
    pendus_.clear();
    if (!muscles_.empty()) for (auto& l : liaisons_)
        if (!l.rompu && !l.cb.IsInvalid() && !m_.grains[l.b].segment() && std::any_of(muscles_.begin(), muscles_.end(), [&](auto& r) { return r.ex == l.ex; })) {
            const auto& c = m_.membres[m_.corpsDe[l.b]];
            if (std::none_of(c.begin(), c.end(), [&](int g) { return m_.grains[g].segment(); })) pendus_.push_back(l.cb);
        }
    std::sort(pendus_.begin(), pendus_.end());
    for (auto& p : prises_) p.age = p.age < 0 ? std::min(0, p.age + std::max(1, int(std::lround(dt / Simulation::PAS)))) : p.age + 1;  // sous zéro, une durée : elle ne s'allonge pas quand le pas double
    if (!prises_.empty() || !ouvertes_.empty()) serrer();
    auto& bi = m_.monde.GetBodyInterfaceNoLock();
    const float h = float(dt);
    const auto inverse = [](const Body& k, RVec3 p, Vec3 u) { if (!k.IsDynamic()) return 0.f; const Vec3 r = Vec3(p - k.GetCenterOfMassPosition()).Cross(u); return k.GetMotionProperties()->GetInverseMass() + r.Dot(k.GetInverseInertia().Multiply3x3(r)); };  // combien ce point cède à une poussée
    // Les ressorts se lisent tous sur les vitesses du début du pas, puis poussent ensemble : sinon le second amortit ce que le premier vient de donner.
    struct Pousse { Body *a, *b; Vec3 q; RVec3 pa, pb; };
    std::vector<Pousse> pousses; std::vector<Vive*> courroies;
    for (auto& l : liaisons_) {
        if (l.ca.IsInvalid() || mene(l.ex)) continue;
        Body &A = *corps(l.a), &B = *corps(l.b);
        if (l.l.genre == Genre::Roue || l.l.genre == Genre::Charniere) {
            Vec3 axe = A.GetRotation() * v(l.l.axe);
            l.w = (B.GetAngularVelocity() - A.GetAngularVelocity()).Dot(axe);
        }
        if (!A.IsActive() && !B.IsActive()) continue;
        if (l.l.genre == Genre::Suspension || l.l.genre == Genre::Ressort) {
            const Bouts p = bouts(l); const float sens = l.l.genre == Genre::Suspension ? 1 : -1;
            // why: une glissière n'avait que son amorti, qui ralentit sans jamais arrêter ; dans une épave penchée de six degrés, un galet de vitre descendait à 6 mm/s pendant une minute et tenait tout éveillé.
            if (l.l.genre == Genre::Suspension && l.c) static_cast<SixDOFConstraint*>(l.c.GetPtr())->SetMaxFriction(SixDOFConstraint::EAxis::TranslationY, (FILM + (GLISSIERE - FILM) * std::exp(-std::fabs(p.vit) / FILM_VITE)) * l.cote + l.l.frottement);
            // why: cassé, un ressort peut ne plus tenir qu'un gramme de fil ; compté tel quel sur tout un pas, son amorti le renvoyait plus vite qu'il n'arrivait, et il partait à 2 000 m/s.
            // En un pas, l'amorti arrête au plus ce qu'il freine, et la raideur ramène au plus à sa longueur ce qu'elle pousse.
            const float cede = h * (inverse(A, p.pa, p.axe) + inverse(B, p.pb, p.axe));
            const float f = p.f * std::min(1.f, 1 / std::max(l.l.raideur * h * cede, 1e-9f)) + std::min(l.l.amorti, 1 / std::max(cede, 1e-9f)) * p.vit;
            pousses.push_back({&A, &B, p.axe * (f * h * sens), p.pa, p.pb});
            if (l.l.genre == Genre::Ressort) {
                l.effort += (std::fabs(f) - l.effort) * std::min(1.f, h / LISSAGE);
                const float repos = (v(l.l.lieu2) - v(l.l.lieu)).Length(), ecart = std::fabs(Vec3(p.pb - p.pa).Length() - repos);
                l.sorti = l.l.max < 4 ? ecart > std::max(-l.l.min, l.l.max) + BOUT : l.l.raideur <= 0 && ecart > repos;
            }
        } else if (l.l.genre == Genre::Courroie || l.l.genre == Genre::Differentiel) courroies.push_back(&l);
    }
    // why: trois gonds sur un même axe retiennent la même chose ; l'arrondi leur faisait tirer l'un contre l'autre, un peu plus à chaque pas, et un capot cassait au bout de 75 s de route plate. Le vrai métal se détend :
    // à chaque pas une liaison d'un véhicule oublie ce qu'elle retenait et le retrouve dans le pas même ; toutes y passent en moins d'une seconde.
    for (size_t n = liaisons_.size(); n--;) if (auto& l = liaisons_[++oublie_ %= liaisons_.size()]; l.c && !l.l.muscle && m_.exemplaires[l.ex].actif->machine.presente) { l.c->ResetWarmStart(); break; }
    // why: donnée d'un coup, sa poussée passait pour un choc contre ce qui porte : le pied d'une tour posée, que son ressort appuie, rebondissait du sol à chaque pas. Une force, elle, ne rebondit pas.
    const auto pousser = [h](Body& k, Vec3 q, RVec3 p) { if (k.IsDynamic() && k.IsActive()) k.AddForce(q / h, p); else k.AddImpulse(q, p); };
    for (auto& p : pousses) { pousser(*p.a, p.q, p.pa); pousser(*p.b, -p.q, p.pb); }
    for (auto* c : courroies) {
        auto& l = *c;
        Body &A = *corps(l.a), &B = *corps(l.b);
        // Elle tire tant qu'elle adhère ; au-delà de son couple, elle glisse.
        Vec3 a = A.GetRotation() * v(l.l.axe), b = B.GetRotation() * v(l.l.axe2);
        float ia = a.Dot(A.GetInverseInertia().Multiply3x3(a)), ib = b.Dot(B.GetInverseInertia().Multiply3x3(b)), r = l.l.rapport;
        float ecart = A.GetAngularVelocity().Dot(a) * r - B.GetAngularVelocity().Dot(b);
        const float adhere = (l.l.genre == Genre::Differentiel ? l.l.frottement : l.l.couple) * h;  // un différentiel frotte un peu : ses deux arbres tendent à tourner ensemble
        float q = std::clamp(ecart / (ib + r * r * ia), -adhere, adhere);
        B.AddAngularImpulse(b * q); A.AddAngularImpulse(-a * (q * r));
    }
    // why: rien ne frottait au bout d'un câble, et un culbuteur pendu dans un moteur arraché s'y balançait sans fin, toute l'épave éveillée avec lui. Ses attaches frottent selon ce qu'il tire, sans jamais faire repartir en arrière.
    for (auto& l : liaisons_) if (l.l.genre == Genre::Cable && l.c && l.effort > 0 && !mene(l.ex)) {
        Body &A = *corps(l.a), &B = *corps(l.b);
        if (!A.IsActive() && !B.IsActive()) continue;
        const auto tourne = [](const Body& k, Vec3 u) { return k.IsDynamic() ? u.Dot(k.GetInverseInertia().Multiply3x3(u)) : 0.f; };
        const RVec3 pa = A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass()), pb = B.GetCenterOfMassTransform() * (v(l.l.lieu2) - B.GetShape()->GetCenterOfMass());
        const Vec3 d = Vec3(pb - pa); const float loin = d.Length(), couple = ATTACHE * l.effort * h;
        if (loin > 2 * ATTACHE_RAYON) {  // il tourne autour de son attache
            const Vec3 u = d / loin; Vec3 vt = B.GetPointVelocity(pb) - A.GetPointVelocity(pa); vt -= u * vt.Dot(u);
            if (const float w = vt.Length(); w > 1e-5f) { const Vec3 e = vt / w, q = e * std::min(couple / loin, w / (inverse(A, pa, e) + inverse(B, pb, e))); if (A.IsDynamic()) A.AddImpulse(q, pa); if (B.IsDynamic()) B.AddImpulse(-q, pb); }
        }
        const Vec3 r = B.GetAngularVelocity() - A.GetAngularVelocity();  // et ce qui y pend tourne sur lui-même
        if (const float w = r.Length(); w > 1e-4f) { const Vec3 e = r / w, q = e * std::min(couple, w / (tourne(A, e) + tourne(B, e))); if (A.IsDynamic()) A.AddAngularImpulse(q); if (B.IsDynamic()) B.AddAngularImpulse(-q); }
    }
    if (!loquets_.empty()) loquetsAvant(h);
    for (auto& m : machines_) { conduire(m, h); tourner(m, h); couler(m, h); }
    for (auto& l : liaisons_) if (l.l.genre == Genre::Arbre && l.c && l.l.suit && !mene(l.ex)) {
        Machine* m = de(l.ex);
        if (!m) continue;
        float w = l.l.suit == 1 ? m->e.regime / TOUR : m->tours * m->f.pont;
        auto* c = static_cast<HingeConstraint*>(l.c.GetPtr());
        bool mu = std::fabs(w) > .1f;
        c->SetMotorState(mu ? EMotorState::Velocity : EMotorState::Off);
        c->SetTargetAngularVelocity(std::clamp(w * l.l.rapport, -REGIME_OBJET, REGIME_OBJET));
        if (mu && !corps(l.b)->IsActive()) bi.ActivateBody(l.cb);
    }
}

// Une charnière qui arrive à sa butée : l'énergie qu'elle y laisse est celle de la rotation disparue pendant le pas.
void Mecanique::ecouter(Vive& l, double t) {
    if (l.l.genre != Genre::Charniere || l.l.max - l.l.min >= 2 * JPH_PI || std::fabs(l.w) < BUTE_MINI) return;
    Body &A = *corps(l.a), &B = *corps(l.b);
    float angle = static_cast<HingeConstraint*>(l.c.GetPtr())->GetCurrentAngle(), sens = l.w > 0 ? 1.f : -1.f;
    if ((l.w > 0 ? l.l.max - angle : angle - l.l.min) > .03f) return;
    Vec3 axe = A.GetRotation() * v(l.l.axe), lieu = Vec3(A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass()));
    float w = (B.GetAngularVelocity() - A.GetAngularVelocity()).Dot(axe) * sens;
    if (w > .5f * std::fabs(l.w)) return;
    float bras = 0;
    auto inertie = [&](const Body& c) {
        if (c.IsStatic()) return 1e9f;
        Vec3 r = Vec3(c.GetCenterOfMassPosition()) - lieu; r -= axe * r.Dot(axe); bras = std::max(r.Length(), .01f);
        return 1 / std::max(axe.Dot(c.GetInverseInertia().Multiply3x3(axe)), 1e-9f) + bras * bras / std::max(c.GetMotionProperties()->GetInverseMass(), 1e-9f);
    };
    float ia = inertie(A), ib = inertie(B), i = ia * ib / (ia + ib);
    bruits_.push_back({false, t, l.a, l.b, lieu, .5f * i * (l.w * l.w - std::min(w * w, l.w * l.w)), std::fabs(l.w) * bras, i / (bras * bras)});
}

// Les vitesses de deux roues dentées se suivent, à l'erreur du calcul près ; ici leurs dents reviennent en face.
// why: GearConstraint sait le faire, mais il replie l'écart sur un tour entier : à 17 dents contre 23, un tour de la seconde y passe pour un écart.
void Mecanique::caler() {
    struct Roue { Body* c; int pivot; const V3* axe; float k; Vec3 i; };
    for (auto& e : liaisons_) {
        if (!e.c || e.dent == 0 || !e.c->GetEnabled()) continue;
        Roue r[3]; int n = 0;
        if (e.l.genre == Genre::Engrenage) { r[n++] = {corps(e.a), e.pivot[0], &e.l.axe, 1, {}}; r[n++] = {corps(e.b), e.pivot[1], &e.l.axe2, -1 / e.l.rapport, {}}; }
        else if (e.l.genre == Genre::Differentiel) { r[n++] = {corps(e.b), e.pivot[0], &e.l.axe, 1, {}}; r[n++] = {corps(liaisons_[e.jumelle].b), e.pivot[1], &e.l.axe, 1, {}}; r[n++] = {corps(e.a), e.pivot[2], &e.l.axe, -2, {}}; }
        else continue;
        float ecart = 0, masse = 0; bool tient = true;
        for (int i = 0; i < n && tient; ++i) {
            tient = r[i].c && r[i].c->IsActive() && r[i].pivot >= 0 && liaisons_[r[i].pivot].c && liaisons_[r[i].pivot].cb == r[i].c->GetID();
            if (!tient) break;
            auto& h = liaisons_[r[i].pivot];
            ecart += r[i].k * static_cast<HingeConstraint*>(h.c.GetPtr())->GetCurrentAngle() * (v(h.l.axe).Dot(v(*r[i].axe)) < 0 ? -1 : 1);
            const Vec3 a = r[i].c->GetRotation() * v(*r[i].axe).Normalized() * r[i].k;
            r[i].i = r[i].c->GetInverseInertia().Multiply3x3(a); masse += a.Dot(r[i].i);
        }
        if (!tient || masse <= 0) continue;
        ecart = std::remainder(ecart, e.dent);
        if (std::fabs(ecart) < 1e-6f) continue;
        for (int i = 0; i < n; ++i) {  // un cinquième par pas, comme Jolt pour ses autres liaisons
            Body& c = *r[i].c; const Vec3 t = r[i].i * (-.2f * ecart / masse); const float l = t.Length();
            if (l < 1e-9f) continue;
            const Quat q = (Quat::sRotation(t / l, l) * c.GetRotation()).Normalized();
            // why: passer par le monde ferait repartir l'attente du sommeil à chaque pas, et une épave à pignons ne dormirait jamais.
            c.SetPositionAndRotationInternal(c.GetCenterOfMassPosition() - q * c.GetShape()->GetCenterOfMass(), q, false);
        }
    }
}
// De combien les deux moitiés d'une attache sont hors de ce qu'elle laisse libre, au bout de la plus petite des deux pièces, m.
// why: Jolt ne rattrape qu'un cinquième de l'écart par pas ; ce qu'elles tournent en cinq pas n'est pas du métal qui s'allonge, sinon un moteur lancé perdrait ses bielles.
float Mecanique::deboite(const Vive& l, float h) const {
    const Body &A = *corps(l.a), &B = *corps(l.b);
    // why: un câble trop long de soixante centimètres restait attaché ; ramené d'un cinquième à chaque pas, un culbuteur battait sans fin entre l'arbre à cames et sa soupape, et toute l'épave veillait avec lui.
    if (l.l.genre == Genre::Cable) return Vec3(B.GetCenterOfMassTransform() * (v(l.l.lieu2) - B.GetShape()->GetCenterOfMass()) - A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass())).Length()
        - (l.l.longueur > 0 ? l.l.longueur : (v(l.l.lieu2) - v(l.l.lieu)).Length()) - .5f * (A.GetAngularVelocity().Length() * A.GetShape()->GetLocalBounds().GetSize().ReduceMax() + B.GetAngularVelocity().Length() * B.GetShape()->GetLocalBounds().GetSize().ReduceMax()) * h / RATTRAPE;
    const Vec3 d = A.GetRotation().Conjugated() * Vec3(B.GetCenterOfMassTransform() * (l.chez() - B.GetShape()->GetCenterOfMass()) - A.GetCenterOfMassTransform() * (v(l.l.lieu) - A.GetShape()->GetCenterOfMass()));
    const float bras = .5f * std::min(A.GetShape()->GetLocalBounds().GetSize().ReduceMax(), B.GetShape()->GetLocalBounds().GetSize().ReduceMax());
    const float pas = std::max(A.GetAngularVelocity().Length(), B.GetAngularVelocity().Length()) * h * bras / RATTRAPE;
    if (l.l.genre == Genre::Rotule) return d.Length() - pas;
    const Quat q = A.GetRotation().Conjugated() * B.GetRotation() * l.vire; const Vec3 axe = v(l.l.axe).Normalized();
    const bool glisse = l.l.genre == Genre::Suspension; const float x = d.Dot(axe);
    float loin = glisse ? (d - axe * std::clamp(x, l.l.min, l.l.max)).Length() : d.Length();
    float tourne = axe.Cross(q * axe).Length();
    if (glisse && l.l.braque <= 0) tourne = 2 * q.GetXYZ().Length();
    else if (l.l.genre == Genre::Charniere && l.l.max - l.l.min < 2 * JPH_PI) { const float a = static_cast<HingeConstraint*>(l.c.GetPtr())->GetCurrentAngle(); tourne += std::max({0.f, l.l.min - a, a - l.l.max}); }
    // why: la bande d'une mitrailleuse couchée dessous vrille entre ses maillons ; sous un poids quatre cents fois le leur le calcul ne les redresse pas, et la bande s'ouvrait seule, sans aucun effort.
    // Une charnière dont l'axe est à sa place n'est tordue que par ce qui vaincrait son attache au bout de ce bras.
    if (l.l.genre == Genre::Charniere) { const auto t = static_cast<HingeConstraint*>(l.c.GetPtr())->GetTotalLambdaRotation(); if (std::hypot(t[0], t[1]) / h < l.l.force * bras) tourne = 0; if (l.effort < .1f * l.l.force) loin -= ALLONGE; }  // sans effort, on lui passe autant de jeu (estimation)
    return loin + tourne * bras - pas;
}
void Mecanique::apres(double dt, double t) {
    heure_ = t;
    for (auto& m : machines_) if (m.e.regime >= 1) m.vu = t;
    caler();
    bool cede = false;
    const float h = float(dt);
    for (auto& m : machines_) { m.secousse *= std::exp(-h / D_UN_COUP); if (m.secousse.LengthSq() < 1) m.pire = 0; }
    for (auto& l : liaisons_) if (!mene(l.ex)) {
        // why: un ressort n'est qu'une force ; rien ne le rompait, et la tige d'un amortisseur arrachée tirait encore son pont à trois cents mètres.
        if (l.l.genre == Genre::Ressort && !l.ca.IsInvalid() && (l.sorti || l.effort > l.l.force)) {
            const Body& B = *corps(l.b); l.rompu = true; cede = true;
            bruits_.push_back({true, t, l.a, l.b, Vec3(B.GetCenterOfMassTransform() * (v(l.l.lieu2) - B.GetShape()->GetCenterOfMass())), l.effort * CEDE_M});
        }
        if (l.c && !l.l.muscle) {
            ecouter(l, t);
            float f = 0, c = 0; Vec3 F = Vec3::sZero();
            switch (l.l.genre) {
                case Genre::Charniere: case Genre::Roue: case Genre::Arbre: F = static_cast<HingeConstraint*>(l.c.GetPtr())->GetTotalLambdaPosition(); f = F.Length(); break;
                case Genre::Suspension: case Genre::Rotule: F = static_cast<SixDOFConstraint*>(l.c.GetPtr())->GetTotalLambdaPosition(); f = F.Length(); break;
                case Genre::Cable: f = std::fabs(static_cast<DistanceConstraint*>(l.c.GetPtr())->GetTotalLambdaPosition()); break;
                case Genre::Engrenage: if (l.c->GetEnabled()) c = std::fabs(static_cast<GearConstraint*>(l.c.GetPtr())->GetTotalLambda()); break;
                case Genre::Differentiel: c = std::fabs(static_cast<Differentiel*>(l.c.GetPtr())->GetTotalLambda()); break;
                default: break;
            }
            bool dents = l.l.genre == Genre::Engrenage || l.l.genre == Genre::Differentiel;
            const float k = std::min(1.f, h / (l.l.genre == Genre::Suspension ? LISSAGE_BUTEE : LISSAGE));
            // why: une bride de cuir pesait la grandeur de chaque à-coup sans son sens ; le bassin d'un marcheur tremble d'un pas de calcul au suivant, et le tournevis tombait de son étui au bout de cinq secondes.
            // Le cuir s'étire : il ne transmet que la moyenne, et deux à-coups contraires s'y annulent.
            if (l.souple) { l.tire += (F / h - l.tire) * std::min(1.f, h / LISSAGE_CUIR); l.effort = l.tire.Length(); }
            else l.effort += ((dents ? c : f) / h - l.effort) * k;
            if (l.l.genre == Genre::Suspension) { Vec3 p = static_cast<SixDOFConstraint*>(l.c.GetPtr())->GetTotalLambdaPosition(); p.SetY(0); l.cote += (p.Length() / h - l.cote) * k; }  // la butée pousse dans l'axe, elle n'appuie pas de côté
            // why: l'effort ne compte pas ce qui tord ; une fourchette sortie de sa gorge de 45 mm, un croisillon tourné d'un radian au-delà de sa butée restaient « attachés »,
            // et chaque pas ramenait en place des moitiés qui ne pouvaient plus y revenir : un arbre remontait tout seul, l'épave glissait sans fin.
            const bool tenue = !dents && l.l.force < 1e8f && (corps(l.a)->IsActive() || corps(l.b)->IsActive());
            // why: une transmission à trois ponts se vrille entre ses roues ; à l'arrêt ses arbres restent des secondes de 10 à 50 mm hors de leur place sans rien d'abîmé, et le camion perdait ses cannelures à chaque freinage.
            // Seul un choc déboîte : une attache n'est jugée qu'après en avoir reçu un, tant qu'elle n'est pas revenue à sa place, et ses deux pièces calmes.
            if (tenue) {
                const Body &A = *corps(l.a), &B = *corps(l.b); const auto ici = [&](const Body& c, Vec3 p) { return c.IsStatic() ? Vec3::sZero() : c.GetPointVelocity(c.GetCenterOfMassTransform() * (p - c.GetShape()->GetCenterOfMass())); };
                const Vec3 va = ici(A, v(l.l.lieu)), vb = ici(B, l.chez());
                if (l.vue && std::max((va - l.va).LengthSq(), (vb - l.vb).LengthSq()) > CHOC * CHOC) l.doute = REMISE;
                l.va = va; l.vb = vb; l.vue = true;
                if (l.doute > 0 && (calme(A) && calme(B) || l.l.genre == Genre::Cable && (calme(A) || calme(B)))) { if (deboite(l, h) > ALLONGE) l.dehors += h; else { l.dehors = 0; l.doute -= h; } } else l.dehors = 0;
            }
            if (l.effort > (dents ? l.l.couple : l.cran ? CRAN * l.l.force : l.l.force) || l.dehors > DEHORS) {
                Body& B = *corps(l.b);
                l.rompu = true; cede = true;
                bruits_.push_back({true, t, l.a, l.b, Vec3(B.GetCenterOfMassTransform() * ((l.l.genre == Genre::Cable ? v(l.l.lieu2) : l.chez()) - B.GetShape()->GetCenterOfMass())), dents ? l.effort * .02f : l.effort * CEDE_M});
            }
        }
    }
    if (cede) articuler();
    if (!loquets_.empty()) loquetsApres(h, t);
}

// MARK: la machine
bool Mecanique::relie(const Machine& m, Organe o) const {
    auto &l = m.grains[int(o)], &b = m.grains[0];
    if (l.empty() || b.empty()) return true;
    int c = m_.corpsDe[l[0]], d = m_.corpsDe[b[0]];
    return c >= 0 && d >= 0 && groupe_[c] == groupe_[d];
}

// Le conducteur bouge ses pieds et ses mains, passe les vitesses et débraye. S'il n'est plus là, les ressorts des pédales décident.
void Mecanique::conduire(Machine& m, float dt) {
    auto& e = m.e;
    for (int o = 0; o < ORGANES; ++o) e.sante[o] = relie(m, Organe(o)) ? m.etat[o] : 0;
    auto sain = [&](Organe o) { return e.sante[int(o)]; };
    e.conducteur = sain(Organe::Conducteur) > 0;
    float w = 0; int n = 0;
    for (size_t i : m.roues) if (auto& r = liaisons_[i]; r.c && r.l.motrice) { w += r.w; ++n; }
    m.tours = n ? w / n : 0;
    float pente = 0, cap = 0, lacet = 0;  // sinus de ce qu'il monte ; rad, et rad/s, positifs vers la droite
    if (Body* b = m.grains[0].empty() || m.roues.empty() ? nullptr : corps(m.grains[0][0])) {
        Vec3 devant = b->GetRotation() * v(liaisons_[m.roues[0]].l.axe).Cross(Vec3::sAxisY());
        e.vitesse = b->GetLinearVelocity().Dot(devant);
        pente = devant.GetY(); cap = std::atan2(devant.GetZ(), devant.GetX()); lacet = -b->GetAngularVelocity().GetY();
    }
    m.depuis += dt;
    if (e.conducteur) {
        const auto& c = m.ordre;
        bool contresens = c.sens && e.vitesse * c.sens < -1;  // il freine d'abord
        e.gaz = vers(e.gaz, contresens || m.passe > 0 ? 0 : c.gaz, dt / .15f);
        // Arrêté sans qu'on lui demande rien, il garde le pied sur le frein : un véhicule conduit ne redescend pas une côte tout seul.
        const bool tenir = e.tourne && c.gaz <= 0 && std::fabs(e.vitesse) < .3f;
        e.frein = vers(e.frein, contresens ? .7f : tenir ? 1 : c.frein, dt / .12f);
        // Volant droit, il tient sa ligne : il a relevé où il allait et corrige ce qui l'en écarte, sans plus. Il l'oublie dès qu'on tourne ou qu'un choc l'a retourné.
        const float roule = e.vitesse * (c.sens ? c.sens : 1);
        float corrige = 0;
        if (c.volant != 0 || !c.sens || roule < .5f) m.ligne = -9;
        else if (m.ligne < -4) { if (std::fabs(lacet) < .05f) m.ligne = cap; }
        else if (const float ecart = std::remainder(cap - m.ligne, 2 * JPH_PI); std::fabs(ecart) > .35f) m.ligne = -9;
        else corrige = std::clamp(-1.5f * ecart - .4f * lacet, -.15f, .15f) * float(c.sens);
        // Ses mains ne tournent pas le volant plus vite que cela ; plus la direction est démultipliée, plus il faut de temps pour braquer.
        float allure = 2.5f; if (m.palier >= 0) for (auto& l : liaisons_) if (l.ex == e.exemplaire && l.l.braque > 0) { allure = std::min(allure, TOURNE_VOLANT / (l.l.braque * std::fabs(m.demultiplie))); break; }
        e.volant = vers(e.volant, c.volant + corrige, allure * dt);
        int veut = e.rapport;
        // La gamme courte : il la prend presque arrêté, quand la première longue ne suffirait pas à monter ; il la quitte en roulant dès que la pente le permet (TM 9-803, par. 5).
        const float rayon = m.roues.empty() ? 0 : liaisons_[m.roues[0]].l.rayon, premiere = m.f.rapports.empty() ? 0 : .85f * m.f.coupleMax * m.f.rapports[0] * m.f.pont;
        const auto poids = [&] { float k = 0; for (auto& g : m_.grains) if (g.exemplaire == e.exemplaire) k += g.masse; return k * 9.81f; };
        if (m.f.courte > 1 && c.sens && c.gaz > 0 && sain(Organe::Boite) > 0 && (e.courte || (pente * c.sens > .15f && std::fabs(e.vitesse) < 2.5f))) {
            const float faut = poids() * std::max(0.f, pente * c.sens) * rayon;
            m.raide = (e.courte ? faut < .5f * premiere : faut > .8f * premiere) ? m.raide + dt : 0;
            if (m.raide > .25f) { e.courte = !e.courte; m.raide = 0; m.passe = m.f.passage; m.depuis = 0; if (e.courte && e.rapport > 1) veut = e.rapport = 1; }
        } else m.raide = 0;
        if (e.courte && m.passe > 0 && std::fabs(e.vitesse) < 1) e.frein = 1;  // le temps du levier, son pied le retient dans la côte
        if (!c.sens || contresens) veut = 0;
        else if (c.sens < 0) veut = -1;
        else if (e.rapport < 1) veut = 1;
        else if (m.depuis > m.f.passage + .6f) {  // le pied revenu sur l'accélérateur : jugée pied levé, une boîte lente repassait sans fin de l'un à l'autre
            // Ces régimes sont ceux d'un moteur qui donne sa puissance à 4 000 tr/min ; un diesel lent change de rapport plus tôt.
            float lent = std::min(1.f, m.f.regimePuissance / 4000), haut = (2300 + 1700 * e.gaz) * lent, bas = (1250 + 500 * e.gaz) * lent;
            float sur = m.tours * m.pont() * m.f.rapports[e.rapport - 1] * TOUR;
            if (sur > haut && e.rapport < int(m.f.rapports.size()) && e.frein < .1f) {
                // En côte, il ne passe le suivant que s'il y tirera encore : débrayé, il ralentit, et le rapport plus long pousse moins.
                const float suivant = m.f.rapports[e.rapport], garde = 1 - m.f.passage * std::max(0.f, 9.81f * pente + .2f) / std::max(std::fabs(e.vitesse), .1f);
                const bool tire = pente <= .03f || poids() * pente * rayon < .85f * m.f.coupleMax * suivant * m.pont();
                if (tire && sur * suivant / m.f.rapports[e.rapport - 1] * garde > bas) ++veut;
            }
            else if (sur < bas && e.rapport > 1) --veut;
        }
        if (veut != e.rapport && sain(Organe::Boite) > 0) { m.passe = veut && e.rapport ? m.f.passage : m.f.passage / 2; e.rapport = veut; m.depuis = 0; }  // sortir un rapport ou en prendre un depuis le point mort n'est que la moitié du geste : freiner puis reculer attendait deux passages entiers, à l'arrêt
        m.passe -= dt;
        // L'embrayage se ferme à mesure que le moteur prend des tours ; il s'ouvre pour ne pas caler.
        float pris = std::clamp((e.regime - 850) / 700, 0.f, 1.f);
        if (e.gaz < .02f && std::fabs(e.vitesse) < 2) pris = 0;
        m.embraye = m.passe > 0 ? 0 : vers(m.embraye, pris, dt / .25f);
    } else {
        // Le pied quitte l'embrayage aussitôt, l'accélérateur remonte ; ou bien le corps reste affalé dessus.
        e.gaz = vers(e.gaz, m.affaisse ? .7f : 0, dt / .3f);
        e.frein = vers(e.frein, 0, dt / .15f);
        m.embraye = vers(m.embraye, 1, dt / .15f); m.passe = 0;
    }
    // La direction : le volant tient les roues tant que la colonne et des mains sont là.
    for (auto& l : liaisons_) if (l.ex == e.exemplaire && l.l.braque > 0 && l.c && l.l.genre == Genre::Suspension) {
        auto* c = static_cast<SixDOFConstraint*>(l.c.GetPtr());
        using E = SixDOFConstraintSettings;
        bool tient = e.conducteur && sain(Organe::Direction) > 0;
        c->SetMotorState(E::RotationY, tient ? EMotorState::Position : EMotorState::Off);
        if (tient) c->SetTargetOrientationCS(Quat::sRotation(Vec3::sAxisY(), -e.volant * l.l.braque));
        else if (!e.conducteur) { Vec3 q = c->GetRotationInConstraintSpace().GetEulerAngles(); e.volant = -q.GetY() / l.l.braque; }
    }
    // Le volant est où sont les roues avant, à la démultiplication du boîtier près : le conducteur tourne l'arbre d'autant, ou les roues l'entraînent.
    // why: par les dents, il tournait deux fois plus d'un côté que de l'autre : la barre, telle qu'elle est montée, ne fait pas faire le même chemin au secteur. Le secteur suit la barre ; ses dents ne mènent le volant que boîtier cassé.
    if (m.palier >= 0) if (auto& p = liaisons_[m.palier]; p.c && p.l.genre == Genre::Arbre) {
        auto* c = static_cast<HingeConstraint*>(p.c.GetPtr()); float angle = 0, tourne = 0;
        const bool mene = sain(Organe::Direction) > 0 && volant(m, angle, &tourne);
        c->SetMotorState(mene ? EMotorState::Velocity : EMotorState::Off);
        if (auto& d = liaisons_[m.reduction]; d.c) d.c->SetEnabled(!mene);
        if (mene) { c->GetMotorSettings().SetTorqueLimit(BRAS_VOLANT); c->SetTargetAngularVelocity(std::clamp(tourne + std::remainder(angle - c->GetCurrentAngle(), 2 * JPH_PI) / RETARD_VOLANT, -3 * TOURNE_VOLANT, 3 * TOURNE_VOLANT)); }
    }
    float pedale = e.frein * (sain(Organe::Freins) > 0 ? 1 : 0);
    for (size_t i : m.roues) if (auto& r = liaisons_[i]; r.c) {
        auto* c = static_cast<HingeConstraint*>(r.c.GetPtr());
        c->SetMaxFrictionTorque(r.l.frottement + r.l.frein * pedale);
    }
}

bool Mecanique::volant(const Machine& m, float& angle, float* tourne) const {
    if (m.palier < 0 || !liaisons_[m.palier].c || liaisons_[m.reduction].ca.IsInvalid()) return false;
    float a = 0, w = 0; int n = 0;
    for (auto& l : liaisons_) if (l.ex == m.e.exemplaire && l.l.braque > 0 && l.c && l.l.genre == Genre::Suspension) {
        const Body &A = *corps(l.a), &B = *corps(l.b); ++n;
        a += static_cast<const SixDOFConstraint*>(l.c.GetPtr())->GetRotationInConstraintSpace().GetEulerAngles().GetY(); w += (B.GetAngularVelocity() - A.GetAngularVelocity()).Dot(A.GetRotation() * v(l.l.axe));
    }
    if (!n) return false;
    angle = a / float(n) * m.demultiplie; if (tourne) *tourne = w / float(n) * m.demultiplie;
    return true;
}

// Le moteur : ce que les pistons donnent moins ce que les frottements prennent, puis l'embrayage, la boîte et les roues.
void Mecanique::tourner(Machine& m, float dt) {
    auto& e = m.e; const auto& f = m.f;
    auto sain = [&](Organe o) { return e.sante[int(o)]; };
    float w = e.regime / TOUR, tr = e.regime;
    const float frottement0 = PRESSION_FROTTEMENT * f.cylindree / (4 * JPH_PI);
    // Trop chaud, les pistons gonflent dans leurs cylindres.
    float chaud = std::max(0.f, e.temperature - 170) / 22, frottement = frottement0 * (1 + chaud * chaud * chaud);
    float net = f.coupleMax * std::max(.3f, 1 - (1 - f.partPuissance) * std::pow((tr - f.regimeCouple) / (f.regimePuissance - f.regimeCouple), 2.f));
    float brut = net + frottement0;

    e.etincelle = m.contact && sain(Organe::Allumage) > 0;
    float air = e.air * (sain(Organe::Carburateur) > 0 ? 1 : 0);
    bool lance = m.demarreur > 0 && sain(Organe::Batterie) > 0;
    const float h = tr / 60 * dt, vient = e.cuve > 0 && air > .15f ? 1 : 0;  // h : tours faits dans ce pas
    m.tubulure += (vient - m.tubulure) * (1 - std::exp(-h / TOURS_TUBULURE)); m.melange += (m.tubulure - m.melange) * (1 - std::exp(-h / TOURS_CYLINDRE));
    bool brule = e.etincelle && vient > 0 && m.melange > PAUVRE && tr > (lance ? PREND : 280) && tr < f.regimeMax && e.arret != Arret::Serre;
    if (!brule) frottement += frottement0 * HUILE_FROIDE * std::exp((AMBIANTE - std::max(AMBIANTE, e.temperature)) / 25) + PRESSION_COMPRESSION * f.cylindree / (4 * JPH_PI) * 100 / (100 + tr);
    float retenue = frottement / brut, ralenti = std::clamp(retenue + (f.ralenti - tr) / f.ralenti * .8f, 0.f, .45f);
    float papillon = std::max(e.gaz, ralenti), pistons = brule ? brut * papillon * air * std::max(.25f, m.etat[0]) : 0;
    // L'essence brûlée suit le travail rendu ; ce qui ne pousse pas chauffe.
    float brulee = pistons * w / (RENDEMENT * POUVOIR), pris = std::min(brulee * dt, e.cuve);
    e.cuve -= pris;
    if (sain(Organe::Reservoir) > 0 && tr > 100) { float q = std::min({CUVE - e.cuve, e.essence, .008f * dt}); e.cuve += q; e.essence -= q; }  // la pompe est menée par le moteur

    if (lance) { m.demarreur -= dt; if (brule && tr > .8f * f.ralenti) m.demarreur = 0; } else m.demarreur = 0;
    float c = pistons + (lance ? std::max(0.f, f.lanceur() * (1 - tr / 450)) : 0);

    // L'embrayage : le couple qui mettrait les deux côtés à la même vitesse, dans la limite de ce que le disque tient.
    float passe = 0;
    float r = e.rapport > 0 ? f.rapports[e.rapport - 1] * m.pont() : e.rapport < 0 ? -f.arriere * m.pont() : 0;
    m.pousse = 0; std::vector<Vive*> mues; for (size_t i : m.roues) liaisons_[i].donne = 0;
    if (r != 0 && sain(Organe::Boite) > 0 && sain(Organe::Transmission) > 0) for (size_t i : m.roues) if (liaisons_[i].c && liaisons_[i].l.motrice) mues.push_back(&liaisons_[i]);
    if (!mues.empty()) {
        float ir = 0;
        if (m.masse > 0) { const float R = mues[0]->l.rayon; ir = m.masse * R * R; }  // mené d'un bloc : c'est tout le véhicule que l'embrayage lance
        else for (auto* x : mues) { Body& b = *corps(x->b); Vec3 a = b.GetRotation() * v(x->l.axe); ir += 1 / a.Dot(b.GetInverseInertia().Multiply3x3(a)); }
        float ecart = w - m.tours * r, q = ecart / (dt * (1 / f.inertie + r * r / ir));
        passe = std::clamp(q, -f.embrayage * m.embraye, f.embrayage * m.embraye);
        auto& bi = m_.monde.GetBodyInterfaceNoLock();
        if (m.masse > 0) m.pousse = passe * r * .92f / mues[0]->l.rayon;
        else if (std::fabs(passe) > .5f) for (auto* x : mues) {
            if (!corps(x->b)->IsActive()) bi.ActivateBody(x->cb);
            Body &A = *corps(x->a), &B = *corps(x->b);
            Vec3 a = A.GetRotation() * v(x->l.axe) * (passe * r * .92f / float(mues.size()) * dt);
            const Vec3 avant = B.GetAngularVelocity() - A.GetAngularVelocity(); B.AddAngularImpulse(a); A.AddAngularImpulse(-a);
            x->donne = .5f * a.Dot(avant + B.GetAngularVelocity() - A.GetAngularVelocity());
        }
    }
    w += (c - passe) / f.inertie * dt;
    float retient = frottement / f.inertie * dt;
    w = w > 0 ? std::max(0.f, w - retient) : std::min(0.f, w + retient);
    if (r == 0 || mues.empty()) w = std::max(w, 0.f);
    e.couple = pistons - (w > 0 ? frottement : 0);
    e.regime = w * TOUR;

    // La chaleur.
    float dansEau = brulee * POUVOIR * PART_EAU + frottement * std::fabs(w) * .5f;
    float plein = std::clamp(e.eau / f.eau, 0.f, 1.f), masse = f.capaciteBloc + e.eau * 4186;
    float vent = .25f + (sain(Organe::Courroie) > 0 ? .35f * std::min(1.f, tr / 2500) : 0) + .4f * std::min(1.f, std::fabs(e.vitesse) / 22);
    float circule = (sain(Organe::Courroie) > 0 ? 1 : .12f) * std::clamp((plein - .25f) / .5f, 0.f, 1.f);  // sans pompe, l'eau monte à peine toute seule
    float ouvre = .02f + .98f * std::clamp((e.temperature - 82) / 10, 0.f, 1.f);                        // thermostat
    float sort = f.refroidissement * vent * circule * ouvre * (sain(Organe::Radiateur) > 0 ? 1 : 0) + 18;   // et le bloc nu à l'air
    e.temperature += (dansEau - sort * (e.temperature - AMBIANTE)) / masse * dt;
    bool ouvert = std::any_of(m.trous.begin(), m.trous.end(), [](auto& t) { return t.eau; });
    float bout = ouvert ? 101 : 118;  // sous pression, elle bout plus haut
    if (e.eau > 0 && e.temperature > bout) { float q = std::min(e.eau, masse * (e.temperature - bout) / 2.26e6f); e.eau -= q; e.temperature = bout; }
    if (e.temperature > 145) m.etat[0] = std::max(.3f, m.etat[0] - (e.temperature - 145) / 6000 * dt);  // le joint de culasse lâche

    bool tournait = e.tourne;
    e.tourne = tr > 330 && (brule || (tr >= f.regimeMax && e.etincelle && e.cuve > 0 && e.arret != Arret::Serre));  // au régime maximal, l'allumage saute des tours
    if (e.arret != Arret::Serre && ((e.temperature > 190 && tr < 250) || e.temperature > 260 || m.etat[0] <= 0)) { e.arret = Arret::Serre; e.regime = 0; e.tourne = false; m.demarreur = 0; }
    if (e.arret == Arret::Serre) {
        // Bloqué : l'embrayage retient les roues autant qu'il peut.
        e.regime = 0; e.tourne = false;
    } else if (e.tourne) e.arret = Arret::Aucun;
    else if (tournait || (e.arret == Arret::Aucun)) e.arret = !m.contact ? Arret::Coupe : !e.etincelle ? Arret::PlusDEtincelle : e.cuve <= 0 ? Arret::PlusDEssence : air <= .15f ? Arret::PlusDAir : Arret::Cale;
}

// Ce qui coule : la pression du circuit et la hauteur de liquide au-dessus du trou.
void Mecanique::couler(Machine& m, float dt) {
    auto& e = m.e;
    auto arracher = [&](Organe o, int grain, bool eau, float aire) {
        if (!a(m, o) || m.arrache[int(o)] || relie(m, o) || grain < 0 || m_.corpsDe[grain] < 0) return;
        m.arrache[int(o)] = 1;
        float bas, haut; m_.etendue(grain, Vec3::sAxisY(), bas, haut);
        Vec3 c = v(m_.grains[grain].centre); c.SetY(bas + .1f * (haut - bas));
        m.trous.push_back({grain, eau, c, -Vec3::sAxisY(), aire});
    };
    arracher(Organe::Radiateur, m.grains[0].empty() ? -1 : m.grains[0][0], true, 4e-4f);                         // durite de 25 mm
    arracher(Organe::Reservoir, m.grains[2].empty() ? -1 : m.grains[2][0], false, 5e-5f);                        // tuyau de 8 mm
    for (auto& t : m.trous) {
        t.debit = t.vitesse = 0; t.vapeur = false;
        int c = m_.corpsDe[t.grain];
        float& reste = t.eau ? e.eau : e.essence; const float plein = t.eau ? m.f.eau : m.f.essence, rho = t.eau ? 960.f : 745.f;
        if (c < 0 || reste <= 0) continue;
        Vec3 haut = corps(t.grain)->GetRotation().Conjugated() * Vec3::sAxisY();
        float lo, hi; m_.etendue(t.grain, haut, lo, hi);
        float niveau = lo + (hi - lo) * std::min(1.f, reste / plein), h = niveau - haut.Dot(t.lieu);
        float p = t.eau ? 9e4f * std::clamp((e.temperature - 40) / 60, 0.f, 1.f) * std::min(1.f, reste / plein) : 0;
        p += rho * 9.81f * h;
        if (h <= 0) {  // au-dessus du liquide : seulement de la vapeur si ça bout
            if (!t.eau || e.temperature < 100) continue;
            t.vapeur = true; p = 1e4f;
        }
        const float d = t.vapeur ? .6f : rho;
        t.vitesse = std::sqrt(2 * p / d); t.debit = .62f * t.aire * d * t.vitesse;
        float q = std::min(reste, t.debit * dt); reste -= q;
    }
}

bool Mecanique::tientLAir(int g) const {
    return m_.corpsDe[g] >= 0 && std::any_of(liaisons_.begin(), liaisons_.end(), [&](auto& l) { return l.l.genre == Genre::Roue && g != l.b && m_.corpsDe[l.b] == m_.corpsDe[g]; });
}

void Mecanique::percer(int g, float energie, Vec3 entree, Vec3 sortie, bool ressort, float rayon, double t) {
    desarmer(g, energie);
    blesser(g, energie);
    for (auto& m : machines_) for (int o = 0; o < ORGANES; ++o) {
        if (std::find(m.grains[o].begin(), m.grains[o].end(), g) == m.grains[o].end()) continue;
        m.etat[o] = std::max(0.f, m.etat[o] - energie / SEUIL[o]);
        if (m.etat[o] < .15f) m.etat[o] = 0;
        bool bloc = o == int(Organe::Bloc);
        if (o != int(Organe::Radiateur) && o != int(Organe::Reservoir) && !(bloc && energie > .25f * SEUIL[o])) continue;
        Vec3 d = (sortie - entree).NormalizedOr(Vec3::sAxisX());
        float aire = JPH_PI * rayon * rayon;
        bool eau = o != int(Organe::Reservoir);
        m.trous.push_back({g, eau, entree, -d, aire});
        if (ressort) m.trous.push_back({g, eau, sortie, d, aire});
    }
    percerLoquets(g, energie, entree, sortie, t);
}
void Mecanique::encaisser(const std::vector<Vec3>& choc, const std::vector<float>& recu) {
    for (auto& m : machines_) for (int o = 0; o < ORGANES; ++o) for (int g : m.grains[o]) if (size_t(g) < choc.size()) {
        // Une pièce s'abîme par l'énergie reçue ; un corps attaché, par la vitesse qu'il perd d'un coup.
        float part = recu[g] * PART_COUP / SEUIL[o];
        if (o == int(Organe::Conducteur)) { m.secousse += choc[g]; part = m.secousse.LengthSq() / (FATAL * FATAL); }
        if (part < .05f) continue;  // ce qu'il encaisse sans rien garder
        // why: une voiture qui s'écrase s'arrête en dix petits coups ; jugé chacun à part, son conducteur sortait vivant d'un mur à 80 km/h
        if (o == int(Organe::Conducteur)) part = std::max(0.f, part - std::exchange(m.pire, std::max(m.pire, part)));
        m.etat[o] = std::max(0.f, m.etat[o] - part);
        if ((o == int(Organe::Radiateur) || o == int(Organe::Reservoir)) && part > .2f) {  // la tôle se fend, au bas de la pièce
            float bas, haut; m_.etendue(g, Vec3::sAxisY(), bas, haut);
            Vec3 c = v(m_.grains[g].centre); c.SetY(bas + .15f * (haut - bas));
            m.trous.push_back({g, o == int(Organe::Radiateur), c, Vec3::sAxisX(), std::min(1.f, part) * 6e-5f});
        }
        if (m.etat[o] < .15f) m.etat[o] = 0;
    }
    for (auto& l : liaisons_) {
        if (l.rompu || l.l.muscle || l.ca.IsInvalid() || size_t(std::max(l.a, l.b)) >= choc.size() || l.l.force > 1e8f) continue;
        float ma = m_.grains[l.a].masse, mb = m_.grains[l.b].masse; Vec3 va = choc[l.a], vb = choc[l.b];
        // why: la pression était jugée sur les six grammes de cuir où elle est rivée ; un souffle à un mètre laissait la clé dans son étui. Le bassin entier la retient, l'outil entier est poussé.
        if (l.souple) for (auto [g, m, v] : {std::tuple<int, float*, Vec3*>{l.a, &ma, &va}, {l.b, &mb, &vb}}) if (const int c = m_.corpsDe[g]; c >= 0) { *m = 0; *v = Vec3::sZero(); for (int i : m_.membres[c]) { *m += m_.grains[i].masse; *v += choc[i] * m_.grains[i].masse; } *v /= *m; }
        if (.5f * ma * mb / (ma + mb) * (va - vb).LengthSq() > l.l.force * ALLONGE) l.rompu = true;
    }
}

// MARK: le film
void Mecanique::enregistrer(double t) {
    doigts(t);
    if (machines_.empty()) return;
    Image i{t, {}, {}};
    for (auto& m : machines_) { i.etats.push_back(m.e); for (auto& f : m.trous) if (f.debit > 0) i.fuites.push_back({m.e.exemplaire, f}); }
    images_.push_back(std::move(i));
}
void Mecanique::oublier(double t) {
    mains.oublier(t);
    auto k = std::lower_bound(images_.begin(), images_.end(), t, [](auto& i, double x) { return i.t < x; });
    images_.erase(images_.begin(), k);
}
const Mecanique::Image* Mecanique::image(double t) const {
    auto k = std::upper_bound(images_.begin(), images_.end(), t, [](double x, auto& i) { return x < i.t; });
    return k == images_.begin() ? nullptr : &*(k - 1);
}

#include "RoulerMachine.inc"
// MARK: ce que le jeu en voit
bool Simulation::marcher(int ex, V3 ou, float vite) { if (empechement(ex, ou, vite)) return false; commencer(); return meca_->aller(ex, ou, vite); }
bool Simulation::arcBouter(int canon, V3 force, float duree) { commencer(); return meca_->arcBouter(canon, Vec3(force[0], force[1], force[2]), duree); }
const char* Simulation::empechement(int ex, V3 ou, float vite) const { return meca_->empechement(ex, ou, vite); }
Simulation::Marche Simulation::marche(int ex) const { return meca_->marche(ex); }
void Simulation::conduire(int ex, const Commande& c) { if (auto* m = meca_->de(ex)) { if (vue_ < tete_) allerA(tete_); m->ordre = c; } }
void Simulation::demarrer(int ex) {
    auto* m = meca_->de(ex);
    if (!m) return;
    commencer(); m->contact = true;
    if (m->e.regime < 1) { const float seche = float(std::exp((m->vu - tete_) / SECHE)); m->tubulure *= seche; m->melange *= seche; m->vu = tete_; }  // why: au repos plus aucun pas ne se fait, le temps passé se compte ici
    if (!m->e.tourne) m->demarreur = 2;
}
void Simulation::arreter(int ex) { if (marche(ex) == Marche::EnRoute) { commencer(); meca_->halte(ex); } if (auto* m = meca_->de(ex)) { commencer(); m->contact = false; } }
void Simulation::perdreConducteur(int ex, bool affaisse) { if (auto* m = meca_->de(ex)) { commencer(); m->affaisse = affaisse; m->etat[int(Organe::Conducteur)] = 0; } }
void Simulation::abimer(int ex, Organe o, float degat) { if (auto* m = meca_->de(ex)) { auto& x = m->etat[int(o)]; x = std::max(0.f, x - degat); if (x < .01f) x = 0; } }
void Simulation::air(int ex, float part) { if (auto* m = meca_->de(ex)) m->e.air = std::clamp(part, 0.f, 1.f); }
float Simulation::puiserEssence(int ex, float kg) { auto* m = meca_->de(ex); if (!m) return 0; float q = std::min(kg, m->e.essence); m->e.essence -= q; return q; }
void Simulation::chaufferMachine(int ex, float j) { if (auto* m = meca_->de(ex)) m->e.temperature += j / (m->f.capaciteBloc + m->e.eau * 4186); }
bool Simulation::machine(int ex, EtatMachine& e) const {
    if (auto* i = meca_->image(vue_)) for (auto& x : i->etats) if (x.exemplaire == ex) { e = x; return true; }
    return false;
}
std::vector<Fuite> Simulation::fuites() const {
    std::vector<Fuite> r;
    if (auto* i = meca_->image(vue_)) for (auto& [ex, f] : i->fuites) if (present(f.grain)) {
        Pose p = pose(f.grain); Quat q(p.q[0], p.q[1], p.q[2], p.q[3]);
        r.push_back({ex, f.grain, f.vapeur ? Fluide::Vapeur : f.eau ? Fluide::Eau : Fluide::Essence, v(v(p.p) + q * f.lieu), v(q * f.sens * f.vitesse), f.debit});
    }
    return r;
}
}  // namespace sm
