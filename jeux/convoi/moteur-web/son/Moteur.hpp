#pragma once
// La voix d'un moteur à pistons, inclus par Son.cpp. Rien n'est enregistré : chaque combustion part à son heure (les tours comptés par le noyau),
// souffle dans le pot, cogne dans le bloc, et tout le reste (admission, engrenages, ventilateur, démarreur) suit les mêmes tours.
// Fil du jeu : `Releve`, ce qu'on entend d'ici d'un relevé du noyau. Fil du son : `Machine`, qui lit ses relevés dans l'ordre et rend deux
// signaux, celui du bloc et celui du bout du pot, chacun à sa place dans l'espace.
namespace sm {
namespace {
// RELEVES : deux secondes, de quoi entendre partir une machine à cinq cents mètres.
constexpr int RELEVES = 256, TUBE = 8192;
constexpr float GAZ_C = 480, GAZ_RHO = .55f;  // le son dans des gaz d'échappement à 300 °C ; leur densité

struct Releve {
    Regime r; double t = 0;            // arrivée à l'oreille, temps du son
    V3 p[2]{}; float d[2] = {1, 1}, coupe[2] = {20000, 20000}, passe[2] = {1, 1};  // le bloc, le bout du pot
    float f[8] = {}, poids[8] = {}; int n = 0;   // ce que le bloc chante
    float longueur = 2, chambre = .6f, section = .005f, enfle = 6;  // le tuyau, son silencieux
    bool pot = true;
};
// Le bas de la voix vient des tôles boulonnées sur la fonte, carter et couvercles : 3 mm d'acier tenus par leurs bords.
inline void tolesDuBloc(Releve& x, const Vibrant& b) {
    static const int M[4][2] = {{2, 2}, {3, 2}, {4, 2}, {5, 3}};
    const float a = .9f * b.taille[0], l = .8f * std::max(b.taille[1], .05f);
    for (int i = 0; i < 4; ++i) { const float m = float(M[i][0]) / a, n = float(M[i][1]) / l; x.f[i] = .45f * 5200 * .003f * (m * m + n * n); x.poids[i] = .5f - .06f * float(i); }
    x.n = std::max(x.n, 4);
}
// Un tuyau : l'onde y met son temps, et y laisse un peu de ses aigus.
struct Tuyau {
    std::vector<float> l = std::vector<float>(TUBE); int k = 0; float lp = 0;
    float lire(float retard, float a) { float x = float(k) - std::clamp(retard, 1.f, float(TUBE - 3)); if (x < 0) x += TUBE; int i = int(x); float u = x - float(i); u = l[size_t(i % TUBE)] * (1 - u) + l[size_t((i + 1) % TUBE)] * u; lp += a * (u - lp); return lp; }
    void ecrire(float v) { l[size_t(k)] = v; k = (k + 1) % TUBE; }
};
inline float tirage(uint32_t a, uint32_t b) { uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u; h ^= h >> 15; h *= 3266489917u; h ^= h >> 13; h *= 2246822519u; h ^= h >> 16; return float(h & 0xffffff) / float(0x1000000); }

struct Machine {
    int cle = -1; bool la = false;
    Releve r[RELEVES]; int e = 0, s = 0;      // écrits, lus
    Tuyau aller[3], retour[3];
    float re[8] = {}, im[8] = {}, blp[6] = {}, plp[3] = {}, uAvant = 0, adm[3] = {}, cogne = 0, elan = 0, sourd = 0, sourdV = 0;
    float ventil[2] = {}, jet[2] = {}, dem = 0, demLibre = 0, clair = 0; uint32_t g = 12345;
    double engrene = 0, pont = 0, pale = 0, couronne = 0; int rapport = 0; long derniere = -1; bool cale = false, tournait = false, lancait = false;

    void poser(const Releve& x) { if (e - s == RELEVES) ++s; r[e++ % RELEVES] = x; la = true; }
    void vider() { *this = Machine{}; }
    float hasard() { g = g * 1664525u + 1013904223u; return float(int32_t(g)) * 4.6566e-10f; }

