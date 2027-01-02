#include "Plan.hpp"

namespace ep {
void Plan::ranger() {
    for (auto& f : fosses) { f.x0 = f.z0 = 1e9f; f.x1 = f.z1 = -1e9f; for (auto& p : f.l) f.x0 = std::min(f.x0, p[0]), f.x1 = std::max(f.x1, p[0]), f.z0 = std::min(f.z0, p[1]), f.z1 = std::max(f.z1, p[1]); }
    parCase.assign(32 * 32, {}); for (size_t k = 0; k < trous.size(); ++k) { auto& c = trous[k]; const float r = 1.7f * c.r; auto q = [](float v) { return std::clamp(int((v + 256) / 16), 0, 31); }; for (int j = q(c.z - r); j <= q(c.z + r); ++j) for (int i = q(c.x - r); i <= q(c.x + r); ++i) parCase[size_t(j * 32 + i)].push_back(int(k)); }
}

float Plan::socle(float x, float z) const {
    const float X = x / T, Z = z / T, u = ecart(x, z), a = std::fabs(u); auto doux = [&](float m, int k) { return .5f + .5f * b(X / m, Z / m, k); }; auto crete = [&](float m, int k) { return 1 - std::fabs(.72f * o(X / m + .45f * o(X / (.6f * m), Z / (.6f * m), k + 7), Z / m + .45f * o(X / (.6f * m), Z / (.6f * m), k + 9), k) + .28f * o((.8f * X + .6f * Z) / (.45f * m), (.8f * Z - .6f * X) / (.45f * m), k + 11)); };  // ni droite ni à angle droit
    switch (t.genre) {
    case Terrain::Vallee: return reliefVallee(x, z);
    case Terrain::Prairie: return 1.2f + (3 + 11 * R) * doux(88, 1) + 1.4f * R * b(X / 26, Z / 26, 5);
    case Terrain::Foret: return 1.4f + (3 + 15 * R) * doux(72, 1) + (.5f + 1.6f * R) * b(X / 21, Z / 21, 5);
    case Terrain::Savane: return 1 + (1.5f + 6 * R) * doux(110, 1) + .6f * R * b(X / 24, Z / 24, 5);
    case Terrain::Village: return 1.2f + (1.6f + 6 * R) * doux(95, 1) + .6f * R * b(X / 28, Z / 28, 5);
    case Terrain::Neige: return 1.3f + (3 + 14 * R) * doux(80, 1) + (.5f + R) * b(X / 30, Z / 30, 5);
    // Un plateau labouré : la terre y reste assez haute pour qu'on y creuse.
    case Terrain::ChampDeBataille: return 3 + (.9f + 3.2f * R) * doux(105, 1) + (.35f + .5f * R) * b(X / 19, Z / 19, 5) + .16f * b(X / 5.5f, Z / 5.5f, 9);
    // Des dunes en travers du vent : dos long et doux d'un côté, face courte de l'autre, crête nette.
    case Terrain::Desert: {
        const float c = .87f, s = .5f, p = c * X + s * Z + 15 * o(X / 60, Z / 60, 3), q = -s * X + c * Z, m = 62; const float f = p / m + .35f * o(q / 85, .5f, 4), k = f - std::floor(f), forme = k < .72f ? lisse(k / .72f) : 1 - lisse((k - .72f) / .28f);
        return .9f + (2.4f + 9 * R) * forme * (.35f + .65f * (.5f + .5f * o(X / 120, Z / 120, 5))) + (1 + 3 * R) * doux(150, 6) + .22f * b(X / 9, Z / 9, 7);
    }
    // Un fond large, puis la paroi en trois ressauts, et le plateau.
    case Terrain::Canyon: {  // un petit canyon reste assez large pour qu'on voie le fond du premier ressaut
        const float cote = u > 0 ? 0.f : 1.f, large = (u > 0 ? 58 : 66) + 15 * o(X / 74, 3.5f + cote, 1) + 6 * o(X / 21, 5.5f + cote, 2); float haut; const float n = pans(x, z, 9, 3 + uint32_t(K), &haut), e = a / canyon() - large + 2.6f * n + .8f * pans(x, z, 3.6f, 4 + uint32_t(K)), H = .7f + .6f * R;
        const float fond = 1 + (1.5f + 3 * R) * doux(46, 5) + .4f * b(X / 13, Z / 13, 8), talus = 3.5f * lisse((a / canyon() - large + 13) / 13);
        return fond + talus + H * (11 * lisse(e / 2.2f) + 1.6f * haut * lisse(e / 2) * (1 - lisse((e - 8) / 5)) + 10 * lisse((e - 19 - 7 * o(X / 40, Z / 40, 6)) / 2.4f) + 14 * lisse((e - 44 - 9 * o(X / 55, Z / 55, 7)) / 3));
    }
    case Terrain::Montagne: {
        const float loin = lisse((a - 26) / 110) * (u > 0 ? .32f + .68f * lisse((a - 165) / 60) : 1) /* bas entre la route et le tireur */, arete = std::pow(crete(105, 1), 1.7f); float haut; const float n = pans(x, z, 11, 5 + uint32_t(K), &haut);
        return 1.8f + (4 + 5 * R) * doux(60, 3) + (12 + 34 * R) * arete * loin + (1.2f + 2.6f * R) * n * loin * lisse(arete * 1.6f - .4f) * lisse((std::hypot(x - poste[0], z - poste[2]) - 26) / 24) * (u > 0 ? lisse((a - 150) / 60) : 1) /* pas de marches dans le pré entre le tireur et la route */ + (.6f + 1.4f * R) * b(X / 18, Z / 18, 6);
    }
    // La mer est du côté où l'on regarde.
    case Terrain::Plage: {
        const float s = z + 62 - 9 * o(X / 64, 2.5f, 1) - 3 * o(X / 23, 4.5f, 2); if (s < 0) return std::max(-6.f, s * .055f);
        return .065f * std::min(s, 18.f) + (2 + (7 - 4.2f * lisse((s - 42) / 14)) * R) * lisse((s - 22) / 16) * (.45f + .55f * doux(31, 3)) + .25f * b(X / 9, Z / 9, 6) * lisse((s - 18) / 8) + (3 + 8 * R) * lisse((s - 118) / 70);  // de hautes dunes vers la mer, basses devant le tireur : la route reste en vue
    }
    case Terrain::Marais: { const float v = .18f + (1.1f + .5f * R) * b(X / 33, Z / 33, 1) + .34f * b(X / 9, Z / 9, 5) + .9f * lisse(1 - (a - 4) / 9); return v < 0 ? std::max(-1.05f, .8f * v) : v * (1 + 1.4f * R * v); }
    case Terrain::Volcan: return 1.5f + (3 + 12 * R) * doux(75, 1) + (1 + 3 * R) * std::pow(crete(27, 3), 2.f) * lisse((a - 14) / 30) + .4f * b(X / 8, Z / 8, 6);
    case Terrain::Ile: {
        const float s = (188 - std::hypot(x, 1.08f * z) + 17 * o(X / 62, Z / 62, 1) + 6 * o(X / 24, Z / 24, 2)); if (s < 0) return std::max(-6.f, s * .06f);
        return .065f * std::min(s, 16.f) + (1.5f + 3 * R) * lisse((s - 18) / 18) * doux(34, 3) + (7 + 24 * R) * lisse((s - 45) / 85) * lisse((a - 14) / 60) * (.35f + .65f * doux(70, 5));
    }
    default: return 2;
    }
}

float Plan::lointain(float x, float z) const {
    const float r = std::hypot(x, z), v = lisse((r - 250) / 620); if (v <= 0 || t.genre == Terrain::Vallee) return 0;
    auto doux = [&](float m, int k) { return .5f + .5f * b(x / m, z / m, k); }; auto arete = [&](float m, int k) { const float a = 1 - std::fabs(b(x / m, z / m, k)); return a * a; };
    auto mesas = [&](float m, float h, int k) { const float n = o(x / m, z / m, k) + .22f * o(x / 90, z / 90, k + 1) + .5f * pans(x, z, 70, uint32_t(k)) * .2f; return h * (.62f * lisse((n - .22f) / .10f) + .38f * lisse((n - .42f) / .10f)); };
    switch (t.genre) {
    case Terrain::Prairie: return v * (18 + 85 * doux(430, 21));
    case Terrain::Foret: return v * (25 + 120 * doux(400, 21));
    case Terrain::Desert: return v * (14 * doux(260, 21) + 16 * arete(150, 27)) + lisse((r - 330) / 200) * mesas(420, 95, 24);
    case Terrain::Canyon: return lisse((r - 260) / 200) * (12 * doux(300, 21) + mesas(330, 80, 24));
    case Terrain::Montagne: return v * (60 + 520 * arete(620, 21) + 60 * arete(170, 25));
    case Terrain::Neige: return v * (25 + 300 * arete(640, 21) + 40 * arete(180, 25));
    case Terrain::Plage: return z > -40 ? v * lisse((z + 40) / 160) * (14 + 80 * doux(420, 21)) : 0;
    case Terrain::Marais: return v * (6 + 34 * doux(480, 21));
    case Terrain::ChampDeBataille: return v * (10 + 62 * doux(460, 21));
    case Terrain::Village: return v * (16 + 90 * doux(420, 21));
    case Terrain::Volcan: { const float c = std::hypot(x + 90, z + 820), e = 1 - c / 640; const float cone = e <= 0 ? 0 : 390 * std::pow(e, 1.55f), cratere = c < 62 ? 46 * (1 - c * c / (62 * 62)) : 0; return v * (14 + 60 * doux(380, 21)) + lisse((r - 240) / 160) * std::max(0.f, cone * (1 + .10f * o(x / 70, z / 70, 28)) - cratere); }
    case Terrain::Savane: { const float c = std::hypot(x - 420, z + 1250), e = std::max(0.f, 1 - c / 700); return v * (5 + 26 * doux(520, 21)) + 330 * e * e * (3 - 2 * e) * v; }
    // Deux îles au large.
    case Terrain::Ile: { float h = 0; for (auto& q : {std::array<float, 4>{-520, -900, 210, 120}, {760, -620, 150, 74}}) { const float e = 1 - std::hypot(x - q[0], z - q[1]) / (q[2] * (1 + .25f * o(x / 90, z / 90, 29))); if (e > 0) h = std::max(h, 6 + q[3] * lisse(e) * (.7f + .5f * doux(90, 30))); } return h; }
    default: return 0;
    }
}

float Plan::terre(float x, float z) const {
    float h = socle(x, z) + lointain(x, z); const float u = ecart(x, z), a = std::fabs(u); const bool pres = std::fabs(x) < 330 && std::fabs(z) < 330, vallee = t.genre == Terrain::Vallee;
    if (pres && !vallee) {  // la butte d'où l'on part
        const float dz = z - poste[2] - 9, q = (x - poste[0]) * (x - poste[0]) / (34 * 34) + dz * dz / (dz < 0 ? 25 * 25 : 34 * 34); if (q < 6) h += butte * std::exp(-q) * (h > 0 ? 1 : 0);
    }
    for (auto& k : buttes) {
        const float c = std::cos(k.cap), s = std::sin(k.cap), dx = x - k.x, dz = z - k.z, p = (c * dx + s * dz) / k.a, q = (c * dz - s * dx) / k.b, r = std::sqrt(p * p + q * q); if (r > 1.6f) continue;
        if (!k.paroi) { h += k.h * lisse(1.25f - r); continue; }
        // Une falaise tout autour ; derrière, on y monte.
        const float m = std::min(k.a, k.b), e = (1 - r) * m + 2.2f * pans(x, z, 8, 11 + uint32_t(K)) + .7f * pans(x, z, 3.2f, 12 + uint32_t(K)), net = k.h * (.6f * lisse(e / 2.1f) + .4f * lisse((e - 2.6f) / 2)), dos = k.h * lisse((1.15f - r) * m / 17); h += net + (dos - net) * lisse((q - .15f) / .35f);
    }
    // Là où l'on creuse, la terre est assez haute pour que le fond reste au-dessus de zéro.
    if (pres && !fosses.empty()) if (const float r = fosse(x, z, 30); r < 30) h += std::max(0.f, FOND + .75f - h) * lisse((30 - r) / 18);
    // Vers la butte, la terre descend en pente douce jusqu'à la route : on la voit de là-haut.
    const float large = t.genre == Terrain::Canyon || t.genre == Terrain::Ile ? 26 : t.genre == Terrain::Plage || u < 0 ? 22 : t.genre == Terrain::ChampDeBataille ? 85 : 75;
    if (!vallee && route.demi > 0 && std::fabs(x) < 300) h = h > 0 ? h * lisse((a - route.demi - 2.4f) / large) : h * lisse((a - route.demi - 1.4f) / 2.2f);
    for (auto& k : chemins) {
        const float X = k.x1 - k.x0, Z = k.z1 - k.z0, s = std::clamp(((x - k.x0) * X + (z - k.z0) * Z) / (X * X + Z * Z), 0.f, 1.f), r = std::hypot(x - k.x0 - s * X, z - k.z0 - s * Z); if (r < k.l + 3) { const float y = k.h0 + s * (k.h1 - k.h0); h = y + (h - y) * lisse((r - k.l) / 3); }
    }
    for (auto& k : cours) {
        const float r = ligne(k.l, x, z) + 1.6f * o(x / 11, z / 11, 41), bord = k.demi; if (r > bord + 26) continue; const float avant = h;
        if (h > 0) h = std::min(h, h * lisse((r - bord) / 26) + .035f * std::max(0.f, r - bord));
        if (r < bord) h = std::min(h, -k.prof * lisse((bord - r) / 2.4f)) ;
        if (h < 0 && a < route.demi + 3.2f && std::fabs(x) < 300) h *= lisse((a - route.demi - 1.2f) / 2);  // la route passe sur une chaussée
        if (eau == SM_LAVE) h += (avant - h) * lisse((std::max(std::fabs(x), std::fabs(z)) - 244) / 64);  // elle sort du pied du cône, sans l'entailler
    }
    // Loin des tranchées, la terre labourée s'est tassée : d'une tranchée, on tire par-dessus les bourrelets.
    const float libre = t.genre == Terrain::ChampDeBataille && !fosses.empty() && pres ? lisse((fosse(x, z, 15) - 3) / 10) : 1;
    if (t.genre == Terrain::ChampDeBataille && !fosses.empty() && pres && h > .9f) h = std::max(.9f, h - 1.15f * libre);
    if (std::fabs(x) < 256 && std::fabs(z) < 256 && !trous.empty() && h > 0) {
        const bool guerre = t.genre == Terrain::ChampDeBataille; float creux = 0, bourrelet = 0, plat = 0, eau = 0; for (int k : parCase[size_t(std::min(31, int((z + 256) / 16)) * 32 + std::min(31, int((x + 256) / 16)))]) {
            auto& c = trous[size_t(k)]; const float dx = x - c.x, dz = z - c.z, q = std::hypot(dx, dz) / (c.r * (1 + .13f * o(x / 1.7f, z / 1.7f, 43))); if (q >= 1.65f) continue;
            if (q < 1) creux = std::max(creux, c.prof * (1 - q * q) * (1 - .25f * q * q)); if (c.eau > 0) if (const float k = 1 - lisse((std::hypot(dx, dz) / c.r - FLAQUE) / .15f); k > plat) plat = k, eau = c.eau;
            bourrelet = std::max(bourrelet, (guerre ? std::min(.35f * c.prof, .14f + .46f * libre) * (1 + .5f * o(x / 2.6f, z / 2.6f, 44)) : .26f * c.prof) * lisse((q - (guerre ? .4f : .55f)) / (guerre ? .65f : .5f)) * (1 - lisse((q - 1.02f) / .6f)));
        }
        const float garde = fosses.empty() ? 1 : lisse((fosse(x, z, 5) - 1.6f) / 3); h = std::max(.06f, h + (bourrelet - creux) * garde); h += (eau - h) * plat;
    }
    return h;
}

float Plan::creuse(float x, float z, float h) const {
    // Le plus proche des fossés creuse ; un parapet ne se lève jamais dans un autre fossé.
    float r = LOIN, bord = 0; const Fosse* f = nullptr; P q{}; int pres = 0;
    for (auto& k : fosses) if (x > k.x0 - 5 && x < k.x1 + 5 && z > k.z0 - 5 && z < k.z1 + 5) {
        P c; const float d = ligne(k.l, x, z, &c); if (d < 2.2f) ++pres; if (d < r) r = d, f = &k, q = c;
        const float cote = (x - c[0]) * k.face[0] + (z - c[1]) * k.face[1]; if (const float e = d - DEMI - PAROI - RECUL; e > -.05f) bord = std::max(bord, (k.front && cote > 0 ? .20f : .10f) * lisse((e + .05f) / .25f) * (1 - lisse((e - .9f) / 1.5f)) * (1 + .3f * o(x / 1.1f, z / 1.1f, 47)));
    }
    if (!f || r > 5) return h;
    const float bas = std::max(.02f, h - FOND), haut = h + bord; float y = haut;
    if (r < DEMI + RECUL + PAROI) {
        const float cote = (x - q[0]) * f->face[0] + (z - q[1]) * f->face[1]; y = bas; if (f->front && pres < 2 && cote > 0) y += MARCHE * lisse((r - DEMI + .50f) / .12f);
        y += (h - y) * std::clamp((r - DEMI - RECUL) / PAROI, 0.f, 1.f);
    }
    for (auto& k : rampes) {
        const float dx = x - k.x, dz = z - k.z, s = dx * k.dx + dz * k.dz, w = std::fabs(dx * k.dz - dz * k.dx); if (s < -.3f || s > 4.2f || w > 1.05f) continue;
        const float c = std::max(bas, bas + .74f * (s - DEMI - RECUL + .15f)); if (c < y) y = c + (y - c) * std::clamp((w - .72f) / .3f, 0.f, 1.f);
    }
    return y;
}
}  // namespace ep
