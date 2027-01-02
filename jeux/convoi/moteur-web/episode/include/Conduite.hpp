#pragma once
// Un véhicule du convoi, le vrai : il tourne le volant et appuie sur les pédales, la physique fait le reste.
#include "Episode.hpp"

namespace ep {
struct Engin : Vehicule {
    // `rang` : l'exemplaire déjà posé dans la scène ; `devantLui` : qui le précède, ou nul.
    Engin(sm::Simulation&, int rang, const Lieu&, const Engin* devantLui = nullptr);
    static sm::Pose place(const Lieu&, float avancee);  // où le poser sur la route pour qu'il la suive
    void rouler(float vitesse) override { voulu_ = vitesse; }
    void fuir() override { voulu_ = 14; fuit_ = true; }
    void stopper() override { voulu_ = 0; serre_ = !conducteur_; }  // sans conducteur : un autre serre le frein
    float avancee() const override { return avancee_; }
    bool roule() const override { return std::abs(vite_) > .4f; }
    bool peutRouler() const override { return conducteur_ && !panne_ && !brule_; }
    bool cale() const override { return conducteur_ && panne_ && !brule_ && !parti_; }
    bool barre() const override { return renonce_ && cale(); }
    V3 position() const override { return p_; }
    V3 devant() const override { return d_; }
    float vitesse() const override { return vite_; }
    float longueur() const override { return long_; }
    int exemplaire() const override { return ex_; }
    bool brule() const override { return brule_; }
    void partir();                          // retiré de la scène : il n'arrête plus rien, ni les regards ni les pas
    void conducteur(bool vivant) override;
    void abris(std::vector<Abri>&) const override;
    bool cache(V3 a, V3 b) const override;
    void avancer(double dt) override;
    float ecart() const { return ecart_; }  // m, de côté, de la ligne qu'il veut suivre
    bool eteint() const { return eteint_; } // arrêté, moteur coupé : il ne coûte presque plus rien
    bool contourne() const { return cote_ != 0; }
    const sm::EtatMachine& machine() const { return m_; }

private:
    V3 surRoute(float s, V3* sens = nullptr) const;
    bool libre(float s, float cote) const;
    struct Gene { float ou = 1e9f, leger = 1e9f, allure = 0; int qui = -1; };  // m devant lui ; leger : ce qu'il poussera ; qui : l'exemplaire, -1 : le lieu
    Gene gene(float de, float vers, float x0, float x1, bool choix) const;
    const Engin* vif(int ex) const;         // un de ceux qui le précèdent, s'il peut encore rouler
    void regarder(double dt);
    bool perdu() const;                     // moteur éteint : ce qu'il a reçu l'empêcherait de repartir
    int montes() const;                     // ses pneus encore en place
    void renoncer();                        // la route est barrée : il coupe tout, et ses hommes descendent
    bool renonce_ = false; int roues_ = 0;
    double veille_ = 0, bute_ = 0; float barre_ = 1e9f, leger_ = -1e9f, objet_ = 0, allure_ = 0; int qui_ = -1, essaye_ = 0; bool regarde_ = false;  // barre_, leger_, objet_ : m sur la route
    sm::Simulation& s_; int ex_, caisse_ = 0; const Lieu& lieu_; const Engin* devant_;
    std::vector<float> cumul_;
    std::vector<int> cabine_; std::vector<float> profil_;  // le plus haut de sa caisse, par demi-mètre depuis l'avant
    V3 p_{}, d_{1, 0, 0};
    float voulu_ = 0, avancee_ = 0, vite_ = 0, ecart_ = 0, cote_ = 0, decale_ = 0, long_ = 7, empattement_ = 3, braque_ = .5f, haut_ = 1.4f, large_ = 1.1f;
    double attend_ = 0, bloque_ = 0, essai_ = 0, chaud_ = 0, reste_ = 0; int essais_ = 0, moteur_ = -1;
    bool conducteur_ = true, panne_ = false, brule_ = false, fuit_ = false, talus_ = false, serre_ = false, eteint_ = false, parti_ = false; double pose_ = 0; float avant_ = 1, plusHaut_ = 1.4f;
    sm::EtatMachine m_;
    void pneus(float dt);                   // ce que ses pneus crevés lui font
    std::vector<float> mous_; float tire_ = 0, secousse_ = 0, surpris_ = 0, volant_ = 0; int morts_ = 0; bool aPlat_ = false;  // tire_, secousse_ : part du volant, à droite positif ; surpris_ : s avant qu'il ne corrige ; aPlat_ : trop de pneus morts pour rouler
};
}  // namespace ep
