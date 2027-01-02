// Bâtir un lieu d'après son plan : ses grilles, ses sols, ce qui y est posé, ce qui y pousse, et par où l'on y passe.
#include "Familles.hpp"
#include "Formes.hpp"
#include "Plan.hpp"
#include "Recettes.hpp"
#include <queue>

namespace ep {
namespace {
constexpr int FIN = 512, LARGE = 256; constexpr float PAS_LARGE = 16, OEIL = .45f; constexpr int CARRES_MAX = 380, OBJETS_MAX = 3400, ABRIS_MAX = 140;
using Q = std::array<float, 4>; using P = Plan::P;

struct Chantier {
    const Terrain& t; const Recette r; const std::function<const sm::Actif*(const std::string&)>& type; Plan p; Des des; std::shared_ptr<Vallee> v = std::make_shared<Vallee>(); std::shared_ptr<sm::Decor> d = std::make_shared<sm::Decor>();
    const float D; bool guerre; float px, pz, ici = 0; std::vector<P> passages;                            // les sentiers, pour n'y rien poser
    struct Forme { int modele; float echelle; }; std::vector<std::pair<std::string, std::vector<Forme>>> formes;
    std::vector<std::vector<std::array<float, 3>>> pris = std::vector<std::vector<std::array<float, 3>>>(64 * 64); std::vector<std::array<float, 4>> couverts;  // x, z, rayon, hauteur : ce derrière quoi on tient
    Chantier(const Terrain& t_, const std::function<const sm::Actif*(const std::string&)>& f) : t(t_), r(recetteDe(t_)), type(f), p(tracer(t_)), des{t_.graine * 40503u + 9u}, D(p.demi()), guerre(t_.genre == Terrain::ChampDeBataille), px(p.poste[0]), pz(p.poste[2]) {}

    float sol(float x, float z) const { return d->pres.hauteur(std::clamp(x, -255.f, 255.f), std::clamp(z, -255.f, 255.f)); }
    float raide(float x, float z, float e = .8f) const { return std::hypot(sol(x + e, z) - sol(x - e, z), sol(x, z + e) - sol(x, z - e)) / (2 * e); }

    // MARK: le relief
    void relief() {
        auto& G = d->loin; G.n = LARGE; G.pas = PAS_LARGE; G.x0 = G.z0 = -.5f * LARGE * PAS_LARGE; G.trou = .5f * FIN; G.h.resize(size_t(LARGE + 1) * (LARGE + 1));
        for (int j = 0; j <= LARGE; ++j) for (int i = 0; i <= LARGE; ++i) { const float x = G.x0 + i * PAS_LARGE, z = G.z0 + j * PAS_LARGE; G.h[size_t(j) * (LARGE + 1) + i] = std::max(std::fabs(x), std::fabs(z)) < 230 ? 0 : p.terre(x, z); }
        ici = p.hauteur(px, pz);
        auto en = [&](float x, float z) {
            float h = p.hauteur(x, z); const float q = std::max(std::fabs(x - px) / 2, z > pz ? (z - pz) / 3.5f : (pz - z) / 1.01f); if (q < 2.2f) h += (ici - h) * (1 - lisse((q - 1) / 1.2f));
            if (const float bord = .5f * FIN - std::max(std::fabs(x), std::fabs(z)); bord < 24) { const float g = G.hauteur(x, z); h = g + (h - g) * lisse(bord / 24); } return std::fabs(h) > .004f ? h : 0;
        };
        auto& F = d->pres; F.n = FIN; F.pas = 1; F.x0 = F.z0 = -.5f * FIN; F.h.resize(size_t(FIN + 1) * (FIN + 1)); for (int j = 0; j <= FIN; ++j) for (int i = 0; i <= FIN; ++i) F.h[size_t(j) * (FIN + 1) + i] = en(F.x0 + i, F.z0 + j);
        // Des cases de 25 cm là où une tranchée passe. Au bord, un carré suit son voisin plus grossier : aucun jour entre eux.
        if (p.fosses.empty()) return; const int C = FIN / SM_FIN_COTE; std::vector<int> rang(size_t(C * C), -1); int n = 0;
        for (int J = 0; J < C; ++J) for (int I = 0; I < C; ++I) { bool la = false; const float x0 = F.x0 + I * SM_FIN_COTE, z0 = F.z0 + J * SM_FIN_COTE; if (std::max(std::fabs(x0 + 4), std::fabs(z0 + 4)) > 236 || p.fosse(x0 + 4, z0 + 4, 9) > 7.5f) continue; for (int b = 0; b <= 8 && !la; ++b) for (int a = 0; a <= 8 && !la; ++a) la = p.fosse(x0 + a, z0 + b, 3) < 1.9f; if (la && n < CARRES_MAX) rang[size_t(J * C + I)] = n++; }
        std::vector<float> fins(size_t(n) * SM_FIN_H); auto a = [&](int I, int J) { return I >= 0 && J >= 0 && I < C && J < C && rang[size_t(J * C + I)] >= 0; };
        for (int J = 0; J < C; ++J) for (int I = 0; I < C; ++I) if (const int k = rang[size_t(J * C + I)]; k >= 0) for (int j = 0; j <= SM_FIN_N; ++j) for (int i = 0; i <= SM_FIN_N; ++i) {
            const bool g = i == 0, dr = i == SM_FIN_N, b = j == 0, h = j == SM_FIN_N; const int X = I * SM_FIN_COTE, Z = J * SM_FIN_COTE, u = i / 4, w = j / 4; float& y = fins[size_t(k) * SM_FIN_H + j * (SM_FIN_N + 1) + i];
            if (i % 4 == 0 && j % 4 == 0) y = F.en(X + u, Z + w); else if ((g && !a(I - 1, J)) || (dr && !a(I + 1, J))) y = F.en(X + u, Z + w) + (j % 4) * .25f * (F.en(X + u, Z + w + 1) - F.en(X + u, Z + w)); else if ((b && !a(I, J - 1)) || (h && !a(I, J + 1))) y = F.en(X + u, Z + w) + (i % 4) * .25f * (F.en(X + u + 1, Z + w) - F.en(X + u, Z + w));
            else y = en(F.x0 + X + .25f * i, F.z0 + Z + .25f * j);
        }
        F.rang = std::move(rang); F.fins = std::move(fins);
    }

