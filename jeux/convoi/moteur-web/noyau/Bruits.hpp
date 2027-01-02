#pragma once
// Inclus par Simulation.cpp, après `Interne` : tient la liste des bruits. Rien ici ne change le mouvement ni la casse.
namespace sm {
namespace {
constexpr float BRUIT_MINI = 1e-7f;    // J, en dessous un choc ne s'entend pas à 1 m
constexpr size_t BRUITS_PAS = 24;      // chocs gardés par pas, les plus forts
constexpr double NAISSANCE_S = .03;    // les éclats d'un même objet se touchent en naissant : ce n'est pas un choc
float hasard(uint32_t a, uint32_t b) { uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u; h ^= h >> 15; h *= 3266489917u; h ^= h >> 13; return float(h & 0xffffff) / float(0x1000000); }
}

const Matiere& Simulation::leSol() const { return in_->sol; }

Vibrant Simulation::vibrant(int g) const {
    auto& G = grains_[g];
    auto& m = exemplaires_[G.exemplaire].actif->matieres[G.matiere];
    Vibrant r;
    r.densite = m.densite; r.module = m.moduleSon > 0 ? m.moduleSon : m.rigidite; r.perte = m.perte; r.rigidite = m.rigidite; r.resistance = m.resistance;
    r.exemplaire = G.exemplaire; r.cle = g; if (m.feuille > 0 || (m.densite < 20 && m.rigidite < 1e6f)) r.feuille = std::max(m.feuille, 0.f) > 0 ? m.feuille : .1f;
    int c = in_->corpsDe[g];
    if (c < 0) return r;
    auto memo = in_->vibrants.find({c, G.piece});
    if (memo != in_->vibrants.end()) return memo->second;
    AABox b; float tout = 0;
    for (int i : in_->membres[c]) {
        tout += grains_[i].masse;
        if (grains_[i].piece != G.piece) continue;
        if (!r.masse) r.cle = i;
        r.masse += grains_[i].masse;
        for (auto& p : in_->bouts[i].points) b.Encapsulate(p);
    }
    Vec3 t = b.GetSize();
    r.taille = {t.GetX(), t.GetY(), t.GetZ()};
    std::sort(r.taille.begin(), r.taille.end(), std::greater<float>());
    // why: une planche posée de biais dans l'objet a une boîte trop épaisse ; sa vraie épaisseur se lit dans son volume
    float vol = r.masse / r.densite;
    // why: une branche tordue ou fourchue passait pour une planche d'un mètre carré et de deux centimètres : en touchant l'herbe, elle claquait comme une porte
    if (m.flexion > 0 && r.taille[0] * r.taille[1] * r.taille[2] > 2.5f * vol) r.taille[1] = r.taille[2] = std::sqrt(vol / std::max(r.taille[0], .01f));
    else if (r.taille[0] * r.taille[1] * r.taille[2] > 2.5f * vol) r.taille[2] = std::max(vol / (r.taille[0] * r.taille[1]), .001f);
    r.tenue = tout > 0 ? 1 - r.masse / tout : 0;
    in_->vibrants[{c, G.piece}] = r;
    return r;
}

void Simulation::noter(Bruit b) {
    if (!bruits_.empty() && b.t < bruits_.back().t) {  // l'instant exact est tiré dans le pas : la liste reste dans l'ordre
        auto i = std::upper_bound(bruits_.begin(), bruits_.end(), b.t, [](double t, auto& x) { return t < x.t; });
        if (bruits_.end() - i <= 256) { bruits_.insert(i, b); return; }
    }
    bruits_.push_back(b);
}

// Les contacts du pas : ce qui se cogne, ce qui glisse, ce qui roule.
void Simulation::bruitsDuPas(double dt) {
    // Les moteurs : 120 relevés par seconde, tant que quelque chose y tourne, puis un dernier pour dire qu'il s'est arrêté.
    if (std::floor((tete_ + dt) * 120 + 1e-6) > std::floor(tete_ * 120 + 1e-6)) for (auto& m : meca_->machines()) {
        const Regime* avant = nullptr; double quand = 0;
        for (size_t i = bruits_.size(); i-- > 0 && bruits_[i].t > tete_ - .05;) if (bruits_[i].genre == Bruit::Moteur && bruits_[i].moteur.exemplaire == m.e.exemplaire) { avant = &bruits_[i].moteur; quand = bruits_[i].t; break; }
        const bool vit = std::fabs(m.e.regime) > 5 || m.demarreur > 0;
        if (!vit && (!avant || avant->regime == 0)) continue;
        Bruit b{Bruit::Moteur}; b.t = tete_ + dt; auto& r = b.moteur;
        auto& E = exemplaires_[m.e.exemplaire];
        if (avant) { r = *avant; r.tours += .5 * (avant->regime + std::fabs(m.e.regime)) / 60 * (b.t - quand); }
        else {
            r.exemplaire = m.e.exemplaire; r.injection = true; r.cylindree = m.f.cylindree; r.regimeMax = m.f.regimeMax;
            auto premier = [&](const Piece& p) { return p.morceaux.empty() ? -1 : E.premierGrain + p.morceaux[0]; };
            for (auto& p : E.actif->pieces) {
                auto dit = [&](const char* x) { return p.id.find(x) != std::string::npos; };
                if (dit("moteur-piston-")) ++r.cylindres;
                if (dit("bougie")) r.injection = false;
                if (dit("silencieux")) r.silencieux = premier(p);
                if (dit("sortie-pot") || (dit("echappement") && r.pot < 0)) r.pot = premier(p);
            }
            if (m.f.pieces[int(Organe::Bloc)] >= 0) r.bloc = premier(E.actif->pieces[m.f.pieces[int(Organe::Bloc)]]);
            if (!r.cylindres) r.cylindres = 4, r.injection = false;
            if (r.silencieux >= 0 && r.pot < 0) r.pot = r.silencieux;
        }
        if (r.bloc < 0 || in_->corpsDe[r.bloc] < 0) continue;
        const float frotte = 1.5e5f * m.f.cylindree / (4 * JPH_PI);
        r.regime = vit ? std::fabs(m.e.regime) : 0; r.tourne = m.e.tourne; r.lance = m.demarreur > 0; r.debraye = m.passe > 0;
        r.charge = m.e.tourne ? std::clamp((m.e.couple + frotte) / (m.f.coupleMax + frotte), 0.f, 1.f) : 0;
        r.gaz = m.e.gaz; r.frein = m.e.frein; r.vitesse = m.e.vitesse; r.rapport = m.e.rapport; r.cuve = std::clamp(m.e.cuve / .03f, 0.f, 1.f);
        r.demultiplie = m.e.rapport > 0 ? m.f.rapports[m.e.rapport - 1] * m.f.pont : m.e.rapport < 0 ? m.f.arriere * m.f.pont : 0;
        b.p = v(in_->position(r.bloc)); b.a = vibrant(r.bloc);
        // Un pot arraché ne porte plus rien : le moteur souffle à sa propre porte.
        auto tient = [&](int g) { return g >= 0 && in_->corpsDe[g] >= 0 && in_->corpsDe[g] == in_->corpsDe[r.bloc]; };
        if (!avant) { if (!tient(r.silencieux)) r.silencieux = -1; }
        if (tient(r.silencieux)) b.b = vibrant(r.silencieux); else b.b.cle = -1;
        r.sortie = r.pot >= 0 && in_->corpsDe[r.pot] >= 0 && (tient(r.silencieux) || r.silencieux < 0) ? v(in_->position(r.pot)) : b.p;
        noter(b);
    }
    bruitsQuiDurent(dt);
    auto l = std::move(in_->ecoute.heurts);
    in_->ecoute.heurts.clear();
    if (l.empty()) return;
    ++pasBruit_;
    const float g = std::max(g_, .5f);
    std::vector<Bruit> chocs, traine;
    const bool releve = std::floor((tete_ + dt) * 120 + 1e-6) > std::floor(tete_ * 120 + 1e-6);  // un relevé de frottement tous les 1/120 s, même quand le pas est découpé
    auto cote = [&](BodyID id, SubShapeID s, Vibrant& v) {
        if (id.IsInvalid()) { v.densite = in_->sol.densite; v.module = v.rigidite = in_->sol.rigidite; v.perte = in_->sol.perte; v.resistance = in_->sol.resistance; return; }
        int c = in_->rang(id); if (c >= 0) v = vibrant(in_->grain(c, s));
    };
    auto dansLeMoteur = [&](int g, int h) {
        auto est = [&](int x) { return exemplaires_[grains_[x].exemplaire].actif->pieces[grains_[x].piece].id.rfind("moteur-", 0) == 0; };
        auto* m = grains_[g].exemplaire == grains_[h].exemplaire ? meca_->de(grains_[g].exemplaire) : nullptr;
        return m && std::fabs(m->e.regime) > 5 && est(g) && est(h);
    };
    std::sort(l.begin(), l.end(), [](auto& x, auto& y) { return x.energie > y.energie; });
    for (auto& h : l) {
        bool frais = h.exemplaire >= 0 && size_t(h.exemplaire) < cassures_.size() && tete_ - cassures_[h.exemplaire] < NAISSANCE_S;
        if (frais) continue;
        if (h.neuf && h.energie > BRUIT_MINI && h.vn > .03f && chocs.size() < BRUITS_PAS) {
            Bruit b{Bruit::Choc}; b.p = v(h.p); b.masse = h.m; b.vitesse = h.vn; b.energie = h.energie;
            cote(h.a, h.sa, b.a); cote(h.b, h.sb, b.b);
            if (b.a.cle < 0) continue;
            // Soupapes, bielles et culbuteurs d'un moteur qui tourne se cognent dans l'huile, derrière la fonte : c'est la voix du moteur qui les fait entendre.
            if (h.exemplaire >= 0 && b.b.cle >= 0 && dansLeMoteur(b.a.cle, b.b.cle)) continue;
            b.t = tete_ + dt * hasard(uint32_t(b.a.cle), pasBruit_);
            b.longueur = .3f * std::cbrt(b.a.masse / b.a.densite);
            chocs.push_back(b);
        } else if (!h.neuf && (h.vt > .02f || h.roule > .02f) && releve && traine.size() < BRUITS_PAS) {
            bool glisse = h.vt > .3f * h.roule;
            Bruit b{glisse ? Bruit::Frotte : Bruit::Roule}; b.p = v(h.p); b.t = tete_ + dt; b.vitesse = glisse ? h.vt : h.roule;
            cote(h.a, h.sa, b.a); cote(h.b, h.sb, b.b);
            if (b.a.cle < 0 || std::any_of(traine.begin(), traine.end(), [&](auto& x) { return x.a.cle == b.a.cle; })) continue;
            // Le poids appuie, le frottement dépense ; qui roule ne perd que ce que la matière écrasée ne rend pas.
            b.energie = (glisse ? h.mu : .02f * h.perte) * b.a.masse / std::max(1 - b.a.tenue, .05f) * g * b.vitesse;
            b.longueur = .3f * std::cbrt(b.a.masse / b.a.densite);
            traine.push_back(b);
        }
    }
    for (auto& b : chocs) noter(b);
    for (auto& b : traine) noter(b);
}

// Ce qui souffle, brûle ou travaille sans rien cogner. Tout se relit dans l'état du moment : rien à retenir, donc rien à rembobiner.
void Simulation::bruitsQuiDurent(double dt) {
    const double T = tete_ + dt;
    for (auto& a : amorces_) if (a.etape == EtatExplosif::Brule || a.etape == EtatExplosif::Fume) {
        const auto& f = exemplaires_[a.ex].actif->explosifs[a.rang]; const int g = vivant(a.ex, f.piece); if (g < 0) continue;
        const bool fume = a.etape == EtatExplosif::Fume; Bruit b{Bruit::Jet}; b.p = v(in_->position(g)); b.a.cle = g; b.a.exemplaire = a.ex;
        if (std::fabs(a.fin - (fume ? f.duree : f.delai) - tete_) < 1e-9) {  // le percuteur écrase l'amorce, ou la fumée perce son opercule
            Bruit p = b; p.t = tete_; p.energie = fume ? 4 : 1.5f; p.vitesse = 300; p.longueur = .006f; p.duree = fume ? .03f : .004f; noter(p);
        }
        if (std::floor(T * 60 + 1e-6) <= std::floor(tete_ * 60 + 1e-6)) continue;
        // Fumée : quatre trous de 8 mm, un gaz à 900 K chargé de suie, 0,4 kg/m3. Mèche : un évent d'un millimètre et demi (estimations).
        const float kg = fume ? 1.5f * f.fumee / std::max(f.duree, .1f) : 6e-5f, aire = fume ? 2e-4f : 1.8e-6f;
        b.t = T; b.longueur = fume ? .008f : .0015f; b.vitesse = std::min(kg / (.4f * aire), 330.f); b.energie = .5f * kg * b.vitesse * b.vitesse; noter(b);
    }
    if (std::floor(T * 60 + 1e-6) <= std::floor(tete_ * 60 + 1e-6)) return;
    if (creve > 1) pneusCreves(T);
    if (const float W = feu_->puissance(); W > 200) {
        std::vector<Lampe> l; feu_->lampes(tete_, l); V3 m{}; float w = 0, etale = 0;
        for (auto& x : l) if (!x.meche) { w += x.watts; for (int i = 0; i < 3; ++i) m[i] += x.p[i] * x.watts; }
        if (w > 0) {
            for (float& x : m) x /= w;
            for (auto& x : l) if (!x.meche) etale += x.watts / w * (2 * x.rayon + 2 * std::hypot(x.p[0] - m[0], x.p[2] - m[2]));
            Bruit b{Bruit::Feu}; b.t = T; b.p = m; b.energie = W; b.longueur = std::max(etale, .05f); b.vitesse = feu_->hauteurFlamme();
            // Le bois : ce que la flaque ne donne pas, s'il y en a qui roussit. On ne le recherche que cinq fois par seconde.
            const Bruit* avant = nullptr; for (size_t i = bruits_.size(); i-- > 0 && bruits_[i].t > tete_ - .05;) if (bruits_[i].genre == Bruit::Feu) { avant = &bruits_[i]; break; }
            if (avant && std::floor(T * 5 + 1e-6) <= std::floor(tete_ * 5 + 1e-6)) b.fin = avant->fin;
            else {
                bool bois = false;
                for (size_t g = 0; g < grains_.size() && !bois; ++g) { auto& M = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere]; bois = in_->corpsDe[g] >= 0 && M.densite < 900 && M.moduleSon > 5e9f && feu_->roussi(int(g), tete_) > .05f; }
                b.fin = bois ? std::clamp(1 - 2.2e6f * feu_->surfaceEnFeu() / W, 0.f, 1.f) : 0;
            }
            noter(b);
        }
    }
    if (in_->feuillu) { std::vector<Bruit> l; feuillages(T, l); for (auto& b : l) { b.t = T; noter(b); } }
    auto coin = [&](int g, const V3& p) { const int c = in_->corpsDe[g]; return Vec3(in_->bi().GetCenterOfMassTransform(in_->corps[c]) * RVec3(v(p) - in_->bi().GetShape(in_->corps[c])->GetCenterOfMass())); };
    std::map<int, float> pedale; for (auto& m : meca_->machines()) pedale[m.e.exemplaire] = m.e.frein;
    if (!pedale.empty()) meca_->chaque([&](const Liaison& l, int a, int b) {
        const bool roue = l.genre == Genre::Roue && l.frein > 0, lames = l.genre == Genre::Suspension && l.raideur > 1e4f && l.charge > 0;
        if ((!roue && !lames) || in_->corpsDe[a] < 0 || in_->corpsDe[b] < 0) return;
        auto& bi = in_->bi(); const BodyID A = in_->corps[in_->corpsDe[a]], B = in_->corps[in_->corpsDe[b]]; if (!bi.IsActive(B)) return;
        const Vec3 axe = bi.GetRotation(A) * v(l.axe), pa = coin(a, l.lieu), pb = coin(b, l.lieu);
        if (roue) {
            const float p = pedale.count(grains_[b].exemplaire) ? pedale[grains_[b].exemplaire] : 0, w = std::fabs((bi.GetAngularVelocity(B) - bi.GetAngularVelocity(A)).Dot(axe)); if (p < .02f || w < .05f) return;
            auto& E = exemplaires_[grains_[b].exemplaire]; Bruit x{Bruit::Freine}; x.a = vibrant(b);
            for (auto& q : E.actif->pieces) if (!q.morceaux.empty() && q.id.size() > 7 && q.id.compare(q.id.size() - 7, 7, "tambour") == 0 && in_->corpsDe[E.premierGrain + q.morceaux[0]] == in_->corpsDe[b]) { x.a = vibrant(E.premierGrain + q.morceaux[0]); break; }
            x.t = T; x.p = v(pb); x.longueur = .5f * std::max(x.a.taille[1], .1f); x.energie = l.frein * p * w; x.vitesse = w * x.longueur; noter(x);
        } else {
            const float vit = (bi.GetPointVelocity(B, RVec3(pb)) - bi.GetPointVelocity(A, RVec3(pb))).Dot(axe), va = std::fabs(vit), ou = (pb - pa).Dot(axe);
            if (va > .02f) { Bruit x{Bruit::Lames}; x.t = T; x.p = v(pa); x.a = vibrant(a); x.vitesse = va; x.energie = (l.amorti * va + .1f * l.charge) * va; noter(x); }
            // Au bout de sa course, l'essieu tape sa butée de caoutchouc. Il y est, et il n'y était pas au relevé d'avant.
            const float pas = vit / 60;
            for (float bout : {l.min, l.max}) if (va > .15f && (ou - bout) * (bout > 0 ? 1 : -1) > -.004f && (ou - pas - bout) * (bout > 0 ? 1 : -1) <= -.004f) {
                Bruit x{Bruit::Choc}; x.t = T; x.p = v(pb); x.a = vibrant(a); x.masse = std::min(masseCorps(in_->corpsDe[b]), l.charge / 9.81f); x.vitesse = va; x.energie = .5f * x.masse * va * va; x.longueur = .03f;
                x.b.cle = -2; x.b.densite = 1150; x.b.module = x.b.rigidite = 5e6f; x.b.perte = .15f; x.b.resistance = 1e7f; x.b.taille = {.08f, .06f, .05f}; x.b.masse = .3f; noter(x);
            }
        }
    });
}
// Une goupille qui sort de son trou, un levier que son ressort chasse : deux petites pièces d'acier qui raclent et claquent sur ce qui les tenait.
void Simulation::bruitDeRetrait(int ex, int piece) {
    for (auto& f : exemplaires_[ex].actif->explosifs) if (piece >= 0 && (f.goupille == piece || f.levier == piece)) {
        const int g = vivant(ex, piece), c = vivant(ex, f.piece); if (g < 0 || c < 0) continue;
        int corps = c; for (auto& l : liens_) if (l.a == c || l.b == c) { corps = l.a == c ? l.b : l.a; break; }  // la fonte, pas la charge
        Bruit b{Bruit::Choc}; b.t = tete_; b.p = v(in_->position(g)); b.a = vibrant(g); b.b = vibrant(corps); b.masse = b.a.masse; b.vitesse = v(f.goupille == piece ? f.tire : f.saut).Length();
        b.energie = .5f * b.masse * b.vitesse * b.vitesse; b.longueur = .002f; noter(b);
    }
}

