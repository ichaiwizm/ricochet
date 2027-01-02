    // MARK: les solides qui brûlent (inclus dans Feu::Interne)
    // Chaque morceau garde le point par où il a pris ; le feu s'étend de là sur sa peau, et ses gaz sortent de la seule partie qui brûle.
    // Bois : comme avant. Toile : coton enduit, 535 g/m2. Pneu, plastique, cuir : ordres de grandeur du SFPE Handbook et de Quintiere ; vitesses du front, flux propre et cendres sont des estimations.
    struct Combustible {
        int rang;          // dans TABLE : chaleur, suie, vitesse de combustion
        float krc, allume; // inertie thermique, W2.s/m4/K2 ; échauffement d'allumage, K
        float propre;      // W/m2 que sa flamme lui rend
        float cendre;      // part de la masse qui ne brûle pas
        float front;       // m/s, sur sa peau
        float mince;       // m, épaisseur quand la matière ne la donne pas ; 0 : celle du morceau
        float braise;      // s, ce que dure le rouge une fois la flamme partie
        float capacite;    // J/kg/K, avec l'eau à faire bouillir avant qu'il prenne ; 0 : celle de TABLE
    };
    static constexpr Combustible COMBUSTIBLES[] = {
        {BOIS, KRC_BOIS, ALLUME_BOIS, 2.2e4f, .22f, .006f, 0, 40, 0},
        {TOILE, 1.2e5f, 290, 2.6e4f, .08f, .040f, .00064f, 5, 0},
        {GOMME, 3.2e5f, 350, 4.0e4f, .35f, .008f, 0, 14, 0},
        {PLASTIQUE, 3.0e5f, 350, 3.5e4f, .05f, .010f, 0, 2, 0},
        {PLASTIQUE, 5e7f, 330, 0, 0, 0, 0, 0, 0},  // la peinture d'une tôle : `Brulis` a ses propres valeurs
        // Feuillage vert de chêne, moitié eau : 0,36 kg/m2 de feuille fraîche ; il prend 279 K au-dessus de l'air, en 1,2 s dans une flamme (Fletcher et coll., AMS 97573, 215 essais). 5 500 J/kg/K : 1 700 pour le sec, l'eau chauffée puis bouillie. Pas de front : une feuille gorgée d'eau ne prend que chauffée jusque-là. Flux propre : estimation.
        {BOIS, 5e7f, 279, 6e3f, .52f, 0, 0, 1, 5500},
    };
    static constexpr int FEUILLAGE = 5; static constexpr float FEUILLE = .36f;  // kg/m2
    static bool peinte(const Matiere& m) {  // de l'acier sous une couleur ; le métal nu brille, la fonte et la pierre ne disent rien
        if (m.metal > .3f || m.densite < 1500) return false; for (const char* k : {"peinture", "ivoire", "rouge", "appret", "olive", "kaki", "roue-tole", "jante"}) if (m.id.find(k) != std::string::npos || m.textures.find(k) != std::string::npos) return true; return m.nom.find("eint") != std::string::npos;
    }
    static int nomme(const Matiere& m) {  // par sa matière, jamais par l'objet
        if (m.feuille > 0 || m.id.find("ramure") != std::string::npos) return FEUILLAGE; if (boise(m.id)) return 0; if (m.metal > .5f || m.densite > 1500) return -1;
        const std::string& s = m.textures.empty() ? m.id : m.textures; auto a = [&](const char* k) { return s.find(k) != std::string::npos || m.id.find(k) != std::string::npos; };
        if (a("bois")) return 0; if (a("toile") || a("corde") || a("papier") || a("feuillets") || a("sangle") || a("jute")) return 1;
        if (a("gomme") || a("caoutchouc") || a("pneu") || a("roue-pave") || a("roue-flanc")) return 2; if (a("plastique") || a("mousse") || a("cuir")) return 3;
        return -1;
    }
    static int combustible(const Matiere& m) {
        const int c = nomme(m); if (c >= 0 || m.metal > .5f) return c;
        // des fibres et de l'air, souple : une étoffe, quel que soit son nom ; le bois est dix fois plus raide, la chair plus lourde. Elle brûle comme la toile (la laine prend un peu moins vite : écart non compté)
        return m.densite < 700 && m.rigidite > 0 && m.rigidite < 2.5e8f ? 1 : -1;
    }
    // Ce qui chauffe à cette heure, relevé une fois pour tous les morceaux.
    std::vector<std::array<float, 5>> chauds; V3 chaudBas{}, chaudHaut{};
    std::vector<std::array<float, 4>> boules;  // celles d'une explosion : centre, rayon
    static float suieDe(const std::vector<std::array<float, 4>>& boules, V3 p, V3 n) { float s = 0; for (auto& b : boules) { if (s > .19f) break; const V3 e{b[0] - p[0], b[1] - p[1], b[2] - p[2]}; const float d = norme(e); if (d > 1.6f * b[3]) continue; const float cote = borne(.35f + .9f * dot(e, n) / std::max(d, 1e-3f), d < .6f * b[3] ? .5f : 0, 1); s = std::max(s, cote * (.06f + .14f * borne((1.6f - d / b[3]) / .9f, 0, 1))); } return s; }  // tournée ailleurs, une face en reçoit moins ; au coeur de la boule, toutes en ont. Elle passe en moins d'une seconde : un voile, pas du noir (estimation)
    void releverChaud() {
        boules.clear(); for (auto& b : bs) if (b.alpha >= .15f && b.age < 3 && theta(b) > 350) boules.push_back({b.p[0], b.p[1], b.p[2], rayon(b)});
        chauds.clear(); chaudBas = {1e9f, 1e9f, 1e9f}; chaudHaut = chaudBas * -1;
        for (auto& b : bs) if (b.brule > 0 || theta(b) > 350) { float r = rayon(b); chauds.push_back({b.p[0], b.p[1], b.p[2], r, std::min(1.f, theta(b) / 700)}); for (int k = 0; k < 3; ++k) { chaudBas[k] = std::min(chaudBas[k], b.p[k] - 1.5f * r); chaudHaut[k] = std::max(chaudHaut[k], b.p[k] + 1.5f * r); } }
    }
    struct Releve {  // les gaz et les flammes à un instant
        std::vector<std::array<float, 5>> chauds; V3 bas, haut; std::vector<std::array<float, 4>> boules; std::vector<std::array<float, 5>> lampes; std::vector<std::array<float, 5>> chaudsLa{}; std::vector<std::array<float, 4>> boulesLa{};
        void viser(V3 c, float r) { chaudsLa.clear(); boulesLa.clear(); for (auto& b : chauds) if (norme(V3{b[0], b[1], b[2]} - c) < r + 1.5f * b[3]) chaudsLa.push_back(b); for (auto& b : boules) if (norme(V3{b[0], b[1], b[2]} - c) < r + 1.6f * b[3]) boulesLa.push_back(b); }
        float flux(V3 p) const {
            float contact = 0, ray = 0; bool dedans = true; for (int k = 0; k < 3; ++k) dedans &= p[k] > bas[k] && p[k] < haut[k];
            if (dedans) for (auto& b : chaudsLa) { if (contact >= 1) break; const float x = p[0] - b[0], y = p[1] - b[1], z = p[2] - b[2], d2 = x * x + y * y + z * z, l = 1.5f * b[3]; if (d2 < l * l) contact += (1.5f - std::sqrt(d2) / b[3]) * b[4]; }
            for (auto& l : lampes) { const V3 e = p - V3{l[0], l[1], l[2]}; ray += l[4] / (4 * PI * (dot(e, e) + l[3] * l[3])); } return 85e3f * std::min(1.f, contact) + std::min(70e3f, ray);
        }
        bool pres(V3 c, float r) const {
            bool la = true; for (int k = 0; k < 3; ++k) la &= c[k] + r > bas[k] && c[k] - r < haut[k]; if (la) for (auto& b : chauds) if (norme(V3{b[0], b[1], b[2]} - c) < r + 1.5f * b[3]) return true;
            for (auto& l : lampes) { const float d = std::max(.05f, norme(V3{l[0], l[1], l[2]} - c) - r); if (l[4] > 1500 * 4 * PI * (d * d + l[3] * l[3])) return true; } return false;
        }
    };
    float fluxVite(V3 p) const {  // le même que flux, sans relire les bouffées froides
        float contact = 0, ray = 0; bool dedans = true; for (int k = 0; k < 3; ++k) dedans &= p[k] > chaudBas[k] && p[k] < chaudHaut[k];
        if (dedans) for (auto& b : chauds) { float x = p[0] - b[0], y = p[1] - b[1], z = p[2] - b[2], d2 = x * x + y * y + z * z, l = 1.5f * b[3]; if (d2 < l * l) contact += (1.5f - std::sqrt(d2) / b[3]) * b[4]; }
        for (auto& l : lampes) if (!l.meche) ray += l.watts / (4 * PI * (dot(p - l.p, p - l.p) + l.rayon * l.rayon));
        return 85e3f * std::min(1.f, contact) + std::min(70e3f, ray);
    }
    float fluxFin(V3 p) const {  // une flamme de briquet ou de mèche, plus petite qu'une case : elle compte pour celle qu'elle touche
        float c = meches.contact(p); for (auto& a : tenues) if (a.fin > t) { V3 e = p - (a.dans >= 0 ? a.vise : a.p); e[1] = std::max(0.f, e[1] > 0 ? e[1] - .05f : -e[1]); if (dot(e, e) < .035f * .035f) c += .82f; } return 85e3f * std::min(1.f, c);
    }
    bool chaudPres(V3 c, float r) const {
        bool la = !chauds.empty(); for (int k = 0; k < 3; ++k) la &= c[k] + r > chaudBas[k] && c[k] - r < chaudHaut[k]; if (la) for (auto& b : chauds) if (norme(V3{b[0], b[1], b[2]} - c) < r + 1.5f * b[3]) return true;
        for (auto& a : tenues) if (a.fin > t && norme(a.p - c) < r + .1f) return true;
        for (auto& l : lampes) { const float d = std::max(.05f, norme(l.p - c) - r); if (l.meche ? d < .15f : l.watts > 1500 * 4 * PI * (d * d + l.rayon * l.rayon)) return true; } return false;  // 1,5 kW/m2 : moins ne chauffe rien jusqu'à brûler
    }
    static float brouille(uint32_t a, uint32_t b, uint32_t c) { uint32_t h = a * 2654435761u ^ (b + 1) * 2246822519u ^ (c + 1) * 3266489917u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return float(h >> 8) / (1 << 24); }  // le même à chaque fois, sans toucher au tirage du gaz
    // Un point de sa peau, dans son repère au repos : partout si r < 0, sinon à moins de r de l'endroit où il a pris. n : vers dehors.
    V3 peau(const Grain_& g, int i, uint32_t tour, float r, V3& n) const {
        float u[3]; for (int k = 0; k < 3; ++k) u[k] = 2 * brouille(uint32_t(i), tour, uint32_t(k)) - 1;
        float q[3]; for (int k = 0; k < 3; ++k) { float d = std::max(g.demi[k], 1e-4f); q[k] = r < 0 ? u[k] : borne((g.prise[k] + u[k] * r) / d, -1, 1); }
        int f = 0; if (g.rond) {  // un pneu : sa bande de roulement et ses flancs, jamais le creux du moyeu
            int a = g.mince, b = (a + 1) % 3, c = (a + 2) % 3; float l = std::max(.01f, std::hypot(q[b], q[c])), k = borne(l, .72f, 1) / l; q[b] *= k; q[c] *= k; bool bande = l * k > .93f || std::fabs(u[a]) < .3f; if (bande) { float s = 1 / std::hypot(q[b], q[c]); q[b] *= s; q[c] *= s; } else q[a] = u[a] > 0 ? 1.f : -1.f;
            n = bande ? unite(g.axes[b] * q[b] + g.axes[c] * q[c]) : g.axes[a] * q[a];
        } else {  // la face la plus proche ; tirée partout, chaque face à la mesure de son étendue
            float mieux = -1; for (int k = 0; k < 3; ++k) { float w = r < 0 ? brouille(uint32_t(i), tour, uint32_t(k + 5)) * g.demi[(k + 1) % 3] * g.demi[(k + 2) % 3] : (std::fabs(q[k]) - 1) * g.demi[k] + 1e3f; if (w > mieux) { mieux = w; f = k; } }
            q[f] = q[f] >= 0 ? 1.f : -1.f; n = g.axes[f] * q[f];
        }
        return g.p + g.axes[0] * (q[0] * g.demi[0]) + g.axes[1] * (q[1] * g.demi[1]) + g.axes[2] * (q[2] * g.demi[2]);
    }
    V3 dansSesAxes(const Grain_& g, V3 q) const { V3 e = q - g.p; return {dot(e, g.axes[0]), dot(e, g.axes[1]), dot(e, g.axes[2])}; }
    // Sa boîte la plus juste : celle du repère ou celle de ses axes principaux.
    static void mesurer(Grain_& g, const std::vector<V3>& pts, float ech) {
        V3 c{}; for (auto& p : pts) c += p * ech; c = c * (1.f / pts.size());
        double m[3][3]{}, e[3][3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; for (auto& p : pts) { V3 d = p * ech - c; for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) m[i][j] += d[i] * d[j]; }
        for (int tour = 0; tour < 12; ++tour) for (int i = 0; i < 2; ++i) for (int j = i + 1; j < 3; ++j) { if (std::fabs(m[i][j]) < 1e-14) continue; double a = .5 * std::atan2(2 * m[i][j], m[j][j] - m[i][i]), s = std::sin(a), k = std::cos(a);  // Jacobi
            for (int q = 0; q < 3; ++q) { double x = m[q][i], y = m[q][j]; m[q][i] = k * x - s * y; m[q][j] = s * x + k * y; } for (int q = 0; q < 3; ++q) { double x = m[i][q], y = m[j][q]; m[i][q] = k * x - s * y; m[j][q] = s * x + k * y; x = e[q][i]; y = e[q][j]; e[q][i] = k * x - s * y; e[q][j] = s * x + k * y; } }
        float plein = 1e30f; for (int essai = 0; essai < 2; ++essai) { V3 ax[3]; for (int k = 0; k < 3; ++k) { ax[k] = {}; if (essai) ax[k] = unite(V3{float(e[0][k]), float(e[1][k]), float(e[2][k])}); else ax[k][k] = 1; }
            V3 lo{1e9f, 1e9f, 1e9f}, hi = lo * -1; for (auto& p : pts) for (int k = 0; k < 3; ++k) { float x = dot(p * ech, ax[k]); lo[k] = std::min(lo[k], x); hi[k] = std::max(hi[k], x); }
            V3 d = (hi - lo) * .5f; float v = std::max(d[0], 1e-4f) * std::max(d[1], 1e-4f) * std::max(d[2], 1e-4f); if (v < plein * .97f) { plein = v; g.demi = d; V3 o{}; for (int k = 0; k < 3; ++k) { g.axes[k] = ax[k]; o += ax[k] * (.5f * (lo[k] + hi[k])); } g.p = o; } }
        g.mince = 0; for (int k = 1; k < 3; ++k) if (g.demi[k] < g.demi[g.mince]) g.mince = k;
    }
    // MARK: l'abri
    // Derrière un objet et contre sa peau, l'air ne va pas au vent : il tourne sur place et y tient la flamme. Sans cela le vent emporte tout ce qui brûle avant que ça ne chauffe quoi que ce soit.
    // Une grille autour de ce qui brûle, remplie dans le sens du vent : la matière arrête l'air, et il se remplit par les côtés à mesure qu'il s'éloigne. Le sillage dure alors de lui-même autour de cinq fois la largeur de l'obstacle, comme on le mesure derrière une clôture.
    struct Abri { V3 coin{}; float pas = 0; int n[3] = {0, 0, 0}; std::vector<float> a; size_t rang(int x, int y, int z) const { return (size_t(y) * n[2] + z) * n[0] + x; } } abri;
    float abrite(V3 p) const {  // 0 : au vent ; 1 : à l'abri
        auto& o = abri; if (o.pas <= 0) return 0; float f[3]; int i[3]; for (int k = 0; k < 3; ++k) { f[k] = (p[k] - o.coin[k]) / o.pas - .5f; i[k] = int(std::floor(f[k])); f[k] -= i[k]; if (k == 1 && i[k] < 0) { i[k] = 0; f[k] = 0; } if (i[k] < 0 || i[k] + 1 >= o.n[k]) return 0; }
        float s = 0; for (int q = 0; q < 8; ++q) s += o.a[o.rang(i[0] + (q & 1), i[1] + (q >> 1 & 1), i[2] + (q >> 2))] * (q & 1 ? f[0] : 1 - f[0]) * (q & 2 ? f[1] : 1 - f[1]) * (q & 4 ? f[2] : 1 - f[2]); return s;
    }
    V3 ventPres(V3 p) const { V3 w = vent(p); return abri.pas > 0 ? w * (1 - 1.12f * abrite(p)) : w; }  // tout contre, il revient un peu en arrière
    long abriteAu = -60;
    void abriter() {
        V3 lo{1e9f, 1e9f, 1e9f}, hi = lo * -1; std::vector<char> brule; Pose ps; V3 ce, vi; int co;
        for (auto& g : grains) if ((g.feu || g.rouge > .1f || (g.type >= 0 && g.S > 1600)) && g.ex >= 0) { if (int(brule.size()) <= g.ex) brule.resize(g.ex + 1, 0); brule[g.ex] = 1; }
        if (brule.empty()) { abri.pas = 0; return; }
        std::vector<std::pair<int, Pose>> l; for (size_t i = 0; i < grains.size(); ++i) { auto& g = grains[i]; if (g.ex < 0 || g.ex >= int(brule.size()) || !brule[g.ex] || !monde.grain(int(i), ps, ce, vi, co)) continue; V3 c = placer(ps, g.p); if (norme(vi) > 3 || std::fabs(c[0]) + std::fabs(c[2]) > 1e4f) continue; l.push_back({int(i), ps}); const float r = norme(g.demi); for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], c[k] - r); hi[k] = std::max(hi[k], c[k] + r); } }
        if (l.empty()) { abri.pas = 0; return; }
        V3 w = vent((lo + hi) * .5f); w[1] = 0; const float U = norme(w); if (U < .4f) { abri.pas = 0; return; } w = w * (1 / U);
        const float haut = hi[1] - lo[1], grand = std::max({hi[0] - lo[0], hi[2] - lo[2], haut}), pas = std::max(.05f, grand / 40); lo[1] = 0;
        for (int k : {0, 2}) { lo[k] -= 3 * pas + (w[k] < 0 ? -w[k] * 1.6f * haut : 0); hi[k] += 3 * pas + (w[k] > 0 ? w[k] * 1.6f * haut : 0); } hi[1] += 4 * pas;
        auto& o = abri; o.pas = pas; o.coin = lo; for (int k = 0; k < 3; ++k) o.n[k] = std::clamp(int(std::ceil((hi[k] - lo[k]) / pas)), 2, 72);
        static thread_local std::vector<char> plein; plein.assign(size_t(o.n[0]) * o.n[1] * o.n[2], 0); o.a.assign(plein.size(), 0);
        for (auto& [i, q] : l) { auto& g = grains[i]; int m[3]; for (int k = 0; k < 3; ++k) m[k] = std::min(60, int(std::ceil(2 * g.demi[k] / (.8f * pas))));
            for (int a = 0; a <= m[0]; ++a) for (int b = 0; b <= m[1]; ++b) for (int c = 0; c <= m[2]; ++c) { V3 e = g.p; const int u[3] = {a, b, c}; for (int k = 0; k < 3; ++k) e += g.axes[k] * (g.demi[k] * (m[k] ? 2.f * u[k] / m[k] - 1 : 0)); e = (placer(q, e) - lo) * (1 / pas); int x[3]; bool la = true; for (int k = 0; k < 3; ++k) { x[k] = int(std::floor(e[k])); la &= x[k] >= 0 && x[k] < o.n[k]; } if (la) plein[o.rang(x[0], x[1], x[2])] = 1; } }
        const int A = std::fabs(w[0]) > std::fabs(w[2]) ? 0 : 2, B = 2 - A, sens = w[A] > 0 ? 1 : -1; const float biais = w[B] / std::fabs(w[A]);  // tranche après tranche, d'où il vient vers où il va
        auto lit = [&](int a, float b, int y) { if (a < 0 || a >= o.n[A] || y >= o.n[1]) return 0.f; y = std::max(y, 0); const int i = int(std::floor(b)); const float f = b - i; auto un = [&](int j) { return j < 0 || j >= o.n[B] ? 0.f : A == 0 ? o.a[o.rang(a, y, j)] : o.a[o.rang(j, y, a)]; }; return un(i) * (1 - f) + un(i + 1) * f; };
        for (int s = 0, a = sens > 0 ? 0 : o.n[A] - 1; s < o.n[A]; ++s, a += sens) for (int y = 0; y < o.n[1]; ++y) for (int b = 0; b < o.n[B]; ++b) {
            const float d = b - biais; const size_t k = A == 0 ? o.rang(a, y, b) : o.rang(b, y, a); const int v = a - sens;
            o.a[k] = plein[k] ? 1 : .44f * lit(v, d, y) + .14f * (lit(v, d - 1, y) + lit(v, d + 1, y) + lit(v, d, y - 1) + lit(v, d, y + 1)); }
    }
    // MARK: l'eau
    // Elle coule de haut en bas sur ce qu'elle touche ; chaque morceau en garde un film, le reste va au sol. Le film boit la chaleur avant le bois :
    // tant qu'il en reste, la peau redescend sous l'ébullition, la flamme lâche et la vapeur monte. Séché, le morceau reprend à ses voisins restés chauds.
    static constexpr float FILM = .30f, BOUT = 78, VAPORISE = 2.59e6f, PEAU = 1.2e3f;  // kg/m2 retenus par du bois brut ; K au-dessus de l'air ; J/kg, chauffée puis changée en vapeur ; J/m2/K de peau chaude (estimations sauf la chaleur)
    float buee = 0;
    void tremper() {
        struct Sous { float loin, y; size_t g; }; std::vector<std::vector<Sous>> l(pluie.size()); Pose ps; V3 ce, vi; int co;
        for (size_t i = 0; i < grains.size(); ++i) { auto& g = grains[i]; if (g.type < 0) continue; const float place = FILM * .5f * g.surface - g.eau; if (place <= 0 || !monde.grain(int(i), ps, ce, vi, co)) continue;
            const float y = placer(ps, g.p)[1]; for (size_t k = 0; k < pluie.size(); ++k) { auto& o = pluie[k]; if (y > o.p[1] + .05f) continue;
                V3 e = dansSesAxes(g, deplacer(ps, {o.p[0], y, o.p[2]})); float d2 = 0; for (int q = 0; q < 3; ++q) d2 += carre(std::max(0.f, std::fabs(e[q]) - g.demi[q])); if (d2 < .45f * .45f) l[k].push_back({d2 < .08f * .08f ? 0.f : std::floor(std::sqrt(d2) * 5) + 1, y, i}); } }  // d'abord ce qui est sous la goutte, puis de proche en proche
        for (size_t k = 0; k < pluie.size(); ++k) { std::sort(l[k].begin(), l[k].end(), [](const Sous& a, const Sous& b) { return a.loin != b.loin ? a.loin < b.loin : a.y != b.y ? a.y > b.y : a.g < b.g; }); float kg = pluie[k].vol * TABLE[EAU].densite;
            for (auto& x : l[k]) { auto& g = grains[x.g]; const float m = borne(FILM * .5f * g.surface - g.eau, 0, .3f * kg); g.eau += m; kg -= m; } pluie[k].vol = kg / TABLE[EAU].densite; }
    }
    long releveAu = -60; bool veille = false;  // ce tour-ci, quelque chose chauffe
    void solides(float dt, int part, int parts) {
        if (part == 0) { if (pas - abriteAu >= 60) { abriteAu = pas; abriter(); } veille = true; if (bs.empty() && lampes.empty() && tenues.empty()) { bool r = brulis.vivant(); for (auto& g : grains) r |= g.feu || g.rouge > .02f || (g.type >= 0 && g.S > 1); if (!r) veille = false; } if (veille) releverChaud(); }
        const bool soufflee = pas - releveAu >= 12 && std::any_of(bs.begin(), bs.end(), [&](auto& b) { return b.alpha >= .15f && b.age < 3 && theta(b) > 350; });  // la boule d'une explosion change tout en un dixième de seconde : elle se relève à cette cadence, quel que soit le tour
        if (soufflee) { releveAu = pas; releverChaud(); veille = true; }
        if (!veille) return; Pose ps; V3 ce, vi; int co;
        int enFeu = 0, fument = 0; for (auto& g : grains) { enFeu += g.feu; fument += !g.feu && g.rouge > .15f; }
        // Ses cases sont sur l'enveloppe du morceau. Un feuillage est plein de feuilles, un tronc a des creux : une flamme tenue dedans, loin de cette enveloppe, chauffe la case la plus proche.
        for (auto& a : tenues) if (a.fin > t) {
            if (a.dans == -2) { a.dans = -1; float d = 1.15f; for (size_t i = 0; i < grains.size(); ++i) if (auto& g = grains[i]; g.type >= 0 && monde.grain(int(i), ps, ce, vi, co)) { const V3 e = dansSesAxes(g, deplacer(ps, a.p)); float m = 0; for (int k = 0; k < 3; ++k) m = std::max(m, std::fabs(e[k]) / std::max(g.demi[k], 1e-3f)); if (m < d) d = m, a.dans = int(i); } a.vise = a.p; }
            if (a.dans >= 0 && grains[a.dans].type < 0) a.dans = -1;
            a.attend = false; if (a.dans < 0 || !monde.grain(a.dans, ps, ce, vi, co)) continue;
            auto N = brulis.nappe(a.dans); if (!N || N->cases.empty()) { a.attend = true; continue; }  // il se découpe, la flamme patiente
            const V3 q = deplacer(ps, a.p); int k = 0; float d = 1e9f; for (size_t c = 0; c < N->cases.size(); ++c) if (const float x = norme(N->cases[c].p + N->cases[c].n * .012f - q); x < d && !brulis.couverte(a.dans, int(c))) d = x, k = int(c);
            a.vise = d > .03f && d < 1e8f ? placer(ps, N->cases[size_t(k)].p + N->cases[size_t(k)].n * .012f) : a.p;
        }
        const float place = std::min(1.f, 12.f / std::max(1, enFeu));  // au plus 140 bouffées par seconde pour tout ce qui brûle, grosses s'il le faut
        auto mouille = [&](int i) { auto& g = grains[i]; return g.eau > 0 ? std::min(1.f, g.eau / (.08f * std::max(.5f * g.peau, 1e-6f))) : 0.f; };
        Brulis::Monde M; M.pose = [&](int i, Pose& q, V3& v) { V3 c; int k; return monde.grain(i, q, c, v, k); }; M.flux = [&](V3 p) { return fluxVite(p); }; M.proche = [&](V3 c, float r) { return chaudPres(c, r); };
        M.vent = [&](V3 p) { return ventPres(p); }; M.mouille = mouille; if (!tenues.empty() || !meches.vide()) M.pointe = [&](V3 p) { return fluxFin(p); };
        if (!boules.empty()) M.suie = [&](V3 p, V3 n) { return suieDe(boules, p, n); };
        M.herbe = f.herbe_; M.solMouille = [&](V3 p) { int x, y; return pose && surfMouille > 0 && caseDe(p, x, y) ? borne(eau[size_t(y) * N + x] / 1e-4f, 0, 1) : 0.f; };  // un dixième de millimètre d'eau la garde
        if (pose && surfFeu > 0) M.essence = [&](V3 p) { int x, y; return caseDe(p, x, y) && c(feu, x, y) > 0 && TABLE[liq[size_t(y) * N + x]].bas > 0 ? c(h, x, y) : 0.f; };
        if (f.herbe_ && part == 0) {  // ce qui la touche sans être à elle ni aux objets : l'essence qui flambe, un briquet, les gaz d'une boule de feu
            if (pose && surfFeu > 0) for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) if (c(feu, x, y) > .25f) brulis.chaufferHerbe({coin[0] + (x + .5f) * D, .02f, coin[2] + (y + .5f) * D}, 0, 40e3f, dt);
            for (auto& a : tenues) if (a.fin > t && a.p[1] - brulis.sol(a.p[0], a.p[2]) < .15f) a.touche = brulis.chaufferHerbe({a.p[0], .02f, a.p[2]}, 0, 60e3f, dt);
        }
        // why: une boule lue une fois par tour comptait pour tout le tour, jusqu'à quatre dixièmes de seconde ; elle en dure deux ou trois, et allumait un gazon qu'elle ne fait que chauffer.
        if (f.herbe_ && (soufflee || (part == 0 && boules.empty()))) for (auto& b : chauds) if (const float bas = brulis.sol(b[0], b[2]); b[1] - bas - b[3] < .03f) { const float v = fluxVite({b[0], bas + .04f, b[2]}); if (v > 5e3f) brulis.chaufferHerbe({b[0], .02f, b[2]}, .7f * b[3], v, soufflee ? 12 * float(PAS) : dt, true); }
        if (soufflee) { auto vu = std::make_shared<Releve>(Releve{chauds, chaudBas, chaudHaut, boules, {}, {}, {}}); for (auto& l : lampes) if (!l.meche) vu->lampes.push_back({l.p[0], l.p[1], l.p[2], l.rayon, l.watts});
            brulis.recevoir({12 * float(PAS), [vu](V3 p) { return vu->flux(p); }, [vu](V3 c, float r) { return vu->pres(c, r); }, [vu](V3 p, V3 n) { return suieDe(vu->boulesLa, p, n); }, [vu](V3 c, float r) { vu->viser(c, r); }}, M); }
        brulis.digerer(t, M); brulis.avancer(t, dt, M, part, parts);
        for (size_t i = grains.size() * part / parts; i < grains.size() * (part + 1) / parts; ++i) {  // ce que ses cases font de tout le morceau ; un tour les passe tous, une part à chaque pas
            auto& g = grains[i]; g.w = 0; auto& b = brulis.bilan(int(i)); if (g.type < 0) { g.S = std::max(g.S, b.noir); continue; }
            g.la = false; if (!brulis.nappe(int(i)) || !monde.grain(int(i), ps, ce, vi, co)) { g.feu = false; continue; } g.la = true;
            const Combustible& C = COMBUSTIBLES[g.type]; auto& L = TABLE[C.rang]; const float th = b.chaud; auto cases = brulis.nappe(int(i)); V3 lieu = g.p, n{0, 1, 0}; if (b.rang >= 0) { lieu = cases->cases[b.rang].p; n = cases->cases[b.rang].n; }
            if (g.eau > 0) {
                const float aire = std::max(.5f * g.peau, 1e-6f), k = mouille(int(i)), sort = borne(1500 * (th - BOUT), 0, 3e5f), m = std::min(g.eau, (k * (b.recu + sort) / VAPORISE + 2e-5f) * aire * dt); g.eau -= m;
                if (th > 40 || b.recu > 1e3f) buee += m; if (buee > .015f) { bouffee(placer(ps, lieu) + V3{0, .05f, 0}, {0, .9f, 0}, .17f, T0 + 80, 0, EAU, 7e-5f); buee = 0; }
            }
            const bool avant = g.feu; g.feu = b.feu; g.pris |= b.feu; g.S = carre(th); g.noir = std::max(g.noir, b.noir); g.rouge = b.rouge; g.etendue = b.portee; g.w = b.watts;
            const float brule = b.brule - g.vuPartir; g.vuPartir = b.brule;
            if (b.reste < g.reste) { g.reste = b.reste; if (b.faible < g.faible - .01f || (b.faible < .02f && b.faible < g.faible)) { g.faible = b.faible; if (g.type != FEUILLAGE) monde.ronger(int(i), b.faible); } }
            if (b.fend) monde.dechirer(int(i), b.fn, b.fd);
            if ((g.parti += brule) > .05f * g.masse0) { monde.alleger(int(i), g.parti); g.parti = 0; }  // ce qui est parti en fumée ne pèse plus
            if (g.feu) {
                g.reserve += brule; const float cadence = 11 * place, rr = borne(.55f * b.portee, .02f, .13f);
                if (b.rang >= 0 && g.reserve > .9f * brule / dt / cadence) { V3 q = placer(ps, lieu); n = tourner(ps.q, n); float R = std::min(.30f, rr / std::cbrt(std::sqrt(place)));
                    bouffee(q + n * (.5f * R), n * .12f + V3{0, .5f, 0}, R, 900, g.reserve, C.rang); g.reserve = 0;
                    if (un() < .10f) eclat(q, {deuxCotes() * .5f, 1.5f + un() * 2, deuxCotes() * .5f}, 1.2f, .0009f, 1250, 1.2f + un() * 1.5f, 0); }
                g.site = placer(ps, b.p); g.face = g.rond ? V3{0, 1, 0} : tourner(ps.q, b.n); g.portee = std::min(b.portee, norme(g.demi));
            } else if (g.rouge > .1f && un() < .5f * dt * std::min(1.f, 16.f / std::max(1, fument))) bouffee(placer(ps, lieu) + V3{0, .02f, 0}, {0, .35f, 0}, .035f, T0 + 160, 0, BOIS, 1.6e-6f);
            (void)avant; (void)L;
        }
        if (part + 1 < parts) return;
        // Un briquet se tient jusqu'à ce que ça prenne, puis deux secondes de plus sur un solide. Au bout de BRIQUET il s'éteint, et ce qu'il visait est noté.
        for (auto& a : tenues) if (a.fin > t && a.jusque > 0 && !a.pris) {
            if (std::max(a.touche, brulis.touche()) == 2) { a.pris = true; a.fin = t + 2; }
            else if (liquideEnFeu(a.p) || meches.allumee(a.p)) a.pris = true;  // un liquide ou une mèche brûle seul aussitôt
            else if (t < a.jusque) a.fin = std::max(a.fin, t + 2.5 * dt);
            else { a.fin = t; refuser(a); }
        }
        grouper(dt);
    }

    // MARK: les foyers des solides
    // Ce qui brûle en cent endroits se montre en quelques flammes, chacune au pied de ce qu'elle brûle et à la taille de la chaleur qui en sort (Heskestad).
    // Deux endroits dont les flammes se toucheraient n'en font qu'une. BORNE : jamais plus de FOYERS_SOLIDES flammes ni de LANGUES_SOLIDES langues,
    // et jamais plus de surface à peindre que la grande flamme unique qui les couvrirait toutes ; au-delà, elles se rassemblent.
    struct FoyerS { FoyerFeu f; V3 sp{}, sn{}; float sw = 0, sy2 = 0, sx2 = 0, sz2 = 0, sxz = 0, sr = 0, ss = 0, bas = 1e9f; bool neuf = true, cede = false; };
    std::vector<FoyerS> feux; uint32_t feuSuivant = 1; float serre = 1;
    static float hauteurDe(float watts, float large) { float Q = std::pow(std::max(watts, 1.f) / 1000, .4f); return std::max(.235f * Q - 1.02f * large, .10f * Q); }
    float voisin(const FoyerS& o, V3 q) const { float l = borne(.38f * o.f.taille(), .10f, .34f) * serre, loin = std::max(.9f, .4f * o.f.haut), L = std::min(l, loin); V3 e = q - o.f.p; return std::hypot(e[0], e[2]) / (L + .4f * std::min({o.f.large, .35f * serre, loin})) + std::max(0.f, std::fabs(e[1] - .4f * std::min(o.f.monte, .8f * serre)) - .4f * std::min(o.f.monte, .8f * serre)) / (1.3f * l); }  // une flamme ne grandit pas sans fin : au-delà d'un mètre, ce qui brûle plus loin en porte une autre
    static float peindre(const FoyerFeu& o) { float L = o.taille(); return 2 * (o.large + .12f * L) * (L + o.monte); }  // ce qu'elle couvre à l'image : chaque point coûte à peu près autant, petite ou grande
    void grouper(float dt) {
        for (auto& o : feux) { o.sp = o.sn = {}; o.sw = o.sy2 = o.sx2 = o.sz2 = o.sxz = o.sr = o.ss = 0; o.bas = 1e9f; }
        for (auto& g : grains) if (g.w > 15) {
            FoyerS* b = nullptr; float mieux = 1e9f;
            for (auto& o : feux) if (!o.cede) { float d = voisin(o, g.site) * (o.f.id == g.foyer ? .6f : 1); if (d < mieux) { mieux = d; b = &o; } }
            if ((!b || mieux > 1) && int(feux.size()) < FOYERS_SOLIDES) { feux.push_back({}); b = &feux.back(); b->f.p = g.site; b->f.id = feuSuivant++; b->f.haut = .1f; }
            g.foyer = b->f.id; float w = g.w; b->sw += w; b->sp += g.site * w; b->sn += g.face * w; b->sx2 += w * g.site[0] * g.site[0]; b->sy2 += w * g.site[1] * g.site[1]; b->sz2 += w * g.site[2] * g.site[2]; b->sxz += w * g.site[0] * g.site[2]; b->sr += w * g.portee; b->ss += w * TABLE[COMBUSTIBLES[g.type].rang].suie; b->bas = std::min(b->bas, g.site[1]);
        } else g.foyer = 0;
        if (feux.empty()) { serre = 1; return; }
        float cout = 0; int nl = 0; V3 lo{1e9f, 1e9f, 1e9f}, hi = lo * -1; float tout = 0;
        for (auto& o : feux) {
            auto& f = o.f; float k = std::min(1.f, dt / .45f);
            if (o.sw > 0) {
                V3 m = o.sp * (1 / o.sw); float vy = std::sqrt(std::max(0.f, o.sy2 / o.sw - m[1] * m[1])), vh = std::sqrt(std::max(0.f, (o.sx2 + o.sz2) / o.sw - m[0] * m[0] - m[2] * m[2])), r = o.sr / o.sw;
                V3 pied{m[0], std::max(o.bas - .5f * std::min(r, .1f), m[1] - vy * 1.3f - .4f * std::min(r, .4f)), m[2]}; float large = borne(1.25f * vh + .75f * r, .03f, 1.6f), monte = 2.6f * vy + .8f * std::min(r, .4f);
                // Des planches qui brûlent des deux côtés n'ont plus de face, mais elles dessinent un mur ; un mur et le bout de plancher à son pied aussi, s'il est grand. Plus épais que ça, c'est un volume : elle reste dedans.
                V3 pan{}; { const float xx = o.sx2 / o.sw - m[0] * m[0], zz = o.sz2 / o.sw - m[2] * m[2], xz = o.sxz / o.sw - m[0] * m[2], q = std::hypot(.5f * (xx - zz), xz), l1 = .5f * (xx + zz) + q, l2 = std::max(0.f, .5f * (xx + zz) - q);
                    if (l1 > .02f) { const float a = .5f * std::atan2(2 * xz, xx - zz); pan = V3{-std::sin(a), 0, std::cos(a)} * borne((1 - std::sqrt(l2 / l1) - .35f + .20f * borne((std::sqrt(l1) - .35f) / .25f, 0, 1)) / .35f, 0, 1) * borne((.60f - std::sqrt(l2)) / .18f, 0, 1); if (pan[0] * f.pan[0] + pan[2] * f.pan[2] < 0) pan = pan * -1.f; pan[1] = std::sqrt(l2); } }
                if (o.neuf) { f.pan = pan; f.p = pied; f.large = large; f.monte = monte; f.n = o.sn * (1 / o.sw); f.sombre = noirceur(o.ss / o.sw); o.neuf = false; f.watts = .1f * o.sw; }
                float ab = 0; if (abri.pas > 0) while (ab < 5 && abrite(pied + V3{0, ab + .5f * abri.pas, 0}) > .42f) ab += abri.pas;
                f.abri += (ab - f.abri) * k; f.p = f.p + (pied - f.p) * k; f.large += (large - f.large) * k; f.monte += (monte - f.monte) * k; f.pan = f.pan + (pan - f.pan) * k; f.n = f.n + (o.sn * (1 / o.sw) - f.n) * k; f.sombre += (noirceur(o.ss / o.sw) - f.sombre) * k;
            }
            f.watts += (o.sw - f.watts) * std::min(1.f, dt / (o.sw > f.watts ? .5f : .7f)); f.haut = (hauteurDe(f.watts, f.large) + .6f * f.monte * borne(f.watts / 3000, 0, 1)) * (.25f + .75f * borne(f.watts / (5e4f * f.large * std::max(f.monte, f.large)), 0, 1));  // contre une paroi, elle part du bas de ce qui brûle et en dépasse le haut
            if (!tuyaux.empty()) contenir(f);
            f.part = 1; cout += peindre(f); nl += f.langues(); tout += f.watts; for (int k = 0; k < 3; ++k) { lo[k] = std::min(lo[k], f.p[k] - (k == 1 ? 0 : f.large)); hi[k] = std::max(hi[k], f.p[k] + (k == 1 ? .6f * f.monte : f.large)); }
        }
        for (auto& o : feux) o.f.part = std::min(1.f, float(LANGUES_SOLIDES) / nl);  // le temps qu'elles se rassemblent, chacune en montre moins
        FoyerFeu seul; seul.large = borne(.5f * std::hypot(hi[0] - lo[0], hi[2] - lo[2]), .03f, 4); seul.haut = hauteurDe(tout, seul.large) + hi[1] - lo[1]; float permis = 2 * (seul.large + .12f * seul.haut) * seul.haut * .65f;
        const float exces = feux.size() > 1 ? std::max(nl / (.8f * LANGUES_SOLIDES), cout / permis) : 0; serre = borne(serre * (exces > 1 ? 1 + (2 + 20 * (exces - 1)) * dt : 1 - .05f * dt), 1, 6);  // un feu qui prend d'un coup se rassemble aussi vite
        // Deux flammes devenues voisines : la plus forte prend la suite, l'autre s'éteint en fondu.
        for (size_t a = 0; a < feux.size(); ++a) for (size_t b = 0; b < feux.size(); ++b) if (a != b && !feux[a].cede && !feux[b].cede && feux[a].f.watts > feux[b].f.watts && feux[b].sw > 0 && feux[a].sw > 0 && voisin(feux[a], feux[b].f.p) < .55f) { for (auto& g : grains) if (g.foyer == feux[b].f.id) g.foyer = feux[a].f.id; feux[b].cede = true; }
        // Serrées au plus et la borne encore dépassée : les deux plus proches n'en font plus qu'une, sinon deux grandes flammes à deux mètres l'une de l'autre ne se rejoindraient jamais. Celles qui s'éteignent déjà ne comptent pas.
        float vives = 0; for (auto& o : feux) if (!o.cede) vives += peindre(o.f);
        if (serre >= 6 && vives > permis) {
            FoyerS *garde = nullptr, *cede = nullptr; float pres = .95f;
            for (auto& a : feux) for (auto& b : feux) if (&a != &b && !a.cede && !b.cede && a.f.watts > b.f.watts && a.sw > 0 && b.sw > 0) if (float d = voisin(a, b.f.p); d < pres) { pres = d; garde = &a; cede = &b; }
            if (cede) { for (auto& g : grains) if (g.foyer == cede->f.id) g.foyer = garde->f.id; cede->cede = true; }
        }
        std::erase_if(feux, [](auto& o) { return o.sw <= 0 && o.f.watts < 15; });
    }

    // MARK: le vent et le souffle sur les flammes
    // Une onde qui passe pousse la flamme de côté. Assez forte, elle l'arrache de ce qui brûle : 20 kPa, au milieu des 14 à 35 kPa relevés sur des feux de bois et d'essence soufflés (estimation).
    static constexpr float ETEINT = 20e3f;
    void coucher(float dt) {
        for (auto& o : feux) {  // le vent la penche ; ce qu'un souffle a couché se relève en une demi-seconde
            V3 v = Feu::pencher(ventPres(o.f.p + V3{0, std::max(.5f * o.f.haut, o.f.abri + 2 * abri.pas), 0}), o.f.large, o.f.watts, .5f); o.f.couche = v + (o.f.couche - v) * std::exp(-dt / .22f);
        }
        for (size_t i = 0; i < souffles.size(); ++i) {
            auto& s = souffles[i]; if (t - s.t0 > .5 || t <= s.t0) continue;
            const float r0 = s.front(t - dt), r1 = s.front(t); if (s.surpression(std::max(r0, .1f)) < 400) continue;
            auto passe = [&](V3 p, float& P, V3& u) { V3 e = p - s.p; float r = norme(e); if (r < r0 || r >= r1) return false; P = s.surpression(std::max(r, .05f)); float x = P / P0; u = e * (5 * x / 7 * 340 / std::sqrt(1 + 6 * x / 7) / std::max(r, .05f)); return true; };  // l'air derrière l'onde, Rankine et Hugoniot
            float P; V3 u;
            for (auto& b : bs) if (b.alpha < .15f && passe(b.p, P, u)) { float k = std::min(.35f, 30 / std::max(norme(u), 1.f)); b.v = b.v + u * k; if (P > ETEINT) b.carb = 0; }
            for (auto& o : feux) if (passe(o.f.p, P, u)) { V3 c{u[0] / 9, 0, u[2] / 9}; float n = norme(c); if (n > 2.5f) c = c * (2.5f / n); o.f.couche = o.f.couche + c; if (P > ETEINT) o.f.watts *= .3f; }
            if (r1 > 0) for (size_t i = 0; i < grains.size(); ++i) if (auto& g = grains[i]; g.la && (g.feu || g.rouge > .02f || brulis.bilan(int(i)).feu)) { Pose q; V3 ce, vi; int co; if (monde.grain(int(i), q, ce, vi, co) && passe(placer(q, g.p), P, u) && P > ETEINT) { g.feu = false; g.w = 0; g.reserve = 0; brulis.eteindre(int(i)); } }  // la braise reste : elle fume
            if (r1 > 0 && s.surpression(std::max(r0, .1f)) > ETEINT) brulis.eteindreHerbe([&](V3 p) { return passe(p, P, u) && P > ETEINT; });
            if (pose && surfFeu > 0) for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) if (float& q = c(feu, x, y); q > .25f && passe({coin[0] + (x + .5f) * D, .02f, coin[2] + (y + .5f) * D}, P, u) && P > ETEINT) q = 0;  // ce que la charge vient d'allumer elle-même n'a pas encore grandi : il reste
        }
    }
