// Le corps se tient, se rattrape ou tombe par ses seules articulations. Repères : +X devant, +Z à droite, Y en haut.
//
// Ce que la commande sait faire vient de la mécanique du pendule debout : le point de capture xi = c + v/w0 dit où il faut
// poser l'appui pour s'arrêter (Hof 2008). Dans les semelles, la cheville suffit ; au bord, la hanche ajoute sa part en
// penchant le tronc ; dehors, il faut un pas ; hors de portée d'un pas, il tombe.
#include "Equilibre.hpp"
#include "Articulations.hpp"
#include "Mecanique.hpp"
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <algorithm>
#include <cmath>

namespace sm {
using namespace JPH;
namespace {
using A = SixDOFConstraintSettings;
// Couples volontaires maximaux, en part de poids x taille. Moyenne des hommes et des femmes de 18 à 25 ans d'Anderson, Madigan et
// Nussbaum 2007 (hanche, genou, cheville) ; écart de hanche 140 et 86 N.m (PMC5963550), rapproché dans le rapport 0,76 de Meyer 2013 ;
// bords du pied 33 et 37 N.m. La rotation de la cuisse sur elle-même est une estimation.
constexpr float HANCHE_TEND = .171f, HANCHE_PLIE = .120f, HANCHE_ECARTE = .095f, HANCHE_SERRE = .072f, HANCHE_TOURNE = .045f;
constexpr float GENOU_TEND = .161f, GENOU_PLIE = .084f;
constexpr float PIED_POINTE = .100f, PIED_LEVE = .030f, PIED_DEDANS = .028f, PIED_DEHORS = .026f;
// Un pas au seuil de la chute (Telonio, Cyr, Moglo et Smeesters 2005) : longueurs, allure moyenne ; premier couple à 80 ms, pied levé 140 ms après.
constexpr float PAS_DEVANT = 1.03f, PAS_COTE = .69f, PAS_ARRIERE = .72f, ALLURE = 4.f, REACTION = .21f;
constexpr float PORTEE = .62f;  // estimation : la part d'un pas qu'il lui faut encore au moment de décider, l'écart continue de grandir pendant qu'il le fait
constexpr float RESTE_BLESSEE = .1f;  // estimation
// Debout dans ce qui roule, les mains prennent une part de l'effort, le corps se penche pour le reste ; les genoux plient. Estimations.
constexpr float PART_MAINS = .6f, RETENUE = .36f, PLIE = .09f, INCLINE = .6f;  // part ; en poids du corps, pour deux mains ; m ; du dos, en part de la pente où il tiendrait sans les mains
constexpr float AGRIPPE = .55f;  // en poids du corps, par main : pendu à deux mains, un homme se porte ; plus que ce qu'il met à manier une arme
constexpr float COUP = .2f, DEVANT = .6f, DROIT = 4;  // s : ce qu'il retient des coups d'avant ; part du chemin vers le pied de devant ; ce que compte un écart de côté contre un écart dans l'axe. Estimations.
constexpr int CUISSE[2] = {9, 16}, EPAULE[2] = {5, 12};

Vec3 pt(const V3& a) { return Vec3(a[0], a[1], a[2]); }
Quat tour(const Pose& a) { return Quat(a.q[0], a.q[1], a.q[2], a.q[3]); }
Vec3 plat(Vec3 a) { return Vec3(a.GetX(), 0, a.GetZ()); }
Vec3 lieu(const Body& b, Vec3 x) { return Vec3(b.GetPosition()) + b.GetRotation() * x; }
Vec3 ecartQ(Quat q) { q = q.EnsureWPositive(); return 2 * q.GetXYZ(); }  // petit angle, rad
Quat petit(Vec3 a) { const float n = a.Length(); return n < 1e-6f ? Quat::sIdentity() : Quat::sRotation(a / n, std::min(n, 1.2f)); }
float capDe(Quat q) { const Vec3 x = q.RotateAxisX(); return std::atan2(-x.GetZ(), x.GetX()); }
Vec3 borne(Vec3 a, float n) { const float l = a.Length(); return l > n ? a * (n / l) : a; }

// Ce qui touche le sol, vu de dessus. Les sommets tournent toujours dans le même sens.
struct Semelles {
    Vec3 p[8]; int n = 0;
    static float croix(Vec3 a, Vec3 b, Vec3 c) { const Vec3 u = b - a, v = c - a; return u.GetX() * v.GetZ() - u.GetZ() * v.GetX(); }
    void fermer() {
        std::sort(p, p + n, [](Vec3 a, Vec3 b) { return a.GetX() != b.GetX() ? a.GetX() < b.GetX() : a.GetZ() < b.GetZ(); });
        Vec3 h[17]; int k = 0;
        for (int i = 0; i < n; ++i) { while (k > 1 && croix(h[k - 2], h[k - 1], p[i]) <= 0) --k; h[k++] = p[i]; }
        for (int i = n - 2, bas = k + 1; i >= 0; --i) { while (k >= bas && croix(h[k - 2], h[k - 1], p[i]) <= 0) --k; h[k++] = p[i]; }
        n = std::min(8, std::max(0, k - 1));
        std::copy(h, h + n, p);
    }
    Vec3 proche(Vec3 a) const {
        bool dedans = n > 2; float mieux = FLT_MAX; Vec3 r = a;
        for (int i = 0; i < n; ++i) {
            const Vec3 b = p[i], c = p[(i + 1) % n], u = c - b;
            if (croix(b, c, a) < 0) dedans = false;
            const Vec3 q = b + u * std::clamp((a - b).Dot(u) / std::max(u.LengthSq(), 1e-9f), 0.f, 1.f);
            if (const float d = (q - a).LengthSq(); d < mieux) { mieux = d; r = q; }
        }
        return dedans ? a : r;
    }
};
struct Semelle {
    Vec3 coin[4], milieu;
    // Un pied basculé ne porte que par ce qui touche : son talon ou sa pointe.
    int touche(Vec3* q) const { float bas = 1e9f; int n = 0; for (auto& c : coin) bas = std::min(bas, c.GetY()); for (auto& c : coin) if (c.GetY() < bas + .022f) q[n++] = c; return n; }
    Vec3 porte() const { Vec3 q[4], a = Vec3::sZero(); const int n = touche(q); for (int i = 0; i < n; ++i) a += q[i]; return a / float(n); }
};
Semelle semelle(const Shape& s, Vec3 p, Quat q) {
    AABox b = s.GetLocalBounds(); b.Translate(s.GetCenterOfMass());
    // Le bord d'une semelle est arrondi : elle roule avant de porter sur son dernier centimètre.
    const Vec3 lo = b.mMin + Vec3(.012f, 0, .012f), hi = b.mMax - Vec3(.012f, 0, .012f);
    Semelle r;
    for (int i = 0; i < 4; ++i) r.coin[i] = p + q * Vec3(i & 1 ? hi.GetX() : lo.GetX(), lo.GetY(), i & 2 ? hi.GetZ() : lo.GetZ());
    r.milieu = p + q * Vec3(.5f * (lo.GetX() + hi.GetX()), lo.GetY(), .5f * (lo.GetZ() + hi.GetZ()));
    return r;
}
// La marche ordinaire d'un adulte : 1,3 à 1,4 m/s, 110 à 120 pas par minute, le pas un peu plus de quatre dixièmes de la taille,
// un cinquième du temps du pas sur les deux pieds (Winter 1991, Perry 1992). Le pas s'allonge et s'accélère comme la racine de l'allure.
constexpr float PAS_TAILLE = .41f, ALLURE_LIBRE = 1.3f, DEUX_PIEDS = .20f, TALON = .30f, POINTE = .55f;  // TALON, POINTE : rad, le pied à l'arrivée et au départ
constexpr float BASSIN = .14f, BUSTE = .22f, BRAS = .52f, PENCHE = .05f;  // rad : un peu plus que la marche mesurée (8, 7 et 24 degrés), pour la vie
constexpr float VITE = 1.05f, COURSE = 1.6f, VIRAGE = .6f;  // m/s : l'allure qu'il tient, celle au-delà de laquelle on lui demande de courir ; rad : de combien il sait tourner
constexpr float CP_ARRIERE = -.055f;  // m, le centre de pression sous le pied d'appui, du talon à la pointe
// La part du chemin que le pied levé a faite : il part vite, file droit et freine longtemps.
// why: freiné d'un coup, il entraînait le bassin, qui se mettait à tourner sur lui-même (8 rad/s) et posait le pied de travers
float passage(float u) {
    const float A = .30f, B = .40f, v = 1 / (1 - .5f * (A + B));
    if (u < A) { const float x = u / A; return v * A * x * x * x * (1 - .5f * x); }
    if (u > 1 - B) { const float x = (1 - u) / B; return 1 - v * B * x * x * x * (1 - .5f * x); }
    return v * (u - .5f * A);
}
bool jambe(int m) { return m == 0 || (m > 8 && m < 12) || m > 15; }
struct Moteur { float raideur, amorti; Vec3 mini, maxi; };  // bornes par axe du segment, N.m
}  // namespace

// Un tir à travers la cuisse, la jambe ou le pied coupe ce qui la tendait.
void Mecanique::blesser(int g, float energie) {
    if (energie < 5) return;
    for (auto& r : muscles_) if (r.equilibre) for (int k = 0; k < 2; ++k)
        if (const int m = g - r.racine - CUISSE[k]; m >= 0 && m < 3) r.equilibre->jambe[k] = RESTE_BLESSEE;
}

void Mecanique::preparerEquilibre(Maintien& r) {
    auto e = std::make_shared<Equilibre>();
    r.equilibre = e;
    const auto& x = m_.exemplaires[r.ex];
    std::fill(e->lien, e->lien + 19, -1);
    for (size_t i = 0; i < liaisons_.size(); ++i) if (liaisons_[i].ex == r.ex && liaisons_[i].l.muscle > 0)
        if (const int m = liaisons_[i].b - r.racine; m > 0 && m < 19) e->lien[m] = int(i);
    for (int m = 1; m < 19; ++m) if (e->lien[m] < 0) return;
    float haut = -1e9f, bas = 1e9f; Vec3 somme = Vec3::sZero(); Semelle s[2];
    auto pose = [&](int m, Vec3& p, Quat& q) { const Pose a = posture(x, m); p = pt(a.p); q = tour(a); };
    for (int m = 0; m < 19; ++m) {
        const Body* b = corps(r.racine + m); if (!b) return;
        Vec3 p; Quat q; pose(m, p, q);
        const float k = 1 / b->GetMotionProperties()->GetInverseMass();
        e->masse += k; somme += k * (p + q * b->GetShape()->GetCenterOfMass());
    }
    for (auto& c : x.actif->morceaux[4].coque) haut = std::max(haut, c[1]);
    for (int k = 0; k < 2; ++k) {
        Vec3 p; Quat q; pose(CUISSE[k] + 2, p, q);
        s[k] = semelle(*corps(r.racine + CUISSE[k] + 2)->GetShape(), p, q);
        e->pied[k] = s[k].milieu; bas = std::min(bas, s[k].milieu.GetY());
        if (q.RotateAxisY().GetY() < .97f) return;
    }
    e->centre = somme / e->masse; e->taille = 0;
    for (auto& c : x.actif->morceaux[11].coque) e->taille = std::max(e->taille, haut - c[1]);
    Vec3 p; Quat q; pose(0, p, q);
    e->bassin = (p + q * pt(liaisons_[e->lien[1]].l.lieu)).GetY() - bas;
    Semelles sol; for (auto& t : s) for (auto& c : t.coin) sol.p[sol.n++] = plat(c);
    sol.fermer();
    // Debout : les deux semelles à la même hauteur et à plat, les jambes presque tendues, le poids au-dessus d'elles.
    e->actif = std::fabs(s[0].milieu.GetY() - s[1].milieu.GetY()) < .03f && e->bassin > .5f * e->taille
            && (sol.proche(plat(e->centre)) - plat(e->centre)).Length() < .01f;
}

// Debout ou assis sur un véhicule, il va à son allure : tomber, c'est bouger par rapport à lui.
Mecanique::Porteur Mecanique::porteur(const Body& de, Vec3 depuis, float loin) const {
    struct Dehors final : BodyFilter { uint64 ex; bool ShouldCollideLocked(const Body& k) const override { return !k.IsDynamic() || k.GetUserData() != ex; } } dehors;
    dehors.ex = de.GetUserData();
    RayCastResult t; Porteur p;
    if (!m_.monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(depuis), Vec3(0, -loin, 0)}, t, {}, {}, dehors)) return p;
    const Body* b = m_.monde.GetBodyLockInterfaceNoLock().TryGetBody(t.mBodyID);
    // Plus léger que lui, ce n'est pas un véhicule : une planche qui file sous ses pieds ne l'emmène pas. Un siège ou un plancher compte pour tout ce à quoi il tient.
    if (!b || !b->IsDynamic()) return p;
    const auto pese = [](const Body& k) { return k.IsDynamic() ? 1 / k.GetMotionProperties()->GetInverseMass() : 0.f; }; float masse = pese(*b);
    if (masse < 200) if (auto i = std::find(m_.corps.begin(), m_.corps.end(), t.mBodyID); i != m_.corps.end()) for (int k : ensemble(int(i - m_.corps.begin()))) if (auto* q = m_.monde.GetBodyLockInterfaceNoLock().TryGetBody(m_.corps[k]); q && q != b && (masse += pese(*q)) >= 200) break;
    if (masse < 200) return p;
    return {b->GetPointVelocity(RVec3(depuis - Vec3(0, loin * t.mFraction, 0))), b->GetAngularVelocity().GetY(), true};
}

