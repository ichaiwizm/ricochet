#pragma once
// L'équilibre d'un assemblage immobile : ce que chaque lien porte, du poids jusqu'aux appuis. Rien de Jolt ni du monde ici.
// Chaque morceau est rigide, chaque lien est un ressort qui tire et qui plie, chaque appui pousse sans retenir.
#include <algorithm>
#include <array>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace sm {
struct Charpente {
    using D3 = std::array<double, 3>;
    using M6 = std::array<double, 36>;
    struct Noeud { D3 p, f{}, m{}; };          // centre, m ; force et moment reçus, N et N.m
    struct Lien {
        int a, b, lien;                        // les deux morceaux ; son rang chez celui qui demande, -1 pour une articulation
        D3 c, n;                               // où il est ; de a vers b, ou l'axe d'une articulation
        double k, tient, bras;                 // N/m ; N en tirant ou en glissant ; m, le bras de levier de ce qu'il tient en flexion
        double energie;                        // J qu'il absorbe en s'étirant avant de lâcher ; 0 : il casse net
        double face = 0;                       // N/m quand les deux morceaux s'appuient l'un sur l'autre ; articulation : N.m/rad autour des deux autres axes
        double mou = 1, part = 0, pris = 0;    // ce qu'il garde de sa raideur ; sa charge sur ce qu'il porte ; J déjà absorbés
        double pli = 1;                        // cloué et pressé : ce que la face garde de sa raideur quand elle s'ouvre sur son arête
        double versMou = 1, versPli = 1;       // de combien ils se corrigent, et de quel côté
        bool appuie = false;                   // les deux morceaux se pressent
        int fois = 0;                          // combien de fois l'appui a changé
        bool pose = false;                     // rien ne les attache : l'un repose sur l'autre, et s'en écarte librement
    };
    struct Appui { int n; D3 p; double k; bool pousse = true; double tient = 0; };  // tient : N.m/rad, il retient dans tous les sens, comme une racine ; 0 : il ne fait que pousser
    std::vector<Noeud> noeuds;
    std::vector<Lien> liens;
    std::vector<Appui> appuis;
    static constexpr int TRI = 40;             // calculs où un appui peut encore se lever ou se reposer
    int tours = 0;
    bool bascule = false;
    size_t travail = 0;                        // produits de blocs du dernier calcul

