// Où passent la route, l'eau, les tranchées, les trous et les falaises, et d'où l'on tire.
#include "Plan.hpp"
#include "Recettes.hpp"

namespace ep {
Plan::Zone Plan::zone(const Terrain::Ou& o, float e, Zone d) const {
    const float px = poste[0], pz = poste[2], zr = smRoute(px, route); auto r = [&](float v) { return e > 0 ? e : v; }; const std::string& m = o.mot;
    if (m == "point") return {std::clamp(px + o.x, -demi(), demi()), std::clamp(pz + o.z, -demi(), demi()), r(16), r(16)};
    if (m == "autour") return {px, pz - 8, r(46), r(46)};
    if (m == "devant") return {px, pz + .45f * (zr - pz), r(48), r(34)};
    if (m == "derriere") return {px, std::min(pz + 40, demi() - 20), r(42), r(20)};
    if (m == "gauche") return {px - 75, .6f * pz, r(38), r(48)};
    if (m == "droite") return {px + 75, .6f * pz, r(38), r(48)};
    if (m == "partout") return {0, 0, .92f * demi(), .92f * demi()};
    if (m == "route") return {0, 0, r(150), 0, true};
    if (m == "colline") return {px, pz + 2, r(26), r(22)};
    if (m == "centre") return {0, .4f * pz, r(48), r(42)};
    if (m == "eau" || m == "riviere") for (auto& k : cours) if (k.l.size() > 2) { P q{}; ligne(k.l, px, pz, &q); return {q[0], q[1] + 9, r(60), r(9)}; }
    if (e > 0) d.rx = d.rz = e; return d;
}
Plan::P Plan::tirer(const Zone& k, Des& d) const {
    if (k.bord) { const float x = std::clamp(k.x + d.entre(-1, 1) * k.rx, -demi(), demi()); return {x, smRoute(x, route) + (d.un() < .5f ? -1 : 1) * d.entre(6.5f, 14)}; }
    const float a = 6.2832f * d.un(), r = std::sqrt(d.un()), l = demi() - 3; return {std::clamp(k.x + k.rx * r * std::cos(a), -l, l), std::clamp(k.z + k.rz * r * std::sin(a), -l, l)};
}
std::vector<std::pair<int, Plan::Zone>> Plan::demandes(Terrain::Quoi q, Zone d) const {
    std::vector<std::pair<int, Zone>> l; for (auto& e : t.elements) if (e.quoi == q) if (const int n = e.nombre < 0 ? auMieux(t, q) : e.nombre) l.push_back({n, zone(e.ou, e.etendue, d)});
    if (l.empty()) if (const int n = combien(t, q)) l.push_back({n, d}); return l;
}

Plan tracer(const Terrain& t) {
    Plan p; p.t = t; p.K = int(t.graine % 9973u) * 64; p.R = t.relief; p.T = std::clamp(t.taille, .5f, 1.2f); Des d{t.graine * 2654435769u + 77u}; const auto& r = RECETTES[t.genre]; const float D = p.demi(), S = D / 234; using P = Plan::P; const bool guerre = t.genre == Terrain::ChampDeBataille, vallee = t.genre == Terrain::Vallee;
    // MARK: la route
    auto& T = p.route; T = vallee ? SM_TRACE_VALLEE : SmTrace{d.entre(9, 17), d.entre(56, 74), d.entre(0, 6.28f), d.entre(5, 9), d.entre(150, 190), d.entre(0, 6.28f), 0, SM_ROUTE_DEMI};
    if (guerre) T.a = 4, T.b = 5, T.c = -146 * S; if (t.genre == Terrain::Plage) T.a = 7, T.b = 5, T.c = -8; if (t.genre == Terrain::Ile) T.a = 8, T.b = 5, T.c = 22;
    // MARK: d'où l'on tire : là où l'on voit le mieux la route et ce qui est devant
    p.butte = r.butte + (guerre ? 7 * p.R * S : 0);
    if (vallee) { const float x = -20, k = smRoutePente(x, T); p.poste = {x, 0, smRoute(x, T) + 162 * std::sqrt(1 + k * k)}; }
    else {
        float mieux = -1e9f; V3 ou{-10, 0, 112};
        for (float dz : {0.f, -12.f, 12.f, -24.f, 24.f}) for (float x : {-20.f, 0.f, 20.f, -45.f, 45.f, -70.f, 70.f, -32.f, 32.f, -57.f, 57.f}) {
            const float zr = smRoute(x, T), z = t.genre == Terrain::Canyon ? zr + 70 * p.canyon() + .5f * dz : guerre ? 114 * S + .3f * dz : std::min(zr + (t.genre == Terrain::Ile ? 96 : std::max(142 * S, 92.f)) + dz, D - 24);
            p.poste = {x, 0, z}; const float h = p.terre(x, z), oeil = h + .5f; if (h < .8f) continue;
            float note = -.02f * std::fabs(x) - .03f * std::fabs(dz); for (float X = -96; X <= 96; X += 16) {
                const bool loin = !guerre || int(X + 96) % 32 == 0; const float zb = loin ? smRoute(X, T) : -45 * S, yb = loin ? 1.2f : p.terre(X, zb) + .5f; bool voit = true;
                for (float s = .03f; s < .985f && voit; s += .03f) voit = p.terre(x + s * (X - x), z + s * (zb - z)) < oeil + s * (yb - oeil); note += voit;
            }
            const float e = 2.5f; note -= 5 * std::max(0.f, std::hypot(p.terre(x + e, z) - p.terre(x - e, z), p.terre(x, z + e) - p.terre(x, z - e)) / (2 * e) - .35f); if (h > 32) note -= .2f * (h - 32); if (t.genre == Terrain::Canyon) note -= 3 * std::max(0.f, 9 - h) + std::max(0.f, h - 17);  // sur le premier ressaut
            if (note > mieux) mieux = note, ou = p.poste;
        }
        p.poste = {std::round(ou[0]), 0, std::round(ou[2])};
    }
    const float px = p.poste[0], pz = p.poste[2];
    // Du ressaut où l'on est couché, deux chemins taillés dans la paroi descendent au fond.
    if (t.genre == Terrain::Canyon) { const float h = p.terre(px, pz); std::vector<Plan::Chemin> l; for (float c : {-1.f, 1.f}) { const float x = px + c * 48, z = smRoute(x, T) + 34; l.push_back({px + c * 5, pz + 1, h, x, z, p.terre(x, z), 1.9f}); } p.chemins = std::move(l); }
    // MARK: l'eau
    p.eau = r.eau; if (t.eau == 0 && r.eau != SM_MER) p.eau = SM_SEC; const float quant = t.eau < 0 ? .4f : t.eau;
    auto rivieres = p.demandes(Terrain::Riviere, {0, 0, 0, 0}); const bool demandee = !rivieres.empty(); if (p.eau == SM_SEC && (t.eau > 0 || demandee)) p.eau = SM_RIVIERE;
    if (p.eau == SM_RIVIERE && !demandee && !vallee) {
        if (t.genre == Terrain::Savane || t.genre == Terrain::Desert || t.genre == Terrain::Neige || guerre) {  // un point d'eau, pas une rivière
            for (int k = 0; k < 1 + int(2 * quant); ++k) { const float x = d.entre(-120, 120) * S, z = smRoute(x, T) + (k % 2 ? 1 : -1) * d.entre(34, 62), a = d.entre(0, 3.14f), l = d.entre(4, 11); p.cours.push_back({{{x - l * std::cos(a), z - l * std::sin(a)}, {x + l * std::cos(a), z + l * std::sin(a)}}, d.entre(5, 8) + 5 * quant, .8f}); }
        } else rivieres.push_back({1, {0, 0, 0, 0}});
    }
    for (auto& [n, z] : rivieres) for (int k = 0; k < std::min(n, 2); ++k) {
        // Elle suit la vallée, de l'autre côté de la route ; demandée devant, elle passe entre la route et la butte.
        const bool ici = z.rx > 0; const float cote = ici ? (z.z > smRoute(z.x, T) ? 1.f : -1.f) : k ? 1.f : -1.f, u = ici ? std::max(24.f, std::fabs(z.z - smRoute(z.x, T))) : guerre ? 70 : p.eau == SM_LAVE ? 44 : 38, demi = p.eau == SM_LAVE ? 3.4f + 3 * quant : 2.6f + 6 * quant;
        Plan::Cours c; c.demi = demi; c.prof = quant > .75f ? 1.6f : .85f; for (float x = -330; x <= 330; x += 11) c.l.push_back({x, smRoute(x, T) + cote * (u + 9 * p.o(x / 47, 2.5f + k, 71) + 3 * p.o(x / 17, 6.5f + k, 72))}); p.cours.push_back(std::move(c));
        if (p.eau == SM_LAVE && !k) { Plan::Cours b; b.demi = .7f * demi; b.prof = .85f; for (float z = -330; z < smRoute(-70, T) - 40; z += 11) b.l.push_back({-70 + 16 * p.o(z / 50, 9.5f, 73) + .1f * (-z - 40), z}); b.l.push_back({-66, smRoute(-66, T) - 43}); p.cours.push_back(std::move(b)); }
    }
    // MARK: les falaises
    for (auto& [n, z] : p.demandes(Terrain::Falaise, {0, 0, 170 * S, 170 * S})) for (int k = 0; k < n; ++k) for (int essai = 0; essai < 60; ++essai) {
        const P q = p.tirer(z, d); const float a = d.entre(26, 44) * std::max(S, .7f), b = d.entre(18, 26) * std::max(S, .7f); if (std::fabs(p.ecart(q[0], q[1])) < a + 12 || std::hypot(q[0] - px, q[1] - pz) < a + 26) continue;
        if (q[1] > smRoute(q[0], T) && q[1] < pz && std::fabs(q[0] - px) < 60 + a && essai < 50) continue;  // pas devant ses yeux
        bool libre = true; for (auto& c : p.cours) libre = libre && p.ligne(c.l, q[0], q[1]) > a + 8; for (auto& x : p.buttes) libre = libre && std::hypot(x.x - q[0], x.z - q[1]) > a + x.a; if (!libre && essai < 50) continue;
        p.buttes.push_back({q[0], q[1], a, b, d.entre(-.5f, .5f) + (q[1] > smRoute(q[0], T) ? 0 : 3.14f), d.entre(10, 17), true}); break;
    }
    // MARK: les tranchées
    auto creuser = [&](float zc, float xa, float xb, float face, bool front) {
        Plan::Fosse f; f.face = {0, face}; f.front = front; bool haut = d.un() < .5f; auto z = [&](float x) { return zc + 6 * p.o(x / 74, zc / 50, 61); }; int baie = 0;
        for (float x = xa; x < xb - 3;) {
            const float l = std::min(d.entre(7.5f, 10.5f), xb - x), s = haut ? 1.9f : -1.9f, a = z(x) + s, b = z(x + l) + s; f.l.push_back({x, a}); f.l.push_back({x + l, b});
            if (baie % 2 == 0 && l > 6) p.rampes.push_back({x + .5f * l, .5f * (a + b), 0, baie % 4 ? -face : face}); ++baie; x += l + 2; haut = !haut;
        }
        if (f.l.size() > 1) p.fosses.push_back(std::move(f));
    };
    auto boyau = [&](float x, float za, float zb) { Plan::Fosse f; f.front = false; f.face = {1, 0}; const int n = std::max(3, int(std::fabs(zb - za) / 6)); for (int k = 0; k <= n; ++k) f.l.push_back({x + (k == 0 || k == n ? 0 : k % 2 ? 1.6f : -1.6f), za + (zb - za) * k / n}); p.fosses.push_back(std::move(f)); };
    for (auto& [n, z] : p.demandes(Terrain::Tranchee, {0, 0, 0, 0})) {
        if (guerre && z.rx == 0) {  // deux camps face à face ; les lignes s'interrompent là où l'on passe
            struct Front { float z, demi, face; bool front; }; const Front L[] = {{60, 134, -1, true}, {-38, 134, 1, true}, {86, 92, -1, false}, {-78, 92, 1, false}, {14, 34, -1, true}, {-104, 60, 1, false}};
            for (int k = 0; k < n; ++k) { const auto& q = L[k]; const float w = q.demi * S; if (w < 45 * S) creuser(q.z * S, -w - 30, w - 30, q.face, q.front); else for (float s : {-1.f, 0.f, 1.f}) creuser(q.z * S, s * w * .667f - w / 3 + 5, s * w * .667f + w / 3 - 5, q.face, q.front); }
            auto au = [&](float x, float zc) { P q{x, zc}; float m = 1e9f; for (auto& f : p.fosses) for (size_t i = 0; i + 1 < f.l.size(); ++i) if (f.l[i][1] == f.l[i + 1][1] || std::fabs(f.l[i][0] - f.l[i + 1][0]) > 4) { const P c{.5f * (f.l[i][0] + f.l[i + 1][0]), .5f * (f.l[i][1] + f.l[i + 1][1])}; if (const float e = std::fabs(c[0] - x) + 6 * std::max(0.f, std::fabs(c[1] - zc) - 9); e < m) m = e, q = c; } return q; };
            for (int c = 0; c < 2; ++c) if (n > 2 + c) for (float x : {-62.f, 62.f}) { const P a = au(x * S, L[c].z * S), b = au(a[0], L[2 + c].z * S); boyau(.5f * (a[0] + b[0]), a[1], b[1]); auto& f = p.fosses.back(); f.l.front()[0] = a[0]; f.l.back()[0] = b[0]; }
        } else for (int k = 0; k < n; ++k) {
            const Plan::Zone q = z.rx > 0 && !z.bord ? z : Plan::Zone{px, pz + .4f * (smRoute(px, T) - pz), 60, 0}; const float l = std::clamp(q.rx, 18.f, 130.f), zc = q.z + 24 * (k - .5f * (n - 1)); creuser(zc, std::max(q.x - l, -D + 8), std::min(q.x + l, D - 8), zc > smRoute(q.x, T) ? -1 : 1, true);
        }
    }
    p.ranger();
    // MARK: les trous d'obus : partout, plus serrés entre les lignes, et souvent l'un dans l'autre
    for (auto& [voulus, z] : p.demandes(Terrain::Cratere, guerre ? Plan::Zone{0, 0, 0, 0} : Plan::Zone{px, pz + .5f * (smRoute(px, T) - pz), 90, 50})) { const int n = !guerre ? voulus : std::min(voulus, int((z.rx > 0 ? 3.14f * z.rx * z.rz : 4 * D * D) / 110)); for (int k = 0, essai = 0; k < n && essai < 30 * n; ++essai) {
        P q = z.rx > 0 ? p.tirer(z, d) : P{d.entre(-1, 1) * (D - 12), d.un() < .2f ? d.entre(-34, 54) * S : d.entre(-1, 1) * (D - 12)}; const float g = d.un(); float w = guerre ? 1.5f + 5.5f * std::pow(g, 1.8f) : 1.3f + 3.4f * g * g + (g > .95f ? 2.6f : 0);
        if (guerre && !p.trous.empty() && d.un() < .35f) { const auto& c = p.trous[size_t(d.un() * float(p.trous.size()))]; const float a = d.entre(0, 6.2832f), e = d.entre(.65f, .95f) * (c.r + w); q = {c.x + e * std::cos(a), c.z + e * std::sin(a)}; if (std::max(std::fabs(q[0]), std::fabs(q[1])) > D - 8) continue; }
        if (guerre) w = std::min(w, (p.fosse(q[0], q[1], 14) - 1.4f) / .75f); if (w < 1.3f) continue;  // près d'une tranchée, un plus petit
        if (p.fosse(q[0], q[1], 14) < .75f * w + 1.39f || std::hypot(q[0] - px, q[1] - pz) < w + 5 || std::fabs(p.ecart(q[0], q[1])) < w + 4.5f) continue;
        if (p.terre(q[0], q[1]) < .4f) continue; p.trous.push_back({q[0], q[1], w, guerre ? std::min(.45f * w, 2.8f) : std::min(.36f * w + .15f, 2.1f)}); ++k;
    } }
    // Un tiers des plus profonds ont gardé l'eau : le fond y est plat. Jamais deux flaques qui se touchent, ni une au bord d'un trou plus bas.
    if (guerre) for (size_t i = 0; i < p.trous.size(); ++i) {
        auto& c = p.trous[i]; if (c.prof < 1.35f || d.un() > .5f || p.fosse(c.x, c.z, 14) < .7f * c.r + 4.8f) continue; const float y = p.terre(c.x, c.z) - .65f * c.prof; if (y < .1f) continue; bool seule = true;
        for (size_t j = 0; j < p.trous.size() && seule; ++j) if (auto& o = p.trous[j]; j != i && std::hypot(o.x - c.x, o.z - c.z) < .68f * c.r + (o.eau > 0 ? .68f : .8f) * o.r) seule = o.eau <= 0 && o.prof < .6f * c.prof;
        if (seule) c.eau = y;
    }
    p.ranger(); return p;
}
}  // namespace ep