    // MARK: de quoi la terre est faite
    void sols() {
        const int base = t.sol >= 0 ? t.sol : r.sol, autre = t.sol >= 0 && t.sol != r.sol ? r.sol : r.autre; const bool sable = base == SM_SABLE, rouge = t.genre == Terrain::Desert || t.genre == Terrain::Canyon;
        auto un = [&](float x, float z, float h, float pente, bool pres) {
            sm::Decor::Sol s{uint8_t(base), uint8_t(autre), 0, 0}; const float n = .5f + .5f * p.b(x / 23, z / 23, 81), fin = .5f + .5f * p.b(x / 6, z / 6, 84); float a = lisse((.75f * n + .25f * fin - .56f) / .16f) * (guerre ? .8f : t.genre == Terrain::Neige ? .35f : .7f);
            const float dur = t.genre == Terrain::Neige ? 1.05f : t.genre == Terrain::Canyon ? .55f : t.genre == Terrain::Volcan ? .6f : sable ? 1.1f : .85f;
            if (const float k = lisse((pente - dur + .2f * (fin - .5f)) / .3f); k > a && !guerre) s.autre = uint8_t(rouge ? SM_GRES : SM_ROCHE), a = k;
            if (h < .9f && pres) {  // au bord de l'eau
                float rive = 0; for (auto& c : p.cours) if (const float q = p.ligne(c.l, x, z) - c.demi; q < 5) rive = std::max(rive, lisse((5 - q) / 4)); if (p.eau == SM_MER || p.eau == SM_MARAIS) rive = lisse((.55f - h) / .4f);
                if (rive > a) s.autre = uint8_t(p.eau == SM_LAVE ? SM_ROCHE : p.eau == SM_MER ? SM_SABLE : t.genre == Terrain::Canyon || t.genre == Terrain::Montagne ? SM_GRAVIER : sable ? SM_TERRE : SM_BOUE), a = rive; if (p.eau != SM_LAVE && p.eau != SM_SEC) s.mouille = uint8_t(150 * rive * lisse((.35f - h) / .3f));
            }
            if (pres && !p.fosses.empty()) if (const float q = p.fosse(x, z, 6); q < 6) { const float k = lisse((6 - q) / 3); if (k > .5f) { s.autre = uint8_t(base == SM_TERRE ? SM_BOUE : SM_TERRE); a = q < 1.2f ? .35f : k; } if (q < 1.2f && fin > .45f) s.mouille = uint8_t(90 + 150 * lisse((fin - .45f) / .2f)); }
            int flaque = 0;
            if (pres && !p.trous.empty() && std::fabs(x) < 255 && std::fabs(z) < 255) for (int k : p.parCase[size_t(int((z + 256) / 16) * 32 + int((x + 256) / 16))]) {
                auto& c = p.trous[size_t(k)]; const float q = std::hypot(x - c.x, z - c.z) / c.r; if (q > 1.5f) continue; const float w = 1 - lisse((q - .9f) / .6f); if (w > a || s.autre == SM_HERBE_SECHE || s.autre == SM_HERBE) s.autre = uint8_t(guerre ? SM_TERRE : base == SM_TERRE ? SM_BOUE : sable || base == SM_NEIGE ? (sable ? SM_GRAVIER : SM_TERRE) : SM_TERRE), a = std::max(.75f * w, .3f);
                if (c.eau > 0) { if (q <= Plan::FLAQUE) flaque = 2; else if (q < 1) flaque = std::max(flaque, 1); }  // l'eau est restée au fond
            }
            if (guerre && !s.mouille && fin > .5f) s.mouille = uint8_t(110 * lisse((fin - .5f) / .3f) * lisse((.5f - pente) / .3f));
            if (flaque) s.mouille = flaque > 1 ? 255 : 0;  // un bord net
            if (h > .1f && t.genre == Terrain::Volcan && !pres) a = std::max(a, .5f); s.part = uint8_t(255 * std::clamp(a, 0.f, 1.f)); return s;
        };
        auto& F = d->pres; d->sols.resize(F.h.size()); for (int j = 0; j <= FIN; ++j) for (int i = 0; i <= FIN; ++i) { const float a = F.en(std::min(i + 1, FIN), j) - F.en(std::max(i - 1, 0), j), b = F.en(i, std::min(j + 1, FIN)) - F.en(i, std::max(j - 1, 0)); d->sols[size_t(j) * (FIN + 1) + i] = un(F.x0 + i, F.z0 + j, F.en(i, j), .5f * std::hypot(a, b), true); }
        auto& G = d->loin; d->solsLoin.resize(G.h.size()); for (int j = 0; j <= LARGE; ++j) for (int i = 0; i <= LARGE; ++i) { const float a = G.en(std::min(i + 1, LARGE), j) - G.en(std::max(i - 1, 0), j), b = G.en(i, std::min(j + 1, LARGE)) - G.en(i, std::max(j - 1, 0)); auto s = un(G.x0 + i * PAS_LARGE, G.z0 + j * PAS_LARGE, G.en(i, j), std::hypot(a, b) / (2 * PAS_LARGE) * 1.25f, false);
            if (t.genre == Terrain::Montagne && G.en(i, j) > 190) s.sol = SM_NEIGE; d->solsLoin[size_t(j) * (LARGE + 1) + i] = s; }
    }

    // MARK: ce qui pousse
    void pousse() {
        auto& F = d->pres; auto& H = d->pousse; H.n = FIN; H.pas = 1; H.x0 = H.z0 = -.5f * FIN; H.h.resize(F.h.size());
        const bool pre = t.sol < 0 || t.sol == SM_HERBE || t.sol == SM_HERBE_SECHE || t.sol == r.sol; const float couvre = pre ? std::max(r.herbe, t.sol >= 0 && t.sol != r.sol ? .9f : 0.f) : .25f * r.herbe, haute = pre ? r.haute : 0;
        for (int j = 0; j <= FIN; ++j) for (int i = 0; i <= FIN; ++i) {
            const float x = F.x0 + i, z = F.z0 + j, a = F.en(std::min(i + 1, FIN), j) - F.en(std::max(i - 1, 0), j), b = F.en(i, std::min(j + 1, FIN)) - F.en(i, std::max(j - 1, 0)), n = 1 / std::sqrt(1 + .25f * (a * a + b * b)), h = F.en(i, j), u = std::fabs(p.ecart(x, z));
            const float g = .5f + .5f * (.8f * p.b(x / 17, z / 17, 91) + .2f * p.b(x / 4, z / 4, 94)); float w = couvre >= 1 ? 1 : lisse((couvre * 1.2f - .1f - g) / .14f + .5f);
            if (couvre <= 0 || h < (p.eau == SM_MER ? .7f : .04f)) w = 0; if (!p.fosses.empty()) w *= lisse((p.fosse(x, z, 5) - 2.6f) / 1.4f);
            if (!p.trous.empty() && w > 0 && std::fabs(x) < 255 && std::fabs(z) < 255) for (int k : p.parCase[size_t(int((z + 256) / 16) * 32 + int((x + 256) / 16))]) w *= lisse((std::hypot(x - p.trous[size_t(k)].x, z - p.trous[size_t(k)].z) / p.trous[size_t(k)].r - 1.05f) / .3f);
            if (w > .9f && u > 5.5f && std::hypot(x - px, z - pz) > 22) w += lisse((haute - (.5f - .5f * p.b(x / 21, z / 21, 97)) * .95f) / .1f + .5f) * lisse((n - .80f) / .08f) * (haute > 0);
            H.h[size_t(j) * (FIN + 1) + i] = (w + 1.6f) * lisse((n - .775f) / .05f) - 1.6f;
        }
    }

