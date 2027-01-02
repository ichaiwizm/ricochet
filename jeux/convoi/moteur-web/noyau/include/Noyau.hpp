#pragma once
// Le cœur du jeu : ce qu'est un objet, ce qu'une balle lui fait, et le temps qui s'enregistre.
// Aucune dépendance à l'image : le résultat d'un tir ne change jamais avec la caméra ni la vitesse d'affichage.
#include "Optique.hpp"
#include "Herbe.hpp"
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "Sons.hpp"
#include "Mecanique.hpp"

namespace JPH { class BodyID; }
namespace sm {

using V3 = std::array<float, 3>;
struct Pose { V3 p{0, 0, 0}; std::array<float, 4> q{0, 0, 0, 1}; };

struct Matiere {
    std::string id, nom, textures;
    float densite = 1000;     // kg/m3
    float resistance = 1e6f;  // pression qu'il faut pour la percer, Pa
    float rupture = 300;      // énergie pour la déchirer, J/m2
    V3 sousSurface{0, 0, 0};
    float diffusion = 0, vernis = 0, metal = 0;
    // Le choc : chaque morceau touché répond selon sa matière (valeurs et sources dans outils/matieres.py).
    float rigidite = 7.7e6f;   // module élastique, Pa
    float elasticite = .24f;   // part de l'énergie rendue à 1,5 m/s ; baisse quand le choc est plus fort
    float frottement = .58f;
    float moduleSon = 0, perte = .05f;  // le son : module dans le sens où la pièce vibre (0 : rigidite), part de l'énergie perdue par oscillation
    bool peinte = false;    // matière déjà en aplats
    V3 interieur{0, 0, 0};  // couleur mise à nu par une balle
    V3 teinte{.6f, .6f, .6f}; float rugosite = .5f;  // sans images de matière
    // Comment elle cède ; 0 : elle ne sait que se casser (valeurs et sources dans outils/matieres.py).
    float epaisseur = 0;     // m, plaque mince
    float limite = 0;        // Pa, au-delà la forme ne revient pas
    float allongement = 0;   // étirement avant déchirure
    float fil = 0;           // énergie pour fendre dans le fil / en travers
    float trempe = 0;        // J/m3 enfermés par la trempe : une fissure et toute la pièce part en grains
    float etoile = 0;        // J/m2 de fissure d'un verre collé sur son film : il s'étoile et tient
    float seuil = 0;         // J, choc que le verre supporte sans rien
    float meurtrissure = 0;  // m3 de chair abîmée par joule
    float gaz = 0;           // Pa au-dessus de l'air libre, enfermés dans la pièce
    float referme = 0;       // part du trou que la matière souple rebouche
    float transparence = 0;
    int verre = 0; float indice = 1.52f; V3 boit{0, 0, 0};  // 1 vitre mince, 2 verre plein ; indice, et ce qu'un mètre retire à la lumière
    float paillettes = 0;  // peinture métallisée
    float flexion = 0;       // Pa, ce que ses fibres tiennent en flexion : une section plus chargée casse sous le poids ; 0 : elle ne casse que d'un choc
    float feuille = 0;       // m, la taille de ses feuilles : un feuillage, il plie au vent et s'effeuille ; 0 : une matière pleine
    float cisaillement = 0;  // Pa, ce que la lame doit vaincre pour faire filer la matière ; 0 : elle se fend devant le fil
};
struct Groupe { int matiere; uint32_t premierIndice, nombreIndices; };
struct Maillage { uint32_t premierSommet, nombreSommets; std::vector<Groupe> groupes; uint32_t triangles() const; };
struct Piece {
    std::string id, nom;
    int matiere;
    V3 ecart;
    float tourne = 0;  // degrés autour de la verticale, pièces écartées
    bool enveloppe;
    std::vector<Maillage> niveaux;
    std::vector<int> morceaux;
    V3 fil{0, 0, 0};  // sens des fibres, nul s'il n'y en a pas
};
struct Rond { float rayon = 0, largeur = 0, arrondi = 0; V3 axe{0, 0, 1}; };  // un morceau vraiment rond : il roule au lieu de cahoter
struct Morceau {
    int piece, matiere; float masse; V3 centre; std::vector<V3> coque; Maillage maillage; Rond rond{};
    float plein = 1;         // part de matière dans ce que la balle traverse, 1 si massif
    V3 inertie{};            // kg.m², axes du segment, à son centre de masse
    int porteur = -1;        // morceau qui porte cet habit, lui-même pour un segment
    float ancre = 0;         // N, ce que ses racines ou ses fondations tiennent dans le sol ; 0 : simplement posé
    std::vector<std::vector<V3>> appuis; // parties convexes d'une prise ouverte entre paume et doigts
};
struct Poignee {
    int main; V3 p; float force; int morceau = -1;  // segment, point dans l'appui, N, morceau tenu (-1 au plus proche)
    std::string piece;  // facultative, pour viser le bon organe d'un assemblage
    V3 axe{};           // le long du manche, dans l'appui ; nul : tenu pareil dans tous les sens
    V3 centre{};        // d'un cercle qu'on tient, un volant : il tourne en filant dans la main fermée ; nul : rien ne file
};
struct Posture {
    std::string nom;
    std::vector<Pose> segments;
    std::string appui;
    Pose place{};
    std::vector<Poignee> prises;
    bool seul = false;       // de l'appui, ne créer que ce que les mains tiennent : un pistolet sans l'étui où il est rangé
    struct Depose { std::string piece; Pose p; };
    std::array<std::vector<V3>, 2> mains;  // gauche, droite : les doigts fermés sur ce qu'elles tiennent, comme dans `Doigts` ; vide : la main telle qu'elle est dessinée
    std::vector<Depose> deposes;  // ce que le personnage a posé à côté de lui (bâton, sac) : libre, à cette place dans le repère du personnage
};
// Les phalanges d'un personnage : quinze par main, la gauche d'abord ; de l'auriculaire à l'index puis le pouce, trois par doigt depuis la paume.
// Une forme est la rotation de chacune dans celle qui la porte, rad ; nulle : la main telle que la peau la dessine. outils/humains/doigter.py l'écrit.
struct Doigts {
    std::vector<V3> pivots;                 // m du patron
    std::array<std::vector<V3>, 4> formes;  // relâchée, poing, à plat, ouverte
    std::array<std::vector<V3>, 2> tient;   // sur ce que la main porte d'elle-même, un bâton
    std::array<int, 2> porte{-1, -1};       // et le morceau qui le dit
    explicit operator bool() const { return !pivots.empty(); }
};
// liste(clé, vector<V3>&), nombre(clé, float&) laissent la valeur si la clé manque. Faux si une forme est incomplète.
template <class L, class N> bool lireDoigts(Doigts& d, L liste, N nombre) {
    liste("pivots", d.pivots);
    const char* noms[] = {"relachee", "poing", "plat", "ouverte"};
    for (int i = 0; i < 4; ++i) { liste(noms[i], d.formes[i]); if (d.formes[i].size() != 30) return false; }
    liste("tientG", d.tient[0]); liste("tientD", d.tient[1]);
    float g = -1, r = -1; nombre("porteG", g); nombre("porteD", r); d.porte = {int(g), int(r)};
    for (int c = 0; c < 2; ++c) if (d.tient[c].size() != 15) d.porte[c] = -1;
    return d.pivots.size() == 30;
}
// Le bord d'une coiffe, un os de plus après les doigts : il tourne avec la tête, et se relève quand, à plat ventre, on la redresse pour viser.
struct Revers { int porteur = 0, tronc = 0; V3 pivot{}, tourne{}; };  // la tête, le thorax ; m du patron ; rad, tout relevé
struct Peau;
struct Nappe;  // Tissu.hpp
struct Lien { int a, b; float aire; V3 centre; float energie = 0; V3 normale{0, 0, 0}; };  // energie : ce qu'il faut pour le rompre s'il s'agit de boulons ou d'une soudure, J ; 0 : selon la matière ; normale : ce qui sépare les deux morceaux
// Un objet creux qui contient un liquide. Boîte ou cylindre couché (axe x), dans le repère de l'objet.
struct Reservoir {
    std::string liquide; bool cylindre = false;
    V3 centre{}, demi{};           // m, dedans
    float part = 1;                // rempli à cette part
    float eclatement = 2.5e5f;     // Pa au-dessus de l'air : les soudures cèdent
    float paroi = .0009f;          // m d'acier
    int axe = 0;                   // d'un cylindre : 0 couché en travers, 1 debout, 2 couché en long
    int meche = -1;                // la pièce qui y trempe : elle n'est pas la paroi
    int contenu = -1; std::vector<int> toile;  // du sable : la pièce qu'il forme, et celles qui le retiennent ; le reste ne sert pas
};
// La mèche d'une lampe : où elle brûle, ce qui l'abrite, ce qui la règle. Rangs de pièces ; mètres, au repos.
struct Foyer {
    int piece = -1, abri = -1; std::vector<int> tournent;  // d'abord ce qu'on prend, en dernier l'axe
    V3 point{}, direction{0, 1, 0}, pied{}; float largeur = .012f, epaisseur = .002f, sortie = .0024f; bool allume = false;
};
// Un foyer fermé et son tuyau. `foyer` : la pièce qui porte la boîte (`centre`, `demi`) ; `bout` : celle d'où la fumée sort, en `sortie`. Mètres, au repos.
struct Conduit { int foyer = -1, bout = -1; V3 centre{}, demi{}, sortie{}; float rayon = .05f; };
template <class N, class W, class P> void lireConduit(Conduit& c, N nombre, W vecteur, P piece) {
    c.foyer = piece("foyer"); c.bout = piece("bout"); vecteur("centre", c.centre); vecteur("demi", c.demi); vecteur("sortie", c.sortie); nombre("rayon", c.rayon);
}
// Ce qui explose ou fume de soi-même. Rangs de pièces ; lieux et sens au repos, dans le repère de l'objet. Un seuil nul : cela ne la réveille pas.
struct Explosif {
    int piece = -1;                       // la charge elle-même : ce qu'une balle doit toucher
    int goupille = -1, levier = -1;       // la première partie, le levier saute et la mèche court ; sans elles, il faut un choc, une onde ou le feu
    V3 tire{}, saut{}, tourne{};          // m/s : la goupille retirée ; m/s et rad/s : ce que le ressort donne au levier
    float delai = 0;                      // s, du levier au départ
    float energie = 0;                    // J ; 0 : elle ne fait que fumer
    float fumee = 0, duree = 0;           // kg, s
    V3 bouche{}, sens{0, 1, 0};           // par où sort la fumée
    float choc = 0, onde = 0, chaleur = 0;  // J laissés par une balle ou un éclat, Pa d'une onde, J/m2 reçus d'un feu
};
// Sa fiche, lue par qui sait lire du JSON : nombre(clé, float&), vecteur(clé, V3&) laissent la valeur si la clé manque ; piece(clé) : rang de la pièce nommée, ou -1.
template <class N, class W, class P> void lireExplosif(Explosif& e, N nombre, W vecteur, P piece) {
    for (auto [k, x] : {std::pair<const char*, int*>{"piece", &e.piece}, {"goupille", &e.goupille}, {"levier", &e.levier}}) *x = piece(k);
    for (auto [k, x] : {std::pair<const char*, V3*>{"tire", &e.tire}, {"saut", &e.saut}, {"tourne", &e.tourne}, {"bouche", &e.bouche}, {"sens", &e.sens}}) vecteur(k, *x);
    for (auto [k, x] : {std::pair<const char*, float*>{"delai", &e.delai}, {"energie", &e.energie}, {"fumee", &e.fumee}, {"duree", &e.duree}, {"choc", &e.choc}, {"onde", &e.onde}, {"chaleur", &e.chaleur}}) nombre(k, *x);
}
// Où se range un objet : un berceau, un creux de mousse, un support. Pose et sens dans le repère au repos de ce qui la porte.
struct Place {
    std::string objet, piece;  // l'objet qui y va, et sa pièce maîtresse ; objet vide : la pièce est d'ici, et sa place celle où elle est au repos
    int porteur = -1;          // la pièce qui porte la place
    int ici = -1;              // rang de `piece` quand elle est d'ici
    std::vector<int> pareils;  // d'autres pièces d'ici, les mêmes ailleurs : elles y vont aussi, sans tourner
    Pose pose{};               // l'objet rangé
    V3 sens{0, 1, 0};          // par où il en sort
    float course = .05f;       // m, de combien il faut l'écarter pour passer le bord
    bool gaine = false;        // ce qui reste d'une arme prise en main (son étui) se porte là, au lieu de disparaître
    Pose etui{};               // où : l'objet au repos, vu du porteur
};
template <class N, class W, class Q, class T, class P, class L> void lirePlace(Place& e, N nombre, W vecteur, Q tour, T texte, P piece, L liste) {
    texte("objet", e.objet); texte("piece", e.piece); e.porteur = piece("porteur"); vecteur("p", e.pose.p); tour("q", e.pose.q); vecteur("sens", e.sens); nombre("course", e.course);
    if (e.objet.empty()) e.ici = piece("piece"), liste("pareils", e.pareils);
    float g = 0; nombre("gaine", g); e.gaine = g > 0; vecteur("etuiP", e.etui.p); tour("etuiQ", e.etui.q);
}
// Comment une arme se recharge d'une main. Mètres et radians, dans le repère au repos de l'arme ; `tient` dans celui d'un homme debout.
struct Rechargement {
    std::string chargeur, culasse;  // les liaisons : celle par où il sort, glissière ou bascule, et celle qu'il ramène ; sans elles, elle ne se recharge pas
    V3 dessous{}, dents{};          // où la paume pousse le chargeur ; ce que le poing prend de la culasse
    float ouvre = .0145f;           // de combien il la tire
    V3 crosse{};                    // le bout de la crosse, qu'il cale sous son bras pour la tenir d'une main ; nul : à bout de bras
    V3 tient{};                     // où il a la poignée pendant ce temps, ou le bout de la crosse
    V3 puits{}, croisee{};          // l'arme alors, lacet, canon levé, roulis : le puits vers la main libre, puis la culasse
    float dessus = 0;               // comment sa main passe par-dessus la culasse
    float raccompagne = 0;          // 1 : son ressort est trop faible, la main la repousse jusqu'au bout
    float flanc = 0;                // de combien son avant-bras vient par le côté pour prendre le chargeur
    std::string tourne;             // un verrou : la liaison qu'il tourne avant de tirer la culasse, de l'autre main ; vide : la culasse se tire et un ressort la ramène
    float leve = 0;                 // de combien il la tourne
    V3 paume{};                     // vers où regarde alors sa paume
    // Cartouche par cartouche : `chargeur` est la première qu'il prend sur l'arme, les suivantes portent le numéro d'avant ; `culasse`, la pompe que son autre main tire, et `dessous`, là où ses doigts serrent.
    float nombre = 0;               // combien il en met
    V3 fenetre{};                   // par où elles entrent, de côté, couchées, le culot derrière
    V3 loges[3]{};                  // où chacune va : dans le canon, puis dessous
    explicit operator bool() const { return !chargeur.empty() && !culasse.empty(); }
};
template <class N, class W, class T> void lireRechargement(Rechargement& r, N nombre, W vecteur, T texte) {
    texte("chargeur", r.chargeur); texte("culasse", r.culasse); vecteur("dessous", r.dessous); vecteur("dents", r.dents); nombre("ouvre", r.ouvre);
    vecteur("crosse", r.crosse); vecteur("tient", r.tient); vecteur("puits", r.puits); vecteur("croisee", r.croisee); nombre("dessus", r.dessus);
    nombre("raccompagne", r.raccompagne); nombre("flanc", r.flanc); texte("tourne", r.tourne); nombre("leve", r.leve); vecteur("paume", r.paume);
    nombre("nombre", r.nombre); vecteur("fenetre", r.fenetre); vecteur("loge1", r.loges[0]); vecteur("loge2", r.loges[1]); vecteur("loge3", r.loges[2]);
}
struct EtatExplosif { enum Etape { Tenu, Libre, Brule, Fume, Parti }; int exemplaire, rang; Etape etape; float reste, chaud; };  // reste : s avant le départ, ou de fumée
struct Actif {
    std::string id, nom;
    uint32_t nombreSommets = 0, nombreIndices = 0;
    std::vector<Matiere> matieres;
    std::vector<Piece> pieces;
    std::vector<Morceau> morceaux;
    std::vector<Lien> liens;
    std::vector<Liaison> liaisons;
    std::vector<Ouverture> ouvertures;
    FicheMachine machine;
    std::vector<Reservoir> reservoirs;  // un liquide au plus aujourd'hui ; autant de sacs de sable qu'on veut
    std::vector<Foyer> foyers;
    std::vector<Conduit> conduits;
    std::vector<Posture> postures;
    Doigts doigts;
    std::vector<Revers> revers;
    int menus() const { return int(doigts.pivots.size() + revers.size()); }  // les os qu'aucun corps ne porte
    std::shared_ptr<const Peau> peau;
    std::shared_ptr<const Nappe> nappe;
    std::string posture;
    std::vector<Explosif> explosifs;
    std::vector<Place> places;
    Rechargement rechargement;
    std::vector<Optique> optiques;
    Telemetre telemetre;
};
class Mecanique;
class Tissu;
struct Type;  // un objet prêt pour la physique, partagé par tous ses exemplaires

// L'air où elle vole. Le vent est une fonction du lieu et de l'heure ; vide : air calme.
struct Air { float temperature = 15, pression = 101325, humidite = 0; };  // °C, Pa, de 0 à 1
using ChampVent = std::function<V3(V3 lieu, double t)>;
struct Milieu { Air air; ChampVent vent; float pesanteur = 9.81f; std::function<float(float, float)> relief; };  // relief : la hauteur du sol, m ; vide : 0 partout

enum class Loi { G1, G7 };  // forme de référence de la courbe de traînée : balle à base plate, balle longue à culot fuyant
struct Projectile {
    std::string nom;
    float masse, calibre, vitesse;  // kg, m, m/s
    float trainee;                  // coefficient de traînée dans la matière, pointe devant
    float expansion;                // calibre au plus écrasé / calibre
    // Le vol.
    Loi loi = Loi::G1;
    float coefficient = .3f;        // coefficient balistique, lb/in2
    float coefficientLent = 0;      // le même sous la vitesse du son, quand la balle y vole moins droit ; 0 : inchangé
    float longueur = .02f;          // m
    float stabilite = 1.5f;         // tenue de la balle sur son axe grâce à la rotation ; règle la dérive, vers la droite
    // Ce qu'elle supporte, Pa.
    float ecrasement = 1.5e8f;      // pression sur la pointe à partir de laquelle elle s'écrase
    float eclatement = 4.5e8f;      // et à partir de laquelle elle perd des morceaux
    float souffle = -1, dureeSouffle = 0;  // à la bouche : pression à 3 m dans l'axe, Pa, et durée, s ; négatif : tiré de l'énergie
    float charge = 0;               // J ; une roquette : elle éclate au premier contact au lieu d'entrer. Rien ne dessine encore son vol
    bool incendiaire = false;       // porte un feu : la seule balle qui allume à coup sûr
    float elanGaz = 0;              // N·s : ce que les gaz de la poudre emportent à la bouche, en plus de la balle
    float energie() const { return .5f * masse * vitesse * vitesse; }
};

// Un morceau de trajet de la balle, vitesse constante sur l'intervalle.
struct Trajet { double t0, t1; V3 p0, p1; float v; float ouverture = 1, masse = 1, bascule = 0; };  // la balle : calibre et masse rapportés au départ, angle avec sa route
struct Traversee {
    int grain; float entree, sortie, vAvant, vApres, energie;
    V3 p0{}, p1{}, elan{};  // le chemin dans ce grain et ce qu'il y laisse, kg.m/s
    float rayon = 0;            // du passage qu'elle y ouvre
};
// Canal laissé par une balle, dans le repère au repos de l'objet touché.
struct Trou { double t; V3 a, b; float rayon; int exemplaire; float rayonSortie = 0, cratereEntree = 0, cratereSortie = 0; bool creuse = true; bool jour = false; };  // cratère : 0 si ce bout du canal est dans la matière ; creuse : assez épais pour qu'on y voie un canal ; jour : elle est ressortie à l'air par ce canal
// Un endroit où la balle a frappé une surface, dans le monde : de quoi naissent poussière et éclats.
struct Impact {
    enum Genre { Entree, Sortie, Ricochet } genre;
    double t; V3 p, n, d;       // n sort de la matière, d : où va la balle
    float vitesse, energie;     // de la balle à cet instant
    float rayon, cratere;       // du trou, et de ce qui s'arrache autour
    int grain;                  // -1 : le sol
    uint32_t graine;
    int decor = -1;             // grain -1 : la matière du décor qu'elle a touchée, dans Decor::matieres ; -1 : la terre
};
// Une forme que la matière garde. `n` : le sens de la poussée. `piece` -1 : tout l'objet.
enum class Cede : uint8_t { Bosse, Pli, Perce, Etoile, Meurtri, Ecrase, Entaille };
struct Marque {
    double t; int exemplaire, piece; Cede genre; V3 p, n, axe{0, 0, 0};
    float rayon = 0, creux = 0, longueur = 0, epaisseur = 0, graine = 0;  // longueur : angle d'un pli, étendue d'une étoile, profondeur atteinte par une bosse (0 : toute)
    int branches = 0, remplace = -1;  // remplace : rang de la marque qu'elle prolonge
    // Une entaille : `n` en travers de la lame, `axe` où elle avance sur `longueur`, `rayon` sa demi-ouverture ; branches : 0 ouverte, 1 raie, 2 fissure de verre.
    float pres = 0, loin = 0;  // d'où à où dans l'épaisseur, le long de axe x n
};
// Ce que le dernier coup de lame a fait. arretee : coincée dans plus épais qu'elle ; glisse : sur du verre, trop faible pour l'entamer.
struct Lame { int tranches = 0, entailles = 0, grain = -1; bool arretee = false, glisse = false; float epaisseur = 0, profondeur = 0; };  // grain : où elle s'est arrêtée
struct Roue { int exemplaire, piece, grain; float rayon, jante; bool crevee; bool tient = false; float essieu = 0, tasse = 0, appui = 0; };  // piece, grain : le pneu lui-même ; tient : encore sur sa fusée ; essieu : N, ce que la fusée retient ; tasse : m, le pneu écrasé ; appui : N, ce qu'il porte
struct Pneu { int exemplaire, piece; V3 centre, axe; float rayon, jante, largeur, volume, pression, fuite = 0, tasse = 0, mou = 0, haut = 0, depuis = 0, reveil = 0; bool monte = false, neuf = true; V3 bas{0, -1, 0}; V3 perce{}; float parcours = 0; int usure = 0, voulus = 0, dechires = 0; };  // tasse : m, écrasé au dernier pas ; mou : monté et percé, la part d'air perdue ; haut : la hauteur du moyeu il y a `depuis` secondes ; reveil : la pression à laquelle sa fuite l'a réveillé ; monte : sur un moyeu ; neuf : pas encore porté ; perce : son dernier trou, au repos ; parcours : m roulés à plat ; usure : 0 à 6, ce que cela lui a coûté ; voulus, dechires : les accrocs dus, et déjà faits (Crever.inc)
struct Tir {
    double depart = 0, impact = -1, fin = 0;
    double dernier = 0;  // le dernier contact qui compte : après, elle s'en va
    std::vector<Trajet> trajet;
    std::vector<Traversee> traversees;
    Projectile balle;
    float masseRestante = 0, ouverture = 1, bascule = 0;  // l'état de la balle à la fin
    int ricochets = 0;
    float vitesseEntree = 0, vitesseSortie = 0, energieLaissee = 0;
    int liensRompus = 0, groupes = 0;
    double calculMs = 0;
    bool touche = false, arretee = false;  // touche : un objet, pas le sol ; arrêtée dedans
    struct Noye { int exemplaire; V3 p; float energie; };  // ce que la balle a laissé dans un liquide
    std::vector<Noye> noyes;
};

// Un grain : le plus petit bout de matière du monde. Un morceau d'un objet, ou la moitié d'un grain tranché.
struct Coupe { V3 n; float d; int cote; };  // plan n.x = d au repos ; cote : la moitié gardée, +1 ou -1
struct Grain {
    int exemplaire, morceau, piece, matiere;
    int parent = -1;  // le grain tranché dont il vient
    Coupe coupe{};
    float masse = 0, volume = 0;
    V3 centre{};
    int bout = 0;     // l'ensemble dont il faisait partie au départ, ce qui est articulé compris
    V3 inertie{};
    int porteur = -1;
    bool molle = false;  // de la toile qui pend : elle ne porte rien tant qu'un corps l'emporte
    bool segment() const { return inertie[0] > 0; }
};
struct Exemplaire {
    std::shared_ptr<const Type> type;
    const Actif* actif;
    Pose depart;
    float echelle = 1, rayon = 0;
    int premierGrain = 0, premierePiece = 0;
    bool scene = true;   // revient avec « Remettre »
    bool poids = false;  // écrase ce qu'il touche
    const Posture* posture = nullptr;
    std::shared_ptr<const Posture> sienne;  // celle qu'un geste lui a fait prendre ; `posture` la montre alors
    std::optional<Pose> place;              // d'une arme donnée à la main : où elle était, pour qui la lui reprend
};
enum class Part { Morceau, Piece, Objet };

// Le monde : plusieurs objets, leur casse et leurs chocs, le tout enregistré.
struct Bilan { float arrivee = 0, rendue = 0, perdue = 0; };  // le dernier choc fort contre le sol, J : ce qui n'est pas rendu abîme
Matiere solDur();
Matiere herbe();

struct Debris;  // Eclats.hpp
class Feu;
struct Plante;
struct Volute;
struct Souffle;

class Simulation {
public:
    Simulation();
    ~Simulation();
    static std::shared_ptr<const Type> preparer(const Actif&);  // coques ; peut se faire hors du fil principal
    static std::shared_ptr<const Type> preparer(const Actif&&) = delete;  // le type garde l'adresse de sa fiche : passagère, elle laissait un pointeur perdu qui ne plantait qu'au choc suivant
    static std::string ranger(const Type&);                    // le même, en octets
    static std::shared_ptr<const Type> reprendre(const Actif&, const char*, size_t);  // depuis ces octets ; rien si ce ne sont pas les siens

