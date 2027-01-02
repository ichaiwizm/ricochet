#pragma once
// L'herbe vivante. Le sol est découpé en cases d'un centimètre ; chacune sait de combien et vers où ses brins penchent.
// Une case est une petite tige souple : poussée, elle plie ; lâchée, elle se relève ; écrasée fort, elle garde le pli.
// Rien ici ne connaît l'image : les brins dessinés lisent ces cases.
#include "Vent.hpp"
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <unordered_map>
#include <vector>

namespace sm {

// Le dessous d'un objet, vu du sol : n × m colonnes, la hauteur du premier point rencontré.
struct Dessous {
    static constexpr int MAX = 8;
    float x0, z0, dx, dz;      // coin et pas des colonnes, m
    int n, m;
    int bandes = 1, bande = 0;  // un houppier couché se pose en plusieurs lectures : une bande de huit cases sur `bandes` à chacune
    bool feuillage = false;     // un houppier : ses cases se rangent par bandes, et l'herbe qu'il tient ne se calcule plus tant qu'il ne bouge pas
    bool passe(int j) const { return bandes > 1 && ((j >> 3) + bande) % bandes != 0; }  // pas cette fois
    float y[MAX * MAX];        // 1e9 : rien au-dessus
    float sommet;              // le haut de l'objet : l'herbe plus haute se referme sans le toucher
    V3 centre, vitesse, tour;  // m, m/s, rad/s
    float masse, chute = 0;  // kg ; pesanteur déjà comptée dans `vitesse`, m/s2
    bool coucher = true;       // faux : l'herbe retient l'objet, mais reste couchée comme au passage d'avant
};
struct Poussee { V3 force{0, 0, 0}, point{0, 0, 0}, couple{0, 0, 0}; };

class Herbe {
public:
    static constexpr float CASE = .01f;
    static constexpr int COTE = 32, FENETRE = 16;  // cases par dalle ; dalles lues autour du regard
    // Un brin fin de gazon. Souplesse et épaisseur : estimations, aucune mesure sûre trouvée.
    static constexpr float EPAISSEUR = 1.0e-4f, RIGIDITE = 3e8f, MASSE_VOL = 700, AMORTI = .25f;
    static constexpr float RETOUR = 1.5f;   // s, la part du pli qui s'efface (estimation)
    static constexpr float FROTTE = .55f;  // gazon, 0,5 à 0,6
    static constexpr float TENUE = 175;     // Pa pour coucher l'herbe : réglé sur le ballon qui roule 4 à 8 m sur gazon (essai FIFA 03)

    static constexpr size_t FILMS = 20000;  // images de dalles gardées avant d'alléger les anciennes : 40 Mo
    static constexpr int FOULE = 1000;      // dalles qui balancent à la fois ; au-delà, 60 images par seconde pour toutes

    Herbe(); ~Herbe();
    void hauteur(float h) { attendre(); h_ = h; vider(); }
    float hauteur() const { return h_; }
    bool pousse() const { return h_ > 0; }
    void vider();
    bool calme() const { attendre(); return actives_ == 0 && attente_ == 0 && heure_ >= repos_ && !regardee_; }

    // Le temps passe dans cet ordre : liberer, presser pour chaque objet qui bouge, avancer.
    void liberer(const std::function<bool(uint32_t)>& pose);  // `pose` : cet objet dort encore à sa place
    bool tient(uint32_t cle) const { attendre(); return appuis_.count(cle); }
    Poussee presser(uint32_t cle, const Dessous&, double dt);  // `sentir`, puis `coucher` si l'objet couche ses brins
    Poussee sentir(const Dessous&, double dt) const;
    // Ce qui change sous lui depuis la fois d'avant. q : la part de leur hauteur qu'il leur laisse ; `quittees` : bande et rang, dans ce qu'il couchait déjà, des cases qu'il ne couche plus ou plus pareil.
    struct Plis { bool touche = false; float pression = 0; struct Case { int i, j; float q, dx, dz; }; std::vector<Case> cases; std::vector<std::pair<int, uint32_t>> quittees; bool feuillage = false; };
    Plis plier(uint32_t cle, const Dessous&, double dt) const;
    void coucher(const std::vector<std::pair<uint32_t, const Plis*>>&);  // tous ceux d'un même pas ensemble
    void souffler(V3 p, float energie, double t);             // J ; l'onde s'éloigne à la vitesse du son
    void fremir(V3 a, V3 b, float vitesse, float calibre);    // une balle passe de a à b
    void roussir(V3 p, float rayon, float part);
    // `aide` : sur un autre cœur, pendant que la physique continue ; tout ce qui lit l'herbe attend alors qu'il ait fini, le résultat est donc le même que sur un seul.
    void avancer(double t, double dt, bool aide = false);
    void enregistrer(double t);
    void oublierAvant(double t);
    size_t octets() const;

