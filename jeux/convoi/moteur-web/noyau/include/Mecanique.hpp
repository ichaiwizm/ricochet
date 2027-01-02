#pragma once
// Ce qui bouge dans un objet : les liaisons entre ses pièces, et une machine (moteur, boîte, roues) conduite ou non.
// Un objet sans liaison ni machine n'en paie rien.
#include <cmath>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace sm {
using V3 = std::array<float, 3>;

// Une liaison relie deux morceaux que rien d'autre ne tient. Repère : celui de l'objet au repos, mètres, newtons, radians.
enum class Genre { Charniere, Suspension, Roue, Arbre, Ressort, Cable, Engrenage, Courroie, Rotule, Differentiel };
// Differentiel : une liaison par demi-arbre, du porte-satellites (a) vers l'arbre (b) ; les deux d'un même porte-satellites vont par paire.
// Celles qui tiennent un corps à sa place ; les autres ne font que tirer ou entraîner.
constexpr bool retient(Genre g) { return g == Genre::Charniere || g == Genre::Suspension || g == Genre::Roue || g == Genre::Arbre || g == Genre::Rotule; }
struct Liaison {
    std::string id;
    Genre genre = Genre::Charniere;
    int a = 0, b = 0;              // a porte, b bouge
    V3 lieu{}, axe{0, 1, 0};       // Roue : l'axe autour duquel elle tourne en marche avant
    V3 lieu2{}, axe2{0, 1, 0};     // l'autre bout d'un ressort ou d'un câble ; l'axe de la deuxième roue dentée ou poulie
    float min = -4, max = 4;       // butées : angle d'une charnière, course d'une suspension ; au-delà de pi, libre
    float frottement = 0;          // N.m ; pour une glissière, N : ce que serre son joint
    float raideur = 0, amorti = 0; // N/m, N.s/m
    float charge = 0;              // force du ressort au repos, N
    float force = 1e9f;            // au-delà, la liaison cède, N
    float couple = 1e9f;           // Engrenage, Differentiel : casse au-delà ; Courroie : glisse au-delà ; Arbre : ce qui l'entraîne au plus, N.m
    float longueur = 0;            // câble tendu ; 0 : la distance au repos
    float rapport = 1;             // tours de b pour un tour de a
    float braque = 0;              // roue directrice : angle du volant à fond
    float rayon = 0, aplati = 0;   // roue : rayon gonflé, puis crevé
    float frein = 0;               // N.m, pédale à fond
    bool motrice = false;
    int suit = 0;                  // Arbre : 0 libre, 1 tourne avec le moteur, 2 avec la transmission
    // Rotule musculaire. Au repos X et Z basculent, Y tourne. Radians, N.m, N.m/rad et N.m.s/rad.
    V3 minimum{}, maximum{};
    float muscle = 0;
    bool zxy = false;  // flexion, écartement puis rotation axiale dans le membre fléchi
    // Charnière : ses butées suivent l'angle d'une autre, qui partage une pièce avec elle. Points triés : angle de l'autre, min, max ; au-delà d'eux, les siennes.
    struct Came { std::string liaison; std::vector<V3> points; int a = -1, b = -1; } came;  // a, b : les deux morceaux qui se touchent, l'arc et son levier ; l'un arraché, elle ne limite plus rien ; -1 : toujours là
};

// Un loquet : le pêne du battant se prend dans la gâche du bâti quand le battant arrive en place, et la tient jusqu'à sa force. Repère : l'objet au repos.
// `charge` : ce que le pêne oppose avant de céder le passage. Sans elle il ne se prend pas seul, il faut une main qui amène le battant : crochet, attache, grenouillère.
struct Loquet {
    int a = -1, b = -1;                         // morceau de la gâche, morceau du pêne
    V3 lieu{}, lieu2{};                         // la gâche ; la pointe du pêne, au même endroit battant fermé
    V3 axe{0, 0, 1}, axe2{0, 0, 1};             // le sens où le pêne entre, vu de la gâche puis du battant
    float course = .008f, travers = .005f;      // m : ce que le pêne parcourt pour entrer ; l'écart de côté que la gâche accepte
    float charge = 0, force = 1e9f;             // N ; au-delà de `force`, il casse
};
// Une porte, un capot, un hayon : ce qui bouge autour de sa charnière une fois ses verrous lâchés.
struct Ouverture { std::string id; int battant = -1; std::vector<int> liaisons; std::vector<std::pair<int, int>> verrous; std::vector<Loquet> loquets;  // rang de la pièce, rangs des liaisons, morceaux deux à deux
    // Une mallette posée grande ouverte : ses loquets sont loin de leurs gâches, et c'est au bout de sa course qu'elle est fermée.
    bool neeOuverte() const { for (auto& l : loquets) { float d = 0; for (int i = 0; i < 3; ++i) d += (l.lieu2[i] - l.lieu[i]) * l.axe[i]; if (d < -l.course) return true; } return false; }
};
// Où est cette charnière maintenant, dans le monde, et ce que la main en tient.
struct Gond { V3 lieu{}, axe{0, 1, 0}, main{}; float angle = 0, min = 0, max = 0; };