    // MARK: par où l'on va de la butte à la route
    template <class C> std::vector<V3> chemin(P de, P a, C&& prix) {
        constexpr int N = 128; constexpr float M = 4; auto cx = [](float x) { return std::clamp(int((x + 256) / M), 0, N - 1); }; const int A = cx(de[1]) * N + cx(de[0]), B = cx(a[1]) * N + cx(a[0]); auto c = [&](int k) { return P{-256 + (k % N + .5f) * M, -256 + (k / N + .5f) * M}; };
        std::vector<float> g(N * N, 1e9f); std::vector<int> d_(N * N, -1); std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> q; g[size_t(A)] = 0; q.push({0, A});
        while (!q.empty()) {
            const auto [w, k] = q.top(); q.pop(); if (w > g[size_t(k)]) continue; if (k == B) break; const P o = c(k);
            for (int dj = -1; dj <= 1; ++dj) for (int di = -1; di <= 1; ++di) if (di || dj) {
                const int i = k % N + di, j = k / N + dj; if (i < 1 || j < 1 || i >= N - 1 || j >= N - 1) continue; const int m = j * N + i; const P e = c(m); if (std::max(std::fabs(e[0]), std::fabs(e[1])) > D) continue; const float L = M * std::hypot(di, dj);
                float cout = 0, h = sol(o[0], o[1]); for (int s = 1; s <= 4; ++s) { const float f = s * .25f, y = sol(o[0] + f * (e[0] - o[0]), o[1] + f * (e[1] - o[1])), q_ = std::fabs(y - h) / (.25f * L); cout += .25f * (1 + 3 * q_ * q_ + (q_ > .85f ? 60 : 0) + (y < -.9f || (y < 0 && p.eau == SM_LAVE) ? 200 : y < 0 ? 5 : 0)); h = y; }
                if (!p.fosses.empty() && p.fosse(e[0], e[1], 4) < 3) cout += 14; cout = w + L * cout * prix(e[0], e[1]); if (cout < g[size_t(m)]) g[size_t(m)] = cout, d_[size_t(m)] = k, q.push({cout, m});
            }
        }
        std::vector<P> l; for (int k = B; k >= 0; k = d_[size_t(k)]) l.push_back(c(k)); std::reverse(l.begin(), l.end()); l.front() = de; l.back() = a;
        for (int tour = 0; tour < 3; ++tour) for (size_t i = 1; i + 1 < l.size(); ++i) { const P m{.5f * l[i][0] + .25f * (l[i - 1][0] + l[i + 1][0]), .5f * l[i][1] + .25f * (l[i - 1][1] + l[i + 1][1])}; if (raide(m[0], m[1]) < .8f && (p.fosses.empty() || p.fosse(m[0], m[1], 4) > 2.5f)) l[i] = m; }
        std::vector<V3> v3; float reste = 0; for (size_t i = 0; i + 1 < l.size(); ++i) { const float L = std::hypot(l[i + 1][0] - l[i][0], l[i + 1][1] - l[i][1]); for (; reste < L; reste += 2) { const float f = reste / L, x = l[i][0] + f * (l[i + 1][0] - l[i][0]), z = l[i][1] + f * (l[i + 1][1] - l[i][1]); v3.push_back({x, sol(x, z), z}); } reste -= L; }
        v3.push_back({a[0], sol(a[0], a[1]), a[1]}); return v3;
    }
    void sentiers() {
        const float K = std::min(1.f, D / 234); auto route = [&](float dx) { const float x = std::clamp(px + dx * K, -.86f * D, .86f * D); return P{x, smRoute(x, p.route) + 4}; }; const P o{px, pz + 1};
        auto bosse = [&](float x, float z) { return sol(x, z) - .25f * (sol(x + 24, z) + sol(x - 24, z) + sol(x, z + 24) + sol(x, z - 24)); };
        v->sentiers_[0] = chemin(o, route(-62), [&](float x, float) { return x > px + 6 ? 1.6f : 1.f; }); v->sentiers_[1] = chemin(o, route(62), [&](float x, float) { return x < px - 6 ? 1.6f : 1.f; });
        v->approches_[Vallee::CRETE] = chemin(o, route(118), [&](float x, float z) { return std::clamp(std::exp(-.35f * bosse(x, z)), .25f, 4.f); });
        v->approches_[Vallee::RAVIN] = chemin(o, route(-124), [&](float x, float z) { return std::clamp(std::exp(.35f * bosse(x, z)), .25f, 4.f); });
        v->approches_[Vallee::HERBES] = chemin(o, route(34), [&](float x, float z) { return d->pousse.hauteur(x, z) > 1.4f ? .3f : 1.f; });
        for (auto& s : v->sentiers_) for (auto& q : s) passages.push_back({q[0], q[2]});
        auto& H = d->pousse; if (r.herbe > 0) for (auto& s : v->sentiers_) for (auto& q : s) for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) {  // l'herbe y est foulée
            const int a = int(q[0] + 256.5f) + i, b = int(q[2] + 256.5f) + j; if (a < 0 || b < 0 || a > FIN || b > FIN) continue; const float e = std::hypot(H.x0 + a - q[0], H.z0 + b - q[2]); float& w = H.h[size_t(b) * (FIN + 1) + a]; w = std::min(w, .1f + 1.9f * lisse((e - .5f) / 1.4f)); }
    }

