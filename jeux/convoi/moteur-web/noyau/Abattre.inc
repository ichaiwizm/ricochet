// Abattre : ce que les balles et les éclats mangent d'un tronc, où il se sépare, et comment ce qui n'a plus de racines tombe. Inclus dans Simulation.cpp.
// why: une balle poussait le bois sans jamais en ôter, une charge au pied ne rompait que ce qu'elle secouait, et un tronc sans racine s'endormait debout sur sa coupe.
namespace {
constexpr float ECLATE = 2e5f;           // J/m² reçus de face pour mettre une section de bois en éclats : vingt fois ce que demande une cassure nette (réglé pour qu'une roquette au pied abatte un gros chêne ; une vraie charge posée contre le tronc en demanderait bien plus)
constexpr float DERNIERES = .9f;         // au-delà, les dernières fibres cèdent seules
constexpr float LOIN_FIBRE = .05f;       // m ; à côté d'un trou déjà ouvert, une balle n'effiloche plus que ses bords
constexpr double CHANCELLE_S = 20;       // s ; au-delà, quelque chose le retient : on le laisse
}

// La section du tronc à cette hauteur, au premier coup reçu.
// why: un tronc fait de quartiers se rongeait quartier par quartier ; celui qui cédait repartait en deux moitiés neuves, et trois cents balles ne l'abattaient pas. Tous ceux que le même plan traverse n'ont qu'une section.
template <class In, class Fibre> static auto& rongee(In& in, const std::vector<Simulation::LienVif>& liens, Fibre&& fibre, V3 fil, int g, V3 pp) {
    using R = typename In::Rongee; constexpr int N = R::N; R vieille;
    if (auto s = in.sections.find(g); s != in.sections.end()) {
        auto& r = in.rongees[s->second]; const int c = in.corpsDe[g]; if (std::all_of(r.membres.begin(), r.membres.end(), [&](int m) { return in.corpsDe[m] == c; })) return r;
        vieille = r; for (int m : vieille.membres) in.sections.erase(m); in.rongees.erase(vieille.membres[0]);  // un quartier est parti : le reste se mesure à neuf, et garde ses trous
    }
    auto& r = in.rongees[g]; r = {}; r.membres = {g}; in.sections[g] = g;
    r.axe = v(fil).NormalizedOr(Vec3::sAxisY()); if (r.axe.GetY() < 0) r.axe = -r.axe;
    r.u = r.axe.GetNormalizedPerpendicular(); r.w = r.axe.Cross(r.u);
    auto portee = [&](int m) { float b = 1e9f, t = -1e9f; for (auto& q : in.bouts[m].points) b = std::min(b, q.Dot(r.axe)), t = std::max(t, q.Dot(r.axe)); return std::pair{b, t}; };
    std::tie(r.bas, r.haut) = portee(g); const float t = r.haut - r.bas, h = std::clamp(v(pp).Dot(r.axe), r.bas + .15f * t, r.haut - .15f * t);
    for (size_t k = 0; k < r.membres.size(); ++k) for (auto& l : liens) {
        const int m = r.membres[k]; if (l.rompu || (l.a != m && l.b != m)) continue; const int o = l.a == m ? l.b : l.a;
        if (in.sections.count(o) || in.corpsDe[o] != in.corpsDe[g] || !fibre(o, r.axe)) continue;
        const auto [b, y] = portee(o); if (h - b < .03f || y - h < .03f) continue;
        r.membres.push_back(o); in.sections[o] = g; r.bas = std::max(r.bas, b); r.haut = std::min(r.haut, y);
    }
    std::vector<std::vector<Plan2>> C; float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (int m : r.membres) {
        const auto& pts = in.bouts[m].points; std::vector<Plan2> l; for (size_t a = 0; a < pts.size(); ++a) for (size_t b = a + 1; b < pts.size(); ++b) { const float x = pts[a].Dot(r.axe) - h, y = pts[b].Dot(r.axe) - h; if ((x < 0) == (y < 0)) continue; const Vec3 q = pts[a] + (pts[b] - pts[a]) * (x / (x - y)); l.push_back({q.Dot(r.u), q.Dot(r.w)}); }
        auto K = contour(std::move(l)); if (K.size() < 3) continue;
        for (auto& q : K) x0 = std::min(x0, q.x), x1 = std::max(x1, q.x), y0 = std::min(y0, q.y), y1 = std::max(y1, q.y);
        C.push_back(std::move(K));
    }
    if (C.empty()) return r;
    r.pas = std::max(x1 - x0, y1 - y0) / N; r.x0 = x0; r.y0 = y0; const float a = r.pas * r.pas;
    for (int j = 0; j < N; ++j) for (int k = 0; k < N; ++k) {
        const float x = x0 + (k + .5f) * r.pas, y = y0 + (j + .5f) * r.pas; bool dedans = false;
        for (auto& K : C) { bool ici = true; for (size_t c = 0; c < K.size() && ici; ++c) { const auto &p = K[c], &q = K[(c + 1) % K.size()]; ici = (q.x - p.x) * (y - p.y) - (q.y - p.y) * (x - p.x) >= 0; } if ((dedans = ici)) break; }
        if (!dedans) continue;
        float reste = 1; if (vieille.pas > 0) { const int X = int(std::floor((x - vieille.x0) / vieille.pas)), Y = int(std::floor((y - vieille.y0) / vieille.pas)); if (X >= 0 && Y >= 0 && X < N && Y < N) reste = vieille.reste[Y * N + X]; }
        const Vec3 ou = r.u * x + r.w * y; r.reste[j * N + k] = reste; r.plein += a; r.garde += a * reste; r.milieu += ou * a; r.vide += ou * (a * (1 - reste));
    }
    if (r.plein > 0) r.milieu /= r.plein;
    r.ou = (r.plein - r.garde) * h; r.chemin = vieille.chemin; return r;
}
// Ce morceau est du bois dont les fibres montent avec celles du tronc : ni une racine, ni une branche en travers.
#define FIBRE [&](int o, Vec3 axe) { const auto& a = *exemplaires_[grains_[o].exemplaire].actif; const auto& m = a.matieres[grains_[o].matiere]; return m.flexion > 0 && m.feuille <= 0 && std::fabs(v(a.pieces[grains_[o].piece].fil).NormalizedOr(axe).Dot(axe)) > .8f; }

