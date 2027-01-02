#pragma once
// Deux prises sur le même maillage. Les 3 lignes de 4 flottants de chaque os
// vont directement dans le tampon de peau, avec l'instance laissée à l'identité.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

struct Allure {
    bool charger(const std::filesystem::path& fichier) {
        donnees.clear();
        // Format petit-boutiste de outils/ruelle/habitants/allure.py, sur Mac et Windows.
        struct Entete {
            char cle[8];
            std::uint32_t os, marche, attente;
            float cadence, longueur;
            std::uint32_t taille;
        } e{};
        static_assert(sizeof(Entete) == 32 && sizeof(float) == 4);
        std::ifstream f(fichier, std::ios::binary | std::ios::ate);
        if (!f) return false;
        const auto octets = f.tellg();
        if (!f.seekg(0) || !f.read(reinterpret_cast<char*>(&e), sizeof(e)) ||
            std::memcmp(e.cle, "RCALLU01", 8) || e.os != Os || e.taille != 12 ||
            e.marche < 2 || e.attente < 2 || e.marche > 1024 || e.attente > 4096 ||
            !std::isfinite(e.cadence) || e.cadence < 1 || e.cadence > 240 ||
            !std::isfinite(e.longueur) || e.longueur < .1f || e.longueur > 32) return false;
        const std::size_t n = Os * (3 + 12 * (e.marche + e.attente));
        const auto taille = static_cast<std::streamsize>(n * sizeof(float));
        if (octets != std::streamoff(sizeof(e)) + taille) return false;
        std::vector<float> d(n);
        if (!f.read(reinterpret_cast<char*>(d.data()), taille)) return false;
        for (float v : d) if (!std::isfinite(v) || std::abs(v) >= 8) return false;
        for (std::size_t j = 3 * Os; j < n; j += 12) {
            const float* m = d.data() + j;
            const V a = colonne(m, 0), b = colonne(m, 1), c = colonne(m, 2);
            if (std::abs(a.dot(a) - 1) > .005f || std::abs(b.dot(b) - 1) > .005f ||
                std::abs(c.dot(c) - 1) > .005f || a.croix(b).dot(c) < .995f) return false;
        }
        for (int cuisse : {9, 17}) for (int i = 0; i < 3; ++i) {
            const float* p = d.data() + 3 * (cuisse + i);
            const float l = V{p[3]-p[0], p[4]-p[1], p[5]-p[2]}.norme();
            if (l < .05f || l > .7f) return false;
        }
        pas = e.marche;
        repos = e.attente;
        tour = e.longueur;
        vitesseNaturelle = float(tour * e.cadence / double(pas));
        duree = double(repos) / e.cadence;
        donnees.swap(d);
        return true;
    }

    std::size_t nombreOs() const { return donnees.empty() ? 0 : Os; }
    float vitesse() const { return donnees.empty() ? 0.f : vitesseNaturelle; }

    bool poser(float* matrices, std::size_t nombre, float x, float y, float z, float cap,
               double metres, float marche, double temps) const {
        return poser(matrices, nombre, x, y, z, cap, metres, marche, temps,
                     [z](float, float) { return z; });
    }

