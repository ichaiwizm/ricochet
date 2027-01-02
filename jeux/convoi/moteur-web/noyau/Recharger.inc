// Changer le chargeur d'une arme tenue d'une main : la main libre sort le vide, le lâche, en prend un plein à la ceinture, l'enfonce, ramène la culasse. Un verrou se manœuvre de la main droite, l'autre revenue sous le fût.
// Une arme à cartouches : crosse calée, l'autre main tire la pompe, la droite les prend une à une dans leurs boucles et les entre par la fenêtre.
// Inclus dans Gestes.cpp. Chaque pièce passe de prise en prise ; sa glissière, son ressort et ses crans font le reste.
constexpr float TOURNE_ARME = .3f;                        // s : du puits présenté à la main libre à la culasse
constexpr float PIVOTE = .4f;                             // s : sa main tourne sous le chargeur
constexpr float SERRE_CROSSE = 260;                       // N : ce que le bras serre contre ses côtes
constexpr float LEVE_ARME = .45f, LEVE_LONGUE = .55f, LOURDE = 4.1f;     // kg ; s : la porter devant sa poitrine ; une arme longue, lourde, plus doucement
constexpr float SUIT_MAIN = .02f, RATTRAPE_MAIN = 4, RATTRAPE_ARME = 3;  // s ; 1/s : ce qui manque se rattrape moins vite que ses muscles ne répondent, sinon il balance
constexpr float GLISSE = .003f;                             // m : une main qui a glissé d'autant sur son arme n'insiste plus
constexpr float RETARD = .06f, POSEE = .2f;               // s : ce que son bras met à répondre, il l'anticipe ; m/s : au-delà, ce qui manque n'est que ce retard
constexpr float OUBLIE = 6;                               // 1/s : ce qui manquait là-bas ne vaut plus ici
constexpr float PINCE = .022f, FORCE_MAIN = 60;           // m : d'où elle attrape ; N : ce que deux doigts et la paume serrent
constexpr float SORTI = .037f, ENTREE = .022f, LEVRES = .986f, DEHORS_DE = .9f;  // m, au bout de sa course : le chargeur dégagé, puis présenté ; parts de cette course : pris par le bord du puits, puis quitté
constexpr float BASCULE = .05f, PENCHE = .45f;            // m, rad : un chargeur qui bascule, ce que compte de course l'angle où il se décroche
constexpr float SE_TOURNE = .35f, TOURNE_EN = .3f;       // rad ; s : le buste vers la ceinture, sans quoi son coude ne passe pas derrière lui
constexpr float BLOQUE = 1.8f;                            // s : une étape qui n'aboutit pas, il renonce
const Vec3 TOMBE(.24f, 1.0f, -.30f);                      // m, dans sa poitrine : où il lâche le vide
constexpr float COUP_DOEIL = .22f, LEVE_OEIL = .25f;       // rad, de combien sa tête se baisse au plus vers le puits ; s, à y venir
constexpr float REFERME = .75f;                           // s : un bras trop court pour repousser la pompe jusqu'au bout le fait en ramenant l'arme
constexpr float POMPE = .2f, DEVANT = .045f, RENTRE = 15, BOUCLE = 30;  // s, à la tirer ; m, la cartouche présentée devant la fenêtre ; N, ce qui la mène ensuite à sa place ; N, l'élastique qui serrait les autres
const Vec3 DOIGTS(.076f, .729f, -.264f);                   // m, dans la main gauche : entre le pouce et les deux premiers doigts
const Vec3 PAUME(.042f, .775f, -.271f), POING(.061f, .744f, -.252f);      // m, dans la main gauche : le plat de la paume ; le milieu de ce qu'elle serre

struct Mecanique::Recharge {
    enum Pas { Epaule, Monte, Saisit, Tire, Ecarte, Ceinture, Leve, Amene, Engage, Enfonce, Soutient, Culasse, Souleve, Ramene, Repousse, Rabat, Ferme, Reprend, Cueille, Sort, Porte, Entre } pas = Epaule;
    int neuf = -1;                        // le morceau du chargeur plein qui prendra la place de l'autre
    Vec3 loin = Vec3::sZero();            // de combien il en est écarté dans la fiche
    float t = 0, monte = 0, tourne = 0, buste = 0, rend = 0, part = 0, pivote = 0;  // s dans ce pas ; s depuis le début ; de 0 à 1, combien l'arme est tournée vers la culasse, et son buste vers sa ceinture ; s depuis qu'il la ramène à sa place ; où en était la pièce au début du pas
    Vec3 manque[2] = {Vec3::sZero(), Vec3::sZero()}, vire = Vec3::sZero();  // m ; rad : ce que ses muscles, chargés, laissent en route
    Vec3 va[2] = {Vec3::sZero(), Vec3::sZero()}, vq = Vec3::sZero(), arme = Vec3::sZero();  // m/s : l'allure de ce que chaque main vise ; rad/s : ce que tourne la main libre ; m : où il voulait l'arme
    Mat44 voulue = Mat44::sIdentity(), de = voulue, objet = voulue;  // dans sa poitrine : la main libre, au début du pas, et ce qu'elle a pris
    Quat detour{0, 0, 0, 0};  // de combien elle tourne pendant ce pas, et par quel côté
    bool precis = false;                  // ses bras cherchent jusqu'au bout ; à la ceinture non : son coude y monterait à l'épaule
    float pese = 0;                       // kg : l'arme, telle qu'il l'avait en mains
    int tenait = 1;                       // la main qui la tenait au pas d'avant
    float regard = 0;                     // de 0, droit devant, à 1, sur le puits
    Vec3 avance = Vec3::sZero(); bool ensemble = false;  // m : de combien il vise devant où il la veut ; ses deux mains la mènent
    Vec3 cale = Vec3::sZero();            // m, dans sa poitrine : là où la crosse est serrée
    bool commence = false;
    // Le chemin de ses bras, de la tenue à l'arme levée. why: tendu, son coude partait à l'envers et la main restait à vingt centimètres
    Vec3 part_[2][4], fin[2][4]; bool guide = false, suit[2] = {false, false}; float leve = 0;
    bool guider(int c, Vec3* appris) const { if (!guide || !suit[c]) return false; for (int i = 0; i < 4; ++i) appris[i] = (1-leve)*part_[c][i]+leve*fin[c][i]; return true; }
    int rang = 0; float tire = 0; bool ouverte = false;  // les cartouches déjà mises ; de 0 à 1, la pompe tirée, et ce qu'il en veut
    int libre = 0; bool passe = false;    // laquelle de ses mains travaille, l'autre tient l'arme ; elles viennent d'échanger
};

