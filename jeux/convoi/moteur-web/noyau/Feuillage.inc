// Dans Simulation.cpp. Un feuillage touché ne porte pas comme une pierre : il se tasse, et ne rend presque rien.
// why: ses coques arrêtaient l'arbre abattu comme des caisses ; une tonne de bois restait posée sur ses feuilles, et pas une branche n'atteignait le sol.
namespace {
constexpr float TASSE_VAN_WYK = .01f;   // pression = K E (part pleine³ - part pleine au repos³) : van Wyk, « Note on the compressibility of wool », J. Textile Inst. 37 (1946), K de 0,005 à 0,02 pour des fibres en vrac
constexpr float RAMEAUX = .5f;          // part de son poids faite de rameaux : les feuilles, molles, ne portent rien (feuillu en feuilles, estimation)
constexpr float TASSE_MAX = .9f, TASSE_FIN = 1.2f;  // au-delà ses rameaux s'écartent et le bois passe entre eux ; enfoncé de plus que son épaisseur, il n'est plus sous rien (estimation)
constexpr float NOEUDS = .8f;           // `flexion` est celle d'une éprouvette sans défaut chargée en minutes : les noeuds et les fourches d'une vraie branche en laissent 0,65 (rapports de résistance des bois de structure), un choc en rend un quart (durée de charge)
constexpr float TASSE_LENT = .15f;      // m/s : en dessous il ne se tasse plus, il porte
constexpr float CRISSE = .05f, CRISSE_NEUF = .008f;  // s : ce qu'il prend en se tassant s'entend par bouffées ; la première, tout de suite
constexpr float RESSORT_RAMEAUX = .06f; // part de son épaisseur qu'il reprend quand on le lâche (estimation)
}

