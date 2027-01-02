// Un pneu qui crève pour de bon pendant la partie. Rien d'ici ne sert tant que `creve` vaut 1, ni pour un pneu intact.
constexpr float ECLATE_VITE = 9;       // m/s : touché en roulant plus vite, un pneu gonflé se déchire au lieu de fuir
constexpr float ECLATE_GONFLE = .4f;   // part de sa pression sous laquelle il ne peut plus éclater
constexpr float ECLATE_AIRE = .02f;    // m² par m³ d'air : il se vide alors en une ou deux secondes (estimation)
constexpr float A_PLAT = .15f;         // part de sa pression sous laquelle il roule sur ses flancs
constexpr float USURE_DEBUT = 25, USURE_PAS = 18;  // m à plat avant le premier lambeau, puis entre deux (estimation)
constexpr float CREVE_LOIN = 6;        // m : jusqu'où les éclats de trois mégajoules percent un pneu (estimation)
constexpr float GAZ_RT = 287 * 293.f;

int Simulation::corpsDuPneu(const Pneu& q) const {
    const auto& X = exemplaires_[q.exemplaire]; const auto& ms = X.actif->pieces[q.piece].morceaux;
    return ms.empty() ? -1 : in_->corpsDe[X.premierGrain + ms[0]];
}

// `ou` : le trou, dans l'objet au repos ; `aire` : sa surface, m².
void Simulation::percerPneu(Pneu& q, V3 ou, float aire, bool boum) {
    const int c = corpsDuPneu(q);
    if (creve <= 1 || c < 0) { q.fuite += aire; return; }
    const auto& X = exemplaires_[q.exemplaire]; const auto& P = X.actif->pieces[q.piece];
    const BodyID id = in_->corps[c]; const RMat44 M = in_->bi().GetWorldTransform(id);
    const float plein = q.pression / std::max(1.f, X.actif->matieres[P.matiere].gaz);
    boum = plein > ECLATE_GONFLE && (boum || (q.monte && in_->bi().GetLinearVelocity(id).Length() > ECLATE_VITE));
    q.fuite += aire * creve; q.perce = ou;
    if (boum) { q.fuite += ECLATE_AIRE * q.volume; q.voulus += 3; }
    if (q.pression < 3000) return;
    const Vec3 p = Vec3(M * RVec3(v(ou))), axe = M.Multiply3x3(v(q.axe)), r = p - Vec3(M * RVec3(v(q.centre))), dehors = (r - axe * r.Dot(axe)).NormalizedOr(Vec3::sAxisY());
    Bruit b{Bruit::Jet}; b.t = tete_; b.p = v(p); b.a.cle = X.premierGrain + P.morceaux[0]; b.a.exemplaire = q.exemplaire;
    b.energie = boum ? .25f * q.pression * q.volume : 60 * std::min(1.f, plein); b.vitesse = 300; b.longueur = boum ? .08f : .008f; b.duree = boum ? .12f : .02f; noter(b);
    const uint32_t graine = uint32_t(b.a.cle) * 7919u + uint32_t(tete_ * 480), groupe = 0x40000000u | uint32_t(b.a.cle);
    debris_->jaillir(b.p, v(dehors), boum ? 42 : 16, boum ? .8f : .22f, boum ? .45f : .05f, boum ? 1.6f : .8f, boum ? .10f : .02f, {.80f, .77f, .71f}, milieu_, tete_, graine, groupe);
    if (boum) herbe_.souffler(b.p, .1f * b.energie, tete_);
}

