// Ce qui explose ou fume de soi-même : une goupille qui part, un levier qui saute, une mèche qui court, et ce qui la devance. Inclus dans Simulation.
constexpr float LIBERE = .008f;       // m : au-delà, une goupille ne retient plus, un levier n'est plus à sa place
constexpr float TIRE = .05f;          // m : la main qui s'éloigne d'autant de l'anneau le fait venir, de quelque côté qu'elle tire
constexpr float BOUFFEE_S = .05f;     // s entre deux bouffées de fumée
constexpr float ECLAT_VIF = 120;      // m/s : en dessous, un choc cabosse la paroi mais ne réveille rien ; aucune chute ni aucun jet n'y arrive (estimation)
constexpr float REFROIDIT = 300;      // s pour que la chaleur reçue s'en aille aux deux tiers (estimation)

int Simulation::vivant(int ex, int piece) const {
    if (piece < 0) return -1;
    for (int m : exemplaires_[ex].actif->pieces[piece].morceaux) if (int g = exemplaires_[ex].premierGrain + m; in_->corpsDe[g] >= 0) return g;
    for (size_t g = 0; g < grains_.size(); ++g) if (in_->corpsDe[g] >= 0 && grains_[g].exemplaire == ex && grains_[g].piece == piece) return int(g);  // fendu : une moitié
    return -1;
}
// De combien ce morceau a quitté sa place par rapport à celui-là ; absent, il est loin.
float Simulation::quitte(int g, int repere) const {
    if (g < 0) return 1e9f;
    const int a = in_->corpsDe[g], b = in_->corpsDe[repere]; if (a == b) return 0;
    auto& bi = in_->bi(); const Vec3 c = in_->bouts[g].centre;
    return (Vec3(bi.GetWorldTransform(in_->corps[b]).InversedRotationTranslation() * (bi.GetWorldTransform(in_->corps[a]) * RVec3(c))) - c).Length();
}
std::vector<EtatExplosif> Simulation::explosifs() const {
    std::vector<EtatExplosif> l;
    for (auto& a : amorces_) l.push_back({a.ex, a.rang, a.etape, a.etape == EtatExplosif::Brule ? float(std::max(0., a.fin - tete_)) : a.etape == EtatExplosif::Fume ? float(a.fin - tete_) : 0, a.chaud});
    return l;
}
bool Simulation::couve() const { return std::any_of(amorces_.begin(), amorces_.end(), [](auto& a) { return a.reveil || a.etape == EtatExplosif::Brule || a.etape == EtatExplosif::Fume; }); }

