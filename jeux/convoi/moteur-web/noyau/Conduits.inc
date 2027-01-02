// Un foyer fermé et son tuyau, déclarés dans `conduits` de la fiche : ce qui brûle dans la boîte y reste, puis la fumée sort au bout.
// Inclus dans Feu::Interne. Le tirage ne vaut que si la boîte et le bout tiennent encore au même corps, le bout plus haut que la boîte ;
// un conduit dont la sortie tombe dans l'entrée d'un autre s'y verse (le poêle, puis le tuyau du toit).
static constexpr float SEJOUR = .4f;                 // s dans le foyer, le temps que la flamme se voie et s'éteigne (estimation)
static constexpr float JET = 1.2f, SORT_T = 160;     // m/s et degrés au-dessus de l'air, à la sortie d'un petit poêle à bois (ordre de grandeur)
struct Tuyau { int ex, foyer, bout; Conduit c; bool tire = false, la = false, entier = true; float jet = JET; Pose boite, haut; std::vector<std::pair<float, int>> le_long; V3 ouvert{}; };  // le_long : ses parois de bas en haut ; ouvert : d'où la fumée sort à cette heure
std::vector<Tuyau> tuyaux;
void conduit(int ex, const std::vector<Grain>& tous, const Actif& a, const Conduit& c, float e) {
    Tuyau o{ex, -1, -1, c}; o.c.centre = c.centre * e; o.c.demi = c.demi * e; o.c.sortie = c.sortie * e; o.c.rayon *= e;
    float da = 1e9f, db = 1e9f;
    for (size_t i = 0; i < tous.size(); ++i) if (tous[i].exemplaire == ex) {
        if (float d = norme(tous[i].centre - o.c.centre); tous[i].piece == c.foyer && d < da) da = d, o.foyer = int(i);
        if (float d = norme(tous[i].centre - o.c.sortie); tous[i].piece == c.bout && d < db) db = d, o.bout = int(i);
    }
    // La première paroi qui manque entre la boîte et le bout est l'endroit où il est ouvert ; on garde le bas de chacune.
    const float bas = o.c.centre[1] + o.c.demi[1];
    for (size_t i = 0; i < tous.size(); ++i) if (const V3 p = tous[i].centre; tous[i].exemplaire == ex && int(i) != o.foyer && p[1] > bas && p[1] < o.c.sortie[1] && std::hypot(p[0] - o.c.sortie[0], p[2] - o.c.sortie[2]) < 1.6f * o.c.rayon) {
        float y = p[1]; for (auto& q : a.morceaux[tous[i].morceau].coque) y = std::min(y, q[1] * e); o.le_long.push_back({std::max(y, bas), int(i)}); }
    std::sort(o.le_long.begin(), o.le_long.end());
    if (o.foyer >= 0 && o.bout >= 0) tuyaux.push_back(o);
}
static bool dans(const Tuyau& o, V3 p) { V3 q = deplacer(o.boite, p) - o.c.centre; return std::fabs(q[0]) <= o.c.demi[0] && std::fabs(q[1]) <= o.c.demi[1] && std::fabs(q[2]) <= o.c.demi[2]; }
void tirer() {
    V3 ce, vi; int a, b;
    for (auto& o : tuyaux) {
        o.tire = false; o.la = monde.grain(o.foyer, o.boite, ce, vi, a); if (!o.la) continue;
        V3 bout = o.c.sortie; Pose q; o.entier = true;
        for (auto& [y, g] : o.le_long) if (!monde.grain(g, q, ce, vi, b) || b != a) { bout[1] = y; o.entier = false; break; }
        if (o.entier && !(monde.grain(o.bout, o.haut, ce, vi, b) && a == b)) continue;
        o.ouvert = placer(o.entier ? o.haut : o.boite, bout); o.jet = JET * std::sqrt(borne((bout[1] - o.c.centre[1]) / std::max(.01f, o.c.sortie[1] - o.c.centre[1]), .1f, 1));  // il tire comme la racine de sa hauteur
        o.tire = o.ouvert[1] > placer(o.boite, o.c.centre)[1] + .5f * norme(bout - o.c.centre);  // couché, il ne tire plus
    }
    // Bouché par ce qu'on a posé dessus (on regarde depuis l'intérieur : ce qui est posé s'enfonce un peu), sauf s'il se verse dans un autre : la fumée ressort par la boîte.
    for (auto& o : tuyaux) if (o.tire && o.entier) { bool verse = false; for (auto& u : tuyaux) verse |= &u != &o && u.tire && dans(u, o.ouvert);
        int couvert = 0; if (!verse) for (int k = 0; k < 5; ++k) couvert += monde.rayon(o.ouvert + V3{k < 4 ? (k & 1 ? .6f : -.6f) * o.c.rayon : 0, -.5f * o.c.rayon, k < 4 ? (k & 2 ? .6f : -.6f) * o.c.rayon : 0}, {0, 1, 0}, 2 * o.c.rayon, o.ex) >= 0;
        if (couvert > 2) o.tire = false; }
    for (size_t i = 0, n = bs.size(); i < n; ++i) {
        auto& x = bs[i]; if (x.genre != BOIS || x.lot >= 0) continue;
        if (x.conduit == -2) continue;
        int k = x.conduit; if (k < 0) for (size_t j = 0; j < tuyaux.size() && k < 0; ++j) if (tuyaux[j].tire && dans(tuyaux[j], x.p)) k = int(j);
        if (k < 0 || !tuyaux[k].tire) { x.conduit = -1; continue; }
        if (x.conduit < 0) { x.conduit = k; x.entre = x.age; }
        if (x.age - x.entre < SEJOUR) { auto& o = tuyaux[k]; V3 q = deplacer(o.boite, x.p) - o.c.centre; for (int j = 0; j < 3; ++j) q[j] = borne(q[j], -.8f * o.c.demi[j], .8f * o.c.demi[j]); x.p = placer(o.boite, q + o.c.centre); x.v = x.v * .9f; continue; }
        V3 p = tuyaux[k].ouvert;
        for (size_t tour = 0; tour < tuyaux.size(); ++tour) { int j = 0; while (j < int(tuyaux.size()) && !(j != k && tuyaux[j].tire && dans(tuyaux[j], p))) ++j; if (j == int(tuyaux.size())) break; k = j; p = tuyaux[k].ouvert; }
        const float suie = x.suie, r = tuyaux[k].c.rayon; x.m = -1;
        bouffee(p, {deuxCotes() * .1f, tuyaux[k].jet, deuxCotes() * .1f}, r, T0 + SORT_T, 0, BOIS, suie);   // le numéro neuf garde la liste en ordre
        bs.back().conduit = -2;   // déjà passée
    }
    std::erase_if(bs, [](const B& x) { return x.m < 0; });
}
// Une flamme née dans la boîte y tient : on la voit par la porte et par les trous, jamais au-dessus du couvercle.
void contenir(FoyerFeu& x) {
    x.clos = false;
    for (auto& o : tuyaux) if (o.la && dans(o, x.p)) {
        const float large = std::min(o.c.demi[0], o.c.demi[2]), haut = placer(o.boite, o.c.centre + V3{0, o.c.demi[1], 0})[1] - x.p[1];
        x.large = std::min(x.large, .85f * large); x.monte = std::min(x.monte, .5f * haut); x.haut = std::min(x.haut, .72f * std::max(.05f, haut)); x.clos = true; return;
    }
}