    // `n` échantillons ; T : l'heure du premier ; dT, dH : pas du temps du monde et du temps entendu. Rend l'état à la fin, ou rien s'il se tait.
    const Releve* rendre(double T, float dT, float dH, int n, float* bloc, float* pot) {
        while (e - s > 2 && r[(s + 1) % RELEVES].t <= T) ++s;
        if (e == s || r[s % RELEVES].t > T + n * double(dT)) return nullptr;
        const Releve &a = r[s % RELEVES], &b = e - s > 1 ? r[(s + 1) % RELEVES] : a;
        const double ecart = b.t - a.t;
        const float u = ecart > 1e-9 ? float(std::clamp((T - a.t) / ecart, 0., 1.)) : 1;
        auto entre = [&](float Regime::*m) { return a.r.*m + (b.r.*m - a.r.*m) * u; };
        const float tr = entre(&Regime::regime), charge = entre(&Regime::charge), vit = std::fabs(entre(&Regime::vitesse)), cuve = entre(&Regime::cuve);
        const Regime& q = b.r;
        if (T > b.t + (b.r.regime == 0 ? .4 : .1)) { la = false; return nullptr; }  // arrêté, ou parti trop loin
        const int N = q.cylindres; const float V = q.cylindree / float(N), wt = tr / 60;           // m3 par cylindre, tours/s
        const float allure = tr / std::max(q.regimeMax, 1.f), fc = wt * float(N) / 2;               // combustions par seconde
        const float dilate = dH / dT;                                                             // au grand ralenti, la forme des sons s'étire moins que le temps
        auto pole = [&](float f) { return 1 - std::exp(-6.2831853f * std::min(f * dH, .45f)); };

        // Le pot : tuyau, silencieux, sortie. La pression s'y réfléchit à chaque changement de section.
        const float S = a.section, Z = GAZ_RHO * GAZ_C / S, dt1 = a.longueur * .5f / GAZ_C / dH, dt2 = a.chambre / GAZ_C / dH, dt3 = a.longueur * .5f / GAZ_C / dH;
        const float laine = .4f;  // ce qui ressort de la chambre après une traversée : elle est garnie
        const float k12 = (1 - a.enfle) / (1 + a.enfle), perte = pole(a.pot ? 1500 : 4000), perteC = pole(900), bout = pole(.16f * GAZ_C / std::sqrt(S));
        // Le bloc : les notes de la fonte et de ses tôles, très amorties par l'huile et les joints.
        float c[8], si[8]; for (int i = 0; i < 8; ++i) { float w = 6.2831853f * (i < a.n ? a.f[i] : 0) * dH, d = i < a.n ? std::exp(-(140 + .16f * a.f[i]) * dH) : 0; if (w > 2.9f) d = 0; c[i] = d * std::cos(w); si[i] = d * std::sin(w); }
        // Combien ça cogne : la pression monte d'un coup quand le gazole s'allume seul, d'autant plus sec que le moteur force peu ; une étincelle allume en douceur.
        const float force = std::pow(std::max(tr, 60.f) / 700, 1.3f), sec = q.injection ? 1.2f * (1.05f + .25f * charge) : .10f + .16f * charge;
        const float taille = std::pow(q.cylindree / .0078f, .4f), clairB = pole(std::min(a.coupe[0], 9000.f)), clairP = pole(std::min(a.coupe[1], 12000.f));
        const float eclat = q.injection ? 2100 : 1800, lpC = pole(eclat), hpC = pole(360), lpT = pole(4200), hpT = pole(1800);
        const float lpV = pole(250 + 650 * allure), hpV = pole(90), lpA = pole(420), lpJ = pole(1200 + 4500 * allure), hpJ = pole(300);
        const float creuxB = std::exp(-dH / .0032f), ventilateur = .22f * taille * std::pow(tr / 2000, 2.f), souffleA = .02f * std::pow(allure, 1.5f) * (q.injection ? 1 : charge);
        const float engrenage = q.rapport && !q.debraye ? .012f + .10f * std::fabs(charge - .15f) : .012f, fdT = float(dT), demCible = b.r.lance && tr < 660 ? 1.f : 0.f;
        // Une vitesse qui passe, un démarreur qui s'engage, un moteur qui s'arrête : autant de coups dans le bloc.
        auto coup = [&](float fort, float grave) { elan = std::max(elan, fort * taille); sourdV += grave * taille; };
        if (q.rapport != rapport) { coup(1.6f, .35f); rapport = q.rapport; }
        if (b.r.lance && !lancait) coup(1.3f, .1f);
        if (!b.r.lance && lancait) coup(.6f, .05f);
        lancait = b.r.lance;
        if (tournait && !q.tourne) sourdV += .3f * taille;
        tournait = q.tourne;
        // Les derniers tours : le piston ne passe plus la compression, le moteur recule d'un rien et tombe sur ses patins.
        if (b.r.regime < 60 && a.r.regime > 0 && !b.r.lance && !cale) { coup(.12f, .5f); cale = true; }
        if (b.r.regime > 200) cale = false;

        const double tr0 = a.r.tours, trd = b.r.tours - a.r.tours, cyc = N / 2.;
        for (int i = 0; i < n; ++i) {
            const double x = ecart > 1e-9 ? std::clamp((T + i * double(dT) - a.t) / ecart, 0., 1.) : 1;
            double tours = tr0 + trd * x;
            // Chaque compression freine, chaque détente relance : surtout quand c'est le démarreur qui pousse.
            const double onde = 6.283185307 * tours * cyc;
            tours -= (dem > .01f ? .32f * dem : .05f / (1 + 12 * allure * allure)) / (6.2831853f * float(cyc)) * std::sin(onde);
            const double co = tours * cyc; const long rang = long(std::floor(co)); const float part = float(co - double(rang));

            // Une combustion de plus.
            if (rang != derniere) {
                if (tr > 1 && (derniere >= 0 || rang == 0)) {
                    const uint32_t h = uint32_t(rang), cy = h % uint32_t(N);
                    const bool brule = q.tourne && tirage(h, 71) < cuve * 4;
                    const float inegal = .72f + .36f * tirage(cy, 5) + .7f * (tirage(h, 9) - .5f) * (1.2f - .6f * allure);
                    if (brule) elan += sec * force * inegal * taille; else if (tr > 40) elan += .10f * taille;
                    if (brule) sourdV += .02f * taille * inegal * (.4f + charge);
                }
                derniere = rang;
            }
            // Les échappements qui durent encore : bouffée à l'ouverture de la soupape, puis ce que le piston chasse en remontant.
            float debit = 0, aspire = 0;
            const float degres = 720.f / float(N);
            for (int k = 0; k * degres < 260; ++k) {
                const uint32_t h = uint32_t(rang - k), cy = h % uint32_t(N); if (rang - k < 0) break;
                const float deg = (part + float(k)) * degres - 9 * tirage(cy, 21) * (1 + allure) - 12 * tirage(h, 22), age = deg / 360 / std::max(wt, .5f) * dilate;
                if (deg <= 0) continue;
                const bool brule = q.tourne && tirage(h, 71) < cuve * 4;
                const float inegal = .85f + .2f * tirage(cy, 6) + .55f * (tirage(h, 10) - .5f) * (1.15f - .6f * allure);
                const float reste = brule ? (q.injection ? .45f + 1.9f * charge : .10f + 3.2f * charge) * inegal : -.12f, tb = (.0008f + 11.f / 360 / std::max(wt, .5f)) * dilate;
                if (age < 9 * tb) debit += reste * V * .8f / (tb * tb) * age * std::exp(-age / tb) * dilate;
                if (deg > 40 && deg < 230) { float v = V * 3.14159f / 2 * wt * 360 / 190; debit += v * (1 + (brule ? 1.1f : 0)) * std::sin((deg - 40) * 3.14159f / 190); }
                if (deg > 10 && deg < 200) aspire += V * 3.14159f / 2 * wt * 360 / 190 * std::sin((deg - 10) * 3.14159f / 190) * (q.injection ? 1 : .12f + .88f * charge);
            }
            // Le pot.
            const float souffle = 1 + (.25f + .2f * charge) * hasard();
            const float r1 = retour[0].lire(dt1, perte), a1 = aller[0].lire(dt1, perte), r2 = retour[1].lire(dt2, perteC), a2 = aller[1].lire(dt2, perteC), r3 = retour[2].lire(dt3, perte), a3 = aller[2].lire(dt3, perte);
            float sortieU;
            aller[0].ecrire(Z * debit * souffle * std::min(1.f, tr / 80) + .5f * r1);
            if (a.pot) {
                aller[1].ecrire(laine * ((1 + k12) * a1 - k12 * r2)); retour[0].ecrire(k12 * a1 + (1 - k12) * r2);
                aller[2].ecrire((1 - k12) * a2 + k12 * r3); retour[1].ecrire(laine * (-k12 * a2 + (1 + k12) * r3));
                plp[0] += bout * (a3 - plp[0]); retour[2].ecrire(-.85f * plp[0]); sortieU = (a3 + .85f * plp[0]) / Z;
            } else { plp[0] += bout * (a1 - plp[0]); retour[0].ecrire(-.85f * plp[0]); sortieU = (a1 + .85f * plp[0]) / Z; }
            const float U = std::fabs(sortieU) / S, hs = hasard();
            jet[0] += lpJ * (hs - jet[0]); jet[1] += hpJ * (jet[0] - jet[1]);
            float y = 1.2f / 6.2831853f * (sortieU - uAvant) / dH + (jet[0] - jet[1]) * 1.6e-3f * std::pow(U, 1.5f) * std::sqrt(S / .005f); uAvant = sortieU;
            plp[1] += clairP * (y - plp[1]); plp[2] += clairP * (plp[1] - plp[2]); pot[i] = plp[2];

            // Le bloc : le coup de chaque combustion, puis des soupapes, des injecteurs et des dents.
            const float w1 = hasard(), w2 = hasard();
            cogne += .35f * (elan - cogne); elan *= creuxB;
            float tic = 0; { const float d1 = part - .37f, d2 = part - .74f; const float d = d2 > 0 ? d2 : d1; if (d > 0 && fc > .5f) tic = std::exp(-d / fc * dilate / .0009f) * (.6f + .8f * tirage(uint32_t(rang) * 2 + (d2 > 0), 33)); }
            blp[4] += lpC * (w1 * cogne - blp[4]); blp[0] += lpC * (blp[4] - blp[0]); blp[1] += hpC * (blp[0] - blp[1]);
            blp[5] += lpT * (w2 * tic - blp[5]); blp[2] += lpT * (blp[5] - blp[2]); blp[3] += hpT * (blp[2] - blp[3]);
            float z = 7.f * (blp[0] - blp[1]) + (blp[2] - blp[3]) * .6f * taille * std::sqrt(force), x8 = 0;
            for (int k = 0; k < 8; ++k) { float v = re[k] * c[k] - im[k] * si[k] + cogne * w1 * a.poids[k] * .3f; im[k] = re[k] * si[k] + im[k] * c[k]; re[k] = v; x8 += im[k]; }
            z += x8;
            // Tout le moteur bouge sur ses patins : un coup sourd, vers 45 Hz.
            { const float wS = 6.2831853f * 45 * dH; sourdV += -wS * sourd - .16f * wS * sourdV; sourd += wS * sourdV; z += sourd * .5f; }
            // Admission, ventilateur.
            adm[0] += lpA * (aspire - adm[0]); adm[1] += lpA * (adm[0] - adm[1]); z += 1.2f / 6.2831853f * (adm[1] - adm[2]) / dH * .5f; adm[2] = adm[1];
            z += w2 * souffleA * .4f;
            pale += wt * 1.1 * 6 * fdT; pale -= std::floor(pale);
            ventil[0] += lpV * (w1 - ventil[0]); ventil[1] += hpV * (ventil[0] - ventil[1]);
            z += ventilateur * (ventil[0] - ventil[1]) * 1.6f * (1 + .5f * float(std::sin(6.283185307 * pale)));
            // Les dents : celles de la boîte suivent le moteur, celles du pont suivent les roues.
            engrene += wt * 19 * fdT; engrene -= std::floor(engrene); pont += (q.demultiplie > 0 ? wt / q.demultiplie : vit / 3.1f) * 47 * fdT; pont -= std::floor(pont);
            const float e1 = float(6.283185307 * engrene), e2 = float(6.283185307 * pont);
            z += taille * engrenage * std::sqrt(std::max(allure, .05f)) * (std::sin(e1) + .5f * std::sin(2 * e1 + 1) + .3f * std::sin(3 * e1)) + taille * .02f * std::min(1.f, vit / 12) * (.4f + charge) * (std::sin(e2) + .4f * std::sin(2 * e2));
            // Le démarreur : son pignon mène la couronne du volant, et son moteur siffle dix fois plus vite ; lâché, il tourne encore un peu.
            dem += (demCible - dem) * (demCible > dem ? pole(40) : pole(12));
            demLibre += (demCible - demLibre) * (demCible > demLibre ? pole(25) : pole(.7f));
            if (demLibre > .002f) {
                const double f = dem > .3f ? std::max(wt, 1.2f) * (1 - .32f * dem * std::cos(onde)) * 132 : 520 * demLibre;
                couronne += f * fdT; couronne -= std::floor(couronne); const float o = float(6.283185307 * couronne);
                z += taille * (.30f * dem * (1 + .5f * float(std::cos(onde))) + .05f * demLibre) * (std::sin(o) + .7f * std::sin(2 * o + .5f) + .5f * std::sin(3 * o + 1) + .35f * std::sin(5 * o) + .5f * w2 * dem);
            }
            clair += clairB * (z - clair); bloc[i] = clair;
        }
        return &b;
    }
};
}  // namespace
}  // namespace sm