// Ce qui la tenait s'en va : elle sort toute seule de son trou, tirée le long de son axe.
bool Simulation::degoupiller(int ex, int rang) {
    commencer(); bool un = false;
    for (auto& a : amorces_) if (a.ex == ex && (rang < 0 || a.rang == rang) && a.etape == EtatExplosif::Tenu) {
        const auto& f = exemplaires_[ex].actif->explosifs[a.rang]; const int g = vivant(ex, f.goupille), c = vivant(ex, f.piece); if (g < 0 || c < 0) continue;
        separer(ex, f.goupille); auto& bi = in_->bi(); const BodyID id = in_->corps[in_->corpsDe[g]], porte = in_->corps[in_->corpsDe[c]];
        bi.ActivateBody(id); bi.SetLinearVelocity(id, bi.GetLinearVelocity(porte) + bi.GetRotation(porte) * v(f.tire)); un = true;
    }
    if (un) enregistrer();
    return un;
}
// Tout ce qui relie cette pièce au reste cède, et elle sort librement de ce qui la portait, avec ce qui ne tient qu'à elle : l'anneau suit sa goupille.
void Simulation::separer(int ex, int piece) {
    std::vector<char> dedans(grains_.size(), 0), touche(in_->corps.size(), 0); in_->demonte.resize(grains_.size(), 0);
    for (size_t g = 0; g < grains_.size(); ++g) if (grains_[g].exemplaire == ex && grains_[g].piece == piece) dedans[g] = 1;
    for (bool plus = true; plus;) {
        plus = false; std::map<int, bool> seule;  // par pièce voisine : ne touche-t-elle que ce qui part ?
        for (auto& l : liens_) if (!l.rompu && dedans[l.a] != dedans[l.b]) seule[grains_[dedans[l.a] ? l.b : l.a].piece] = true;
        for (auto& l : liens_) if (!l.rompu && grains_[l.a].exemplaire == ex && grains_[l.b].exemplaire == ex && grains_[l.a].piece != grains_[l.b].piece && !dedans[l.a] && !dedans[l.b]) seule[grains_[l.a].piece] = seule[grains_[l.b].piece] = false;
        for (size_t g = 0; g < grains_.size(); ++g) if (grains_[g].exemplaire == ex && !dedans[g]) if (auto k = seule.find(grains_[g].piece); k != seule.end() && k->second) dedans[g] = 1, plus = true;
    }
    for (size_t g = 0; g < grains_.size(); ++g) if (dedans[g]) in_->demonte[g] = 1;
    for (auto& l : liens_) if (!l.rompu && dedans[l.a] != dedans[l.b] && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.b] >= 0) { l.rompu = true; touche[in_->corpsDe[l.a]] = 1; }
    meca_->detacher(dedans); regrouper(touche); bruitDeRetrait(ex, piece);
}
// Une balle qui y laisse assez d'énergie.
void Simulation::reveiller(const Tir& t) {
    for (auto& a : amorces_) if (a.etape < EtatExplosif::Fume) { auto& f = exemplaires_[a.ex].actif->explosifs[a.rang];
        if (f.choc > 0) for (auto& x : t.traversees) if (auto& G = grains_[x.grain]; G.exemplaire == a.ex && G.piece == f.piece && x.energie >= f.choc) a.reveil = true; }
}
// Une onde qui passe ; ce qui se trouve entre les deux n'en laisse que trois dixièmes, comme pour le reste.
void Simulation::reveiller(const Souffle& o, float r0, float r1) {
    for (auto& a : amorces_) if (a.etape < EtatExplosif::Fume && !a.reveil) {
        auto& f = exemplaires_[a.ex].actif->explosifs[a.rang]; const int g = f.onde > 0 ? vivant(a.ex, f.piece) : -1; if (g < 0) continue;
        const Vec3 p = v(o.p), d = in_->position(g) - p; const float r = d.Length(); if (r < r0 || r >= r1) continue;
        RayCastResult x; const bool cache = in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(p), d}, x, {}, Mobiles()) && x.mBodyID != in_->corps[in_->corpsDe[g]];
        if (o.surpression(std::max(r, .02f)) * (cache ? .3f : 1) >= f.onde) a.reveil = true;
    }
}
// Un éclat qu'une explosion vient de lancer, d'elle ou d'à côté, et qui frappe la paroi d'une autre charge. Il franchit plusieurs mètres en un pas : on suit son trajet, pas seulement ses appuis.
void Simulation::reveiller(double dt) {
    if (ouverts_.empty() || std::none_of(amorces_.begin(), amorces_.end(), [&](auto& a) { return a.etape < EtatExplosif::Fume && !a.reveil && exemplaires_[a.ex].actif->explosifs[a.rang].choc > 0; })) return;
    auto& bi = in_->bi(); auto matiere = [&](int g) { return exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].resistance; };
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        if (in_->membres[c].empty()) continue;
        const BodyID id = in_->corps[c]; const Vec3 V = bi.GetLinearVelocity(id); const float v2 = V.LengthSq(); if (v2 < ECLAT_VIF * ECLAT_VIF) continue;
        RayCastResult x; if (!in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{bi.GetCenterOfMassPosition(id), V * float(dt)}, x, {}, Mobiles(), IgnoreSingleBodyFilter(id))) continue;
        const int q = in_->rang(x.mBodyID); if (q < 0) continue;
        const int t = in_->grain(q, x.mSubShapeID2), e = in_->membres[c][0]; const float ra = matiere(e), rb = matiere(t), j = .5f * masseCorps(int(c)) * v2 * ra / (ra + rb);  // la paroi en encaisse d'autant plus qu'elle est la plus tendre
        for (auto& a : amorces_) if (a.ex == grains_[t].exemplaire && a.etape < EtatExplosif::Fume && !a.reveil) {
            const auto& f = exemplaires_[a.ex].actif->explosifs[a.rang]; if (f.choc <= 0 || j < f.choc) continue;
            a.reveil = grains_[t].piece == f.piece || std::any_of(liens_.begin(), liens_.end(), [&](auto& l) { const auto &A = grains_[l.a], &B = grains_[l.b]; return !l.rompu && A.exemplaire == a.ex && ((A.piece == f.piece && B.piece == grains_[t].piece) || (B.piece == f.piece && A.piece == grains_[t].piece)); });
        }
    }
}
bool Simulation::ouvertPar(int c, double t0) const {  // ce corps vient-il de ce qui a éclaté à cette heure ?
    for (auto& [t, l] : ouverts_) if (t == t0) for (int g = in_->membres[c][0]; g >= 0; g = grains_[g].parent) if (std::binary_search(l.begin(), l.end(), g)) return true;
    return false;
}

