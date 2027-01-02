#pragma once
// L'état interne de l'établi et les points d'accroche des lots « bois » et « casse ». Rien d'ici ne sort vers la fenêtre.
//
// Un pas : avant() de chaque métier, la main, Jolt (qui appelle toucher()), apres() de chaque métier. Un seul fil, toujours le même ordre.
// - toucher() lit et répond ; il ne change rien au monde (Jolt tient tous les corps). Ce qui se change attend apres().
// - avant() et apres() peuvent tout : naitre, retirer, liaisons Jolt posées dans `monde`, vitesses, forces.
// Bois.hpp déclare `std::unique_ptr<Metier> nouveauBois();`, Casse.hpp `std::unique_ptr<Metier> nouvelleCasse();` : dès que ces fichiers existent, Monde.cpp les prend.
#include "Etabli.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <deque>
#include <map>
#include <set>
#include <unordered_map>
#include <utility>

namespace etabli {
inline constexpr double PAS = 1. / 1920;            // s ; 32 pas dans une image à 60 par seconde
inline constexpr float PESANTEUR = 9.81f;
inline constexpr uint32_t RIEN = 0xffffffffu, NEE = 100000;  // NEE : première forme née en jeu

inline JPH::Vec3 J(V3 a) { return {a.x, a.y, a.z}; }
inline JPH::Quat J(Q a) { return {a.x, a.y, a.z, a.w}; }
inline V3 E(JPH::Vec3Arg a) { return {a.GetX(), a.GetY(), a.GetZ()}; }
inline Q E(JPH::QuatArg a) { return {a.GetX(), a.GetY(), a.GetZ(), a.GetW()}; }

using Coquille = std::vector<V3>;                   // les points d'une coque convexe

/// Un objet de mondes/commun/etabli, lu une fois.
struct Modele {
    struct F { std::string nom, matiere, corps; uint32_t debut = 0, nombre = 0; float masse = 0; };
    std::string id; uint32_t premiere = 0;          // sa première forme dans la liste commune
    std::vector<F> formes; std::map<std::string, std::vector<Coquille>> coques;
    bool secours = false;                           // vrai : coques simples, l'objet n'est pas encore livré
    // Lieux, dans le repère de l'objet. objet.json peut les donner ; sinon ils se déduisent des coques.
    //   "prises": {"manche": {"de":[x,y,z], "a":[x,y,z], "rayon":0.015}}
    //   "places": {"frappe": {"p":[..], "n":[..], "rayon":0.014}, "griffe": {"p":[..], "n":[..]}}
    // griffe.p : fond de la fente, là où se loge la tige ; griffe.n : du fond de la fente vers la sortie des pointes.
    bool manche = false, frappe = false, griffe = false;
    V3 mancheDe, mancheA, frappeP, frappeN, griffeP, griffeN; float mancheRayon = .015f, frappeRayon = .014f;
};

/// Une pièce rigide. Toutes les formes d'un même objet y sont soudées, sauf celles que `corps` sépare et que `naitre` détache.
struct Corps {
    uint32_t id = RIEN; std::string objet; Matiere matiere = Matiere::Autre;
    JPH::BodyID jolt; bool vivant = false, fixe = false, ne = false; float masse = 0;  // ne : né en jeu, il disparaît en tombant de l'établi au lieu de revenir à sa place
    std::vector<std::pair<uint32_t, Pose>> pieces;  // rang dans Interieur::pieces, pose dans le repère du corps
    std::vector<Coquille> coques; std::vector<Matiere> matieres;  // par coque, dans le repère du corps
    Pose depart; float enfonce = 0;                 // de scene.json : mètres de clou déjà dans le bois
    float plante = 0;                               // tenu par « bois » : mètres de clou dans le bois à l'instant. > .002 : les doigts le lâchent ; retombé à 0 : la griffe le lâche
};

/// Un clou droit, qui se plante et se plie : clou, clou-terni, clou-rouille… Celui qui est livré déjà plié (clou-tordu) est un objet ordinaire.
inline bool estClou(const Corps& c) { return c.objet.starts_with("clou") && c.objet != "clou-tordu"; }

/// Une coque de choc déjà calculée, n'importe où : sur un autre fil si l'on veut. Elle ne sert qu'à un seul corps, qui y pose sa densité.
using CoquePrete = JPH::Ref<JPH::ConvexHullShape>;
CoquePrete construireCoque(const Coquille&);        // nulle : Jolt la refuse

/// Naissance d'un corps pendant le jeu : tesson, moitié de planche, clou tordu.
struct Naissance {
    std::string objet; Matiere matiere = Matiere::Autre; float masse = .01f; Pose pose; V3 vitesse, rotation;  // m/s au centre de masse, rad/s
    std::vector<Coquille> coques;                   // repère du corps
    std::vector<std::pair<uint32_t, Pose>> formes;  // ce qui se dessine : forme (livrée, ou née par `forger`), pose dans le corps
    bool fixe = false;
    std::vector<CoquePrete> pretes;                 // celles de `coques`, même rang et même nombre ; vide : Monde les construit
};

enum class Zone : uint8_t { Autre, Face, Griffe, Manche };  // ce qui touche, sur un outil

/// Un contact au pas en cours. `a` frappe (l'outil tenu, sinon le plus vif), `b` reçoit.
struct Contact {
    uint32_t a = RIEN, b = RIEN, coqueA = 0, coqueB = 0; Matiere ma{}, mb{}; Zone zone{};
    bool tenu = false;                              // `a` est dans la main
    bool choc = false;                              // vrai une seule fois par coup, au pas où les corps se rejoignent ; faux tant que l'appui dure
    int points = 0; V3 p[8]; float creux[8]{};      // points sur la surface de b, et enfoncement (négatif : pas encore touché)
    V3 centre, n;                                   // milieu des points ; normale unitaire sortant de b vers a
    V3 va, vb;                                      // vitesses au centre, juste avant
    float approche = 0, glisse = 0;                 // m/s : le long de n (positif : ils se rejoignent), et en travers
    float masse = 0;                                // kg, masse effective le long de n au centre, rotations comprises, sans la main ; b posé sur l'établi, ou clou planté : b ne recule pas et ne compte pas
    float energie = 0;                              // J, ½ masse approche²
    Pose poseA, poseB;                              // origines des corps à l'instant où ils se touchent
    const Coquille* formeA = nullptr; const Coquille* formeB = nullptr;  // points exacts des deux coques, chacune dans le repère de son corps
    float effort = 0;                               // N, force normale du pas précédent pour cette paire (estimée par le bilan des élans)
};

/// Ce que la matière répond. Laisser une valeur négative pour garder celle du couple de matières.
struct Reponse {
    float absorbe = -1;      // J pris par la matière pendant ce choc : le rebond en découle, jamais plus d'énergie qu'à l'arrivée
    float rebond = -1;       // ou directement le rapport des vitesses, 0..1
    float frottement = -1;
    bool traverse = false;   // la matière cède : ce contact ne repousse pas ; `absorbe` est alors retiré à `a` après le pas, le long de n
    float duree = -1;        // s, durée du contact pour le bruit ; sinon calculée
    float profondeur = 0;    // m, pour l'événement Choc
    bool muet = false;       // le métier écrit lui-même l'événement
};

class Interieur;
struct Metier {
    virtual ~Metier() = default;
    virtual void poser(Interieur&) = 0;             // la scène vient d'être posée ou remise : tout reprendre de zéro. Garder la référence
    virtual void avant(double) {}
    virtual void toucher(const Contact&, Reponse&) {}
    virtual void apres(double) {}
};

class Interieur {
public:
    virtual ~Interieur() = default;
    JPH::PhysicsSystem monde;
    std::deque<Corps> corps;                        // rang = id, jamais réutilisé
    std::vector<Piece> pieces;                      // rang = Piece::id, jamais réutilisé ; poses tenues par Monde
    std::deque<Modele> modeles; std::vector<std::pair<uint32_t, uint32_t>> formesLivrees;  // forme -> modèle, rang dans le modèle
    std::map<uint32_t, Forme> formes;               // nées en jeu ; Forme::version monte à chaque changement
    std::vector<Relief> reliefs;                    // tenus par « bois »
    std::vector<Evenement> evenements;              // ajouter à la fin ; vidé au début de chaque avancer()
    uint64_t pas = 0; double temps() const { return double(pas) * PAS; }

