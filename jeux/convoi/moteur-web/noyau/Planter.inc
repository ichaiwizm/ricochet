// Tenir debout : l'ancrage au sol, et comment un arbre plie au vent.
// Tout vient de trois nombres : `ancre` d'un morceau (N que ses racines tiennent), `flexion` d'une matière (Pa, rupture en flexion), `feuille` (m, la taille de ses feuilles).
// Un objet qui n'en porte aucun ne passe jamais ici.
namespace {
constexpr float TRAINEE_FEUILLAGE = .35f;   // un feuillage se couche dans le vent : 0,2 à 0,5 selon l'essence et la vitesse (estimation d'après Vollsinger et al. 2005)
constexpr float TRAINEE_BOIS = 1;           // un cylindre
constexpr float LISSAGE_ANCRE = .03f;       // s ; la terre autour des racines étale un choc (estimation)
constexpr float PLI_FEUILLAGE = 7e-4f;      // rad par (m/s)², ce que penche un bout de rameau chargé de feuilles (estimation)
constexpr float PLI_MAX = .30f, JOINT_MAX = .12f;  // rad
constexpr float TERRE_RACINES = .8f;        // m ; dans une pente, ses racines du haut s'enfoncent d'autant
constexpr float PALIER = 2;                 // m/s ; un arbre se juge à chaque palier de vent qu'il n'a pas encore connu
constexpr size_t FEUILLES_PAR_COUP = 160;
}

