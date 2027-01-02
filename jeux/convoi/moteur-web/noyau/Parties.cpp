#include "Parties.hpp"
#include <algorithm>
#include <cstring>
#include <numeric>
#include <set>

namespace sm {
std::string nommer(const std::string& s) {
    static const std::pair<const char*, const char*> A[] = {{"à", "a"}, {"â", "a"}, {"é", "e"}, {"è", "e"}, {"ê", "e"}, {"ë", "e"}, {"î", "i"}, {"ï", "i"}, {"ô", "o"}, {"ù", "u"}, {"û", "u"}, {"ç", "c"}, {"É", "e"}, {"È", "e"}, {"Ê", "e"}, {"À", "a"}, {"œ", "oe"}};
    std::string r;
    for (size_t i = 0; i < s.size();) {
        bool fait = false;
        for (auto& [a, b] : A) if (s.compare(i, std::strlen(a), a) == 0) { r += b; i += std::strlen(a); fait = true; break; }
        if (fait) continue;
        char c = s[i++];
        if (c >= 'A' && c <= 'Z') c = char(c + 32);
        r += (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' ? c : '_';
    }
    return r;
}

namespace {
// Nom simple, puis ce qu'il recouvre : des noms de pièces où « * » vaut n'importe quoi, et après « @ » des ouvertures, avec tout ce qui bouge d'un seul tenant avec leur battant.
// « ? » : la règle ne vaut que pour l'objet qui a cette pièce ; le même mot ne recouvre pas la même chose d'une arme à l'autre.
// « § » : un autre mot pour la même chose, compris mais jamais proposé. Les côtés s'écrivent au masculin : « droite » se lit « droit ».
struct Regle { const char *nom, *quoi; };
const Regle REGLES[] = {
    {"roue_avant_gauche", "roue_avant_gauche_*"}, {"roue_avant_droit", "roue_avant_droit_*"}, {"roue_milieu_gauche", "roue_milieu_gauche_*"}, {"roue_milieu_droit", "roue_milieu_droit_*"},
    {"roue_arriere_gauche", "roue_arriere_gauche_*"}, {"roue_arriere_droit", "roue_arriere_droit_*"}, {"roue_secours", "roue_secours_*"},
    {"§pneu_avant_gauche", "roue_avant_gauche_pneu"}, {"§pneu_avant_droit", "roue_avant_droit_pneu"}, {"§pneu_milieu_gauche", "roue_milieu_gauche_pneu"}, {"§pneu_milieu_droit", "roue_milieu_droit_pneu"},
    {"§pneu_arriere_gauche", "roue_arriere_gauche_pneu"}, {"§pneu_arriere_droit", "roue_arriere_droit_pneu"},
    {"porte_gauche", "@*porte_gauche"}, {"porte_droit", "@*porte_droit"}, {"§porte", "@*porte_gauche @*porte_droit"}, {"§portiere", "@*porte_gauche @*porte_droit"}, {"§portiere_gauche", "@*porte_gauche"}, {"§portiere_droit", "@*porte_droit"},
    {"capot", "@capot_*"}, {"§capot_gauche", "@capot_*_gauche"}, {"§capot_droit", "@capot_*_droit"}, {"hayon", "@*hayon"}, {"§ridelle_arriere", "@*hayon"},
    {"pare_brise", "*pare_brise_gauche *pare_brise_droit @*pare_brise"}, {"vitre_gauche", "*_vitre_gauche"}, {"vitre_droit", "*_vitre_droit"}, {"lunette", "*_lunette"},
    {"calandre", "capot_lame* capot_seuil capot_fronton capot_montant_*"}, {"aile_gauche", "*_aile_gauche"}, {"aile_droit", "*_aile_droit"}, {"pare_chocs", "*_pare_chocs"},
    {"phare_gauche", "eclairage_pied_gauche eclairage_cuve_gauche eclairage_prise_gauche eclairage_miroir_gauche eclairage_culot_gauche eclairage_ampoule_gauche eclairage_joint_gauche eclairage_glace_gauche eclairage_cerclage_gauche"},
    {"phare_droit", "eclairage_pied_droit eclairage_cuve_droit eclairage_prise_droit eclairage_miroir_droit eclairage_culot_droit eclairage_ampoule_droit eclairage_joint_droit eclairage_glace_droit eclairage_cerclage_droit"},
    {"feu_arriere_gauche", "eclairage_*rouge_gauche eclairage_*clignotant_ar_gauche eclairage_support_arriere_gauche"}, {"feu_arriere_droit", "eclairage_*rouge_droit eclairage_*clignotant_ar_droit eclairage_support_arriere_droit"},
    {"retroviseur_gauche", "cabine_*_retro_gauche cabine_miroir_gauche"}, {"retroviseur_droit", "cabine_*_retro_droit cabine_miroir_droit"},
    {"reservoir", "equipement_reservoir equipement_fond_* equipement_cloison_* equipement_bouchon"}, {"batterie", "eclairage_batterie* eclairage_couvercle* eclairage_element* eclairage_pont_serie"},
    {"radiateur", "accessoires_radiateur accessoires_boite_haut* accessoires_boite_bas*"}, {"volant", "commandes_volant commandes_rayon* commandes_moyeu"},
    {"siege_conducteur", "interieur_*conducteur*"}, {"banquette", "interieur_*passagers*"}, {"boite_a_gants", "@*portillon"},
    {"grenade_1", "@grenade_1"}, {"grenade_2", "@grenade_2"}, {"grenade_3", "@grenade_3"}, {"grenade_4", "@grenade_4"}, {"§grenade", "@grenade_*"}, {"§grenades", "@grenade_*"}, {"fumigene", "@fumigene"},
    {"plancher_benne", "benne_fond_* benne_lisse_*"}, {"banc_gauche", "@*banc_gauche"}, {"banc_droit", "@*banc_droit"}, {"coffre", "@*coffre"}, {"jerrycans", "*jerrycan*"},
    {"treuil", "equipement_tambour equipement_cable equipement_*treuil equipement_flasque_* equipement_palier_* equipement_reducteur equipement_corbeille"}, {"klaxon", "*klaxon*"}, {"extincteur", "interieur_extincteur interieur_culot interieur_poudre interieur_robinet"},
    // Les armes. La première pièce nommée dit laquelle ; « @ » prend le battant avec tout ce qu'il emmène.
    {"detente", "?pontet detente patte"}, {"§gachette", "?pontet detente patte"},
    // pistolet
    {"chargeur", "?chargeur_droit chargeur_* avant arriere talon patin plateau cartouche_*"}, {"glissiere", "?chargeur_droit @recul"}, {"§culasse", "?chargeur_droit @recul"}, {"chien", "?chargeur_droit @chien"}, {"canon", "?chargeur_droit canon appui"},
    {"poignee", "?chargeur_droit devant dos flanc_* bois_* soleil_* vis_*"}, {"§crosse", "?chargeur_droit devant dos flanc_* bois_* soleil_* vis_*"}, {"etui", "?chargeur_droit soufflet cuir_* toile rivet_* carte rabat bride fermoir pression"}, {"§holster", "?chargeur_droit soufflet cuir_* toile rivet_* carte rabat bride fermoir pression"}, {"cartouches", "?chargeur_droit cartouche_*"}, {"§balles", "?chargeur_droit cartouche_*"},
    // fusil d'assaut
    {"chargeur", "?mag_gauche mag_* dos_mag bec chargeur planchette serpentin"}, {"crosse", "?mag_gauche aile broche crosse diagonale montant bord talon rondelle vis_rondelle selle"}, {"canon", "?mag_gauche manchon canon jonc bouche frette aileron anneau perle"},
    {"culasse", "?mag_gauche @course"}, {"couvercle", "?mag_gauche @levage"}, {"poignee", "?mag_gauche poignee pommeau"}, {"garde_main", "?mag_gauche collier bague garde_* pont berceau riviere"}, {"bretelle", "?mag_gauche bretelle oeil_* cuir_* clou_*"},
    // fusil à pompe
    {"crosse", "?cartouchiere crosse talon joint collier"}, {"canon", "?cartouchiere canon fond frette bouche guidon perle"}, {"pompe", "?cartouchiere @pomper"}, {"§garde_main", "?cartouchiere @pomper"}, {"tube", "?cartouchiere tube embout jonc bride_* tete_*"}, {"§chargeur", "?cartouchiere tube embout jonc bride_* tete_*"},
    {"cartouches", "?cartouchiere cartouche_* culot_*"}, {"§balles", "?cartouchiere cartouche_* culot_*"}, {"cartouchiere", "?cartouchiere cartouchiere toile bouton_* boucle_* cartouche_* culot_*"},
    // fusil de sniper
    {"lunette", "?corps_objectif corps_objectif objectif cone corps_oculaire oculaire bonnette bague_oculaire tube collier_* vis_ar_* vis_av_* tourelle molette_*"}, {"§viseur", "?corps_objectif corps_objectif objectif cone corps_oculaire oculaire bonnette bague_oculaire tube collier_* vis_ar_* vis_av_* tourelle molette_*"},
    {"canon", "?corps_objectif tonnerre canon"}, {"crosse", "?corps_objectif crosse talon joue lacet_*"}, {"garde_main", "?corps_objectif fut"}, {"culasse", "?corps_objectif @recul"}, {"§verrou", "?corps_objectif @recul"}, {"chargeur", "?corps_objectif chargeur semelle plateau spirale"}, {"bipied", "?corps_objectif selle traverse genou_* pied_* sabot_*"}, {"bretelle", "?corps_objectif bretelle patte_* boucle_*"},
    // mitrailleuse
    {"crosse", "?talon_boitier crosse talon bride_* clou_*"}, {"canon", "?talon_boitier canon bague_* manchon_* bras_* vis_bras_* anse guidon bouche"}, {"culasse", "?talon_boitier @glissiere"}, {"couvercle", "?talon_boitier @capot"}, {"§capot", "?talon_boitier @capot"}, {"poignee", "?talon_boitier poignee semelle vis_poignee_*"},
    {"bipied", "?talon_boitier selle genou_* axe_droit axe_gauche jambe_* patin_*"}, {"bande", "?talon_boitier maillon_* cartouche_*"}, {"§cartouches", "?talon_boitier cartouche_* libre_*"}, {"§balles", "?talon_boitier cartouche_* libre_*"}, {"§chargeur", "?talon_boitier maillon_* cartouche_*"}, {"boite_a_cartouches", "?talon_boitier fond caisse_* bout_caisse_* ourlet toile_* libre_*"},
    // lance-roquettes
    {"tube", "?bouclier tube col_* toile bride_*"}, {"§canon", "?bouclier tube col_* toile bride_*"}, {"roquette", "?bouclier @coulisser"}, {"bouclier", "?bouclier bouclier anneau"}, {"poignee", "?bouclier sabot poignee talon vis_poignee_*"}, {"viseur", "?bouclier @rabattre"}, {"epaule", "?bouclier epaule patte"}, {"berceau", "?bouclier berceau_* console pivot ressort rebord_* tete_*"},
    // la mitrailleuse montée sur la jeep
    {"mitrailleuse", "?cabine_affut_mat mitrailleuse_*"}, {"§arme", "?cabine_affut_mat mitrailleuse_*"}, {"affut", "?cabine_affut_mat cabine_affut_*"}, {"detente", "?cabine_affut_mat mitrailleuse_detente mitrailleuse_patte"}, {"§gachette", "?cabine_affut_mat mitrailleuse_detente mitrailleuse_patte"},
    {"couvercle_mitrailleuse", "?cabine_affut_mat @mitrailleuse_capot"}, {"culasse", "?cabine_affut_mat @mitrailleuse_glissiere"}, {"jerrican", "jerrican_*"}, {"§jerrycan", "jerrican_*"},
    // mallette
    {"couvercle", "?jum_pont @couvercle"}, {"jumelles", "?jum_pont jum_*"}, {"telemetre", "tele_*"}, {"silencieux", "?jum_pont sil_*"}, {"chargeurs", "?jum_pont chargeur_* semelle_* plateau_* spirale_*"}, {"cartouches", "?jum_pont cartouche_*"}, {"§balles", "?jum_pont cartouche_*"}, {"carnet", "?jum_pont carnet_*"}, {"loquets", "?jum_pont loquet_*"},
    // caisse de grenades
    {"couvercle", "?nid_1 @couvercle"}, {"fermoirs", "?nid_1 @fermoir_*"}, {"goupille_1", "?nid_1 @goupille_1"}, {"goupille_2", "?nid_1 @goupille_2"}, {"goupille_3", "?nid_1 @goupille_3"}, {"goupille_4", "?nid_1 @goupille_4"}, {"goupille_fumigene", "?nid_1 @goupille_5"},
    // personnages : ce qu'ils portent
    {"casque", "?coiffe casque coiffe lacet bandeau rivet_*"}, {"jumelles", "?capuche fut_* objectif_* oculaire_* prisme_* bonnette_* gaine_* bague_* pont molette"}, {"cape", "?capuche cape_* frange_* saule_* empiecement"}, {"capuche", "?capuche capuche"}, {"sac", "?capuche sac rabat fermoir bretelle_* bride_*"},
    {"lunettes", "?patte_cle ruban_* sangle_* ecrou_* boucle_* bonnette_* monture_* bague_* filtre_* pont"}, {"cle", "?patte_cle cle machoire molette"}, {"pince", "?patte_cle pince_ext gaine_ext pince_int gaine_int axe_pince"}, {"tournevis", "?patte_cle tournevis bois_tournevis virole talon"}, {"jouet", "?patte_cle jouet roue_*"},
    {"chapeau", "?sabot_g chapeau ruban epingle feuille_*"}, {"baton", "?sabot_g baton"}, {"sac", "?sabot_g sac sangle rivet_* pomme_*"}, {"sabots", "?sabot_g sabot_*"},
    {"bottes", "?botte_g botte_* semelle_* bride_botte_* boucle_botte_*"}, {"§bottes", "?semelle_g botte_* semelle_* oeillets_* lacet_*"}, {"gants", "?gant_g gant_* bride_gant_* boucle_gant_*"}, {"foulard", "?noeud foulard* noeud pan_*"},
    // sacs de sable, chacun avec son sable
    {"sac_1", "*_sac_01"}, {"sac_2", "*_sac_02"}, {"sac_3", "*_sac_03"}, {"sac_4", "*_sac_04"}, {"sac_5", "*_sac_05"}, {"sac_6", "*_sac_06"}, {"sac_7", "*_sac_07"}, {"sac_8", "*_sac_08"}, {"sac_9", "*_sac_09"}, {"sac_10", "*_sac_10"}, {"sac_11", "*_sac_11"}, {"sac_12", "*_sac_12"}, {"sac_13", "*_sac_13"}, {"sac_14", "*_sac_14"},
};
// « droite » et « droit » se valent : les pièces portent l'un ou l'autre selon leur genre.
std::string cote(std::string s) {
    for (size_t k = 0; (k = s.find("droite", k)) != std::string::npos; k += 5) if (k + 6 == s.size() || s[k + 6] == '_' || s[k + 6] == ' ') s.erase(k + 5, 1);
    return s;
}
bool pareil(const char* m, const char* s) {
    if (*m == '*') { for (;; ++s) { if (pareil(m + 1, s)) return true; if (!*s) return false; } }
    return *m == *s && (!*m || pareil(m + 1, s + 1));
}
// Ce qui bouge avec chaque battant, tout étant neuf : ce qui lui reste collé une fois tous les verrous lâchés.
std::vector<std::vector<int>> battants(const Actif& a) {
    std::vector<std::vector<int>> r;
    if (a.ouvertures.empty()) return r;
    auto paire = [](int x, int y) { return std::pair{std::min(x, y), std::max(x, y)}; };
    std::set<std::pair<int, int>> verrous;
    for (auto& o : a.ouvertures) for (auto [x, y] : o.verrous) verrous.insert(paire(x, y));
    std::vector<int> pere(a.morceaux.size()); std::iota(pere.begin(), pere.end(), 0);
    auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
    for (auto& l : a.liens) if (!verrous.count(paire(l.a, l.b))) pere[racine(l.a)] = racine(l.b);
    for (auto& o : a.ouvertures) {
        std::vector<int> l; const int b = racine(a.liaisons[o.liaisons[0]].b);
        for (size_t p = 0; p < a.pieces.size(); ++p) if (!a.pieces[p].morceaux.empty() && racine(a.pieces[p].morceaux[0]) == b) l.push_back(int(p));
        r.push_back(l);
    }
    return r;
}
struct Noms { std::vector<std::string> pieces, ouvertures; std::vector<std::vector<int>> battants; };
Noms noms(const Actif& a) {
    Noms n; for (auto& p : a.pieces) n.pieces.push_back(cote(nommer(p.id))); for (auto& o : a.ouvertures) n.ouvertures.push_back(cote(nommer(o.id)));
    n.battants = battants(a); return n;
}
std::vector<int> suivre(const Regle& r, const Noms& n) {
    std::set<int> l; const std::string t = r.quoi;
    for (size_t k = 0; k < t.size();) {
        size_t f = std::min(t.find(' ', k), t.size()); std::string m = t.substr(k, f - k); k = f + 1;
        if (m[0] == '?') { if (std::find(n.pieces.begin(), n.pieces.end(), m.substr(1)) == n.pieces.end()) return {}; }
        else if (m[0] == '@') { for (size_t i = 0; i < n.ouvertures.size(); ++i) if (pareil(m.c_str() + 1, n.ouvertures[i].c_str())) l.insert(n.battants[i].begin(), n.battants[i].end()); }
        else for (size_t i = 0; i < n.pieces.size(); ++i) if (pareil(m.c_str(), n.pieces[i].c_str())) l.insert(int(i));
    }
    // why: la fusée et le plateau de frein portent la roue ; ils restent au camion quand on la lui enlève
    if (std::strstr(r.nom, "roue_")) std::erase_if(l, [&](int i) { auto& s = n.pieces[i]; return s.ends_with("_fusee") || s.ends_with("_plateau"); });
    return {l.begin(), l.end()};
}
}  // namespace

std::vector<Partie> parties(const Actif& a) {
    std::vector<Partie> r;
    if (a.pieces.size() <= BEAUCOUP) return r;
    const Noms n = noms(a);
    for (auto& g : REGLES) if (g.nom[0] != "§"[0]) if (auto l = suivre(g, n); !l.empty()) {
        std::string s = g.nom; const bool elle = s.starts_with("roue_") || s.starts_with("porte_") || s.starts_with("vitre_") || s.starts_with("aile_");
        r.push_back({elle && s.ends_with("_droit") ? s + "e" : s, l});
    }
    // Les grands ensembles : le premier mot des noms de pièces.
    std::vector<Partie> grands;
    for (size_t i = 0; i < n.pieces.size(); ++i) {
        std::string m = n.pieces[i].substr(0, n.pieces[i].find('_'));
        auto g = std::find_if(grands.begin(), grands.end(), [&](auto& x) { return x.nom == m; });
        if (g == grands.end()) grands.push_back({m, {int(i)}}); else g->pieces.push_back(int(i));
    }
    for (auto& g : grands) if (g.pieces.size() >= 10 && std::none_of(r.begin(), r.end(), [&](auto& x) { return x.nom == g.nom; })) r.push_back(g);
    return r;
}

std::vector<int> designer(const Actif& a, const std::string& nom) {
    const std::string m = cote(nom); std::vector<int> r;
    if (m.empty()) return r;
    auto debut = [&] { for (size_t i = 0; i < a.pieces.size(); ++i) if (std::string s = nommer(a.pieces[i].id); s.starts_with(nom) || cote(s).starts_with(m)) r.push_back(int(i)); return !r.empty(); };
    const bool gros = a.pieces.size() > BEAUCOUP;
    if (!gros && debut()) return r;
    const Noms n = noms(a);
    for (auto& g : REGLES) if (m == g.nom + (std::strncmp(g.nom, "§", 2) ? 0 : 2)) if (r = suivre(g, n); !r.empty()) return r;
    if (gros && debut()) return r;
    for (size_t i = 0; i < n.pieces.size(); ++i) if (("_" + n.pieces[i] + "_").find("_" + m + "_") != std::string::npos) r.push_back(int(i));
    return r;
}

std::vector<int> ouvrants(const Actif& a, const std::vector<int>& pieces) {
    const std::set<int> q(pieces.begin(), pieces.end()); const auto b = battants(a); std::vector<int> r;
    for (size_t k = 0; k < b.size(); ++k) {
        const auto dedans = std::count_if(b[k].begin(), b[k].end(), [&](int p) { return q.count(p) > 0; });
        if (dedans && (size_t(dedans) * 2 >= b[k].size() || size_t(dedans) == q.size())) r.push_back(int(k));
    }
    // why: lever le capot emporte ses volets ; les rabattre en plus ne se demande qu'en les nommant
    std::vector<int> seuls;
    for (int k : r) {
        const int porteur = a.morceaux[a.liaisons[a.ouvertures[k].liaisons[0]].a].piece;
        if (std::none_of(r.begin(), r.end(), [&](int j) { return j != k && std::find(b[j].begin(), b[j].end(), porteur) != b[j].end(); })) seuls.push_back(k);
    }
    return seuls;
}
}  // namespace sm
