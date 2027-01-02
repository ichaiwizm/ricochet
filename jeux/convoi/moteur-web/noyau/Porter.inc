// Les morceaux qui se touchent entre deux corps : point, et vers où est l'autre.
struct Touchent { int a, b; Vec3 p, n; float haut; };
static std::vector<Touchent> contacts(const auto& in, int c, int d) {
    auto& bi = in.monde.GetBodyInterfaceNoLock(); const BodyID a = in.corps[c], b = in.corps[d];
    CollideShapeSettings r; r.mMaxSeparationDistance = .004f;
    AllHitCollisionCollector<CollideShapeCollector> k;
    CollisionDispatch::sCollideShapeVsShape(bi.GetShape(a), bi.GetShape(b), Vec3::sReplicate(1), Vec3::sReplicate(1), bi.GetCenterOfMassTransform(a).ToMat44(), bi.GetCenterOfMassTransform(b).ToMat44(), {}, {}, r, k);
    std::vector<Touchent> l;
    auto feuillage = [&](BodyID i, SubShapeID s) { return reinterpret_cast<const Matiere*>(bi.GetShape(i)->GetSubShapeUserData(s))->feuille > 0; };  // il ne porte rien
    for (auto& h : k.mHits) if (!feuillage(a, h.mSubShapeID1) && !feuillage(b, h.mSubShapeID2)) l.push_back({in.grain(c, h.mSubShapeID1), in.grain(d, h.mSubShapeID2), h.mContactPointOn1, h.mPenetrationAxis.NormalizedOr(Vec3::sAxisY()), 0});
    for (auto& t : l) t.haut = t.n.GetY();
    std::sort(l.begin(), l.end(), [](auto& x, auto& y) { return std::tuple(x.a, x.b, x.p.GetX(), x.p.GetZ()) < std::tuple(y.a, y.b, y.p.GetX(), y.p.GetZ()); });
    return l;
}