// Les éclats d'une explosion. Un pneu à l'abri d'une tôle n'est percé que de près ; tout contre, il éclate.
void Simulation::crevaisons(V3 pt, float energie) {
    if (creve <= 1 || energie < 1e5f) return;
    const Vec3 p = v(pt); const float portee = std::min(9.f, CREVE_LOIN * std::cbrt(energie / 3e6f));
    struct Coup { size_t k; V3 ou; float aire; bool boum; }; std::vector<Coup> l;
    for (size_t k = 0; k < pneus_.size(); ++k) {
        const auto& q = pneus_[k]; const int c = q.pression > 3000 ? corpsDuPneu(q) : -1; if (c < 0) continue;
        const BodyID id = in_->corps[c]; const RMat44 M = in_->bi().GetWorldTransform(id); const Vec3 centre = Vec3(M * RVec3(v(q.centre))), vers = centre - p;
        const float loin = vers.Length(), d = std::max(0.f, loin - q.rayon); if (d > portee) continue;
        if (decor_ && d > .3f && !decor_->voit(v(Vec3(p + Vec3(0, .15f, 0))), v(centre))) continue;
        RayCastResult x; const bool abri = in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(p), vers}, x, {}, Mobiles()) && x.mBodyID != id && x.mFraction * loin < loin - 1.05f * q.rayon;
        if (abri && d > .35f * portee) continue;
        const float n = std::floor(std::clamp(portee * portee / std::max(d * d, .25f), 1.f, 5.f));
        const Vec3 axe = v(q.axe), r = M.Multiply3x3Transposed(-vers), u = (r - axe * r.Dot(axe)).NormalizedOr(Vec3::sAxisY());
        l.push_back({k, v(Vec3(v(q.centre) + u * q.rayon + axe * std::clamp(r.Dot(axe), -.3f * q.largeur, .3f * q.largeur))), n * 2.5e-5f, !abri && d < .3f * portee});
    }
    for (auto& x : l) if (const int ex = pneus_[x.k].exemplaire; dUnBloc(ex)) reprendreBloc(ex);
    for (auto& x : l) { percerPneu(pneus_[x.k], x.ou, x.aire, x.boum); ++pneus_[x.k].voulus; }
}

