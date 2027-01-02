// MARK: un véhicule qui roule d'un bloc
// Intact et loin, six cents bielles, pignons et gonds ne changent rien à ce qu'on voit. Tant que rien ne le touche, tous ses corps deviennent « cinématiques » et gardent leur place sur la caisse, sauf ses roues qui tournent.
// Son moteur, sa boîte, ses pédales et son volant sont les mêmes : `conduire` et `machine` ne changent pas. Au premier vrai coup, les mêmes corps, là où ils sont, avec leur allure, redeviennent pesants et articulés.
void Simulation::roulerDUnBloc(int ex, bool oui) {
    if (ex < 0 || size_t(ex) >= exemplaires_.size() || !exemplaires_[ex].actif->machine.presente) return;
    auto x = std::find_if(in_->blocs.begin(), in_->blocs.end(), [&](auto& b) { return b.ex == ex; });
    if (oui && x == in_->blocs.end()) in_->blocs.push_back({ex});
    else if (oui) x->attend = std::min(x->attend, REPREND_BLOC);
    else if (!oui && x != in_->blocs.end()) { commencer(); reprendreBloc(ex); std::erase_if(in_->blocs, [&](auto& b) { return b.ex == ex; }); }
}
bool Simulation::dUnBloc(int ex) const { return std::any_of(in_->blocs.begin(), in_->blocs.end(), [&](auto& b) { return b.ex == ex && b.pris; }); }
// Un véhicule de l'épisode, rendu vrai par un coup, et qui n'est pas encore au repos. Un véhicule du bac à sable n'y compte pas.
bool Simulation::vehiculeReveille() const {
    return std::any_of(in_->blocs.begin(), in_->blocs.end(), [&](auto& b) {
        const int g = b.pris ? -1 : meca_->caisse(b.ex), c = g < 0 ? -1 : in_->corpsDe[g];
        return c >= 0 && in_->bi().IsActive(in_->corps[c]);
    });
}

constexpr float JAMAIS_BLOC = 1e9f;  // s
constexpr float PENTE_BLOC = .03f;  // m
static Mat44 cap(Vec3 p, float a) { return Mat44::sRotationTranslation(Quat::sRotation(Vec3::sAxisY(), a), p); }

