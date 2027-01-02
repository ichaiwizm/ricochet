// Le sang : il part de la plaie dans le sens de la balle, tache le corps et les habits, retombe au sol, marque ce qu'il y a derrière, et coule un moment d'un membre coupé. Rien n'y pousse la matière. Inclus dans Simulation.cpp.
constexpr double COULE = 6;            // s, ce que saigne une coupe
constexpr float PORTEE_SANG = 4;       // m, jusqu'où il marque un mur derrière
constexpr size_t PLAIES_MAX = 24, TACHES_MAX = 220;

void Simulation::tacher(int g, V3 monde, float rayon, double t, float croit, float plaie) {
    const auto& x = exemplaires_[grains_[g].exemplaire]; const RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]).InversedRotationTranslation();
    taches_.push_back({t, grains_[g].exemplaire, v(Vec3(inv * RVec3(v(monde))) / x.echelle), rayon / x.echelle, croit, plaie / x.echelle});
    if (taches_.size() > TACHES_MAX) taches_.erase(taches_.begin());
}

// Une balle a traversé de la chair. Avant que rien n'en bouge.
void Simulation::saigner(const Tir& t, size_t premiere) {
    if (gore <= 0) return;
    for (size_t i = premiere; i < t.traversees.size(); ++i) {
        const auto& x = t.traversees[i]; if (!grains_[x.grain].segment() || in_->corpsDe[x.grain] < 0) continue;
        // Tout ce qu'elle traverse d'un même corps à la suite ne fait qu'une entrée et une sortie.
        size_t j = i; float E = x.energie; const int ex = grains_[x.grain].exemplaire;
        for (size_t k = i + 1; k < t.traversees.size() && grains_[t.traversees[k].grain].exemplaire == ex; ++k) if (grains_[t.traversees[k].grain].segment()) j = k, E += t.traversees[k].energie;
        const auto& y = t.traversees[j]; const V3 d = v((v(y.p1) - v(x.p0)).NormalizedOr(v(x.elan).NormalizedOr(Vec3::sAxisX()))), retour = v(-v(d)); const uint32_t graine = uint32_t(x.grain * 7919 + in_->images.size() * 31 + i);
        const float force = std::clamp(std::sqrt(E / 1200), .3f, 1.5f);
        debris_->saigner(x.p0, retour, .35f * force, .5f, milieu_, tete_, graine);
        tacher(x.grain, x.p0, .030f + .020f * force, tete_, 2.5f, .0085f);
        if (y.vApres > 0) {
            debris_->saigner(y.p1, d, force, .42f, milieu_, tete_, graine + 1); debris_->gicler(y.p1, d, .45f * force, milieu_, tete_, graine + 3); tacher(y.grain, y.p1, .045f + .040f * force, tete_, 3.f, std::clamp(.010f + .019f * force * force, .012f, .036f));  // à la sortie, la chair que la balle a poussée devant elle
            projeter(y.p1, d, force, ex, graine + 2);
        }
        i = j;
    }
}
// Ce qui file droit derrière la plaie marque la première surface venue.
void Simulation::projeter(V3 p, V3 d, float force, int sauf, uint32_t graine) {
    const Fige fige(*this); const Vec3 D = v(d), X = D.GetNormalizedPerpendicular(), Y = D.Cross(X); auto h = [&](uint32_t k) { uint32_t s = (graine * 2654435761u) ^ (k * 1274126177u); s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; return float(s & 0xffff) / 65536; };
    for (uint32_t k = 0, jets = uint32_t(6 + 8 * force); k < jets; ++k) {
        const float a = 6.2832f * h(k * 4), o = .32f * std::sqrt(h(k * 4 + 1)); const Vec3 u = (D + (X * std::cos(a) + Y * std::sin(a)) * std::tan(o) - Vec3(0, .06f * h(k * 4 + 2), 0)).Normalized();
        const std::array<double, 3> q{p[0], p[1], p[2]}, w{u.GetX(), u.GetY(), u.GetZ()}; double loin = PORTEE_SANG; V3 n{0, 1, 0}; int grain = -1; bool la = false;
        if (u.GetY() < -1e-3f && !milieu_.relief) if (const double s = p[1] / -u.GetY(); s < loin) loin = s, la = true;
        if (Decor::Passage f; decor_ && decor_->couper(q, w, loin, f) && f.a < loin) loin = f.a, n = f.n, la = true;
        for (auto& c : coupes(q, w, loin, sauf)) if (c.a > .002 && grains_[c.grain].exemplaire != sauf) { if (c.a < loin) loin = c.a, grain = c.grain, la = true; break; }
        if (!la) continue;
        const V3 ou = v(v(p) + u * float(loin)); const double quand = tete_ + loin / 14; const float r = (.010f + .034f * h(k * 4 + 3) * h(k * 4 + 3)) * (1 + .35f * float(loin)) * std::sqrt(force);
        if (grain >= 0) tacher(grain, ou, r, quand, .1f); else debris_->tacher(ou, n, d, r, milieu_, quand, .15f, graine + k);
    }
}
// Un segment vient de s'ouvrir : le sang gicle de ce qui a sauté, et les deux moignons coulent.
void Simulation::ouvrir(const std::vector<int>& l, V3 ou, V3 sens, float force) {
    const uint32_t graine = uint32_t(l[0] * 104729 + in_->images.size()); force = std::clamp(force, .4f, 1.6f);
    // Le gros suit la balle ; la pression en rejette aussi vers le haut, ce que voit celui qui tire.
    debris_->gicler(ou, v(v(sens) + Vec3(0, .35f, 0)), 2.2f * force, milieu_, tete_, graine + 9); debris_->gicler(ou, v(Vec3(0, 1, 0) + .35f * v(sens)), 1.3f * force, milieu_, tete_, graine + 13); debris_->saigner(ou, sens, 1.5f * force, .9f, milieu_, tete_, graine); debris_->saigner(ou, {0, 1, 0}, .8f * force, 1.2f, milieu_, tete_, graine + 5);
    for (auto& x : taches_) if (x.t >= tete_ - 1e-9 && x.exemplaire == grains_[l[0]].exemplaire) x.rayon *= .55f, x.plaie = 0;  // la coupe reste lisible sous le sang
    std::vector<int> gros = l; std::sort(gros.begin(), gros.end(), [&](int a, int b) { return grains_[a].volume > grains_[b].volume; });
    for (size_t k = 0; k < gros.size() && k < 2; ++k) {
        const auto& c = grains_[gros[k]].coupe; const Vec3 m = v(grains_[gros[k]].centre), n = v(c.n); const V3 p = v(m - n * (m.Dot(n) - c.d));
        if (plaies_.size() < PLAIES_MAX) plaies_.push_back({tete_, tete_, gros[k], p, v(n * float(-c.cote)), k ? .6f : 1.f});
    }
}
// Un membre coupé coule par à-coups, de moins en moins ; dessous, une flaque s'étend.
void Simulation::couler() {
    if (plaies_.empty()) return;
    for (auto& p : plaies_) while (p.prochain <= tete_ && p.prochain < p.t + COULE) {
        const float age = float((p.prochain - p.t) / COULE), reste = (1 - age) * p.debit; const bool bat = std::fmod(p.prochain - p.t, .8) < .35; const uint32_t graine = uint32_t(p.grain * 7919) + uint32_t((p.prochain - p.t) * 1000);
        if (int g = p.grain; in_->corpsDe[g] >= 0) {
            const RMat44 M = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]); const V3 o = v(Vec3(M * RVec3(v(p.p)))), n = v(M.Multiply3x3(v(p.n)));
            debris_->goutter(o, v(v(n) * (bat ? 2.2f : .7f) * reste + in_->bi().GetPointVelocity(in_->corps[in_->corpsDe[g]], RVec3(v(o)))), bat ? 3 : 1, .0035f + .004f * reste, milieu_, p.prochain, graine);
        }
        p.prochain += .07 + .10 * age;
    }
    std::erase_if(plaies_, [&](auto& p) { return p.prochain >= p.t + COULE; });
}
// Le même arrachement, sans rien trancher : la tête et les membres partent entiers, le moignon saigne.
bool Simulation::detacher(int ex, int s, V3 sens) {
    if (s < 4) return false;
    const size_t avant = dechirures_.size(); arracher(ex, s); if (dechirures_.size() == avant) return false;
    const int g = exemplaires_[ex].premierGrain + PERE_SEGMENT[s]; if (in_->corpsDe[g] < 0) return true;
    const V3 q = pivot(ex, s); const Vec3 m = v(grains_[g].centre); const V3 n = v((v(q) - m).NormalizedOr(Vec3::sAxisY()));
    debris_->gicler(v(Vec3(in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]) * RVec3(v(q)))), sens, 1.2f, milieu_, tete_, uint32_t(g * 7907 + in_->images.size()));
    if (plaies_.size() < PLAIES_MAX) plaies_.push_back({tete_, tete_, g, q, n, 1.f});
    return true;
}