    // Sol(x, y) donne l'altitude en mètres. L'origine est au sol sous Sayo.
    // Le temps anime l'attente, la distance horizontale anime les pas.
    template<class Sol>
    bool poser(float* matrices, std::size_t nombre, float x, float y, float z, float cap,
               double metres, float marche, double temps, Sol&& sol) const {
        if (!matrices || donnees.empty() || nombre != Os || !std::isfinite(x) ||
            !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(cap) ||
            !std::isfinite(metres) || !std::isfinite(marche) || !std::isfinite(temps)) return false;

        const auto a = images(0, pas, metres, tour);
        const auto b = images(pas, repos, temps, duree);
        marche = std::clamp(marche, 0.f, 1.f);
        for (std::size_t i = 0; i < Os; ++i)
            if (!fondre(matrices + 12*i, i, a, b, marche)) return false;

        // Les prises regardent -Y. Le cap du monde part de +X vers +Y.
        const float c = -std::sin(cap), s = std::cos(cap);
        auto hauteur = [&](V p) {
            const float h = float(sol(x + c*p.x - s*p.y, y + s*p.x + c*p.y));
            return std::isfinite(h) && std::abs(h-z) <= .36f ? h-z : 0.f;
        };
        // Résoudre les jambes en coordonnées locales pour conserver la précision
        // au bout du quai. Les deux appuis contraignent un seul bassin.
        // À `avance` mètres d'ici sur le même pas, les prises sont plus loin dans
        // leur tour et le corps plus loin sur son chemin.
        auto jambe = [&](const float* cuisse, int k, float avance) {
            Jambe j{};
            j.h = porter(cuisse, pivot(k));
            j.g = porter(cuisse + 12, pivot(k+1));
            const float* pied = cuisse + 24;
            j.p = porter(pied, pivot(k+2));
            const V av = pivot(k+3), axe = av - pivot(k+2);
            const V ar = pivot(k+2) - V{axe.x, axe.y, 0}.unite() * .045f;
            const V talon = porter(pied, {ar.x, ar.y, 0});
            const V avant = porter(pied, {av.x, av.y, 0});
            // En vol, suivre la pente moyenne. À l'appui ou pendant le fondu,
            // le point le plus contraint porte la sandale, même à cheval sur
            // deux marches. Ses deux repères sont à 2 cm de la pierre (femme.py).
            const V milieu = (talon + avant)*.5f, la{0, -avance, 0};
            const float arriere = hauteur(talon+la), dessous = hauteur(milieu+la), devant = hauteur(avant+la);
            const float appui = (std::max)({arriere-talon.z, dessous-milieu.z, devant-avant.z}) + .020f;
            j.dz = (std::max)(appui, (arriere + 2*dessous + devant)*.25f);
            j.y = milieu.y - avance;
            j.a = (pivot(k+1) - pivot(k)).norme();
            j.b = (pivot(k+2) - pivot(k+1)).norme();
            const V d = j.p - j.h;
            const float l = (j.a + j.b)*.9985f; // garder le léger pli de la prise
            const float portee = std::sqrt((std::max)(0.f, l*l - d.x*d.x - d.y*d.y));
            j.limite = d.z + j.dz + portee;
            return j;
        };
        // Un pied en vol passe l'arête d'une marche en une image. Le bassin, lui,
        // descend déjà avant et finit après : le plus bas des instants voisins,
        // puis leur moyenne. Il ne dépasse ainsi jamais la portée d'une jambe.
        constexpr int Demi = 6, Autour = 2*Demi;
        constexpr float Ecart = .02f;
        float bassin[2*Autour+1], sous[2][2*Autour+1];
        Jambe jambes[2]{};
        float appuis[2]{};
        {
            float y[2][2]{};
            for (int q = -Autour; q <= Autour; ++q) {
                const float avance = Ecart*float(q)*marche;
                const auto ici = images(0, pas, metres + avance, tour);
                Jambe deux[2];
                for (int i = 0; i < 2; ++i) {
                    const int k = 9 + 8*i;
                    float m[36];
                    for (int o = 0; o < 3; ++o) if (!fondre(m + 12*o, std::size_t(k+o), ici, b, marche)) return false;
                    deux[i] = jambe(m, k, avance);
                    sous[i][q+Autour] = deux[i].dz;
                    if (q == 0) jambes[i] = deux[i];
                    if (q == -1 || q == 1) y[i][q > 0] = deux[i].y;
                }
                bassin[q+Autour] = (std::min)({1.f, deux[0].limite, deux[1].limite, .5f*(deux[0].dz + deux[1].dz)});
            }
            // Un pied posé ne bouge plus dans le monde pendant que le corps avance.
            for (int i = 0; i < 2; ++i) {
                const float glisse = std::abs(y[i][1]-y[i][0]) / (2*Ecart);
                appuis[i] = 1 - std::clamp((glisse - .35f) / .45f, 0.f, 1.f);
            }
        }
        auto voisins = [&](const float* v, float signe) {
            float somme = 0;
            for (int q = Demi; q <= Autour+Demi; ++q) {
                float bord = signe*v[q-Demi];
                for (int o = q-Demi+1; o <= q+Demi; ++o) bord = (std::min)(bord, signe*v[o]);
                somme += bord;
            }
            return signe * somme / float(2*Demi+1);
        };
        const float niveau = voisins(bassin, 1);
        for (int i = 0; i < 2; ++i) jambes[i].dz += (1-appuis[i]) * (voisins(sous[i], -1) - jambes[i].dz);
        for (std::size_t i = 0; i < Os; ++i) matrices[12*i+11] += niveau;
        for (int i = 0; i < 2; ++i) ajuster(matrices, 9 + 8*i, jambes[i], niveau);
        for (std::size_t i = 0; i < Os; ++i) {
            float* m = matrices + 12*i;
            for (int k = 0; k < 4; ++k) {
                const float u = m[k], v = m[4+k];
                m[k] = c*u - s*v;
                m[4+k] = s*u + c*v;
            }
            m[3] += x; m[7] += y; m[11] += z;
        }
        return true;
    }

private:
    static constexpr std::size_t Os = 175;
    std::vector<float> donnees;
    std::size_t pas = 0, repos = 0;
    double tour = 0, duree = 0;
    float vitesseNaturelle = 0;

