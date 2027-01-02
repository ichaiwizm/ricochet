// MARK: un personnage mené
// Ses corps deviennent « cinématiques » : Jolt les emmène à la vitesse dite, sans les peser ni résoudre leurs liaisons. Une douzaine de soldats qui marchent ne coûtent ainsi presque rien, et le monde les voit, les perce et les entend
// comme les autres. Au premier vrai coup, les mêmes corps, là où ils sont, avec leur allure, redeviennent pesants et articulés.
static Mat44 mat(const Pose& p) { return Mat44::sRotationTranslation(Quat(p.q[0], p.q[1], p.q[2], p.q[3]).Normalized(), v(p.p)); }

bool Simulation::mene(int ex) const { return std::any_of(in_->menes.begin(), in_->menes.end(), [&](auto& m) { return m.ex == ex; }); }
void Simulation::embarquer(int ex, int quoi) { auto& t = in_->ecoute.transports; if (t.size() <= size_t(ex)) t.resize(ex + 1, -1); t[ex] = quoi; }

bool Simulation::mener(int ex, const Mene& m, double duree) {
    if (ex < 0 || size_t(ex) >= exemplaires_.size()) return false;
    commencer();
    auto& bi = in_->bi(); const int g0 = exemplaires_[ex].premierGrain;
    auto x = std::find_if(in_->menes.begin(), in_->menes.end(), [&](auto& k) { return k.ex == ex; });
    if (x == in_->menes.end()) {
        for (int s = 0; s < 19; ++s) if (size_t(g0 + s) >= grains_.size() || !grains_[g0 + s].segment() || (in_->corpsDe[g0 + s] < 0 && (s < 5 || !demembre(ex)))) return false;  // un membre perdu ne l'empêche pas de bouger encore
        Interne::Joue j{ex, meca_->tenu(ex), 0, {}, {}};
        const int manche = j.arme >= 0 ? meca_->manche(ex) : -1;
        // Tout ce qui y pend suit : de proche en proche, chacun garde sa place sur le segment, ou sur l'arme, dont il dépend.
        std::vector<int> chef(in_->corps.size(), -1), file;
        auto prendre = [&](int c, int qui) { if (c < 0 || chef[c] >= 0) return; chef[c] = qui; file.push_back(c); };
        // Ce qui ne tient plus à son bassin n'est plus à lui. why: l'avant-bras arraché, encore entier, le suivait en l'air à sa place d'avant ; puis, sous terre, soulevait tout le corps
        std::vector<char> tient(in_->corps.size(), !demembre(ex)); tient[in_->corpsDe[g0]] = 1;
        for (bool encore = demembre(ex); encore;) { encore = false; meca_->chaque([&](const Liaison&, int a, int b) { const int A = in_->corpsDe[a], B = in_->corpsDe[b]; if (A >= 0 && B >= 0 && tient[A] != tient[B]) tient[A] = tient[B] = 1, encore = true; }); }
        for (int s = 0; s < 19; ++s) if (const int c = in_->corpsDe[g0 + s]; c >= 0 && tient[c]) prendre(c, s);
        if (manche >= 0) prendre(in_->corpsDe[manche], 19);
        meca_->pendus(ex, [&](int de, int quoi) { if (const int d = in_->corpsDe[de]; d >= 0 && chef[d] >= 0) prendre(in_->corpsDe[quoi], chef[in_->corpsDe[de]]); });
        for (size_t k = 0; k < file.size(); ++k) meca_->chaque([&](const Liaison&, int a, int b) { const int A = in_->corpsDe[a], B = in_->corpsDe[b]; if (A == file[k]) prendre(B, chef[A]); else if (B == file[k]) prendre(A, chef[B]); });
        auto ou = [&](int c) { return Mat44(bi.GetWorldTransform(in_->corps[c])); };
        std::array<Mat44, 20> d; for (int s = 0; s < 19; ++s) d[s] = in_->corpsDe[g0 + s] >= 0 ? ou(in_->corpsDe[g0 + s]).InversedRotationTranslation() : Mat44::sIdentity();
        d[19] = manche >= 0 ? ou(in_->corpsDe[manche]).InversedRotationTranslation() : Mat44::sIdentity();
        for (int c : file) j.tous.push_back({in_->membres[c][0], chef[c], chef[c] < 19 && in_->corpsDe[g0 + chef[c]] == c ? Mat44::sIdentity() : d[chef[c]] * ou(c)});
        for (auto& t : j.tous) if (t.chef < 19 && in_->corpsDe[g0 + t.chef] == in_->corpsDe[t.grain]) t.grain = g0 + t.chef;
        in_->menes.push_back(std::move(j)); x = in_->menes.end() - 1;
        auto& l = in_->ecoute.menes; l.resize(std::max(l.size(), exemplaires_.size()), 0);
        for (int e : {ex, x->arme}) if (e >= 0) { l[e] = ex + 1; meca_->mener(e, true); }
    }
    for (int s = 0; s < 19; ++s) x->vers[s] = mat(m.os[s]);
    x->vers[19] = mat(m.arme); x->fin = tete_ + duree;
    return true;
}

