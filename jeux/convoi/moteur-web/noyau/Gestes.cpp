// Le geste de prendre : il regarde l'arme qu'on lui tend, avance les mains, referme les doigts, puis la ramène au repos.
// Rien n'est animé : à chaque pas la posture qu'il vise change un peu, et ce sont ses muscles (Tenue.cpp) qui l'y mènent, dans leurs limites.
#include "Articulations.hpp"
#include "Equilibre.hpp"
#include "Mecanique.hpp"

namespace sm {
using namespace JPH;
namespace {
constexpr int SEGMENTS = 19, BASSIN = 0, THORAX = 2, COU = 3, TETE = 4, PIED = 11, EPAULE[] = {5, 12}, MAIN[] = {8, 15};
constexpr float TEND = .35f, PREND = .24f, RAMENE = .3f, BAISSE = .5f;  // s : tendre les mains, les poser sur l'arme, la ramener, laisser retomber les bras
constexpr float APLOMB = .03f;                            // m : ce que son poids garde d'écart entre ses pieds, les bras retombés (estimation)
constexpr float TRONC = .2f, TOURNE_BUSTE = .1f;         // s : en rechargeant, son buste quitte la visée et y revient sans hâte ; jeté d'un coup, il perdait l'équilibre sous un fusil lourd
constexpr float SUIT = .05f;                              // s : les mains tendues suivent l'arme qui bouge
constexpr float ALLONGE = .3f, VIENT = .14f;              // m : jusqu'où ses mains s'écartent de leur tenue pour l'attendre, puis pour la saisir
constexpr int POSE = 240;                                 // pas : une demi-seconde, l'arme finit de se poser contre lui
constexpr float RATTRAPE = 4;                              // 1/s : une main en retard vise plus loin
constexpr float SECONDE = .5f;                             // s : la seconde main rejoint la première ; ensuite il la ramène d'une seule
constexpr float SAISIT = .07f, SERRE = .12f;               // m : d'où ses doigts attrapent la prise, puis l'écart où elle leur échappe tant qu'il la ramène
constexpr float COTES = .285f;                             // rad : de combien son bras se serre contre lui avant que ses côtes l'arrêtent
constexpr float PATIENCE = 1.2f;                          // s : au-delà, il ne l'a pas eue
Vec3 vec(const V3& a) { return Vec3(a[0], a[1], a[2]); }
Quat tour(const Pose& a) { return Quat(a.q[0], a.q[1], a.q[2], a.q[3]).Normalized(); }
Mat44 repere(const Pose& a, float k) { return Mat44::sRotationTranslation(tour(a), vec(a.p)*k); }
bool jambe(int m) { return m == BASSIN || (m > 8 && m < 12) || m > 15; }
// Pli, torsion, pli : les trois angles que bornent les butées, et le chemin inverse.
Vec3 angles(Quat r) {
    if (r.GetW() < 0) r = -r;
    const float x = r.GetX(), y = r.GetY(), z = r.GetZ(), w = r.GetW(), d = std::max(y*y+w*w, 1e-9f);
    return Vec3(2*std::atan2(x*w+y*z, d), 2*std::atan2(y, w), 2*std::atan2(z*w-x*y, d));
}
Quat plier(Vec3 a) { return Quat(std::tan(a.GetX()/2), 0, std::tan(a.GetZ()/2), 1).Normalized()*Quat::sRotation(Vec3::sAxisY(), a.GetY()); }
Vec3 borner(const Liaison& l, Vec3 a) {
    // Un degré avant la butée : le muscle ne pousse pas contre l'os.
    for (int i = 0; i < 3; ++i) { const float jeu = std::min(.02f, .5f*(l.maximum[i]-l.minimum[i])); a.SetComponent(i, std::clamp(a[i], l.minimum[i]+jeu, l.maximum[i]-jeu)); }
    return a;
}
float adoucir(float u) { u = std::clamp(u, 0.f, 1.f); return u*u*(3-2*u); }
}  // namespace

// La posture qu'il vise pendant le geste, et ce vers quoi elle va.
struct Mecanique::Geste {
    enum Etape { Regarde, Prend, Ramene, Baisse, Change, Conduit } etape = Regarde;
    int ex = -1, arme = -1;
    std::shared_ptr<Posture> vise;
    const Posture *tenue = nullptr, *debout = nullptr;
    float t = 0, pris = -1;               // s dans cette étape ; et quand la première main s'est refermée
    bool toutes = false;                  // ses deux mains la tiennent : on peut la lâcher
    bool vu = true;                       // on la lui tend encore à ce pas
    Vec3 ecart = Vec3::sZero();           // de combien elle est loin de sa place au repos, vu de sa poitrine
    std::shared_ptr<Recharge> change;     // Recharger.inc
    const Posture* sur = nullptr;         // comment il se tient pendant ce temps
    BodyID tenu;                          // ce que sa main libre a pris
    int lien[SEGMENTS];
    BodyID membres[8];                    // ses bras et ses mains
    Quat rel[SEGMENTS], but[SEGMENTS];    // chaque segment dans celui qui le porte : où il en est, où il va
    Vec3 bras[2][4];                      // les angles trouvés au pas d'avant
    float place[2] = {0, 0};              // Conduit : où sont ses mains autour du volant, rad
    Quat repos[SEGMENTS];                 // et ses bras, roues droites
    // m, vu de sa poitrine, pour chaque main : où est vraiment sa prise, à côté d'où elle devait venir ; et ce que la main garde de retard, qu'il vise d'autant plus loin.
    Vec3 decale[2] = {Vec3::sZero(), Vec3::sZero()}, manque[2] = {Vec3::sZero(), Vec3::sZero()};
};

#include "Recharger.inc"

void Mecanique::brasDe(Geste& g, const Posture& p) const {
    for (int k = 0; k < 2; ++k) for (int i = 0; i < 4; ++i) { const int m = EPAULE[k]+i; g.bras[k][i] = angles(tour(p.segments[liaisons_[g.lien[m]].l.a]).Conjugated()*tour(p.segments[m])); }
}
Mecanique::Geste* Mecanique::geste(int ex) { for (auto& g : gestes_) if (g->ex == ex) return g.get(); return nullptr; }

Mecanique::Geste* Mecanique::commencerGeste(int ex, int arme, const Posture* tenue) {
    auto& x = m_.exemplaires[ex];
    std::erase_if(gestes_, [&](auto& g) { return g->ex == ex && g->etape == Geste::Conduit; });
    if (auto* g = geste(ex)) { if (tenue) g->tenue = tenue, g->arme = arme; return g; }
    const Posture* debout = nullptr;
    for (auto& p : x.actif->postures) if (p.nom == "debout") debout = &p;
    if (!x.posture || !debout || x.posture->segments.size() < SEGMENTS || debout->segments.size() < SEGMENTS) return nullptr;
    auto g = std::make_shared<Geste>();
    g->ex = ex; g->arme = arme; g->tenue = tenue; g->debout = debout;
    std::fill(g->lien, g->lien+SEGMENTS, -1);
    for (size_t i = 0; i < liaisons_.size(); ++i) if (liaisons_[i].ex == ex && liaisons_[i].l.muscle > 0)
        if (const int m = liaisons_[i].b-x.premierGrain; m > 0 && m < SEGMENTS) g->lien[m] = int(i);
    for (int m = 1; m < SEGMENTS; ++m) if (g->lien[m] < 0) return nullptr;
    g->vise = std::make_shared<Posture>(*x.posture);
    g->vise->appui.clear(); g->vise->prises.clear(); g->vise->deposes.clear();
    x.sienne = g->vise; x.posture = g->vise.get();
    for (int m = 1; m < SEGMENTS; ++m) g->rel[m] = g->but[m] = tour(g->vise->segments[liaisons_[g->lien[m]].l.a]).Conjugated()*tour(g->vise->segments[m]);
    // Le coude cherche sa place à partir de la tenue apprise, jamais à partir des bras ballants : il ne se plie pas à l'envers.
    if (tenue) brasDe(*g, *tenue); else for (int k = 0; k < 2; ++k) for (int i = 0; i < 4; ++i) g->bras[k][i] = angles(g->rel[EPAULE[k]+i]);
    gestes_.push_back(g);
    return g.get();
}

// Au volant, ses bras vont où vont ses mains : sans cela ses muscles les retiendraient à la place apprise, et le volant avec elles.
void Mecanique::conduit(int ex) {
    auto& x = m_.exemplaires[ex]; const Posture* tenue = x.posture;
    if (geste(ex) || !tenue) return;
    if (Geste* g = commencerGeste(ex, tenu(ex), tenue)) {
        g->etape = Geste::Conduit; g->vise->appui = tenue->appui; g->vise->prises = tenue->prises; g->vise->deposes = tenue->deposes;
        std::copy(g->rel, g->rel+SEGMENTS, g->repos);
    }
}
bool Mecanique::tournerLeVolant(Geste& g) {
    const auto& x = m_.exemplaires[g.ex]; const float k = x.echelle; const int r = x.premierGrain; const Machine* m = de(g.arme);
    bool tient = false; for (auto& p : prises_) tient |= p.jante && p.c && p.main >= r && p.main < r+SEGMENTS;
    float angle = 0;
    if (!tient || !m || !volant(*m, angle)) return false;
    const auto& l = liaisons_[m->palier].l; bool bouge = false;
    // Le volant et les mains, vus de la poitrine.
    const Mat44 P = repere(g.tenue->segments[THORAX], k).InversedRotationTranslation(), W = P*repere(g.tenue->place, k); const Vec3 lieu = vec(l.lieu)*k;
    for (auto& p : g.tenue->prises) for (int c = 0; c < 2; ++c) if (p.main == MAIN[c]) {
        const float la = place(c, angle);
        if (std::fabs(la-g.place[c]) < .004f) continue;
        g.place[c] = la; bouge = true;
        const Mat44 H = P*repere(g.tenue->segments[p.main], k), T = W*Mat44::sTranslation(lieu)*Mat44::sRotation(vec(l.axe).Normalized(), la)*Mat44::sTranslation(-lieu);
        const Vec3 manche = vec(p.p)*k; const Quat q = (T.GetQuaternion()*W.GetQuaternion().Conjugated()*H.GetQuaternion()).Normalized();
        atteindre(g, c, vec(liaisons_[g.lien[EPAULE[c]]].l.lieu)*k, H.InversedRotationTranslation()*(W*manche), T*manche, q, 2);
        const float part = std::min(1.f, std::fabs(la)/.1f);  // à sa place, exactement la posture apprise
        for (int i = 0; i < 4; ++i) { const int s = EPAULE[c]+i; const Quat but = g.repos[s].Dot(g.but[s]) < 0 ? -g.but[s] : g.but[s]; g.rel[s] = g.repos[s].SLERP(but, part).Normalized(); }
    }
    if (!bouge) return true;
    auto& s = g.vise->segments;
    for (int c = 0; c < 2; ++c) for (int m = EPAULE[c]; m < EPAULE[c]+4; ++m) {
        const auto& j = liaisons_[g.lien[m]].l; const Quat porte = tour(s[j.a]), q = (porte*g.rel[m]).Normalized(); const Vec3 p = vec(s[j.a].p)+porte*vec(j.lieu)-q*vec(j.lieu);
        s[m] = {{p.GetX(), p.GetY(), p.GetZ()}, {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}};
    }
    porter(g.ex);
    return true;
}

// On la lui tend : à redire à chaque pas, sinon ses bras retombent.
void Mecanique::tendreVers(int ex, int arme, const Posture* tenue) {
    if (auto* g = commencerGeste(ex, arme, tenue)) {
        if (g->etape == Geste::Baisse) { g->etape = Geste::Regarde; g->t = 0; }
        g->vu = true;
    }
}
// Il la prend pour de bon.
bool Mecanique::prendreArme(int ex, int arme, const Posture* tenue) {
    auto* g = commencerGeste(ex, arme, tenue);
    if (!g) return false;
    g->etape = Geste::Prend; g->t = 0; g->pris = -1; g->toutes = false;
    g->decale[0] = g->decale[1] = g->manque[0] = g->manque[1] = Vec3::sZero();
    // Au plus près d'où on la lui tend, mais là où ses deux mains arrivent.
    const Vec3 loin = ecartDePlace(*g, VIENT); Quat but[SEGMENTS]; std::copy(g->but, g->but+SEGMENTS, but);
    for (float part : {1.f, .75f, .5f, .25f, 0.f}) {
        g->ecart = loin*part;
        brasDe(*g, *tenue);
        if (mainsVers(*g, g->ecart, 8) < .008f*m_.exemplaires[ex].echelle) break;
    }
    std::copy(but, but+SEGMENTS, g->but);
    // Ce qui se touchait d'une prise d'avant ne compte plus.
    std::vector<uint32_t> d; for (int c : ensemble(m_.corpsDe[m_.exemplaires[arme].premierGrain])) d.push_back(m_.corps[c].GetIndexAndSequenceNumber());
    std::erase_if(calages_, [&](auto& c) { return std::any_of(d.begin(), d.end(), [&](uint32_t i) { return i == c.first[0] || i == c.first[2]; }); });
    return true;
}
bool Mecanique::enTrainDePrendre(int ex, int arme) const {
    return std::any_of(gestes_.begin(), gestes_.end(), [&](auto& g) { return g->ex == ex && (arme < 0 || g->arme == arme) && (g->etape == Geste::Prend || g->etape == Geste::Ramene); });
}
bool Mecanique::brasEnGeste(int ex, BodyID id) const {
    return std::any_of(gestes_.begin(), gestes_.end(), [&](auto& g) { return g->ex == ex && std::find(g->membres, g->membres+8, id) != g->membres+8; });
}
// On la lui reprend : ses doigts s'ouvrent, ses bras retombent.
void Mecanique::laisser(int ex) {
    const int r = m_.exemplaires[ex].premierGrain;
    std::erase_if(prises_, [&](Saisie& p) {
        if (p.main != r+MAIN[0] && p.main != r+MAIN[1]) return false;
        if (p.c) ouvrir(p);
        return true;
    });
    if (auto* g = commencerGeste(ex, -1, nullptr)) { g->etape = Geste::Baisse; g->t = 0; g->vise->appui.clear(); g->vise->prises.clear(); }
}
// Où doit venir l'arme pour que ses mains s'y referment ; faux si ce n'est plus la peine.
bool Mecanique::ouLaVeutIl(int ex, int arme, Mat44& ou, float& part) const {
    for (auto& g : gestes_) if (g->ex == ex && g->arme == arme && (g->etape == Geste::Prend || (g->etape == Geste::Ramene && g->t < RAMENE))) {
        const auto& x = m_.exemplaires[ex]; const Body* t = corps(x.premierGrain+THORAX);
        if (!t) return false;
        ou = t->GetWorldTransform().ToMat44()*Mat44::sTranslation(g->ecart*(g->etape == Geste::Prend ? 1 : 1-adoucir(g->t/RAMENE)))*repere(g->tenue->segments[THORAX], x.echelle).InversedRotationTranslation()*repere(g->tenue->place, x.echelle);
        part = g->toutes ? 1-adoucir(g->t/RAMENE) : 1;  // ses deux mains la tiennent : on la lâche peu à peu
        return true;
    }
    return false;
}

// De combien l'arme est loin de sa place au repos, vu de sa poitrine, au milieu de ses prises.
Vec3 Mecanique::ecartDePlace(const Geste& g, float plafond) const {
    const auto& x = m_.exemplaires[g.ex]; const Body* t = corps(x.premierGrain+THORAX);
    Vec3 la = Vec3::sZero(), ici = la; int n = 0;
    const Mat44 place = repere(g.tenue->segments[THORAX], x.echelle).InversedRotationTranslation()*repere(g.tenue->place, x.echelle);
    for (auto& p : g.tenue->prises) if (const int k = morceauTenu(g.arme, p, x.echelle); k >= 0 && corps(k)) {
        const Vec3 m = vec(p.p)*x.echelle;
        la += place*m; ici += Vec3(t->GetWorldTransform().InversedRotationTranslation()*(corps(k)->GetWorldTransform()*m)); ++n;
    }
    if (!n) return la;
    const Vec3 d = (ici-la)/float(n); const float l = d.Length();
    return l > plafond*x.echelle ? d*(plafond*x.echelle/l) : d;
}

// Où vont les quatre articulations d'un bras pour poser sa main là, au plus près de la tenue apprise. Rend ce qui manque, en mètres.
float Mecanique::atteindre(Geste& g, int k, Vec3 epaule, Vec3 paume, Vec3 vers, Quat main, int essais) const {
    constexpr int N = 12, M = 6+N;
    const auto& x = m_.exemplaires[g.ex]; const Liaison* l[4]; Vec3 appris[4]; const auto& tenue = g.etape == Geste::Change && g.sur ? *g.sur : *g.tenue;
    for (int i = 0; i < 4; ++i) {
        l[i] = &liaisons_[g.lien[EPAULE[k]+i]].l;
        appris[i] = borner(*l[i], angles(tour(tenue.segments[l[i]->a]).Conjugated()*tour(tenue.segments[EPAULE[k]+i])));
    }
    const bool loin = g.etape == Geste::Change && g.change && g.change->precis; if (loin) essais *= 3;
    // Son bras ne rentre pas dans ses côtes, même là où l'épaule le permettrait.
    auto borner = [&](int i, Vec3 v) { v = sm::borner(*l[i], v); if (loin && i == 1) v.SetX(k ? std::min(v.GetX(), COTES) : std::max(v.GetX(), -COTES)); return v; };
    const float sage = g.etape == Geste::Change && g.change && g.change->guider(k, appris) ? 2 : 1/1.5f;
    const float droite = loin && g.change->pas == Recharge::Enfonce && k == g.change->libre ? .3f : .08f;  // rad pour un centimètre : le puits guide déjà le chargeur, sa main n'y est plus tenue de rester droite
    // Du pivot de l'épaule à la paume, dans la poitrine.
    auto suivre = [&](const Vec3* a, float* r) {
        Vec3 p = epaule; Quat q = Quat::sIdentity();
        for (int i = 0; i < 4; ++i) {
            q = (q*plier(a[i])).Normalized();
            p += q*((i < 3 ? vec(l[i+1]->lieu)*x.echelle : paume)-vec(l[i]->lieu)*x.echelle);
        }
        const Vec3 e = (p-vers)*(1/.01f); Quat d = q*main.Conjugated(); if (d.GetW() < 0) d = -d;
        const Vec3 o = 2*d.GetXYZ()*(1/droite);
        for (int i = 0; i < 3; ++i) r[i] = e[i], r[3+i] = o[i];
        for (int i = 0; i < N; ++i) r[6+i] = (a[i/3][i%3]-appris[i/3][i%3])*sage;
    };
    Vec3* a = g.bras[k];
    for (int tours = 0; tours < essais; ++tours) {
        float r[M], s[M], J[N][M], H[N][N+1];
        for (int i = 0; i < 4; ++i) a[i] = borner(i, a[i]);
        suivre(a, r);
        for (int j = 0; j < N; ++j) { Vec3 b[4] = {a[0], a[1], a[2], a[3]}; b[j/3].SetComponent(j%3, b[j/3][j%3]+1e-3f); suivre(b, s); for (int i = 0; i < M; ++i) J[j][i] = (s[i]-r[i])*1e3f; }
        for (int i = 0; i < N; ++i) for (int j = 0; j <= N; ++j) { float u = 0; for (int m = 0; m < M; ++m) u += J[i][m]*(j < N ? J[j][m] : -r[m]); H[i][j] = u+(i == j ? (loin ? .3f : 3.f) : 0); }
        // Une arme longue rechargée, son bras va loin de ce qu'il a appris : ce qui bute ne compte plus, et un pas qui l'éloigne se raccourcit.
        if (loin) for (int i = 0; i < N; ++i) {
            Vec3 b = a[i/3]; b.SetComponent(i%3, b[i%3]+(H[i][N] > 0 ? 1e-3f : -1e-3f));
            if (std::abs(borner(i/3, b)[i%3]-a[i/3][i%3]) < 5e-4f) for (int j = 0; j <= N; ++j) { H[i][j] = i == j; if (j < N) H[j][i] = i == j; }
        }
        for (int i = 0; i < N; ++i) for (int m = i+1; m < N; ++m) { const float f = H[m][i]/H[i][i]; for (int j = i; j <= N; ++j) H[m][j] -= f*H[i][j]; }
        for (int i = N; i-- > 0;) { for (int j = i+1; j < N; ++j) H[i][N] -= H[i][j]*H[j][N]; H[i][N] /= H[i][i]; }
        float avant = 0; for (int i = 0; i < M; ++i) avant += r[i]*r[i];
        const Vec3 la[4] = {a[0], a[1], a[2], a[3]};
        for (float part = 1; ; part *= .3f) {
            for (int i = 0; i < N; ++i) a[i/3].SetComponent(i%3, la[i/3][i%3]+std::clamp(H[i][N], -.3f, .3f)*part);
            if (!loin) break;
            for (int i = 0; i < 4; ++i) a[i] = borner(i, a[i]);
            suivre(a, s); float apres = 0; for (int i = 0; i < M; ++i) apres += s[i]*s[i];
            if (apres <= avant) break;
            if (part < .05f) { std::copy(la, la+4, a); break; }
        }
    }
    for (int i = 0; i < 4; ++i) { a[i] = borner(i, a[i]); g.but[EPAULE[k]+i] = plier(a[i]); }
    float r[M]; suivre(a, r);
    return Vec3(r[0], r[1], r[2]).Length()*.01f;
}
// Ses mains, là où elles tiendraient l'arme écartée d'autant de sa place au repos.
float Mecanique::mainsVers(Geste& g, Vec3 ecart, int essais) const {
    const float k = m_.exemplaires[g.ex].echelle; float manque = 0;
    const Mat44 P = Mat44::sTranslation(ecart)*repere(g.tenue->segments[THORAX], k).InversedRotationTranslation();
    for (auto& p : g.tenue->prises) for (int c = 0; c < 2; ++c) if (p.main == MAIN[c]) {
        const Mat44 H = P*repere(g.tenue->segments[p.main], k); const Vec3 manche = P*(repere(g.tenue->place, k)*(vec(p.p)*k));
        manque = std::max(manque, atteindre(g, c, vec(liaisons_[g.lien[EPAULE[c]]].l.lieu)*k, H.InversedRotationTranslation()*manche, manche+g.decale[c]+g.manque[c], H.GetQuaternion(), essais));
    }
    return manque;
}

// Une main assez près de sa prise s'y referme.
void Mecanique::refermer(Geste& g, float dt) {
    const auto& x = m_.exemplaires[g.ex]; const auto& o = m_.exemplaires[g.arme]; const float k = x.echelle;
    bool toutes = true; const size_t avant = prises_.size();
    for (auto& p : g.tenue->prises) {
        const int a = x.premierGrain+p.main;
        if (p.force <= 0) continue;
        if (std::any_of(prises_.begin(), prises_.end(), [&](auto& s) { return s.main == a; })) {
            // Refermée, elle ne court plus après l'arme : elle l'amène où il la veut.
            const int c = p.main == MAIN[1]; const float reste = std::exp(-dt/SUIT); g.decale[c] *= reste; g.manque[c] *= reste;
            continue;
        }
        const int b = morceauTenu(g.arme, p, k);
        if (b < 0 || !corps(a) || !corps(b)) continue;
        const Mat44 H = repere(g.tenue->segments[p.main], k), W = repere(g.tenue->place, k);
        const Vec3 manche = vec(p.p)*o.echelle, paume = H.InversedRotationTranslation()*(W*manche);
        const Quat q = (W.GetQuaternion().Conjugated()*H.GetQuaternion()).Normalized();
        const Vec3 reste = Vec3(corps(b)->GetWorldTransform()*manche-corps(a)->GetWorldTransform()*paume);
        if (g.etape == Geste::Prend && g.t > .6f*PREND) {
            const int c = p.main == MAIN[1]; const RMat44 I = corps(x.premierGrain+THORAX)->GetWorldTransform().InversedRotationTranslation();
            auto borne = [](Vec3 u, float max) { const float l = u.Length(); return l > max ? u*(max/l) : u; };
            const Vec3 voulu = g.ecart+repere(g.tenue->segments[THORAX], k).InversedRotationTranslation()*(W*manche);
            g.decale[c] += (borne(Vec3(I*(corps(b)->GetWorldTransform()*manche))-voulu, .12f*k)-g.decale[c])*(1-std::exp(-dt/SUIT));
            if (g.t > PREND) g.manque[c] = borne(g.manque[c]+I.Multiply3x3(reste)*(RATTRAPE*dt), .06f*k);
        }
        if (reste.Length() > SAISIT*k || std::abs(corps(a)->GetRotation().Dot(corps(b)->GetRotation()*q)) < .965f) { toutes = false; continue; }
        prises_.push_back({a, b, paume, manche, q, p.force*k*k, SERRE*k, q.Conjugated()*vec(p.axe).NormalizedOr(Vec3::sZero()), Vec3::sZero(), Vec3::sZero()});
    }
    g.toutes = toutes;
    if (prises_.size() != avant) { serrer(); if (g.pris < 0) g.pris = g.t; }
    // La seconde main a un instant pour rejoindre la première ; puis une seule suffit.
    if (g.etape == Geste::Prend && g.pris >= 0 && (toutes || g.t-g.pris > SECONDE)) {
        g.etape = Geste::Ramene; g.t = 0;
        g.vise->nom = g.tenue->nom; g.vise->appui = g.tenue->appui; g.vise->prises = g.tenue->prises; g.vise->seul = g.tenue->seul; g.vise->mains = g.tenue->mains;
    }
}

void Mecanique::gestes(float dt) {
    // why: `porter` relit la liste des gestes ; l'effacer en même temps y laissait des places vides, et le deuxième soldat armé faisait tomber le jeu.
    const auto passe = [&](auto& pg) {
        Geste& g = *pg;
        const auto& x = m_.exemplaires[g.ex]; const int r = x.premierGrain; const float k = x.echelle;
        auto relever = [&] { for (auto& p : prises_) if (p.main >= r && p.main < r+SEGMENTS) p.age = -POSE, p.course = .035f*k; };  // Poignees.cpp y lit ce qui se croise
        Maintien* corpsLui = nullptr; for (auto& m : muscles_) if (m.ex == g.ex) corpsLui = &m;
        for (int m = 0; m < SEGMENTS; ++m) if (!corps(r+m)) return true;
        if (g.etape == Geste::Conduit) {
            const bool droit = std::fabs(g.place[0]) < .05f && std::fabs(g.place[1]) < .05f;
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 4; ++i) g.membres[4*c+i] = droit ? BodyID() : corps(r+EPAULE[c]+i)->GetID();
            return !tournerLeVolant(g);
        }
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 4; ++i) g.membres[4*c+i] = corps(r+EPAULE[c]+i)->GetID();
        // Il tombe : plus de geste, il garde ce qu'il visait.
        if (!corpsLui || !corpsLui->tient || (corpsLui->equilibre && corpsLui->equilibre->actif && corpsLui->equilibre->etat >= Equilibre::Chute)) { relever(); return true; }
        if (g.etape == Geste::Regarde && !g.vu) { g.etape = Geste::Baisse; g.t = 0; }
        g.vu = false;
        if (g.etape == Geste::Prend && g.t > PATIENCE) { g.etape = Geste::Baisse; g.t = 0; }
        for (int m = 0; m < SEGMENTS; ++m) corps(r+m)->ResetSleepTimer();
        m_.monde.GetBodyInterfaceNoLock().ActivateBody(corps(r)->GetID());

