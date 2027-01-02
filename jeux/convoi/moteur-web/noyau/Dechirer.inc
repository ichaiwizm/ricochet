// Un corps qu'on déchire : tant que rien ne le touche, il n'a que ses dix-neuf segments. Le coup les tranche là où il frappe, jamais ailleurs, et paie chaque section. Inclus dans Simulation.cpp.
constexpr float DECHIRE = 1.0e5f;      // J/m2 : peau, muscle et os arrachés sur toute une section (estimation : l'os et la peau des essais de rupture, comptés avec la cavité qu'il faut ouvrir)
constexpr float DECHIRE_TETE = .55f;   // part de ce prix pour une tête : close, elle éclate sous la pression (estimation)
constexpr int TRONCONS_MAX = 9;        // d'un segment
constexpr int TRONCONS_SOUFFLE = 5;    // d'un segment, quand tout le corps se défait à la fois
constexpr size_t DECHIRES_MAX = 420;   // tronçons de chair dans toute la scène ; au-delà un corps ne fait plus que tomber
constexpr float BOUT_MINI = .035f;     // m, ce qu'une balle met en miettes de part et d'autre de son trajet
constexpr float TIENT_DEBOUT = 700;    // J laissés dans la chair : au-delà il ne tient plus debout (réglé pour la troisième balle de pistolet) ; à la tête, quatre fois moins
constexpr float HABIT_TIENT = 6;       // J, l'attache d'un bout d'étoffe à la chair qu'il couvre, comme dans la fiche

static constexpr int PERE_SEGMENT[19] = {-1, 0, 1, 2, 3, 2, 5, 6, 7, 0, 9, 10, 2, 12, 13, 14, 0, 16, 17};

// De quel côté de toutes les coupes dont vient ce grain ce point au repos se trouve.
bool Simulation::contient(int g, V3 p) const {
    for (; grains_[g].parent >= 0; g = grains_[g].parent) { const auto& c = grains_[g].coupe; if ((v(p).Dot(v(c.n)) - c.d) * c.cote < 0) return false; }
    return true;
}
V3 Simulation::pivot(int ex, int s) const {
    const auto& x = exemplaires_[ex]; for (auto& l : x.actif->liaisons) if (l.muscle > 0 && l.b == s) return v(v(l.lieu) * x.echelle);
    return grains_[x.premierGrain + s].centre;
}

bool Simulation::demembre(int ex) const { for (auto& d : dechirures_) if (d.exemplaire == ex && d.t <= vue_ + 1e-9) return true; return false; }

uint32_t Simulation::arraches(int ex) const { uint32_t r = 0; for (auto& d : dechirures_) if (d.exemplaire == ex && d.segment > 0 && d.t <= vue_ + 1e-9) r |= 1u << d.segment; return r; }

