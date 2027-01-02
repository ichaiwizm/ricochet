#pragma once
#include "Promenade.hpp"
#include "Json.hpp"
#include <filesystem>
#include <fstream>
#include <iterator>

// La visite et la sonde du serveur partagent la même vue de départ.
// Un montage isolé sans fiche conserve le point inscrit dans sa géométrie.
inline bool accueillir(Promenade& p, const char* fichier, double& instant) {
    const auto chemin = std::filesystem::path(fichier).parent_path() / "monde.json";
    std::ifstream flux(chemin);
    if (!flux) {
        std::error_code err;
        return !std::filesystem::exists(chemin, err) && !err;
    }
    sm::Json fiche;
    const std::string texte{std::istreambuf_iterator<char>(flux), std::istreambuf_iterator<char>()};
    if (!sm::Json::lire(texte, fiche)) return false;
    const auto& vue = fiche["accueil"];
    if (vue.genre != sm::Json::Objet) return false;
    auto point = [](const sm::Json& v) { return P3{float(v.l[0].n), float(v.l[1].n), float(v.l[2].n)}; };
    if (vue["champ"].genre == sm::Json::Nombre) p.champOrbite = float(vue["champ"].n) * Promenade::PI / 180;
    if (vue["azimut"].genre == sm::Json::Nombre) p.azimutAccueil = float(vue["azimut"].n) * Promenade::PI / 180;
    if (vue["hauteur"].genre == sm::Json::Nombre) p.hauteurAccueil = float(vue["hauteur"].n) * Promenade::PI / 180;
    if (vue["centre"].l.size() == 3 && vue["recul"].n > 0) p.cadrer(point(vue["centre"]), float(vue["recul"].n));
    if (vue["plafond"].n > 0) p.plafond = float(vue["plafond"].n);
    instant = vue["instant"].n;
    const float site = float(vue["site"].n) * Promenade::PI / 180;
    const auto& suivi = vue["suivi"];
    if (suivi.genre != sm::Json::Rien) {
        const auto coordonnees = [](const sm::Json& v) {
            return v.l.size() == 3 && std::all_of(v.l.begin(), v.l.end(), [](const auto& a) {
                return a.genre == sm::Json::Nombre && std::abs(a.n) < 1e6;
            });
        };
        const auto& nom = suivi["nom"].t;
        if (suivi.genre != sm::Json::Objet || nom.empty() || nom.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_") != std::string::npos ||
            !coordonnees(vue["position"]) || !coordonnees(suivi["oeil"]) ||
            vue["cap"].genre != sm::Json::Nombre || std::abs(vue["cap"].n) > 360 ||
            vue["site"].genre != sm::Json::Nombre || site < -1.18f || site > .29f ||
            vue["champ"].genre != sm::Json::Nombre || vue["champ"].n < 12 || vue["champ"].n > 75 ||
            suivi["orientation"].genre != sm::Json::Nombre || std::abs(suivi["orientation"].n) > 360) return false;
        if (suivi["mobile"].genre != sm::Json::Rien) {
            const auto& indice = suivi["mobile"];
            if (indice.genre != sm::Json::Nombre || indice.n < 0 || indice.n > 65535 || indice.n != std::floor(indice.n)) return false;
            p.sujet.mobile = int(indice.n);
        }
        // Une autre marche changerait la première vue et la place des pieds.
        const P3 debut = point(vue["position"]);
        if (!p.proche(debut, 0, p.depart) || std::abs(p.depart.z - debut.z) > .02f) return false;
        p.capDepart = float(vue["cap"].n) * Promenade::PI / 180;
        p.siteDepart = site;
        p.sujet.nom = nom;
        const auto allure = chemin.parent_path().parent_path() / "commun" / nom / "allure.bin";
        return p.sujet.allure.charger(allure) &&
               p.suivreSujet(point(suivi["oeil"]), float(suivi["orientation"].n) * Promenade::PI / 180, p.champOrbite);
    }
    if (vue["position"].l.size() == 3) {
        P3 libre;
        if (p.proche(point(vue["position"]), 1, libre)) {
            p.depart = libre;
            p.capDepart = float(vue["cap"].n) * Promenade::PI / 180;
            p.siteDepart = site;
        } else if (p.proche(p.depart, 6, libre)) p.capDepart = p.degage(libre);
    } else p.siteDepart = site;
    return true;
}