// Un pas : ce qui retient, ce qui brûle, ce qui part. Tout se décide à la tête du temps, sans hasard.
void Simulation::veiller(double dt) {
    if (amorces_.empty()) return;
    auto& bi = in_->bi(); const bool feu = feu_->actif();
    for (size_t k = 0; k < amorces_.size(); ++k) {
        auto& a = amorces_[k]; if (a.etape == EtatExplosif::Parti) continue;
        auto& X = exemplaires_[a.ex]; const auto& f = X.actif->explosifs[a.rang]; const int c = vivant(a.ex, f.piece);
        if (c < 0) { a.etape = EtatExplosif::Parti; continue; }  // effacée : il n'y a plus rien à craindre
        if (feu && f.chaleur > 0 && a.etape < EtatExplosif::Brule) {
            if ((a.releve += dt) >= 1 / 30. - 1e-9) { const float h = float(a.releve); a.releve = 0; a.chaud += feu_->flux(v(in_->position(c))) * h - a.chaud * h / REFROIDIT; if (a.chaud >= f.chaleur) a.reveil = true; }
        }
        if (a.etape == EtatExplosif::Tenu && f.goupille >= 0) {
            const int g = vivant(a.ex, f.goupille), l = vivant(a.ex, f.levier);
            if (g >= 0 && tenu_.grain >= 0 && in_->corpsDe[tenu_.grain] == in_->corpsDe[g] && in_->corpsDe[g] != in_->corpsDe[c] && !(size_t(g) < in_->demonte.size() && in_->demonte[g])
                && (v(tenu_.main) - Vec3(bi.GetWorldTransform(in_->corps[in_->corpsDe[g]]) * RVec3(v(tenu_.local)))).Length() > TIRE) separer(a.ex, f.goupille);
            if (quitte(g, c) > LIBERE * X.echelle || (f.levier >= 0 && quitte(l, c) > LIBERE * X.echelle)) {
                a.etape = EtatExplosif::Libre;
                if (l >= 0 && quitte(l, c) == 0) {  // le ressort le chasse, et l'objet recule d'autant
                    separer(a.ex, f.levier); const BodyID id = in_->corps[in_->corpsDe[l]], porte = in_->corps[in_->corpsDe[c]]; const Quat q = bi.GetRotation(porte); const Vec3 dv = q * v(f.saut);
                    bi.ActivateBody(id); bi.ActivateBody(porte);
                    if (id != porte) { bi.SetLinearAndAngularVelocity(id, bi.GetLinearVelocity(id) + dv, bi.GetAngularVelocity(id) + q * v(f.tourne)); bi.AddLinearVelocity(porte, dv * (-masseCorps(in_->corpsDe[l]) / masseCorps(in_->corpsDe[c]))); }
                }
            }
        }
        if (a.etape == EtatExplosif::Libre && (f.levier < 0 || quitte(vivant(a.ex, f.levier), c) > LIBERE * X.echelle)) { a.etape = EtatExplosif::Brule; a.fin = tete_ + f.delai; a.releve = 0; }
        const RMat44 M = bi.GetWorldTransform(in_->corps[in_->corpsDe[c]]); auto bouche = [&] { return v(Vec3(M * RVec3(v(f.bouche) * X.echelle))); };
        auto fumer = [&](float kg, float rayon, float vite) { const V3 u = v(M.Multiply3x3(v(f.sens)) * vite); feu_->fumer(bouche(), {u[0], u[1], u[2]}, rayon * X.echelle, kg); };
        if (a.reveil && f.energie <= 0 && a.etape < EtatExplosif::Fume) { a.etape = EtatExplosif::Brule; a.fin = tete_; }
        if (a.etape == EtatExplosif::Brule || a.reveil) {
            if ((a.releve += dt) >= 2 * BOUFFEE_S) { a.releve = 0; fumer(4e-6f, .007f, .5f); }  // le filet qui dit que la mèche court
            if (!a.reveil && tete_ < a.fin - 1e-9) continue;
            a.reveil = false;
            if (f.energie > 0) { a.etape = EtatExplosif::Parti; detoner(int(k)); continue; }
            a.etape = EtatExplosif::Fume; a.fin = tete_ + f.duree; a.releve = 0;
        }
        if (a.etape == EtatExplosif::Fume) {
            if (tete_ >= a.fin) { a.etape = EtatExplosif::Parti; continue; }
            if ((a.releve += dt) >= BOUFFEE_S) { fumer(f.fumee * float(a.releve) / f.duree, .075f, 2.6f); a.releve = 0; }
        }
    }
    reveiller(dt);  // à la fin : ce qui vient d'éclater doit être suivi dès son premier mètre
    std::erase_if(ouverts_, [&](auto& o) { return tete_ - o.first > .5; });
}
// La charge devient du gaz : elle ouvre ce qui la contient, puis l'onde va aux autres, ceux du même objet compris.
void Simulation::detoner(int k) {
    const auto a = amorces_[k]; auto& X = exemplaires_[a.ex]; const auto& f = X.actif->explosifs[a.rang];
    const int c = vivant(a.ex, f.piece); const V3 p = v(in_->position(c)); const float e = f.energie * X.echelle * X.echelle * X.echelle;
    std::vector<int> dedans; for (int g : in_->membres[in_->corpsDe[c]]) if (grains_[g].exemplaire != a.ex || grains_[g].piece != f.piece) dedans.push_back(g);
    std::vector<char> touche(in_->corps.size(), 0);
    for (size_t g = 0; g < grains_.size(); ++g) if (in_->corpsDe[g] >= 0 && grains_[g].exemplaire == a.ex && grains_[g].piece == f.piece) { touche[in_->corpsDe[g]] = 2; in_->corpsDe[g] = -1; }
    if (tenu_.grain >= 0 && in_->corpsDe[tenu_.grain] < 0) tenu_.grain = -1;
    regrouper(touche);
    { Bruit b{Bruit::Explose}; b.t = tete_; b.p = p; b.energie = e; noter(b); }
    crevaisons(p, e);
    std::set<int> corps; for (int g : dedans) corps.insert(in_->corpsDe[g]);
    std::vector<int> temoins; for (int q : corps) temoins.push_back(in_->membres[q][0]);
    std::sort(dedans.begin(), dedans.end()); ouverts_.push_back({tete_, dedans});
    for (int g : temoins) if (in_->corpsDe[g] >= 0) eclater(in_->corpsDe[g], p, e / float(temoins.size()));
    herbe_.souffler(p, e, tete_);
    feu_->exploser(p, e, -1);
}
