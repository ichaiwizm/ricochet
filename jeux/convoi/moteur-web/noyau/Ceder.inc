// Ce que la matière absorbe en se déformant, avant de casser. Inclus dans Simulation.cpp : il a besoin des corps de Jolt.
constexpr float PART_PLASTIQUE = .75f;   // part d'un choc sur une tôle qui la déforme ; le reste vibre et chauffe (estimation)
constexpr float REPLI = 6;               // un bord de tôle est replié sur lui-même : bien plus dur à plier qu'une feuille (estimation)
constexpr float CAISSE = .3f;             // une pièce plus profonde que cette part de sa largeur est une caisse, pas une feuille (estimation)
constexpr float FISSURE_LENTE = .10f, FISSURE_BALLE = .012f;  // part de l'énergie qui ouvre des fissures ; une balle réduit surtout le verre en poudre (estimation)
constexpr float PART_TREMPE = .03f;      // part de l'énergie de trempe qui écarte les grains (estimation)
constexpr float COURSE_PNEU = .0005f;     // m : un moyeu qui monte ou descend de moins ne bouge plus à l'œil
constexpr float VISCOSITE_PNEU = .15f;   // amortissement d'un pneu, part du critique
constexpr float TORSION_PNEU = .1f;     // rad, ce qu'une bande se tord avant de glisser quand la roue pivote (six degrés, estimation)

// La direction mince d'une plaque : celle où elle a le plus d'inertie.
static Vec3 mince(const Type::Bout& b) {
    Mat44 axes; Vec3 d; MassProperties m = b.coque->GetMassProperties();
    float k = 1 / std::max(m.mInertia.GetDiagonal3().ReduceMax(), 1e-20f);
    for (uint i = 0; i < 3; ++i) m.mInertia.SetColumn3(i, m.mInertia.GetColumn3(i) * k);
    if (!m.DecomposePrincipalMomentsOfInertia(axes, d)) return Vec3::sAxisY();
    return axes.GetColumn3(d.GetHighestComponentIndex()).Normalized();
}
static const std::vector<Vec3>& reposDe(const Type::Bout& b) { return b.repos.empty() ? b.points : b.repos; }

void Simulation::marquer(Marque m) {
    m.t = tete_;
    // why: la même place marquée deux fois donne la même forme à chaque essai ; aucun hasard caché
    m.graine = float((marques_.size() * 61 + 17) % 97) / 97;
    marques_.push_back(m);
}
// Un fruit porté par un personnage ne meurtrit que lui : ni la main qui le frôle, ni l'habit, ni le sac.
static bool epargne(const Marque& m, const Actif& a, int piece) {
    return m.piece < 0 && m.genre == Cede::Meurtri && a.morceaux.front().inertie[0] > 0 && a.matieres[a.morceaux[a.pieces[piece].morceaux.front()].matiere].meurtrissure <= 0;
}
std::vector<const Marque*> Simulation::marques(int ex, int piece) const {
    std::vector<const Marque*> l; std::vector<char> morte(marques_.size(), 0);
    for (auto& m : marques_) if (m.t <= vue_ && m.remplace >= 0) morte[m.remplace] = 1;
    for (size_t i = 0; i < marques_.size(); ++i) { auto& m = marques_[i]; if (m.t <= vue_ && !morte[i] && m.exemplaire == ex && (m.piece < 0 || m.piece == piece) && !epargne(m, *exemplaires_[ex].actif, piece)) l.push_back(&m); }
    return l;
}

std::vector<std::vector<std::vector<const Marque*>>> Simulation::marquesParPiece() const {
    std::vector<std::vector<std::vector<const Marque*>>> l(exemplaires_.size()); std::vector<char> morte(marques_.size(), 0);
    for (size_t e = 0; e < l.size(); ++e) l[e].resize(exemplaires_[e].actif->pieces.size());
    for (auto& m : marques_) if (m.t <= vue_ && m.remplace >= 0) morte[m.remplace] = 1;
    for (size_t i = 0; i < marques_.size(); ++i) {
        auto& m = marques_[i]; if (m.t > vue_ || morte[i] || size_t(m.exemplaire) >= l.size()) continue;
        auto& P = l[m.exemplaire];
        if (m.piece < 0) { for (size_t p = 0; p < P.size(); ++p) if (!epargne(m, *exemplaires_[m.exemplaire].actif, int(p))) P[p].push_back(&m); } else if (size_t(m.piece) < P.size()) P[m.piece].push_back(&m);
    }
    return l;
}

