#pragma once
// Debout par ses muscles : l'état d'un corps qui tient son équilibre. La commande est dans Equilibre.cpp.
#include <Jolt/Jolt.h>
#include <Jolt/Math/Quat.h>
#include <Jolt/Math/Vec3.h>

namespace sm {
// Rien ici ne pousse le corps : seuls des couples entre deux segments voisins, bornés par ce que des sujets ont donné au dynamomètre.
struct Equilibre {
    enum Etat { Debout, Pas, Marche, Chute, Tombe };
    // Lu une fois dans la posture de départ.
    bool actif = false;
    float masse = 0, taille = 0, bassin = 0;  // kg, m, hauteur du bassin sur les semelles
    JPH::Vec3 centre, pied[2];                // centre de masse et milieu des semelles, dans la posture
    int lien[19];                             // la liaison qui porte chaque segment

    Etat etat = Debout;
    float depuis = 0;    // s dans cet état
    float alerte = 0;    // s depuis que l'équilibre est menacé
    float calme = 0, enLAir = 0, seul = 0;
    float jambe[2] = {1, 1};  // ce qu'il reste de force à chacune
    int leve = 0, pas = 0;    // la jambe qui bouge, les pas faits depuis le dernier calme
    float duree = 0, cap = 0;
    bool ailleurs = false;    // ses pieds ne sont plus ceux de sa posture
    JPH::Vec3 biais = JPH::Vec3::sZero(), depart, cible, vers;
    JPH::Quat departQ, visee[3];
    JPH::Vec3 porte = JPH::Vec3::sZero(), elan = JPH::Vec3::sZero();  // l'allure de ce qui le porte, et comme elle change (m/s2)
    bool emmene = false;
    JPH::Vec3 retenue = JPH::Vec3::sZero();   // N : ce que ses mains lui rendent quand il s'agrippe
    // Le recul : ce que les coups d'avant lui font attendre du prochain, et ce qu'il sait d'une rafale avant de la tirer. N, à plat.
    JPH::Vec3 recul = JPH::Vec3::sZero(), attendu = JPH::Vec3::sZero();
    float epaule = 0, reste = 0;  // m, hauteur du canon au-dessus de son bassin ; s, encore à tenir
    float avance = 0;             // m : de combien son poids est passé devant
    bool suivi = false;       // visee tient l'image d'avant

    // La marche : où il va, et le pas en cours. `leve` est le pied qui passe, l'autre porte.
    bool va = false;          // on lui a dit d'aller en `ou`
    JPH::Vec3 ou, ref;        // ref : où devrait être le point de capture
    float vite = 1.3f;        // m/s voulus
    float allure = 0, tour = 0;            // m/s et rad/s du moment
    float periode = 0, deuxPieds = 0;      // s : le pas entier, et sa part sur les deux pieds
    float longueur = 0, voie = 0;          // m : du pas, et entre les deux pieds
    float derriere = 0, cote = 0;          // m : le pied resté derrière, depuis celui qui porte
    JPH::Vec3 sous;                        // le milieu de la semelle qui porte, à l'image d'avant
    JPH::Vec3 pousse;                      // le centre de pression voulu
    bool depart0 = false;                  // le tout premier pas
    bool passe = false, dernier = false, freine = false;   // le pied a quitté le sol ; c'est celui qui l'arrête
    float genou = 0;                       // rad : le genou du pied qui passe, quand il a quitté le sol
    float elanBras = 0;                    // 0 à 1 : la part de la marche dans les bras et le buste
};
}  // namespace sm
