// Le pont entre la page et l'établi. Une seule partie à la fois. Les tableaux rendus restent valables jusqu'à l'appel suivant.
#include "Etabli.hpp"
#include "SonEtabli.hpp"
#include <emscripten.h>
#include <cstring>
#include <map>
using namespace etabli;
static std::unique_ptr<Monde> monde;
static std::unique_ptr<SonEtabli> son;
static std::vector<float> poses, faits, gauche, droite;
static std::vector<uint32_t> formes;
static std::map<uint32_t, uint32_t> vues;
static Commande commande;
static OreilleEtabli oreille;
static std::string verbe;
static float etat[24];
extern "C" {
EMSCRIPTEN_KEEPALIVE int ouvrir(const char* dossier) { monde = std::make_unique<Monde>(dossier); return int(monde->pieces().size()); }
EMSCRIPTEN_KEEPALIVE int ecouter(const char* dossier) { son = std::make_unique<SonEtabli>(dossier); return 1; }
EMSCRIPTEN_KEEPALIVE void recommencer() { monde->remettre(); vues.clear(); if (son) son->taire(); }
/// c : oeil 3, vers 3, droite 3, haut 3, dx, dy, approche ; b : appui 1, tourner 2, retourner 4, lacher 8, annuler 16, reposer 32.
EMSCRIPTEN_KEEPALIVE void avancer(double dt, const float* c, int b) {
    auto& k = commande; k.oeil = {c[0], c[1], c[2]}; k.vers = {c[3], c[4], c[5]}; k.droite = {c[6], c[7], c[8]}; k.haut = {c[9], c[10], c[11]}; k.dx = c[12]; k.dy = c[13]; k.approche = c[14];
    k.appui = b & 1; k.tourner = b & 2; k.retourner = b & 4; k.lacher = b & 8; k.annuler = b & 16; k.reposer = b & 32;
    monde->avancer(dt, k);
    oreille = {k.oeil, k.droite, k.haut}; if (son) son->suivre(*monde, oreille);
}
/// Dix nombres par pièce : id, forme, visible, place 3, rotation 4.
EMSCRIPTEN_KEEPALIVE const float* lirePoses() {
    poses.clear(); for (auto& p : monde->pieces()) { const float l[] = {float(p.id), float(p.forme), float(p.visible), p.pose.p.x, p.pose.p.y, p.pose.p.z, p.pose.q.x, p.pose.q.y, p.pose.q.z, p.pose.q.w}; poses.insert(poses.end(), l, l + 10); } return poses.data();
}
EMSCRIPTEN_KEEPALIVE int nombrePoses() { return int(monde->pieces().size()); }
/// Treize nombres par évènement : genre, temps, place 3, matières 2, pièces 2, vitesse, énergie, impulsion, profondeur.
EMSCRIPTEN_KEEPALIVE const float* lireFaits() {
    faits.clear(); for (auto& e : monde->evenements()) { const float l[] = {float(e.genre), float(e.t), e.p.x, e.p.y, e.p.z, float(e.a), float(e.b), float(e.pieceA), float(e.pieceB), e.vitesse, e.energie, e.impulsion, e.profondeur}; faits.insert(faits.end(), l, l + 13); } return faits.data();
}
EMSCRIPTEN_KEEPALIVE int nombreFaits() { return int(monde->evenements().size()); }
EMSCRIPTEN_KEEPALIVE const float* lireEtat() {
    const auto s = monde->survol(); const auto t = monde->tenue(); verbe = s.verbe;
    const float l[] = {float(s.vise), float(s.piece), s.p.x, s.p.y, s.p.z, float(t.tient), float(t.piece), t.leve, t.force, float(t.griffe), float(t.retournable), t.main.p.x, t.main.p.y, t.main.p.z, float(monde->temps())};
    std::memcpy(etat, l, sizeof l); return etat;
}
EMSCRIPTEN_KEEPALIVE const char* lireVerbe() { return verbe.c_str(); }
/// Les formes visibles nées ou changées depuis la dernière lecture : id, version, sommets, adresse, indices, adresse, lots.
EMSCRIPTEN_KEEPALIVE const uint32_t* formesNeuves() {
    formes.assign(1, 0);
    for (auto& p : monde->pieces()) if (p.visible) if (auto* f = monde->forme(p.forme)) if (auto i = vues.find(p.forme); i == vues.end() || i->second != f->version) {
        vues[p.forme] = f->version; ++formes[0];
        const uint32_t l[] = {p.forme, f->version, uint32_t(f->sommets.size()), uint32_t(uintptr_t(f->sommets.data())), uint32_t(f->indices.size()), uint32_t(uintptr_t(f->indices.data())), uint32_t(f->lots.size())}; formes.insert(formes.end(), l, l + 7);
        for (auto& q : f->lots) formes.insert(formes.end(), {q.debut, q.nombre, uint32_t(uintptr_t(q.matiere.c_str()))});
    }
    return formes.data();
}
EMSCRIPTEN_KEEPALIVE int nombreReliefs() { return int(monde->reliefs().size()); }
/// Dix-huit nombres : pièce, version, largeur, hauteur, pas, origine 3, u 3, v 3, zone 4.
EMSCRIPTEN_KEEPALIVE const float* lireRelief(int i) {
    static float l[18]; auto& r = monde->reliefs()[size_t(i)]; const float m[] = {float(r.piece), float(r.version), float(r.largeur), float(r.hauteur), r.pas, r.origine.x, r.origine.y, r.origine.z, r.u.x, r.u.y, r.u.z, r.v.x, r.v.y, r.v.z, float(r.x0), float(r.y0), float(r.x1), float(r.y1)}; std::memcpy(l, m, sizeof m); return l;
}
EMSCRIPTEN_KEEPALIVE const float* creuxRelief(int i) { return monde->reliefs()[size_t(i)].creux.data(); }
EMSCRIPTEN_KEEPALIVE const uint8_t* ecraseRelief(int i) { return monde->reliefs()[size_t(i)].ecrase.data(); }
EMSCRIPTEN_KEEPALIVE void fondre(int n) { gauche.assign(size_t(n), 0); droite.assign(size_t(n), 0); if (son) son->rendre(gauche.data(), droite.data(), n); }
EMSCRIPTEN_KEEPALIVE const float* voieGauche() { return gauche.data(); }
EMSCRIPTEN_KEEPALIVE const float* voieDroite() { return droite.data(); }
}