// Les coques suivent la forme cédée : ce qui est enfoncé ne touche plus là où il touchait.
void Simulation::reformer(int ex, int piece, V3 pp, float rayon) {
    vue_ = tete_;
    std::vector<char> touche(refaits_ ? 0 : in_->corps.size(), 0);
    std::vector<std::vector<const Marque*>> par(exemplaires_[ex].actif->pieces.size());
    for (size_t p = 0; p < par.size(); ++p) if (piece < 0 || int(p) == piece) par[p] = marques(ex, int(p));
    struct Refaite { size_t i; Type::Bout f; bool ok = false; }; std::vector<Refaite> l;
    auto voir = [&](size_t i) {
        auto& g = grains_[i];
        if (in_->corpsDe[i] < 0 || g.exemplaire != ex || (piece >= 0 && g.piece != piece)) return;
        auto& b = in_->bouts[i];
        if (b.rond.rayon > 0) return;  // une roue ou un arbre roule sur sa vraie forme ronde
        auto& r = reposDe(b);
        if (std::none_of(r.begin(), r.end(), [&](Vec3 q) { return (q - v(pp)).Length() < rayon; }) && (v(g.centre) - v(pp)).Length() > rayon) return;
        l.push_back({i, {}});
    };
    if (refaits_ && piece >= 0) { for (int i : in_->dePiece.at({ex, piece})) voir(i); } else for (size_t i = 0; i < grains_.size(); ++i) voir(i);
    // why: un souffle plie cent tôles, et chacune ne refait que deux ou trois coques, trop peu pour réveiller les autres cœurs ; il les laisse en attente et les refait toutes d'un coup, ou dès que l'une d'elles sert
    if (refaits_) {
        if (std::any_of(l.begin(), l.end(), [&](auto& x) { return in_->enAttente(x.i); })) durcir();
        for (auto& x : l) in_->attendre(x.i, reposDe(in_->bouts[x.i]), [&](Vec3 q) { return v(::sm::deplacer(par[grains_[x.i].piece], v(q)).p); });
        return;
    }
    // Chaque coque ne dépend que de ses points : plusieurs cœurs les refont, puis elles prennent leur place dans l'ordre.
    chacune<1, 2>(l.size(), [&](size_t k) {
        auto& [i, f, ok] = l[k]; auto& b = in_->bouts[i]; auto& r = reposDe(b); std::vector<Vec3> n; float ecart = 0;
        for (auto& q : r) { n.push_back(v(::sm::deplacer(par[grains_[i].piece], v(q)).p)); }
        for (size_t k = 0; k < n.size() && k < b.points.size(); ++k) ecart = std::max(ecart, (n[k] - b.points[k]).Length());
        if ((ecart < 2e-4f && !b.repos.empty()) || !former(n, 0, b.masse, f)) return;
        f.coque->SetUserData(b.coque->GetUserData());
        f.volume = b.volume; f.repos = r; ok = true;
    });
    for (auto& x : l) if (x.ok) { in_->bouts[x.i] = std::move(x.f); touche[in_->corpsDe[x.i]] = 2; }
    if (std::any_of(touche.begin(), touche.end(), [](char c) { return c; })) regrouper(touche);
}

// Les coques en attente prennent leur forme, sur tous les cœurs : chacune ne dépend que de ses points.
void Simulation::durcir() {
    auto l = std::exchange(in_->attente, {});
    chacune<1, 2>(l.size(), [&](size_t k) {
        auto& x = l[k]; auto& b = in_->bouts[x.i]; Type::Bout f;
        if (!former(x.points, 0, b.masse, f)) return;
        f.coque->SetUserData(b.coque->GetUserData()); f.volume = b.volume; f.repos = std::move(x.repos); b = std::move(f); x.ok = true;
    });
    for (auto& x : l) { in_->attend[x.i] = 0; auto& b = in_->bouts[x.i]; auto& w = in_->boites[x.i]; w = b.coque->GetLocalBounds(); w.Translate(b.centre); in_->vues[x.i] = {b.coque, b.centre}; if (x.ok) (*refaits_)[in_->corpsDe[x.i]] = 2; }
}