// Dans Simulation.cpp. Un assemblage immobile porte son poids et ce qu'on pose dessus ; un lien trop chargé cède.
// why: les liens ne savaient céder qu'à un choc. Une tour privée d'un pied, un toit sans ses poteaux restaient en l'air.
// Rien ne se calcule tant que rien ne change : seul un assemblage qui a perdu un lien ou qui porte autre chose que lui-même est repris, une fois.
struct Simulation::Portee {
    static constexpr double RYTHME = 1 / 120.;   // s entre deux calculs
    static constexpr size_t PART = 20000;        // produits de blocs par calcul : les petits restes passent à plusieurs, un grand objet seul
    static constexpr float IMMOBILE = .15f;      // m/s
    struct Etude { Charpente c; uint64_t nom; std::vector<int> corps; };
    std::vector<Etude> file;
    std::set<uint64_t> sures;                    // déjà vérifiés tels quels
    // Ce qui ne dépend que de la forme : où tient chaque lien, et ce qui se touche sans lien dans un même corps.
    struct Attache { Vec3 n; float bras, face; bool fait = false; }; std::vector<Attache> attaches;
    struct Pose { int a, b; Vec3 p, n; double k; }; struct Poses { std::vector<Pose> l; size_t vus = 0; bool fini = false; }; std::map<uint64_t, Poses> poses;  // vus : les morceaux dont on a déjà fait le tour
    // why: chaque assemblage relisait tous les liens de la scène pour y trouver les siens ; un champ de bataille de cinquante objets y passait le huitième de son calcul.
    std::vector<int> debuts, siens; std::vector<int> rang; size_t nLiens = 0;  // les liens de chaque morceau, rangés ; rang : le nœud de chaque morceau, le temps d'un assemblage
    void ranger(const auto& liens, size_t grains) {
        if (nLiens == liens.size() && debuts.size() == grains + 1) return;
        nLiens = liens.size(); debuts.assign(grains + 1, 0); siens.resize(2 * nLiens);
        for (auto& l : liens) ++debuts[l.a], ++debuts[l.b];
        int n = 0; for (int& d : debuts) d = n += d;
        for (size_t i = nLiens; i-- > 0;) siens[--debuts[liens[i].a]] = siens[--debuts[liens[i].b]] = int(i);
    }
    void desGrains(const std::vector<int>& grains, std::vector<int>& l) const {
        l.clear(); for (int g : grains) l.insert(l.end(), siens.begin() + debuts[g], siens.begin() + debuts[g + 1]);
        std::sort(l.begin(), l.end()); l.erase(std::unique(l.begin(), l.end()), l.end());
    }
    std::map<int, std::pair<float, size_t>> poids;  // par corps, le temps d'un examen : ce qu'il pèse avec ce qu'il porte, et ses points d'appui
    // why: tant que quelque chose bouge, chaque examen redemandait comment se touchent des corps qui n'avaient pas bougé l'un par rapport à l'autre : un sac de pommes posé sur la banquette d'un camion au ralenti coûtait plusieurs fois le camion.
    // En route, l'examen ne regarde déjà qu'à deux centimètres près : un contact y sert tant que le plus petit des deux n'a pas glissé de GLISSE. À l'arrêt, tout est redemandé.
    static constexpr float GLISSE = .0001f;      // m
    struct Touche {
        ShapeRefC a, b; RMat44 ma, mb; std::vector<Touchent> l, ici; int examen = 0;
        bool vaut(const RMat44& na, const RMat44& nb, float jeu) const {
            if (na == ma && nb == mb) return true;
            if (jeu <= 0) return false;
            const float ra = a->GetLocalBounds().GetExtent().Length(), rb = b->GetLocalBounds().GetExtent().Length(); const bool petit = ra <= rb;
            const RMat44 avant = petit ? mb.InversedRotationTranslation() * ma : ma.InversedRotationTranslation() * mb, apres = petit ? nb.InversedRotationTranslation() * na : na.InversedRotationTranslation() * nb;
            const float tourne = 2 * (avant.GetQuaternion().Conjugated() * apres.GetQuaternion()).GetXYZ().Length();
            return Vec3(apres.GetTranslation() - avant.GetTranslation()).Length() + tourne * std::min(ra, rb) < jeu;
        }
    };
    std::map<std::pair<BodyID, BodyID>, Touche> touches, autres; int examen = 0; float jeu = 0; bool examine = false;  // autres : demandés hors de l'examen, à une heure qui ne doit rien changer à la suite
    // why: juste après l'explosion d'un camion, un seul examen redemandait des milliers de contacts et tenait l'image à lui seul. L'heure passée, il s'arrête et reprend à l'image suivante ; rien n'a bougé, ce qui est déjà su resert tel quel.
    std::function<bool()> tard; int neufs = 0; bool remis = false;
    bool suspendu = false;                       // l'examen s'est arrêté à son plafond : il reprend là si rien n'a changé
    bool arreter(int poids = 1) { if (remis || !examine || !tard) return remis; const bool un = neufs > 0; neufs += poids; return remis = un && tard(); }  // au moins un calcul par reprise ; poids : deux corps qui se touchent coûtent huit fois deux morceaux
    enum class Etape { RIEN, EXAMEN, CALCUL } etape = Etape::RIEN; std::vector<Etude> neuve; std::vector<char> fait, touche; size_t ici = 0, travail = 0; bool un = false;  // l'examen en cours
    const std::vector<Touchent>& contacts(const auto& in, int c, int d) {
        auto& bi = in.monde.GetBodyInterfaceNoLock(); const BodyID a = in.corps[c], b = in.corps[d];
        auto& t = (examine ? touches : autres)[{a, b}]; const ShapeRefC sa = bi.GetShape(a), sb = bi.GetShape(b); const RMat44 ma = bi.GetCenterOfMassTransform(a), mb = bi.GetCenterOfMassTransform(b);
        t.examen = examen;
        if (t.a != sa || t.b != sb || !t.vaut(ma, mb, examine ? jeu : 0)) {
            if (arreter(8)) { static const std::vector<Touchent> aucun; return aucun; }
            t = {sa, sb, ma, mb, sm::contacts(in, c, d), {}, examen}; return t.l;
        }
        if (ma == t.ma) return t.l;
        const RMat44 suit = ma * t.ma.InversedRotationTranslation(); t.ici = t.l;
        for (auto& x : t.ici) { x.p = Vec3(suit * RVec3(x.p)); x.haut = suit.Multiply3x3(x.n).GetY(); }
        return t.ici;
    }
    // why: un corps secoué par un moteur passe le seuil vingt fois par seconde dans un sens et dans l'autre ; chaque passage faisait réexaminer tout ce qui l'entoure, et un camion au ralenti avec son passager y laissait le tiers de son calcul. Il n'est donc posé qu'une fois resté calme un quart de seconde ; une pièce neuve, qui n'a pas encore bougé, l'est tout de suite.
    static constexpr double CALME = .25;         // s
    std::map<BodyID, double> agites;             // l'heure du dernier passage au-dessus du seuil, tant qu'elle compte
    bool pose(BodyID id) const { return !agites.count(id); }
    uint64_t vu = 0;
    double suivant = 0;
    bool bougeait = false;                       // au dernier examen, quelque chose bougeait encore
};
static uint64_t meler(uint64_t h, uint64_t x) { return (h ^ (x + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2))) * 0xff51afd7ed558ccdull; }

