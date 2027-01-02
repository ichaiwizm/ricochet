#pragma once
// Le mouvement voulu d'un personnage qui va quelque part, tiré de vrais humains captés (SOURCES-MOUVEMENTS.md) et choisi en direct.
// Rien n'est lu du monde physique et rien n'y est poussé : c'est une référence, que ses muscles suivent. Fabriqué par outils/mouvements.
#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>
#include <memory>
#include <span>
#include <vector>

namespace sm {
struct Actif;

// Dans le monde, à l'heure où on en est. Un segment au repos a pour orientation l'identité, comme son corps.
// 0 bassin, 1 lombaires, 2 thorax, 3 cou, 4 tête, 5-8 épaule bras avant-bras main gauches, 9-11 cuisse jambe pied gauches, 12-18 à droite.
struct PoseAllure {
    JPH::Vec3 p = JPH::Vec3::sZero();       // l'origine du bassin (Body::GetPosition) ; les autres s'y attachent par leurs pivots
    JPH::Vec3 v = JPH::Vec3::sZero();       // sa vitesse, m/s
    JPH::Quat q[19];
    JPH::Vec3 w[19];                        // rad/s, dans le monde
    bool pose[2] = {true, true};            // ce pied porte, à gauche puis à droite : sur le talon, à plat ou sur la pointe
    JPH::Vec3 appui[2];                     // le point de la semelle qui ne bouge pas, au sol
    float reste[2] = {0, 0};                // s avant que le pied en l'air se pose
    float presse = 1;                       // bousculé, il hâte ses pas : même allure, pas plus courts et plus fréquents
};

// La table des mouvements : constante, partagée par tous.
struct Prises {
    static constexpr int VOIES = 59, TRAITS = 27;
    struct Clip { char nom[16]; uint32_t debut, images, appui, appuis, qui; };  // `qui` : un bit par personnage qui s'en sert, 16 s'il tient un bâton
    struct Appui { float de, a, x, z, lacet; uint32_t pied; };  // 0 gauche, 1 droit, 2 le bâton
    float hz = 30, jambe = .85f;
    std::vector<Clip> clips;
    std::vector<Appui> appuis;
    std::vector<float> racine;              // x, z, lacet : points de courbe
    std::vector<int16_t> voies;
    float echelle[VOIES];
    // Ce que la recherche compare, par image et par sens (tel quel, puis en miroir).
    struct Image { uint32_t clip; float t, allure; uint8_t pose; uint16_t acteur; bool finit; float porte, vol; };  // finit : une course sans autre appui après lui ; porte, vol : ce qu'il reste à l'appui, puis ce qui se passe en l'air, s
    std::vector<Image> images;
    std::vector<bool> debout;                // cette prise ne quitte pas sa place
    struct Tour { float de = 0, a = 0, ecart = 0, allure = 0, vive = 0; };  // la boucle d'une prise de marche droite : deux poses du même pied, ce qui les sépare, et son allure ; a nul : aucune
    std::vector<Tour> tours;
    std::vector<float> traits;
    float moyenne[TRAITS], ecart[TRAITS];
    static std::shared_ptr<const Prises> lire(std::span<const char> octets);  // nul si le fichier n'est pas bon
};

class Demarche {
public:
    // Le corps qui bouge : au repos commun de sa fiche.
    struct Corps {
        JPH::Vec3 lien[19];                 // le pivot de chaque segment avec son père ; lien[0] : le milieu des hanches
        float bas[19][3], haut[19][3];      // butées, rad
        float semelle[8][2];                // le dessous du pied vu de côté, depuis la cheville, du talon à la pointe
        int sommets = 0, plat = 0;          // et la face qui pose à plat
        float roule[8];                     // où chaque sommet touche le sol quand la semelle roule dessus
        float jambe = .85f;                 // longueur de la jambe
        JPH::Vec3 baton = JPH::Vec3::sZero();  // le bout du bâton qu'il tient à droite, vu du poignet ; nul : rien
        uint32_t qui = 1;                   // sa démarche : 1 soldat, 2 mécanicienne, 4 tireuse, 8 villageois
        float masse[19] = {}; JPH::Vec3 centre[19];  // kg, et leur milieu au repos
        static Corps lire(const Actif&);
    };
    using Hauteur = float (*)(const void*, float x, float z);  // la hauteur du sol, m

