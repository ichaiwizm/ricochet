// Une balle parmi les objets : elle vole, entre, ricoche, traverse, repart. Chaque rencontre se calcule quand elle a lieu, avec les objets là où ils sont.
#include "Decor.hpp"
#include "Eclats.hpp"
#include "Tirs.hpp"
#include "Feu.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>

namespace sm {
namespace {
constexpr double PORTEE = 2500, DUREE = 9;   // m, s : au-delà on ne la suit plus
constexpr double JOUR = .002;                // un vide plus grand entre deux morceaux a deux faces, comme une vraie surface
constexpr double EFFLEURE = 2e-5;             // moins profond, elle ne fait que sortir
constexpr double SUITE = .05;                // les morceaux d'un même objet à moins de 5 cm se traversent d'un seul coup
D3 aller(const D3& p, const D3& d, double s) { return {p[0] + d[0] * s, p[1] + d[1] * s, p[2] + d[2] * s}; }
D3 fois(const D3& a, double k) { return {a[0] * k, a[1] * k, a[2] * k}; }
double somme(const D3& a, const D3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
D3 sens(const Balle& b) { double l = std::max(b.vitesse(), 1e-9); return {b.v[0] / l, b.v[1] / l, b.v[2] / l}; }
V3 f(const D3& a) { return {float(a[0]), float(a[1]), float(a[2])}; }
D3 g(const V3& a) { return {a[0], a[1], a[2]}; }
Balle entre(const Balle& a, const Balle& b, double k) {
    Balle r = a;
    for (int i = 0; i < 3; ++i) { r.p[i] += (b.p[i] - a.p[i]) * k; r.v[i] += (b.v[i] - a.v[i]) * k; }
    r.t += (b.t - a.t) * k; r.vol += (b.vol - a.vol) * k;
    return r;
}
uint32_t graine(const Balle& b, size_t k) { return uint32_t(b.tour * 6.8e8) * 2654435761u + uint32_t(k) * 7919u; }
// Rayon de ce que la balle ouvre, selon qu'elle est droite, écrasée ou en travers.
float ouvre(const Balle& b, const Projectile& pr) {
    double s = std::sin(b.bascule), r = .5 * pr.calibre * b.ouverture, l = .25 * (pr.longueur + pr.calibre);
    return float(r + std::max(0., l - r) * s * s);
}
// Une matière dure et cassante s'écaille autour du trou ; une matière qui se déchire, à peine. Rapport au rayon du trou, estimation.
float ecaille(const Matiere& m, double energie, bool sortie) {
    double casse = 1.6 * cassant(m);
    return float(1.25 + (sortie ? .35 : 0) + casse * (sortie ? 3.6 : 2.6) * std::cbrt(std::min(energie, 4000.) / 3000));
}
double chrono(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }
void tracer(Tir& t, const D3& p0, double t0, const Balle& b) {
    const float m = t.balle.masse;
    double l = std::sqrt(somme(aller(b.p, p0, -1), aller(b.p, p0, -1)));
    if (b.t > t0) t.trajet.push_back({t0, b.t, f(p0), f(b.p), float(l / (b.t - t0)), float(b.ouverture), m > 0 ? float(b.masse / m) : 1, float(b.bascule)});
}
}  // namespace

void Simulation::lancerEnLAir(EnVol& x) const {
    x.air.clear(); x.terre = false;
    if (x.b.vitesse() < 3) { x.finie = true; return; }
    x.air.push_back(x.b);
    const D3 o = x.b.p;
    while (true) {
        Balle a = x.air.back(), b = a;
        voler(b, x.pr, milieu_, PAS);
        if (b.p[1] <= 0 && a.p[1] > 0) { x.air.push_back(entre(a, b, a.p[1] / (a.p[1] - b.p[1]))); x.air.back().p[1] = 0; x.terre = true; }
        // Ce qui ne bouge pas arrête la suite ici, une fois pour toutes : rien d'autre ne le cherchera.
        if (decor_) {
            const Balle c = x.terre ? x.air.back() : b; D3 e = aller(c.p, a.p, -1); const double l = std::sqrt(somme(e, e)); Decor::Passage q;
            if (l > 1e-9 && decor_->couper(a.p, fois(e, 1 / l), l, q)) { if (x.terre) x.air.pop_back(); x.air.push_back(entre(a, c, std::max(q.a / l, 1e-9))); x.terre = true; }
        }
        if (x.terre) break;
        x.air.push_back(b);
        D3 e = aller(b.p, o, -1);
        if (somme(e, e) > PORTEE * PORTEE || b.vol > DUREE || b.p[1] < -.01) break;
    }
}

double Simulation::rencontre(const EnVol& x, double t0, double t1) const {
    if (x.finie || x.air.size() < 2 || t1 < x.b.t || t0 > x.air.back().t) return -1;
    const Fige fige(*this);
    size_t k = size_t(std::clamp((std::max(t0, x.b.t) - x.b.t) / PAS, 0., double(x.air.size() - 2)));
    // why: prévue d'un coup, une balle interrogeait à chacun de ses pas, trois cents fois, tout ce qui vit dans la vallée. Un long bout de sa route que rien n'approche se juge d'un trait.
    constexpr size_t BOUT = 32; size_t vu = 0; bool libre = false;
    for (; k + 1 < x.air.size() && x.air[k].t <= t1; ++k) {
        const Balle &A = x.air[k], &B = x.air[k + 1];
        if (k >= vu) {
            size_t fin = k + 1; while (fin + 1 < x.air.size() && fin < k + BOUT && x.air[fin].t < t1) ++fin;
            libre = false; vu = fin;
            if (fin > k + 2) {
                const D3 &p = A.p, e = aller(x.air[fin].p, p, -1); const double L = std::max(somme(e, e), 1e-12); double large = 0;
                for (size_t i = k + 1; i < fin; ++i) { const D3 q = aller(x.air[i].p, p, -1), r = aller(q, e, -std::clamp(somme(q, e) / L, 0., 1.)); large = std::max(large, somme(r, r)); }
                libre = degage(p, x.air[fin].p, std::sqrt(large));
            }
        }
        double h0 = std::max(t0, A.t), h1 = std::min(t1, B.t);
        if (h1 < h0 || B.t <= A.t) continue;
        Balle a = entre(A, B, (h0 - A.t) / (B.t - A.t)), b = entre(A, B, (h1 - A.t) / (B.t - A.t));
        D3 d = aller(b.p, a.p, -1); double l = std::sqrt(somme(d, d));
        if (l > 1e-9 && !libre) {
            d = {d[0] / l, d[1] / l, d[2] / l};
            for (auto& c : coupes(a.p, d, l + .001, h0 < x.libre ? x.quitte : -1)) if (c.a <= l && c.b > EFFLEURE) return h0 + (h1 - h0) * c.a / l;
        }
        if (k + 2 == x.air.size() && x.terre && h1 >= B.t) return B.t;
    }
    return -1;
}

// De la première surface touchée jusqu'à l'air libre, ou jusqu'à l'arrêt.
void Simulation::traverser(EnVol& x, Tir& t, std::vector<Trou>& trous, std::vector<Impact>& impacts) const {
    const Fige fige(*this); Balle& b = x.b;
    Face face;
    int dernier = -2, corps = -1;  // l'objet où elle est : -1 le sol, -2 et -3 aucun, -10 et moins le décor
    int canal = -1; D3 cap{};      // le trou en cours, et sa direction dans l'objet
    bool ricoche = false;
    size_t debut = t.traversees.size();
    double chemin = t.traversees.empty() ? 0 : t.traversees.back().sortie;
    x.quitte = -1;
    Decor::Passage fixe;           // le décor qu'elle a devant elle
    auto matiere = [&](int grain) -> const Matiere& { return grain < 0 ? matiereFixe(fixe.matiere) : exemplaires_[grains_[grain].exemplaire].actif->matieres[grains_[grain].matiere]; };
    auto impact = [&](Impact::Genre q, int grain, const D3& n) {
        if (grain >= 0 && grains_[grain].segment()) return;
        impacts.push_back({q, b.t, f(b.p), f(n), f(sens(b)), float(b.vitesse()), float(b.energie()), ouvre(b, x.pr), ouvre(b, x.pr) * (grain < 0 && fixe.matiere < 0 ? 4 : ecaille(matiere(grain), b.energie(), q == Impact::Sortie)), grain, graine(b, impacts.size() + t.traversees.size() * 31), grain < 0 ? fixe.matiere : -1});
    };
    // Vers où la surface touchée regarde l'air libre.
    // why: entre deux briques, la balle peut entrer par un flanc que la voisine cache ; pris pour la surface, il la ferait ricocher à l'intérieur du mur. La pente se lit alors sur ce qui l'entoure, à un calibre.
    auto dehors = [&](const Coupe& c) {
        const D3 n = g(c.n), d = sens(b); const int objet = grains_[c.grain].exemplaire;
        auto voisin = coupes(aller(aller(b.p, n, .001), d, .0005), d, .002);
        if (std::none_of(voisin.begin(), voisin.end(), [&](auto& k) { return k.grain != c.grain && k.a <= 0 && grains_[k.grain].exemplaire == objet; })) return n;
        const double h = x.pr.calibre, recul = 4 * h;
        D3 u = std::fabs(d[1]) < .9 ? D3{-d[2], 0, d[0]} : D3{0, d[2], -d[1]}, r = fois(d, -1); u = fois(u, 1 / std::sqrt(somme(u, u)));
        const D3 w{d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0]};
        for (auto& e : {u, w}) {
            double fond[2]; bool deux = true;
            for (int k = 0; k < 2; ++k) {
                auto l = coupes(aller(aller(b.p, e, k ? h : -h), d, -recul), d, 2 * recul);
                auto i = std::find_if(l.begin(), l.end(), [&](auto& q) { return grains_[q.grain].exemplaire == objet; });
                if (i == l.end()) deux = false; else fond[k] = i->a;
            }
            if (deux) r = aller(r, e, (fond[1] - fond[0]) / (2 * h));
        }
        return fois(r, 1 / std::sqrt(somme(r, r)));
    };
    int dedans = -1;  // le grain où elle se trouve
    auto sortir = [&] {
        if (dernier == -2 || ricoche) return;
        if (b.vitesse() > 0) impact(Impact::Sortie, dedans, sens(b));
        if (canal >= 0 && b.vitesse() > 0) { trous[canal].jour = true; trous[canal].cratereSortie = trous[canal].rayonSortie * ecaille(matiere(dedans), b.energie(), true); }
        canal = -1;
    };
    for (int garde = 0; garde < 4000 && b.vitesse() > 0; ++garde) {
        const D3 d = sens(b);
        auto l = coupes(b.p, d, 1.5);
        const Coupe* c = nullptr;
        for (auto& k : l) if (k.b > EFFLEURE) { c = &k; break; }
        double sol = b.p[1] <= 1e-7 ? 0 : d[1] < -1e-6 ? b.p[1] / -d[1] : 1e9;
        bool terre = b.p[1] <= 1e-7 || (sol < 1.5 && (!c || sol <= c->a));
        D3 haut{0, 1, 0}; double bout = 1e9; Decor::Passage ici;
        if (decor_ && decor_->couper(b.p, d, terre ? sol : c ? std::clamp(c->a, 0., 1.5) + 1e-9 : 1.5, ici)) { terre = true; sol = ici.a; haut = g(ici.n); bout = ici.b; }
        if (!terre && !c) break;
        const double vide = terre ? sol : std::max(0., c->a);
        const int objet = !terre ? grains_[c->grain].exemplaire : ici.objet < 0 ? -1 : -10 - ici.objet;
        // Un objet creux et plein : le liquide freine comme une matière sans résistance ; la balle y bascule, sa traînée double (estimation).
        if (objet >= 0 && objet == dernier && vide > JOUR) if (float rho = 0, mouille = feu_->corde(objet, f(b.p), f(d), 0, float(vide), rho); mouille > 0) {
            sortir(); dernier = -3;
            const double v0 = b.vitesse(), e0 = b.energie(), a = .25 * 3.14159265 * std::pow(x.pr.calibre * std::max(x.pr.expansion, b.ouverture), 2), k = std::exp(-x.pr.trainee * rho * a * mouille / b.masse);
            const D3 p0 = b.p; const double t0 = b.t; const bool noyee = v0 * k < 5;
            b.p = aller(b.p, d, noyee ? .6 * mouille : vide); b.t += (noyee ? .6 * mouille : vide) / (.5 * v0 * (1 + k)); b.v = fois(b.v, noyee ? 0 : k);
            tracer(t, p0, t0, b);
            t.noyes.push_back({objet, f(aller(p0, d, .5 * vide)), float(e0 - b.energie())}); t.energieLaissee += float(e0 - b.energie());
            t.vitesseSortie = float(b.vitesse()); t.arretee = noyee;
            continue;
        }
        if (vide > (dernier == -2 ? .004 : objet == dernier ? SUITE : 1e-4)) break;
        if (vide > JOUR && dernier != -2) { sortir(); dernier = -3; }
        if (vide > 0) { D3 p0 = b.p; double t0 = b.t; b.p = aller(b.p, d, vide); b.t += vide / b.vitesse(); tracer(t, p0, t0, b); }
        if (!terre && canal >= 0 && dedans >= 0 && grains_[dedans].segment() != grains_[c->grain].segment()) canal = -1;
        dedans = terre ? -1 : c->grain;
        const bool premier = t.dernier <= t.depart;
        if (!terre && !t.touche) { t.touche = true; t.vitesseEntree = float(b.vitesse()); t.impact = b.t; }
        if (x.pr.charge > 0) { t.dernier = b.t; t.arretee = !terre; t.energieLaissee += float(b.energie()); t.vitesseSortie = 0; b.v = {}; x.eclate = true; break; }
        if (!terre || premier) t.dernier = b.t;  // après l'objet, ses rebonds au loin sur le sol ne comptent plus
        Matiere creuse; const float part = terre ? 1 : exemplaires_[objet].actif->morceaux[grains_[dedans].morceau].plein;
        if (part < 1) { creuse = matiere(dedans); creuse.densite *= part; creuse.resistance *= part; }  // des tôles et du vide : elle y rencontre moins de matière
        if (objet != dernier) {
            if (dernier != -2 && dernier != -3) sortir();
            if (terre) fixe = ici;
            face = {b.p, terre ? haut : dehors(*c), true};
            impact(Impact::Entree, dedans, face.n);
            dernier = objet; canal = -1;
        }
        const Matiere& m = part < 1 ? creuse : matiere(dedans);
        // Le canal, dans l'objet au repos ; il se suit d'un morceau à l'autre tant qu'il reste droit.
        const float ech = terre ? 1 : exemplaires_[objet].echelle;
        auto repos = [&](double s) { return V3{(c->lieu[0] + c->sens[0] * float(s)) / ech, (c->lieu[1] + c->sens[1] * float(s)) / ech, (c->lieu[2] + c->sens[2] * float(s)) / ech}; };
        if (!terre && (canal < 0 || corps != c->corps || somme(cap, g(c->sens)) < .9994)) {
            const bool entree = canal < 0;
            if (!entree && m.referme >= 1) trous[canal].rayonSortie = 0;  // derrière, des grains ont déjà bouché le passage, même s'ils ne tiennent plus à ce qu'elle vient de percer
            canal = int(trous.size()); cap = g(c->sens); corps = c->corps;
            float r = ouvre(b, x.pr) / ech * (1 - m.referme);  // le caoutchouc se referme derrière elle
            trous.push_back({b.t, repos(vide), repos(vide), r, objet, r, entree ? r * ecaille(m, b.energie(), false) : 0, 0, !grains_[dedans].segment() && m.epaisseur <= 0});
        }
        const double fin = terre ? bout : c->b;
        double plein = fin;  // jusqu'où l'objet continue sans vide devant elle
        if (!terre) for (auto& k : l) if (k.a <= plein + JOUR && grains_[k.grain].exemplaire == objet) plein = std::max(plein, k.b);
        double s = vide;
        const Balle a = b;
        D3 p0 = b.p; double t0 = b.t, trace = 0, laisse = 0; D3 elan{};
        while (s < fin && b.vitesse() > 0) {
            const double ds = std::min(pasPercer(b, x.pr), fin - s + 1e-6);
            face.reste = plein - s;
            const double avant = b.vitesse();
            Perte r = percer(b, x.pr, m, face, ds);
            // Les morceaux que la balle perd dans une plaque mince la traversent avec elle : la plaque ne reçoit que ce qui la freine.
            if (m.epaisseur > 0) { r.energie -= .5 * r.detachee * avant * avant; r.elan = aller(r.elan, d, -r.detachee * avant); }
            s += ds; trace += ds; laisse += r.energie; elan = aller(elan, r.elan, 1);
            if (trace > .01) { tracer(t, p0, t0, b); p0 = b.p; t0 = b.t; trace = 0; }
            if (b.vitesse() <= 0) break;
            D3 n = sens(b);
            if (face.la && somme(n, face.n) > 0 && somme(aller(b.p, face.p, -1), face.n) >= -EFFLEURE) { ricoche = true; break; }
            if (somme(d, n) < 1 - (menage_.large ? 3e-4 : 1.5e-6)) break;  // elle a tourné : ce qu'elle a devant elle se relit. why: au dixième de degré près, un corps traversé se relisait trente fois ; dans une bataille, un degré et demi suffit
        }
        tracer(t, p0, t0, b);
        if (!terre) {
            t.energieLaissee += float(laisse);
            t.vitesseSortie = float(b.vitesse()); t.arretee = b.vitesse() <= 0;
            if (t.traversees.size() > debut && t.traversees.back().grain == c->grain) {
                auto& k = t.traversees.back();
                k.sortie += float(s - vide); k.vApres = float(b.vitesse()); k.energie += float(laisse); k.p1 = f(b.p);
                for (int i = 0; i < 3; ++i) k.elan[i] += float(elan[i]);
            } else t.traversees.push_back({c->grain, float(chemin), float(chemin + s - vide), float(a.vitesse()), float(b.vitesse()), float(laisse), f(a.p), f(b.p), f(elan), ouvre(b, x.pr)});
            chemin += s - vide;
            trous[canal].b = repos(s); trous[canal].rayonSortie = ouvre(b, x.pr) / ech * (1 - m.referme);
        }
        if (ricoche) { impact(Impact::Ricochet, dedans, face.n); ++t.ricochets; b.p = aller(b.p, face.n, 1e-4); break; }
    }
    if (b.vitesse() > 0) { sortir(); x.quitte = ricoche ? std::max(dernier, -1) : -1; }
    b.instable = true;
    x.libre = b.t + .03 / std::max(b.vitesse(), 1.);
    t.masseRestante = b.masse; t.ouverture = b.ouverture; t.bascule = b.bascule;
}

// La suite si plus rien ne bouge : ce que l'on montre dès le départ du coup.
void Simulation::prevoir(EnVol& x, Tir& t) const {
    const Fige fige(*this); EnVol y = x;
    int rompus = t.liensRompus, groupes = t.groupes; double calcul = t.calculMs;
    t = x.reel; t.liensRompus = rompus; t.groupes = groupes; t.calculMs = calcul;
    std::vector<Trou> trous; std::vector<Impact> impacts;
    x.prevu = -1;
    double depuis = std::max(tete_, y.b.t);
    for (int k = 0; k < 16 && !y.finie; ++k) {
        double h = rencontre(y, depuis, 1e9);
        for (size_t i = 0; i + 1 < y.air.size() && (h < 0 || y.air[i].t < h); ++i) {
            Balle b = y.air[i + 1];
            if (h >= 0 && b.t > h) b = entre(y.air[i], b, (h - y.air[i].t) / (b.t - y.air[i].t));
            tracer(t, y.air[i].p, y.air[i].t, b);
            t.fin = b.t;
        }
        if (h < 0) break;
        if (!k) x.prevu = h;
        // why: chaque balle d'une bataille traversait deux fois tout ce qu'elle touche, une fois prévue, une fois vraie : un corps et ses habits à replier, cent millisecondes au premier mort. Sa suite s'y calcule quand elle arrive.
        if (menage_.large) { t.fin = std::max(t.fin, h); break; }
        size_t i = size_t(std::clamp((h - y.b.t) / PAS, 0., double(y.air.size() - 2)));
        y.b = entre(y.air[i], y.air[i + 1], std::clamp((h - y.air[i].t) / std::max(y.air[i + 1].t - y.air[i].t, 1e-12), 0., 1.));
        traverser(y, t, trous, impacts);
        t.fin = y.b.t; depuis = y.b.t;
        lancerEnLAir(y);
    }
}

const Matiere& Simulation::matiereFixe(int k) const { return k < 0 || !decor_ ? matiereSol() : decor_->matieres[k]; }
const Debris& Simulation::debris() const { return *debris_; }

const Tir& Simulation::tirer(V3 origine, V3 direction, const Projectile& pr, int arme) {
    auto debut = std::chrono::steady_clock::now();
    commencer();
    EnVol x;
    x.pr = pr;
    x.b = chargee(pr, origine, direction, tete_);
    x.reel.balle = pr; x.reel.depart = x.reel.fin = x.reel.dernier = tete_; x.reel.vitesseEntree = x.reel.vitesseSortie = pr.vitesse; x.reel.masseRestante = pr.masse;
    if (arme >= 0) reculer(arme, origine, direction, pr.masse * pr.vitesse + pr.elanGaz);
    lancerEnLAir(x);
    vols_.push_back(std::move(x));
    tirs_.push_back({});
    prevoir(vols_.back(), tirs_.back());
    tirs_.back().calculMs = chrono(debut);
    if (!tirs_.back().trajet.empty()) bruitDeTir(tirs_.back(), pr);
    return tirs_.back();
}

// La balle `i` touche vraiment quelque chose, maintenant.
void Simulation::arriver(size_t i, double h) {
    auto debut = std::chrono::steady_clock::now();
    EnVol& x = vols_[i];
    for (size_t k = 0; k + 1 < x.air.size() && x.air[k].t < h; ++k) {
        Balle b = x.air[k + 1];
        const bool la = b.t >= h;  // why: ramenée à l'heure du choc, elle peut tomber un arrondi avant ; relue ensuite, elle n'arrivait jamais et le même choc revenait sans fin
        if (b.t > h) b = entre(x.air[k], b, (h - x.air[k].t) / (b.t - x.air[k].t));
        tracer(x.reel, x.air[k].p, x.air[k].t, b);
        if (la || k + 2 == x.air.size()) { x.b = b; break; }
    }
    size_t premiere = x.reel.traversees.size();
    std::optional<Fige> fige(*this);  // rien ne bouge avant `frapper` : la traversée, sa suite et le sang lisent le même monde
    size_t choc = impacts_.size(); const size_t noye = x.reel.noyes.size(), trou = trous_.size(), touche = choc;
    traverser(x, x.reel, trous_, impacts_);
    for (; choc < impacts_.size(); ++choc) { auto& k = impacts_[choc]; if (k.grain >= 0 && exemplaires_[grains_[k.grain].exemplaire].actif->matieres[grains_[k.grain].matiere].feuille > 0) { effeuiller(k.grain, k.genre == Impact::Sortie ? 4 : 2, {k.d[0] * 4, k.d[1] * 4, k.d[2] * 4}); continue; }
        debris_->naitre(k, k.grain < 0 ? matiereFixe(k.decor) : exemplaires_[grains_[k.grain].exemplaire].actif->matieres[grains_[k.grain].matiere], milieu_); }
    lancerEnLAir(x);
    x.reel.fin = x.b.t;
    prevoir(x, tirs_[i]);
    // why: la suite prévue ne doit pas pousser deux fois ; seul ce qui vient d'être traversé frappe
    size_t n = x.reel.traversees.size();
    if (n > premiere) {
        saigner(x.reel, premiere); fige.reset();
        Tir coup; coup.impact = h; coup.traversees.assign(x.reel.traversees.begin() + premiere, x.reel.traversees.end());
        frapper(coup);
        tirs_[i].liensRompus += coup.liensRompus; tirs_[i].groupes = coup.groupes;
    }
    fige.reset();
    // La toile d'un sac percée : le sable en sort.
    trouerSacs(x.reel, premiere);
    // Ce que le feu en sait : la paroi percée, l'étincelle, et le liquide chassé contre les parois.
    for (size_t k = trou; k < trous_.size(); ++k) { auto& q = trous_[k]; feu_->percer(q.exemplaire, {(q.a[0] + q.b[0]) / 2, (q.a[1] + q.b[1]) / 2, (q.a[2] + q.b[2]) / 2}, q.rayon); }
    for (size_t k = touche; k < impacts_.size(); ++k) if (auto& q = impacts_[k]; q.genre != Impact::Sortie) { Projectile p = x.pr; p.vitesse = q.vitesse; feu_->impact(q.p, q.d, q.grain < 0 ? matiereFixe(q.decor) : exemplaires_[grains_[q.grain].exemplaire].actif->matieres[grains_[q.grain].matiere], p); }
    for (size_t k = noye; k < x.reel.noyes.size(); ++k) feu_->coupBelier(x.reel.noyes[k].exemplaire, x.reel.noyes[k].p, x.reel.noyes[k].energie);
    tirs_[i].calculMs += chrono(debut);
    if (x.eclate) { x.eclate = false; exploser(f(x.b.p), x.pr.charge); }
}
}  // namespace sm
