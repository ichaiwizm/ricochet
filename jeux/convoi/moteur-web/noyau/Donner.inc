// Mettre une arme dans les mains d'un personnage, sans passer par le champ. Inclus dans Simulation.
// Tout se lit dans sa fiche : il sait tenir ce que nomme une de ses `postures` ; il la prend au repos.
constexpr float PORTEE_MAINS = .6f;     // m, de ses mains à l'arme devant lui : ce qu'il atteint sans faire un pas
constexpr float FROLE_LUI = .5f;        // m, du milieu du corps : même de dos, une arme menée doucement passe sans le pousser
constexpr float ELOIGNEE = .9f;         // m : au-delà, on la lui a retirée (estimation, un bras tendu)
constexpr float CHUTE = .5f;             // s : le temps qu'une arme lâchée debout arrive au sol
constexpr float ECARTE = .8f;           // m/s : ce que ses mains lui donnent en s'ouvrant, pour ses pieds (estimation)
constexpr int REGARDE = 4;              // pas entre deux mesures de ce que la main tend
constexpr float ELAN = .3f;             // s : l'arme garde son élan après que la main s'est arrêtée

static const Posture* tenuePour(const Actif& h, const std::string& arme) {
    const Posture* p = nullptr;
    for (auto& r : h.postures) if (r.appui == arme && !r.prises.empty() && (!p || r.nom.ends_with("-repos"))) { p = &r; if (r.nom.ends_with("-repos")) break; }
    return p;
}
// Où il est, tourné comme il est, remis droit ; faux s'il n'est plus debout, plus entier, ou s'il a déjà quelque chose en main.
bool Simulation::debout(int qui, Pose& ou) const {
    if (qui < 0 || size_t(qui) >= exemplaires_.size()) return false;
    const auto& X = exemplaires_[qui]; const auto& a = *X.actif;
    if (!X.posture || a.morceaux.empty() || !grains_[X.premierGrain].segment() || meca_->tenu(qui) >= 0) return false;
    for (size_t i = 0; i < a.morceaux.size(); ++i) if (in_->corpsDe[X.premierGrain + i] < 0) return false;
    for (auto& l : liens_) if (l.rompu && grains_[l.a].exemplaire == qui && grains_[l.a].segment() && grains_[l.b].segment()) return false;  // blessé, pas décoiffé
    const Posture* d = nullptr; for (auto& r : a.postures) if (r.nom == "debout") d = &r;
    if (!d || d->segments.empty()) return false;
    const RMat44 M = in_->bi().GetWorldTransform(in_->corps[in_->corpsDe[X.premierGrain]]);
    const Pose& s = d->segments[0];
    const Quat q = (M.GetQuaternion() * Quat(s.q[0], s.q[1], s.q[2], s.q[3]).Conjugated()).Normalized();
    const float y = M.GetTranslation().GetY() - s.p[1] * X.echelle;
    if (q.RotateAxisY().GetY() < .85f || y < X.depart.p[1] - .15f * X.echelle) return false;
    const Vec3 x = q.RotateAxisX();
    const Quat cap = Quat::sRotation(Vec3::sAxisY(), std::atan2(-x.GetZ(), x.GetX()));
    const Vec3 t = Vec3(M.GetTranslation()) - cap * (v(s.p) * X.echelle);
    ou = {{t.GetX(), std::max(y, 0.f), t.GetZ()}, {0, cap.GetY(), 0, cap.GetW()}};
    return true;
}
bool Simulation::saitPrendre(int qui, const Actif& arme) const { Pose p; return debout(qui, p) && tenuePour(*exemplaires_[qui].actif, arme.id); }

