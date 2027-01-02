#include "Convoi.hpp"
#include "Bras.hpp"
#include "Peau.hpp"
#include "Chacune.hpp"
#include <chrono>
#include <atomic>
#include "../../moteur/Joueur.hpp"
#include "../../moteur/Pont.hpp"
#include "../../moteur/Sonore.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <numeric>
#include <stdexcept>

namespace ricochet {
namespace {
namespace fs = std::filesystem;
using sm::V3;
using ep::operator+;
using ep::operator-;
using ep::operator*;
using Geste = ep::Arsenal::Geste;

std::string lire(const fs::path& nom, const wchar_t* message) {
    std::ifstream fichier(nom, std::ios::binary | std::ios::ate);
    const auto taille = fichier.tellg();
    if (taille <= 0 || taille > std::streamoff(32u << 20)) throw message;
    std::string texte(size_t(taille), '\0');
    if (!fichier.seekg(0).read(texte.data(), std::streamsize(texte.size()))) throw message;
    return texte;
}

// Les oscillations de la lunette et des jumelles, en milliradians comme dans Balle.mm.
V3 regard(const Joueur& j) {
    if (!j.dansLeVerre() && !j.regardeLoin()) return j.regard();
    const double t = j.horloge, s = std::pow(.5 - .5 * std::cos(t * 2 * std::numbers::pi * .23), 1.6);
    const double c = std::fmod(t * 1.15, 1.), coeur = std::exp(-c * 9) * std::sin(c * 26) * .16;
    const double x = .16 * std::sin(t * 1.31 + .4) + .09 * std::sin(t * 3.7 + 1.1) + .035 * std::sin(t * 17.3) + coeur * .5;
    const double y = (s - .5) * 1.25 + .06 * std::sin(t * 4.3) + .035 * std::sin(t * 19.1 + 2) + coeur;
    return j.regard(float(x) * j.ampleur, float(y) * j.ampleur);
}

// Avance de l'arme et des doigts dans le repère du regard, comme dans Joueur.inc.
V3 decalage(const Joueur& j, V3 f) {
    const auto& nom = j.arme().objet;
    const float c = Joueur::adoucir(j.course), k = 1 - j.visee(), p = j.armes->part();
    const bool tube = nom == "lance-roquettes";
    const float avance = nom == "fusil-assaut" ? .26f : nom == "fusil-pompe" ? .30f : tube || nom == "pistolet" ? .10f : 0;
    const float g = j.armes->geste() == Geste::Recharge && !j.arme().uneParUne ?
        Joueur::adoucir(std::min(1.f, 6 * std::min(p, 1 - p))) : 0;
    const auto droite = ep::unite(ep::droite(f));
    const V3 haut{-droite[2]*f[1], droite[2]*f[0]-droite[0]*f[2], droite[0]*f[1]};
    return f * (.05f*k + avance*(1-k) + .12f*c*k + (tube ? .30f : .06f)*g)
        + haut * (.045f*(1-c)*k + (tube ? 0 : .075f)*g - (nom == "fusil-assaut" ? .007f*(1-k) : 0))
        + droite * (-.02f*k - .05f*g);
}

V3 bouche(const std::string& nom) {
    if (nom == "fusil-sniper") return {.575f, .15f, 0};
    if (nom == "lance-roquettes") return {.5f, .17f, 0};
    if (nom == "pistolet") return {.101f, .1155f, 0};
    if (nom == "fusil-pompe") return {.51f, .073f, 0};
    return {.45f, .183f, 0};
}
}

struct Convoi::Interne {
    std::map<std::string,std::shared_ptr<Objet>> objets;
    std::shared_ptr<const ep::Vallee> lieu;
    sm::Simulation simulation;
    sm::Sonore son;
    std::unique_ptr<ep::Episode> episode;
    std::vector<ep::Arme> armes;
    ep::Allures allures;
    std::unique_ptr<Joueur> joueur;
    std::unique_ptr<ep::Bras> bras;
    std::vector<DessinConvoi> liste;
    std::vector<char> deja;
    std::vector<size_t> roquettes;
    VueConvoi vue;
    float reglee = 200;
    unsigned tour = 0;
    double apres = 0, calcul = 0;
    int fige = 0;                                // images de suite sans que le combat avance