// Il n'y passe qu'entier, sur ses roues et calme : ce qu'il garde alors est la pose de son vrai poids sur ses vrais ressorts.
// Brisé ou un pneu percé, il n'y revient qu'arrêté, moteur éteint, et quand plus une de ses pièces ne bouge : il garde alors sa casse telle quelle, et ne coûte plus rien.
bool Simulation::prendreBloc(int rang) {
    auto& b = in_->blocs[rang];
    auto& bi = in_->bi(); auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
    // why: un camion criblé garde des pièces qui se touchent toujours ; un obus lointain, qui l'avait à peine poussé, le tenait pour éparpillé jusqu'à la fin de la partie, et il se calculait pièce par pièce. Dans un niveau dit, seul compte le temps de l'envol.
    if (auto e = in_->epars.find(b.ex); e != in_->epars.end() && (!menage_.large || !e->second.parti || tete_ < e->second.fin)) return false;
    if (feu_->ondeEnRoute() || (tenu_.grain >= 0 && grains_[tenu_.grain].exemplaire == b.ex)) return false;
    const int g0 = exemplaires_[b.ex].premierGrain, n = int(exemplaires_[b.ex].actif->morceaux.size());
    b.gonfle = b.crible = false; b.gele = !meca_->entier(b.ex);
    for (int g = g0; g < g0 + n && !b.gele; ++g) b.gele = in_->corpsDe[g] < 0;
    for (auto& l : liens_) if (b.gele) break; else if (l.rompu && grains_[l.a].exemplaire == b.ex) b.gele = true;
    for (auto& q : pneus_) if (q.exemplaire == b.ex && q.fuite > 0) {
        // why: arrêté, moteur coupé, il se figeait deux secondes après le coup, ses pneus encore presque pleins, et ne s'affaissait plus jamais
        if (creve > 1 && q.monte && q.pression > 8000 && corpsDuPneu(q) >= 0) { if (serre_ < 2) { b.calme = 0; return false; } b.gonfle = true; }  // figé en attendant, il se réveillera pour s'affaisser
        b.gele = true;
    }
    const int caisse = meca_->caisse(b.ex); if (caisse < 0 || in_->corpsDe[caisse] < 0) return false;
    const Body& C = *verrou.TryGetBody(in_->corps[in_->corpsDe[caisse]]);
    // why: criblé, son chauffeur mort, un camion roulait vrai jusqu'au bout de son élan, vingt secondes, et pesait autant que tous les morts. Quand la scène pèse trop, ce qui tient encore à lui repart d'un bloc avec lui ; ce qui en est tombé reste où il est.
    std::vector<char> laisse;
    if (b.gele && !b.gonfle && serre_ > 1 && C.GetLinearVelocity().Length() > .3f && std::none_of(pneus_.begin(), pneus_.end(), [&](auto& q) { return q.exemplaire == b.ex && q.fuite > 0 && q.monte && q.pression > 8000 && corpsDuPneu(q) >= 0; })) {  // un pneu qui se vide encore l'affaisse sous nos yeux ; à plat, il ne change plus
        laisse.assign(in_->corps.size(), 0); bool tient = true; AABox ici = C.GetWorldSpaceBounds(); ici.ExpandBy(Vec3::sReplicate(2));
        const auto lies = meca_->ensemble(in_->corpsDe[caisse]);  // ses pistons vont plus vite que lui, et sont pourtant à lui
        for (size_t c = 0; c < in_->corps.size() && tient; ++c) if (grains_[in_->membres[c][0]].exemplaire == b.ex && std::find(lies.begin(), lies.end(), int(c)) == lies.end()) {
            const Body& k = *verrou.TryGetBody(in_->corps[c]); if ((k.GetLinearVelocity() - C.GetPointVelocity(k.GetCenterOfMassPosition())).LengthSq() < .25f) continue;
            if (ici.Contains(Vec3(k.GetCenterOfMassPosition())) && masseCorps(int(c)) > 5) tient = false; else laisse[c] = 1;  // un éclat de vitre qui saute dans la cabine y saute encore
        }
        meca_->essieux(b.ex, [&](int grain, Vec3, float, bool) { const int c = in_->corpsDe[grain]; if (c < 0 || laisse[size_t(c)]) tient = false; });
        if (tient) b.gele = false, b.crible = true; else laisse.clear();
    }
    if (!b.gele) if (std::fabs(C.GetLinearVelocity().GetY()) > (b.crible ? .15f : .05f) || C.GetAngularVelocity().Length() > (b.crible ? .15f : .1f) || C.GetRotation().RotateAxisY().GetY() < .98f) return false;
    if (b.gele) {
        EtatMachine e; bool calme = !meca_->tourne(b.ex);
        // why: criblé, des morts à bord, un camion arrêté tremblait trop pour se figer et pesait à lui seul autant que toute la foule. Quand la scène pèse trop, il suffit que sa caisse ne bouge plus et que personne n'y accélère.
        const auto* m = meca_->de(b.ex); const bool presse = serre_ > 1 && m && m->demarreur <= 0 && m->ordre.gaz < .05f && C.GetLinearVelocity().Length() < .15f && C.GetAngularVelocity().Length() < .15f;
        if (presse) calme = true, meca_->de(b.ex)->contact = false;
        else for (size_t c = 0; c < in_->corps.size() && calme; ++c) if (grains_[in_->membres[c][0]].exemplaire == b.ex) {
            const Body& k = *verrou.TryGetBody(in_->corps[c]); calme = !k.IsActive() || (k.GetLinearVelocity().Length() < .02f && k.GetAngularVelocity().Length() * in_->taille(k).Length() < .04f);
        }
        if (!calme) { b.calme = 0; return false; }
        if (++b.calme < 10 || meca_->tourne(b.ex)) return false;
    }
    b.affaisse = false; b.calme = 0; b.roues.clear(); b.tous.clear();
    meca_->essieux(b.ex, [&](int grain, Vec3 axe, float rayon, bool dirige) { b.roues.push_back({grain, axe, Vec3::sZero(), rayon, 0, dirige}); });
    if (b.gele) for (auto& r : std::exchange(b.roues, {})) if (in_->corpsDe[r.grain] >= 0) b.roues.push_back(r);
    if (!b.gele && b.roues.size() < 3) return false;
    Vec3 devant = b.roues.empty() ? Vec3::sZero() : b.roues[0].axe.Cross(Vec3::sAxisY()); devant.SetY(0); if (devant.Length() < .9f) { if (!b.gele) return false; devant = Vec3::sAxisX(); } devant = devant.Normalized();
    b.cap = std::atan2(-devant.GetZ(), devant.GetX());
    // Il tourne autour du milieu de ses roues qui ne se braquent pas.
    Vec3 milieu = Vec3::sZero(), avant = milieu; int fixes = 0, dirigees = 0;
    for (auto& r : b.roues) { r.lieu = Vec3(bi.GetCenterOfMassPosition(in_->corps[in_->corpsDe[r.grain]])); if (r.dirige) avant += r.lieu, ++dirigees; else milieu += r.lieu, ++fixes; }
    if (!b.gele && (!fixes || !dirigees)) return false;
    milieu /= float(std::max(1, fixes)); avant /= float(std::max(1, dirigees)); b.empattement = std::max(1.f, (avant - milieu).Dot(devant)); milieu.SetY(0); b.ou = milieu;
    const Mat44 M0 = cap(b.ou, b.cap), F = M0.InversedRotationTranslation(); const auto pente = [&](Vec3 p) { return milieu_.relief && std::fabs(milieu_.relief(p.GetX(), p.GetZ())) > PENTE_BLOC; };
    for (auto& r : b.roues) { r.lieu = F * r.lieu; r.axe = F.Multiply3x3(r.axe).Normalized(); }
    if (!b.gele) for (auto& r : b.roues) if (pente(b.ou + Vec3(M0.Multiply3x3(r.lieu)))) return false;
    b.masse = 0; b.boite = AABox(); std::vector<std::pair<float, size_t>> gros;
    for (size_t c = 0; c < in_->corps.size(); ++c) if (grains_[in_->membres[c][0]].exemplaire == b.ex && (laisse.empty() || !laisse[c])) {
        const Body& k = *verrou.TryGetBody(in_->corps[c]); if (!k.IsDynamic()) return false;
        Interne::Bloc::Suit s{in_->membres[c][0], -1, F * Mat44(k.GetWorldTransform())};
        for (size_t r = 0; r < b.roues.size(); ++r) if (in_->corpsDe[b.roues[r].grain] == int(c)) s.roue = int(r);
        const AABox w = k.GetWorldSpaceBounds(); b.boite.Encapsulate(k.GetShape()->GetWorldSpaceBounds(F * Mat44(k.GetCenterOfMassTransform()), Vec3::sOne()));
        // Jolt ne cherche ce que rencontre un corps mené que s'il est éveillé : les roues, les plus grands morceaux et ce qui traîne dans l'herbe suffisent ; les autres suivent endormis.
        s.palpe = s.roue >= 0 || in_->corpsDe[caisse] == int(c) || (herbe_.pousse() && w.mMin.GetY() < herbe_.hauteur());
        gros.push_back({w.GetVolume(), b.tous.size()}); b.masse += masseCorps(int(c)); b.tous.push_back(s);
    }
    std::sort(gros.rbegin(), gros.rend()); for (size_t i = 0; i < std::min<size_t>(8, gros.size()); ++i) b.tous[gros[i].second].palpe = true;
    b.v = b.gele ? 0 : C.GetLinearVelocity().Dot(devant); b.tour = 0; b.pose = false; b.pris = true;
    for (auto& s : b.tous) { const BodyID id = in_->corps[in_->corpsDe[s.grain]]; bi.SetMotionType(id, EMotionType::Kinematic, EActivation::DontActivate); if (!s.palpe) bi.DeactivateBody(id); }
    meca_->mener(b.ex, true); { int n = 0, plats = 0; for (auto& q : pneus_) if (q.exemplaire == b.ex) ++n, plats += q.fuite > 0 || !q.monte; meca_->bloc(b.ex, b.masse, n ? float(plats) / float(n) : 0); }
    auto& l = in_->ecoute.blocs; l.resize(std::max(l.size(), exemplaires_.size()), 0); l[b.ex] = 1;
    return true;
}