// Ce que la matière supporte avant de s'ouvrir, sur la section de ce lien, N. Il casse, comme dans un choc, quand il porte l'énergie qui le rompt : tendu, un ressort en garde F²/2k ; jamais au-delà de la résistance de la matière.
float Simulation::porteDuLien(const LienVif& l, double* raideur, double* presse) const {
    double E = 1e30, dur = 1e30, tranche = 1e30, fort = 0;
    for (int g : {l.a, l.b}) {
        auto& G = grains_[g]; auto& A = *exemplaires_[G.exemplaire].actif; auto& m = A.matieres[G.matiere];
        const Vec3 f = v(A.pieces[G.piece].fil), n = v(l.normale); const double k = f.Length() * n.Length(), c = k > .5f ? std::pow(f.Dot(n) / k, 2) : 1;
        E = std::min(E, m.fil > 0 && m.moduleSon > m.rigidite ? m.rigidite * (1 - c) + m.moduleSon * c : double(m.rigidite));  // le bois est raide dans son fil
        tranche = std::min(tranche, double(m.rigidite)); dur = std::min(dur, double(m.resistance)); fort = std::max(fort, double(m.resistance));
    }
    const double S = std::max(1e-12, double(l.aire));
    const Vec3 d = v(grains_[l.a].centre) - v(grains_[l.b].centre);
    double k = E * S / std::max(1e-4, double(d.Length())); const double net = std::sqrt(2 * k * tenue(l));
    if (l.energie > 0) k = 1 / (1 / k + 1 / (tranche * std::sqrt(S)));  // un clou s'enfonce dans ce qu'il traverse
    if (raideur) *raideur = k;
    if (presse) *presse = E / std::max(1e-4, double(d.Length()));
    if (l.energie > 0) dur = fort;  // la section est celle du clou, du boulon ou de la soudure : le plus tendre des deux morceaux n'en est pas fait
    // Du bois d'un seul tenant : ses fibres portent jusqu'à leur limite en flexion, moins ce que le feu a pris et ce que la lame a ouvert.
    double fibre = 1e30, ouvert = 0;
    for (int g : {l.a, l.b}) {
        fibre = std::min(fibre, double(exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].flexion) * (size_t(g) < in_->solidite.size() ? std::max(in_->solidite[g], .01f) : 1));
        if (size_t(g) < in_->entames.size()) ouvert = std::max(ouvert, double(in_->entames[g]) / std::pow(grains_[g].volume, 2 / 3.));
    }
    if (l.energie <= 0 && fibre > 0) return float(S * fibre * std::max(.02, 1 - ouvert));
    return float(l.energie > 0 ? S * dur : std::min(S * dur, net));
}

// Les corps tout près de celui-ci.
static std::vector<int> pres(const auto& in, int c) {
    struct L final : CollideShapeBodyCollector { std::vector<BodyID> ids; void AddHit(const BodyID& id) override { ids.push_back(id); } } k;
    AABox b = in.monde.GetBodyInterfaceNoLock().GetTransformedShape(in.corps[c]).GetWorldSpaceBounds(); b.ExpandBy(Vec3::sReplicate(.004f));
    in.monde.GetBroadPhaseQuery().CollideAABox(b, k);
    std::vector<int> l; for (auto id : k.ids) if (int d = in.rang(id); d >= 0 && d != c) l.push_back(d);
    std::sort(l.begin(), l.end()); return l;
}

// Où il touche le sol : le bas de chaque morceau, enfoncé ou à un centimètre du plus bas.
std::vector<std::pair<int, V3>> Simulation::auSol(const std::vector<int>& corps) const {
    float bas = 1e9f; std::vector<std::pair<int, V3>> tous, l;
    auto noter = [&](int g, Vec3 q) { if (q.GetY() < .06f) { bas = std::min(bas, q.GetY()); tous.push_back({g, v(q)}); } };
    for (int c : corps) {
        const RMat44 m = in_->bi().GetWorldTransform(in_->corps[c]);
        for (int g : in_->membres[c]) if (!feuillage(g)) {
            auto& b = in_->bouts[g]; if (b.rond.rayon <= 0) { for (auto& p : b.points) noter(g, Vec3(m * RVec3(p))); continue; }
            // Une roue touche par le bas de sa bande, là où aucun de ses points n'est peut-être.
            const Vec3 o = Vec3(m * RVec3(b.centre)), x = m.Multiply3x3(v(b.rond.axe)).Normalized(), d = (-Vec3::sAxisY() + x * x.GetY()).NormalizedOr(Vec3::sZero());
            for (float k : {-.5f, .5f}) noter(g, o + d * b.rond.rayon + x * (k * b.rond.largeur));
        }
    }
    for (size_t i = 0; i < tous.size();) {
        size_t j = i; const std::pair<int, V3>* coin[4] = {};
        for (; j < tous.size() && tous[j].first == tous[i].first; ++j) if (tous[j].second[1] < std::max(0.f, bas) + .01f) for (int k = 0; k < 4; ++k) {
            auto cote = [&](const V3& p) { return (k & 1 ? p[0] : -p[0]) + (k & 2 ? p[2] : -p[2]); };
            if (!coin[k] || cote(tous[j].second) > cote(coin[k]->second)) coin[k] = &tous[j];
        }
        for (int k = 0; k < 4; ++k) if (coin[k] && std::find(coin, coin + k, coin[k]) == coin + k) l.push_back(*coin[k]);
        i = j;
    }
    return l;
}
// Son poids et celui de tout ce qui repose dessus, N ; `sous` : par combien de points il est porté.
float Simulation::pese(int c, size_t& sous) const {
    auto& P = *portee_; auto [i, neuf] = P.poids.try_emplace(c, masseCorps(c) * g_, 0);  // deux corps l'un sur l'autre en rond : chacun ne compte alors que lui-même
    if (!neuf) { sous = i->second.second; return i->second.first; }
    sous = auSol({c}).size(); float f = i->second.first; std::vector<int> dessus;
    for (int d : pres(*in_, c)) {
        bool porte = false; for (auto& t : P.contacts(*in_, c, d)) { if (t.haut < -.5f) ++sous; porte |= t.haut > .5f; }
        if (porte) dessus.push_back(d);
    }
    i->second.second = sous;
    for (int d : dessus) { size_t n = 0, ici = 0; const float p = pese(d, n); for (auto& t : P.contacts(*in_, d, c)) ici += t.haut < -.5f; if (n) f += p * float(ici) / float(n); }
    i->second.first = f; return f;
}