// Une casse : l'énergie rendue par les liens qui cèdent, répartie sur quelques endroits de la fissure.
void Simulation::bruitDeCasse(const std::vector<int>& liens) {
    if (liens.empty()) return;
    const size_t paquets = std::min<size_t>(6, 1 + liens.size() / 4);
    cassures_.resize(exemplaires_.size(), -1);
    for (size_t k = 0; k < paquets; ++k) {
        Bruit b{Bruit::Casse}; b.nombre = 0;
        Vec3 bas = Vec3::sReplicate(1e9f), haut = -bas, somme = Vec3::sZero();
        for (size_t i = k; i < liens.size(); i += paquets) {
            auto& l = liens_[liens[i]];
            int g = in_->corpsDe[l.a] >= 0 ? l.a : l.b;
            if (in_->corpsDe[g] < 0) continue;
            Vec3 p = in_->position(g);
            b.energie += tenue(l);
            if (!b.nombre++) b.a = vibrant(g);
            somme += p; bas = Vec3::sMin(bas, p); haut = Vec3::sMax(haut, p);
            cassures_[grains_[g].exemplaire] = tete_;
        }
        if (!b.nombre) continue;
        b.p = v(somme / float(b.nombre)); b.longueur = std::max((haut - bas).Length(), b.a.taille[0]);
        b.t = tete_; noter(b);
    }
}

