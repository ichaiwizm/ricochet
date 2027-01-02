// Ranger un objet : la main redresse ce qu'elle tient et le guide dans sa place vide, quand elle en est tout près. Inclus dans Simulation.
// Une place se déclare dans la fiche de ce qui la porte (`places`) : un berceau, un creux de mousse, un support. Rien ici ne connaît un objet.
constexpr float APPROCHE = .35f;        // m, de la main à l'endroit qu'elle tiendrait une fois l'objet rangé : en deçà, elle le guide ; elle l'a redressé avant, de plus loin s'il est long
constexpr float PLEIN = .25f;           // m : en deçà, le guidage est entier
constexpr float RETOUR = .05f;          // m : sorti de sa place, il y revient quand la main s'en est rapprochée d'autant
constexpr float FORCE_GUIDE = 250;      // N en plus du poids : deux mains, sans effort (estimation)
constexpr float COUPLE_GUIDE = 80;      // N.m au point saisi : deux mains à 40 cm l'une de l'autre, 200 N chacune (estimation) ; un poignet seul en donne 7 à 12 (PubMed 8884484)
constexpr float DROIT = .1f, PENCHE = .25f;  // rad : en deçà il entre, au-delà il recule
constexpr float JEU = .02f;             // m : à côté de sa ligne d'autant, il ne va pas plus loin ; une chose fine se place plus juste
constexpr float JUSTE = .0015f;         // m : ce qu'une boîte ou une mousse laisse autour de ce qu'elle tient
constexpr float FROLE = .003f;          // m : ce que les deux formes peuvent se croiser sur un passage dit libre ; une coque déborde un peu de sa pièce
constexpr float ALLURE = .5f, RECUL = .7f;   // m/s : pour entrer, pour reculer (un bras posé, estimation)
constexpr float DOIGT = 3;             // N : ce qu'un doigt appuie sur ce qui entre juste (estimation)
constexpr float ENCOMBRE = .012f;       // m : ce qui déborde d'autant dans une place l'occupe ; un berceau, lui, affleure

static RMat44 repere(const Pose& p) { return RMat44::sRotationTranslation(Quat(p.q[0], p.q[1], p.q[2], p.q[3]).Normalized(), RVec3(v(p.p))); }