    void ouvrir(const fs::path& ressources, const std::string& taille, std::wstring& erreur) {
        ep::Reglage r;
        const auto dossier = ressources / "episode";
        const auto convoi = lire(dossier / "convoi.json", L"Les réglages du convoi manquent.");
        if (!ep::lireReglage(convoi, taille, r) || r.vehicules.empty() || r.soldats.size() != r.vehicules.size())
            throw L"Les réglages du convoi sont illisibles.";
        const auto jeu = lire(dossier / "joueur.json", L"Les réglages du joueur manquent.");
        if (!ep::lireJoueur(jeu, armes, allures) || armes.empty()) throw L"Les armes du joueur sont illisibles.";
        armes.resize(std::min(armes.size(), size_t(ep::PORTEES)));
        auto chemin = ressources / "mouvements.bin";
        if (!fs::is_regular_file(chemin)) chemin = ressources / "outils" / "mouvements" / "mouvements.bin";
        auto gestes = std::make_shared<const std::string>(lire(chemin, L"Les mouvements des personnages manquent."));
        auto ids = Pont::objets(r, armes);
        // La vallée et les véhicules sont les préparations les plus longues. Elles
        // ne dépendent pas l'une de l'autre. Le plateau est assemblé après la jonction.
        auto poids = [](const auto& id) { return id == "camion" ? 2 : id == "jeep" ? 1 : 0; };
        std::stable_sort(ids.begin(), ids.end(), [&](const auto& a, const auto& b) { return poids(a) > poids(b); });
        const size_t n = ids.size();
        ids.push_back("rocher");
        ids.push_back("arbre");
        std::vector<std::shared_ptr<Objet>> prets(ids.size());
        std::vector<std::wstring> erreurs(ids.size());
        std::atomic<size_t> prochain{0};
        sm::chacune<1,2>(4, [&](size_t k) {
            if (k == 0) {
                for (size_t i = n; i < ids.size(); ++i) {
                    prets[i] = chargerObjet(ressources, ids[i], erreurs[i], false);
                    if (!prets[i]) return;
                }
                lieu = ep::vallee(&prets[n]->actif, &prets[n+1]->actif);
            }
            for (;;) {
                const auto i = prochain.fetch_add(1, std::memory_order_relaxed);
                if (i >= n) break;
                // Les tampons des acteurs reçoivent leurs indices réunis avant le
                // premier dessin. Ils restent propres à la partie.
                prets[i] = chargerObjet(ressources, ids[i], erreurs[i], true, false);
            }
        });
        for (size_t i = 0; i < ids.size(); ++i) {
            if (!prets[i]) {
                erreur = std::move(erreurs[i]);
                throw std::runtime_error(ids[i]);
            }
            objets.emplace(ids[i], std::move(prets[i]));
        }
        if (!lieu || !lieu->decor) throw L"La vallée ne peut pas être ouverte.";
        simulation.decor(lieu->decor);
        auto poser = Pont::poser(lieu, gestes, [this](const std::string& id) {
            const auto& o = objets.at(id);
            return ep::Modele{&o->actif, o->type};
        }, [this] { simulation.vider(); });
        auto verifier = [poser](sm::Simulation& s, const ep::Reglage& reglage) {
            auto plateau = poser(s, reglage);
            const auto attendus = std::accumulate(reglage.soldats.begin(), reglage.soldats.end(), size_t{});
            if (!plateau.corps || plateau.soldats.size() != attendus)
                throw L"Les personnages du convoi ne peuvent pas prendre place.";
            return plateau;
        };
        episode = std::make_unique<ep::Episode>(simulation, std::move(verifier), r, 1);
        episode->demarrer();
        installer();
    }

    void installer() {
        son.son.taire();
        tour = 0;
        apres = calcul = 0; fige = 0;
        reglee = 200;
        vue = {};
        roquettes.clear();
        joueur = std::make_unique<Joueur>();
        auto& j = *joueur;
        j.t = &episode->tableau();
        j.armes.emplace(armes, 1);
        j.corps.emplace(*lieu, simulation, allures);
        const auto poste = lieu->poste();
        j.corps->placer({poste[0], 0, poste[2]});
        const V3 direction = episode->plateau().vehicules.front()->position() - j.corps->oeil();
        j.lacet = std::atan2(direction[0], -direction[2]);
        j.tangage = std::atan2(direction[1], std::hypot(direction[0], direction[2])) + .085f;
        std::vector<const sm::Actif*> fiches;
        for (const auto& a : armes) fiches.push_back(&objets.at(a.objet)->actif);
        bras = std::make_unique<ep::Bras>(objets.at("soldat")->actif, fiches);
        episode->placer(j.presence());
        episode->munitions(j.armes->balles(), j.armes->reserve(), false, j.armes->vide());
        poserMains(.01f);
        regarder();
    }