// Le tronçon de chaque segment vu depuis ce grain : le sien, et ceux qui lui tiennent encore. Un segment parti suit celui qui le portait : la peau ne s'étire vers rien.
std::array<int, 19> Simulation::troncons(int g, double t) const {
    std::array<int, 19> r; r.fill(-1);
    const auto& T = in_->epoques[in_->images[rangImage(in_->images, t)].epoque].corpsDe; auto la = [&](int i) { return size_t(i) < T.size() && T[i] >= 0; };
    const int ex = grains_[g].exemplaire, g0 = exemplaires_[ex].premierGrain;
    std::array<std::vector<int>, 19> l;
    for (int s = 0; s < 19; ++s) if (la(g0 + s)) l[s].push_back(g0 + s);
    for (size_t i = g0 + exemplaires_[ex].actif->morceaux.size(); i < grains_.size(); ++i) if (grains_[i].exemplaire == ex && grains_[i].segment() && la(int(i))) l[grains_[i].morceau].push_back(int(i));
    int moi = -1, s0 = -1;
    if (grains_[g].segment()) moi = g, s0 = grains_[g].morceau;
    else if (la(g)) for (int s = 0; s < 19 && moi < 0; ++s) for (int i : l[s]) if (T[i] == T[g]) { moi = i; s0 = s; break; }
    if (moi < 0) return r;
    r[s0] = moi;
    auto coupe = [&](int s) { for (auto& d : dechirures_) if (d.exemplaire == ex && d.segment == s && d.t <= t + 1e-9) return true; return false; };
    auto chez = [&](int s, V3 p) { for (int i : l[s]) if (contient(i, p)) return i; return -1; };
    for (bool encore = true; encore;) {
        encore = false;
        for (int s = 1; s < 19; ++s) {
            const int p = PERE_SEGMENT[s]; if ((r[s] >= 0) == (r[p] >= 0) || coupe(s)) continue;
            const V3 q = pivot(ex, s); const int sait = r[s] >= 0 ? s : p, cherche = sait == s ? p : s;
            if (!contient(r[sait], q)) continue;
            if (const int i = chez(cherche, q); i >= 0) r[cherche] = i, encore = true;
        }
    }
    return r;
}
void Simulation::osDe(int g, std::vector<Pose>& os) const {
    const int ex = grains_[g].exemplaire; const auto& x = exemplaires_[ex]; auto r = troncons(g, vue_); os.clear();
    auto patron = [&](int i) { Pose p = i >= 0 ? poseVue(i) : Pose{}; for (auto& f : p.p) f /= x.echelle; return p; };
    int moi = -1; if (grains_[g].segment()) moi = g; else for (int i : r) if (i >= 0 && memeCorps(i, g)) moi = i;
    // Vers le tronc d'abord, puis vers les bouts : chacun prend la place du plus proche qui reste.
    std::array<int, 19> d = r;
    if (moi >= 0) { for (int s = grains_[moi].morceau; s >= 0; s = PERE_SEGMENT[s]) if (d[s] < 0) for (int f = 0; f < 19; ++f) if (PERE_SEGMENT[f] == s && d[f] >= 0) { d[s] = d[f]; break; } }
    for (int s = 0; s < 19; ++s) if (d[s] < 0) d[s] = PERE_SEGMENT[s] >= 0 && d[PERE_SEGMENT[s]] >= 0 ? d[PERE_SEGMENT[s]] : moi;
    for (int s = 0; s < 19; ++s) os.push_back(patron(d[s]));
    toile(ex, os);
}
bool Simulation::memeCorps(int a, int b) const { const auto& T = in_->epoques[in_->images[rangImage(in_->images, vue_)].epoque].corpsDe; return size_t(a) < T.size() && size_t(b) < T.size() && T[a] >= 0 && T[a] == T[b]; }
bool Simulation::manque(int ex, int s) const {
    if (ex < 0 || size_t(ex) >= exemplaires_.size() || s < 0 || s > 18) return false;
    if (std::none_of(dechirures_.begin(), dechirures_.end(), [&](auto& d) { return d.exemplaire == ex; })) return false;
    const int g0 = exemplaires_[ex].premierGrain; int thorax = in_->corpsDe[g0 + 2] >= 0 ? g0 + 2 : -1; float gros = 0;
    if (thorax < 0) for (size_t i = g0; i < grains_.size(); ++i) if (grains_[i].exemplaire == ex && grains_[i].segment() && grains_[i].morceau == 2 && in_->corpsDe[i] >= 0 && grains_[i].masse > gros) gros = grains_[i].masse, thorax = int(i);
    if (thorax < 0) return true;
    const int k = segmentVu(thorax, s);
    return k < 0 || (k != g0 + s && grains_[k].masse < .5f * grains_[g0 + s].masse);  // moins d'une moitié encore attachée : un moignon, plus un membre ni une tête
}
// À la tête du temps, avant même que l'image ne soit gardée : le tronçon de `s` encore relié à ce grain, ou -1.
int Simulation::segmentVu(int depuis, int s) const {
    const int ex = grains_[depuis].exemplaire; std::array<int, 19> r; r.fill(-1); r[grains_[depuis].morceau] = depuis;
    for (bool encore = true; encore;) { encore = false; meca_->muscles(ex, [&](int a, int b) { if (in_->corpsDe[a] < 0 || in_->corpsDe[b] < 0) return; const int A = grains_[a].morceau, B = grains_[b].morceau; if (r[A] == a && r[B] < 0) r[B] = b, encore = true; else if (r[B] == b && r[A] < 0) r[A] = a, encore = true; }); }
    return r[s];
}