    // La main, à lire
    uint32_t outil = RIEN;                          // corps tenu dans la main droite
    uint32_t doigts = RIEN;                         // clou tenu debout par la main gauche
    bool enFrappe = false;                          // un coup part : du relâchement jusqu'au contact
    V3 but{}, butN{0, 1, 0}; float butVite = 0;       // pendant enFrappe : point et normale de la surface visée, vitesse prévue de la face au contact (m/s)
    struct Visee { bool sur = false, geste = false; V3 p{}, n{0, 1, 0}; float lache = 0, tenu = 0, plein = 0; } visee;  // un outil en main, avant même le clic, tous les 12 pas : où il tomberait, et à quelle vitesse (m/s) si l'on lâchait maintenant, un peu plus tard, ou à pleine levée ; 0 : ce coup-là ne peut plus venir ; geste : il se lève ou descend
    uint32_t arrache = RIEN;                        // clou pris dans la griffe ; la main tire dessus par une vraie liaison Jolt

    // Outils. naitre, retirer, recoquer : seulement dans poser, avant, apres.
    virtual uint32_t naitre(const Naissance&) = 0;
    virtual void retirer(uint32_t corps) = 0;       // disparaît, ses pièces deviennent invisibles ; un outil retiré quitte la main
    virtual void recoquer(uint32_t corps, std::vector<Coquille>, float masse, std::vector<CoquePrete> pretes = {}) = 0;  // nouvelle forme de choc, même corps ; reprendre ensuite ses liaisons
    virtual void rhabiller(uint32_t corps, uint32_t forme) = 0;      // remplace tout ce que le corps dessine par cette seule forme
    virtual Forme& forger() = 0;                    // forme neuve, id posé, à remplir ; référence stable
    virtual const Forme* patron(uint32_t forme) = 0;  // maillage livré, lu dans objet.bin ; celui de la coque tant que l'objet manque
    virtual void ignorer(uint32_t a, uint32_t b, bool) = 0;  // ces deux corps ne se touchent plus (clou dans sa planche)
    virtual void lacherDoigts() = 0;                // la main gauche ouvre
    virtual Pose pose(uint32_t corps) const = 0;    // origine du corps dans le monde
    virtual void pousser(uint32_t corps, V3 point, V3 impulsion) = 0;  // N·s, dans le monde
    JPH::Body* jolt(uint32_t c) { return c < corps.size() && corps[c].vivant ? monde.GetBodyLockInterfaceNoLock().TryGetBody(corps[c].jolt) : nullptr; }
    const Modele* modele(const std::string& id) const { for (auto& m : modeles) if (m.id == id) return &m; return nullptr; }
};
}  // namespace etabli