    void vider();
    void remettre();  // la scène telle qu'elle a été composée, intacte
    int ajouter(std::shared_ptr<const Type>, Pose, float echelle = 1, bool scene = true, bool poids = false, const std::string& posture = {});  // -1 : la scène est pleine
    Pose placeLibre(const Type&, V3 p, float echelle = 1) const;  // posé en p, ou plus haut si c'est pris
    // Au sol près de p, à côté de ce qui s'y trouve, sans prendre l'œil dedans ni lui cacher `regard`.
    Pose placePres(const Type&, V3 p, V3 oeil, V3 regard, float marge) const;
    const std::vector<Exemplaire>& exemplaires() const { return exemplaires_; }
    const std::vector<Grain>& grains() const { return grains_; }

    // Tous les gestes partent de la tête du temps. Un grain touché et un point du monde.
    // `arme` : un morceau du canon d'où elle part ; il recule de tout l'élan que la balle et les gaz emportent. -1 : personne ne la tire.
    const Tir& tirer(V3 origine, V3 direction, const Projectile&, int arme = -1);
    // Ce qu'on vise par la lunette d'une arme de la scène, à l'instant montré.
    struct Visee { V3 oeil, avant, haut, bouche; float sousLunette; int canon; };  // oeil : au bout du verre, là où l'image se forme ; avant : le canon ; sousLunette : m
    bool visee(int exemplaire, Visee&) const;  // faux : pas de lunette, ou plus de canon
    void attraper(int grain, V3 p);
    void tenir(V3 cible) { tenu_.cible = cible; }
    void lacher();  // l'objet part à la vitesse qu'avait la main
    void decor(std::shared_ptr<const struct Decor>);  // ce qui entoure la scène et ne bouge jamais (Decor.hpp) ; nul au départ : le plan seul. À donner avant d'ajouter des objets
    const std::shared_ptr<const Decor>& decor() const { return decor_; }
    void sol(const Matiere&);  // sur quoi tout repose : solDur() au départ, ou herbe()
    // Le vent et l'herbe : le même temps que le reste, donc ralentis et remontés avec lui.
    void souffler(float force, float cap, float rafales = .5f);  // vent à 10 m du sol en m/s, cap où il va en degrés, rafales de 0 à 1
    V3 vent(V3 p, double t) const { return vent_(p, tempsAir(t)); }
    void pleuvoir(float sol, float pluie);  // 0 à 1, la terre trempée et ce qui tombe : un feu de plein air le sent
    AirGPU air(double t) const { return vent_.air(tempsAir(t)); }
    void hauteurHerbe(float h);  // m ; l'herbe repart droite. sol(herbe()) en met 3 cm, un autre sol la retire
    Herbe& gazon() { return herbe_; }
    const Herbe& gazon() const { return herbe_; }
    const Matiere& matiereSol() const;
    const Bilan& dernierChoc() const { return bilan_; }
    bool plante(int grain) const;  // tenu au sol par ses racines, à la tête du temps
    bool tenu() const { return tenu_.grain >= 0; }
    void cogner(int grain, V3 p, V3 direction, float masse, float vitesse);  // une masse qui arrive à cette vitesse
    float marteau(int grain) const;  // kg : celui du geste, 300 g, ou à sa taille sur un personnage
    void jeter(int grain, float hauteur);     // la vitesse qu'il faut pour monter à cette hauteur sur Terre
    void lacherDe(int grain, float hauteur);  // soulevé puis lâché ; ce que quelqu'un a en main, il le lâche de là où il est
    void exploser(V3 p, float energie);       // joules libérés en ce point, dedans ou à côté
    bool degoupiller(int exemplaire, int rang = -1);  // retire la goupille de cet explosif, ou de tous ; faux s'il n'y en a plus
    std::vector<EtatExplosif> explosifs() const;      // à la tête du temps
    void allumer(V3 p);                       // une flamme de briquet tenue là jusqu'à ce que ça prenne, dix secondes au plus ; près d'une lampe, à sa mèche
    bool regler(int exemplaire, float radians);  // la molette de sa mèche ; faux si elle n'en a plus
    void verser(V3 ou, float kilos, const char* liquide);  // en filet, sur ce point
    Feu& feu() { return *feu_; }              // liquides, flammes, fumée : voir Feu.hpp
    const Feu& feu() const { return *feu_; }
    double resistance(V3 oeil, V3 d0, V3 d1);  // J qu'il faut à cette lame pour traverser tout ce que le trait croise ; 0 s'il ne croise rien. Ne change rien au monde
    int couper(V3 oeil, V3 d0, V3 d1, float energie);  // Lame.inc. Lame tirée du rayon d0 au rayon d1 ; rend le nombre de grains tranchés
    int ecraser(int grain, V3 p, std::shared_ptr<const Type> poids, float masse);
    void effacer(int grain, Part, bool tous = true);  // tous : tout ce qui dort se réveille, pour retomber si cela reposait dessus ; faux, quand rien n'y repose : cent corps couchés se remettaient à calculer
    void effacer(const std::vector<int>& grains, bool tous = true);
    int absents() const { return int(absents_.size()); }
    void chasser(const std::vector<int>& grains);  // retirés parce qu'un autre prend leur place : leurs objets ne reviendront pas en double
    void revenir();  // tout ce qui a été effacé reprend sa place
    void gravite(float g);  // m/s2
    float gravite() const { return g_; }