bool Mecanique::equilibrer(Maintien& r, float dt) {
    if (!r.equilibre) preparerEquilibre(r);
    Equilibre& e = *r.equilibre;
    if (!e.actif) return false;
    const auto& x = m_.exemplaires[r.ex];
    Body* b[19];
    for (int m = 0; m < 19; ++m) if (!(b[m] = corps(r.racine + m))) return false;
    if (!b[0]->IsActive()) return true;
    for (int m = 1; m < 19; ++m) if (!liaisons_[e.lien[m]].c) return false;
    const float g = std::max(.5f, m_.monde.GetGravity().Length()), WT = e.masse * 9.81f * e.taille;
    e.depuis += dt;

    // MARK: ce qu'il sent
    Vec3 c = Vec3::sZero(), v = Vec3::sZero();
    float poids[19];
    for (int m = 0; m < 19; ++m) { poids[m] = 1 / b[m]->GetMotionProperties()->GetInverseMass(); c += poids[m] * Vec3(b[m]->GetCenterOfMassPosition()); v += poids[m] * b[m]->GetLinearVelocity(); }
    // Ce que ses mains soulèvent pèse sur ses pieds comme lui ; ses muscles, eux, restent ceux de sa taille.
    const Charge arme = charge(r.ex);
    const float masse = e.masse + arme.masse, W = masse * g;
    c = (c + arme.masse * arme.centre) / masse; v = (v + arme.masse * arme.vitesse) / masse;
    // Où le tout se tient dans la posture : l'arme y est devant la poitrine, là où elle est maintenant.
    const Vec3 centre = (e.masse * e.centre + arme.masse * (pt(posture(x, 2).p) + tour(posture(x, 2)) * (b[2]->GetRotation().Conjugated() * (arme.centre - Vec3(b[2]->GetPosition()))))) / masse;
    struct Dehors final : BodyFilter { uint64 ex; bool ShouldCollideLocked(const Body& k) const override { return !k.IsDynamic() || k.GetUserData() != ex; } } dehors;
    dehors.ex = b[0]->GetUserData();
    Semelle s[2]; bool pose[2]; float sol[2];
    for (int k = 0; k < 2; ++k) {
        Body& p = *b[CUISSE[k] + 2];
        s[k] = semelle(*p.GetShape(), Vec3(p.GetPosition()), p.GetRotation());
        float bas = 1e9f; for (auto& q : s[k].coin) bas = std::min(bas, q.GetY());
        const Vec3 o = Vec3(p.GetCenterOfMassPosition()) + Vec3(0, .15f, 0);
        RayCastResult t; sol[k] = -1e9f;
        if (m_.monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(o), Vec3(0, -3, 0)}, t, {}, {}, dehors)) sol[k] = o.GetY() - 3 * t.mFraction;
        pose[k] = bas < sol[k] + (e.etat == Equilibre::Marche && e.passe && k == e.leve ? .004f : .012f) && p.GetRotation().RotateAxisY().GetY() > (e.etat == Equilibre::Marche ? .7f : .85f);
    }
    // MARK: ce qui l'emmène
    Vec3 pousse = Vec3::sZero(); float lacet = 0;
    {
        int n = 0; Vec3 u = Vec3::sZero();
        for (int k = 0; k < 2; ++k) if (const Porteur q = porteur(*b[0], Vec3(b[CUISSE[k] + 2]->GetCenterOfMassPosition()) + Vec3(0, .15f, 0), .6f); q.la) { u += q.allure; lacet += q.lacet; ++n; }
        if (n) {
            u /= float(n); lacet /= float(n);
            if (e.emmene) e.elan += std::min(1.f, dt / .1f) * (borne((u - e.porte) / dt, 12.f) - e.elan);
            e.porte = u; e.emmene = true; pousse = plat(e.elan);
            v -= u; e.cap += lacet * dt;
            const Vec3 pas = plat(u) * dt; e.cible += pas; e.depart += pas;
        } else e.emmene = false, e.elan = Vec3::sZero();
    }
    // Les deux mains sur ce qu'il ne saurait soulever : elles le retiennent, et ne lâchent que si on les arrache.
    bool rampe = false; Vec3 main[2]; int cote[2], agrippe = 0;
    if (arme.masse <= 0) for (auto& q : prises_) if (q.c && q.main >= r.racine && q.main < r.racine + 19) { rampe = true; if (agrippe < 2) main[agrippe] = Vec3(b[q.main - r.racine]->GetWorldTransform() * q.paume), cote[agrippe++] = q.main - r.racine; }
    const float ys = std::max(sol[0], sol[1]) > c.GetY() ? std::min(sol[0], sol[1]) : std::max(sol[0], sol[1]);
    const float h = std::max(.4f, c.GetY() - ys), w0 = std::sqrt(g / h);
    Vec3 xi = plat(c + v / w0 - pousse / (w0 * w0));  // penché du côté où le véhicule accélère, il ne tombe pas
    const bool marche = e.etat == Equilibre::Marche;
    bool porte[2];
    for (int k = 0; k < 2; ++k) porte[k] = pose[k] && e.jambe[k] > .5f && !(e.etat == Equilibre::Pas && k == e.leve) && !(marche && e.passe && k == e.leve);
    Semelles appui; Vec3 milieu = Vec3::sZero(); int combien = 0;
    for (int k = 0; k < 2; ++k) if (porte[k]) { Vec3 t[4]; const int n = marche ? s[k].touche(t) : 4; for (int i = 0; i < n; ++i) appui.p[appui.n++] = plat(marche ? t[i] : s[k].coin[i]); milieu += plat(s[k].milieu); ++combien; }
    appui.fermer();
    if (combien) milieu /= float(combien);
    e.enLAir = combien ? 0 : e.enLAir + dt;
    if (e.depuis <= dt && e.etat == Equilibre::Debout && !e.pas) e.cap = capDe(tour(x.depart));
    const Quat cap = Quat::sRotation(Vec3::sAxisY(), e.cap);
    const Vec3 devant = cap.RotateAxisX(), droite = cap.RotateAxisZ();
    const Vec3 dos = b[2]->GetRotation().RotateAxisY();

    // Le centre de masse se tient où la posture le met entre les deux pieds, ou au-dessus du seul qui porte.
    // Un pied qui se soulève un peu compte encore : c'est là qu'il veut revenir.
    Vec3 but = milieu;
    e.seul = combien == 1 && e.etat != Equilibre::Pas && !marche && e.pas ? e.seul + dt : 0;
    const bool deux = e.etat != Equilibre::Pas && !marche && combien && e.seul < .2f && std::min(e.jambe[0], e.jambe[1]) > .5f && std::max(s[0].milieu.GetY() - sol[0], s[1].milieu.GetY() - sol[1]) < .25f;
    if (deux) milieu = .5f * plat(s[0].milieu + s[1].milieu);
    // Un tireur porte son poids sur le pied de devant avant de tirer, puis pousse des talons : ce que chaque coup lui prend lui est rendu par le sol.
    e.recul *= std::exp(-dt / COUP); e.reste = std::max(0.f, e.reste - dt);
    const float levier = (e.epaule + b[0]->GetPosition().GetY() - ys) / W;  // m par N : où le sol doit pousser pour tenir contre le recul
    const Vec3 fuit = (e.recul + (e.reste > 0 ? e.attendu : Vec3::sZero())).NormalizedOr(Vec3::sZero());
    if (deux) {
        const float place = .5f * std::fabs((s[1].milieu - s[0].milieu).Dot(fuit));
        const float veut = std::min(DEVANT * place, std::max(e.recul.Length(), e.reste > 0 ? e.attendu.Length() : 0.f) * levier);
        e.avance += std::clamp(veut - e.avance, -.3f * dt, .5f * dt);
    }
    if (deux && e.ailleurs) but = milieu - .02f * devant;  // il a changé d'appuis : le poids entre les deux, un peu en avant des chevilles
    else if (deux) but = milieu + cap * plat(centre - .5f * (e.pied[0] + e.pied[1]));
    if (deux) but -= e.avance * fuit;
    // Agrippé, il se retient à la mesure de ce qui l'emporte : une part dans les bras, le reste en se penchant.
    if (agrippe) {
        float ym = 0; for (int i = 0; i < agrippe; ++i) ym += (main[i].GetY() - ys) / agrippe;
        const float bras = std::max(ym, .5f * h) / h;  // une main plus haute que son centre le retient mieux
        const Vec3 penche = PART_MAINS * pousse, veut = e.emmene && combien ? masse / bras * (penche - .5f * (w0 * w0 * (xi - but) + penche)) : Vec3::sZero();
        e.retenue += std::min(1.f, dt / .05f) * (borne(veut, RETENUE * .5f * agrippe * W) - e.retenue);
        xi += e.retenue * (bras / (masse * w0 * w0));
        // why: à la force d'une arme qu'on manie, 300 N, une main filait au départ pied au plancher dès qu'il n'était plus seul à bord, et l'autre après elle
        // Une main tire de toute sa force dans le sens où on la tire.
        // why: la même limite sur chaque axe n'en laissait que les trois cinquièmes à qui tire droit
        for (auto& q : prises_) if (q.c && q.main >= r.racine && q.main < r.racine + 19) {
            auto& k = *static_cast<SixDOFConstraint*>(q.c.GetPtr());
            const Vec3 u = (k.GetTotalLambdaMotorTranslation().Abs().NormalizedOr(Vec3::sReplicate(.577f)) + Vec3::sReplicate(.25f)).Normalized();
            for (int i = 0; i < 3; ++i) k.GetMotorSettings(A::EAxis(i)).SetForceLimit(std::max(q.force, AGRIPPE * W) * u[i]);
        }
    } else e.retenue = Vec3::sZero();
    // Un pied qui va se poser compte pour décider, pas pour pousser.
    Semelles prevu = appui;
    if (deux && combien == 1) { prevu.n = 0; for (auto& a : s) for (auto& q : a.coin) prevu.p[prevu.n++] = plat(q); prevu.fermer(); }
    const float dehorsDe = combien && !rampe ? (xi - (e.pas ? prevu : appui).proche(xi)).Length() : 0;
    const bool calme = (xi - but).Length() < .04f && v.Length() < .12f;
    e.alerte = e.etat != Equilibre::Pas && !marche && !rampe && (dehorsDe > .004f || (xi - but).Length() > .05f) ? e.alerte + dt : 0;
    e.calme = calme && e.etat == Equilibre::Debout ? e.calme + dt : 0;
    if (e.calme > .4f) e.pas = 0;

    // MARK: ce qu'il décide
    auto passer = [&](Equilibre::Etat a) { e.etat = a; e.depuis = 0; e.suivi = false; };
    auto tomber = [&] { e.vers = plat(v).LengthSq() > .01f ? plat(v).Normalized() : (xi - milieu).NormalizedOr(-devant); passer(Equilibre::Chute); };
    auto lever = [&](int k) {
        const Body& p = *b[CUISSE[k] + 2];
        e.leve = k; e.depart = Vec3(p.GetPosition()); e.departQ = p.GetRotation(); e.duree = .2f; e.ailleurs = true; e.biais = Vec3::sZero();
        e.cible = plat(s[k].milieu); ++e.pas; passer(Equilibre::Pas); porte[k] = false;
    };
    if (e.etat < Equilibre::Chute) {
        // Hors de portée d'un premier pas, il n'essaie pas : ses mains partent tout de suite.
        const Vec3 sens = (xi - milieu).NormalizedOr(devant);
        const float av = sens.Dot(devant), loin = PORTEE * std::lerp(PAS_COTE, av > 0 ? PAS_DEVANT : PAS_ARRIERE, av * av);
        const float bassin = lieu(*b[0], pt(liaisons_[e.lien[1]].l.lieu)).GetY() - ys;
        if (dos.GetY() < .55f || bassin < .62f * e.bassin || (!combien && v.GetY() < -3) || e.pas > 6 || (!marche && combien && dehorsDe > (e.pas ? 1.1f : loin))) tomber();
    }