float Simulation::ceder(int c, V3 pm, V3 dm, float E, float contact) {
    if (E <= 0 || c < 0) return E;
    RMat44 inv = in_->bi().GetWorldTransform(in_->corps[c]).InversedRotationTranslation();
    Vec3 p = Vec3(inv * RVec3(v(pm))), d = inv.Multiply3x3(v(dm)).NormalizedOr(-Vec3::sAxisY());
    // Le grain touché : le premier sur le chemin du coup, sinon le plus proche.
    int g = -1; float mieux = 1e9f;
    // why: un souffle cherche ainsi sur cent tôles parmi deux mille morceaux ; leur boîte écarte d'abord ceux que ce trait de six centimètres ne peut pas toucher
    AABox trait(Vec3::sMin(p - d * .03f, p + d * .03f), Vec3::sMax(p - d * .03f, p + d * .03f)); trait.ExpandBy(Vec3::sReplicate(1e-4f));
    for (int i : in_->membres[c]) {
        if (!in_->boite(i).Overlaps(trait)) continue;
        if (in_->enAttente(i)) { durcir(); if (!in_->boite(i).Overlaps(trait)) continue; }
        RayCastResult r; auto& b = in_->bouts[i];
        if (b.coque->CastRay(RayCast{p - d * .03f - b.centre, d * .06f}, SubShapeIDCreator(), r) && r.mFraction < mieux) { mieux = r.mFraction; g = i; }
    }
    if (g < 0 && refaits_) durcir();
    if (g < 0) for (int i : in_->membres[c]) for (auto& q : in_->bouts[i].points) if (float l = (q - p).Length(); l < mieux) { mieux = l; g = i; }
    if (g < 0) return E;
    const Grain G = grains_[g];
    const Actif& a = *exemplaires_[G.exemplaire].actif;
    const Matiere& m = a.matieres[G.matiere];
    if (m.trempe > 0) { if (E < m.seuil) return 0; eclatent_.push_back(G.exemplaire); eclatent_.push_back(G.piece); return E; }
    if (m.meurtrissure > 0) {
        // Une calotte de chair abîmée, de volume proportionnel à l'énergie reçue.
        float r = std::cbrt(m.meurtrissure * E / 1.7f);
        r = std::min(r, exemplaires_[G.exemplaire].rayon * .6f);
        if (r < .0025f) return E;
        Marque x{0, G.exemplaire, -1, Cede::Meurtri, v(p), v(d)}; x.rayon = r; x.creux = .13f * r; marquer(x);
        if (x.creux > .0012f) reformer(G.exemplaire, -1, v(p), r * 1.2f);
        return E;
    }
    if (m.epaisseur <= 0 || (m.limite <= 0 && m.etoile <= 0)) return E;
    Vec3 n = mince(in_->bouts[g]);
    float face = n.Dot(d); if (face < 0) { n = -n; face = -face; }
    E *= std::max(face * face, .1f);
    // Place de la plaque autour du point touché.
    Vec3 u = n.GetNormalizedPerpendicular(), w = n.Cross(u), versBord = u;
    float bord = 1e9f, largeur = 1e9f, etendue[16];
    std::vector<const std::vector<Vec3>*> plaque;  // why: seize directions relisaient chacune les deux mille morceaux d'un camion pour y retrouver les trois de cette tôle
    std::vector<int> ici; const std::vector<int>* siens = &ici;  // tous ses grains, même détachés
    if (refaits_) siens = &in_->dePiece.at({G.exemplaire, G.piece}); else for (size_t i = 0; i < grains_.size(); ++i) if (grains_[i].piece == G.piece && grains_[i].exemplaire == G.exemplaire) ici.push_back(int(i));
    for (int i : *siens) if (in_->corpsDe[i] == c) plaque.push_back(&reposDe(in_->bouts[i]));
    for (int k = 0; k < 16; ++k) {
        float t = k * float(JPH_PI) / 8; Vec3 s = u * std::cos(t) + w * std::sin(t); etendue[k] = 0;
        for (auto* l : plaque) for (auto& q : *l) etendue[k] = std::max(etendue[k], (q - p).Dot(s));
        if (etendue[k] < bord) { bord = etendue[k]; versBord = s; }
    }
    for (int k = 0; k < 8; ++k) largeur = std::min(largeur, etendue[k] + etendue[k + 8]);
    // Une caisse fermée (bidon, réservoir) : ses parois se tiennent entre elles, elle ne pivote pas d'un bloc comme une feuille.
    // why: se mesure sur la pièce entière, car ses marques valent pour tous ses morceaux, même détachés
    float devant = 1e9f, fond = -1e9f;
    for (int i : *siens) for (auto& q : reposDe(in_->bouts[i])) { float h = (q - p).Dot(n); devant = std::min(devant, h); fond = std::max(fond, h); }
    const float profond = fond - devant; const bool creuse = profond > CAISSE * largeur;
    if (m.etoile > 0) {
        if (E < m.seuil) return 0;
        Marque x{0, G.exemplaire, G.piece, Cede::Etoile, v(p), v(n)};
        x.branches = std::clamp(int(5 * std::pow(E, .25f)), 5, 22);
        x.longueur = std::clamp(FISSURE_LENTE * E / (x.branches * m.epaisseur * m.etoile), .03f, .9f);
        x.creux = std::min(.02f, .0009f * std::sqrt(E)); x.epaisseur = m.epaisseur; marquer(x);
        return E;
    }
    float deja = 0; vue_ = tete_;
    for (auto* x : marques(G.exemplaire, G.piece)) if (x->genre == Cede::Bosse) { float r = (v(x->p) - p).Length() / x->rayon; if (r < 1) deja = std::max(deja, x->creux * (1 - r)); }
    if (!creuse && bord < std::min(.10f, .22f * largeur)) {
        // Près du bord rien ne retient la tôle : elle se plie autour d'une ligne au lieu de se creuser.
        Vec3 h = p - versBord * std::min(.22f * largeur, .02f + .12f * std::sqrt(E / 100)), axe = n.Cross(versBord);
        float lg = 0, sens[2] = {0, 0};
        for (auto* l : plaque) for (auto& q : *l) { Vec3 r = q - h; if (r.Dot(versBord) > 0) { sens[0] = std::max(sens[0], r.Dot(axe)); sens[1] = std::max(sens[1], -r.Dot(axe)); } }
        lg = std::max(.03f, sens[0] + sens[1]);
        float parRadian = REPLI * .25f * m.limite * m.epaisseur * m.epaisseur * lg, plie = 0;
        for (auto& x : marques_) if (x.genre == Cede::Pli && x.exemplaire == G.exemplaire && x.piece == G.piece && (v(x.p) - h).Length() < .12f) plie += x.longueur;
        float t = std::min(PART_PLASTIQUE * E / parRadian, std::max(0.f, 2.0f - plie));
        if (t < .02f) return plie > 1.5f ? E * .5f : 0;
        Marque x{0, G.exemplaire, G.piece, Cede::Pli, v(h), v(n), v(axe)}; x.longueur = t; x.rayon = std::max(8 * m.epaisseur, .012f); x.epaisseur = m.epaisseur; marquer(x);
        reformer(G.exemplaire, G.piece, v(h), lg + .3f);
        return std::max(0.f, PART_PLASTIQUE * E - t * parRadian);
    }
    Bosse b = bosseler(m, PART_PLASTIQUE * E, contact, largeur, creuse ? std::max(bord, .25f * std::min(largeur, profond)) : bord, deja);
    if (creuse) b.creux = std::min(b.creux, .25f * profond);
    if (b.creux < 3e-4f) return 0;  // elle a plié sans dépasser l'élastique : elle revient
    Marque x{0, G.exemplaire, G.piece, Cede::Bosse, v(p), v(n)}; x.creux = b.creux; x.rayon = b.rayon; x.epaisseur = m.epaisseur;
    if (creuse) x.longueur = std::min(.9f * profond, std::max(b.rayon, 3 * b.creux));
    marquer(x);
    // Ce qui est derrière à moins que la profondeur du creux est poussé aussi.
    std::vector<int> derriere; const Vec3 d0 = p + n * .001f, d1 = d0 + n * b.creux; AABox trou(Vec3::sMin(d0, d1), Vec3::sMax(d0, d1)); trou.ExpandBy(Vec3::sReplicate(1e-4f));
    for (int i : in_->membres[c]) {
        if (!in_->boite(i).Overlaps(trou)) continue;
        auto& o = grains_[i]; auto& mo = exemplaires_[o.exemplaire].actif->matieres[o.matiere];
        if (o.exemplaire != G.exemplaire || o.piece == G.piece || mo.epaisseur <= 0 || mo.limite <= 0 || std::find(derriere.begin(), derriere.end(), o.piece) != derriere.end()) continue;
        if (in_->enAttente(i)) { durcir(); if (!in_->boite(i).Overlaps(trou)) continue; }
        RayCastResult r; auto& bo = in_->bouts[i];
        if (!bo.coque->CastRay(RayCast{p + n * .001f - bo.centre, n * b.creux}, SubShapeIDCreator(), r)) continue;
        derriere.push_back(o.piece);
        Marque y = x; y.piece = o.piece; y.creux = b.creux * (1 - r.mFraction); if (y.creux > 5e-4f) marquer(y);
    }
    derriere.push_back(G.piece);
    if (b.creux > .003f) for (int q : derriere) reformer(G.exemplaire, q, v(p), b.rayon * 1.3f);
    return b.reste;
}