    // MARK: poser
    const std::vector<Forme>& forme(std::string_view id) {
        for (auto& [n, l] : formes) if (n == id) return l; std::vector<Forme> l; const Famille* f = famille(id);
        if (f) for (int k = 1; k <= f->n; ++k) if (auto* a = type ? type(std::string(id) + "-" + std::to_string(k)) : nullptr) l.push_back({d->ajouter(*a), 1});
        if (f && l.empty()) {
            const bool pierre = f->genre == "rocher" && id != "eboulis" && id != "galets", arbre = f->genre == "arbre" && id != "brise" && id != "mort"; const sm::Actif* a = type && (pierre || arbre) ? type(pierre ? "rocher" : "arbre") : nullptr;
            if (a) { float h = .1f; for (auto& m : a->morceaux) for (auto& q : m.coque) h = std::max(h, q[1]); l.push_back({d->ajouter(*a), f->h / h}); }
            else for (int k = 1; k <= std::min(f->n, 3); ++k) { Formes g; g.matiere = int(d->matieres.size()); g.faire(*f, k); d->matieres.push_back(Formes::de(f->matiere)); if (f->genre == "arbre" || id == "maison") d->matieres.push_back(Formes::de(f->genre == "arbre" ? "feuilles" : "bois")); d->modeles.push_back({"", std::move(g.l)}); l.push_back({int(d->modeles.size()) - 1, 1}); }
        }
        formes.push_back({std::string(id), std::move(l)}); return formes.back().second;
    }
    static int kase(float v) { return std::clamp(int((v + 256) / 8), 0, 63); }
    bool vide(float x, float z, float e) const { for (int j = kase(z - e - 5); j <= kase(z + e + 5); ++j) for (int i = kase(x - e - 5); i <= kase(x + e + 5); ++i) for (auto& q : pris[size_t(j * 64 + i)]) if (std::hypot(q[0] - x, q[1] - z) < e + q[2]) return false; return true; }
    static Q tourne(float lacet, float penche) { const float a = std::sin(lacet / 2), b = std::cos(lacet / 2), c = std::sin(penche / 2), e = std::cos(penche / 2); return {a * c, a * e, b * c, b * e}; }
    // `hors` : ce que cette chose laisse libre. y : NAN, posée sur la terre.
    void poser(std::string_view id, float x, float z, float lacet, float ech = 1, float enfonce = 0, float y = NAN, bool suit = false) {
        auto& l = forme(id); if (l.empty() || int(d->objets.size()) >= OBJETS_MAX) return; const Famille& f = *famille(id); const Forme m = l[size_t(des.un() * float(l.size()))]; float penche = 0; const float c = std::cos(lacet), s = std::sin(lacet), a = .5f * f.l * ech, b = .5f * f.p * ech;
        if (y != y) {
            if (suit) { const float h0 = sol(x - .9f * a * c, z + .9f * a * s), h1 = sol(x + .9f * a * c, z - .9f * a * s); penche = std::clamp(std::atan2(h1 - h0, 1.8f * a), -.6f, .6f); y = .5f * (h0 + h1); }
            else { const float k = f.genre == "arbre" ? .08f : .62f; y = sol(x, z); for (int q = 0; q < 4; ++q) { const float u = (q & 1 ? k : -k) * a, w = (q & 2 ? k : -k) * b; y = std::min(y, sol(x + u * c + w * s, z - u * s + w * c)); } }
        }
        d->objets.push_back({m.modele, {{x, y - enfonce * ech, z}, tourne(lacet, penche)}, ech * m.echelle}); pris[size_t(kase(z) * 64 + kase(x))].push_back({x, z, f.genre == "arbre" ? .7f * ech : .5f * std::max(f.l, f.p) * ech * .8f});
        if (f.abri && f.genre != "arbre") couverts.push_back({x, z, .5f * std::max(f.l, f.p) * ech, f.h * ech});
    }
    // Peut-on poser ici quelque chose de ce rayon ? `haut` : ce qu'il cacherait de la route au tireur.
    bool bon(float x, float z, float e, float pente, float haut = 0, bool eau = false) {
        if (std::fabs(x) > 250 || std::fabs(z) > 250 || std::hypot(x - px, z - pz) < 5.5f + e || std::fabs(p.ecart(x, z)) < p.route.demi + 1.7f + e) return false; const float h = sol(x, z); if (!eau && h < .05f && (p.eau != SM_SEC || h < 0)) return false;
        if (raide(x, z) > pente || (!p.fosses.empty() && p.fosse(x, z, 5 + e) < 2.2f + e) || !vide(x, z, e)) return false; for (auto& q : passages) if (std::fabs(q[0] - x) < e + 1.1f && std::fabs(q[1] - z) < e + 1.1f) return false;
        if (haut > 0) { const float zr = guerre ? -60.f : smRoute(x, p.route); if (z < pz && z > zr) { const float f = (pz - z) / (pz - zr), vers = px + (x - px) / std::max(f, .05f); if (std::fabs(vers - px) < 105 && h + haut > (ici + OEIL) * (1 - f) + 1.2f && des.un() > (std::hypot(x - px, z - pz) < 40 ? 0 : t.genre == Terrain::Foret ? .30f : t.genre == Terrain::Neige ? .12f : .06f)) return false; } }
        return true;
    }
    std::string_view choix(const std::string_view (&l)[4]) { int n = 0; while (n < 4 && !l[n].empty()) ++n; if (!n) return {}; const float u = des.un(); return l[std::min(n - 1, int(u * std::sqrt(u) * n))]; }
    void nommer(const char* mot, float x, float z, float rayon) { v->endroits_.push_back({mot, {x, sol(x, z), z}, rayon}); }

    void tranchees() {
        for (auto& f : p.fosses) {
            Vallee::Tranchee T; T.face = {f.face[0], 0, f.face[1]}; T.large = 2 * Plan::DEMI; float s = 0; const bool boyau = f.face[0] != 0; int pas = 0;
            for (size_t i = 0; i + 1 < f.l.size(); ++i) {
                const P a = f.l[i], b = f.l[i + 1]; const float L = std::hypot(b[0] - a[0], b[1] - a[1]), ux = (b[0] - a[0]) / L, uz = (b[1] - a[1]) / L, nx = -uz, nz = ux;
                for (; s < L; s += 2, ++pas) {
                    const float x = a[0] + ux * s, z = a[1] + uz * s, y = p.hauteur(x, z), creux = p.terre(x, z) - y; T.fond.push_back({x, y, z}); if (creux < 1.2f || s < .9f || s > L - .9f) continue;
                    auto sort = [&](float cote) { for (auto& r_ : p.rampes) if (const float u = (r_.x - x) * ux + (r_.z - z) * uz; std::fabs(u) < 1.9f && std::fabs((r_.x - x) * nx + (r_.z - z) * nz) < 2 && (r_.dx * nx + r_.dz * nz) * cote > 0) return true; return false; };
                    const float lac = std::atan2(-uz, ux); if (des.un() < .62f) poser("caillebotis", x, z, lac, 1, 0, y + .01f);
                    for (float c : {-1.f, 1.f}) { const bool avant = c * (nx * f.face[0] + nz * f.face[1]) > 0; if (sort(c)) continue;
                        const float e = Plan::DEMI + .06f, X = x + c * nx * e, Z = z + c * nz * e, dos = std::atan2(-c * nx, -c * nz); if (!boyau && des.un() < (f.front ? .8f : .5f)) poser("planches", X, Z, dos, 1, 0, y - .03f);
                        if (f.front && avant) {
                            if (pas % 5 == 2 && des.un() < .5f) poser("echelle", x + c * nx * (Plan::DEMI - .22f), z + c * nz * (Plan::DEMI - .22f), dos, 1, 0, y + Plan::MARCHE - .4f);
                            const float g = Plan::DEMI + Plan::RECUL + Plan::PAROI + .5f; if (des.un() < sacs_) poser("sacs-mur", x + c * nx * g, z + c * nz * g, dos, 1, 0, p.terre(x + c * nx * g, z + c * nz * g) - .74f);
                            if (pas % 3 == 0 && v->abris_.size() < 70) { const float q = .5f; const V3 o{x + c * nx * q, 0, z + c * nz * q}; v->abris_.push_back({{o[0], sol(o[0], o[2]), o[2]}, {f.face[0], 0, f.face[1]}, 1.4f}); }
                        } }
                    if (!f.front && !boyau && pas % 5 == 0) poser("etai", x, z, lac + 1.5708f, 1, 0, y - .05f);
                }
                s -= L;
            }
            for (auto& q : p.rampes) if (p.ligne(f.l, q.x, q.z) < .3f && (q.dx * f.face[0] + q.dz * f.face[1]) != 0) T.sorties.push_back({V3{q.x, sol(q.x, q.z), q.z}, V3{q.x + 3.4f * q.dx, sol(q.x + 3.4f * q.dx, q.z + 3.4f * q.dz), q.z + 3.4f * q.dz}});
            v->tranchees_.push_back(std::move(T));
        }
    }
    float sacs_ = 0;