        const Quat bassin = tour(g.vise->segments[0]);
        auto apprise = [&](const Posture& p) {  // la même tenue, sur les jambes qu'il a : la poitrine garde son aplomb
            Quat porte = bassin;
            for (int m = 1; m <= THORAX; ++m) { g.but[m] = plier(borner(liaisons_[g.lien[m]].l, angles(porte.Conjugated()*tour(p.segments[m])))); porte = (porte*g.but[m]).Normalized(); }
            for (int m = THORAX+1; m < SEGMENTS; ++m) if (!jambe(m)) g.but[m] = tour(p.segments[liaisons_[g.lien[m]].l.a]).Conjugated()*tour(p.segments[m]);
        };
        auto regarder = [&](int m, float part = 1, float max = 9) {  // les yeux dessus ; max : ce que la tête en fait, rad
            const RMat44 inv = corps(r+THORAX)->GetWorldTransform().InversedRotationTranslation();
            const Vec3 d = Vec3(inv*corps(m)->GetCenterOfMassPosition()-inv*corps(r+TETE)->GetCenterOfMassPosition()).Normalized();
            const Quat cou = tour(g.debout->segments[THORAX]).Conjugated()*tour(g.debout->segments[COU]), tete = tour(g.debout->segments[COU]).Conjugated()*tour(g.debout->segments[TETE]);
            const Vec3 a = cou*tete*Vec3::sAxisX();
            const float lacet = std::atan2(-d.GetZ(), d.GetX())-std::atan2(-a.GetZ(), a.GetX()), tangage = std::asin(std::clamp(d.GetY(), -1.f, 1.f))-std::asin(std::clamp(a.GetY(), -1.f, 1.f));
            auto va = [&](float x) { return .5f*part*std::clamp(x, -max, max); };
            int i = COU; for (Quat q : {cou, tete}) { g.but[i] = plier(borner(liaisons_[g.lien[i]].l, angles(Quat::sRotation(Vec3::sAxisY(), va(lacet))*q*Quat::sRotation(Vec3::sAxisZ(), va(tangage))))); ++i; }
        };
        if (g.etape == Geste::Baisse) apprise(*g.debout);
        else if (g.etape == Geste::Change) {
            apprise(g.sur ? *g.sur : *g.tenue); regarder(morceauTenu(g.arme, *std::find_if(g.tenue->prises.begin(), g.tenue->prises.end(), [](auto& p) { return p.main == MAIN[1]; }), k), adoucir(g.change->regard), COUP_DOEIL);
            if (!changer(g, dt)) {  // fini, ou manqué : ses deux mains reprennent l'arme, ou ses bras retombent s'il ne l'a plus
                for (auto& p : prises_) if (p.main >= r && p.main < r+SEGMENTS) p.age = -POSE;  // la crosse encore dans les plis de son épaule en était chassée d'un coup
                g.change.reset(); g.tenu = BodyID(); g.t = 0; g.pris = 0; g.toutes = true; g.ecart = Vec3::sZero(); g.etape = tenu(g.ex) < 0 ? Geste::Baisse : Geste::Ramene;
                g.decale[0] = g.decale[1] = g.manque[0] = g.manque[1] = Vec3::sZero();
                apprise(g.etape == Geste::Baisse ? *g.debout : *g.tenue);
            }
        }
        else if (g.etape == Geste::Ramene) { apprise(*g.tenue); refermer(g, dt); }  // la seconde main peut encore se poser
        else {
            apprise(g.etape == Geste::Prend ? *g.tenue : *g.debout);
            if (const int m0 = morceauTenu(g.arme, g.tenue->prises.front(), k); m0 >= 0 && corps(m0)) regarder(m0);
            mainsVers(g, g.etape == Geste::Prend ? g.ecart : ecartDePlace(g, ALLONGE), 3);
            // Ses mains s'ouvrent avant d'arriver sur l'arme.
            for (auto& p : g.tenue->prises) if (p.force > 0 && std::none_of(prises_.begin(), prises_.end(), [&](auto& q) { return q.main == r+p.main; })) mains.demander(g.ex, p.main == MAIN[1], Mains::Ouverte);
            if (g.etape == Geste::Prend) refermer(g, dt);
        }