#include "Marche.inc"
    if (e.etat == Equilibre::Debout) {
        if (combien == 1 && dehorsDe > .03f && e.alerte > REACTION && (e.jambe[0] < .5f || e.jambe[1] < .5f)) tomber();
        else if (combien && (e.seul >= .2f || (dehorsDe > (e.pas ? .04f : .015f) && e.alerte > (e.pas ? .08f : REACTION)))) {
            const Vec3 vers = (xi - milieu).NormalizedOr(devant);
            const float cote = vers.Dot(droite);
            // De côté, la jambe vers laquelle il tombe s'écarte ; sinon celle qui traîne le plus loin en arrière passe devant.
            int k = std::fabs(cote) > .75f ? cote > 0 : 0;
            if (std::fabs(cote) <= .75f) {
                const float d = (s[1].milieu - s[0].milieu).Dot(vers);
                k = std::fabs(d) > .06f ? d < 0 : (xi - plat(s[1].milieu)).LengthSq() > (xi - plat(s[0].milieu)).LengthSq();
            }
            if (e.seul >= .2f) k = porte[0];  // le pied resté en l'air ne se posera pas là : il avance
            if (!pose[1 - k] && s[1 - k].milieu.GetY() - sol[1 - k] > .07f) k = 1 - k;
            if (e.jambe[k] < .5f || e.jambe[1 - k] < .5f) tomber(); else lever(k);
        }
    }
    if (e.etat == Equilibre::Pas) {
        const int k = e.leve, a = 1 - k;
        if (combien) {
            const float reste = std::max(0.f, e.duree - e.depuis);
            const Vec3 p = appui.proche(xi), pose = p + (xi - p) * std::min(4.f, std::exp(w0 * reste));  // où sera le point de capture quand le pied touchera
            // La longueur d'un pas se compte de là où le pied s'est levé ; les pieds ne se croisent pas.
            const Vec3 d = pose + (xi - p).NormalizedOr(Vec3::sZero()) * .04f - plat(e.depart);
            const float sens = k ? 1.f : -1.f, entre = plat(e.depart - s[a].milieu).Dot(droite) * sens;
            const float av = std::clamp(d.Dot(devant), -PAS_ARRIERE, PAS_DEVANT), dr = std::max(std::min(d.Dot(droite) * sens, PAS_COTE), plat(e.pied[1] - e.pied[0]).Length() - entre);
            const Vec3 neuve = plat(e.depart) + devant * av + droite * (dr * sens);
            if (e.depuis < .75f * e.duree) e.cible = neuve;
            const float duree = std::clamp((e.cible - plat(e.depart)).Length() / ALLURE + .1f, .2f, .32f);
            if (e.depuis < .4f * duree) e.duree = duree;
        }
        if ((e.depuis > .85f * e.duree && pose[k]) || e.depuis > e.duree + .25f) { passer(Equilibre::Debout); e.alerte = 0; porte[k] = pose[k] && e.jambe[k] > .5f; }
    }
    if (e.etat == Equilibre::Chute && (e.depuis > 2.5f || (e.depuis > .25f && v.Length() < .5f && c.GetY() - ys < .45f))) passer(Equilibre::Tombe);
    if (e.etat == Equilibre::Tombe) return false;
    // Un mouvement commencé va au bout ; sans cela le calcul s'endormirait un pied en l'air.
    // why: poussé juste avant la fin de la demi-seconde de calme de Jolt, il s'arrêtait net en plein élan
    if (e.etat != Equilibre::Debout || v.Length() > .03f || (e.calme > 0 && e.calme < .7f && e.pas)) for (auto* k : b) k->ResetSleepTimer();

    // MARK: ce que donnent ses muscles
    auto moteur = [&](int m, Quat visee, const Moteur& o) {  // visee : du segment, dans son porteur
        auto& l = liaisons_[e.lien[m]];
        auto& k = pivot(l);
        constexpr int axes[] = {1, 2, 0};
        constexpr A::EAxis tours[] = {A::RotationX, A::RotationY, A::RotationZ};
        for (int i = 0; i < 3; ++i) if (l.l.minimum[axes[i]] < l.l.maximum[axes[i]]) {
            auto& s = k.GetMotorSettings(tours[i]);
            s.mSpringSettings.mStiffness = o.raideur; s.mSpringSettings.mDamping = o.amorti;
            s.SetTorqueLimits(o.mini[axes[i]], o.maxi[axes[i]]);
            k.SetMotorState(tours[i], EMotorState::Position);
        } else if (jambe(m)) k.SetMotorState(tours[i], EMotorState::Off);
        k.SetTargetOrientationBS(visee);
    };
    auto pere = [&](int m) { return liaisons_[e.lien[m]].a - r.racine; };
    auto pivotDe = [&](int m) { return lieu(*b[m], pt(liaisons_[e.lien[m]].l.lieu)); };
    auto couple = [&](int m, Vec3 t, const Moteur& o) {  // un couple voulu, dans le monde : la cible se met juste assez loin pour que le muscle le donne
        moteur(m, b[pere(m)]->GetRotation().Conjugated() * petit(t / o.raideur) * b[m]->GetRotation(), o);
    };
    auto bornes = [&](int k, int n, float raideur, float amorti) {  // n : 0 hanche, 1 genou, 2 cheville
        const float f = WT * e.jambe[k];
        Moteur o{raideur, amorti, {}, {}};
        if (n == 0) { o.mini = Vec3(-HANCHE_ECARTE, -HANCHE_TOURNE, -HANCHE_TEND); o.maxi = Vec3(HANCHE_SERRE, HANCHE_TOURNE, HANCHE_PLIE); }
        if (n == 1) { o.mini = Vec3(0, 0, -GENOU_PLIE); o.maxi = Vec3(0, 0, GENOU_TEND); }
        if (n == 2) { o.mini = Vec3(-PIED_DEHORS, -PIED_DEHORS, -PIED_POINTE); o.maxi = Vec3(PIED_DEDANS, PIED_DEHORS, PIED_LEVE); }
        if (!k) { const float a = o.mini.GetX(); o.mini.SetX(-o.maxi.GetX()); o.maxi.SetX(-a); }
        o.mini *= f; o.maxi *= f;
        return o;
    };
    auto simple = [&](int m, float raideur, float amorti, float force) {
        return Moteur{raideur, amorti, Vec3::sReplicate(-force), Vec3::sReplicate(force)};
    };

    auto mener = [&](int m, Quat visee, const Moteur& o) { if (!liaisons_[e.lien[m]].mou) moteur(m, visee, o); };  // un bras traversé par une balle pend

    if (e.etat == Equilibre::Chute) {
        // Les mains vont au sol du côté où il tombe, le menton rentre, les jambes cèdent en freinant.
        // why: des bras plus raides (260 N.m/rad) passaient la butée de l'épaule au choc ; un cou plus raide et moins amorti passait la sienne
        const float av = e.vers.Dot(devant), f = WT / (75 * 9.81f * 1.78f);
        for (int k = 0; k < 2; ++k) {
            const int m = EPAULE[k] + 1;
            const Vec3 cote = droite * (k ? .30f : -.30f), bras = (Vec3(0, -1, 0) + .75f * e.vers + cote).Normalized();
            const Vec3 axe = (pt(liaisons_[e.lien[m + 1]].l.lieu) - pt(liaisons_[e.lien[m]].l.lieu)).Normalized();
            // Des mains pleines ne lâchent pas pour se rattraper : c'est le choc qui leur arrache ce qu'elles tiennent.
            if (arme.masse <= 0 && !rampe) {
                mener(m, Quat::sFromTo(axe, b[m - 1]->GetRotation().Conjugated() * bras), simple(m, 100 * f, 12 * f, 60 * f));
                mener(m + 1, Quat::sRotation(Vec3::sAxisZ(), .25f), simple(m, 220 * f, 7 * f, 47 * f));
                mener(m + 2, Quat::sRotation(Vec3::sAxisZ(), av > 0 ? .3f : -.3f), simple(m, 40 * f, 1 * f, 12 * f));
            }
            const int j = CUISSE[k];
            moteur(j, Quat::sRotation(Vec3::sAxisZ(), .7f), bornes(k, 0, 160 * f, 22 * f));
            moteur(j + 1, Quat::sRotation(Vec3::sAxisZ(), -.9f), bornes(k, 1, 120 * f, 16 * f));
            moteur(j + 2, Quat::sIdentity(), bornes(k, 2, 60 * f, 4 * f));
        }
        for (int m : {3, 4}) moteur(m, Quat::sRotation(Vec3::sAxisZ(), av < .3f ? -.35f : .2f), simple(m, 60 * f, 8 * f, 30 * f));
        return true;
    }

    const float f = WT / (75 * 9.81f * 1.78f);
    // MARK: les jambes qui ne portent pas
    Vec3 elance = Vec3::sZero();  // ce que la hanche leur donne : l'autre jambe le reprend, sinon le bassin tournerait
    for (int k = 0; k < 2; ++k) if (!porte[k]) {
        const int j = CUISSE[k];
        if (e.jambe[k] < .5f || !(deux || ((e.etat == Equilibre::Pas || (e.etat == Equilibre::Marche && e.passe)) && k == e.leve))) {  // blessée elle pend, en l'air elle garde sa posture
            for (int n = 0; n < 3; ++n) moteur(j + n, tour(posture(x, pere(j + n))).Conjugated() * tour(posture(x, j + n)), bornes(k, n, (n == 2 ? 200 : 900) * f, (n == 2 ? 5 : 45) * f));
            continue;
        }
        const Vec3 r0 = pivotDe(j);
        // La jambe qui avance : le pied va d'un appui à l'autre, le genou se plie comme il faut.
        Vec3 ou = Vec3(b[j + 2]->GetPosition()); Quat plante = b[j + 2]->GetRotation();
        const Quat arrive = cap * tour(posture(x, j + 2));
        if (e.etat == Equilibre::Marche) {
            // La pointe quitte le sol la dernière, le talon arrive le premier.
            const float u = std::clamp((e.depuis - e.deuxPieds) / std::max(.1f, e.periode - e.deuxPieds), 0.f, 1.f), a = passage(u);
            const float vif = e.dernier ? 0.f : std::clamp(e.allure / ALLURE_LIBRE, 0.f, 1.f);
            const float elan = std::min(1.f, plat(e.cible - e.depart).Length());  // m : un grand pas se lève plus haut, même s'il est le dernier
            const Quat plat0 = Quat::sRotation(Vec3::sAxisY(), e.tour * std::max(0.f, e.periode - e.depuis)) * arrive, leve = Quat::sRotation(droite, TALON * vif) * plat0;
            const Semelle z0 = semelle(*b[j + 2]->GetShape(), Vec3::sZero(), plat0), z1 = semelle(*b[j + 2]->GetShape(), Vec3::sZero(), leve);
            float bas = 1e9f; for (auto& q : z1.coin) bas = std::min(bas, q.GetY());
            Vec3 fin = e.cible - plat(z0.milieu) + plat(.5f * (z0.coin[0] + z0.coin[2]) - .5f * (z1.coin[0] + z1.coin[2])); fin.SetY(ys - bas);
            ou = e.depart + (fin - e.depart) * a;
            // Il passe à côté de la jambe qui porte, sans la toucher.
            const Vec3 dedans = droite * (k ? 1.f : -1.f);
            ou += dedans * std::max(0.f, .20f - (ou + plat(z0.milieu) - plat(s[1 - k].milieu)).Dot(dedans)) * std::min(1.f, 16 * u * u * (1 - u) * (1 - u));
            ou.SetY(ou.GetY() + (.05f + .035f * std::max(vif, elan)) * 16 * u * u * (1 - u) * (1 - u) - .6f * std::max(0.f, e.depuis - e.periode));
            plante = e.departQ.SLERP(leve, std::min(1.f, 1.35f * a)).Normalized();
        } else if (e.etat == Equilibre::Pas && k == e.leve) {
            const float u = std::clamp(e.depuis / e.duree, 0.f, 1.f), a = u * u * u * (10 + u * (6 * u - 15));
            const Semelle z = semelle(*b[j + 2]->GetShape(), Vec3::sZero(), arrive);
            Vec3 fin = e.cible - plat(z.milieu); fin.SetY(ys - z.milieu.GetY());
            ou = e.depart + (fin - e.depart) * a;
            ou.SetY(ou.GetY() + .1f * 16 * u * u * (1 - u) * (1 - u) - .5f * std::max(0.f, e.depuis - e.duree));
            plante = e.departQ.SLERP(arrive, std::min(1.f, 1.6f * a)).Normalized();
        } else {  // soulevé par la poussée, il se repose là où il est
            plante = Quat::sRotation(Vec3::sAxisY(), capDe(plante * tour(posture(x, j + 2)).Conjugated())) * tour(posture(x, j + 2));
            const Semelle z = semelle(*b[j + 2]->GetShape(), Vec3::sZero(), plante);
            ou = plat(s[k].milieu - z.milieu) + Vec3(0, sol[k] - z.milieu.GetY() - .01f, 0);
        }
        const Vec3 l0 = pt(liaisons_[e.lien[j]].l.lieu), l1 = pt(liaisons_[e.lien[j + 1]].l.lieu), l2 = pt(liaisons_[e.lien[j + 2]].l.lieu);
        const Vec3 A0 = l1 - l0, B0 = l2 - l1;
        Vec3 u = ou + plante * l2 - r0;
        const float L = std::min(u.Length(), .995f * (A0.Length() + B0.Length()));
        u = u.NormalizedOr(-Vec3::sAxisY());
        // Le genou ne tourne que sur Z : A.Rz(q)B = ca cos q + cb sin q + cc.
        const float ca = A0.GetX() * B0.GetX() + A0.GetY() * B0.GetY(), cb = A0.GetY() * B0.GetX() - A0.GetX() * B0.GetY(), cc = A0.GetZ() * B0.GetZ();
        const float but2 = .5f * (L * L - A0.LengthSq() - B0.LengthSq()) - cc, n2 = std::sqrt(ca * ca + cb * cb);
        const float q = std::atan2(cb, ca) - std::acos(std::clamp(but2 / n2, -1.f, 1.f));
        float plie = std::clamp(q, -2.2f, 0.f);
        if (e.etat == Equilibre::Marche) {
            // why: une jambe tendue qui raccourcit plie le genou d'un coup ; il commence donc à plier en quittant le sol, et la cuisse n'a rien à rattraper
            const float u = std::clamp((e.depuis - e.deuxPieds) / std::max(.1f, e.periode - e.deuxPieds), 0.f, 1.f), s1 = u * u * (3 - 2 * u);
            const float w = std::pow(u, .8f), va = e.genou * (1 - s1) - (.55f + .45f * std::clamp(std::max(e.allure / ALLURE_LIBRE, plat(e.cible - e.depart).Length()), 0.f, 1.f)) * 16 * w * w * (1 - w) * (1 - w);
            plie = std::min(va, std::lerp(va, plie, s1));
        }
        const Quat genou = Quat::sRotation(Vec3::sAxisZ(), plie);
        auto base = [](Vec3 u, Vec3 z) { const Vec3 w = (z - z.Dot(u) * u).Normalized(); return Mat44(Vec4(u, 0), Vec4(w, 0), Vec4(u.Cross(w), 0), Vec4(0, 0, 0, 1)).GetQuaternion(); };
        const Quat cuisse = base(u, (cap * tour(posture(x, j))).RotateAxisZ()) * base((A0 + genou * B0).Normalized(), Vec3::sAxisZ()).Conjugated();
        const Quat vise[3] = {b[0]->GetRotation().Conjugated() * cuisse, genou, (cuisse * genou).Conjugated() * plante};
        for (int n = 0; n < 3; ++n) {
            const float K = (n == 0 ? 2800 : n == 1 ? 1300 : 300) * f, D = (n == 0 ? 90 : n == 1 ? 32 : 5) * f;
            const Vec3 rj = pivotDe(j + n);
            Vec3 t = Vec3::sZero();
            for (int q = n; q < 3; ++q) t -= (Vec3(b[j + q]->GetCenterOfMassPosition()) - rj).Cross(Vec3(0, -poids[j + q] * g, 0));
            const Quat P = b[pere(j + n)]->GetRotation();
            const Vec3 allure = e.suivi ? borne(P * ecartQ(vise[n] * e.visee[n].Conjugated()) / dt, 14.f) : Vec3::sZero();
            t += D * allure;  // l'amorti ne freine que l'écart au geste
            if (n == 0) elance += borne(K * ecartQ(P * vise[0] * b[j]->GetRotation().Conjugated()) + D * (allure - b[j]->GetAngularVelocity() + b[0]->GetAngularVelocity()), .17f * WT);
            moteur(j + n, P.Conjugated() * petit(t / K) * P * vise[n], bornes(k, n, K, D));
            e.visee[n] = vise[n];
        }
        e.suivi = true;
    }
    // Le tronc se redresse sur les hanches. Une hanche ne recule que d'une vingtaine de degrés : pour porter un pied plus loin derrière, le bassin bascule en avant.
    float recule = 0;
    if (e.pas && e.etat != Equilibre::Marche) for (int k = 0; k < 2; ++k) {
        const Vec3 u = (e.etat == Equilibre::Pas && k == e.leve ? e.cible : plat(s[k].milieu)) - plat(pivotDe(CUISSE[k]));
        recule = std::max(recule, std::atan2(-u.Dot(devant), .9f * e.bassin) + liaisons_[e.lien[CUISSE[k]]].l.minimum[2] + .1f);
    }
    // En marchant, le bassin suit la jambe qui avance, le buste et les bras lui répondent en sens contraire.
    e.elanBras += dt / .35f * ((e.etat == Equilibre::Marche ? std::clamp(e.allure / ALLURE_LIBRE, 0.f, 1.3f) : 0.f) - e.elanBras);
    const float ciseau = e.elanBras * std::clamp((plat(s[1].milieu) - plat(s[0].milieu)).Dot(devant) / (PAS_TAILLE * e.taille), -1.2f, 1.2f);
    const Quat droit = Quat::sRotation(Vec3::sAxisY(), BASSIN * ciseau) * Quat::sRotation(droite, -std::min(recule, .6f) - PENCHE * e.elanBras) * cap * tour(posture(x, 0));
    Vec3 T = 800 * f * ecartQ(droit * b[0]->GetRotation().Conjugated()) - 110 * f * (b[0]->GetAngularVelocity() - Vec3(0, lacet, 0));
    T = borne(T, .22f * WT);
    Vec3 p = Vec3::sZero(), F = Vec3::sZero();
    // En marchant : de combien la semelle roule sur sa pointe, rad.
    auto pointe = [&](int k) {
        const float vif = std::clamp(e.allure / ALLURE_LIBRE, 0.f, 1.f), u = (e.depuis - e.deuxPieds) / (e.periode - e.deuxPieds);
        return POINTE * vif * (k == e.leve ? (e.depart0 ? 0.f : std::lerp(.25f, 1.f, std::min(1.f, e.depuis / e.deuxPieds))) : .25f * std::clamp((u - .5f) / .5f, 0.f, 1.f));
    };
    if (combien) {
        // Le bassin ne monte pas plus haut que des jambes presque tendues ne le portent.
        float bassin = e.bassin + ys - (agrippe ? std::min(PLIE, .02f * pousse.Length()) : 0.f);
        // Tant que les deux pieds comptent, il plie les genoux pour les garder au sol tous les deux.
        for (int k = 0; k < 2; ++k) if (porte[k] || deux) {
            const int j = CUISSE[k];
            const Vec3 hanche = pivotDe(j), cheville = pivotDe(j + 2);
            const float L = .985f * ((pt(liaisons_[e.lien[j + 1]].l.lieu) - pt(liaisons_[e.lien[j]].l.lieu)).Length() + (pt(liaisons_[e.lien[j + 2]].l.lieu) - pt(liaisons_[e.lien[j + 1]].l.lieu)).Length());
            const float d2 = std::min(plat(hanche - cheville).LengthSq(), .75f * L * L);
            const Quat q0 = tour(posture(x, j + 2));
            const float pied = (e.etat == Equilibre::Marche ? .17f * std::sin(pointe(k)) : 0.f) + sol[k] + (q0 * pt(liaisons_[e.lien[j + 2]].l.lieu) - semelle(*b[j + 2]->GetShape(), Vec3::sZero(), q0).milieu).GetY();  // la cheville quand la semelle est à plat
            bassin = std::min(bassin, pied + std::sqrt(L * L - d2) + pivotDe(1).GetY() - hanche.GetY());
        }
        const float Fy = std::clamp(W + masse * (110 * (bassin - pivotDe(1).GetY()) - 15 * v.GetY()), .15f * W, 1.9f * W);
        // Le centre de pression pousse le point de capture vers son but. Il ne sort jamais des semelles.
        // Ce qui l'écarte toujours du même côté (un pied de travers, un sac) se compense peu à peu.
        const Vec3 veut = e.etat == Equilibre::Marche ? e.pousse + 3.f * (xi - e.ref) : xi + .8f * (xi - but) + e.biais + borne(e.recul * levier, .3f);
        // Un pied devant l'autre, le bout des talons est aussi sur le côté : contre le recul il pousse d'abord dans l'axe du tir, sinon il part de travers.
        const Vec3 cote = fuit.Cross(Vec3::sAxisY());
        const bool tire = deux && e.avance >= .005f && cote.LengthSq() > .5f;
        auto serrer = [&](Vec3 q, float k) { return q + cote * ((k - 1) * (q - milieu).Dot(cote)); };
        if (tire) { Semelles large = appui; for (int i = 0; i < large.n; ++i) large.p[i] = serrer(large.p[i], DROIT); p = serrer(large.proche(serrer(veut, DROIT)), 1 / DROIT); }
        else p = appui.proche(veut);
        if (marche && combien == 1) {  // why: poussé jusqu'au bord de la semelle, le pied s'y couche
            const float bord = (p - plat(s[porte[1]].milieu)).Dot(droite), M = .02f;
            p += droite * (std::clamp(bord, -M, M) - bord);
        }
        const Vec3 ecart = tire ? cote * (xi - but).Dot(cote) : xi - but, reste = tire ? cote * (p - veut).Dot(cote) : p - veut;
        if (e.etat == Equilibre::Debout && deux && reste.LengthSq() < (tire ? 1e-4f : 1e-6f)) e.biais = borne(e.biais + dt * ecart, .06f);
        const Vec3 manque = (p - veut) * Fy;  // N.m que la cheville ne peut pas donner : la hanche les cherche en penchant le tronc
        const float penche = deux && combien == 1 && e.pas ? 0.f : std::clamp((dos.GetY() - .82f) / .12f, 0.f, 1.f);
        // Contre le recul, ce qui le tient de côté passe d'abord ; l'axe du tir a le reste.
        const auto partager = [&](Vec3 a, float n) { if (!tire) return borne(a, n); const float l = std::clamp(a.Dot(cote), -.6f * n, .6f * n); return cote * l + borne(a - cote * a.Dot(cote), std::sqrt(n * n - l * l)); };
        const Vec3 rend = partager(manque, .24f * WT);
        T += Vec3(-rend.GetZ(), 0, rend.GetX()) * (e.etat == Equilibre::Marche ? .15f * penche : e.etat == Equilibre::Pas || e.pas ? .35f * penche : penche);
        const Vec3 d = p - plat(c);
        // L'élan de la jambe levée se reprend sur l'autre, sauf ce qui le précipiterait dans sa chute : le tronc l'encaisse.
        const Vec3 chute = (xi - p).NormalizedOr(Vec3::sZero());
        const float pousse = (elance.GetZ() * chute.GetX() - elance.GetX() * chute.GetZ()) / h;
        elance *= pousse > 0 ? .5f : 1.f;
        T += elance;
        for (int i = 0; i < agrippe; ++i) T -= (main[i] - c).Cross(e.retenue / float(agrippe));
        F = Vec3((T.GetZ() - d.GetX() * Fy) / h, 0, (-T.GetX() - d.GetZ() * Fy) / h);
        F = partager(F, .5f * Fy) + Vec3(0, Fy, 0);
    }
    float libre = combien ? T.GetY() - (p - plat(c)).Cross(F).GetY() : 0;
    float vire = 0;  // N.m : ce que la semelle ne peut pas retenir, la taille le prend en tournant le buste à l'inverse
    if (marche) vire = libre - std::clamp(libre, -.02f * WT, .02f * WT), vire = std::clamp(vire, -.05f * WT, .05f * WT), libre = std::clamp(libre, -.02f * WT, .02f * WT);  // why: au-delà, la semelle tourne sur elle-même et glisse
    // Le partage du poids entre les deux pieds suit le centre de pression.
    float part[2] = {porte[0] ? 1.f : 0.f, porte[1] ? 1.f : 0.f}; Vec3 reste = Vec3::sZero();
    if (combien == 2) {
        const Vec3 a = plat(e.etat == Equilibre::Marche ? s[0].porte() : s[0].milieu), u = plat(e.etat == Equilibre::Marche ? s[1].porte() : s[1].milieu) - a;
        part[1] = std::clamp((p - a).Dot(u) / std::max(u.LengthSq(), 1e-6f), 0.f, 1.f); part[0] = 1 - part[1];
        reste = p - a - u * part[1];
    } else if (combien) reste = p - (e.etat == Equilibre::Marche ? plat(s[porte[1]].porte()) : milieu);

    for (int k = 0; k < 2; ++k) {
        const int j = CUISSE[k];
        const Vec3 r0 = pivotDe(j), r2 = pivotDe(j + 2);
        if (porte[k]) {
            const bool enMarche = e.etat == Equilibre::Marche;
            Semelles seul; if (Vec3 q[4]; enMarche) { const int n = s[k].touche(q); for (int i = 0; i < n; ++i) seul.p[seul.n++] = plat(q[i]); } else for (auto& q : s[k].coin) seul.p[seul.n++] = plat(q);
            seul.fermer();
            Vec3 cp = seul.proche(plat(enMarche ? s[k].porte() : s[k].milieu) + reste); cp.SetY(sol[k]);
            const Vec3 Fk = part[k] * F;
            // La jambe suit son pied : ni le genou ni la cuisse ne tournent autour de la ligne hanche cheville.
            const Vec3 axe = (r2 - r0).NormalizedOr(-Vec3::sAxisY());
            const Quat q0 = (enMarche ? Quat::sRotation(Vec3::sAxisY(), capDe(b[j + 2]->GetRotation() * tour(posture(x, j + 2)).Conjugated())) : cap) * tour(posture(x, j));
            const float tourne = b[j]->GetRotation().RotateAxisZ().Cross(q0.RotateAxisZ()).Dot(axe);
            const Vec3 vrille = axe * (90 * f * tourne - 6 * f * b[j]->GetAngularVelocity().Dot(axe));
            // Le talon posé, la semelle descend ; à la fin de l'appui elle roule sur sa pointe.
            Vec3 roule = Vec3::sZero();
            if (enMarche) {
                const Quat vise = Quat::sRotation(droite, -pointe(k)) * Quat::sRotation(Vec3::sAxisY(), capDe(b[j + 2]->GetRotation() * tour(posture(x, j + 2)).Conjugated())) * tour(posture(x, j + 2));
                // why: sans le redresser aussi de côté, un pied posé un peu penché roulait sur son bord et glissait
                const Vec3 tors = ecartQ(vise * b[j + 2]->GetRotation().Conjugated()) * 160 * f - 6 * f * b[j + 2]->GetAngularVelocity();
                roule = droite * std::clamp(tors.Dot(droite), -.05f * WT, .03f * WT) + devant * std::clamp(tors.Dot(devant), -.022f * WT, .022f * WT);
            }
            for (int n = 0; n < 3; ++n) {
                const Vec3 rj = pivotDe(j + n);
                Vec3 t = -(cp - rj).Cross(Fk) - Vec3(0, part[k] * libre, 0);
                for (int q = n; q < 3; ++q) t -= (Vec3(b[j + q]->GetCenterOfMassPosition()) - rj).Cross(Vec3(0, -poids[j + q] * g, 0));
                if (n == 0) t += vrille;
                if (n == 2) t += roule;
                couple(j + n, t, bornes(k, n, (n == 2 ? 900 : 1600) * f, (n == 2 ? 6 : 12) * f));
            }
        }
    }
    // Ce qui est au-dessus des hanches garde la posture, et porte ce que les mains tiennent (Tenue.cpp). En marche, les bras vides balancent.
    const bool vides = arme.masse <= 0;
    for (int m = 1; m < 19; ++m) if (!jambe(m)) {
        auto& x = liaisons_[e.lien[m]];
        Quat vise = cible(x); float part = 1;
        if (e.elanBras > .01f) {
            const int cote = m > 11 ? 1 : 0, n = m - EPAULE[cote];
            const float va = cote ? -ciseau : ciseau;  // le bras gauche avance avec le pied droit
            if (m == 1 || m == 2) vise = Quat::sRotation(Vec3::sAxisY(), -.5f * (BASSIN + (vides ? BUSTE : 0)) * ciseau) * Quat::sRotation(Vec3::sAxisZ(), .5f * PENCHE * e.elanBras) * vise;
            else if (m == 3 || m == 4) vise = Quat::sRotation(Vec3::sAxisY(), vides ? .5f * BUSTE * ciseau : 0) * vise;
            else if (vides && n == 1) vise = Quat::sRotation(Vec3::sAxisZ(), BRAS * va - .04f * e.elanBras) * vise;
            else if (vides && n == 2) vise = Quat::sRotation(Vec3::sAxisZ(), .28f * e.elanBras + .35f * std::max(0.f, va)) * vise;
            if (vides && m > 4 && m != 5 && m != 12) part = .6f;
        }
        if (vire != 0 && m < 3) vise = Quat::sRotation(Vec3::sAxisY(), -vire / x.l.raideur) * vise;
        if (agrippe) {
            Vec3 t = Vec3::sZero();
            for (int i = 0; i < agrippe; ++i) if (m < 3 || (m > 4 && (m > 11) == (cote[i] > 11))) t -= (main[i] - pivotDe(m)).Cross(e.retenue / float(agrippe));
            const Quat P = b[pere(m)]->GetRotation();
            if (m < 3) t += .5f * INCLINE * x.l.raideur / g * Vec3::sAxisY().Cross(pousse);  // le dos va vers le dedans du virage avec le bassin
            vise = P.Conjugated() * petit(t / x.l.raideur) * P * vise;
        }
        mener(m, vise, simple(m, x.l.raideur * part, x.l.amorti * part, x.l.muscle));
    }
    return true;
}