// Chacun va vers sa place : la part du chemin que ce pas couvre. Un corps refait par une casse rejoint les autres de lui-même.
void Simulation::avancerMenes(double dt) {
    auto& bi = in_->bi();
    for (auto& j : in_->menes) {
        const double reste = j.fin - tete_; const float part = reste <= 1e-7 ? 0 : dt >= reste - 1e-7 ? 1 : float(dt / reste);
        for (auto& t : j.tous) {
            const int c = in_->corpsDe[t.grain]; if (c < 0) continue;
            const BodyID id = in_->corps[c]; Body* b = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id); if (!b) continue;
            if (!b->IsKinematic()) bi.SetMotionType(id, EMotionType::Kinematic, EActivation::Activate);
            const Vec3 p(b->GetPosition()); const Quat q = b->GetRotation(); Vec3 vers = p; Quat tour = q;
            if (part > 0) { const Mat44 m = j.vers[t.chef] * t.ou; vers = p + part * (m.GetTranslation() - p); tour = q.SLERP(m.GetQuaternion(), part).Normalized(); }
            bi.MoveKinematic(id, RVec3(vers), tour, float(dt));
            t.v = b->GetLinearVelocity(); t.w = b->GetAngularVelocity();
        }
    }
}

// Les pierres du décor où ce corps est enfoncé, sans la terre ; de combien, et par où en sortir au plus court.
struct Pierre { BodyID quoi; float fond; Vec3 sortie; };
static std::vector<Pierre> pierres(const PhysicsSystem& w, const std::vector<BodyID>& fixes, BodyID id) {
    struct Tout final : CollideShapeCollector { std::vector<Pierre> l; void AddHit(const CollideShapeResult& h) override {
        auto k = std::find_if(l.begin(), l.end(), [&](auto& p) { return p.quoi == h.mBodyID2; }); if (k == l.end()) l.push_back({h.mBodyID2, 0, Vec3::sZero()}), k = l.end() - 1;
        if (h.mPenetrationDepth > k->fond) k->fond = h.mPenetrationDepth, k->sortie = -h.mPenetrationAxis.NormalizedOr(Vec3::sZero()); } } t;
    const Body* b = w.GetBodyLockInterfaceNoLock().TryGetBody(id); if (!b) return {};
    w.GetNarrowPhaseQueryNoLock().CollideShape(b->GetShape(), Vec3::sReplicate(1), b->GetCenterOfMassTransform(), {}, RVec3::sZero(), t, {}, SpecifiedObjectLayerFilter(FIXE));
    std::erase_if(t.l, [&](auto& p) { const Body* o = w.GetBodyLockInterfaceNoLock().TryGetBody(p.quoi); return !o || o->GetShape()->GetType() == EShapeType::HeightField || std::find(fixes.begin(), fixes.end(), p.quoi) == fixes.end(); });
    return t.l;
}
// Sorti de la pierre, il la touche comme les autres.
void Simulation::sortir() {
    auto& bi = in_->bi();
    std::erase_if(in_->ecoute.dedans, [&](auto& d) {
        if (!bi.IsAdded(d.first)) return true; if (!bi.IsActive(d.first)) return false;
        for (auto& p : pierres(in_->monde, in_->fixes, d.first)) if (p.quoi == d.second) return p.fond < .001f;
        return true;
    });
}

