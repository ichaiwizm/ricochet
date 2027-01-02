#pragma once
#include "Encre.h"
#include "Promenade.hpp"
#include <array>
#include <string_view>

// Vélo d'une promenade. Les points d'appui, la direction et la transmission
// se calculent en mètres et en secondes. Seuls ouvrir et placer lisent Encre.
class Velocipede {
    enum Piece { Cadre, Arriere, Fourche, Avant, Pedalier, Gauche, Droite,
                 Bequille, FreinG, FreinD, Nombre };
    struct Pivot {
        JPUInt mobile = 0;               // numéro à partir de 1, comme parPose
        JPVec4 centre{}, axe{};
        JPRigide tourne(float angle) const {
            return jpMouvement::rotation(axe, centre, angle);
        }
    };
    std::array<Pivot, Nombre> pieces{};
    JPPose origine{};
    float rayon = 0, empattement = 0, arriere = 0;

    struct Etat {
        P3 contact{};                    // roue arrière, au sol
        float cap = 0, pente = 0, vitesse = 0, braquage = 0, inclinaison = 0;
        float roueAr = 0, roueAv = 0, manivelle = 0, leviers = 0, pied = 0;
        P3 devant() const { return {std::cos(cap), std::sin(cap), 0}; }
    } etat;
    bool actif = false, monte = false, arret = false, bloque = false;
    float manoeuvre = 0, coteManoeuvre = 0;
    float attenteRecul = 0, tenirAvant = 0, tenirCote = 0;
    double reste = 0;
    static constexpr double DUREE = 1. / 120;

    static constexpr float TOUR = 2 * Promenade::PI;
    static constexpr float LIMITE = .83f;     // environ 48° à allure de marche
    static constexpr float HAUTEUR = 1.482f;  // œil assis
    static constexpr float SITE = -.302f;
    static constexpr float G = 9.81f;
    static constexpr float PAS = float(DUREE);

    static P3 gauche(P3 d) { return {-d.y, d.x, 0}; }
    static float scalaire(P3 a, P3 b) { return a.x*b.x + a.y*b.y; }
    static float ramener(float x, float delta) {
        return x - std::clamp(x, -delta, delta);
    }
    static float tourner(float angle, float delta) {
        return std::remainder(angle + delta, TOUR);
    }

    // Le corps de la promenade emploie la grille dilatée de son rayon. On la
    // balaie de pneu à pneu, avec les deux extrémités et les bords du cintre.
    // Les ruptures franchissables à pied (escalier) ne le sont pas à vélo.
    bool appuis(const Promenade& p, Etat& q) const {
        const auto d = q.devant(), g = gauche(d);
        const float h = p.sol.douce(q.contact.x, q.contact.y);
        if (std::abs(h - q.contact.z) > .115f) return false;
        q.contact.z = h;
        const float ecart = empattement * std::cos(q.pente);
        const P3 avant = q.contact + d*ecart;
        const float niveau = p.sol.douce(avant.x, avant.y);
        if (std::abs(niveau - h) > ecart * .34f) return false;
        q.pente = std::atan2(niveau - h, ecart);
        float dernier = p.sol.en(q.contact.x, q.contact.y);
        const int n = int(std::ceil(ecart / .085f));
        for (int i = -1; i <= n + 1; ++i) {
            const P3 a = q.contact + d*(ecart*i/n);
            const float z = p.sol.en(a.x, a.y);
            if (std::abs(z - dernier) > .115f || !p.tient(a.x, a.y, z)) return false;
            dernier = z;
        }
        // Le guidon passe plus loin que le pneu dans les virages.
        const float lateral = -.15f*std::sin(q.braquage) - .88f*std::sin(q.inclinaison);
        for (float cote : {-.075f, .075f}) {
            const P3 a = q.contact + d*(ecart*.76f) + g*(lateral+cote);
            if (!p.tient(a.x, a.y, h + (niveau-h)*.76f)) return false;
        }
        return true;
    }

    // Contre un muret ou un pot, continuer d'avancer fait pivoter le vélo du
    // pied vers l'issue la plus proche, ou du côté demandé par les flèches.
    void degager(const Promenade& p, float cote) {
        float sens = 0;
        for (int k = 1; k <= 36 && !sens; ++k) for (float s : {1.f, -1.f}) {
            if (s*cote > .2f) continue;
            Etat e = etat;
            e.cap = tourner(e.cap, s*k*.0872f);
            e.contact = e.contact + e.devant()*.16f;
            if (appuis(p, e)) { sens = s; break; }
        }
        if (!sens) sens = cote > .2f ? -1 : 1;
        if (!pivoter(p, sens, .95f, 0)) { manoeuvre = .42f; coteManoeuvre = sens; }
    }