// Le corps `c` est-il encore où l'objet a été posé, debout sur le sol ?
bool Simulation::aSaPlace(int c) const {
    const auto& x = exemplaires_[grains_[in_->membres[c][0]].exemplaire];
    const Quat q0(x.depart.q[0], x.depart.q[1], x.depart.q[2], x.depart.q[3]);
    // why: sur un relief, un arbre posé n'est jamais à la hauteur zéro ; il n'avait alors aucune racine, et se couchait d'un mètre au premier coup reçu
    const float haut = x.depart.p[1] - (milieu_.relief ? milieu_.relief(x.depart.p[0], x.depart.p[2]) : 0);
    if (haut > .02f || haut < (milieu_.relief ? -TERRE_RACINES : -.02f) || (q0 * Vec3::sAxisY()).GetY() < .999f) return false;
    auto& bi = in_->bi(); const Quat q = bi.GetRotation(in_->corps[c]);
    return (Vec3(bi.GetPosition(in_->corps[c])) - v(x.depart.p)).Length() < .03f && std::fabs(q.Dot(q0)) > .9995f;
}
void Simulation::desamarrer(BodyID id) {
    auto& l = in_->charpentes;
    for (size_t i = 0; i < l.size(); ++i) if (l[i]->corps == id) { if (l[i]->prise) in_->monde.RemoveConstraint(l[i]->prise); l[i]->prise = nullptr; l.erase(l.begin() + i); break; }
    std::erase(in_->ecoute.plantes, id);
}
// Les racines sortent de terre : l'objet n'est plus tenu que par son poids.
void Simulation::deraciner(int c) {
    const BodyID id = in_->corps[c]; if (std::find(in_->ecoute.plantes.begin(), in_->ecoute.plantes.end(), id) == in_->ecoute.plantes.end()) return;
    in_->arraches.resize(grains_.size(), 0); for (int g : in_->membres[c]) in_->arraches[g] = 1;
    // why: rompu par une charge, il part déjà devant elle ; un bout de souche que la même charge déterrait ensuite le tournait de côté.
    const int ex = grains_[in_->membres[c][0]].exemplaire; const bool tombe = std::any_of(in_->chancelants.begin(), in_->chancelants.end(), [&](auto& y) { const int o = in_->rang(y.id); return o >= 0 && grains_[in_->membres[o][0]].exemplaire == ex && masseCorps(o) >= masseCorps(c); });
    for (auto& k : in_->charpentes) if (k->corps == id) if (const Vec3 d = Vec3::sAxisY().Cross(k->moment); d.LengthSq() > 1 && !tombe) in_->penchent[k->exemplaire] = 5 * d.Normalized();  // la terre s'ouvre du côté d'où on le pousse ; ce qui l'a arraché l'emporte sur son poids
    desamarrer(id); guetter(c); epoque();
}
bool Simulation::plante(int g) const { return in_->corpsDe[g] >= 0 && std::find(in_->ecoute.plantes.begin(), in_->ecoute.plantes.end(), in_->corps[in_->corpsDe[g]]) != in_->ecoute.plantes.end(); }
// Ce qui est planté et n'a pas encore sa prise la reçoit ; sa charpente se lit au même moment.
void Simulation::amarrer() {
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        const BodyID id = in_->corps[c]; const int ex = grains_[in_->membres[c][0]].exemplaire; const auto& a = *exemplaires_[ex].actif; const float e = exemplaires_[ex].echelle;
        std::vector<int> pieds; float force = 0; Vec3 pied = Vec3::sZero();
        for (int g : in_->membres[c]) {
            const float tient = a.morceaux[grains_[g].morceau].ancre * e * e * e; if (tient <= 0 || (size_t(g) < in_->arraches.size() && in_->arraches[g])) continue;
            float bas = 1e9f; for (auto& p : in_->bouts[g].points) bas = std::min(bas, p.GetY());
            if (bas > .03f * e) continue;  // la moitié du haut d'un morceau tranché n'a plus de racine
            Vec3 p = in_->bouts[g].centre; p.SetY(0); pieds.push_back(g); force += tient; pied += p * tient;
        }
        if (pieds.empty() && in_->bi().GetShape(id)->GetWorldSpaceBounds(in_->bi().GetCenterOfMassTransform(id), Vec3::sOne()).GetSize().GetY() > 1 && std::any_of(a.morceaux.begin(), a.morceaux.end(), [](auto& m) { return m.ancre > 0; })) guetter(int(c));
        if (pieds.empty() || std::any_of(in_->charpentes.begin(), in_->charpentes.end(), [&](auto& k) { return k->corps == id; }) || !aSaPlace(int(c))) continue;
        auto k = std::make_shared<Plante>(); k->corps = id; k->exemplaire = ex; k->force = force; k->pied = pied / force;
        for (int g : pieds) { Vec3 p = in_->bouts[g].centre - k->pied; p.SetY(0); const Vec3 t = in_->bouts[g].coque->GetLocalBounds().GetExtent(); k->couple += std::sqrt(p.LengthSq() + t.GetX() * t.GetZ()) * a.morceaux[grains_[g].morceau].ancre * e * e * e; }
        Body *sol = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(in_->solId), *corps = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(id);
        FixedConstraintSettings s; s.mAutoDetectPoint = false; s.mPoint1 = s.mPoint2 = corps->GetWorldTransform() * RVec3(k->pied);
        k->prise = static_cast<TwoBodyConstraint*>(s.Create(*sol, *corps)); in_->monde.AddConstraint(k->prise);
        in_->ecoute.plantes.push_back(id);
        k->pieds = pieds; lirePlante(*k, int(c), pieds);
        in_->charpentes.push_back(k);
    }
}
// Du pied vers les bouts : le plus court chemin dans le bois. La section d'un morceau coupe tout ce qui relie au reste ce qui est au moins aussi loin que lui.
void Simulation::lirePlante(Plante& k, int c, const std::vector<int>& pieds) const {
    const auto& ms = in_->membres[c]; const auto& a = *exemplaires_[k.exemplaire].actif;
    k.premier = *std::min_element(ms.begin(), ms.end()); const int n = *std::max_element(ms.begin(), ms.end()) - k.premier + 1;
    auto bois = [&](int g) { auto& m = a.matieres[grains_[g].matiere]; return m.flexion > 0 && m.feuille <= 0; };
    std::vector<std::vector<int>> voisins(n); std::vector<char> dedans(n, 0); for (int g : ms) dedans[g - k.premier] = 1;
    for (size_t i = 0; i < liens_.size(); ++i) { auto& l = liens_[i]; if (l.rompu || l.a < k.premier || l.b < k.premier || l.a - k.premier >= n || l.b - k.premier >= n || !dedans[l.a - k.premier] || !dedans[l.b - k.premier]) continue; voisins[l.a - k.premier].push_back(int(i)); voisins[l.b - k.premier].push_back(int(i)); }
    std::vector<float> loin(n, 1e9f); std::vector<int> pere(n, -1);
    std::set<std::pair<float, int>> file; for (int g : pieds) { loin[g - k.premier] = 0; file.insert({0, g - k.premier}); }
    std::vector<int> ordre;
    while (!file.empty()) {
        const int i = file.begin()->second; file.erase(file.begin()); ordre.push_back(i);
        for (int j : voisins[i]) {
            auto& l = liens_[j]; const int o = (l.a - k.premier == i ? l.b : l.a) - k.premier; if (!bois(i + k.premier) && bois(o + k.premier)) continue;  // un feuillage ne porte pas une branche
            const float d = loin[i] + (v(l.centre) - in_->bouts[i + k.premier].centre).Length() + (v(l.centre) - in_->bouts[o + k.premier].centre).Length();
            if (d >= loin[o] - 1e-6f) continue;
            file.erase({loin[o], o}); loin[o] = d; pere[o] = i; file.insert({d, o});
        }
    }
    k.rang.assign(n, -1);
    // Du plus loin au plus près, ce qui se tient se réunit ; à chaque arrivée, le bord du groupe est la section qui le porte.
    std::vector<int> tete(n); std::iota(tete.begin(), tete.end(), 0); auto racine = [&](int i) { while (tete[i] != i) i = tete[i] = tete[tete[i]]; return i; };
    std::vector<char> la(n, 0); std::vector<std::vector<int>> groupe(n);
    for (size_t r = ordre.size(); r-- > 0;) {
        const int i = ordre[r]; const bool dur = bois(i + k.premier); la[i] = 1; groupe[i].insert(groupe[i].begin(), i);
        if (dur) for (int j : voisins[i]) {
            const int o = (liens_[j].a - k.premier == i ? liens_[j].b : liens_[j].a) - k.premier; if (!la[o] || !bois(o + k.premier)) continue;
            const int x = racine(i), y = racine(o); if (x == y) continue;
            tete[y] = x; groupe[x].insert(groupe[x].end(), groupe[y].begin(), groupe[y].end()); groupe[y].clear();
        }
        if (pere[i] < 0) continue;  // au pied : c'est le sol qui porte
        // Un feuillage pèse sur ce qui le porte.
        const int R = racine(i); Plante::Section s{i + k.premier, pere[i], !dur, {}, {}, Vec3::sZero(), 0, 0};
        for (int x : groupe[R]) s.porte.push_back(x + k.premier);
        if (!dur) for (int j : voisins[i]) if (liens_[j].a - k.premier == pere[i] || liens_[j].b - k.premier == pere[i]) { s.liens.push_back(j); s.centre += v(liens_[j].centre) * liens_[j].aire; s.aire += liens_[j].aire; }  // il plie là d'où part son rameau
        if (dur) for (int x : groupe[R]) if (bois(x + k.premier)) for (int j : voisins[x]) {
            const int o = (liens_[j].a - k.premier == x ? liens_[j].b : liens_[j].a) - k.premier;
            if ((la[o] && racine(o) == R) || !bois(o + k.premier)) continue;
            s.liens.push_back(j); s.centre += v(liens_[j].centre) * liens_[j].aire; s.aire += liens_[j].aire;
        }
        if (s.aire <= 0) continue;
        s.centre /= s.aire; s.longueur = (in_->bouts[s.grain].centre - in_->bouts[pere[i] + k.premier].centre).Length();
        if (!dur) { const int x = racine(pere[i]); const auto l = groupe[i]; groupe[x].insert(groupe[x].end(), l.begin(), l.end()); }
        k.sections.push_back(std::move(s));
    }
    std::reverse(k.sections.begin(), k.sections.end());
    for (size_t i = 0; i < k.sections.size(); ++i) k.rang[k.sections[i].grain - k.premier] = int(i);
    for (auto& s : k.sections) s.parent = k.rang[s.parent];
}
// Ce que le vent pousse sur ce morceau, dans le repère de l'objet.
static Vec3 pousseeDuVent(const Matiere& m, float volume, Vec3 w) { return w * (.5f * 1.2f * (m.feuille > 0 ? TRAINEE_FEUILLAGE : TRAINEE_BOIS) * std::pow(volume, 2 / 3.f) * w.Length()); }