// Les liaisons : une portière qui bute claque comme deux pièces qui se cognent, un axe ou un câble arraché casse.
void Simulation::bruitsDeLiaison() {
    for (auto& x : meca_->prendreBruits()) {
        if (in_->corpsDe[x.b] < 0 || x.energie < BRUIT_MINI) continue;
        if (!x.casse) if (auto* m = meca_->de(grains_[x.b].exemplaire); m && std::fabs(m->e.regime) > 5 && exemplaires_[grains_[x.b].exemplaire].actif->pieces[grains_[x.b].piece].id.rfind("moteur-", 0) == 0) continue;  // un culbuteur en bout de course, dans son moteur
        Bruit b{x.casse ? Bruit::Casse : Bruit::Choc};
        b.t = x.t; b.p = v(x.lieu); b.energie = x.energie; b.vitesse = x.vitesse; b.masse = x.masse; b.a = vibrant(x.b);
        if (in_->corpsDe[x.a] >= 0) b.b = vibrant(x.a);
        b.longueur = x.casse ? .02f : .3f * std::cbrt(b.a.masse / b.a.densite);
        // Une porte qui bute ne fait pas sonner son gond mais son battant, la plus large face de ce qui s'arrête, et le montant qui le reçoit en face du gond.
        if (!x.casse && x.energie > .05f) {
            std::set<int> vues; float large = b.a.taille[0] * b.a.taille[1];
            for (int g : in_->membres[in_->corpsDe[x.b]]) if (vues.insert(grains_[g].piece).second) if (Vibrant q = vibrant(g); q.taille[0] * q.taille[1] > large) { large = q.taille[0] * q.taille[1]; b.b = q; b.b.tenue = std::max(q.tenue, .7f); }
            if (b.b.exemplaire == b.a.exemplaire && in_->corpsDe[x.a] >= 0 && large > b.a.taille[0] * b.a.taille[1]) {
                const Vec3 milieu = Vec3(in_->bi().GetCenterOfMassPosition(in_->corps[in_->corpsDe[x.b]])), bord = 2 * milieu - x.lieu;
                const RMat44 M = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[x.a]]); int recoit = -1; float pres = 1e9f;
                for (int g : in_->membres[in_->corpsDe[x.a]]) for (auto& p : in_->bouts[g].points) if (const float d = (Vec3(M * RVec3(p)) - bord).LengthSq(); d < pres) pres = d, recoit = g;
                // Le bois porte sur toute la hauteur du battant : bien plus raide qu'un gond, donc bien plus bref. La part du bord qui touche vraiment est estimée. Une tôle, elle, s'arrête sur sa serrure.
                if (const Vibrant m = vibrant(recoit); m.rigidite < 5e9f && b.b.rigidite < 5e9f) {
                    constexpr float TOUCHE = .25f; const float e = std::max(b.b.taille[2], .01f), k = TOUCHE * b.b.taille[0] * e / (e / b.b.rigidite + std::max(m.taille[2], .01f) / m.rigidite);
                    b.a = m; b.duree = std::clamp(JPH_PI * std::sqrt(.25f * x.masse / k), 2e-4f, .03f); b.p = v(.5f * (milieu + bord));
                }
            }
        }
        noter(b);
    }
}

