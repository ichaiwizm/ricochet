#pragma once
// Une partie en cours. Tout ce qui change tient dans `Etat`, qui se copie : un repère de réveil est une copie, une sauvegarde l'écrit.
#include "Recit.hpp"
namespace traque {
/// Les valeurs qu'on règle à la main. Mètres et secondes, sur un sol neutre, intensité normale ; trois valeurs : douce, normale, terrible.
namespace reglage {
struct Trois { float d, n, t; float en(float i) const { return i < .5f ? d + (n - d) * 2 * i : n + (t - n) * (2 * i - 1); } };
constexpr float ACCROUPI = .75f, LENT = .8f, MARCHE = 1.6f, COURSE = 3.4f;                       // allures, m/s
constexpr float PORTEE_ACCROUPI = 1, PORTEE_LENT = 1.6f, PORTEE_MARCHE = 4.5f, PORTEE_COURSE = 11;  // d'un pas
constexpr float PORTEE_MANIVELLE = 5.5f, PORTE_DOUCE = 2, PORTE_NORMALE = 6, PORTE_BRUSQUE = 14, POIGNEE = 3, PRENDRE = 1.5f;
constexpr float SOUFFLE = .9f, SOUFFLE_PEUR = .9f, SOUFFLE_COURSE = 1.5f, SOUFFLE_REPRIS = 4.5f, SOUFFLE_COURT = 2.2f;
constexpr float RETENIR = 9, REPRENDRE = 6;            // secondes de souffle retenu ; secondes pour le retrouver tout entier
constexpr float LAMPE_CHARGE = 2.2f, LAMPE_TIENT = 16;
constexpr Trois OUIE{.8f, 1, 1.2f}, V_MARCHE{.45f, .54f, .66f}, V_CHERCHE{.19f, .225f, .28f}, V_POURSUIT{2.f, 2.5f, 2.9f};
constexpr Trois FORT{6, 4.5f, 3.5f}, REPOS{70, 45, 28}, SOUPCON{3, 2.2f, 1.6f}, TROP{5, 7, 10}, ELAN{1.1f, .8f, .65f};
constexpr float FACE = 4, DOS = 2.5f, SIGNE = .9f, BOUCHE = 20;    // jamais d'apparition plus près ; le signe précède toujours la saisie
constexpr float CHAMP = 60 * RAD, TOUCHE = .5f;   // il s'arrête à TOUCHE d'un corps, et le contourne à Chemins::EPAULE : un couloir d'un mètre trente le permet si l'on se colle au mur
}
enum class Mode : uint8_t { Ordre, Suspect, Enquete, Arrive, Cherche, Trop, Elan, Poursuit, Frole, Saisir };
enum class Consigne : uint8_t { Ronde, Garder, Passer, Reste };

struct EtatMobile {
    P3 p, p0, p1; float cap = 0, cap0 = 0, cap1 = 0, tan = 0, tan0 = 0, tan1 = 0, rou = 0, rou0 = 0, rou1 = 0, t = 0, en = 0; bool visible = true;
    float angle = 0, periode = 2, phase = 0;           // battement
    bool attend = false, attVisible = true; P3 attP; float attCap = 0, attTan = 0, attRou = 0;   // ce qui l'attend, quand on ne le regardera plus
};
struct EtatVue { float eclaire = 0, sombre = 0, hors = 0, loin = 1e9f; bool vu = false; };
struct EtatLampe { float a = 1, but = 1, vite = 0, tremble = 0; };
struct Fil { std::vector<int> pile; float reste = 0; };          // liste et rang, empilés
struct Tenu { int liste = 0, i = 0; float t = 0, reste = -1; P3 p; };
struct Pas { float dans = 0, force = 1; std::string matiere; };
struct Echo { int liste = 0, i = 0; float reste = 0, calme = 0; int restent = 0; std::vector<Pas> file; bool entendu = false; };
struct Affiche { int texte = 0; float reste = 0; };

struct EtatRodeur {
    bool present = false, immobile = false, inoffensif = false; P3 p; float cap = 0, vitesse = 0, phase = 0, tete = 0, penche = 0; Allure allure = Allure::Absente;
    Consigne consigne = Consigne::Ronde; Mode mode = Mode::Ordre, avant = Mode::Ordre; int ronde = -1, rang = 0, garde = -1, parListe = -1, parActe = 0, parRang = 0; std::vector<uint8_t> zone;
    float t = 0, pause = 0, repos = 0, sourd = 0, signe = 99, touche = 99, silence = 99, evite = 0, traverse = 0, progres = 0; int recherches = 0, echecs = 0, froles = 0;
    P3 dernier, but, eviteP, jalon; std::vector<P3> chemin; int i = 0, mur = 1 << 30; bool aEntendu = false;
};
struct Etat {
    Hasard h; double temps = 0;
    P3 corps, vitesse; float cap = 0, site = 0, yeux = 0, taille = 1.62f, enjambee = 0; bool gauche = false;
    float air = 1, essouffle = 0, reprise = 0, tSouffle = 0; bool retient = false, saoule = false;
    bool lampeTenue = false; float lampe = 0, elan = 0, manivelle = 0, tourne = 0, tManivelle = 0; bool posee = false; float poseeEn = 1, poseeReste = 0, poseeT = 0;
    std::vector<int> mains; int geste = -1; float gesteT = 0, gesteBruit = 0; P3 gesteP; int porte = -1; float porteT = 0;
    std::vector<EtatPorte> portes; std::vector<EtatMobile> mobiles; std::vector<EtatLampe> lampes; std::vector<EtatVue> vues; EtatLampe courant;
    std::vector<float> quand; std::vector<int> marques, faitsGestes, faitsRegles; std::vector<uint8_t> suivis;
    int etape = 0; float tEtape = 0; std::vector<Fil> fils; std::vector<std::pair<int, int>> attentes; std::vector<Tenu> tenus; std::vector<Echo> echos; std::vector<Affiche> affiches;
    int moment = 0; bool tenirMoment = false; float peur = 0, peurBas = 0, peurReste = 0, noir = 0, noirBut = 0, noirVite = 0, fin = -1, finEn = 3; bool fini = false;
    float fort = 0, tFort = 99, calme = 0, tAttire = 0; int sursauts = 0; EtatRodeur r;
};

struct Vise { enum Genre { Rien, Geste, Objet, Porte } genre = Rien; int i = -1; bool refus = false; std::string verbe; };

struct Partie {
    Lieu lieu; Recit recit; Echos echos; Chemins chemins; float intensite = .5f; bool prete = false;
    Etat e, repere; int saisies = 0; float saisie = -1, reveil = 0; bool nuit = false; int demandeRepere = -2;   // nuit : on joue les actes du réveil, rien n'est vu
    Vue vue; Rodeur rodeur; std::vector<Pose> poses; std::vector<Bruit> bruits; std::vector<Texte> textes; Vise vise;
    std::vector<std::string> cles;                     // « mobile/<id> », prêtes à rendre
    int coince = 0;                                    // pour le contrôle : nombre de fois où il a fallu le dégager