enum class Organe { Bloc, Radiateur, Reservoir, Allumage, Batterie, Carburateur, Courroie, Boite, Transmission, Freins, Direction, Conducteur, Nombre };
constexpr int ORGANES = int(Organe::Nombre);

// Un moteur à essence quatre temps et sa boîte. Par défaut, celui d'une Renault 4 GTL : 1 108 cm3, 34 ch à 4 000 tr/min, 7,6 mkg à 2 500 (autotitre.com).
struct FicheMachine {
    bool presente = false;
    std::array<int, ORGANES> pieces;  // rang de la pièce qui tient ce rôle, -1 : l'objet n'en a pas et s'en passe
    float cylindree = 1.108e-3f, coupleMax = 74.5f, regimeCouple = 2500, regimePuissance = 4000, partPuissance = .8f;  // couple à ce régime / couple maximal
    float ralenti = 750, regimeMax = 4800;       // tr/min
    float inertie = .13f;                        // kg.m2, volant compris (estimation)
    float demarreur = 0;                         // N.m au vilebrequin, à l'arrêt ; 0 : d'après la cylindrée
    float essence = 25, eau = 5.5f;              // kg, pleins
    float capaciteBloc = 4.4e4f;                 // J/K : 95 kg de fonte
    float refroidissement = 420;                 // W/K, radiateur en plein vent (calculé pour tenir 90 à 95 °C à pleine charge)
    std::vector<float> rapports{3.8f, 2.06f, 1.36f, 1.03f};  // estimation
    float arriere = 3.8f, pont = 4.1f, embrayage = 115;  // N.m au plus
    float passage = .3f;                         // s, débrayé à chaque changement de rapport ; une boîte de camion en demande près d'une seconde (estimation)
    float courte = 0;                            // boîte de transfert : ce que sa gamme courte démultiplie de plus ; 0, il n'en a pas
    FicheMachine() { pieces.fill(-1); }
    // Les frottements à vaincre suivent la cylindrée : 75 N.m pour 1,1 litre, 530 pour 7,8 (estimation).
    float lanceur() const { return demarreur > 0 ? demarreur : 75 * (cylindree / 1.108e-3f); }
};

// Ce que demande le conducteur. Sans conducteur, personne ne l'écoute.
struct Commande { float gaz = 0, frein = 0, volant = 0; int sens = 1; };  // 0..1, 0..1, -1 gauche..1 droite ; 1 avant, 0 point mort, -1 arrière

enum class Arret { Aucun, PasDemarre, Cale, PlusDEssence, PlusDEtincelle, PlusDAir, Serre, Coupe };
struct EtatMachine {
    int exemplaire = -1;
    float regime = 0, vitesse = 0, temperature = 20, essence = 0, eau = 0, cuve = 0;  // tr/min, m/s, °C, kg ; cuve : l'essence du carburateur
    float couple = 0;                                // N.m rendus par le moteur
    float gaz = 0, frein = 0, volant = 0, air = 1;   // là où sont vraiment les pédales et le volant
    int rapport = 0;                                 // -1 arrière, 0 point mort
    bool tourne = false, etincelle = false, conducteur = false, courte = false;  // courte : la gamme courte est prise
    Arret arret = Arret::PasDemarre;
    std::array<float, ORGANES> sante{};              // 1 intact, 0 hors d'usage ou arraché
};
enum class Fluide { Essence, Eau, Vapeur };
struct Fuite { int exemplaire, grain; Fluide fluide; V3 lieu, jet; float debit; };  // là où elle sort, m/s, kg/s