// À quelle distance de ses mains est l'arme de ce morceau, à plat, par son point le plus proche à hauteur de bras : devant lui, puis de quelque côté que ce soit de son corps.
Simulation::Distance Simulation::portee(int grain, const Posture& t, const Exemplaire& X, const Pose& ou) const {
    const auto& A = exemplaires_[grains_[grain].exemplaire]; const int c = in_->corpsDe[grain]; const float k = X.echelle; Distance r;
    const AABox boite = in_->bi().GetTransformedShape(in_->corps[c]).GetWorldSpaceBounds();
    const Vec3 lui = v(ou.p), pres = boite.GetClosestPoint(lui) - lui;
    if (std::hypot(pres.GetX(), pres.GetZ()) >= 2 * k) return r;
    if (std::none_of(t.prises.begin(), t.prises.end(), [&](auto& p) { const int g = meca_->morceauTenu(grains_[grain].exemplaire, p, k); return g >= 0 && in_->corpsDe[g] == c; })) return r;  // un chargeur seul n'est pas l'arme
    // Dans son repère à lui, d'un seul tenant : l'arme compte des milliers de points, relus à chaque pas. Distances au carré jusqu'à la fin.
    const Mat44 N = Mat44::sRotation(Quat(ou.q[0], ou.q[1], ou.q[2], ou.q[3]).Conjugated()) * Mat44::sTranslation(-lui) * in_->bi().GetWorldTransform(in_->corps[c]).ToMat44();
    const float e = A.echelle / k; const Vec3 o = N.GetTranslation() / k; float autour = FLT_MAX, devant = FLT_MAX;
    for (size_t i = 0; i < A.actif->morceaux.size(); ++i) if (in_->corpsDe[A.premierGrain + i] == c) for (auto& s : A.actif->morceaux[i].coque) {
        const Vec3 m = o + N.Multiply3x3(v(s)) * e;
        if (m.GetY() < .4f || m.GetY() > 1.9f) continue;
        autour = std::min(autour, m.GetX() * m.GetX() + m.GetZ() * m.GetZ());
        if (m.GetX() > -.1f) { const float x = m.GetX() - .05f, z = std::max(std::fabs(m.GetZ()) - .25f, 0.f); devant = std::min(devant, x * x + z * z); }
    }
    if (autour < FLT_MAX) r.autour = std::sqrt(autour);
    if (devant < FLT_MAX) r.devant = std::sqrt(devant);
    return r;
}
// L'arme qu'on tient à la souris est-elle à portée de quelqu'un qui sait la prendre ? Le plus proche, ou -1. Une fois trouvé, il le reste tant qu'on ne l'éloigne pas nettement de lui. `frole` : celui qu'elle touche presque, même de dos.
int Simulation::preneur(int grain, int* frole) const {
    if (grain < 0 || in_->corpsDe[grain] < 0) return -1;
    const auto& A = exemplaires_[grains_[grain].exemplaire];
    const int deja = tenu() && in_->corpsDe[tenu_.grain] == in_->corpsDe[grain] ? tenu_.preneur : -1;
    int mieux = -1; float pres = FLT_MAX;
    for (size_t e = 0; e < exemplaires_.size(); ++e) {
        const auto& X = exemplaires_[e]; Pose ou; const Posture* t = tenuePour(*X.actif, A.actif->id);
        if (!t || std::fabs(A.echelle / X.echelle - 1) > .02f || !debout(int(e), ou)) continue;
        const Distance d = portee(grain, *t, X, ou);
        if (frole && d.autour < (int(e) == *frole ? ELOIGNEE : FROLE_LUI)) *frole = int(e);
        if (d.devant >= (int(e) == deja ? ELOIGNEE : PORTEE_MAINS)) continue;
        if (int(e) == deja) return deja;
        if (d.devant < pres) { pres = d.devant; mieux = int(e); }
    }
    return mieux;
}
// À chaque pas : à qui la main tend l'arme. Il la regarde et avance les mains. Tendue, elle ne le pousse pas ; balancée ou lancée, elle le frappe.
void Simulation::tendre(double dt) {
    auto& o = in_->ecoute.tendue; o.dedans = in_->ecoute.traverse.exchange(false);
    if (tenu()) {
        // why: mesurer l'arme point par point à chaque pas prenait un dixième du calcul ; en quatre pas, une main n'avance que d'un centimètre.
        const bool regarde = tenu_.tour <= 0 || tenu_.preneur >= int(exemplaires_.size()) || o.qui >= int(exemplaires_.size()); tenu_.tour = regarde ? REGARDE - 1 : tenu_.tour - 1;
        int frole = o.qui; if (regarde) tenu_.preneur = preneur(tenu_.grain, &frole);
        tenu_.vif = std::max(v(vitesseMain()).Length(), tenu_.vif * std::exp(-float(dt) / ELAN));
        o.vive = tenu_.vif > FRAPPE && !o.rendue;
        const int arme = grains_[tenu_.grain].exemplaire;
        if (tenu_.preneur >= 0) { frole = tenu_.preneur; if (!o.vive) meca_->tendreVers(frole, arme, tenuePour(*exemplaires_[frole].actif, exemplaires_[arme].actif->id)); }
        else if (regarde && frole >= 0 && !o.dedans) { Pose ou; const Posture* t = tenuePour(*exemplaires_[frole].actif, exemplaires_[arme].actif->id); if (!t || !debout(frole, ou) || portee(tenu_.grain, *t, exemplaires_[frole], ou).autour >= ELOIGNEE) frole = -1; }
        o.qui = frole; o.arme = arme;
        if (frole < 0) o.rendue = false;
    } else if (!o.dedans) o.qui = -1, o.rendue = false;  // lâchée contre lui, elle glisse le long de son corps sans le chasser
    // Lâchée exprès, elle quitte ses bras puis tombe devant lui sans qu'ils la retiennent, ni qu'elle l'entraîne ; elle ne le touche de nouveau qu'une fois sortie de lui.
    auto& tombent = in_->ecoute.lachees; const uint32_t dedans = in_->ecoute.croisees.exchange(0);
    std::erase_if(tombent, [&](auto& l) { return size_t(l.arme) >= exemplaires_.size(); });
    for (size_t i = 0; i < tombent.size(); ++i) {
        auto& l = tombent[i]; const int c = in_->corpsDe[exemplaires_[l.arme].premierGrain]; l.depuis += float(dt);
        const bool tombe = l.depuis < CHUTE || (l.depuis < 4 * CHUTE && c >= 0 && in_->bi().GetLinearVelocity(in_->corps[c]).Length() > .2f);  // debout contre sa jambe, elle glisse jusqu'au sol
        l.sortie = !tombe && !(dedans >> i & 1);
    }
    std::erase_if(tombent, [](auto& l) { return l.sortie; });
    // why: Jolt garde un pas de plus ce qu'il a vu de deux corps presque immobiles ; à peine lâchée, l'arme ne paraissait plus dans ses bras, et ils la retenaient.
    auto oublier = [&](int arme) { for (size_t i = 0, g = exemplaires_[arme].premierGrain; i < exemplaires_[arme].actif->morceaux.size(); ++i) if (const int c = in_->corpsDe[g + i]; c >= 0) in_->bi().InvalidateContactCache(in_->corps[c]); };
    if (o.qui >= 0) oublier(o.arme);
    for (auto& l : tombent) oublier(l.arme);
    // Qui donne ne lâche que quand l'autre la tient : sa main l'amène en face de lui, dans le bon sens, et la porte jusque-là.
    auto& bi = in_->bi(); auto& l = in_->ecoute.donnees;
    std::erase_if(l, [&](auto& d) { return !meca_->enTrainDePrendre(d.qui, d.arme); });
    for (auto& [qui, arme, etui] : l) {
        Mat44 ou; float aide; if (!meca_->ouLaVeutIl(qui, arme, ou, aide)) continue;
        const Posture* t = tenuePour(*exemplaires_[qui].actif, exemplaires_[arme].actif->id);
        const int g = meca_->morceauTenu(arme, t->prises.front(), exemplaires_[qui].echelle), c = g < 0 ? -1 : in_->corpsDe[g]; if (c < 0) continue;
        const BodyID id = in_->corps[c]; const auto tout = meca_->ensemble(c);
        const Vec3 centre = bi.GetShape(id)->GetCenterOfMass(), ici = Vec3(bi.GetCenterOfMassPosition(id)); const Quat q = bi.GetRotation(id);
        auto borne = [](Vec3 u, float max) { const float n = u.Length(); return n > max ? u * (max / n) : u; };
        Quat e = ou.GetQuaternion() * q.Conjugated(); e = e.EnsureWPositive(); Vec3 axe; float angle; e.GetAxisAngle(axe, angle);
        const Vec3 dv = borne((ou * centre - ici) * 14, 2.5f) - bi.GetLinearVelocity(id), dw = borne(axe * (angle * 14), 14.f) - bi.GetAngularVelocity(id);
        float masse = 0; for (int k : tout) masse += masseCorps(k);
        const float part = std::min(1.f, 40 * float(dt)), plafond = 3 * BRAS * aide * float(dt);  // des deux mains
        bi.ActivateBody(id);
        for (int k : tout) {  // l'arme d'un bloc, avec ce qui pend dessous
            const float m = masseCorps(k); const Vec3 r = Vec3(bi.GetCenterOfMassPosition(in_->corps[k])) - ici;
            bi.AddImpulse(in_->corps[k], borne((dv + dw.Cross(r)) * (m * part), plafond * m / masse) + Vec3(0, m * g_ * aide * float(dt), 0));
        }
        bi.AddAngularImpulse(id, borne(bi.GetInverseInertia(id).Inversed3x3().Multiply3x3(dw * part), 120 * aide * float(dt)));
    }
}

