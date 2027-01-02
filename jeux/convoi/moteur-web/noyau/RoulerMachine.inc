// Rouler.inc, côté machine : ce qui pousse et retient un véhicule mené d'un bloc, et ses pièces relancées quand il redevient vrai.
bool Mecanique::entier(int ex) const { return std::none_of(liaisons_.begin(), liaisons_.end(), [&](auto& l) { return l.ex == ex && l.rompu; }); }
bool Mecanique::tourne(int ex) const { return std::any_of(machines_.begin(), machines_.end(), [&](auto& m) { return m.e.exemplaire == ex && m.e.regime > 1; }); }
int Mecanique::caisse(int ex) const { for (auto& m : machines_) if (m.e.exemplaire == ex && !m.grains[0].empty() && !m.roues.empty()) return m.grains[0][0]; return -1; }
void Mecanique::essieux(int ex, const std::function<void(int, Vec3, float, bool)>& f) const {
    for (auto& m : machines_) if (m.e.exemplaire == ex) for (size_t i : m.roues) if (auto& r = liaisons_[i]; r.c) {
        // Une roue dirigée est portée par une fusée, elle-même tenue par la liaison qui braque.
        const bool dirige = std::any_of(liaisons_.begin(), liaisons_.end(), [&](auto& l) { return l.ex == ex && l.l.braque > 0 && l.c && m_.corpsDe[l.b] == m_.corpsDe[r.a]; });
        f(r.b, corps(r.a)->GetRotation() * v(r.l.axe).Normalized(), r.l.rayon, dirige);
    }
}
void Mecanique::bloc(int ex, float masse, float plat) { if (auto* m = de(ex)) { m->masse = masse; m->plat = plat; m->pousse = 0; m->ligne = -9; } }

// Ce que le moteur pousse, ce que les freins, les pneus et l'air retiennent. `volant` : l'angle des roues, rad, positif à droite.
float Mecanique::roulerBloc(int ex, float vit, float h, float& volant) {
    auto* m = de(ex); if (!m || m->masse <= 0) return vit;
    const float P = m->masse * 9.81f, sain = m->e.sante[int(Organe::Freins)] > 0 ? m->e.frein : 0; float retient = (ROULE_PNEU + PLAT_PNEU * m->plat) * P, freine = 0, R = 1;
    for (size_t i : m->roues) if (auto& r = liaisons_[i]; r.c) { R = r.l.rayon; retient += r.l.frottement / R; freine += r.l.frein * sain / R; }
    for (auto& l : liaisons_) if (l.ex == ex && l.l.braque > 0) { volant = m->e.volant * l.l.braque; break; }
    retient += std::min(freine, ADHERE_PNEU * P) + .5f * 1.2f * FACE_VEHICULE * vit * vit;
    const float u = vit + std::clamp(m->pousse, -ADHERE_PNEU * P, ADHERE_PNEU * P) / m->masse * h, perd = retient / m->masse * h;
    const float w = std::fabs(u) <= perd ? 0 : u - std::copysign(perd, u);
    for (size_t i : m->roues) liaisons_[i].w = w / liaisons_[i].l.rayon;
    return w;
}

// Roues et moteur vont à leur allure ; on laisse les seules liaisons s'accorder jusqu'à ce que tout ce qui tourne entre eux aille à la sienne.
void Mecanique::entrainer(int ex, float vit, const std::vector<BodyID>& roues) {
    auto* m = de(ex); auto& bi = m_.monde.GetBodyInterfaceNoLock(); std::vector<BodyID> tiennent = roues; std::vector<Vive*> l;
    for (auto& x : liaisons_) if (x.ex == ex) {
        x.effort = x.dehors = x.cote = x.doute = 0; x.vue = false; x.tire = Vec3::sZero(); if (x.c) x.c->ResetWarmStart(); if (x.came) x.came->ResetWarmStart();
        if (x.c && x.c->GetEnabled() && !x.rompu) l.push_back(&x);
    }
    if (!m || (std::fabs(vit) < .05f && m->e.regime < 60)) return;
    if (Body* b = corps(m->grains[0][0])) tiennent.push_back(b->GetID());
    for (auto* x : l) if (x->l.genre == Genre::Arbre && x->l.suit == 1) { Body &A = *corps(x->a), &B = *corps(x->b); B.SetAngularVelocityClamped(A.GetAngularVelocity() + A.GetRotation() * v(x->l.axe).Normalized() * std::clamp(m->e.regime / TOUR * x->l.rapport, -REGIME_OBJET, REGIME_OBJET)); tiennent.push_back(x->cb); }
    for (auto id : tiennent) bi.SetMotionType(id, EMotionType::Kinematic, EActivation::DontActivate);
    constexpr float H = 1 / 480.f;
    for (auto* x : l) x->c->SetupVelocityConstraint(H);
    for (int k = 0; k < 120; ++k) for (auto* x : l) x->c->SolveVelocityConstraint(H);
    for (auto* x : l) x->c->ResetWarmStart();
}