// Ce qui s'ajoute au poids : le vent au plus fort de ce qu'il a déjà soufflé, la main ; et ce que les racines tiennent. Le calcul lui-même est dans Porter.inc.
bool Simulation::charger(const std::vector<int>& corps, const std::vector<int>& rang, Charpente& c, uint64_t& nom) const {
    bool dehors = false;
    auto tirer = [&](int g, Vec3 f, Vec3 ou) { auto& N = c.noeuds[rang[g]]; const Vec3 m = (ou - Vec3(float(N.p[0]), float(N.p[1]), float(N.p[2]))).Cross(f); for (int i = 0; i < 3; ++i) N.f[i] += f[i], N.m[i] += m[i]; };
    for (int k : corps) {
        for (int g : in_->membres[k]) if (exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].flexion > 0) {
            const int feu = size_t(g) < in_->solidite.size() ? int(std::lround(20 * in_->solidite[g])) : 20, lame = size_t(g) < in_->entames.size() ? int(std::lround(1e4f * in_->entames[g])) : 0;
            if (feu < 20 || lame) { dehors = true; nom = meler(meler(nom, uint64_t(g)), uint64_t(feu + 32 * lame)); }
        }
        auto i = std::find_if(in_->charpentes.begin(), in_->charpentes.end(), [&](auto& p) { return p->corps == in_->corps[k]; }); if (i == in_->charpentes.end()) continue;
        auto& p = **i; const auto& a = *exemplaires_[p.exemplaire].actif; const RMat44 M = in_->bi().GetWorldTransform(p.corps);
        for (int g : p.pieds) {
            Vec3 q = Vec3(M * RVec3(in_->bouts[g].centre)); q.SetY(0); const Vec3 t = in_->bouts[g].coque->GetLocalBounds().GetExtent();
            const double raide = double(a.matieres[grains_[g].matiere].rigidite) * std::cbrt(std::max(1e-9f, grains_[g].volume)); c.appuis.push_back({rang[g], {q.GetX(), 0, q.GetZ()}, raide, true, raide * t.GetX() * t.GetZ() / 3});
        }
        if (p.souffle > 0) {
            dehors = true; nom = meler(meler(nom, uint64_t(std::lround(p.souffle * 4))), uint64_t(int64_t(std::lround(20 * p.vent[0]) * 4096 + std::lround(20 * p.vent[1]))));
            const Vec3 u = Vec3(p.vent[0], 0, p.vent[1]).NormalizedOr(Vec3::sZero()) * p.souffle;
            for (int g : in_->membres[k]) { const Vec3 o = Vec3(M * RVec3(in_->bouts[g].centre)); tirer(g, pousseeDuVent(a.matieres[grains_[g].matiere], grains_[g].volume, u), o); }
        }
        for (auto& x : in_->charges) if (in_->corpsDe[x.grain] == k) {
            const float pas = std::max(20.f, .02f * masseCorps(k) * g_); Vec3 f = x.force / pas; f = Vec3(std::round(f.GetX()), std::round(f.GetY()), std::round(f.GetZ())) * pas; if (f.IsNearZero()) continue;
            dehors = true; nom = meler(nom, uint64_t(x.grain)); for (int i = 0; i < 3; ++i) nom = meler(nom, uint64_t(int64_t(std::lround(f[i])))); tirer(x.grain, f, x.ou);
        }
    }
    return dehors;
}
uint64_t Simulation::autour() {
    uint64_t h = 0;
    for (auto& p : in_->charpentes) {
        const AirGPU a = vent_.air(tempsAir(tete_));
        if ((a.ux != 0 || a.uz != 0) && ventMenace() && !p->tient) { const Vec3 o = Vec3(in_->bi().GetCenterOfMassPosition(p->corps)); float x, z; smVent(a, o.GetX(), o.GetY(), o.GetZ(), x, z); p->souffle = std::max(p->souffle, PALIER * std::floor(std::hypot(x, z) / PALIER)); }
        h = meler(h, uint64_t(std::lround(p->souffle * 4)));
    }
    for (auto& x : in_->charges) { const float pas = std::max(20.f, .02f * masseCorps(in_->corpsDe[x.grain]) * g_); for (int i = 0; i < 3; ++i) h = meler(h, uint64_t(int64_t(std::lround(x.force[i] / pas)))); }
    auto fibre = [&](size_t g) { return exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].flexion > 0; };
    for (size_t g = 0; g < in_->solidite.size() && g < grains_.size(); ++g) if (in_->solidite[g] < .975f && fibre(g)) h = meler(h, g * 32 + uint64_t(std::lround(20 * in_->solidite[g])));
    for (size_t g = 0; g < in_->entames.size() && g < grains_.size(); ++g) if (in_->entames[g] > 0 && fibre(g)) h = meler(h, g + (uint64_t(std::lround(1e4f * in_->entames[g])) << 32));
    return h;
}
// Le vent réglé, au plus fort de ses rafales, casserait-il quelque chose ?
// why: l'air met une seconde à s'établir ; jugé sur l'air de l'instant, tout l'arbre se recalculait à chaque image. Un vent qui monte se juge une fois, là où il va ; un vent qui tombe garde son verdict jusqu'à ce qu'il soit établi.
bool Simulation::ventMenace() {
    if (in_->charpentes.empty()) return false;
    const AirGPU a = vent_.air(tempsAir(tete_)); if (a.ux == 0 && a.uz == 0) { for (auto& k : in_->charpentes) k->jugee = false; return false; }
    auto fort = [](const std::array<float, 3>& u) { return std::hypot(u[0], u[1]) * (1 + 1.65f * u[2]); };
    const std::array<float, 3> ici{a.ux, a.uz, a.rafales}, la = vent_.demande(tempsAir(tete_)); const bool tombe = fort(ici) > fort(la) * 1.0001f; const auto& cle = tombe ? ici : la;
    bool menace = false;
    for (auto& k : in_->charpentes) {
        if (!k->jugee || (!tombe && !std::equal(cle.begin(), cle.end(), k->vent))) {
            std::copy(cle.begin(), cle.end(), k->vent); k->jugee = true; const int c = in_->rang(k->corps); if (c < 0) continue;
            k->souffle = smProfil(std::max(float(in_->bi().GetCenterOfMassPosition(k->corps).GetY()), 0.f), a.herbe) * fort(cle);
            Charpente q; std::vector<int> corps, cedent; uint64_t nom = 0; portee_->poids.clear();
            if (dresser(c, q, corps, nom, true)) while (!q.avancer(cedent)) {}
            k->tient = cedent.empty(); k->souffle = 0;
        }
        menace |= !k->tient;
    }
    return menace;
}
// À chaque pas : ce que l'ancrage retient ; trop tiré, il lâche.
void Simulation::planter(double dt) {
    for (size_t i = 0; i < in_->charpentes.size();) {
        auto& k = *in_->charpentes[i]; if (!in_->bi().IsActive(k.corps)) { k.effort = k.moment = Vec3::sZero(); ++i; continue; }
        auto* f = static_cast<FixedConstraint*>(k.prise.GetPtr()); const float p = std::min(1.f, float(dt) / LISSAGE_ANCRE);
        k.effort += (f->GetTotalLambdaPosition() / float(dt) - k.effort) * p; k.moment += (f->GetTotalLambdaRotation() / float(dt) - k.moment) * p;
        if (k.effort.Length() <= k.force + masseCorps(in_->rang(k.corps)) * std::fabs(g_) && k.moment.Length() <= k.couple) { ++i; continue; }
        deraciner(in_->rang(k.corps));
    }
}