    // Pli de l'herbe à l'heure t : (x, z, roussi, 0), de -32767 à 32767. |pli| = 1 : couchée à plat.
    // `etats` garde ce que `cases` contient déjà ; seules les dalles qui ont changé sont réécrites. Rend leur nombre.
    struct Lecture { std::vector<int16_t> cases = std::vector<int16_t>(size_t(COTE) * COTE * FENETRE * FENETRE * 4); std::vector<uint64_t> etats = std::vector<uint64_t>(FENETRE * FENETRE, 0); int x0 = 0, z0 = 0; };
    void fenetre(V3 centre, int& x0, int& z0) const;          // première dalle de la fenêtre
    int lire(double t, int x0, int z0, int16_t* cases, uint64_t* etats) const;
    std::array<float, 2> pli(V3 p, double t) const;           // en un point, sans le vent
    float pliVent(float vitesse) const;                       // ce que ce vent, au sommet des brins, les fait pencher
    float frequence() const;

private:
    static constexpr size_t SEUL = 8;  // dalles suivies en dessous desquelles réveiller un autre cœur coûte plus que le calcul (estimation)
    struct Tache { double t, dt; };    // dt < 0 : enregistrer
    struct Aide; std::unique_ptr<Aide> aide_;
    void attendre() const; void faire(const Tache&); void balancerTout(double t, double dt); void garderTout(double t);
    // Champ par champ, pas case par case : quatre cases voisines avancent dans la même instruction.
    struct alignas(16) Cases {
        static constexpr int N = COTE * COTE;
        float b[2][N]{}, v[2][N]{}, souple[2][N]{}, garde[2][N]{}, plafond[N], charge[N]{}, dir[2][N]{}, roussi[N]{};
        // why: un éclat qui file dans l'herbe n'y touche qu'une rangée de brins par dalle, et mille dalles se calculaient en entier derrière lui. Un paquet de quatre cases hors de `touchees` est droit et immobile.
        uint64_t touchees[N / 256]{};
        // why: sous un houppier couché, trois cent mille brins à plat se recalculaient à chaque pas pour ne pas bouger. Un paquet de `posees` est tout entier tenu : il ne se calcule plus jusqu'à ce qu'on y touche. Seules les dalles d'un houppier (`dort`) en ont.
        uint64_t posees[N / 256]{}; bool dort = false;
        void toucher(int n) { touchees[n / 256] |= uint64_t(1) << (n / 4 % 64); relever(n); }
        void relever(int n) { posees[n / 256] &= ~(uint64_t(1) << (n / 4 % 64)); }
        void poser(int n) { posees[n / 256] |= uint64_t(1) << (n / 4 % 64); }
        bool posee(int n) const { return posees[n / 256] >> (n / 4 % 64) & 1; }
        template <class F> void parPaquet(const F& f) const { for (int k = 0; k < N / 256; ++k) for (uint64_t m = touchees[k]; m; m &= m - 1) f(k * 256 + 4 * std::countr_zero(m)); }
        Cases() { std::fill(plafond, plafond + N, 1.f); }
    };
    // why: une grosse explosion en garde des centaines de milliers. Un octet par sens, à l'échelle du plus grand pli de la dalle : quatre fois moins de place, au pire un demi-centième de pli d'écart, qui ne se voit pas.
    struct Film {
        int8_t pli[COTE * COTE * 2]{}; float echelle = 0; std::unique_ptr<uint8_t[]> roussi;  // le roussi n'est là que si l'herbe en a
        const uint64_t numero = ++dernier; static inline std::atomic<uint64_t> dernier = 0;  // why: jamais deux fois le même, même d'un monde à l'autre ; une adresse, elle, resservirait après un effacement
        void ecrire(const Cases&, const float (&plis)[2][COTE * COTE], const float* brule);  // les plis hors de `touchees` sont nuls ; COTE² parts brûlées ou rien
        float de(int i, int sens) const { return pli[i * 2 + sens] * echelle; }
        void ligne(int j, int16_t* q) const;                 // une rangée, au format de `lire`
        float ecart(const Cases&, const Film&) const;        // le plus grand, roussi compris
    };
    struct Vue { double t; std::shared_ptr<const Film> f, souple; };  // `souple` : la part du pli qui s'efface toute seule après t, sans autre image
    static float efface(const Vue& v, double t) { return v.souple ? float(std::exp(-(t - v.t) / RETOUR)) : 0; }
    struct Dalle { int x, z; bool active = false, vive = false, lente = false, suivie = false, lachee = false, douce = false; float retard = 0; int pas = 0; double depuis = 0, duree = 0; double ecrit = -1; std::unique_ptr<Cases> c; std::vector<Vue> vues; };
    struct Onde { V3 p; float volume; double t; float fin = 0; bool passee = false; };  // fin : m, là où elle ne plie plus rien de visible
    struct Pas { double t, dt; };
    std::vector<Pas> pas_;  // les pas faits pendant qu'une onde passe et que l'herbe balance derrière elle : de quoi rejouer une dalle plus tard
    double repos_ = 0;
    bool onder(const Onde&, double t, double dt, Dalle&, double heure) const;
    std::pair<float, float> portee(const Onde&, const Dalle&) const;
    bool soufflee(const Dalle&) const;
    size_t rejouer(Dalle&) const;           // une dalle neuve, depuis la première onde ; rend ses images
    void inscrire(Dalle&, size_t films) const;
    void montrer(int x0, int z0, int cote) const;
    static int rang(const Dalle&, int i, int j);
    template <class F> void couvrir(const Dessous&, const F&) const;
    void balancer(Dalle&, float dt, double heure) const;
    bool doitGarder(const Dalle&, double t, bool foule) const;
    int garder(Dalle&, double t) const;
    void alleger(double t);
    mutable size_t films_ = 0; size_t seuil_ = FILMS;
    // why: une explosion touche des milliers de dalles, de 57 Ko chacune ; celle qui ne balance plus rend ses cases, sa dernière image les contient déjà
    void rendre(Dalle&) const;
    void reprendre(Dalle&) const;
    void eveiller(Dalle& d) { reprendre(d); d.douce = false; if (!d.suivie) { d.suivie = true; suivies_.push_back(&d); } if (!d.active) { d.active = true; ++actives_; } if (d.lente) relever(d, heure_); }
    mutable std::vector<Dalle*> suivies_;  // celles qui balancent ou dont une image reste à garder : on ne parcourt qu'elles
    struct Attente { double fin; Dalle* d; double depuis; bool operator<(const Attente& o) const { return fin != o.fin ? fin > o.fin : d->x != o.d->x ? d->x > o.d->x : d->z > o.d->z; } };
    mutable std::priority_queue<Attente> lentes_;  // celles qui se redressent seules, la première finie devant
    double heure_ = 0, oublie_ = 0; unsigned tour_ = 0;
    static void eteindre(Dalle& d) { d.active = d.lente = false; d.pas = 0; }  // `avancer` la décompte ; l'état final est gardé à l'enregistrement qui suit
    void laisser(Dalle&, double heure) const;  // une dalle que rien ne touche plus se redresse seule : plus aucun calcul jusqu'à ce qu'on y repasse
    void relever(Dalle&, double heure) const;  // rattrape ce temps d'un coup
    Dalle& dalle(int x, int z);
    int en(int i, int j, Dalle*& d);  // la dalle de cette case, éveillée, et son rang dedans
    float h_ = 0; mutable int actives_ = 0; int attente_ = 0;  // attente_ : dalles arrêtées dont la dernière image reste à garder
    mutable std::unordered_map<int64_t, std::unique_ptr<Dalle>> dalles_;  // regarder une dalle peut la faire naître (`montrer`)
    mutable std::vector<Dalle*> toutes_;  // les mêmes, dans l'ordre où elles sont nées
    Dalle& naitre(int x, int z) const; void oublier(Dalle&) const; void menage();
    size_t menage_ = 0;                   // dalles déjà débarrassées de ce qui précède `oublie_`
    struct Appui { Dalle* d; int n; float plafond; int i, j; };  // ce que lui seul laisse aux brins de cette case ; rangés par j, puis par i
    void lacher(Appui&); void retenir();  // rend une case ; puis ce que les autres objets y couchent encore
    std::vector<Dalle*> lachees_;
    struct Couche { bool feuillage = false; std::map<int, std::vector<Appui>> bandes; };  // une seule bande, la 0, sauf sous un houppier : une par huit rangées, qu'on refait l'une après l'autre sans toucher aux autres
    std::unordered_map<uint32_t, Couche> appuis_;
    std::vector<Onde> ondes_;
    std::set<uint32_t> ailleurs_; mutable bool regardee_ = false;  // ceux qui reposent sur une herbe soufflée pas encore calculée ; elle vient de l'être
};
}  // namespace sm