    bool pivoter(const Promenade& p, float sens, float angle, float recul) {
        Etat e = etat;
        e.cap = tourner(e.cap, sens*PAS*angle);
        e.contact = e.contact - e.devant()*(recul*PAS);
        if (!appuis(p, e)) return false;
        etat = e;
        return true;
    }

    void pas(const Promenade& p, float avant, float cote) {
        // Le pneu touche déjà : reculer d'un pas, pour trouver la place de tourner.
        if (manoeuvre > 0) {
            manoeuvre -= PAS;
            if (avant > 0 && !arret && (pivoter(p, coteManoeuvre, .95f, .55f) || pivoter(p, 0, 0, .55f) ||
                                        pivoter(p, coteManoeuvre, .95f, 0))) return;
            manoeuvre = 0;
        }
        // La pression sur le frein arrête d'abord la roue. À l'arrêt, un
        // appui prolongé permet de se dégager en poussant du pied en arrière.
        const float v = etat.vitesse, u = std::abs(v);
        if (avant >= 0 || v > .015f || arret) attenteRecul = 0;
        else attenteRecul += PAS;
        const bool recule = attenteRecul >= .38f || (v < 0 && avant < 0 && !arret);
        const bool freine = arret || (avant < 0 && !recule) || (avant > 0 && v < 0);
        const float demande = freine ? 1.f : 0.f;
        etat.leviers += (demande-etat.leviers) * (1-std::exp(-PAS*32));
        etat.pied = std::min(1.f, etat.pied + PAS/.24f);

        // Le frein et le virage se partagent la même adhérence. En prenant de
        // la vitesse le braquage diminue, sans inverser le sens des flèches.
        const float appui = G*std::cos(etat.pente), adherence = .67f*appui;
        const float frein = std::min(5.15f, adherence*.88f)*etat.leviers;
        const float lateral = std::min(4.5f, std::sqrt(std::max(0.f, adherence*adherence-frein*frein)));
        const float maxi = std::min(LIMITE, std::atan2(lateral*empattement, v*v));
        const float ordre = -cote*maxi;
        const float angle = std::clamp(etat.braquage+(ordre-etat.braquage)*(1-std::exp(-PAS*12)), -maxi, maxi);
        const float courbure = std::tan(angle)/empattement;
        const float disponible = std::sqrt(std::max(0.f, adherence*adherence - v*v*v*v*courbure*courbure));
        // Effort d'une démultiplication courte, roue libre et résistance de
        // l'air. L'équilibre au repos est assuré par un pied au sol.
        const float pedale = freine ? 0.f : std::max(0.f, avant);
        float effort = pedale * std::max(0.f, 2.85f - .068f*u*u);
        if (recule) effort = -2.6f;
        const float pente = G*std::sin(etat.pente);
        const float perte = .014f*appui + .016f*v*v;
        float vitesse = v + PAS*(std::clamp(effort,-disponible,disponible) - pente);
        vitesse = ramener(vitesse, PAS*(perte + std::min(frein,disponible)));
        if (!recule && v >= 0 && vitesse < 0) vitesse = 0;
        if (v < 0 && (freine || avant == 0)) vitesse = std::min(0.f, ramener(vitesse, PAS*3.6f));
        if (u < .025f && !pedale && !recule) vitesse = 0;
        vitesse = std::clamp(vitesse,-.95f,7.6f);

        // Arc exact de la roue arrière. Les roues ne tournent que pour la
        // distance effectivement parcourue, jamais contre un obstacle.
        Etat q = etat;
        const float chemin = .5f*(v+vitesse)*PAS;
        const float cap = chemin*courbure, milieu = q.cap + .5f*cap;
        const float rayonArc = std::abs(cap) > 1e-5f ? 2*std::sin(.5f*cap)/cap : 1.f;
        q.contact = q.contact + P3{std::cos(milieu), std::sin(milieu), 0} *
                    (chemin*rayonArc*std::cos(q.pente));
        q.cap = tourner(q.cap, cap);
        q.vitesse = vitesse;
        q.braquage = angle;
        const float penche = -.60f * std::atan2(v*v*courbure, appui);
        q.inclinaison += (penche-q.inclinaison)*(1-std::exp(-PAS*9));
        if (!appuis(p, q)) {
            etat.vitesse = 0;
            etat.inclinaison = ramener(etat.inclinaison, PAS*1.6f);
            if (avant > 0 && !arret) degager(p, cote);
            return;
        }
        q.roueAr = tourner(q.roueAr, chemin/rayon);
        q.roueAv = tourner(q.roueAv, chemin/(rayon*std::cos(angle)));
        if (pedale > 0 || chemin < 0) q.manivelle = tourner(q.manivelle, chemin/(rayon*2.35f));
        etat = q;
    }

