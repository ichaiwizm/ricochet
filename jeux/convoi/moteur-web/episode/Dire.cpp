// Le modèle doit écrire tous les champs (son format strict l'exige) : « », -1 ou une liste vide y veulent dire « pas dit », et `nettoyer` les retire.
#include "Dire.hpp"
#include <cmath>

namespace ep {
using sm::Json;
namespace {
Json texte(std::string d) { return Json::objet({{"type", "string"}, {"description", std::move(d)}}); }
Json nombre(std::string d) { return Json::objet({{"type", "number"}, {"description", std::move(d)}}); }
Json mots(std::vector<std::string> l, std::string d) { Json e = Json::liste(); for (auto& m : l) e.l.push_back(Json(m)); return Json::objet({{"type", "string"}, {"enum", e}, {"description", std::move(d)}}); }
Json objet(std::vector<std::pair<std::string, Json>> p) { Json r = Json::liste(); for (auto& x : p) r.l.push_back(Json(x.first)); return Json::objet({{"type", "object"}, {"properties", Json::objet(p)}, {"required", r}, {"additionalProperties", false}}); }
Json liste(Json quoi, std::string d) { return Json::objet({{"type", "array"}, {"items", std::move(quoi)}, {"description", std::move(d)}}); }
Json oui(std::string d) { return mots({"oui", "non", ""}, std::move(d)); }
Json ref(const char* n) { return Json::objet({{"$ref", std::string("#/$defs/") + n}}); }

const std::vector<std::string> ARMES{"fusil-assaut", "fusil-sniper", "lance-roquettes", "pistolet", "fusil-pompe"};
const std::vector<std::string> OBJETS{"baril", "bidon", "reservoir", "groupe", "caisse", "coffre", "grenades", "sacs", "mur", "rocher", "arbre", "chene", "pin", "bouleau", "sapin", "palmier", "arbre-mort", "cabane", "tour", "camion", "jeep", "cible", "table", "tabouret", "lit", "etagere", "poele", "lanterne", "jarre", "roue", "mitrailleuse", "ratelier", "pasteque", "pomme"};

// Les noms sont ceux de outils/nature/liste.py ; un mot absent du disque est remplacé par une forme simple, jamais refusé.
const std::vector<std::string> ROCHERS{"", "bloc", "rond", "moussu", "dalle", "aiguille", "eboulis", "galets", "strates", "vent", "basalte", "lave", "enneige"};
const std::vector<std::string> ARBRES{"", "chene", "bouleau", "pin", "sapin", "sapin-neige", "palmier", "acacia", "saule", "mort", "brise", "cactus", "roseau"};
Json terrain() {
    auto semis = [](const std::vector<std::string>& l, const char* d) { return objet({{"genre", mots(l, d)}, {"quantite", nombre("0 : aucun, 1 : beaucoup ; -1 : celle du lieu")}}); };
    Json ici = Json::objet({{"anyOf", Json::liste({mots({"", "autour", "devant", "derriere", "gauche", "droite", "partout", "route", "colline", "centre"}, "devant… : du joueur ; vide : là où le jeu le trouve bien"), objet({{"x", nombre("m")}, {"z", nombre("m")}})})}});
    return objet({{"genre", mots({"", "vallee", "prairie", "foret", "desert", "canyon", "montagne", "neige", "plage", "marais", "champ_de_bataille", "village", "volcan", "savane", "ile"}, "vide : la vallée verte habituelle")}, {"relief", nombre("0 plat, 1 très marqué ; -1 : celui du genre")}, {"taille", nombre("fois la normale, 0.5 à 1.2 ; -1 : normale")},
        {"sol", mots({"", "herbe", "terre", "boue", "sable", "neige", "roche", "gravier", "cendre", "herbe_seche"}, "vide : celui du genre")}, {"rochers", semis(ROCHERS, "strates, vent : grès rouge du désert ; basalte, lave : volcan ; vide : ceux du lieu")}, {"arbres", semis(ARBRES, "mort : nu ; brise : tronc cassé par les obus ; vide : ceux du lieu")}, {"eau", nombre("0 : sec, 1 : partout ; -1 : celle du genre")},
        {"elements", liste(objet({{"genre", mots({"tranchee", "cratere", "barbeles", "ruine", "muret", "sacs", "bunker", "pont", "route", "riviere", "foret", "souche", "epave"}, "")}, {"nombre", nombre("-1 : ce qu'il en faut ; 0 : aucun")}, {"ou", ici}, {"etendue", nombre("rayon en m ; -1 : selon leur nombre")}}), "ce qui est creusé, bâti ou posé en plus de ce que le genre a déjà")}});
}
std::vector<std::pair<std::string, Json>> temps() {
    return {{"genre", liste(mots({"beau", "nuages", "pluie", "orage", "brouillard", "neige", "tempete_de_sable", "cendres"}, ""), "un ou plusieurs à la fois ; vide : beau")}, {"force", nombre("0 à 1 ; -1 : moyenne")},
        {"vent", objet({{"force", nombre("m/s : 3 brise, 12 fort, 25 tempête ; -1 : celui du temps qu'il fait")}, {"d_ou", mots({"", "nord", "sud", "est", "ouest", "devant", "derriere", "gauche", "droite"}, "d'où il souffle")}})}, {"brouillard", nombre("0 à 1 : à quel point on ne voit plus loin ; -1 : selon le temps")}};
}
Json meteo() {
    auto p = temps(), c = temps(); c.insert(c.begin(), {{"quand", nombre("secondes après le début")}, {"duree", nombre("secondes pour y passer ; -1 : normale")}});
    p.push_back({"change", liste(objet(c), "le temps qui change pendant la partie, seulement si c'est demandé")}); return objet(p);
}
const std::string LIEUX_DITS =
        "- `terrain` : le lieu. Une phrase qui n'en dit rien le laisse vide : c'est la vallée habituelle. Le genre apporte déjà ce qui lui va (un champ de bataille a sa boue, ses cratères et ses tranchées) : n'écris le reste que pour l'accorder à la phrase. Un nom propre, une époque, un film se traduisent par ce qu'on y voyait, avec le temps, l'heure et les hommes qui vont avec :\n"
        "  « Verdun », « 14-18 », « les tranchées » : champ_de_bataille, sol boue, arbres brise, elements tranchee, cratere, barbeles, souche, sacs, bunker, ruine ; meteo vide si la phrase ne dit rien du temps, son ciel bas et couvert vient avec le lieu ; deux ou trois vagues qui montent à l'assaut, des explosions par moments ; un départ `autour`.\n"
        "  « débarquement », « Omaha », « Normandie 44 » : plage, objets sacs et baril ; nuages, vent ; des tireurs en garde sur la hauteur.\n"
        "  « Stalingrad » : village, sol neige ; neige, froid gris. « Vietnam », « jungle » : foret, arbres palmier, riviere ; pluie, brouillard léger.\n"
        "  « Sahara », « western », « Afghanistan » : desert, rochers strates ou vent, muret ou ruine ; beau, chaud, ou tempete_de_sable si c'est dit. « Alpes », « Everest » enneigés : neige. « Pompéi », « Mordor » : volcan, cendres.\n"
        "  Pour tout autre lieu, raisonne pareil : le genre le plus proche, son sol, ce qui s'y dresse, son temps.\n"
        "  Prêts aujourd'hui : tous les genres sauf canyon, volcan et village sous la neige, et la vallée sans rien de creusé ni de bâti. Pour un lieu pas prêt, écris quand même son vrai genre : le jeu garde alors la vallée et le dit lui-même à la personne, donc rien là-dessus dans `manque` ; rends ce lieu par ses hommes, son heure, son temps et ses `objets`. Ne remplace pas un lieu demandé par un autre pour contourner cela.\n";
Json schema(bool change) {
    auto avecVide = [](std::vector<std::string> l) { l.push_back(""); return l; };
    std::vector<std::pair<std::string, Json>> p{
        {"nom", texte("Le titre, deux à quatre mots" + std::string(change ? " ; vide : inchangé" : ""))},
        {"but", objet({{"genre", mots(avecVide({"tuer_tout", "survivre", "detruire", "atteindre", "libre"}), "tuer_tout : plus un ennemi ; survivre : tenir `duree` ; detruire : les véhicules ; atteindre : arriver à `ou` ; libre : pas de fin")}, {"duree", nombre("secondes, pour survivre, ou limite de temps ; -1 : aucune")}, {"ou", ref("lieu")}})},
        {"joueur", objet({{"immortel", oui("rien ne le tue")}, {"vie", nombre("fois la vie normale ; -1 : normale")}, {"munitions_infinies", oui("")}, {"armes", liste(mots(ARMES, ""), "celles qu'il porte ; vide : toutes")}, {"arme", mots(avecVide(ARMES), "celle qu'il tient au départ")}, {"depart", ref("lieu")}, {"vitesse", nombre("fois la normale ; -1 : normale")}, {"saut", nombre("fois la hauteur normale ; -1 : normale")}, {"degats", nombre("fois les dégâts normaux de ses balles ; -1 : normaux")}})},
        {"vagues", liste(objet({{"quand", nombre("secondes après le début ; 0 : déjà là")}, {"nombre", nombre("hommes, 1 à 10000")}, {"genre", mots({"soldat", "tireur", "roquette"}, "tireur : d'élite, de loin ; roquette : lance-roquettes")}, {"ou", ref("lieu")}, {"etendue", nombre("rayon en m où ils sont répartis ; -1 : selon leur nombre")}, {"mission", mots({"attaque", "garde", "patrouille"}, "attaque : ils viennent sur lui")}, {"camp", mots({"ennemi", "allie"}, "")}, {"vie", nombre("fois la normale ; -1 : normale")}, {"precision", nombre("0 : tirent n'importe où, 0.5 : normale, 1 : ne ratent pas ; -1 : normale")}, {"repete", nombre("secondes entre deux arrivées de la même vague ; -1 : une seule")}, {"fois", nombre("combien d'arrivées en tout ; -1 : sans fin si repete")}}), "les hommes")},
        {"vehicules", liste(objet({{"genre", mots({"camion", "jeep"}, "")}, {"nombre", nombre("")}, {"ou", ref("lieu")}, {"soldats", nombre("à bord de chacun")}, {"roule", oui("il roule sur la route")}}), "")},
        {"mines", liste(objet({{"nombre", nombre("1 à 2000")}, {"ou", ref("lieu")}, {"etendue", nombre("rayon en m ; -1 : selon leur nombre")}, {"puissance", nombre("fois une grenade ; -1 : normale")}, {"visibles", oui("")}}), "sautent sous les pas, sous une balle, et l'une par l'autre")},
        {"explosions", liste(objet({{"par_seconde", nombre("0.05 à 20")}, {"de", nombre("secondes : quand elles commencent")}, {"a", nombre("quand elles cessent ; -1 : jamais")}, {"ou", ref("lieu")}, {"etendue", nombre("rayon en m ; -1 : large")}, {"puissance", nombre("fois une grenade ; -1 : normale")}}), "elles tombent au hasard dans l'étendue")},
        {"objets", liste(objet({{"actif", mots(OBJETS, "reservoir, baril et bidon : de l'essence ; groupe : électrogène ; sacs : de sable ; arbre : celui du lieu, il se casse et tombe ; chene, pin… : cet arbre-là, demandé par son nom")}, {"nombre", nombre("")}, {"ou", ref("lieu")}, {"etendue", nombre("rayon en m ; -1 : selon leur nombre")}}), "posés dans le décor")},
        {"monde", objet({{"heure", nombre("0 à 24 ; -1 : seize heures")}, {"gravite", nombre("m/s², Terre 9.81, Lune 1.62 ; -1 : Terre")}, {"vitesse_du_temps", nombre("1 : normal, 0.3 : ralenti ; -1 : normal")}})},
        {"meteo", meteo()}};
    if (!change) p.push_back({"terrain", terrain()});  // le lieu se fabrique à l'ouverture : il ne change pas en route
    if (change) p.push_back({"retire", liste(mots({"soldats", "allies", "mines", "explosions", "vehicules", "objets", "vagues"}, "vagues : celles qui ne sont pas encore arrivées"), "ce qui disparaît, avant d'ajouter le reste")});
    p.push_back({"manque", texte("ce qui est demandé et que ce format ne sait pas faire, une phrase simple et courte adressée à la personne ; vide sinon")});
    Json r = objet(p);
    r.ajouter("$defs", Json::objet({{"lieu", Json::objet({{"anyOf", Json::liste({mots({"", "autour", "devant", "derriere", "gauche", "droite", "colline", "route", "ravin", "crete", "herbes", "partout"}, "autour, devant… : du joueur ; colline : là où il commence d'habitude ; route : au fond de la vallée ; crete : en face ; herbes : cachés dedans ; partout : toute la vallée ; vide : pas dit"), objet({{"x", nombre("m")}, {"z", nombre("m")}})})}})}}));
    return r;
}
Json outil(bool change) {
    return Json::objet({{"type", "function"}, {"function", Json::objet({{"name", change ? "changer" : "niveau"}, {"strict", true}, {"description", change ? "Change la partie en cours." : "Ouvre une partie à jouer."}, {"parameters", schema(change)}})}});
}
// Ce qui vaut pour créer comme pour changer.
const char* const REGLES =
    "- Tout ce qui est demandé y est, au nombre dit : 10 000 soldats s'écrivent 10000, jamais moins, même si cela paraît énorme ; le jeu tient ce qu'il peut et le dit lui-même. « des milliers » = 3000, « une armée » = 1000, « plein », « partout » pour des mines = 400, pour des explosions = 3 par seconde, « quelques » = 5.\n"
    "- Tout se combine. « je suis immortel », « je peux pas mourir », « mode dieu » : immortel oui. « balles illimitées », « munitions à fond » : munitions_infinies oui. « l'enfer », « le chaos », « la guerre » : des explosions, des vagues qui se répètent, des véhicules.\n"
    "- « -1 », une liste vide ou « » veulent dire « pas dit » : le jeu met alors une valeur qui se joue bien. N'écris une valeur que si la phrase la donne ou si le niveau en a besoin.\n"
    "- Les lieux : un mot de la liste, ou x et z en mètres, seulement si la phrase donne des distances ; le joueur commence en 0, 0 et regarde vers les z négatifs.\n"
    "- Zombies, robots, ninjas, monstres, dragons, avions, chars qui roulent, bateaux, grande ville : le jeu ne les a pas. Mets ce qui s'en rapproche le plus parmi ce qui existe (des zombies : des soldats en attaque, precision 0) et dis-le dans `manque`, simplement (« Il n'y a pas de zombies : ce sont des soldats. »). Si tout existe, `manque` est vide. Ne parle jamais du format ni d'un champ.\n"
    "- Les phrases sont tapées vite : comprends malgré les fautes, l'argot et les mots manquants.\n";
Json message(const char* r, std::string t) { return Json::objet({{"role", r}, {"content", std::move(t)}}); }

bool garder(const std::string& cle, Json& j) {  // faux : pas dit
    switch (j.genre) {
    case Json::Rien: return false;
    case Json::Texte: if (j.t == "oui" || j.t == "non") j = Json(j.t == "oui"); return j.genre != Json::Texte || !j.t.empty();
    case Json::Nombre: return std::isfinite(j.n) && (j.n != -1 || cle == "x" || cle == "z");
    case Json::Liste: { std::vector<Json> l; for (auto& x : j.l) if (garder("", x)) l.push_back(std::move(x)); j.l = std::move(l); return !j.l.empty(); }
    case Json::Objet: { std::vector<std::pair<std::string, Json>> o; for (auto& [k, x] : j.o) if (garder(k, x)) o.push_back({k, std::move(x)}); j.o = std::move(o); return !j.o.empty(); }
    default: return true;
    }
}
}  // namespace

void proposerNiveau(Json& d) {
    for (auto& [k, v] : d.o) {
        if (k == "tools") v.l.push_back(outil(false));
        if (k == "messages" && !v.l.empty()) for (auto& [c, t] : v.l[0].o) if (c == "content") t.t += std::string(
            "\n\nUNE PARTIE À JOUER\n"
            "À la place de `jouer`, appelle `niveau` quand la personne veut une partie où elle est elle-même dans la scène, l'arme à la main, dans une grande vallée : « fais-moi un niveau », « une bataille », « une mission », « 200 soldats qui m'attaquent », « 10 000 soldats, moi immortel, des explosions et des mines partout », « je dois survivre cinq minutes », « lâche-moi au milieu d'une armée ». Le signe sûr : elle parle d'elle dans le combat (« je », « moi », « me »), d'une partie, ou d'une foule d'ennemis. Tout le reste reste `jouer` : agir sur les objets d'ici, en ajouter quelques-uns, même un soldat, les faire tirer ou exploser.\n") + REGLES +
            "- Sans but dit : tuer_tout s'il y a des ennemis, libre sinon. « survivre » sans durée : 180. Des ennemis sans lieu dit : devant s'ils sont peu, partout au-delà de 300. Ce qui n'est pas demandé n'est pas ajouté ; mais une demande vague (« fais-moi un niveau de fou ») te laisse inventer un niveau riche mais écrit court : trois vagues au plus, deux sortes d'objets, une ou deux entrées par autre liste.\n"
            "- Des arrivées qui se répètent sans fin ne laissent jamais « plus un ennemi » : avec elles, le but est survivre (300 sans durée dite), sauf si le nombre d'arrivées est donné.\n"
            + LIEUX_DITS +
            "- Pour un niveau, rien n'est refusé : `manque` accompagne le niveau, il ne le remplace pas. Une demande qui corrige le niveau d'avant (« pareil avec plus de mines ») : le niveau d'avant en entier, avec le changement.\n";
    }
}
Json demanderChangement(const std::string& phrase, const std::string& courant, const std::string& etat, const std::string& refuse, const std::string& fautes) {
    std::string t = "Le niveau en cours : " + courant + "\nOù il en est : " + etat + "\n\nLa demande : « " + phrase + " »";
    if (!refuse.empty()) t += "\n\nTa première réponse : " + refuse + "\nElle ne peut pas être jouée :\n" + fautes + "\nCorrige-la.";
    return Json::objet({{"messages", Json::liste({message("system", std::string(
        "Une personne joue à un jeu de tir sur son Mac, dans une grande vallée. Elle met en pause et demande un changement, en français parlé. Tu réponds en appelant `changer`, une seule fois, avec SEULEMENT ce qui change : la partie continue, tout ce que tu n'écris pas reste comme il est.\n\nRÈGLES\n") + REGLES +
        "- vagues, vehicules, mines, explosions, objets : ce que tu écris S'AJOUTE à ce qui est là. « ajoute 500 soldats » : une vague de 500, quand 0. « deux fois plus » : n'écris que ce qui manque pour y arriver, donc autant qu'il y en a déjà (3 explosions par seconde : tu en ajoutes 3 ; 200 soldats encore là : 200). `quand` et `de` se comptent à partir de maintenant.\n"
        "- « enlève les mines », « plus d'explosions » au sens de « plus aucune », « arrête les bombes » : `retire`. « moitié moins de mines » : retire mines, puis ajoute la moitié. « plus » suivi d'un nombre ou « encore plus » : davantage.\n"
        "- joueur, monde, but : une valeur écrite remplace la précédente. « finalement je veux pouvoir mourir » : immortel non. « fais nuit » : heure 23. « qu'il pleuve » : meteo pluie. Le lieu, lui, ne change pas pendant la partie : dis-le dans `manque` (« Pour changer de lieu, il faut une nouvelle partie. »). « au ralenti » : vitesse_du_temps 0.3. « vitesse normale » : 1.\n"), message("user", t)})}, {"tools", Json::liste({outil(true)})}, {"tool_choice", "required"}, {"temperature", 0}, {"thinking", Json::objet({{"type", "disabled"}})}});
}
std::string nettoyer(const std::string& r) { Json j; if (!Json::lire(r, j) || j.genre != Json::Objet) return ""; garder("", j); return j.ecrire(); }
}  // namespace ep
