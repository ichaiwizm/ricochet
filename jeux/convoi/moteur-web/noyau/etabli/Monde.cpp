// L'établi : un seul fil, un pas fixe de 1/1920 s, le même résultat quel que soit le nombre d'images par seconde.
#include "Main.hpp"
#include "MondeLire.hpp"
#include "../JoltCommun.hpp"
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Constraints/TwoBodyConstraint.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#ifdef ETABLI_DOUBLURE
#include "main_clou.hpp"  // outils/etabli/essais : la griffe sans le lot « bois »
#define ETABLI_BOIS 1
#elif !defined(ETABLI_SANS_BOIS)
#include "Bois.hpp"
#define ETABLI_BOIS 1
#endif
#ifndef ETABLI_SANS_CASSE
#include "Casse.hpp"
#define ETABLI_CASSE 1
#endif

namespace etabli {
using namespace JPH;
namespace {
enum : ObjectLayer { FIXE, MOBILE, BRAS };
struct Couches final : BroadPhaseLayerInterface { uint GetNumBroadPhaseLayers() const override { return 2; } BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer l) const override { return BroadPhaseLayer(l == FIXE ? 0 : 1); } };
struct Large final : ObjectVsBroadPhaseLayerFilter { bool ShouldCollide(ObjectLayer l, BroadPhaseLayer b) const override { return l == MOBILE || (l == FIXE && b == BroadPhaseLayer(1)); } };
struct Paire final : ObjectLayerPairFilter { bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override { return a != BRAS && b != BRAS && (a == MOBILE || b == MOBILE); } };
// Rebond à 1 m/s et frottement, par couple. Acier trempé sur acier : 0,6 environ ; le reste supposé, à l'échelle des essais de chute courants.
struct Couple { float rebond, frottement; };
Couple couple(Matiere a, Matiere b) {
    auto bois = [](Matiere m) { return m == Matiere::Pin || m == Matiere::Frene || m == Matiere::Chene; };
    if (a > b) std::swap(a, b);
    if (a == Matiere::Acier && b == a) return {.62f, .30f};
    if (bois(a) && bois(b)) return {.36f, .42f};
    if (a == Matiere::Acier && bois(b)) return {.30f, .40f};
    if (a == Matiere::Acier && b == Matiere::TerreCuite) return {.28f, .50f};
    if (a == Matiere::Verre || b == Matiere::Verre) return {.45f, .25f};
    if (a == Matiere::FerBlanc || b == Matiere::FerBlanc) return {.30f, .32f};
    return {.25f, .50f};
}
Vec3 inertieMin(Vec3Arg d) { return Vec3::sMax(d, Vec3::sReplicate(d.ReduceMax() * .02f)); }
bool bon(Vec3Arg v) { return std::isfinite(v.GetX() + v.GetY() + v.GetZ()); }
}  // namespace

CoquePrete construireCoque(const Coquille& c) {
    Array<Vec3> p; for (auto& x : c) p.push_back(J(x));
    ConvexHullShapeSettings s(p, .0004f); s.mHullTolerance = 1e-4f; auto r = s.Create(); return r.HasError() ? nullptr : CoquePrete(static_cast<ConvexHullShape*>(r.Get().GetPtr()));
}

struct Monde::Dedans final : Interieur, ContactListener {
    std::string dossier; Couches couches; Large large; Paire paire; TempAllocatorImplWithMallocFallback temp{4 << 20}; JobSystemSingleThreaded fil{cMaxPhysicsJobs};
    Main main{*this}; std::vector<std::unique_ptr<Metier>> metiers; std::set<uint64_t> sourds; std::map<uint32_t, Forme> patrons;
    std::vector<Pose> avantPas; std::vector<Piece> images; double cible = 0; float reste = 0; Commande derniere; bool premiere = true, enPas = false;
    std::vector<V3> vitesse; std::vector<float> bilan;    // par corps : vitesse d'avant le pas, force de contact du pas
    std::vector<V3> pousse;                               // par corps : N·s donnés par les contacts pendant le pas
    struct Lien { double touche = -1, choc = -1; float n = 0, effort = 0; V3 p, nor; Matiere a, b; uint32_t ca, cb; float glisse = 0; bool ici = false; float j = 0, temps = 0, chemin = 0; };
    std::map<uint64_t, Lien> liens;                       // ordonnée : toujours le même parcours
    struct Choc { Contact c; Reponse r; double t; int attend; float j = 0; float energie0 = 0; };
    std::vector<Choc> chocs; std::vector<std::pair<Contact, float>> freins; struct Saut { uint32_t k; Vec3 n; float vide; V3 p; }; std::vector<Saut> sauts; std::vector<char> appuye;  // par corps : posé sur ce qui ne bouge pas

    static uint64_t cle(uint32_t a, uint32_t b) { return a < b ? uint64_t(a) << 32 | b : uint64_t(b) << 32 | a; }