// La balle dans une plaque, un verre ou un pneu. Ce qui part en déformation ne casse plus rien.
void Simulation::abimer(Traversee& x) {
    const Grain G = grains_[x.grain];
    const Matiere& m = exemplaires_[G.exemplaire].actif->matieres[G.matiere];
    const Vec3 o = v(x.p0), d = (v(x.p1) - o).NormalizedOr(v(x.elan).NormalizedOr(Vec3::sAxisZ()));
    int c = in_->corpsDe[x.grain];
    RMat44 inv = in_->bi().GetWorldTransform(in_->corps[c]).InversedRotationTranslation();
    Vec3 dl = inv.Multiply3x3(d), p = Vec3(inv * RVec3((o + v(x.p1)) * .5f));
    // Sa bande, sa jante ou sa valve : l'air sort par le trou.
    const bool roue = meca_->tientLAir(x.grain);
    if (m.gaz > 0 || roue) for (auto& q : pneus_) {
        const int g = exemplaires_[q.exemplaire].premierGrain + exemplaires_[q.exemplaire].actif->pieces[q.piece].morceaux[0];
        if ((q.exemplaire == G.exemplaire && q.piece == G.piece) || (roue && m.gaz <= 0 && in_->corpsDe[g] == c)) {
            const float r = x.rayon * (1 - m.referme), A = float(JPH_PI) * r * r, ech = exemplaires_[G.exemplaire].echelle; if (creve <= 1) { q.fuite += A; continue; }
            // why: dans la lunette, un trou refermé de deux millimètres ne se voyait pas ; la gomme s'écorche autour
            if (m.gaz > 0) for (size_t k = trous_.size(), n = 0; k-- > 0 && n < 8; ++n) if (auto& h = trous_[k]; h.exemplaire == G.exemplaire && h.cratereEntree > 0 && (v(h.a) * ech - v(q.centre)).Length() < 1.2f * std::hypot(q.rayon, .5f * q.largeur)) h.cratereEntree = std::max(h.cratereEntree, .014f / ech);
            percerPneu(q, v(Vec3(inv * RVec3(o))), A * std::clamp(x.vAvant / 500, .5f, 1.5f), false);
        }
    }
    if (m.epaisseur <= 0) return;
    Vec3 n = mince(in_->bouts[x.grain]); if (n.Dot(dl) < 0) n = -n;
    if (m.trempe > 0) { eclatent_.push_back(G.exemplaire); eclatent_.push_back(G.piece); x.energie *= .1f; return; }  // le reste a réduit du verre en poudre
    if (m.etoile > 0) {
        Marque y{0, G.exemplaire, G.piece, Cede::Etoile, v(p), v(n)};
        y.rayon = x.vApres > 0 ? x.rayon : 0; y.branches = std::clamp(int(5 * std::pow(x.energie, .25f)), 6, 22);
        y.longueur = std::clamp(FISSURE_BALLE * x.energie / (y.branches * m.epaisseur * m.etoile), .03f, .5f);
        y.epaisseur = m.epaisseur; marquer(y); x.energie *= .1f; return;
    }
    if (m.limite <= 0) return;
    if (x.vApres <= 0) { x.energie = ceder(c, x.p0, v(d), x.energie, x.rayon); return; }
    // Une balle rapide poinçonne : un trou à son calibre, des bords retournés, et une cuvette peu profonde autour.
    Marque y{0, G.exemplaire, G.piece, Cede::Perce, v(p), v(n)};
    y.rayon = x.rayon; y.branches = 4 + int(x.vAvant / 260) ; y.epaisseur = m.epaisseur;
    y.creux = std::min(1.2f * x.rayon, bosseler(m, .06f * x.energie, x.rayon, .1f, 6 * x.rayon, 0).creux);
    marquer(y); x.energie *= .1f;
}