    // À pied : il y va par ses seules jambes, m/s ; faux, et rien ne bouge, s'il ne sait pas le faire : `empechement` dit pourquoi.
    // Redit en marchant, il change de but ; `arreter` finit son pas et le tient là où il est.
    bool marcher(int exemplaire, V3 ou, float vite = 1.3f);
    const char* empechement(int exemplaire, V3 ou, float vite = 1.3f) const;  // une phrase pour l'écran, nullptr s'il peut y aller
    bool arcBouter(int canon, V3 force, float duree);  // qui tient ce canon s'attend à ce recul moyen (N) pendant cette durée (s) : debout, il passe son poids devant ; faux si personne ne le tient debout
    enum class Marche { Arret, EnRoute, Tombe };
    Marche marche(int exemplaire) const;  // à la tête du temps

    // Les machines. Les ordres valent à la tête du temps ; l'état et les fuites se lisent à l'heure affichée.
    void conduire(int exemplaire, const Commande&);
    void demarrer(int exemplaire);
    void arreter(int exemplaire);  // coupe le contact ; à pied, il s'arrête
    void ouvrir(int exemplaire, int piece, float vitesse = 1);  // sa serrure s'ouvre et elle part, m/s ; sans charnière, elle tombe
    int fermee(int grain) const;  // l'ouverture encore verrouillée dont ce grain suit le battant (sa poignée, sa vitre), ou -1
    void deverrouiller(int exemplaire, int ouverture);
    bool pris(int exemplaire, int ouverture) const;    // refermée, un loquet la tient
    bool loquet(int exemplaire, int ouverture) const;  // elle en a un, et il n'est pas cassé
    void caler(int exemplaire, int ouverture, bool tient);  // sa béquille : levé, il ne retombe plus
    bool battre(int exemplaire, int ouverture, float w, float& part);  // une main mène le battant à cette allure, rad/s, vers l'ouverture (négatif : le referme ; 0 : l'état seul) ; part : 0 fermé, 1 à fond ; faux : sa charnière a cédé
    bool rejoindre(const Posture&, Pose&, float echelle = 1) const;  // où ajouter ce personnage pour qu'il tienne l'objet déjà là ; faux si l'objet manque
    // Une arme dans les mains de qui se tient debout, les mains vides (Donner.inc) : cliquer sur lui avec elle, ou l'approcher de ses mains et la lâcher.
    bool saitPrendre(int qui, const Actif& arme) const;
    int preneur(int grain, int* frole = nullptr) const;  // qui prendrait l'arme de ce morceau si on la lâchait ici ; -1 : personne. Il le reste tant qu'on ne l'éloigne pas nettement
    bool donner(int qui, std::shared_ptr<const Type> arme, int deja = -1);  // `deja` : l'exemplaire qu'il prend ; sinon l'arme est un exemplaire de plus. Faux : rien n'a changé
    bool recharger(int qui);  // sa main libre change le chargeur de l'arme qu'il tient ; faux s'il n'en tient pas, si elle ne se recharge pas ou s'il n'a plus de chargeur à la ceinture
    bool recharge(int qui) const;  // il est en train de le faire
    bool lacherArme(int qui);  // ses mains s'ouvrent, l'arme tombe, il reste debout ; faux s'il n'en porte pas
    bool serre(int main) const;  // ce morceau, une main, tient encore ce que sa posture lui a donné
    void doigts(int exemplaire, int cote, int forme, float part = 1);  // une forme de main (Mains.hpp), gardée jusqu'à la suivante, 0 pour la rendre à elle-même ; cote : 0 gauche, 1 droite
    bool gond(Gond& g) const;  // la main tient un battant : autour de quoi il tourne
    bool regarderDans(int exemplaire, int optique, Vue&, float pupille = .003f) const;  // pupille : m, en plein jour
    bool mesurer(int exemplaire, Mesure&) const;  // faux : pas de télémètre
    void perdreConducteur(int exemplaire, bool affaisse = false);  // affaisse : son poids reste sur l'accélérateur
    void abimer(int exemplaire, Organe, float degat);  // 0 à 1
    void air(int exemplaire, float part);              // 1 à l'air libre, 0 étouffé
    float puiserEssence(int exemplaire, float kilos);  // rend ce qui a été pris
    void chaufferMachine(int exemplaire, float joules);
    bool machine(int exemplaire, EtatMachine&) const;
    std::vector<Fuite> fuites() const;