// Les contacts d'un feuillage ne passent pas par Jolt (`Ecoute::OnContactValidate`) : chacun devient ici une poussée qui grandit avec le tassement.
void Simulation::ecraser(double dt) {
    if (!in_->feuillu) return;
    auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); in_->tassees.resize(grains_.size(), 0);
    auto vieux = std::exchange(in_->matelas, {});
    // Écraser des rameaux fait un bruit tant que dure le travail, pas un coup au premier contact.
    // why: un houppier d'une tonne s'enfonçait d'un mètre en silence, on n'entendait que l'instant où chaque touffe avait effleuré l'herbe
    auto dire = [&](Interne::Matelas& t, SubShapeID sienne) {
        if (t.travail > 0) { const float m = grains_[t.grain].masse; in_->ecoute.heurts.push_back({t.moi, t.autre == in_->solId ? BodyID() : t.autre, sienne, t.s, t.ou, t.vite, 0, 0, m, t.travail, 1, 1, -1, true}); }
        t.travail = t.vite = t.depuis = 0; t.dit = true;
    };
    Body* sol = verrou.TryGetBody(in_->solId); float feuilles = FEUILLES_PAR_COUP;
    // why: chaque corps de la scène relisait les matières de sa fiche à chaque pas, pour deux arbres parmi mille corps
    std::vector<char> vert(exemplaires_.size(), 0); for (size_t e = 0; e < vert.size(); ++e) for (auto& m : exemplaires_[e].actif->matieres) if (m.feuille > 0) { vert[e] = 1; break; }
    for (size_t c = 0; c < in_->corps.size(); ++c) {
        const int e = grains_[in_->membres[c][0]].exemplaire; if (!vert[e]) continue;
        const auto& ex = exemplaires_[e]; const auto& ms = ex.actif->matieres;
        const BodyID id = in_->corps[c]; Body& moi = *verrou.TryGetBody(id); const bool debout = in_->ecoute.plante(moi);
        // Ce qui l'approche, le sol à part.
        struct Autour final : CollideShapeBodyCollector { std::vector<BodyID> ids; void AddHit(const BodyID& i) override { ids.push_back(i); } } k;
        in_->monde.GetBroadPhaseQuery().CollideAABox(moi.GetWorldSpaceBounds(), k, {}, in_->monde.GetDefaultLayerFilter(moi.GetObjectLayer()));
        std::erase_if(k.ids, [&](BodyID i) { const Body* b = verrou.TryGetBody(i); return i == id || !b || b->IsStatic() || b->IsSensor() || b->GetUserData() == moi.GetUserData() || !(b->IsActive() || moi.IsActive()) || !moi.GetCollisionGroup().CanCollide(b->GetCollisionGroup()); });
        std::sort(k.ids.begin(), k.ids.end());
        if (!moi.IsActive()) {  // ce qui dort l'un sur l'autre garde ses appuis tels quels
            for (auto& t : vieux) if (t.c && t.moi == id && !verrou.TryGetBody(t.autre)->IsActive()) in_->matelas.push_back(std::exchange(t, {}));
            if (k.ids.empty()) continue;
        }
        // Ses fibres sont celles du bois qui le porte.
        float E = 1e10f, plein = 900; for (auto& m : ms) if (m.flexion > 0 && m.feuille <= 0 && m.moduleSon > 0) { E = m.moduleSon; plein = m.densite; break; }
        const RMat44 M = moi.GetWorldTransform();
        auto forme = [&](int g) { auto& l = in_->membres[c]; return l.size() == 1 ? SubShapeID() : compose(moi.GetShape())->GetSubShapeIDFromIndex(int(std::find(l.begin(), l.end(), g) - l.begin()), SubShapeIDCreator()).GetID(); };
        for (int g : in_->membres[c]) {
            const Matiere& m = ms[grains_[g].matiere]; if (m.feuille <= 0) continue;
            AABox b; Vec3 bas = Vec3::sZero(); float w = 0;
            for (auto& p : in_->bouts[g].points) { const Vec3 q = Vec3(M * RVec3(p)); b.Encapsulate(q); if (q.GetY() < 0) { bas += q * -q.GetY(); w -= q.GetY(); } }
            const float phi = std::min(.5f, RAMEAUX * m.densite / plein), tient = size_t(g) < in_->solidite.size() ? in_->solidite[g] : 1;
            auto pousser = [&](BodyID autre, SubShapeID s, Vec3 ou, Vec3 n, float e, float epais, float aire, float mu) {
                const float x = std::min(e / epais, TASSE_FIN); if (x <= 0 || aire <= 0) return;
                float& fond = in_->tassees[g]; const bool neuf = x >= fond; fond = std::max(fond, x);
                // Il se tasse le long de la courbe, et se détend tout de suite : ce qu'il a pris est perdu.
                const float vide = 1 - std::min(fond, TASSE_MAX), r = phi / vide, S = tient * TASSE_VAN_WYK * E * aire * std::clamp((TASSE_FIN - fond) / (TASSE_FIN - 1), 0.f, 1.f);
                const float plus = S * (r * r * r - phi * phi * phi), F = plus * std::max(0.f, 1 - (fond - x) / RESSORT_RAMEAUX), charge = S * 3 * r * r * r / vide;
                if (F <= 0) return;
                Body& a = *verrou.TryGetBody(autre);
                const Vec3 dv = moi.GetPointVelocity(RVec3(ou)) - (a.IsStatic() ? Vec3::sZero() : a.GetPointVelocity(RVec3(ou))); const float vn = -dv.Dot(n);
                // why: amorti selon la masse de l'arbre entier, chaque feuillage le freinait de deux mille newtons avant d'être seulement plié : les branches se posaient au lieu de tomber. Tant qu'il se tasse, il ne prend que ce que sa courbe demande.
                const bool tasse = neuf && vn > TASSE_LENT; const float raide = (tasse ? charge : std::max(charge, plus / RESSORT_RAMEAUX)) / epais;
                auto t = std::find_if(vieux.begin(), vieux.end(), [&](auto& t) { return t.c && t.grain == g && t.autre == autre && t.s == s && t.moi == id; });
                if (t != vieux.end()) in_->matelas.push_back(std::exchange(*t, {}));
                else {
                    in_->matelas.push_back({g, id, autre, s, new Gomme(moi, a)}); in_->monde.AddConstraint(in_->matelas.back().c);
                    if (vn > .6f && feuilles > 0) { const float q = std::min(9.f, 1 + .8f * vn); feuilles -= q; effeuiller(g, q, v(dv * std::min(1.f, 14 / dv.Length()))); }
                }
                auto& T = in_->matelas.back();
                if (tasse) { T.travail += F * vn * float(dt); T.vite = std::max(T.vite, vn); }
                if (T.travail > 0 && ((T.depuis += float(dt)) >= (T.dit ? CRISSE : CRISSE_NEUF) || !tasse)) { T.ou = ou; dire(T, forme(g)); }
                T.ou = ou; T.raide = F / std::max(1e-3f, x * epais); 
                // why: posé sur un ressort sans perte, un bout de branche roulait dix secondes sur ses feuilles sans ralentir. Tassé devant, il ne pousse plus derrière : la charge passe en avant, aux trois huitièmes de la demi-corde écrasée. Une touffe pivotait de même sur place sans fin.
                const float corde = std::min(x, .5f); T.c->tasser(ou, n, /*force*/ F, /*raideur*/ raide, /*amorti*/ tasse ? 0 : 1, /*frotte*/ mu, /*bras*/ .375f * epais * std::sqrt(corde * (1 - corde)));
            };
            const float haut = std::max(.02f, b.GetSize().GetY());
            if (!debout && moi.IsActive() && w > 0) pousser(in_->solId, {}, bas / w * Vec3(1, 0, 1), Vec3::sAxisY(), -b.mMin.GetY(), haut, in_->bouts[g].volume / haut, std::sqrt(m.frottement * Ecoute::matiere(*sol, {}).frottement));
            for (auto i : k.ids) {
                const Body& a = *verrou.TryGetBody(i); if (!a.GetWorldSpaceBounds().Overlaps(b)) continue;
                AllHitCollisionCollector<CollideShapeCollector> l;
                CollisionDispatch::sCollideShapeVsShape(in_->bouts[g].coque, a.GetShape(), Vec3::sOne(), Vec3::sOne(), (M * RMat44::sTranslation(RVec3(in_->bouts[g].centre))).ToMat44(), a.GetCenterOfMassTransform().ToMat44(), {}, {}, {}, l);
                std::sort(l.mHits.begin(), l.mHits.end(), [](auto& x, auto& y) { return x.mSubShapeID2.GetValue() < y.mSubShapeID2.GetValue(); });
                for (auto& h : l.mHits) {
                    const Matiere& y = Ecoute::matiere(a, h.mSubShapeID2); if (y.feuille > 0 || h.mPenetrationDepth <= 0) continue;  // deux feuillages s'entremêlent
                    SubShapeID fin; const auto T = a.GetTransformedShape().GetSubShapeTransformedShape(h.mSubShapeID2, fin); const AABox o = T.GetWorldSpaceBounds();
                    const Vec3 n = -h.mPenetrationAxis.NormalizedOr(Vec3::sAxisY()), e = Vec3::sMax(Vec3::sZero(), Vec3::sMin(b.mMax, o.mMax) - Vec3::sMax(b.mMin, o.mMin)); const float long_ = e.Dot(n.Abs());
                    if (long_ > 1e-4f) pousser(i, h.mSubShapeID2, h.mContactPointOn2, n, h.mPenetrationDepth, std::max(.02f, b.GetSize().Dot(n.Abs())), e.GetX() * e.GetY() * e.GetZ() / long_, std::sqrt(m.frottement * y.frottement));
                }
            }
        }
    }
    for (auto& t : vieux) if (t.c) {
        if (const int c = in_->rang(t.moi); c >= 0 && t.travail > 0) { auto& l = in_->membres[c]; const Body& moi = *verrou.TryGetBody(t.moi); if (const auto i = std::find(l.begin(), l.end(), t.grain); i != l.end()) dire(t, l.size() == 1 ? SubShapeID() : compose(moi.GetShape())->GetSubShapeIDFromIndex(int(i - l.begin()), SubShapeIDCreator()).GetID()); }
        in_->monde.RemoveConstraint(t.c);
    }
}