// Le souffle pousse une plaque entière : chacune reçoit la somme de ce que ses grains interceptent.
void Simulation::souffler(Elans& e, V3 pt) { Pliage q; while (!plier(e, pt, q)); redresser(q); }
bool Simulation::plier(Elans& e, V3 pt, Pliage& q) {
    auto& l = q.l;
    if (q.etape == Pliage::Fini) return true;
    if (q.etape == Pliage::Neuf) {
    for (size_t i = 0; i < grains_.size(); ++i) {
        auto& g = grains_[i]; auto& m = exemplaires_[g.exemplaire].actif->matieres[g.matiere];
        if (in_->corpsDe[i] < 0 || m.epaisseur <= 0 || e.choc[i].LengthSq() <= 0) continue;
        auto it = std::find_if(l.begin(), l.end(), [&](auto& x) { return x.ex == g.exemplaire && x.piece == g.piece && x.corps == in_->corpsDe[i]; });
        if (it == l.end()) { l.push_back({g.exemplaire, g.piece, in_->corpsDe[i], 0, int(i), 1e9f}); it = l.end() - 1; }
        it->E += .5f * g.masse * e.choc[i].LengthSq();
        float d = (e.pos[i] - v(pt)).Length(); if (d < it->d) { it->d = d; it->proche = int(i); }
    }
    if (std::none_of(l.begin(), l.end(), [](auto& x) { return x.E >= .5f; })) { q.etape = Pliage::Fini; return true; }  // l'onde qui traverse des débris n'en plie aucun, le plus souvent
    // why: chaque tôle pliée refaisait toute la carrosserie ; aucune ne casse ici, un seul corps neuf à la fin vaut pour toutes
    q.refaits.assign(in_->corps.size(), 0); refaits_ = &q.refaits; in_->indexer(); q.etape = Pliage::EnCours;
    }
    while (q.k < l.size()) {
        auto& x = l[q.k++];
        if (x.E < .5f) continue;
        int c = in_->corpsDe[x.proche]; if (c < 0) continue;
        Vec3 p = e.pos[x.proche];
        float reste = ceder(c, v(p), v((p - v(pt)).NormalizedOr(Vec3::sAxisY())), x.E, std::clamp(.7f * x.d, .03f, .35f)), k = std::sqrt(std::clamp(reste / x.E, 0.f, 1.f));
        for (int i : in_->dePiece[{x.ex, x.piece}]) if (in_->corpsDe[i] >= 0) e.choc[i] *= k;
        if (tard()) return false;
    }
    durcir(); refaits_ = nullptr; in_->desindexer(); q.etape = Pliage::Fini;
    return !tard();
}
void Simulation::redresser(Pliage& q) { if (std::any_of(q.refaits.begin(), q.refaits.end(), [](char c) { return c; })) regrouper(q.refaits); }

// Un poids posé sur une matière molle l'écrase jusqu'à ce que la surface de contact le porte.
void Simulation::tasser(int poids, const std::vector<int>& sous, float force) {
    int g = -1;
    for (int i : sous) { auto& G = grains_[i]; auto& m = exemplaires_[G.exemplaire].actif->matieres[G.matiere]; if (in_->corpsDe[i] >= 0 && m.limite > 0 && m.epaisseur <= 0) { g = i; break; } }
    if (g < 0) return;
    int ex = grains_[g].exemplaire, c = in_->corpsDe[g];
    const Matiere& m = exemplaires_[ex].actif->matieres[grains_[g].matiere];
    RMat44 M = in_->bi().GetWorldTransform(in_->corps[c]), inv = M.InversedRotationTranslation();
    Vec3 haut = inv.Multiply3x3(Vec3::sAxisY());
    float hi = -1e9f, lo = 1e9f, R = 0; Vec3 milieu = Vec3::sZero(); int n = 0;
    for (int i : in_->membres[c]) if (grains_[i].exemplaire == ex) { milieu += v(grains_[i].centre); ++n; for (auto& q : reposDe(in_->bouts[i])) { hi = std::max(hi, q.Dot(haut)); lo = std::min(lo, q.Dot(haut)); } }
    milieu /= float(std::max(n, 1));
    for (int i : in_->membres[c]) for (auto& q : reposDe(in_->bouts[i])) { Vec3 r = q - milieu; R = std::max(R, (r - haut * r.Dot(haut)).Length()); }
    if (R < .004f || hi - lo < .004f) return;
    int avant[2] = {-1, -1}; float creux = 0;
    for (size_t i = 0; i < marques_.size(); ++i) if (marques_[i].genre == Cede::Ecrase && marques_[i].exemplaire == ex && marques_[i].branches / 2 == poids) { avant[marques_[i].branches % 2] = int(i); creux = marques_[i].creux; }
    // Calotte d'une boule de ce rayon : l'aire de contact vaut 2 pi R e. Le nombre de grains touchés n'y change rien.
    float voulu = std::min(force / (m.limite * 2 * float(JPH_PI) * R), .38f * (hi - lo));
    if (voulu < creux + 3e-4f) return;
    creux = std::min(voulu, creux + .0015f);  // la chair flue, elle ne s'écrase pas d'un coup
    float bas = (M * RVec3(milieu)).GetY() - (milieu.Dot(haut) - lo);
    for (int k = 0; k < (bas < .004f ? 2 : 1); ++k) {
        Vec3 s = k ? haut : -haut;
        Marque x{0, ex, -1, Cede::Ecrase, v(milieu + s * (milieu.Dot(s) * -1) + s * ((k ? lo : -hi) + creux)), v(s), v(milieu)};
        x.creux = creux; x.rayon = R; x.branches = poids * 2 + k; x.remplace = avant[k]; marquer(x);
    }
    reformer(ex, -1, v(milieu), 1e3f);
}