// Il prend cette arme : celle qu'on tenait devant lui (`deja`), ou une neuve qui paraît devant ses mains. Ses bras viennent la chercher, puis la ramènent à eux.
bool Simulation::donner(int qui, std::shared_ptr<const Type> arme, int deja) {
    commencer();
    Pose ou;
    if (!debout(qui, ou)) return false;
    const Posture* t = tenuePour(*exemplaires_[qui].actif, arme->actif->id); const float k = exemplaires_[qui].echelle;
    if (!t || (deja < 0 && grains_.size() + arme->bouts.size() > MORCEAUX_MAX)) return false;
    if (deja >= 0 && (exemplaires_[deja].type != arme || std::fabs(exemplaires_[deja].echelle / k - 1) > .02f)) return false;
    if (deja >= 0 && std::none_of(t->prises.begin(), t->prises.end(), [&](auto& p) { const int g = meca_->morceauTenu(deja, p, k); return g >= 0 && in_->corpsDe[g] >= 0; })) return false;
    if (tenu() && deja >= 0 && grains_[tenu_.grain].exemplaire == deja) tenu_.passe.clear(), tenu_.allure = {};  // il la reçoit, on ne la lui lance pas
    lacher();
    auto posee = [&](const Pose& lui, float avance) {
        const Quat q(lui.q[0], lui.q[1], lui.q[2], lui.q[3]), r = q * Quat(t->place.q[0], t->place.q[1], t->place.q[2], t->place.q[3]);
        return Pose{v(v(lui.p) + q * ((v(t->place.p) + Vec3(avance, 0, 0)) * k)), {r.GetX(), r.GetY(), r.GetZ(), r.GetW()}};
    };
    if (deja < 0) deja = ajouter(arme, posee(ou, .12f), k);
    auto& A = exemplaires_[deja]; if (!A.place) A.place = A.depart;
    A.depart = posee(exemplaires_[qui].depart, 0);  // « Remettre » la lui laisse
    // Ce qu'il avait en main et qu'il pose pour cette tenue, un bâton : il le laisse tomber.
    std::vector<int> pose; const int g0 = exemplaires_[qui].premierGrain;
    for (auto& p : t->deposes) for (size_t i = 0; i < exemplaires_[qui].actif->morceaux.size(); ++i)
        if (const auto& a = *exemplaires_[qui].actif; a.pieces[a.morceaux[i].piece].id == p.piece) if (const int c = in_->corpsDe[g0 + i]; c >= 0 && (c == in_->corpsDe[g0 + 8] || c == in_->corpsDe[g0 + 15])) pose.push_back(g0 + int(i));
    if (!pose.empty()) detacher(pose);
    if (!meca_->prendreArme(qui, deja, t)) return false;
    auto& d = in_->ecoute.donnees.emplace_back(); d.qui = qui; d.arme = deja;
    const auto trop = enTrop(*exemplaires_[deja].actif, *t);
    for (size_t i = 0; i < trop.size(); ++i) if (const int c = in_->corpsDe[exemplaires_[deja].premierGrain + i]; trop[i] && c >= 0) d.etui.push_back(in_->corps[c]);
    sortirEtui(qui, deja, *t);
    enregistrer();
    return true;
}
// Qui porte cette arme, ou est en train de la prendre ; -1 si personne.
int Simulation::porteur(int arme) const {
    for (size_t e = 0; e < exemplaires_.size(); ++e)
        if (meca_->enTrainDePrendre(int(e), arme) || (meca_->tenu(int(e)) == arme && meca_->porteSeul(int(e)))) return int(e);
    return -1;
}
// Ses mains s'ouvrent et ses bras retombent : l'arme qu'il tenait, ou -1. « Remettre » ne la lui rend plus.
int Simulation::ouvrirMains(int qui) {
    int arme = -1;
    for (size_t a = 0; a < exemplaires_.size() && arme < 0; ++a) if (int(a) != qui && porteur(int(a)) == qui) arme = int(a);
    if (arme < 0) return arme;
    meca_->laisser(qui);
    if (auto& A = exemplaires_[arme]; A.place) { A.depart = *A.place; A.place.reset(); }
    return arme;
}
// Il la laisse tomber devant lui, écartée du bout des mains ; il reste debout.
bool Simulation::lacherArme(int qui) {
    commencer();
    const int arme = ouvrirMains(qui);
    if (arme < 0) return false;
    if (in_->ecoute.lachees.size() < 32) in_->ecoute.lachees.push_back({qui, arme});
    if (Pose ou; debout(qui, ou)) {
        const Vec3 devant = Quat(ou.q[0], ou.q[1], ou.q[2], ou.q[3]) * Vec3(ECARTE, 0, 0);
        std::vector<int> faits;
        for (size_t i = 0, g = exemplaires_[arme].premierGrain; i < exemplaires_[arme].actif->morceaux.size(); ++i)
            if (const int c = in_->corpsDe[g + i]; c >= 0 && std::find(faits.begin(), faits.end(), c) == faits.end()) { faits.push_back(c); in_->bi().AddLinearVelocity(in_->corps[c], devant); }
    }
    enregistrer();
    return true;
}
// Sa main libre change le chargeur : le vide tombe, le plein vient de sa ceinture, puis il ramène la culasse (Recharger.inc).
bool Simulation::recharger(int qui) {
    commencer();
    if (qui < 0 || size_t(qui) >= exemplaires_.size()) return false;
    const int arme = meca_->tenu(qui);
    if (arme < 0 || !meca_->porteSeul(qui) || !meca_->rechargeable(qui, arme)) return false;
    const auto& a = *exemplaires_[arme].actif;
    for (size_t k = 0; k < a.ouvertures.size(); ++k) if (a.ouvertures[k].id == a.rechargement.chargeur || a.ouvertures[k].id == a.rechargement.culasse || a.ouvertures[k].id == a.rechargement.tourne || meca_->cartouche(arme, a.ouvertures[k].id) >= 0) deverrouiller(arme, int(k));
    const bool va = meca_->recharger(qui, arme);
    enregistrer();
    return va;
}
bool Simulation::recharge(int qui) const { return meca_->recharge(qui); }
// L'arme qu'on attrape dans ses mains, on la lui reprend : elle sort de ses bras sans l'entraîner.
void Simulation::reprendre(int grain) {
    if (grains_[grain].segment()) return;
    const int qui = porteur(grains_[grain].exemplaire); if (qui < 0) return;
    auto& o = in_->ecoute.tendue; o.arme = ouvrirMains(qui); o.qui = qui; o.rendue = in_->ecoute.traverse = true;
}