    // Un calcul. Vrai quand plus rien ne change : ceux qui cèdent sont dans `cedent`, vide si tout tient.
    bool avancer(std::vector<int>& cedent) {
        cedent.clear();
        resoudre(); ++tours;
        bool change = false;
        for (auto& s : appuis) if (!s.tient) {
            const bool p = depl(s.n, s.p)[1] < 0;
            if (p != s.pousse && tours < TRI) { s.pousse = p; change = true; }
        }
        for (auto& l : liens) if (l.pose) {
            const D3 a = depl(l.a, l.c), b = depl(l.b, l.c); const double e = (b[0] - a[0]) * l.n[0] + (b[1] - a[1]) * l.n[1] + (b[2] - a[2]) * l.n[2];
            if ((e < 0) != l.appuie && tours < TRI && l.face * std::fabs(e) > doute(l) * std::min(std::fabs(noeuds[l.a].f[1]), std::fabs(noeuds[l.b].f[1]))) { l.appuie = e < 0; ++l.fois; change = true; }
        }
        double pire = 0;
        isoler();
        for (auto& l : liens) if (l.tient > 0 && pose_[l.a]) {
            const D3 ua = depl(l.a, l.c), ub = depl(l.b, l.c);
            double dn = 0, d2 = 0, r2 = 0;
            for (int i = 0; i < 3; ++i) { const double d = ub[i] - ua[i], r = x_[l.b * 6 + 3 + i] - x_[l.a * 6 + 3 + i]; dn += d * l.n[i]; d2 += d * d; r2 += r * r; }
            const double k = l.k * l.mou, kn = l.appuie ? l.face : k, kr = tourne(l), presse = std::max(0., -kn * dn);
            const double fn = std::max(0., kn * dn) / l.tient, ft = k * std::sqrt(std::max(0., d2 - dn * dn)) / (l.tient + .6 * presse);  // ce qui presse frotte, et ne sépare jamais
            const double m = kr * std::sqrt(r2) / ((l.tient + presse) * l.bras / (l.energie > 0 ? 2 : 6));  // cloué : l'arête d'en face appuie, et ce qui presse aide à tenir ; collé : la section plie
            // Pressée de travers, la face s'ouvre et s'appuie sur son arête : elle plie sans ôter au clou ce qu'il retient,
            // et ne l'arrache qu'en pivotant de toute sa longueur.
            const bool arete = l.appuie && l.energie > 0;
            l.part = std::sqrt(fn * fn + ft * ft) + (arete ? 0 : m);
            if (arete && (m > 1.01 || (l.pli < 1 && m < .99))) { const double pli = corriger(l.pli, m, l.versPli); change |= std::fabs(pli - l.pli) > .02 * l.pli; l.pli = pli; }
            if (l.tient > 0 && l.face > 0 && l.appuie != (dn < 0) && tours < TRI && kn * std::fabs(dn) > doute(l) * l.tient) { l.appuie = dn < 0; ++l.fois; change = true; }
            // Un clou ou un boulon glisse à sa charge : il reporte le reste sur ses voisins, et lâche quand il a absorbé son énergie.
            if (l.energie > 0) {
                l.pris = (k * (l.appuie ? d2 - dn * dn : d2) + (arete ? 0 : kr * r2)) * (1 - l.mou) + (arete ? l.tient * .5 * l.bras * std::sqrt(r2) * (1 - l.pli) : 0);
                if (l.part > 1.01 || (l.mou < 1 && l.part < .99)) { const double mou = corriger(l.mou, l.part, l.versMou); change |= std::fabs(mou - l.mou) > .02 * l.mou; l.mou = mou; }
                if (l.pris > l.energie) pire = std::max(pire, l.pris / l.energie);
            }
        }
        if (change && tours < 60 && pire < 4) return false;
        // Un bloc à qui ses appuis ne rendent pas son poids bascule ou glisse : ce n'est pas un équilibre, rien de rigide ne s'y juge.
        // Ses clous, si : quand ce sont eux qui ont glissé jusqu'au bout, le poids ne descend plus parce qu'ils ne tiennent plus.
        const std::vector<char> porte = pose_;
        {
            const auto bloc = unir(false); std::vector<double> poids(bloc.size(), 0), manque(bloc.size(), 0);
            for (size_t i = 0; i < noeuds.size(); ++i) for (int q = 0; q < 3; ++q) { poids[bloc[i]] += std::fabs(noeuds[i].f[q]); manque[bloc[i]] += rien_ * std::fabs(x_[i * 6 + q]); }
            for (size_t i = 0; i < noeuds.size(); ++i) pose_[i] = pose_[i] && manque[bloc[i]] <= .02 * poids[bloc[i]];
            bascule = !pose_[std::max_element(poids.begin(), poids.end()) - poids.begin()];
        }
        // Ce qui casse net ne se juge qu'une fois les autres à leur place.
        auto trop = [](const Lien& l) { return l.energie > 0 ? l.pris / l.energie : l.part; };
        auto juge = [&](const Lien& l) { return l.tient > 0 && (l.energie > 0 ? porte : pose_)[l.a]; };
        pire = 0; for (auto& l : liens) if (juge(l)) pire = std::max(pire, trop(l));
        if (pire > 1) for (auto& l : liens) if (juge(l) && trop(l) > std::max(1., .8 * pire)) cedent.push_back(int(&l - liens.data()));
        return true;
    }
    // Ce que ses liens gardent en pliant sous cette charge, J ; ce qui tourne ou glisse d'un bloc ne garde rien.
    double energie() const {
        double e = 0;
        for (auto& l : liens) if (!l.pose || l.appuie) {
            const D3 ua = depl(l.a, l.c), ub = depl(l.b, l.c); double dn = 0, d2 = 0, r2 = 0;
            for (int i = 0; i < 3; ++i) { const double d = ub[i] - ua[i], r = x_[l.b * 6 + 3 + i] - x_[l.a * 6 + 3 + i]; dn += d * l.n[i]; d2 += d * d; r2 += r * r; }
            const double k = l.k * l.mou, kn = l.appuie ? l.face : k; e += .5 * (kn * dn * dn + k * std::max(0., d2 - dn * dn) + tourne(l) * r2);
        }
        return e;
    }
private:
    std::vector<double> x_;
    double rien_ = 0;
    std::vector<char> pose_;                     // ce morceau tient, de lien en lien, à quelque chose de posé
    std::vector<int> unir(bool poses) const {    // de lien en lien ; poses : et par ce qui repose l'un sur l'autre
        std::vector<int> r(noeuds.size()); for (size_t i = 0; i < r.size(); ++i) r[i] = int(i);
        auto racine = [&](int i) { while (r[i] != i) i = r[i] = r[r[i]]; return i; };
        for (auto& l : liens) if (!l.pose || (poses && l.appuie)) r[racine(l.a)] = racine(l.b);
        for (size_t i = 0; i < r.size(); ++i) r[i] = racine(int(i));
        return r;
    }
    void isoler() {
        const auto r = unir(true); std::vector<char> t(r.size(), 0); for (auto& s : appuis) if (s.pousse) t[r[s.n]] = 1;
        pose_.resize(r.size()); for (size_t i = 0; i < r.size(); ++i) pose_[i] = t[r[i]];
    }
    // Deux appuis voisins se renvoient la charge sans fin : chaque fois que l'un change, il lui faut une force deux fois plus grande pour changer encore.
    // Laissé du mauvais côté, il ne trompe que de cette force, et elle compte dans ce que porte son lien.
    static double doute(const Lien& l) { return 1e-3 * std::exp2(std::min(l.fois, 40)); }
    // Ce qui glisse ou plie garde de sa raideur de quoi rester à sa charge : corrigé de plus en plus fort tant que c'est du même côté.
    static double corriger(double x, double charge, double& vers) {
        const double s = charge > 1 ? 1 : -1; vers = s * vers > 0 ? s * std::min(4., 1.4 * std::fabs(vers)) : s;
        return std::min(1., x / std::pow(std::max(charge, 1e-9), std::fabs(vers)));
    }
    // N.m/rad. Pressés l'un contre l'autre, c'est toute la face qui s'oppose à ce qu'ils pivotent.
    static double tourne(const Lien& l) { return l.tient > 0 ? (l.appuie ? l.face * l.pli : l.k * l.mou) * l.bras * l.bras / 12 : 0; }
    // Ce qui ne dépend que de qui tient à qui : gardé d'un calcul au suivant, un assemblage posé autrement n'a pas changé de liens.
    struct Trame {
        std::vector<std::pair<int, int>> qui; int n = 0;
        std::vector<int> ordre;                  // l'ordre où l'on élimine : le moins de voisins d'abord
        std::vector<std::vector<int>> voisins;   // par morceau éliminé, ceux qui restent alors autour de lui, dans l'ordre où ils le seront
        std::vector<std::vector<int>> range;     // leurs places, du plus petit numéro au plus grand
        std::vector<int> rang, debut, bloc;      // quand chacun est éliminé ; où commencent ses blocs ; par lien, le sien
    };
    std::shared_ptr<const Trame> trame_;
    D3 depl(int n, const D3& q) const {
        const double* u = &x_[n * 6]; const D3& p = noeuds[n].p; const double r[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]};
        return {u[0] + u[4] * r[2] - u[5] * r[1], u[1] + u[5] * r[0] - u[3] * r[2], u[2] + u[3] * r[1] - u[4] * r[0]};
    }
    // Un bloc est rangé par colonnes : ses six lignes se calculent ensemble.
    // Ce qu'un ressort oppose au mouvement en c de deux morceaux a et b ; kn et krn : le long de n. Chaque morceau y va de son bras r : mouvement = t + m r.
    struct Ressort {
        static constexpr int P[3] = {1, 0, 0}, Q[3] = {2, 2, 1};  // les deux seules lignes où la colonne de m n'est pas nulle
        double K[9], R[9], M[2][9], KM[2][9], MK[2][9];
        Ressort(double k, double kr, const D3& n, double kn, double krn) { for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { K[i * 3 + j] = (i == j ? k : 0) + (kn - k) * n[i] * n[j]; R[i * 3 + j] = (i == j ? kr : 0) + (krn - kr) * n[i] * n[j]; } }
        void bras(int x, const double* r) {
            const double t[9] = {0, r[2], -r[1], -r[2], 0, r[0], r[1], -r[0], 0}; std::copy(t, t + 9, M[x]);
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
                double u = K[i * 3 + P[j]] * t[P[j] * 3 + j], w = t[P[i] * 3 + i] * K[P[i] * 3 + j]; u += K[i * 3 + Q[j]] * t[Q[j] * 3 + j]; w += t[Q[i] * 3 + i] * K[Q[i] * 3 + j];
                KM[x][i * 3 + j] = u; MK[x][i * 3 + j] = w;
            }
        }
        void ajouter(M6& o, int a, int b, double s) const {  // aux lignes de a, aux colonnes de b
            for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) {
                double t = R[i * 3 + j]; t += M[a][P[i] * 3 + i] * KM[b][P[i] * 3 + j]; t += M[a][Q[i] * 3 + i] * KM[b][Q[i] * 3 + j];
                o[j * 6 + i] += s * K[i * 3 + j]; o[(j + 3) * 6 + i] += s * KM[b][i * 3 + j]; o[j * 6 + i + 3] += s * MK[a][i * 3 + j]; o[(j + 3) * 6 + i + 3] += s * t;
            }
        }
    };
    void ordonner() {
        static thread_local std::vector<std::shared_ptr<const Trame>> connues;
        const int n = int(noeuds.size());
        auto meme = [&](auto& k) { return k->n == n && k->qui.size() == liens.size() && std::equal(liens.begin(), liens.end(), k->qui.begin(), [](auto& l, auto& q) { return l.a == q.first && l.b == q.second; }); };
        if (trame_ && meme(trame_)) return;  // un lien qui rompt en cours de calcul change la trame : ses blocs se comptent par rang de lien
        if (auto k = std::find_if(connues.begin(), connues.end(), meme); k != connues.end()) { trame_ = *k; std::rotate(connues.begin(), k, k + 1); return; }
        auto neuve = std::make_shared<Trame>(); auto& [qui, combienDe, ordre, voisins, range, rang, debut, blocs] = *neuve; combienDe = n;
        for (auto& l : liens) qui.push_back({l.a, l.b});
        const int M = (n + 63) / 64; std::vector<uint64_t> v(size_t(n) * M, 0);  // qui est voisin de qui, un bit chacun
        auto lier = [&](int a, int b) { v[size_t(a) * M + b / 64] |= uint64_t(1) << b % 64; };
        for (auto& l : liens) { lier(l.a, l.b); lier(l.b, l.a); }
        std::vector<int> combien(n); auto compter = [&](int i) { int c = 0; for (int w = 0; w < M; ++w) c += std::popcount(v[size_t(i) * M + w]); combien[i] = c; };
        std::vector<int> moins(M); auto peser = [&](int w) { moins[w] = *std::min_element(combien.begin() + w * 64, combien.begin() + std::min(n, w * 64 + 64)); };  // le plus petit compte de chaque paquet de 64
        for (int i = 0; i < n; ++i) compter(i);
        for (int w = 0; w < M; ++w) peser(w);
        voisins.assign(n, {}); ordre.clear();
        for (int k = 0; k < n; ++k) {
            const int paquet = int(std::min_element(moins.begin(), moins.end()) - moins.begin()), m = int(std::find(combien.begin() + paquet * 64, combien.end(), moins[paquet]) - combien.begin());
            ordre.push_back(m); combien[m] = INT_MAX; peser(paquet); const uint64_t* de = &v[size_t(m) * M];
            for (int w = 0; w < M; ++w) for (uint64_t x = de[w]; x; x &= x - 1) voisins[m].push_back(w * 64 + std::countr_zero(x));
            for (int i : voisins[m]) { uint64_t* a = &v[size_t(i) * M]; for (int w = 0; w < M; ++w) a[w] |= de[w]; for (int q : {i, m}) a[q / 64] &= ~(uint64_t(1) << q % 64); compter(i); }
            for (int w = 0; w < M; ++w) if (de[w]) peser(w);
        }
        rang.resize(n); for (int i = 0; i < n; ++i) rang[ordre[i]] = i;
        range.assign(n, {}); debut.assign(n + 1, 0);
        for (int c = 0; c < n; ++c) {
            auto &V = voisins[c], &R = range[c]; const auto num = V; std::sort(V.begin(), V.end(), [&](int a, int b) { return rang[a] < rang[b]; });
            for (int q : num) R.push_back(int(std::lower_bound(V.begin(), V.end(), q, [&](int a, int b) { return rang[a] < rang[b]; }) - V.begin()));
            debut[c + 1] = debut[c] + int(V.size());
        }
        for (auto& l : liens) { const int c = rang[l.a] < rang[l.b] ? l.a : l.b, q = c == l.a ? l.b : l.a; blocs.push_back(debut[c] + int(std::lower_bound(voisins[c].begin(), voisins[c].end(), q, [&](int a, int b) { return rang[a] < rang[b]; }) - voisins[c].begin())); }
        connues.insert(connues.begin(), trame_ = neuve); if (connues.size() > 4) connues.pop_back();
    }
    // O -= A Bᵀ
    static void retrancher(double* O, const double* A, const double* B) {
        for (int j = 0; j < 6; ++j) {
            double t[6] = {}; for (int w = 0; w < 6; ++w) for (int i = 0; i < 6; ++i) t[i] += A[w * 6 + i] * B[w * 6 + j];
            for (int i = 0; i < 6; ++i) O[j * 6 + i] -= t[i];
        }
    }
    void resoudre() {
        const int n = int(noeuds.size());
        ordonner();
        const auto &ordre = trame_->ordre, &rang = trame_->rang, &debut = trame_->debut; const auto& voisins = trame_->voisins;
        // Un rien le retient de partout : ce qui pend libre ne rend pas le calcul impossible.
        double haut = 0, k0 = 1e30, r0 = 1e30; for (auto& l : liens) { haut = std::max({haut, l.k, l.appuie ? l.face : 0.}); if (!l.pose) k0 = std::min(k0, l.k); if (l.tient > 0) r0 = std::min(r0, l.k * l.bras * l.bras / 12); }
        const double rien = std::max(1e-6 * k0, 1e-13 * haut), rienTour = std::max(1e-6 * std::min(k0, r0), 1e-13 * haut);
        rien_ = rien;
        // Colonne d'un morceau : lui-même, puis ses voisins éliminés après lui.
        static thread_local std::vector<M6> diag, bas; diag.assign(n, M6{}); bas.assign(debut[n], M6{});
        for (int i = 0; i < n; ++i) for (int q = 0; q < 6; ++q) diag[i][q * 7] = q < 3 ? rien : rienTour;
        auto bras = [&](int i, const D3& c, double* r) { for (int q = 0; q < 3; ++q) r[q] = c[q] - noeuds[i].p[q]; };
        for (auto& l : liens) if (!l.pose || l.appuie) {
            double a[3], b[3]; bras(l.a, l.c, a); bras(l.b, l.c, b);
            const double k = l.pose ? .3 * l.face : l.k * l.mou, kn = l.appuie ? l.face : k, kr = l.tient > 0 ? tourne(l) : l.pose ? 0 : l.face, krn = l.tient > 0 ? kr : 1e-3 * kr;  // il ne tourne pas : une butée ou son frottement l'arrête
            Ressort r(k, kr, l.n, kn, krn); r.bras(0, a); r.bras(1, b);
            r.ajouter(diag[l.a], 0, 0, 1); r.ajouter(diag[l.b], 1, 1, 1);
            const bool avant = rang[l.a] < rang[l.b]; r.ajouter(bas[trame_->bloc[&l - liens.data()]], avant, !avant, -1);
        }
        for (auto& s : appuis) if (s.pousse) { double r[3]; bras(s.n, s.p, r); Ressort x(s.k, s.tient, {}, 0, 0); x.bras(0, r); x.ajouter(diag[s.n], 0, 0, 1); }
        travail = 0;
        x_.assign(n * 6, 0);
        for (int i = 0; i < n; ++i) for (int q = 0; q < 3; ++q) { x_[i * 6 + q] = noeuds[i].f[q]; x_[i * 6 + 3 + q] = noeuds[i].m[q]; }
        for (int c : ordre) {
            M6& D = diag[c]; const auto& V = voisins[c]; M6* const L = &bas[0] + debut[c]; const size_t N = V.size();
            for (int i = 0; i < 6; ++i) for (int j = 0; j <= i; ++j) {
                double t = D[j * 6 + i]; for (int q = 0; q < j; ++q) t -= D[q * 6 + i] * D[q * 6 + j];
                D[j * 6 + i] = i == j ? std::sqrt(std::max(t, 1e-3 * rienTour)) : t / D[j * 7];
            }
            double* y = &x_[c * 6];
            for (int i = 0; i < 6; ++i) { for (int q = 0; q < i; ++q) y[i] -= D[q * 6 + i] * y[q]; y[i] /= D[i * 7]; }
            for (size_t p = 0; p < N; ++p) {
                double* const B = L[p].data(); double* const x = &x_[V[p] * 6];
                for (int j = 0; j < 6; ++j) {
                    double t[6]; for (int i = 0; i < 6; ++i) t[i] = B[j * 6 + i];
                    for (int q = 0; q < j; ++q) for (int i = 0; i < 6; ++i) t[i] -= B[q * 6 + i] * D[q * 6 + j];
                    for (int i = 0; i < 6; ++i) B[j * 6 + i] = t[i] / D[j * 7];
                }
                for (int q = 0; q < 6; ++q) for (int i = 0; i < 6; ++i) x[i] -= B[q * 6 + i] * y[q];
            }
            // Ce qu'il transmet à chaque paire de ses voisins : ceux de V[q] contiennent tous les suivants, dans le même ordre.
            for (size_t q = 0; q < N; ++q) {
                retrancher(diag[V[q]].data(), L[q].data(), L[q].data());
                const int* lig = voisins[V[q]].data(); M6* o = &bas[0] + debut[V[q]];
                for (size_t p = q + 1; p < N; ++p, ++lig, ++o) { while (*lig != V[p]) ++lig, ++o; retrancher(o->data(), L[p].data(), L[q].data()); }
            }
            travail += N * (N + 1) / 2;
        }
        for (int k = n - 1; k >= 0; --k) {
            const int c = ordre[k]; double* y = &x_[c * 6]; const M6& D = diag[c]; const M6* const L = bas.data() + debut[c];
            for (int p : trame_->range[c]) { const double* x = &x_[voisins[c][p] * 6]; for (int i = 0; i < 6; ++i) for (int q = 0; q < 6; ++q) y[q] -= L[p][q * 6 + i] * x[i]; }
            for (int i = 5; i >= 0; --i) { for (int q = i + 1; q < 6; ++q) y[i] -= D[i * 6 + q] * y[q]; y[i] /= D[i * 7]; }
        }
    }
};
}  // namespace sm