void Simulation::rendre(int ex, Sort r) {
    auto x = std::find_if(in_->menes.begin(), in_->menes.end(), [&](auto& k) { return k.ex == ex; }); if (x == in_->menes.end() || r == Sort::Mene) return;
    if (moitie_.dt > 0) suite();
    auto& bi = in_->bi();
    for (auto& t : x->tous) if (const int c = in_->corpsDe[t.grain]; c >= 0) {
        const BodyID id = in_->corps[c]; if (bi.GetMotionType(id) != EMotionType::Kinematic) continue;
        bi.SetMotionType(id, EMotionType::Dynamic, EActivation::Activate); bi.SetLinearAndAngularVelocity(id, t.v, t.w); bi.ResetSleepTimer(id);
        bi.InvalidateContactCache(id);
    }
    // Ses semelles entrent dans le sol de ce que l'animation y pose : il en sort d'un bloc. why: les pieds enfouis d'un centimètre, chaque pas le soulevait sans qu'il ait de quoi le payer ; défait à chaque fois, il restait debout, mort
    float bas = 0;
    for (auto& t : x->tous) if (const int c = in_->corpsDe[t.grain]; c >= 0) {
        const RMat44 m = bi.GetWorldTransform(in_->corps[c]); float b = 0; for (int g : in_->membres[c]) for (auto& p : in_->bouts[g].points) { const RVec3 q = m * RVec3(p); b = std::min(b, float(q.GetY()) - (decor_ ? std::max(0.f, decor_->hauteur(float(q.GetX()), float(q.GetZ()))) : 0.f)); } bas = std::min(bas, b);
    }
    if (bas < 0) for (auto& t : x->tous) if (const int c = in_->corpsDe[t.grain]; c >= 0) bi.SetPosition(in_->corps[c], bi.GetPosition(in_->corps[c]) - RVec3(0, bas, 0), EActivation::DontActivate);
    // why: l'animation couche un homme en travers d'un muret, ou lui passe les bras dedans. Rendu là, la pierre le poussait des deux côtés à la fois : ses articulations s'ouvraient, et toutes leurs reprises, à chaque pas, n'y pouvaient rien ; le jeu ralentissait une demi-minute.
    // Un pied un peu enfoncé dans ce qui le porte n'est pas pris : la pierre le remonte.
    for (auto& t : x->tous) if (const int c = in_->corpsDe[t.grain]; c >= 0) for (auto& p : pierres(in_->monde, in_->fixes, in_->corps[c]))
        if (p.fond > .005f && !(p.sortie.GetY() > .7f && p.fond < .06f)) if (const std::pair d(in_->corps[c], p.quoi); std::find(in_->ecoute.dedans.begin(), in_->ecoute.dedans.end(), d) == in_->ecoute.dedans.end()) in_->ecoute.dedans.push_back(d);
    const int arme = x->arme; in_->menes.erase(x);
    for (int e : {ex, arme}) if (e >= 0) { in_->ecoute.menes[e] = 0; meca_->mener(e, false); }
    meca_->reprendre(ex, arme, r == Sort::Tombe);
    in_->rendus[ex] = 10;  // mesuré : trois au plus
}
void Simulation::crisper(int ex, int segment, const Pose& p, float part) { commencer(); if (!mene(ex)) meca_->crisper(ex, segment, Quat(p.q[0], p.q[1], p.q[2], p.q[3]).Normalized(), part); }
void Simulation::trainer(int ex, V3 vers, float vite, float force, double dt) {  // ses bras le tirent : jamais plus fort que `force`, jamais plus vite que `vite`
    commencer(); const int c = in_->corpsDe[exemplaires_[ex].premierGrain + 2]; if (c < 0 || mene(ex)) return; auto& bi = in_->bi(); const BodyID id = in_->corps[c]; const Vec3 d = v(vers); const float manque = vite - bi.GetLinearVelocity(id).Dot(d);
    if (manque > 0) bi.AddImpulse(id, d * std::min(force * float(dt), 30 * manque));
}
void Simulation::desserrer(int ex) { commencer(); if (!mene(ex)) meca_->desserrer(ex); }