    struct Images {
        const float *a, *b;
        float f;
        float lire(std::size_t i) const { return a[i] + f * (b[i] - a[i]); }
    };

    Images images(std::size_t debut, std::size_t n, double t, double periode) const {
        double f = std::fmod(t, periode) / periode;
        if (f < 0) f += 1;
        f *= double(n);
        const std::size_t i = std::size_t(f) % n;
        const float* base = donnees.data() + 3*Os + debut*Os*12;
        return {base + i*Os*12, base + ((i+1)%n)*Os*12, float(f-std::floor(f))};
    }

    struct V {
        float x, y, z;
        V operator+(V v) const { return {x+v.x, y+v.y, z+v.z}; }
        V operator-(V v) const { return {x-v.x, y-v.y, z-v.z}; }
        V operator*(float f) const { return {x*f, y*f, z*f}; }
        float dot(V v) const { return x*v.x + y*v.y + z*v.z; }
        V croix(V v) const { return {y*v.z-z*v.y, z*v.x-x*v.z, x*v.y-y*v.x}; }
        float norme() const { return std::sqrt(dot(*this)); }
        V unite() const { const float l = norme(); return l < 1e-6f ? V{} : *this * (1/l); }
    };

    // Mêler la marche et l'attente pour un os.
    bool fondre(float* m, std::size_t i, const Images& a, const Images& b, float marche) const {
        for (std::size_t j = 0; j < 12; ++j) {
            const auto k = 12*i+j;
            const float v = b.lire(k);
            m[j] = v + marche * (a.lire(k) - v);
        }
        // Une rotation interpolée peut rétrécir le panier ou la tête.
        // Rétablir une base rigide autour du point porté par cet os.
        const V p = pivot(i), cible = porter(m, p);
        const V u = colonne(m, 0).unite();
        const V w = u.croix(colonne(m, 1)).unite();
        if (u.dot(u) < .5f || w.dot(w) < .5f) return false;
        ecrire(m, 0, u); ecrire(m, 1, w.croix(u)); ecrire(m, 2, w);
        ecrire(m, 3, cible - tourner(m, p));
        return true;
    }

    V pivot(std::size_t i) const {
        const float* p = donnees.data() + 3*i;
        return {p[0], p[1], p[2]};
    }
    static V colonne(const float* m, int i) { return {m[i], m[i+4], m[i+8]}; }
    static void ecrire(float* m, int i, V v) { m[i] = v.x; m[i+4] = v.y; m[i+8] = v.z; }
    static V tourner(const float* m, V p) { return colonne(m, 0)*p.x + colonne(m, 1)*p.y + colonne(m, 2)*p.z; }
    static V porter(const float* m, V p) { return tourner(m, p) + colonne(m, 3); }

    // Corriger la direction par la rotation la plus courte, sans effacer la torsion de la prise.
    static void diriger(float* m, V a, V b, V debut, V fin) {
        const V u = tourner(m, b-a).unite(), v = (fin-debut).unite(), k = u.croix(v);
        const float r = 1 + u.dot(v);
        if (r > 1e-5f) for (int i = 0; i < 3; ++i) {
            const V q = colonne(m, i), t = k.croix(q);
            ecrire(m, i, q + t + k.croix(t)*(1/r));
        }
        ecrire(m, 3, debut - tourner(m, a));
    }

    struct Jambe { V h, g, p; float a, b, dz, y, limite; };

    void ajuster(float* matrices, int k, Jambe j, float niveau) const {
        const V axe = (j.p-j.h).unite(), rayon = j.g-j.h;
        V pli = rayon - axe*rayon.dot(axe);
        if (pli.norme() < .001f) pli = {0, -1, 0};
        j.h.z += niveau;
        j.p.z += j.dz;
        const V v = j.p-j.h, u = v.unite();
        const float d = (std::max)(.0001f, v.norme());
        const float a = (j.a*j.a - j.b*j.b + d*d) / (2*d);
        const float b = std::sqrt((std::max)(0.f, j.a*j.a - a*a));
        const V genou = j.h + u*a + (pli - u*pli.dot(u)).unite()*b;
        diriger(matrices + 12*k, pivot(k), pivot(k+1), j.h, genou);
        diriger(matrices + 12*(k+1), pivot(k+1), pivot(k+2), genou, j.p);
        float* pied = matrices + 12*(k+2);
        pied[11] += j.dz - niveau;
        float* orteil = pied + 12;
        ecrire(orteil, 3, porter(pied, pivot(k+3)) - tourner(orteil, pivot(k+3)));
    }
};