void Simulation::bruitDeTir(const Tir& t, const Projectile& p) {
    Bruit b{Bruit::Tire}; b.t = t.depart; b.p = t.trajet.front().p0;
    b.d = v((v(t.trajet.front().p1) - v(t.trajet.front().p0)).Normalized());
    b.vitesse = p.vitesse; b.masse = p.masse; b.calibre = p.calibre; b.nombre = int(tirs_.size()) - 1;  // son rang
    // Longueur d'une balle de plomb de ce poids et de ce calibre ; l'ogive l'allonge d'un quart.
    b.longueur = 1.25f * p.masse / (11000 * .785f * p.calibre * p.calibre);
    b.pression = p.souffle >= 0 ? p.souffle : 4000 * std::sqrt(p.energie() / 3845);
    b.duree = p.dureeSouffle > 0 ? p.dureeSouffle : 5e-4f * std::pow(p.energie() / 3845, 1 / 6.f);
    // L'arme d'où part la balle : celle dont la culasse et le canon encadrent la bouche. Ce qu'on y mesure fait sa voix.
    const Vec3 bouche = v(b.p); float pres = .35f;
    if (b.pression > 0) for (auto& E : exemplaires_) {  // les plombs suivants d'un même coup ne soufflent pas
        std::map<std::string, std::array<int, 4>> armes;  // par préfixe : une arme montée sur un véhicule garde son nom devant celui de ses pièces
        for (size_t k = 0; k < E.actif->pieces.size(); ++k) {
            auto& p_ = E.actif->pieces[k]; if (p_.morceaux.empty()) continue;
            auto est = [&](const char* n, int rang) { const size_t t = std::strlen(n); if (p_.id.size() >= t && p_.id.compare(p_.id.size() - t, t, n) == 0 && (p_.id.size() == t || p_.id[p_.id.size() - t - 1] == '-')) armes.try_emplace(p_.id.substr(0, p_.id.size() - t), std::array<int, 4>{-1, -1, -1, -1}).first->second[rang] = int(k); };
            est("canon", 0); est("culasse", 1); est("glissiere", 1); est("bouche", 2); est("pompe", 3); est("levier", 3);
        }
        for (auto& [_, a] : armes) {
            if (a[0] < 0 || a[1] < 0) continue;
            auto bout = [&](int piece, float cote, Vec3 vers) { float x = -1e9f; for (int m : E.actif->pieces[piece].morceaux) { int g = E.premierGrain + m; if (in_->corpsDe[g] < 0) continue; AABox q; for (auto& p : in_->bouts[g].points) q.Encapsulate(p); Vec3 c = in_->position(g), h = q.GetExtent(); x = std::max(x, cote * (c.Dot(vers)) + h.ReduceMax()); } return x; };
            const int gc = E.premierGrain + E.actif->pieces[a[0]].morceaux[0], gk = E.premierGrain + E.actif->pieces[a[1]].morceaux[0];
            if (in_->corpsDe[gc] < 0 || in_->corpsDe[gk] < 0) continue;
            const Vec3 axe = (in_->position(gc) - in_->position(gk)).NormalizedOr(v(b.d));
            float avantC = bout(a[0], 1, axe); if (a[2] >= 0) avantC = std::max(avantC, bout(a[2], 1, axe));
            const float loin = (bouche - in_->position(gc)).Length(), L = avantC - in_->position(gk).Dot(axe);
            if (loin > pres + .5f * L) continue;
            pres = loin - .5f * L; b.a = vibrant(gk); b.b = vibrant(gc);
            b.arme.canon = std::clamp(L, .05f, 1.2f); b.arme.culasse = b.a.masse; b.arme.main = a[3] >= 0;
        }
    }
    if (b.pression > 0) for (size_t i = bruits_.size(); i-- > 0 && bruits_[i].t > b.t - .6;) if (bruits_[i].genre == Bruit::Tire && bruits_[i].pression > 0 && bruits_[i].calibre == b.calibre && (v(bruits_[i].p) - bouche).Length() < 1) { b.arme.cadence = float(b.t - bruits_[i].t); break; }
    noter(b);
}