// Un personnage atteint : celui qui le mène dit ce qu'il en reste, sur le plus fort de ce qu'il a reçu d'un coup.
void Simulation::atteindreMenes(const std::vector<Atteinte>& l) {  // `exemplaire` y tient le grain touché
    std::map<int, Atteinte> qui;
    for (auto a : l) {
        const int g = a.exemplaire; if (g < 0 || size_t(g) >= grains_.size() || in_->corpsDe[g] < 0) continue;
        const size_t e = grains_[g].exemplaire; if (e >= in_->ecoute.menes.size() || !in_->ecoute.menes[e]) continue;
        const int ex = in_->ecoute.menes[e] - 1; a.exemplaire = ex; a.segment = 19;
        for (auto& j : in_->menes) if (j.ex == ex) for (auto& t : j.tous) if (in_->corpsDe[t.grain] == in_->corpsDe[g]) a.segment = t.chef;
        auto [k, neuf] = qui.try_emplace(ex, a); if (neuf) continue;
        // Une balle qui traverse un bras puis la poitrine a touché la poitrine ; un souffle pousse tout le corps.
        const auto poids = [](const Atteinte& y) { return y.energie * (y.segment == 19 ? .01f : y.segment <= 4 ? (y.cause == Atteinte::Balle ? 25.f : 4.f) : 1.f); }; const float E = k->second.energie + a.energie; const V3 p{k->second.elan[0] + a.elan[0], k->second.elan[1] + a.elan[1], k->second.elan[2] + a.elan[2]};
        if (poids(a) > poids(k->second)) k->second = a;
        if (a.cause == Atteinte::Souffle) k->second.energie = E, k->second.elan = p;
    }
    for (auto& [ex, a] : qui) rendre(ex, atteint_ ? atteint_(a) : Sort::Tombe);
}
void Simulation::heurterMenes() {
    std::vector<Atteinte> l;
    // Un hayon, une portière qui bat, une roue qui se tasse : le véhicule est à l'arrêt, ce qui bouge dessus ne renverse personne.
    auto garee = [&](BodyID quoi) {
        const int c = in_->rang(quoi); if (c < 0) return false; const auto& x = exemplaires_[grains_[in_->membres[c][0]].exemplaire]; if (!x.actif->machine.presente || in_->bi().GetLinearVelocity(quoi).LengthSq() > 36) return false;
        float gros = 0, vite = 1e9f; for (size_t i = 0; i < x.actif->morceaux.size(); ++i) if (x.actif->morceaux[i].masse > gros) if (const int k = in_->corpsDe[x.premierGrain + int(i)]; k >= 0) gros = x.actif->morceaux[i].masse, vite = in_->bi().GetLinearVelocity(in_->corps[k]).LengthSq();
        return vite < 1.5f * 1.5f;
    };
    for (auto& h : std::exchange(in_->ecoute.heurtes, {})) if (const int c = in_->rang(h.moi); c >= 0 && in_->rang(h.quoi) >= 0 && !garee(h.quoi))
        l.push_back({in_->membres[c][0], 0, .5f * h.masse * h.v.LengthSq(), v(h.masse * h.v), v(Vec3(in_->bi().GetCenterOfMassPosition(h.moi))), Atteinte::Choc});
    atteindreMenes(l);
}

