#pragma once
// Du corps et des gestes d'une promenade à ses sons. Commun à Monde.mm et à la vérification du serveur. Rien d'Apple.
#include "GestesMonde.hpp"
#include "Route.hpp"
#include "SonsLieu.hpp"
#include "HeureLieu.hpp"
#include "escales/Tableau.hpp"
#include <cmath>
#include <cstring>
#include <filesystem>
struct EcouteMonde {
    sm::SonsLieu sons;

    /// `octets` : le monde décompacté. Un objet que la fiche suit et que le monde n'anime pas la fait refuser.
    std::string ouvrir(const char* fichier, const GestesMonde& g, const JPMonde& m, const char* octets, const JPAnimationMonde& jeu) {
        std::vector<std::string> ids; for (const auto& x : g.fiche().gestes) ids.push_back(x.id);
        suivis_.clear(); etats_.clear(); matieres_.clear(); routes_.clear();
        if (auto r = sons.ouvrir(std::filesystem::path(fichier).parent_path().string(), ids); !r.empty() || !sons.disponible()) return r;
        for (const auto& a : sons.attaches()) if (const auto r = attacher(a, m, octets, jeu); !r.empty()) { sons.fermer(); suivis_.clear(); return "Fiche des sons, " + r; }
        etats_.resize(suivis_.size());
        if (sons.lesMatieres()) {
            cote_ = int(m.cotePluie); x0_ = m.x0; y0_ = m.y0; k_ = float(cote_)/(m.pas*float(m.cote));
            matieres_.assign(octets + m.matieres.octet, octets + m.matieres.octet + size_t(cote_)*size_t(cote_));
        }
        return "";
    }
    /// Pour un paquet Rivage : la matière sous chaque case de son sol, dans la grille de la promenade. Un son s'y accroche à ce qui a une route.
    std::string ouvrir(const char* fichier, const Hauteurs& sol, const uint8_t* matieres, const std::vector<Route>& routes) {
        suivis_.clear(); etats_.clear(); matieres_.clear(); routes_.clear();
        if (auto r = sons.ouvrir(std::filesystem::path(fichier).parent_path().string(), {}); !r.empty() || !sons.disponible()) return r;
        for (const auto& a : sons.attaches()) {
            const auto r = std::find_if(routes.begin(), routes.end(), [&](const Route& q) { return q.objet == a.objet; });
            if (r == routes.end() || a.mouvement != 1) {          // `a` vit dans la fiche : la raison s'écrit avant qu'elle se ferme
                std::string raison = "Fiche des sons, « " + a.objet + " » n'a pas de route ici."; sons.fermer(); routes_.clear(); return raison;
            }
            routes_.push_back(*r);
        }
        etats_.resize(routes_.size());
        if (matieres) { cote_ = sol.n; x0_ = sol.x0; y0_ = sol.y0; k_ = 1/sol.pas; matieres_.assign(matieres, matieres + size_t(cote_)*size_t(cote_)); }
        return "";
    }
    /// `t` : l'heure du monde, celle de ses mouvements. `entendu` : la sortie joue. Sinon rien ne s'amasse, pour que rien d'ancien ne parte à la reprise.
    void avancer(const Promenade& p, GestesMonde& g, const JPAnimationMonde& jeu, double t, double dt, bool entendu = true, float allure = 1) {
        if (!sons.disponible()) return;
        if (!entendu) { g.evenements.clear(); avant_ = p.corps; return; }
        const auto v = p.vue(); const P3 o = oreille(p, v);
        sm::EcouteLieu e; poser(e.oreille, o); poser(e.droite, v.droite); poser(e.devant, v.devant); poser(e.haut, v.haut); poser(e.pieds, p.corps);
        // Le chemin vraiment fait, jamais plus que l'allure : s'asseoir déplace le corps sans faire un pas, un mur l'arrête.
        const float fait = std::hypot(p.corps.x - avant_.x, p.corps.y - avant_.y); avant_ = p.corps;
        e.aPied = p.pied && p.part >= 1 && !g.assis(); e.vitesse = dt > 0 ? std::min(fait/float(dt), std::hypot(p.vitesse.x, p.vitesse.y)) : 0;
        e.matiere = matiere(p.corps.x, p.corps.y);
        const bool ville = jeu.suite.ambiance == JPVille && jeu.suite.cycle == 180;
        for (size_t i = 0; i < suivis_.size(); ++i) {
            const Suivi& s = suivis_[i]; poser(etats_[i].ou, place(i, jeu));
            etats_[i].allure = allure;
            etats_[i].tours = (ville && (jeu.poses[s.pose].flaque & 2u) ? jpHeureCiel(t) : t)*double(s.cle.y) + double(s.cle.z);
        }
        for (size_t i = 0; i < routes_.size(); ++i) { const Route::Cle q = routes_[i].a(t); poser(etats_[i].ou, P3{q.x, q.y, q.z}); etats_[i].tours = routes_[i].tours(t); }
        sons.suivre(e, dt, etats_.data());
        for (const auto& x : g.evenements) if (const char* m = moment(x.quoi)) { float ou[3]; poser(ou, x.ou); sons.geste(m, g.fiche().gestes[size_t(x.rang)].id, ou); }
        g.evenements.clear();
    }
    /// Les gestes d'une découverte. Un bruit « proche » se fait dans les mains, juste devant les yeux.
    void entendre(const std::vector<escales::Bruit>& l, const Promenade& p) {
        if (l.empty() || !sons.disponible()) return;
        const auto v = p.vue(); float main[3]; poser(main, oreille(p, v) + v.devant*.45f - v.haut*.2f);
        for (const auto& b : l) sons.geste(b.quand, "", b.proche ? main : b.ou);
    }
    /// À pied, la tête. En maquette on regarde de très loin à la longue-vue : l'oreille se met là où l'image aurait la même taille à l'œil nu.
    static P3 oreille(const Promenade& p, const Promenade::Vue& v) {
        const P3 loin = p.loin(); const float k = std::min(1.f, std::tan(p.champOrbite/2)/std::tan(Promenade::CHAMP_PIED/2)), t = p.part*p.part*(3 - 2*p.part);
        return v.oeil + (p.orbite.cible - loin)*((1 - k)*(1 - t));
    }
    static const char* moment(GestesMonde::Evenement::Quoi q) {
        using E = GestesMonde::Evenement;
        switch (q) {
        case E::Assoit: return "s-asseoir"; case E::Assis: return "assis"; case E::Releve: return "se-lever"; case E::Leve: return "debout";
        case E::Ouvre: return "ouvre"; case E::Ferme: return "ferme"; case E::Ouvrage: return "lit"; case E::Page: return "page"; case E::Referme: return "referme";
        case E::Prend: return "prend"; case E::Pose: return "pose"; case E::Regarde: return "regarde"; case E::Etape: break;
        }
        return nullptr;
    }
    /// La matière vue de dessus : juste en plein air, celle du toit sous un toit. Les boîtes de la fiche passent d'abord pour ces endroits.
    int matiere(float x, float y) const {
        const int i = int(std::floor((x - x0_)*k_)), j = int(std::floor((y - y0_)*k_));
        return matieres_.empty() || i < 0 || j < 0 || i >= cote_ || j >= cote_ ? -1 : matieres_[size_t(j)*size_t(cote_) + size_t(i)];
    }
    P3 place(size_t i, const JPAnimationMonde& jeu) const { const Suivi& s = suivis_[i]; const JPVec4 q = jpPlacer(jeu.poses[s.pose], jpDeplacer(jeu.mobiles[jeu.parPose[s.pose] - 1], s.centre)); return {q.x, q.y, q.z}; }
    /// L'heure de la ville de la comète, dont le ciel tourne. Négative ailleurs : c'est alors celle de la fiche des sons.
    static double heure(const JPAnimationMonde& jeu, double t) { return jeu.suite.ambiance == JPVille && jeu.suite.cycle == 180 ? sm::heureDeLaVille(jpHeureCiel(t)) : -1; }
    JPVec4 cle(size_t i) const { return suivis_[i].cle; }
private:
    /// Le son se tient au milieu de l'objet, celui de sa première pose.
    struct Suivi { uint32_t pose; JPVec4 centre, cle; };
    std::vector<Suivi> suivis_; std::vector<Route> routes_; std::vector<sm::EtatAttache> etats_; std::vector<uint8_t> matieres_; int cote_ = 0; float x0_ = 0, y0_ = 0, k_ = 0; P3 avant_{};
    std::string attacher(const sm::AttacheLieu& a, const JPMonde& m, const char* octets, const JPAnimationMonde& jeu) {
        const auto* objets = (const JPObjet*)(octets + m.objets.octet); const auto* blocs = (const JPBloc*)(octets + m.blocs.octet);
        uint32_t i = 0; while (i < m.objets.nombre && std::strncmp(objets[i].cle, a.objet.c_str(), sizeof objets[i].cle)) ++i;
        if (i == m.objets.nombre) return "ce lieu n'a pas d'objet « " + a.objet + " ».";
        const uint32_t pose = objets[i].premierePose; if (!objets[i].poses || pose >= jeu.parPose.size() || !jeu.parPose[pose]) return "« " + a.objet + " » ne bouge pas.";
        const JPAnimation& n = jeu.animations[jeu.parPose[pose] - 1]; if (uint32_t(a.mouvement) > n.nombre) return "« " + a.objet + " » n'a pas de mouvement " + std::to_string(a.mouvement) + ".";
        P3 bas{1e9f, 1e9f, 1e9f}, haut{-1e9f, -1e9f, -1e9f};
        for (uint32_t k = 0; k < m.blocs.nombre; ++k) if (const JPBloc& b = blocs[k]; b.premierePose == pose) {
            bas = {std::min(bas.x, b.centre.x - b.demi.x), std::min(bas.y, b.centre.y - b.demi.y), std::min(bas.z, b.centre.z - b.demi.z)};
            haut = {std::max(haut.x, b.centre.x + b.demi.x), std::max(haut.y, b.centre.y + b.demi.y), std::max(haut.z, b.centre.z + b.demi.z)};
        }
        if (bas.x > haut.x) return "« " + a.objet + " » n'a pas de forme.";
        suivis_.push_back({pose, {(bas.x + haut.x)/2, (bas.y + haut.y)/2, (bas.z + haut.z)/2, 1}, jeu.mouvements[n.premier + uint32_t(a.mouvement) - 1].cle}); return "";
    }
    static void poser(float (&r)[3], P3 p) { r[0] = p.x; r[1] = p.y; r[2] = p.z; }
};