// Deux rectangles vus du ciel se recouvrent-ils ?
static bool recouvre(const Mat44& A, const AABox& a, const Mat44& B, const AABox& b) {
    const Vec3 d = B * b.GetCenter() - A * a.GetCenter(), ea = a.GetExtent(), eb = b.GetExtent();
    for (const Vec3 u : {A.GetAxisX(), A.GetAxisZ(), B.GetAxisX(), B.GetAxisZ()}) {
        const auto large = [&](const Mat44& M, Vec3 e) { return std::fabs(M.GetAxisX().Dot(u)) * e.GetX() + std::fabs(M.GetAxisZ().Dot(u)) * e.GetZ(); };
        if (std::fabs(d.Dot(u)) > large(A, ea) + large(B, eb)) return false;
    }
    return true;
}

// Un mort tombé dans un véhicule qui roule, et qui n'y bouge plus, en fait partie : il le suit sans se calculer, et redevient pesant avec lui.
// why: quinze morts ballottés sur la benne d'un camion qui finissait son élan pesaient plus que toute la bataille, vingt secondes durant.
void Simulation::embarquerMorts() {
    if (in_->aEmbarquer.empty()) return;
    auto& bi = in_->bi(); auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
    for (auto& [ex, id] : std::exchange(in_->aEmbarquer, {})) {
        auto b = std::find_if(in_->blocs.begin(), in_->blocs.end(), [&](auto& b) { return b.ex == ex && b.pris; }); const int c = in_->rang(id); Body* k = verrou.TryGetBody(id);
        if (b == in_->blocs.end() || c < 0 || !k || !k->IsDynamic() || !k->IsInBroadPhase()) continue;
        b->tous.push_back({in_->membres[size_t(c)][0], -1, cap(b->ou, b->cap).InversedRotationTranslation() * Mat44(k->GetWorldTransform())});
        bi.SetMotionType(id, EMotionType::Kinematic, EActivation::DontActivate); bi.DeactivateBody(id); meca_->mener(grains_[size_t(in_->membres[size_t(c)][0])].exemplaire, true);
    }
}