// Le verre trempé : la première fissure libère la tension partout, la pièce entière part en grains. Le front court à 1500 m/s : moins d'un pas.
int Simulation::eclater(std::vector<char>& touche) {
    auto trempe = [&](int g) { auto& G = grains_[g]; return exemplaires_[G.exemplaire].actif->matieres[G.matiere].trempe > 0; };
    for (auto& l : liens_) if (l.rompu && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.a] == in_->corpsDe[l.b] && touche[in_->corpsDe[l.a]] && trempe(l.a) && trempe(l.b)) { eclatent_.push_back(grains_[l.a].exemplaire); eclatent_.push_back(grains_[l.a].piece); }
    if (eclatent_.empty()) return 0;
    auto vise = [&](int g) { for (size_t k = 0; k < eclatent_.size(); k += 2) if (grains_[g].exemplaire == eclatent_[k] && grains_[g].piece == eclatent_[k + 1]) return true; return false; };
    std::vector<char> v0(grains_.size()); for (size_t i = 0; i < v0.size(); ++i) v0[i] = in_->corpsDe[i] >= 0 && vise(int(i));
    eclatent_.clear();
    int n = 0;
    for (auto& l : liens_) if (!l.rompu && in_->corpsDe[l.a] >= 0 && in_->corpsDe[l.b] >= 0 && (v0[l.a] || v0[l.b])) { l.rompu = true; ++n; cedes_.push_back(int(&l - liens_.data())); touche[in_->corpsDe[l.a]] = std::max<char>(1, touche[in_->corpsDe[l.a]]); }
    if (!n) return 0;
    std::vector<char> t = touche; regrouper(t);
    touche.assign(in_->corps.size(), 0);
    for (size_t i = 0; i < v0.size(); ++i) if (v0[i]) {
        auto& m = exemplaires_[grains_[i].exemplaire].actif->matieres[grains_[i].matiere];
        float vit = std::sqrt(2 * PART_TREMPE * m.trempe / m.densite), a = float((i * 137) % 360) * JPH_PI / 180, z = float((i * 61) % 101) / 50 - 1, r = std::sqrt(1 - z * z);
        BodyID id = in_->corps[in_->corpsDe[i]];
        in_->bi().AddLinearVelocity(id, Vec3(r * std::cos(a), z, r * std::sin(a)) * vit);
    }
    return n;
}

// Dans le bois une fente court le long du fil tant qu'il lui reste de l'énergie : c'est là qu'elle coûte le moins.
int Simulation::fendre(std::vector<char>& touche) {
    int n = 0;
    while (!fentes_.empty()) {
        auto [k, E] = fentes_.back(); fentes_.pop_back();
        const auto& L = liens_[k]; const auto& G = grains_[L.a];
        const auto& P = exemplaires_[G.exemplaire].actif->pieces[G.piece]; const auto& m = exemplaires_[G.exemplaire].actif->matieres[G.matiere];
        Vec3 f = v(P.fil), nl = v(L.normale), c = v(L.centre);
        if (f.LengthSq() < .25f || nl.LengthSq() < .25f || std::fabs(f.Dot(nl)) > .5f) continue;
        E -= ::sm::tenir(m, P.fil, L.normale) * L.aire * in_->solide(L.a, L.b);
        int suite[2] = {-1, -1}; float pres[2] = {1e9f, 1e9f}, bout = 3.5f * std::cbrt(G.volume);
        for (size_t i = 0; i < liens_.size(); ++i) {
            auto& x = liens_[i]; auto &a = grains_[x.a], &b = grains_[x.b];
            if (x.rompu || a.exemplaire != G.exemplaire || a.piece != G.piece || b.piece != G.piece || in_->corpsDe[x.a] < 0) continue;
            Vec3 d = v(x.centre) - c; float lg = d.Dot(f), t = (d - f * lg).Length();
            if (std::fabs(lg) < 1e-4f || std::fabs(lg) > bout || t > .6f * std::fabs(lg) || std::fabs(v(x.normale).Dot(nl)) < .6f) continue;
            float s = std::fabs(lg) + 2 * t; if (s < pres[lg > 0]) { pres[lg > 0] = s; suite[lg > 0] = int(i); }
        }
        int r = (suite[0] >= 0) + (suite[1] >= 0);
        for (int i : suite) if (i >= 0) {
            float cout = ::sm::tenir(m, P.fil, liens_[i].normale) * liens_[i].aire * in_->solide(liens_[i].a, liens_[i].b);
            if (E / r < cout) continue;
            liens_[i].rompu = true; ++n; cedes_.push_back(i); touche[in_->corpsDe[liens_[i].a]] = std::max<char>(1, touche[in_->corpsDe[liens_[i].a]]); fentes_.push_back({i, E / r});
        }
    }
    return n;
}

static Pneu chausser(const Actif& a, int piece, int ex, float ech) {
    auto& ms = a.pieces[piece].morceaux;
    Vec3 lo = Vec3::sReplicate(1e9f), hi = -lo;
    for (int k : ms) for (auto& q : a.morceaux[k].coque) { lo = Vec3::sMin(lo, v(q) * ech); hi = Vec3::sMax(hi, v(q) * ech); }
    Vec3 t = hi - lo, c = (lo + hi) * .5f; int x = t.GetLowestComponentIndex(); Vec3 axe = Vec3::sZero(); axe.SetComponent(x, 1);
    auto loin = [&](const V3& q) { const Vec3 r = v(q) * ech - c; return (r - axe * r.Dot(axe)).Length(); };
    // why: une coque de vingt points tourne avec sa roue ; sa boîte changeait le rayon d'une roue à l'autre
    float R = 0, j = 1e9f; for (int k : ms) for (auto& q : a.morceaux[k].coque) { R = std::max(R, loin(q)); j = std::min(j, loin(q)); }
    if (ms.size() == 1) {  // sa coque bouche le trou : la jante est ce qu'il y a de plus large dedans
        j = 0;
        for (size_t i = 0; i < a.morceaux.size(); ++i) if (int(i) != ms[0] && std::fabs((v(a.morceaux[i].centre) * ech - c).Dot(axe)) < .5f * t[x]) {
            float r = 0; for (auto& q : a.morceaux[i].coque) r = std::max(r, loin(q)); if (r < .75f * R) j = std::max(j, r);
        }
        if (j <= 0) j = .55f * R;
    }
    float vol = float(JPH_PI) * (R * R - j * j) * t[x] * .8f;
    return {ex, piece, v(c), v(axe), R, j, t[x], vol, a.matieres[a.pieces[piece].matiere].gaz};
}