Mecanique::Vive* Mecanique::coulisse(int ex, const char* id) { for (auto& l : liaisons_) if (l.ex == ex && l.l.id == id) return &l; return nullptr; }

bool Mecanique::recharge(int ex) const { return std::any_of(gestes_.begin(), gestes_.end(), [&](auto& g) { return g->ex == ex && g->etape == Geste::Change; }); }

static int plein(const Exemplaire& o, int b, Vec3& loin) {
    const auto& a = *o.actif; const auto& m = a.morceaux[b]; const auto& siens = a.pieces[m.piece].morceaux;
    for (auto& p : a.pieces) if (p.id == "rechange-"+a.pieces[m.piece].id) for (size_t i = 0; i < siens.size() && i < p.morceaux.size(); ++i) if (siens[i] == b) {
        loin = (vec(a.morceaux[p.morceaux[i]].centre)-vec(m.centre))*o.echelle;
        return o.premierGrain+p.morceaux[i];
    }
    return -1;
}
// « sortie-6 » d'abord, puis « sortie-5 »…
static std::string laCartouche(const Rechargement& f, int rang) {
    const size_t i = f.chargeur.find_last_not_of("0123456789")+1;
    return f.chargeur.substr(0, i)+std::to_string(std::atoi(f.chargeur.c_str()+i)-rang);
}
int Mecanique::cartouche(int arme, const std::string& id) const {
    const auto& f = m_.exemplaires[arme].actif->rechargement;
    for (int i = 0; i < int(f.nombre); ++i) if (laCartouche(f, i) == id) return i;
    return -1;
}
bool Mecanique::rechargeable(int ex, int arme) const {
    const auto& f = m_.exemplaires[arme].actif->rechargement; if (!f) return false;
    const Vive *s = coulisse(arme, f.chargeur.c_str()), *c = coulisse(arme, f.culasse.c_str()), *v = coulisse(arme, f.tourne.c_str()); const auto& x = m_.exemplaires[ex]; Vec3 loin;
    if (!s || !c || c->rompu || (!f.tourne.empty() && (!v || v->rompu)) || !x.posture || !corps(s->a) || !corps(c->b) || !serre(x.premierGrain+MAIN[1]) || std::any_of(gestes_.begin(), gestes_.end(), [&](auto& g) { return g->ex == ex; })) return false;
    if (f.nombre > 0) {  // les siennes, encore dans leurs boucles
        for (int i = 0; i < int(f.nombre); ++i) { auto* l = coulisse(arme, laCartouche(f, i).c_str()); if (!l || l->rompu || l->rentre > 0 || !corps(l->a) || !corps(l->b)) return false; }
        return true;
    }
    const int n = plein(m_.exemplaires[arme], s->l.b, loin);
    if (n < 0 || !corps(n)) return false;
    const auto lui = ensemble(m_.corpsDe[n]);
    return std::any_of(prises_.begin(), prises_.end(), [&](auto& p) { return m_.grains[p.main].exemplaire == ex && !m_.grains[p.main].segment() && std::find(lui.begin(), lui.end(), m_.corpsDe[p.objet]) != lui.end(); });
}
bool Mecanique::recharger(int ex, int arme) {
    if (!rechargeable(ex, arme)) return false;
    const auto& x = m_.exemplaires[ex]; const Posture* tenue = nullptr; const int r = x.premierGrain;
    for (auto& p : x.actif->postures) if (p.nom == x.posture->nom && !p.prises.empty()) tenue = &p;
    if (!tenue || std::none_of(tenue->prises.begin(), tenue->prises.end(), [](auto& p) { return p.main == MAIN[1]; })) return false;
    auto* g = commencerGeste(ex, arme, tenue);
    if (!g) return false;
    g->vise->nom = tenue->nom; g->vise->appui = tenue->appui; g->vise->prises = tenue->prises; g->vise->seul = tenue->seul; g->vise->mains = tenue->mains;
    // Il se tient comme l'arme au repos : en joue, de biais, sa main libre n'atteindrait ni le puits ni sa ceinture.
    for (auto& p : x.actif->postures) if (p.appui == tenue->appui && !p.prises.empty() && p.nom.ends_with("-repos")) g->sur = &p;
    brasDe(*g, g->sur ? *g->sur : *tenue);
    g->etape = Geste::Change; g->t = 0; g->change = std::make_shared<Recharge>();
    const auto& f = m_.exemplaires[arme].actif->rechargement; Vive *s = coulisse(arme, f.chargeur.c_str()), *c = coulisse(arme, f.culasse.c_str()), *v = coulisse(arme, f.tourne.c_str());
    g->change->tourne = vec(f.crosse).IsNearZero() ? 0.f : 1.f;
    for (int i : ensemble(m_.corpsDe[s->a])) if (auto* b = corps(m_.membres[i].front())) g->change->pese += 1/b->GetMotionProperties()->GetInverseMass();
    for (int i = 0; i < int(f.nombre); ++i) { auto& l = *coulisse(arme, laCartouche(f, i).c_str()); delier(l); l.cran = true; l.l.force = std::max(l.l.force, BOUCLE); }
    if (f.nombre > 0) { g->change->neuf = s->b; g->change->libre = 1; g->change->tenait = 0; }
    else g->change->neuf = plein(m_.exemplaires[arme], s->l.b, g->change->loin);
    for (auto* l : {f.nombre > 0 ? nullptr : s, c, v}) if (l && !l->rompu) { delier(*l); l->cran = true; }
    articuler();
    // L'arme vient de se défaire en trois : ce qui la croisait dans ses bras se relève de nouveau.
    for (auto& p : prises_) if (p.main >= r && p.main < r+SEGMENTS) p.age = -POSE;
    // Sa main libre la quitte ; une arme longue, seulement une fois la crosse calée.
    if (vec(f.crosse).IsNearZero()) std::erase_if(prises_, [&](Saisie& p) { if (p.main != r+MAIN[0]) return false; if (p.c) ouvrir(p); return true; });
    return true;
}
bool Mecanique::enRecharge(const Body& a, const Body& b) const {
    if (a.IsStatic() || b.IsStatic()) return false;
    for (auto& g : gestes_) if (g->etape == Geste::Change) {
        const uint64 lui = uint64(g->ex), arme = uint64(g->arme); const Body* neuf = corps(g->change->neuf);
        auto croise = [&](const Body& p, const Body& q) {
            if (p.GetUserData() == lui && (q.GetUserData() == arme || &q == neuf) && std::find(g->membres, g->membres+8, p.GetID()) != g->membres+8) return true;
            return !g->tenu.IsInvalid() && p.GetID() == g->tenu && (q.GetUserData() == lui || q.GetUserData() == arme);  // le chargeur passe entre les plis de sa veste et dans le puits, que des coques pleines bouchent
        };
        // Une crosse quitte l'épaule, puis y revient, en écartant les plis de ses vêtements.
        auto epaule = [&](const Body& p, const Body& q) { return q.GetUserData() == arme && p.GetUserData() == lui && (&p == corps(m_.exemplaires[g->ex].premierGrain+THORAX) || &p == corps(m_.exemplaires[g->ex].premierGrain+COU)); };
        if ((g->change->pas == Recharge::Epaule || g->change->rend > 0) && (epaule(a, b) || epaule(b, a))) return true;
        if (croise(a, b) || croise(b, a)) return true;
    }
    return false;
}