void Simulation::avancerBlocs(double dt) {
    auto& bi = in_->bi(); auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); const float h = float(dt);
    for (size_t i = 0; i < in_->blocs.size(); ++i) if (auto& b = in_->blocs[i]; !b.pris && (b.attend -= h) <= 0) { b.attend = .05f; prendreBloc(int(i)); }
    for (auto& b : in_->blocs) if (b.pris) if (const int g = meca_->caisse(b.ex); g < 0 || in_->corpsDe[g] < 0) in_->ecoute.cognes.push_back(b.ex);  // parti ou en pièces : ceux qu'il portait ne restent pas en l'air
    for (auto& b : in_->blocs) if (b.pris && b.gonfle && std::none_of(pneus_.begin(), pneus_.end(), [&](auto& q) { return q.exemplaire == b.ex && q.fuite > 0 && q.monte && q.pression > 8000 && corpsDuPneu(q) >= 0; })) in_->ecoute.cognes.push_back(b.ex), b.gonfle = false, b.affaisse = true;
    for (auto& b : in_->blocs) if (b.pris) {
        float volant = 0; const float v0 = b.v; b.v = meca_->roulerBloc(b.ex, b.v, h, volant);
        if (b.gele && b.v != 0) { in_->ecoute.cognes.push_back(b.ex); b.v = 0; }  // on le remet en marche : au pas suivant, il est vrai
        if (b.v == 0 && v0 == 0) {  // arrêté : tout dort, jusqu'à ce qu'il reparte
            if (!b.pose) for (auto& s : b.tous) if (const int c = in_->corpsDe[s.grain]; c >= 0) { Body& k = *verrou.TryGetBody(in_->corps[c]); k.SetLinearVelocity(Vec3::sZero()); k.SetAngularVelocity(Vec3::sZero()); bi.DeactivateBody(in_->corps[c]); }
            b.pose = true; b.tour = 0; continue;
        }
        b.pose = false; b.tour = -b.v * std::tan(volant) / b.empattement;
        const float milieu = b.cap + .5f * b.tour * h; b.cap = std::remainder(b.cap + b.tour * h, 2 * JPH_PI);
        b.ou += Vec3(std::cos(milieu), 0, -std::sin(milieu)) * (b.v * h);
        const Mat44 M = cap(b.ou, b.cap); const Vec3 V = M.GetAxisX() * b.v, W = Vec3(0, b.tour, 0);
        // Ses ressorts ne jouent pas : quittant la route plate, il redevient vrai.
        if (milieu_.relief) for (auto& r : b.roues) if (const Vec3 p = M * r.lieu; std::fabs(milieu_.relief(p.GetX(), p.GetZ())) > PENTE_BLOC) { in_->ecoute.cognes.push_back(b.ex); break; }
        for (auto& r : b.roues) r.angle = std::remainder(r.angle + b.v / r.rayon * h, 2 * JPH_PI);
        for (auto& s : b.tous) {
            const int c = in_->corpsDe[s.grain]; if (c < 0) continue;
            Mat44 m = M * s.ou;
            if (s.roue >= 0) { auto& r = b.roues[s.roue]; m = M * Mat44::sTranslation(r.lieu) * Mat44::sRotation(r.axe, r.angle) * Mat44::sTranslation(-r.lieu) * s.ou; }
            const BodyID id = in_->corps[c]; const RVec3 p(m.GetTranslation()); const Quat q = m.GetQuaternion().Normalized();
            if (s.palpe) { bi.MoveKinematic(id, p, q, h); continue; }
            bi.SetPositionAndRotation(id, p, q, EActivation::DontActivate);
            Body& k = *verrou.TryGetBody(id); k.SetLinearVelocity(V + W.Cross(Vec3(k.GetCenterOfMassPosition()) - b.ou)); k.SetAngularVelocity(W);
        }
    }
    // Deux véhicules menés ne se sentent pas : dès qu'ils se touchent, les deux redeviennent vrais.
    std::vector<int> l;
    for (size_t i = 0; i < in_->blocs.size(); ++i) for (size_t j = i + 1; j < in_->blocs.size(); ++j) {
        auto &a = in_->blocs[i], &b = in_->blocs[j]; if (!a.pris || !b.pris || (a.pose && b.pose)) continue;
        // why: deux camions criblés, l'un poussant l'autre sans chauffeur, se rendaient vrais l'un l'autre sans fin, avec tous leurs morts. Celui qui rattrape l'autre le pousse : ils vont à la même allure.
        if (a.crible && b.crible && std::cos(a.cap - b.cap) > .9f && std::fabs(a.v - b.v) < 1.5f) {
            if (!recouvre(cap(a.ou, a.cap), a.boite, cap(b.ou, b.cap), b.boite)) continue;
            const bool devant = (b.ou - a.ou).Dot(cap(a.ou, a.cap).GetAxisX()) > 0; if (devant ? b.v < a.v : a.v < b.v) a.v = b.v = (a.v * a.masse + b.v * b.masse) / std::max(1.f, a.masse + b.masse), a.pose = b.pose = false;
            continue;
        }
        if (recouvre(cap(a.ou, a.cap), a.boite, cap(b.ou, b.cap), b.boite)) { l.push_back(a.ex); l.push_back(b.ex); }
    }
    for (int ex : l) if (dUnBloc(ex)) in_->ecoute.cognes.push_back(ex);  // au pas suivant
}