    void poserMains(float dt) {
        auto& j = *joueur;
        ep::Allure l;
        l.oeil = j.oeil();
        const auto f = regard(j);
        l.lacet = std::atan2(f[0], -f[2]);
        l.tangage = std::asin(std::clamp(f[1], -1.f, 1.f));
        l.tenue = j.corps->tenue();
        const auto v = j.corps->vitesse();
        l.vitesse = std::hypot(v[0], v[2]);
        l.chemin = j.corps->chemin();
        l.court = j.corps->court();
        l.glisse = j.corps->glissade();
        l.auSol = j.corps->auSol();
        l.pris = std::max(j.baisse, j.loin);
        l.mur = j.mur;
        bras->poser(dt, *j.armes, l);
    }

    float portee(V3 oeil, V3 f) const {
        float d = 0;
        const int g = simulation.viser(oeil, f, d, nullptr, nullptr, false);
        double pres = g >= 0 ? d : 1e9;
        sm::Decor::Passage p;
        if (lieu->decor->couper({oeil[0],oeil[1],oeil[2]}, {f[0],f[1],f[2]}, 2000, p) && p.a > 0)
            pres = std::min(pres, p.a);
        if (f[1] < -1e-4f) pres = std::min(pres, double(-oeil[1] / f[1]));
        return pres < 2000 ? float(pres) : 0;
    }

    void regarder() {
        const auto& j = *joueur;
        static_cast<ep::Tableau&>(vue) = episode->tableau();
        vue.oeil = j.oeil();
        vue.direction = regard(j);
        vue.focale = j.focale();
        vue.visee = j.visee();
        vue.jumelles = j.regardeLoin();
        vue.lunette = j.dansLeVerre();
        vue.reglage = j.reglage;
        vue.derive = j.derive;
        vue.nombreArmes = int(armes.size());
        vue.grossissement = vue.jumelles ? Joueur::JUMELLES : vue.lunette ? j.grossi : 1;
        vue.arme = j.armes->rang();
        vue.nom = j.arme().nom;
        vue.chargeur = j.arme().chargeur;
        vue.balles = j.armes->balles();
        vue.reserve = j.armes->reserve();
        vue.message = vue.fin;
        if (vue.message.empty() && vue.soin > 0) vue.message = "Soins en cours";
        if (vue.message.empty() && vue.recharge) vue.message = "Rechargement";
        if (tour++ % 3 == 0) {
            vue.distance = portee(vue.oeil, vue.direction);
            if (vue.distance > 0) reglee = std::clamp(vue.distance, 15.f, 900.f);
            vue.surEnnemi = episode->ennemiVise(vue.oeil, vue.direction, vue.distance > 0 ? std::min(600.f, vue.distance) : 600.f);
        }
    }

    void tirer(const V3 f) {  // f : la ligne de la croix au départ du coup, avant que le recul ne la lève
        auto& j = *joueur;
        simulation.allerA(simulation.tete());
        const auto oeil = j.oeil();
        constexpr float SUR_CANON = .045f;
        const bool lunette = j.dansLeVerre();
        const auto& arme = j.arme();
        V3 de = oeil - V3{0,SUR_CANON,0}, vers = f;
        if (!lunette && bras->sait(arme.objet)) {
            const auto canon = sm::placer(bras->arme(), bouche(arme.objet)) + decalage(j, f);
            const auto u = canon - oeil;
            const float libre = portee(oeil, ep::unite(u));
            de = libre > 0 && libre < ep::norme(u) + .05f ? oeil + f * .05f : canon;
            vers = ep::unite(oeil + f * std::max(reglee, 2.f) - de);
        }
        std::vector<ep::Arsenal::Trait> traits;
        j.armes->coup(vers, traits);
        if (traits.empty()) return;
        auto air = simulation.dehors();
        air.vent = nullptr;
        const auto& balle = *traits.front().balle;
        const float distance = lunette ? std::clamp(reglee + j.reglage, 15.f, 900.f) :
            balle.charge > 0 ? std::min(ep::norme(oeil + f * reglee - de), 250.f) :
            std::min(reglee, arme.plombs > 1 || balle.vitesse < 500 ? 50.f : 300.f);
        auto reglages = sm::regler(balle, air, distance, lunette ? SUR_CANON : 0, balle.charge > 0 ? vers[1] : 0);
        reglages.cote = lunette ? reglages.cote + j.derive * .001 : 0;
        for (const auto& t : traits) simulation.tirer(de, sm::pointer(t.vers, reglages), *t.balle);
        episode->aTire(int(traits.size()));
        if (balle.charge > 0) roquettes.push_back(simulation.tirs().size()-1);
        j.coup();
    }