    void guerreEtBati() {
        const float zr = smRoute(px, p.route); int sacs = 0; for (auto& [n, z] : p.demandes(Terrain::Sacs, {0, 0, 0, 0})) sacs += n;
        float longue = 0; for (auto& f : p.fosses) if (f.front) for (size_t i = 0; i + 1 < f.l.size(); ++i) longue += std::hypot(f.l[i + 1][0] - f.l[i][0], f.l[i + 1][1] - f.l[i][1]); sacs_ = longue > 0 ? std::clamp((guerre ? 6.f * sacs : .5f * sacs) / longue * 2, guerre ? .15f : 0.f, .85f) : 0;
        tranchees();
        // Les abris bétonnés d'abord : ce sont les plus gros.
        for (auto& [n, z] : p.demandes(Terrain::Bunker, guerre ? Plan::Zone{0, -56 * D / 234, 100, 9} : Plan::Zone{0, 0, 120, 0, true})) for (int k = 0, e = 0; k < n && e < 400; ++e) {
            P q = p.tirer(z, des); if (guerre && z.x == 0 && z.rx == 100) q[0] = (k + .5f - .5f * n) * 180 / n + des.entre(-14, 14); if (!bon(q[0], q[1], 4.2f, .5f)) continue; const float vx = px - q[0], vz = (guerre ? 60 : pz) - q[1]; poser("bunker", q[0], q[1], std::atan2(guerre ? .25f * vx : vx, vz), 1, .45f); nommer("bunker", q[0], q[1], 6); ++k;
        }
        if (t.genre == Terrain::Village) village(); else for (auto& [n, z] : p.demandes(Terrain::Ruine, guerre ? Plan::Zone{0, 10, .85f * D, 120 * D / 234} : Plan::Zone{0, zr, 150 * D / 234, 60})) for (int k = 0, e = 0; k < n && e < 60 * n; ++e) {
            const P q = p.tirer(z, des); if (!bon(q[0], q[1], 3.6f, .42f, 4) || (guerre && z.rx > .8f * D && std::fabs(q[0] - px) < 20 && q[1] < pz && q[1] > pz - 55)) continue; const float a = des.entre(0, 6.28f); poser("ruine-coin", q[0], q[1], a, 1, .25f); nommer("ruine", q[0], q[1], 7); ++k;
            for (int i = 0; i < 5; ++i) { const float w = a + 1.57f * (i % 4) + des.entre(-.2f, .2f), g = des.entre(5, 8), x = q[0] + g * std::cos(w), y = q[1] - g * std::sin(w); if (bon(x, y, i % 2 ? 1.7f : 2.4f, .45f, 3)) poser(i % 2 ? "gravats" : "ruine-mur", x, y, w + (i % 2 ? 0 : 1.57f), 1, .2f); }
        }
        for (auto& [n, z] : p.demandes(Terrain::Epave, guerre ? Plan::Zone{0, 8, 130 * D / 234, 40} : Plan::Zone{0, 0, 140 * D / 234, 0, true})) for (int k = 0, e = 0; k < n && e < 200 * (n + 1); ++e) {
            const P q = p.tirer(z, des); if (!bon(q[0], q[1], 2.6f, .4f)) continue; poser(!guerre ? "epave" : k % 3 == 0 ? "char" : k % 3 == 1 ? "canon" : "charrette", q[0], q[1], des.entre(0, 6.28f), 1, .12f); nommer("epave", q[0], q[1], 5); ++k;
        }
        barbeles(); murets();
        if (sacs && !guerre) for (auto& [n, z] : p.demandes(Terrain::Sacs, Plan::Zone{0, 0, 130 * D / 234, 0, true})) for (int k = 0, e = 0; k < n && e < 60 * n; ++e) {  // de petites positions : un arc, un tas, des caisses
            const P q = p.tirer(z, des); if (!bon(q[0], q[1], 1.9f, .45f)) continue; const float a = std::atan2(px - q[0], pz - q[1]) + des.entre(-.5f, .5f); poser(k % 3 == 0 ? "sacs-nid" : k % 3 == 1 ? "sacs-coin" : "sacs-mur", q[0], q[1], a, 1, .06f); ++k;
        }
        if (guerre) {
            for (int k = 0, e = 0; k < sacs && e < 900; ++e) { const float x = des.entre(-.6f, .6f) * D, z = (des.un() < .5f ? des.entre(66, 98) : des.entre(-96, -44)) * D / 234; if (!bon(x, z, 1.8f, .45f)) continue; const bool ami = z > 0; poser(k % 4 == 0 ? "sacs-nid" : k % 4 == 1 ? "sacs-tas" : k % 4 == 2 ? "munitions" : "obus", x, z, (ami ? 3.14f : 0) + des.entre(-.4f, .4f), 1, .05f); ++k; }
            // Un petit cimetière derrière les lignes ; une ligne de téléphone abattue par endroits.
            const float cx = .30f * D, cz = std::min(118.f, .5f * D); for (int j = 0; j < 4; ++j) for (int i = 0; i < 7; ++i) if (const float x = cx + 1.9f * i + des.entre(-.2f, .2f), z = cz + 2.7f * j + des.entre(-.2f, .2f); des.un() < .85f && bon(x, z, .4f, .5f)) poser("croix", x, z, 3.14f + des.entre(-.15f, .15f), 1, .1f);
            for (float x = -.85f * D; x < .85f * D; x += 27) if (const float z = 101 * D / 234 + 4 * p.o(x / 60, 1.5f, 66); bon(x, z, .6f, .6f, 5)) poser("poteau", x, z, 1.57f + des.entre(-.2f, .2f), 1, .3f);
        }
        for (auto& [n, z] : p.demandes(Terrain::Pont, {0, 0, 0, 0})) for (int k = 0; k < n; ++k) for (auto& c : p.cours) if (c.l.size() > 4) {  // là où un sentier passe l'eau, sinon au plus près de la butte
            P q{}; const float x = z.rx > 0 ? z.x : px + 70 * (k - .5f * (n - 1)); float m = 1e9f; size_t s = 1; for (size_t i = 1; i + 1 < c.l.size(); ++i) if (const float e = std::fabs(c.l[i][0] - x); e < m) m = e, s = i, q = c.l[i]; const float a = std::atan2(-(c.l[s + 1][1] - c.l[s - 1][1]), c.l[s + 1][0] - c.l[s - 1][0]) + 1.5708f, ech = std::max(1.f, (2 * c.demi + 3.5f) / 9); poser("pont", q[0], q[1], a, ech, 0, .12f); nommer("pont", q[0], q[1], 4); break;
        }
    }
    void barbeles() {
        for (auto& [n, z] : p.demandes(Terrain::Barbeles, {0, 0, 0, 0})) {
            // Trois rangs serrés devant chaque tranchée qui tire, coupés ensemble par endroits pour qu'on passe ; sans tranchée, en travers du terrain.
            int k = 0; std::vector<std::vector<std::array<float, 3>>> rangs; auto ligne = [&](float x0, float x1, auto&& zed) { std::vector<std::array<float, 3>> l; for (float x = x0; x < x1; x += 2.9f) { if (const float s = x / 31 + .3f * p.o(x / 40, 2.5f, 68); s - std::floor(s) < .15f) continue; const float a = zed(x - 1.4f), b = zed(x + 1.4f); l.push_back({x, .5f * (a + b), std::atan2(a - b, 2.8f)}); } rangs.push_back(std::move(l)); };
            if (z.rx == 0 && !p.fosses.empty()) { for (float e : {9.f, 10.7f, 12.4f}) for (auto& f : p.fosses) if (f.front) { const float zc = .5f * (f.z0 + f.z1); ligne(f.x0 - 3, f.x1 + 3, [&, e](float x) { return zc + f.face[1] * (e + 1.6f * p.o(x / 19, zc / 9, 67)); }); } }
            else { const Plan::Zone q = z.rx > 0 && !z.bord ? z : Plan::Zone{px, pz - 40, 60, 0}; for (float e : {0.f, 1.7f, 3.4f}) ligne(q.x - q.rx, q.x + q.rx, [&, e](float x) { return q.z - e + 2.2f * p.o(x / 19, .5f, 67); }); }
            for (size_t i = 0; k < n; ++i) { bool reste = false; for (auto& l : rangs) if (i < l.size() && k < n) { reste = true; auto& q = l[i]; bool libre = true; for (auto& s : passages) libre = libre && (std::fabs(s[0] - q[0]) > 2.5f || std::fabs(s[1] - q[1]) > 1.6f); if (libre && bon(q[0], q[1], .35f, 1.3f)) { poser(des.un() < .86f ? "barbeles" : des.un() < .6f ? "ribard" : "cheval-frise", q[0], q[1], q[2], 1, .04f, NAN, true); if (k % 6 == 0) nommer("barbeles", q[0], q[1] + (q[1] > 0 ? 4 : -4), 3); ++k; } } if (!reste) break; }
        }
    }
    void murets() {
        for (auto& [n, z] : p.demandes(Terrain::Muret, {0, smRoute(0, p.route), 170 * D / 234, 85})) for (int k = 0, e = 0; k < n && e < 40 * n; ++e) {  // des bouts de mur de champ, bout à bout, avec leurs brèches
            const P o = p.tirer(z, des); float a = p.ecart(o[0], o[1]) > 12 || p.ecart(o[0], o[1]) < -12 ? des.entre(-.5f, .5f) + (des.un() < .4f ? 1.57f : 0) : std::atan2(-smRoutePente(o[0], p.route), 1.f), x = o[0], y = o[1]; const char* f = des.un() < .72f ? "muret" : "cloture"; const int m = 3 + int(4 * des.un());
            for (int i = 0; i < m && k < n; ++i) { if (bon(x, y, .9f, .6f) || (i && std::hypot(x - px, y - pz) > 8 && std::fabs(p.ecart(x, y)) > 5 && sol(x, y) > .05f && raide(x, y) < .6f)) { poser(f, x, y, a, 1, .06f, NAN, true); ++k; } else break; a += des.entre(-.12f, .12f); x += 2.95f * std::cos(a); y -= 2.95f * std::sin(a); }
        }
    }
    void village() {
        for (auto& [n, z] : p.demandes(Terrain::Ruine, {0, 0, 0, 0})) for (int k = 0, e = 0; k < n && e < 90 * n; ++e) {
            const bool la = z.rx > 0 && !z.bord; const P o = la ? p.tirer(z, des) : P{des.entre(-1, 1) * (28 + 7.f * n) * D / 234, 0}; const float cote = des.un() < .5f ? -1.f : 1.f, x = o[0], y = la ? o[1] : smRoute(x, p.route) + cote * (des.un() < .62f ? des.entre(9.5f, 12) : des.entre(22, 32)); if (!bon(x, y, 4.6f, .5f)) continue;
            const float face = y > smRoute(x, p.route) ? 3.1416f : 0; poser("maison", x, y, face + std::atan(smRoutePente(x, p.route)) * -1 + des.entre(-.12f, .12f), 1, .05f); nommer("village", x + 6, y, 3); nommer("ruine", x + 6, y, 3); ++k; if (des.un() < .3f && bon(x + 6.5f, y, 1.8f, .4f)) poser("charrette", x + 6.5f, y, des.entre(0, 6.28f));
        }
    }