// Côté muscles et prises.
void Mecanique::mener(int ex, bool oui) { if (menes.size() <= size_t(ex)) menes.resize(ex + 1, 0); menes[ex] = oui; }
int Mecanique::manche(int ex) const { for (auto& p : prises_) if (const int m = p.main - m_.exemplaires[ex].premierGrain; m == 8 || m == 15) return p.objet; return -1; }
void Mecanique::pendus(int ex, const std::function<void(int, int)>& f) const { for (auto& p : prises_) if (const int m = p.main - m_.exemplaires[ex].premierGrain; m >= 0 && m < 19 && m != 8 && m != 15) f(p.main, p.objet); }
// Un muscle qui travaille encore chez qui est à terre : vers où, vu de son père, et avec quelle part de sa force.
void Mecanique::crisper(int ex, int s, Quat vers, float part) {
    using E = SixDOFConstraint::EAxis;
    for (auto& l : liaisons_) if (l.ex == ex && l.l.muscle > 0 && l.c && !l.rompu && m_.grains[l.b].morceau == s && m_.grains[l.a].morceau != s) {
        auto& p = pivot(l); for (auto a : {E::RotationX, E::RotationY, E::RotationZ}) { auto& m = p.GetMotorSettings(a); m.mSpringSettings = SpringSettings(ESpringMode::StiffnessAndDamping, std::max(.3f * part * l.l.raideur, .01f), std::max(.3f * part * l.l.amorti, .01f)); m.SetTorqueLimit(part * l.l.muscle); p.SetMotorState(a, part > 0 ? EMotorState::Position : EMotorState::Off); }
        if (part <= 0 && (s == 10 || s == 17)) { auto& m = p.GetMotorSettings(E::RotationY); m.mSpringSettings = SpringSettings(ESpringMode::StiffnessAndDamping, 4, .8f); m.SetTorqueLimit(8); p.SetMotorState(E::RotationY, EMotorState::Position); vers = Quat::sIdentity(); }  // comme dans reprendre
        p.SetTargetOrientationBS(vers); m_.monde.GetBodyInterfaceNoLock().ActivateConstraint(l.c);
    }
}
void Mecanique::reprendre(int ex, int arme, bool mou) {
    for (auto& l : liaisons_) if (l.ex == ex || l.ex == arme) { l.effort = l.dehors = l.cote = l.doute = 0; l.vue = false; l.tire = Vec3::sZero(); if (l.c) l.c->ResetWarmStart(); if (l.came) l.came->ResetWarmStart(); }
    // Ses mains tiennent l'arme là où elles sont, pas où elles l'avaient prise.
    for (auto& p : prises_) if (m_.grains[p.main].exemplaire == ex) {
        const Body *a = corps(p.main), *b = corps(p.objet); if (!a || !b || a == b) continue;
        const Vec3 paume = Vec3(a->GetWorldTransform().InversedRotationTranslation() * (b->GetWorldTransform() * p.manche)); const bool loin = (paume - p.paume).Length() > .06f;
        p.orientation = b->GetRotation().Conjugated() * a->GetRotation(); if (!loin) p.paume = paume;
        if (p.c) { m_.monde.RemoveConstraint(p.c); p.c = nullptr; }
    }
    for (auto& r : muscles_) if (r.ex == ex) r.equilibre = nullptr;
    serrer();
    if (!mou) return;
    abandonner(ex);
    // Plus aucun tonus : ses articulations frottent à peine. why: à ce qu'elles frottent chez un vivant, un mort gardait la jambe en l'air
    // Un genou très plié tend encore sa cuisse, muscles morts ou non : à plat ventre, le tibia ne reste pas en équilibre à la verticale (4 N.m par radian, estimation).
    using E = SixDOFConstraint::EAxis; const int g0 = m_.exemplaires[ex].premierGrain;
    for (auto& l : liaisons_) if (l.ex == ex && l.l.muscle && l.c) {
        auto& p = pivot(l); for (auto a : {E::RotationX, E::RotationY, E::RotationZ}) p.SetMaxFriction(a, .05f * l.l.frottement);
        if (const int b = l.b - g0; b != 10 && b != 17) continue;
        auto& m = p.GetMotorSettings(E::RotationY); m.mSpringSettings = SpringSettings(ESpringMode::StiffnessAndDamping, 4, .8f); m.SetTorqueLimit(8); p.SetMotorState(E::RotationY, EMotorState::Position);  // Y du pivot : le pli du genou
    }
}