// Soixante fois par seconde, pour les pneus percés seulement : l'air qui siffle, la gomme qui bat puis se déchire, la jante qui racle.
void Simulation::pneusCreves(double T) {
    const int releve = int(std::floor(T * 60 + 1e-6));
    for (size_t k = 0; k < pneus_.size(); ++k) {
        auto& q = pneus_[k]; if (q.fuite <= 0) continue;
        const int c = corpsDuPneu(q); if (c < 0) continue;
        const auto& X = exemplaires_[q.exemplaire]; const auto& P = X.actif->pieces[q.piece]; const int gomme = X.premierGrain + P.morceaux[0]; const Matiere& m = X.actif->matieres[P.matiere];
        const BodyID id = in_->corps[c]; const RMat44 M = in_->bi().GetWorldTransform(id); const Vec3 axe = M.Multiply3x3(v(q.axe)), centre = Vec3(M * RVec3(v(q.centre)));
        const uint32_t graine = uint32_t(gomme) * 7919u + uint32_t(releve) * 31u, groupe = 0x40000000u | uint32_t(gomme);
        const bool connu = q.perce != V3{};
        if (q.pression > 3000) {
            const Vec3 p = connu ? Vec3(M * RVec3(v(q.perce))) : centre, r = p - centre;
            // Au bruit, l'air d'un trou deux fois moins agrandi : plus longtemps ou plus fort, pas les deux.
            const float A = q.fuite / std::sqrt(creve), dedans = q.pression + 101325, debit = .6f * A * std::min(.685f * dedans / std::sqrt(GAZ_RT), std::sqrt(2 * dedans * q.pression / GAZ_RT));
            Bruit b{Bruit::Jet}; b.t = T; b.p = v(p); b.a.cle = gomme; b.a.exemplaire = q.exemplaire;
            b.longueur = std::sqrt(4 * A / JPH_PI); b.vitesse = std::min(300.f, std::sqrt(2 * q.pression / 1.2f)); b.energie = .5f * debit * b.vitesse * b.vitesse; noter(b);
            if (releve % 12 == int(k % 12)) debris_->jaillir(b.p, v((r - axe * r.Dot(axe)).NormalizedOr(Vec3::sAxisY())), 4 + .04f * b.vitesse, .16f, .035f, .6f, .015f, {.82f, .80f, .75f}, milieu_, T, graine, groupe);
        }
        const Vec3 va = in_->bi().GetLinearVelocity(id); const float v0 = va.Length();
        if (q.monte && q.pression < A_PLAT * m.gaz && q.tasse > 0 && v0 > .5f) {
            const float tour = 2 * JPH_PI * std::max(.1f, q.rayon - q.tasse), avant = q.parcours; q.parcours += v0 / 60;
            const auto t = std::find_if(in_->taches.begin(), in_->taches.end(), [&](auto& t) { return t.pneu == int(k); });
            const Body* sous = t == in_->taches.end() ? nullptr : in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(t->autre);
            const Vec3 bas = v(q.bas), ici = centre + bas * (q.rayon - q.tasse);
            auto contre = [](Vibrant& b, const Matiere& s) { b.densite = s.densite; b.module = b.rigidite = s.rigidite; b.perte = s.perte; b.resistance = s.resistance; };
            if (sous && std::floor(q.parcours / tour) > std::floor(avant / tour)) {  // la gomme molle claque une fois par tour
                Bruit b{Bruit::Choc}; b.t = T; b.p = v(ici); b.a = vibrant(gomme); b.masse = 2; b.vitesse = .3f * v0; b.energie = .5f * b.masse * b.vitesse * b.vitesse; b.longueur = .05f; contre(b.b, in_->sol); noter(b);
            }
            if (const int use = q.parcours < USURE_DEBUT ? 0 : std::min(6, 1 + int((q.parcours - USURE_DEBUT) / USURE_PAS)); use > q.usure) { q.usure = use; ++q.voulus; }
            // La jante porte à travers la gomme pincée, ou ce qu'il en reste.
            int jante = -1; if (sous && v0 > 1 && (q.usure > 0 || q.tasse > .85f * coursePneu(q))) for (int g : in_->membres[c]) if (exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].metal > .5f) { jante = g; break; }
            if (jante >= 0) {
                const Matiere& autre = Ecoute::matiere(*sous, t->s); const bool dur = autre.rigidite > 1e9f; const Vec3 arriere = -va / v0;
                Bruit b{Bruit::Frotte}; b.t = T; b.p = v(ici); b.a = vibrant(jante); b.vitesse = .25f * v0; b.energie = .3f * std::max(500.f, t->c ? t->c->appui() : 0.f) * b.vitesse * (q.usure > 0 ? 1.f : .4f); b.longueur = .05f; contre(b.b, autre); noter(b);
                if (dur && q.usure > 0 && v0 > 2 && releve % 3 == int(k % 3)) { Projectile x{}; x.vitesse = 330; feu_->impact(v(Vec3(ici - bas * .02f)), v(-(arriere + Vec3(0, .35f, 0)).Normalized()), exemplaires_[grains_[jante].exemplaire].actif->matieres[grains_[jante].matiere], x); }
                if (!dur && releve % 8 == int(k % 8)) { V3 terre = autre.interieur; for (float& x : terre) x += .25f * (.8f - x); debris_->jaillir(v(Vec3(ici - bas * .04f)), v((arriere + Vec3(0, .7f, 0)).Normalized()), 8 + 2 * v0, .5f, .02f * std::min(v0, 10.f), 1.5f, .08f, terre, milieu_, T, graine + 5, groupe); }
            }
        }
        // Les déchirures : un accroc de la bande, et ce qui s'en arrache.
        for (; q.dechires < q.voulus; ++q.dechires) {
            if (q.dechires >= 10) { q.dechires = q.voulus; break; }
            const Vec3 a = v(q.axe), x = a.GetNormalizedPerpendicular(), y = a.Cross(x), r = v(q.perce) - v(q.centre); const float an = (connu ? std::atan2(r.Dot(y), r.Dot(x)) : 0) + 2.39996f * float(q.dechires);
            const float h = hasard(uint32_t(gomme), uint32_t(q.dechires)), large = std::min(.045f, .12f * q.rayon) * (.75f + .5f * h); const Vec3 u = x * std::cos(an) + y * std::sin(an), o = v(q.centre) + u * (1.003f * q.rayon) + a * ((h - .5f) * .5f * q.largeur);
            const float e = 1 / X.echelle; trous_.push_back({T, v(Vec3(o * e)), v(Vec3((o - u * (.45f * (q.rayon - q.jante))) * e)), large * e, q.exemplaire, .5f * large * e, 1.7f * large * e, 0});
            const RVec3 p = M * RVec3(o); debris_->arracher(v(Vec3(p)), v(Vec3(in_->bi().GetPointVelocity(id, p) * .6f + M.Multiply3x3(u) * 2 + Vec3(0, 1.2f, 0))), 5, 1.6f * large, m.interieur, milieu_, T, graine + 101u * uint32_t(q.dechires));
        }
    }
}