// Ce que ce segment offre à la coupe : l'axe du membre, et sa section moyenne.
float Simulation::section(int g, V3& axe) const {
    const int ex = grains_[g].exemplaire, s = grains_[g].morceau; Vec3 a = Vec3::sAxisY();
    if (s >= 5) { const int fils = s == 8 || s == 11 || s == 15 || s == 18 ? -1 : s + 1; a = (fils > 0 ? v(pivot(ex, fils)) : v(grains_[exemplaires_[ex].premierGrain + s].centre)) - v(pivot(ex, s)); a = a.NormalizedOr(Vec3::sAxisY()); }
    float lo = 1e9f, hi = -1e9f; for (auto& p : in_->bouts[g].points) { const float u = p.Dot(a); lo = std::min(lo, u); hi = std::max(hi, u); }
    axe = v(a); return in_->bouts[g].volume / std::max(hi - lo, .01f);
}

// Combien d'énergie il faut pour séparer ce segment à cet endroit.
float Simulation::tientA(int g) const { V3 axe; return section(g, axe) * DECHIRE * (grains_[g].morceau == 4 ? DECHIRE_TETE : 1); }

// Tranche un segment autour de `o` (monde), tant que `E` paie. Rend ce qui reste ; `l` reçoit les tronçons, vide si rien n'a cédé.
float Simulation::dechirer(int g, V3 ou, V3 sens, float E, std::vector<int>& l, int troncons) {
    l.clear(); if (!grains_[g].segment() || in_->corpsDe[g] < 0) return E;
    size_t chairs = 0; for (size_t i = 0; i < grains_.size(); ++i) chairs += grains_[i].parent >= 0 && grains_[i].segment() && in_->corpsDe[i] >= 0;
    if (chairs + TRONCONS_MAX > DECHIRES_MAX || grains_.size() + 64 >= MORCEAUX_MAX) return E;
    V3 axe_; const float A = section(g, axe_), prix = DECHIRE * (grains_[g].morceau == 4 ? DECHIRE_TETE : 1); if (E < A * prix) return E;
    const int ex = grains_[g].exemplaire, corps = in_->corpsDe[g], s0 = grains_[g].morceau; const Vec3 axe = v(axe_);
    const RMat44 inv = in_->bi().GetWorldTransform(in_->corps[corps]).InversedRotationTranslation(); Vec3 o = Vec3(inv * RVec3(v(ou))); const Vec3 d = inv.Multiply3x3(v(sens)).NormalizedOr(Vec3::sAxisX());
    float lo = 1e9f, hi = -1e9f; for (auto& p : in_->bouts[g].points) { const float u = p.Dot(axe); lo = std::min(lo, u); hi = std::max(hi, u); }
    const float marge = std::min(.16f * (hi - lo), .05f); o += axe * (std::clamp(o.Dot(axe), lo + marge, hi - marge) - o.Dot(axe));
    // Les coques se partagent, leurs masses aussi ; l'inertie de chacune se relit sur sa forme.
    const size_t avant = grains_.size(); struct Plan { Vec3 n; float d; }; std::vector<Plan> plans;
    auto trancher = [&](int k, Vec3 n, float q) {
        const int h = scinder(k, v(n), q, nullptr, true); if (h < 0) return -1;
        for (int i = h; i < h + 2; ++i) { const MassProperties m = in_->bouts[i].coque->GetMassProperties(); const float f = grains_[i].masse / std::max(m.mMass, 1e-9f); grains_[i].inertie = {std::max(1e-7f, m.mInertia(0, 0) * f), std::max(1e-7f, m.mInertia(1, 1) * f), std::max(1e-7f, m.mInertia(2, 2) * f)}; }
        *std::find(l.begin(), l.end(), k) = h; l.push_back(h + 1); return h;
    };
    l.push_back(g);
    const Vec3 biais = (axe + .28f * (d - axe * d.Dot(axe))).Normalized();
    int h = trancher(g, biais, biais.Dot(o)); if (h < 0) { l.clear(); return E; }
    plans.push_back({biais, biais.Dot(o)}); E -= A * prix;
    // De chaque côté, ce que la balle broie : une tranche mince, puis ses quartiers.
    std::vector<std::pair<int, float>> suite{{h, 1.f}, {h + 1, -1.f}}; std::vector<int> galettes;
    for (auto [k, c] : suite) if (E >= .7f * A * prix && int(l.size()) < troncons) {
        const Vec3 n = (axe - .2f * c * (d - axe * d.Dot(axe))).Normalized(); const float q = n.Dot(o) + c * BOUT_MINI * exemplaires_[ex].echelle; float a = 1e9f, b = -1e9f; for (auto& p : in_->bouts[k].points) { a = std::min(a, p.Dot(n) - q); b = std::max(b, p.Dot(n) - q); }
        if (c > 0 ? b < .05f : a > -.05f) { galettes.push_back(k); continue; }
        if (const int x = trancher(k, n, q); x >= 0) { E -= .7f * A * prix; plans.push_back({n, q}); galettes.push_back(c > 0 ? x + 1 : x); }
    }
    const Vec3 flanc = axe.Cross(d).NormalizedOr(axe.GetNormalizedPerpendicular());
    for (size_t k = 0; k < galettes.size() && int(l.size()) < troncons; ++k) {
        const int x = galettes[k]; if (grains_[x].volume < 4e-5f) continue;
        AABox b; for (auto& p : in_->bouts[x].points) b.Encapsulate(p);
        const float cout = prix * grains_[x].volume / b.GetSize().ReduceMax(); if (E < cout) break;
        const float a = float((x * 137) % 100) / 100 - .5f + (k > 1 ? 1.5f : 0); const Vec3 n = (flanc * std::cos(a) + d * std::sin(a) + .25f * axe).Normalized();
        if (const int y = trancher(x, n, n.Dot(in_->bouts[x].centre)); y >= 0) { E -= cout; galettes.push_back(y); galettes.push_back(y + 1); }
    }
    // Un bout long, plus loin du coup, casse à son tour si l'énergie n'est pas épuisée : tout le segment part en morceaux.
    for (bool encore = true; encore && E > 1.5f * A * prix && int(l.size()) < troncons;) {
        encore = false; const int x = *std::max_element(l.begin(), l.end(), [&](int a, int b) { return grains_[a].volume < grains_[b].volume; }); if (grains_[x].volume < 3e-4f) break;
        AABox b; for (auto& p : in_->bouts[x].points) b.Encapsulate(p); Vec3 n = Vec3::sZero(); n.SetComponent(b.GetSize().GetHighestComponentIndex(), 1); const float a = float((x * 61) % 360) * JPH_PI / 180; n = (n + .3f * Vec3(std::cos(a), std::sin(a), std::cos(2 * a))).Normalized();
        const float cout = prix * grains_[x].volume / b.GetSize().ReduceMax(); if (E < cout) break;
        const float q = n.Dot(in_->bouts[x].centre); if (trancher(x, n, q) >= 0) { E -= cout; encore = true; if (s0 < 5) plans.push_back({n, q}); }
    }
    // L'étoffe se déchire où la chair s'ouvre ; le métal et les objets rangés restent entiers, du côté où ils sont.
    std::vector<int> habits; for (size_t i = 0; i < avant; ++i) if (in_->corpsDe[i] == corps && !grains_[i].segment()) habits.push_back(int(i));
    for (auto& p : plans) for (size_t k = 0, n = habits.size(); k < n; ++k) {
        const int x = habits[k]; const auto& m = exemplaires_[ex].actif->matieres[grains_[x].matiere]; if (grains_[x].molle || m.limite > 0 || m.cisaillement <= 0) continue;
        float a = 1e9f, b = -1e9f; for (auto& q : in_->bouts[x].points) { a = std::min(a, q.Dot(p.n) - p.d); b = std::max(b, q.Dot(p.n) - p.d); }
        if (a > -.006f || b < .006f) continue;
        if (const int y = scinder(x, v(p.n), p.d); y >= 0) { habits[k] = y; habits.push_back(y + 1); }
    }
    // Chaque habit suit la chair qu'il couvre.
    std::map<int, int> sur; for (int x : habits) if (in_->corpsDe[x] >= 0) {
        int mien = -1; float pres = 1e9f; for (int k : l) { if (contient(k, v(in_->bouts[x].centre))) { mien = k; break; } const float q = (in_->bouts[k].centre - in_->bouts[x].centre).LengthSq(); if (q < pres) pres = q, mien = k; }
        sur[x] = mien;
    }
    auto chair = [&](int i) { return std::find(l.begin(), l.end(), i) != l.end(); };
    std::map<int, float> tenait;
    for (auto& k : liens_) if (!k.rompu && in_->corpsDe[k.a] == corps && in_->corpsDe[k.b] == corps) {
        const bool a = chair(k.a), b = chair(k.b);
        if (a != b) { const int x = a ? k.b : k.a; if (auto it = sur.find(x); it != sur.end()) { tenait[x] += k.energie; k.rompu = true; } }
        else if (!a) { auto x = sur.find(k.a), y = sur.find(k.b); if (x != sur.end() && y != sur.end() && x->second != y->second) k.rompu = true; }
    }
    for (auto [x, e] : tenait) liens_.push_back({sur[x], x, 1.4e-4f, grains_[x].centre, false, std::max(e, HABIT_TIENT), v(axe)});
    dechirures_.push_back({tete_, ex, -1});
    return E;
}