// Les ensembles que ce corps tient presque entiers : ce qui va d'un tenant dans l'objet neuf, verrous lâchés. Un chargeur seul ou une moitié d'arme n'en est pas un.
Simulation::Prise Simulation::prise(int corps) const {
    const int g = tenu_.grain; const auto& T = exemplaires_[grains_[g].exemplaire]; const auto& a = *T.actif; Prise r;
    auto paire = [](int x, int y) { return std::pair{std::min(x, y), std::max(x, y)}; };
    std::vector<std::pair<int, int>> verrous; for (auto& o : a.ouvertures) for (auto [x, y] : o.verrous) verrous.push_back(paire(x, y));
    std::sort(verrous.begin(), verrous.end());
    std::vector<int> pere(a.morceaux.size()); std::iota(pere.begin(), pere.end(), 0);
    auto racine = [&](int i) { while (pere[i] != i) i = pere[i] = pere[pere[i]]; return i; };
    for (auto& l : a.liens) if (!std::binary_search(verrous.begin(), verrous.end(), paire(l.a, l.b))) pere[racine(l.a)] = racine(l.b);
    std::vector<float> neuf(pere.size()), reste(pere.size());
    for (size_t i = 0; i < pere.size(); ++i) { const int k = racine(int(i)); neuf[k] += a.morceaux[i].masse; if (in_->corpsDe[T.premierGrain + i] == corps) reste[k] += a.morceaux[i].masse; }
    r.assign(a.pieces.size(), 0); for (size_t i = 0; i < a.pieces.size(); ++i) { const int k = racine(a.pieces[i].morceaux[0]); r[i] = reste[k] >= .9f * neuf[k]; }
    return r;
}
// Cette place est-elle pour lui, à moins de `large` de la main, et où ? Rend le repère où il serait une fois rangé.
bool Simulation::placePour(const Place& q, int porteur, int corps, float large, Prise& tenue, Pose& but, int& support) const {
    const int g = tenu_.grain; const auto& X = exemplaires_[porteur]; const auto& T = exemplaires_[grains_[g].exemplaire]; const auto& a = *T.actif;
    if (q.objet.empty() ? grains_[g].exemplaire != porteur : a.id != q.objet || grains_[g].exemplaire == porteur) return false;
    if (std::fabs(T.echelle / X.echelle - 1) > .02f) return false;  // une arme de géant n'y va pas
    support = vivant(porteur, q.porteur); if (support < 0) return false;
    support = in_->corpsDe[support]; if (support == corps) return false;
    const RMat44 M = in_->bi().GetWorldTransform(in_->corps[support]);
    if (M.GetAxisY().GetY() < .7f) return false;  // couché ou renversé, il ne retient plus rien
    if (tenue.empty()) tenue = prise(corps);
    V3 ecart{};
    if (q.objet.empty()) {
        // Vingt balles pareilles vont dans vingt trous : chacune prend celui qu'on veut.
        if (q.ici < 0) return false;
        if (!tenue[q.ici]) {
            auto k = std::find_if(q.pareils.begin(), q.pareils.end(), [&](int i) { return tenue[i]; }); if (k == q.pareils.end()) return false;
            auto milieu = [&](int i) { Vec3 c = Vec3::sZero(); float m = 0; for (int k : a.pieces[i].morceaux) c += v(a.morceaux[k].centre) * a.morceaux[k].masse, m += a.morceaux[k].masse; return c / m; };
            ecart = v(milieu(q.ici) - milieu(*k));
        }
    } else {
        bool la = false; for (size_t i = 0; i < a.pieces.size() && !la; ++i) la = tenue[i] && a.pieces[i].id == q.piece;
        if (!la) return false;
    }
    const RMat44 B = M * RMat44::sRotationTranslation(Quat(q.pose.q[0], q.pose.q[1], q.pose.q[2], q.pose.q[3]).Normalized(), RVec3((v(q.pose.p) + v(ecart)) * X.echelle));
    const Quat t = B.GetQuaternion(); but = {v(Vec3(B.GetTranslation())), {t.GetX(), t.GetY(), t.GetZ(), t.GetW()}};
    return (Vec3(B * RVec3(v(tenu_.local))) - v(tenu_.main)).Length() < large;
}
// Quelque chose y est déjà : ce que l'objet, à cet endroit, traverserait de plus que `trop`.
bool Simulation::occupee(int corps, const Pose& but, const std::vector<int>& avec, float trop) const {
    struct Fond final : CollideShapeCollector { float trop; bool plein = false; explicit Fond(float t) : trop(t) {} void AddHit(const CollideShapeResult& h) override { if (h.mPenetrationDepth > trop) { plein = true; ForceEarlyOut(); } } } fond(0);
    const auto forme = in_->bi().GetShape(in_->corps[corps]); fond.trop = std::min(trop, forme->GetLocalBounds().GetExtent().ReduceMin() * .5f);  // une balle est plus fine que ce qu'un fusil peut frôler
    IgnoreMultipleBodiesFilter sauf; for (int c : avec) sauf.IgnoreBody(in_->corps[c]);
    CollideShapeSettings k; k.mActiveEdgeMode = EActiveEdgeMode::CollideWithAll;
    in_->monde.GetNarrowPhaseQuery().CollideShape(forme, Vec3::sReplicate(1), repere(but).PreTranslated(forme->GetCenterOfMass()), k, RVec3::sZero(), fond, {}, {}, sauf);
    return fond.plein;
}
// Par où il entre : du côté d'où il vient si c'est libre, sinon du plus proche qui l'est. Et de combien il faut reculer par là pour avoir la place de le redresser.
void Simulation::frayer(int corps, const Pose& ou, V3 sens, float course, const std::vector<int>& avec, bool autre) {
    auto& bi = in_->bi(); auto& w = tenu_.voie; const RMat44 but = repere(ou), M = bi.GetWorldTransform(in_->corps[corps]); const auto forme = bi.GetShape(in_->corps[corps]);
    const Vec3 centre = forme->GetCenterOfMass(), n = v(sens), seuil = Vec3(but * RVec3(centre)) + n * course, ecart = Vec3(M * RVec3(centre)) - seuil;
    const Quat fin = but.GetQuaternion(); Quat ici = M.GetQuaternion(); if (ici.Dot(fin) < 0) ici = -ici; const Quat demi = ici.SLERP(fin, .5f);
    auto libre = [&](Quat R, Vec3 c) { const Vec3 o = c - R * centre; return !occupee(corps, {v(o), {R.GetX(), R.GetY(), R.GetZ(), R.GetW()}}, avec, FROLE); };
    const Vec3 a = n.GetNormalizedPerpendicular(), b = n.Cross(a); std::array<std::pair<float, Vec3>, 18> sorties; int nb = 0;
    const float dessus = ecart.Dot(n); const bool coince = dessus < 0 && (ecart - n * dessus).Length() < course;  // déjà dans son trou, il en ressort comme il y est entré
    const Vec3 vient = coince ? n : ecart.NormalizedOr(n);
    for (int haut = 0; haut < 2; ++haut) for (int i = 0; i < 8; ++i) { const float t = i * .25f * JPH_PI; Vec3 u = (a * std::cos(t) + b * std::sin(t) + n * float(haut)).Normalized(); sorties[nb++] = {u.Dot(vient), u}; }
    sorties[nb++] = {n.Dot(vient), n}; sorties[nb++] = {1.01f, vient};  // tout droit d'abord
    std::stable_sort(sorties.begin(), sorties.end(), [](auto& x, auto& y) { return x.first > y.first; });
    const float loin = forme->GetLocalBounds().GetExtent().ReduceMax() + .15f, pas = .025f; float mieux = -1; Vec3 u = vient; int vus = 0;
    for (auto& [_, d] : sorties) {
        if (autre && d.Dot(v(w.par)) > .99f) continue;  // par là, il a buté
        if (vus++ == 9) break;
        const Vec3 travers = ecart - d * ecart.Dot(d); const float bout = std::min(loin, ecart.Dot(d)); float x = 0, place = -1; bool trouve = true;
        for (int i = 0; x <= (place < 0 ? loin : bout); ++i, x = i * pas) {
            if (!libre(fin, seuil + d * x)) { trouve = false; break; }  // droit, il doit passer par là d'un bout à l'autre
            if (place < 0 && i % 2 == 0 && libre(ici, seuil + d * x + travers) && libre(demi, seuil + d * x + travers * .5f)) place = x;
        }
        trouve = trouve && place >= 0;
        if (trouve) { mieux = place; u = d; break; }
        if (x - pas > mieux) mieux = x - pas, u = d;
    }
    w.par = v(u); w.recul = std::max(mieux, 0.f); w.etape = Voie::Recule; w.bute = 0;
}

