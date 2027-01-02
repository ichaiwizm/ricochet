// Deux corps toujours libres. À bout de force le manche glisse, puis sort des doigts.
#include "Mecanique.hpp"
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>

namespace sm {
using namespace JPH;
namespace {
Vec3 vec(V3 a) { return Vec3(a[0], a[1], a[2]); }

// Distance aux plans d'appui du morceau, dans le repère du patron.
float ecartAuMorceau(const Monde& m, int g, Vec3 p) {
    float loin = 0;
    for (Vec3 n : {Vec3::sAxisX(), Vec3::sAxisY(), Vec3::sAxisZ(),
                   (p-vec(m.grains[g].centre)).NormalizedOr(Vec3::sAxisY())}) {
        float a,b;
        m.etendue(g,n,a,b);
        loin = std::max({loin, a-p.Dot(n), p.Dot(n)-b});
    }
    return loin;
}
constexpr float TIRE = .3f;     // part de la course où la main en retard sur sa place tire sur la jante
constexpr float FILE = .026f;  // part de la course où le cercle se met à filer : .9 mm, une trentaine de newtons par main
}  // namespace

// Le dernier venu : un objet que des personnages attendaient, chacun à sa place, ou un personnage qui rejoint un objet déjà là.
void Mecanique::saisir(int ex) {
    for (int q = 0; q < ex; ++q) if (tenu(q) < 0) prendre(q, ex);
    for (int o = ex; o-- > 0;) if (prendre(ex, o)) return;
}

int Mecanique::morceauTenu(int quoi, const Poignee& p, float echelle) const {
    const auto& o = m_.exemplaires[quoi];
    int b = -1; float meilleur = .025f*echelle;
    for (size_t i = 0; i < o.actif->morceaux.size(); ++i) {
        if (p.morceau >= 0 && size_t(p.morceau) != i) continue;
        if (!p.piece.empty() && o.actif->pieces[o.actif->morceaux[i].piece].id != p.piece) continue;
        const int k = o.premierGrain+int(i);
        if (const float d = ecartAuMorceau(m_, k, vec(p.p)*o.echelle); d < meilleur) { meilleur = d; b = k; }
    }
    return b;
}

bool Mecanique::prendre(int qui, int quoi) {
    const auto &h = m_.exemplaires[qui], &o = m_.exemplaires[quoi];
    if (!h.posture || h.posture->appui.empty() || h.posture->appui != o.actif->id) return false;
    const size_t avant = prises_.size();
    for (auto& p : h.posture->prises) {
        if (p.force <= 0 || size_t(p.main) >= h.actif->morceaux.size()) continue;
        int a = h.premierGrain+p.main, b = -1;
        Body* main = corps(a);
        if (!main || !m_.grains[a].segment()) continue;
        Vec3 manche = vec(p.p)*o.echelle;
        b = morceauTenu(quoi, p, h.echelle);
        if (b < 0 || !corps(b)) continue;
        Body& objet = *corps(b);
        Vec3 paume = main->GetRotation().InverseRotate(Vec3(objet.GetWorldTransform()*manche-main->GetPosition()));
        if (ecartAuMorceau(m_,a,paume) > .018f*h.echelle) continue;
        Quat q = objet.GetRotation().Conjugated()*main->GetRotation();
        prises_.push_back({a, b, paume, manche, q, p.force*h.echelle*h.echelle, .035f*h.echelle, q.Conjugated()*vec(p.axe).NormalizedOr(Vec3::sZero()),
                           vec(p.centre)*o.echelle, p.centre == V3{} ? Vec3::sZero() : (vec(p.p)-vec(p.centre)).Cross(vec(p.axe)).NormalizedOr(Vec3::sZero()), {}, 0});
    }
    if (prises_.size() == avant) return false;
    // Le volant d'une machine : son axe est celui du palier, quoi qu'en dise la posture.
    bool conducteur = false; int porte = prises_.back().objet;  // ce qui l'emmène : pas le volant, qui tourne, mais ce qui le porte
    if (auto* m = de(quoi); m && m->palier >= 0) for (size_t i = avant; i < prises_.size(); ++i) if (auto& p = prises_[i]; m_.corpsDe[p.objet] == m_.corpsDe[liaisons_[m->palier].b]) {
        const Vec3 u = vec(liaisons_[m->palier].l.axe).Normalized(), lieu = vec(liaisons_[m->palier].l.lieu);
        p.tour = u; p.centre = lieu+u*u.Dot(p.manche-lieu); p.jante = conducteur = true; porte = liaisons_[m->palier].a; p.manche0 = p.manche; p.orientation0 = p.orientation;
    }
    serrer();
    porter(qui);
    if (conducteur) conduit(qui);
    // Trop lourd pour ses bras, c'est l'objet qui le porte, et qui l'emmène.
    if (charge(qui).masse <= 0) for (auto& r : muscles_) if (const Body* a = r.ex == qui ? corps(r.racine) : nullptr) {
        r.monture = porte; r.assis = corps(r.monture)->GetRotation().Conjugated()*a->GetRotation();
        for (size_t i = avant; i < prises_.size(); ++i) prises_[i].barre = !prises_[i].jante && prises_[i].axe.LengthSq() > .5f;
        r.loin = Vec3(a->GetCenterOfMassPosition()-corps(porte)->GetCenterOfMassPosition()).Length()+.4f*h.echelle;
    }
    return true;
}

// Pendu à une boucle de cuir : le même lien qu'une main, que rien ne fatigue. Coincé sous le corps, il plie et revient ;
// tiré de dix centimètres malgré ses coutures, il s'arrache.
// why: à 43 N.m, l'homme couché dessus le tordait de 28° et il restait de travers ; ses passants le tiennent sur vingt centimètres de ceinture (87 N.m).
void Mecanique::pendre(int porteur, int objet, Vec3 lieu) {
    const Body *a = corps(porteur), *b = corps(objet);
    if (!a || !b) return;
    const float e = m_.exemplaires[m_.grains[porteur].exemplaire].echelle;
    const Vec3 la = a->GetRotation().InverseRotate(Vec3(b->GetWorldTransform()*lieu-a->GetPosition()));
    prises_.push_back({.main = porteur, .objet = objet, .paume = la, .manche = lieu, .orientation = b->GetRotation().Conjugated()*a->GetRotation(), .force = 1500*e*e, .course = .1f*e,
                       .axe = Vec3::sZero(), .centre = Vec3::sZero(), .tour = Vec3::sZero(), .large = .1f*e});
    serrer();
}

bool Mecanique::portee(const std::vector<int>& corps) const {
    return std::any_of(prises_.begin(), prises_.end(), [&](auto& p) { return p.c && m_.grains[p.main].segment() && std::find(corps.begin(), corps.end(), m_.corpsDe[p.objet]) != corps.end(); });
}
int Mecanique::tenu(int ex) const {
    for (auto& p : prises_) if (m_.grains[p.main].exemplaire == ex && m_.grains[p.main].segment()) return m_.grains[p.objet].exemplaire;
    return -1;
}

// L'effort du manche passe déjà par la contrainte de prise. Ne pas rajouter celui des volumes convexes,
// qui comblent le creux de la main et chassent le pontet ou l'autre main : tenu, le corps saisi ne tourne
// que de quelques degrés dans les doigts. Ce qui est articulé dessus reste en contact.
bool Mecanique::sousLesDoigts(const Body& a, const Body& b) const {
    const Body *deA = nullptr, *deB = nullptr;
    int quiA = -1, quiB = -2;
    // why: les doigts dessinés ne s'ouvrent pas ; leurs enveloppes gardaient l'arme d'un homme touché aux deux bras.
    for (auto& o : ouvertes_) { const Body *main = corps(o.main), *objet = corps(o.objet); if ((main == &a && objet == &b) || (main == &b && objet == &a)) return true; }
    for (auto& p : prises_) if (p.c) {
        const Body *main = p.c->GetBody1(), *objet = p.c->GetBody2();
        if ((main == &a && objet == &b) || (main == &b && objet == &a)) return true;
        if (main == &a) { deA = objet; quiA = m_.grains[p.main].exemplaire; }
        if (main == &b) { deB = objet; quiB = m_.grains[p.main].exemplaire; }
    }
    return deA && deA == deB && quiA == quiB;      // les deux mains d'un même corps sur le même manche s'enveloppent
}

// why: une coque ne plie pas ; le foulard, la veste et la bretelle repoussaient le tube porté à l'épaule. L'étoffe et le cuir s'écrasent entre ce qu'on tient et le corps, qui, lui, porte.
constexpr float MOU = .03f;  // m, ce dont l'étoffe et la chair s'écrasent
constexpr float FROTTE = .07f;  // m : le bras de levier de ce qui frotte sur une crosse serrée sous le bras
static float cede(const Matiere& m) { return m.rigidite < 3e8f && m.densite < 1000 ? MOU : 0; }

// Deux corps qui se traversent, quoi qu'ils fassent : rien à calculer entre eux.
bool Mecanique::traversent(const Body& a, const Body& b) const {
    if (sousLesDoigts(a, b) || (!gestes_.empty() && enRecharge(a, b))) return true;
    const uint64 x = a.GetUserData();
    if (x != b.GetUserData() || a.IsStatic() || b.IsStatic()) return false;
    // why: une coque ne plie pas ; assis, la clé pendue à la cuisse entrait de trois centimètres dans la veste, puis la route l'y serrait à 45 N et arrachait son bouton. Entre ce qui pend à quelqu'un et lui, c'est la chair et l'étoffe qui cèdent.
    if (!pendus_.empty() && std::binary_search(pendus_.begin(), pendus_.end(), a.GetID()) != std::binary_search(pendus_.begin(), pendus_.end(), b.GetID())) return true;
    // Pendant que ses bras vont prendre une arme, sa manche glisse sur sa veste ; ce qui se croise encore à la fin y est relevé comme à une prise.
    return !gestes_.empty() && (brasEnGeste(int(x), a.GetID()) || brasEnGeste(int(x), b.GetID()));
}

// why: une enveloppe convexe bouche le creux de l'épaule ou l'assise d'un siège ; la crosse posée là paraissait enfoncée et le choc chassait l'arme en avant.
// De même deux membres du corps, la joue contre une main. Ce qui se croisait à la prise reste permis, et se referme dès que les deux s'écartent.
float Mecanique::calage(const Body& a, SubShapeID sa, const Body& b, SubShapeID sb, float d) const {
    const uint64 x = a.GetUserData(), y = b.GetUserData();
    const auto pendu = [&](const Body& c) { return std::binary_search(pendus_.begin(), pendus_.end(), c.GetID()); };
    if (prises_.empty()) { std::shared_lock l(verrouCalages_); if (calages_.empty()) return 0; }  // un autre cœur peut y écrire au même moment
    // why: le volant qui tourne passe ses branches sous les doigts d'un conducteur, qui les lève ; ici la main refermée les arrêtait net, et la direction avec. Sa poitrine, elle, y bute toujours.
    for (auto& p : prises_) if (p.c && p.jante) for (auto [w, bras] : {std::pair{&a, &b}, {&b, &a}}) if (corps(p.objet) == w && bras->GetUserData() == uint64(m_.grains[p.main].exemplaire) && brasEnGeste(m_.grains[p.main].exemplaire, bras->GetID())) return 1e3f;
    // why: l'étoffe de la besace s'écrasait de trois centimètres dès qu'il tenait une arme, elle en a deux millimètres : les pommes passaient au travers. Ce qui n'est attaché à lui par rien pèse sur ses habits comme sur n'importe quoi.
    if (x == y && a.GetCollisionGroup().GetGroupID() != b.GetCollisionGroup().GetGroupID()) return 0;
    float habit = 0; bool tenue = false;
    for (auto& p : prises_) if (p.c) {
        const uint64 qui = uint64(m_.grains[p.main].exemplaire), quoi = uint64(m_.grains[p.objet].exemplaire);
        if (!(x == qui && (y == qui || y == quoi)) && !(x == quoi && y == qui)) continue;
        // why: au volant, le tournevis pendu à la ceinture se coinçait contre la jeep et le premier coup de gaz l'arrachait à 600 N. L'étui plie contre le siège qu'on occupe et l'arme qu'on tient.
        if (x != y && pendu(x == qui ? a : b)) return 1e3f;
        tenue |= m_.grains[p.main].segment() || corps(p.objet) == &a || corps(p.objet) == &b;  // l'étui pendu à la ceinture y reste quand la main lâche l'arme
        auto matiere = [](const Body& c, SubShapeID s) { return reinterpret_cast<const Matiere*>(c.GetShape()->GetSubShapeUserData(s)); };
        if (x == qui) habit = std::max(habit, cede(*matiere(a, sa)));
        if (y == qui) habit = std::max(habit, cede(*matiere(b, sb)));
    }
    std::array<uint32_t, 4> cle{a.GetID().GetIndexAndSequenceNumber(), sa.GetValue(), b.GetID().GetIndexAndSequenceNumber(), sb.GetValue()};
    if (cle[0] > cle[2]) { std::swap(cle[0], cle[2]); std::swap(cle[1], cle[3]); }
    // À l'instant où il la lâche, ce qui croise l'arme la laisse sortir : tenue, elle s'est enfoncée dans les plis et le creux des bras, et ils la retenaient de tous côtés. Ses bras, serrés contre sa veste, retombent de même.
    if (!tenue && d >= .0005f) for (auto& o : ouvertes_) if (o.age <= 3) {
        const uint64 qui = uint64(m_.grains[o.main].exemplaire), quoi = uint64(m_.grains[o.objet].exemplaire);
        if (!(x == qui && (y == qui || y == quoi)) && !(x == quoi && y == qui)) continue;
        std::unique_lock l(verrouCalages_); calages_[cle] = -d;
        return x == y ? d+MOU : 1e3f;
    }
    {
        std::shared_lock l(verrouCalages_);
        // Une arme qu'il vient de prendre bouge encore un peu dans ses bras : on garde alors le plus grand croisement, ensuite le plus petit.
        const bool pose = std::any_of(prises_.begin(), prises_.end(), [&](auto& p) { const uint64 qui = uint64(m_.grains[p.main].exemplaire); return p.age < 0 && (x == qui || y == qui); });
        if (auto k = calages_.find(cle); k != calages_.end() && k->second < 0) {
            // Sortie, elle ne rentre plus.
            if (d >= .0005f) return x == y ? MOU-k->second : 1e3f;
            k->second = 0; return 0;
        } else if (k != calages_.end()) return std::max(habit, k->second = pose ? std::max(k->second, d) : std::min(k->second, std::max(0.f, d)));
    }
    for (auto& p : prises_) if (p.c && p.age <= 1) {
        const uint64 qui = uint64(m_.grains[p.main].exemplaire), quoi = uint64(m_.grains[p.objet].exemplaire);
        if (!(x == qui && (y == qui || y == quoi)) && !(x == quoi && y == qui)) continue;
        std::unique_lock l(verrouCalages_);
        return std::max(habit, calages_[cle] = std::max(0.f, d));
    }
    return habit;
}

void Mecanique::ouvrirLesMains(BodyID id) {
    for (auto& p : prises_) if (p.c && (id.IsInvalid() || p.c->GetBody1()->GetID() == id || p.c->GetBody2()->GetID() == id)) {
        m_.monde.RemoveConstraint(p.c);
        p.c = nullptr;
    }
    if (id.IsInvalid()) { prises_.clear(); ouvertes_.clear(); calages_.clear(); }
}

void Mecanique::ouvrir(Saisie& p) {
    m_.monde.RemoveConstraint(p.c);
    p.c = nullptr;
    ouvertes_.push_back({p.main, p.objet, p.paume, p.manche});
    // why: Jolt ne réveille personne quand un lien s'en va ; lâchée par quelqu'un d'immobile, l'arme endormie restait en l'air.
    for (int g : {p.main, p.objet}) if (auto* b = corps(g)) m_.monde.GetBodyInterfaceNoLock().ActivateBody(b->GetID());
}

// Un volant tourne sans emporter les bras : passé un millimètre, le cercle file entre les doigts, qui restent fermés dessus.
// Ce qui écarte la main du cercle, lui, tire toujours sur la prise entière.
void Mecanique::filer(Saisie& p) {
    auto *a = corps(p.main), *b = corps(p.objet);
    if (!p.c || !a || !b || p.tour.IsNearZero()) return;
    const Vec3 q = Vec3(b->GetWorldTransform().InversedRotationTranslation()*(a->GetWorldTransform()*p.paume))-p.centre, m = p.manche-p.centre;
    const Vec3 r = m-p.tour*p.tour.Dot(m), v = q-p.tour*p.tour.Dot(q);
    const float angle = std::atan2(p.tour.Dot(r.Cross(v)), r.Dot(v));
    if (std::abs(angle)*r.Length() < FILE*p.course) return;
    const Quat t = Quat::sRotation(p.tour, angle);
    p.manche = p.centre+t*m;
    p.orientation = t*p.orientation;
    m_.monde.RemoveConstraint(p.c);
    p.c = nullptr;
}

// Les mains au volant, en degrés de volant : toutes deux l'accompagnent d'abord ; celle qui descend lâche à RELACHE_BAS, remonte plus vite que lui et reprend plus haut ;
// celle qui monte en fait autant une demi-période plus tard. L'une des deux tient donc toujours. Rien n'est retenu d'un pas à l'autre : au retour des roues, elles repassent par les mêmes places.
// Le tirer-pousser qu'on apprend aux conducteurs ; les angles sont une estimation, bornés par les cuisses en bas ; en haut, au-delà de soixante degrés, le coude replié bute contre la portière.
float Mecanique::place(int cote, float angle) {
    constexpr float DEG = JPH_PI/180, RELACHE_BAS = 26*DEG, RELACHE_HAUT = 62*DEG, ARC = 48*DEG, VITE = 2, REVIENT = ARC/VITE;
    const float t = std::fabs(angle), lache = (angle > 0) == (cote == 0) ? RELACHE_BAS : RELACHE_HAUT;  // l'axe pointe vers le conducteur : à gauche, la main gauche descend
    if (t <= lache) return angle;
    const float s = std::fmod(t-lache, ARC+REVIENT);
    return std::copysign(s < REVIENT ? lache-VITE*s : lache-ARC+s-REVIENT, angle);
}
// La main sur la jante, là où elle doit être ; en retard, elle tire dessus sans la lâcher.
void Mecanique::suivreJante(Saisie& p) {
    auto *a = corps(p.main), *b = corps(p.objet); const auto* m = de(m_.grains[p.objet].exemplaire); float angle = 0;
    if (!p.c || !a || !b) return;
    if (!m || m_.corpsDe[p.objet] != m_.corpsDe[liaisons_[m->palier].b] || !volant(*m, angle)) return filer(p);
    angle += std::remainder(static_cast<const HingeConstraint*>(liaisons_[m->palier].c.GetPtr())->GetCurrentAngle()-angle, 2*JPH_PI);  // là où il est vraiment
    const Vec3 q = Vec3(b->GetWorldTransform().InversedRotationTranslation()*(a->GetWorldTransform()*p.paume))-p.centre, r = p.manche0-p.centre, v = q-p.tour*p.tour.Dot(q);
    const float ici = std::atan2(p.tour.Dot(r.Cross(v)), r.Dot(v)), jeu = TIRE*p.course/r.Length();
    const float file = ici+std::clamp(std::remainder(place(p.main-m_.exemplaires[m_.grains[p.main].exemplaire].premierGrain > 8, angle)-angle-ici, 2*JPH_PI), -jeu, jeu);
    if (std::fabs(std::remainder(file-p.file, 2*JPH_PI))*r.Length() < 5e-4f) return;
    const Quat t = Quat::sRotation(p.tour, file);
    p.file = file; p.manche = p.centre+t*r; p.orientation = t*p.orientation0;
    m_.monde.RemoveConstraint(p.c);
    p.c = nullptr;
}

// Ce dont la main est tordue sur ce qu'elle tient, en cosinus du demi-angle. Une barre fixée au véhicule roule dans des doigts fermés sans les ouvrir : secoué, on y reste pendu.
static float tord(bool barre, Vec3 axe, Quat main, Quat objet) {
    Quat q = objet.Conjugated()*main;
    if (barre) q = q*q.GetTwist(axe).Conjugated();
    return std::abs(q.GetW());
}

void Mecanique::serrer() {
    using E = SixDOFConstraintSettings;
    std::erase_if(ouvertes_, [&](Ouverte& o) {
        auto *a = corps(o.main), *b = corps(o.objet); ++o.age;
        return !a || !b || a == b || (a->GetWorldTransform()*o.paume-b->GetWorldTransform()*o.manche).Length() > .15f;
    });
    // why: deux corps qui n'ont pas bougé l'un contre l'autre gardent leur contact d'avant, sans repasser par `calage` ; immobile, il lâchait l'arme et elle restait serrée dans ses plis, en l'air.
    for (auto& o : ouvertes_) if (o.age <= 3) if (const int ex = m_.grains[o.main].exemplaire; ex >= 0)
        for (size_t i = 0; i < m_.corps.size(); ++i) if (!m_.membres[i].empty() && m_.grains[m_.membres[i].front()].exemplaire == ex)
            m_.monde.GetBodyInterfaceNoLock().InvalidateContactCache(m_.corps[i]);
    std::erase_if(prises_, [&](Saisie& p) {
        if (mene(m_.grains[p.main].exemplaire)) return m_.corpsDe[p.main] < 0 || m_.corpsDe[p.objet] < 0;
        p.jante ? suivreJante(p) : filer(p);
        auto *a = corps(p.main), *b = corps(p.objet);
        if (!a || !b || a == b || (a->GetWorldTransform()*p.paume-b->GetWorldTransform()*p.manche).Length() > p.course ||
            tord(p.barre, p.axe, a->GetRotation(), b->GetRotation()*p.orientation) < (m_.grains[p.main].segment() && !p.cale ? .94f : .5f) || (p.cale && !recharge(m_.grains[p.main].exemplaire))) {
            if (p.c) { ouvrir(p); if (m_.grains[p.main].segment() && !p.cale) alleger(p.main); }
            return true;
        }
        if (p.c) return false;
        E s;
        s.mSpace = EConstraintSpace::LocalToBodyCOM;
        s.mPosition1 = RVec3(p.paume-a->GetShape()->GetCenterOfMass());
        s.mPosition2 = RVec3(p.manche-b->GetShape()->GetCenterOfMass());
        const bool manche = p.axe.LengthSq() > .5f;
        if (manche) { s.mAxisX1 = p.axe; s.mAxisY1 = p.axe.GetNormalizedPerpendicular(); }
        s.mAxisX2 = p.orientation*s.mAxisX1;
        s.mAxisY2 = p.orientation*s.mAxisY1;
        // La norme de la résultante reste sous la force de la main même en biais.
        float f = p.force/std::sqrt(3.f), tourne = p.large*f, couple = manche ? .045f*f : tourne;  // le manche roule sur son rayon dans la main ; en travers, elle le retient de toute sa demi-largeur
        float k = f/.0025f;
        for (int i = 0; i < E::Num; ++i) {
            s.MakeFreeAxis(E::EAxis(i));
            s.mMotorSettings[i] = i < 3 ?
                MotorSettings(ESpringMode::StiffnessAndDamping,k,1.5f*std::sqrt(.35f*k),f,0) :
                MotorSettings(ESpringMode::StiffnessAndDamping,12*(i == 3 ? tourne : couple),.25f,0,i == 3 ? tourne : couple);
        }
        if (p.cale) for (int i = 3; i < E::Num; ++i) s.mMaxFriction[i] = f*FROTTE;  // elle y tourne en frottant
        auto* c = static_cast<SixDOFConstraint*>(s.Create(*a,*b));
        for (int i = 0; i < (p.cale ? 3 : int(E::Num)); ++i) c->SetMotorState(E::EAxis(i),EMotorState::Position);
        p.c = c;
        m_.monde.AddConstraint(c);
        return false;
    });
}
}  // namespace sm
