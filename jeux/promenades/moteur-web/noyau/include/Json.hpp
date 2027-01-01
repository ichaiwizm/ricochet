#pragma once
// Le strict nécessaire de JSON : lire ce que rend le modèle, écrire ce qu'on lui envoie.
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace sm {
struct Json {
    enum Genre { Rien, Vrai, Nombre, Texte, Liste, Objet } genre = Rien;
    bool b = false;
    double n = 0;
    std::string t;
    std::vector<Json> l;
    std::vector<std::pair<std::string, Json>> o;  // l'ordre d'écriture compte pour le modèle

    Json() = default;
    Json(bool x) : genre(Vrai), b(x) {}
    Json(double x) : genre(Nombre), n(x) {}
    Json(int x) : genre(Nombre), n(x) {}
    Json(const char* x) : genre(Texte), t(x) {}
    Json(std::string x) : genre(Texte), t(std::move(x)) {}
    static Json liste(std::vector<Json> x = {}) { Json j; j.genre = Liste; j.l = std::move(x); return j; }
    static Json objet(std::vector<std::pair<std::string, Json>> x = {}) { Json j; j.genre = Objet; j.o = std::move(x); return j; }
    Json& ajouter(std::string k, Json v) { o.emplace_back(std::move(k), std::move(v)); return *this; }
    const Json& operator[](const std::string& k) const;
    std::string texte() const;  // une chaîne telle quelle, un nombre écrit
    std::string ecrire() const;
    static bool lire(const std::string&, Json&);
};
}  // namespace sm