// Ôte cette case, en tout ou partie ; rend ce qui a été pris, m².
static float prendre(auto& r, int k, float aire) {
    constexpr int N = std::remove_reference_t<decltype(r)>::N; const float c = r.pas * r.pas, a = std::min(aire, r.reste[k] * c); if (a <= 0) return 0;
    r.reste[k] -= a / c; r.garde -= a; r.vide += (r.u * (r.x0 + (k % N + .5f) * r.pas) + r.w * (r.y0 + (k / N + .5f) * r.pas)) * a; return a;
}
// Une balle le traverse de p0 à p1, dans le repère de l'objet : elle rompt les fibres de son chemin, et va plus loin quand d'autres l'ont déjà ouvert.
void Simulation::rongerBalle(int g, V3 p0, V3 p1, float large, float energie) {
    constexpr int N = Interne::Rongee::N; const Matiere& m = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere]; auto& r = rongee(*in_, liens_, FIBRE, exemplaires_[grains_[g].exemplaire].actif->pieces[grains_[g].piece].fil, g, p0); if (r.plein <= 0) return;
    const Vec3 o = v(p0), d = v(p1) - o; float x = o.Dot(r.u) - r.x0, y = o.Dot(r.w) - r.y0, dx = d.Dot(r.u), dy = d.Dot(r.w); const float l = std::hypot(dx, dy); if (l < 1e-4f) return; dx /= l; dy /= l;
    const float avant = r.garde, pas = .5f * r.pas; float reste = std::min(l * large, energie / m.rupture);
    for (float s = 0; reste > 0 && s < 1.5f * N * r.pas; s += pas) {
        const float X = x + dx * s, Y = y + dy * s; if (s > l && (X < 0 || Y < 0 || X >= N * r.pas || Y >= N * r.pas)) break;
        float faut = std::min(reste, pas * large);
        // La fibre la plus proche de part et d'autre du chemin ; plus elle est loin, moins la balle en rompt.
        for (int k = 0; faut > 1e-9f && k < 2 * N; ++k) {
            const float e = ((k + 1) / 2) * (k % 2 ? r.pas : -r.pas); const int i = int(std::floor((X - dy * e) / r.pas)), j = int(std::floor((Y + dx * e) / r.pas)); if (i < 0 || j < 0 || i >= N || j >= N || r.reste[j * N + i] <= 0) continue;
            const float q = std::max(0.f, std::fabs(e) - .5f * large) / LOIN_FIBRE, part = 1 / (1 + q), pris = prendre(r, j * N + i, faut * part); faut -= pris / part; reste -= pris / part;
        }
    }
    r.ou += (avant - r.garde) * std::clamp((.5f * (o + v(p1))).Dot(r.axe), r.bas, r.haut); r.chemin += Vec3(r.u * dx + r.w * dy) * (avant - r.garde); r.souffle = false;
    in_->entames.resize(grains_.size(), 0); in_->entames[g] += avant - r.garde;
}
// Le souffle met en éclats la face qu'il frappe, de plus en plus profond ; `sens` : d'où il vient vers où il va, dans le repère de l'objet.
void Simulation::rongerSouffle(int g, V3 sens, V3 lieu, float aire) {
    constexpr int N = Interne::Rongee::N; auto& r = rongee(*in_, liens_, FIBRE, exemplaires_[grains_[g].exemplaire].actif->pieces[grains_[g].piece].fil, g, lieu); if (r.plein <= 0) return;
    float dx = v(sens).Dot(r.u), dy = v(sens).Dot(r.w); const float l = std::hypot(dx, dy); if (l < 1e-4f) return; dx /= l; dy /= l;
    std::vector<std::pair<float, int>> ordre; for (int k = 0; k < N * N; ++k) if (r.reste[k] > 0) ordre.push_back({(k % N) * dx + (k / N) * dy, k}); std::sort(ordre.begin(), ordre.end());
    const float avant = r.garde; for (auto& [_, k] : ordre) if ((aire -= prendre(r, k, aire)) <= 1e-9f) break;
    r.ou += (avant - r.garde) * std::clamp(v(lieu).Dot(r.axe), r.bas, r.haut); r.chemin += Vec3(r.u * dx + r.w * dy) * (avant - r.garde); r.souffle = true;
    in_->entames.resize(grains_.size(), 0); in_->entames[g] += avant - r.garde;
}
// Ce que l'onde d'une charge met en éclats : tout le bois d'un arbre qu'elle regarde d'assez près. `part` : de son énergie, ce qui part vers dehors.
void Simulation::rongerSouffle(V3 pp, float energie, const std::vector<int>& grains, bool abri) {
    const Vec3 p = v(pp); std::map<int, float> recus;
    for (int g : grains) {
        if (in_->corpsDe[g] < 0) continue; const Matiere& m = exemplaires_[grains_[g].exemplaire].actif->matieres[grains_[g].matiere]; if (m.flexion <= 0 || m.feuille > 0) continue;
        const Vec3 d = in_->position(g) - p; const float r2 = std::max(d.LengthSq(), .25f * std::pow(grains_[g].volume, 2 / 3.f)); if (energie < .1f * ECLATE * 4 * JPH_PI * r2) continue;  // trop loin pour entamer quoi que ce soit
        const Vec3 vers = d.NormalizedOr(Vec3::sAxisY()); float recu = energie * std::min(.5f, in_->ombre(g, vers) / (4 * JPH_PI * r2)); RayCastResult x;
        if (abri && in_->monde.GetNarrowPhaseQuery().CastRay(RRayCast{RVec3(p), d}, x, {}, Mobiles()) && [&] { const int h = in_->rang(x.mBodyID); return h < 0 || grains_[in_->membres[h][0]].exemplaire != grains_[g].exemplaire; }()) recu *= .09f;  // derrière un obstacle, `souffler` ne laisse que trois dixièmes de la vitesse ; ses propres éclats n'en sont pas un, la même onde vient de les arracher
        const RMat44 inv = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[g]]).InversedRotationTranslation();
        const auto& r = rongee(*in_, liens_, FIBRE, exemplaires_[grains_[g].exemplaire].actif->pieces[grains_[g].piece].fil, g, v(in_->bouts[g].centre));
        // why: une racine plus loin que la charge, vue d'elle, recevait le souffle à l'envers et couchait l'arbre de côté ; un tronc le prend tout entier, de la charge vers son milieu.
        const Vec3 ou = Vec3(inv * RVec3(p)); Vec3 sens = r.milieu - r.u * ou.Dot(r.u) - r.w * ou.Dot(r.w); sens = sens.LengthSq() > 1e-4f ? sens.Normalized() : inv.Multiply3x3(vers);
        if (r.membres.size() > 1 && (in_->milieu(g) - r.milieu).Dot(sens) > .02f) continue;  // les quartiers de devant ont tout pris
        rongerSouffle(g, v(sens), v(in_->bouts[g].centre), recu / ECLATE); recus[in_->sections[g]] += recu;
    }
    for (auto& [k, recu] : recus) if (auto& r = in_->rongees[k]; r.plein > 0) r.fois = std::min(r.fois, r.plein * ECLATE / std::max(recu, 1.f));
    if (!recus.empty()) separer(true, pp);
}
// Le tronc que des balles ou un souffle ont mangé presque d'un bord à l'autre se sépare là. `un` : un seul endroit par objet, le plus mangé ; le souffle ne débite pas un tronc en rondelles.
void Simulation::separer(bool un, V3 charge) {
    std::map<int, std::pair<std::pair<bool, float>, int>> choix; std::vector<int> l;
    // L'arbre tient-il au sol par cette section : sans elle, le plus gros de lui n'a plus de racines.
    // why: une roquette ronge aussi les racines, plus minces et plus proches ; la première cédait seule, et le tronc mangé de part en part restait debout.
    auto porte = [&](int g, const std::vector<int>& membres) {
        const auto& ms = in_->membres[in_->corpsDe[g]]; std::map<int, int> de; for (int m : ms) if (std::find(membres.begin(), membres.end(), m) == membres.end()) de[m] = m;
        auto tete = [&](int m) { while (de[m] != m) m = de[m] = de[de[m]]; return m; };
        for (auto& k : liens_) if (!k.rompu && de.count(k.a) && de.count(k.b)) de[tete(k.a)] = tete(k.b);
        auto racine = [&](int m) { return exemplaires_[grains_[m].exemplaire].actif->morceaux[grains_[m].morceau].ancre > 0 && !(size_t(m) < in_->arraches.size() && in_->arraches[m]); };
        std::map<int, std::pair<float, bool>> parts; bool plante = false; for (int m : ms) { plante |= racine(m); if (de.count(m)) { auto& q = parts[tete(m)]; q.first += grains_[m].masse; q.second |= racine(m); } }
        const auto gros = std::max_element(parts.begin(), parts.end(), [](auto& a, auto& b) { return a.second.first < b.second.first; });
        return plante && gros != parts.end() && !gros->second.second;
    };
    std::map<int, std::vector<int>> mangees; std::map<int, int> avec;  // par corps, les sections mangées ; avec : celles qui ne le portent qu'ensemble
    for (auto& [g, r] : in_->rongees) if (in_->corpsDe[g] >= 0 && r.plein > 0 && r.garde <= (1 - DERNIERES) * r.plein) { if (!un) { l.push_back(g); continue; } mangees[in_->corpsDe[g]].push_back(g); const std::pair<bool, float> x{!porte(g, r.membres), r.fois}; auto [i, neuf] = choix.try_emplace(in_->corpsDe[g], x, g); if (!neuf && x < i->second.first) i->second = {x, g}; }
    // why: au ras du sol, les quartiers d'un même tronc ne se croisent pas tous à une hauteur : mangés en deux sections voisines, aucune ne le portait seule, et l'arbre restait debout sur du bois en miettes.
    for (auto& [c, x] : choix) {
        if (auto& m = mangees[c]; x.first.first && m.size() > 1) {
            auto tous = [&](int sauf) { std::vector<int> q; for (int g : m) if (g != sauf) for (int k : in_->rongees[g].membres) q.push_back(k); return q; };
            if (porte(m[0], tous(-1))) {
                std::sort(m.begin(), m.end(), [&](int a, int b) { return in_->rongees[a].bas > in_->rongees[b].bas; });
                for (size_t k = 0; k < m.size();) if (m.size() > 1 && porte(m[0], tous(m[k]))) m.erase(m.begin() + k); else ++k;
                for (int g : m) l.push_back(g), avec[g] = c;
                continue;
            }
        }
        l.push_back(x.second);
    }
    if (l.empty()) return;
    std::vector<char> touche(in_->corps.size(), 0); std::map<int, std::array<std::vector<int>, 2>> bords;  // de ces sections-là, ce qui est au-dessus et au-dessous
    for (int g : l) {
        const auto r = in_->rongees[g]; const int c = in_->corpsDe[g]; const float t = r.haut - r.bas, h = std::clamp(r.ou / std::max(r.plein - r.garde, 1e-9f), r.bas + .15f * t, r.haut - .15f * t); in_->rongees.erase(g); for (int m : r.membres) in_->sections.erase(m);
        int lien = -1; for (size_t k = 0; k < liens_.size() && lien < 0; ++k) if (!liens_[k].rompu && (liens_[k].a == g || liens_[k].b == g)) lien = int(k);
        std::vector<int> dessus, dessous; touche[c] = std::max<char>(touche[c], 1);
        for (int m : r.membres) if (in_->corpsDe[m] == c) { if (const int k = scinder(m, v(r.axe), h); k >= 0) dessus.push_back(k), dessous.push_back(k + 1), touche[c] = 2; else (in_->milieu(m).Dot(r.axe) > h ? dessus : dessous).push_back(m); }
        // Plus rien ne passe d'un côté du plan à l'autre par ces morceaux-là.
        auto est = [](const std::vector<int>& w, int m) { return std::find(w.begin(), w.end(), m) != w.end(); };
        for (auto& x : liens_) if (!x.rompu) { const bool a = in_->milieu(x.a).Dot(r.axe) > h, b = in_->milieu(x.b).Dot(r.axe) > h; if (a != b && (est(dessus, a ? x.a : x.b) || est(dessous, a ? x.b : x.a))) x.rompu = true; }
        if (avec.count(g)) { auto& b = bords[c]; b[0].insert(b[0].end(), dessus.begin(), dessus.end()); b[1].insert(b[1].end(), dessous.begin(), dessous.end()); }
        // Les dernières fibres tiennent du côté resté plein. Rongé par des balles, il part vers le vide qu'elles ont fait ; le souffle, lui, l'emporte avec lui.
        const Vec3 creux = r.vide / std::max(r.plein - r.garde, 1e-9f) - r.milieu;
        const Vec3 vers = r.souffle ? r.chemin : creux.LengthSq() > 1e-4f ? creux : -r.chemin; in_->penchent[grains_[g].exemplaire] = in_->bi().GetRotation(in_->corps[c]) * vers.NormalizedOr(Vec3::sZero()) * (r.souffle ? 5.f : 1.f);
        if (lien >= 0) cedes_.push_back(lien);
    }
    for (auto& [_, b] : bords) { const std::set<int> haut(b[0].begin(), b[0].end()), bas(b[1].begin(), b[1].end()); for (auto& x : liens_) if (!x.rompu && ((haut.count(x.a) && bas.count(x.b)) || (haut.count(x.b) && bas.count(x.a)))) x.rompu = true; }
    regrouper(touche); bruitDeCasse(std::exchange(cedes_, {}));
    if (!un) return;
    // why: le souffle frappe le bas, plus près de lui : il chassait le pied et l'arbre se couchait vers la charge. Les dernières fibres retiennent le pied sur la souche ; ce qu'il a reçu le fait tourner autour d'elles, et il part devant le souffle.
    // why: un éclat ou une racine du même arbre, tombé de l'autre côté de la charge, décidait pour lui : c'est de l'arbre entier, de son poids, qu'on mesure le côté opposé.
    auto& bi = in_->bi(); std::map<int, float> lourds;
    for (auto& x : in_->chancelants) if (const int c = in_->rang(x.id); c >= 0 && x.depuis == tete_) {
        Vec3 loin = Vec3(bi.GetCenterOfMassPosition(x.id)) - v(charge); loin.SetY(0); const int ex = grains_[in_->membres[c][0]].exemplaire; float& m = lourds[ex];
        if (loin.LengthSq() > 1e-4f && masseCorps(c) > m) m = masseCorps(c), in_->penchent[ex] = 5 * loin.Normalized();
    }
    for (auto& x : in_->chancelants) if (x.depuis == tete_) {
        const int c = in_->rang(x.id); if (c < 0) continue; const auto p = in_->penchent.find(grains_[in_->membres[c][0]].exemplaire); if (p == in_->penchent.end()) continue;
        const Vec3 r = Vec3(bi.GetCenterOfMassPosition(x.id)) - Vec3(bi.GetWorldTransform(x.id) * RVec3(x.pied)), axe = Vec3::sAxisY().Cross(p->second).NormalizedOr(Vec3::sAxisX());
        const float w = std::max(0.f, r.Cross(bi.GetLinearVelocity(x.id)).Dot(axe)) / (1.33f * r.LengthSq());  // une perche qui tourne autour de son bout
        bi.SetLinearAndAngularVelocity(x.id, (axe * w).Cross(r), axe * w);
    }
}

