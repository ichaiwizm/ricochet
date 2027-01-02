    // MARK: par où sort la fumée d'un volume fermé
    // Une maquette de l'air en cubes de 12 cm autour des flammes : plein ou libre, et dedans quand il y a un toit au-dessus et que rien de plus large qu'un mètre ne mène dehors. La fumée monte, s'étale sous le toit et
    // remplit en descendant, le plus haut d'abord, jusqu'à la première ouverture ; elle sort là, et par les fentes du bois qu'elle baigne. Refait sans cesse, un petit morceau par pas : environ une fois par seconde et demie.
    struct Air {
        static constexpr float C = .12f; static constexpr int NX = 96, NY = 48, N = NX * NX * NY; enum : uint8_t { PLEIN = 1, BOIS = 2, COUVERT = 4, DEDANS = 8 };
        int phase = 0; size_t rang = 0, taille = 0; V3 coin{}; std::vector<uint8_t> e, vol;
        struct Source { float watts = 0, suie = 0; }; std::map<int, Source> sources; std::map<int, Source>::iterator graine;
        struct Volume { float watts = 0, suie = 0; int seuil = -1; std::vector<std::array<int, 2>> sorties; std::vector<int> baignes; }; std::vector<Volume> volumes; std::vector<std::vector<int>> pile; int courant = -1;
        std::vector<std::array<int, 3>> essais; std::vector<FuiteFumee> fentes; std::vector<int> de; std::vector<float> aire;
    } air;
    std::vector<std::pair<double, std::vector<FuiteFumee>>> fumees;
    static int air_(int x, int y, int z) { return (y * Air::NX + z) * Air::NX + x; }
    static std::array<int, 3> airXYZ(int c) { return {c % Air::NX, c / (Air::NX * Air::NX), c / Air::NX % Air::NX}; }
    V3 airLieu(int c) const { const auto q = airXYZ(c); return air.coin + V3{(q[0] + .5f) * Air::C, (q[1] + .5f) * Air::C, (q[2] + .5f) * Air::C}; }
    static constexpr int SIX[6][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}};
    static int airVoisin(int c, int d) { const auto q = airXYZ(c); const int x = q[0] + SIX[d][0], y = q[1] + SIX[d][1], z = q[2] + SIX[d][2]; return x < 0 || y < 0 || z < 0 || x >= Air::NX || y >= Air::NY || z >= Air::NX ? -1 : air_(x, y, z); }
    void fumer(double t) {
        auto& a = air; auto suite = [&] { ++a.phase; a.rang = 0; }; auto cesser = [&](std::vector<FuiteFumee> v) { if (!v.empty() || (!fumees.empty() && !fumees.back().second.empty())) fumees.push_back({t, std::move(v)}); a.phase = 0; a.rang = 0; };
        if (a.phase > 0 && places.size() != a.taille) { a.phase = 0; a.rang = 0; }
        switch (a.phase) {
        case 0: {  // où sont les flammes ; rien pendant cent pas s'il n'y en a pas
            if (++a.rang < 100 || places.size() != l.size() || l.empty()) return; V3 m{}; float W = 0; for (auto& [k, f] : vus) { m = m + f.first * f.second; W += f.second; } if (W < 100) return cesser({});
            m = m * (1 / W); for (int k = 0; k < 3; ++k) a.coin[k] = std::floor(m[k] / Air::C - Air::NX / 2) * Air::C; a.coin[1] = 0; a.taille = places.size(); a.e.assign(Air::N, 0); a.sources.clear(); a.volumes.clear(); a.essais.clear(); a.fentes.clear(); a.de.clear(); a.aire.clear(); a.courant = -1; return suite(); }
        case 1:  // les morceaux
            for (int k = 0; k < 40 && a.rang < places.size(); ++k, ++a.rang) { if (!placee[a.rang]) continue; auto& p = places[a.rang]; const V3 c = p.c - a.coin; const float r = l[a.rang].rayon; if (c[0] < -r || c[2] < -r || c[0] > Air::NX * Air::C + r || c[2] > Air::NX * Air::C + r || c[1] > Air::NY * Air::C + r) continue;
                int n[3]; for (int i = 0; i < 3; ++i) n[i] = std::min(200, int(std::ceil(2 * p.d[i] / (.5f * Air::C)))); const uint8_t quoi = l[a.rang].m.sorte == 0 ? Air::PLEIN | Air::BOIS : Air::PLEIN;
                for (int i = 0; i <= n[0]; ++i) for (int j = 0; j <= n[1]; ++j) for (int h = 0; h <= n[2]; ++h) { const V3 q = c + p.a[0] * (p.d[0] * (n[0] ? 2.f * i / n[0] - 1 : 0)) + p.a[1] * (p.d[1] * (n[1] ? 2.f * j / n[1] - 1 : 0)) + p.a[2] * (p.d[2] * (n[2] ? 2.f * h / n[2] - 1 : 0));
                    const int x = int(std::floor(q[0] / Air::C)), y = int(std::floor(q[1] / Air::C)), z = int(std::floor(q[2] / Air::C)); if (x >= 0 && y >= 0 && z >= 0 && x < Air::NX && y < Air::NY && z < Air::NX) a.e[air_(x, y, z)] |= quoi; } }
            if (a.rang >= places.size()) { a.vol.assign(Air::N, 0); suite(); } return;
        case 2: {  // à couvert, puis dedans : couche par couche, une par pas. Dehors, c'est où passe un carré d'un mètre venu du ciel ou du bord ; un passage plus étroit est une porte, une fenêtre, un trou
            constexpr int X = Air::NX, R = 4; const int y = Air::NY - 1 - int(a.rang), base = air_(0, y, 0); uint8_t* e = &a.e[base]; bool couvert = false;
            if (y + 1 < Air::NY) for (int i = 0; i < X * X; ++i) if (e[i + X * X] & (Air::PLEIN | Air::COUVERT)) { e[i] |= Air::COUVERT; couvert = true; }
            if (couvert) { static thread_local std::vector<uint8_t> m, u, d; static thread_local std::vector<int> file; m.resize(X * X);
                auto elargir = [&](std::vector<uint8_t>& v) { u.assign(X * X, 0); for (int s = 0; s < 2; ++s) { const int le = s ? X : 1, autre = s ? 1 : X; auto& de = s ? u : v; auto& vers = s ? v : u; for (int k = 0; k < X; ++k) { int n = 0; for (int q = 0; q < R; ++q) n += de[k * autre + q * le]; for (int q = 0; q < X; ++q) { if (q + R < X) n += de[k * autre + (q + R) * le]; if (q > R) n -= de[k * autre + (q - R - 1) * le]; vers[k * autre + q * le] = n > 0; } } } };
                for (int i = 0; i < X * X; ++i) m[i] = e[i] & Air::PLEIN;
                elargir(m); d.assign(X * X, 0); file.clear(); auto entrer = [&](int c) { if (!m[c] && !d[c]) { d[c] = 1; file.push_back(c); } };
                for (int i = 0; i < X * X; ++i) if (!(e[i] & Air::COUVERT) || i < X || i >= X * (X - 1) || i % X == 0 || i % X == X - 1) entrer(i);
                while (!file.empty()) { const int c = file.back(), x = c % X; file.pop_back(); if (x) entrer(c - 1); if (x < X - 1) entrer(c + 1); if (c >= X) entrer(c - X); if (c < X * (X - 1)) entrer(c + X); }
                elargir(d); for (int i = 0; i < X * X; ++i) if ((e[i] & (Air::COUVERT | Air::PLEIN)) == Air::COUVERT && !d[i]) e[i] |= Air::DEDANS; }
            if (++a.rang >= size_t(Air::NY)) suite(); return; }
        case 3:  // les flammes qui donnent dedans : une paroi en feu fume des deux côtés
            for (int k = 0; k < 48 && a.rang < l.size(); ++k, ++a.rang) { auto& o = l[a.rang]; if (!o.la || !o.b.feu) continue; for (auto& [cle_, f] : o.donne) { const V3 q = f.first - a.coin; int libres = 0, bon = -1, dedans = 0; const int x = int(std::floor(q[0] / Air::C)), y = int(std::floor(q[1] / Air::C)), z = int(std::floor(q[2] / Air::C));
                for (int i = -1; i < 2; ++i) for (int j = -1; j < 2; ++j) for (int h = -1; h < 2; ++h) { if (x + i < 0 || y + j < 0 || z + h < 0 || x + i >= Air::NX || y + j >= Air::NY || z + h >= Air::NX) continue; const int c = air_(x + i, y + j, z + h); if (a.e[c] & Air::PLEIN) continue; ++libres; if (a.e[c] & Air::DEDANS) { ++dedans; bon = c; } }
                if (bon >= 0) { const float w = f.second * dedans / libres; auto& s = a.sources[bon]; s.watts += w; s.suie += w * o.m.suie; } } }
            if (a.rang >= l.size()) { a.graine = a.sources.begin(); a.pile.assign(Air::NY, {}); suite(); } return;
        case 4: {  // elle monte et s'étale, le plus haut d'abord
            auto verser = [&](int k, const Air::Source& s) { a.volumes[k].watts += s.watts; a.volumes[k].suie += s.suie; };
            for (int reste = 4000; reste > 0;) {
                if (a.courant < 0) { if (a.graine == a.sources.end()) { a.rang = 0; for (size_t v = 0; v < a.volumes.size(); ++v) for (int c : a.volumes[v].baignes) if (sortDe(0, c) < .125f) for (int d = 0; d < 5 && a.essais.size() < 160; ++d) { int m = airVoisin(c, d), k = 0; if (m < 0 || (a.e[m] & 3) != 3) continue; while (m >= 0 && (a.e[m] & Air::PLEIN) && ++k < 4) m = airVoisin(m, d); if (m >= 0 && k < 4 && !(a.e[m] & Air::DEDANS)) a.essais.push_back({c, d, int(v)}); } return suite(); }
                    const int c = a.graine->first; const Air::Source s = a.graine->second; ++a.graine; --reste; if (a.vol[c]) { verser(a.vol[c] - 1, s); continue; }
                    if (a.volumes.size() >= 8) continue; const auto q = airXYZ(c); int place = 0; for (int i = -4; i < 5; ++i) for (int j = -4; j < 5; ++j) for (int h = -4; h < 5; ++h) if (q[0] + i >= 0 && q[1] + j >= 0 && q[2] + h >= 0 && q[0] + i < Air::NX && q[1] + j < Air::NY && q[2] + h < Air::NX) place += (a.e[air_(q[0] + i, q[1] + j, q[2] + h)] & Air::DEDANS) > 0;
                    reste -= 100; if (place < 300) continue;  // moins d'un demi-mètre cube autour d'elle : l'intérieur d'une caisse, pas une pièce
                    a.volumes.push_back({}); verser(int(a.volumes.size()) - 1, s); a.courant = int(a.volumes.size()) - 1; for (auto& p : a.pile) p.clear(); a.pile[q[1]].push_back(c); a.vol[c] = uint8_t(a.courant + 1); a.rang = size_t(q[1]); }
                auto& v = a.volumes[a.courant]; int y = Air::NY - 1; while (y >= 0 && a.pile[y].empty()) --y; if (y < 0 || (v.seuil >= 0 && y < v.seuil - 2)) { a.courant = -1; continue; }
                const int c = a.pile[y].back(); a.pile[y].pop_back(); --reste; v.baignes.push_back(c);
                for (int d = 0; d < 6; ++d) { const int m = airVoisin(c, d); if (m < 0 || (a.e[m] & Air::PLEIN)) continue; if (!(a.e[m] & Air::DEDANS)) { v.sorties.push_back({c, d}); if (v.seuil < 0) v.seuil = y; continue; }
                    if (a.vol[m] == a.courant + 1) continue; if (a.vol[m]) { const Air::Volume u = v; const int k = a.vol[m] - 1; a.volumes[k].watts += u.watts; a.volumes[k].suie += u.suie; v.watts = v.suie = 0; for (int b : v.baignes) a.vol[b] = uint8_t(k + 1); v.baignes.clear(); v.sorties.clear(); a.courant = -1; break; }  // la même fumée, rejointe
                    a.vol[m] = uint8_t(a.courant + 1); a.pile[airXYZ(m)[1]].push_back(m); } }
            return; }
        case 5:  // les fentes : ce que la vue traverse, centimètre par centimètre
            for (int k = 0; k < 2 && a.rang < a.essais.size(); ++k, ++a.rang) { const auto [c, d, v] = a.essais[a.rang]; const V3 n{float(SIX[d][0]), float(SIX[d][1]), float(SIX[d][2])}, p = airLieu(c); float mieux = 0; V3 ou{}; int grain = -1;
                for (int s = 0; s < 2; ++s) { const V3 u = s ? (d < 1 ? V3{0, 0, 1} : V3{0, 1, 0}) : (d == 1 || d == 2 ? V3{0, 0, 1} : V3{1, 0, 0}); int libres = 0; V3 m{}; int touche_ = -1; float loin = 0;
                    for (int i = 0; i < 12; ++i) { const V3 q = p + u * ((i - 5.5f) * .01f); float x = 0; int g = -1; for (; x < .46f && g < 0; x += .01f) g = quel(q + n * x); if (g < 0) { ++libres; m = m + q; } else { touche_ = g; loin = std::max(loin, x); } }
                    if (libres && libres < 12 && libres * .01f > mieux) { mieux = libres * .01f; ou = m * (1.f / libres) + n * (loin + .02f); grain = touche_; } }
                if (mieux > 0) { a.fentes.push_back({ou, n, grain, mieux, 0, 0}); a.de.push_back(v); a.aire.push_back(mieux * Air::C * 8); } }  // une paroi sur huit est essayée : elle compte pour ses voisines
            if (a.rang >= a.essais.size()) suite(); return;
        default: {  // le partage, à la mesure des passages
            std::vector<FuiteFumee> r; for (size_t v = 0; v < a.volumes.size(); ++v) { auto& V = a.volumes[v]; if (V.watts < 50) continue; const size_t debut = r.size(); std::vector<float> aires; float tout = 0;
                struct Tas { V3 p{}, n{}; int c = 0; }; std::map<std::array<int, 3>, Tas> groupes; for (auto [c, d] : V.sorties) { const auto q = airXYZ(c); auto& g = groupes[{q[0] / 6, q[1] / 6, q[2] / 6}]; g.n = g.n + V3{float(SIX[d][0]), float(SIX[d][1]), float(SIX[d][2])}; g.p = g.p + airLieu(c) + V3{SIX[d][0] * .5f * Air::C, SIX[d][1] * .5f * Air::C, SIX[d][2] * .5f * Air::C}; ++g.c; }
                for (auto& [k, g] : groupes) { const float A = g.c * Air::C * Air::C; const float n = norme(g.n); r.push_back({g.p * (1.f / g.c), n > .1f ? g.n * (1 / n) : V3{0, 1, 0}, -1, std::sqrt(A), 0, 0}); aires.push_back(A); tout += A; }
                for (size_t i = 0; i < a.fentes.size(); ++i) if (a.de[i] == int(v)) { r.push_back(a.fentes[i]); aires.push_back(a.aire[i]); tout += a.aire[i]; }
                for (size_t i = debut; i < r.size(); ++i) { r[i].debit = V.watts * aires[i - debut] / tout; r[i].sombre = V.suie / V.watts; } }
            return cesser(std::move(r)); }
        }
    }
    int quel(V3 p) const {  // le morceau qui occupe ce point ; -1 : de l'air
        auto k = serre.find(maille(p)); if (k == serre.end()) return -1;
        for (int j : k->second) { auto& b = places[j]; const V3 e = p - b.c; if (std::fabs(dot(e, b.a[0])) < b.d[0] && std::fabs(dot(e, b.a[1])) < b.d[1] && std::fabs(dot(e, b.a[2])) < b.d[2]) return j; }
        return -1;
    }