    void nature() {
        const float aire = (D / 234) * (D / 234); auto touffe = [&](float x, float z, int k, float m) { return .5f + .5f * p.b(x / m, z / m, k); };
        auto taille = [&](float a, float b) { const float u = des.un(); return a + (b - a) * u * u; };
        // Les bosquets demandés, puis le reste.
        for (auto& [n, z] : p.demandes(Terrain::Bosquet, {0, 0, .85f * D, .85f * D})) for (int k = 0, e = 0; k < n && e < 60 * n; ++e) { const P q = p.tirer(z, des); if (std::hypot(q[0] - px, q[1] - pz) < 26 || std::fabs(p.ecart(q[0], q[1])) < 17 || sol(q[0], q[1]) < .1f) continue; const float R = des.entre(12, 19); for (int i = 0; i < 26; ++i) { const float a = 2.4f * i + k, g = R * std::sqrt((i + .5f) / 26), x = q[0] + g * std::cos(a) + des.entre(-1, 1), y = q[1] + g * std::sin(a) + des.entre(-1, 1); if (bon(x, y, 1.1f, .85f, 6)) poser(arbre(), x, y, des.entre(0, 6.28f), des.entre(.8f, 1.25f), .12f); } nommer("foret", q[0], q[1], .7f * R); ++k; }
        const float qa = t.arbres.quantite < 0 ? r.qArbres : t.arbres.quantite, qr = t.rochers.quantite < 0 ? r.qRochers : t.rochers.quantite; const bool dense = t.genre == Terrain::Foret || t.genre == Terrain::Neige; int m = int(r.nArbres * qa * aire);
        for (int k = 0, e = 0; k < m && e < 14 * m; ++e) { const float x = des.entre(-246, 246), z = des.entre(-246, 246), g = touffe(x, z, 101, 34); if (g < (dense ? .30f : .50f) + .2f * des.un() - .15f * qa) continue; if (!bon(x, z, dense ? 1.3f : 1.8f, guerre ? .7f : .85f, guerre ? 2.4f : 7)) continue; poser(arbre(), x, z, des.entre(0, 6.28f), des.entre(.75f, 1.3f), .12f); if (dense && k % 60 == 0) nommer("foret", x + 2, z, 6); ++k; }
        m = int(r.nRochers * qr * aire); for (int k = 0, e = 0; k < m && e < 14 * m; ++e) {
            const float x = des.entre(-240, 240), z = des.entre(-240, 240); if (touffe(x, z, 107, 21) < .40f + .25f * des.un()) continue; const std::string_view f = t.rochers.genre.empty() ? choix(r.rochers) : std::string_view(t.rochers.genre); if (f.empty()) break; const Famille& q = *famille(f); const float g = taille(.45f, q.h > 3 ? 1.25f : 2.1f), l = .42f * q.l * g; if (!bon(x, z, l, 1.1f, q.h * g > 1.4f ? q.h * g : 0)) continue; poser(f, x, z, des.entre(0, 6.28f), g, .1f * q.h); ++k;
        }
        for (auto& [n, z] : p.demandes(Terrain::Souche, {0, 0, .94f * D, .94f * D})) for (int k = 0, e = 0; k < n && e < 30 * n; ++e) { const P q = p.tirer(z, des); if (bon(q[0], q[1], .7f, .7f)) poser("souche", q[0], q[1], des.entre(0, 6.28f), des.entre(.7f, 1.25f), .05f), ++k; }
        m = int(r.nPlantes * aire); for (int k = 0, e = 0; k < m && e < 16 * m; ++e) {
            const std::string_view f = choix(r.plantes); const float x = des.entre(-238, 238), z = des.entre(-238, 238), h = sol(x, z); const bool eau = f == "roseau" || f == "nenuphar"; if (eau ? (f == "nenuphar" ? h > -.15f || h < -.9f : h > .25f || h < -.55f) : touffe(x, z, 113, 15) < .34f + .3f * des.un()) continue;
            if (!bon(x, z, f == "couche" ? 2.f : .6f, .85f, 0, eau)) continue; poser(f, x, z, des.entre(0, 6.28f), des.entre(.7f, 1.3f), .05f, f == "nenuphar" ? .02f : NAN, f == "couche"); ++k;
        }
    }
    std::string_view arbre() { return t.arbres.genre.empty() ? choix(r.arbres) : std::string_view(t.arbres.genre); }
    std::string_view rempart() { if (guerre) return "sacs-mur"; if (t.genre == Terrain::Village || t.genre == Terrain::Prairie) return "muret"; for (int k = 0; k < 6; ++k) if (const auto f = choix(r.rochers); !f.empty()) if (auto* q = famille(f); q && q->abri && q->h > 1.25f && q->h < 5) return f; return t.genre == Terrain::Volcan ? "lave" : t.genre == Terrain::Neige ? "enneige" : "bloc"; }