// Aller quelque part à pied. Rien ne le pousse : ses jambes l'y mènent, ou il n'y arrive pas.
bool Mecanique::aller(int ex, V3 ou, float vite) {
    for (auto& r : muscles_) if (r.ex == ex && r.tient) {
        if (empechement(ex, ou, vite)) return false;
        auto& e = *r.equilibre;
        e.va = true; e.ou = Vec3(ou[0], 0, ou[2]); e.vite = std::clamp(vite, .5f, VITE);
        for (int m = 0; m < 19; ++m) if (auto* k = corps(r.racine + m)) m_.monde.GetBodyInterfaceNoLock().ActivateBody(k->GetID());
        return true;
    }
    return false;
}
float Mecanique::debout(const std::vector<int>& l) const {
    float m = 0; for (auto& r : muscles_) if (r.equilibre && r.equilibre->actif && r.equilibre->etat < Equilibre::Chute && std::find(l.begin(), l.end(), m_.corpsDe[r.racine]) != l.end()) m += r.equilibre->masse;
    return m;
}
// Celui dont les mains tiennent ce canon. Le coup a déjà poussé l'arme ; ici il ne fait que le sentir, ou s'y attendre.
Mecanique::Maintien* Mecanique::tireur(int canon) {
    if (m_.corpsDe[canon] < 0) return nullptr;
    for (int i : ensemble(m_.corpsDe[canon])) for (auto& p : prises_) if (p.c && m_.corpsDe[p.objet] == i)
        for (auto& r : muscles_) if (r.tient && p.main >= r.racine && p.main < r.racine + 19) { if (!r.equilibre) preparerEquilibre(r); return r.equilibre->actif && corps(r.racine) ? &r : nullptr; }
    return nullptr;
}
void Mecanique::reculer(int canon, Vec3 bouche, Vec3 elan) {
    if (auto* r = tireur(canon)) { r->equilibre->recul += plat(elan) / COUP; r->equilibre->epaule = bouche.GetY() - corps(r->racine)->GetPosition().GetY(); }
}
bool Mecanique::arcBouter(int canon, Vec3 force, float duree) {
    auto* r = tireur(canon);
    if (r) {
        auto& e = *r->equilibre; e.attendu = plat(force); e.reste = duree; e.epaule = corps(canon)->GetPosition().GetY() - corps(r->racine)->GetPosition().GetY();
        for (int m = 0; m < 19; ++m) if (auto* k = corps(r->racine + m)) m_.monde.GetBodyInterfaceNoLock().ActivateBody(k->GetID());
    }
    return r;
}
// Ce qu'il ne sait pas encore faire se refuse avant de partir ; les limites sont celles des essais (essais/Equilibre.cpp, `marche`).
const char* Mecanique::empechement(int ex, V3 ou, float vite) {
    for (auto& r : muscles_) if (r.ex == ex) {
        if (!r.equilibre) preparerEquilibre(r);
        const Equilibre* e = r.equilibre.get();
        if (!r.tient || !e->actif || e->etat >= Equilibre::Chute) return "il n'est pas debout, il ne peut pas marcher";
        if (std::min(e->jambe[0], e->jambe[1]) < 1) return "blessé à la jambe, il ne peut pas marcher";
        if (vite > COURSE) return "il ne sait pas encore courir";
        const auto& x = m_.exemplaires[ex];
        if (charge(ex).masse > 0) return "il ne sait pas encore marcher en tenant quelque chose";
        if (tour(posture(x, 2)).RotateAxisY().GetY() < .975f) return "il ne sait pas encore marcher le dos penché";
        if (std::fabs(e->pied[1].GetX() - e->pied[0].GetX()) > .10f) return "il ne sait pas encore partir un pied loin derrière l'autre";
        const Body* b = corps(r.racine); if (!b) return "il n'est pas debout, il ne peut pas marcher";
        const Quat q = b->GetRotation() * tour(posture(x, 0)).Conjugated();
        const Vec3 route = Vec3(ou[0], 0, ou[2]) - plat(Vec3(b->GetPosition()));
        if (route.Length() < .9f) return "c'est trop près, il y est presque";
        if (std::fabs(std::remainder(std::atan2(-route.GetZ(), route.GetX()) - capDe(q), 2 * JPH_PI)) > VIRAGE) return "il ne sait pas encore se retourner : il ne va que devant lui";
        return nullptr;
    }
    return "ce n'est pas un personnage qui marche";
}
Simulation::Marche Mecanique::marche(int ex) const {
    for (auto& r : muscles_) if (r.ex == ex) {
        if (!r.tient) return Simulation::Marche::Tombe;
        if (r.equilibre && r.equilibre->actif) return r.equilibre->etat >= Equilibre::Chute ? Simulation::Marche::Tombe : r.equilibre->va || r.equilibre->etat == Equilibre::Marche ? Simulation::Marche::EnRoute : Simulation::Marche::Arret;
    }
    return Simulation::Marche::Arret;
}
void Mecanique::halte(int ex) { for (auto& r : muscles_) if (r.ex == ex && r.equilibre) r.equilibre->va = false; }