// Une articulation lâche : rien ne relie plus ce segment à celui qui le porte.
void Simulation::arracher(int ex, int s) {
    if (s <= 0 || s > 18 || !meca_->arracher(ex, s)) return;
    dechirures_.push_back({tete_, ex, s});
}
// Il n'en reste plus un homme : ses muscles lâchent, où qu'il en soit.
void Simulation::amollir(int ex) { if (mene(ex)) rendre(ex, Sort::Tombe); else meca_->reprendre(ex, meca_->tenu(ex), true); }

// Une balle dans un segment : au-dessus de ce qu'il tient, elle l'ouvre. Avant que l'élan ne se partage. Rend un grain de chaque corps refait.
std::vector<int> Simulation::dechirer(Tir& t) {
    if (gore <= 0) return {};
    std::map<int, float> somme; std::map<int, size_t> premiere;
    for (size_t i = 0; i < t.traversees.size(); ++i) { const int g = t.traversees[i].grain; if (!grains_[g].segment() || in_->corpsDe[g] < 0) continue; somme[g] += t.traversees[i].energie; auto [it, neuf] = premiere.try_emplace(g, i); if (!neuf && t.traversees[i].energie > t.traversees[it->second].energie) it->second = i; }
    // Ce qu'il a reçu s'ajoute : au bout du compte, un homme que rien ne mène s'écroule.
    std::map<int, float> pris; for (auto [g, E] : somme) pris[grains_[g].exemplaire] += E * (grains_[g].morceau == 4 ? 4 : 1);
    for (auto [ex, E] : pris) { auto& b = blessures_[ex]; const bool debout = b < TIENT_DEBOUT; b += E; if (debout && b >= TIENT_DEBOUT && !mene(ex)) amollir(ex); }
    std::vector<int> r;
    for (auto [g, E] : somme) {
        if (E < tientA(g)) continue;
        if (gore == 1) { if (const int ex = grains_[g].exemplaire, s = grains_[g].morceau; detacher(ex, s, v((v(t.traversees[premiere[g]].p1) - v(t.traversees[premiere[g]].p0)).NormalizedOr(Vec3::sAxisX())))) amollir(ex), meca_->articuler(); continue; }
        const auto x = t.traversees[premiere[g]]; const V3 ou = v(.5f * (v(x.p0) + v(x.p1))); const int ex = grains_[g].exemplaire;
        amollir(ex); std::vector<int> l; dechirer(g, ou, v(v(x.p1) - v(x.p0)), E, l, TRONCONS_MAX); if (l.empty()) continue;
        ouvrir(l, ou, v((v(x.p1) - v(x.p0)).NormalizedOr(Vec3::sAxisX())), std::sqrt(E / 1500));
        r.push_back(l[0]);
        const RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[l[0]]]).InversedRotationTranslation();
        for (auto& y : t.traversees) if (y.grain == g) { const V3 q = v(Vec3(inv * RVec3(.5f * (v(y.p0) + v(y.p1))))); y.grain = l[0]; for (int k : l) if (contient(k, q)) { y.grain = k; break; } }
    }
    return r;
}