    // `avant` : l'établi d'avant la remise ; ses fiches et ses maillages déjà lus resservent
    explicit Dedans(std::string d, Dedans* avant = nullptr) : dossier(std::move(d)) {
        monde.Init(2048, 0, 8192, 4096, couches, large, paire); monde.SetGravity(Vec3(0, -PESANTEUR, 0)); monde.SetContactListener(this);
        PhysicsSettings s = monde.GetPhysicsSettings();
        // why: les valeurs de Jolt visent des caisses d'un mètre au soixantième de seconde ; ici une tête de clou fait 7 mm et le pas une demi-milliseconde
        s.mPenetrationSlop = .00008f; s.mManifoldTolerance = 2e-4f; s.mBaumgarte = .08f; s.mMaxPenetrationDistance = .0002f;
        s.mContactPointPreserveLambdaMaxDistSq = Square(.002f); s.mBodyPairCacheMaxDeltaPositionSq = Square(2e-5f); s.mBodyPairCacheCosMaxDeltaRotationDiv2 = .9999999f;
        s.mMinVelocityForRestitution = .06f; s.mPointVelocitySleepThreshold = .012f; s.mTimeBeforeSleep = .4f; s.mNumVelocitySteps = 12; s.mNumPositionSteps = 2;
        monde.SetPhysicsSettings(s);
        for (auto& x : lireScene(dossier)) {
            if (!modele(x.objet)) { const Modele* lu = avant ? avant->modele(x.objet) : nullptr; Modele m = lu ? *lu : lireModele(dossier, x.objet); m.premiere = uint32_t(formesLivrees.size()); for (uint32_t i = 0; i < m.formes.size(); ++i) formesLivrees.push_back({uint32_t(modeles.size()), i}); modeles.push_back(std::move(m)); }
            const Modele& m = *modele(x.objet);
            const uint32_t k = neuf(m.id); Corps& c = corps[k]; c.fixe = x.fixe; c.depart = x.pose; c.enfonce = x.enfonce;
            std::vector<float> kilos; float lourd = -1;
            for (auto& [nom, cs] : m.coques) {
                float masse = 0; std::string mat; for (auto& f : m.formes) if (f.corps == nom) { masse += f.masse; if (mat.empty()) mat = f.matiere; }
                const Matiere q = matiereDe(mat, m.id); if (masse > lourd) { lourd = masse; c.matiere = q; }
                for (auto& h : cs) { c.coques.push_back(h); c.matieres.push_back(q); kilos.push_back(cs.empty() ? 0 : masse); }
                // La masse d'une partie se répartit entre ses coques selon leur volume
                float v = 0; const size_t de = c.coques.size() - cs.size(); std::vector<float> vol; for (size_t i = de; i < c.coques.size(); ++i) { auto e = construireCoque(c.coques[i]); vol.push_back(e ? e->GetVolume() : 0); v += vol.back(); }
                for (size_t i = 0; i < vol.size(); ++i) kilos[de + i] = v > 0 ? masse * vol[i] / v : 0;
            }
            for (auto& f : m.formes) c.masse += f.masse;
            for (uint32_t i = 0; i < m.formes.size(); ++i) { c.pieces.push_back({uint32_t(pieces.size()), Pose{}}); pieces.push_back({uint32_t(pieces.size()), m.premiere + i, x.pose, true}); }
            batir(k, x.pose, {}, {}, &kilos);
        }
        if (avant && std::equal(modeles.begin(), modeles.end(), avant->modeles.begin(), avant->modeles.end(), [](const Modele& a, const Modele& b) { return a.id == b.id && a.premiere == b.premiere; })) patrons = std::move(avant->patrons);
        monde.OptimizeBroadPhase(); main.preparer();
#ifdef ETABLI_BOIS
        metiers.push_back(nouveauBois());
#endif
#ifdef ETABLI_CASSE
        metiers.push_back(nouvelleCasse());
#endif
        for (auto& m : metiers) m->poser(*this);
        relever(); avantPas = maintenant; peindre();
    }
    ~Dedans() override { metiers.clear(); }

