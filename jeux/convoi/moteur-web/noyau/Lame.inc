// La lame : elle avance le long du trait et paie chaque bout de section qu'elle ouvre. Là où l'énergie s'épuise, elle s'arrête et laisse son entaille. Inclus dans Simulation.cpp.
constexpr float LAME = .0015f;       // demi-épaisseur du fer, m (une machette)
constexpr float PORTEE = .5f;         // ce que la lame atteint derrière la première chose qu'elle touche, m
constexpr float PART_RAIE = .10f;    // part de l'énergie qui raye ce que la lame n'ouvre pas (estimation)

static float voie(float epais) { return std::min(LAME + .01f * epais, .005f); }  // demi-largeur du trait dans du bois : le fer d'une machette dans une planche, le passage d'une tronçonneuse (un centimètre) dans un tronc

struct Plan2 { float x, y; };
// La section d'une coque par le plan de la lame, en coordonnées du plan autour de l'œil : contour convexe, dans l'ordre.
static std::vector<Plan2> contour(std::vector<Plan2> l) {
    std::sort(l.begin(), l.end(), [](Plan2 a, Plan2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
    if (l.size() < 3) return {};
    std::vector<Plan2> h(2 * l.size()); size_t k = 0;
    auto tourne = [](Plan2 o, Plan2 a, Plan2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
    for (size_t i = 0; i < l.size(); ++i) { while (k > 1 && tourne(h[k - 2], h[k - 1], l[i]) <= 0) --k; h[k++] = l[i]; }
    for (size_t i = l.size() - 1, bas = k + 1; i-- > 0;) { while (k >= bas && tourne(h[k - 2], h[k - 1], l[i]) <= 0) --k; h[k++] = l[i]; }
    h.resize(k > 1 ? k - 1 : 0);
    return h;
}
// Ce que le rayon d'angle t traverse du contour : d'où à où.
static bool corde(const std::vector<Plan2>& c, float t, float& r0, float& r1) {
    Plan2 d{std::cos(t), std::sin(t)}; r0 = 1e9f; r1 = -1e9f;
    for (size_t i = 0; i < c.size(); ++i) {
        Plan2 a = c[i], b = c[(i + 1) % c.size()]; float sa = d.x * a.y - d.y * a.x, sb = d.x * b.y - d.y * b.x;
        if ((sa < 0) == (sb < 0)) continue;
        float u = sa / (sa - sb), r = (a.x + (b.x - a.x) * u) * d.x + (a.y + (b.y - a.y) * u) * d.y; r0 = std::min(r0, r); r1 = std::max(r1, r);
    }
    return r1 > r0;
}

// Le bois se tranche fibre après fibre, sans filer : il s'entaille lui aussi d'un seul tenant, et une lame trop faible y laisse son trait.
static bool fibreux(const Matiere& m) { return m.fil > 0; }
static bool entaillable(const Matiere& m) { return m.cisaillement > 0 || fibreux(m); }
int Simulation::couper(V3 oeil, V3 a, V3 b, float energie) { return lamer(oeil, a, b, energie, nullptr); }
double Simulation::resistance(V3 oeil, V3 a, V3 b) { double faut = 0; lamer(oeil, a, b, 0, &faut); return faut; }
// `faut` : seulement compter ce que ce trait demande, sans rien toucher.
int Simulation::lamer(V3 oeil, V3 a, V3 b, float energie, double* faut) {
    if (!faut) { commencer(); lame_ = {}; }
    Vec3 o = v(oeil), d0 = v(a).Normalized(), d1 = v(b).Normalized(), n = d0.Cross(d1);
    if (n.Length() < 1e-4f) return 0;
    n = n.Normalized();
    const Vec3 b0 = n.Cross(d0); const float fin = std::atan2(d1.Dot(b0), d1.Dot(d0));
    auto& bi = in_->bi();
    struct Prise { int grain; Vec3 n; float d; bool dans; };               // un grain que le plan traverse
    struct Case { float t, r0, r1, aire, cout; int prise, piece; bool deja; float dt = 0; };  // un bout de sa section
    struct Partie { int ex, piece, grain; float ra = 0, rb = 0; float total = 0, fait = 0, t0 = 1e9f, t1 = -1e9f, r0 = 1e9f, r1 = -1e9f, epais = 0; bool touchee = false; };  // une pièce qui s'entaille d'un seul tenant
    std::vector<Prise> prises; std::vector<Case> cases; std::vector<Partie> parties;
    const size_t ng = grains_.size();
    std::vector<float> cote(ng, 0);  // côté du centre
    std::vector<char> traverse(ng, 0), coupe(ng, 0), marque(ng, 0), touche(in_->corps.size(), 0);
    if (!faut) vue_ = tete_;
    auto matiereDe = [&](int g) -> const Matiere& { return exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere]; };
    for (size_t i = 0; i < ng; ++i) {
        if (grains_[i].segment()) continue;
        const int c = in_->corpsDe[i];
        if (c < 0) continue;
        cote[i] = (in_->position(int(i)) - o).Dot(n);
        const auto& nappe = exemplaires_[grains_[i].exemplaire].actif->nappe; Tissu::Section toile;
        if (nappe && nappe->molle(grains_[i].morceau)) {  // la toile se tranche là où elle est, pas là où la fiche l'a dessinée
            const bool passe = tissu_->section(int(i), o, n, toile); if (toile.surface > 0) cote[i] = (toile.centre - o).Dot(n);
            if (!passe) continue;
            float t0 = 1e9f, t1 = -1e9f, r0 = 1e9f, r1 = -1e9f; Vec3 m = Vec3::sZero(), a = toile.points[0], b = a;
            for (auto& q : toile.points) { const Vec3 w = q - o; const float t = std::atan2(w.Dot(b0), w.Dot(d0)), r = w.Length(); if (t < t0) { t0 = t; a = q; } if (t > t1) { t1 = t; b = q; } r0 = std::min(r0, r); r1 = std::max(r1, r); m += w / float(toile.points.size()); }
            const float milieu = std::atan2(m.Dot(b0), m.Dot(d0)); if (milieu <= 0 || milieu >= fin) continue;
            const Matiere& x = exemplaires_[grains_[i].exemplaire].actif->matieres[grains_[i].matiere];
            const float aire = std::max((b - a).Length(), r1 - r0) * (x.epaisseur > 0 ? x.epaisseur : grains_[i].masse / (x.densite * toile.surface));
            cases.push_back({milieu, r0, r1, aire, aire * x.rupture, int(prises.size()), -1, false}); prises.push_back({int(i), toile.n, toile.d, true}); traverse[i] = 1; continue;
        }
        const RMat44 M = bi.GetWorldTransform(in_->corps[c]), inv = M.InversedRotationTranslation();
        const Vec3 nl = inv.Multiply3x3(n); const float d = nl.Dot(Vec3(inv * RVec3(o)));
        auto& B = in_->bouts[i]; std::vector<float> s; float lo = 1e9f, hi = -1e9f;
        for (auto& q : B.points) { s.push_back(q.Dot(nl) - d); lo = std::min(lo, s.back()); hi = std::max(hi, s.back()); }
        if (lo > -2e-4f || hi < 2e-4f) continue;
        std::vector<Plan2> l;
        for (size_t x = 0; x < s.size(); ++x) for (size_t y = x + 1; y < s.size(); ++y) if ((s[x] < 0) != (s[y] < 0)) {
            Vec3 w = Vec3(M * RVec3(B.points[x] + (B.points[y] - B.points[x]) * (s[x] / (s[x] - s[y])))) - o;
            if (w.Dot(d0) > 1e-3f || w.Dot(d1) > 1e-3f) l.push_back({w.Dot(d0), w.Dot(b0)});
        }
        auto C = contour(std::move(l)); if (C.size() < 3) continue;
        float t0 = 1e9f, t1 = -1e9f, r0 = 1e9f, r1 = -1e9f, aire = 0, mx = 0, my = 0;
        for (size_t k = 0; k < C.size(); ++k) {
            Plan2 p = C[k], q = C[(k + 1) % C.size()]; float t = std::atan2(p.y, p.x), r = std::hypot(p.x, p.y);
            t0 = std::min(t0, t); t1 = std::max(t1, t); r0 = std::min(r0, r); r1 = std::max(r1, r); aire += .5f * (p.x * q.y - p.y * q.x); mx += p.x / C.size(); my += p.y / C.size();
        }
        if (aire < 1e-9f || t1 <= 0 || t0 >= fin) continue;
        const Grain& G = grains_[i]; const Actif& A = *exemplaires_[G.exemplaire].actif; const Matiere& m = A.matieres[G.matiere];
        const float plein = std::clamp(G.masse / (m.densite * B.coque->GetVolume()), .002f, 1.f), milieu = std::atan2(my, mx), rm = std::hypot(mx, my);
        const bool verre = m.trempe > 0 || m.etoile > 0, suit = entaillable(m) || verre;
        const int rang = int(prises.size());
        prises.push_back({int(i), nl, d, milieu > 0 && milieu < fin}); traverse[i] = 1;
        if (!suit) { if (prises.back().dans) cases.push_back({milieu, r0, r1, aire * plein, aire * plein * m.rupture, rang, -1, false}); else traverse[i] = 0; continue; }
        auto P = std::find_if(parties.begin(), parties.end(), [&](auto& x) { return x.ex == G.exemplaire && x.piece == G.piece && in_->corpsDe[x.grain] == c; });
        if (P == parties.end()) { parties.push_back({G.exemplaire, G.piece, int(i)}); P = parties.end() - 1; }
        const float mince = std::min((t1 - t0) * rm, aire / std::max((t1 - t0) * rm, 1e-6f)), epais = m.epaisseur > 0 ? m.epaisseur : plein * mince;
        P->epais = std::max(P->epais, m.epaisseur > 0 || m.gaz > 0 ? epais : mince);  // un pneu est creux : sa paroi seule compte
        std::vector<const Marque*> avant; for (auto* x : marques(G.exemplaire, G.piece)) if (x->genre == Cede::Entaille && x->branches == 0) avant.push_back(x);
        const int N = std::clamp(int((t1 - t0) * rm / (epais < .003f ? .003f : .001f)), 6, 300); const float dt = (t1 - t0) / N;
        for (int k = 0; k < N; ++k) {
            const float t = t0 + (k + .5f) * dt; float q0, q1; if (!corde(C, t, q0, q1)) continue;
            Case x{t, q0, q1, .5f * (q1 * q1 - q0 * q0) * dt * plein, 0, rang, int(P - parties.begin()), false, dt};
            const Vec3 lieu = Vec3(inv * RVec3(o + (d0 * std::cos(t) + b0 * std::sin(t)) * (m.epaisseur > 0 ? q0 : .5f * (q0 + q1))));
            for (auto* e : avant) { Vec3 w = lieu - v(e->p); float s = w.Dot(v(e->axe)), z = w.Dot(v(e->axe).Cross(v(e->n))); x.deja |= std::fabs(w.Dot(v(e->n))) < .012f && std::fabs(v(e->n).Dot(nl)) > .96f && s > -.003f && s < e->longueur + .001f && z > e->pres - .01f && z < e->loin + .01f; }
            P->total += x.aire; if (x.deja) P->fait += x.aire;
            // Trancher un métal, c'est le faire filer de chaque côté du fil : la force monte avec la profondeur, puis plafonne quand tout le reste cède. Un verre, lui, doit être broyé sur la largeur du fer.
            x.cout = x.deja ? 0 : x.aire * (m.rupture + (verre ? 2 * LAME * m.resistance : m.cisaillement * std::min((k + .5f) * dt * rm, .5f * epais)));
            cases.push_back(x);
        }
    }
    // Un lien entre deux grains que le plan sépare sans les traverser.
    struct Attache { float t; int lien; }; std::vector<Attache> attaches;
    for (size_t k = 0; k < liens_.size(); ++k) {
        auto& x = liens_[k];
        if (x.rompu || in_->corpsDe[x.a] < 0 || in_->corpsDe[x.b] < 0 || traverse[x.a] || traverse[x.b] || cote[x.a] * cote[x.b] >= 0) continue;
        Vec3 w = Vec3(bi.GetWorldTransform(in_->corps[in_->corpsDe[x.a]]) * RVec3(v(x.centre))) - o; float t = std::atan2(w.Dot(b0), w.Dot(d0));
        if (t > 0 && t < fin) cases.push_back({t, w.Length(), 0, 0, tenue(x), -1 - int(k), -1, false});
    }
    {   // Une lame a une longueur : ce qui est loin derrière la première chose touchée reste hors d'atteinte.
        constexpr int N = 160; std::array<float, N> pres; pres.fill(1e9f); auto rang = [&](float t) { return std::clamp(int(t / fin * N), 0, N - 1); };
        for (auto& x : cases) if (x.t > 0 && x.t < fin) for (int k = rang(x.t - .5f * x.dt); k <= rang(x.t + .5f * x.dt); ++k) pres[k] = std::min(pres[k], x.r0);
        std::vector<char> prise(parties.size(), 0);  // un tronc plus épais que la lame se reprend de l'autre côté : le bois qu'elle atteint s'ouvre sur deux longueurs
        for (auto& x : cases) if (x.piece >= 0 && x.t > 0 && x.t < fin && x.r0 <= pres[rang(x.t)] + PORTEE && fibreux(matiereDe(parties[x.piece].grain))) prise[x.piece] = 1;
        std::erase_if(cases, [&](auto& x) { return x.t > 0 && x.t < fin && x.r0 > pres[rang(x.t)] + PORTEE * (x.piece >= 0 && prise[x.piece] ? 2 : 1); });
    }
    std::sort(cases.begin(), cases.end(), [](auto& x, auto& y) { return x.t < y.t; });

    if (faut) {
        double E = 0; std::vector<char> paye(parties.size(), 0);
        for (auto& x : cases) if (x.t > 0 && x.t < fin) {
            if (x.piece >= 0) if (const Matiere& m = exemplaires_[parties[x.piece].ex].actif->matieres[grains_[parties[x.piece].grain].matiere]; m.trempe > 0) { if (!paye[x.piece]) E += m.seuil; paye[x.piece] = 1; continue; }
            E += x.cout;
        }
        *faut = E / (1 - PART_RAIE); return 0;
    }

    // MARK: la lame avance
    const float recue = energie, raie = PART_RAIE * energie; energie -= raie;
    float front = fin;
    std::vector<char> glisse(parties.size(), 0);
    struct Seul { int g; float r0, r1; }; std::vector<Seul> seuls;  // tranchés d'un coup, sans entaille
    for (auto& x : cases) {
        if (x.t <= 0) continue;
        if (x.t >= fin) break;
        Partie* P = x.piece >= 0 ? &parties[x.piece] : nullptr;
        if (P && glisse[x.piece]) continue;
        const int g = x.prise >= 0 ? prises[x.prise].grain : -1;
        if (P && !P->touchee) if (const Matiere& m = matiereDe(g); m.trempe > 0 || m.etoile > 0) {
            if (energie < m.seuil) { glisse[x.piece] = 1; lame_.glisse = true; continue; }  // plus dur que la lame
            P->touchee = true;
            if (m.trempe > 0) { energie -= m.seuil; glisse[x.piece] = 1; marque[g] = 1; eclatent_.push_back(P->ex); eclatent_.push_back(P->piece); continue; }
            // Le verre se fend devant la lame bien avant de se laisser ouvrir ; son film le tient.
            float t0 = 1e9f, t1 = -1e9f, r0 = 1e9f, r1 = -1e9f;
            for (auto& y : cases) if (y.piece == x.piece && y.t >= x.t && y.t < fin) { t0 = std::min(t0, y.t); t1 = std::max(t1, y.t); r0 = std::min(r0, y.r0); r1 = std::max(r1, y.r1); }
            const float lg = FISSURE_LENTE * energie / (m.epaisseur * m.etoile), tout = (t1 - t0) * .5f * (r0 + r1); if (lg < tout) t1 = t0 + (t1 - t0) * lg / tout;
            entailler(prises[x.prise].grain, v(o), v(d0), v(b0), v(n), t0, t1, r0, r1, 2, std::clamp(std::cbrt(energie), 1.f, 16.f), 0); marque[g] = 1; ++lame_.entailles;
        }
        if (x.cout > energie) {
            front = x.t; lame_.arretee = true; lame_.grain = g >= 0 ? g : liens_[-1 - x.prise].a;
            if (P && entaillable(matiereDe(g))) {
                const float u = energie / x.cout, t = x.t + (u - .5f) * x.dt;  // elle s'arrête au milieu de ce bout
                if (x.t - .5f * x.dt < P->t0) { P->t0 = x.t - .5f * x.dt; P->ra = x.r0; } if (t > P->t1) { P->t1 = t; P->rb = x.r0; } P->r0 = std::min(P->r0, x.r0); P->r1 = std::max(P->r1, x.r1); P->fait += u * x.aire; front = t; lame_.epaisseur = P->epais; lame_.profondeur = P->epais * std::min(1.f, P->fait / P->total); }  // de biais, le trait est plus long que la barre n'est épaisse
            energie = 0;
            break;  // la lame reste coincée ici
        }
        energie -= x.cout;
        if (x.prise < 0) { auto& L = liens_[-1 - x.prise]; L.rompu = true; touche[in_->corpsDe[L.a]] = std::max<char>(1, touche[in_->corpsDe[L.a]]); continue; }
        if (!P) { coupe[g] = 1; seuls.push_back({g, x.r0, x.r1}); continue; }
        P->touchee = true;
        if (!x.deja) { P->fait += x.aire; if (x.t - .5f * x.dt < P->t0) { P->t0 = x.t - .5f * x.dt; P->ra = x.r0; } if (x.t + .5f * x.dt > P->t1) { P->t1 = x.t + .5f * x.dt; P->rb = x.r0; } P->r0 = std::min(P->r0, x.r0); P->r1 = std::max(P->r1, x.r1); }
    }

    // MARK: ce qu'elle laisse
    std::vector<char> tranchee(parties.size(), 0);
    for (size_t k = 0; k < parties.size(); ++k) {
        auto& P = parties[k]; const Matiere& m = matiereDe(P.grain);
        if (P.t1 < P.t0 || m.trempe > 0) continue;
        if (m.epaisseur > 0) {  // la paroi d'un réservoir fuit tout le long de la fente
            const float l = std::max(P.t1 - P.t0, 1e-4f) * .5f * (P.ra + P.rb); const int n = std::clamp(int(l / .03f), 1, 8); const RMat44 inv = bi.GetWorldTransform(in_->corps[in_->corpsDe[P.grain]]).InversedRotationTranslation();
            for (int i = 0; i < n; ++i) { const float u = (i + .5f) / n, t = P.t0 + (P.t1 - P.t0) * u; feu_->percer(P.ex, v(Vec3(inv * RVec3(o + (d0 * std::cos(t) + b0 * std::sin(t)) * (P.ra + (P.rb - P.ra) * u)))), std::sqrt(2 * LAME * l / n / JPH_PI)); }
        }
        if (P.fait > .97f * P.total) {
            tranchee[k] = 1;  // reposées l'une sur l'autre, les moitiés montrent encore par où la lame est passée
            for (auto& x : cases) if (x.piece == int(k)) { P.r0 = std::min(P.r0, x.r0); P.r1 = std::max(P.r1, x.r1); if (x.t - .5f * x.dt < P.t0) { P.t0 = x.t - .5f * x.dt; P.ra = x.r0; } if (x.t + .5f * x.dt > P.t1) { P.t1 = x.t + .5f * x.dt; P.rb = x.r0; } }  // finie en plusieurs fois, la coupe se voit d'un bord à l'autre
            if (entaillable(m)) entailler(P.grain, v(o), v(d0), v(b0), v(n), P.t0, P.t1, P.r0, P.r1, 1, fibreux(m) ? voie(P.epais) : LAME, 0, P.ra, P.rb);
            continue;
        }
        if (m.etoile > 0) continue;
        const float lg = std::max(P.t1 - P.t0, 1e-4f) * .5f * (P.r0 + P.r1);
        const bool souple = m.rigidite < 1e9f; const float creux = m.epaisseur > 0 ? std::min(.014f, 2.2e-4f * std::sqrt(recue)) : 0;
        const float ouvre = fibreux(m) ? voie(P.epais) : souple ? LAME + std::min(.006f, .025f * lg) : LAME + .16f * creux;  // le caoutchouc tendu bâille ; la tôle s'écarte
        entailler(P.grain, v(o), v(d0), v(b0), v(n), P.t0, P.t1, P.r0, P.r1, 0, ouvre, creux, m.epaisseur > 0 ? P.ra : 0, P.rb);
        marque[P.grain] = 1; ++lame_.entailles;
        if (m.gaz > 0) for (auto& q : pneus_) if (q.exemplaire == P.ex && q.piece == P.piece) q.fuite += ouvre * lg;
    }
    // Une pièce entière d'un côté à l'autre : elle se sépare.
    for (auto& x : cases) if (x.piece >= 0 && x.prise >= 0 && tranchee[x.piece]) coupe[prises[x.prise].grain] = 1;
    // Ce qu'elle n'ouvre pas, elle le raye, sur la première chose qu'elle touche.
    if (raie > 0) {
        constexpr int N = 160; std::array<const Case*, N> pres{};
        for (auto& x : cases) if (x.t > 0 && x.t < fin && x.r1 > 0) { auto& p = pres[std::min(N - 1, int(x.t / fin * N))]; if (!p || x.r0 < p->r0) p = &x; }
        struct Trait { float t0 = 1e9f, t1 = -1e9f, r0 = 1e9f, r1 = -1e9f, ra = 0, rb = 0; }; std::vector<Trait> l(parties.size()); float lg = 0;
        for (auto* p : pres) if (p && p->piece >= 0 && p->t >= front && !tranchee[p->piece] && entaillable(matiereDe(parties[p->piece].grain))) { auto& T = l[p->piece]; if (p->t < T.t0) { T.t0 = p->t; T.ra = p->r0; } if (p->t > T.t1) { T.t1 = p->t; T.rb = p->r0; } T.r0 = std::min(T.r0, p->r0); T.r1 = std::max(T.r1, p->r0); lg += fin / N * p->r0; }
        for (size_t k = 0; k < l.size(); ++k) if (l[k].t1 > l[k].t0) {
            const Matiere& m = matiereDe(parties[k].grain); const float h = std::sqrt(2 * raie / ((m.cisaillement > 0 ? m.cisaillement : m.resistance) * std::max(lg, .01f)));
            if (h > 8e-6f) entailler(parties[k].grain, v(o), v(d0), v(b0), v(n), l[k].t0, l[k].t1, l[k].r0, l[k].r1 + .004f, 1, std::clamp(4 * h, .0005f, LAME), 0, l[k].ra, l[k].rb);
        }
    }
    int tranches = 0;
    // Tailler les coques est presque tout le prix d'un coup de lame : plusieurs cœurs les taillent, puis les moitiés prennent leur place dans l'ordre.
    std::erase_if(prises, [&](auto& x) { return !coupe[x.grain]; });
    std::vector<Moities> moities(prises.size());
    // La scie emporte le bois qu'elle ouvre, sur la largeur de son trait. Les dernières fibres, elles, tiennent jusqu'au bout et cèdent sans être sciées :
    // la fente est ouverte de toute sa largeur du côté où la lame est entrée et finit à rien là où elle sort. Ce qui est au-dessus n'est plus porté du côté de l'entrée et y penche.
    struct Voie { float t0 = 1e9f, t1 = -1e9f, large = 1e9f, r = 0, aire = 0; }; std::vector<Voie> voies(exemplaires_.size());
    for (auto& x : cases) if (x.piece >= 0 && tranchee[x.piece] && fibreux(matiereDe(parties[x.piece].grain))) {
        auto& P = parties[x.piece]; auto& V = voies[P.ex]; V.t0 = std::min(V.t0, x.t - .5f * x.dt); V.t1 = std::max(V.t1, x.t + .5f * x.dt); V.large = std::min(V.large, voie(P.epais)); V.r += x.aire * .5f * (x.r0 + x.r1); V.aire += x.aire;
    }
    for (size_t k = 0; k < prises.size(); ++k) {
        const int g = prises[k].grain; auto& V = voies[grains_[g].exemplaire]; if (V.aire <= 0 || !fibreux(matiereDe(g))) continue;
        const Vec3 sortie = d0 * std::cos(V.t1) + b0 * std::sin(V.t1), entree = sortie.Cross(n);  // dans le plan, de la sortie vers l'entrée
        const float penche = V.large / std::max((V.t1 - V.t0) * V.r / V.aire, 2 * V.large);
        const RMat44 inv = bi.GetWorldTransform(in_->corps[in_->corpsDe[g]]).InversedRotationTranslation();
        for (int c = 0; c < 2; ++c) { const Vec3 l = inv.Multiply3x3((n - entree * (c ? -penche : penche)).Normalized()); moities[k].plans[c] = sm::Coupe{v(l), l.Dot(Vec3(inv * RVec3(o))), c ? -1 : 1}; }
    }
    chacune<1, 2>(2 * prises.size(), [&](size_t k) { auto& x = prises[k / 2]; tailler(x.grain, v(x.n), x.d, int(k % 2), moities[k / 2]); });
    for (size_t k = 0; k < prises.size(); ++k) {
        auto& x = prises[k];
        const int c = in_->corpsDe[x.grain]; touche[c] = std::max<char>(1, touche[c]);  // trop mince pour être tranché : il reste entier du côté où il est
        if (scinder(x.grain, v(x.n), x.d, &moities[k]) >= 0) { touche[c] = 2; ++tranches; }
    }
    lame_.tranches = tranches;
    // Ce qui relie encore les deux côtés là où la lame est passée est tranché aussi.
    auto signe = [&](int g) { return grains_[g].parent >= 0 && g >= int(ng) ? float(grains_[g].coupe.cote) : cote[g]; };
    for (auto& x : liens_) {
        if (x.rompu || (x.a < int(ng) && x.b < int(ng) && !coupe[x.a] && !coupe[x.b])) continue;
        bool fait = (x.a >= int(ng) || !traverse[x.a] || coupe[x.a]) && (x.b >= int(ng) || !traverse[x.b] || coupe[x.b]);
        if (fait && signe(x.a) * signe(x.b) < 0) x.rompu = true;
    }
    for (size_t i = 0; i < ng; ++i) marque[i] |= coupe[i];
    bruitDeLame(marque, tranches, recue - energie);
    if (std::any_of(touche.begin(), touche.end(), [](char c) { return c; })) {
        std::vector<int> avant = in_->corpsDe;
        size_t nc = in_->corps.size();
        regrouper(touche);
        if (in_->corps.size() > nc) {
            Elans e{std::vector<Vec3>(grains_.size()), {}, std::vector<Vec3>(grains_.size(), Vec3::sZero())};
            for (size_t i = 0; i < grains_.size(); ++i) {
                if (avant[i] < 0 || !touche[avant[i]]) continue;
                e.pos[i] = in_->position(int(i));
                e.elan[i] = n * (signe(int(i)) > 0 ? ECART_LAME : -ECART_LAME);
            }
            // Chaque bout part d'un bloc : pas de rotation due à la répartition des grains.
            for (size_t c = 0; c < in_->corps.size(); ++c) {
                Vec3 q = Vec3::sZero(); float m = 0;
                for (int i : in_->membres[c]) { q += e.elan[i] * grains_[i].masse; m += grains_[i].masse; }
                for (int i : in_->membres[c]) e.elan[i] = q / m;
            }
            pousser(e);
        }
        tissu_->trancher(tete_);
    }
    // La toile d'un sac s'ouvre sur tout le trait ; tendue par son sable, elle bâille.
    auto fendre = [&](int g, float t0, float t1, float r0, float r1) { feu_->fendre(g, v(o), v(d0), v(b0), t0, t1, r1, 2 * (LAME + std::min(.006f, .025f * (t1 - t0) * .5f * (r0 + r1)))); };
    for (auto& x : seuls) fendre(x.g, 0, front, x.r0, x.r1);
    for (auto& P : parties) if (P.t1 > P.t0) if (const Matiere& m = matiereDe(P.grain); m.trempe <= 0) feu_->fendre(P.grain, v(o), v(d0), v(b0), P.t0, P.t1, P.r1, 2 * (LAME + std::min(.006f, .025f * (P.t1 - P.t0) * .5f * (P.r0 + P.r1))));
    if (!eclatent_.empty()) { std::vector<char> t(in_->corps.size(), 0); if (eclater(t)) regrouper(t); bruitDeCasse(std::exchange(cedes_, {})); }
    return tranches;
}

// Pose la marque du passage de la lame entre deux angles, dans le repère de l'objet. genre : 0 ouverte, 1 raie, 2 fissure de verre (`large` : combien de branches).
void Simulation::entailler(int g, V3 oo, V3 dd, V3 bb, V3 nn, float t0, float t1, float r0, float r1, int genre, float large, float creux, float ra, float rb) {
    const Vec3 o = v(oo), d0 = v(dd), b0 = v(bb), n = v(nn);
    RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]).InversedRotationTranslation();
    auto rayon = [&](float t) { return d0 * std::cos(t) + b0 * std::sin(t); };
    const float rm = .5f * (r0 + r1);
    if (ra <= 0 || std::fabs(rb - ra) > 3 * (t1 - t0) * rm) ra = rb = rm;  // sur la face qu'on voit quand elle est connue : de biais, le milieu serait décalé
    const Vec3 p0 = o + rayon(t0) * ra, p1 = o + rayon(t1) * rb, m = rayon(.5f * (t0 + t1));
    Vec3 axe = (p1 - p0).NormalizedOr(n.Cross(m)); const Vec3 fond = axe.Cross(n);  // le long du regard, dans un sens ou l'autre
    Marque x{0, grains_[g].exemplaire, grains_[g].piece, Cede::Entaille, v(Vec3(inv * RVec3(p0 - axe * .002f))), v(inv.Multiply3x3(n)), v(inv.Multiply3x3(axe))};
    x.longueur = (p1 - p0).Length() + .004f; x.branches = genre; x.epaisseur = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].epaisseur;
    if (genre == 2) x.creux = large; else { x.rayon = large; x.creux = fond.Dot(m) > 0 ? creux : -creux; }
    x.pres = 1e9f; x.loin = -1e9f;
    for (float t : {t0, .5f * (t0 + t1), t1}) for (float r : {r0, r1}) { float z = (o + rayon(t) * r - p0).Dot(fond); x.pres = std::min(x.pres, z); x.loin = std::max(x.loin, z); }
    marquer(x);
    if (!genre && exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].flexion > 0) { in_->entames.resize(grains_.size(), 0); in_->entames[g] += std::max(0.f, x.loin - x.pres) * x.longueur; }
}