// La balle entre : un bruit par pièce traversée, pas par grain.
void Simulation::bruitsDeBalle(const Tir& t) {
    float mBalle = 0;
    for (auto& x : t.traversees) if (x.vAvant > x.vApres) { mBalle = 2 * x.energie / (x.vAvant * x.vAvant - x.vApres * x.vApres); break; }
    double h = t.impact; int piece = -1, ex = -1; Bruit b{Bruit::Perce};
    auto finir = [&] { if (piece >= 0) { b.nombre = 1; noter(b); } };
    for (auto& x : t.traversees) {
        auto& G = grains_[x.grain];
        if (in_->corpsDe[x.grain] < 0) continue;
        if (G.piece != piece || G.exemplaire != ex) {
            finir(); piece = G.piece; ex = G.exemplaire;
            b = Bruit{Bruit::Perce}; b.t = h; b.p = x.p0; b.d = v((v(x.p1) - v(x.p0)).NormalizedOr(v(x.elan).NormalizedOr(Vec3(0, 0, 1)))); b.masse = mBalle; b.vitesse = x.vAvant; b.a = vibrant(x.grain);
        }
        b.fin = x.vApres; b.energie += x.energie; b.longueur += x.sortie - x.entree;
        h += (x.sortie - x.entree) / std::max(.5f * (x.vAvant + x.vApres), 1.f);
    }
    finir();
}

