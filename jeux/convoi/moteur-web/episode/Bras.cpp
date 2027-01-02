#include "Bras.hpp"
#include "Geste.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>

namespace ep {
namespace {
constexpr float PI = 3.14159265f;
float doux(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
float entre(float x, float a, float b) { return doux((x - a) / (b - a)); }
float creneau(float x, float a, float b, float c, float d) { return entre(x, a, b) - entre(x, c, d); }
Quat lacet(float a) { return Quat::sRotation(Vec3::sAxisY(), a); }
Quat tangage(float a) { return Quat::sRotation(Vec3::sAxisZ(), a); }
Quat roulis(float a) { return Quat::sRotation(Vec3::sAxisX(), a); }
Vec3 vec(const V3& a) { return Vec3(a[0], a[1], a[2]); }
Quat base(Vec3 x, Vec3 y) { x = x.Normalized(); y = (y - x * x.Dot(y)).NormalizedOr(x.GetNormalizedPerpendicular()); return JPH::Mat44(JPH::Vec4(x, 0), JPH::Vec4(y, 0), JPH::Vec4(x.Cross(y), 0), JPH::Vec4(0, 0, 0, 1)).GetQuaternion(); }
Quat porter(Vec3 d, Vec3 n, Vec3 e, Vec3 m) { return (base(e, m) * base(d, n).Conjugated()).Normalized(); }
Repere autour(Quat q, Vec3 c) { return {c - q * c, q}; }
bool parmi(const std::vector<std::string>& l, const std::string& id) { for (auto& x : l) if (x.back() == '-' ? id.rfind(x, 0) == 0 : id == x) return true; return false; }
using Main15 = std::array<V3, 15>;

enum Endroit { PRISE, CHARGEUR, POCHE, CULASSE };
struct Cle { float t; Endroit lieu; };
// Une main posée sur une pièce : le point sous la paume ou sous les doigts, m ; où vont les doigts ; vers où regarde la paume ; la distance du poignet à ce point le long des doigts, et l'épaisseur jusqu'à la paume ; chaque doigt de l'auriculaire au pouce, 0 ouvert, 1 fermé.
struct Pose { Vec3 point, doigts, paume; float loin, haut; float ferme[5]; };
// Une arme dans les mains du joueur. Repère d'une arme : X vers la bouche, Y haut, Z à droite.
struct Fiche {
    Vec3 hanche, vise; float pente;                    // où est l'œil par rapport à elle, puis en visant ; de combien elle penche alors
    float course;                                      // m, ce que recule sa culasse
    std::vector<std::string> culasse, chargeur, absent;
    Vec3 sort; float bascule; Vec3 gond;               // par où sort le chargeur : le sens, ou l'angle autour de ce gond, rad
    Vec3 decale; float pique, tourne, roule;           // l'arme pendant qu'il la recharge : l'œil se déplace d'autant, le canon se lève, tourne, elle se couche
    Pose prend, tire; int mainTire;                    // sa main gauche au chargeur ; l'une des deux à la culasse, 0 gauche, 1 droite
    float court;                                       // part du geste quand la culasse n'est pas à ramener
};
const std::map<std::string, Fiche>& fiches() {
    static const std::map<std::string, Fiche> T{
        {"fusil-assaut", {{-.37f, .365f, -.135f}, {-.31f, .2345f, 0}, 0, .037f, {"culasse", "bouton", "pastille"}, {"mag-gauche", "mag-droit", "dos-mag", "bec", "chargeur", "planchette", "serpentin"}, {},
            {0, -1, 0}, .62f, {.043f, .1378f, 0}, {-.02f, -.07f, .02f}, .24f, .10f, .42f,
            {{.038f, .062f, -.017f}, {.780f, -.145f, .609f}, {-.467f, .513f, .721f}, .092f, .044f, {.65f, .65f, .65f, .6f, .4f}}, {{-.004f, .190f, .034f}, {.15f, .20f, -.95f}, {-.95f, .3f, -.05f}, .125f, .016f, {.75f, .7f, .6f, .5f, .3f}}, 1, .76f}},
        {"fusil-sniper", {{-.45f, .35f, -.14f}, {-.42f, .216f, 0}, 0, .074f, {"nez", "culasse", "noix", "axe", "ressort", "levier", "olive"}, {"chargeur", "semelle", "plateau", "spirale"}, {"selle", "traverse", "genou-", "pied-", "sabot-", "bretelle"},
            {0, -1, 0}, 0, {0, 0, 0}, {-.02f, -.07f, .02f}, .20f, .08f, .36f,
            {{-.086f, .050f, 0}, {.75f, .05f, .66f}, {0, 1, 0}, .100f, .034f, {.45f, .45f, .45f, .45f, .5f}}, {{-.216f, .102f, .064f}, {.705f, .571f, -.420f}, {-.601f, .796f, .075f}, .105f, .030f, {.75f, .75f, .7f, .65f, .5f}}, 1, .82f}},
        {"pistolet", {{-.50f, .235f, -.115f}, {-.41f, .1425f, 0}, 0, .0165f, {"glissiere", "dents-droit", "dents-gauche", "revers", "voute", "arche", "guidon", "cran", "nez", "talus"}, {"chargeur-droit", "chargeur-gauche", "avant", "arriere", "talon", "patin", "plateau", "cartouche-"}, {"soufflet", "cuir-", "toile", "rivet-", "carte", "rabat", "bride", "fermoir", "pression"},
            {-.296f, -.955f, 0}, 0, {0, 0, 0}, {-.02f, -.02f, .01f}, .36f, .20f, .30f,
            {{-.079f, .004f, 0}, {.687f, -.077f, .722f}, {.253f, .957f, -.139f}, .095f, .032f, {.4f, .4f, .4f, .4f, .5f}}, {{-.070f, .118f, 0}, {.45f, -.10f, .89f}, {0, -1, 0}, .100f, .032f, {.7f, .7f, .7f, .65f, .5f}}, 0, .73f}},
        {"lance-roquettes", {{-.34f, .37f, -.19f}, {-.20f, .2855f, -.001f}, 0, 0, {}, {"roquette"}, {"bouclier", "anneau", "console", "berceau", "berceau-", "pivot", "ressort", "rebord-", "tete-"},
            {1, 0, 0}, 0, {0, 0, 0}, {.34f, -.06f, .05f}, .16f, .20f, .10f,
            {{-.17f, .135f, .200f}, {.920f, -.171f, .351f}, {.026f, .924f, .382f}, .090f, .034f, {.3f, .3f, .3f, .3f, .3f}}, {{-.045f, .17f, .214f}, {-.10f, .60f, .80f}, {-1, 0, 0}, .075f, .032f, {.1f, .1f, .1f, .1f, .2f}}, 0, 1}},
        {"fusil-pompe", {{-.38f, .29f, -.135f}, {-.34f, .159f, 0}, .0704f, .072f, {"pompe", "arriere", "avant", "tringle", "culasse"}, {"cartouche-6", "culot-6"}, {},
            {0, -1, 0}, 0, {0, 0, 0}, {-.02f, -.035f, -.015f}, .24f, .02f, .80f,
            {{.020f, .058f, 0}, {.45f, .25f, .86f}, {-.10f, .97f, -.20f}, .104f, .080f, {.62f, .58f, .52f, .45f, .60f}}, {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, .1f, .03f, {.5f, .5f, .5f, .5f, .5f}}, 0, 1}},
    };
    return T;
}
const std::vector<Cle> VIDE{{0, PRISE}};
// La recharge, chaque main et chaque pièce à son heure. L'heure est celle de la recharge à vide, la plus longue.
struct Recharge { std::vector<Cle> gauche, droite; float cede, sorti, revient, entre0, entre1; float tire0, tire1, lache0, lache1; };
const std::map<std::string, Recharge>& recharges() {
    static const std::map<std::string, Recharge> T{
        {"fusil-assaut", {{{0, PRISE}, {.09f, CHARGEUR}, {.56f, CHARGEUR}, {.70f, PRISE}}, {{0, PRISE}, {.64f, PRISE}, {.73f, CULASSE}, {.84f, CULASSE}, {.95f, PRISE}}, .11f, .25f, .25f, .44f, .54f, .745f, .81f, .825f, .85f}},
        {"fusil-sniper", {{{0, PRISE}, {.10f, CHARGEUR}, {.58f, CHARGEUR}, {.72f, PRISE}}, {{0, PRISE}, {.66f, PRISE}, {.74f, CULASSE}, {.92f, CULASSE}, {1, PRISE}}, .12f, .30f, .37f, .50f, .57f, .79f, .84f, .85f, .89f}},
        {"pistolet", {{{0, PRISE}, {.15f, POCHE}, {.19f, CHARGEUR}, {.54f, CHARGEUR}, {.65f, CULASSE}, {.79f, CULASSE}, {.94f, PRISE}}, VIDE, .04f, .16f, .19f, .43f, .52f, .67f, .76f, .77f, .79f}},
        {"lance-roquettes", {{{0, PRISE}, {.18f, POCHE}, {.22f, CHARGEUR}, {.62f, CHARGEUR}, {.70f, CULASSE}, {.84f, CULASSE}, {.98f, PRISE}}, VIDE, 0, .01f, .22f, .48f, .61f, 2, 3, 4, 5}},
    };
    return T;
}
}  // namespace

constexpr float VRILLE = 1.32f, PLIE = 1.12f;  // rad : l'avant-bras tourne, le poignet plie
struct Bras::Dedans {
    struct Arme { std::shared_ptr<Moule> tenue; const Fiche* f; Main15 doigts[2]; Repere prise[2]; };
    const sm::Actif& soldat; std::map<std::string, Arme> armes; const Arme* a = nullptr; std::string objet;
    Vec3 L[19]; std::vector<sm::Pose> os, menus; std::vector<int> montres; Repere arme, seg[19]; Mesure mesure;
    // Le fusil à pompe : l'arme couchée tant qu'il charge, d'où sa main gauche est partie, depuis quand.
    float couchee = 0, depuis = 1, partAvant = 0; bool montree = true; Repere derniere, depart; Main15 doigtsDer{}, doigtsDep{};
    Repere glisse[2];                                  // la culasse, le chargeur : leur déplacement dans le repère de l'arme
    bool charge = false, vide = false; int gesteAvant = -1, coups = 0;
    double horloge = 0, chemin = 0; float pas = 0, allant = 0, course = 0, choc = 0, traineC = 0, traineH = 0, lacet0 = 0, tangage0 = 0, oeil0 = 0, chute = 0, plonge = 0, plongeV = 0, mur = 0, glissade = 0; bool premier = true;
    std::array<float, 4> coude[2]{}; bool coudeSu[2] = {false, false};
    explicit Dedans(const sm::Actif& s) : soldat(s) {}