        // Il y va en partant doucement, et ralentit avant d'arriver.
        const float duree = g.etape == Geste::Ramene ? RAMENE : g.etape == Geste::Baisse ? BAISSE : g.etape == Geste::Prend ? PREND : TEND;
        const float u0 = adoucir(g.t/duree), u1 = adoucir((g.t+dt)/duree), suit = 1-std::exp(-dt/SUIT);
        const float part = g.etape == Geste::Change ? 1-std::exp(-dt/SUIT_MAIN) : u0 < .97f ? std::max((u1-u0)/(1-u0), 0.f) : suit;
        const float buste = g.etape == Geste::Change ? 1-std::exp(-dt/(g.change->pas == Recharge::Epaule || g.change->rend > 0 ? TRONC : TOURNE_BUSTE)) : part;
        g.t += dt;
        auto& s = g.vise->segments;
        for (int m = 1; m < SEGMENTS; ++m) {
            if (!jambe(m)) {
                if (g.rel[m].Dot(g.but[m]) < 0) g.but[m] = -g.but[m];
                // Par les angles des butées, un bras ne passe jamais par une position interdite.
                const Vec3 a = angles(g.rel[m]), b = angles(g.but[m]);
                g.rel[m] = plier(a+(m <= THORAX ? buste : part)*(b-a));
            }
            const auto& l = liaisons_[g.lien[m]].l; const Quat porte = tour(s[l.a]), q = (porte*g.rel[m]).Normalized();
            const Vec3 p = vec(s[l.a].p)+porte*vec(l.lieu)-q*vec(l.lieu);
            s[m] = {{p.GetX(), p.GetY(), p.GetZ()}, {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}};
        }
        // Son équilibre compte ses bras là où ils vont.
        if (corpsLui->equilibre && corpsLui->equilibre->actif) {
            Vec3 c = Vec3::sZero(); float total = 0;
            for (int m = 0; m < SEGMENTS; ++m) { const Body& b = *corps(r+m); const float w = 1/b.GetMotionProperties()->GetInverseMass(); total += w; c += w*(vec(s[m].p)+tour(s[m])*b.GetShape()->GetCenterOfMass()); }
            c /= total;
            // why: une arme en joue se tient le bassin en arrière ; le buste redressé, son poids passait derrière ses talons, et il tombait une seconde après l'avoir lâchée.
            const auto jambes = [](const std::vector<Pose>& p) { return vec(p[BASSIN].p)-vec(p[PIED].p); };
            if (g.etape == Geste::Baisse && (jambes(s)-jambes(g.debout->segments)).Length() > .01f) { auto& e = *corpsLui->equilibre; const Vec3 m = .5f*(e.pied[0]+e.pied[1]); Vec3 d(c.GetX()-m.GetX(), 0, c.GetZ()-m.GetZ()); if (const float n = d.Length(); n > APLOMB*k) c -= d*(1-APLOMB*k/n); }
            corpsLui->equilibre->centre = c;
        }
        porter(g.ex);
        const bool fini = g.t > duree+.35f;
        if (g.etape == Geste::Ramene) { if (tenu(g.ex) < 0) { g.etape = Geste::Baisse; g.t = 0; return false; } if (fini) { relever(); return true; } }
        return g.etape == Geste::Baisse && fini;
    };
    std::vector<Geste*> finis; for (size_t i = 0; i < gestes_.size(); ++i) if (passe(gestes_[i])) finis.push_back(gestes_[i].get());
    std::erase_if(gestes_, [&](auto& pg) { return std::find(finis.begin(), finis.end(), pg.get()) != finis.end(); });
}
}  // namespace sm