// La main frappe avec une tête d'acier : elle sonne aussi.
void Simulation::bruitDeCoup(int g, V3 p, float marteau, float mise, float vit) {
    Bruit b{Bruit::Choc}; b.t = tete_; b.p = p; b.masse = mise; b.vitesse = vit; b.energie = .5f * mise * vit * vit * .75f;
    b.a = vibrant(g); b.longueur = .02f;
    float c = std::cbrt(marteau / 7850 / 3);  // une tête trois fois plus longue que large, tenue par son manche
    b.b.cle = -2; b.b.densite = 7850; b.b.module = b.b.rigidite = 2e11f; b.b.perte = .02f; b.b.resistance = 1.2e9f; b.b.taille = {3 * c, c, c}; b.b.masse = marteau; b.b.tenue = 0;
    noter(b);
}
void Simulation::bruitDeLame(const std::vector<char>& coupe, int tranches, float energie) {
    if (energie <= 0) return;
    Bruit b{Bruit::Tranche}; b.t = tete_; b.energie = energie; b.nombre = std::max(tranches, 1);
    Vec3 s = Vec3::sZero(), bas = Vec3::sReplicate(1e9f), haut = -bas; int n = 0;
    for (size_t i = 0; i < coupe.size(); ++i) if (coupe[i]) {
        int g = int(i);
        if (in_->corpsDe[g] < 0) for (size_t k = coupe.size(); k < grains_.size(); ++k) if (grains_[k].parent == g) { g = int(k); break; }
        if (in_->corpsDe[g] < 0) continue;
        Vec3 p = in_->position(g); s += p; bas = Vec3::sMin(bas, p); haut = Vec3::sMax(haut, p);
        if (!n++) b.a = vibrant(g);
    }
    if (!n) return;
    b.p = v(s / float(n)); b.longueur = std::max((haut - bas).Length(), b.a.taille[1]);
    noter(b);
}
void Simulation::bruitDePression(const std::vector<int>& fendus) {
    for (size_t i = 0; i < fendus.size(); i += 4) {  // quatre par endroit
        int g = fendus[i];
        if (in_->corpsDe[g] < 0) continue;
        auto& G = grains_[g];
        Bruit b{Bruit::Casse}; b.t = tete_; b.p = v(in_->position(g)); b.a = vibrant(g); b.nombre = int(std::min<size_t>(4, fendus.size() - i));
        b.longueur = std::cbrt(G.volume); b.energie = exemplaires_[G.exemplaire].actif->matieres[G.matiere].rupture * b.longueur * b.longueur * float(b.nombre);
        noter(b);
    }
}