    Demarche() = default;
    void commencer(std::shared_ptr<const Prises>, const Corps&, const PoseAllure& maintenant, float cap);  // part de la pose où il est
    void vouloir(JPH::Vec3 vers, float vite) { vouloir(vers, vite, 1e9f); }   // direction au sol et m/s ; 0 : s'arrêter ; appelable à chaque pas
    void vouloir(JPH::Vec3 vers, float vite, float face);                     // `face` : le cap où il regarde, s'il va de côté ou à reculons
    void presser(float p) { e_.presse = p; }  // plus de 1 : il hâte ses pas
    void decoller(bool b) { net_ = b; }       // presque sur place, un pied qui change de place quitte franchement le sol
    void sol(Hauteur f, const void* a) { hauteur_ = f; sol_ = a; }
    void avancer(float dt);                 // un pas du noyau ; aucun tirage au sort, aucune allocation
    void lire(PoseAllure& p) const { p = sortie_; }
    void recaler(const PoseAllure& reelle); // il a été bousculé puis s'est remis : la suite part de là, sans saut
    float cap() const { return e_.cap; }
    JPH::Vec3 racine() const { return JPH::Vec3(e_.x, 0, e_.z); }
    const char* prise() const { return prises_ ? prises_->clips[e_.clip].nom : ""; }  // pour les essais
    float temps() const { return e_.t; }
    bool miroir() const { return e_.miroir; }

private:
    static constexpr int ROT = 13, BRAS = 5;  // bassin, puis les douze articulations du haut ; les bras à partir de la cinquième
    struct Vue { float c[Prises::VOIES], d[Prises::VOIES], r[3], dr[3]; };
    struct Pied { JPH::Vec3 p; float lacet, tangage, roulis; };
    struct Suite { JPH::Vec3 o, v; };       // l'écart à résorber au moment du raccord, et sa vitesse
    struct Etat {                           // tout ce qui change ; se copie comme une valeur
        uint32_t clip = 0; bool miroir = false; float t = 0;
        float x = 0, z = 0, cap = 0;
        float ordre[2] = {0, 0}, voulu[2] = {0, 0}, vite = 0, face = 0, elan = 0; bool faceLibre = true;  // ordre : la vitesse demandée ; voulu et vite : celle qu'il vise en ce moment, à la portée de ses jambes ; elan : de 0 à 1, on lui demande de courir
        float vit[2] = {0, 0}, tourne = 0;  // la vitesse de la racine et du cap, monde
        float vire = 0, presse = 1, rythme = 1, foulee = 1, attente = 0, assiette = 0, vAssiette = 0, bas = 0, vBas = 0, tient = 0, large = 0, vLarge = 0, courant = 0, sien = 0;
        float loin[2] = {0, 0}, tire[2] = {0, 0};  // m, ce que ses pieds posés sont loin de ceux de la prise ; m/s, ce que son bassin en rattrape
        bool vole = false;
        JPH::Vec3 vol, vVol, aVol, G, vG;          // ce que la chute libre a déplacé, et son centre de masse
        float depuis = 9;                   // s depuis le raccord
        float haut = 0, bassin = 0, reveil = 0;  // la durée de celui du haut du corps, puis du bassin ; ce qui reste du départ
        int bras = -1; float tBras = 0, pasBras = 1, retardBras = 0, depuisBras = 9, hautBras = 0;  // la prise que ses bras continuent quand il tourne, où ils en sont, et leur raccord
        int tenue = -1;                     // la prise qu'il joue en boucle tant qu'on ne lui demande rien d'autre
        bool neuf = false;                  // l'ordre vient de changer : il peut changer de prise au prochain appui
        Suite rot[ROT], hanche, racine;
        JPH::Vec3 mou[2] = {JPH::Vec3::sZero(), JPH::Vec3::sZero()};  // rad/s, ses mains qui pendent
        JPH::Quat q[ROT]; JPH::Vec3 qw[ROT]; JPH::Vec3 h, hv;
        struct {
            bool pose = true; float x = 0, z = 0, lacet = 0, sol = 0, pente[2] = {0, 0}, vPente[2] = {0, 0};  // `pente` : du sol sous lui ; ses angles se comptent à partir d'elle
            Suite lieu, angle; float depuis = 9, duree = .1f, vif = .1f, touche = 9, arret = .035f; JPH::Vec3 vise = JPH::Vec3::sZero();
            Pied vu, vv; float charniere = 0, vCharniere = 0; Suite axe; float poids = 1, vPoids = 0, tenu = 1, fin = 0, vFin = 0, leve = 0, vLeve = 0, plie = 0, vPlie = 0, saut = 0;
        } pied[2];
        struct { bool pose = false, raccord = false; float x = 0, z = 0, depuis = 9, duree = .1f, tord = 0, vTord = 0, pli = 0, vPli = 0, monte = 0, vMonte = 0; Suite lieu{JPH::Vec3::sZero(), JPH::Vec3::sZero()}; JPH::Vec3 vu = JPH::Vec3::sZero(), vv = JPH::Vec3::sZero(); } canne;
    };
    std::shared_ptr<const Prises> prises_;
    Corps corps_;
    Etat e_;
    std::shared_ptr<const std::vector<float>> trop_;  // m, par prise qui se rejoue : ce que la jambe qui porte y a de plus long que la sienne
    float pas_ = 0;                         // m/s, l'allure de ses propres prises de marche ; 0 : aucune
    float course() const { return corps_.baton.LengthSq() > 0 ? 1.3f : 1.85f; }  // m/s : à partir d'ici, il se presse ; un vieil homme à son bâton, bien avant les autres
    float allure() const { return pas_ > 0 && e_.faceLibre && e_.vite > 1.05f && e_.vite < 1.8f ? pas_ : e_.vite; }
    PoseAllure sortie_; bool net_ = false;
    Hauteur hauteur_ = nullptr;
    const void* sol_ = nullptr;

    void voir(uint32_t clip, bool miroir, float t, Vue&) const;
    bool appui(uint32_t clip, bool miroir, int pied, float t, float& reste) const;
    void figure(Vue&) const;
    void separer(const Vue&, int premier);
    void balancer(float dt);
    void raccorder(uint32_t clip, bool miroir, float t, float duree = 0);
    int fidele() const;                     // la prise en boucle qui va à cette allure, -1 : aucune
    bool tenir();                           // en marche : vrai si rien n'est à chercher à cet instant
    void chercher(bool force);
    void poser(float dt, bool neuf);
    void appuyer(float dt, bool neuf, const Vue&, PoseAllure&);
    JPH::Vec3 rouler(float tangage, int* sommet = nullptr) const;
    JPH::Vec3 centre(const PoseAllure&) const;
    void pencher(float x, float z, float* g) const { constexpr float D = .10f; g[0] = (terrain(x + D, z) - terrain(x - D, z)) / (2 * D); g[1] = (terrain(x, z + D) - terrain(x, z - D)) / (2 * D); }
    float terrain(float x, float z) const { return hauteur_ ? hauteur_(sol_, x, z) : 0; }
};
}  // namespace sm