    // De quoi se cacher : tous les treize pas au bord des sentiers, et le long de la route.
    std::vector<V3> derriere;
    void couvrir() {
        for (int c = 0; c < 2; ++c) { const auto s = v->sentiers_[c]; for (size_t i = 7, n = 0; i + 4 < s.size(); i += 6, ++n) {
            const float dx = s[i + 1][0] - s[i - 1][0], dz = s[i + 1][2] - s[i - 1][2], l = std::max(std::hypot(dx, dz), .01f); const auto f = guerre && n % 3 == 1 ? std::string_view("ruine-mur") : rempart(); const Famille& q = *famille(f); const float e = q.genre == "rocher" ? std::max(1.8f / q.h, q.h > 2.5f ? .5f : 1.15f) : 1; bool mis = false;
            for (float cote : {n % 2 ? 1.f : -1.f, n % 2 ? -1.f : 1.f}) if (!mis) { const float w = .5f * q.l * e + 1.15f, x = s[i][0] - dz / l * cote * w, z = s[i][2] + dx / l * cote * w; if (std::fabs(p.ecart(x, z)) < 6 || std::hypot(x - px, z - pz) < 13 || (std::hypot(x - px, z - pz) < 45 && z < pz && std::fabs(x - px) < .55f * (pz - z)) || sol(x, z) < .05f || raide(x, z) > .85f || (!p.fosses.empty() && p.fosse(x, z, 6) < 3.4f) || !vide(x, z, .7f)) continue;
                poser(f, x, z, std::atan2(px - x, pz - z), e, q.genre == "rocher" ? .1f : .04f); derriere.push_back({x + (px - x) / std::hypot(px - x, pz - z) * (.5f * q.p * e + .5f), 0, z + (pz - z) / std::hypot(px - x, pz - z) * (.5f * q.p * e + .5f)}); mis = true;
            }
        }}
        int n = 0; for (float x = -.88f * D; x < .88f * D; x += des.entre(8, 20), ++n) for (int essai = 0; essai < 5; ++essai) {
            const float u = (n % 2 ? 1 : -1) * des.entre(6.6f, 9), k = smRoutePente(x, p.route), l = std::sqrt(1 + k * k), X = x - k * u / l, Z = smRoute(x, p.route) + u / l; const auto f = n % 5 == 3 && guerre ? std::string_view("gravats") : rempart(); const Famille& q = *famille(f); const float e = q.genre == "rocher" ? des.entre(1, 1.5f) * (q.h > 2.5f ? 2 / q.h : std::max(1.f, 1.3f / q.h)) : 1;
            if (sol(X, Z) < 0 || raide(X, Z) > .7f || !vide(X, Z, .4f * q.l * e)) continue; poser(f, X, Z, std::atan2(px - X, pz - Z), e, q.genre == "rocher" ? .08f : .03f); break;
        }
    }