// MARK: tomber
// Ce corps vient d'une plante, ne tient plus à la terre et se dresse sur un pied étroit : il va tomber. Une face sciée ou une motte arrachée ne porte que par ses bosses, jamais jusqu'à son bord ; un arbre n'y tient pas.
void Simulation::guetter(int c) {
    const auto& ms = in_->membres[c]; const auto& a = *exemplaires_[grains_[ms[0]].exemplaire].actif; const BodyID id = in_->corps[c];
    if (std::any_of(in_->chancelants.begin(), in_->chancelants.end(), [&](auto& x) { return x.id == id; })) return;
    const RMat44 M = in_->bi().GetWorldTransform(id); float bas = 1e9f; std::vector<Vec3> pts;
    for (int g : ms) { const auto& m = a.matieres[grains_[g].matiere]; if (m.flexion <= 0 || m.feuille > 0) continue; for (auto& q : in_->bouts[g].points) { pts.push_back(q); bas = std::min(bas, Vec3(M * RVec3(q)).GetY()); } }
    std::erase_if(pts, [&](Vec3 q) { return Vec3(M * RVec3(q)).GetY() > bas + .05f; }); if (pts.size() < 3) return;
    Interne::Chancelant x{id, tete_, Vec3::sZero(), pts, 0}; AABox b; for (auto& q : pts) b.Encapsulate(q); x.pied = b.GetCenter(); for (auto& q : pts) x.large = std::max(x.large, (q - x.pied).Length());
    const Vec3 com = Vec3(in_->bi().GetCenterOfMassPosition(id)) - Vec3(M * RVec3(x.pied)); if (com.GetY() < 2 * x.large || com.GetY() < .5f) return;  // une souche, une bûche couchée : elles restent là
    in_->chancelants.push_back(std::move(x));
}
void Simulation::chanceler(double dt) {
    auto& bi = in_->bi(); const float g = std::fabs(g_);
    for (size_t i = 0; i < in_->chancelants.size();) {
        auto& x = in_->chancelants[i]; x.couple = Vec3::sZero(); const int c = in_->rang(x.id); auto finir = [&] { in_->chancelants.erase(in_->chancelants.begin() + i); };
        if (c < 0 || tete_ - x.depuis > CHANCELLE_S) { finir(); continue; }
        const RMat44 M = bi.GetWorldTransform(x.id); const Vec3 pied = Vec3(M * RVec3(x.pied)); Vec3 e = Vec3(bi.GetCenterOfMassPosition(x.id)) - pied; const float h = e.GetY();
        if (h < 1.2f * x.large) { finir(); continue; }  // il est couché
        e.SetY(0); if (tenu() && in_->corpsDe[tenu_.grain] == c) { ++i; continue; }
        if (std::fabs(bi.GetPointVelocity(x.id, RVec3(pied)).GetY()) > .5f) { ++i; continue; }  // il vole encore
        Vec3 vit = bi.GetLinearVelocity(x.id); vit.SetY(0); const int ex = grains_[in_->membres[c][0]].exemplaire; const auto p = in_->penchent.find(ex);
        // Vers où il irait de lui-même : là où est son poids, là où il va déjà, et le côté où il a été ouvert ou poussé.
        const Vec3 vers = (e + vit * std::sqrt(h / std::max(g, .1f)) + (p == in_->penchent.end() ? Vec3::sZero() : .1f * p->second)).NormalizedOr(Vec3(std::cos(ex * 2.4f), 0, std::sin(ex * 2.4f)));
        // why: couché par un souffle, il glissait de sa souche et finissait en travers. Les dernières fibres font charnière : elles tournent dans un sens et retiennent dans l'autre, jusqu'à ce qu'elles cassent.
        if (p != in_->penchent.end() && p->second.LengthSq() > 4) if (const Vec3 n = p->second.Normalized(); e.Dot(n) < h) {
            const float m = masseCorps(c), tient = .15f * m * g * h, lache = -m * g * n.Dot(e.Cross(Vec3::sAxisY())), tourne = 1.33f * m * h * h * bi.GetAngularVelocity(x.id).Dot(n) / .3f;
            bi.AddAngularImpulse(x.id, n * (std::clamp(-lache - tourne, -tient, tient) * float(dt)));
        }
        float bord = 0; for (auto& q : x.points) bord = std::max(bord, (Vec3(M * RVec3(q)) - pied).Dot(vers));
        const float manque = bord - e.Dot(vers); if (manque <= -.05f * h) { ++i; continue; }  // trois degrés passé le bord, son poids suffit ; à deux millimètres, un tronc penché y restait en équilibre
        x.couple = Vec3::sAxisY().Cross(vers) * (masseCorps(c) * g * (std::max(manque, 0.f) + .012f * h)); bi.AddAngularImpulse(x.id, x.couple * float(dt)); ++i;
    }
}