    void avancer(double dt, const CommandesConvoi& c) {
        if (!std::isfinite(dt)) return;
        dt = std::clamp(dt, 0., .1);
        auto& j = *joueur;
        const bool active = vue.phase == ep::Phase::EnCours;
        if (!active) apres += dt;
        if (dt > 0 && apres < 8) {
            const float pas = float(dt);
            j.mort = vue.phase == ep::Phase::Perdu && vue.vie <= 0;
            j.avant = active ? std::clamp(c.avant, -1.f, 1.f) : 0;
            j.cote = active ? std::clamp(c.cote, -1.f, 1.f) : 0;
            j.veutCourir = active && c.courir;
            j.veutViser = active && c.viser;
            j.veutTirer = active && c.tirer;
            j.jumelles = active && c.jumelles;
            if (active) {
                j.tourner(c.dx, c.dy);
                if (c.sauter) j.sauter();
                if (c.baisser) j.baisser();
                if (c.allonger) j.allonger();
                if (c.soigner) episode->soigner();
                if (c.recharger) j.armes->recharger();
                if (c.arme >= 0 && size_t(c.arme) < armes.size()) j.armes->choisir(c.arme);
                if (c.suivante) j.armes->suivante(c.suivante > 0 ? 1 : -1);
                if (c.zoom > 0) j.voulu = std::clamp(j.voulu * c.zoom, Joueur::MIN, Joueur::MAX);
                if (c.hauteur || c.lateral) j.reglerLunette(c.hauteur, c.lateral);
            }
            j.avancer(pas);
            const bool pres = vue.distance > 0 && vue.distance < .95f && !j.dansLeVerre();
            j.mur = std::clamp(j.mur + (pres ? pas : -pas) / .18f, 0.f, 1.f);
            const V3 ligne = regard(j);
            const int coups = active ? j.armes->avancer(pas, j.posture()) : 0;
            poserMains(pas);
            for (int i = 0; i < coups; ++i) tirer(ligne);
            episode->munitions(j.armes->balles(), j.armes->reserve(), j.armes->geste() == Geste::Recharge, j.armes->vide());
            episode->placer(j.presence());
            episode->retenir(j.tient);
            std::erase_if(roquettes, [this](size_t k) {
                if (k >= simulation.tirs().size()) return true;
                const auto& tir = simulation.tirs()[k];
                if (simulation.tete() < (tir.impact >= 0 ? tir.impact : tir.fin)) return false;
                if (tir.impact >= 0 && !tir.trajet.empty()) episode->explose(tir.trajet.back().p1);
                return true;
            });
            // Comme dans Temps.inc, réserver le temps nécessaire au pas précédent,
            // y compris si le réveil d'un véhicule demande plus d'une image.
            const auto debut = std::chrono::steady_clock::now();
            // Un examen plus long que ce temps recommence à l'image suivante : sans rallonge, il ne finirait jamais et le combat resterait figé.
            const double tete = simulation.tete();
            episode->avancer(dt, std::clamp(std::max(600*dt, calcul), 9., 33.)*double(1 << std::min(fige, 8)));
            fige = simulation.tete() > tete ? 0 : fige + 1;
            calcul = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - debut).count();
            const auto& t = episode->tableau();
            const auto nouveaux = std::min<uint64_t>(t.recus.size(), t.arrivees - vue.arrivees);
            for (size_t i = t.recus.size() - nouveaux; i < t.recus.size(); ++i) {
                const float f = t.recus[i].touche ? 1.f : .3f;
                j.sursautHv += 300*f;
                j.sursautCv += (i & 1 ? 420 : -420)*f;
            }
            regarder();
        }
        if (son.sortie.ouverte()) {
            std::vector<sm::Appel> appels;
            for (const auto& a : episode->appels())
                appels.push_back({sm::Appel::Quoi(int(a.quoi)), a.t, a.p, a.vers, a.dure, a.graine, a.rang});
            son.son.appels(std::move(appels));
            son.image(simulation, vue.oeil, vue.oeil + vue.direction, dt, 1, dt == 0 || apres >= 8);
        }
    }