// MARK: plier au vent
// Chaque morceau tourne un peu autour de la section qui le porte, et emporte ce qu'elle porte. La physique garde la forme au repos : seuls l'image et les rayons voient le pli.
const Pose* Simulation::pli(const std::vector<std::shared_ptr<const Plante>>& l, int g, double heure) const {
    for (auto& p : l) {
        auto& k = *p; const int r = g - k.premier; if (r < 0 || r >= int(k.rang.size()) || k.rang[r] < 0) continue;
        const AirGPU a = vent_.air(heure); if (a.ux == 0 && a.uz == 0) return nullptr;
        std::lock_guard cle(k.verrou);
        for (auto& x : k.plis) if (x.t == heure && x.air.ux == a.ux && x.air.uz == a.uz && x.air.rafales == a.rafales && x.poses.size() == k.sections.size()) return &x.poses[k.rang[r]];
        auto& x = k.plis[k.dernier ^= 1]; x.t = heure; x.air = a; x.poses.assign(k.sections.size(), {});
        const auto& X = exemplaires_[k.exemplaire]; const auto& t = *X.actif; const Quat q0(X.depart.q[0], X.depart.q[1], X.depart.q[2], X.depart.q[3]), inv = q0.Conjugated();
        std::vector<Vec3> F(k.rang.size(), Vec3::sZero()), C = F, W = F;
        for (auto& s : k.sections) for (int i : {s.grain}) {
            const Vec3 o = v(grains_[i].centre), w = v(X.depart.p) + q0 * o; float x1, z1; smVent(a, w.GetX(), w.GetY(), w.GetZ(), x1, z1);
            const Vec3 u = inv * Vec3(x1, 0, z1); W[i - k.premier] = u; F[i - k.premier] = pousseeDuVent(t.matieres[grains_[i].matiere], grains_[i].volume, u); C[i - k.premier] = o.Cross(F[i - k.premier]);
        }
        for (size_t i = 0; i < k.sections.size(); ++i) {
            auto& s = k.sections[i]; Vec3 axe; float angle;
            if (s.souple) {
                const Vec3 u = W[s.grain - k.premier]; const float n = u.Length(); axe = Vec3::sAxisY().Cross(u).NormalizedOr(Vec3::sAxisX());
                const float fixe = PLI_MAX * (1 - std::exp(-PLI_FEUILLAGE * n * n / PLI_MAX)), ph = float((s.grain * 2654435761u) >> 8) * 3.7e-7f;
                angle = fixe * (1 + .30f * float(std::sin(heure * (5.2 + .9 * std::sin(ph)) + ph)) + .12f * float(std::sin(heure * 13.1 + 2 * ph)));  // il se balance sur lui-même, d'autant plus que le vent est fort
                if (s.parent >= 0 && k.sections[s.parent].souple) angle *= .3f;  // un rameau porté par un rameau : c'est déjà le premier qui penche
            } else {
                Vec3 f = Vec3::sZero(), m = Vec3::sZero(); for (int g2 : s.porte) { f += F[g2 - k.premier]; m += C[g2 - k.premier]; }
                m -= s.centre.Cross(f); auto& b = t.matieres[grains_[s.grain].matiere]; const float I = s.aire * s.aire / (4 * JPH_PI), n = m.Length();
                axe = m.NormalizedOr(Vec3::sAxisX()); angle = std::min(JOINT_MAX, n * s.longueur / ((b.moduleSon > 0 ? b.moduleSon : b.rigidite) * I));
            }
            const Quat q = Quat::sRotation(axe, angle); const Pose moi{v(s.centre - q * s.centre), {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}};
            x.poses[i] = s.parent >= 0 ? composer(x.poses[s.parent], moi) : moi;
        }
        return &x.poses[k.rang[r]];
    }
    return nullptr;
}