bool Simulation::immobile(int c) const {
    const Body* b = in_->monde.GetBodyLockInterfaceNoLock().TryGetBody(in_->corps[c]);
    return !b || b->GetLinearVelocity().Length() + b->GetAngularVelocity().Length() * .5f * in_->taille(*b).Length() <= Portee::IMMOBILE;
}

// L'assemblage auquel ce corps appartient, tel qu'il est posé. Faux s'il bouge, s'il est tenu en main ou s'il n'a rien à vérifier ; `tout` : même intact et sans charge.
bool Simulation::dresser(int depart, Charpente& c, std::vector<int>& corps, uint64_t& nom, bool tout) const {
    auto& bi = in_->bi(); auto& P = *portee_;
    corps = meca_->ensemble(depart); if (corps.empty()) corps = {depart}; std::sort(corps.begin(), corps.end());
    if (!tout) for (int k : corps) if (!immobile(k) || !P.pose(in_->corps[k])) return false;
    std::vector<int> grains, liens, touchent; std::vector<char> dedans(in_->corps.size(), 0);
    auto& rang = P.rang; if (rang.size() != grains_.size()) rang.assign(grains_.size(), -1);
    struct Rendre { std::vector<int>&r, &g; ~Rendre() { for (int i : g) r[i] = -1; } } rendre{rang, grains};
    for (int k : corps) {
        if (tenu() && in_->corpsDe[tenu_.grain] == k && !plante(tenu_.grain)) return false;
        dedans[k] = 1; for (int g : in_->membres[k]) grains.push_back(g);
    }
    std::sort(grains.begin(), grains.end());
    nom = grains.size();
    std::vector<int> toiles; P.ranger(liens_, grains_.size());
    for (int g : grains) {
        if (grains_[g].segment()) return false;  // un vivant se tient par ses muscles
        if (grains_[g].molle) { toiles.push_back(g); nom = meler(nom, uint64_t(g)); continue; }
        rang[g] = int(c.noeuds.size()); const Vec3 p = in_->position(g);
        c.noeuds.push_back({{p.GetX(), p.GetY(), p.GetZ()}, {0, -double(grains_[g].masse) * g_, 0}}); nom = meler(nom, uint64_t(g));
    }
    // Une toile ne porte rien et ne plie pas comme une planche : elle pend, et pèse sur la pièce raide la plus proche qui la tient.
    if (!toiles.empty()) {
        std::vector<std::pair<int, int>> bords; P.desGrains(toiles, touchent); for (int i : touchent) if (auto& l = liens_[i]; !l.rompu && in_->corpsDe[l.a] == in_->corpsDe[l.b] && in_->corpsDe[l.a] >= 0 && dedans[in_->corpsDe[l.a]] && (grains_[l.a].molle || grains_[l.b].molle)) bords.push_back({l.a, l.b});
        for (bool encore = true; encore;) {
            encore = false; std::vector<std::pair<int, int>> pris;
            for (auto [a, b] : bords) for (auto [x, y] : {std::pair(a, b), std::pair(b, a)}) if (rang[x] >= 0 && rang[y] < 0 && grains_[y].molle) pris.push_back({y, rang[x]});
            for (auto [g, k] : pris) if (rang[g] < 0) {
                rang[g] = k; encore = true; auto& N = c.noeuds[k]; const Vec3 p = in_->position(g); const double w = double(grains_[g].masse) * g_;
                N.f[1] -= w; N.m[0] += w * (p.GetZ() - N.p[2]); N.m[2] -= w * (p.GetX() - N.p[0]);
            }
        }
        for (int g : toiles) if (rang[g] < 0) return false;  // rien de raide ne la tient : elle est posée
    }
    bool perdu = false;
    P.desGrains(grains, touchent);
    for (int i : touchent) { auto& l = liens_[i];
        if (l.rompu || in_->corpsDe[l.a] != in_->corpsDe[l.b]) perdu = true; else if (!grains_[l.a].molle && !grains_[l.b].molle) { liens.push_back(i); nom = meler(nom, uint64_t(i)); }
    }
    if (liens.empty()) return false;
    auto raideur = [&](int g) { return double(exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere].rigidite); };
    auto raide = [&](int g) { return raideur(g) * std::cbrt(std::max(1e-9f, grains_[g].volume)); };
    const auto sol = auSol(corps);
    // why: une arme en l'air dans ses mains était jugée comme posée sur ce qui touchait le soldat ; le lacet de sa crosse, seul contre sa veste, portait tout le fusil et cassait.
    if (sol.empty() && meca_->portee(corps)) return false;
    for (auto& [g, p] : sol) c.appuis.push_back({rang[g], {p[0], p[1], p[2]}, raide(g)});
    float charge = 0;
    for (int k : corps) for (int d : pres(*in_, k)) if (!dedans[d]) {
        auto& t = P.contacts(*in_, k, d); if (P.remis) return false; size_t ici = 0, n = 0; float f = 0;
        for (auto& x : t) { if (x.haut < -.5f) c.appuis.push_back({rang[x.a], {x.p.GetX(), x.p.GetY(), x.p.GetZ()}, raide(x.a)}); ici += x.haut > .5f; }
        if (!ici) continue;
        f = pese(d, n); if (P.remis) return false; if (!n) continue;
        charge += f * float(ici) / float(std::max(n, ici));
        for (auto& x : t) if (x.haut > .5f) { auto& N = c.noeuds[rang[x.a]]; const double w = f / double(std::max(n, ici)); N.f[1] -= w; N.m[0] += w * (x.p.GetZ() - N.p[2]); N.m[2] -= w * (x.p.GetX() - N.p[0]); }
    }
    // Un feuillage tassé rend ce qu'il pousse ; si rien d'autre ne porte, c'est lui l'appui.
    for (const bool seul = c.appuis.empty(); auto& t : in_->matelas) if (rang[t.grain] >= 0) {
        if (seul) { c.appuis.push_back({rang[t.grain], {t.ou.GetX(), t.ou.GetY(), t.ou.GetZ()}, double(t.raide)}); continue; }
        auto& N = c.noeuds[rang[t.grain]]; const double pas = 20, f = pas * std::round(t.c->appui() / pas); const Vec3 F = t.c->sens() * float(f), m = (t.ou - Vec3(float(N.p[0]), float(N.p[1]), float(N.p[2]))).Cross(F);
        for (int i = 0; i < 3; ++i) N.f[i] += F[i], N.m[i] += m[i];
        nom = meler(meler(nom, uint64_t(t.grain)), uint64_t(f));
    }
    double poids = 0; for (int k : corps) poids += masseCorps(k) * g_;
    const int part = int(std::lround(50 * charge / std::max(poids, 1e-9)));  // au cinquantième de son propre poids
    const double fin = P.bougeait ? 50 : 1000;  // en route, à deux centimètres près ; arrêté, il se juge là où il est, au millimètre : rien ne reste posé sous une charge qu'il ne tient pas
    nom = meler(nom, uint64_t(part)); for (auto& s : c.appuis) for (double x : s.p) nom = meler(nom, uint64_t(std::lround(fin * x)));  // penché ou posé ailleurs, il porte autrement
    perdu |= charger(corps, rang, c, nom);
    if (c.appuis.empty() || (!tout && !perdu && part == 0)) return false;
    if (!tout && (P.sures.count(nom) || std::any_of(P.file.begin(), P.file.end(), [&](auto& e) { return e.nom == nom; }))) return true;  // déjà fait, ou en cours

    // Où deux morceaux se touchent, et dans quel sens, au repos dans l'objet.
    auto boite = [&](int g) { AABox b; for (auto& q : in_->bouts[g].points) b.Encapsulate(q); return b; };
    auto toucher = [&](int a, int b, float jeu, Vec3& p, Vec3& n) {
        auto &A = in_->bouts[a], &B = in_->bouts[b]; CollideShapeSettings r; r.mMaxSeparationDistance = jeu; ClosestHitCollisionCollector<CollideShapeCollector> h;
        CollisionDispatch::sCollideShapeVsShape(A.coque, B.coque, Vec3::sOne(), Vec3::sOne(), Mat44::sTranslation(A.centre), Mat44::sTranslation(B.centre), {}, {}, r, h);
        if (h.HadHit()) { p = h.mHit.mContactPointOn1; n = h.mHit.mPenetrationAxis.NormalizedOr(n); }
        return h.HadHit();
    };
    if (P.attaches.size() < liens_.size()) P.attaches.resize(liens_.size());
    std::set<std::pair<int, int>> lies;
    for (int i : liens) {
        auto& l = liens_[i]; auto& t = P.attaches[i]; const Vec3 vers = in_->position(l.b) - in_->position(l.a); lies.insert(std::minmax(l.a, l.b));
        const RMat44 m = bi.GetWorldTransform(in_->corps[in_->corpsDe[l.a]]);
        if (!t.fait) {
            if (l.energie > 0 && P.arreter()) return false;
            t.fait = true; t.n = v(l.normale).NormalizedOr(m.Multiply3x3Transposed(vers).NormalizedOr(Vec3::sAxisY())); t.bras = std::sqrt(l.aire); t.face = 0;
            if (l.energie > 0) {  // cloué ou boulonné : ce qui plie, c'est toute la surface où les deux morceaux se touchent
                const AABox a = boite(l.a), b = boite(l.b); float e[3]; for (int k = 0; k < 3; ++k) e[k] = std::max(0.f, std::min(a.mMax[k], b.mMax[k]) - std::max(a.mMin[k], b.mMin[k]));
                std::sort(e, e + 3); t.bras = std::max(t.bras, e[1]); t.face = std::max(l.aire, e[1] * e[2]); Vec3 p; toucher(l.a, l.b, .1f, p, t.n);
            }
        }
        Vec3 n = m.Multiply3x3(t.n); if (n.Dot(vers) < 0) n = -n;
        const Vec3 p = Vec3(m * RVec3(v(l.centre))); double k, presse; const double tient = porteDuLien(l, &k, &presse);
        c.liens.push_back({rang[l.a], rang[l.b], i, {p.GetX(), p.GetY(), p.GetZ()}, {n.GetX(), n.GetY(), n.GetZ()}, k, tient, t.bras, l.energie, presse * t.face});
    }
    // Ce qui se touche sans être attaché porte aussi : un couvercle dans son col, une planche sur sa poutre, deux moitiés l'une sur l'autre.
    for (int k : corps) if (in_->membres[k].size() > 1) {
        uint64_t cle = 1; for (int g : in_->membres[k]) cle = meler(cle, uint64_t(g));
        auto i = P.poses.try_emplace(cle).first;
        auto& deja = i->second;
        if (!deja.fini) {
            struct Boite { AABox b; int g; }; std::vector<Boite> t; for (int g : in_->membres[k]) if (!grains_[g].molle) { AABox b = boite(g); b.ExpandBy(Vec3::sReplicate(.00025f)); t.push_back({b, g}); }
            std::sort(t.begin(), t.end(), [](auto& a, auto& b) { return std::pair(a.b.mMin.GetX(), a.g) < std::pair(b.b.mMin.GetX(), b.g); });
            for (size_t& a = deja.vus; a < t.size(); ++a) { if (P.arreter()) return false; for (size_t b = a + 1; b < t.size() && t[b].b.mMin.GetX() <= t[a].b.mMax.GetX(); ++b) {
                Vec3 p, n = Vec3::sAxisY(); if (!t[a].b.Overlaps(t[b].b) || lies.count(std::minmax(t[a].g, t[b].g)) || !toucher(t[a].g, t[b].g, .0005f, p, n)) continue;
                const Vec3 e = Vec3::sMin(t[a].b.mMax, t[b].b.mMax) - Vec3::sMax(t[a].b.mMin, t[b].b.mMin);
                const float face = std::max({e.GetX() * e.GetY(), e.GetY() * e.GetZ(), e.GetZ() * e.GetX()});
                deja.l.push_back({t[a].g, t[b].g, p, n, std::min(raideur(t[a].g), raideur(t[b].g)) * face / std::max(1e-3f, (in_->bouts[t[b].g].centre - in_->bouts[t[a].g].centre).Length())});
            } }
            deja.fini = true;
        }
        const RMat44 m = bi.GetWorldTransform(in_->corps[k]);
        for (auto& x : deja.l) { const Vec3 p = Vec3(m * RVec3(x.p)), n = m.Multiply3x3(x.n); c.liens.push_back({rang[x.a], rang[x.b], -1, {p.GetX(), p.GetY(), p.GetZ()}, {n.GetX(), n.GetY(), n.GetZ()}, 0, 0, 0, 0, x.k}); c.liens.back().appuie = c.liens.back().pose = true; }
    }
    meca_->chaque([&](const Liaison& j, int a, int b) {
        if (in_->corpsDe[a] < 0 || in_->corpsDe[b] < 0 || rang[a] < 0 || rang[b] < 0) return;
        const RMat44 m = bi.GetWorldTransform(in_->corps[in_->corpsDe[a]]); const Vec3 p = Vec3(m * RVec3(v(j.lieu))), x = m.Multiply3x3(v(j.axe)).NormalizedOr(Vec3::sAxisY());
        auto axe = [&](int a, int b, Vec3 p) { c.liens.push_back({rang[a], rang[b], -1, {p.GetX(), p.GetY(), p.GetZ()}, {x.GetX(), x.GetY(), x.GetZ()}, 1e8, 0, 0, 0, j.genre == Genre::Rotule ? 0 : 1e6}); };
        axe(a, b, p);
        // Une porte a plusieurs gonds et une seule charnière dans sa fiche : chaque nœud enfilé sur le même axe porte sa part, et l'arrête avec les autres.
        if (j.genre == Genre::Charniere) for (int i : touchent) { auto& l = liens_[i];  // why: relire les liens de tout le niveau pour chaque charnière prenait la moitié du calcul après l'explosion d'un camion
            const int A = in_->corpsDe[a], B = in_->corpsDe[b], u = in_->corpsDe[l.a], w = in_->corpsDe[l.b];
            if (!l.rompu || std::minmax(u, w) != std::minmax(A, B) || std::minmax(l.a, l.b) == std::minmax(a, b)) continue;
            const Vec3 d = v(l.centre) - v(j.lieu), e = v(j.axe).NormalizedOr(Vec3::sAxisY());
            if ((d - e * d.Dot(e)).Length() < BOULON) axe(u == A ? l.a : l.b, u == A ? l.b : l.a, Vec3(m * RVec3(v(l.centre))));
        }
    });
    return true;
}