    Main15 forme(const float* k, int cote) const {
        // Les premières peaux n'ont pas de phalanges. La main suit alors le poignet d'un bloc.
        if (!soldat.doigts) return {};
        Main15 g{}; const auto &O = soldat.doigts.formes[3], &P = soldat.doigts.formes[1];
        for (int i = 0; i < 15; ++i) for (int j = 0; j < 3; ++j) { const float o = O[size_t(15 * cote + i)][j], p = P[size_t(15 * cote + i)][j]; g[size_t(i)][j] = o + (p - o) * k[i / 3]; }
        return g;
    }
    // Où est la main, dans le repère de l'arme, quand elle tient cette pièce.
    Repere poser(const Pose& p, int cote) const {
        const Vec3 f = p.doigts.Normalized(), n = (p.paume - f * f.Dot(p.paume)).Normalized(), n0 = Vec3(0, 0, cote ? -1.f : 1.f), f0 = -Vec3::sAxisY();
        Repere r; r.q = porter(f0, n0, f, n); r.p = p.point - r.q * (L[cote ? 15 : 8] + p.loin * f0 + p.haut * n0); return r;
    }
    void bras(int cote, Repere main, float dt, float hanche, bool pose);
};

Bras::Bras(const sm::Actif& s, const std::vector<const sm::Actif*>& armes) : d_(std::make_unique<Dedans>(s)) {
    auto& D = *d_; const auto corps = sm::Demarche::Corps::lire(s); for (int i = 0; i < 19; ++i) D.L[i] = corps.lien[i];
    D.os.resize(s.morceaux.size()); D.menus.resize(size_t(s.menus()));
    for (size_t i = 0; i < s.morceaux.size(); ++i) { const int p = i < 19 ? int(i) : s.morceaux[i].porteur; const auto& nom = s.pieces[size_t(s.morceaux[i].piece)].id;
        if ((p == 7 || p == 14) && nom.find("gant-") != std::string::npos) continue;  // sans le revers évasé de ses gants : de ses yeux, on regardait dedans, un trou noir
        if (p == 6 || p == 7 || p == 8 || p == 13 || p == 14 || p == 15) D.montres.push_back(int(i)); }
    auto rien = std::make_shared<sm::Prises>();
    for (auto* a : armes) {
        auto f = fiches().find(a->id); if (f == fiches().end()) continue;
        auto m = Moule::lire(s, *a, rien); if (!m) continue;
        Dedans::Arme x{m, &f->second, {}, {}};
        for (auto& p : s.postures) if (p.nom == a->id + "-joue") for (int c = 0; c < 2; ++c) if (p.mains[size_t(c)].size() == 15) std::copy_n(p.mains[size_t(c)].begin(), 15, x.doigts[c].begin());
        for (int c = 0; c < 2; ++c) x.prise[c] = m->joue.arme.inverse() * m->joue.os[c ? 15 : 8];
        // Sa main droite recule de 18 mm, le pouce un peu ouvert. why: celle de la pose en joue enfonçait trois doigts d'un centimètre dans la poignée, vue de si près
        if (a->id == "fusil-assaut" && s.doigts) { x.prise[1].p += x.prise[1].q * Vec3(0, .018f, 0); const auto& O = s.doigts.formes[3]; for (size_t i = 12; i < 15; ++i) for (int j = 0; j < 3; ++j) x.doigts[1][i][j] = O[15 + i][j] + .8f * (x.doigts[1][i][j] - O[15 + i][j]); }
        D.armes.emplace(a->id, std::move(x));
    }
}
Bras::~Bras() = default;
bool Bras::sait(const std::string& o) const { return d_->armes.count(o); }
const std::vector<sm::Pose>& Bras::os() const { return d_->os; }
const std::vector<sm::Pose>& Bras::menus() const { return d_->menus; }
const std::vector<int>& Bras::montres() const { return d_->montres; }
sm::Pose Bras::arme() const { return pose(d_->arme); }
Bras::Mesure Bras::mesure() const { return d_->mesure; }
bool Bras::porte(const std::string& id) const { auto& D = *d_; if (!D.a) return true; if (D.objet == "fusil-pompe" && !D.montree && parmi(D.a->f->chargeur, id)) return false; if (id == "roquette" && D.objet == "lance-roquettes") return D.charge; return !parmi(D.a->f->absent, id); }
sm::Pose Bras::piece(const std::string& id) const {
    auto& D = *d_; if (!D.a) return {}; if (parmi(D.a->f->culasse, id)) return pose(D.glisse[0]); if (parmi(D.a->f->chargeur, id)) return pose(D.glisse[1]); return {};
}

// Une épaule, une main : le coude et l'épaule se placent là où ni le poignet ni l'avant-bras ne forcent, au plus près de leur place naturelle.
void Bras::Dedans::bras(int cote, Repere main, float dt, float hanche, bool tenue) {
    const int b = cote ? 13 : 6, c = b + 1, h = b + 2; const float s = cote ? 1.f : -1.f, u = (L[c] - L[b]).Length(), v = (L[h] - L[c]).Length();
    const Vec3 S0 = seg[b - 1] * L[b] + Vec3(-.02f, -.06f, 0) + hanche * Vec3(-.05f, -.06f, cote ? .09f : -.02f), du = L[c] - L[b], dv = L[h] - L[c], axe = dv.Normalized(); const Repere voulu = main; Vec3 W = main * L[h];
    struct Essai { Vec3 S, K; Quat q6, q7; float vrille, x, z, plie, manque; };
    auto essai = [&](const std::array<float, 4>& y) {  // l'angle du coude autour de la ligne épaule-main, puis ce dont l'épaule s'écarte
        Essai e; e.S = S0 + Vec3(y[1], y[2], y[3]); Vec3 d = W - e.S; const float r = d.Length(), R = std::clamp(r, std::fabs(u - v) + .02f, .995f * (u + v)); e.manque = r - R; d /= std::max(r, 1e-4f);
        const float a = (R * R + u * u - v * v) / (2 * R), o = std::sqrt(std::max(0.f, u * u - a * a)); const Vec3 bas = (-Vec3::sAxisY() - d * -d.GetY()).NormalizedOr(Vec3::sAxisZ()), cotes = d.Cross(bas);  // l'angle 0 : le coude pend
        e.K = e.S + d * a + o * (std::cos(y[0]) * bas + std::sin(y[0]) * cotes); const Vec3 p = e.K - e.S, q = W - e.K, n = p.Cross(q).NormalizedOr(cotes);
        e.q6 = porter(du, Vec3::sAxisZ(), p, n); e.q7 = porter(dv, Vec3::sAxisZ(), q, n); e.plie = std::acos(std::clamp(p.Normalized().Dot(q.Normalized()), -1.f, 1.f));
        const Quat rel = (e.q7.Conjugated() * main.q).Normalized(); const float t = std::remainder(2 * std::atan2(rel.GetXYZ().Dot(axe), rel.GetW()), 2 * PI); e.vrille = t;
        e.q7 = (e.q7 * Quat::sRotation(axe, t)).Normalized(); const Quat w = (e.q7.Conjugated() * main.q).Normalized(); const Vec3 l = 2 * (w.GetW() < 0 ? -1.f : 1.f) * w.GetXYZ(); e.x = l.GetX(); e.z = l.GetZ(); return e;
    };
    auto cout = [&](const std::array<float, 4>& y) {
        const Essai e = essai(y); auto trop = [](float x, float l) { const float t = std::max(0.f, std::fabs(x) - l); return t * t; };
        return 4 * trop(e.vrille, VRILLE - .15f) + 8 * trop(e.z + .06f, .30f) + 4 * trop(e.x, PLIE - .2f) + 300 * e.manque * e.manque + 4 * trop(std::max(0.f, e.plie - 1.9f), .2f) + .02f * (e.z * e.z + e.x * e.x)
            + .16f * (1 - std::cos(y[0] - s * .55f)) + 2.5f * (y[1] * y[1] + 1.5f * y[2] * y[2] + y[3] * y[3]) + 60 * trop(std::max(0.f, y[2]), .03f);
    };
    auto& Y = coude[cote]; std::array<float, 4> y = Y; float prix;
    if (!coudeSu[cote]) { y = {s * .55f, 0, 0, 0}; prix = cout(y); for (int i = 0; i < 24; ++i) { auto z = y; z[0] = -PI + float(i) * PI / 12; if (const float k = cout(z); k < prix) prix = k, y = z; } }
    prix = cout(y); std::array<float, 4> pas{.20f, .04f, .04f, .04f};
    for (int n = 0; n < (coudeSu[cote] ? 7 : 40); ++n) { bool mieux = false; for (size_t i = 0; i < 4; ++i) for (float g : {pas[i], -pas[i]}) { auto z = y; z[i] += g; if (i) z[i] = std::clamp(z[i], -.22f, .22f); if (const float k = cout(z); k < prix - 1e-7f) { prix = k; y = z; mieux = true; break; } } if (!mieux) for (auto& p : pas) p *= .5f; }
    if (!coudeSu[cote]) Y = y, coudeSu[cote] = true; else for (size_t i = 0; i < 4; ++i) Y[i] += (i ? y[i] - Y[i] : std::remainder(y[i] - Y[i], 2 * PI)) * (1 - std::exp(-55 * dt));
    Essai e; const Vec3 prise(0, -.088f, cote ? -.032f : .032f);
    for (int tour = 0; tour < 9; ++tour) {
    e = essai(Y); if (e.manque > 1e-4f) { const Vec3 d = (W - e.S).Normalized() * (e.manque + .001f); for (size_t i = 0; i < 3; ++i) Y[i + 1] += d[JPH::uint(i)]; e = essai(Y); } 
    {   // passé ses limites, le poignet s'arrête et la main suit l'avant-bras
        const float vr = std::clamp(e.vrille, -VRILLE, VRILLE), X = std::clamp(e.x, -PLIE, PLIE), Z = std::clamp(e.z, -.48f, .345f);
        if (vr != e.vrille) e.q7 = (e.q7 * Quat::sRotation(axe, vr - e.vrille)).Normalized();
        if (vr != e.vrille || X != e.x || Z != e.z) {
            const float n = std::hypot(X, Z); const Quat q = (e.q7 * (n > 1e-5f ? Quat::sRotation(Vec3(X, 0, Z) / n, 2 * std::asin(std::min(1.f, .5f * n))) : Quat::sIdentity())).Normalized();
            main.q = q;
        }
        e.vrille = vr; e.x = X; e.z = Z;
    }
    // Une main qui ne peut pas prendre l'angle voulu garde au moins la paume sur sa prise : c'est le poignet qui se déplace.
    const Vec3 ecart = voulu * (L[h] + prise) - (e.K + e.q7 * dv + main.q * prise); const float n = ecart.Length();
    if (n < .001f || tour == 8) { if (tenue) mesure.etire = std::max(mesure.etire, n), mesure.tourne = std::max(mesure.tourne, 2 * std::acos(std::min(1.f, std::fabs((main.q.Conjugated() * voulu.q).GetW())))); break; }
    W += ecart; main.q = voulu.q;
    }
    auto place = [&](int i, Quat q, Vec3 la) { if (q.Dot(seg[i - 1].q) < 0) q = -q; seg[i] = {la - q * L[i], q}; };
    const Vec3 bout = e.K + e.q7 * dv; place(b, e.q6, e.S); place(c, e.q7, e.K); { Quat q = main.q; if (q.Dot(seg[c].q) < 0) q = -q; seg[h] = {bout - q * L[h], q}; }
    mesure.plie[cote] = e.plie; mesure.casse[cote] = std::max(std::fabs(e.x), std::fabs(e.z)); mesure.epaule[cote] = {Y[1], Y[2], Y[3]}; mesure.coude[cote] = {e.vrille, e.plie, 0}; mesure.poignet[cote] = {e.x, 0, e.z};
}

void Bras::poser(float dt, const Main& m, const Allure& l) {
    enum { Prete, Sort, Range, Recharger, Attend };
    auto& D = *d_; dt = std::clamp(dt, 1e-4f, .1f); D.mesure = {};
    if (m.objet != D.objet) { D.objet = m.objet; auto i = D.armes.find(m.objet); D.a = i == D.armes.end() ? nullptr : &i->second; D.coudeSu[0] = D.coudeSu[1] = false; D.choc = 0; D.coups = m.coups; D.couchee = 0; D.depuis = 1; D.vide = false; }
    if (!D.a) return;
    const auto& A = *D.a; const Fiche& F = *A.f;
    if (m.geste == Recharger && D.gesteAvant != Recharger) D.vide = m.balles == 0;
    const bool pompe = D.objet == "fusil-pompe", glissent = pompe && m.geste == Recharger;  // il glisse ses cartouches une à une
    D.depuis += dt; if (pompe && (glissent != (D.gesteAvant == Recharger) || (glissent && m.part < D.partAvant))) D.depart = D.derniere, D.doigtsDep = D.doigtsDer, D.depuis = 0;
    if (m.geste == Attend) D.vide = false;
    D.gesteAvant = m.geste; D.partAvant = m.part;

    // Son corps et son regard, avec un peu de retard.
    auto aller = [&](float& x, float but, float duree) { x += std::clamp(but - x, -dt / duree, dt / duree); };
    if (D.premier) D.lacet0 = l.lacet, D.tangage0 = l.tangage, D.oeil0 = l.oeil[1], D.chemin = l.chemin, D.premier = false;
    D.horloge += dt; const float t = float(D.horloge), k = doux(m.visee), calme = 1 - .9f * k;
    D.allant += ((l.auSol && !l.glisse ? std::min(1.f, l.vitesse / 4.2f) : 0) - D.allant) * (1 - std::exp(-9 * dt)); aller(D.course, l.court, .18f); aller(D.mur, l.mur, .15f); aller(D.glissade, l.glisse, .16f);
    D.pas += PI * float(l.chemin - D.chemin) / (l.tenue == Tenue::Debout ? .85f + .16f * l.vitesse : .75f); D.chemin = l.chemin;
    for (auto [x, neuf, vieux] : {std::tuple{&D.traineC, l.lacet, &D.lacet0}, {&D.traineH, l.tangage, &D.tangage0}}) { const float vite = std::clamp(std::remainder(neuf - *vieux, 2 * PI) / dt, -6.f, 6.f); *x += (vite * .012f - *x) * (1 - std::exp(-12 * dt)); *vieux = neuf; }
    { const float vy = std::clamp((l.oeil[1] - D.oeil0) / dt, -9.f, 9.f); D.oeil0 = l.oeil[1]; if (!l.auSol) D.chute = vy; else if (D.chute < -1) D.plongeV += .05f * std::max(D.chute, -8.f), D.chute = 0;
      for (int i = 0; i < 4; ++i) D.plongeV += (-170 * D.plonge - 17 * D.plongeV + (l.auSol ? 0 : -.5f * std::clamp(vy, -3.f, 3.f))) * dt / 4, D.plonge += D.plongeV * dt / 4; }
    if (m.coups != D.coups) D.choc = 1, D.coups = m.coups; else D.choc *= std::exp(-13 * dt);
    const float c = doux(D.course) * (1 - k), pas = D.allant * calme, p = m.part;

    // L'arme devant son œil.
    const bool recharge = m.geste == Recharger && !pompe; aller(D.couchee, glissent, .22f); const float q = recharge ? p * (D.vide ? 1.f : F.court) : 0, fin = D.vide ? 1.f : F.court; D.charge = recharge && q > .20f && q < .84f;
    const float g = recharge ? entre(q, 0, .12f) * (1 - entre(q, fin - .16f, fin)) : doux(D.couchee);
    float bas = doux(l.pris); if (m.geste == Range) bas = std::max(bas, p * p); else if (m.geste == Sort) bas = std::max(bas, (1 - p) * (1 - p));
    const float mur = doux(D.mur) * (1 - bas), gl = doux(D.glissade) * (1 - k);
    Vec3 oeil = F.hanche + k * (F.vise - F.hanche); float pique = F.pente * k + .003f * std::sin(1.45f * t) * calme, tourne = 0, roule = 0;
    oeil += g * F.decale; pique += g * F.pique; tourne += g * F.tourne; roule += g * F.roule;
    if (recharge) { const auto& R = recharges().at(D.objet); const float coup = creneau(q, R.entre1 - .03f, R.entre1, R.entre1, R.entre1 + .05f), tire = D.vide ? creneau(q, R.tire0, R.tire1, R.lache0, R.lache1 + .03f) : 0; oeil += Vec3(0, -.012f * coup, 0) + Vec3(.015f * tire, 0, 0); pique += .035f * coup - .03f * tire; roule -= .10f * tire; if (D.objet == "pistolet" && D.vide) { const float r = creneau(q, .55f, .65f, .79f, .91f); roule -= .45f * r; tourne -= .30f * r; pique -= .06f * r; oeil += r * Vec3(-.03f, .02f, .02f); } }
    oeil += bas * Vec3(.02f, .26f, 0); pique -= .60f * bas; roule += .20f * bas;
    oeil += mur * Vec3(.16f, .10f, -.02f); pique += .55f * mur;
    oeil += c * Vec3(.07f, .03f, .04f); tourne += .62f * c; pique -= .20f * c; roule -= .22f * c;  // en courant, en travers devant lui
    oeil += gl * Vec3(.02f, .02f, .02f); roule += .22f * gl;
    oeil += Vec3(0, (.005f + .011f * c) * (1 - std::cos(2 * D.pas)) * pas, -(.007f + .020f * c) * std::sin(D.pas) * pas); roule += .035f * c * std::sin(D.pas) * pas;  // le pas : un huit, plus ample en courant
    oeil += Vec3(0, .0035f * std::sin(1.45f * t) * calme + .35f * std::clamp(D.plonge, -.1f, .05f) * -1.f, 0);
    tourne += D.traineC * (1 - .7f * k); pique -= D.traineH * (1 - .7f * k);
    const bool verrou = D.objet == "fusil-sniper";
    oeil += Vec3(std::min(.075f, .008f + .0022f * m.monte) * D.choc, 0, 0); pique += .0032f * m.monte * D.choc * (1 - .75f * k); if (verrou && m.geste == Attend) roule += .06f * std::sin(PI * p);
    if (glissent) { const float coup = creneau(p, .70f, .86f, .90f, 1); oeil += Vec3(0, -.006f * coup, 0); pique += .02f * coup; }
    Repere W; W.q = (lacet(tourne) * tangage(pique) * roulis(roule)).Normalized(); W.p = -(tangage(F.pente * k) * oeil);

    // Ses pièces.
    const Repere poche{Vec3(.06f, -.62f, -.16f), (lacet(.3f) * tangage(-1.0f)).Normalized()};  // la main à sa ceinture, hors de l'image, vue de l'œil
    float tire = 0, leve = 0; Repere chargeur; const Pose* PC = &F.prend; Pose pince = F.prend; if (pompe) pince.point -= .080f * F.prend.paume.Cross(F.prend.doigts).Normalized();  // la cartouche dépasse entre le pouce et l'index
    const Repere surChargeur = D.poser(pince, 0);
    const Repere aCeinture = W.inverse() * Repere{poche.p - poche.q * D.L[8], poche.q};
    if (recharge) {
        const auto& R = recharges().at(D.objet);
        if (D.objet == "lance-roquettes") {  // par l'avant du tube
            const float dedans = .68f * entre(q, R.entre0, R.entre1) + .32f * entre(q, .71f, .81f); Repere pres, sous; pres.p = Vec3(.2635f + .74f - .47f * dedans, 0, -.214f); sous.q = lacet(-.35f) * tangage(.25f); sous.p = Vec3(.2635f + .62f, -.36f, -.214f - .20f) ;
            chargeur = q < .36f ? mele(aCeinture * surChargeur.inverse(), sous, entre(q, R.revient, .36f)) : mele(sous, pres, entre(q, .36f, R.entre0));
        } else {
            const float cede = q < R.entre0 ? entre(q, R.cede, R.cede + .07f) : 1 - entre(q, R.entre0, R.entre1); Repere sorti;
            if (F.bascule > 0) sorti = autour(tangage(F.bascule * cede), F.gond); else sorti.p = F.sort * (.055f * cede);
            const Repere loin = aCeinture * surChargeur.inverse(); const float x = q < .5f * (R.sorti + R.revient) ? entre(q, R.cede + .06f, R.sorti) : 1 - entre(q, R.revient, R.entre0);
            chargeur = sorti; if (x > 0) { chargeur = mele(sorti, loin, x); chargeur.p += F.sort * (.10f * std::sin(PI * x)); }
            if (D.objet == "pistolet" && q < .5f * (R.sorti + R.revient)) { const float s = std::max(0.f, q - R.cede) * 1.9f; chargeur = {F.sort * (4.9f * s * s), Quat::sIdentity()}; }  // celui-là tombe tout seul
        }
        if (D.vide) { tire = creneau(q, R.tire0, R.tire1, R.lache0, R.lache1); if (verrou) leve = creneau(q, R.tire0 - .05f, R.tire0, R.lache1, R.lache1 + .03f); if (D.objet == "pistolet") tire = 1 - entre(q, R.lache0, R.lache1); }
    } else if (m.geste == Attend) {
        if (verrou) leve = creneau(p, .22f, .34f, .72f, .84f), tire = creneau(p, .34f, .48f, .54f, .72f); else if (pompe) tire = creneau(p, .24f, .42f, .47f, .66f); else tire = creneau(p, 0, .15f, .25f, .75f);
    } else if (D.objet == "pistolet" && m.balles == 0 && m.geste == Prete) tire = 1;  // vide, elle reste ouverte
    else if (pompe && m.geste == Prete && D.vide) { tire = creneau(D.depuis, .24f, .36f, .40f, .54f); if (D.depuis > .6f) D.vide = false; }  // la première cartouche monte dans le canon
    { Repere r = verrou ? autour(roulis(-1.16f * leve), Vec3(0, .15f, 0)) : Repere{}; r.p -= F.course * tire * (pompe ? Vec3(.997f, -.0774f, 0) : Vec3::sAxisX()); D.glisse[0] = r; } D.glisse[1] = chargeur;
    D.montree = true; Repere cartouche;  // la cartouche, comptée depuis sa place au bout du tube
    if (glissent) {
        const Repere poche2{Vec3(.17f, -.40f, -.15f), (lacet(.3f) * tangage(-.5f)).Normalized()}, prise = W.inverse() * Repere{poche2.p - poche2.q * D.L[8], poche2.q} * surChargeur.inverse();
        Repere dessous; dessous.q = tangage(.22f); dessous.p = Vec3(-.075f, -.040f, 0) + F.prend.point - dessous.q * F.prend.point;
        cartouche = p < .74f ? mele(prise, dessous, entre(p, .34f, .74f)) : mele(dessous, Repere{}, entre(p, .76f, .92f)); D.montree = p > .30f && p < .93f;
        const Vec3 rangee(-.2945f, .0752f, .0375f); Repere tube; tube.q = tangage(1.426f); tube.p = F.prend.point - tube.q * rangee; D.glisse[1] = cartouche * tube;
    }

    // Où sont ses mains, dans le repère de l'arme, et comment sont ses doigts.
    bool tenues[2] = {true, true};
    auto main = [&](int cote, const std::vector<Cle>& cles, float x, Main15& doigts) {
        auto lieu = [&](Endroit o, Repere& r, Main15& d) {
            if (o == CHARGEUR) r = chargeur * surChargeur, d = D.forme(PC->ferme, cote);
            else if (o == CULASSE) { r = D.poser(F.tire, cote); if (D.objet == "lance-roquettes") r = chargeur * r; else if (verrou) { const Vec3 au = F.tire.point; const Quat a = roulis(-.55f * leve); Repere s; s.q = (a * r.q).Normalized(); s.p = D.glisse[0] * au - a * (au - r.p); r = s; } else r = D.glisse[0] * r; d = D.forme(F.tire.ferme, cote); }
            else if (o == POCHE) { const float f[5] = {.4f, .4f, .4f, .4f, .4f}; r = aCeinture; d = D.forme(f, cote); }
            else { r = A.prise[cote]; if (pompe && !cote) r = D.glisse[0] * r; d = A.doigts[cote]; }
        };
        size_t i = 0; while (i + 1 < cles.size() && cles[i + 1].t <= x) ++i;
        Repere r; lieu(cles[i].lieu, r, doigts); if (i + 1 >= cles.size() || cles[i + 1].lieu == cles[i].lieu) { tenues[cote] = cles[i].lieu != POCHE; return r; }
        tenues[cote] = false;
        Repere s; Main15 e; lieu(cles[i + 1].lieu, s, e); const float w = doux((x - cles[i].t) / (cles[i + 1].t - cles[i].t)), arc = std::sin(PI * w);
        const float ouvre[5] = {.15f, .15f, .15f, .15f, .1f}; const Main15 o = D.forme(ouvre, cote);
        for (size_t n = 0; n < 15; ++n) for (int j = 0; j < 3; ++j) { const float z = doigts[n][j] + (e[n][j] - doigts[n][j]) * w; doigts[n][j] = z + (o[n][j] - z) * .85f * arc; }  // ils s'ouvrent pour lâcher et reprendre
        const Vec3 pa = r * D.L[cote ? 15 : 8], pb = s * D.L[cote ? 15 : 8]; r = mele(r, s, w); const Vec3 ecarte = cote ? Vec3(0, -.01f, .05f) : Vec3(0, -.035f, -.04f);
        r.p = pa + w * (pb - pa) + arc * std::min(1.f, (pb - pa).Length() / .15f) * ecarte - r.q * D.L[cote ? 15 : 8]; return r;
    };
    static const std::vector<Cle> sort{{0, POCHE}, {.20f, POCHE}, {.72f, PRISE}}, verrouille{{0, PRISE}, {.08f, PRISE}, {.22f, CULASSE}, {.84f, CULASSE}, {.98f, PRISE}};
    const std::vector<Cle>*G = &VIDE, *P = &VIDE; float x = 0;
    if (recharge) { const auto& R = recharges().at(D.objet); x = q; G = &R.gauche; if (D.vide) P = &R.droite; }
    else if (m.geste == Sort) x = p, G = &sort; else if (m.geste == Attend && verrou) x = p, P = &verrouille;
    std::vector<Cle> sans; if (recharge && !D.vide && F.mainTire == 0) { for (auto& e : *G) if (e.lieu != CULASSE) sans.push_back(e); sans.back().t = fin - .04f; G = &sans; }
    Main15 doigts[2]; Repere mains[2] = {main(0, *G, x, doigts[0]), main(1, *P, x, doigts[1])};

    if (pompe) {
        if (glissent) { mains[0] = cartouche * surChargeur; doigts[0] = D.forme(F.prend.ferme, 0); tenues[0] = p > .76f; }
        const float duree = glissent ? .34f * .55f : .22f, w = doux(D.depuis / duree);
        if (w < 1) { tenues[0] = false; const Vec3 l = D.L[8], a = D.depart * l, b = mains[0] * l; mains[0] = mele(D.depart, mains[0], w); mains[0].p = a + w * (b - a) + std::sin(PI * w) * Vec3(0, -.03f, -.02f) - mains[0].q * l; for (size_t n = 0; n < 15; ++n) for (int j = 0; j < 3; ++j) doigts[0][n][j] = D.doigtsDep[n][j] + w * (doigts[0][n][j] - D.doigtsDep[n][j]); }
        D.derniere = mains[0]; D.doigtsDer = doigts[0];
    }

    // Son corps : celui du tireur en joue, l'œil à sa place ; debout, ses épaules descendent.
    Repere corps; corps.q = tangage(F.pente); corps.p = -(corps.q * F.vise); const Repere C = corps * A.tenue->joue.arme.inverse();
    for (int i = 0; i < 19; ++i) D.seg[i] = C * A.tenue->joue.os[size_t(i)];
    for (int e = 0; e < 2; ++e) D.bras(e, W * mains[e], dt, 1 - k, tenues[e]);

    // Et tout dans le monde.
    Repere E; { const float cy = std::cos(l.lacet), sy = std::sin(l.lacet), ct = std::cos(l.tangage), st = std::sin(l.tangage); E.q = (base(Vec3(sy * ct, st, -cy * ct), Vec3(-sy * st, ct, cy * st)) * roulis(l.roulis)).Normalized(); E.p = vec(l.oeil); }
    D.arme = E * W; for (auto& s : D.seg) s = E * s;
    for (size_t i = 0; i < D.os.size(); ++i) { const int b = i < 19 ? int(i) : D.soldat.morceaux[i].porteur; D.os[i] = pose(D.seg[b >= 0 && b < 19 ? b : 2]); }
    size_t n = 0; if (D.soldat.doigts) for (int e = 0; e < 2; ++e) { Repere avant; for (int j = 0; j < 15; ++j, ++n) { const Vec3 r = vec(doigts[e][size_t(j)]), au = vec(D.soldat.doigts.pivots[n]); const float a = r.Length(); avant = (j % 3 ? avant : D.seg[e ? 15 : 8]) * autour(a > 1e-6f ? Quat::sRotation(r / a, a) : Quat::sIdentity(), au); D.menus[n] = pose(avant); } }
    for (auto& r : D.soldat.revers) if (n < D.menus.size()) D.menus[n++] = pose(D.seg[r.porteur]);
}
}  // namespace ep