    // Avance l'heure affichée ; calcule la suite si elle dépasse ce qui est déjà enregistré.
    // `budgetMs` : au-delà, le temps ralentit au lieu de bloquer l'image ; le résultat reste le même.
    void avancer(double dt, double budgetMs = 1e9);
    void allerA(double t);  // dans ce qui est enregistré
    double vue() const { return vue_; }
    double tete() const { return tete_; }
    double debutGeste() const { return geste_; }
    bool vole() const;  // les morceaux d'un objet soufflé s'écartent encore
    bool auRepos() const;
    int eveilles() const;                       // les corps que la physique calcule en ce moment

    // À l'heure affichée
    bool present(int grain) const;
    bool porte(int grain) const;  // la pièce suit encore son porteur à l’heure affichée
    Pose pose(int grain) const;
    // À l'heure qu'on veut, pour ce qui rejoue ses pas (le gaz) : les cases en flamme, p et n déjà dans le monde, et les boîtes des morceaux à moins de `rayon` d'un point.
    bool present(int grain, double t) const; Pose pose(int grain, double t) const;
    void flammes(double t, std::vector<struct FlammeBrulis>&, bool herbe = true) const;
    struct Boite { int grain; V3 centre, axes[3], demi; };
    void autour(V3 p, float rayon, double t, std::vector<Boite>&, const std::vector<int>* parmi = nullptr) const;  // parmi : ne regarder que ces morceaux
    bool habille(int grain) const;  // il suit la peau ou la toile, pas son propre bloc
    int toile(int grain) const;  // un bout tranché dans la toile : le rang de ses os dans la liste ci-dessous, -1 s'il ne plie pas
    void toile(int exemplaire, std::vector<Pose>& os) const;  // ajoute aux segments, déjà placés dans le monde en unités du patron, les prises de sa toile
    const Tissu& tissu() const { return *tissu_; }
    Pose poseVue(int) const;  // celle qu'on dessine : la même, plus la respiration de qui se tient debout
    bool respire() const;     // quelqu'un respire à la tête du temps
    // Ce que l'image montre : d'où, vers où (unitaire), la moitié de sa largeur et de sa hauteur à un mètre, sa hauteur en pixels.
    struct Vise { V3 oeil, vers; float large, haut; int pixels; };
    bool cadrer(const Vise&) const;  // hors de l'image, ou trop loin pour qu'un pixel change, la respiration s'arrête ; vrai si elle se voit encore
    void trainees(std::vector<struct Volute>& l) const;  // dessin : la fumée courte que laissent les morceaux chassés par une explosion
    bool entiere(int exemplaire, int piece) const;
    const std::vector<int>& corpsVus(uint64_t& numero) const;  // à l'heure affichée, le corps de chaque grain, -1 s'il est absent ; et le numéro de ce découpage, qui ne resert jamais
    bool ploye(int exemplaire) const;  // à l'heure affichée, le vent le plie : ses morceaux ne sont plus à leur place les uns des autres
    bool balle(V3& position, V3& direction, float& vitesse, Trajet* etat = nullptr) const;
    const Debris& debris() const;  // éclats et poussière, à lire à l'heure affichée
    bool ame(int canon, V3 vers, V3& bout, V3& axe) const;  // le vrai axe d'un canon, du côté de `vers`, et le milieu de son bout
    float flamber(int canon, V3 vers, const Projectile&, int plombs = 1);  // le feu à la bouche de cette arme, maintenant ; rend l'énergie des gaz, J
    const std::vector<Trou>& trous() const { return trous_; }
    const std::vector<Impact>& impacts() const { return impacts_; }
    struct Tache { double t; int exemplaire; V3 p; float rayon, croit, plaie = 0; float ici(double q) const { const float a = croit > 0 ? std::clamp(float((q - t) / croit), 0.f, 1.f) : 1; return rayon * (.35f + .65f * a * (2 - a)); } };  // du sang sur un objet, au repos du patron ; croit : s ; plaie : m, le trou au milieu
    const std::vector<Tache>& taches() const { return taches_; }
    const std::vector<Tir>& tirs() const { return tirs_; }
    void air(const Air& a) { milieu_.air = a; }
    void ventDe(ChampVent f) { milieu_.vent = std::move(f); }
    const Milieu& dehors() const { return milieu_; }  // l'air, le vent et la pesanteur d'ici
    const Lame& derniereLame() const { return lame_; }
    const std::vector<Marque>& marques() const { return marques_; }
    std::vector<Roue> roues() const;     // tous les pneus, ceux d'un véhicule compris
    const Pneu* ecrase(int exemplaire, int piece, V3& bas, float& e) const;  // le pneu à dessiner tassé à l'heure affichée, vers quoi (dans le monde) et de combien, m ; nul s'il ne porte rien
    const std::vector<Pneu>& pneus() const { return pneus_; }  // pression : à la tête du temps
    std::vector<const Marque*> marques(int exemplaire, int piece) const;  // celles qui comptent à l'heure affichée
    std::vector<std::vector<std::vector<const Marque*>>> marquesParPiece() const;  // les mêmes, pour tous les objets d'un coup
    const Tir* dernierTir() const { return tirs_.empty() ? nullptr : &tirs_.back(); }
    // Rayon contre les grains : distance, ou -1. `decalage` et `visible` : par pièce du premier objet, alors seul regardé.
    int viser(V3 o, V3 d, float& distance, const std::vector<Pose>* decalage = nullptr, const std::vector<bool>* visible = nullptr, bool peau = true) const;  // peau : faux, les corps se lisent sur leurs coques, à deux centimètres près et sans les plier
    // Du point à la surface la plus proche, négatif dedans, `portee` si rien n'est aussi près.
    // Un éclat en l'air plus petit que l'œil ne compte pas : il va dans `eclats`, à ne pas dessiner.
    float ecart(V3 p, float portee, const std::vector<Pose>* decalage = nullptr, const std::vector<bool>* visible = nullptr, std::vector<int>* eclats = nullptr) const;
    // La distance à garder depuis `cible`, dans cette direction, pour rester à `marge` de tout : la plus proche de `dist`, du côté où l'œil était.
    float degager(V3 cible, V3 direction, float dist, float marge, V3 avant, const std::vector<Pose>* decalage = nullptr, const std::vector<bool>* visible = nullptr) const;