// Tout vient de s'endormir : il reste à juger ce qui s'est posé tout à la fin, sans quoi un assemblage finit de travers et trop chargé.
bool Simulation::calcule() const { return !portee_->file.empty() || (g_ > 0 && portee_->bougeait && !in_->monde.GetNumActiveBodies(EBodyType::RigidBody)); }
void Simulation::oublierCharges() { portee_ = std::make_unique<Portee>(); }

// Faux : l'heure est passée ; tout attend, et l'examen reprend où il en est.
bool Simulation::porter() {
    auto& P = *portee_; using E = Portee::Etape;
    if (P.etape == E::RIEN) {
        if (g_ <= 0 || tete_ < P.suivant) return true;
        // why: pendant qu'un camion soufflé retombait, chaque examen, cent vingt fois par seconde, redemandait comment se touchent tous ses débris en route, pour ne presque rien y trouver de posé : le cinquième du calcul. Quinze par seconde suffisent à voir céder ce qui se pose.
        P.suivant = tete_ + (menage_.large || (meca_->epave && in_->vole()) ? 8 : 1) * Portee::RYTHME;
        // Une forme : qui tient à qui, et qui est immobile.
        uint64_t h = in_->corps.size(); size_t rompus = 0;
        for (int c : in_->corpsDe) h = meler(h, uint64_t(int64_t(c)));
        for (auto& l : liens_) rompus += l.rompu;
        h = meler(h, rompus);
        // why: une tour endormie 0,22 s après son dernier tremblement n'était plus jamais jugée, et restait en l'air sous trois fois ce qu'elle porte. Quand tout dort, tout est posé.
        const bool dort = !in_->monde.GetNumActiveBodies(EBodyType::RigidBody);
        for (size_t c = 0; c < in_->corps.size(); ++c) {
            // Un vivant pèse en entier là où il est, et ses mains n'arrêtent pas de bouger : son bassin seul dit s'il s'est posé.
            const auto& k = in_->membres[c]; if (!k.empty()) { const int g = exemplaires_[grains_[k.front()].exemplaire].premierGrain; if (grains_[g].segment() && in_->corpsDe[g] != int(c)) continue; }
            const BodyID id = in_->corps[c]; if (!immobile(int(c))) P.agites[id] = tete_; else if (auto a = P.agites.find(id); a != P.agites.end() && (dort || tete_ - a->second > Portee::CALME)) P.agites.erase(a);
            h = meler(h, P.pose(id));
        }
        P.bougeait = !dort; h = meler(meler(h, P.bougeait), autour());
        if (std::exchange(P.suspendu, false)) {
            if (h == P.vu) P.etape = E::EXAMEN;
            else for (auto& n : P.neuve) for (auto& x : P.file) if (x.nom == n.nom) x.c = std::move(n.c);  // ce qui était commencé attendra le nouvel examen
        }
        if (P.etape == E::RIEN) {
        P.etape = h != P.vu ? E::EXAMEN : E::CALCUL; P.ici = P.travail = 0; P.un = false; P.touche.assign(in_->corps.size(), 0);
        if (h != P.vu) { P.vu = h; ++P.examen; P.autres.clear(); P.jeu = P.bougeait ? (menage_.large || meca_->epave ? 10 : 1) * Portee::GLISSE : 0; P.neuve.clear(); P.fait.assign(in_->corps.size(), 0); if (P.poses.size() > 200) P.poses.clear(); }
        }
    }
    if (P.etape == E::EXAMEN) {
        P.poids.clear(); P.neufs = 0; P.examine = true;
        // why: l'explosion d'un camion posait trois cents débris à la fois, et chercher d'un coup comment tous se touchent prenait la moitié des images de 300 à 550 ms. Un camion rendu vrai par une balle faisait pareil avec ses quinze cents boulons. Dans un niveau dit, on n'en cherche que quelques-uns à la fois ; ce qui est trouvé reste su, et l'examen suivant reprend là.
        const int plafond = menage_.large ? 400 : 1 << 30; P.tard = [this, plafond, &P] { return P.neufs > plafond || tard(); };
        for (size_t& c = P.ici; c < in_->corps.size(); ++c) if (!P.fait[c] && in_->membres[c].size() > 1) {
            Portee::Etude e; const bool a = dresser(int(c), e.c, e.corps, e.nom, false);
            if (std::exchange(P.remis, false)) {
                P.examine = false; if (P.neufs <= plafond) return false;
                P.suspendu = true; P.etape = E::RIEN; return true;
            }
            for (int k : e.corps) P.fait[k] = 1;
            if (!a || P.sures.count(e.nom)) continue;
            auto i = std::find_if(P.file.begin(), P.file.end(), [&](auto& x) { return x.nom == e.nom; });  // celui-là n'a pas changé : son calcul continue
            P.neuve.push_back(i == P.file.end() ? std::move(e) : Portee::Etude{std::move(i->c), e.nom, e.corps});
        }
        P.file = std::exchange(P.neuve, {});
        std::erase_if(P.touches, [&](auto& x) { return x.second.examen != P.examen; }); P.examine = false;
        std::stable_sort(P.file.begin(), P.file.end(), [](auto& a, auto& b) { return a.c.noeuds.size() > b.c.noeuds.size(); });
        P.etape = E::CALCUL; P.ici = 0;
    }
    for (; P.ici < P.file.size() && P.travail < Portee::PART; ++P.ici) {
        if (tard()) return false;
        auto& e = P.file[P.ici]; std::vector<int> cedent; const bool fini = e.c.avancer(cedent); P.travail += e.c.travail + 1;
        if (!fini) continue;
        for (int i : cedent) { const int k = e.c.liens[i].lien; liens_[k].rompu = true; cedes_.push_back(k); P.touche[in_->corpsDe[liens_[k].a]] = 1; P.un = true; }
        if (cedent.empty()) P.sures.insert(e.nom);
        e.nom = 0;
    }
    P.etape = E::RIEN;
    std::erase_if(P.file, [](auto& e) { return e.nom == 0; });
    if (!P.un) return true;
    P.bougeait = true;  // un lien cède sans que rien ne parte : ses voisins ont repris sa charge, à rejuger avant de dire que tout est au repos
    regrouper(P.touche);
    bruitDeCasse(std::exchange(cedes_, {}));
    return true;
}