bool Mecanique::changer(Geste& g, float dt) {
    using R = Recharge;
    R& e = *g.change;
    const auto& x = m_.exemplaires[g.ex]; const auto& o = m_.exemplaires[g.arme]; const float k = x.echelle; const int r = x.premierGrain, libre = e.libre, tient = 1-libre, gauche = r+MAIN[libre];
    const auto& f = o.actif->rechargement; const bool une = f.nombre > 0; Vive *s = coulisse(g.arme, une ? laCartouche(f, std::min(e.rang, int(f.nombre)-1)).c_str() : f.chargeur.c_str()), *c = coulisse(g.arme, f.culasse.c_str()), *v = coulisse(g.arme, f.tourne.c_str()); const bool verrou = !f.tourne.empty();
    auto prise = [&]() -> Saisie* { for (auto& p : prises_) if (p.main == gauche) return &p; return nullptr; };
    auto lacher = [&] { std::erase_if(prises_, [&](Saisie& p) { if (p.main != gauche) return false; if (p.c) ouvrir(p); return true; }); g.tenu = BodyID(); };
    if (!s || !c || !corps(s->a) || !corps(c->a) || !corps(c->b) || !corps(e.neuf) || (verrou && (!v || !corps(v->a) || !corps(v->b))) || !serre(r+MAIN[tient])) { lacher(); return false; }

    const RMat44 inv = corps(r+THORAX)->GetWorldTransform().InversedRotationTranslation();
    auto dans = [&](int m) { return (inv*corps(m)->GetWorldTransform()).ToMat44(); };
    auto borne = [](Vec3 u, float max) { const float l = u.Length(); return l > max ? u*(max/l) : u; };
    const int bati = une ? c->a : s->a;
    const Mat44 W = dans(bati), H = dans(gauche);
    // Où une main doit viser pour être là à l'heure : en avant de ce qui bouge, et décalée de ce qui lui manque encore une fois posée.
    auto viser = [&](int c, Vec3 la, Vec3 avant, Vec3 ici, float vite, float max) {
        e.va[c] += (borne((la-avant)/dt, 4*k)-e.va[c])*(1-std::exp(-dt/SUIT_MAIN));
        const float calme = e.va[c].Length()/(POSEE*k);
        e.manque[c] = borne(e.manque[c]*std::exp(-dt*OUBLIE*(1-1/(1+calme*calme)))+(la-ici)*(vite*dt/(1+calme*calme)), max*k);
        return la+e.manque[c]+e.va[c]*RETARD;
    };
    if (e.passe) { e.passe = false; e.voulue = e.de = H; for (int i = 0; i < 2; ++i) e.va[i] = e.manque[i] = Vec3::sZero(); e.vq = e.vire = Vec3::sZero(); }
    e.t += dt; e.monte += dt;
    e.regard = std::clamp(e.regard+((e.pas >= R::Leve && e.pas <= R::Enfonce) || e.pas == R::Porte || e.pas == R::Entre ? dt : -dt)/LEVE_OEIL, 0.f, 1.f);  // un coup d'œil pour présenter le plein, puis devant lui
    e.buste = std::clamp(e.buste+(e.pas == R::Ecarte || e.pas == R::Ceinture ? dt : -dt)/TOURNE_EN, 0.f, 1.f);
    for (int m = 1; m <= THORAX; ++m) { Vec3 a = angles(g.but[m]); a.SetY(a.GetY()+SE_TOURNE*adoucir(e.buste)*(m == THORAX ? .7f : .3f)); g.but[m] = plier(borner(liaisons_[g.lien[m]].l, a)); }

    const Vec3 crosse = vec(f.crosse)*o.echelle; const bool longue = !crosse.IsNearZero();
    e.precis = longue;
    const float leve = longue ? LEVE_LONGUE*std::max(1.f, e.pese/LOURDE) : LEVE_ARME;
    Mat44 prevue = W;  // l'arme, là où il la veut
    // L'arme, dans sa main droite : elle vient devant sa poitrine, le puits vers la main libre.
    const Mat44 repos = repere(g.tenue->segments[THORAX], k).InversedRotationTranslation()*repere(g.tenue->place, k);
    for (auto& p : g.tenue->prises) if (p.main == MAIN[tient]) {
        const Vec3 m = vec(p.p)*o.echelle; const Mat44 h = repos.InversedRotationTranslation()*repere(g.tenue->segments[THORAX], k).InversedRotationTranslation()*repere(g.tenue->segments[MAIN[tient]], k);
        const float u = adoucir(e.monte/leve)*(1-adoucir(e.rend/leve));
        e.tourne = std::clamp(e.tourne+(e.pas >= R::Soutient || (longue && e.pas == R::Epaule) ? dt : -dt)/TOURNE_ARME, 0.f, 1.f);
        auto angle = [](const V3& a) { return Quat::sRotation(Vec3::sAxisY(), a[0])*Quat::sRotation(Vec3::sAxisZ(), a[1])*Quat::sRotation(Vec3::sAxisX(), a[2]); };
        const Quat q = repos.GetQuaternion().SLERP(angle(f.puits).SLERP(angle(f.croisee), adoucir(e.tourne)), u);
        const Vec3 part = repos*m, vient = e.cale.IsNearZero() ? vec(f.tient)*k-q*(longue ? crosse-m : Vec3::sZero()) : e.cale-q*(crosse-m);
        const float haut = longue ? std::clamp(((repos*crosse).GetY()/k-f.tient[1]-.2f)/.1f, 0.f, 1.f) : 0.f, sort = u+haut*u*(1-u), tombe = u-haut*u*(1-u);  // une crosse sort de l'épaule par le côté avant de descendre : droit en bas, elle restait accrochée à ses vêtements
        const Vec3 la(part.GetX()+(vient-part).GetX()*u, part.GetY()+(vient-part).GetY()*tombe, part.GetZ()+(vient-part).GetZ()*sort);
        prevue = Mat44::sRotationTranslation(q, la-q*m);
        e.leve = u; e.suit[tient] = true; e.suit[libre] = false;
        if (longue && !e.guide) {
            const Quat haute = angle(f.croisee);
            for (auto& s : g.tenue->prises) for (int i = 0; i < 2; ++i) if (s.main == MAIN[i]) {
                const Vec3 a = vec(s.p)*o.echelle; const Mat44 main = repere(g.tenue->place, k).InversedRotationTranslation()*repere(g.tenue->segments[s.main], k);
                std::copy(g.bras[i], g.bras[i]+4, e.part_[i]); float mieux = 1e9f; for (int n = 0; n < 4; ++n) e.part_[i][n] = angles(g.rel[EPAULE[i]+n]);
                Vec3 avant[4]; std::copy(g.bras[i], g.bras[i]+4, avant);
                for (float coude : {0.f, .8f, 1.3f}) {
                    std::copy(avant, avant+4, g.bras[i]); g.bras[i][2].SetZ(std::max(avant[2].GetZ(), coude));
                    const float r = atteindre(g, i, vec(liaisons_[g.lien[EPAULE[i]]].l.lieu)*k, main.InversedRotationTranslation()*a, vec(f.tient)*k+haute*(a-crosse), (haute*main.GetQuaternion()).Normalized(), 20);
                    if (r < mieux-.002f) { mieux = r; std::copy(g.bras[i], g.bras[i]+4, e.fin[i]); }
                }
                std::copy(e.part_[i], e.part_[i]+4, g.bras[i]);
            }
            e.guide = true;
        }
        for (auto& p : prises_) if (longue && p.main == r+MAIN[tient] && (corps(p.main)->GetWorldTransform()*p.paume-corps(p.objet)->GetWorldTransform()*p.manche).Length() > GLISSE*k) e.manque[tient] *= std::exp(-dt/SUIT_MAIN);  // l'arme calée ne vient pas plus loin : insister ne ferait que sortir la main de la poignée
        // Sa main sur la pompe la tire, puis la repousse : elle glisse avec elle.
        Mat44 M = W;
        if (une) {
            if (e.ouverte && c->cran) { delier(*c); c->cran = false; articuler(); }
            e.tire = std::clamp(e.tire+(e.ouverte ? dt : -dt)/POMPE, 0.f, 1.f); M = dans(c->b);
        }
        const Vec3 glisse = une ? q*(vec(c->l.axe)*((adoucir(e.tire)*(f.ouvre+.008f)-.004f)*k)) : Vec3::sZero();
        const Vec3 visee = viser(tient, la+glisse, e.commence && e.tenait == tient ? e.arme : la+glisse, M*m, RATTRAPE_ARME, .06f); e.arme = la+glisse; e.tenait = tient; e.avance = visee-la-glisse;
        atteindre(g, tient, vec(liaisons_[g.lien[EPAULE[tient]]].l.lieu)*k, h.InversedRotationTranslation()*m, visee, (q*h.GetQuaternion()).Normalized(), 3);
    }

    // La main libre : où sa paume doit être, et comment elle est tournée.
    struct But { Vec3 paume, la; Quat q; };
    struct Tenir { Quat q; Vec3 paume, manche; };
    // Par où il sort : tout droit, ou en basculant d'abord autour de son crochet. `chemin` : où il en est après s mètres, vu de l'arme ; u : ce vers quoi il monte.
    const bool bascule = s->l.genre == Genre::Charniere; const float sens = -s->l.min > s->l.max ? -1.f : 1.f, penche = std::min(PENCHE, std::max(-s->l.min, s->l.max)), bout = bascule ? BASCULE*k : std::max(-s->l.min, s->l.max);
    const Vec3 lieu = vec(s->l.lieu), pivot = vec(s->l.axe)*sens, u = bascule ? (lieu-vec(f.dessous)*o.echelle).Normalized() : -pivot;
    auto chemin = [&](float d) {
        if (!bascule) return Mat44::sTranslation(-u*d);
        const Quat q = Quat::sRotation(pivot, std::min(d/bout, 1.f)*penche);
        return Mat44::sRotationTranslation(q, lieu-q*lieu-u*std::max(d-bout, 0.f));
    };
    const Vec3 avant = (Vec3::sAxisX()-u*u.GetX()).Normalized();
    auto tournee = [](Vec3 pouce, Vec3 bras, Vec3 paume) { return Mat44(Vec4(pouce, 0), Vec4(bras, 0), Vec4(paume, 0), Vec4(0, 0, 0, 1)).GetQuaternion().Normalized(); };
    const Tenir CHARGEUR{tournee(u.Cross(avant), -avant, u), PAUME*k, vec(f.dessous)*o.echelle}, VIDE{(Quat::sRotation(u, f.flanc)*CHARGEUR.q).Normalized(), CHARGEUR.paume, CHARGEUR.manche};  // le vide se prend par le côté, là où l'autre main laisse passer le bras
    const Tenir CULASSE{(Quat::sRotation(Vec3::sAxisX(), f.dessus)*tournee(-Vec3::sAxisX(), -Vec3::sAxisZ(), -Vec3::sAxisY())).Normalized(), POING*k, vec(f.dents)*o.echelle};
    auto vers = [&](const Mat44& objet, const Tenir& p, Vec3 decale) { return But{p.paume, objet*(p.manche+decale), (objet.GetQuaternion()*p.q).Normalized()}; };
    auto mener = [&](const Mat44& objet) { auto& p = *prise(); return But{p.paume, objet*p.manche, (objet.GetQuaternion()*p.orientation).Normalized()}; };
    auto pousse = [&](float d, Vec3 loin) { return W*chemin(d)*Mat44::sTranslation(-loin); };
    auto suite = [&](R::Pas p) { e.pas = p; e.t = 0; e.de = e.voulue; };
    auto attraper = [&](int m, const Tenir& p, Vec3 decale, float pince = PINCE) {
        const Mat44 M = dans(m); const Vec3 la = M*(p.manche+decale);
        if ((la-H*p.paume).Length() > pince*k) return false;
        prises_.push_back({gauche, m, H.InversedRotationTranslation()*la, p.manche+decale, (M.GetQuaternion().Conjugated()*H.GetQuaternion()).Normalized(), FORCE_MAIN*k*k, .06f*k, Vec3::sZero(), Vec3::sZero(), Vec3::sZero()});
        prises_.back().leger = true; e.objet = M; g.tenu = corps(m)->GetID(); m_.monde.GetBodyInterfaceNoLock().InvalidateContactCache(g.tenu);
        serrer();
        return true;
    };
    // Le verrou : d'abord tourné, puis tiré. `tournee`, sa paume vers où elle regarde, l'avant-bras vers l'arrière.
    auto miroir = [&](Vec3 p) { return libre ? Vec3(p.GetX(), p.GetY(), -p.GetZ()) : p; };
    auto manie = [&] {
        const Vec3 n = vec(f.paume).NormalizedOr(Vec3::sAxisY()), z = libre ? -n : n, bras = (-Vec3::sAxisX()+n*n.GetX()).Normalized();
        return Tenir{tournee(bras.Cross(z), bras, z), miroir(POING)*k, vec(f.dents)*o.echelle};
    };
    auto ouvert = [&](float a, float d) { const Vec3 ou = vec(v->l.lieu)*o.echelle, axe = vec(v->l.axe); const Quat q = Quat::sRotation(axe, a); return dans(v->a)*Mat44::sRotationTranslation(q, ou-q*ou+axe*d); };
    auto angle = [&] { Quat q = (dans(v->a).GetQuaternion().Conjugated()*dans(v->b).GetQuaternion()).Normalized(); if (q.GetW() < 0) q = -q; return 2*std::atan2(q.GetXYZ().Dot(vec(v->l.axe)), q.GetW()); };
    // Le plein se prend droit à la ceinture ; en l'amenant, sa main pivote dessous pour que le bras vienne par le côté, comme elle avait pris le vide.
    auto pivoter = [&](float t) {
        auto* p = prise(); const float a = f.flanc*adoucir(t/PIVOTE);
        if (!p || !p->c || a == e.pivote) return;
        p->orientation = (Quat::sRotation(u, a-e.pivote)*p->orientation).Normalized(); e.pivote = a;
        static_cast<SixDOFConstraint*>(p->c.GetPtr())->SetTargetOrientationBS(p->orientation.Conjugated());
    };
    // Où en est une pièce sur sa glissière, de côté, et de combien elle est de travers.
    auto course = [&](const Vive& l, int b, Vec3 chez) {
        const Mat44 A = dans(l.a), B = dans(b); const Vec3 d = A.InversedRotationTranslation()*(B*chez)-vec(l.l.lieu);
        return d.Dot(vec(l.l.axe));
    };
    // Le chargeur : de combien il est sorti ; à côté de son chemin, et de travers.
    struct Sorti { float d, cote, travers; };
    auto sorti = [&](int b, Vec3 loin) {
        const Mat44 A = dans(s->a), B = dans(b); const Vec3 d = A.InversedRotationTranslation()*(B*(lieu+loin))-lieu; Quat q = (A.GetQuaternion().Conjugated()*B.GetQuaternion()).Normalized(); if (q.GetW() < 0) q = -q;
        if (!bascule) return Sorti{-d.Dot(u), (d+u*-d.Dot(u)).Length(), 2*std::acos(std::min(1.f, q.GetW()))};
        const float a = 2*std::atan2(q.GetXYZ().Dot(pivot), q.GetW()), v = std::min(a, penche);
        return Sorti{v/penche*bout, d.Length(), (q.GetXYZ()-pivot*q.GetXYZ().Dot(pivot)).Length()*2+a-v};
    };
    auto cran = [&](Vive& l, bool ferme) {
        delier(l); l.cran = ferme; articuler();
        if (ferme) bruits_.push_back({false, heure_, l.a, l.b, Vec3(corps(l.b)->GetCenterOfMassPosition()), .05f, .6f, .05f});
    };
    if (une) for (auto& l : liaisons_) if (l.ex == g.arme && l.rentre > 0 && !l.cran && course(l, l.b, l.chez()) < .0015f*k) cran(l, true);
    if (une && e.pas == R::Reprend && std::none_of(liaisons_.begin(), liaisons_.end(), [&](auto& l) { return l.ex == g.arme && l.rentre > 0 && !l.cran; })) e.ouverte = false;  // la dernière en place, il referme
    if (une && !e.ouverte && !c->cran && e.tire == 0 && course(*c, c->b, c->chez()) < .001f*k) cran(*c, true);
    // Une cartouche : deux doigts la prennent près du culot, la tirent de sa boucle, la couchent devant la fenêtre et l'y poussent.
    auto pincee = [&] {
        Vec3 premiere = Vec3::sZero(); for (auto& l : o.actif->liaisons) if (l.id == f.chargeur) premiere = vec(l.lieu);
        return Tenir{(Quat::sRotation(Vec3::sAxisZ(), f.flanc)*manie().q).Normalized(), miroir(DOIGTS)*k, (vec(f.dessous)-premiere)*o.echelle+vec(s->l.lieu)};
    };
    const Quat COUCHEE = Quat::sRotation(Vec3::sAxisZ(), .5f*JPH_PI); const Vec3 fenetre = vec(f.fenetre)*o.echelle;
    auto devant = [&](float loin) { return W*Mat44::sRotationTranslation(COUCHEE, fenetre+Vec3(0, 0, loin*k)-COUCHEE*vec(s->l.lieu)); };
    const Quat ceinture = (dans(e.neuf).GetQuaternion()*CHARGEUR.q).Normalized();
    if (!e.commence) { e.commence = true; e.voulue = e.de = H; if (s->rompu && !une) suite(R::Ceinture); }
    if (!prise()) { if (e.pas == R::Tire || (e.pas >= R::Leve && e.pas <= R::Enfonce) || (e.pas >= R::Souleve && e.pas <= R::Rabat) || e.pas > R::Cueille) return false; }
    if (e.t > BLOQUE) { lacher(); return false; }

    But but{}; float duree = .1f;  // s, à venir de là où il était
    bool ouverte = !prise(); e.ensemble = false;
    switch (e.pas) {
        case R::Epaule:
            if (!longue || !prise()) { suite(R::Monte); but = {PAUME*k, e.voulue*(PAUME*k), e.voulue.GetQuaternion()}; break; }
            but = mener(prevue); duree = .01f; e.ensemble = true;
            if (e.t > leve && (W*crosse-prevue*crosse).Length() < .06f*k) {  // la crosse sous le bras : la main libre peut partir
                const int t = r+THORAX; e.cale = W*crosse;
                prises_.push_back({t, bati, e.cale, crosse, (W.GetQuaternion().Conjugated()).Normalized(), SERRE_CROSSE*k*k, .08f*k, Vec3::sZero(), Vec3::sZero(), Vec3::sZero()});
                prises_.back().leger = prises_.back().cale = true; lacher(); serrer(); e.ouverte = une; suite(une ? R::Cueille : R::Monte);
                but = {PAUME*k, e.voulue*(PAUME*k), e.voulue.GetQuaternion()};
            }
            break;
        case R::Monte: but = vers(W, VIDE, -u*.05f*k); duree = longue ? .25f : leve; if (e.t >= duree) suite(R::Saisit); break;
        case R::Saisit: but = vers(W, VIDE, Vec3::sZero()); duree = .14f; if (e.t > .1f && attraper(s->b, VIDE, s->decale)) { cran(*s, false); suite(R::Tire); } break;
        case R::Tire: {
            but = mener(pousse(adoucir(e.t/.26f)*(bout+SORTI*k), s->decale));
            if (!s->rompu && sorti(s->b, s->decale).d > DEHORS_DE*bout) { s->rompu = true; articuler(); }
            if (e.t > .28f && s->rompu) suite(R::Ecarte);
            break;
        }
        case R::Ecarte: {
            duree = .34f;
            if (auto* p = prise()) {
                but = {p->paume, TOMBE*k, ceinture};
                const Vec3 paume = corps(gauche)->GetRotation()*Vec3::sAxisZ();
                if (e.t > .2f && (paume.GetY() < -.25f || e.t > duree+.1f)) { lacher(); suite(R::Ceinture); }
            } else suite(R::Ceinture);
            if (!prise()) but = {PAUME*k, e.voulue*(PAUME*k), e.voulue.GetQuaternion()};
            break;
        }
        case R::Ceinture: {
            const float d = .06f*(1-adoucir((e.t-.24f)/.14f)); but = vers(dans(e.neuf), CHARGEUR, e.loin-u*d*k); duree = .3f;
            if (e.t > .36f && attraper(e.neuf, CHARGEUR, e.loin, longue ? .03f : PINCE)) {
                const auto lui = ensemble(m_.corpsDe[e.neuf]);
                std::erase_if(prises_, [&](Saisie& p) { if (m_.grains[p.main].segment() || std::find(lui.begin(), lui.end(), m_.corpsDe[p.objet]) == lui.end()) return false; if (p.c) ouvrir(p); return true; });
                suite(R::Leve);
            }
            break;
        }
        case R::Leve: pivoter(e.t); but = mener(Mat44::sTranslation(Vec3(.02f, .10f, -.03f)*k)*e.objet); duree = .18f; if (e.t > duree) suite(R::Amene); break;
        case R::Amene: {
            pivoter(e.t+.18f);
            but = mener(pousse(bout+ENTREE*k, e.loin)); duree = .42f;
            const auto la = sorti(e.neuf, e.loin); const float cote = bascule ? std::abs(la.cote-ENTREE*k) : la.cote;
            if (e.t > duree && cote < .007f*k && la.travers < .17f) suite(R::Engage);
            break;
        }
        case R::Engage: {
            but = mener(pousse(bout+ENTREE*k-adoucir(e.t/.16f)*(ENTREE*k+.18f*bout), e.loin));
            const auto la = sorti(e.neuf, e.loin);
            if (la.d < LEVRES*bout && la.cote < (longue ? .008f : .005f)*k && la.travers < .14f) { s->b = e.neuf; s->decale = e.loin; s->rompu = s->cran = false; articuler(); e.part = la.d; suite(R::Enfonce); }
            break;
        }
        case R::Enfonce:
            but = mener(pousse(e.part*(1-adoucir(e.t/.13f))-.003f*k-std::clamp(e.t-.16f, 0.f, .3f)*.1f*k, e.loin));  // il pousse plus fort tant que le cran ne prend pas
            if (sorti(s->b, e.loin).d < .0015f*k) { cran(*s, true); lacher(); suite(verrou ? R::Soutient : R::Culasse); but = {PAUME*k, e.voulue*(PAUME*k), e.voulue.GetQuaternion()}; }
            break;
        case R::Soutient:
        case R::Reprend: {  // elle revient par le côté : tombée du dessus, elle restait prise sur l'arme
            const Poignee* p = nullptr; for (auto& q : g.tenue->prises) if (q.main == MAIN[libre] && q.force > 0) p = &q;
            if (!p || prise()) {
                if (e.pas == R::Soutient) {  // l'arme bien tenue de là, l'autre main peut quitter la poignée
                    e.libre = 1; e.passe = true; suite(R::Culasse);
                    std::erase_if(prises_, [&](Saisie& p) { if (p.main != r+MAIN[1]) return false; if (p.c) ouvrir(p); return true; }); serrer();
                    return true;
                }
                // Puis il la ramène à sa place.
                if (une && !c->cran && e.t < REFERME) { but = p ? mener(prevue) : But{PAUME*k, e.voulue*(PAUME*k), e.voulue.GetQuaternion()}; break; }
                if (e.rend <= 0) std::erase_if(prises_, [&](Saisie& p) { if (!p.cale || p.main != r+THORAX) return false; if (p.c) ouvrir(p); return true; });
                g.sur = nullptr; e.rend += dt; if (e.rend > leve && (!une || c->cran)) return false;
                e.ensemble = p != nullptr; but = p ? mener(prevue) : But{PAUME*k, e.voulue*(PAUME*k), e.voulue.GetQuaternion()};
                break;
            }
            duree = .28f;
            const Vec3 m = vec(p->p)*o.echelle; const Mat44 h = repere(g.tenue->place, k).InversedRotationTranslation()*repere(g.tenue->segments[MAIN[libre]], k);
            but = vers(W, {h.GetQuaternion(), h.InversedRotationTranslation()*m, m}, miroir(Vec3(0, -.03f, -.06f))*(k*(1-adoucir((e.t-.2f)/.14f))));
            if (e.t > .34f && (W*m-H*but.paume).Length() < .012f*k) refermer(g, dt);
            break;
        }
        case R::Culasse: {
            if (verrou) {
                const float d = 1-adoucir((e.t-.2f)/.12f); but = vers(dans(c->b), manie(), -vec(f.paume)*(.05f*d*k)); duree = .28f;
                if (e.t > .32f && attraper(c->b, manie(), Vec3::sZero())) { cran(*v, false); suite(R::Souleve); }
                break;
            }
            const float d = 1-adoucir((e.t-.22f)/.14f); but = vers(dans(c->b), CULASSE, Vec3(0, .05f, -.02f)*d*k); duree = .3f;
            if (e.t > .34f && attraper(c->b, CULASSE, Vec3::sZero())) { cran(*c, false); suite(R::Ramene); }
            break;
        }
        case R::Cueille: {
            const float d = 1-adoucir((e.t-.18f)/.1f); const Tenir p = pincee(); but = vers(dans(s->b), p, -vec(f.paume)*(.05f*d*k)); duree = .26f;
            if (e.t > .28f && attraper(s->b, p, Vec3::sZero(), e.t > .36f ? PINCE : .01f)) { cran(*s, false); suite(R::Sort); }
            break;
        }
        case R::Sort:
            but = mener(dans(s->a)*Mat44::sTranslation(vec(s->l.axe)*(adoucir(e.t/.13f)*.065f*k)));
            if (!s->rompu && course(*s, s->b, s->chez()) > .042f*k) { s->rompu = true; articuler(); }
            if (e.t > .13f && s->rompu) suite(R::Porte);
            break;
        case R::Porte: {
            const Mat44 la = devant(DEVANT); but = mener(la); duree = .28f;
            const Mat44 S = dans(s->b); const Vec3 c0 = vec(s->l.lieu);
            if (e.t > .26f && (S*c0-la*c0).Length() < .025f*k && std::abs(S.GetQuaternion().Dot(la.GetQuaternion())) > .99f) suite(R::Entre);
            break;
        }
        case R::Entre: {
            but = mener(devant(DEVANT*(1-adoucir(e.t/.1f))-.004f*std::min(e.t/.1f, 2.f)));
            const Vec3 c0 = vec(s->l.lieu), la = W.InversedRotationTranslation()*(dans(s->b)*c0);
            if (la.GetZ() > fenetre.GetZ()+.003f*k || std::abs(la.GetX()-fenetre.GetX()) > .012f*k || std::abs(la.GetY()-fenetre.GetY()) > .006f*k) break;
            // Entrée : le mécanisme la prend et la mène à sa place.
            const Vec3 loge = vec(f.loges[std::min(e.rang, 2)])*o.echelle, d = la-loge; const float loin = d.Length(); const Vec3 axe = loin > 1e-4f ? d/loin : Vec3::sAxisX();
            s->a = bati; for (int i = 0; i < 3; ++i) { s->l.lieu[i] = loge[i]; s->l.axe[i] = axe[i]; }
            s->decale = c0-loge; s->vire = COUCHEE.Conjugated(); s->l.min = -.002f*k; s->l.max = loin+.01f*k; s->l.force = 600; s->rentre = RENTRE; s->rompu = s->cran = false;
            lacher(); articuler(); suite(++e.rang < int(f.nombre) ? R::Cueille : R::Reprend);
            but = {POING*k, e.voulue*(POING*k), e.voulue.GetQuaternion()};
            break;
        }
        case R::Souleve:
            but = mener(ouvert(adoucir(e.t/.14f)*(f.leve+.1f), 0));
            if (angle() > f.leve*.95f) { cran(*c, false); suite(R::Ramene); }
            break;
        case R::Ramene:
            if (verrou) {
                but = mener(ouvert(f.leve, adoucir(e.t/.16f)*1.1f*f.ouvre*k));
                if (course(*c, c->b, c->chez()) > f.ouvre*k) suite(R::Repousse);
                break;
            }
            but = mener(W*Mat44::sTranslation(vec(c->l.axe)*(adoucir(e.t/.12f)*1.5f*f.ouvre*k)));
            if (course(*c, c->b, c->chez()) > f.ouvre*k) { if (f.raccompagne > 0) { suite(R::Repousse); break; } lacher(); suite(R::Ferme); but = {POING*k, e.voulue*(POING*k), e.voulue.GetQuaternion()}; }
            break;
        case R::Repousse:
            if (!verrou) {
                but = mener(W*Mat44::sTranslation(vec(c->l.axe)*(f.ouvre*k*(1-adoucir(e.t/.12f))-.004f*k)));
                if (course(*c, c->b, c->chez()) < .001f*k) { cran(*c, true); lacher(); suite(R::Reprend); but = {POING*k, e.voulue*(POING*k), e.voulue.GetQuaternion()}; }
                break;
            }
            but = mener(ouvert(f.leve, f.ouvre*k*(1-adoucir(e.t/.14f))-.004f*k));
            if (course(*c, c->b, c->chez()) < .001f*k) { cran(*c, true); suite(R::Rabat); }
            break;
        case R::Rabat:
            but = mener(ouvert(f.leve*(1-adoucir(e.t/.14f))-.08f, 0));
            if (angle() < .02f) { cran(*v, true); lacher(); suite(R::Reprend); but = {miroir(POING)*k, e.voulue*(miroir(POING)*k), e.voulue.GetQuaternion()}; }
            break;
        case R::Ferme:
            but = vers(W, CULASSE, Vec3(-.03f, .04f, -.03f)*k); duree = .12f;
            if (course(*c, c->b, c->chez()) < .001f*k) { cran(*c, true); suite(R::Reprend); }
            break;
    }
    if (ouverte && !prise()) mains.demander(g.ex, libre, Mains::Ouverte, .75f);
    const float w = adoucir(e.t/duree);
    const Vec3 la = (1-w)*(e.de*but.paume)+w*but.la; Quat q = e.de.GetQuaternion().SLERP(but.q, w).Normalized();
    if (longue) {  // presque un demi-tour : la paume passe en regardant son autre main, jamais en dehors, où le poignet ne va pas
        Quat d = (but.q*e.de.GetQuaternion().Conjugated()).Normalized();
        auto part = [&](const Quat& d, float w) { const float s = d.GetXYZ().Length(); return s < 1e-4f ? e.de.GetQuaternion() : (Quat::sRotation(d.GetXYZ()/s, 2*std::atan2(s, d.GetW())*w)*e.de.GetQuaternion()).Normalized(); };
        if (e.t < 1.5f*dt || e.detour.LengthSq() < .5f) {
            if (d.GetW() < 0) d = -d;
            if (d.GetW() < .4f && (part(d, .5f)*Vec3::sAxisZ()).GetZ()*(libre ? -1.f : 1.f) < 0) d = -d;
        } else if (d.Dot(e.detour) < 0) d = -d;
        e.detour = d; q = part(d, w);
    }
    const Vec3 avantLa = e.voulue*but.paume;
    Quat pas = q*e.voulue.GetQuaternion().Conjugated(); if (pas.GetW() < 0) pas = -pas;
    e.vq += (borne(pas.GetXYZ()*(2/dt), 12)-e.vq)*(1-std::exp(-dt/SUIT_MAIN));
    e.voulue = Mat44::sRotationTranslation(q, la-q*but.paume);
    const Vec3 ici = prise() ? dans(prise()->objet)*prise()->manche : H*but.paume;
    e.suit[libre] = e.ensemble;
    if (e.ensemble) {  // deux mains sur la même arme visent ensemble : chacune son avance, elles se l'arrachaient
        e.va[libre] = e.va[tient]; e.manque[libre] = e.vire = e.vq = Vec3::sZero(); e.voulue = Mat44::sRotationTranslation(but.q, but.la-but.q*but.paume);
        atteindre(g, libre, vec(liaisons_[g.lien[EPAULE[libre]]].l.lieu)*k, but.paume, but.la+e.avance, but.q, 3);
        return true;
    }
    const Vec3 visee = viser(libre, la, avantLa, ici, RATTRAPE_MAIN, .07f);
    Quat d = q*H.GetQuaternion().Conjugated(); if (d.GetW() < 0) d = -d;
    e.vire = borne(e.vire*std::exp(-dt*OUBLIE*(1-1/(1+e.va[libre].LengthSq()/(POSEE*POSEE*k*k))))+2*d.GetXYZ()*(RATTRAPE_MAIN*dt/(1+e.va[libre].LengthSq()/(POSEE*POSEE*k*k))), .5f);
    const Vec3 tourner = e.vire+e.vq*RETARD; const float vire = tourner.Length();
    e.precis = longue && (e.pas < R::Ecarte || e.pas > R::Leve);
    atteindre(g, libre, vec(liaisons_[g.lien[EPAULE[libre]]].l.lieu)*k, but.paume, visee, vire > 1e-5f ? (Quat::sRotation(tourner/vire, vire)*q).Normalized() : q, 3);
    return true;
}