    const std::vector<DessinConvoi>& dessins() {
        liste.clear();
        const auto& exemplaires = simulation.exemplaires();
        for (size_t e = 0; e < exemplaires.size(); ++e) {
            const auto& x = exemplaires[e];
            const auto* objet = objets.at(x.actif->id).get();
            const auto& a = *x.actif;
            const int premier = x.premierGrain;
            const auto distance = ep::loin(vue.oeil, simulation.centre(premier)) / vue.focale;
            const int niveau = distance < 5 ? 0 : distance < 20 ? 1 : 2;
            deja.assign(a.pieces.size(), 0);
            for (size_t p = 0; p < a.pieces.size(); ++p) {
                if (deja[p]) continue;
                const auto& piece = a.pieces[p];
                if (piece.morceaux.empty()) continue;
                auto ajouter = [&](int m, const sm::Maillage& maillage) {
                    const int g = premier + m;
                    if (maillage.nombreSommets && simulation.present(g))
                        liste.push_back({objet, simulation.poseVue(g), &maillage, x.echelle, false});
                };
                if (simulation.entiere(int(e), int(p))) {
                    ajouter(piece.morceaux.front(), piece.niveaux[std::min(niveau, int(piece.niveaux.size())-1)]);
                } else {
                    for (int m : piece.morceaux) ajouter(m, a.morceaux[m].maillage);
                }
            }
        }
        const auto& j = *joueur;
        if (vue.lunette || j.loin >= .6f || j.tombe > .6f || !bras->sait(j.arme().objet)) return liste;
        const auto delta = decalage(j, vue.direction);
        const auto* arme = objets.at(j.arme().objet).get();
        for (const auto& piece : arme->actif.pieces) {
            if (!bras->porte(piece.id)) continue;
            auto pose = sm::composer(bras->arme(), bras->piece(piece.id));
            pose.p = pose.p + delta;
            liste.push_back({arme, pose, &piece.niveaux.front(), 1, true});
        }
        const auto* soldat = objets.at("soldat").get();
        for (int m : bras->montres()) {
            auto pose = bras->os()[m];
            pose.p = pose.p + delta;
            const auto& maillage = soldat->actif.morceaux[m].maillage;
            if (maillage.nombreSommets) liste.push_back({soldat, pose, &maillage, 1, true});
        }
        return liste;
    }
};

Convoi::Convoi() : in_(std::make_unique<Interne>()) {}
Convoi::~Convoi() = default;
std::unique_ptr<Convoi> Convoi::ouvrir(const fs::path& ressources, const std::string& taille, std::wstring& erreur) {
    erreur.clear();
    try {
        auto jeu = std::unique_ptr<Convoi>(new Convoi);
        jeu->in_->ouvrir(ressources, taille, erreur);
        return jeu;
    } catch (const wchar_t* message) {
        erreur = message;
    } catch (const std::exception&) {
        if (erreur.empty()) erreur = L"Le convoi ne peut pas être préparé.";
    }
    return {};
}
const std::map<std::string,std::shared_ptr<Objet>>& Convoi::objets() const { return in_->objets; }
const sm::Decor& Convoi::decor() const { return *in_->lieu->decor; }
const std::vector<DessinConvoi>& Convoi::dessins() { return in_->dessins(); }
const VueConvoi& Convoi::vue() const { return in_->vue; }
void Convoi::avancer(double dt, const CommandesConvoi& c) { in_->avancer(dt,c); }
void Convoi::rejouer(unsigned long long graine) { in_->episode->rejouer(graine); in_->installer(); }
const sm::Simulation& Convoi::monde() const { return in_->simulation; }
sm::Son& Convoi::voix() { return in_->son.son; }
const ep::Bras& Convoi::bras() const { return *in_->bras; }
sm::V3 Convoi::avance() const { return decalage(*in_->joueur, in_->vue.direction); }
bool Convoi::enMain() const { const auto& j = *in_->joueur; return !(in_->vue.lunette || j.loin >= .6f || j.tombe > .6f || !in_->bras->sait(j.arme().objet)); }
const std::string& Convoi::arme() const { return in_->joueur->arme().objet; }
bool Convoi::son(bool actif) {
    if (actif) return in_->son.sortie.ouvrir();
    in_->son.sortie.fermer();
    in_->son.finir();
    return true;
}
}