// MARK: les feuilles
void Simulation::effeuiller(int g, float combien, V3 vitesse) {
    if (in_->corpsDe[g] < 0) return;
    const Matiere& m = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere]; if (m.feuille <= 0) return;
    const RMat44 M = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]); const Vec3 t = in_->bouts[g].coque->GetLocalBounds().GetExtent();
    debris_->effeuiller(v(Vec3(M * RVec3(in_->bouts[g].centre))), v(t * .8f), vitesse, int(combien + .5f), m, milieu_, tete_, uint32_t(g * 7919 + in_->images.size() * 31));
}
void Simulation::effeuiller(const Elans& e) {
    if (in_->charpentes.empty() && !in_->feuillu) return;
    std::vector<std::pair<int, float>> l; float total = 0;
    for (size_t i = 0; i < e.choc.size(); ++i) if (const float n = e.choc[i].Length(); n > .6f && in_->corpsDe[i] >= 0 && exemplaires_[grains_[i].exemplaire].actif->matieres[grains_[i].matiere].feuille > 0) { l.push_back({int(i), std::min(9.f, 1 + .8f * n)}); total += l.back().second; }
    const float k = std::min(1.f, FEUILLES_PAR_COUP / std::max(total, 1.f)); float reste = 0;
    for (auto& [g, n] : l) { reste += n * k; if (const int q = int(reste)) { reste -= q; const Vec3 d = e.choc[g]; effeuiller(g, float(q), v(d * std::min(1.f, 14 / d.Length()))); } }
}