    void abris() {
        const V3 o = v->poste_;
        for (auto& c : derriere) { int moins = 99; V3 ou = c; for (float g : {0.f, .7f, 1.4f, 2.1f}) for (int k = 0; k < (g > 0 ? 8 : 1) && moins; ++k) {
            float x = c[0] + g * std::cos(k * .785f), z = c[2] + g * std::sin(k * .785f); const float x0 = x, z0 = z, y = d->hauteur(x, z); if (raide(x, z) > 1 || !d->degager(x, z, y + .45f, y + 1.3f, .3f) || x != x0 || z != z0 || d->appui(x, z, y + .45f, .1f) > y + .1f) continue;
            int vu = 0; for (float a = -36; a <= 36; a += 12) vu += d->voit({x + a, d->hauteur(x + a, smRoute(x + a, p.route)) + 1.6f, smRoute(x + a, p.route)}, {x, y + 1, z}); if (vu < moins) moins = vu, ou = {x, y, z}; } if (moins < 99) v->planques_.push_back(ou); }
        // Où se tenir face au tireur : derrière ce qui est posé, en commençant par la route.
        std::sort(couverts.begin(), couverts.end(), [&](auto& a, auto& b) { return std::fabs(p.ecart(a[0], a[1])) < std::fabs(p.ecart(b[0], b[1])); });
        for (auto& c : couverts) {
            if (int(v->abris_.size()) >= ABRIS_MAX) break; const float dx = o[0] - c[0], dz = o[2] - c[1], l = std::hypot(dx, dz); if (l < 28 || std::max(std::fabs(c[0]), std::fabs(c[1])) > D - 4) continue; const V3 dos{dx / l, 0, dz / l};
            for (float s = .3f; s < c[2] + 2.2f; s += .2f) {
                float x = c[0] - dos[0] * s, z = c[1] - dos[2] * s; const float x0 = x, z0 = z, y = d->hauteur(x, z); if (y < 0 || raide(x, z) > .9f || !d->degager(x, z, y + .3f, y + 1.2f, .34f) || x != x0 || z != z0 || d->appui(x, z, y + .45f, .1f) > y + .1f) continue;
                auto cache = [&](float h) { for (float w : {-.22f, 0.f, .22f}) if (d->voit(o, {x - dos[2] * w, y + h, z + dos[0] * w})) return false; return true; }; if (!cache(.7f)) continue; float h = .7f; while (h < 2.3f && cache(h + .1f)) h += .1f;
                bool loin = true; for (auto& a : v->abris_) loin = loin && std::hypot(a.p[0] - x, a.p[2] - z) > 1.1f; if (loin) v->abris_.push_back({{x, y, z}, dos, h}); break;
            }
        }
        // Les trous d'obus : on s'y couche contre le bord qui regarde le tireur.
        for (auto& c : p.trous) if (c.prof > .95f && int(v->abris_.size()) < ABRIS_MAX) { const float dx = o[0] - c.x, dz = o[2] - c.z, l = std::hypot(dx, dz), x = c.x + dx / l * .35f * c.r, z = c.z + dz / l * .35f * c.r, y = d->hauteur(x, z); if (l < 28 || std::max(std::fabs(x), std::fabs(z)) > D - 4 || d->voit(o, {x, y + .7f, z})) continue; float h = .7f; while (h < 1.8f && !d->voit(o, {x, y + h + .1f, z})) h += .1f; v->abris_.push_back({{x, y, z}, {dx / l, 0, dz / l}, h}); }
    }

    std::shared_ptr<const Vallee> batir() {
        relief(); v->fabrique = true; v->demi = D; v->poste_ = {px, ici + OEIL, pz}; d->couche = {px, ici, pz}; d->eau = p.eau; d->route = p.route; for (auto& e : t.elements) if (e.quoi == Terrain::Route && e.nombre == 0) d->route.demi = 0;
        sols(); pousse(); sentiers();
        const std::string_view f = t.arbres.genre.empty() ? r.arbres[0] : std::string_view(t.arbres.genre);  // au loin, l'arbre d'ici
        d->bois.famille = std::string(f); d->bois.part = std::clamp(r.bois * (t.arbres.quantite < 0 ? 1 : t.arbres.quantite / std::max(r.qArbres, .1f)), 0.f, 1.f);
        guerreEtBati(); couvrir(); nature(); d->fixer(); abris();
        for (float x = -200; x <= 200.01f; x += 4) v->route_.push_back({x, 0, smRoute(x, p.route)});
        for (auto& c : p.trous) if (c.prof > (guerre ? 1.4f : .7f)) nommer("cratere", c.x, c.z, .4f * c.r);
        for (auto& c : p.cours) for (size_t i = 1; i + 1 < c.l.size() || i == 1; i += 3) { const P q = c.l[i]; if (std::max(std::fabs(q[0]), std::fabs(q[1])) < D - 8) { const float w = c.demi + 3; nommer("eau", q[0], q[1] + w, 1.5f); if (c.l.size() > 2) nommer("riviere", q[0], q[1] + w, 1.5f); } }
        if (p.eau == SM_MER || p.eau == SM_MARAIS) for (int k = 0; k < 400; ++k) { const float x = des.entre(-.9f, .9f) * D, z = des.entre(-.9f, .9f) * D; if (const float h = sol(x, z); h > -.25f && h < .3f) nommer("eau", x, z, 1); }
        v->decor = d; std::erase_if(v->endroits_, [&](auto& e) { return !v->dedans(e.p); }); return v;
    }
};
}  // namespace

std::shared_ptr<const Vallee> lieu(const Terrain& t, const std::function<const sm::Actif*(const std::string&)>& type) {
    if (!t.dit || (t.genre == Terrain::Vallee && t.elements.empty() && t.sol < 0 && t.eau <= 0 && t.rochers.genre.empty() && t.rochers.quantite < 0 && t.arbres.genre.empty() && t.arbres.quantite < 0)) return vallee(type ? type("rocher") : nullptr, type ? type("arbre") : nullptr);
    return Chantier(t, type).batir();
}
}  // namespace ep