    // À la tête du temps
    int groupes() const;
    int groupes(int exemplaire) const;
    float marge(int grain, int* lien = nullptr, double* msCalcul = nullptr) const;  // combien de fois son poids son assemblage porterait, posé comme il est ; -1 : il n'en a pas ou n'est pas posé ; -2 : il bascule
    double muscles() const;  // ce que les muscles ont donné depuis le début, J
    double energie() const;  // mouvement, rotation, hauteur et ressorts de tout ce qui est là, J : posée ou en l'air, elle ne fait que baisser entre deux gestes
    V3 centre(int grain) const;  // centre du plus gros bout de l'objet de ce grain
    V3 milieu(int grain, V3 o, V3 d) const;  // à mi-épaisseur de l'objet le long du rayon

    static constexpr int RECOUPES = 12;
    // En combien de morceaux, au plus, un choc recoupe un pas ; contre un vivant, toujours RECOUPES. Le pas est commun à toute la scène : dix objets qui éclatent ensemble n'en demandent pas plus qu'un.
    // Ce qu'une scène de foule demande au calcul. `large` : les pas de la grille durent deux fois plus, sauf quand une onde court ; un choc les recoupe quand même, les habits suivent un tic sur deux, et qui porte quoi se juge quinze fois par seconde au lieu de cent vingt.
    // why: vingt-quatre soldats, deux camions, des sacs et une explosion toutes les deux secondes : jamais rien ne dort, et chaque image refaisait huit fois toute la scène.
    struct Menage { int recoupes = RECOUPES; bool large = false; V3 oeil{0, 0, 0}; };
    // Pour un script : un appel après chaque pas fixe, tant qu'il rend vrai ; le temps court même si plus rien ne bouge.
    void aChaquePas(std::function<bool()> f, Menage m) { suivi_ = std::move(f); menage_ = m; }
    void aChaquePas(std::function<bool()> f) { aChaquePas(std::move(f), Menage()); }
    void regarder(V3 oeil) { menage_.oeil = oeil; }  // d'où on regarde cette foule : l'étoffe lointaine se calcule moins souvent
    // Un personnage mené (Mener.inc) : tant que rien ne le touche, ses segments, son arme et ce qui y pend vont où on le dit, sans force ni équilibre. Touché, il redevient un corps, avec l'allure qu'il avait.
    struct Mene { std::array<Pose, 19> os; Pose arme; };  // la pose du corps de chaque segment, et celle de l'arme qu'il a en main
    bool mener(int exemplaire, const Mene&, double duree);  // y être dans `duree` s ; à redire avant qu'elle ne soit écoulée. Le premier appel le prend tel qu'il est là
    bool mene(int exemplaire) const;
    bool manque(int exemplaire, int segment) const;       // ce segment ne tient plus au thorax : arraché, tranché, ou au bout d'un membre coupé plus haut
    bool demembre(int exemplaire) const;                  // à l'instant montré : sa peau se dessine tronçon par tronçon
    uint32_t arraches(int exemplaire) const;              // à l'instant montré, un bit par segment que son articulation ne tient plus
    void osDe(int grain, std::vector<Pose>& os) const;    // les os qui plient ce tronçon ou son habit, à l'instant montré, en unités du patron
    void embarquer(int exemplaire, int vehicule);           // il ne se cogne pas à ce qui le transporte ; -1 : à terre
    enum class Sort { Mene, Debout, Tombe };               // touché : il continue, tient par ses muscles, ou n'en a plus
    void rendre(int exemplaire, Sort = Sort::Tombe);      // il redevient un corps
    void crisper(int exemplaire, int segment, const Pose& vers, float part);  // à terre, ce muscle travaille encore : où il porte ce segment, vu de celui qui le porte, et de quelle part de sa force
    void reposer(int exemplaire);                         // ce qui en reste s'arrête là et ne se calcule plus, jusqu'à ce que quelque chose le touche
    void trainer(int exemplaire, V3 vers, float vite, float force, double dt);  // il se tire au sol
    void desserrer(int exemplaire);                         // ses mains lâchent, sans que rien d'autre ne change
    struct Atteinte { int exemplaire, segment; float energie; V3 elan, ou; enum Cause { Balle, Choc, Souffle } cause; };  // segment 19 : l'arme ; J ; kg.m/s
    void quandAtteint(std::function<Sort(const Atteinte&)> f) { atteint_ = std::move(f); }  // sans lui, il tombe
    // Un véhicule intact roule d'un bloc (Rouler.inc) : quelques corps suffisent tant que rien ne le touche ; conduire, démarrer, arrêter et lire sa machine ne changent pas. Il y passe dès qu'il est posé et calme.
    // Une balle, un souffle, un choc, une portière qu'on ouvre ou son conducteur perdu le rendent vrai aussitôt, là où il est, à son allure ; il le reste jusqu'à ce qu'on le redemande.
    void roulerDUnBloc(int exemplaire, bool = true);
    bool dUnBloc(int exemplaire) const;
    float creve = 1;            // par combien l'air d'un pneu percé sort plus vite qu'en vrai ; au-delà de 1, il siffle, éclate, s'use à plat, et les explosions le percent. `vider` le remet à 1
    bool retourDUnBloc = true;  // redevenu vrai après un coup, il revient de lui-même d'un bloc
    // Un corps qui n'est pas là : le joueur à pied (Froler.inc). Ne change rien ; sans le décor ni le sol.
    struct Contact { V3 n{}; float fond = 0; V3 p{}, v{}; int exemplaire = -1; float masse = 0; };  // n : par où en sortir, unitaire ; v : l'allure de ce qui touche, m/s
    void contacts(V3 bas, V3 haut, float rayon, float masseMini, std::vector<Contact>&) const;      // tout ce que cette gélule traverse et qui pèse au moins cela, kg
    bool dessous(V3 p, float rayon, float portee, float masseMini, Contact&) const;                 // la première face où tenir sous ce point ; fond : à quelle distance
    // À la tête du temps, par grain
    int corps(int grain) const;  // -1 s'il est absent
    std::vector<int> ensembles() const;  // par grain, ce qui tient ensemble, collé ou articulé ; -1 s'il est absent
    const std::vector<int>& membres(int corps) const;
    int toucher(const std::vector<int>& grains, V3 origine, V3 direction, float& distance) const;  // le premier rencontré, ou -1
    float masse(int corps) const { return masseCorps(corps); }
    V3 positionTete(int grain) const;
    V3 vitesseTete(int grain) const;
    void bornes(int grain, V3& bas, V3& haut) const;
    // Les bouts qui portent ces grains, chacun une fois.
    void elan(const std::vector<int>& grains, V3 vitesse, V3 tours, bool remplace);  // m/s et rad/s
    void detacher(const std::vector<int>& grains);  // tout ce qui les relie au reste cède
    void deplacer(const std::vector<int>& grains, V3 decalage, const Pose& tour = {}, bool tous = true);  // ils s'y retrouvent, à l'arrêt ; tour : tournés de q autour du point p, d'un bloc

