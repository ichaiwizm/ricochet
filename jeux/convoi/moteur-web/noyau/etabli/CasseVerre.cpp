// Le verre ordinaire : il tinte, ou il part en lames courbes. Les fissures courent dans la paroi déroulée, depuis le point touché.
#include "CasseLois.hpp"
#include "CasseFils.hpp"
#include <algorithm>

namespace etabli::casse {
namespace {
constexpr double GAMMA = 8, SEUIL = 1.9, EN_FISSURES = .016, YOUNG = 72e9 / (1 - .22 * .22), CELERITE = 5400;
constexpr double GRAIN = 4e-9;  // moins de 4 mm3 : poussière de verre
constexpr const char* BORD = "bocal/verre_bord";
/// La tranche d'une fissure : elle bombe, elle penche, et de fines ondes la traversent.
struct Tranche {
    uint32_t g; double e, k, courbe, penche;
    double creux(double a, double x) const {  // a le long, x dans l'épaisseur, centré
        x = std::clamp(x, -.6 * e, .6 * e); double t = x / e, b = bruit(a / .03, .5, g + 1), onde = std::sin(a / .0021 + 5 * t * t + 6 * b) * bruit(a / .012, 7.5, g + 2);
        return k * (e * (.16 * (1 - 4 * t * t) * (b > 0 ? 1 : -1) * std::min(1., std::fabs(b) * 4) + penche * t * bruit(a / .045, 2.5, g + 3)) + .000035 * onde + .00012 * bruit(a / .004, x / .0012, g + 4) * lisse(.1, .5, bruit(a / .018, 9.5, g + 5)));
    }
    double file(double a) const { return k * (.0032 * bruit(a / .034, .5, g + 6) + .0009 * bruit(a / .011, .5, g + 7)) + courbe * a * a; }
};
Tranche tranche(Tirage& t, double e, double k) { return {t.s, e, k, t.entre(-1, 1) * 4, t.entre(.25, .75)}; }
bool plusGros(const Solide& a, const Solide& b) { return casse::volume(a) > casse::volume(b); }
}  // namespace

Verre::Verre(Solide sol, uint32_t gr, bool entier) : fige(std::make_shared<Fige>(std::move(sol))), graine(gr), coups(entier ? 1 : 0), tube(entier) {
    const Solide& s = fige->s; const Masse& m = fige->m; volume = m.volume; double sl = 0, sa = 0, lo = 1e9, hi = -1e9;
    for (auto& t : s.t) { if (s.matieres[t.m] == BORD) continue; double a = norme(croix(s.p[t.p[1]] - s.p[t.p[0]], s.p[t.p[2]] - s.p[t.p[0]])); sl += a * s.a[t.a[0]].libre; sa += a; }
    if (sa > 0) epais = std::clamp(sl / sa, .001, .008);
    double R = 0; for (auto& p : s.p) { R = std::max(R, std::hypot(p.x, p.z)); lo = std::min(lo, p.y); hi = std::max(hi, p.y); }
    if (R > 0) rayon = std::max(.01, R - epais / 2);
    haut = hi; if (!tube) return;
    fond = lo + .006; epaule = lo + .8 * (hi - lo);
    double f = 0; for (size_t i = 0; i < s.t.size(); ++i) { auto& a = s.a[s.t[i].a[0]]; D3 p = s.p[s.t[i].p[0]]; if (a.n.y > .8f && std::hypot(p.x, p.z) < .4 * R && p.y < lo + .3 * (hi - lo)) f = std::max(f, p.y); }
    if (f > 0) fond = f;
    for (double y = lo + .5 * (hi - lo); y < hi; y += .001) { double r = 0; for (auto& p : s.p) if (std::fabs(p.y - y) < .0015) r = std::max(r, std::hypot(p.x, p.z)); if (r < .955 * R) { epaule = y; break; } }
}
double Verre::seuil(const Frappe& f) const {
    Tirage t{graine * 13 + 5}; t.un(); double base = SEUIL * t.entre(.8, 1.25);  // d'un bocal à l'autre, ses rayures décident
    if (tube) { double y = f.p.y; base *= 1 + 1.6 * lisse(fond + .012, fond, y) + 1.1 * lisse(epaule - .002, epaule + .01, y); }
    else { const double plus = fige->etendue; base *= .081 * std::pow(epais / .003, 1.5) * std::clamp(.022 / plus, .6, 3.); }  // une lame longue plie et casse pour moins qu'une miette
    return base * (1 - .45 * std::min(1., fatigue)) * (f.galbe < .01 ? .75 : 1);
}
Suite Verre::juger(const Frappe& f) const {
    Suite r; double S = seuil(f); r.cede = f.energie > S && volume > 400e-9; r.passe = r.cede; r.absorbe = r.cede ? S + .15 * (f.energie - S) : .35 * f.energie; return r;
}
Suite Verre::frapper(const Frappe& f, int places) {
    Suite r = juger(f); double S = seuil(f);
    if (!r.cede || places <= 0) { r.cede = false; double x = std::min(1., f.energie / S); fatigue = std::min(1., fatigue + .3 * x * x); return r; }  // le verre est fatigué, mais intact : une découpe déjà prête vaut toujours
    ++coups; r.cede = false; double longueur = EN_FISSURES * f.energie / (GAMMA * epais);
    if (tube && f.energie < 1.35 * S) percer(f, std::min(longueur, .75), places, r); else eclater(f, std::max(longueur, .02), places, r);
    if (!r.cede) return r;
    std::sort(r.morceaux.begin(), r.morceaux.end(), plusGros); double reste = 0; std::vector<Solide> l;
    for (auto& e : r.morceaux) { double v = casse::volume(e); if (v < GRAIN || int(l.size()) >= places) continue; reste += v; l.push_back(std::move(e)); }
    r.morceaux = std::move(l); r.poudre = std::max(0., volume - reste); r.elan = .06 * (f.energie - r.absorbe);
    for (auto& e : r.morceaux) for (auto& y : e.t) if (e.matieres[y.m] == BORD) r.aire += .5 * norme(croix(e.p[y.p[1]] - e.p[y.p[0]], e.p[y.p[2]] - e.p[y.p[0]]));
    return r;
}

// Le cône de Hertz : le bouchon arraché s'évase vers l'intérieur. Il se rend en échardes.
static bool bouchon(Solide& s, const Frappe& f, double R, double e, uint32_t g, std::vector<Solide>& eclats) {
    std::vector<Solide> bas, haut;
    auto nappe = [&](double k) {
        Nappe c; c.matiere = BORD; c.uv = Nappe::Chant; c.cote = .02; c.n = f.n; repere(c.n, c.u, c.v); c.o = f.p; c.pas = .0006; const double pente = 1.1, fond = -3 * e;
        c.h = [=](double a, double b) { double l = std::hypot(a, b), t = std::atan2(b, a), q = R * (1 + k * .45 * bruit(1.6 * std::cos(t) + 5, 1.6 * std::sin(t), g) + k * .20 * (.35 - std::fabs(bruit(2.3 * std::cos(t) + l / .009, 2.3 * std::sin(t) + 3, g + 1)))); double w = (l - q) / pente;  // un contour fait de traits et de pointes, qui change avec la profondeur
            const double z = std::clamp(-w / e, 0., 1.); w += k * (.16 * e * std::sin(M_PI * z) + .00005 * std::sin(l / .00022 + 3 * bruit(t, 2.5, g + 2)) * lisse(0, .25, z)); return  /* en coquille, avec ses rides autour du point touché */ std::clamp(w, fond, .002 + R * .6); };
        c.hmin = fond; c.hmax = .002 + R * .6; return c;
    };
    if (!couperSur(s, nappe, bas, haut) || bas.empty()) return false;
    std::sort(bas.begin(), bas.end(), plusGros); Tirage t{g + 3};
    for (size_t i = 1; i < bas.size(); ++i) eclats.push_back(std::move(bas[i]));
    s = std::move(bas[0]); int n = 1 + int(R / .0022);
    for (auto& b : haut) eclats.push_back(std::move(b));
    for (int i = 0; i < n; ++i) {
        std::sort(eclats.begin(), eclats.end(), plusGros); if (eclats.empty()) break;
        Masse m = peser(eclats[0]); D3 u, v; repere(f.n, u, v); double a = t.entre(0, M_PI); D3 no = unite(u * std::cos(a) + v * std::sin(a) + f.n * t.entre(-.3, .3)); std::vector<Solide> p, q; Tranche tr = tranche(t, e, 1); D3 o = m.centre + no * t.entre(-.0008, .0008);
        if (!couperSur(eclats[0], [&](double k) { Nappe c; c.matiere = BORD; c.uv = Nappe::Chant; c.cote = .02; c.n = no; c.v = unite(f.n - no * point(f.n, no)); c.u = croix(c.v, no); c.o = o; c.pas = .0005; Tranche w = tr; w.k = k; c.h = [w](double x, double y) { return .3 * w.file(x) + w.creux(x, y); }; c.hmin = -.004; c.hmax = .004; return c; }, p, q)) continue;
        eclats.erase(eclats.begin()); for (auto* l : {&p, &q}) for (auto& y : *l) eclats.push_back(std::move(y));
    }
    return true;
}
// Une fissure droite dans la paroi déroulée, passant par (theta, y), dans la direction `angle`.
static Nappe trait(double theta, double y, double angle, double rayon, const Tranche& t, double milieu = 0) {  // milieu : où dérouler la paroi, pour que sa couture tombe hors du morceau
    Nappe c; c.matiere = BORD; c.uv = Nappe::Chant; c.cote = .02; c.axe = true; c.rayon0 = rayon; c.theta0 = theta + milieu; c.u = {std::cos(angle), std::sin(angle), 0}; c.v = {0, 0, 1}; c.n = croix(c.u, c.v); c.o = {-milieu * rayon, y, rayon}; c.pas = .00075;
    c.h = [t](double a, double b) { return t.file(a) + t.creux(a, b); }; c.courbe = t.courbe; c.hmin = -.0105; c.hmax = .0105; return c;
}

void Verre::percer(const Frappe& f, double longueur, int places, Suite& r) {
    Tirage t{graine * 17 + coups * 911}; Solide c = fige->s; std::vector<Solide> eclats;
    double R = std::clamp(.0035 + .010 * longueur, .004, .012); if (!bouchon(c, f, R, epais, t.s, eclats)) { eclater(f, .6, places, r); return; }
    // Des fissures partent du trou et s'arrêtent dans la paroi : le prochain coup les achèvera.
    const int n = 3 + int(4 * t.un()); double tourne = t.entre(0, 6.28); D3 h = unite(f.n), x, y; repere(h, x, y); const double e = epais, ri = rayon;
    for (int i = 0; i < n; ++i) {
        double a = tourne + (i + t.entre(-.3, .3)) * 2 * M_PI / n, L = R + t.entre(.35, 1) * longueur * .5 / n + .006; Tranche tr = tranche(t, epais, 1); tr.courbe *= .5; const double z0 = tr.file(0);
        Nappe q; q.matiere = BORD; q.uv = Nappe::Chant; q.cote = .02; q.u = x * std::cos(a) + y * std::sin(a); q.v = h; q.n = croix(q.u, q.v); q.o = f.p; q.pas = .0008;
        q.h = [=](double a, double b) { return tr.file(a) - z0 + .5 * tr.creux(a, b); }; q.hmin = -.02; q.hmax = .02;
        fentes.push_back({q, L}); (void)e; (void)ri;
    }
    r.cede = true; fige = std::make_shared<Fige>(c); r.morceaux.push_back(std::move(c)); for (auto& e : eclats) r.morceaux.push_back(std::move(e));
}

void Verre::eclater(const Frappe& f, double longueur, int places, Suite& r) {
    Tirage t{graine * 17 + coups * 911}; std::vector<Solide> eclats; double L = longueur; const Solide& s = fige->s;
    auto coupe = [&](const Solide& x, const std::function<Nappe(double)>& n, std::vector<Solide>& a, std::vector<Solide>& b) { return couperSur(x, n, a, b); };
    struct Part { Solide s; double poids; Masse m; Part(Solide x, double p) : s(std::move(x)), poids(p), m(peser(s)) {} }; std::vector<Part> parts;
    if (tube) {
        places = std::min(places, 14 + int(1.6 * f.energie));  // un coup mesuré ouvre le bocal en une vingtaine de lames, un coup plein le disperse
        Solide reste = s; const double R = std::clamp(.003 + .0022 * std::sqrt(f.energie), .004, .012);
        bouchon(reste, f, R, epais, t.s, eclats);
        const double th = std::atan2(f.p.x, f.p.z), bas = fond + .013, ep = epaule - .001, y0 = std::clamp(f.p.y, bas + .006, std::max(bas + .007, ep - .006));
        // Deux fissures font le tour : au-dessus du talon et sous l'épaule. Le fond et le col, plus épais, partent entiers.
        auto tour = [&](double y, double amp, uint32_t g, Tranche tr) { return [=, this](double k) {
            Nappe c; c.matiere = BORD; c.uv = Nappe::Anneau; c.cote = .02; c.n = {0, 1, 0}; c.u = {0, 0, 1}; c.v = {1, 0, 0}; c.o = {0, y, 0}; c.pas = .0008; Tranche w = tr; w.k = k; const double ri = rayon;
            c.h = [=](double a, double b) { double l = std::hypot(a, b), x = a / std::max(l, 1e-6), z = b / std::max(l, 1e-6); return k * amp * (1.1 * bruit(1.3 * x + 4, 1.3 * z, g) + .5 * bruit(3.1 * x, 3.1 * z + 8, g + 1)) + w.creux(.04 * std::atan2(z, x) * (z < 0 ? -1 : 1), l - ri); };
            c.hmin = -2 * amp - .003; c.hmax = 2 * amp + .003; return c; }; };
        std::vector<Solide> a, b, c, d; Solide corps; 
        if (coupe(reste, tour(bas, .0085, t.s, tranche(t, epais, 1)), a, b)) {
            std::sort(b.begin(), b.end(), plusGros); for (auto& e : a) parts.emplace_back(std::move(e), .22); for (size_t i = 1; i < b.size(); ++i) parts.emplace_back(std::move(b[i]), 1); reste = std::move(b[0]); L -= .25;
            t.un(); if (coupe(reste, tour(ep, .006, t.s, tranche(t, epais, 1)), c, d)) {
                std::sort(c.begin(), c.end(), plusGros); for (auto& e : d) parts.emplace_back(std::move(e), .35); for (size_t i = 1; i < c.size(); ++i) parts.emplace_back(std::move(c[i]), 1); corps = std::move(c[0]); L -= .25;
            } else corps = std::move(reste);
        } else corps = std::move(reste);
        // Le tube s'ouvre par le point touché, et derrière. Puis l'étoile, dans chaque moitié.
        Tranche t1 = tranche(t, epais, 1); t.un(); Tranche t2 = tranche(t, epais, 1); D3 av{std::sin(th), 0, std::cos(th)}; std::vector<Solide> g, dr; const double ri = rayon;
        auto meridien = [&](double k) {
            Nappe m; m.matiere = BORD; m.uv = Nappe::Chant; m.cote = .02; m.u = {0, 1, 0}; m.v = av; m.n = croix(m.u, m.v); m.o = {0, y0, 0}; m.pas = .00075; Tranche p = t1, q = t2; p.k = q.k = k; p.courbe = q.courbe = 0;
            m.h = [=](double a, double b) { double x = p.file(a) - p.file(0) + p.creux(a, b - ri), y = 1.8 * q.file(a) + q.creux(a, -b - ri) + .004; double l = lisse(-.4 * ri, .4 * ri, b); return y + (x - y) * l; }; m.hmin = -.02; m.hmax = .024; return m; };
        const int nr = std::clamp(int(1.7 * std::sqrt(std::pow(YOUNG * epais / GAMMA, 2. / 3) * std::max(1., f.vitesse) / CELERITE) * .55 + t.entre(-.5, 1)), 3, 11);
        if (coupe(corps, meridien, g, dr)) {
            L -= .2; double Ls[2] = {L, L}; int faits[2] = {0, 0}; std::vector<Part> cotes[2]; const bool large = L - .06 * nr > 0;  // assez d'énergie pour toutes les branches : les deux moitiés se fendent en même temps, avec les mêmes tirages que l'une après l'autre
            auto moitie = [&](int cote, Tirage& t, double& L) { auto& parts = cotes[cote];
                auto& liste = cote ? dr : g; std::sort(liste.begin(), liste.end(), plusGros); if (liste.empty()) return;
                for (size_t i = 1; i < liste.size(); ++i) parts.emplace_back(std::move(liste[i]), 1);
                Solide x = std::move(liste[0]); Masse m = peser(x); double c0 = std::cos(th), s0 = std::sin(th); bool droite = m.centre.x * c0 - m.centre.z * s0 > 0;
                int n = nr / 2 + (cote && nr % 2); std::vector<double> an; for (int i = 0; i < n; ++i) an.push_back(-M_PI / 2 + M_PI * (i + 1 + t.entre(-.28, .28)) / (n + 1));
                for (double q : an) {  // du bas vers le haut : chaque branche détache ce qui est sous elle
                    if (L < 0) break;
                    double angle = droite ? q : M_PI - q; Tranche tr = tranche(t, epais, 1); std::vector<Solide> so, su;
                    if (!coupe(x, [&](double k) { Tranche w = tr; w.k = k; Nappe c = trait(th, y0, angle, rayon, w, droite ? M_PI / 2 : -M_PI / 2); auto h = c.h; double h0 = w.file(0); c.h = [h, h0](double a, double b) { return h(a, b) - h0; }; return c; }, so, su)) continue;
                    // n = u × (rayon) : sous la nappe est à gauche ou à droite selon le côté ; on trie par la hauteur.
                    std::vector<Solide> tous; for (auto* w : {&so, &su}) for (auto& e : *w) tous.push_back(std::move(e));
                    Nappe c = trait(th, y0, angle, rayon, tr, droite ? M_PI / 2 : -M_PI / 2); size_t suite = 0; double mieux = -1e9;
                    for (size_t i = 0; i < tous.size(); ++i) { Masse mm = peser(tous[i]); D3 z = c.carte(mm.centre); double a2 = std::atan2(z.y - y0, std::fabs(z.x - c.o.x)); double note = (a2 > q ? 1 : 0) * mm.volume + 1e-12 * a2; if (note > mieux) { mieux = note; suite = i; } }
                    x = std::move(tous[suite]); for (size_t i = 0; i < tous.size(); ++i) if (i != suite) parts.emplace_back(std::move(tous[i]), 1);
                    L -= .06; ++faits[cote];
                }
                parts.emplace_back(std::move(x), 1);
            };
            if (large && !g.empty()) { Tirage avance = t; for (int i = 0, n = 3 * (nr / 2); i < n; ++i) avance.un(); Tirage ts[2] = {t, avance}; Atelier::commun().faire(2, [&](size_t c) { moitie(int(c), ts[c], Ls[c]); }); t = ts[1]; for (int i = faits[0] + faits[1]; i > 0; --i) L -= .06; }
            else for (int k = 0; k < 2; ++k) moitie(k, t, L);
            for (auto& l : cotes) for (auto& e : l) parts.push_back(std::move(e));
        } else parts.emplace_back(std::move(corps), 1);
        L = std::max(L, .1);
    } else {
        places = std::min(places, 5 + int(volume / 4e-7));  // un petit tesson ne se change pas en quarante miettes
        Solide reste = s; if (f.energie > .5) bouchon(reste, f, .0035, epais, t.s, eclats);
        parts.emplace_back(std::move(reste), 1);
    }
    // Ce qui reste d'énergie refend les plus grandes lames, d'abord près du coup.
    // Chaque tour prend quatre nombres au tirage, quoi qu'il arrive : on sait d'avance ceux des tours suivants. Les lames qui viendront sans doute ensuite se refendent donc en même temps, et le tour qui s'est trompé de lame recommence seul.
    struct Refente { uint64_t nom = 0; int tour = -1; bool oui = false; double longue = .05; std::vector<Solide> a, b; };
    auto refendre = [&](const Part& z, Tirage t, Refente& r) {
        const Solide& x = z.s; const Masse& m = z.m; bool plat = m.centre.y < fond + .012 && tube && std::hypot(m.centre.x, m.centre.z) < .6 * rayon; Tranche tr = tranche(t, epais, 1);
        if (plat || std::hypot(m.centre.x, m.centre.z) < .45 * rayon) {  // fond ou col entier : un plan qui passe près de l'axe
            double g = t.entre(0, M_PI); D3 n{std::cos(g), 0, std::sin(g)}; D3 o = m.centre + n * (rayon * t.entre(-.3, .3)); r.longue = 2 * rayon; const double y1 = m.centre.y;
            r.oui = coupe(x, [&](double k) { Nappe c; c.matiere = BORD; c.uv = Nappe::Chant; c.cote = .02; c.n = n; c.v = {0, 1, 0}; c.u = croix(c.v, n); c.o = {o.x, y1, o.z}; c.pas = .0008; Tranche w = tr; w.k = k; w.courbe *= .5; c.h = [w](double a, double b) { return w.file(a) + w.creux(a, std::clamp(b, -.5 * w.e, .5 * w.e)); }; c.courbe = w.courbe; c.hmin = -.0105; c.hmax = .0105; return c; }, r.a, r.b); return;
        }
        double th = std::atan2(m.centre.x, m.centre.z), xx = 0, yy = 0, xy = 0; Nappe r0; r0.axe = true; r0.rayon0 = rayon; r0.theta0 = th; std::vector<D3> q; D3 mo; for (size_t i = 0; i < x.p.size(); i += 3) { q.push_back(r0.carte(x.p[i])); mo = mo + q.back(); } mo = mo * (1. / double(q.size()));
        for (auto& p : q) { xx += (p.x - mo.x) * (p.x - mo.x); yy += (p.y - mo.y) * (p.y - mo.y); xy += (p.x - mo.x) * (p.y - mo.y); }
        double grand = .5 * std::atan2(2 * xy, xx - yy), angle = grand + M_PI / 2 + t.entre(-.75, .75); r.longue = std::sqrt(12 * std::min(xx, yy) / double(q.size())) + .01;
        double ou = t.entre(-.18, .18) * std::sqrt(12 * std::max(xx, yy) / double(q.size())); const double X = mo.x + ou * std::cos(grand), Y = mo.y + ou * std::sin(grand);
        r.oui = coupe(x, [&](double k) { Tranche w = tr; w.k = k; return trait(th + X / rayon, Y, angle, rayon, w); }, r.a, r.b);
    };
    auto note = [&](const Part& p) { return p.m.volume / epais * p.poids / (.6 + norme(p.m.centre - f.p) / .06); };
    int refus = 0, tour = 0; uint64_t noms = 0; std::vector<uint64_t> nom; for (size_t i = 0; i < parts.size(); ++i) nom.push_back(++noms); std::vector<Refente> faites;
    while (L > 0 && int(parts.size() + eclats.size()) < places && refus < 6) {
        size_t q = 0; double mieux = -1; for (size_t i = 0; i < parts.size(); ++i) if (const double a = note(parts[i]); a > mieux) { mieux = a; q = i; }
        auto deja = std::find_if(faites.begin(), faites.end(), [&](auto& x) { return x.tour == tour && x.nom == nom[q]; });
        if (deja == faites.end()) {
            std::vector<size_t> l; for (size_t i = 0; i < parts.size(); ++i) l.push_back(i); std::stable_sort(l.begin(), l.end(), [&](size_t a, size_t b) { return note(parts[a]) > note(parts[b]); });
            const size_t n = std::min({l.size(), size_t(5), size_t(places) - parts.size() - eclats.size()}); faites.clear(); faites.resize(n); std::vector<Tirage> ts; for (size_t i = 0; i < n; ++i) { Tirage z = t; for (size_t k = 0; k < 4 * i; ++k) z.un(); ts.push_back(z); faites[i].nom = nom[l[i]]; faites[i].tour = tour + int(i); }
            Atelier::commun().faire(n, [&](size_t i) { refendre(parts[l[i]], ts[i], faites[i]); }); deja = faites.begin();
        }
        for (int k = 0; k < 4; ++k) t.un(); ++tour; if (!deja->oui) { parts[q].poids *= .3; ++refus; continue; }
        const double sur = parts[q].poids; parts.erase(parts.begin() + long(q)); nom.erase(nom.begin() + long(q)); for (auto* l : {&deja->a, &deja->b}) for (auto& e : *l) { parts.emplace_back(std::move(e), sur); nom.push_back(++noms); } L -= deja->longue;
    }
    for (auto& p : parts) r.morceaux.push_back(std::move(p.s));
    for (auto& e : eclats) r.morceaux.push_back(std::move(e));
    r.cede = r.morceaux.size() > 1;
}
Forme Verre::image(uint32_t id, uint32_t version) const {
    Solide c = fige->s;
    for (auto& e : fentes) { double L = e.second; const double e2 = epais, R = rayon;
        fissurer(c, e.first, [=](double a, double b) { double fl = a >= R ? R : R - std::sqrt(R * R - a * a); return a < 0 || a > L || b < -fl - 3 * e2 ? 0 : .00005 * std::sqrt(1 - a / L); }); }
    return forme(c, id, version);
}
}  // namespace etabli::casse