    // Un mur fin, une marche ou un battant fermé ne doivent jamais être
    // franchis en quittant le vélo. Essayer aussi le côté opposé au quai.
    bool sortie(const Promenade& p, P3& place) const {
        const P3 d = etat.devant(), g = gauche(d);
        for (float devant : {.30f, .07f, .53f, -.16f}) for (float cote : {1.f, -1.f}) {
            P3 o = etat.contact + d*devant;
            const P3 destination = o + g*(.69f*cote);
            if (!libre(destination.x,destination.y,Promenade::CORPS+.035f)) continue;
            bool bon = true;
            float z = o.z;
            for (int k = 0; k <= 8 && bon; ++k) {
                place = o + g*(.69f*cote*k/8);
                bon = p.tient(place.x, place.y, z);
                z = p.sol.douce(place.x, place.y);
            }
            if (bon) { place.z = z; return true; }
        }
        return false;
    }

    bool descendre(Promenade& p, bool force) {
        P3 place = p.corps;
        if (!sortie(p, place)) {
            if (!force) {
                bloque = true;
                tenirAvant = p.avant;
                return false;
            }
            // La remontée vers la maquette ne demande aucun pas de côté.
            place = p.corps;
        }
        tenirAvant = p.avant; tenirCote = p.cote;
        monte = bloque = arret = false;
        etat.inclinaison = etat.braquage = etat.vitesse = etat.leviers = etat.pied = 0;
        attenteRecul = manoeuvre = 0; reste = 0;
        p.corps = place;
        p.yeux = place.z + p.taille;
        p.avant = p.cote = 0; p.vitesse = {};
        return true;
    }

    // Le vélo posé est un obstacle mobile, distinct des appuis utilisés en
    // roulant. Deux capsules courtes complètent les pneus au droit du panier.
    bool libre(float x, float y, float rayonCorps) const {
        const P3 d = etat.devant(), e = P3{x, y, 0} - etat.contact;
        const float s = scalaire(e,d), t = scalaire(e,gauche(d));
        const float l = empattement*std::cos(etat.pente);
        const auto touche = [&](float a, float b, float largeur) {
            const float dx = s - std::clamp(s,a,b);
            const float r = rayonCorps+largeur;
            return dx*dx + t*t < r*r;
        };
        return !touche(-rayon+.09f, l+rayon-.09f, .105f) &&
               !touche(.29f,.54f,.165f) && !touche(l-.30f,l-.24f,.315f) &&
               !touche(l-.02f,l+.13f,.19f);
    }

    void regard(Promenade& p, float avant, float pente, float dt) const {
        // Le regard garde son écart à la direction, même si on s'arrête pour
        // regarder sur le côté. Tourner la tête ne commande pas le guidon.
        const auto d = etat.devant();
        const float delta = std::remainder(etat.cap - avant, TOUR);
        p.butCap = std::remainder(p.butCap + delta, TOUR);
        p.cap = p.butCap;
        p.butSite = std::clamp(p.butSite + .84f*(etat.pente-pente), -1.4f, 1.4f);
        p.site = p.butSite;
        const float x = -arriere - .282f;
        p.corps = etat.contact + d*(x*std::cos(etat.pente)) - gauche(d)*(.32f*etat.inclinaison);
        p.corps.z += x*std::sin(etat.pente);
        p.yeux += (p.corps.z + HAUTEUR - p.yeux)*(1-std::exp(-dt*20));
        p.vitesse = {};  // la vitesse du marcheur déclencherait des bruits de pas
    }

public:
    bool disponible() const { return actif; }
    bool enSelle() const { return monte; }
    bool demandeArret() const { return arret; }
    bool descenteBloquee() const { return bloque; }
    float vitesse() const { return etat.vitesse; }
    P3 centre() const { return etat.contact + etat.devant()*(.5f*empattement*std::cos(etat.pente)); }
    float encombrement() const { return actif ? empattement*.5f+rayon+.035f : 0.f; }
    bool passage(float x, float y, float r) const { return !actif || monte || libre(x,y,r); }