// Combien de fois son propre poids cet objet porterait, posé là, avant qu'un lien ne cède.
float Simulation::marge(int grain, int* lien, double* msCalcul) const {
    float bas = 0, haut = 1e4f; Charpente c; std::vector<int> corps; uint64_t nom = 0; portee_->poids.clear();
    if (in_->corpsDe[grain] < 0 || !dresser(in_->corpsDe[grain], c, corps, nom, true)) return -1;
    for (int k = 0; k < 22; ++k) {
        const float f = k == 0 ? 1 : bas == 0 && haut < 1 ? haut / 4 : haut > 9e3f ? bas * 4 : std::sqrt(std::max(bas, haut * .01f) * haut);
        if (f > 5e3f || f < 1e-4f) break;
        Charpente q = c; for (auto& n : q.noeuds) for (int i = 0; i < 3; ++i) n.f[i] *= f, n.m[i] *= f;
        std::vector<int> cedent; auto t = std::chrono::steady_clock::now(); while (!q.avancer(cedent)) {}
        if (q.bascule) return -2;
        if (k == 0 && msCalcul) *msCalcul = ms(t) / q.tours;
        if (cedent.empty()) bas = f; else { haut = f; if (lien) *lien = q.liens[cedent[0]].lien; }
        if (bas > 0 && haut / bas < 1.03f) break;
    }
    return bas;
}