void Simulation::oublierBruits(double avant) {
    size_t n = 0;
    while (n < bruits_.size() && bruits_[n].t < avant) ++n;
    if (n < 512) return;
    bruits_.erase(bruits_.begin(), bruits_.begin() + n); oublies_ += n;
}

// Ce que le son traverse en ligne droite, et de combien il s'allonge s'il passe par le bord.
Obstacle Simulation::obstacle(V3 a, V3 b, int sauf) const {
    Obstacle r;
    Vec3 A = v(a), D = v(b) - A; float L = D.Length();
    if (L < .01f) return r;
    AllHitCollisionCollector<CastRayCollector> l;
    RayCastSettings s; s.mTreatConvexAsSolid = false;
    in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(A), D}, s, l, {}, Mobiles());
    std::vector<BodyID> vus;
    auto& bi = in_->monde.GetBodyInterfaceNoLock();
    for (auto& h : l.mHits) {
        int c = in_->rang(h.mBodyID);
        if (c < 0) continue;
        int g = in_->grain(c, h.mSubShapeID2);
        if (grains_[g].exemplaire == sauf) continue;
        r.surfacique += .5f * grains_[g].masse / std::pow(grains_[g].volume, 2 / 3.f);  // une entrée et une sortie par grain
        if (std::find(vus.begin(), vus.end(), h.mBodyID) == vus.end()) vus.push_back(h.mBodyID);
    }
    if (vus.empty()) return r;
    r.la = true;
    for (auto id : vus) {
        AABox w = bi.GetShape(id)->GetWorldSpaceBounds(bi.GetCenterOfMassTransform(id), Vec3::sOne());
        Vec3 m = w.GetCenter(), e = w.GetExtent(), dir = D / L;
        float s = std::clamp((m - A).Dot(dir), 0.f, L), mieux = 1e9f;
        Vec3 q = A + dir * s, cote = dir.Cross(Vec3::sAxisY()).NormalizedOr(Vec3::sAxisX());
        float large = std::fabs(cote.GetX()) * e.GetX() + std::fabs(cote.GetZ()) * e.GetZ();
        Vec3 bords[3] = {Vec3(q.GetX(), w.mMax.GetY(), q.GetZ()), q + cote * ((m - q).Dot(cote) + large), q + cote * ((m - q).Dot(cote) - large)};
        for (auto& p : bords) mieux = std::min(mieux, (p - A).Length() + (A + D - p).Length() - L);
        r.detour = std::max(r.detour, std::max(mieux, 0.f));
    }
    return r;
}