    // MARK: corps
    uint32_t neuf(const std::string& objet) { corps.emplace_back(); corps.back().id = uint32_t(corps.size() - 1); corps.back().objet = objet; return corps.back().id; }
    static ShapeRefC composer(const std::vector<Coquille>& l, const std::vector<float>* kilos, float masse, MassProperties& mp, const std::vector<CoquePrete>& pretes = {}) {
        StaticCompoundShapeSettings s; float v = 0; int n = 0; const bool faites = pretes.size() == l.size(); std::vector<CoquePrete> h; for (size_t i = 0; i < l.size(); ++i) { h.push_back(faites ? pretes[i] : construireCoque(l[i])); if (h.back()) v += h.back()->GetVolume(); }
        for (size_t i = 0; i < h.size(); ++i) if (h[i]) { const float vol = std::max(h[i]->GetVolume(), 1e-12f); h[i]->SetDensity(std::max(1.f, kilos && (*kilos)[i] > 0 ? (*kilos)[i] / vol : masse / std::max(v, 1e-12f))); h[i]->SetUserData(i); s.AddShape(Vec3::sZero(), Quat::sIdentity(), h[i]); ++n; }
        if (!n) return nullptr;
        ShapeRefC f = s.Create().Get(); mp = f->GetMassProperties(); return f;
    }
    void peser(Body& b, MassProperties mp, float masse) {
        // why: sous un millionième de kg·m², Jolt remplace l'inertie par celle d'une boule d'un mètre ; un clou n'aurait plus tourné
        const float e = masse / std::max(mp.mMass, 1e-12f), k = 1 / std::max(mp.mInertia.GetDiagonal3().ReduceMax(), 1e-20f); for (uint i = 0; i < 3; ++i) mp.mInertia.SetColumn3(i, mp.mInertia.GetColumn3(i) * k);
        Mat44 axes; Vec3 diag; auto* m = b.GetMotionProperties(); m->SetInverseMass(1 / masse);
        if (mp.DecomposePrincipalMomentsOfInertia(axes, diag)) m->SetInverseInertia(Vec3::sReplicate(k / e) / inertieMin(diag), axes.GetQuaternion());
    }
    void batir(uint32_t k, Pose p, V3 v, V3 w, const std::vector<float>* kilos = nullptr, const std::vector<CoquePrete>& pretes = {}) {
        Corps& c = corps[k]; MassProperties mp; ShapeRefC f = composer(c.coques, kilos, c.masse, mp, pretes); if (!f) return;
        c.masse = std::max(c.masse, 1e-5f);
        BodyCreationSettings s(f, RVec3(J(p.p)), J(p.q).Normalized(), c.fixe ? EMotionType::Static : EMotionType::Dynamic, c.fixe ? FIXE : MOBILE);
        s.mLinearDamping = s.mAngularDamping = 0; s.mMaxAngularVelocity = 400; s.mUserData = k + 1; s.mAllowDynamicOrKinematic = true;
        Body* b = monde.GetBodyInterfaceNoLock().CreateBody(s); if (!b) return;
        if (!c.fixe) peser(*b, mp, c.masse);
        c.jolt = b->GetID(); c.vivant = true; monde.GetBodyInterfaceNoLock().AddBody(c.jolt, c.fixe ? EActivation::DontActivate : EActivation::Activate);
        if (!c.fixe) monde.GetBodyInterfaceNoLock().SetLinearAndAngularVelocity(c.jolt, J(v), J(w));
        if (avantPas.size() < corps.size()) avantPas.resize(corps.size()); avantPas[k] = p;
    }
    uint32_t naitre(const Naissance& n) override {
        const uint32_t k = neuf(n.objet); Corps& c = corps[k]; c.matiere = n.matiere; c.masse = n.masse; c.fixe = n.fixe; c.ne = true; c.coques = n.coques; c.matieres.assign(n.coques.size(), n.matiere); c.depart = n.pose;
        for (auto& [f, p] : n.formes) { c.pieces.push_back({uint32_t(pieces.size()), p}); pieces.push_back({uint32_t(pieces.size()), f, n.pose, true}); }
        batir(k, n.pose, n.vitesse, n.rotation, nullptr, n.pretes); return k;
    }
    void retirer(uint32_t k) override {
        if (!jolt(k)) return;
        main.perdre(k); auto& bi = monde.GetBodyInterfaceNoLock(); Corps& c = corps[k];
        AABox b = jolt(k)->GetWorldSpaceBounds(); b.ExpandBy(Vec3::sReplicate(.02f)); bi.RemoveBody(c.jolt); bi.DestroyBody(c.jolt); c.vivant = false; bi.ActivateBodiesInAABox(b, {}, {});
        for (auto& [i, _] : c.pieces) pieces[i].visible = false;
        for (auto it = liens.begin(); it != liens.end();) it = uint32_t(it->first >> 32) == k || uint32_t(it->first) == k ? liens.erase(it) : std::next(it);
        for (auto it = sourds.begin(); it != sourds.end();) it = uint32_t(*it >> 32) == k || uint32_t(*it) == k ? sourds.erase(it) : std::next(it);
    }
    void recoquer(uint32_t k, std::vector<Coquille> l, float masse, std::vector<CoquePrete> pretes) override {
        if (!jolt(k)) return;
        MassProperties mp; ShapeRefC f = composer(l, nullptr, masse, mp, pretes); if (!f) return;
        Corps& c = corps[k]; c.coques = std::move(l); c.matieres.assign(c.coques.size(), c.matiere); c.masse = masse;
        monde.GetBodyInterfaceNoLock().SetShape(c.jolt, f, false, EActivation::Activate); if (!c.fixe) peser(*jolt(k), mp, masse); main.refaire(k);
    }
    void rhabiller(uint32_t k, uint32_t forme) override {
        Corps& c = corps[k]; for (size_t i = 1; i < c.pieces.size(); ++i) pieces[c.pieces[i].first].visible = false;
        if (c.pieces.empty()) { c.pieces.push_back({uint32_t(pieces.size()), {}}); pieces.push_back({uint32_t(pieces.size()), forme, {}, c.vivant}); }
        c.pieces.resize(1); c.pieces[0].second = {}; pieces[c.pieces[0].first].forme = forme;
    }
    Forme& forger() override { const uint32_t id = NEE + uint32_t(formes.size()); Forme& f = formes[id]; f.id = id; f.version = 1; return f; }
    const Forme* patron(uint32_t f) override {
        if (f >= NEE) { auto it = formes.find(f); return it == formes.end() ? nullptr : &it->second; }
        if (f >= formesLivrees.size()) return nullptr;
        if (auto it = patrons.find(f); it != patrons.end()) return &it->second;
        Forme q; q.id = f; if (!lireMaillage(dossier, modeles[formesLivrees[f].first], formesLivrees[f].second, q)) return nullptr;
        return &(patrons[f] = std::move(q));
    }
    void ignorer(uint32_t a, uint32_t b, bool oui) override {
        if (oui) sourds.insert(cle(a, b)); else sourds.erase(cle(a, b));
        for (uint32_t k : {a, b}) if (jolt(k)) { monde.GetBodyInterfaceNoLock().InvalidateContactCache(corps[k].jolt); if (!corps[k].fixe) monde.GetBodyInterfaceNoLock().ActivateBody(corps[k].jolt); }
    }
    void lacherDoigts() override { main.ouvrirDoigts(); }
    Pose pose(uint32_t k) const override { auto& bi = monde.GetBodyInterfaceNoLock(); return k < corps.size() && corps[k].vivant ? Pose{E(Vec3(bi.GetPosition(corps[k].jolt))), E(bi.GetRotation(corps[k].jolt))} : k < corps.size() ? corps[k].depart : Pose{}; }
    void pousser(uint32_t k, V3 p, V3 j) override { if (jolt(k) && !corps[k].fixe) monde.GetBodyInterfaceNoLock().AddImpulse(corps[k].jolt, J(j), RVec3(J(p))); }

