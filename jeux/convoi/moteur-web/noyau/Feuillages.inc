// Inclus par Simulation.cpp après Planter.inc, dont il prend la prise au vent d'un feuillage.
// Les feuilles bruissent de ce que l'air perd à les traverser, que ce soit lui qui passe ou elles qui tombent. Un relevé par pièce de feuillage : la ramure s'entend large.
void Simulation::feuillages(double t, std::vector<Bruit>& l) const {
    if (!in_->feuillu) return; const double heure = tempsAir(t);
    std::map<std::pair<int, int>, size_t> par; auto& bi = in_->bi(); int c0 = -1; RMat44 M; bool dort = false;
    for (size_t g = 0; g < grains_.size(); ++g) {
        const int c = in_->corpsDe[g]; if (c < 0) continue;
        const Matiere& m = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere]; if (m.feuille <= 0 && !(m.densite < 20 && m.rigidite < 1e6f)) continue;
        if (c != c0) { c0 = c; M = bi.GetWorldTransform(in_->corps[c]); dort = !bi.IsActive(in_->corps[c]); }
        const RVec3 p = M * RVec3(in_->bouts[g].centre); const Vec3 u = v(vent_(v(Vec3(p)), heure)) - (dort ? Vec3::sZero() : bi.GetPointVelocity(in_->corps[c], p));
        const float n = u.Length(), W = .5f * 1.2f * TRAINEE_FEUILLAGE * std::pow(grains_[g].volume, 2 / 3.f) * n * n * n; if (n < .5f) continue;
        auto [i, neuf] = par.try_emplace({c, grains_[g].piece}, l.size());
        if (neuf) { Bruit b{Bruit::Feuillage}; b.a.cle = int(g); b.a.exemplaire = grains_[g].exemplaire; b.longueur = m.feuille > 0 ? m.feuille : .1f; l.push_back(b); }
        Bruit& b = l[i->second]; b.energie += W; b.vitesse += W * n; for (int k = 0; k < 3; ++k) b.p[k] += W * float(p[k]);
    }
    for (auto& b : l) { b.vitesse /= b.energie; for (float& x : b.p) x /= b.energie; }
}