// L'énergie qu'il faut pour rompre des boulons ou une soudure : force à la rupture fois l'allongement.
constexpr float energieRupture(float section, float rm, float allongement, int nombre = 1) { return section * rm * allongement * nombre; }

// La fiche d'une liaison et d'une machine, lue par qui sait lire du JSON : nombre(clé, float&), vecteur(clé, V3&), texte(clé) laissent la valeur si la clé manque.
template <class N, class W, class T> void lireLiaison(Liaison& l, N nombre, W vecteur, T texte) {
    static constexpr const char* noms[] = {"charniere", "suspension", "roue", "arbre", "ressort", "cable", "engrenage", "courroie", "rotule", "differentiel"};
    l.id = texte("id");
    std::string g = texte("genre");
    for (int i = 0; i < int(std::size(noms)); ++i) if (g == noms[i]) l.genre = Genre(i);
    float a = 0, b = 0, m = 0, s = 0;
    nombre("a", a); nombre("b", b); nombre("motrice", m); nombre("suit", s);
    l.a = int(a); l.b = int(b); l.motrice = m > 0; l.suit = int(s);
    vecteur("lieu", l.lieu); vecteur("lieu2", l.lieu2); vecteur("axe", l.axe); vecteur("axe2", l.axe2);
    if (l.genre == Genre::Rotule) {
        nombre("muscle", l.muscle); vecteur("minimum", l.minimum); vecteur("maximum", l.maximum);
        l.zxy = texte("ordre") == "ZXY";
    }
    for (auto [k, x] : {std::pair<const char*, float*>{"min", &l.min}, {"max", &l.max}, {"frottement", &l.frottement}, {"raideur", &l.raideur}, {"amorti", &l.amorti}, {"charge", &l.charge}, {"force", &l.force}, {"couple", &l.couple}, {"longueur", &l.longueur}, {"rapport", &l.rapport}, {"braque", &l.braque}, {"rayon", &l.rayon}, {"aplati", &l.aplati}, {"frein", &l.frein}}) nombre(k, *x);
}
// "came": {"liaison": id, "points": [[angle, min, max], …], "a": morceau, "b": morceau} ; `points(i)` : le i-ème.
template <class P> void lireCame(Liaison& l, std::string liaison, int n, P points, float a = -1, float b = -1) {
    l.came = {std::move(liaison), {}, int(a), int(b)}; for (int i = 0; i < n; ++i) l.came.points.push_back(points(i));
}
template <class N, class W> Loquet lireLoquet(N nombre, W vecteur) {
    Loquet l; float a = -1, b = -1;
    nombre("bati", a); nombre("battant", b); l.a = int(a); l.b = int(b);
    vecteur("lieu", l.lieu); vecteur("axe", l.axe); l.lieu2 = l.lieu; l.axe2 = l.axe; vecteur("lieu2", l.lieu2); vecteur("axe2", l.axe2);
    nombre("course", l.course); nombre("travers", l.travers); nombre("charge", l.charge); nombre("force", l.force);
    return l;
}
template <class N, class P> void lireMachine(FicheMachine& f, N nombre, P piece) {  // piece(rôle) : rang de la pièce, ou -1
    static constexpr const char* roles[ORGANES] = {"bloc", "radiateur", "reservoir", "allumage", "batterie", "carburateur", "courroie", "boite", "transmission", "freins", "direction", "conducteur"};
    f.presente = true;
    for (int o = 0; o < ORGANES; ++o) f.pieces[o] = piece(roles[o]);
    for (auto [k, x] : {std::pair<const char*, float*>{"cylindree", &f.cylindree}, {"coupleMax", &f.coupleMax}, {"regimeCouple", &f.regimeCouple}, {"regimePuissance", &f.regimePuissance}, {"partPuissance", &f.partPuissance}, {"ralenti", &f.ralenti}, {"regimeMax", &f.regimeMax}, {"inertie", &f.inertie}, {"demarreur", &f.demarreur}, {"essence", &f.essence}, {"eau", &f.eau}, {"capaciteBloc", &f.capaciteBloc}, {"refroidissement", &f.refroidissement}, {"arriere", &f.arriere}, {"pont", &f.pont}, {"embrayage", &f.embrayage}, {"passage", &f.passage}, {"courte", &f.courte}}) nombre(k, *x);
}
}  // namespace sm