// Ce dont il s'écrase avant que la jante ne pince la gomme, m ; en lambeaux, il n'en reste presque rien dessous.
static float coursePneu(const Pneu& q) { return (.78f + .017f * float(q.usure)) * (q.rayon - q.jante); }

// Ce qu'un pneu oppose par mètre d'écrasement, N/m : l'air sur la tache, puis la carcasse seule.
// Rhyne, « Development of a Vertical Stiffness Relationship for Belted Radial Tires », Tire Science and Technology 33 (2005) : pression, largeur, hauteur du flanc et diamètre,
// recalé sur des pneus de toutes tailles. Coefficients cités de mémoire ; pour un pneu à toiles croisées c'est une estimation. La carcasse suit la largeur (estimation).
static float raideurPneu(const Pneu& q) {
    const float D = 2 * q.rayon, plat = std::min(100.f, 100 * (q.rayon - q.jante) / q.largeur);
    return 9810 * (2.8e-4f * q.pression * std::sqrt(std::max(.1f, 1.03f - .004f * plat) * q.largeur * D) + 3.45f * q.largeur / .205f);
}

// Les pneus portent par leur air, montés ou non, contre le sol comme contre tout le reste : Jolt voit le contact, mais ne le tient pas (`Ecoute::air`).
void Simulation::gonfler(double dt) {
    auto& roulent = in_->ecoute.roulent; roulent.clear();
    auto& bi = in_->bi(); auto& verrou = in_->monde.GetBodyLockInterfaceNoLock(); const float h = float(dt);
    auto vieilles = std::exchange(in_->taches, {}); in_->gagne.assign(pneus_.size(), 0); for (auto& t : vieilles) if (t.c) in_->gagne[t.pneu] -= t.c->reserve(float(dtAvant_));
    for (size_t k = 0; k < pneus_.size(); ++k) {
        auto& q = pneus_[k]; const float ecrase = std::exchange(q.tasse, 0.f);
        if (q.fuite > 0) q.pression = fuir(q.pression, q.volume, q.fuite, h);
        auto& X = exemplaires_[q.exemplaire]; auto& ms = X.actif->pieces[q.piece].morceaux;
        int c = ms.empty() ? -1 : in_->corpsDe[X.premierGrain + ms[0]];
        if (c < 0 || std::any_of(ms.begin(), ms.end(), [&](int k) { return in_->corpsDe[X.premierGrain + k] != c; })) continue;
        const BodyID id = in_->corps[c]; Body& roue = *verrou.TryGetBody(id);
        const RMat44 M = bi.GetWorldTransform(id); const Vec3 axe = M.Multiply3x3(v(q.axe)), centre = Vec3(M * RVec3(v(q.centre)));
        roulent.push_back({id, axe});
        if (q.fuite > 0 && q.monte) q.mou = 1 - q.pression / X.actif->matieres[X.actif->pieces[q.piece].matiere].gaz;
        // why: Jolt endort ce qui va lentement, or un pneu qui oscille va lentement en haut et en bas de sa course : c'est sa course qui compte, pas sa vitesse, sinon un tremblement d'un centième de millimètre tenait éveillée toute une épave
        const bool bouge = roue.IsActive() && std::fabs(centre.GetY() - q.haut) > COURSE_PNEU;
        if (bouge || (q.depuis += float(dt)) > .1f) { q.haut = centre.GetY(); q.depuis = 0; }  // cinq millimètres par seconde au moins : une roue de secours qui se tasse ne réveille pas l'épave
        // why: une fuite réveillait la roue à chaque pas jusqu'à la dernière goutte d'air, et l'épave posée dessus avec elle ; elle ne la réveille que quand il manque assez d'air pour qu'elle descende
        const bool baisse = q.fuite > 0 && q.pression > 1500 && (q.reveil <= 0 || (ecrase > 0 && q.pression < .9f * q.reveil)); if (baisse) q.reveil = q.pression; else if (q.fuite <= 0) q.reveil = 0;
        if (baisse || bouge) bi.ActivateBody(id);
        if (!roue.IsActive()) { q.tasse = ecrase; for (auto& t : vieilles) if (t.pneu == int(k) && t.c) in_->taches.push_back(std::move(t)); continue; }
        // Tout ce qui entre dans le pneu tel qu'il serait sans rien toucher.
        struct Filtre : BodyFilter {
            const Body& r; Filtre(const Body& r) : r(r) {}
            bool ShouldCollide(const BodyID& i) const override { return i != r.GetID(); }
            bool ShouldCollideLocked(const Body& b) const override { return !b.IsSensor() && r.GetCollisionGroup().CanCollide(b.GetCollisionGroup()); }
        } filtre(roue);
        const float demi = .5f * q.largeur; CylinderShape bandage(demi, q.rayon, std::min({.05f * q.rayon, .5f * demi})); bandage.SetEmbedded();
        AllHitCollisionCollector<CollideShapeCollector> vus; CollideShapeSettings reglage;
        in_->monde.GetNarrowPhaseQuery().CollideShape(&bandage, Vec3::sOne(), RMat44::sRotationTranslation(Quat::sFromTo(Vec3::sAxisY(), axe), RVec3(centre)), reglage, RVec3(centre), vus,
            in_->monde.GetDefaultBroadPhaseLayerFilter(roue.GetObjectLayer()), in_->monde.GetDefaultLayerFilter(roue.GetObjectLayer()), filtre);
        struct Appui { BodyID b; SubShapeID s; Vec3 n; float e, part, cote; }; std::vector<Appui> l;
        for (auto& x : vus.mHits) {
            const Vec3 n = -x.mPenetrationAxis.NormalizedOr(-Vec3::sAxisY()); const float penche = std::fabs(n.Dot(axe));
            if (penche > FLANC) continue;  // c'est son flanc qui touche
            const float e = x.mPenetrationDepth - demi * penche; if (e <= 0) continue;  // un pneu est bombé : il porte par son milieu
            // Ce qui est plus étroit que lui n'écrase que la part de bande qu'il touche.
            SubShapeID fond; const Body& b = *verrou.TryGetBody(x.mBodyID2); const TransformedShape t = b.GetTransformedShape().GetSubShapeTransformedShape(x.mSubShapeID2, fond);
            const AABox lo = t.mShape->GetLocalBounds(); const Mat44 R = Mat44::sRotation(t.mShapeRotation); const Vec3 al = R.Multiply3x3Transposed(axe);
            const float m = (Vec3(t.mShapePositionCOM - RVec3(centre)) + R.Multiply3x3(lo.GetCenter())).Dot(axe), w = lo.GetExtent().Dot(al.Abs()), g = std::max(-demi, m - w), d = std::min(demi, m + w);
            if (d > g) l.push_back({x.mBodyID2, x.mSubShapeID2, n, e, (d - g) / q.largeur, .5f * (g + d)});
        }
        std::sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.e != b.e ? a.e > b.e : a.b != b.b ? a.b < b.b : a.s.GetValue() < b.s.GetValue(); });
        const Matiere& m = X.actif->matieres[X.actif->pieces[q.piece].matiere];
        const float raide = raideurPneu(q), maxi = coursePneu(q); const bool neuf = std::exchange(q.neuf, false);
        for (size_t i = 0; i < l.size(); ++i) {
            auto& x = l[i]; for (size_t j = 0; j < i; ++j) if (l[j].n.Dot(x.n) > .9f) x.part -= l[j].part;  // la même tache ne porte pas deux fois
            if (x.part < .02f) { x.part = 0; continue; }
            if (x.e > q.tasse) { q.tasse = x.e; q.bas = v((axe * x.n.Dot(axe) - x.n).Normalized()); }
            const Body& b = *verrou.TryGetBody(x.b); const Matiere& autre = Ecoute::matiere(b, x.s);
            const Vec3 vers = (axe * x.n.Dot(axe) - x.n).Normalized(), ou = centre + axe * x.cote + vers * (q.rayon - x.e);
            auto t = std::find_if(vieilles.begin(), vieilles.end(), [&](auto& t) { return t.c && t.pneu == int(k) && t.autre == x.b && t.s == x.s && t.roue == id; });
            if (t != vieilles.end()) { in_->taches.push_back(std::move(*t)); t->c = nullptr; }
            else { in_->taches.push_back({int(k), id, x.b, x.s, new Gomme(roue, const_cast<Body&>(b)), 0}); in_->monde.AddConstraint(in_->taches.back().c); }
            const float e = x.e - (in_->taches.back().creux = std::min(in_->taches.back().creux, x.e));
            // À fond de course la gomme est pincée contre la jante (estimation).
            const float butee = e > maxi ? 1.5e6f : 0, N = x.part * (raide * e + butee * (e - maxi));
            // Sur place, toute sa tache frotte quand il pivote ; en roulant, sa gomme se renouvelle avant de s'être tordue, et il tourne presque librement.
            const float corde = std::sqrt(8 * q.rayon * x.e); const Vec3 tour = roue.GetAngularVelocity() - b.GetAngularVelocity();
            // Un pneu roule en se pliant : il freine d'autant plus qu'il est écrasé (1 % gonflé, dix fois plus à plat).
            in_->taches.back().c->poser(ou, x.n, axe, /*force*/ N, /*raideur*/ x.part * (raide + butee), /*amorti*/ VISCOSITE_PNEU, /*frotte*/ std::sqrt(m.frottement * autre.frottement), /*roule*/ (.01f + .25f * x.e / q.rayon) * q.rayon,
                /*pivote*/ .26f * std::sqrt(corde * corde + x.part * x.part * q.largeur * q.largeur) * std::min(1.f, std::fabs(tour.Dot(x.n)) * corde / std::max(TORSION_PNEU * std::fabs(tour.Dot(axe)) * q.rayon, 1e-6f)));  // .26 de la diagonale : distance moyenne au milieu d'un rectangle
            in_->taches.back().c->garder(centre, e, x.part * raide, x.part * butee, maxi);
            // Posé déjà écrasé, il porte dès le premier pas : son air est à lui. why: compté comme un gain, on le lui ôtait, et le camion restait un centimètre plus bas sur ses pneus
            if (neuf && b.IsStatic() && size_t(c) < in_->avait.size()) in_->avait[c] += in_->taches.back().c->reserve(h);
        }
    }
    for (auto& t : vieilles) if (t.c) in_->monde.RemoveConstraint(t.c);
    for (auto& t : in_->taches) in_->gagne[t.pneu] += t.c->reserve(h);
}