// Une main patiente : elle recule s'il est de travers, le redresse, le met en face, entre, puis le descend. Rend la part du geste qu'elle prend, et dans `redresse` celle de la rotation ; 0 et 0 : rien n'est fait, rien n'est changé.
// Tout passe par une force au point saisi et un couple du poignet, bornés ; ce qui bute n'est pas forcé, elle essaie autrement.
float Simulation::guider(double dt, float& redresse) {
    redresse = 0; auto& w = tenu_.voie;
    if (std::none_of(exemplaires_.begin(), exemplaires_.end(), [](auto& x) { return !x.actif->places.empty(); })) return 0;
    auto& bi = in_->bi(); const int c = in_->corpsDe[tenu_.grain]; const BodyID id = in_->corps[c];
    const RMat44 M = bi.GetWorldTransform(id); const Vec3 prise = Vec3(M * RVec3(v(tenu_.local)));
    const auto forme = bi.GetShape(id); const Vec3 centre = forme->GetCenterOfMass(), ici = Vec3(M * RVec3(centre));
    // Un objet long se redresse avant que son bout ne touche ce qui entoure sa place.
    const Vec3 taille = forme->GetLocalBounds().GetExtent(); const float bras = taille.ReduceMax(), large = APPROCHE + std::max(0.f, bras - .1f), jeu = std::min(JEU, .8f * taille.ReduceMin());
    float loin = large, proche = large; RMat44 but; Pose cible; int support = -1, ou = -1, rang = -1; float course = 0; Vec3 sens = Vec3::sAxisY(); bool dedans = false;
    std::vector<int> avec; Prise tenue;
    for (size_t e = 0; e < exemplaires_.size(); ++e) for (size_t i = 0; i < exemplaires_[e].actif->places.size(); ++i) {
        const auto& q = exemplaires_[e].actif->places[i];
        Pose P; int s = -1; if (!placePour(q, int(e), c, large, tenue, P, s)) continue;
        const RMat44 B = repere(P); float d = (Vec3(B * RVec3(v(tenu_.local))) - v(tenu_.main)).Length();
        proche = std::min(proche, d); dedans |= (Vec3(B * RVec3(centre)) - ici).Length() < .03f;
        // why: pris dans sa place, il doit pouvoir en sortir comme avant ; il n'est guidé qu'une fois revenu de plus loin
        if (tenu_.range == 1 || (tenu_.range < 0 && dedans)) continue;
        const bool meme = w.ou == int(e) && w.rang == int(i);
        if (d - (meme ? JEU : 0) >= loin) continue;  // entre deux trous voisins, la main n'hésite pas
        if (avec.empty()) { avec = meca_->ensemble(c); if (avec.empty()) avec.push_back(c); }
        if (std::find(avec.begin(), avec.end(), s) != avec.end() || occupee(c, P, avec, ENCOMBRE)) continue;  // il y tient encore par une articulation, ou la place est prise
        loin = d - (meme ? JEU : 0); but = B; cible = P; support = s; ou = int(e); rang = int(i); course = q.course * exemplaires_[e].echelle; sens = B.Multiply3x3(v(q.sens)).Normalized();
    }
    if (tenu_.range < 0) tenu_.range = dedans, tenu_.recul = 0;
    else if (tenu_.range) { tenu_.recul = std::max(tenu_.recul, proche); if (proche >= large || (tenu_.recul > APPROCHE && proche < tenu_.recul - RETOUR)) tenu_.range = 0; }
    // Le bras rend peu à peu ce qu'il retenait.
    auto rendre = [&](Vec3 vers, float vite) { const Vec3 d = vers - v(w.retrait); const float n = d.Length(), m = vite * float(dt); w.retrait = v(n > m ? v(w.retrait) + d * (m / n) : vers); };
    auto rien = [&] { const V3 x = w.retrait; w = {}; w.retrait = x; if (v(x).LengthSq() > 0) rendre(Vec3::sZero(), ALLURE); return 0.f; };
    if (support < 0 || tenu_.range) return rien();
    auto monte = [](float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); };
    const float part = monte((APPROCHE - loin) / (APPROCHE - PLEIN)); redresse = monte((large - loin) / (APPROCHE - PLEIN));
    if (redresse <= 0) return rien();

    Vec3 la = Vec3(but * RVec3(centre)); const Vec3 seuil = la + sens * course;
    Quat ecart = but.GetQuaternion() * M.GetQuaternion().Conjugated(); ecart = ecart.EnsureWPositive();
    Vec3 axe; float angle; ecart.GetAxisAngle(axe, angle);
    if (w.ou != ou || w.rang != rang) { const V3 x = w.retrait; w = {}; w.retrait = x; w.ou = ou; w.rang = rang; frayer(c, cible, v(sens), course, avec, false); }
    if (part > 0 && !w.pres) { w.pres = true; frayer(c, cible, v(sens), course, avec, false); }
    // why: une fois rangé, il restait au fond tant que la main n'en était pas à vingt-cinq centimètres, puis il partait d'un coup, de travers. Dès qu'elle remonte, il remonte avec elle, droit, par où il est entré.
    const float haute = (v(tenu_.main) - Vec3(but * RVec3(v(tenu_.local)))).Dot(sens);
    if (w.etape != Voie::Descend) w.lache = -1;
    else if (w.lache >= 0 || ((ici - la).Length() < JUSTE && angle < .3f * DROIT)) { w.lache = std::max(0.f, w.lache < 0 ? haute : std::min(w.lache, haute)); la += sens * std::max(0.f, haute - w.lache - RETOUR); }
    auto ligne = [&](float& s, Vec3& t) { const Vec3 e = ici - seuil; s = e.Dot(v(w.par)); t = e - v(w.par) * s; };
    float s; Vec3 cote; ligne(s, cote);

    // Encore de travers, il n'approche pas plus près que la place qu'il lui faut pour se redresser : le bras attend.
    const float main = (v(tenu_.main) + but.Multiply3x3(centre - v(tenu_.local)) - seuil).Dot(v(w.par));
    const float veut = angle > PENCHE ? std::max(0.f, std::max(w.recul, bras * std::sin(std::min(angle, .5f * JPH_PI)) + .1f) - main) : 0;
    rendre(v(w.par) * veut, veut > 0 ? 2 * RECUL : ALLURE);

    // Où en est-il ? Chaque étape finit sur ce qu'on voit, pas sur un temps.
    if (part > 0) {
        const float t = cote.Length();
        if (w.etape == Voie::Recule && (s >= w.recul - .02f || (angle < DROIT && t < jeu))) w.etape = Voie::Redresse, w.bute = 0;
        if (w.etape == Voie::Redresse && angle < DROIT && (t < jeu || !w.droit)) {
            // Le voilà droit : d'où il est, par où passe-t-il ?
            if (t >= jeu) { frayer(c, cible, v(sens), course, avec, false); ligne(s, cote); w.etape = Voie::Redresse; w.droit = true; }
            if (cote.Length() < jeu) w.etape = Voie::Entre, w.bute = 0;
        }
        if (w.etape == Voie::Entre && std::fabs(s) < jeu && angle < DROIT) w.etape = Voie::Descend, w.bute = 0;
        const Vec3 h = ici - la;
        if ((w.etape == Voie::Entre && (angle > PENCHE || t > 3 * jeu)) || (w.etape == Voie::Descend && (h - sens * h.Dot(sens)).Length() > 3 * jeu)) { frayer(c, cible, v(sens), course, avec, false); ligne(s, cote); }
    }
    auto borne = [](Vec3 u, float max) { const float n = u.Length(); return n > max ? u * (max / n) : u; };
    const Vec3 par = v(w.par); Vec3 allure = Vec3::sZero(), tour = borne(axe * (angle * 6), 2.5f);
    if (w.etape == Voie::Recule) { allure = par * std::clamp((w.recul - s) * 6, .1f, RECUL); if (part > 0 && w.fois < 2) tour = Vec3::sZero(); }
    else if (w.etape == Voie::Redresse) allure = par * std::clamp((w.recul - s) * 6, 0.f, ALLURE) - borne(cote * 6, ALLURE);
    else if (w.etape == Voie::Entre) allure = borne(-par * (s * 6), ALLURE) - borne(cote * 6, ALLURE);
    else {
        // D'abord bien en face et bien droit, puis dedans.
        const Vec3 h = la - ici, creux = sens * h.Dot(sens), cote = h - creux;
        allure = borne(cote * 10, .25f) + borne(creux * 6, .25f) * std::clamp(1.5f - std::max(cote.Length() / JUSTE, angle / (.3f * DROIT)), .2f, 1.f);
    }

    // Les vitesses se comptent par rapport à la place, qui peut bouger avec ce qui la porte.
    const BodyID porte = in_->corps[support];
    const Vec3 va = bi.GetLinearVelocity(id) - bi.GetPointVelocity(porte, RVec3(ici)), vr = bi.GetAngularVelocity(id) - bi.GetAngularVelocity(porte);
    // Il n'avance plus, ou ne tourne plus : quelque chose est sur le chemin. Elle ne pousse pas, elle recule davantage, puis essaie un autre côté.
    float appuie = 0;  // s, depuis quand une chose posée de justesse ne descend plus
    if (part > .5f) {
        const float vite = allure.Length(), vire = tour.Length();
        if (w.etape == Voie::Descend && vite > .015f && va.Dot(allure) < .25f * vite * vite) appuie = std::min(w.coince += float(dt), 1.f); else w.coince = 0;
        const bool cale = (vite > .1f && va.Dot(allure) < .25f * vite * vite) || (vire > .5f && vr.Dot(tour) < .2f * vire * vire && w.etape != Voie::Recule);
        const bool descend = w.etape == Voie::Descend, bascule = descend && angle > 1.2f * DROIT;  // un bord l'accroche : plus il descend, plus il penche
        w.bute = cale || bascule ? w.bute + float(dt) * (bascule ? 6 : 1) : std::max(0.f, w.bute - 2 * float(dt));
        if (w.bute > (descend ? .6f : .3f)) {
            ++w.fois; w.droit = false; const float r = w.recul; const bool recule = w.etape == Voie::Recule;
            frayer(c, cible, v(sens), course, avec, !descend && (recule || w.fois > 1));
            if (descend) w.recul += .02f; else if (!recule) w.recul = std::min(std::max(w.recul, r) + .08f, bras + .3f);
            ligne(s, cote);
        }
    }

    // Tout ce que la main porte : l'arme et ce qui y pend.
    float masse = 0; Vec3 milieu = Vec3::sZero();
    for (int k : avec) { const float m = masseCorps(k); masse += m; milieu += m * Vec3(bi.GetCenterOfMassPosition(in_->corps[k])); }
    milieu /= masse;
    const Vec3 pousse = borne(masse * 150 * appuie * (allure - va), DOIGT);  // une balle ne pèse rien : son poids seul ne la met pas dans un trou à sa taille
    const Vec3 F = borne(borne(masse * 15 * (allure - va) + pousse, FORCE_GUIDE) + Vec3(0, masse * g_, 0), BRAS);
    const Vec3 C = bi.GetInverseInertia(id).Inversed3x3().Multiply3x3(15 * (tour - vr)) + (milieu - prise).Cross(F * part + Vec3(0, masse * g_ * (1 - part), 0));
    if (part > 0) bi.AddImpulse(id, F * (part * float(dt)), RVec3(prise));
    bi.AddAngularImpulse(id, borne(C, COUPLE_GUIDE) * (redresse * float(dt)));
    return part;
}
