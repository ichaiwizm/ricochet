#pragma once
// Vivre les gestes déclarés par un lieu : viser, ouvrir, s'asseoir, lire, prendre, regarder.
// Rien d'Apple ici. Un lieu sans fiche de gestes ne passe par aucune de ces lignes.
#include "FicheGestes.hpp"
#include "PointageMonde.hpp"
#include "Velocipede.hpp"

/// Où se tient un objet : son origine et son orientation (x, y, z, w).
struct PlaceMonde { P3 ou; float q[4] = {0, 0, 0, 1}; };

class GestesMonde {
public:
    /// Cherche `gestes.json` à côté du monde. Rend la raison du refus, vide si tout va ou s'il n'y a pas de fiche.
    /// À appeler avant de préparer le dessin : les objets qui vont bouger quittent leurs voisins immobiles.
    std::string ouvrir(const char* fichierMonde, const JPMonde& m, const char* octets, std::vector<JPBloc>& blocs, JPAnimationMonde& jeu);
    /// La même chose avec le texte de la fiche en main.
    std::string appliquer(const std::string& texte, const JPMonde& m, const char* octets, std::vector<JPBloc>& blocs, JPAnimationMonde& jeu);
    bool disponible() const { return !fiche_.gestes.empty(); }
    bool barre() const;                                    // une porte au moins ferme un passage
    bool passage(float x, float y, float rayon) const;     // à joindre aux obstacles de la promenade

    void avancer(Promenade& p, const JPAnimationMonde& jeu, double dt);   // remplace `p.avancer`
    void placer(JPAnimationMonde& jeu) const;              // après que l'animation du monde a avancé
    void prevenir(std::string_view mot);                       // ce que le village attend du visiteur, tant que cela dure
    void croiser(int pose, P3 ou);                         // un habitant qui marche, là où il est maintenant
    void regarder(Promenade& p, float dx, float dy);       // la main reprend toujours la tête
    void quitter(Promenade& p);                            // on remonte ou on descend ailleurs

    bool agir(Promenade& p, const JPAnimationMonde& jeu);  // faire ce que dit `verbe`
    bool annuler(Promenade& p);                            // refermer, cesser de regarder, se lever ; faux s'il n'y a rien à quitter
    void feuilleter(int sens);

    const std::string& verbe() const { return verbe_; }
    const std::string& dit() const { return dit_; }        // une phrase de l'histoire, le temps de la lire
    const GesteMonde* lecture() const { return activite_ == Lit ? &lu_ : nullptr; }
    int interlocuteur() const { const auto* g = lecture(); return g && g->parole ? poseDe(sujet_) : -1; }   // la pose à qui l'on parle, ou -1
    int page() const { return page_; }
    bool assis() const { return posture_ != Debout; }
    bool enSelle() const { return velo_.enSelle(); }
    const Velocipede& velo() const { return velo_; }
    void filtrerMarche(Promenade& p) { velo_.filtrerMarche(p); }
    int etape() const { return etape_; }

    /// Ce qui vient d'arriver, dans l'ordre. EcouteMonde.hpp en fait des sons ; vidé par qui le lit.
    /// Assoit et Releve : le mouvement commence. Assis et Leve : il est fini.
    struct Evenement { enum Quoi { Ouvre, Ferme, Assis, Leve, Ouvrage, Page, Referme, Prend, Pose, Regarde, Etape, Assoit, Releve } quoi; int rang; P3 ou; };
    std::vector<Evenement> evenements;

    // Ce que le contrôle du serveur relit.
    const FicheGestes& fiche() const { return fiche_; }
    P3 centre(int geste) const;                            // ce que l'on vise
    P3 siege(int geste) const;                             // les yeux, une fois assis
    float etendue(int geste) const;                        // demi-diagonale de l'objet
    P3 boite(int geste) const;                             // ses demi-côtés dans son dessin
    int poseDe(int geste) const;
    bool visible(int geste, P3 oeil, P3 cible, const JPAnimationMonde& jeu) const;
    std::vector<P3> endroits(const ConditionMonde& c) const;   // toutes les places de ce que la condition mesure
    bool ouvert(int geste) const;
    void mettre(int porte, bool ouverte);                  // sans attendre qu’elle tourne

private:
    struct Forme { int pose = -1; P3 milieu, demi; };      // la boîte dans le dessin de l'objet
    struct Mobile {                                        // un objet que les gestes ou les réactions déplacent
        int pose = -1, geste = -1;
        PlaceMonde repos, ici, avant; float part = 1;
        int place = -1;                                    // -1 l'origine, sinon le rang du dépôt
        float ouvert = 0; bool veut = false;               // les portes
        P3 but{}; float cap = 0, capRepos = 0, capBut = 0, avantDessin = 0, vitesse = 1; bool marche = false;   // les acteurs
        void repartir() { avant = ici; part = 0; }         // vers une nouvelle place, depuis là où il est
    };
    struct Visee { int geste = -1, depot = -2; };          // depot : -2 le geste lui-même, sinon une place où reposer
    enum Posture { Debout, SAssoit, Assis, SeLeve };
    enum Activite { Rien, Lit, Regarde };

    FicheGestes fiche_; PointageMonde pointage_;
    Velocipede velo_;
    bool proposeVelo_ = false;
    std::vector<Forme> formes_; std::vector<PlaceMonde> fixes_; std::vector<float> echelles_; std::vector<int> mobileDe_;   // par geste
    std::vector<Mobile> mobiles_; std::vector<int> acteurDe_;   // par réaction, son objet
    Posture posture_ = Debout; Activite activite_ = Rien;
    int siege_ = -1, sujet_ = -1, tenu_ = -1, page_ = 0, plusLoin_ = 0;
    float posee_ = 0, regarde_ = 0; double visee_ = 0;
    P3 levee_{}, depart_{}, arrivee_{};
    bool relache_ = false, guide_ = false; float capGuide_ = 0, siteGuide_ = 0;
    GesteMonde lu_;                                        // le texte ouvert, tel qu'il était à l'ouverture
    Visee vise_; std::string verbe_, dit_; float resteDit_ = 0;
    int etape_ = -1; std::vector<float> depuisIssue_, depuisReaction_; std::vector<char> faits_;

    void raconter(int etape);
    void signaler(Evenement::Quoi q, int rang, P3 ou);
    void lever(Promenade& p);
    void refermer(bool lu);
    void cesser(Promenade& p);
    void viser(const Promenade& p, const JPAnimationMonde& jeu);
    bool vraie(const ConditionMonde& c, const Promenade& p) const;
    void animer(const Promenade& p, float dt);
    void suivre(const Promenade& p, float dt);
    P3 cible(const Mobile& m) const;
    PlaceMonde auRepos(const Mobile& m, int place) const;   // place : -1 l'origine, sinon un dépôt
    PlaceMonde porte(const Mobile& m) const;
    bool dansLeSeuil(const GesteMonde& g, float x, float y, float rayon) const;
};