// Il redevient vrai. Ses arbres, ses pignons et ses pistons, qu'on ne faisait pas tourner, reprennent d'un coup l'allure que leur imposent ses roues et son moteur : sans cela, ils casseraient tout en l'attrapant.
void Simulation::reprendreBloc(int ex) {
    auto x = std::find_if(in_->blocs.begin(), in_->blocs.end(), [&](auto& b) { return b.ex == ex; }); if (x == in_->blocs.end()) return;
    if (x->pris) {
        if (moitie_.dt > 0) suite();
        auto& bi = in_->bi(); auto& verrou = in_->monde.GetBodyLockInterfaceNoLock();
        const Mat44 M = cap(x->ou, x->cap); const Vec3 V = M.GetAxisX() * x->v, W = Vec3(0, x->tour, 0);
        std::vector<BodyID> roues;
        for (auto& s : x->tous) if (const int c = in_->corpsDe[s.grain]; c >= 0) {
            const BodyID id = in_->corps[c]; if (bi.GetMotionType(id) != EMotionType::Kinematic) continue;
            Vec3 w = W; if (s.roue >= 0) { auto& r = x->roues[s.roue]; w += M.Multiply3x3(r.axe) * (x->v / r.rayon); roues.push_back(id); }
            else bi.SetMotionType(id, EMotionType::Dynamic, EActivation::Activate);
            Body& k = *verrou.TryGetBody(id); k.SetLinearVelocity(V + W.Cross(Vec3(k.GetCenterOfMassPosition()) - x->ou)); k.SetAngularVelocity(w);
        }
        in_->ecoute.blocs[ex] = 0; meca_->mener(ex, false); meca_->bloc(ex, 0);
        { std::set<int> portes; for (auto& s : x->tous) if (const int e = grains_[size_t(s.grain)].exemplaire; e != ex) portes.insert(e); for (int e : portes) meca_->mener(e, false), meca_->reprendre(e, -1, false); }
        meca_->entrainer(ex, x->v, roues);
        for (auto& s : x->tous) if (const int c = in_->corpsDe[s.grain]; c >= 0) { const BodyID id = in_->corps[c]; bi.SetMotionType(id, EMotionType::Dynamic, EActivation::Activate); bi.ActivateBody(id); bi.ResetSleepTimer(id); bi.InvalidateContactCache(id); }
    }
    const bool affaisse = x->affaisse;
    *x = {ex, false, false, false, 0, retourDUnBloc ? (serre_ > 1 && !affaisse ? .3f * REPREND_BLOC : REPREND_BLOC) : JAMAIS_BLOC};  // le temps que tout ce qui casse ait cassé, puis il y revient s'il peut
}
void Simulation::reprendreBlocs(const std::vector<int>& grains) {
    if (in_->blocs.empty()) return;
    std::set<int> l; for (int g : grains) if (g >= 0 && size_t(g) < grains_.size()) {
        if (dUnBloc(grains_[g].exemplaire)) { l.insert(grains_[g].exemplaire); continue; }
        if (const int c = in_->corpsDe[size_t(g)]; c >= 0 && in_->bi().GetMotionType(in_->corps[size_t(c)]) == EMotionType::Kinematic) for (auto& b : in_->blocs) if (b.pris && std::any_of(b.tous.begin(), b.tous.end(), [&](auto& s) { return in_->corpsDe[size_t(s.grain)] == c; })) l.insert(b.ex);  // un mort qu'il porte
    }
    for (int ex : l) reprendreBloc(ex);
}
