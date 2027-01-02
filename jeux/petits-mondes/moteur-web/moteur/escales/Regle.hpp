#pragma once
#include "Decouverte.hpp"
#include "Json.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace escales {
using sm::Json;
using std::string;
constexpr float pi = Promenade::PI;
inline float produit(P3 a,P3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
inline float doux(float t) { t=std::clamp(t,0.f,1.f);return t*t*(3-2*t); }
inline float borne(float x) { return std::clamp(x,0.f,1.f); }
inline P3 entre(P3 a,P3 b,float t) { return a+(b-a)*t; }
inline void exiger(bool ok,const string& message) {
    if (!ok) throw std::invalid_argument(message);
}
P3 position(const Json&);
void champs(const Json&,std::initializer_list<std::string_view>);

struct Cible {
    string nom;
    P3 centre{};                 // point d’intérêt au repos, en mètres
    P3 actuel{};                  // même point après la mise en place de la figure
    float rayon = 0;
    int pose = -1;
    int face = 0;                // 1 côté −Y, −1 côté +Y
    bool mobile = false;
    bool exacte = false;         // la surface peut déborder de la zone facile à toucher
};
struct Signal {
    P3 ou;
    float taille;
    Aspect aspect;
    bool relie;
};
struct Phase {
    string titre, phrase;
    std::vector<Signal> points;
    // Une consigne peut désigner une pièce sans la dévoiler par un repère.
    // Elle doit néanmoins laisser la pièce visible quand elle passe au premier plan.
    int preserver=-1;
    bool enHaut=false;           // tout le bas de la vue sert au jeu
    void marquer(P3 ou, Aspect a, float taille=1, bool relie=false) {
        points.push_back({ou,taille,a,relie});
    }
};

// Règles internes connues du lecteur. Les fiches ne contiennent que des données.
class Regle {
    PointageMonde pointage;
    bool surfaces = false;
protected:
    std::vector<Cible> cibles;
    float temps=0, depuis=0, inactif=0, retour=0;
    int dernier=-1;
    bool bon=false;
    string remarque;
    int cible(const string&) const;
    void commentaire(string texte, float duree, int i=-1, bool ok=false) {
        remarque=std::move(texte);retour=duree;dernier=i;bon=ok;
    }
    std::vector<Bruit> bruits;
    void bruit(const char* quand,P3 ou,bool proche=false) {
        if (bruits.size()<16) bruits.push_back({quand,{ou.x,ou.y,ou.z},proche});
    }
    void changer() { depuis=0;inactif=0;retour=0;dernier=-1; }
    virtual void lire(const Json& fiche,const JPAnimationMonde&,const Barque&)=0;
    virtual void suivre(Promenade&,const Barque&,float) {}
    virtual void decrire(Phase&,const Promenade&) const=0;
    virtual bool touche(int,Promenade&) { return false; }
    virtual bool admis(int,const Promenade&) const { return true; }
    virtual bool selection() const { return true; }
    P3 centre(int i) const { return cibles[i].actuel; }
    JPMobile geste(const JPAnimationMonde&,int i,P3 decalage,float cap=0,float tangage=0,float roulis=0) const;
    void deplacer(JPAnimationMonde&,int i,P3 decalage,float cap=0,float tangage=0,float roulis=0) const;
    void rejouer(JPAnimationMonde&,int i,double secondes) const;
    bool devant(const Cible& c,const Promenade::Vue& vue) const {
        return !c.face || c.face*(c.centre.y-vue.oeil.y)>.15f;
    }
public:
    virtual ~Regle()=default;
    std::vector<Bruit> entendre() { return std::exchange(bruits,{}); }
    bool ciblesDirectes() const { return selection(); }
    void monter(const Json&,const JPMonde&,const char*,std::vector<JPBloc>&,JPAnimationMonde&,const Barque&);
    void avancer(Promenade&,const Barque&,double);
    // Conduire un assemblage avant le calcul des lampes, de la vapeur et des faisceaux.
    virtual void animer(Barque& b,JPAnimationMonde& j,double t) { b.placer(j,t); }
    virtual double horloge(double t) const { return t; }
    virtual float roulement() const { return 1; }
    // Les meilleurs résultats, à garder d'une visite à l'autre, et le plus grand possible. Zéro : pas encore joué.
    virtual std::vector<int>* souvenirs() { return nullptr; }
    virtual int plafond() const { return 0; }
    virtual void placer(JPAnimationMonde&) const {}
    void situer(const JPAnimationMonde&);
    int pointer(const Promenade&,const JPAnimationMonde&,float x,float y,float allonge,bool precis) const;
    virtual bool guider(const Promenade&,Barque&,float,float,float) { return false; }
    bool agir(Promenade& p,int i) { if (!selection()) return false; if (i>=0) inactif=0; return touche(i,p); }
    Tableau tableau(const Promenade&, const JPAnimationMonde&, float allonge) const;
};
std::unique_ptr<Regle> constellations();
std::unique_ptr<Regle> courrier();
std::unique_ptr<Regle> traversee();
std::unique_ptr<Regle> album();
std::unique_ptr<Regle> conduite();
std::unique_ptr<Regle> veille();
std::unique_ptr<Regle> reparation();
std::unique_ptr<Regle> gue();
std::unique_ptr<Regle> carillon();
std::unique_ptr<Regle> regard();
}
