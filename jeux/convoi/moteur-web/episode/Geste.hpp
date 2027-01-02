#pragma once
// Le geste d'un soldat : où sont ses dix-neuf segments et son arme, à chaque instant, tant que rien ne le touche.
// Ses jambes et son bassin viennent de vrais humains captés (noyau/Demarche) ; son buste, sa tête et ses bras portent l'arme, l'épaulent et suivent ce qu'il vise.
#include "../noyau/Demarche.hpp"
#include "Noyau.hpp"
#include <array>
#include <functional>
#include <vector>

namespace ep {
using JPH::Quat; using JPH::Vec3;
struct Repere {  // une place dans l'espace
    Vec3 p = Vec3::sZero(); Quat q = Quat::sIdentity();
    Repere operator*(const Repere& o) const { return {p + q * o.p, (q * o.q).Normalized()}; }
    Vec3 operator*(Vec3 v) const { return p + q * v; }
    Repere inverse() const { const Quat c = q.Conjugated(); return {c * -p, c}; }
};
Repere repere(const sm::Pose&); sm::Pose pose(const Repere&);
Repere mele(const Repere&, const Repere&, float);

// Ce qui ne change pas : son corps, ses mouvements, et comment il tient cette arme.
struct Moule {
    static constexpr int N = 19;
    struct Prise { std::array<Repere, N> os; Repere arme; };  // une posture de sa fiche, l'arme en main
    std::shared_ptr<const sm::Prises> prises;
    sm::Demarche::Corps corps;
    Prise repos, joue;
    std::array<Repere, N> couche, volant, passager;            // à plat ventre l'arme en joue ; assis dans la cabine d'un camion, dans le repère du camion
    Repere armeCouche; bool allonge = false, assis = false;    // ce que sa fiche sait
    Vec3 chargeur = Vec3::sZero(), bouche = Vec3::sZero(), axe = Vec3::sAxisX(), crosse = Vec3::sZero();  // de l'arme, dans son repère
    float semelle = 0;                                         // m : l'épaisseur de ses chaussures sous le pied de sa fiche
    static std::shared_ptr<Moule> lire(const sm::Actif& soldat, const sm::Actif& arme, std::shared_ptr<const sm::Prises>);
};

// Une grandeur qui rejoint sa cible sans saut ni dépassement.
struct Ressort {
    float x = 0, v = 0;
    void vers(float but, float w, float dt, float vmax = 1e9f);
    void angle(float but, float w, float dt, float vmax = 1e9f);
};

// Le bas du corps décidé autrement que par la marche : ses hanches, son dos, ses pieds.
struct Attitude { Vec3 hanches = Vec3::sZero(); Quat bassin = Quat::sIdentity(), buste = Quat::sIdentity(), tete = Quat::sIdentity(); Vec3 cheville[2] = {Vec3::sZero(), Vec3::sZero()}; Quat pied[2] = {Quat::sIdentity(), Quat::sIdentity()}; };
std::array<Repere, 19> dresser(const Moule&, const Attitude&);  // ses bras suivent son dos

struct Guide;  // Soldats.hpp
class Geste {
public:
    using Relief = std::function<float(float, float)>;              // la hauteur du sol, m
    void commencer(std::shared_ptr<const Moule>, const std::array<Repere, 19>& la, float cap, const Relief* = nullptr);  // le relief vit plus longtemps que lui ; nul ou vide : y = 0
    // Ce qu'il contourne : des boîtes debout au sol, qui vivent plus longtemps que lui.
    struct Caisse { Vec3 centre, long_; float a, b; };              // le sens de sa longueur ; ses demi-côtés, m
    void contourner(const std::vector<Caisse>* l) { caisses_ = l; }
    void guider(const Guide* g) { guide_ = g; }                     // tout ce qui l'arrête, décor et objets posés, vit plus longtemps que lui ; nul : les seules boîtes ci-dessus
    void murs(const sm::Decor* d) { murs_ = d; }                    // les pierres, qui vivent plus longtemps que lui ; nul : aucune
    // Ce qu'on lui demande.
    void aller(Vec3 ou, float vite) { if (!va_ || (ou - but_).LengthSq() > 1) mieux_ = 1e9f, depuis_ = temps_, detour_ = 0; but_ = ou; vite_ = vite; va_ = true; }
    void arreter() { va_ = false; }
    void regarder(const Vec3* ou) { if (ou) oeil_ = *ou; regarde_ = ou; }
    void viser(const Vec3* ou);                                     // redonné souvent, un point qui bouge est suivi sans retard
    enum class Humeur { Combat, Calme, Recherche };                // Calme : l'arme pend un peu, ses yeux vont et viennent ; Recherche : crosse à l'épaule, canon bas, il fouille des yeux
    void humeur(Humeur h) { if (h != humeur_) humeur_ = h, coupOeil_ = temps_ + .3f * hasard(); }
    void hausse(double haut, double cote) { haut_ = float(haut); cote_ = float(cote); }
    void recharger() { if (!recharge()) charge_ = 0; }
    bool recharge() const { return charge_ < 1; }                  // sa main est au chargeur
    void reculer(float force) { recul_.v += 18 * force; }          // le coup est parti
    void sursauter(Vec3 elan, int segment = 19);                   // touché sans être abattu : un instant, son arme descend, il se replie, sa main touchée revient contre lui
    void boiter(int cote) { boite_ = cote; }                       // une jambe touchée, 0 la gauche, 1 la droite : il continue, sans s'appuyer dessus longtemps
    enum class Bas { Debout, Genou, Ventre };
    void baisser(Bas b) { bas_ = b; }
    void avancer(float dt);
    void debarquer();
    void lacher(int segment, Vec3 elan);                            // touché à mort : ses muscles n'ont plus rien, à partir de là où on l'a atteint
    bool flancher(float dt);                                        // ses genoux plient sous lui ; faux : au monde de finir sa chute
    void perdre(int segment, Vec3 elan);                            // un bras arraché, à partir de ce segment
    bool souffrir(float dt);                                        // il recule, tombe à genoux, verse ; faux : au monde de finir
    static bool agoniser(int perdu, float t, int m, Quat& vers, float& part);  // au sol depuis `t` s : ce que vise l'articulation du segment `m` avec son père ; faux : c'est fini
    void incarner(const std::array<Repere, 19>& os, const Repere& cale, float prise, float dt, Vec3 appui = Vec3::sZero(), float tient = 0);  // à bord, ou il en descend : son corps est donné ; `prise`, 0 : l'arme est calée là, ses mains sont ailleurs ; 1 : il la tient devant lui
    // Ce qu'il fait.
    const std::array<Repere, 19>& os() const { return os_; }
    const Repere& arme() const { return arme_; }
    sm::Simulation::Mene mene() const;
    bool pret() const { return vise_ && mal_ > .9f && leve_ > .98f && baisse_.x < .02f && ecart_ < std::max(.004f, .15f / std::max(1.f, (cible_ - yeux()).Length())) && !recharge() && (genou_ <= 0 || genou_ >= 1) && (ventre_ <= 0 || ventre_ >= 1); }
    bool va() const { return va_; }
    float vitesse() const { return allure_; }
    float cap() const { return demarche_.cap(); }
    const char* prise() const { return demarche_.prise(); }
    Vec3 pieds() const { const Vec3 p = demarche_.racine(); return p + Vec3(0, terre(p), 0); }
    Vec3 yeux() const { return os_[4] * Vec3(.10f, 1.655f, 0); }
    Vec3 regard() const { return os_[4].q * Vec3::sAxisX(); }
    float etire() const { return etire_; }                          // m, ce que ses mains ont manqué de l'arme, au pire depuis le début

private:
    std::shared_ptr<const Moule> m_;
    sm::Demarche demarche_;
    sm::PoseAllure base_;
    std::array<Repere, 19> os_;
    Repere arme_;
    Vec3 but_ = Vec3::sZero(), oeil_ = Vec3::sZero(), cible_ = Vec3::sZero(), avant_ = Vec3::sZero();
    float vite_ = 0, haut_ = 0, cote_ = 0, allure_ = 0, ecart_ = 9, etire_ = 0, temps_ = 0;
    bool va_ = false, regarde_ = false, vise_ = false, tourne_ = false, devant_ = true;
    int boite_ = -1; Ressort penche_;
    Ressort az_, site_, tete_, nez_, buste_, recul_, mou_[3], secousse_[2];
    float leve_ = 0, face_ = 0, garde_ = 0, garde0_ = 0, charge_ = 1, genou_ = 0, ventre_ = 0;  // les pieds écartés du tireur, un genou à terre, à plat ventre : 0 à 1
    struct Pas { Vec3 p = Vec3::sZero(); float az = 0; Vec3 p0 = Vec3::sZero(); float az0 = 0, t = 1, du = 0; } pas_[2];  // où chaque pied est posé, en garde ou à genoux ; et le pas qu'il fait
    float coude_[2] = {}; Vec3 tournait_[2] = {Vec3::sZero(), Vec3::sZero()};                                          // à plat ventre, de combien ses coudes s'écartent pour rester sur la terre
    float mal_ = 9; int ouMal_ = 19;                                 // s depuis qu'il a été touché, et où
    Bas bas_ = Bas::Debout; bool donne_ = false; float prise_ = 1, tient_ = 0; Vec3 appui_ = Vec3::sZero(); Repere cale_;  // `donne_` : son corps est donné
    struct Chute { float t = 0, duree = 0, cede = 0, penche = 0, roule = 0; int faible = -1; Vec3 v = Vec3::sZero(); std::array<Repere, 19> os; Repere arme; } chute_;
    struct Perte { float t = -1, tient = 0, reste = 0, cap = 0, face = 0; int segment = -1; bool cote = false, bas = false, pose = false; Vec3 v = Vec3::sZero(), pied[2] = {Vec3::sZero(), Vec3::sZero()}; Quat tourne[2] = {Quat::sIdentity(), Quat::sIdentity()}; Repere bassin; std::array<Repere, 19> os; } perte_;
    // Le sol : ce qu'il ne monte ni ne descend, il le contourne.
    const Relief* relief_ = nullptr; Ressort courbe_; Quat incl_ = Quat::sIdentity(); float detour_ = 0, mieux_ = 1e9f, depuis_ = 0;
    float terre(Vec3 p) const { return relief_ ? (*relief_)(p.GetX(), p.GetZ()) : 0; }
    float monte(Vec3 p, Vec3 d, float l) const { return relief_ ? (terre(p + l * d) - terre(p - l * d)) / (2 * l) : 0; }  // la pente dans cette direction
    Quat plan(Vec3 p) const { return relief_ ? Quat::sFromTo(Vec3::sAxisY(), Vec3(-monte(p, Vec3::sAxisX(), .12f), 1, -monte(p, Vec3::sAxisZ(), .12f)).Normalized()) : Quat::sIdentity(); }
    Vec3 poser(Vec3 p, Quat plan) const { const Vec3 b(p.GetX(), 0, p.GetZ()); return relief_ ? b + Vec3(0, terre(b), 0) + plan * Vec3(0, p.GetY(), 0) : p; }  // un point donné au-dessus d'un sol plat
    Humeur humeur_ = Humeur::Combat; float coupOeil_ = 0, oeilAz_ = 0, oeilSi_ = 0; Ressort balaie_[2], baisse_, pend_; uint32_t alea_ = 1;  // où ses yeux vont, jusqu'à quand ; le canon baissé ; l'arme qui pend
    float hasard() { alea_ = alea_ * 1664525u + 1013904223u; return float(alea_ >> 12) / float(1 << 20); }
    void balayer(float dt);
    bool passer(Vec3 ici, Vec3& vers, float& v);
    const std::vector<Caisse>* caisses_ = nullptr; float tour_ = 0;
    const sm::Decor* murs_ = nullptr; float retrait_ = 0, recule_ = 0, biais_ = 0, vuAz_ = 0, vuT_ = -9; bool place_ = true;  // à plat ventre, m : de combien il est en arrière, et devrait l'être ; de combien il est de travers, rad ; quand il l’a cherché et tourné vers où ; faux : pas la place de s’allonger
    float retrait(Vec3 milieu, Quat A) const;                       // le moins qui le garde hors des pierres, son milieu étant là ; négatif : rien n'y suffit
    Vec3 dehors(Vec3 p, float marge) const;                         // hors de toute caisse, au plus près
    void longer(Vec3 ici, Vec3 but, Vec3& vers);
    const Guide* guide_ = nullptr; Vec3 par_ = Vec3::sZero(), pour_ = Vec3::sZero(); float resteA_ = 0, tGuide_ = -9;  // le point à rejoindre d'abord, pour aller où, m qu'il restait alors, et quand il l'a su
    float suivre(Vec3 ici, Vec3& vers);                             // vers ce point ; m qui restent, négatif : il ne peut pas s'approcher davantage
    Vec3 cible0_ = Vec3::sZero(), suit_ = Vec3::sZero(), elan_ = Vec3::sZero(); float tCible_ = -9;  // ce qu'il vise : où c'était, à quelle vitesse cela va ; et la sienne
    void abaisser(float dt, bool epaule, float azVise, float danger);
    void haut(float dt, bool epaule, Vec3 dv, Vec3 dr);
    void jambe(int cuisse, Vec3 cheville, Quat pied, Vec3 devant);
    void semelle(int pied);
    void placer(int m, Quat q);                                     // d'après son père
    void bras(int epaule, const Repere& main, float w, Vec3 coude = Vec3::sZero());  // coude : vers où il s'écarte, dans le repère du buste ; sa longueur, de combien il peut tourner ce coup-ci (rad)
};
}  // namespace ep