    void commencer(uint32_t graine); void avancer(const Entrees&, float dt); void montrer(float dt, const Entrees&);
    // Marcheur.cpp
    void marcher(const Entrees&, float dt); void souffler(const Entrees&, float dt); void eclairer(const Entrees&, float dt); void viser(); void agir(const Entrees&, float dt); void battants(float dt);
    bool passeJoueur(P3 de, P3 a) const; void ouvrir(int porte, float part, float en, bool claque, bool muet);
    // Rodeur.cpp
    void roder(float dt); void ecouter(P3 p, float portee, bool joueur); void ordonner(const Acte&, int liste, int i); bool paraitre(const Acte&); void allure(Allure); bool suivre(float v, float dt); bool bouche() const; void aller(P3); void signe();
    void ordre(float dt); void apaiser(); float fond() const; void eloigner(); P3 choisir(bool loin);
    // Histoire.cpp
    void raconter(float dt); bool vrai(const Condition&) const; void lancer(int liste); void jouer(Fil); void faire(const Acte&, int liste, int i); void changer(int etape); void arrive(Fait, int); void regards(float dt); void bruire(float dt); void deplacer(float dt); void afficher(int texte);
    bool tient(int objet) const { return std::count(e.mains.begin(), e.mains.end(), objet) > 0; }
    bool sursaute(const Acte&);
    int cleDe(const std::string& nom) const { for (size_t i = 0; i < recit.tenus.size(); ++i) if (recit.tenus[i] == nom) return 1000 + int(i); return 999; }
    // Communs
    P3 oeil() const { return {e.corps.x, e.corps.y, e.yeux}; }
    P3 ou(const Ou&) const; P3 position(Cible) const; bool champ(P3, float demi = reglage::CHAMP) const;
    void sonner(const std::string& recette, const std::string& matiere, P3 p, float force, int cle = 0) { bruits.push_back({recette, matiere, p, force, cle, cle ? uint32_t(cle) : e.h.brut() | 1u}); }
    /// Un bruit que le monde peut entendre. `portee` : jusqu'où il va par le chemin réel.
    void entendre(P3 p, float portee, bool joueur);
    void saisir(); void reveiller();
};
std::string ecrire(const Partie&); bool relire(Partie&, const std::string&);   // Sauvegarde.cpp
}  // namespace traque