    // MARK: contacts
    ValidateResult OnContactValidate(const Body& a, const Body& b, RVec3Arg, const CollideShapeResult&) override {
        return !sourds.empty() && sourds.count(cle(uint32_t(a.GetUserData()) - 1, uint32_t(b.GetUserData()) - 1)) ? ValidateResult::RejectAllContactsForThisBodyPair : ValidateResult::AcceptAllContactsForThisBodyPair;
    }
    void OnContactAdded(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& s) override { contact(a, b, m, s); }
    void OnContactPersisted(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& s) override { contact(a, b, m, s); }
    uint32_t sous(const Body& b, SubShapeID i) const { SubShapeID r; return uint32_t(b.GetShape()->GetLeafShape(i, r)->GetUserData()); }
    static float legerete(const Body& b, Vec3Arg p, Vec3Arg n) {
        if (!b.IsDynamic()) return 0;
        const Vec3 l = (p - Vec3(b.GetCenterOfMassPosition())).Cross(n); return b.GetMotionProperties()->GetInverseMass() + l.Dot(b.GetInverseInertia() * l);
    }
    // why: face contre face presque d'équerre, Jolt projette un coin très loin : 26 mm de creux pour un éclat de 1 cm enfoncé de 0,4. Il le soulevait jusqu'à le mettre debout, sans fin.
    // Aucun point n'est plus creux que l'enfoncement mesuré entre les deux formes ; Jolt relit les points après nous.
    static void borner(const ContactManifold& lu) {
        auto& m = const_cast<ContactManifold&>(lu); auto &u = m.mRelativeContactPointsOn1, &w = m.mRelativeContactPointsOn2; const Vec3 n = m.mWorldSpaceNormal; float a0 = FLT_MAX, a1 = -FLT_MAX, b0 = FLT_MAX, b1 = -FLT_MAX;
        for (uint i = 0; i < u.size(); ++i) { const float a = u[i].Dot(n), b = w[i].Dot(n); a0 = std::min(a0, a); a1 = std::max(a1, a); b0 = std::min(b0, b); b1 = std::max(b1, b); }
        for (uint i = 0; i < u.size(); ++i) if (const float trop = (u[i] - w[i]).Dot(n) - m.mPenetrationDepth; trop > .0001f) { if (a1 - a0 > b1 - b0) u[i] -= n * trop; else w[i] += n * trop; }   // celui des deux qui est parti de sa surface
    }
    void contact(const Body& b1, const Body& b2, const ContactManifold& m, ContactSettings& s) {
        borner(m);
        const uint32_t k1 = uint32_t(b1.GetUserData()) - 1, k2 = uint32_t(b2.GetUserData()) - 1; if (k1 >= corps.size() || k2 >= corps.size()) return;
        const uint np = m.mRelativeContactPointsOn1.size(); Vec3 centre = Vec3::sZero(); for (uint i = 0; i < np; ++i) centre += Vec3(m.GetWorldSpaceContactPointOn1(i) + m.GetWorldSpaceContactPointOn2(i)) * .5f; centre /= float(std::max(np, 1u));
        const Vec3 v1 = b1.IsStatic() ? Vec3::sZero() : b1.GetPointVelocity(RVec3(centre)), v2 = b2.IsStatic() ? Vec3::sZero() : b2.GetPointVelocity(RVec3(centre));
        // `a` : l'outil tenu ; sinon le plus vif ; à égalité, le premier
        const bool un = k1 == outil ? true : k2 == outil ? false : b2.IsStatic() ? true : b1.IsStatic() ? false : v1.LengthSq() >= v2.LengthSq();
        const Body& A = un ? b1 : b2; const Body& B = un ? b2 : b1; Contact c; c.a = un ? k1 : k2; c.b = un ? k2 : k1; const Corps &ca = corps[c.a], &cb = corps[c.b];
        c.coqueA = sous(A, un ? m.mSubShapeID1 : m.mSubShapeID2); c.coqueB = sous(B, un ? m.mSubShapeID2 : m.mSubShapeID1);
        c.ma = c.coqueA < ca.matieres.size() ? ca.matieres[c.coqueA] : ca.matiere; c.mb = c.coqueB < cb.matieres.size() ? cb.matieres[c.coqueB] : cb.matiere;
        const Vec3 n = un ? -m.mWorldSpaceNormal : m.mWorldSpaceNormal, va = un ? v1 : v2, vb = un ? v2 : v1, dv = va - vb;
        const float app = -dv.Dot(n); const Vec3 g = dv + n * app; const float gl = g.Length();
        const Couple q = couple(c.ma, c.mb); s.mCombinedFriction = q.frottement;
        s.mCombinedRestitution = app > .06f ? std::clamp(q.rebond * std::pow(std::max(app, .2f), -.10f), 0.f, .85f) : 0;
        if (app * float(PAS) < -m.mPenetrationDepth) { s.mCombinedRestitution = 0; return; }  // proches, mais ils ne se rejoignent pas à ce pas

        const double t = temps(); Lien& l = liens[cle(c.a, c.b)]; const bool libre = t - l.touche > .006;
        c.tenu = c.a == outil; c.choc = app > .04f && (libre || app > .12f) && t - l.choc > .012; c.effort = l.effort; c.points = int(std::min(np, 8u));
        for (int i = 0; i < c.points; ++i) { c.p[i] = E(Vec3(un ? m.GetWorldSpaceContactPointOn2(uint(i)) : m.GetWorldSpaceContactPointOn1(uint(i)))); c.creux[i] = (Vec3(m.GetWorldSpaceContactPointOn1(uint(i)) - m.GetWorldSpaceContactPointOn2(uint(i)))).Dot(m.mWorldSpaceNormal); }
        Vec3 surB = Vec3::sZero(); for (int i = 0; i < c.points; ++i) surB += J(c.p[i]); surB /= float(std::max(c.points, 1));
        c.centre = E(surB); c.n = E(n); c.va = E(va); c.vb = E(vb); c.approche = std::max(app, 0.f); c.glisse = gl;
        // Un clou planté fait corps avec sa planche ; une planche posée sur l'établi, avec l'établi
        const float inv = legerete(A, surB, n) + (cb.plante > 0 || (c.b < appuye.size() && appuye[c.b] && n.GetY() > .7f) ? 0 : legerete(B, surB, n)); c.masse = inv > 0 ? 1 / inv : 0; c.energie = .5f * c.masse * c.approche * c.approche;
        const float vide = std::max(0.f, -m.mPenetrationDepth);  // ce qu'il reste à parcourir : la pose donnée est celle du contact
        c.poseA = {E(Vec3(A.GetPosition()) - n * vide), E(A.GetRotation())}; c.poseB = {E(Vec3(B.GetPosition())), E(B.GetRotation())};
        if (c.coqueA < ca.coques.size()) c.formeA = &ca.coques[c.coqueA]; if (c.coqueB < cb.coques.size()) c.formeB = &cb.coques[c.coqueB];
        if (const Modele* mo = ca.objet.empty() ? nullptr : modele(ca.objet); mo && mo->frappe) {
            const Vec3 loc = A.GetRotation().Conjugated() * (centre - Vec3(A.GetPosition())), nl = A.GetRotation().Conjugated() * -n, f = J(mo->frappeN);
            if ((loc - J(mo->frappeP)).Dot(f) > -.006f && nl.Dot(f) > .5f) c.zone = Zone::Face;
            else if (mo->griffe && (loc - J(mo->griffeP)).Dot(J(mo->griffeN)) > -.012f) c.zone = Zone::Griffe;
            else if (mo->manche && (loc - J(mo->mancheDe)).Dot((J(mo->mancheA) - J(mo->mancheDe)).Normalized()) > -.005f) c.zone = Zone::Manche;
        }
        Reponse r; for (auto& x : metiers) x->toucher(c, r);
        if (r.frottement >= 0) s.mCombinedFriction = r.frottement;
        if (r.rebond >= 0) s.mCombinedRestitution = std::min(r.rebond, 1.f);
        else if (r.absorbe >= 0 && c.energie > 0) s.mCombinedRestitution = std::sqrt(std::max(0.f, 1 - r.absorbe / c.energie));
        if (r.traverse) { s.mIsSensor = true; if (r.absorbe > 0) freins.push_back({c, r.absorbe}); }
        // Un contact appuyé en travers glisse moins qu'il ne rebondit : l'élan le long du frottement ne revient jamais
        l.touche = t; l.ici = true; l.glisse = gl; l.p = c.centre; l.nor = c.n; l.a = c.ma; l.b = c.mb; l.ca = c.a; l.cb = c.b;
        if (c.choc) { l.choc = t; if (!r.traverse && vide > .0002f && !ca.fixe) sauts.push_back({c.a, n, vide, c.centre}); chocs.push_back({c, r, t, cb.plante > 0 || c.b == doigts ? 6 : 1}); if (c.tenu && enFrappe) main.choc(c); }
    }

