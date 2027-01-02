// MARK: le recul d'un trou
// why: `sansRecul` annule l'élan de l'onde sur l'objet entier, avant la casse. Une fois cassé, le gros reste gardait l'inverse de ce qu'emportaient des éclats encore pris dans leur trou ; ils le lui
// rendaient au pas suivant, trop tard : un coin avait déjà heurté le sol, et un mur de cent kilos s'en allait de deux millimètres en travers pour une balle de neuf newtons-seconde.
// Dans un trou fermé, la poussée ne donne donc rien de net au corps percé. Un éclat pressé contre une face cassée y reste ; il garde ce qui l'emmène vers le vide, et le corps percé n'en a que la
// réaction, à l'endroit d'où il part. L'élan total est celui de la balle. Ouvert de plus d'un demi-tour (un bord arraché, une moitié), rien ne ferme le trou et rien ne change.
void Simulation::fermer(Elans& e, const std::vector<int>& avant, const Tir& t) const {
    std::vector<int> ensemble(e.elan.size(), -1); int k = 0;  // les corps percés, un numéro chacun
    std::set<int> vus;
    std::map<int, std::vector<int>> eclats;
    for (auto& y : t.traversees) {
        const int c = avant[y.grain]; if (c < 0 || !vus.insert(c).second) continue;
        std::map<int, std::vector<int>> restes;
        for (size_t i = 0; i < e.elan.size(); ++i) if (avant[i] == c && in_->corpsDe[i] >= 0) restes[in_->corpsDe[i]].push_back(int(i));
        if (restes.size() < 2) continue;
        auto entoure = [&](const std::vector<int>& l) {
            for (auto& x : t.traversees) if (avant[x.grain] == c) {
                const Vec3 o = v(x.p0), d = (v(x.p1) - o).NormalizedOr(v(x.elan).NormalizedOr(Vec3::sAxisZ())), a = d.GetNormalizedPerpendicular(), b = d.Cross(a);
                std::vector<float> angles; for (int i : l) angles.push_back(std::atan2((e.pos[i] - o).Dot(b), (e.pos[i] - o).Dot(a)));
                std::sort(angles.begin(), angles.end());
                float vide = angles.front() + 2 * JPH_PI - angles.back();
                for (size_t i = 1; i < angles.size(); ++i) vide = std::max(vide, angles[i] - angles[i - 1]);
                if (vide >= JPH_PI) return false;
            }
            return true;
        };
        const int k0 = k; std::map<int, std::vector<int>> libres;
        for (auto& [n, l] : restes) if (entoure(l)) { for (int i : l) ensemble[i] = k; ++k; } else libres[n] = l;
        if (k > k0) eclats.merge(libres);
    }
    if (!k) return;
    // Chaque éclat d'un bloc, puis ses appuis : une face cassée, contre un corps percé ou un autre éclat, ne se traverse pas. Le choc est mou, l'élan passe de l'un à l'autre.
    struct Eclat { Vec3 u = Vec3::sZero(); float m = 0; std::vector<int> faces; };
    std::map<int, Eclat> tous;
    for (auto& [c, l] : eclats) { auto& x = tous[c]; for (int i : l) { x.u += e.elan[i] * grains_[i].masse; x.m += grains_[i].masse; } x.u /= x.m; }
    struct Appui { Eclat *a, *b; Vec3 n; float frotte; };  // n va de a vers b ; sans b, un corps percé
    std::vector<Appui> appuis;
    for (auto& l : liens_) {
        if (size_t(std::max(l.a, l.b)) >= ensemble.size() || avant[l.a] < 0 || avant[l.a] != avant[l.b] || in_->corpsDe[l.a] < 0 || in_->corpsDe[l.b] < 0 || in_->corpsDe[l.a] == in_->corpsDe[l.b]) continue;
        auto a = tous.find(in_->corpsDe[l.a]), b = tous.find(in_->corpsDe[l.b]); if (a == tous.end() && b == tous.end()) continue;
        const Vec3 vers = e.pos[l.b] - e.pos[l.a]; Vec3 n = in_->bi().GetRotation(in_->corps[in_->corpsDe[a == tous.end() ? l.b : l.a]]) * v(l.normale);
        n = n.NormalizedOr(vers.NormalizedOr(Vec3::sAxisY())); if (n.Dot(vers) < 0) n = -n;
        auto frottement = [&](int g) { return exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].frottement; };
        const float mu = std::sqrt(frottement(l.a) * frottement(l.b));
        if (a == tous.end()) { if (ensemble[l.a] >= 0) b->second.faces.push_back(l.a), appuis.push_back({&b->second, nullptr, -n, mu}); }
        else if (b == tous.end()) { if (ensemble[l.b] >= 0) a->second.faces.push_back(l.b), appuis.push_back({&a->second, nullptr, n, mu}); }
        else appuis.push_back({&a->second, &b->second, n, mu});
    }
    for (int tour = 0; tour < 32; ++tour) for (auto& [a, b, n, frotte] : appuis) {
        const Vec3 u = b ? a->u - b->u : a->u; const float w = u.Dot(n); if (w <= 0) continue;
        const Vec3 cote = u - n * w; const float glisse = cote.Length();
        const Vec3 perdu = n * w + (glisse > 0 ? cote * std::min(1.f, frotte * w / glisse) : Vec3::sZero());  // ce qui appuie frotte
        const float part = b ? b->m / (a->m + b->m) : 1; a->u -= perdu * part; if (b) b->u += perdu * (1 - part);
    }
    std::vector<std::pair<int, Vec3>> reactions;
    for (auto& [c, l] : eclats) {
        auto& x = tous[c];
        for (int i : l) e.elan[i] = x.u;
        if (x.faces.empty()) {  // il ne tenait qu'à d'autres éclats : le corps percé le plus proche le repousse
            int pres = -1; float loin = 1e30f;
            for (size_t i = 0; i < ensemble.size(); ++i) if (ensemble[i] >= 0 && avant[i] == avant[l[0]]) if (const float r = (e.pos[i] - e.pos[l[0]]).LengthSq(); r < loin) { loin = r; pres = int(i); }
            x.faces.push_back(pres);
        }
        for (int h : x.faces) reactions.push_back({h, x.u * (-x.m / x.faces.size() / grains_[h].masse)});
    }
    sansRecul(e.elan, e.pos, ensemble, grains_, k);
    for (auto& [h, u] : reactions) e.elan[h] += u;
}