// Le bois vert arrêté par un bout plie avant de rompre : ce que l'arbre perd d'élan charge ses branches comme des ressorts, et la section la plus chargée casse quand elle atteint ce que ses fibres tiennent.
// why: arrêté en tirant sur ses liens, un houppier d'une tonne se recevait sur une branche de quinze centimètres sans la casser ; il lui manquait le bras de levier.
// `energie` : son mouvement juste avant, J ; `rendu` : l'élan qu'il n'a pas donné, kg.m/s. Faux si ce corps n'est pas fait de fibres.
bool Simulation::plier(int c, const std::vector<int>& touches, V3 v0, V3 w0, float energie, float supporte, V3& rendu) {
    rendu = {}; const auto membres = in_->membres[c]; const BodyID id = in_->corps[c]; auto& bi = in_->bi();
    auto fibres = [&](int g) { auto& m = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere]; return m.flexion > 0 && m.feuille <= 0 && !grains_[g].segment(); };
    if (plante(membres[0]) || std::none_of(membres.begin(), membres.end(), fibres) || std::any_of(membres.begin(), membres.end(), [&](int g) { return !fibres(g) && !feuillage(g); })) return false;
    const RMat44 M = bi.GetWorldTransform(id); const Vec3 com = Vec3(bi.GetCenterOfMassPosition(id)), l1 = bi.GetLinearVelocity(id), w1 = bi.GetAngularVelocity(id);
    float apres, pire = 0; { BodyLockRead k(in_->monde.GetBodyLockInterfaceNoLock(), id); apres = mouvement(k.GetBody()); }
    std::vector<int> rang(grains_.size(), -1), bois; std::vector<LienVif*> liens; std::vector<Vec3> perdu; Charpente C; std::vector<double> masse;
    for (int g : membres) if (fibres(g)) {
        const Vec3 q = in_->position(g), r = q - com; perdu.push_back(v(v0) - l1 + (v(w0) - w1).Cross(r)); pire = std::max(pire, perdu.back().Length());
        rang[g] = int(C.noeuds.size()); bois.push_back(g); masse.push_back(grains_[g].masse); C.noeuds.push_back({{q.GetX(), q.GetY(), q.GetZ()}});
    }
    double reste = energie - apres; if (pire < supporte || reste <= 0) return true;
    for (auto& l : liens_) if (!l.rompu && in_->corpsDe[l.a] == c && in_->corpsDe[l.b] == c) {
        liens.push_back(&l); const int a = rang[l.a], b = rang[l.b];
        if (a < 0 || b < 0) { if (a >= 0 || b >= 0) masse[std::max(a, b)] += grains_[a < 0 ? l.a : l.b].masse; continue; }  // son feuillage pèse sur lui
        const Vec3 o = Vec3(M * RVec3(v(l.centre))), vers = in_->position(l.b) - in_->position(l.a); Vec3 n = M.Multiply3x3(v(l.normale)).NormalizedOr(vers.NormalizedOr(Vec3::sAxisY())); if (n.Dot(vers) < 0) n = -n;
        double k; const double tient = NOEUDS * porteDuLien(l, &k, nullptr); C.liens.push_back({a, b, int(&l - liens_.data()), {o.GetX(), o.GetY(), o.GetZ()}, {n.GetX(), n.GetY(), n.GetZ()}, k, tient, std::sqrt(l.aire), 0});
    }
    std::vector<char> bute(bois.size(), 0);
    for (int g : touches) if (rang[g] >= 0 && !std::exchange(bute[rang[g]], 1)) C.appuis.push_back({rang[g], C.noeuds[rang[g]].p, double(exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].rigidite) * std::cbrt(grains_[g].volume), true, 1});
    for (auto& [g, q] : auSol({c})) if (rang[g] >= 0 && !std::exchange(bute[rang[g]], 1)) C.appuis.push_back({rang[g], C.noeuds[rang[g]].p, C.appuis.empty() ? 1e8 : C.appuis[0].k, true, 1});  // et là où il repose déjà
    if (C.appuis.empty() || C.liens.empty()) return true;
    for (size_t i = 0; i < bois.size(); ++i) for (int q = 0; q < 3; ++q) C.noeuds[i].f[q] = masse[i] * perdu[i][q];
    // Une section après l'autre, jusqu'à ce que le reste tienne. Ce qui se détache repart avec sa part ; ce qui est encore arrêté continue de casser.
    // why: arrêté à la première séparation, un arbre lancé en toupie perdait six cents kilojoules d'un coup pour une seule branche cassée.
    std::vector<int> part(bois.size()), cedent, vrai(bois.size()); std::iota(vrai.begin(), vrai.end(), 0); std::vector<char> parti(bois.size(), 0); std::vector<float> garde(bois.size(), 0); std::vector<Charpente::Lien> tous = C.liens; int rompus = 0;
    double dispo = reste;  // ce que le choc a pris à ce qui est encore arrêté ; `reste` : moins ce que ses sections ont coûté
    for (int tour = 0; tour < 12 && reste > 0 && !C.liens.empty(); ++tour) {  // douze au plus par choc : chacune refait le calcul entier
        while (!C.avancer(cedent)) {}
        const auto l = std::max_element(C.liens.begin(), C.liens.end(), [](auto& a, auto& b) { return a.part < b.part; }); const double u = C.energie();
        if (l == C.liens.end() || l->part <= 0 || u / (l->part * l->part) > reste) break;
        const int casse = l->lien; reste -= u / (l->part * l->part) + tenue(liens_[casse]); liens_[casse].rompu = true; cedes_.push_back(casse); ++rompus; C.liens.erase(l); std::erase_if(tous, [&](auto& x) { return x.lien == casse; });
        std::iota(part.begin(), part.end(), 0); auto racine = [&](int i) { while (part[i] != i) i = part[i] = part[part[i]]; return i; };
        for (auto& x : tous) part[racine(x.a)] = racine(x.b);
        for (size_t i = 0; i < part.size(); ++i) part[i] = racine(int(i));
        std::vector<char> arrete(bois.size(), 0); for (size_t i = 0; i < bois.size(); ++i) if (bute[i]) arrete[part[i]] = 1;
        double tenus = 0, avant = 0; bool neuf = false; const float g = float(std::sqrt(std::max(0., reste) / dispo));
        for (size_t i = 0; i < bois.size(); ++i) if (!parti[i]) { const double e = masse[i] * perdu[i].LengthSq(); avant += e; if (arrete[part[i]]) tenus += e; else { parti[i] = 1; garde[i] = g; neuf = true; } }
        if (!neuf) continue;
        const double sien = avant > 0 ? tenus / avant : 0; reste *= sien; dispo *= sien; if (dispo <= 0) break;
        // La charpente de ce qui est encore arrêté.
        Charpente D; std::vector<int> ici(bois.size(), -1), la; for (size_t k = 0; k < vrai.size(); ++k) if (const int i = vrai[k]; !parti[i]) { ici[i] = int(D.noeuds.size()); D.noeuds.push_back(C.noeuds[k]); la.push_back(i); }
        for (auto x : C.liens) { x.a = vrai[x.a]; x.b = vrai[x.b]; if (ici[x.a] < 0 || ici[x.b] < 0) continue; x.a = ici[x.a]; x.b = ici[x.b]; D.liens.push_back(x); }
        for (auto x : C.appuis) { const int i = vrai[x.n]; if (ici[i] >= 0) { x.n = ici[i]; D.appuis.push_back(x); } }
        C = std::move(D); vrai = std::move(la); if (C.appuis.empty()) break;
    }
    if (!rompus) return true;
    // Chaque feuillage suit le bois qui le porte.
    std::vector<int> bout(grains_.size(), -1); for (size_t i = 0; i < bois.size(); ++i) bout[bois[i]] = part[i];
    for (bool un = true; un;) { un = false; for (auto* l : liens) if (!l->rompu && (bout[l->a] < 0) != (bout[l->b] < 0)) { (bout[l->a] < 0 ? bout[l->a] : bout[l->b]) = std::max(bout[l->a], bout[l->b]); un = true; } }
    for (auto* l : liens) if (bout[l->a] != bout[l->b]) l->rompu = true;
    std::vector<char> refaire(in_->corps.size(), 0), vu; refaire[c] = 1; regrouper(refaire); bruitDeCasse(std::exchange(cedes_, {}));
    if (in_->rang(id) >= 0) return true;
    // Ce qui s'est détaché de ce qui touche repart avec l'élan que les fibres n'ont pas pris.
    vu.assign(in_->corps.size(), 0); Vec3 q = Vec3::sZero();
    for (int g : membres) if (const int k = in_->corpsDe[g]; k >= 0 && !vu[k]) {
        vu[k] = 1; if (std::any_of(in_->membres[k].begin(), in_->membres[k].end(), [&](int i) { return rang[i] >= 0 && bute[rang[i]]; })) continue;
        float sien = 0; for (int i : in_->membres[k]) if (rang[i] >= 0) { sien = garde[rang[i]]; break; }
        const Vec3 r = Vec3(bi.GetCenterOfMassPosition(in_->corps[k])) - com, a = l1 + w1.Cross(r), b = v(v0) + v(w0).Cross(r);
        bi.SetLinearAndAngularVelocity(in_->corps[k], a + (b - a) * sien, w1 + (v(w0) - w1) * sien); q -= (b - a) * sien * masseCorps(k);
    }
    rendu = v(q); return true;
}