// Les grands pans : ceux qui renvoient un écho.
std::vector<Paroi> Simulation::parois() const {
    std::vector<Paroi> r;
    auto& bi = in_->monde.GetBodyInterfaceNoLock();
    for (size_t c = 0; c < in_->corps.size() && r.size() < 24; ++c) {
        auto forme = bi.GetShape(in_->corps[c]);
        AABox b = forme->GetLocalBounds(); Vec3 e = b.GetExtent();
        if (e.ReduceMax() < .2f) continue;
        RMat44 m = bi.GetCenterOfMassTransform(in_->corps[c]);
        float masse = masseCorps(int(c)), plein = masse / (8 * e.GetX() * e.GetY() * e.GetZ());
        for (int k = 0; k < 3; ++k) {
            int i = (k + 1) % 3, j = (k + 2) % 3;
            if (4 * e[i] * e[j] < .15f) continue;
            for (float s : {-1.f, 1.f}) {
                Vec3 n = Vec3::sZero(), u = n, w = n; n.SetComponent(k, s); u.SetComponent(i, 1); w.SetComponent(j, 1);
                r.push_back({v(Vec3(m * RVec3(b.GetCenter() + n * e[k]))), v(m.Multiply3x3(u)), v(m.Multiply3x3(w)), v(m.Multiply3x3(n)), e[i], e[j], plein * 2 * e[k]});
            }
        }
    }
    return r;
}
}  // namespace sm
