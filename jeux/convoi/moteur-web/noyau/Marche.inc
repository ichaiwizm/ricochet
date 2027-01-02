// La marche, dans la décision d'Equilibre.cpp. Rien n'est joué d'avance : à chaque pas de calcul, le pendule debout dit où sera le
// point de capture quand le pied touchera, et le pied va là où l'écart restant donne le pas suivant voulu (Hof 2008 ; Englsberger, Ott
// et Albu-Schäffer 2015). Poussé, il pose son pied ailleurs ; hors de portée, il tombe.
if (e.etat == Equilibre::Marche || (e.va && e.etat == Equilibre::Debout)) {
    const float CP_AVANT = .04f;
    const Vec3 route = plat(e.ou) - plat(c);
    const float loin = route.Length();
    float ecartCap = loin > .9f ? std::remainder(std::atan2(-route.GetZ(), route.GetX()) - e.cap, 2 * JPH_PI) : 0;
    const bool arrive = !e.va || loin < .3f;
    auto periodeDe = [&](float v) { return std::clamp(PAS_TAILLE * e.taille / std::sqrt(std::max(v, .3f) * ALLURE_LIBRE), .4f, .68f); };
    const int k0 = e.leve;
    auto commencer = [&](int k, bool depart) {
        // `k` vient de rester derrière : l'autre porte, lui passera.
        const int a = 1 - k;
        const Vec3 dedans = droite * (k ? 1.f : -1.f), t = plat(s[k].porte()) - plat(s[a].milieu);
        passer(Equilibre::Marche);
        e.leve = k; e.passe = false; e.ailleurs = true; e.biais = Vec3::sZero(); e.pas = 0;
        if (!depart) {  // l'allure voulue ne court pas devant celle qu'il a, et ne freine pas plus fort qu'un pas ne le peut
            const float a = -t.Dot(devant) / std::max(.35f, e.periode - (e.depart0 ? e.deuxPieds : 0));
            e.allure = std::max(std::min(e.allure, std::max(.4f, a + .35f)), std::min(e.vite, a - .4f));
        }
        e.periode = periodeDe(e.allure); e.deuxPieds = depart ? 3.f : DEUX_PIEDS * e.periode;
        if (depart) e.periode += e.deuxPieds;
        e.longueur = e.allure * periodeDe(e.allure);
        e.derriere = t.Dot(devant); e.cote = t.Dot(dedans); e.depart0 = depart;
        // S'arrêter prend deux pas : le premier va assez loin pour que l'élan s'y épuise, le second ramène l'autre pied à côté.
        e.dernier = !depart && e.freine;
        e.freine = !depart && !e.dernier && (arrive || loin < .55f + .5f * e.longueur) && e.allure < .85f;
        e.cible = plat(s[k].milieu);
        e.ref = depart ? xi : Vec3::sZero();
    };
    if (e.etat == Equilibre::Debout) {
        if (!arrive && combien == 2 && e.alerte == 0 && e.depuis > .15f && v.Length() < .15f && (xi - but).Length() < .06f && e.jambe[0] > .5f && e.jambe[1] > .5f) {
            e.allure = .5f; e.tour = 0;
            e.voie = .30f;
            // Un pied déjà devant part le premier ; sinon celui du côté où il tourne.
            // why: parti du pied de derrière, il tombait une fois sur trois
            const float ecart = (plat(s[1].milieu) - plat(s[0].milieu)).Dot(devant);
            commencer(std::fabs(ecart) > .03f ? ecart > 0 : ecartCap < 0, true);
        }
    } else {
        const int k = k0, a = 1 - k;
        const Vec3 dedans = droite * (k ? 1.f : -1.f), pied = plat(s[a].milieu);
        // L'allure et le cap voulus se prennent peu à peu ; il ralentit pour tourner et pour s'arrêter.
        const float vise = arrive ? 0 : (e.depart0 ? std::min(.7f, e.vite) : e.vite) * std::clamp(1.15f - std::fabs(ecartCap), .2f, 1.f) * std::min(1.f, .25f + .6f * loin);
        e.allure += std::clamp(vise - e.allure, -.9f * dt, .6f * dt);
        e.tour += std::clamp(std::clamp(2.2f * ecartCap, -1.1f, 1.1f) - e.tour, -4 * dt, 4 * dt);
        e.cap += e.tour * dt;
        const float T = e.periode, D = e.deuxPieds, pose1 = e.depuis;
        auto avant = [&](float t, float derriere) { return t < D ? std::lerp(derriere, CP_ARRIERE, t / D) : std::lerp(CP_ARRIERE, CP_AVANT, std::min(1.f, (t - D) / (T - D))); };
        auto cote = [&](float t, float de) { return t < D ? de * (1 - t / D) : 0.f; };
        // Le point de capture à la fin du pas, le centre de pression suivant son trajet.
        auto fin = [&](float x, float t, auto&& cp) { const int n = 12; const float h1 = (T - t) / n, E = std::exp(w0 * h1); for (int i = 0; i < n; ++i) { const float p = cp(t + (i + .5f) * h1); x = p + (x - p) * E; } return x; };
        // Le pas suivant : ce que devient, de son début à sa fin, un point de capture posé sur son pied, le poids venant d'un pied resté derrière.
        const float T1 = periodeDe(e.allure), D1 = DEUX_PIEDS * T1, E1 = std::exp(w0 * T1), L = e.dernier || e.freine ? 0 : e.allure * T1, W = e.voie;
        auto effet = [&](auto&& cp) { const int n = 12; const float h1 = T1 / n, Eh = std::exp(w0 * h1); float q = 0; for (int i = 0; i < n; ++i) { const float p = cp((i + .5f) * h1); q = p + (q - p) * Eh; } return q; };
        const float A0 = effet([&](float t) { return t < D1 ? std::lerp(CP_AVANT + .03f, CP_ARRIERE, t / D1) : std::lerp(CP_ARRIERE, CP_AVANT, (t - D1) / (T1 - D1)); });
        const float A1 = effet([&](float t) { return t < D1 ? 1 - t / D1 : 0.f; });  // par mètre du pied resté
        const float b1 = (L - A0 + L * A1) / (E1 - 1), bl = (W - W * A1) / (E1 + 1);  // le régime : chaque pas laisse au suivant ce qu'il a reçu
        if (e.ref.LengthSq() == 0) e.ref = pied + devant * ((L + b1 - A0 - e.derriere * A1) / E1) + dedans * ((W - bl - e.cote * A1) / E1);  // vu d'où est resté l'autre pied
        else if (!e.depart0 && pose1 < D) e.ref += pied - e.sous;  // le pied qui se pose roule encore un peu
        e.sous = pied;
        const Vec3 pRef = pied + devant * avant(pose1, e.derriere) + dedans * cote(pose1, e.cote);
        e.ref += w0 * dt * (e.ref - pRef);
        e.pousse = pRef;
        if (!e.passe) {
            const Vec3 r = xi - pied;
            if (e.depart0) {  // il se laisse partir en avant, le poids déjà sur le pied qui reste
                const float y = r.Dot(dedans);
                e.ref = xi;
                const float x = r.Dot(devant), av = .20f;  // penché assez, il attend que l'autre pied soit déchargé
                e.pousse = pied + devant * std::max(std::min(-.10f, x - .16f), x + 2 * (x - av)) + dedans * (y + 4 * (y - .045f));
            }
            if (porte[a] && (e.depart0 ? r.Dot(devant) > .10f && r.Dot(dedans) < .09f : pose1 >= D)) {
                const Body& p = *b[CUISSE[k] + 2];
                e.passe = true; e.genou = std::min(0.f, ecartQ(b[CUISSE[k]]->GetRotation().Conjugated() * b[CUISSE[k] + 1]->GetRotation()).GetZ()); e.depart = Vec3(p.GetPosition()); e.departQ = p.GetRotation(); e.suivi = false; porte[k] = false;
                if (e.depart0) { e.deuxPieds = e.depuis; e.periode = e.depuis + .85f * T1; return true; }
            }
        }
        if (e.passe) {
            const float u = (e.depuis - D) / (T - D);
            const Vec3 r = xi - pied;
            if (e.depuis < T) {
                const float t = e.depuis, f0 = fin(r.Dot(devant), t, [&](float q) { return avant(q, e.derriere); }), l0 = fin(r.Dot(dedans), t, [&](float q) { return cote(q, e.cote); });
                // Son élan ne tourne pas avec lui : c'est le pied, posé en dehors du virage, qui le fait tourner.
                const Quat vire = Quat::sRotation(Vec3::sAxisY(), e.tour * (T - t));
                const Vec3 la0 = devant * f0 + dedans * l0;
                const float f1 = la0.Dot(vire * devant), l1 = la0.Dot(vire * dedans);
                // Où poser le pied pour que le pas d'après finisse comme il faut, sachant d'où viendra la poussée.
                float av = (f1 * E1 + A0 - L - b1) / (E1 + A1), dr = (W - bl + l1 * E1) / (E1 + A1);
                if (e.dernier) { av = f1; dr = l1 + .5f * W; }
                const Vec3 la = vire * (devant * av + dedans * dr); av = la.Dot(devant); dr = la.Dot(dedans);
                // Pressé, il pose plus tôt ; en retard, il attend un peu.
                const float presse = std::max(av - .9f, dr - .45f);
                if (u < .8f && !e.dernier) e.periode = std::clamp(e.periode - (presse > 0 ? 2.5f * dt : 0.f), std::min(e.periode, D + .30f), std::max(e.periode, T1 + .1f));
                if (u > .5f && (av > PAS_DEVANT + .3f || av < -PAS_ARRIERE - .1f || dr > PAS_COTE + .3f)) tomber();
                else if (u < .85f) e.cible = pied + devant * std::clamp(av, -PAS_ARRIERE, PAS_DEVANT) + dedans * std::clamp(dr, .20f, PAS_COTE);
            }
            if (e.etat == Equilibre::Marche && u > .55f && pose[k]) {
                if (e.dernier) { passer(Equilibre::Debout); e.pas = 1; e.alerte = 0; e.passe = false; if (loin < .9f) e.va = false; }
                else commencer(a, false);
                porte[k] = e.jambe[k] > .5f;
            } else if (e.depuis > T + .35f) tomber();
        }
    }
}