    // MARK: un pas
    std::vector<Pose> maintenant;
    void relever() { maintenant.resize(corps.size()); for (auto& c : corps) maintenant[c.id] = c.vivant ? pose(c.id) : c.depart; }
    void faire() {
        const double dt = PAS; avantPas = maintenant;
        for (auto& m : metiers) m->avant(dt);
        main.avant(dt);
        vitesse.assign(corps.size(), {}); pousse.assign(corps.size(), {}); for (auto& c : corps) if (c.vivant && !c.fixe) vitesse[c.id] = E(jolt(c.id)->GetLinearVelocity());
        for (auto& [_, l] : liens) l.ici = false;
        {   // why: Jolt fond en un seul contact tout ce qui est plus près que cette distance et n'en garde que quatre points ; à 8 mm, un bocal reposait sur ses parois et s'enfonçait de 2,5 mm. Elle couvre juste le chemin du pas.
            float vite = 0; for (auto& c : corps) if (c.vivant && !c.fixe) { const Body& b = *jolt(c.id); if (b.IsActive()) vite = std::max(vite, b.GetLinearVelocity().Length() + b.GetAngularVelocity().Length() * b.GetShape()->GetLocalBounds().GetExtent().Length()); }
            PhysicsSettings r = monde.GetPhysicsSettings(); r.mSpeculativeContactDistance = std::min(.03f, .0003f + 1.2f * vite * float(dt)); monde.SetPhysicsSettings(r); }
        enPas = true; monde.Update(float(dt), 1, &temp, &fil); enPas = false;
        for (auto& [c, e] : freins) if (jolt(c.a)) {  // ce qui a cédé a pris son énergie
            const float v = c.approche - std::sqrt(std::max(0.f, c.approche * c.approche - 2 * e / std::max(c.masse, 1e-9f))); const Vec3 j = J(c.n) * (c.masse * v);
            pousser(c.a, c.centre, E(j)); if (jolt(c.b)) pousser(c.b, c.centre, E(-j));
        }
        freins.clear();
        // why: Jolt renvoie l'outil dès le pas qui précède le contact, à 5 mm de l'acier pour un coup à 10 m/s ; la tête doit vraiment toucher
        for (auto& [k, n, vide, p] : sauts) if (Body* b = jolt(k)) { auto& bi = monde.GetBodyInterfaceNoLock(); const float l = vide + std::max(0.f, b->GetPointVelocity(RVec3(J(p))).Dot(n)) * float(dt); bi.SetPosition(b->GetID(), b->GetPosition() - RVec3(n * l), EActivation::Activate); }
        sauts.clear();
        for (auto& c : corps) if (c.vivant && !c.fixe && c.id < vitesse.size()) {
            const Vec3 dv = jolt(c.id)->GetLinearVelocity() - J(vitesse[c.id]); if (!jolt(c.id)->IsActive()) { pousse[c.id] = {0, c.masse * PESANTEUR * float(dt), 0}; continue; }
            pousse[c.id] = E(c.masse * (dv + HAUT_G * float(dt)) - main.elanDonne(c.id));
        }
        main.apres(dt);
        // Efforts des paires, frottements, puis ce qui roule s'arrête
        for (auto it = liens.begin(); it != liens.end();) {
            Lien& l = it->second; if (l.ici) {
                const Vec3 n = J(l.nor); float j = -1; for (uint32_t k : {l.ca, l.cb}) if (jolt(k) && !corps[k].fixe && k < pousse.size()) { const float x = std::fabs(J(pousse[k]).Dot(n)); if (j < 0 || x < j) j = x; }
                l.effort = std::max(j, 0.f) / float(dt); if (l.glisse > .015f && l.effort > .02f) { l.j += l.effort * float(dt); l.temps += float(dt); l.chemin += l.glisse * float(dt); }
            } else l.effort = 0;
            if (pas % 32 == 31 && l.temps > 0) {
                if (l.temps > .004f && l.chemin > 1e-5f) evenements.push_back({Genre::Frotte, temps(), l.p, l.nor, l.a, l.b, piece(l.ca), piece(l.cb), l.chemin / l.temps, couple(l.a, l.b).frottement * l.j / l.temps * l.chemin, l.j, l.temps, 0});
                l.j = l.temps = l.chemin = 0;
            }
            it = temps() - l.touche > .5 ? liens.erase(it) : std::next(it);
        }
        { std::vector<char> q(corps.size(), 0); auto porte = [&](uint32_t k) { return k < corps.size() && (corps[k].fixe || (k < appuye.size() && appuye[k])); };
          for (auto& [_, l] : liens) if (temps() - l.touche < .01) { if (l.nor.y > .7f && porte(l.cb)) q[l.ca] = 1; if (l.nor.y < -.7f && porte(l.ca)) q[l.cb] = 1; }
          for (auto& c : corps) if (c.vivant && !c.fixe && !jolt(c.id)->IsActive()) q[c.id] = 1;
          appuye = std::move(q); }
        for (auto& [_, l] : liens) if (l.ici && l.effort > 0) for (uint32_t k : {l.ca, l.cb}) if (Body* b = jolt(k); b && b->IsActive() && !corps[k].fixe && k != outil && k != doigts) {
            const float v = b->GetLinearVelocity().Length(), w = b->GetAngularVelocity().Length(), rayon = std::max(.0015f, .5f * b->GetShape()->GetLocalBounds().GetSize().ReduceMin());
            // Roulement : un cylindre perd 1 à 2 % de son poids en force ; un objet presque arrêté finit de s'arrêter
            const float a = .015f * PESANTEUR * float(dt) * std::min(1.f, l.effort / (corps[k].masse * PESANTEUR));
            if (w > 0) b->SetAngularVelocity(b->GetAngularVelocity() * std::max(0.f, 1 - a / rayon / w)); if (v > 0 && v < .6f) b->SetLinearVelocity(b->GetLinearVelocity() * std::max(0.f, 1 - a / v));
        }
        for (auto it = chocs.begin(); it != chocs.end();) {
            Choc& x = *it; const Vec3 n = J(x.c.n); if (x.c.a < pousse.size() && jolt(x.c.a) && !corps[x.c.a].fixe) x.j += J(pousse[x.c.a]).Dot(n);
            if (--x.attend > 0) { ++it; continue; }
            if (!x.r.muet) {
                auto vit = [&](uint32_t k) { return jolt(k) && !corps[k].fixe ? jolt(k)->GetPointVelocity(RVec3(J(x.c.centre))) : Vec3::sZero(); };
                const float apres = std::clamp((vit(x.c.a) - vit(x.c.b)).Dot(n), 0.f, x.c.approche);  // vitesse de séparation
                const float perdu = x.r.absorbe >= 0 ? std::min(x.r.absorbe, x.c.energie) : std::max(0.f, x.c.energie - .5f * x.c.masse * apres * apres), imp = x.r.traverse ? x.c.masse * (x.c.approche - std::sqrt(std::max(0.f, x.c.approche * x.c.approche - 2 * perdu / std::max(x.c.masse, 1e-9f)))) : std::max(x.c.masse * (x.c.approche + apres), x.c.b < corps.size() && corps[x.c.b].plante > 0 ? x.j : 0.f);
                // Durée : contact de Hertz, π·√(m/k) ; raideurs supposées à l'échelle : acier 1e8 N/m, bois 4e6, terre 2e7, verre 3e7, tôle 1e6
                auto k = [](Matiere m) { return m == Matiere::Acier ? 1e8f : m == Matiere::Verre ? 3e7f : m == Matiere::TerreCuite ? 2e7f : m == Matiere::FerBlanc ? 1e6f : 4e6f; };
                const float raide = 1 / (1 / k(x.c.ma) + 1 / k(x.c.mb)), duree = x.r.duree > 0 ? x.r.duree : 3.14159f * std::sqrt(std::max(x.c.masse, 1e-5f) / raide);
                evenements.push_back({Genre::Choc, x.t, x.c.centre, x.c.n, x.c.ma, x.c.mb, piece(x.c.a), piece(x.c.b), x.c.approche, perdu, imp, duree, x.r.profondeur});
            }
            it = chocs.erase(it);
        }
        for (auto& m : metiers) m->apres(dt);
        ++pas; tomber(); relever();
    }
    const Vec3 HAUT_G{0, PESANTEUR, 0};
    uint32_t piece(uint32_t k) const { return k < corps.size() && !corps[k].pieces.empty() ? corps[k].pieces[0].first : RIEN; }
    // Ce qui bouge d'un bloc avec `k` : les clous plantés dans la planche qui tombe, la planche du clou qui tombe
    std::vector<uint32_t> lies(uint32_t k) {
        std::vector<uint32_t> l{k}; const Constraints liaisons = monde.GetConstraints();
        for (size_t i = 0; i < l.size(); ++i) for (auto& x : liaisons) if (x->GetType() == EConstraintType::TwoBodyConstraint) {
            const auto* d = static_cast<const TwoBodyConstraint*>(x.GetPtr()); const Body *a = d->GetBody1(), *b = d->GetBody2(), *moi = jolt(l[i]); if (a != moi && b != moi) continue;
            const Body* o = a == moi ? b : a; const uint32_t n = uint32_t(o->GetUserData()) - 1; if (o->IsDynamic() && n < corps.size() && jolt(n) == o && std::find(l.begin(), l.end(), n) == l.end()) l.push_back(n);
        }
        return l;
    }
    bool gene(const std::vector<uint32_t>& l, Mat44Arg de) {  // à cet endroit, quelque chose y est déjà
        struct Autres final : BodyFilter { std::vector<BodyID> sauf; bool ShouldCollide(const BodyID& i) const override { return std::find(sauf.begin(), sauf.end(), i) == sauf.end(); } bool ShouldCollideLocked(const Body& b) const override { return b.GetObjectLayer() != 2; } } f;
        for (uint32_t k : l) f.sauf.push_back(corps[k].jolt);
        for (uint32_t k : l) { const Body& b = *jolt(k); AnyHitCollisionCollector<CollideShapeCollector> h; monde.GetNarrowPhaseQueryNoLock().CollideShape(b.GetShape(), Vec3::sOne(), RMat44(de) * b.GetCenterOfMassTransform(), {}, RVec3::sZero(), h, {}, {}, f); if (h.HadHit()) return true; }
        return false;
    }
    // Tombé de l'établi : l'objet revient à sa place avec ce qui y est planté, juste au-dessus de ce qui s'y trouve. Rendu dans un autre objet, il resterait coincé et s'agiterait sans fin.
    void tomber() {
        for (size_t k = 0; k < corps.size(); ++k) if (Corps& c = corps[k]; c.vivant && !c.fixe) { const Vec3 p = Vec3(jolt(c.id)->GetPosition()); const bool sain = bon(p);
            if (sain && p.GetY() > -1.3f) continue;
            auto l = lies(c.id); uint32_t r = c.id; for (uint32_t i : l) if (corps[i].masse > corps[r].masse) r = i;
            if (!sain || !bon(Vec3(jolt(r)->GetPosition()))) { l = {c.id}; r = c.id; }
            for (uint32_t i : l) if (i == outil || i == doigts) main.perdre(i);
            if (corps[r].ne || corps[r].pieces.empty()) { retirer(r); continue; }
            const Body& b = *jolt(r); const Mat44 ou = Mat44::sRotationTranslation(J(corps[r].depart.q), J(corps[r].depart.p)); auto& bi = monde.GetBodyInterfaceNoLock();
            if (!sain) bi.SetPositionAndRotation(corps[r].jolt, RVec3(ou.GetTranslation()), J(corps[r].depart.q), EActivation::Activate);
            const Mat44 va = ou * Mat44(b.GetWorldTransform()).InversedRotationTranslation(); float h = .03f; while (h < 1 && gene(l, Mat44::sTranslation(HAUT_G.Normalized() * h) * va)) h += .01f;
            for (uint32_t i : l) { const Mat44 m = Mat44::sTranslation(HAUT_G.Normalized() * h) * va * Mat44(jolt(i)->GetWorldTransform()); bi.SetPositionAndRotation(corps[i].jolt, RVec3(m.GetTranslation()), m.GetQuaternion().Normalized(), EActivation::Activate); bi.SetLinearAndAngularVelocity(corps[i].jolt, Vec3::sZero(), Vec3::sZero()); if (i < avantPas.size()) avantPas[i] = pose(i); }
        }
    }
    void peindre() {
        auto placer = [](Pose a, Pose l) { return Pose{E(J(a.p) + J(a.q) * J(l.p)), E((J(a.q) * J(l.q)).Normalized())}; };
        for (auto& c : corps) for (auto& [i, l] : c.pieces) if (i < pieces.size()) pieces[i].pose = placer(maintenant[c.id], l);
        images = pieces;
        for (auto& c : corps) if (c.vivant && !c.fixe) {
            const Pose a = c.id < avantPas.size() ? avantPas[c.id] : maintenant[c.id], b = maintenant[c.id]; Quat qa = J(a.q), qb = J(b.q); if (qa.LengthSq() < .5f) qa = qb; if (qa.Dot(qb) < 0) qb = -qb;
            const Pose m{E(J(a.p) + (J(b.p) - J(a.p)) * reste), E((qa * (1 - reste) + qb * reste).Normalized())}; for (auto& [i, l] : c.pieces) images[i].pose = placer(m, l);
        }
    }
    void avancer(double dt, const Commande& c) {
        evenements.clear(); if (!(dt > 0)) return;
        if (premiere) { derniere = c; premiere = false; }
        cible += std::min(dt, .1); const int n = int(std::floor(cible / PAS + 1e-6)) - int(pas);
        Commande k = c; if (n > 0 && garde.retourner) k.retourner = true; if (n > 0 && garde.lacher) k.lacher = true; if (n > 0 && garde.reposer) k.reposer = true; if (n > 0 && garde.annuler) k.annuler = true;
        if (n > 0) { k.dx += garde.dx; k.dy += garde.dy; k.approche += garde.approche; garde = {}; } else { garde.retourner |= c.retourner; garde.lacher |= c.lacher; garde.reposer |= c.reposer; garde.annuler |= c.annuler; garde.dx += c.dx; garde.dy += c.dy; garde.approche += c.approche; }
        for (int i = 0; i < n; ++i) { main.ordre(derniere, k, i, n); faire(); }
        if (n > 0) derniere = c;
        reste = float(std::clamp(cible / PAS - double(pas), 0., 1.)); peindre();
    }
    Commande garde;  // image plus courte qu'un pas : ce qu'elle demandait attend le suivant
};

Monde::Monde(const std::string& dossier) { sm::preparerJolt(); d = std::make_unique<Dedans>(dossier); }
Monde::~Monde() = default;
void Monde::avancer(double dt, const Commande& c) { d->avancer(dt, c); }
void Monde::remettre() { const auto avant = std::move(d); d = std::make_unique<Dedans>(avant->dossier, avant.get()); }
double Monde::temps() const { return d->temps(); }
float Monde::interpolation() const { return d->reste; }
const std::vector<Piece>& Monde::pieces() const { return d->images; }
const Forme* Monde::forme(uint32_t id) const { auto it = d->formes.find(id); return it == d->formes.end() ? nullptr : &it->second; }
const std::vector<Relief>& Monde::reliefs() const { return d->reliefs; }
const std::vector<Evenement>& Monde::evenements() const { return d->evenements; }
Survol Monde::survol() const { return d->main.survol(); }
Tenue Monde::tenue() const { return d->main.tenue(); }
}  // namespace etabli