// MARK: endormi debout
bool Mecanique::tranquille(int ex) const {
    for (auto& r : muscles_) if (r.ex == ex) { const Body* b = corps(r.racine); return r.tient && b && !b->IsActive() && r.equilibre && r.equilibre->actif && r.equilibre->etat == Equilibre::Debout; }
    return false;
}
void Mecanique::debouts(const std::function<void(int)>& un) {
    for (auto& r : muscles_) if (r.tient) {
        const Body* b = corps(r.racine); if (!b || b->IsActive()) continue;
        if (!r.equilibre) preparerEquilibre(r);
        if (tranquille(r.ex)) un(r.ex);
    }
}
bool Mecanique::suspendre(int ex, std::array<V3, 8>& pivots, V3& devant, std::vector<char>& part) const {
    constexpr char DE[19] = {3, 4, 5, 7, 7, 6, 6, 6, 6, 1, 1, 0, 6, 6, 6, 6, 2, 2, 0};
    for (auto& r : muscles_) if (r.ex == ex) {
        const Equilibre& e = *r.equilibre;
        auto pivotDe = [&](int m) { return lieu(*corps(r.racine + m), pt(liaisons_[e.lien[m]].l.lieu)); };
        for (int m = 0; m < 19; ++m) if (!corps(r.racine + m)) return false;
        const Vec3 p[8] = {pivotDe(11), pivotDe(9), pivotDe(18), pivotDe(16), pivotDe(1), pivotDe(2), .5f * (pivotDe(5) + pivotDe(12)), pivotDe(3)};
        for (int i = 0; i < 8; ++i) pivots[i] = {p[i].GetX(), p[i].GetY(), p[i].GetZ()};
        const Vec3 x = Quat::sRotation(Vec3::sAxisY(), capDe(corps(r.racine)->GetRotation() * tour(posture(m_.exemplaires[ex], 0)).Conjugated()) + capDe(tour(m_.exemplaires[ex].depart))).RotateAxisX();
        devant = {x.GetX(), 0, x.GetZ()};
        // Par corps : ses segments, ce que ses mains tiennent, puis ce qui pend à l'un d'eux.
        std::vector<char> de(m_.corps.size(), -1);
        for (int m = 0; m < 19; ++m) de[m_.corpsDe[r.racine + m]] = DE[m];
        for (auto& s : prises_) if (s.c && s.main >= r.racine && s.main < r.racine + 19 && m_.corpsDe[s.objet] >= 0 && de[m_.corpsDe[s.objet]] < 0) de[m_.corpsDe[s.objet]] = 6;
        for (bool encore = true; encore;) {
            encore = false;
            for (auto& l : liaisons_) if (!l.rompu && l.c) {
                const int a = m_.corpsDe[l.a], b = m_.corpsDe[l.b];
                if (a >= 0 && b >= 0 && de[a] >= 0 && de[b] < 0) { de[b] = de[a]; encore = true; }
            }
        }
        part.assign(m_.corpsDe.size(), 0);
        for (size_t g = 0; g < part.size(); ++g) if (const int c = m_.corpsDe[g]; c >= 0 && de[c] > 0) part[g] = de[c];
        return true;
    }
    return false;
}
}  // namespace sm