// Un souffle : ce que chaque segment a reçu en élan, il l'a aussi reçu en travers. Les articulations lâchent les premières, puis les segments s'ouvrent du côté de l'explosion.
void Simulation::dechirer(const std::vector<std::pair<int, float>>& recus, V3 pt) {
    if (gore <= 0) return;
    std::vector<int> refaits; std::set<int> mous; struct Lot { std::vector<int> l; Vec3 v, w; }; std::vector<Lot> lots;
    for (auto [g, E] : recus) {
        if (in_->corpsDe[g] < 0) continue;
        const float tient = tientA(g), part = E / std::max(tient, 1.f); if (part < 1) continue;
        const int ex = grains_[g].exemplaire, s = grains_[g].morceau; mous.insert(ex);
        if (gore == 1) { detacher(ex, s, v((in_->position(g) - v(pt)).NormalizedOr(Vec3::sAxisY()))); continue; }
        if (s != 2) {
            arracher(ex, s);
            const RMat44 M = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]); const V3 q = v(Vec3(M * RVec3(v(pivot(ex, s)))));
            if (part < 1.8f) debris_->gicler(q, v((v(q) - v(pt)).NormalizedOr(Vec3::sAxisY())), .7f, milieu_, tete_, uint32_t(g * 7907 + in_->images.size()));
        }
        if (part < 1.8f) continue;
        for (int f = 1; f < 19; ++f) if (PERE_SEGMENT[f] == s) arracher(ex, f);
        Vec3 l, w; in_->bi().GetLinearAndAngularVelocity(in_->corps[in_->corpsDe[g]], l, w);
        const RMat44 M = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]); const Vec3 p = Vec3(M.InversedRotationTranslation() * RVec3(v(pt))), c = in_->bouts[g].coque->GetLocalBounds().GetClosestPoint(p - in_->bouts[g].centre) + in_->bouts[g].centre;
        std::vector<int> k; dechirer(g, v(Vec3(M * RVec3(c))), v(Vec3(M * RVec3(in_->bouts[g].centre)) - v(pt)), E - tient, k, TRONCONS_SOUFFLE);
        if (!k.empty()) { const Vec3 a = Vec3(M * RVec3(c)); ouvrir(k, v(a), v((a - v(pt)).NormalizedOr(Vec3::sAxisY())), std::sqrt(part) * .4f); refaits.push_back(k[0]); lots.push_back({k, l, w}); }
    }
    for (int ex : mous) amollir(ex);
    if (refaits.empty()) { if (!mous.empty()) meca_->articuler(); return; }
    std::vector<char> touche(in_->corps.size(), 0); for (int g : refaits) touche[in_->corpsDe[g]] = 2;
    regrouper(touche); tissu_->trancher(tete_);
    // Ses morceaux naissent les uns dans les autres et partent d'eux-mêmes, sans se cogner.
    for (int ex : mous) in_->epars[ex] = {tete_, tete_ + EPARS_S}; ecarter();
    // Le plus près de l'explosion part le plus vite : la même énergie, autrement partagée.
    for (auto& x : lots) {
        std::vector<float> f, m; float a = 0, b = 0;
        for (int g : x.l) { const Vec3 q = in_->position(g) - v(pt); f.push_back(1 / std::max(q.LengthSq(), .01f)); m.push_back(masseCorps(in_->corpsDe[g])); a += m.back(); b += m.back() * f.back() * f.back(); }
        const float k = std::sqrt(a / b), V = x.v.Length();
        for (size_t i = 0; i < x.l.size(); ++i) { const Vec3 q = (in_->position(x.l[i]) - v(pt)).NormalizedOr(Vec3::sAxisY()); in_->bi().SetLinearVelocity(in_->corps[in_->corpsDe[x.l[i]]], (x.v.NormalizedOr(q) + .8f * q).NormalizedOr(q) * V * k * f[i]); }
    }
}