    double msDuDernier() const { return msDernier_; }  // le même, pour le dernier calcul seul
    double msParPas() const { return msPas_; }  // ms de calcul pour PAS secondes de jeu, quelle que soit la durée des pas
    size_t octetsEnregistres() const;
    // Ce qui a fait du bruit, dans l'ordre du temps. `premierBruit` : rang du premier encore en mémoire ; `monde` change quand tout repart de zéro.
    const std::vector<Bruit>& bruits() const { return bruits_; }
    size_t premierBruit() const { return oublies_; }
    int monde() const { return monde_; }
    const Matiere& leSol() const;
    Obstacle obstacle(V3 source, V3 oreille, int sauf = -1) const;  // `sauf` : l'objet qui sonne ne se cache pas lui-même
    std::vector<Paroi> parois() const;
    void feuillages(double t, std::vector<Bruit>&) const;  // ce que le vent et la chute font dire aux feuilles, à cette heure ; `Son` le relit quand rien d'autre ne bouge
    static constexpr double PAS = 1.0 / 480.0;
    static inline int gore = 2;      // 2 : la chair se tranche là où elle est touchée ; 1 : les membres et la tête ne se détachent qu'à leurs articulations ; 0 : ni membre perdu ni sang. À poser avant de jouer
    static inline int renforts = 3;  // cœurs qui aident quand les éclats sont une foule ; ne change jamais le résultat ; négatif, pour les essais : un seul, dans l'ordre inverse (`Envers.hpp`)
    static constexpr double MEMOIRE_S = 20;

private:
    struct Interne;
    struct Elans;
public:
    struct LienVif { int a, b; float aire; V3 centre; bool rompu; float energie = 0; V3 normale{0, 0, 0}; };
private:
    float tenue(const LienVif&, float creux = 0) const;  // l'énergie qui le rompt, J ; `creux` : la distance, m, sur laquelle le sol freine l'objet en même temps
    struct Absent { int grain; Pose pose; };
    std::unique_ptr<Interne> in_;
    std::unique_ptr<Mecanique> meca_;
    // Porter.inc : ce qui est immobile porte sa charge, ou cède.
    struct Portee; std::unique_ptr<Portee> portee_;
    bool porter(), calcule() const, immobile(int corps) const; void oublierCharges();
    float porteDuLien(const LienVif&, double* raideur, double* presse) const;
    std::vector<std::pair<int, V3>> auSol(const std::vector<int>& corps) const;
    float pese(int corps, size_t& sous) const;
    bool dresser(int corps, struct Charpente&, std::vector<int>& ensemble, uint64_t& nom, bool tout) const;
    struct PourLeFeu;
    std::unique_ptr<PourLeFeu> solide_;
    std::unique_ptr<Feu> feu_;
    std::vector<Exemplaire> exemplaires_;
    std::vector<Grain> grains_;
    std::vector<LienVif> liens_;
    std::vector<Absent> absents_;
    int pieces_ = 0;
    float g_ = 9.81f;
    double vue_ = 0, tete_ = 0, geste_ = 0, msPas_ = 0, msDernier_ = 0, dtAvant_ = 0;
    std::vector<Tir> tirs_;
    std::vector<Trou> trous_;
    std::function<bool()> suivi_; Menage menage_; int serre_ = 0, lourds_ = 0; double serreDepuis_ = 0; void serrer(); void figer(); void embarquerMorts(); bool paisible() const;  // tant qu'il suit
    std::vector<Impact> impacts_;
    std::unique_ptr<Debris> debris_;
    struct EnVol;
    std::vector<EnVol> vols_;
    Milieu milieu_;
    std::shared_ptr<const Decor> decor_;
    const Matiere& matiereFixe(int decor) const;  // du décor, ou de la terre
    // Le trajet d'une balle : calculé en entier au départ, puis refait chaque fois qu'elle rencontre vraiment quelque chose (noyau/Tirs.cpp).
    struct Coupe { int grain, corps; double a, b; V3 n; V3 lieu, sens; };  // d'où à où elle est dedans, la face d'entrée, et la même droite dans l'objet au repos
    float droitDevant(int exemplaire, V3 o, V3 d) const;  // m, sol compris ; -1 : le ciel
    bool degage(const std::array<double, 3>& a, const std::array<double, 3>& b, double large) const;
    std::vector<Coupe> coupes(const std::array<double, 3>& o, const std::array<double, 3>& d, double longueur, int sauf = -1) const;
    struct Fige { const Simulation& s; explicit Fige(const Simulation&); ~Fige(); Fige(const Fige&) = delete; };  // rien ne bouge tant qu'il vit
    void palper(int ex, V3 o, V3 d, float longueur, std::vector<Coupe>&, bool film = false,
                const std::vector<Pose>* decalage = nullptr, const std::vector<bool>* visible = nullptr) const;
    double rencontre(const EnVol&, double t0, double t1) const;  // l'heure où elle touche quelque chose, ou -1
    void lancerEnLAir(EnVol&) const;
    void traverser(EnVol&, Tir&, std::vector<Trou>&, std::vector<Impact>&) const;
    void prevoir(EnVol&, Tir&) const;
    void arriver(size_t vol, double t);
    Lame lame_;
    std::vector<Marque> marques_;
    std::vector<Pneu> pneus_;
    std::vector<int> eclatent_;  // exemplaire, pièce : verres trempés qui viennent de céder
    // Par où l'objet tenu entre dans sa place : `par` en sort, `recul` : de combien pour le redresser ; retrait : de combien le bras le retient de la main ; bute : depuis quand il n'avance plus, s ; droit : tracé une fois redressé.
    struct Voie { enum Etape { Recule, Redresse, Entre, Descend }; int ou = -1, rang = -1; V3 par{}, retrait{}; float recul = 0, bute = 0, coince = 0; int fois = 0; Etape etape = Recule; bool pres = false, droit = false; float lache = -1; };  // lache : une fois rangé, au plus bas où la main était au-dessus de ce qu'elle tient, m ; -1 avant
    struct { int grain = -1; V3 local{}, cible{}, main{}, allure{}; std::vector<std::pair<double, V3>> passe; signed char range = -1; float guide = 0, recul = 0; Voie voie{}; bool mene = false; int preneur = -1, tour = 0; float vif = 0; } tenu_;  // main : où elle est à ce pas ; range : pris dans sa place et pas encore sorti (1), hors d'elle (0), à voir (-1) ; guide : la part que prend le guidage ; recul : le plus loin qu'on l'en ait sorti, m ; mene : une pièce qui s'ouvre, menée sur son seul mouvement
    V3 vitesseMain() const;
    void freiner(double dt);
    Bilan bilan_;
    Vent vent_; Herbe herbe_;
    // Quand tout est posé, le temps enregistré s'arrête mais le vent continue : chaque pause ajoute sa durée ici.
    struct Pause { double t, cumul; };
    std::vector<Pause> pauses_;
    double tempsAir(double t) const;
    // Souffle.cpp : ceux qui se tiennent debout sans bouger. t1 et fin : quand il s'est réveillé, -1 s'il est encore tranquille.
    struct Debout {
        int ex = -1; double t0 = 0, t1 = -1, debut = 0, fin = 0;
        std::array<V3, 8> pivots{}; V3 devant{};
        std::vector<char> part;  // par grain : 0 s'il n'est pas à lui, sinon 1 + ce qui le porte
        mutable double lu = -1; mutable std::array<Pose, 7> decale{}; mutable bool vu = true;  // vu : sa respiration change l'image (`cadrer`)
    };
    std::vector<Debout> debouts_;
    std::vector<Pause> calmes_;  // la même horloge que le vent, mais pour eux : elle avance aussi sans vent
    double tempsCalme(double t) const;
    void veillerDebout();
    static void decaler(const Debout&, double T);
    void appuyerSurHerbe(double dt);
    void dansLHerbe(double dt);
    void installer();  // l'herbe se couche tout de suite sous ce qui vient d'être posé
    double resteHerbe_ = 0;
    void prendreLeVent();
    void commencer();
    void pas(double dt);
    void pousser(double dt);
    bool suite(double arret = 1e300);  // faux : une onde passe encore, à rappeler ; `arret` : l'heure à laquelle rendre la main, ms
    void couler(double dt);
    void roussir();
    void brider(double dt);  // ce qui bat dans ses attaches, pendant une explosion
    int decoupe(double dt) const;
    void borner(float dt);
    void assoupir(double dt);
    struct Reste { int pas = 0; double duree = 0, fin = 0; int frappe = -1; } reste_;  // les pas fins qu'il reste à faire avant `fin`, et la balle qui arrive alors
    struct Moitie { double dt = 0, ms = 0; std::vector<float> vitesses; bool charge = false, onde = false; double avant = 0, tete = 0, vue = 0; size_t marques = 0, bruits = 0; std::vector<std::pair<double*, double>> retenus; } moitie_;  // dt : le pas dont il ne reste que `suite`, 0 s'il n'y en a pas ; onde : arrêté pendant qu'elle passe ; avant : l'heure d'avant ce pas, la seule que l'on montre alors ; retenus : les marques et les bruits que ce pas a datés de cette heure-là, repoussés d'ici la fin, et leur vraie date
    int decoupes_ = 1, calme_ = 0;  // en combien de morceaux le dernier pas a été pris ; depuis combien de pas moins suffirait
    void frapper(Tir&);
    void eclater(int dedans, V3 p, float energie, bool soudure = false);
    bool souffler(const Souffle&, double t0, double t1, float& donne);
    struct Onde; std::unique_ptr<Onde> onde_;          // celle qui passe, d'une tranche à l'autre
    double arret_ = 1e300; bool tard() const;
    std::vector<char>* refaits_ = nullptr;             // pendant un souffle : les corps à refaire, tous ensemble à la fin (`reformer`)
    // Places.inc
    using Prise = std::vector<char>;  // par pièce : l'ensemble dont elle est, ce corps l'a presque entier
    Prise prise(int corps) const;
    bool placePour(const Place&, int porteur, int corps, float large, Prise& tenue, Pose& but, int& support) const;
    bool occupee(int corps, const Pose& but, const std::vector<int>& avec, float trop) const;
    void frayer(int corps, const Pose& ou, V3 sens, float course, const std::vector<int>& avec, bool autre);
    void tendre(double dt);
    struct Distance { float devant = 1e9f, autour = 1e9f; };  // m
    Distance portee(int grain, const Posture&, const Exemplaire&, const Pose& ou) const;
    void reprendre(int grain);
    int porteur(int arme) const;
    int ouvrirMains(int qui);
    void sortirEtui(int qui, int quoi, const Posture&);
    float guider(double dt, float& redresse);
    // Explosifs.inc
    struct Amorce { int ex, rang; EtatExplosif::Etape etape = EtatExplosif::Tenu; double fin = 0, releve = 0; float chaud = 0; bool reveil = false; };
    std::vector<Amorce> amorces_;
    std::vector<std::pair<double, std::vector<int>>> ouverts_;  // ce que chaque charge vient d'ouvrir : son onde l'a déjà poussé
    bool debout(int qui, Pose& ou) const;
    int vivant(int exemplaire, int piece) const;
    float quitte(int grain, int repere) const;
    bool couve() const, ouvertPar(int corps, double heure) const;
    void separer(int exemplaire, int piece);
    void reveiller(const Tir&);
    void reveiller(const Souffle&, float r0, float r1);
    void reveiller(double dt);  // par les éclats en vol
    void veiller(double dt);
    void detoner(int amorce);
    void disperser(const std::set<int>& exemplaires);  // leurs morceaux ne se cognent plus entre eux, le temps de s'écarter
    void ecarter();                                    // quand vient leur heure
    void resserrer(double dt);                         // et redeviennent solides un à un
    void tirerSurLaMain(double dt);
    void trouerSacs(const Tir&, size_t premiere);
    void raboter();
    void chocs(); void solder(double dt);
    void pression(const std::vector<float>& avant, double dt);
    // Ceder.inc : ce que la matière absorbe en se déformant. Rend l'énergie qui reste pour casser.
    float ceder(int corps, V3 point, V3 direction, float energie, float contact);
    void abimer(Traversee&);  // une plaque, un verre ou un pneu sur le chemin de la balle
    void souffler(Elans&, V3 p);
    struct Pliage; bool plier(Elans&, V3 p, Pliage&);  // faux s'il reste des tôles
    void redresser(Pliage&);                           // les corps neufs de tout ce qui a plié
    void tasser(int poids, const std::vector<int>& sous, float force);
    void reformer(int exemplaire, int piece, V3 p, float rayon);
    void durcir();
    void gonfler(double dt);
    int corpsDuPneu(const Pneu&) const; void percerPneu(Pneu&, V3 ou, float aire, bool boum), crevaisons(V3 p, float energie), pneusCreves(double T);  // Crever.inc
    void ecraser(double dt);
    bool plier(int corps, const std::vector<int>& touches, V3 v0, V3 w0, float energie, float supporte, V3& rendu);
    bool feuillage(int g) const { return exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].feuille > 0; }
    int fendre(std::vector<char>& touche);
    std::vector<std::pair<int, float>> fentes_;  // liens rompus dans le fil et l'énergie qui leur reste
    int eclater(std::vector<char>& touche);
    void marquer(Marque);
    int lamer(V3 oeil, V3 d0, V3 d1, float energie, double* faut);
    void entailler(int grain, V3 oeil, V3 d0, V3 b0, V3 n, float t0, float t1, float r0, float r1, int genre, float large, float creux, float ra = 0, float rb = 0);
    Elans onde(int corps, V3 point, float energie) const;
    int rompre(const Elans&, const std::vector<int>& brises = {});  // brises : un grain de chaque corps déjà en éclats
    int briser(int grain, V3 p0, V3 p1, float energie);
    int retenir(int corps, Elans& vitesses, const std::vector<float>& inv, std::vector<float>& recu, int tours = 60, float creux = 0, const std::vector<const LienVif*>& seuls = {});
    int retenir(const std::vector<LienVif*>& siens, Elans& vitesses, const std::vector<float>& inv, std::vector<float>& recu, int tours = 60, float creux = 0, const std::vector<const LienVif*>& seuls = {});  // les attaches entières d'un seul corps
    std::vector<int> front(int corps, int autre, float distance) const;
    V3 arreterNet(int corps, const std::vector<int>& touches, V3 v, V3 w, float supporte, V3 calme, float creux = 0);  // creux : de combien le sol s'est enfoncé, m
    std::vector<const LienVif*> cedent(int corps, const Elans&, const std::vector<float>& inv, float vite, float creux) const;  // ses attaches, freinées sur une distance
    float creuser(int corps, float energie, std::vector<int>& touches) const;
    void fermer(Elans&, const std::vector<int>& avant, const Tir&) const;  // un trou ne pousse pas ce qu'il perce
    void pousser(const Elans&);
    int battant(int grain, bool fermee) const;
    std::vector<char> enTrop(const Actif&, const Posture&) const;
    std::vector<int> ceindre(int qui, int quoi, const std::vector<int>& etui);
    void regrouper(std::vector<char>& touche);
    struct Moities;
    void tailler(int grain, V3 n, float d, int cote, Moities&) const;
    int scinder(int grain, V3 n, float d, Moities* pretes = nullptr, bool chair = false);
    // Dechirer.inc : un corps qu'une balle ou un souffle ouvre.
    struct Dechirure { double t; int exemplaire, segment; };  // segment : celui que son articulation ne tient plus ; -1 : un segment tranché
    std::vector<Dechirure> dechirures_;
    std::map<int, float> blessures_;  // J laissés dans la chair de chaque exemplaire
    // Sang.inc
    struct Plaie { double t, prochain; int grain; V3 p, n; float debit; };  // au repos du grain
    std::vector<Plaie> plaies_; std::vector<Tache> taches_;
    void tacher(int grain, V3 monde, float rayon, double t, float croit, float plaie = 0);
    void saigner(const Tir&, size_t premiere);
    void projeter(V3 p, V3 d, float force, int sauf, uint32_t graine);
    void ouvrir(const std::vector<int>& troncons, V3 ou, V3 sens, float force);
    void couler();
    bool contient(int grain, V3 repos) const;
    V3 pivot(int exemplaire, int segment) const;
    std::array<int, 19> troncons(int grain, double t) const;
    bool memeCorps(int a, int b) const;
    int segmentVu(int depuis, int segment) const;
    float section(int grain, V3& axe) const;
    float tientA(int grain) const;
    float dechirer(int grain, V3 ou, V3 sens, float energie, std::vector<int>& troncons, int combien);
    std::vector<int> dechirer(Tir&);
    void dechirer(const std::vector<std::pair<int, float>>& recus, V3 p);
    void arracher(int exemplaire, int segment);
    bool detacher(int exemplaire, int segment, V3 sens);
    void amollir(int exemplaire);
    // Planter.inc : ce qui est planté dans le sol, ce que chaque section porte, comment il plie au vent, et ses feuilles.
    bool aSaPlace(int corps) const;
    void desamarrer(JPH::BodyID);
    void amarrer();
    // Abattre.inc : ce que les balles et les éclats mangent d'un tronc, et comment ce qui n'a plus de racines tombe.
    void rongerBalle(int grain, V3 p0, V3 p1, float large, float energie);
    void rongerSouffle(int grain, V3 sens, V3 lieu, float aire);
    void rongerSouffle(V3 p, float energie, const std::vector<int>& grains, bool abri);
    void separer(bool un, V3 charge = {});
    void guetter(int corps);
    void chanceler(double dt);
    void deraciner(int corps);
    void lirePlante(Plante&, int corps, const std::vector<int>& pieds) const;
    bool charger(const std::vector<int>& corps, const std::vector<int>& rang, struct Charpente&, uint64_t& nom) const;  // ce qui tire dehors et ce que les racines tiennent ; faux : rien n'y tire
    uint64_t autour();                    // ce qui change une charge sans rien bouger : vent, main, feu, lame
    bool ventMenace();
    void planter(double dt);
    const Pose* pli(const std::vector<std::shared_ptr<const Plante>>&, int grain, double heure) const;  // nul : il ne plie pas
    void effeuiller(int grain, float combien, V3 vitesse);
    void effeuiller(const Elans&);
    void epoque();
    void enregistrer();
    std::unique_ptr<Tissu> tissu_;
    float masseCorps(int corps) const;
    std::vector<Bruit> bruits_; size_t oublies_ = 0; int monde_ = 0; uint32_t pasBruit_ = 0;
    std::vector<double> cassures_;  // par objet, sa dernière casse
    Vibrant vibrant(int grain) const;
    void noter(Bruit);
    void bruitsDuPas(double dt);
    void bruitDeCasse(const std::vector<int>& liens);
    void bruitDeTir(const Tir&, const Projectile&);
    void reculer(int canon, V3 bouche, V3 vers, float elan);  // N·s
    void bruitsDeBalle(const Tir&);
    void oublierBruits(double avant);
    void bruitDeCoup(int grain, V3 p, float marteau, float mise, float vitesse);
    void bruitDeLame(const std::vector<char>& coupe, int tranches, float energie);
    void bruitDePression(const std::vector<int>& fendus);
    void bruitsQuiDurent(double dt); void bruitDeRetrait(int exemplaire, int piece);
    void bruitsDeLiaison();
    std::function<Sort(const Atteinte&)> atteint_;
    void avancerMenes(double dt); void sortir();
    void heurterMenes();
    bool prendreBloc(int rang);  // Rouler.inc
    void avancerBlocs(double dt);
    void reprendreBloc(int exemplaire);
    bool vehiculeReveille() const;
    void reprendreBlocs(const std::vector<int>& grains);
    void atteindreMenes(const std::vector<Atteinte>&);
    std::vector<int> cedes_;  // attaches cédées pendant ce geste, pas encore entendues
};

}  // namespace sm