    bool proche(const Promenade& p) const {
        if (!actif || monte || !p.pied || p.part < 1 || !p.sujet.nom.empty()) return false;
        const P3 d = etat.devant();
        const float x = std::clamp(scalaire(p.corps-etat.contact,d),.02f,empattement-.05f);
        const P3 but = etat.contact + d*x + P3{0,0,x*std::tan(etat.pente)};
        const P3 ecart = but-p.corps;
        if (Promenade::norme(ecart) > 1.55f || std::abs(ecart.z) > .44f) return false;
        // Vérifier l'accès jusqu'au cadre sans confondre le vélo avec le
        // mur ou la porte que le visiteur devrait traverser pour l'atteindre.
        float z = p.corps.z;
        for (int k = 1; k <= 20; ++k) {
            const P3 a = p.corps + ecart*(k/20.f);
            const float h = p.sol.en(a.x,a.y);
            if (std::abs(h-z) > Promenade::MARCHE) return false;
            if (libre(a.x,a.y,.025f) && p.passage && !p.passage(a.x,a.y,.025f)) return false;
            z = h;
        }
        return true;
    }

    /// Les mains prises, le vélo ne se propose qu'à celui qui le regarde.
    bool devant(P3 oeil, P3 regard) const {
        const P3 d = etat.contact + etat.devant()*(.5f*empattement) + P3{0,0,.5f} - oeil;
        return d.x*regard.x + d.y*regard.y + d.z*regard.z > .82f*Promenade::norme(d);
    }

    bool agir(Promenade& p) {
        if (!monte) {
            if (!proche(p)) return false;
            monte = true;               // ne pas heurter son propre cadre
            if (!appuis(p,etat)) { monte = false; return false; }
            tenirAvant = tenirCote = 0;
            p.butCap = etat.cap;
            p.butSite = SITE + .84f*etat.pente;
            regard(p,etat.cap,etat.pente,0);
            p.yeux = p.corps.z + HAUTEUR;
        } else {
            arret = true;
            if (std::abs(etat.vitesse) < .04f) descendre(p,false);
        }
        return true;
    }

    void quitter(Promenade& p) {
        if (monte) descendre(p,true);
        tenirAvant = tenirCote = 0;
    }

    // À chaque nouvel état du clavier. Mac transmet les changements, Windows
    // les axes à chaque image. Un nouvel appui inverse vaut aussi relâchement.
    void filtrerMarche(Promenade& p) {
        const auto filtrer = [](float& v, float& garde) {
            if (garde*v <= 0) garde = 0;
            else v = 0;
        };
        filtrer(p.avant,tenirAvant);
        filtrer(p.cote,tenirCote);
    }

    void avancer(Promenade& p, double dt) {
        if (!monte) return;
        if (!p.pied) { quitter(p); return; }
        const float avant = std::clamp(p.avant,-1.f,1.f);
        const float cote = std::clamp(p.cote,-1.f,1.f);
        if (bloque && avant*tenirAvant <= 0) {
            tenirAvant = 0;
            if (avant != 0) arret = bloque = false;
        }
        const float cap = etat.cap, pente = etat.pente;
        dt = std::clamp(dt,0.,.1);
        reste += dt;
        // Une commande qui finit exactement sur un pas doit encore le
        // piloter. Garder la petite dette de l'arrondi dans le pas suivant.
        while (reste >= DUREE - 1.e-10) {
            reste -= DUREE;
            pas(p,arret ? 0.f : avant,arret ? 0.f : cote);
        }
        if (arret && !bloque && std::abs(etat.vitesse) < .04f && descendre(p,false)) return;
        regard(p,cap,pente,float(dt));
    }

