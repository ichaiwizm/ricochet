#include "Clou.hpp"
#include <algorithm>

namespace etabli::bois {
namespace {
constexpr double ACIER = 210e9, FROTTE = .18, POINTE = 50e6, PI = 3.14159265358979;  // Pa ; acier légèrement gras sur acier ; pression sous la pointe : supposée
Q quat(W r) { double a = norme(r); if (a < 1e-12) return {float(r.x / 2), float(r.y / 2), float(r.z / 2), 1}; W k = r * (std::sin(a / 2) / a); return {float(k.x), float(k.y), float(k.z), float(std::cos(a / 2))}; }
Q droite(Q q) { double l = std::sqrt(double(q.x) * q.x + double(q.y) * q.y + double(q.z) * q.z + double(q.w) * q.w); return {float(q.x / l), float(q.y / l), float(q.z / l), float(q.w / l)}; }
double inertie(double d) { return PI * d * d * d * d / 64; }
}  // namespace

void Clou::ligne(std::array<Noeud, N + 1>& n) const {
    double h = pas(), sE = std::min(sortie(), f.longueur); int k = std::min(N - 1, int(std::max(0., sE) / h));  // l'entrée tombe dans le segment k ; sE < 0 : la tête est noyée sous la face
    W p = entree; Q q = axe; double s = sE;
    for (int i = k; i >= 0; --i) { double l = s - i * h; q = droite(mul(q, quat(pli[i] * (i == k ? .5 : 1)))); p = p + tourner(q, {0, 1, 0}) * l; n[i] = {p, q}; s = i * h; }
    p = entree; q = axe; s = sE;
    for (int i = k + 1; i <= N; ++i) { double l = i * h - s; q = droite(mul(q, quat(pli[i - 1] * (i == k + 1 ? -.5 : -1)))); p = p - tourner(q, {0, 1, 0}) * l; n[i] = {p, q}; s = i * h; }
}
Pose Clou::tete() const { std::array<Noeud, N + 1> n; ligne(n); return {n[0].p, n[0].q}; }
double Clou::courbure() const { double c = 0; for (auto& p : pli) c += norme(p); return c; }
double Clou::cede() const { double d = f.diametre * 1e3; return .3 * f.rupture * 1e-6 * std::pow(d, 2.6) * 1e-3; }  // EN 1995-1-1, 8.14
double Clou::tient() const { double d = f.diametre * 1e3, b = .082 * 500 * std::pow(d, -.3) * d, L = dedans * 1e3; return b * L * L / 4 * 1e-3; }  // portance locale EN 1995-1-1, 8.15 ; tige rigide
double Clou::enfoncer(const Essence& b, double q) const {
    double t = std::min(1., dedans / f.pointe), d = f.diametre; return VIVACITE * PI / 4 * d * d * POINTE * (b.travers / 17.8e6) * q * (.06 + .94 * t * t) * (.4 + .6 * usure) + retenue(b);
}
double Clou::retenue(const Essence& b) const {  // Wood Handbook 7-1 : 54,12 G^5/2 D L, en N et mm
    double L = std::max(0., dedans - f.pointe * .5); return 54.12e6 * std::pow(double(b.densite), 2.5) * f.diametre * L * usure;
}
double Clou::frequence() const { double h = std::max(.004, sortie()), d = f.diametre; return std::min(16000., .5596 / (h * h) * (d / 4) * 5170); }
double longueurDeFlexion(const Clou& c) { return std::max(.004, c.sortie()) / (3 * ACIER * inertie(c.f.diametre)); }

void Clou::avancer(double dl) {
    double avant = sortie(); dedans = borne(dedans + dl, 0, f.longueur + .02);
    if (dl > 0) { int a = int(std::max(0., sortie()) / pas()), b = std::min(N - 1, int(std::max(0., avant) / pas())); bool change = false;
        for (int k = a; k < b; ++k) if (norme(pli[k]) > 1e-5) { pli[k] = pli[k] * .35; change = true; }  // le bois redresse ce qui entre
        if (change) ++version; }
}
void Clou::plier(W r, double s, double large) {
    std::array<Noeud, N + 1> n; ligne(n); double h = pas(), somme = 0; double p[N];
    for (int k = 0; k < N; ++k) { double x = std::fabs((k + .5) * h - s) / large; somme += p[k] = std::max(0., 1 - x); }
    if (somme <= 0) { int k = int(borne(s / h, 0, N - 1)); p[k] = somme = 1; }
    double sE = std::max(0., sortie()); int kE = std::min(N - 1, int(sE / h)); W dessous;
    for (int k = 0; k < N; ++k) if (p[k] > 0) { W a = r * (p[k] / somme); pli[k] = pli[k] + tourner(conj(n[k].q), a); if (k > kE) dessous = dessous + a; else if (k == kE) dessous = dessous + a * .5; }
    if (norme(dessous) > 0) axe = droite(mul(quat(dessous), axe));  // la partie profonde ne bouge pas : c'est la section d'entrée qui tourne
    ++version;
}
void Clou::courber(W r) {
    if (tient() < cede()) { W c = entree - tourner(axe, {0, 1, 0}) * (.6 * dedans); axe = droite(mul(quat(r), axe)); entree = c + tourner(entree - c, r); return; }
    plier(r, sortie() - f.diametre * .3, f.diametre * 2);
}

namespace {
struct Touche { bool est = false; W p, n; double d = 1e9; };
/// Le premier point de la tête que l'outil rencontre, le long de l'axe du clou.
Touche contactTete(const Clou& c, const Outil& o, const Pose& pose) {
    Pose t = c.tete(); W a = tourner(t.q, {0, 1, 0}); double R = c.f.tete / 2; Pose inv{{}, conj(pose.q)}; auto dansOutil = [&](W p) { return tourner(inv.q, p - W(pose.p)); };
    W haut = W(t.p) + a * c.f.epaisseur, u = tourner(t.q, {1, 0, 0}), v = tourner(t.q, {0, 0, 1}), dir = tourner(inv.q, a), centre = dansOutil(haut); Touche m;
    W pts[41]; int n = 0; pts[n++] = {}; for (int r = 1; r <= 4; ++r) for (int k = 0; k < 10; ++k) { double g = (k + r * .5) * PI / 5; pts[n++] = u * (R * r / 4 * std::cos(g)) + v * (R * r / 4 * std::sin(g)); }
    for (int i = 0; i < n; ++i) pts[i] = tourner(inv.q, pts[i]) + centre;
    for (auto& g : o.g) { W q = W(g.centre) - centre; double l = dot(q, dir); if (norme(q - dir * l) > g.rayon + R || l < -.004 - g.rayon || l > .03 + g.rayon) continue;
        for (uint32_t k = g.debut; k < g.fin; ++k) { W A = o.t[k].a, e1 = W(o.t[k].b) - A, e2 = W(o.t[k].c) - A, N_ = cross(e1, e2); double det = -dot(dir, N_); if (det <= 0) continue;  // face tournée vers la tête
            for (int i = 0; i < n; ++i) { W s = pts[i] - A, q2 = cross(s, dir); double u_ = dot(e2, q2) / det, v_ = -dot(e1, q2) / det; if (u_ < 0 || v_ < 0 || u_ + v_ > 1) continue;
                double d = dot(s, N_) / det; if (d < -.004) continue; d += 1e-7 * i; if (d < m.d) { m = {true, haut + tourner(pose.q, pts[i] - centre), -unite(tourner(pose.q, N_)), d}; } } } }
    return m;
}
void eclat(Face& f, W c, double d, double creux) {  // une fibre part avec la tête enfoncée trop loin
    Relief& r = *f.r; uint32_t G = melange(f.graine, uint32_t(dot(c - W(r.origine), r.u) / r.pas), uint32_t(dot(c - W(r.origine), r.v) / r.pas)); int i0, j0; if (!f.ici(c, i0, j0) || std::fabs(f.fil[0]) < .7) return;
    for (int s : {-1, 1}) { if (hasard(G, s + 5) > borne((creux - 5e-4) / 1.2e-3, 0, .85)) continue; int L = 14 + int(34 * hasard(G, s + 9)), l = 2 + int(5 * hasard(G, s + 13)), y = int((hasard(G, s + 17) - .5) * d / r.pas * .8), x = int(d * .5 / r.pas); double P = creux * (.35 + .5 * hasard(G, s + 21));
        for (int a = 0; a < L; ++a) for (int b = -l; b <= l; ++b) { int i = i0 + s * (x + a), j = j0 + y + b; if (i < 0 || j < 0 || i >= r.largeur || j >= r.hauteur) continue; double fin = L * (.55 + .45 * hasard(G, uint32_t(b + 90))); if (a > fin) continue;
            double p = P * (1 - a / fin) * (.75 + .5 * hasard(G, uint32_t(b + 40))) * (std::abs(b) == l ? .5 : 1); float& z = r.creux[size_t(j) * r.largeur + i]; if (-p < z) z = float(-p); }
        f.change(i0 - x - L, j0 + y - l, i0 + x + L + 1, j0 + y + l + 1); }
}
double plusBas(const Face& f, const std::array<Noeud, Clou::N + 1>& n, double s, double pas) {  // hauteur libre sous la tige sortie, loin de l'entrée
    double m = 1e9; for (int k = 0; k * pas < s - .006; ++k) m = std::min(m, dot(n[k].p - W(f.r->origine), f.n)); return m;
}
Outil tube(const Clou& c, const std::array<Noeud, Clou::N + 1>& n) {
    Outil o; int fin = std::max(1, int(c.sortie() / c.pas())); double r = c.f.diametre / 2; std::vector<V3> p; std::vector<uint32_t> k; const int M = 12;
    for (int i = 0; i <= fin; ++i) for (int j = 0; j < M; ++j) p.push_back(n[i].p + tourner(n[i].q, W{std::cos(j * 2 * PI / M), 0, std::sin(j * 2 * PI / M)} * r));
    for (int i = 0; i < fin; ++i) for (int j = 0; j < M; ++j) { uint32_t a = i * M + j, b = i * M + (j + 1) % M, d = a + M, e = b + M; for (uint32_t v : {a, b, d, b, e, d}) k.push_back(v); }
    o.ajouter(p, k); o.fermer(); return o;
}
}  // namespace

CoupClou coup(Face& face, Clou& c, const Outil& o, const Pose& pose, W v, double E, double masse, W P, W n, float (*durete)(float, float, float)) {
    CoupClou R; if (E <= 0) return R; double E0 = E, v0 = std::max(norme(v), .05), cone = std::atan(FROTTE), EI = ACIER * inertie(c.f.diametre), somme = 0, course = 0; W dv = unite(v);
    std::array<Noeud, Clou::N + 1> L; c.ligne(L); W a = tourner(L[0].q, {0, 1, 0}); n = unite(n);
    Touche t = contactTete(c, o, pose); if (t.est && dot(t.n, a) > .5 && dot(dv, a) < -.45) { P = t.p; n = t.n; R.tete = true; }
    R.touche = true; R.contact = P;
    auto poids = [&] { double q = 1; if (durete) { V3 b = L[Clou::N].p; q = borne(durete(b.x, b.y, b.z), .4, 2.5); } return q; };
    if (R.tete) {
        W local = tourner(conj(L[0].q), P - L[0].p); int garde = 0; bool couvre = false; const double d = 2e-4;
        // la course jusqu'au bois ne se calcule que si le marteau peut l'atteindre : un coup sur un clou encore haut, ou un rebond, s'arrête bien avant
        const float portee = float(c.sortie() + .006); const double pente = std::max(.3, -dot(dv, face.n)), loin = auMoins(face, o, pose) / pente; double bois = -1; bool su = false;
        auto auBois = [&] { if (course < loin - 1e-6) return false; if (!su) { su = true; bois = distance(face, o, pose, portee) / pente; } return course >= bois - 1e-6; };
        while (E > 1e-4 && ++garde < 900) {
            c.ligne(L); a = tourner(L[0].q, {0, 1, 0});
            // touchée par un bord, la tête penche jusqu'à se plaquer sous le marteau ; dès qu'elle y est à plat, il pousse dans l'axe (deux degrés : supposé)
            const W pres = n - a * dot(n, a); const double plat = std::min(1., std::acos(borne(dot(a, n), -1, 1)) / .035), l = std::hypot(local.x, local.z); W bras_ = tourner(L[0].q, {local.x, 0, local.z});
            if (garde == 1) couvre = dot(bras_, pres) > -1e-6; if (couvre && norme(pres) > 1e-5) bras_ = unite(pres) * l;  // le marteau couvre la tête : il touche toujours le bord le plus haut
            P = L[0].p + bras_ * plat + a * local.y;
            double libre = dot(L[0].p - W(face.r->origine), face.n) - .5 * c.f.tete * std::sqrt(std::max(0., 1 - dot(a, face.n) * dot(a, face.n)));
            if (libre <= d || auBois() || c.sortie() <= d) { R.arrive = true; break; }
            W corde = c.entree - P; double h = norme(corde); W dc = unite(corde); double Fp = c.enfoncer(face.bois, poids());
            if (dot(-n, dc) < .35) break;  // le marteau a glissé de la tête
            double beta = std::acos(borne(dot(-n, dc), -1, 1)), bras = h * std::sin(std::max(0., beta - cone)), Mb = std::min(c.cede(), c.tient());
            double w = 1.5e-4; W ecart; for (int k = 0; k * c.pas() < c.sortie(); ++k) { W q = L[k].p - P; q = q - dc * dot(q, dc); double l = norme(q); if (l > w) { w = l; ecart = q; } }
            double F1 = bras > 1e-5 ? Mb / bras : 1e12, F3 = h > .012 && c.tient() > c.cede() ? 2 * c.cede() / w : 1e12;
            if (Fp <= F1 && Fp <= F3) {  // il entre
                double dl = std::min({d, E / Fp, c.sortie()}); c.avancer(dl); E -= Fp * dl; somme += Fp * dl; course += dl; R.enfonce += dl; R.force = std::max(R.force, Fp);
                W lat = dv - dc * dot(dv, dc); double psi = norme(lat);  // la tête suit la main tant qu'elle accroche
                if (psi > 1e-3 && beta < cone && Mb / h < Fp * std::tan(cone - beta) + 40) { W r = unite(cross(dc * -1, lat)) * (dl * psi / h); c.souple = c.souple + r; double y = Mb * h / (3 * EI), g = norme(c.souple);
                    if (c.tient() < c.cede()) y *= .3;
                    if (g > y) { W x = c.souple * ((g - y) / g); c.courber(x); c.souple = c.souple - x; (c.tient() < c.cede() ? R.bascule : R.plie) += norme(x); E -= Mb * norme(x); } }
            } else if (F1 <= F3) {  // il part de côté
                W r = unite(cross(dc * -1, -n)); double g = std::min(.012, E / Mb); bool trou = c.tient() < c.cede(); c.courber(r * g); (trou ? R.bascule : R.plie) += g; E -= Mb * g; course += g * bras; R.force = std::max(R.force, F1);
                if (trou && c.dedans < .0045 && R.bascule > .3) { R.tombe = true; break; }
            } else {  // il flambe : pli au milieu
                W r = unite(cross(dc * -1, ecart)); double g = std::min(.008, E / (4 * c.cede())), s = c.sortie(); c.plier(r * (-2 * g), s * .5, c.f.diametre * 2); c.courber(r * g); R.plie += 2 * g; E -= 4 * c.cede() * g; course += g * w * 2; R.force = std::max(R.force, F3);
            }
            c.ligne(L); if (R.plie > .1 && plusBas(face, L, c.sortie(), c.pas()) < c.f.diametre / 2) break;
        }
    } else {  // coup de côté : la tige tourne là où elle cède la première
        double h = c.pas(); int kP = 0; double m = 1e9; for (int k = 0; k <= Clou::N && k * h <= c.sortie(); ++k) { double q = norme(L[k].p - P); if (q < m) { m = q; kP = k; } }
        W local = tourner(conj(L[kP].q), P - L[kP].p), f = -n; if (dot(f, dv) < 0) f = dv; int garde = 0;
        while (E > 1e-4 && ++garde < 400) {
            c.ligne(L); P = L[kP].p + tourner(L[kP].q, local); int kE = std::min(Clou::N - 1, int(c.sortie() / h)); double pire = 0, cap = 0; int ou = -1; W sens; bool trou = false;
            for (int k = kP + 1; k <= kE; ++k) { W b = k == kE ? c.entree : L[k].p; W M = cross(P - b, f); double l = norme(M); if (l < 1e-6) continue; double mc = c.cede(); W dejà; for (int q = std::max(0, k - 3); q <= std::min(Clou::N - 1, k + 3); ++q) dejà = dejà + tourner(L[q].q, c.pli[q]);
                double g = norme(dejà); mc *= g > .02 && dot(dejà, M) < 0 ? .72 : 1 + std::min(.3, g * .25);  // un pli repart plus facilement en arrière, et durcit dans le même sens
                bool tr = k == kE && c.tient() < mc; if (tr) mc = c.tient(); if (l / mc > pire) { pire = l / mc; cap = mc; ou = k; sens = unite(M); trou = tr; } }
            if (ou < 0 || pire * cap < 8e-4) break;
            double g = std::min(.015, E / std::max(cap, 1e-3)); W avant = P;
            if (trou) { c.courber(sens * g); R.bascule += g; if (c.dedans < .0045 && R.bascule > .35) { R.tombe = true; break; } } else { c.plier(sens * g, std::min(ou * h, c.sortie() - c.f.diametre * .3), c.f.diametre * 2); R.plie += g; }
            E -= cap * g; R.force = std::max(R.force, 1 / pire); c.ligne(L); course += norme(L[kP].p + tourner(L[kP].q, local) - avant);
            if (course > .07 || plusBas(face, L, c.sortie(), h) < c.f.diametre / 2) break;
        }
    }
    if (R.arrive && E > .02) {  // la tête et le marteau portent sur le bois ensemble
        c.ligne(L); Pose q = pose; q.p = W(pose.p) + dv * course; Disque k{true, L[0].p, tourner(L[0].q, {0, 1, 0}), float(c.f.tete / 2), float(c.f.diametre / 2)};
        W g = v - face.n * dot(v, face.n); Aide aide{float(c.enfoncer(face.bois, poids())), float((c.retenue(face.bois)) / std::max(c.dedans, .005))};
        R.bois = frapper(face, o, q, float(E), float(masse), g * std::sqrt(E / E0), aide, k); c.avancer(R.bois.profondeur); R.enfonce += R.bois.profondeur; R.force = std::max<double>(R.force, R.bois.force); R.rendue = R.bois.rendue; E = R.rendue;
        double sous = -dot(c.tete().p - face.r->origine, face.n); if (sous > 5e-4) eclat(face, c.tete().p, c.f.tete, sous);
    } else if (E > .1 && plusBas(face, L, c.sortie(), c.pas()) < c.f.diametre * .8 && c.sortie() > .012) {  // couché sur la planche, il y laisse sa forme
        R.bois = frapper(face, tube(c, L), {}, float(E), float(masse)); E = R.bois.rendue; R.rendue = E;
    } else { R.rendue = std::min(E, .15 * E0); if (!R.tete || R.plie > 0) R.rendue = E; }
    if (R.enfonce > 1e-4 && !R.arrive) entrainer(face, c.entree, float(c.f.diametre), float(c.dedans));
    R.energie = E0 - R.rendue; R.duree = 1.5 * (course + R.bois.profondeur) / v0 + 1.5e-4; (void)somme; return R;
}

Clou planter(const FormeClou& f, W e, W direction, double enfonce) {
    Clou c; c.f = f; c.entree = e; W y = -unite(direction), k = cross({0, 1, 0}, y); double s = norme(k), a = std::atan2(s, y.y); c.axe = quat(s > 1e-9 ? k * (a / s) : y.y < 0 ? W{PI, 0, 0} : W{}); c.dedans = enfonce; return c;
}
void laisserTrou(Face& face, const Clou& c) {
    std::array<Noeud, Clou::N + 1> n; c.ligne(n); std::vector<W> p{c.entree}; for (int k = 0; k <= Clou::N; ++k) if (k * c.pas() > c.sortie()) p.push_back(n[k].p); percer(face, p, float(c.f.diametre), true);
}

void tordre(const Clou& c, const std::vector<Sommet>& a, std::vector<Sommet>& b) {
    std::array<Noeud, Clou::N + 1> n; c.ligne(n); Pose t{n[0].p, n[0].q}; Q inv = conj(t.q); double h = c.pas(); b.resize(a.size());
    std::array<Noeud, Clou::N + 1> l; for (int k = 0; k <= Clou::N; ++k) l[k] = {tourner(inv, n[k].p - W(t.p)), droite(mul(inv, n[k].q))};
    float vu = 2e9f; W centre; Q q; for (size_t i = 0; i < a.size(); ++i) { b[i] = a[i]; double s = -a[i].p.y; if (s <= 0) continue;  // la tête ne se tord pas
        if (a[i].p.y != vu) { vu = a[i].p.y; int k = std::min(Clou::N - 1, int(s / h)); double u = std::min(1., s / h - k); const Noeud &A = l[k], &B = l[k + 1]; double g = A.q.x * B.q.x + A.q.y * B.q.y + A.q.z * B.q.z + A.q.w * B.q.w; g = g < 0 ? -1 : 1;
            q = droite({float(A.q.x * (1 - u) + g * B.q.x * u), float(A.q.y * (1 - u) + g * B.q.y * u), float(A.q.z * (1 - u) + g * B.q.z * u), float(A.q.w * (1 - u) + g * B.q.w * u)});
            W ta = tourner(A.q, {0, -h, 0}), tb = tourner(B.q, {0, -h, 0}); double u2 = u * u, u3 = u2 * u; centre = A.p * (2 * u3 - 3 * u2 + 1) + ta * (u3 - 2 * u2 + u) + B.p * (3 * u2 - 2 * u3) + tb * (u3 - u2); if (s > c.f.longueur) centre = B.p + tourner(B.q, {0, -(s - c.f.longueur), 0}); }
        b[i].p = centre + tourner(q, {a[i].p.x, 0, a[i].p.z}); b[i].n = tourner(q, a[i].n); b[i].t = tourner(q, a[i].t); }
}
}  // namespace etabli::bois