    bool ouvrir(const JPMonde& m, const char* octets, const JPAnimationMonde& jeu) {
        *this = {};
        if (!m.objets.nombre) return true;
        if (!octets) return false;
        constexpr const char* noms[] = {"cadre","arriere","fourche","avant","pedalier","gauche",
                                       "droite","bequille","frein-gauche","frein-droit"};
        const auto* objets = reinterpret_cast<const JPObjet*>(octets+m.objets.octet);
        unsigned trouves = 0;
        for (JPUInt i = 0; i < m.objets.nombre; ++i) {
            const auto& o = objets[i];
            const auto* fin = static_cast<const char*>(std::memchr(o.cle,0,sizeof o.cle));
            if (!fin) return false;
            const std::string_view cle(o.cle, size_t(fin-o.cle));
            if (cle.substr(0,5) != "velo/") continue;
            size_t k = 0;
            while (k < Nombre && cle.substr(5) != noms[k]) ++k;
            if (k == Nombre) continue;
            const auto a = o.premierePose;
            if (pieces[k].mobile || o.poses != 1 || a >= jeu.poses.size() || a >= jeu.parPose.size()) return false;
            const JPUInt id = jeu.parPose[a];
            if (!id || id > jeu.animations.size() || id > jeu.mobiles.size()) return false;
            const auto& b = jeu.animations[id-1];
            if (b.pose != a || b.nombre != 1 || b.premier >= jeu.mouvements.size()) return false;
            const auto& g = jeu.mouvements[b.premier];
            const auto& pose = jeu.poses[a];
            if (g.cle.x != 1 || g.cle.y != 0 || g.cle.z != 0 || pose.base.w != 1 ||
                !(std::abs(g.a.x)<2 && std::abs(g.a.y)<2 && std::abs(g.a.z)<2 &&
                  std::abs(g.b.x*g.b.x+g.b.y*g.b.y+g.b.z*g.b.z-1) < .001f)) return false;
            if (!trouves) origine = pose;
            if (pose.base.x != origine.base.x || pose.base.y != origine.base.y || pose.base.z != origine.base.z ||
                pose.c != origine.c || pose.s != origine.s) return false;
            pieces[k] = {id,g.a,g.b};
            ++trouves;
        }
        if (!trouves) return true;
        if (trouves != Nombre) return false;
        rayon = pieces[Arriere].centre.z;
        arriere = pieces[Arriere].centre.x;
        empattement = pieces[Avant].centre.x - arriere;
        if (!(rayon > .2f && rayon < .5f && pieces[Avant].centre.z == rayon &&
              empattement > .7f && empattement < 1.6f && std::abs(origine.c*origine.c+origine.s*origine.s-1)<.001f &&
              std::isfinite(origine.base.x) && std::isfinite(origine.base.y) && std::isfinite(origine.base.z))) return false;
        etat.cap = std::atan2(origine.s,origine.c);
        etat.contact = P3{origine.base.x,origine.base.y,origine.base.z} + etat.devant()*arriere;
        actif = true;
        return true;
    }

    // Après JPAnimationMonde::avancer. Les transformations sont exprimées
    // dans le repère initial de la pose, appliqué en dernier par le dessin.
    void placer(JPAnimationMonde& jeu) const {
        if (!actif) return;
        using namespace jpMouvement;
        const auto& e = etat;
        const float cap = e.cap - std::atan2(origine.s,origine.c);
        JPRigide cadre = suite(rotation(JPVec4{0,0,1,0},JPVec4{},cap),
                         suite(rotation(JPVec4{0,1,0,0},JPVec4{},-e.pente),pieces[Cadre].tourne(e.inclinaison)));
        const auto pied = jpLocal(origine,JPVec4{e.contact.x,e.contact.y,e.contact.z,1});
        cadre.x.w = pied.x - arriere*cadre.x.x;
        cadre.y.w = pied.y - arriere*cadre.y.x;
        cadre.z.w = pied.z - arriere*cadre.z.x;
        const auto fourche = suite(cadre,pieces[Fourche].tourne(e.braquage));
        const auto plateau = suite(cadre,pieces[Pedalier].tourne(e.manivelle));
        const auto poser = [&](Piece k, JPRigide r) {
            jeu.mobiles[pieces[k].mobile-1] = {identite(),r,{}};
        };
        poser(Cadre,cadre);
        poser(Arriere,suite(cadre,pieces[Arriere].tourne(e.roueAr)));
        poser(Fourche,fourche);
        poser(Avant,suite(fourche,pieces[Avant].tourne(e.roueAv)));
        poser(Pedalier,plateau);
        poser(Gauche,suite(plateau,pieces[Gauche].tourne(-e.manivelle)));
        poser(Droite,suite(plateau,pieces[Droite].tourne(-e.manivelle)));
        poser(Bequille,suite(cadre,pieces[Bequille].tourne(e.pied*1.02f)));
        poser(FreinG,suite(fourche,pieces[FreinG].tourne(e.leviers*.26f)));
        poser(FreinD,suite(fourche,pieces[FreinD].tourne(-e.leviers*.26f)));
    }
};
